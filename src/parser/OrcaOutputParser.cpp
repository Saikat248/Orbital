#include "OrcaOutputParser.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <map>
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
    OrbitalEnergies orbitals;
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
            orbitals.Reset();
            if (!hasOptimizationCycles) result.trajectory = {};
            hasOptimizationCycles = true;
            stationaryPoint = false;
            awaitingCoordinates = true;
            result.analysis.geometry.reset();
        } else if (heading == "FINAL ENERGY EVALUATION AT THE STATIONARY POINT") {
            referenceGeometry = nullptr;
            spectrum.Reset();
            orbitals.Reset();
            stationaryPoint = true;
            awaitingCoordinates = true;
            result.analysis.geometry.reset();
        } else if (text == "CARTESIAN COORDINATES (ANGSTROEM)" &&
                   ((!hasOptimizationCycles && !stationaryPoint) || awaitingCoordinates)) {
            awaitingCoordinates = false;
            referenceGeometry = nullptr;
            spectrum.Reset();
            orbitals.Reset();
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
        }
        orbitals.ReadLine(text);
    }

    if (result.trajectory.frames.empty()) return std::nullopt;
    if (referenceGeometry) {
        result.analysis.vibrationalModes = spectrum.TakeModes();
        result.analysis.orbitals = orbitals.TakeOrbitals();
        if (!result.analysis.geometry && (!result.analysis.vibrationalModes.empty() || !result.analysis.orbitals.empty())) {
            result.analysis.geometry = *referenceGeometry;
        }
    }
    return result;
}
