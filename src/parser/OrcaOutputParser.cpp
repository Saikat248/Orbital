#include "OrcaOutputParser.h"

#include "core/AbsorptionSpectrum.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <map>
#include <span>
#include <sstream>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace {
std::string_view Trim(std::string_view line, std::string_view chars = " \t\r") {
    const auto first = line.find_first_not_of(chars);
    if (first == std::string_view::npos) return {};
    return line.substr(first, line.find_last_not_of(chars) - first + 1);
}

bool IsDivider(std::string_view line) {
    return line.size() >= 3 && line.find_first_not_of('-') == std::string_view::npos;
}

bool IsOptimizationCycle(std::string_view heading) {
    constexpr std::string_view label = "GEOMETRY OPTIMIZATION CYCLE";
    if (!heading.starts_with(label)) return false;

    const auto number = Trim(heading.substr(label.size()));
    if (number.empty()) return false;
    int cycle = 0;
    const auto end = number.data() + number.size();
    const auto [ptr, error] = std::from_chars(number.data(), end, cycle);
    return error == std::errc{} && ptr == end && cycle > 0;
}

std::vector<Atom> ReadCoordinates(std::istream& file) {
    std::string line;
    if (!std::getline(file, line) || !IsDivider(Trim(line))) return {};

    std::vector<Atom> atoms;
    std::istringstream fields;
    while (std::getline(file, line)) {
        const auto row = Trim(line);
        if (row.empty() || IsDivider(row)) return atoms;

        Atom atom{};
        fields.clear();
        fields.str(line);
        if (!(fields >> atom.type >> atom.x >> atom.y >> atom.z) || !(fields >> std::ws).eof() ||
            !std::isfinite(atom.x) || !std::isfinite(atom.y) || !std::isfinite(atom.z)) return {};
        atoms.push_back(std::move(atom));
    }
    return {};
}

class VibrationalSpectrum {
public:
    void Reset() {
        normalColumns.clear();
        modes.clear();
        intensities.clear();
        section = Section::None;
    }

    void ReadLine(std::string_view text, std::size_t atomCount) {
        if (text == "VIBRATIONAL FREQUENCIES") {
            DiscardIncompleteBlock();
            modes.clear();
            intensities.clear();
            section = Section::Frequencies;
        } else if (text == "NORMAL MODES" && !modes.empty() && atomCount > 0) {
            DiscardIncompleteBlock();
            normalAtomCount = atomCount;
            section = Section::NormalModes;
        } else if (text.starts_with("IR SPECTRUM") && !modes.empty()) {
            DiscardIncompleteBlock();
            intensities.clear();
            section = Section::IrHeader;
        } else if (section != Section::None && !text.empty() && !IsDivider(text)) {
            if (section == Section::NormalModes) ReadNormalModeLine(text);
            else ReadTableLine(text);
        }
    }

    std::vector<VibrationalMode> TakeModes() {
        DiscardIncompleteBlock();
        for (auto& mode : modes) {
            if (mode.frequency <= 0.0) {
                mode.irIntensity = 0.0;
            } else if (const auto intensity = intensities.find(mode.number); intensity != intensities.end()) {
                mode.irIntensity = intensity->second;
            }
        }
        return std::move(modes);
    }

private:
    enum class Section { None, Frequencies, NormalModes, IrHeader, IrRows };

    void DiscardIncompleteBlock() {
        for (auto* mode : normalColumns) mode->displacements.clear();
        normalColumns.clear();
    }

    void ReadNormalModeLine(std::string_view text) {
        std::istringstream fields{std::string(text)};
        if (normalColumns.empty()) {
            std::vector<VibrationalMode*> columns;
            int number;
            while (fields >> number) {
                const auto mode = std::ranges::find(modes, number, &VibrationalMode::number);
                if (mode == modes.end() || !mode->displacements.empty() ||
                    std::ranges::find(columns, &*mode) != columns.end()) return;
                columns.push_back(&*mode);
            }
            if (!fields.eof() || columns.empty()) return;
            normalColumns = std::move(columns);
            for (auto* mode : normalColumns) mode->displacements.resize(normalAtomCount);
            normalRow = 0;
            return;
        }

        std::size_t row;
        if (!(fields >> row) || row != normalRow) {
            DiscardIncompleteBlock();
            return;
        }
        for (auto* mode : normalColumns) {
            auto& component = mode->displacements[row / 3][row % 3];
            if (!(fields >> component) || !std::isfinite(component)) {
                DiscardIncompleteBlock();
                return;
            }
        }
        if (!(fields >> std::ws).eof()) {
            DiscardIncompleteBlock();
        } else if (++normalRow == normalAtomCount * 3) {
            normalColumns.clear();
        }
    }

    void ReadTableLine(std::string_view text) {
        if ((section == Section::Frequencies && text.starts_with("Scaling factor")) ||
            (section == Section::IrRows && text.starts_with("cm**-1"))) return;

        std::istringstream fields{std::string(text)};
        if (section == Section::IrHeader) {
            std::string column;
            if (fields >> column && column == "Mode") {
                for (int index = 0; fields >> column; ++index) {
                    if (column == "Int") {
                        intensityColumn = index;
                        section = Section::IrRows;
                        return;
                    }
                }
            }
            section = Section::None;
            return;
        }

        int number = 0;
        char colon = '\0';
        if (!(fields >> number >> colon) || number < 0 || colon != ':') {
            section = Section::None;
            return;
        }
        if (section == Section::Frequencies) {
            double frequency = 0.0;
            std::string units;
            if (fields >> frequency >> units && units == "cm**-1" && std::isfinite(frequency)) {
                modes.push_back({number, frequency, std::nullopt, {}});
            }
        } else {
            double intensity = 0.0;
            for (int index = 0; index <= intensityColumn; ++index) {
                if (!(fields >> intensity)) return;
            }
            if (std::isfinite(intensity)) intensities[number] = intensity;
        }
    }

    Section section = Section::None;
    int intensityColumn = 0;
    std::vector<VibrationalMode> modes;
    std::unordered_map<int, double> intensities;
    std::vector<VibrationalMode*> normalColumns;
    std::size_t normalAtomCount = 0;
    std::size_t normalRow = 0;
};

class ElectricDipoleSpectrum {
public:
    void Reset() {
        transitions.clear();
        section = Section::None;
    }

    void ReadLine(std::string_view text) {
        if (text == "ABSORPTION SPECTRUM VIA TRANSITION ELECTRIC DIPOLE MOMENTS") {
            section = Section::Header;
            return;
        }
        if (section == Section::None || IsDivider(text) || text.starts_with('(')) return;
        if (text.empty()) {
            if (section != Section::Header && !transitions.empty()) section = Section::None;
            return;
        }

        std::istringstream fields{std::string(text)};
        if (section == Section::Header) {
            std::string column;
            fields >> column;
            if (column == "State" || column == "Transition") {
                transitions.clear();
                section = column == "State" ? Section::StateRows : Section::TransitionRows;
            } else {
                section = Section::None;
            }
            return;
        }

        AbsorptionTransition transition{};
        double wavenumber = 0.0;
        double wavelength = 0.0;
        if (section == Section::StateRows) {
            int state = 0;
            if (!(fields >> state >> wavenumber >> wavelength >> transition.oscillatorStrength) || state < 1) {
                section = Section::None;
                return;
            }
            transition.label = std::to_string(state);
            transition.energyEv = wavenumber * (PhotonEvNanometers / 1.0e7);
        } else {
            std::string initial, arrow, final;
            if (!(fields >> initial >> arrow >> final >> transition.energyEv >> wavenumber >> wavelength >>
                  transition.oscillatorStrength) || arrow != "->") {
                section = Section::None;
                return;
            }
            transition.label = initial + " -> " + final;
        }
        if (std::isfinite(transition.energyEv) && transition.energyEv > 0.0 &&
            std::isfinite(transition.oscillatorStrength) && transition.oscillatorStrength >= 0.0) {
            transitions.push_back(std::move(transition));
        }
    }

    std::vector<AbsorptionTransition> TakeTransitions() { return std::move(transitions); }

private:
    enum class Section { None, Header, StateRows, TransitionRows };
    Section section = Section::None;
    std::vector<AbsorptionTransition> transitions;
};

class OrbitalEnergies {
public:
    void Reset() {
        orbitals.clear();
        inSection = false;
        readingRows = false;
    }

    void ReadLine(std::string_view text) {
        if (text.starts_with("Hartree-Fock type")) {
            const auto method = text.substr(text.find_last_of(" \t") + 1);
            closedShell = method == "RHF" || method == "RKS";
        } else if (text == "ORBITAL ENERGIES") {
            Reset();
            inSection = true;
            channel = Channel::Shared;
        } else if (inSection && !text.empty() && !IsDivider(text)) {
            ReadSectionLine(text);
        }
    }

    std::vector<MolecularOrbital> TakeOrbitals() {
        std::vector<MolecularOrbital> result;
        result.reserve(orbitals.size());
        for (auto& [number, orbital] : orbitals) result.push_back(std::move(orbital));
        return result;
    }

private:
    enum class Channel { Shared, Alpha, Beta };

    void ReadSectionLine(std::string_view text) {
        if (text == "SPIN UP ORBITALS" || text == "SPIN DOWN ORBITALS") {
            channel = text == "SPIN UP ORBITALS" ? Channel::Alpha : Channel::Beta;
            readingRows = false;
            return;
        }
        std::istringstream fields{std::string(text)};
        if (!readingRows) {
            std::string number, occupation, hartree, ev;
            readingRows = (fields >> number >> occupation >> hartree >> ev) &&
                          number == "NO" && occupation == "OCC" && hartree == "E(Eh)" && ev == "E(eV)";
            inSection = readingRows;
            return;
        }

        int number;
        double occupation, energyHartree, energyEv;
        if (!(fields >> number >> occupation >> energyHartree >> energyEv) || number < 0 ||
            !std::isfinite(occupation) || !std::isfinite(energyHartree) || !std::isfinite(energyEv)) {
            inSection = false;
            readingRows = false;
            return;
        }
        auto& orbital = orbitals.try_emplace(number, MolecularOrbital{number, {}, {}}).first->second;
        if (channel == Channel::Shared) {
            // A total of one electron in a shared open-shell orbital does not identify its spin.
            const auto spinOccupation = closedShell || occupation == 0.0 || occupation == 2.0
                ? std::optional{occupation * 0.5} : std::nullopt;
            orbital.alpha = orbital.beta = SpinOrbital{energyHartree, energyEv, spinOccupation};
        } else {
            auto& spin = channel == Channel::Alpha ? orbital.alpha : orbital.beta;
            spin = SpinOrbital{energyHartree, energyEv, occupation};
        }
    }

    bool closedShell = false;
    bool inSection = false;
    bool readingRows = false;
    Channel channel = Channel::Shared;
    std::map<int, MolecularOrbital> orbitals;
};

bool ReadReal(std::istream& fields, double& value) {
    std::string token;
    if (!(fields >> token)) return false;
    std::ranges::replace(token, 'D', 'E');
    std::ranges::replace(token, 'd', 'e');
    std::istringstream number{std::move(token)};
    return (number >> value) && number.eof() && std::isfinite(value);
}

class PrintedOrbitals {
public:
    void ResetOrbitals() {
        result = {};
        stage = Stage::None;
    }

    void ReadLine(std::string_view line, std::span<const Atom> atoms) {
        const auto text = Trim(line);
        if (text == "BASIS SET INFORMATION" || text == "BASIS SET IN INPUT FORMAT") {
            basis.clear();
            elementShells = nullptr;
            remainingPrimitives = 0;
            readingBasis = text == "BASIS SET IN INPUT FORMAT";
            return;
        }
        if (text.empty() || (IsDivider(text) && stage != Stage::Separator)) return;
        if (text == "MOLECULAR ORBITALS") {
            readingBasis = false;
            ResetOrbitals();
            if (!atoms.empty() && PrepareBasis(atoms)) {
                spin = OrbitalSpin::Shared;
                stage = Stage::Numbers;
            }
        } else if (readingBasis) {
            if (!ReadBasisLine(text)) {
                if (elementShells) basis.clear();
                readingBasis = false;
                elementShells = nullptr;
            }
        } else if (stage != Stage::None) {
            ReadOrbitalLine(text, line);
        }
    }

    std::optional<MolecularWavefunction> TakeWavefunction() {
        if (result.orbitals.empty() || (stage != Stage::None && stage != Stage::Numbers)) return std::nullopt;
        return std::move(result);
    }

private:
    enum class Stage { None, Numbers, Energies, Occupations, Separator, Rows };

    bool ReadBasisLine(std::string_view text) {
        if (text.starts_with('#')) return true;
        std::istringstream fields{std::string(text)};
        if (!elementShells) {
            std::string keyword, element;
            if (!(fields >> keyword >> element) || keyword != "NewGTO" || !(fields >> std::ws).eof()) return false;
            const auto [entry, inserted] = basis.try_emplace(element);
            if (!inserted) {
                basis.clear();
                return false;
            }
            elementShells = &entry->second;
            return true;
        }
        if (remainingPrimitives > 0) {
            auto& shell = elementShells->back();
            std::size_t index;
            GaussianPrimitive primitive{};
            if (!(fields >> index) || index != shell.primitives.size() + 1 ||
                !ReadReal(fields, primitive.exponent) || primitive.exponent <= 0.0 ||
                !ReadReal(fields, primitive.contraction) || !(fields >> std::ws).eof()) return false;
            shell.primitives.push_back(primitive);
            --remainingPrimitives;
            return true;
        }
        if (text == "end;") {
            if (elementShells->empty()) return false;
            elementShells = nullptr;
            return true;
        }
        char symbol;
        int count;
        constexpr std::string_view supportedShells = "SPD";
        if (!(fields >> symbol >> count) || count <= 0 || !(fields >> std::ws).eof()) return false;
        const auto angularMomentum = supportedShells.find(symbol);
        if (angularMomentum == std::string_view::npos) return false;
        elementShells->push_back({0, static_cast<int>(angularMomentum), {}});
        remainingPrimitives = count;
        return true;
    }

    bool PrepareBasis(std::span<const Atom> atoms) {
        if (elementShells) return false;
        static constexpr std::array<std::string_view, 9> components{
            "s", "pz", "px", "py", "dz2", "dxz", "dyz", "dx2y2", "dxy"};
        rows.clear();
        for (std::size_t i = 0; i < atoms.size(); ++i) {
            const auto entry = basis.find(atoms[i].type);
            if (entry == basis.end()) return false;
            std::array<int, 3> shellNumbers{};
            const std::string atomLabel = std::to_string(i) + atoms[i].type;
            for (auto shell : entry->second) {
                shell.atomIndex = i;
                const int l = shell.angularMomentum;
                const std::string number = std::to_string(++shellNumbers[l]);
                for (int m = 0; m < 2 * l + 1; ++m)
                    rows.emplace_back(atomLabel, number + std::string(components[l * l + m]));
                result.shells.push_back(std::move(shell));
            }
        }
        return !rows.empty();
    }

    bool ReadValues(std::istream& fields, std::string_view line) {
        const auto parse = [](std::istream& input, double& value) {
            return ReadReal(input, value) && std::abs(value) <= std::numeric_limits<float>::max();
        };
        values.resize(block.size());
        if (std::ranges::all_of(values, [&](double& value) { return parse(fields, value); }) &&
            (fields >> std::ws).eof()) return true;

        // In ORCA's ten-character columns a negative coefficient can occupy the whole field.
        constexpr std::size_t columnWidth = 10;
        line = line.substr(0, line.find_last_not_of(" \t\r") + 1);
        const std::size_t width = columnWidth * values.size();
        if (line.size() < width) return false;
        const auto prefix = Trim(line.substr(0, line.size() - width));
        if (stage == Stage::Rows) {
            std::istringstream labels{std::string(prefix)};
            std::string atom, component;
            if (!(labels >> atom >> component) || rows[row] != std::pair{atom, component} ||
                !(labels >> std::ws).eof()) return false;
        } else if (!prefix.empty()) return false;
        const auto columns = line.substr(line.size() - width);
        for (std::size_t i = 0; i < values.size(); ++i) {
            std::istringstream column{std::string(columns.substr(i * columnWidth, columnWidth))};
            if (!parse(column, values[i]) || !(column >> std::ws).eof()) return false;
        }
        return true;
    }

    void ReadOrbitalLine(std::string_view text, std::string_view line) {
        std::istringstream fields{std::string(text)};
        if (stage == Stage::Numbers) {
            if (text == "SPIN UP ORBITALS" || text == "SPIN UP") { spin = OrbitalSpin::Alpha; return; }
            if (text == "SPIN DOWN ORBITALS" || text == "SPIN DOWN") { spin = OrbitalSpin::Beta; return; }
            block.clear();
            int number;
            while (fields >> number) {
                if (number < 0 || (!block.empty() && number <= block.back().number) ||
                    (!result.orbitals.empty() && result.orbitals.back().spin == spin &&
                     number <= result.orbitals.back().number)) {
                    ResetOrbitals();
                    return;
                }
                block.push_back({number, spin, 0.0, 0.0, {}});
            }
            stage = !block.empty() && (fields >> std::ws).eof() ? Stage::Energies : Stage::None;
            return;
        }
        if (stage == Stage::Separator && text.find_first_not_of("- \t") == std::string_view::npos) {
            row = 0;
            stage = Stage::Rows;
            return;
        }
        if (stage == Stage::Rows) {
            std::string atom, component;
            if (!(fields >> atom >> component) || rows[row].first != atom || rows[row].second != component) {
                ResetOrbitals();
                return;
            }
        }
        if (stage == Stage::Separator || !ReadValues(fields, line)) {
            ResetOrbitals();
            return;
        }
        for (std::size_t i = 0; i < block.size(); ++i) {
            auto& orbital = block[i];
            const double value = values[i];
            if (stage == Stage::Energies) orbital.energyHartree = value;
            else if (stage == Stage::Occupations) orbital.occupation = value;
            else orbital.coefficients.push_back(static_cast<float>(value));
        }
        if (stage == Stage::Energies) {
            stage = Stage::Occupations;
        } else if (stage == Stage::Occupations) {
            stage = Stage::Separator;
        } else if (++row == rows.size()) {
            for (auto& orbital : block) result.orbitals.push_back(std::move(orbital));
            stage = Stage::Numbers;
        }
    }

    std::map<std::string, std::vector<GaussianShell>> basis;
    std::vector<GaussianShell>* elementShells = nullptr;
    int remainingPrimitives = 0;
    bool readingBasis = false;
    Stage stage = Stage::None;
    OrbitalSpin spin = OrbitalSpin::Shared;
    MolecularWavefunction result;
    std::vector<OrbitalWavefunction> block;
    std::vector<double> values;
    std::vector<std::pair<std::string, std::string>> rows;
    std::size_t row = 0;
};
}

std::optional<ParsedMolecule> ParseOrcaOutput(std::istream& file) {
    constexpr std::string_view versionLabel = "Program Version";
    constexpr std::string_view energyLabel = "FINAL SINGLE POINT ENERGY";
    bool foundBanner = false;
    bool hasOptimizationCycles = false;
    bool awaitingCoordinates = false;
    bool stationaryPoint = false;
    MoleculeFrame* referenceGeometry = nullptr;
    ParsedMolecule result{MoleculeFileType::OrcaOutput, {}, {}, {}};
    VibrationalSpectrum spectrum;
    ElectricDipoleSpectrum absorptionSpectrum;
    OrbitalEnergies orbitals;
    PrintedOrbitals printedOrbitals;
    std::string line;
    while (std::getline(file, line)) {
        const auto text = Trim(line);
        if (!foundBanner) {
            foundBanner = Trim(text, "* \t") == "O   R   C   A";
            continue;
        }
        if (result.version.empty() && text.starts_with(versionLabel)) {
            const auto version = Trim(text.substr(versionLabel.size()));
            result.version = version.substr(0, version.find_first_of(" \t"));
        }
        const auto heading = Trim(text, "* \t");
        if (IsOptimizationCycle(heading)) {
            referenceGeometry = nullptr;
            spectrum.Reset();
            absorptionSpectrum.Reset();
            orbitals.Reset();
            printedOrbitals.ResetOrbitals();
            if (!hasOptimizationCycles) result.trajectory = {};
            hasOptimizationCycles = true;
            stationaryPoint = false;
            awaitingCoordinates = true;
            result.analysis.geometry.reset();
        } else if (heading == "FINAL ENERGY EVALUATION AT THE STATIONARY POINT") {
            referenceGeometry = nullptr;
            spectrum.Reset();
            absorptionSpectrum.Reset();
            orbitals.Reset();
            printedOrbitals.ResetOrbitals();
            stationaryPoint = true;
            awaitingCoordinates = true;
            result.analysis.geometry.reset();
        } else if (text == "CARTESIAN COORDINATES (ANGSTROEM)" &&
                   ((!hasOptimizationCycles && !stationaryPoint) || awaitingCoordinates)) {
            awaitingCoordinates = false;
            referenceGeometry = nullptr;
            spectrum.Reset();
            absorptionSpectrum.Reset();
            orbitals.Reset();
            printedOrbitals.ResetOrbitals();
            auto atoms = ReadCoordinates(file);
            if (!atoms.empty()) {
                MoleculeFrame frame{std::move(atoms), std::nullopt};
                if (stationaryPoint) {
                    referenceGeometry = &result.analysis.geometry.emplace(std::move(frame));
                } else {
                    referenceGeometry = &result.trajectory.frames.emplace_back(std::move(frame));
                }
            }
        } else if (referenceGeometry && !referenceGeometry->energyHartree && text.starts_with(energyLabel)) {
            std::istringstream fields{std::string(text.substr(energyLabel.size()))};
            double energy = 0.0;
            if (fields >> energy && std::isfinite(energy)) {
                referenceGeometry->energyHartree = energy;
            }
        }
        if (referenceGeometry) {
            spectrum.ReadLine(text, referenceGeometry->atoms.size());
            absorptionSpectrum.ReadLine(text);
        }
        orbitals.ReadLine(text);
        printedOrbitals.ReadLine(line, referenceGeometry ? std::span<const Atom>(referenceGeometry->atoms) :
                                                          std::span<const Atom>{});
    }

    if (result.trajectory.frames.empty()) return std::nullopt;
    if (referenceGeometry) {
        result.analysis.vibrationalModes = spectrum.TakeModes();
        result.analysis.orbitals = orbitals.TakeOrbitals();
        result.analysis.wavefunction = printedOrbitals.TakeWavefunction();
        result.analysis.absorptionTransitions = absorptionSpectrum.TakeTransitions();
        if (!result.analysis.geometry && (!result.analysis.vibrationalModes.empty() || !result.analysis.orbitals.empty() ||
                                         result.analysis.wavefunction || !result.analysis.absorptionTransitions.empty())) {
            result.analysis.geometry = *referenceGeometry;
        }
    }
    return result;
}
