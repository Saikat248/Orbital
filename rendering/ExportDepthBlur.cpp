#include "ExportDepthBlur.h"

#include "ShinyShaderSource.h"
#include "rlgl.h"

#include <algorithm>

bool ExportDepthBlur::Prepare(int width, int height) {
    if (!shader.id) {
        shader = LoadShaderFromMemory(nullptr, OrbitalDepthBlurShader);
        depthLocation = GetShaderLocation(shader, "sceneDepth");
        clipLocation = GetShaderLocation(shader, "clipRange");
        focusLocation = GetShaderLocation(shader, "focusRange");
        stepLocation = GetShaderLocation(shader, "blurStep");
    }
    if (depthLocation < 0 || clipLocation < 0 || focusLocation < 0 || stepLocation < 0) return false;
    if (source.id && source.texture.width == width && source.texture.height == height) return true;
    if (source.id) UnloadRenderTexture(source);

    source = {};
    source.id = rlLoadFramebuffer();
    if (!source.id) return false;
    source.texture = {rlLoadTexture(nullptr, width, height, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1),
                      width, height, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    source.depth = {rlLoadTextureDepth(width, height, false), width, height, 1, 0};
    rlFramebufferAttach(source.id, source.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
    rlFramebufferAttach(source.id, source.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
    if (!source.texture.id || !source.depth.id || !rlFramebufferComplete(source.id)) {
        UnloadRenderTexture(source);
        source = {};
        return false;
    }
    SetTextureFilter(source.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(source.texture, TEXTURE_WRAP_CLAMP);
    return true;
}

void ExportDepthBlur::Draw(float focusDepth, float depthRange, float amount, bool transparent) const {
    const Vector2 nearFar{static_cast<float>(rlGetCullDistanceNear()), static_cast<float>(rlGetCullDistanceFar())};
    const Vector2 focus{focusDepth, depthRange};
    const float radius = std::max(source.texture.width, source.texture.height) * 0.008f * amount;
    const Vector2 step{radius / source.texture.width, radius / source.texture.height};

    // The source already contains premultiplied RGBA.
    rlSetBlendFactorsSeparate(RL_ONE, RL_ONE_MINUS_SRC_ALPHA, transparent ? RL_ONE : RL_ZERO,
                              transparent ? RL_ONE_MINUS_SRC_ALPHA : RL_ONE, RL_FUNC_ADD, RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM_SEPARATE);
    BeginShaderMode(shader);
    SetShaderValueTexture(shader, depthLocation, source.depth);
    SetShaderValue(shader, clipLocation, &nearFar, SHADER_UNIFORM_VEC2);
    SetShaderValue(shader, focusLocation, &focus, SHADER_UNIFORM_VEC2);
    SetShaderValue(shader, stepLocation, &step, SHADER_UNIFORM_VEC2);
    DrawTextureRec(source.texture, {0, 0, static_cast<float>(source.texture.width),
                                   -static_cast<float>(source.texture.height)}, {}, WHITE);
    EndShaderMode();
    EndBlendMode();
}

void ExportDepthBlur::ReleaseSource() {
    if (source.id) UnloadRenderTexture(source);
    source = {};
}

void ExportDepthBlur::Unload() {
    ReleaseSource();
    if (shader.id) UnloadShader(shader);
}
