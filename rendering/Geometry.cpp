#include "Geometry.h"

#include "ShaderAssets.h"
#include "raymath.h"
#include "rlgl.h"

#include <algorithm>
#include <array>
#include <cmath>

void DrawCylinderBetweenPoints(Vector3 a, Vector3 b, float radius, Color color) {
    Vector3 dir = Vector3Subtract(b, a);
    float height = Vector3Length(dir);

    if (height < 0.0001f) return;  // Avoid degenerate bonds

    Vector3 up = { 0.0f, 1.0f, 0.0f };
    Vector3 axis = Vector3CrossProduct(up, dir);
    float angle = acosf(Vector3DotProduct(Vector3Normalize(up), Vector3Normalize(dir))) * RAD2DEG;

    Vector3 mid = Vector3Add(a, Vector3Scale(dir, 0.5f));

    rlPushMatrix();
    rlTranslatef(mid.x, mid.y, mid.z);
    if (Vector3Length(axis) > 0.001f)
        rlRotatef(angle, axis.x, axis.y, axis.z);

    DrawCylinderEx(Vector3{ 0, -height / 2, 0 }, Vector3{ 0, height / 2, 0 }, radius, radius, 8, color);
    rlPopMatrix();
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
    constexpr float axisLength = 0.35f;
    constexpr float shaftLength = axisLength - ShaderAssets::AxisArrowheadLength;
    constexpr float shaftScale = 0.015f / BallAndStickRender::BondMeshRadius;
    const Camera3D camera{{0, 0, 4}, {}, {0, 1, 0}, 45.0f, CAMERA_PERSPECTIVE};
    const float halfWidth = camera.position.z * std::tan(camera.fovy * DEG2RAD / 2.0f) * aspect;

    assets.SetViewPos(camera.position);
    assets.SetLightDir(Vector3Normalize({-0.4f, -0.65f, -1.0f}));
    BeginMode3D(camera);
    rlPushMatrix();
    rlTranslatef(-std::clamp(halfWidth - 0.4f, 0.0f, 2.0f), -1.3f, 0.0f);
    rlMultMatrixf(MatrixToFloat(QuaternionToMatrix(rotation)));
    for (const auto& axis : axes) {
        assets.SetBaseColor(axis.color);
        DrawModelEx(assets.bondModel, {}, axis.rotationAxis, axis.rotationDegrees,
                    {shaftScale, shaftLength, shaftScale}, axis.color);
        DrawModelEx(assets.axisArrowhead, Vector3Scale(axis.direction, shaftLength), axis.rotationAxis,
                    axis.rotationDegrees, {1, 1, 1}, axis.color);
    }
    rlPopMatrix();
    EndMode3D();
}
