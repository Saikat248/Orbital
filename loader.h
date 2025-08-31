//
// Created by Saikat Roy on 26/06/25.
//
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include <fstream>
#include <iostream>
#include <math.h>
#include <stdio.h>
#include <string>
#include <vector>

#ifndef LOADER_H
#define LOADER_H
struct Atom {
    std::string type;
    float x, y, z;
};

struct Bond {
    int atom1;
    int atom2;
    float distance;
};

struct XYZTrajectory {
  std::vector<std::vector<Atom>> frames;
  std::vector<double> energies;
};

typedef struct Light {
    bool enabled;
    int type;           // e.g. LIGHT_DIRECTIONAL, LIGHT_POINT
    Vector3 position;
    Vector3 target;     // for directional lights
    Color color;
} Light;

std::vector<Atom> loadXYZ(const std::string &filename);
XYZTrajectory loadXYZTrajectory(const std::string &filename);
// Color GetColorForAtom(const std::string& type);
Vector3 CenterOfMolecule(const std::vector<Atom> &atoms);
float CalculateDistance(const Atom &a, const Atom &b);
// void CalculateBonds(const std::vector<Atom>& atoms, std::vector<Bond>& bonds,
// float cutoff);
void CalculateBonds(const std::vector<Atom> &atoms, std::vector<Bond> &bonds,
                    float tolerance);
float CalculateDihedralAngle(const Atom &A, const Atom &B, const Atom &C,
                             const Atom &D);
void DrawCylinderBetweenPoints(Vector3 a, Vector3 b, float radius, Color color);
void DrawShinyCylinderBetweenPoints(Vector3 a, Vector3 b, float radius,
                                    Shader shinyShader, Model bondModel,
                                    int locBaseColor, Vector3 baseColor);
Vector3 ProjectToSphere(Vector2 point, int width, int height);
Vector3 ProjectToSphereImproved(Vector2 mousePos, int width, int height);

#endif // LOADER_H
