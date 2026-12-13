#pragma once

#include "raylib.h"

class ShaderAssets;

void DrawCylinderBetweenPoints(Vector3 a, Vector3 b, float radius, Color color);
void DrawCoordinateAxes(const ShaderAssets& assets, Quaternion rotation, float aspect);
