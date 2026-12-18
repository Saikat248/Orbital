//
// Created by Saikat Roy on 30/08/25.
//

#ifndef MOUSECONTROL_H
#define MOUSECONTROL_H
#include "raylib.h"

#include <optional>

void MouseRotation(std::optional<Vector2>& lastPosition, Vector2 mousePosition, bool enabled,
                   bool canStartDrag, bool mouseInWindow, bool& dragging, Quaternion& target,
                   Quaternion& rotation);
void SetZoomDistance(Camera3D& camera, float distance, float maxZoom);
void MouseZoom(bool &mouseInWindow, bool &Focused, bool &windowHovered, Camera3D &Camera, float maxZoom);
void MousePan(Vector2 &lastMousePos, Vector2 &mousePos, bool &rotationMode, bool &isPanning,
              bool &Focused, bool &mouseInWindow, bool &windowHovered, Camera3D &Camera,
              float viewportHeight);






#endif //MOUSECONTROL_H
