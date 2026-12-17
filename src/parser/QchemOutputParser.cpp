#include "QchemOutputParser.h"
#include "OutputParserText.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <span>
#include <sstream>
#include <string_view>
#include <utility>

namespace {
using OutputParserText::IsDivider;
using OutputParserText::Trim;

std::vector<Atom> ReadCoordinates(std::istream& file) {
    std::string line;
    if (!std::getline(file, line) || !std::getline(file, line) || !IsDivider(line)) return {};

    std::vector<Atom> atoms;
    std::istringstream fields;
    while (std::getline(file, line)) {
        if (IsDivider(line)) return atoms;

        std::size_t index;
        Atom atom{};
        fields.clear();
        fields.str(line);
        if (!(fields >> index >> atom.type >> atom.x >> atom.y >> atom.z) ||
            index != atoms.size() + 1 || !(fields >> std::ws).eof() ||
            !std::isfinite(atom.x) || !std::isfinite(atom.y) || !std::isfinite(atom.z)) return {};
        atoms.push_back(std::move(atom));
    }
    return {};
}

std::optional<double> ReadNumber(std::string_view text) {
    std::istringstream fields{std::string(text)};
    double value;
    if (fields >> value && std::isfinite(value)) return value;
    return std::nullopt;
}

std::optional<AbsorptionTransition> ReadExcitation(std::string_view text) {
    std::istringstream fields{std::string(text)};
    int state;
    char colon;
    std::string remainder;
    if (!(fields >> state >> colon) || state < 1 || colon != ':' || !std::getline(fields, remainder))
        return std::nullopt;

    constexpr std::string_view energyLabel = "excitation energy (eV)";
    const auto textAfterState = Trim(remainder);
    if (!textAfterState.starts_with(energyLabel)) return std::nullopt;
    const auto value = Trim(textAfterState.substr(energyLabel.size()));
    if (!value.starts_with('=')) return std::nullopt;
    const auto energy = ReadNumber(value.substr(1));
    if (!energy || *energy <= 0.0) return std::nullopt;
    return AbsorptionTransition{std::to_string(state), *energy, 0.0};
}

class ExcitationSpectrum {
public:
    void ReadLine(std::string_view text) {
        if (text == "TDDFT Excitation Energies") {
            BeginSection(Section::Tddft);
        } else if (text == "TDDFT/TDA Excitation Energies" || text == "TDA Excitation Energies") {
            BeginSection(Section::Tda);
        } else if (section != Section::None) {
            constexpr std::string_view stateLabel = "Excited state ";
            constexpr std::string_view strengthLabel = "Strength";
            if (text.starts_with(stateLabel)) {
                sawState = true;
                pending = ReadExcitation(text.substr(stateLabel.size()));
            } else if (sawState && IsDivider(text)) {
                section = Section::None;
                pending.reset();
            } else if (pending && text.starts_with(strengthLabel)) {
                const auto value = Trim(text.substr(strengthLabel.size()));
                if (!value.starts_with(':')) return;
                if (const auto strength = ReadNumber(value.substr(1)); strength && *strength >= 0.0) {
                    pending->oscillatorStrength = *strength;
                    CurrentTransitions().push_back(std::move(*pending));
                }
                pending.reset();
            }
        }
    }

    std::vector<AbsorptionTransition> TakeTransitions() {
        // Full TDDFT and its preliminary TDA calculation describe the same set of roots.
        return tddft.empty() ? std::move(tda) : std::move(tddft);
    }

private:
    enum class Section { None, Tda, Tddft };

    void BeginSection(Section method) {
        section = method;
        CurrentTransitions().clear();
        sawState = false;
        pending.reset();
    }

    std::vector<AbsorptionTransition>& CurrentTransitions() {
        return section == Section::Tddft ? tddft : tda;
    }

    std::vector<AbsorptionTransition> tda, tddft;
    Section section = Section::None;
    std::optional<AbsorptionTransition> pending;
    bool sawState = false;
};

std::vector<double> ReadModeValues(std::string_view text, std::size_t count) {
    std::istringstream fields{std::string(text)};
    std::vector<double> values(count);
    for (double& value : values) {
        if (!(fields >> value) || !std::isfinite(value)) return {};
    }
    if (!(fields >> std::ws).eof()) return {};
    return values;
}

bool IsModeVectorHeader(std::string_view text, std::size_t count) {
    std::istringstream fields{std::string(text)};
    std::string x, y, z;
    for (std::size_t i = 0; i < count; ++i) {
        if (!(fields >> x >> y >> z) || x != "X" || y != "Y" || z != "Z") return false;
    }
    return (fields >> std::ws).eof();
}

bool ReadModeVectorRow(std::string_view text, const Atom& atom, std::span<VibrationalMode> modes) {
    std::istringstream fields{std::string(text)};
    std::string symbol;
    if (!(fields >> symbol) || symbol != atom.type) return false;
    for (auto& mode : modes) {
        std::array<float, 3> displacement;
        for (float& component : displacement) {
            if (!(fields >> component) || !std::isfinite(component)) return false;
        }
        mode.displacements.push_back(displacement);
    }
    return (fields >> std::ws).eof();
}

std::vector<VibrationalMode> ReadVibrationalModes(std::istream& file, std::span<const Atom> atoms) {
    std::vector<VibrationalMode> modes, block;
    bool hasFrequencies = false;
    bool hasVectorHeader = false;
    bool readingVectors = false;
    std::size_t atomRow = 0;
    const auto finishBlock = [&] {
        if (hasFrequencies) {
            for (auto& mode : block) {
                if (atomRow != atoms.size()) mode.displacements.clear();
                modes.push_back(std::move(mode));
            }
        }
        block.clear();
        hasFrequencies = false;
        hasVectorHeader = false;
        readingVectors = false;
        atomRow = 0;
    };

    std::string line;
    while (std::getline(file, line)) {
        const auto text = Trim(line);
        if (text.starts_with("STANDARD THERMODYNAMIC QUANTITIES") ||
            text.find("Thank you very much for using Q-Chem.") != std::string_view::npos) break;

        constexpr std::string_view modeLabel = "Mode:";
        constexpr std::string_view frequencyLabel = "Frequency:";
        constexpr std::string_view intensityLabel = "IR Intens:";
        if (text.starts_with(modeLabel)) {
            finishBlock();
            std::istringstream fields{std::string(text.substr(modeLabel.size()))};
            int previous = modes.empty() ? -1 : modes.back().number;
            while (!(fields >> std::ws).eof()) {
                int number;
                if (!(fields >> number) || number <= previous) {
                    block.clear();
                    break;
                }
                block.push_back({number, 0.0, std::nullopt, {}});
                previous = number;
            }
        } else if (block.empty()) {
            continue;
        } else if (text.starts_with(frequencyLabel)) {
            const auto values = ReadModeValues(text.substr(frequencyLabel.size()), block.size());
            hasFrequencies = !values.empty();
            for (std::size_t i = 0; i < values.size(); ++i) block[i].frequency = values[i];
        } else if (text.starts_with(intensityLabel)) {
            const auto values = ReadModeValues(text.substr(intensityLabel.size()), block.size());
            for (std::size_t i = 0; i < values.size(); ++i) {
                if (values[i] >= 0.0) block[i].irIntensity = values[i];
            }
        } else if (readingVectors) {
            if (ReadModeVectorRow(text, atoms[atomRow], block)) ++atomRow;
            else readingVectors = false;
            if (atomRow == atoms.size()) readingVectors = false;
        } else if (!hasVectorHeader && text.starts_with('X') && IsModeVectorHeader(text, block.size())) {
            hasVectorHeader = true;
            readingVectors = true;
        }
    }
    finishBlock();
    return modes;
}

bool ReadNonblankLine(std::istream& file, std::string& line) {
    while (std::getline(file, line)) {
        if (!Trim(line).empty()) return true;
    }
    return false;
}

void NormalizeExponents(std::string& line) {
    std::ranges::replace(line, 'D', 'E');
    std::ranges::replace(line, 'd', 'e');
}

std::vector<GaussianShell> ReadBasis(std::istream& file, std::span<const Atom> atoms) {
    std::string line;
    if (!ReadNonblankLine(file, line)) return {};
    if (Trim(line).find_first_not_of('-') == std::string_view::npos && !ReadNonblankLine(file, line)) return {};
    if (Trim(line) != "$basis") return {};

    std::vector<GaussianShell> shells;
    for (std::size_t atomIndex = 0; atomIndex < atoms.size(); ++atomIndex) {
        if (!ReadNonblankLine(file, line)) return {};
        std::istringstream center{line};
        std::string symbol;
        std::size_t index;
        if (!(center >> symbol >> index) || symbol != atoms[atomIndex].type ||
            (index != 0 && index != atomIndex + 1) || !(center >> std::ws).eof()) return {};

        const auto firstShell = shells.size();
        while (ReadNonblankLine(file, line) && Trim(line) != "****") {
            std::istringstream header{line};
            std::string shellType;
            int primitiveCount;
            double scale = 1.0;
            if (!(header >> shellType >> primitiveCount) || primitiveCount < 1) return {};
            if (!(header >> std::ws).eof() &&
                (!(header >> scale) || scale != 1.0 || !(header >> std::ws).eof())) return {};

            const auto angularMomentum = std::string_view{"SPD"}.find(shellType);
            if (shellType.size() != 1 || angularMomentum == std::string_view::npos) return {};
            GaussianShell shell{atomIndex, static_cast<int>(angularMomentum), {}};
            for (int primitiveIndex = 0; primitiveIndex < primitiveCount; ++primitiveIndex) {
                if (!ReadNonblankLine(file, line)) return {};
                NormalizeExponents(line);
                std::istringstream primitiveLine{line};
                GaussianPrimitive primitive{};
                if (!(primitiveLine >> primitive.exponent >> primitive.contraction) ||
                    !std::isfinite(primitive.exponent) || primitive.exponent <= 0.0 ||
                    !std::isfinite(primitive.contraction) || !(primitiveLine >> std::ws).eof()) return {};
                shell.primitives.push_back(primitive);
            }
            shells.push_back(std::move(shell));
        }
        if (!file || shells.size() == firstShell) return {};
    }
    if (!ReadNonblankLine(file, line) || Trim(line) != "$end") return {};
    return shells;
}

std::vector<std::size_t> CoefficientRows(std::span<const GaussianShell> shells) {
    // Q-Chem prints (x,y,z) and (xy,yz,z²,xz,x²-y²). The sampler expects
    // (z,x,y) and (z²,xz,yz,x²-y²,xy), with the same real-harmonic signs.
    constexpr std::array<std::size_t, 9> indices{0, 1, 2, 0, 4, 2, 0, 1, 3};
    std::vector<std::size_t> rows;
    for (const auto& shell : shells) {
        const auto offset = rows.size();
        const int l = shell.angularMomentum;
        for (int component = 0; component < 2 * l + 1; ++component)
            rows.push_back(offset + indices[l * l + component]);
    }
    return rows;
}

template <typename StoreValue>
bool ReadIndexedMatrix(std::istream& file, std::size_t rowCount, std::size_t columnCount, StoreValue store) {
    std::string line;
    std::istringstream fields;
    for (std::size_t firstColumn = 0; firstColumn < columnCount;) {
        if (!ReadNonblankLine(file, line)) return false;
        fields.clear();
        fields.str(line);
        std::size_t lastColumn = firstColumn;
        while (!(fields >> std::ws).eof()) {
            std::size_t column;
            if (!(fields >> column) || column != lastColumn + 1 || column > columnCount) return false;
            lastColumn = column;
        }
        if (lastColumn == firstColumn) return false;

        for (std::size_t row = 0; row < rowCount; ++row) {
            if (!ReadNonblankLine(file, line)) return false;
            NormalizeExponents(line);
            fields.clear();
            fields.str(line);
            std::size_t rowNumber;
            if (!(fields >> rowNumber) || rowNumber != row + 1) return false;
            for (std::size_t column = firstColumn; column < lastColumn; ++column) {
                double value;
                if (!(fields >> value) || !std::isfinite(value) || !store(row, column, value)) return false;
            }
            if (!(fields >> std::ws).eof()) return false;
        }
        firstColumn = lastColumn;
    }
    return true;
}

class QchemOrbitals {
public:
    void ReadLine(std::istream& file, std::string_view text, std::span<const Atom> atoms);
    std::vector<MolecularOrbital> Occupations() const;
    std::optional<MolecularWavefunction> TakeWavefunction(std::span<const MolecularOrbital> levels);

private:
    void ReadSummaryLine(std::string_view text);
    bool UsesSharedOrbitals() const;

    struct SummaryLevel {
        double energy;
        bool occupied;
    };

    std::vector<GaussianShell> shells;
    std::vector<std::size_t> coefficientRows;
    std::size_t basisFunctionCount = 0;
    std::array<std::vector<double>, 2> eigenvalues;
    std::array<std::vector<OrbitalWavefunction>, 2> orbitals;
    std::array<int, 2> electrons{-1, -1};
    std::array<std::vector<SummaryLevel>, 2> summary;
    std::size_t summarySpin = 0;
    std::optional<bool> summaryOccupied;
    bool readingSummary = false;
    bool basisMatches = false;
    bool restricted = false;
    bool betaPrinted = false;
};

void QchemOrbitals::ReadLine(std::istream& file, std::string_view text, std::span<const Atom> atoms) {
    constexpr std::string_view countLabel = "There are ";
    if (text.starts_with(countLabel)) {
        std::istringstream fields{std::string(text.substr(countLabel.size()))};
        int first, second;
        std::string kind, conjunction, detail;
        if (!(fields >> first >> kind >> conjunction >> second >> detail) ||
            first < 0 || second < 0 || conjunction != "and") return;
        if (kind == "alpha" && detail == "beta") {
            electrons = {first, second};
        } else if (kind == "shells" && detail == "basis") {
            basisFunctionCount = static_cast<std::size_t>(second);
            basisMatches = !shells.empty() && static_cast<std::size_t>(first) == shells.size() &&
                           basisFunctionCount == coefficientRows.size();
        }
    } else if (text == "Basis set in general basis input format:") {
        shells = ReadBasis(file, atoms);
        coefficientRows = CoefficientRows(shells);
        basisFunctionCount = 0;
        basisMatches = false;
        eigenvalues = {};
        orbitals = {};
        betaPrinted = false;
    } else if (text.starts_with("A restricted SCF calculation") || text.starts_with("A restricted open-shell SCF")) {
        restricted = true;
    } else if (text.starts_with("An unrestricted SCF calculation")) {
        restricted = false;
    } else if (text == "Orbital Energies (a.u.)") {
        summary = {};
        summarySpin = 0;
        summaryOccupied.reset();
        readingSummary = true;
    } else if (basisFunctionCount > 0 &&
               (text == "Final Alpha MO Eigenvalues" || text == "Final Beta MO Eigenvalues")) {
        const bool beta = text == "Final Beta MO Eigenvalues";
        betaPrinted |= beta;
        eigenvalues[beta].resize(basisFunctionCount);
        if (!ReadIndexedMatrix(file, 1, basisFunctionCount, [&](std::size_t, std::size_t column, double value) {
                eigenvalues[beta][column] = value;
                return true;
            })) eigenvalues[beta].clear();
    } else if (basisMatches && (text == "Final Alpha MO Coefficients" || text == "Final Beta MO Coefficients")) {
        const bool beta = text == "Final Beta MO Coefficients";
        betaPrinted |= beta;
        orbitals[beta].clear();
        const auto count = coefficientRows.size();
        if (eigenvalues[beta].size() != count) return;

        auto& channel = orbitals[beta];
        channel.reserve(count);
        for (std::size_t column = 0; column < count; ++column) {
            channel.push_back({static_cast<int>(column + 1), beta ? OrbitalSpin::Beta : OrbitalSpin::Alpha,
                               0.0, 0.0, std::vector<float>(count)});
        }
        if (!ReadIndexedMatrix(file, count, count, [&](std::size_t row, std::size_t column, double value) {
                if (std::abs(value) > std::numeric_limits<float>::max()) return false;
                channel[column].coefficients[coefficientRows[row]] = static_cast<float>(value);
                return true;
            })) channel.clear();
    } else if (readingSummary) {
        ReadSummaryLine(text);
    }
}

void QchemOrbitals::ReadSummaryLine(std::string_view text) {
    if (text.empty()) return;
    if (text.find_first_not_of('-') == std::string_view::npos) {
        summaryOccupied.reset();
        return;
    }
    if (text == "Alpha MOs" || text == "Beta MOs") {
        summarySpin = text == "Beta MOs";
        summaryOccupied.reset();
    } else if (text == "-- Occupied --" || text == "-- Virtual --") {
        summaryOccupied = text == "-- Occupied --";
    } else if (summaryOccupied.has_value()) {
        std::string line(text);
        NormalizeExponents(line);
        std::istringstream fields{line};
        auto& levels = summary[summarySpin];
        const auto previousCount = levels.size();
        while (!(fields >> std::ws).eof()) {
            double energy;
            if (!(fields >> energy) || !std::isfinite(energy)) {
                levels.resize(previousCount);
                readingSummary = false;
                return;
            }
            levels.push_back({energy, *summaryOccupied});
        }
    } else {
        readingSummary = false;
    }
}

bool QchemOrbitals::UsesSharedOrbitals() const {
    return restricted && !betaPrinted && summary[1].empty();
}

std::vector<MolecularOrbital> QchemOrbitals::Occupations() const {
    constexpr double HartreeToEv = 27.211386245988;
    const bool shared = UsesSharedOrbitals();
    std::vector<MolecularOrbital> result;
    for (std::size_t spin = 0; spin < electrons.size(); ++spin) {
        const auto source = shared ? 0 : spin;
        const auto& detailed = eigenvalues[source];
        const auto& tabulated = summary[source];
        const auto count = std::max(detailed.size(), tabulated.size());
        for (std::size_t i = result.size(); i < count; ++i)
            result.push_back({static_cast<int>(i + 1), {}, {}});
        for (std::size_t i = 0; i < count; ++i) {
            const double energy = i < detailed.size() ? detailed[i] : tabulated[i].energy;
            std::optional<double> occupation;
            if (i < tabulated.size() && (source == spin || electrons[0] == electrons[1])) {
                occupation = tabulated[i].occupied ? 1.0 : 0.0;
            } else if (electrons[spin] >= 0 && static_cast<std::size_t>(electrons[spin]) <= count) {
                occupation = i < static_cast<std::size_t>(electrons[spin]) ? 1.0 : 0.0;
            }
            auto& level = spin == 0 ? result[i].alpha : result[i].beta;
            level = SpinOrbital{energy, energy * HartreeToEv, occupation};
        }
    }
    return result;
}

std::optional<MolecularWavefunction> QchemOrbitals::TakeWavefunction(std::span<const MolecularOrbital> levels) {
    if (!basisMatches || orbitals[0].empty() || (betaPrinted && orbitals[1].empty())) return std::nullopt;

    const bool shared = UsesSharedOrbitals();
    for (std::size_t spin = 0; spin < orbitals.size(); ++spin) {
        if (orbitals[spin].size() > levels.size()) return std::nullopt;
        for (std::size_t i = 0; i < orbitals[spin].size(); ++i) {
            auto& orbital = orbitals[spin][i];
            const auto& level = spin == 0 ? levels[i].alpha : levels[i].beta;
            if (!level || !level->occupation) return std::nullopt;
            orbital.energyHartree = level->energyHartree;
            orbital.occupation = *level->occupation;
            if (shared) {
                const auto& beta = levels[i].beta;
                if (!beta || !beta->occupation) return std::nullopt;
                orbital.spin = OrbitalSpin::Shared;
                orbital.occupation += *beta->occupation;
            }
        }
    }
    auto& alpha = orbitals[0];
    for (auto& orbital : orbitals[1]) alpha.push_back(std::move(orbital));
    return MolecularWavefunction{std::move(shells), std::move(alpha)};
}
}

bool IsQchemOutputBanner(std::string_view line) {
    return Trim(line) == "Welcome to Q-Chem";
}

std::optional<ParsedMolecule> ParseQchemOutput(std::istream& file) {
    std::string line;
    while (std::getline(file, line)) {
        if (IsQchemOutputBanner(line)) return ParseQchemOutputAfterBanner(file);
    }
    return std::nullopt;
}

std::optional<ParsedMolecule> ParseQchemOutputAfterBanner(std::istream& file) {
    constexpr std::string_view versionLabel = "Q-Chem ";
    constexpr std::string_view coordinatesLabel = "Standard Nuclear Orientation (Angstroms)";
    constexpr std::string_view totalEnergyLabel = "Total energy =";
    constexpr std::string_view basisEnergyLabel = "Total energy in the final basis set =";
    constexpr std::string_view stepEnergyLabel = "Energy is ";
    constexpr std::string_view finalEnergyLabel = "Final energy is ";
    constexpr std::string_view rmsGradientLabel = "RMS gradient";
    ParsedMolecule result{MoleculeFileType::QchemOutput, {}, {}, {}};
    auto& frames = result.trajectory.frames;
    MoleculeFrame frame;
    std::optional<double> finalEnergy;
    ExcitationSpectrum excitationSpectrum;
    QchemOrbitals printedOrbitals;
    bool converged = false;
    bool readFinalOrientation = false;

    const auto hasSameAtoms = [&frames](const std::vector<Atom>& atoms) {
        return frames.empty() || std::ranges::equal(frames.front().atoms, atoms, {}, &Atom::type, &Atom::type);
    };
    const auto finishFrame = [&] {
        if (!frame.atoms.empty() && hasSameAtoms(frame.atoms)) frames.push_back(std::move(frame));
        frame = {};
    };

    std::string line;
    while (std::getline(file, line)) {
        const auto text = Trim(line);
        if (text.find("Thank you very much for using Q-Chem.") != std::string_view::npos) break;

        if (!frame.atoms.empty() || (converged && !frames.empty())) excitationSpectrum.ReadLine(text);
        if (!frame.atoms.empty()) printedOrbitals.ReadLine(file, text, frame.atoms);
        else if (converged && !frames.empty()) printedOrbitals.ReadLine(file, text, frames.back().atoms);
        if (result.version.empty() && text.starts_with(versionLabel)) {
            const auto version = Trim(text.substr(versionLabel.size()));
            if (!version.empty() && version.front() >= '0' && version.front() <= '9')
                result.version = version.substr(0, version.find_first_of(" \t"));
        } else if (text.starts_with("OPTIMIZATION CYCLE:")) {
            finishFrame();
            excitationSpectrum = {};
            printedOrbitals = {};
        } else if (Trim(text, "* \t") == "OPTIMIZATION CONVERGED") {
            finishFrame();
            converged = true;
            excitationSpectrum = {};
        } else if (text == coordinatesLabel) {
            auto atoms = ReadCoordinates(file);
            if (converged) {
                // Q-Chem reprints the final orientation after the convergence banner.
                if (!readFinalOrientation && !atoms.empty() && hasSameAtoms(atoms)) {
                    const bool repeatsLastFrame = !frames.empty() &&
                        std::ranges::equal(frames.back().atoms, atoms, [](const Atom& a, const Atom& b) {
                            return a.x == b.x && a.y == b.y && a.z == b.z;
                        });
                    if (!repeatsLastFrame) {
                        frames.push_back({std::move(atoms), finalEnergy});
                        finalEnergy.reset();
                        printedOrbitals = {};
                    }
                    readFinalOrientation = true;
                }
            } else if (!frame.energyHartree && !frame.rmsGradientHartreePerBohr) {
                // Before the first evaluation, the driver may print the starting coordinates twice.
                frame.atoms = std::move(atoms);
            }
        } else if (text.starts_with(finalEnergyLabel)) {
            finalEnergy = ReadNumber(text.substr(finalEnergyLabel.size()));
        } else if (Trim(text, "* \t") == "VIBRATIONAL ANALYSIS") {
            if (!frame.atoms.empty() && hasSameAtoms(frame.atoms)) finishFrame();
            else if (!converged || frames.empty()) continue;

            result.analysis.vibrationalModes = ReadVibrationalModes(file, frames.back().atoms);
            if (!result.analysis.vibrationalModes.empty()) result.analysis.geometry = frames.back();
            break;
        } else if (!frame.atoms.empty()) {
            if (text.starts_with(rmsGradientLabel)) {
                const auto value = Trim(text.substr(rmsGradientLabel.size()));
                if (value.starts_with('=')) {
                    if (const auto gradient = ReadNumber(value.substr(1)); gradient && *gradient >= 0.0)
                        frame.rmsGradientHartreePerBohr = gradient;
                }
            } else if (text.starts_with(stepEnergyLabel)) {
                if (const auto energy = ReadNumber(text.substr(stepEnergyLabel.size()))) frame.energyHartree = energy;
            } else if (!frame.energyHartree && text.starts_with(totalEnergyLabel)) {
                frame.energyHartree = ReadNumber(text.substr(totalEnergyLabel.size()));
            } else if (!frame.energyHartree && text.starts_with(basisEnergyLabel)) {
                frame.energyHartree = ReadNumber(text.substr(basisEnergyLabel.size()));
            }
        }
    }

    finishFrame();
    if (frames.empty()) return std::nullopt;
    if (converged && finalEnergy) {
        frames.back().energyHartree = finalEnergy;
        if (result.analysis.geometry) result.analysis.geometry->energyHartree = finalEnergy;
    }
    result.analysis.absorptionTransitions = excitationSpectrum.TakeTransitions();
    result.analysis.orbitals = printedOrbitals.Occupations();
    result.analysis.wavefunction = printedOrbitals.TakeWavefunction(result.analysis.orbitals);
    if ((!result.analysis.absorptionTransitions.empty() || !result.analysis.orbitals.empty() ||
         result.analysis.wavefunction) && !result.analysis.geometry)
        result.analysis.geometry = frames.back();
    return result;
}
