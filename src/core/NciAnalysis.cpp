#include "NciAnalysis.h"

#include "LengthUnits.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace {
using DensityField::Cross;
using DensityField::Derivatives;
using DensityField::Dot;
using DensityField::Matrix;
using DensityField::Vector;
using GridIndex = std::array<std::size_t, 3>;

constexpr std::array<std::size_t, 3> gridTargets{125'000, 512'000, 1'728'000};
constexpr std::size_t maxGridSamples = 2'000'000;
constexpr double paddingBohr = 1.5;

bool InDensityRange(double density) {
    return std::isfinite(density) && density > 0 && density < NciDensityLimit;
}

float SignedDensity(const Derivatives& sample) {
    if (!std::isfinite(sample.value) || sample.value <= 0) return 0;
    Matrix hessian = sample.hessian;
    double scale = 0;
    for (const auto& row : hessian) {
        for (const double value : row) {
            if (!std::isfinite(value)) return 0;
            scale = std::max(scale, std::abs(value));
        }
    }
    DensityField::Diagonalize(hessian, scale);
    std::array eigenvalues{hessian[0][0], hessian[1][1], hessian[2][2]};
    std::ranges::sort(eigenvalues);
    const double signedDensity = eigenvalues[1] < 0 ? -sample.value : sample.value;
    return static_cast<float>(std::clamp(signedDensity, -static_cast<double>(std::numeric_limits<float>::max()),
                                         static_cast<double>(std::numeric_limits<float>::max())));
}

float ReducedGradient(const Derivatives& sample) {
    // The same out-of-range values used in the reference NCI grid.
    if (sample.value >= NciDensityLimit) return 100;
    if (!InDensityRange(sample.value)) return 999;
    const double norm = std::sqrt(Dot(sample.gradient, sample.gradient));
    if (!(norm > 0) || !std::isfinite(norm)) return 999;
    static const double coefficient = 1 / (2 * std::cbrt(3 * std::numbers::pi * std::numbers::pi));
    const double rdg = coefficient * norm / std::pow(sample.value, 4.0 / 3.0);
    if (!std::isfinite(rdg) || rdg > std::numeric_limits<float>::max()) return 999;
    return static_cast<float>(rdg);
}
}

std::optional<NciSearch> NciSearch::FromWavefunction(const CartesianGaussianWavefunction& wavefunction,
                                                     NciGridQuality quality) {
    if (wavefunction.centersBohr.empty() || wavefunction.primitives.empty() || wavefunction.orbitals.empty())
        return std::nullopt;
    auto lower = wavefunction.centersBohr.front();
    auto upper = lower;
    for (const auto& center : wavefunction.centersBohr) {
        for (int i = 0; i < 3; ++i) {
            lower[i] = std::min(lower[i], center[i]);
            upper[i] = std::max(upper[i], center[i]);
        }
    }

    NciSearch search;
    Vector lengths;
    for (int i = 0; i < 3; ++i) {
        search.originBohr[i] = lower[i] - paddingBohr;
        lengths[i] = upper[i] - lower[i] + 2 * paddingBohr;
    }
    // Multiwfn's molecular-grid presets use a common spacing estimated from the padded volume.
    const auto target = gridTargets[static_cast<std::size_t>(quality)];
    search.spacingBohr = std::cbrt(lengths[0] * lengths[1] * lengths[2] / target);
    std::size_t gridSize = 1;
    for (int i = 0; i < 3; ++i) {
        const double count = std::max(2.0, std::round(lengths[i] / search.spacingBohr) + 1);
        if (!std::isfinite(count) || count > maxGridSamples / gridSize) return std::nullopt;
        search.dimensions[i] = static_cast<std::size_t>(count);
        gridSize *= search.dimensions[i];
    }
    const auto& origin = search.originBohr;
    const float step = static_cast<float>(search.spacingBohr * BohrToAngstrom);
    search.PrepareGrid({static_cast<float>(origin[0] * BohrToAngstrom), static_cast<float>(origin[1] * BohrToAngstrom),
                        static_cast<float>(origin[2] * BohrToAngstrom)},
                       {{{step, 0, 0}, {0, step, 0}, {0, 0, step}}});
    search.primitiveScreens = DensityField::ScreenPrimitives(wavefunction);
    return search;
}

std::optional<NciSearch> NciSearch::FromCube(const CubeGrid& grid, bool confirmedUnknown) {
    if (!DensityField::CanSampleElectronDensity(grid.fieldType, confirmedUnknown)) return std::nullopt;
    NciSearch search;
    Matrix axes;
    std::size_t valueCount = 1;
    for (int i = 0; i < 3; ++i) {
        const int size = grid.dimensions[i];
        if (size < 3 || valueCount > grid.values.size() / static_cast<std::size_t>(size))
            return std::nullopt;
        valueCount *= size;
        search.dimensions[i] = static_cast<std::size_t>(size - 2);
        const auto& a = grid.axes[i];
        axes[i] = {a.x / BohrToAngstrom, a.y / BohrToAngstrom, a.z / BohrToAngstrom};
    }
    if (valueCount != grid.values.size()) return std::nullopt;
    search.inverseCubeAxes = {Cross(axes[1], axes[2]), Cross(axes[2], axes[0]), Cross(axes[0], axes[1])};
    const double volume = Dot(axes[0], search.inverseCubeAxes[0]);
    const double axisProduct = std::sqrt(Dot(axes[0], axes[0]) * Dot(axes[1], axes[1]) * Dot(axes[2], axes[2]));
    if (!std::isfinite(volume) || std::abs(volume) <= 1e-9 * axisProduct) return std::nullopt;
    for (auto& row : search.inverseCubeAxes)
        for (double& entry : row) entry /= volume;

    // Keep large input cubes on a regular lattice so both fields still align for meshing.
    const auto interior = search.dimensions;
    while (search.dimensions[0] * search.dimensions[1] * search.dimensions[2] > maxGridSamples) {
        ++search.sampleStride;
        for (int i = 0; i < 3; ++i) search.dimensions[i] = 1 + (interior[i] - 1) / search.sampleStride;
    }
    search.plot.subsampledCube = search.sampleStride > 1;
    auto origin = grid.origin;
    auto fieldAxes = grid.axes;
    for (auto& axis : fieldAxes) {
        origin.x += axis.x;
        origin.y += axis.y;
        origin.z += axis.z;
        axis.x *= search.sampleStride;
        axis.y *= search.sampleStride;
        axis.z *= search.sampleStride;
    }
    search.PrepareGrid(origin, fieldAxes);
    return search;
}

void NciSearch::PrepareGrid(Position3 origin, std::array<Position3, 3> axes) {
    plot.samples = dimensions[0] * dimensions[1] * dimensions[2];
    auto& grid = plot.rdgGrid;
    grid.origin = origin;
    grid.axes = axes;
    for (int i = 0; i < 3; ++i) grid.dimensions[i] = static_cast<int>(dimensions[i]);
    grid.fieldType = CubeFieldType::Other;
    grid.values.reserve(plot.samples);
    plot.signedDensity.reserve(plot.samples);
}

template<class Evaluate>
bool NciSearch::AdvanceSamples(Evaluate evaluate, std::chrono::milliseconds budget) {
    const auto deadline = std::chrono::steady_clock::now() + budget;
    while (nextSample < plot.samples) {
        const auto index = nextSample++;
        const auto yz = dimensions[1] * dimensions[2];
        const GridIndex node{index / yz, index / dimensions[2] % dimensions[1], index % dimensions[2]};
        const auto sample = evaluate(node);
        const float signedDensity = SignedDensity(sample);
        const float rdg = ReducedGradient(sample);
        plot.rdgGrid.values.push_back(rdg);
        plot.signedDensity.push_back(signedDensity);
        if (InDensityRange(sample.value) && Dot(sample.gradient, sample.gradient) > 0)
            plot.points.push_back({signedDensity, rdg});
        if (std::chrono::steady_clock::now() >= deadline) break;
    }
    return nextSample == plot.samples;
}

bool NciSearch::Advance(const CartesianGaussianWavefunction& wavefunction, std::chrono::milliseconds budget) {
    DensityField::WavefunctionDensity density(wavefunction, primitiveScreens);
    return AdvanceSamples([&](const GridIndex& node) {
        const Vector point{originBohr[0] + node[0] * spacingBohr, originBohr[1] + node[1] * spacingBohr,
                           originBohr[2] + node[2] * spacingBohr};
        return density.Evaluate(point);
    }, budget);
}

bool NciSearch::Advance(const CubeGrid& grid, std::chrono::milliseconds budget) {
    const std::array<std::size_t, 3> strides{
        static_cast<std::size_t>(grid.dimensions[1]) * grid.dimensions[2],
        static_cast<std::size_t>(grid.dimensions[2]), 1};
    return AdvanceSamples([&](const GridIndex& node) {
        const std::size_t index = (node[0] * sampleStride + 1) * strides[0] +
                                  (node[1] * sampleStride + 1) * strides[1] + node[2] * sampleStride + 1;
        const auto value = [&](std::size_t i) { return static_cast<double>(grid.values[i]); };
        Derivatives sample;
        sample.value = value(index);
        if (sample.value <= 0 || !std::isfinite(sample.value)) return sample;

        // Centered differences on the lattice, followed by the Cartesian gradient
        // transform. Only the sign of the middle Hessian eigenvalue is needed;
        // its sign is invariant under the nonsingular lattice congruence.
        for (int i = 0; i < 3; ++i) {
            const auto a = strides[i];
            const double grad = (value(index + a) - value(index - a)) / 2;
            for (int j = 0; j < 3; ++j) sample.gradient[j] += inverseCubeAxes[i][j] * grad;
            sample.hessian[i][i] = value(index + a) - 2 * sample.value + value(index - a);
            for (int j = i + 1; j < 3; ++j) {
                const auto b = strides[j];
                sample.hessian[i][j] = sample.hessian[j][i] =
                    (value(index + a + b) - value(index + a - b) -
                     value(index - a + b) + value(index - a - b)) / 4;
            }
        }
        return sample;
    }, budget);
}

float NciSearch::Progress() const {
    return plot.samples ? static_cast<float>(nextSample) / static_cast<float>(plot.samples) : 1.0f;
}
