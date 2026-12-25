#pragma once

#include "core/MoleculeData.h"
#include "raylib.h"

#include <optional>
#include <span>

class ShaderAssets;

struct IsosurfaceAppearance {
    Color positive{80, 145, 255, 255};
    Color negative{255, 105, 115, 255};
    float opacity = 1.0f;
};

class CubeOrbitalSurface {
public:
    CubeOrbitalSurface() = default;
    CubeOrbitalSurface(const CubeOrbitalSurface&) = delete;
    CubeOrbitalSurface& operator=(const CubeOrbitalSurface&) = delete;
    ~CubeOrbitalSurface();

    void Load(const CubeGrid& grid, float cutoff, Shader shader);
    void LoadMapped(const CubeGrid& grid, std::span<const float> mapping, float cutoff, Shader shader);
    void Unload();
    void Draw(const ShaderAssets& assets, const IsosurfaceAppearance& appearance,
              std::optional<Vector2> colorRange = std::nullopt) const;
    void ExpandDepthRange(Vector3 direction, float offset, float& nearDepth, float& farDepth) const;
    bool IsLoaded() const { return positive.meshCount > 0 || negative.meshCount > 0; }

private:
    Model positive{};
    Model negative{};
};
