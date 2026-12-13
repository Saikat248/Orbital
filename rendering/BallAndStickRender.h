#pragma once

#include "MoleculeSelection.h"
#include "raylib.h"

class BallAndStickRender {
public:
    static constexpr float AtomMeshRadius = 0.2f;
    static constexpr float BondMeshRadius = 1.5f;

    BallAndStickRender(Model atomModel, Model bondModel, Shader shinyShader, int locBaseColor);
    void Draw(std::span<const Atom> atoms, std::span<const Bond> bonds, const MoleculeSelection& selection) const;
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
};
