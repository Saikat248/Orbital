#include "MoleculeGeometry.h"
#include "element_radii.h"

#include <cmath>
#include <limits>
#include <numbers>
#include <string_view>
#include <utility>

namespace {
// Covalent radii in angstroms from Cordero et al. (2008), doi:10.1039/B801115J.
// Use the sp3 value for carbon and the mean where spin-specific values are given.
constexpr std::pair<std::string_view, float> CovalentRadii[] = {
    {"H", 0.31f}, {"He", 0.28f}, {"Li", 1.28f}, {"Be", 0.96f}, {"B", 0.84f}, {"C", 0.76f},
    {"N", 0.71f}, {"O", 0.66f}, {"F", 0.57f}, {"Ne", 0.58f}, {"Na", 1.66f}, {"Mg", 1.41f},
    {"Al", 1.21f}, {"Si", 1.11f}, {"P", 1.07f}, {"S", 1.05f}, {"Cl", 1.02f}, {"Ar", 1.06f},
    {"K", 2.03f}, {"Ca", 1.76f}, {"Sc", 1.70f}, {"Ti", 1.60f}, {"V", 1.53f}, {"Cr", 1.39f},
    {"Mn", 1.50f}, {"Fe", 1.42f}, {"Co", 1.38f}, {"Ni", 1.24f}, {"Cu", 1.32f}, {"Zn", 1.22f},
    {"Ga", 1.22f}, {"Ge", 1.20f}, {"As", 1.19f}, {"Se", 1.20f}, {"Br", 1.20f}, {"Kr", 1.16f},
    {"Rb", 2.20f}, {"Sr", 1.95f}, {"Y", 1.90f}, {"Zr", 1.75f}, {"Nb", 1.64f}, {"Mo", 1.54f},
    {"Tc", 1.47f}, {"Ru", 1.46f}, {"Rh", 1.42f}, {"Pd", 1.39f}, {"Ag", 1.45f}, {"Cd", 1.44f},
    {"In", 1.42f}, {"Sn", 1.39f}, {"Sb", 1.39f}, {"Te", 1.38f}, {"I", 1.39f}, {"Xe", 1.40f},
    {"Cs", 2.44f}, {"Ba", 2.15f}, {"La", 2.07f}, {"Ce", 2.04f}, {"Pr", 2.03f}, {"Nd", 2.01f},
    {"Pm", 1.99f}, {"Sm", 1.98f}, {"Eu", 1.98f}, {"Gd", 1.96f}, {"Tb", 1.94f}, {"Dy", 1.92f},
    {"Ho", 1.92f}, {"Er", 1.89f}, {"Tm", 1.90f}, {"Yb", 1.87f}, {"Lu", 1.87f}, {"Hf", 1.75f},
    {"Ta", 1.70f}, {"W", 1.62f}, {"Re", 1.51f}, {"Os", 1.44f}, {"Ir", 1.41f}, {"Pt", 1.36f},
    {"Au", 1.36f}, {"Hg", 1.32f}, {"Tl", 1.45f}, {"Pb", 1.46f}, {"Bi", 1.48f}, {"Po", 1.40f},
    {"At", 1.50f}, {"Rn", 1.50f}, {"Fr", 2.60f}, {"Ra", 2.21f}, {"Ac", 2.15f}, {"Th", 2.06f},
    {"Pa", 2.00f}, {"U", 1.96f}, {"Np", 1.90f}, {"Pu", 1.87f}, {"Am", 1.80f}, {"Cm", 1.69f},
};

float FindCovalentRadius(std::string_view symbol) {
    for (const auto& [element, radius] : CovalentRadii) {
        if (symbol == element) return radius;
    }
    return 0.0f;
}

struct BondRadii {
    float covalent;
    float legacy;
};

float SquaredDistance(const Atom& a, const Atom& b) {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    const float dz = a.z - b.z;
    return dx * dx + dy * dy + dz * dz;
}

Position3 Subtract(Position3 a, Position3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

float Dot(Position3 a, Position3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Position3 Cross(Position3 a, Position3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

Position3 Normalize(Position3 value) {
    const float length = std::sqrt(Dot(value, value));
    return length == 0.0f ? value : Position3{value.x / length, value.y / length, value.z / length};
}
}

Position3 CenterOfMolecule(const std::vector<Atom>& atoms) {
    Position3 center = {0.0f, 0.0f, 0.0f};
    if (atoms.empty()) return center;
    for (const Atom& atom : atoms) {
        center.x += atom.x;
        center.y += atom.y;
        center.z += atom.z;
    }
    center.x /= atoms.size();
    center.y /= atoms.size();
    center.z /= atoms.size();

    return center;
}

float CalculateDistance(const Atom& a, const Atom& b) {
    return std::sqrt(SquaredDistance(a, b));
}

float CalculateBondAngle(const Atom& a, const Atom& b, const Atom& c) {
    const Position3 first = Subtract({a.x, a.y, a.z}, {b.x, b.y, b.z});
    const Position3 second = Subtract({c.x, c.y, c.z}, {b.x, b.y, b.z});
    if (Dot(first, first) == 0.0f || Dot(second, second) == 0.0f) {
        return std::numeric_limits<float>::quiet_NaN();
    }
    const auto cross = Cross(first, second);
    return std::atan2(std::sqrt(Dot(cross, cross)), Dot(first, second)) * (180.0f / std::numbers::pi_v<float>);
}

void CalculateBonds(const std::vector<Atom>& atoms, std::vector<Bond>& bonds) {
    constexpr float covalentRadiusFactor = 1.22f;
    constexpr float legacyTolerance = 0.50f;
    bonds.clear();
    std::vector<BondRadii> radii;
    radii.reserve(atoms.size());
    for (const Atom& atom : atoms) {
        radii.push_back({FindCovalentRadius(atom.type), getAtomicRadius(atom.type) * 40.0f / 100.0f});
    }
    for (size_t i = 0; i < atoms.size(); ++i) {
        for (size_t j = i + 1; j < atoms.size(); ++j) {
            // Keep legacy connectivity for labels absent from the covalent-radius table.
            const float cutoff = radii[i].covalent > 0.0f && radii[j].covalent > 0.0f
                ? covalentRadiusFactor * (radii[i].covalent + radii[j].covalent)
                : radii[i].legacy + radii[j].legacy + legacyTolerance;
            const float distanceSquared = SquaredDistance(atoms[i], atoms[j]);

            if (distanceSquared <= cutoff * cutoff) {
                bonds.push_back({static_cast<int>(i), static_cast<int>(j), std::sqrt(distanceSquared)});
            }
        }
    }
}


float CalculateDihedralAngle(const Atom& A, const Atom& B, const Atom& C, const Atom& D) {
    Position3 p1 = { A.x, A.y, A.z };
    Position3 p2 = { B.x, B.y, B.z };
    Position3 p3 = { C.x, C.y, C.z };
    Position3 p4 = { D.x, D.y, D.z };

    // Vectors between points
    Position3 b1 = Subtract(p2, p1);
    Position3 b2 = Subtract(p3, p2);
    Position3 b3 = Subtract(p4, p3);

    // Normalize b2 for projection
    Position3 b2n = Normalize(b2);

    // Normals to the planes
    Position3 n1 = Cross(b1, b2);
    Position3 n2 = Cross(b2, b3);
    if (Dot(n1, n1) == 0.0f || Dot(n2, n2) == 0.0f) {
        return std::numeric_limits<float>::quiet_NaN();
    }

    // Orthogonal vector to n1 in the plane of n1 and b2
    Position3 m1 = Cross(n1, b2n);

    // Dihedral angle (signed)
    float x = Dot(n1, n2);
    float y = Dot(m1, n2);
    float angle = std::atan2(y, x);  // Radians

    return angle * (180.0f / std::numbers::pi_v<float>);  // Convert to degrees
}
