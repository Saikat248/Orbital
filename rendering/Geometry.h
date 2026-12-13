#pragma once

#include "loader.h"
#include "raylib.h"

#include <cstddef>
#include <span>

class ShaderAssets;

inline constexpr Color MeasurementColor{255, 190, 76, 255};

void DrawMeasurementGuides(std::span<const Atom> atoms, std::span<const std::size_t> measuredAtoms);
void DrawCoordinateAxes(const ShaderAssets& assets, Quaternion rotation, float aspect);
