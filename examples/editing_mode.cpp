#include "raylib.h"
#include "raymath.h"
#include <cmath>
#include <vector>
#include <string>
#include <iostream>

/*
In this block if clicked on an atom it will be replaced by other and right click delte that atom 

*/


struct MoleculeData {
    std::vector<std::string> atom_ids;
    std::vector<std::string> elements;
    std::vector<double> x, y, z;
    std::vector<std::string> bond_atom1;
    std::vector<std::string> bond_atom2;
    std::vector<std::string> bond_order;
};

// Simple custom ray–sphere intersection
bool RayIntersectsSphere(const Ray& ray, const Vector3& center, float radius) {
    Vector3 oc = Vector3Subtract(ray.position, center);
    float b = Vector3DotProduct(oc, ray.direction);
    float c = Vector3DotProduct(oc, oc) - radius * radius;
    float discriminant = b * b - c;
    return discriminant >= 0.0f;
}

int main() {
    InitWindow(800, 600, "Molecule Editor - Select/Delete Atoms");
    if (!IsWindowReady()) {
        std::cerr << "The demo could not open a window with OpenGL 3.3.\n";
        return 1;
    }
    SetTargetFPS(60);

    // Fixed camera
    Camera3D camera = {0};
    camera.position = {3.0f, 2.0f, 3.0f};
    camera.target = {0.0f, 0.0f, 0.0f};
    camera.up = {0.0f, 1.0f, 0.0f};
    camera.fovy = 45.0f;
    camera.projection = CAMERA_PERSPECTIVE;

    // Example H2 molecule
    MoleculeData mol;
    mol.atom_ids = {"a1", "a2"};
    mol.elements = {"H", "H"};
    mol.x = {0.0, 1.0};
    mol.y = {0.0, 0.0};
    mol.z = {0.0, 0.0};
    mol.bond_atom1 = {"a1"};
    mol.bond_atom2 = {"a2"};
    mol.bond_order = {"1"};

    int selected = -1;

    while (!WindowShouldClose()) {
        Vector2 mouse = GetMousePosition();
        Ray ray = GetMouseRay(mouse, camera);

        // --- Detect atom under mouse ---
        selected = -1;
        for (int i = 0; i < (int)mol.x.size(); i++) {
            Vector3 atomPos = {
                static_cast<float>(mol.x[i]),
                static_cast<float>(mol.y[i]),
                static_cast<float>(mol.z[i])
            };
            if (RayIntersectsSphere(ray, atomPos, 0.2f)) {
                selected = i;
                break;
            }
        }

        // --- Click actions ---
        if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && selected != -1) {
            // Toggle atom type/color
            if (mol.elements[selected] == "H") mol.elements[selected] = "Cl";
            else mol.elements[selected] = "H";
        }

        if (IsMouseButtonPressed(MOUSE_RIGHT_BUTTON) && selected != -1) {
            // Delete atom
            mol.atom_ids.erase(mol.atom_ids.begin() + selected);
            mol.elements.erase(mol.elements.begin() + selected);
            mol.x.erase(mol.x.begin() + selected);
            mol.y.erase(mol.y.begin() + selected);
            mol.z.erase(mol.z.begin() + selected);
            selected = -1;
        }

        // --- Draw scene ---
        BeginDrawing();
        ClearBackground(RAYWHITE);
        BeginMode3D(camera);

        // Draw atoms
        for (int i = 0; i < (int)mol.x.size(); i++) {
            Vector3 pos = {
                static_cast<float>(mol.x[i]),
                static_cast<float>(mol.y[i]),
                static_cast<float>(mol.z[i])
            };
            Color color = mol.elements[i] == "H" ? SKYBLUE : LIME;
            if (i == selected) color = RED;
            DrawSphere(pos, 0.2f, color);
        }

        // --- Draw bonds (between listed atom ids) ---
        for (int i = 0; i < (int)mol.bond_atom1.size(); i++) {
            std::string id1 = mol.bond_atom1[i];
            std::string id2 = mol.bond_atom2[i];
            int idx1 = -1, idx2 = -1;
            for (int j = 0; j < (int)mol.atom_ids.size(); j++) {
                if (mol.atom_ids[j] == id1) idx1 = j;
                if (mol.atom_ids[j] == id2) idx2 = j;
            }
            if (idx1 != -1 && idx2 != -1) {
                Vector3 a = {
                    static_cast<float>(mol.x[idx1]),
                    static_cast<float>(mol.y[idx1]),
                    static_cast<float>(mol.z[idx1])
                };
                Vector3 b = {
                    static_cast<float>(mol.x[idx2]),
                    static_cast<float>(mol.y[idx2]),
                    static_cast<float>(mol.z[idx2])
                };
                DrawCylinderEx(a, b, 0.05f, 0.05f, 8, GRAY);
            }
        }

        EndMode3D();

        DrawText("Left click: change atom | Right click: delete atom", 10, 10, 18, DARKGRAY);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
