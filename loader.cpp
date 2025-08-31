//
// Created by Saikat Roy on 26/06/25.
//
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include <math.h>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <iostream>
#include <regex>
#include "loader.h"
#include "atomic_data.h"




// Function to load atoms from XYZ file
std::vector<Atom> loadXYZ(const std::string& filename) {
    std::vector<Atom> atoms;
    std::ifstream file(filename);
    if (file.is_open()) {
        int numAtoms;
        std::string comment;

        file >> numAtoms;     // Number of atoms
        std::getline(file, comment); // Skip to the end of the line
        std::getline(file, comment); // Skip the comment line

        for (int i = 0; i < numAtoms; i++) {
            Atom atom;
            file >> atom.type >> atom.x >> atom.y >> atom.z;
            atoms.push_back(atom);
        }
        file.close();
    } else {
        std::cerr << "Error: Could not open the file " << filename << std::endl;
    }
    return atoms;
}


XYZTrajectory loadXYZTrajectory(const std::string& filename) {
    XYZTrajectory trajectory;
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "Error: Could not open the file " << filename << std::endl;
        return trajectory;
    }

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty()) continue;

        int numAtoms = std::stoi(line);

        // Read comment line and extract energy
        std::getline(file, line);
        double energy = 0.0;
        std::smatch match;
        if (std::regex_search(line, match, std::regex(R"(E\s+(-?\d+\.\d+))"))) {
            energy = std::stod(match[1]);
        }

        // Read atoms
        std::vector<Atom> atoms;
        for (int i = 0; i < numAtoms; ++i) {
            Atom atom;
            if (!std::getline(file, line)) break;
            std::istringstream iss(line);
            iss >> atom.type >> atom.x >> atom.y >> atom.z;
            atoms.push_back(atom);
        }

        // Store frame and energy
        if (!atoms.empty()) {
            trajectory.frames.push_back(atoms);
            trajectory.energies.push_back(energy);
        }
    }

    return trajectory;
}

// Color GetColorForAtom(const std::string& type) {
//     if (type == "H") return WHITE;
//     if (type == "C") return DARKGRAY;
//     if (type == "N") return BLUE;
//     if (type == "O") return RED;
//     if (type == "Cl" || type == "F") return GREEN;
//     return PINK;
// }

Vector3 CenterOfMolecule(const std::vector<Atom> &atoms){

    Vector3 center = {0.0f, 0.0f, 0.0f};
    if (atoms.empty()) return center;
    // Sum of all atom position
    for (const Atom& atom : atoms){
        center.x += atom.x;
        center.y += atom.y;
        center.z += atom.z;
    }
    // Calculate the mean
    // std::cout << "atoms size is " << atoms.size() << std::endl; //debug
    center.x /= atoms.size();
    center.y /= atoms.size();
    center.z /= atoms.size();

    return  center;
}

float CalculateDistance(const Atom& a, const Atom& b) {
    return sqrtf((a.x - b.x) * (a.x - b.x) +
                 (a.y - b.y) * (a.y - b.y) +
                 (a.z - b.z) * (a.z - b.z));
}

// ===== Bond detection =====
// void CalculateBonds(const std::vector<Atom>& atoms, std::vector<Bond>& bonds, float cutoff) {
//     bonds.clear();
//     for (size_t i = 0; i < atoms.size(); ++i) {
//         for (size_t j = i + 1; j < atoms.size(); ++j) {
//             float d = CalculateDistance(atoms[i], atoms[j]);
//             if (d < cutoff)
//                 bonds.push_back({static_cast<int>(i), static_cast<int>(j), d});
//         }
//     }
// }

void CalculateBonds(const std::vector<Atom>& atoms, std::vector<Bond>& bonds, float tolerance) {
    bonds.clear();
    for (size_t i = 0; i < atoms.size(); ++i) {
        for (size_t j = i + 1; j < atoms.size(); ++j) {
            float d = CalculateDistance(atoms[i], atoms[j]);

            // converting pm to angstrom
            float r1 = getAtomicRadius(atoms[i].type) * 40.0f / 100.0f;
            float r2 = getAtomicRadius(atoms[j].type) * 40.0f / 100.0f;
            float max_bond_length = r1 + r2 + tolerance;

            if (d <= max_bond_length) {
                bonds.push_back({static_cast<int>(i), static_cast<int>(j), d});
            }
        }
    }
}


float CalculateDihedralAngle(const Atom& A, const Atom& B, const Atom& C, const Atom& D) {
    Vector3 p1 = { A.x, A.y, A.z };
    Vector3 p2 = { B.x, B.y, B.z };
    Vector3 p3 = { C.x, C.y, C.z };
    Vector3 p4 = { D.x, D.y, D.z };

    // Vectors between points
    Vector3 b1 = Vector3Subtract(p2, p1);
    Vector3 b2 = Vector3Subtract(p3, p2);
    Vector3 b3 = Vector3Subtract(p4, p3);

    // Normalize b2 for projection
    Vector3 b2n = Vector3Normalize(b2);

    // Normals to the planes
    Vector3 n1 = Vector3CrossProduct(b1, b2);
    Vector3 n2 = Vector3CrossProduct(b2, b3);

    // Orthogonal vector to n1 in the plane of n1 and b2
    Vector3 m1 = Vector3CrossProduct(n1, b2n);

    // Dihedral angle (signed)
    float x = Vector3DotProduct(n1, n2);
    float y = Vector3DotProduct(m1, n2);
    float angle = atan2f(y, x);  // Radians

    return angle * (180.0f / PI);  // Convert to degrees
}

void DrawCylinderBetweenPoints(Vector3 a, Vector3 b, float radius, Color color) {
    Vector3 dir = Vector3Subtract(b, a);
    float height = Vector3Length(dir);

    if (height < 0.0001f) return;  // Avoid degenerate bonds

    Vector3 up = { 0.0f, 1.0f, 0.0f };
    Vector3 axis = Vector3CrossProduct(up, dir);
    float angle = acosf(Vector3DotProduct(Vector3Normalize(up), Vector3Normalize(dir))) * RAD2DEG;

    Vector3 mid = Vector3Add(a, Vector3Scale(dir, 0.5f));

    rlPushMatrix();
    rlTranslatef(mid.x, mid.y, mid.z);
    if (Vector3Length(axis) > 0.001f)
        rlRotatef(angle, axis.x, axis.y, axis.z);

    DrawCylinderEx((Vector3){ 0, -height / 2, 0 }, (Vector3){ 0, height / 2, 0 }, radius, radius, 8, color);
    rlPopMatrix();
}

void DrawShinyCylinderBetweenPoints(Vector3 a, Vector3 b, float radius,
                                    Shader shinyShader, Model bondModel, int locBaseColor, Vector3 baseColor) {
    /*
     * Vector3 delta = Vector3Subtract(pos2, pos1);
     * float length = Vector3Length(delta);
     * Vector3 dir = Vector3Normalize(Vector3Subtract(pos2, pos1));
     * Vector3 up = { 0.0f, 1.0f, 0.0f };
     * Vector3 axis = Vector3CrossProduct(up, dir);
     * float angle = acosf(Vector3DotProduct(Vector3Normalize(up), Vector3Normalize(dir))) * RAD2DEG;
     * Vector3 center = Vector3Add(pos1, Vector3Scale(dir, 0.5f));
     * SetShaderValue(shinyShader, locBaseColor, &bondColor, SHADER_UNIFORM_VEC3);
     * DrawModelEx(bondModel, pos1, axis, angle, (Vector3){0.06f, length, 0.06f}, WHITE);
     */
    Vector3 delta = Vector3Subtract(b, a);
    float length = Vector3Length(delta);
    Vector3 dir = Vector3Normalize(Vector3Subtract(b, a));
    if (length < 0.0001f) return;  // Avoid degenerate bonds
    Vector3 up = { 0.0f, 1.0f, 0.0f };
    Vector3 axis = Vector3CrossProduct(up, dir);
    float angle = acosf(Vector3DotProduct(Vector3Normalize(up), Vector3Normalize(dir))) * RAD2DEG;
    // Set color for shiny shader
    SetShaderValue(shinyShader, locBaseColor, &baseColor, SHADER_UNIFORM_VEC3);
    // Draw the bond model (unit cylinder mesh), scaled and rotated
    DrawModelEx(bondModel, a, axis, angle, (Vector3){ radius, length, radius }, WHITE);
}



// Project 2D mouse coordinates to 3D arcball sphere
Vector3 ProjectToSphere(Vector2 point, int width, int height)
{
    float x = (2.0f * point.x - width) / width;
    float y = (height - 2.0f * point.y) / height;
    float z2 = 1.0f - x * x - y * y;
    float z = z2 > 0.0f ? sqrtf(z2) : 0.0f;
    return Vector3Normalize((Vector3){ x, y, z });
}


// Alternative: Improved ProjectToSphere method
Vector3 ProjectToSphereImproved(Vector2 mousePos, int width, int height) {
    // Normalize mouse coordinates to [-1, 1] range
    float x = (2.0f * mousePos.x - width) / width;
    float y = (height - 2.0f * mousePos.y) / height; // Flip Y axis

    // Clamp to ensure we stay within valid range
    x = fmaxf(-1.0f, fminf(1.0f, x));
    y = fmaxf(-1.0f, fminf(1.0f, y));

    float length_squared = x * x + y * y;

    Vector3 result;
    if (length_squared <= 0.5f) {
        // Inside the sphere
        result.z = sqrtf(1.0f - length_squared);
    } else {
        // Outside the sphere - use hyperbolic sheet
        result.z = 0.5f / sqrtf(length_squared);
    }

    result.x = x;
    result.y = y;

    return Vector3Normalize(result);
}
