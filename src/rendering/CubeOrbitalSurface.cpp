#include "CubeOrbitalSurface.h"
#include "ShaderAssets.h"

#include "raymath.h"
#include "rlgl.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace {
struct Point {
    Vector3 position;
    float value;
    Vector3 outwardGradient;
    float mappedValue;
};

struct SurfaceVertex {
    Vector3 position;
    Vector3 normal;
    float mappedValue;
};

Vector3 GridPosition(const CubeGrid& grid, int x, int y, int z) {
    const auto& origin = grid.origin;
    const auto& a = grid.axes[0];
    const auto& b = grid.axes[1];
    const auto& c = grid.axes[2];
    return {origin.x + x * a.x + y * b.x + z * c.x,
            origin.y + x * a.y + y * b.y + z * c.y,
            origin.z + x * a.z + y * b.z + z * c.z};
}

struct SurfaceMesh {
    std::vector<Vector3> vertices;
    std::vector<Vector3> normals;
    std::vector<float> mapping;
    bool mapped;
};

Mesh MakeMesh(const SurfaceMesh& surface) {
    const auto& [vertices, normals, mapping, mapped] = surface;
    Mesh mesh{};
    mesh.vertexCount = static_cast<int>(vertices.size());
    mesh.triangleCount = mesh.vertexCount / 3;
    mesh.vertices = static_cast<float*>(MemAlloc(static_cast<unsigned int>(vertices.size() * 3 * sizeof(float))));
    mesh.normals = static_cast<float*>(MemAlloc(static_cast<unsigned int>(normals.size() * 3 * sizeof(float))));
    if (mapped) mesh.texcoords = static_cast<float*>(MemAlloc(static_cast<unsigned int>(mapping.size() * 2 * sizeof(float))));
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        mesh.vertices[i * 3] = vertices[i].x;
        mesh.vertices[i * 3 + 1] = vertices[i].y;
        mesh.vertices[i * 3 + 2] = vertices[i].z;
        mesh.normals[i * 3] = normals[i].x;
        mesh.normals[i * 3 + 1] = normals[i].y;
        mesh.normals[i * 3 + 2] = normals[i].z;
        if (mapped) {
            // Pass the signed-density scalar as a floating-point vertex attribute.
            mesh.texcoords[i * 2] = mapping[i];
            mesh.texcoords[i * 2 + 1] = 0;
        }
    }
    UploadMesh(&mesh, false);
    return mesh;
}

void AddTriangle(SurfaceMesh& surface, SurfaceVertex a, SurfaceVertex b, SurfaceVertex c, Vector3 outward) {
    Vector3 normal = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b.position, a.position),
                                                          Vector3Subtract(c.position, a.position)));
    if (Vector3LengthSqr(normal) < 0.5f) return;
    if (Vector3DotProduct(normal, outward) < 0.0f) {
        std::swap(b, c);
        normal = Vector3Negate(normal);
    }
    for (const auto& vertex : {a, b, c}) {
        surface.vertices.push_back(vertex.position);
        surface.normals.push_back(Vector3LengthSqr(vertex.normal) > 0.5f ? vertex.normal : normal);
        if (surface.mapped) surface.mapping.push_back(vertex.mappedValue);
    }
}

SurfaceVertex Intersect(const Point& a, const Point& b, float level) {
    const float denominator = b.value - a.value;
    const float t = std::abs(denominator) < 1.0e-30f ? 0.5f
        : std::clamp((level - a.value) / denominator, 0.0f, 1.0f);
    return {Vector3Lerp(a.position, b.position, t),
            Vector3Normalize(Vector3Lerp(a.outwardGradient, b.outwardGradient, t)),
            std::lerp(a.mappedValue, b.mappedValue, t)};
}

bool IsInside(float value, float level, bool insideAbove) {
    return insideAbove ? value >= level : value <= level;
}

void PolygonizeTetra(const std::array<Point, 4>& tetra, float level, bool insideAbove, SurfaceMesh& surface) {
    std::array<int, 4> inside{};
    std::array<int, 4> outside{};
    int inCount = 0, outCount = 0;
    for (int i = 0; i < 4; ++i) {
        if (IsInside(tetra[i].value, level, insideAbove)) inside[inCount++] = i;
        else outside[outCount++] = i;
    }
    if (inCount == 0 || inCount == 4) return;
    const Vector3 outward = Vector3Subtract(tetra[outside[0]].position, tetra[inside[0]].position);
    if (inCount == 1) {
        AddTriangle(surface, Intersect(tetra[inside[0]], tetra[outside[0]], level),
                    Intersect(tetra[inside[0]], tetra[outside[1]], level),
                    Intersect(tetra[inside[0]], tetra[outside[2]], level), outward);
    } else if (inCount == 3) {
        AddTriangle(surface, Intersect(tetra[inside[0]], tetra[outside[0]], level),
                    Intersect(tetra[inside[2]], tetra[outside[0]], level),
                    Intersect(tetra[inside[1]], tetra[outside[0]], level), outward);
    } else {
        const auto a = Intersect(tetra[inside[0]], tetra[outside[0]], level);
        const auto b = Intersect(tetra[inside[0]], tetra[outside[1]], level);
        const auto c = Intersect(tetra[inside[1]], tetra[outside[0]], level);
        const auto d = Intersect(tetra[inside[1]], tetra[outside[1]], level);
        AddTriangle(surface, a, b, c, outward);
        AddTriangle(surface, b, d, c, outward);
    }
}

Model BuildSurface(const CubeGrid& grid, float level, bool insideAbove, std::span<const float> mapping = {}) {
    constexpr std::array<std::array<int, 4>, 6> tetrahedra{{
        {{0, 1, 2, 6}}, {{0, 2, 3, 6}}, {{0, 3, 7, 6}},
        {{0, 7, 4, 6}}, {{0, 4, 5, 6}}, {{0, 5, 1, 6}}
    }};
    constexpr std::array<std::array<int, 3>, 8> corners{{
        {{0, 0, 0}}, {{1, 0, 0}}, {{1, 1, 0}}, {{0, 1, 0}},
        {{0, 0, 1}}, {{1, 0, 1}}, {{1, 1, 1}}, {{0, 1, 1}}
    }};
    const auto [nx, ny, nz] = grid.dimensions;
    SurfaceMesh surface{{}, {}, {}, !mapping.empty()};
    // Cube values are stored with Z varying fastest, then Y, then X.
    const auto index = [=](int x, int y, int z) {
        return (static_cast<std::size_t>(x) * ny + y) * nz + z;
    };
    const auto axis = [&grid](int i) {
        const auto& a = grid.axes[i];
        return Vector3{a.x, a.y, a.z};
    };
    // Convert grid derivatives to world space, including for skewed or reflected grids.
    const Vector3 dualX = Vector3CrossProduct(axis(1), axis(2));
    const Vector3 dualY = Vector3CrossProduct(axis(2), axis(0));
    const Vector3 dualZ = Vector3CrossProduct(axis(0), axis(1));
    const float determinant = Vector3DotProduct(axis(0), dualX);
    if (determinant == 0.0f) return {};
    // The determinant's magnitude cancels when we normalize the interpolated gradient.
    const float outwardSign = std::copysign(1.0f, determinant) * (insideAbove ? -1.0f : 1.0f);
    const auto gradient = [&](int x, int y, int z) {
        const int x0 = std::max(x - 1, 0), x1 = std::min(x + 1, nx - 1);
        const int y0 = std::max(y - 1, 0), y1 = std::min(y + 1, ny - 1);
        const int z0 = std::max(z - 1, 0), z1 = std::min(z + 1, nz - 1);
        const float dx = (grid.values[index(x1, y, z)] - grid.values[index(x0, y, z)]) / (x1 - x0);
        const float dy = (grid.values[index(x, y1, z)] - grid.values[index(x, y0, z)]) / (y1 - y0);
        const float dz = (grid.values[index(x, y, z1)] - grid.values[index(x, y, z0)]) / (z1 - z0);
        const Vector3 world = Vector3Add(Vector3Scale(dualX, dx),
                                       Vector3Add(Vector3Scale(dualY, dy), Vector3Scale(dualZ, dz)));
        return Vector3Scale(world, outwardSign);
    };
    for (int x = 0; x + 1 < nx; ++x) for (int y = 0; y + 1 < ny; ++y) for (int z = 0; z + 1 < nz; ++z) {
        std::array<Point, 8> points{};
        int insideCount = 0;
        for (std::size_t i = 0; i < corners.size(); ++i) {
            const auto& offset = corners[i];
            const auto corner = index(x + offset[0], y + offset[1], z + offset[2]);
            const float value = grid.values[corner];
            points[i].value = value;
            if (surface.mapped) points[i].mappedValue = mapping[corner];
            insideCount += IsInside(value, level, insideAbove);
        }
        if (insideCount == 0 || insideCount == static_cast<int>(corners.size())) continue;
        for (std::size_t i = 0; i < corners.size(); ++i) {
            const int px = x + corners[i][0], py = y + corners[i][1], pz = z + corners[i][2];
            points[i].position = GridPosition(grid, px, py, pz);
            points[i].outwardGradient = gradient(px, py, pz);
        }
        for (const auto& tetra : tetrahedra) {
            PolygonizeTetra({points[tetra[0]], points[tetra[1]], points[tetra[2]], points[tetra[3]]},
                            level, insideAbove, surface);
        }
    }
    if (surface.vertices.empty()) return {};
    return LoadModelFromMesh(MakeMesh(surface));
}
}

CubeOrbitalSurface::~CubeOrbitalSurface() { Unload(); }

void CubeOrbitalSurface::Unload() {
    if (positive.meshCount > 0) UnloadModel(positive);
    if (negative.meshCount > 0) UnloadModel(negative);
    positive = {};
    negative = {};
}

void CubeOrbitalSurface::Load(const CubeGrid& grid, float cutoff, Shader shader) {
    Unload();
    const auto [nx, ny, nz] = grid.dimensions;
    if (nx < 2 || ny < 2 || nz < 2 || grid.values.size() != static_cast<std::size_t>(nx) * ny * nz) return;
    if (!(cutoff > 0.0f) || !std::isfinite(cutoff)) return;
    positive = BuildSurface(grid, cutoff, true);
    negative = BuildSurface(grid, -cutoff, false);
    if (positive.meshCount > 0) positive.materials[0].shader = shader;
    if (negative.meshCount > 0) negative.materials[0].shader = shader;
}

void CubeOrbitalSurface::LoadMapped(const CubeGrid& grid, std::span<const float> mapping, float cutoff, Shader shader) {
    Unload();
    const auto [nx, ny, nz] = grid.dimensions;
    if (nx < 2 || ny < 2 || nz < 2 || grid.values.size() != static_cast<std::size_t>(nx) * ny * nz ||
        mapping.size() != grid.values.size() || !(cutoff > 0) || !std::isfinite(cutoff)) return;
    positive = BuildSurface(grid, cutoff, false, mapping);
    if (positive.meshCount > 0) positive.materials[0].shader = shader;
}

void CubeOrbitalSurface::ExpandDepthRange(Vector3 direction, float offset,
                                         float& nearDepth, float& farDepth) const {
    for (const Model& phase : {positive, negative}) {
        if (phase.meshCount == 0) continue;
        const auto& mesh = phase.meshes[0];
        const float* vertex = mesh.vertices;
        for (int i = 0; i < mesh.vertexCount; ++i, vertex += 3) {
            const float depth = offset + Vector3DotProduct({vertex[0], vertex[1], vertex[2]}, direction);
            nearDepth = std::min(nearDepth, depth);
            farDepth = std::max(farDepth, depth);
        }
    }
}

void CubeOrbitalSurface::Draw(const ShaderAssets& assets, const IsosurfaceAppearance& appearance,
                             std::optional<Vector2> colorRange) const {
    if (appearance.opacity <= 0.0f || !IsLoaded()) return;
    const bool translucent = appearance.opacity < 1.0f;
    if (translucent) {
        rlDrawRenderBatchActive();
        rlDisableDepthMask();
    }
    if (colorRange) assets.SetMappedColorRange({colorRange->x, colorRange->y, 1});
    const Color tint = Fade(WHITE, appearance.opacity);
    if (positive.meshCount > 0) {
        assets.SetBaseColor(appearance.positive);
        DrawModel(positive, {}, 1.0f, tint);
    }
    if (negative.meshCount > 0) {
        assets.SetBaseColor(appearance.negative);
        DrawModel(negative, {}, 1.0f, tint);
    }
    if (colorRange) assets.SetMappedColorRange({});
    if (translucent) {
        rlDrawRenderBatchActive();
        rlEnableDepthMask();
    }
}
