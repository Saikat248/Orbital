#include "core/AnalysisState.h"
#include "core/LengthUnits.h"
#include "core/NciAnalysis.h"

#include <cmath>
#include <iostream>
#include <numbers>

namespace {
CubeGrid QuadraticDensity(double curvature) {
    CubeGrid grid;
    grid.fieldType = CubeFieldType::ElectronDensity;
    grid.dimensions = {3, 3, 3};
    grid.axes = {{{0.1f, 0.02f, 0.0f}, {0.0f, 0.12f, 0.03f}, {0.02f, 0.0f, 0.15f}}};
    for (int i : {-1, 0, 1}) {
        for (int j : {-1, 0, 1}) {
            for (int k : {-1, 0, 1}) {
                const double x = (i * grid.axes[0].x + k * grid.axes[2].x) / BohrToAngstrom;
                const double y = (i * grid.axes[0].y + j * grid.axes[1].y) / BohrToAngstrom;
                const double z = (j * grid.axes[1].z + k * grid.axes[2].z) / BohrToAngstrom;
                grid.values.push_back(0.02 + 0.002 * x - 0.001 * y + 0.003 * z +
                                      curvature * (x*x + y*y + z*z + x*y));
            }
        }
    }
    return grid;
}

double ReducedGradient(double density, double norm) {
    return norm / (2 * std::cbrt(3 * std::numbers::pi * std::numbers::pi) * std::pow(density, 4.0/3.0));
}
}

int main() {
    for (double curvature : {-0.004, 0.004}) {
        const auto grid = QuadraticDensity(curvature);
        auto search = NciSearch::FromCube(grid, false);
        if (!search || !search->Advance(grid, std::chrono::milliseconds(0))) return 1;
        const auto plot = search->TakePlot();
        if (plot.samples != 1 || plot.points.size() != 1 ||
            plot.rdgGrid.dimensions != std::array{1, 1, 1} || plot.rdgGrid.values.size() != 1 ||
            plot.signedDensity.size() != 1) return 1;
        const auto point = plot.points.front();
        if (plot.rdgGrid.values.front() != point.reducedGradient ||
            plot.signedDensity.front() != point.signedDensity) return 1;
        if (std::abs(point.signedDensity - std::copysign(0.02, curvature)) > 1e-7 ||
            std::abs(point.reducedGradient - ReducedGradient(0.02, std::sqrt(14e-6))) > 1e-6) {
            std::cerr << "NCI signs and reduced gradients must match Cartesian derivatives of the skewed density cube\n";
            return 1;
        }
    }

    auto cube = QuadraticDensity(0.004);
    AnalysisState first, second;
    cube.fieldType = CubeFieldType::MolecularOrbital;
    if (first.StartNciSearch(&cube, true)) return 1;
    cube.fieldType = CubeFieldType::Unknown;
    if (first.StartNciSearch(&cube, false) || !first.StartNciSearch(&cube, true) || second.NciSearchProgress()) return 1;
    first.CancelNciSearch();
    first.AdvanceNciSearch(&cube);
    if (first.NciSearchProgress() || first.NciResult()) return 1;

    // For a single spherical Gaussian, the two tangential eigenvalues are negative.
    const CartesianGaussianWavefunction wfn{{{0, 0, 0}}, {{0, {0, 0, 0}, 1.0}}, {{1.0, {1.0}}}};
    auto search = NciSearch::FromWavefunction(wfn, NciGridQuality::Low);
    if (!search) return 1;
    while (!search->Advance(wfn, std::chrono::milliseconds(10))) {}
    const auto plot = search->TakePlot();
    if (plot.samples != 51*51*51 || plot.points.empty() || plot.rdgGrid.values.size() != plot.samples ||
        plot.signedDensity.size() != plot.samples || plot.rdgGrid.dimensions != std::array{51, 51, 51}) return 1;
    const auto center = (25 * 51 + 25) * 51 + 25;
    if (plot.rdgGrid.values[center] <= NciSurfaceDefaultIsovalue ||
        std::abs(plot.signedDensity[center] + 1.0f) > 1e-6f) {
        std::cerr << "The surface grids must mask high-density RDG while preserving signed density\n";
        return 1;
    }
    for (const auto& point : plot.points) {
        const double density = -point.signedDensity;
        if (density <= 0 || density >= NciDensityLimit) return 1;
        const double radius = std::sqrt(-std::log(density) / 2);
        if (std::abs(point.reducedGradient / ReducedGradient(density, 4 * radius * density) - 1) > 1e-6) {
            std::cerr << "WFN NCI data differ from the analytic Gaussian density\n";
            return 1;
        }
    }
}
