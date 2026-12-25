#pragma once

#include "MoleculeData.h"

#include <utility>

namespace DensityField {
using Vector = std::array<double, 3>;
using Matrix = std::array<Vector, 3>;

inline double Dot(const Vector& a, const Vector& b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

inline Vector Cross(const Vector& a, const Vector& b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

inline bool CanSampleElectronDensity(CubeFieldType type, bool confirmedUnknown) {
    return type == CubeFieldType::ElectronDensity || (type == CubeFieldType::Unknown && confirmedUnknown);
}

struct Derivatives {
    double value = 0;
    Vector gradient{};
    Matrix hessian{};
};

struct GaussianPrimitiveScreen {
    double threshold;
    double maxDistanceSquared;
};

void Diagonalize(Matrix& h, double scale, Matrix* directions = nullptr);
std::vector<GaussianPrimitiveScreen> ScreenPrimitives(const CartesianGaussianWavefunction& wavefunction);

class WavefunctionDensity {
public:
    WavefunctionDensity(const CartesianGaussianWavefunction& source,
                        const std::vector<GaussianPrimitiveScreen>& primitiveScreens);

    template<bool Hessian = true>
    Derivatives Evaluate(const Vector& p);

private:
    using Components = std::array<double, 10>;
    struct CenterSample {
        Vector offset;
        double distanceSquared;
    };

    const CartesianGaussianWavefunction& wavefunction;
    const std::vector<GaussianPrimitiveScreen>& screens;
    std::vector<CenterSample> centers;
    std::vector<std::pair<std::size_t, Components>> basis;
};
}
