#pragma once

#include "core/MoleculeSelection.h"
#include "MoleculeRadii.h"
#include "MoleculeStyles.h"
#include "raylib.h"

class BallAndStickRender {
public:
    static constexpr float AtomMeshRadius = MoleculeRadii::BaseAtomRadius;
    static constexpr float BondMeshRadius = 1.5f;

    BallAndStickRender(Model atomModel, Model bondModel, Shader shinyShader, int locBaseColor,
                       MoleculeStyle style = MoleculeStyle::Default, MoleculeRadii radii = {});
    void Draw(std::span<const Atom> atoms, std::span<const Bond> bonds, const MoleculeSelection& selection,
              std::span<const std::size_t> measuredAtoms, float atomOpacity,
              Vector3 viewDirection) const;
    void DrawInstanced(std::span<const Atom> atoms, std::span<const Bond> bonds,
                       const MoleculeSelection& selection, std::span<const std::size_t> measuredAtoms,
                       float atomOpacity, Quaternion rotation, Vector3 center, const Camera3D& camera,
                       float aspect, Shader instancedShader, int locViewPos, int locLightDir,
                       int locBaseColor) const;
    std::optional<MoleculeItem> Pick(Ray ray, std::span<const Atom> atoms, std::span<const Bond> bonds) const;
    std::vector<MoleculeItem> PickArea(Rectangle area, const Camera3D& camera, int width, int height,
                                       Matrix transform, std::span<const Atom> atoms,
                                       std::span<const Bond> bonds) const;

private:
    void SetColor(Color color) const;

    Model atomModel;
    Model bondModel;
    Shader shinyShader;
    int locBaseColor;
    MoleculeStyle style;
    MoleculeRadii radii;
};
