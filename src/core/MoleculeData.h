#pragma once

#include <array>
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

struct MoleculeFrame {
    std::vector<Atom> atoms;
    std::optional<double> energyHartree;
};

struct MoleculeTrajectory {
    std::vector<MoleculeFrame> frames;
};

enum class MoleculeFileType { Unknown, Xyz, OrcaOutput, Cube };

struct VibrationalMode {
    int number;
    double frequency;
    std::optional<double> irIntensity;
    std::vector<std::array<float, 3>> displacements;
};

struct SpinOrbital {
    double energyHartree;
    double energyEv;
    std::optional<double> occupation;
};

struct MolecularOrbital {
    int number;
    std::optional<SpinOrbital> alpha;
    std::optional<SpinOrbital> beta;
};

struct MoleculeAnalysis {
    std::optional<MoleculeFrame> geometry;
    std::vector<VibrationalMode> vibrationalModes;
    std::vector<MolecularOrbital> orbitals;
};

struct CubeGrid {
    std::array<int, 3> dimensions{};
    Position3 origin{};
    std::array<Position3, 3> axes{};
    std::vector<float> values;
    std::string orbitalLabel;
};

struct ParsedMolecule {
    MoleculeFileType type;
    MoleculeTrajectory trajectory;
    std::string version;
    MoleculeAnalysis analysis;
    std::optional<CubeGrid> cube;
};
