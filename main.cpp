#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include <stdio.h>
#include <math.h>
#include <vector>
#include <string>
#include <fstream>
#include <iostream>



struct Atom {
    std::string type;
    float x, y, z;
};

struct Bond {
    int atom1;
    int atom2;
    float distance;
};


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

Color GetColorForAtom(const std::string& type) {
    if (type == "H") return WHITE;
    if (type == "C") return DARKGRAY;
    if (type == "N") return BLUE;
    if (type == "O") return RED;
    if (type == "Cl" || type == "F") return GREEN;
    return PINK;
}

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
    std::cout << "atoms size is " << atoms.size() << std::endl;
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
void CalculateBonds(const std::vector<Atom>& atoms, std::vector<Bond>& bonds, float cutoff) {
    bonds.clear();
    for (int i = 0; i < atoms.size(); ++i) {
        for (int j = i + 1; j < atoms.size(); ++j) {
            float d = CalculateDistance(atoms[i], atoms[j]);
            if (d < cutoff)
                bonds.push_back({i, j, d});
        }
    }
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




// Project 2D mouse coordinates to 3D arcball sphere
Vector3 ProjectToSphere(Vector2 point, int width, int height)
{
    float x = (2.0f * point.x - width) / width;
    float y = (height - 2.0f * point.y) / height;
    float z2 = 1.0f - x * x - y * y;
    float z = z2 > 0.0f ? sqrtf(z2) : 0.0f;
    return Vector3Normalize((Vector3){ x, y, z });
}

int main(void)
{
    const int screenWidth = 800;
    const int screenHeight = 600;
    SetWindowState(FLAG_WINDOW_RESIZABLE);
    const float ZoomSpeed = 1.0f;
    const float sensitivity = 4.0f;


    std::vector<Atom> atoms = loadXYZ("../data/bigmol.xyz");
    Vector3 com = CenterOfMolecule(atoms);
    std::vector<Bond> bonds;
    CalculateBonds(atoms, bonds, 1.7f);  // populate bonds based on distance

    // for (const Atom& atom : atoms) {
    //     std::cout << atom.type << "  " << atom.x << "  " << atom.y << "  " << atom.z << "\n";
    // }

    InitWindow(screenWidth, screenHeight, "Visualizer");
    SetTargetFPS(60);

    Camera3D camera = { 0 };
    camera.position = (Vector3){ 0.0f, 0.0f, 10.0f };
    camera.target = com; // (Vector3){ 0.0f, 0.0f, 0.0f };
    camera.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    camera.fovy = 45.0f;
    camera.projection = CAMERA_PERSPECTIVE;

    Quaternion rotation = QuaternionIdentity();
    Vector2 lastMousePos = { 0 };
    bool isDragging = false;

    Mesh sphereMesh = GenMeshSphere(0.2f, 16, 16);
    Model atomModel = LoadModelFromMesh(sphereMesh);

    while (!WindowShouldClose()) {
        Vector2 mousePos = GetMousePosition();

        if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
            isDragging = true;
            lastMousePos = mousePos;
        } else if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON)) {
            isDragging = false;
        }

        if (isDragging) {
            Vector3 va = ProjectToSphere(lastMousePos, screenWidth, screenHeight);
            Vector3 vb = ProjectToSphere(mousePos, screenWidth, screenHeight);

            Vector3 axis = Vector3CrossProduct(va, vb);
            float angle = acosf(fminf(Vector3DotProduct(va, vb), 1.0f));

            if (Vector3Length(axis) > 0.0001f) {
                Quaternion qDrag = QuaternionFromAxisAngle(Vector3Normalize(axis), angle*sensitivity);
                rotation = QuaternionMultiply(qDrag, rotation);
                rotation = QuaternionNormalize(rotation);
            }
            lastMousePos = mousePos;
        }

        float wheelMove = GetMouseWheelMove();
        if (wheelMove != 0.0f) {
            // Calculate the direction from the camera to the center of the molecule
            Vector3 direction = Vector3Subtract(camera.position, camera.target);
            direction = Vector3Normalize(direction);  // Normalize the direction vector
            // Adjust the camera position based on the scroll wheel movement
            camera.position = Vector3Add(camera.position, Vector3Scale(direction, -wheelMove * ZoomSpeed));
        }

        BeginDrawing();
        ClearBackground(BLACK);
        BeginMode3D(camera);

        Matrix transform = QuaternionToMatrix(rotation);
        rlPushMatrix();
        rlTranslatef(com.x, com.y, com.z);
        rlMultMatrixf(MatrixToFloat(transform));
        rlTranslatef(-com.x, -com.y, -com.z);


        // Draw atoms
        for (const Atom& atom : atoms) {
            Vector3 pos = { atom.x, atom.y, atom.z };
            atomModel.materials[0].maps[MATERIAL_MAP_DIFFUSE].color = GetColorForAtom(atom.type);
            DrawModelEx(atomModel, pos, (Vector3){0, 1, 0}, 0.0f, (Vector3){1, 1, 1}, WHITE);
        }

        // Draw bonds
        for (const Bond& bond : bonds) {
            Vector3 pos1 = {atoms[bond.atom1].x, atoms[bond.atom1].y, atoms[bond.atom1].z};
            Vector3 pos2 = {atoms[bond.atom2].x, atoms[bond.atom2].y, atoms[bond.atom2].z};
            DrawCylinderBetweenPoints(pos1, pos2, 0.05f, GRAY);
        }

        // rlBegin(RL_QUADS);
        // rlEnd();
        rlPopMatrix();
        EndMode3D();


        char qText[256];
        snprintf(qText, sizeof(qText), "Quaternion: w=%.3f, x=%.3f, y=%.3f, z=%.3f",
                 rotation.w, rotation.x, rotation.y, rotation.z);
        DrawText(qText, 10, screenHeight - 25, 16, GRAY);

        DrawFPS(10, 10);
        EndDrawing();
    }

    UnloadModel(atomModel);
    CloseWindow();
    return 0;
}

