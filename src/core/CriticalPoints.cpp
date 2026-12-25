#include "CriticalPoints.h"
#include "LengthUnits.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <limits>
#include <utility>

namespace {
using DensityField::Cross;
using DensityField::Derivatives;
using DensityField::Diagonalize;
using DensityField::Dot;
using DensityField::Matrix;
using DensityField::ScreenPrimitives;
using DensityField::Vector;
using DensityField::WavefunctionDensity;
using Index = std::array<int, 3>;
using Weights = std::array<double, 4>;

double Norm(const Vector& v) {
    return std::sqrt(Dot(v, v));
}

Vector Coordinates(Position3 p) { return {p.x, p.y, p.z}; }

Position3 Position(const Vector& p) {
    return {static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])};
}

Vector Offset(const Vector& p, const Vector& direction, double step) {
    return {p[0] + step * direction[0], p[1] + step * direction[1], p[2] + step * direction[2]};
}

std::array<Weights, 3> CubicWeights(double t) {
    // Catmull–Rom weights and their first two derivatives in grid coordinates.
    const double t2 = t * t;
    const double t3 = t2 * t;
    return {{
        {-0.5*t + t2 - 0.5*t3, 1 - 2.5*t2 + 1.5*t3, 0.5*t + 2*t2 - 1.5*t3, -0.5*t2 + 0.5*t3},
        {-0.5 + 2*t - 1.5*t2, -5*t + 4.5*t2, 0.5 + 4*t - 4.5*t2, -t + 1.5*t2},
        {2 - 3*t, -5 + 9*t, 4 - 9*t, -1 + 3*t},
    }};
}

class DensityGrid {
public:
    explicit DensityGrid(const CubeGrid& source)
        : grid(source), strides{static_cast<std::size_t>(grid.dimensions[1]) * grid.dimensions[2],
                                static_cast<std::size_t>(grid.dimensions[2]), 1} {}

    bool MayContainStationaryPoint(const Index& cell, double densityFloor) const {
        double highest = 0;
        for (int x = 0; x <= 1; ++x)
            for (int y = 0; y <= 1; ++y)
                for (int z = 0; z <= 1; ++z)
                    highest = std::max(highest, At(cell[0] + x, cell[1] + y, cell[2] + z));
        if (highest < densityFloor) return false;

        // Screen seeds by the range of centered gradient components at the corners.
        for (int axis = 0; axis < 3; ++axis) {
            double lo = std::numeric_limits<double>::infinity();
            double hi = -lo;
            for (int x = 0; x <= 1; ++x) {
                for (int y = 0; y <= 1; ++y) {
                    for (int z = 0; z <= 1; ++z) {
                        const auto offset = Offset(cell[0] + x, cell[1] + y, cell[2] + z);
                        const double difference = static_cast<double>(grid.values[offset + strides[axis]]) -
                                                  grid.values[offset - strides[axis]];
                        lo = std::min(lo, difference);
                        hi = std::max(hi, difference);
                    }
                }
            }
            if (lo > 0 || hi < 0) return false;
        }
        return true;
    }

    template<bool Hessian = true>
    Derivatives Evaluate(const Index& cell, const Vector& p) const {
        const auto wx = CubicWeights(p[0]), wy = CubicWeights(p[1]), wz = CubicWeights(p[2]);
        Derivatives result;
        for (int i = 0; i < 4; ++i) {
            for (int j = 0; j < 4; ++j) {
                for (int k = 0; k < 4; ++k) {
                    const double value = At(cell[0] + i - 1, cell[1] + j - 1, cell[2] + k - 1);
                    result.value += value * wx[0][i] * wy[0][j] * wz[0][k];
                    result.gradient[0] += value * wx[1][i] * wy[0][j] * wz[0][k];
                    result.gradient[1] += value * wx[0][i] * wy[1][j] * wz[0][k];
                    result.gradient[2] += value * wx[0][i] * wy[0][j] * wz[1][k];
                    if constexpr (Hessian) {
                        auto& h = result.hessian;
                        h[0][0] += value * wx[2][i] * wy[0][j] * wz[0][k];
                        h[1][1] += value * wx[0][i] * wy[2][j] * wz[0][k];
                        h[2][2] += value * wx[0][i] * wy[0][j] * wz[2][k];
                        h[0][1] += value * wx[1][i] * wy[1][j] * wz[0][k];
                        h[0][2] += value * wx[1][i] * wy[0][j] * wz[1][k];
                        h[1][2] += value * wx[0][i] * wy[1][j] * wz[1][k];
                    }
                }
            }
        }
        result.hessian[1][0] = result.hessian[0][1];
        result.hessian[2][0] = result.hessian[0][2];
        result.hessian[2][1] = result.hessian[1][2];
        return result;
    }

private:
    std::size_t Offset(int x, int y, int z) const {
        return x * strides[0] + y * strides[1] + z;
    }

    double At(int x, int y, int z) const { return grid.values[Offset(x, y, z)]; }

    const CubeGrid& grid;
    const std::array<std::size_t, 3> strides;
};

std::optional<CriticalPointType> Classify(Matrix h, double scale) {
    Diagonalize(h, scale);
    int positive = 0;
    for (int axis = 0; axis < 3; ++axis) {
        if (std::abs(h[axis][axis]) <= scale * 1e-7) return std::nullopt;
        positive += h[axis][axis] > 0;
    }
    constexpr std::array types{CriticalPointType::Maximum, CriticalPointType::Bond,
                               CriticalPointType::Ring, CriticalPointType::Minimum};
    return types[positive];
}

struct StationaryPoint {
    Vector position;
    double density;
    CriticalPointType type;
};

template<class Evaluate, class Constrain>
std::optional<StationaryPoint> Refine(Vector p, Evaluate evaluate, Constrain constrain,
                                      double densityFloor, double trustRadius, int maxIterations) {
    for (int iteration = 0; iteration < maxIterations; ++iteration) {
        const auto [value, g, h] = evaluate(p);
        if (!std::isfinite(value)) return std::nullopt;
        const Matrix adj{Cross(h[1], h[2]), Cross(h[2], h[0]), Cross(h[0], h[1])};
        const double det = Dot(h[0], adj[0]);
        const double scale = std::max({Norm(h[0]), Norm(h[1]), Norm(h[2])});
        if (!std::isfinite(det) || scale == 0 || std::abs(det) <= 1e-14 * scale * scale * scale)
            return std::nullopt;

        const Vector step{-Dot(adj[0], g) / det, -Dot(adj[1], g) / det, -Dot(adj[2], g) / det};
        const double length = Norm(step);
        if (length < 1e-5 && Norm(g) < std::max(value, scale) * 1e-7) {
            if (value < densityFloor) return std::nullopt;
            if (const auto type = Classify(h, scale)) return StationaryPoint{p, value, *type};
            return std::nullopt;
        }

        if (!std::isfinite(length)) return std::nullopt;
        const double damping = length > trustRadius ? trustRadius / length : 1.0;
        for (int axis = 0; axis < 3; ++axis)
            p[axis] = constrain(p[axis] + damping * step[axis]);
    }
    return std::nullopt;
}


}

std::optional<std::vector<CriticalPoint>> FindDensityCriticalPoints(const CubeGrid& grid) {
    std::size_t samples = 1;
    Matrix axes;
    for (int axis = 0; axis < 3; ++axis) {
        const int n = grid.dimensions[axis];
        if (n < 4 || samples > grid.values.size() / static_cast<std::size_t>(n)) return std::nullopt;
        samples *= n;
        const auto& v = grid.axes[axis];
        axes[axis] = {v.x, v.y, v.z};
    }
    const double volume = Dot(axes[0], Cross(axes[1], axes[2]));
    const double axisProduct = Norm(axes[0]) * Norm(axes[1]) * Norm(axes[2]);
    if (samples != grid.values.size() || !std::isfinite(volume) ||
        std::abs(volume) <= 1e-9 * axisProduct) return std::nullopt;

    const double peak = *std::max_element(grid.values.begin(), grid.values.end());
    const double floor = peak * 1e-6;
    std::vector<StationaryPoint> found;
    const DensityGrid density(grid);
    if (peak > 0) {
        std::size_t previousSlabStart = 0;
        for (int x = 1; x < grid.dimensions[0] - 2; ++x) {
            const auto currentSlabStart = found.size();
            for (int y = 1; y < grid.dimensions[1] - 2; ++y) {
                for (int z = 1; z < grid.dimensions[2] - 2; ++z) {
                    const Index cell{x, y, z};
                    if (!density.MayContainStationaryPoint(cell, floor)) continue;
                    auto point = Refine({0.5, 0.5, 0.5},
                                        [&](const Vector& p) { return density.Evaluate(cell, p); },
                                        [](double coordinate) { return std::clamp(coordinate, 0.0, 1.0); },
                                        floor, 0.5, 24);
                    if (!point) continue;
                    for (int axis = 0; axis < 3; ++axis) point->position[axis] += cell[axis];
                    // Duplicate roots can appear where adjacent interpolation cells meet.
                    if (std::none_of(found.begin() + previousSlabStart, found.end(),
                        [&](const StationaryPoint& other) {
                            const auto& a = point->position;
                            const auto& b = other.position;
                            return Norm({a[0] - b[0], a[1] - b[1], a[2] - b[2]}) < 0.02;
                        })) found.push_back(*point);
                }
            }
            previousSlabStart = currentSlabStart;
        }
    }

    std::vector<CriticalPoint> result;
    result.reserve(found.size());
    for (const auto& point : found) {
        Vector world{grid.origin.x, grid.origin.y, grid.origin.z};
        for (int axis = 0; axis < 3; ++axis)
            for (int component = 0; component < 3; ++component)
                world[component] += point.position[axis] * axes[axis][component];
        result.push_back({{static_cast<float>(world[0]), static_cast<float>(world[1]), static_cast<float>(world[2])},
                          point.density, point.type});
    }
    return result;
}

WavefunctionCriticalPointSearch::WavefunctionCriticalPointSearch(const CartesianGaussianWavefunction& wavefunction)
    : primitiveScreens(ScreenPrimitives(wavefunction)) {
    constexpr double pairDistanceSquared = 8.0 * 8.0; // bohr²
    constexpr double cageDistanceSquared = 6.0 * 6.0; // bohr²
    const auto& centers = wavefunction.centersBohr;
    std::vector<double> diffuseExponents(centers.size(), std::numeric_limits<double>::infinity());
    for (const auto& primitive : wavefunction.primitives)
        diffuseExponents[primitive.center] = std::min(diffuseExponents[primitive.center], primitive.exponent);
    const auto distanceSquared = [&](std::size_t a, std::size_t b) {
        const Vector delta{centers[a][0] - centers[b][0], centers[a][1] - centers[b][1],
                           centers[a][2] - centers[b][2]};
        return Dot(delta, delta);
    };
    std::vector<std::size_t> neighbors;
    for (std::size_t i = 0; i < centers.size(); ++i) {
        const auto& a = centers[i];
        seeds.push_back(a);
        if (std::isfinite(diffuseExponents[i])) {
            // Off-center starts also cover wavefunctions with a node at the nucleus.
            const double offset = std::clamp(0.4 / std::sqrt(diffuseExponents[i]), 0.05, 2.0);
            for (int axis = 0; axis < 3; ++axis) {
                auto seed = a;
                seed[axis] += offset;
                seeds.push_back(seed);
                seed[axis] -= 2 * offset;
                seeds.push_back(seed);
            }
            for (const int x : {-1, 1})
                for (const int y : {-1, 1})
                    for (const int z : {-1, 1})
                        seeds.push_back({a[0] + x * offset, a[1] + y * offset, a[2] + z * offset});
        }
        neighbors.clear();
        for (std::size_t j = i + 1; j < centers.size(); ++j)
            if (distanceSquared(i, j) <= pairDistanceSquared) neighbors.push_back(j);
        for (std::size_t j = 0; j < neighbors.size(); ++j) {
            const auto& b = centers[neighbors[j]];
            seeds.push_back({(a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2});
            for (std::size_t k = j + 1; k < neighbors.size(); ++k) {
                if (distanceSquared(neighbors[j], neighbors[k]) > pairDistanceSquared) continue;
                const auto& c = centers[neighbors[k]];
                const Vector sum{a[0] + b[0] + c[0], a[1] + b[1] + c[1], a[2] + b[2] + c[2]};
                seeds.push_back({sum[0] / 3, sum[1] / 3, sum[2] / 3});
                if (distanceSquared(i, neighbors[j]) > cageDistanceSquared ||
                    distanceSquared(i, neighbors[k]) > cageDistanceSquared ||
                    distanceSquared(neighbors[j], neighbors[k]) > cageDistanceSquared) continue;
                for (std::size_t l = k + 1; l < neighbors.size(); ++l) {
                    if (distanceSquared(i, neighbors[l]) > cageDistanceSquared ||
                        distanceSquared(neighbors[j], neighbors[l]) > cageDistanceSquared ||
                        distanceSquared(neighbors[k], neighbors[l]) > cageDistanceSquared) continue;
                    const auto& d = centers[neighbors[l]];
                    seeds.push_back({(sum[0] + d[0]) / 4, (sum[1] + d[1]) / 4, (sum[2] + d[2]) / 4});
                }
            }
        }
    }

}

bool WavefunctionCriticalPointSearch::Advance(const CartesianGaussianWavefunction& wavefunction,
                                               std::chrono::milliseconds budget) {
    constexpr double densityFloor = 1e-8; // e/bohr³
    constexpr double mergeDistance = 0.03 * BohrToAngstrom;
    const auto deadline = std::chrono::steady_clock::now() + budget;
    WavefunctionDensity density(wavefunction, primitiveScreens);
    while (nextSeed < seeds.size()) {
        const auto point = Refine(seeds[nextSeed++], [&](const Vector& p) {
            const auto sample = density.Evaluate(p);
            return sample.value >= densityFloor ? sample : Derivatives{};
        }, [](double coordinate) { return coordinate; }, densityFloor, 0.5, 60);
        if (point) {
            const auto& p = point->position;
            const auto position = Position3{static_cast<float>(p[0] * BohrToAngstrom),
                                            static_cast<float>(p[1] * BohrToAngstrom),
                                            static_cast<float>(p[2] * BohrToAngstrom)};
            if (std::ranges::none_of(results, [&](const CriticalPoint& other) {
                const Vector delta{position.x - other.position.x, position.y - other.position.y,
                                   position.z - other.position.z};
                return Dot(delta, delta) < mergeDistance * mergeDistance;
            })) results.push_back({position, point->density, point->type});
        }
        if (std::chrono::steady_clock::now() >= deadline) break;
    }
    return nextSeed == seeds.size();
}

float WavefunctionCriticalPointSearch::Progress() const {
    return seeds.empty() ? 1.0f : static_cast<float>(nextSeed) / static_cast<float>(seeds.size());
}

std::vector<CriticalPoint> FindDensityCriticalPoints(const CartesianGaussianWavefunction& wavefunction) {
    WavefunctionCriticalPointSearch search(wavefunction);
    while (!search.Advance(wavefunction, std::chrono::seconds(1))) {}
    return search.TakeResults();
}

namespace {
std::optional<Vector> UphillDirection(const Derivatives& sample) {
    const double norm = Norm(sample.gradient);
    if (!std::isfinite(sample.value) || !std::isfinite(norm) || norm <= 1e-20) return std::nullopt;
    return Offset({}, sample.gradient, 1 / norm);
}

template<class Evaluate>
std::optional<Position3> UphillStep(const Vector& position, double step, Evaluate evaluate) {
    const auto start = evaluate(position, false);
    if (!start) return std::nullopt;
    const auto first = UphillDirection(*start);
    if (!first) return std::nullopt;
    // Midpoint Runge–Kutta on the normalized gradient. Shorten the step if
    // the curve bends sharply, crosses the grid boundary, or loses density.
    for (int retry = 0; retry < 8; ++retry, step *= 0.5) {
        const auto midpoint = evaluate(Offset(position, *first, step / 2), false);
        if (!midpoint) continue;
        const auto middle = UphillDirection(*midpoint);
        if (!middle || Dot(*first, *middle) <= 0) continue;
        const auto end = Position(Offset(position, *middle, step));
        const auto sample = evaluate(Coordinates(end), false);
        if (sample && sample->value > start->value) return end;
    }
    return std::nullopt;
}

std::optional<Vector> SaddleDirection(Matrix h) {
    const double scale = std::max({Norm(h[0]), Norm(h[1]), Norm(h[2])});
    if (!std::isfinite(scale) || scale == 0) return std::nullopt;
    Matrix directions{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
    Diagonalize(h, scale, &directions);
    std::optional<Vector> direction;
    for (int i = 0; i < 3; ++i) {
        if (std::abs(h[i][i]) <= scale * 1e-7) return std::nullopt;
        if (h[i][i] > 0) {
            if (direction) return std::nullopt;
            direction = directions[i];
        }
    }
    return direction;
}
}

BondPathSearch::BondPathSearch(std::span<const CriticalPoint> points) {
    for (std::size_t i = 0; i < points.size(); ++i) {
        if (points[i].type == CriticalPointType::Bond) saddles.push_back(i);
        if (points[i].type == CriticalPointType::Maximum) attractors.push_back(i);
    }
}

template<class Evaluate>
bool BondPathSearch::Trace(std::span<const CriticalPoint> points, Evaluate evaluate, double step,
                           std::chrono::milliseconds budget) {
    if (attractors.empty()) nextSaddle = saddles.size();
    const auto deadline = std::chrono::steady_clock::now() + budget;
    do {
        if (nextSaddle == saddles.size()) return true;
        const auto saddle = saddles[nextSaddle];
        const auto& point = points[saddle];
        if (branches[0].empty()) {
            const auto position = Coordinates(point.position);
            const auto sample = evaluate(position, true);
            const auto direction = sample ? SaddleDirection(sample->hessian) : std::nullopt;
            if (!direction) {
                ++nextSaddle;
                continue;
            }
            branches[0] = {point.position, Position(Offset(position, *direction, step / 2))};
            branches[1] = {point.position, Position(Offset(position, *direction, -step / 2))};
        }

        auto& path = branches[branch];
        const Vector position = Coordinates(path.back());
        double reachSquared = step * step;
        for (const auto index : attractors) {
            if (points[index].density <= point.density) continue;
            const auto& end = points[index].position;
            const Vector delta{end.x - position[0], end.y - position[1], end.z - position[2]};
            const double distanceSquared = Dot(delta, delta);
            if (distanceSquared < reachSquared) {
                endpoints[branch] = index;
                reachSquared = distanceSquared;
            }
        }

        if (endpoints[branch]) {
            path.push_back(points[*endpoints[branch]].position);
            ++branch;
        } else if (path.size() >= 4096) {
            ++branch;
        } else if (const auto next = UphillStep(position, step, evaluate)) {
            path.push_back(*next);
        } else {
            ++branch;
        }

        if (branch == branches.size()) {
            if (endpoints[0] && endpoints[1]) {
                BondPath result{saddle, {*endpoints[0], *endpoints[1]}, {}};
                result.positions.reserve(branches[0].size() + branches[1].size() - 1);
                result.positions.insert(result.positions.end(), branches[0].rbegin(), branches[0].rend());
                result.positions.insert(result.positions.end(), std::next(branches[1].begin()), branches[1].end());
                results.push_back(std::move(result));
            }
            for (auto& finished : branches) finished.clear();
            endpoints = {};
            branch = 0;
            ++nextSaddle;
        }
    } while (std::chrono::steady_clock::now() < deadline);
    return nextSaddle == saddles.size();
}

bool BondPathSearch::Advance(std::span<const CriticalPoint> points, const CartesianGaussianWavefunction& wavefunction,
                             std::chrono::milliseconds budget) {
    if (primitiveScreens.empty()) primitiveScreens = ScreenPrimitives(wavefunction);
    WavefunctionDensity density(wavefunction, primitiveScreens);
    const auto evaluate = [&](const Vector& p, bool hessian) -> std::optional<Derivatives> {
        const Vector bohr = Offset({}, p, 1 / BohrToAngstrom);
        // The uniform bohr-to-Å scale leaves gradient directions and Hessian eigenvectors intact.
        return hessian ? density.Evaluate(bohr) : density.Evaluate<false>(bohr);
    };
    return Trace(points, evaluate, 0.03, budget);
}

bool BondPathSearch::Advance(std::span<const CriticalPoint> points, const CubeGrid& grid,
                             std::chrono::milliseconds budget) {
    const Matrix axes{Coordinates(grid.axes[0]), Coordinates(grid.axes[1]), Coordinates(grid.axes[2])};
    Matrix inverse{Cross(axes[1], axes[2]), Cross(axes[2], axes[0]), Cross(axes[0], axes[1])};
    const double volume = Dot(axes[0], inverse[0]);
    if (!std::isfinite(volume) || volume == 0) return true;
    for (auto& row : inverse) row = Offset({}, row, 1 / volume);
    const double step = std::min(0.03, 0.2 / std::max({Norm(inverse[0]), Norm(inverse[1]), Norm(inverse[2])}));

    const DensityGrid density(grid);
    const auto evaluate = [&](const Vector& p, bool hessian) -> std::optional<Derivatives> {
        const Vector relative{p[0] - grid.origin.x, p[1] - grid.origin.y, p[2] - grid.origin.z};
        Vector local;
        Index cell;
        for (int i = 0; i < 3; ++i) {
            const double index = Dot(inverse[i], relative);
            const double end = grid.dimensions[i] - 2;
            if (index < 1 - 1e-6 || index > end + 1e-6) return std::nullopt;
            const double bounded = std::clamp(index, 1.0, end);
            cell[i] = std::min(static_cast<int>(bounded), grid.dimensions[i] - 3);
            local[i] = bounded - cell[i];
        }
        const auto sample = hessian ? density.Evaluate(cell, local) : density.Evaluate<false>(cell, local);
        Derivatives world;
        world.value = sample.value;
        // Apply the chain rule to the full lattice transform, including skew axes.
        for (int i = 0; i < 3; ++i)
            for (int a = 0; a < 3; ++a) world.gradient[i] += inverse[a][i] * sample.gradient[a];
        if (hessian) {
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j)
                    for (int a = 0; a < 3; ++a)
                        for (int b = 0; b < 3; ++b)
                            world.hessian[i][j] += inverse[a][i] * sample.hessian[a][b] * inverse[b][j];
        }
        return world;
    };
    return Trace(points, evaluate, step, budget);
}

float BondPathSearch::Progress() const {
    if (saddles.empty()) return 1;
    return (static_cast<float>(nextSaddle) + 0.5f * static_cast<float>(branch)) /
           static_cast<float>(saddles.size());
}
