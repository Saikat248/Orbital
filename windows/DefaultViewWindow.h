//
// Created by Saikat Roy on 29/08/25.
//

#ifndef DEFAULTDOCUMENTWINDOW_H
#define DEFAULTDOCUMENTWINDOW_H
#include "raylib.h"


class DefaultDocumentWindow {
public:
    bool Open = false;
    RenderTexture ViewTexture;

    virtual void Setup() {
        Camera3D Camera = {0};
        Camera.fovy = 45;
        Camera.position =  (Vector3){ 0.0f, 0.0f, 20.0f };
        Camera.up = (Vector3){ 0.0f, 1.0f, 0.0f };
        Camera.projection = CAMERA_PERSPECTIVE;
    }
    virtual void Shutdown() = 0;
    virtual void Show() = 0;
    virtual void Update() = 0;
    bool Focused = false;
    Rectangle ContentRect = { 0 };
};



#endif //DEFAULTDOCUMENTWINDOW_H
