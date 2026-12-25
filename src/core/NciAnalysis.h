#pragma once

#include "DensityField.h"

#include <chrono>

enum class NciGridQuality { Low, Medium, High };

inline constexpr double NciDensityLimit = 0.05;
inline constexpr double NciDefaultRdgLimit = 2.0;
inline constexpr float NciSurfaceDefaultIsovalue = 0.5f;
inline constexpr float NciSurfaceDefaultColorMin = -0.04f;
inline constexpr float NciSurfaceDefaultColorMax = 0.02f;

struct NciPoint {
    float signedDensity; // sign(lambda2) * rho, in e/bohr³
    float reducedGradient;
};

struct NciPlot {
    std::vector<NciPoint> points;
    CubeGrid rdgGrid;
    std::vector<float> signedDensity;
    std::size_t samples = 0;
    bool subsampledCube = false;
};

class NciSearch {
public:
    static std::optional<NciSearch> FromWavefunction(const CartesianGaussianWavefunction& wavefunction,
                                                    NciGridQuality quality);
    static std::optional<NciSearch> FromCube(const CubeGrid& grid, bool confirmedUnknown);

    bool Advance(const CartesianGaussianWavefunction& wavefunction, std::chrono::milliseconds budget);
    bool Advance(const CubeGrid& grid, std::chrono::milliseconds budget);
    float Progress() const;
    NciPlot TakePlot() { return std::move(plot); }

private:
    template<class Evaluate>
    bool AdvanceSamples(Evaluate evaluate, std::chrono::milliseconds budget);
    void PrepareGrid(Position3 origin, std::array<Position3, 3> axes);

    DensityField::Vector originBohr{};
    double spacingBohr = 0;
    DensityField::Matrix inverseCubeAxes{};
    std::array<std::size_t, 3> dimensions{};
    std::size_t sampleStride = 1;
    std::size_t nextSample = 0;
    std::vector<DensityField::GaussianPrimitiveScreen> primitiveScreens;
    NciPlot plot;
};
