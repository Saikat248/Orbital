#include "DensityField.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace DensityField {
void Diagonalize(Matrix& h, double scale, Matrix* directions) {
    // Jacobi rotations diagonalize the symmetric Hessian. The grid-to-world
    // transform is a congruence, which preserves the counts of each sign.
    for (int iteration = 0; iteration < 24; ++iteration) {
        int p = 0, q = 1;
        if (std::abs(h[0][2]) > std::abs(h[p][q])) q = 2;
        if (std::abs(h[1][2]) > std::abs(h[p][q])) { p = 1; q = 2; }
        if (std::abs(h[p][q]) <= scale * 1e-12) break;
        const int r = 3 - p - q;
        const double tau = (h[q][q] - h[p][p]) / (2 * h[p][q]);
        const double t = std::copysign(1.0, tau) / (std::abs(tau) + std::hypot(1.0, tau));
        const double c = 1 / std::hypot(1.0, t);
        const double s = t * c;
        h[p][p] -= t * h[p][q];
        h[q][q] += t * h[p][q];
        h[p][q] = h[q][p] = 0;
        const double rp = h[r][p], rq = h[r][q];
        h[r][p] = h[p][r] = c * rp - s * rq;
        h[r][q] = h[q][r] = s * rp + c * rq;
        if (directions) {
            auto& v = *directions;
            const auto vp = v[p], vq = v[q];
            for (int i = 0; i < 3; ++i) {
                v[p][i] = c * vp[i] - s * vq[i];
                v[q][i] = s * vp[i] + c * vq[i];
            }
        }
    }
}

WavefunctionDensity::WavefunctionDensity(const CartesianGaussianWavefunction& source,
                                        const std::vector<GaussianPrimitiveScreen>& primitiveScreens)
    : wavefunction(source), screens(primitiveScreens), centers(source.centersBohr.size()) {
    basis.reserve(wavefunction.primitives.size());
}

template<bool Hessian>
Derivatives WavefunctionDensity::Evaluate(const Vector& p) {
    basis.clear();
    for (std::size_t i = 0; i < centers.size(); ++i) {
        const auto& center = wavefunction.centersBohr[i];
        const Vector offset{p[0] - center[0], p[1] - center[1], p[2] - center[2]};
        centers[i] = {offset, Dot(offset, offset)};
    }
    for (std::size_t i = 0; i < wavefunction.primitives.size(); ++i) {
        const auto& [threshold, limit] = screens[i];
        if (!std::isfinite(threshold)) continue;
        const auto& primitive = wavefunction.primitives[i];
        const auto& [offset, distanceSquared] = centers[primitive.center];
        if (distanceSquared > limit) continue;
        const double gaussian = std::exp(-primitive.exponent * distanceSquared);
        if (gaussian == 0) continue;
        std::array<Vector, 3> factors;
        for (int axis = 0; axis < 3; ++axis) {
            const int l = primitive.powers[axis];
            const double x = offset[axis];
            const double twiceExponent = 2 * primitive.exponent;
            // Derivatives of x^l exp(-a*x²), with the exponential factored out.
            std::array<double, 6> powers{1.0};
            for (int n = 1; n <= l; ++n) powers[n] = powers[n - 1] * x;
            const double polynomial = powers[l];
            const double first = l > 0 ? l * powers[l - 1] : 0.0;
            const double slope = -twiceExponent * x;
            factors[axis] = {polynomial, first + slope * polynomial, 0.0};
            if constexpr (Hessian) {
                const double second = l > 1 ? l * (l - 1) * powers[l - 2] : 0.0;
                factors[axis][2] = second + 2 * slope * first + (slope * slope - twiceExponent) * polynomial;
            }
        }
        const auto& [x, y, z] = factors;
        Components values{gaussian * x[0] * y[0] * z[0], gaussian * x[1] * y[0] * z[0],
                          gaussian * x[0] * y[1] * z[0], gaussian * x[0] * y[0] * z[1]};
        if constexpr (Hessian) {
            values[4] = gaussian * x[2] * y[0] * z[0];
            values[5] = gaussian * x[1] * y[1] * z[0];
            values[6] = gaussian * x[1] * y[0] * z[1];
            values[7] = gaussian * x[0] * y[2] * z[0];
            values[8] = gaussian * x[0] * y[1] * z[1];
            values[9] = gaussian * x[0] * y[0] * z[2];
        }
        // Omit primitive tails whose contribution to every orbital component is negligible.
        if (std::ranges::any_of(values, [threshold](double v) { return std::abs(v) > threshold; }))
            basis.push_back({i, values});
    }

    Derivatives density;
    for (const auto& orbital : wavefunction.orbitals) {
        Components components{};
        for (const auto& [index, primitive] : basis) {
            // WFN coefficients multiply raw Cartesian primitives.
            const double coefficient = orbital.coefficients[index];
            for (std::size_t i = 0; i < (Hessian ? 10 : 4); ++i) components[i] += coefficient * primitive[i];
        }
        const auto [value, dx, dy, dz, xx, xy, xz, yy, yz, zz] = components;
        const Vector gradient{dx, dy, dz};
        const Matrix hessian{{{xx, xy, xz}, {0, yy, yz}, {0, 0, zz}}};
        density.value += orbital.occupation * value * value;
        for (int i = 0; i < 3; ++i) {
            density.gradient[i] += 2 * orbital.occupation * value * gradient[i];
            if constexpr (Hessian)
                for (int j = i; j < 3; ++j)
                    density.hessian[i][j] += 2 * orbital.occupation *
                        (gradient[i] * gradient[j] + value * hessian[i][j]);
        }
    }
    density.hessian[1][0] = density.hessian[0][1];
    density.hessian[2][0] = density.hessian[0][2];
    density.hessian[2][1] = density.hessian[1][2];
    return density;
}

template Derivatives WavefunctionDensity::Evaluate<true>(const Vector&);
template Derivatives WavefunctionDensity::Evaluate<false>(const Vector&);

std::vector<GaussianPrimitiveScreen> ScreenPrimitives(const CartesianGaussianWavefunction& wavefunction) {
    std::vector<double> coefficients(wavefunction.primitives.size());
    for (const auto& orbital : wavefunction.orbitals)
        for (std::size_t i = 0; i < coefficients.size(); ++i)
            coefficients[i] = std::max(coefficients[i], std::abs(orbital.coefficients[i]));

    std::vector<GaussianPrimitiveScreen> screens;
    screens.reserve(coefficients.size());
    for (std::size_t i = 0; i < coefficients.size(); ++i) {
        const auto& primitive = wavefunction.primitives[i];
        const int l = primitive.powers[0] + primitive.powers[1] + primitive.powers[2];
        const double a = primitive.exponent;
        const double threshold = coefficients[i] > 0 ? 1e-16 / coefficients[i]
                                                     : std::numeric_limits<double>::infinity();
        // The maximum of r^k exp(-a*r²/2) is (k/(a*e))^(k/2).
        // Bound each derivative's polynomial with radial powers and use the
        // remaining half of the Gaussian to bound the distance of relevance.
        const auto moment = [a](int k) {
            if (k < 0) return 0.0;
            if (k == 0) return 1.0;
            return std::exp(0.5 * k * (std::log(k / a) - 1.0));
        };
        const double value = moment(l);
        const double first = l * moment(l - 1) + 2 * a * moment(l + 1);
        const double second = l * (l - 1) * moment(l - 2) + 2 * a * (2 * l + 1) * value +
                              4 * a * a * moment(l + 2);
        if (!std::isfinite(value) || !std::isfinite(first) || !std::isfinite(second)) {
            screens.push_back({threshold, std::numeric_limits<double>::infinity()});
            continue;
        }
        const double bound = std::max({value, first, second});
        // Allow slack at the boundary, and use the component test for extreme exponents.
        const double limit = 2 * (std::log(bound) - std::log(threshold) + 1) / a;
        screens.push_back({threshold, std::isfinite(limit) ? std::max(0.0, limit)
                                                          : std::numeric_limits<double>::infinity()});
    }
    return screens;
}
}
