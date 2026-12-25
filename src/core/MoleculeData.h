#pragma once

#include <array>
#include <cstddef>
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
    std::optional<double> rmsGradientHartreePerBohr;
};

struct MoleculeTrajectory {
    std::vector<MoleculeFrame> frames;
};

enum class MoleculeFileType { Unknown, Xyz, OrcaOutput, Cube, QchemOutput, Wfn };

struct VibrationalMode {
    int number;
    double frequency;
    std::optional<double> irIntensity;
    std::vector<std::array<float, 3>> displacements;
};

struct AbsorptionTransition {
    std::string label;
    double energyEv;
    double oscillatorStrength;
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

struct GaussianPrimitive {
    double exponent;
    double contraction;
};

struct GaussianShell {
    std::size_t atomIndex;
    int angularMomentum;
    std::vector<GaussianPrimitive> primitives;
};

enum class OrbitalSpin { Shared, Alpha, Beta };

struct OrbitalWavefunction {
    int number;
    OrbitalSpin spin;
    double energyHartree;
    double occupation;
    std::vector<float> coefficients;
};

struct MolecularWavefunction {
    std::vector<GaussianShell> shells;
    std::vector<OrbitalWavefunction> orbitals;
};

struct CartesianGaussianPrimitive {
    std::size_t center;
    std::array<int, 3> powers;
    double exponent;
};

struct CartesianGaussianOrbital {
    double occupation;
    std::vector<double> coefficients;
};

struct CartesianGaussianWavefunction {
    std::vector<std::array<double, 3>> centersBohr;
    std::vector<CartesianGaussianPrimitive> primitives;
    std::vector<CartesianGaussianOrbital> orbitals;
};

struct MoleculeAnalysis {
    std::optional<MoleculeFrame> geometry;
    std::vector<VibrationalMode> vibrationalModes;
    std::vector<MolecularOrbital> orbitals;
    std::optional<MolecularWavefunction> wavefunction;
    std::vector<AbsorptionTransition> absorptionTransitions;
    std::optional<CartesianGaussianWavefunction> cartesianWavefunction;
};

enum class CubeFieldType { Unknown, ElectronDensity, MolecularOrbital, Other };

struct CubeGrid {
    std::array<int, 3> dimensions{};
    Position3 origin{};
    std::array<Position3, 3> axes{};
    std::vector<float> values;
    std::string orbitalLabel;
    CubeFieldType fieldType = CubeFieldType::Unknown;
};

struct ParsedMolecule {
    MoleculeFileType type;
    MoleculeTrajectory trajectory;
    std::string version;
    MoleculeAnalysis analysis;
    std::optional<CubeGrid> cube;
};
