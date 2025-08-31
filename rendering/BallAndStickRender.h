//
// Created by Saikat Roy on 30/08/25.
//

#ifndef BALLANDSTICKRENDER_H
#define BALLANDSTICKRENDER_H

#include "raylib.h"

class BallAndStickRender {
private:
    Model atomModel;
    Model bondModel;
    Shader shinyShader;
    int locBaseColor;

public:
    BallAndStickRender(Model atomModel, Model bondModel, Shader shinyShader, int locBaseColor);
    void Draw(const std::vector<Atom>& atoms, const std::vector<Bond>& bonds);
};



#endif //BALLANDSTICKRENDER_H
