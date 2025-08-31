//
// Created by Saikat Roy on 29/08/25.
//

#ifndef DEFAULTVIEWINDOW_H
#define DEFAULTVIEWINDOW_H
#include "raylib.h"


class DefaultViewWindow {
public:
    bool Open = false;
    RenderTexture ViewTexture;
    Camera3D Camera = {0};

    virtual void Setup() = 0;
    virtual void Shutdown() = 0;
    virtual void Show() = 0;
    virtual void Update() = 0;
    bool Focused = false;
    Rectangle ContentRect = { 0 };
};



#endif //DEFAULTVIEWINDOW_H
