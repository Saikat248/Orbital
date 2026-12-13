#pragma once

#include "raylib.h"

class ExportDepthBlur {
public:
    bool Prepare(int width, int height);
    RenderTexture2D Source() const { return source; }
    void Draw(float focusDepth, float depthRange, float amount, bool transparent) const;
    void ReleaseSource();
    void Unload();

private:
    RenderTexture2D source{};
    Shader shader{};
    int depthLocation = -1;
    int clipLocation = -1;
    int focusLocation = -1;
    int stepLocation = -1;
};
