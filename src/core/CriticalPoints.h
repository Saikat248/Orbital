#pragma once

#include "DensityField.h"

#include <chrono>
#include <span>
#include <utility>

enum class CriticalPointType { Maximum, Bond, Ring, Minimum };

struct CriticalPoint {
    Position3 position;
    double density;
    CriticalPointType type;
};

// Searches the interior of the interpolated field. Positions are in Å and
// densities retain the units of the input samples.
std::optional<std::vector<CriticalPoint>> FindDensityCriticalPoints(const CubeGrid& grid);

// Evaluates a molecular Gaussian wavefunction in bohr. Results use Å and e/bohr³.
std::vector<CriticalPoint> FindDensityCriticalPoints(const CartesianGaussianWavefunction& wavefunction);

class WavefunctionCriticalPointSearch {
public:
    explicit WavefunctionCriticalPointSearch(const CartesianGaussianWavefunction& wavefunction);
    bool Advance(const CartesianGaussianWavefunction& wavefunction, std::chrono::milliseconds budget);
    float Progress() const;
    std::vector<CriticalPoint> TakeResults() { return std::move(results); }

private:
    std::size_t nextSeed = 0;
    std::vector<std::array<double, 3>> seeds;
    std::vector<DensityField::GaussianPrimitiveScreen> primitiveScreens;
    std::vector<CriticalPoint> results;
};

struct BondPath {
    std::size_t saddle;
    std::array<std::size_t, 2> attractors;
    std::vector<Position3> positions; // Å, from one attractor through the saddle to the other
};

class BondPathSearch {
public:
    explicit BondPathSearch(std::span<const CriticalPoint> points);
    bool Advance(std::span<const CriticalPoint> points, const CubeGrid& grid, std::chrono::milliseconds budget);
    bool Advance(std::span<const CriticalPoint> points, const CartesianGaussianWavefunction& wavefunction,
                 std::chrono::milliseconds budget);
    float Progress() const;
    std::vector<BondPath> TakeResults() { return std::move(results); }

private:
    template<class Evaluate>
    bool Trace(std::span<const CriticalPoint> points, Evaluate evaluate, double step,
               std::chrono::milliseconds budget);

    std::vector<std::size_t> saddles;
    std::vector<std::size_t> attractors;
    std::vector<DensityField::GaussianPrimitiveScreen> primitiveScreens;
    std::size_t nextSaddle = 0;
    std::size_t branch = 0;
    std::array<std::optional<std::size_t>, 2> endpoints;
    std::array<std::vector<Position3>, 2> branches;
    std::vector<BondPath> results;
};
