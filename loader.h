#pragma once

#include <optional>
#include <string>
#include <vector>

struct Position3 {
    float x, y, z;
};

struct Atom {
    std::string type;
    float x, y, z;
};

struct Bond {
    int atom1;
    int atom2;
    float distance;
};

struct XYZTrajectory {
    std::vector<std::vector<Atom>> frames;
    std::vector<std::optional<double>> energies;
};

std::vector<Atom> loadXYZ(const std::string& filename);
XYZTrajectory loadXYZTrajectory(const std::string& filename);
Position3 CenterOfMolecule(const std::vector<Atom>& atoms);
float CalculateDistance(const Atom& a, const Atom& b);
float CalculateBondAngle(const Atom& a, const Atom& b, const Atom& c);
void CalculateBonds(const std::vector<Atom>& atoms, std::vector<Bond>& bonds, float tolerance);
float CalculateDihedralAngle(const Atom& a, const Atom& b, const Atom& c, const Atom& d);
