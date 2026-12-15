//
// Created by Saikat Roy on 30/08/25.
//

#ifndef SHADERASSETS_H
#define SHADERASSETS_H

#include "BallAndStickRender.h"
#include "ShinyShaderSource.h"
#include "raylib.h"

class ShaderAssets {
public:
    enum class LightingMode { Viewport = 0, Illustration = 1, Publication = 2 };

    static constexpr float AxisArrowheadLength = 0.10f;

    Shader shinyShader;
    Shader instancedShader;
    Model atomModel;
    Model motionAtomModel;
    Model detailedAtomModel{};
    Model bondModel;
    Model axisArrowhead;

    int locViewPos;
    int locLightDir;
    int locBaseColor;
    int locLightingMode;
    int locExportLighting;
    int locExportDepth;
    int locExportForward;
    int locInstancedViewPos;
    int locInstancedLightDir;
    int locInstancedBaseColor;

    ShaderAssets() {}

    void LoadShaders() {
        shinyShader = LoadShaderFromMemory(OrbitalVertexShader, OrbitalFragmentShader);
        instancedShader = LoadShaderFromMemory(OrbitalInstancedVertexShader, OrbitalFragmentShader);
        instancedShader.locs[SHADER_LOC_VERTEX_INSTANCETRANSFORM] =
            GetShaderLocationAttrib(instancedShader, "instanceTransform");
        locInstancedViewPos = GetShaderLocation(instancedShader, "viewPos");
        locInstancedLightDir = GetShaderLocation(instancedShader, "lightDir");
        locInstancedBaseColor = GetShaderLocation(instancedShader, "baseColor");

        // Get shader locations
        locViewPos   = GetShaderLocation(shinyShader, "viewPos");
        locLightDir  = GetShaderLocation(shinyShader, "lightDir");
        locBaseColor = GetShaderLocation(shinyShader, "baseColor");
        locLightingMode = GetShaderLocation(shinyShader, "lightingMode");
        locExportLighting = GetShaderLocation(shinyShader, "exportLighting");
        locExportDepth = GetShaderLocation(shinyShader, "exportDepth");
        locExportForward = GetShaderLocation(shinyShader, "exportForward");
        // Generate sphere mesh/model
        atomModel = LoadModelFromMesh(GenMeshSphere(BallAndStickRender::AtomMeshRadius, 32, 32));
        atomModel.materials[0].shader = shinyShader;
        motionAtomModel = LoadModelFromMesh(GenMeshSphere(BallAndStickRender::AtomMeshRadius, 16, 16));
        motionAtomModel.materials[0].shader = shinyShader;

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
        UnloadModel(motionAtomModel);
        if (detailedAtomModel.meshCount) UnloadModel(detailedAtomModel);
        UnloadModel(bondModel);
        UnloadModel(axisArrowhead);
        UnloadShader(shinyShader);
        UnloadShader(instancedShader);
    }

    const Model& DetailedSphere() {
        if (!detailedAtomModel.meshCount) {
            detailedAtomModel = LoadModelFromMesh(GenMeshSphere(BallAndStickRender::AtomMeshRadius, 64, 64));
            detailedAtomModel.materials[0].shader = shinyShader;
        }
        return detailedAtomModel;
    }

    void SetViewPos(Vector3 pos) const {
        SetShaderValue(shinyShader, locViewPos, &pos, SHADER_UNIFORM_VEC3);
    }

    void SetLightDir(Vector3 dir) const {
        SetShaderValue(shinyShader, locLightDir, &dir, SHADER_UNIFORM_VEC3);
    }

    void SetLightingMode(LightingMode mode) const {
        const int value = static_cast<int>(mode);
        SetShaderValue(shinyShader, locLightingMode, &value, SHADER_UNIFORM_INT);
    }

    void SetExportLighting(Vector4 controls) const {
        SetShaderValue(shinyShader, locExportLighting, &controls, SHADER_UNIFORM_VEC4);
    }

    void SetExportDepth(Vector3 forward, float nearDepth, float farDepth, float fade) const {
        const Vector3 range{nearDepth, farDepth, fade};
        SetShaderValue(shinyShader, locExportDepth, &range, SHADER_UNIFORM_VEC3);
        SetShaderValue(shinyShader, locExportForward, &forward, SHADER_UNIFORM_VEC3);
    }

    void SetBaseColor(Color color) const {
        const Vector3 rgb{color.r / 255.0f, color.g / 255.0f, color.b / 255.0f};
        SetShaderValue(shinyShader, locBaseColor, &rgb, SHADER_UNIFORM_VEC3);
    }

};



#endif //SHADERASSETS_H
