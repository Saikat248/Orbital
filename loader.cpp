#include "loader.h"
#include "element_radii.h"

#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <numbers>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {
Position3 Subtract(Position3 a, Position3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

float Dot(Position3 a, Position3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Position3 Cross(Position3 a, Position3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

Position3 Normalize(Position3 value) {
    const float length = std::sqrt(Dot(value, value));
    return length == 0.0f ? value : Position3{value.x / length, value.y / length, value.z / length};
}
}

// Function to load atoms from XYZ file
std::vector<Atom> loadXYZ(const std::string& filename) {
    std::vector<Atom> atoms;
    std::ifstream file(filename);
    if (file.is_open()) {
        int numAtoms = 0;
        std::string comment;

        file >> numAtoms;     // Number of atoms
        std::getline(file, comment); // Skip to the end of the line
        std::getline(file, comment); // Skip the comment line

        for (int i = 0; i < numAtoms; i++) {
            Atom atom{};
            if (!(file >> atom.type >> atom.x >> atom.y >> atom.z)) break;
            atoms.push_back(atom);
        }
        file.close();
    } else {
        std::cerr << "Error: Could not open the file " << filename << std::endl;
    }
    return atoms;
}


XYZTrajectory loadXYZTrajectory(const std::string& filename) {
    XYZTrajectory trajectory;
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "Error: Could not open the file " << filename << std::endl;
        return trajectory;
    }

    static const std::regex energyPattern(R"(E\s+(-?\d+\.\d+))");
    std::string line;
    while (std::getline(file, line)) {
        if (line.find_first_not_of(" \t\r") == std::string::npos) continue;
        int numAtoms = 0;
        std::istringstream countField(line);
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
        for (int i = 0; i < numAtoms; ++i) {
            Atom atom{};
            if (!std::getline(file, line)) return {};
            atomFields.clear();
            atomFields.str(line);
            if (!(atomFields >> atom.type >> atom.x >> atom.y >> atom.z) ||
                !std::isfinite(atom.x) || !std::isfinite(atom.y) || !std::isfinite(atom.z)) return {};
            atoms.push_back(atom);
        }

        // Store frame and energy
        trajectory.frames.push_back(std::move(atoms));
        trajectory.energies.push_back(energy);
    }

    return trajectory;
}

Position3 CenterOfMolecule(const std::vector<Atom>& atoms) {
    Position3 center = {0.0f, 0.0f, 0.0f};
    if (atoms.empty()) return center;
    for (const Atom& atom : atoms) {
        center.x += atom.x;
        center.y += atom.y;
        center.z += atom.z;
    }
    center.x /= atoms.size();
    center.y /= atoms.size();
    center.z /= atoms.size();

    return center;
}

float CalculateDistance(const Atom& a, const Atom& b) {
    return std::sqrt((a.x - b.x) * (a.x - b.x) +
                 (a.y - b.y) * (a.y - b.y) +
                 (a.z - b.z) * (a.z - b.z));
}

float CalculateBondAngle(const Atom& a, const Atom& b, const Atom& c) {
    const Position3 first = Subtract({a.x, a.y, a.z}, {b.x, b.y, b.z});
    const Position3 second = Subtract({c.x, c.y, c.z}, {b.x, b.y, b.z});
    if (Dot(first, first) == 0.0f || Dot(second, second) == 0.0f) {
        return std::numeric_limits<float>::quiet_NaN();
    }
    const auto cross = Cross(first, second);
    return std::atan2(std::sqrt(Dot(cross, cross)), Dot(first, second)) * (180.0f / std::numbers::pi_v<float>);
}

void CalculateBonds(const std::vector<Atom>& atoms, std::vector<Bond>& bonds, float tolerance) {
    bonds.clear();
    std::vector<float> radii;
    radii.reserve(atoms.size());
    for (const Atom& atom : atoms) {
        radii.push_back(getAtomicRadius(atom.type) * 40.0f / 100.0f); // pm to angstroms
    }
    for (size_t i = 0; i < atoms.size(); ++i) {
        for (size_t j = i + 1; j < atoms.size(); ++j) {
            const float d = CalculateDistance(atoms[i], atoms[j]);
            const float max_bond_length = radii[i] + radii[j] + tolerance;

            if (d <= max_bond_length) {
                bonds.push_back({static_cast<int>(i), static_cast<int>(j), d});
            }
        }
    }
}


float CalculateDihedralAngle(const Atom& A, const Atom& B, const Atom& C, const Atom& D) {
    Position3 p1 = { A.x, A.y, A.z };
    Position3 p2 = { B.x, B.y, B.z };
    Position3 p3 = { C.x, C.y, C.z };
    Position3 p4 = { D.x, D.y, D.z };

    // Vectors between points
    Position3 b1 = Subtract(p2, p1);
    Position3 b2 = Subtract(p3, p2);
    Position3 b3 = Subtract(p4, p3);

    // Normalize b2 for projection
    Position3 b2n = Normalize(b2);

    // Normals to the planes
    Position3 n1 = Cross(b1, b2);
    Position3 n2 = Cross(b2, b3);
    if (Dot(n1, n1) == 0.0f || Dot(n2, n2) == 0.0f) {
        return std::numeric_limits<float>::quiet_NaN();
    }

    // Orthogonal vector to n1 in the plane of n1 and b2
    Position3 m1 = Cross(n1, b2n);

    // Dihedral angle (signed)
    float x = Dot(n1, n2);
    float y = Dot(m1, n2);
    float angle = std::atan2(y, x);  // Radians

    return angle * (180.0f / std::numbers::pi_v<float>);  // Convert to degrees
}
