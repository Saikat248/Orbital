#include "XyzParser.h"

#include <cmath>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {
MoleculeTrajectory ReadTrajectory(std::istream& file) {
    MoleculeTrajectory trajectory;
    static const std::regex energyPattern(R"(E\s+(-?\d+\.\d+))");
    std::string line;
    while (std::getline(file, line)) {
        if (line.find_first_not_of(" \t\r") == std::string::npos) continue;
        int numAtoms = 0;
        std::istringstream countField(line);
        countField.imbue(file.getloc());
        if (!(countField >> numAtoms) || numAtoms <= 0 || !(countField >> std::ws).eof()) return {};

        // Read comment line and extract energy
        if (!std::getline(file, line)) return {};
        std::optional<double> energy;
        std::smatch match;
        if (std::regex_search(line, match, energyPattern)) {
            try {
                energy = std::stod(match[1]);
            } catch (const std::out_of_range&) {
                // The coordinates are still usable when the comment's energy is out of range.
            }
        }

        // Read atoms
        std::vector<Atom> atoms;
        std::istringstream atomFields;
        atomFields.imbue(file.getloc());
        for (int i = 0; i < numAtoms; ++i) {
            Atom atom{};
            if (!std::getline(file, line)) return {};
            atomFields.clear();
            atomFields.str(line);
            if (!(atomFields >> atom.type >> atom.x >> atom.y >> atom.z) ||
                !std::isfinite(atom.x) || !std::isfinite(atom.y) || !std::isfinite(atom.z)) return {};
            atoms.push_back(atom);
        }

        trajectory.frames.push_back({std::move(atoms), energy});
    }

    return trajectory;
}
}

std::optional<ParsedMolecule> ParseXyz(std::istream& file) {
    auto trajectory = ReadTrajectory(file);
    if (trajectory.frames.empty()) return std::nullopt;
    return ParsedMolecule{MoleculeFileType::Xyz, std::move(trajectory), {}, {}};
}
