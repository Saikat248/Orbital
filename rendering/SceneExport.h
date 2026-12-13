#pragma once

#include "raylib.h"

#include <optional>
#include <string>

enum class SceneExportFormat { Png, Pdf };

struct SceneExportSettings {
    float shininess = 1.0f;
    float brightness = 1.0f;
    float contrast = 1.0f;
    float fillLight = 1.0f;
    float lightAngle = 0.0f;
    float depthFade = 0.65f;
    int paddingPercent = 5;

    bool operator==(const SceneExportSettings&) const = default;
};

// Content bounds in screen coordinates, measured from the top left of a GPU capture.
std::optional<Rectangle> SceneContentBounds(Image capture);

// The render target contains premultiplied RGBA in OpenGL row order.
bool WriteSceneExport(Image capture, int sampleScale, const std::string& path, SceneExportFormat format,
                      int paddingPercent = 5);
