//
// Created by Saikat Roy on 30/08/25.
//

#ifndef SHADERASSETS_H
#define SHADERASSETS_H

#include <string>
#include "raylib.h"

class ShaderAssets {
public:
    Shader shinyShader;
    Model atomModel;
    Model bondModel;

    int locViewPos;
    int locLightDir;
    int locBaseColor;

    ShaderAssets() {}

    void LoadShaders(const std::string &home) {
        // Load shader
        std::string vertex_shader = home + "/.visz/shaders/shiny.vs";
        std::string frag_shader   = home + "/.visz/shaders/shiny.fs";
        shinyShader = LoadShader(vertex_shader.c_str(), frag_shader.c_str());

        // Get shader locations
        locViewPos   = GetShaderLocation(shinyShader, "viewPos");
        locLightDir  = GetShaderLocation(shinyShader, "lightDir");
        locBaseColor = GetShaderLocation(shinyShader, "baseColor");
        // Generate sphere mesh/model
        Mesh sphereMesh = GenMeshSphere(0.2f, 64, 64);
        atomModel = LoadModelFromMesh(sphereMesh);
        atomModel.materials[0].shader = shinyShader;

        // Generate cylinder mesh/model
        Mesh bondMesh = GenMeshCylinder(1.5f, 1.0f, 8);
        bondModel = LoadModelFromMesh(bondMesh);
        bondModel.materials[0].shader = shinyShader;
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
        UnloadShader(shinyShader);
    }

    void SetViewPos(Vector3 pos) {
        SetShaderValue(shinyShader, locViewPos, &pos, SHADER_UNIFORM_VEC3);
    }

    void SetLightDir(Vector3 dir) {
        SetShaderValue(shinyShader, locLightDir, &dir, SHADER_UNIFORM_VEC3);
    }

    void SetBaseColor(Color color) {
        float col[4] = {
            (float)color.r/255.0f,
            (float)color.g/255.0f,
            (float)color.b/255.0f,
            (float)color.a/255.0f
        };
        SetShaderValue(shinyShader, locBaseColor, col, SHADER_UNIFORM_VEC4);
    }

};



#endif //SHADERASSETS_H
