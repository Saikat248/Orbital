//
// Created by Saikat Roy on 30/08/25.
//

#ifndef MOUSECONTROL_H
#define MOUSECONTROL_H
#include "ranlib.h"

void MouseRotation(Vector2 &lastMousePos, Vector2 &mousePos, bool &rotationMode, bool &isDragging, bool &Focused, bool &mouseInWindow, bool &windowHovered, Quaternion &rotation);
void MouseZoom(bool &mouseInWindow, bool &Focused, bool &windowHovered, Camera3D &Camera);






#endif //MOUSECONTROL_H
