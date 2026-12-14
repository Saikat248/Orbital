#pragma once

#include "core/MoleculeData.h"
#include "raylib.h"

#include <cstddef>
#include <span>

class ShaderAssets;

inline constexpr Vector3 AtomPosition(const Atom& atom) {
    return {atom.x, atom.y, atom.z};
}

void DrawMeasurementGuides(std::span<const Atom> atoms, std::span<const std::size_t> measuredAtoms);
void DrawCoordinateAxes(const ShaderAssets& assets, Quaternion rotation, float aspect);
