//
// Created by Saikat Roy on 30/08/25.
//
#include "raylib.h"
#include "../atomic_data.h"
#include "../loader.h"
#include "BallAndStickRender.h"

BallAndStickRender::BallAndStickRender(Model atomM, Model bondM, Shader shader, int locBase)
    : atomModel(atomM), bondModel(bondM), shinyShader(shader), locBaseColor(locBase) {}


void BallAndStickRender::Draw(const std::vector<Atom>& atoms, const std::vector<Bond>& bonds) {
    // --- Atoms ---
    for (const Atom& atom : atoms) {
        Vector3 pos = { atom.x, atom.y, atom.z };
        float radius = getAtomicRadius(atom.type);
        Vector3 scale = { radius, radius, radius };
        Color color = getColorForAtom(atom.type);

        Vector3 baseColor = {
            (float)color.r / 255.0f,
            (float)color.g / 255.0f,
            (float)color.b / 255.0f
        };
        SetShaderValue(shinyShader, locBaseColor, &baseColor, SHADER_UNIFORM_VEC3);

        DrawModelEx(atomModel, pos, { 0, 1, 0 }, 0.0f, scale, WHITE);
    }

    // --- Bonds ---
    for (const Bond& bond : bonds) {
        Vector3 pos1 = { atoms[bond.atom1].x, atoms[bond.atom1].y, atoms[bond.atom1].z };
        Vector3 pos2 = { atoms[bond.atom2].x, atoms[bond.atom2].y, atoms[bond.atom2].z };

        Vector3 bondColor = {0.6f, 0.6f, 0.6f};
        DrawShinyCylinderBetweenPoints(pos1, pos2, 0.06f, shinyShader, bondModel, locBaseColor, bondColor);
    }
}
