//
// Created by Saikat Roy on 30/08/25.
//

#ifndef SHADERASSET_H
#define SHADERASSET_H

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




};



#endif //SHADERASSET_H
