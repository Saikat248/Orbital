#include "BallAndStickRender.h"

#include "atomic_data.h"
#include "element_radii.h"
#include "raymath.h"
#include "rlgl.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace {
constexpr float bondScale = 0.06f;
constexpr float bondRadius = BallAndStickRender::BondMeshRadius * bondScale;
constexpr Color selectionBlue{55, 150, 255, 255};
constexpr Color defaultBondColor{153, 153, 153, 255};

Vector3 Position(const Atom& atom) {
    return {atom.x, atom.y, atom.z};
}

std::optional<Matrix> BondTransform(Vector3 start, Vector3 end) {
    const Vector3 delta = Vector3Subtract(end, start);
    const float length = Vector3Length(delta);
    if (length < 0.0001f) return std::nullopt;

    const Vector3 axis{delta.z, 0.0f, -delta.x};
    const float axisLength = Vector3Length(axis);
    const Matrix scale = MatrixScale(bondScale, length, bondScale);
    const Matrix rotation = MatrixRotate(axisLength > 0.0f ? axis : Vector3{1.0f, 0.0f, 0.0f},
                                         std::atan2(axisLength, delta.y));
    return MatrixMultiply(MatrixMultiply(scale, rotation), MatrixTranslate(start.x, start.y, start.z));
}
}

BallAndStickRender::BallAndStickRender(Model atomM, Model bondM, Shader shader, int locBase)
    : atomModel(atomM), bondModel(bondM), shinyShader(shader), locBaseColor(locBase) {}

void BallAndStickRender::SetColor(Color color) const {
    const Vector3 rgb{color.r / 255.0f, color.g / 255.0f, color.b / 255.0f};
    SetShaderValue(shinyShader, locBaseColor, &rgb, SHADER_UNIFORM_VEC3);
}

void BallAndStickRender::Draw(std::span<const Atom> atoms, std::span<const Bond> bonds,
                              const MoleculeSelection& selection) const {
    for (std::size_t i = 0; i < atoms.size(); ++i) {
        const auto& atom = atoms[i];
        const Color color = selection.IsHighlighted(MoleculeItemKind::Atom, i)
            ? selectionBlue : getColorForAtom(atom.type);
        SetColor(color);
        DrawModel(atomModel, Position(atom), getAtomicRadius(atom.type), color);
    }

    for (std::size_t i = 0; i < bonds.size(); ++i) {
        const auto& bond = bonds[i];
        const auto transform = BondTransform(Position(atoms[bond.atom1]), Position(atoms[bond.atom2]));
        if (!transform) continue;
        Model model = bondModel;
        model.transform = MatrixMultiply(model.transform, *transform);
        const Color color = selection.IsHighlighted(MoleculeItemKind::Bond, i) ? selectionBlue : defaultBondColor;
        SetColor(color);
        DrawModel(model, {}, 1.0f, color);
    }
}

std::optional<MoleculeItem> BallAndStickRender::Pick(Ray ray, std::span<const Atom> atoms,
                                                    std::span<const Bond> bonds) const {
    std::optional<MoleculeItem> closest;
    float distance = std::numeric_limits<float>::infinity();
    auto consider = [&](RayCollision hit, MoleculeItem item) {
        if (hit.hit && hit.distance >= 0.0f && hit.distance < distance) {
            distance = hit.distance;
            closest = item;
        }
    };
    for (std::size_t i = 0; i < atoms.size(); ++i) {
        const auto& atom = atoms[i];
        const float radius = AtomMeshRadius * getAtomicRadius(atom.type);
        consider(GetRayCollisionSphere(ray, Position(atom), radius), {MoleculeItemKind::Atom, i});
    }

    const Vector3 padding{bondRadius, bondRadius, bondRadius};
    for (std::size_t i = 0; i < bonds.size(); ++i) {
        const auto& bond = bonds[i];
        const Vector3 start = Position(atoms[bond.atom1]);
        const Vector3 end = Position(atoms[bond.atom2]);
        const BoundingBox bounds{Vector3Subtract(Vector3Min(start, end), padding),
                                 Vector3Add(Vector3Max(start, end), padding)};
        if (!GetRayCollisionBox(ray, bounds).hit) continue;
        const auto transform = BondTransform(start, end);
        if (!transform) continue;
        const Matrix modelTransform = MatrixMultiply(bondModel.transform, *transform);
        consider(GetRayCollisionMesh(ray, bondModel.meshes[0], modelTransform), {MoleculeItemKind::Bond, i});
    }
    return closest;
}

std::vector<MoleculeItem> BallAndStickRender::PickArea(Rectangle area, const Camera3D& camera, int width,
                                                       int height, Matrix transform, std::span<const Atom> atoms,
                                                       std::span<const Bond> bonds) const {
    const double aspect = static_cast<double>(width) / height;
    const double halfHeight = camera.fovy / 2.0;
    const double halfWidth = halfHeight * aspect;
    const double nearClip = rlGetCullDistanceNear();
    const double farClip = rlGetCullDistanceFar();
    const Matrix projection = camera.projection == CAMERA_ORTHOGRAPHIC
        ? MatrixOrtho(-halfWidth, halfWidth, -halfHeight, halfHeight, nearClip, farClip)
        : MatrixPerspective(camera.fovy * DEG2RAD, aspect, nearClip, farClip);
    const Matrix view = MatrixLookAt(camera.position, camera.target, camera.up);
    const Matrix toClip = MatrixMultiply(MatrixMultiply(transform, view), projection);

    // The rectangle's four sides and camera depth planes define the selection volume.
    const float left = 2.0f * area.x / width - 1.0f;
    const float right = 2.0f * (area.x + area.width) / width - 1.0f;
    const float top = 1.0f - 2.0f * area.y / height;
    const float bottom = 1.0f - 2.0f * (area.y + area.height) / height;
    const std::array planes{Vector4{1, 0, 0, -left}, Vector4{-1, 0, 0, right},
                            Vector4{0, 1, 0, -bottom}, Vector4{0, -1, 0, top},
                            Vector4{0, 0, 1, 1}, Vector4{0, 0, -1, 1}};

    std::vector<MoleculeItem> hits;
    std::vector<Vector4> positions;
    positions.reserve(atoms.size());
    for (std::size_t i = 0; i < atoms.size(); ++i) {
        const Atom& atom = atoms[i];
        const Vector4 position = QuaternionTransform({atom.x, atom.y, atom.z, 1.0f}, toClip);
        positions.push_back(position);
        if (std::ranges::all_of(planes, [&](Vector4 plane) { return Vector4DotProduct(position, plane) >= 0.0f; })) {
            hits.push_back({MoleculeItemKind::Atom, i});
        }
    }

    for (std::size_t i = 0; i < bonds.size(); ++i) {
        const Bond& bond = bonds[i];
        Vector4 start = positions[bond.atom1];
        Vector4 end = positions[bond.atom2];
        const bool intersects = std::ranges::all_of(planes, [&](Vector4 plane) {
            const float startDistance = Vector4DotProduct(start, plane);
            const float endDistance = Vector4DotProduct(end, plane);
            if (startDistance < 0.0f && endDistance < 0.0f) return false;
            if (startDistance < 0.0f || endDistance < 0.0f) {
                const auto clipped = Vector4Lerp(start, end, startDistance / (startDistance - endDistance));
                if (startDistance < 0.0f) start = clipped;
                else end = clipped;
            }
            return true;
        });
        if (intersects) hits.push_back({MoleculeItemKind::Bond, i});
    }
    return hits;
}
