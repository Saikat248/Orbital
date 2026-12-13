#include "Geometry.h"

#include "ShaderAssets.h"
#include "raymath.h"
#include "rlgl.h"

#include <algorithm>
#include <array>
#include <cmath>

void DrawMeasurementGuides(std::span<const Atom> atoms, std::span<const std::size_t> measuredAtoms) {
    if (measuredAtoms.size() < 2) return;
    rlDrawRenderBatchActive();
    rlDisableDepthTest();
    constexpr int segments = 20;
    for (std::size_t i = 1; i < measuredAtoms.size(); ++i) {
        const auto& a = atoms[measuredAtoms[i - 1]];
        const auto& b = atoms[measuredAtoms[i]];
        const Vector3 start{a.x, a.y, a.z};
        const Vector3 end{b.x, b.y, b.z};
        if (Vector3DistanceSqr(start, end) == 0.0f) continue;
        for (int j = 0; j < segments; j += 2) {
            DrawCylinderEx(Vector3Lerp(start, end, static_cast<float>(j) / segments),
                           Vector3Lerp(start, end, static_cast<float>(j + 1) / segments),
                           0.035f, 0.035f, 8, MeasurementColor);
        }
    }
    rlDrawRenderBatchActive();
    rlEnableDepthTest();
}

void DrawCoordinateAxes(const ShaderAssets& assets, Quaternion rotation, float aspect) {
    struct Axis {
        Vector3 direction;
        Vector3 rotationAxis;
        float rotationDegrees;
        Color color;
    };
    const std::array axes{
        Axis{{1, 0, 0}, {0, 0, 1}, -90.0f, RED},
        Axis{{0, 1, 0}, {0, 1, 0}, 0.0f, GREEN},
        Axis{{0, 0, 1}, {1, 0, 0}, 90.0f, BLUE},
    };
    constexpr float axisLength = 0.30f;
    constexpr float shaftLength = axisLength - ShaderAssets::AxisArrowheadLength;
    constexpr float shaftScale = 0.015f / BallAndStickRender::BondMeshRadius;
    constexpr float arrowheadScale = 0.85f;
    const Camera3D camera{{0, 0, 4}, {}, {0, 1, 0}, 45.0f, CAMERA_PERSPECTIVE};
    const float halfHeight = camera.position.z * std::tan(camera.fovy * DEG2RAD / 2.0f);
    const float halfWidth = halfHeight * aspect;
    constexpr float edgeInset = 0.03f;

    assets.SetViewPos(camera.position);
    assets.SetLightDir(Vector3Normalize({-0.4f, -0.65f, -1.0f}));
    BeginMode3D(camera);
    rlPushMatrix();
    rlTranslatef(-std::max(halfWidth - axisLength - edgeInset, 0.0f),
                 -std::max(halfHeight - axisLength - edgeInset, 0.0f), 0.0f);
    rlMultMatrixf(MatrixToFloat(QuaternionToMatrix(rotation)));
    for (const auto& axis : axes) {
        assets.SetBaseColor(axis.color);
        DrawModelEx(assets.bondModel, {}, axis.rotationAxis, axis.rotationDegrees,
                    {shaftScale, shaftLength, shaftScale}, axis.color);
        DrawModelEx(assets.axisArrowhead, Vector3Scale(axis.direction, shaftLength), axis.rotationAxis,
                    axis.rotationDegrees, {arrowheadScale, arrowheadScale, arrowheadScale}, axis.color);
    }
    rlPopMatrix();
    EndMode3D();
}
