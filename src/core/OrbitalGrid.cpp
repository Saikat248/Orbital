#include "OrbitalGrid.h"

#include "LengthUnits.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <utility>

namespace {
using AxisSamples = std::array<std::vector<double>, 3>;

struct GridResolution {
    double spacingAngstrom;
    int longestAxisIntervals;
};

constexpr GridResolution ResolutionFor(OrbitalGridQuality quality) {
    switch (quality) {
        case OrbitalGridQuality::Low: return {0.14, 72};
        case OrbitalGridQuality::High: return {0.065, 150};
        case OrbitalGridQuality::Medium: return {0.09, 112};
    }
    return {0.09, 112};
}

struct SampledShell {
    std::size_t atomIndex;
    int angularMomentum;
    std::array<double, 5> coefficients{};
    std::vector<AxisSamples> gaussianFactors;

    double AngularValue(double x, double y, double z) const {
        const auto& c = coefficients;
        if (angularMomentum == 0) return c[0];
        if (angularMomentum == 1) return c[0] * z + c[1] * x + c[2] * y;
        return c[0] * (2.0 * z * z - x * x - y * y) / (2.0 * std::numbers::sqrt3) +
               c[1] * x * z + c[2] * y * z + c[3] * (x * x - y * y) * 0.5 + c[4] * x * y;
    }
};

std::optional<SampledShell> PrepareShell(const GaussianShell& shell, std::span<const float> coefficients,
                                         const AxisSamples& offsets) {
    SampledShell sampled{shell.atomIndex, shell.angularMomentum};
    const double power = shell.angularMomentum + 1.5;
    double normSquared = 0.0;
    // Overlap of two normalized primitives at the same center and angular momentum.
    for (const auto& a : shell.primitives) {
        for (const auto& b : shell.primitives) {
            const double overlap = 2.0 * std::sqrt(a.exponent) * std::sqrt(b.exponent) / (a.exponent + b.exponent);
            normSquared += a.contraction * b.contraction * std::pow(overlap, power);
        }
    }
    if (!(normSquared > 0.0) || !std::isfinite(normSquared)) return std::nullopt;

    // The parsers store real spherical components in m = 0, +1, -1, +2, -2 order.
    constexpr std::array<double, 3> angularFactors{1.0, 3.0, 15.0};
    const double angularNorm = 0.5 * std::sqrt(angularFactors[shell.angularMomentum] / std::numbers::pi);
    for (std::size_t i = 0; i < coefficients.size(); ++i)
        sampled.coefficients[i] = coefficients[i] * angularNorm;
    for (const auto& primitive : shell.primitives) {
        const double radialNorm = std::sqrt(2.0 * std::pow(2.0 * primitive.exponent, power) / std::tgamma(power));
        const double weight = primitive.contraction * radialNorm / std::sqrt(normSquared);
        if (!std::isfinite(weight)) return std::nullopt;
        auto& factors = sampled.gaussianFactors.emplace_back();
        // exp(-a*r²) separates into one factor per Cartesian axis. Cache each grid line once.
        for (int axis = 0; axis < 3; ++axis) {
            factors[axis].reserve(offsets[axis].size());
            for (const double offset : offsets[axis])
                factors[axis].push_back(std::exp(-primitive.exponent * offset * offset) * (axis == 0 ? weight : 1.0));
        }
    }
    return sampled;
}
}

std::optional<CubeGrid> SampleMolecularOrbital(std::span<const Atom> atoms,
                                               const MolecularWavefunction& wavefunction,
                                               std::size_t orbitalIndex, OrbitalGridQuality quality) {
    if (atoms.empty() || wavefunction.shells.empty() || orbitalIndex >= wavefunction.orbitals.size())
        return std::nullopt;
    const auto& orbital = wavefunction.orbitals[orbitalIndex];
    const std::span<const float> coefficients(orbital.coefficients);
    if (!std::ranges::all_of(coefficients, [](float value) { return std::isfinite(value); })) return std::nullopt;
    std::size_t coefficientCount = 0;
    double smallestExponent = std::numeric_limits<double>::infinity();
    for (const auto& shell : wavefunction.shells) {
        if (shell.atomIndex >= atoms.size() || shell.angularMomentum < 0 || shell.angularMomentum > 2 ||
            shell.primitives.empty()) return std::nullopt;
        coefficientCount += 2 * shell.angularMomentum + 1;
        for (const auto& primitive : shell.primitives) {
            if (!(primitive.exponent > 0.0) || !std::isfinite(primitive.exponent) ||
                !std::isfinite(primitive.contraction)) return std::nullopt;
            smallestExponent = std::min(smallestExponent, primitive.exponent);
        }
    }
    if (coefficientCount != coefficients.size()) return std::nullopt;

    constexpr double infinity = std::numeric_limits<double>::infinity();
    std::array<double, 3> lower{infinity, infinity, infinity};
    std::array<double, 3> upper{-infinity, -infinity, -infinity};
    for (const auto& atom : atoms) {
        const std::array<double, 3> coordinates{atom.x, atom.y, atom.z};
        for (int axis = 0; axis < 3; ++axis) {
            if (!std::isfinite(coordinates[axis])) return std::nullopt;
            lower[axis] = std::min(lower[axis], coordinates[axis]);
            upper[axis] = std::max(upper[axis], coordinates[axis]);
        }
    }

    const double padding = std::clamp(std::sqrt(7.0 / smallestExponent) * BohrToAngstrom, 2.5, 8.0);
    std::array<double, 3> extent{};
    for (int axis = 0; axis < 3; ++axis) extent[axis] = upper[axis] - lower[axis] + 2.0 * padding;
    // Keep Å spacing similar along all three axes and bound the work for large molecules.
    const auto resolution = ResolutionFor(quality);
    const float step = static_cast<float>(std::max(resolution.spacingAngstrom,
                                                   std::ranges::max(extent) / resolution.longestAxisIntervals));
    const std::array<float, 3> origin{static_cast<float>(lower[0] - padding),
                                     static_cast<float>(lower[1] - padding),
                                     static_cast<float>(lower[2] - padding)};
    CubeGrid grid;
    grid.fieldType = CubeFieldType::MolecularOrbital;
    grid.origin = {origin[0], origin[1], origin[2]};
    grid.axes = {{{step, 0, 0}, {0, step, 0}, {0, 0, step}}};
    for (int axis = 0; axis < 3; ++axis) grid.dimensions[axis] = 1 + static_cast<int>(std::ceil(extent[axis] / step));
    grid.orbitalLabel = "MO " + std::to_string(orbital.number);

    std::vector<AxisSamples> offsets(atoms.size());
    for (std::size_t i = 0; i < atoms.size(); ++i) {
        const std::array<double, 3> center{atoms[i].x, atoms[i].y, atoms[i].z};
        for (int axis = 0; axis < 3; ++axis) {
            offsets[i][axis].reserve(grid.dimensions[axis]);
            for (int j = 0; j < grid.dimensions[axis]; ++j) {
                const double coordinate = origin[axis] + j * static_cast<double>(step);
                offsets[i][axis].push_back((coordinate - center[axis]) / BohrToAngstrom);
            }
        }
    }

    std::vector<SampledShell> shells;
    shells.reserve(wavefunction.shells.size());
    std::size_t coefficientOffset = 0;
    for (const auto& shell : wavefunction.shells) {
        const auto count = 2 * shell.angularMomentum + 1;
        const auto components = coefficients.subspan(coefficientOffset, count);
        coefficientOffset += count;
        if (std::ranges::all_of(components, [](float value) { return value == 0.0f; })) continue;
        auto sampled = PrepareShell(shell, components, offsets[shell.atomIndex]);
        if (!sampled) return std::nullopt;
        shells.push_back(std::move(*sampled));
    }

    const auto [nx, ny, nz] = grid.dimensions;
    grid.values.reserve(static_cast<std::size_t>(nx) * ny * nz);
    for (int x = 0; x < nx; ++x) for (int y = 0; y < ny; ++y) for (int z = 0; z < nz; ++z) {
        double value = 0.0;
        for (const auto& shell : shells) {
            const auto& direction = offsets[shell.atomIndex];
            double radial = 0.0;
            for (const auto& factors : shell.gaussianFactors)
                radial += factors[0][x] * factors[1][y] * factors[2][z];
            value += radial * shell.AngularValue(direction[0][x], direction[1][y], direction[2][z]);
        }
        if (!std::isfinite(value) || std::abs(value) > std::numeric_limits<float>::max()) return std::nullopt;
        grid.values.push_back(static_cast<float>(value));
    }
    return grid;
}
