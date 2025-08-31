//
// Created by Saikat Roy on 30/08/25.
//

#include "raylib.h"
#include "raymath.h"
#include "MouseControl.h"

void MouseRotation(Vector2 &lastMousePos, Vector2 &mousePos, bool &rotationMode, bool &isDragging, bool &Focused, bool &mouseInWindow, bool &windowHovered, Quaternion &rotation) {

    const float sensitivity = 4.0f;
    // Handle rotation - Use ImGui mouse position relative to the child window

    // Check if mouse is within the child window bounds

    if (rotationMode && IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && mouseInWindow && (Focused || windowHovered)) {
        isDragging = true;
        lastMousePos = mousePos;
    } else if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON)) {
        isDragging = false;
    }
    if (isDragging && mouseInWindow) {
        // Use a simpler, more stable rotation method
        Vector2 mouseDelta = {mousePos.x - lastMousePos.x, mousePos.y - lastMousePos.y};

        // Only rotate if there's significant movement
        if (Vector2Length(mouseDelta) > 0.5f) {
            // Convert mouse movement to rotation angles
            float rotationX = mouseDelta.y * sensitivity * 0.01f;
            // Vertical mouse movement -> rotation around X axis
            float rotationY = mouseDelta.x * sensitivity * 0.01f;
            // Horizontal mouse movement -> rotation around Y axis

            // Create rotation quaternions for each axis
            Quaternion qx = QuaternionFromAxisAngle((Vector3){1, 0, 0}, rotationX);
            Quaternion qy = QuaternionFromAxisAngle((Vector3){0, 1, 0}, rotationY);

            // Combine rotations
            Quaternion deltaRotation = QuaternionMultiply(qx, qy);
            rotation = QuaternionMultiply(deltaRotation, rotation);
            rotation = QuaternionNormalize(rotation);
        }
        lastMousePos = mousePos;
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