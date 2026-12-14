//
// Created by Saikat Roy on 30/08/25.
//

#include "raylib.h"
#include "raymath.h"
#include "MouseControl.h"

#include <cmath>

void MouseRotation(std::optional<Vector2>& lastPosition, Vector2 mousePosition, bool enabled,
                   bool canStartDrag, bool mouseInWindow, bool& dragging, Quaternion& target,
                   Quaternion& rotation) {
    if (!enabled) {
        dragging = false;
        lastPosition.reset();
        target = rotation;
        return;
    }

    if (canStartDrag && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
        dragging = true;
        lastPosition = mousePosition;
        target = rotation;
    }
    if (dragging && mouseInWindow) {
        if (lastPosition) {
            const Vector2 delta = Vector2Subtract(mousePosition, *lastPosition);
            if (delta.x != 0.0f || delta.y != 0.0f) {
                constexpr float radiansPerPixel = 0.04f;
                const Quaternion pitch = QuaternionFromAxisAngle({1, 0, 0}, delta.y * radiansPerPixel);
                const Quaternion yaw = QuaternionFromAxisAngle({0, 1, 0}, delta.x * radiansPerPixel);
                target = QuaternionNormalize(QuaternionMultiply(QuaternionMultiply(pitch, yaw), target));
            }
        }
        lastPosition = mousePosition;
    } else {
        lastPosition.reset();
    }
    if (!IsMouseButtonDown(MOUSE_LEFT_BUTTON)) dragging = false;

    // Ease toward the pointer's orientation, then stop redrawing once it settles.
    constexpr float smoothingTime = 0.012f;
    constexpr float settleDistanceSquared = 1e-7f;
    if (Vector4DotProduct(rotation, target) < 0.0f) target = Vector4Scale(target, -1.0f);
    if (Vector4DistanceSqr(rotation, target) <= settleDistanceSquared) {
        rotation = target;
    } else {
        const float blend = 1.0f - std::exp(-GetFrameTime() / smoothingTime);
        rotation = QuaternionNlerp(rotation, target, blend);
    }
}

void MouseZoom(bool &mouseInWindow, bool &Focused, bool &windowHovered, Camera3D &Camera) {
    // Handle zoom - also check if mouse is in window and window is focused
    const float ZoomSpeed = 1.0f;
    float minZoom = 2.0f; // Minimum distance from target
    float maxZoom = 50.0f; // Maximum distance from target
    float wheelMove = GetMouseWheelMove();
    if (wheelMove != 0.0f && mouseInWindow && (Focused || windowHovered)) {
        Vector3 direction = Vector3Subtract(Camera.position, Camera.target);
        float distance = Vector3Length(direction);
        direction = Vector3Normalize(direction);
        // Calculate proposed new distance
        float newDistance = distance - wheelMove * ZoomSpeed;
        // Clamp the distance
        newDistance = Clamp(newDistance, minZoom, maxZoom);
        Camera.position = Vector3Add(Camera.target, Vector3Scale(direction, newDistance));
    }
}

void MousePan(Vector2 &lastMousePos, Vector2 &mousePos, bool &rotationMode, bool &isPanning,
              bool &Focused, bool &mouseInWindow, bool &windowHovered, Camera3D &Camera,
              float viewportHeight) {
    if (rotationMode && IsMouseButtonPressed(MOUSE_RIGHT_BUTTON) && mouseInWindow && (Focused || windowHovered)) {
        isPanning = true;
        lastMousePos = mousePos;
    } else if (IsMouseButtonReleased(MOUSE_RIGHT_BUTTON)) {
        isPanning = false;
    }

    if (!isPanning || !mouseInWindow || viewportHeight <= 0.0f) return;

    const Vector2 delta{mousePos.x - lastMousePos.x, mousePos.y - lastMousePos.y};
    if (Vector2LengthSqr(delta) > 0.0f) {
        const Vector3 forward = Vector3Normalize(Vector3Subtract(Camera.target, Camera.position));
        const Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, Camera.up));
        const Vector3 up = Vector3Normalize(Vector3CrossProduct(right, forward));
        const float distance = Vector3Distance(Camera.position, Camera.target);
        const float worldUnitsPerPixel = 2.0f * distance * std::tan(Camera.fovy * DEG2RAD * 0.5f) / viewportHeight;
        const Vector3 translation = Vector3Add(
            Vector3Scale(right, -delta.x * worldUnitsPerPixel),
            Vector3Scale(up, delta.y * worldUnitsPerPixel));
        Camera.position = Vector3Add(Camera.position, translation);
        Camera.target = Vector3Add(Camera.target, translation);
    }
    lastMousePos = mousePos;
}
