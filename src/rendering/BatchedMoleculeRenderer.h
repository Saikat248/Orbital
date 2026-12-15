#pragma once

#include "core/MoleculeData.h"
#include "core/MoleculeSelection.h"
#include "MoleculeRadii.h"
#include "MoleculeStyles.h"
#include "raylib.h"

#include <span>
#include <vector>

class BatchedMoleculeRenderer {
public:
    BatchedMoleculeRenderer() = default;
    BatchedMoleculeRenderer(const BatchedMoleculeRenderer&) = delete;
    BatchedMoleculeRenderer& operator=(const BatchedMoleculeRenderer&) = delete;

    bool Draw(std::span<const Atom> atoms, std::span<const Bond> bonds,
              const MoleculeSelection& selection, std::span<const std::size_t> measuredAtoms,
              MoleculeStyle style, MoleculeRadii radii, const Camera3D& camera,
              Vector3 lightDirection);
    void Invalidate();
    void Unload();

private:
    bool Build(std::span<const Atom> atoms, std::span<const Bond> bonds,
               const MoleculeSelection& selection, std::span<const std::size_t> measuredAtoms,
               MoleculeStyle style, MoleculeRadii radii);
    void UnloadMeshes();

    Shader sphereShader{};
    Shader cylinderShader{};
    Material sphereMaterial{};
    Material cylinderMaterial{};
    std::vector<Mesh> sphereMeshes;
    std::vector<Mesh> cylinderMeshes;
    int sphereLightDirection = -1;
    int cylinderViewPosition = -1;
    int cylinderLightDirection = -1;
    bool ready = false;
};
