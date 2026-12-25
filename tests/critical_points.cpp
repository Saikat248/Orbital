#include "core/AnalysisState.h"
#include "core/CriticalPoints.h"
#include "core/LengthUnits.h"
#include "parser/MoleculeParser.h"

#include <cmath>
#include <iostream>

namespace {
CubeGrid QuadraticGrid(int positiveCurvatures, float centerX) {
    CubeGrid grid;
    grid.origin = {1.0f, -2.0f, 0.5f};
    grid.axes = {{{0.2f, 0.0f, 0.0f}, {0.1f, 0.3f, 0.0f}, {0.0f, 0.0f, 0.4f}}};
    grid.dimensions = {8, 8, 8};
    for (int i = 0; i < 8; ++i) {
        for (int j = 0; j < 8; ++j) {
            for (int k = 0; k < 8; ++k) {
                const float x = i - centerX, y = j - 3.0f, z = k - 4.0f;
                const float u = x + y, v = x - y;
                grid.values.push_back(150.0f +
                    (positiveCurvatures >= 1 ? 1.0f : -1.0f) * u * u +
                    (positiveCurvatures >= 2 ? 0.5f : -0.5f) * v * v +
                    (positiveCurvatures >= 3 ? 2.0f : -2.0f) * z * z);
            }
        }
    }
    return grid;
}

CubeGrid CurvedBondGrid() {
    CubeGrid grid;
    grid.axes = {{{0.09f, 0.04f, 0.0f}, {0.02f, 0.095f, 0.0f}, {0.0f, 0.0f, 0.1f}}};
    grid.dimensions = {55, 55, 35};
    grid.origin = {-27 * (grid.axes[0].x + grid.axes[1].x),
                   -27 * (grid.axes[0].y + grid.axes[1].y), -17 * grid.axes[2].z};
    for (int i = 0; i < grid.dimensions[0]; ++i) {
        for (int j = 0; j < grid.dimensions[1]; ++j) {
            for (int k = 0; k < grid.dimensions[2]; ++k) {
                const double x = grid.origin.x + i * grid.axes[0].x + j * grid.axes[1].x;
                const double y = grid.origin.y + i * grid.axes[0].y + j * grid.axes[1].y - 0.45 * x * x;
                const double z = grid.origin.z + k * grid.axes[2].z;
                grid.values.push_back((std::exp(-3 * (x - 0.7) * (x - 0.7)) +
                                       std::exp(-3 * (x + 0.7) * (x + 0.7))) * std::exp(-3 * y * y - z * z));
            }
        }
    }
    return grid;
}

bool CheckBondPaths(AnalysisState& state, const CubeGrid* grid, bool curved) {
    const auto& points = *state.DensityCriticalPoints();
    state.StartBondPathSearch();
    while (state.BondPathSearchProgress()) state.AdvanceBondPathSearch(grid);
    if (!state.BondPaths() || state.BondPaths()->size() != 1 || !state.BondPathsVisible()) return false;
    const auto& path = state.BondPaths()->front();
    const auto& saddle = points[path.saddle];
    const auto& a = points[path.attractors[0]];
    const auto& b = points[path.attractors[1]];
    if (saddle.type != CriticalPointType::Bond || a.type != CriticalPointType::Maximum ||
        b.type != CriticalPointType::Maximum || a.position.x * b.position.x >= 0 ||
        path.positions.size() < 8 || path.positions.front().x != a.position.x ||
        path.positions.back().x != b.position.x) return false;
    bool crossesSaddle = false;
    bool bends = false;
    for (const auto& p : path.positions) {
        if (p.x == saddle.position.x && p.y == saddle.position.y && p.z == saddle.position.z)
            crossesSaddle = true;
        if (!curved && (std::abs(p.y) > 1e-6f || std::abs(p.z) > 1e-6f)) return false;
        if (curved && std::abs(p.z) > 0.01f) return false;
        if (curved && std::abs(p.x) > 0.15f && std::abs(p.x) < 0.30f) {
            const auto& end = p.x * a.position.x > 0 ? a.position : b.position;
            const float fraction = (p.x - saddle.position.x) / (end.x - saddle.position.x);
            const float straightY = saddle.position.y + fraction * (end.y - saddle.position.y);
            bends |= std::abs(p.y - straightY) > 0.01f;
        }
    }
    return crossesSaddle && (!curved || bends);
}
}

int main(int argc, char** argv) {
    const std::array types{CriticalPointType::Maximum, CriticalPointType::Bond,
                           CriticalPointType::Ring, CriticalPointType::Minimum};
    for (int i = 0; i < 4; ++i) {
        for (const float centerX : {3.0f, 3.25f}) {
            const auto results = FindDensityCriticalPoints(QuadraticGrid(i, centerX));
            if (!results || results->size() != 1) {
                std::cerr << "Expected one root, including when shared by adjacent cells\n";
                return 1;
            }
            const auto& point = results->front();
            if (point.type != types[i] || std::abs(point.density - 150.0) > 1e-5 ||
                std::abs(point.position.x - (1.3f + 0.2f * centerX)) > 1e-5f ||
                std::abs(point.position.y + 1.1f) > 1e-5f ||
                std::abs(point.position.z - 2.1f) > 1e-5f) {
                std::cerr << "Wrong class, density, or coordinates on a skewed cube grid\n";
                return 1;
            }
        }
    }

    CubeGrid flat = QuadraticGrid(0, 3.0f);
    for (float& sample : flat.values) sample = 1.0f;
    const auto flatResults = FindDensityCriticalPoints(flat);
    if (!flatResults || !flatResults->empty()) {
        std::cerr << "Flat regions should not produce critical points\n";
        return 1;
    }
    flat.axes[1] = flat.axes[0];
    if (FindDensityCriticalPoints(flat)) {
        std::cerr << "Expected singular cube axes to be rejected\n";
        return 1;
    }

    AnalysisState first;
    AnalysisState second;
    first.SetPanel(AnalysisPanel::CriticalPoints);
    auto densityGrid = QuadraticGrid(1, 3.0f);
    densityGrid.fieldType = CubeFieldType::MolecularOrbital;
    if (first.AnalyzeDensity(densityGrid, true) || first.DensityCriticalPoints()) {
        std::cerr << "An orbital cube must not produce QTAIM points\n";
        return 1;
    }
    densityGrid.fieldType = CubeFieldType::Unknown;
    if (first.AnalyzeDensity(densityGrid) || !first.AnalyzeDensity(densityGrid, true)) {
        std::cerr << "An unidentified cube requires confirmation before QTAIM analysis\n";
        return 1;
    }
    first.SelectCriticalPoint(0);
    first.SetCriticalPointFilter(CriticalPointType::Bond);
    first.SetPanel(AnalysisPanel::Trajectory);
    first.SetPanel(AnalysisPanel::CriticalPoints);
    if (!first.DensityCriticalPoints() || first.SelectedCriticalPoint() != 0 ||
        first.CriticalPointFilter() != CriticalPointType::Bond ||
        second.DensityCriticalPoints() || second.SelectedCriticalPoint() || second.CriticalPointFilter()) {
        std::cerr << "Results, selection, and visibility should persist on the same tab only\n";
        return 1;
    }
    first.Load({});
    if (first.DensityCriticalPoints() || first.SelectedCriticalPoint() || first.CriticalPointFilter()) return 1;

    if (argc != 2) return 1;
    const auto wfn = ParseMoleculeFile(argv[1]);
    if (!wfn || wfn->type != MoleculeFileType::Wfn || !wfn->analysis.cartesianWavefunction) {
        std::cerr << "Could not open the Gaussian WFN fixture\n";
        return 1;
    }
    const auto& frame = wfn->trajectory.frames.front();
    if (frame.atoms.size() != 2 || frame.energyHartree != -1.0 ||
        std::abs(frame.atoms[0].x + BohrToAngstrom) > 1e-6) return 1;
    first.Load(wfn->analysis);
    first.StartWavefunctionDensity();
    while (first.WavefunctionSearchProgress()) first.AdvanceWavefunctionDensity();
    const auto& analytic = first.DensityCriticalPoints();
    if (!analytic || analytic->size() != 3) {
        std::cerr << "Expected two maxima and one saddle in the WFN density\n";
        return 1;
    }
    int maxima = 0, bonds = 0;
    for (const auto& point : *analytic) {
        maxima += point.type == CriticalPointType::Maximum;
        if (point.type == CriticalPointType::Bond) {
            ++bonds;
            if (std::abs(point.position.x) > 1e-5 || std::abs(point.position.y) > 1e-5 ||
                std::abs(point.position.z) > 1e-5 || std::abs(point.density - 8 * std::exp(-2.0)) > 1e-7)
                return 1;
        }
    }
    if (maxima != 2 || bonds != 1) return 1;
    if (!CheckBondPaths(first, nullptr, false)) {
        std::cerr << "Expected a WFN bond path between the two density maxima\n";
        return 1;
    }

    auto curvedGrid = CurvedBondGrid();
    curvedGrid.fieldType = CubeFieldType::ElectronDensity;
    if (!second.AnalyzeDensity(curvedGrid) || !CheckBondPaths(second, &curvedGrid, true)) {
        std::cerr << "Expected a curved bond path on a skewed cube lattice\n";
        return 1;
    }
    std::vector<CriticalPoint> missingEnd;
    for (const auto& point : *second.DensityCriticalPoints()) {
        if (point.type != CriticalPointType::Maximum || point.position.x > 0) missingEnd.push_back(point);
    }
    BondPathSearch incomplete(missingEnd);
    while (!incomplete.Advance(missingEnd, curvedGrid, std::chrono::milliseconds(0))) {}
    if (!incomplete.TakeResults().empty()) {
        std::cerr << "A branch without a known attractor should not produce a completed bond path\n";
        return 1;
    }
    second.Load({});
    if (second.BondPaths() || second.BondPathsVisible()) return 1;

    const CartesianGaussianWavefunction pOrbital{{{0, 0, 0}}, {{0, {1, 0, 0}, 1.0}}, {{1.0, {1.0}}}};
    const auto lobes = FindDensityCriticalPoints(pOrbital);
    if (lobes.size() != 2) {
        std::cerr << "Expected off-center maxima on both sides of a Gaussian p orbital node\n";
        return 1;
    }
    for (const auto& point : lobes) {
        if (point.type != CriticalPointType::Maximum || std::abs(point.position.y) > 1e-5 ||
            std::abs(point.position.z) > 1e-5 ||
            std::abs(std::abs(point.position.x) - BohrToAngstrom / std::sqrt(2.0)) > 1e-5)
            return 1;
    }
}
