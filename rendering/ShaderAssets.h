//
// Created by Saikat Roy on 30/08/25.
//

#ifndef SHADERASSETS_H
#define SHADERASSETS_H

#include <string>

#include "BallAndStickRender.h"
#include "raylib.h"

class ShaderAssets {
public:
    static constexpr float AxisArrowheadLength = 0.10f;

    Shader shinyShader;
    Model atomModel;
    Model bondModel;
    Model axisArrowhead;

    int locViewPos;
    int locLightDir;
    int locBaseColor;

    ShaderAssets() {}

    void LoadShaders(const std::string &home) {
        // Load shader
        std::string vertex_shader = home + "/.orbital/shaders/shiny.vs";
        std::string frag_shader   = home + "/.orbital/shaders/shiny.fs";
        shinyShader = LoadShader(vertex_shader.c_str(), frag_shader.c_str());

        // Get shader locations
        locViewPos   = GetShaderLocation(shinyShader, "viewPos");
        locLightDir  = GetShaderLocation(shinyShader, "lightDir");
        locBaseColor = GetShaderLocation(shinyShader, "baseColor");
        // Generate sphere mesh/model
        Mesh sphereMesh = GenMeshSphere(BallAndStickRender::AtomMeshRadius, 64, 64);
        atomModel = LoadModelFromMesh(sphereMesh);
        atomModel.materials[0].shader = shinyShader;

        // Generate cylinder mesh/model
        Mesh bondMesh = GenMeshCylinder(BallAndStickRender::BondMeshRadius, 1.0f, 8);
        bondModel = LoadModelFromMesh(bondMesh);
        bondModel.materials[0].shader = shinyShader;

        axisArrowhead = LoadModelFromMesh(GenMeshCone(0.045f, AxisArrowheadLength, 16));
        axisArrowhead.materials[0].shader = shinyShader;
        // Optional: inspect Y extents of bond mesh
        // float minY = FLT_MAX, maxY = -FLT_MAX;
        // for (int i = 0; i < bondMesh.vertexCount; i++) {
        //     float y = bondMesh.vertices[i * 3 + 1];
        //     if (y < minY) minY = y;
        //     if (y > maxY) maxY = y;
        // }
        // printf("Bond mesh Y extents: [%f, %f]\n", minY, maxY);
    }


    void Unload() {
        UnloadModel(atomModel);
        UnloadModel(bondModel);
        UnloadModel(axisArrowhead);
        UnloadShader(shinyShader);
    }

    void SetViewPos(Vector3 pos) const {
        SetShaderValue(shinyShader, locViewPos, &pos, SHADER_UNIFORM_VEC3);
    }

    void SetLightDir(Vector3 dir) const {
        SetShaderValue(shinyShader, locLightDir, &dir, SHADER_UNIFORM_VEC3);
    }

    void SetBaseColor(Color color) const {
        const Vector3 rgb{color.r / 255.0f, color.g / 255.0f, color.b / 255.0f};
        SetShaderValue(shinyShader, locBaseColor, &rgb, SHADER_UNIFORM_VEC3);
    }

};



#endif //SHADERASSETS_H
