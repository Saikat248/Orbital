#include "raylib.h"
#include "raymath.h"
#include <cmath>
#include <vector>
#include <string>
#include <iostream>

struct MoleculeData {
    std::vector<std::string> atom_ids;
    std::vector<std::string> elements;
    std::vector<double> x, y, z;
    std::vector<std::string> bond_atom1;
    std::vector<std::string> bond_atom2;
    std::vector<std::string> bond_order;
};

int main() {
    InitWindow(800, 600, "H2 Molecule - Select then Move");
    SetTargetFPS(60);

    // Fixed camera
    Camera3D camera = {0};
    camera.position = {3.0f, 2.0f, 3.0f};
    camera.target = {0.0f, 0.0f, 0.0f};
    camera.up = {0.0f, 1.0f, 0.0f};
    camera.fovy = 45.0f;
    camera.projection = CAMERA_PERSPECTIVE;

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
    bool moveMode = false; // false = select mode, true = move mode

    while (!WindowShouldClose()) {
        Vector2 mouse = GetMousePosition();

        // --- Click handling ---
        if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
            bool hitAtom = false;
            for (int i = 0; i < (int)mol.x.size(); ++i) {
                Vector3 pos = {(float)mol.x[i], (float)mol.y[i], (float)mol.z[i]};
                Vector2 screenPos = GetWorldToScreen(pos, camera);
                float dx = mouse.x - screenPos.x;
                float dy = mouse.y - screenPos.y;
                if (std::sqrt(dx * dx + dy * dy) < 20.0f) {
                    hitAtom = true;
                    if (selected == i)
                        moveMode = true; // same atom: start moving
                    else {
                        selected = i; // new selection
                        moveMode = false;
                    }
                    break;
                }
            }

            if (!hitAtom) {
                selected = -1;
                moveMode = false;
            }
        }

        // --- Handle movement (only if in move mode) ---
        if (moveMode && selected != -1 && IsMouseButtonDown(MOUSE_LEFT_BUTTON)) {
            Ray ray = GetMouseRay(mouse, camera);

            float planeZ = (float)mol.z[selected];
            // Avoid divide-by-zero if ray is parallel to plane
            if (fabs(ray.direction.z) > 1e-6f) {
                float t = (planeZ - ray.position.z) / ray.direction.z;
                Vector3 hitPoint = {
                    ray.position.x + ray.direction.x * t,
                    ray.position.y + ray.direction.y * t,
                    planeZ};

                mol.x[selected] = hitPoint.x;
                mol.y[selected] = hitPoint.y;
                mol.z[selected] = hitPoint.z;

                // --- Print atom coordinates while dragging ---
                std::cout << "Atom " << mol.atom_ids[selected]
                          << " position: (" << mol.x[selected]
                          << ", " << mol.y[selected]
                          << ", " << mol.z[selected] << ")\n";
            }
        }

        // --- Draw scene ---
        BeginDrawing();
        ClearBackground(RAYWHITE);

        BeginMode3D(camera);

        // Draw atoms
        for (int i = 0; i < (int)mol.x.size(); ++i) {
            Vector3 pos = {(float)mol.x[i], (float)mol.y[i], (float)mol.z[i]};
            Color color = (i == selected) ? RED : SKYBLUE;
            DrawSphere(pos, 0.15f, color);
        }

        // Draw bond
        DrawLine3D(
            {(float)mol.x[0], (float)mol.y[0], (float)mol.z[0]},
            {(float)mol.x[1], (float)mol.y[1], (float)mol.z[1]},
            GRAY);

        EndMode3D();

        // Draw HUD text
        DrawText(TextFormat("Mouse: (%.1f, %.1f)", mouse.x, mouse.y), 10, 40, 20, DARKBLUE);

        if (selected == -1)
            DrawText("Click an atom to SELECT", 10, 10, 20, DARKGRAY);
        else if (!moveMode)
            DrawText("Click again on selected atom to MOVE", 10, 10, 20, DARKGREEN);
        else
            DrawText("Dragging... (release to stop moving)", 10, 10, 20, MAROON);

        EndDrawing();
    }

    CloseWindow();
    return 0;
}

