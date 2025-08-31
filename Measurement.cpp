//
// Created by Saikat Roy on 31/08/25.
//
#include "raylib.h"
#include "raymath.h"
#include "imgui.h"
#include "loader.h"
#include <iostream>
#include <sstream>
#include <iomanip>
#include "Measurement.h"

Measurement::Measurement() {
    // Reset();
}

// void Measurement::Reset() {
    // selectedAtom1 = selectedAtom2 = selectedAtom3 = selectedAtom4 = -1;
    // closetAtomIndex = -1;
    // numSelected = 0;
    // for (int &idx : selectedAtoms) idx = -1;
// }

void Measurement::ResetDistance() {
    numSelectedDistance = 0;
    std::fill(std::begin(selectedAtomsDistance), std::end(selectedAtomsDistance), -1);
}

void Measurement::ResetDihedral() {
    numSelectedDihedral = 0;
    std::fill(std::begin(selectedAtomsDihedral), std::end(selectedAtomsDihedral), -1);
}

int Measurement::ClosestAtomToMouse(const std::vector<Atom>& atoms,
                                    const Quaternion& rotation,
                                    const Vector3& com,
                                    const Camera3D& camera,
                                    const RenderTexture2D& viewTexture,
                                    float threshold) {

    ImVec2 imguiMousePos = ImGui::GetMousePos();
    ImVec2 windowPos = ImGui::GetWindowPos();

    Vector2 mousePos = {
        imguiMousePos.x - windowPos.x,
        imguiMousePos.y - windowPos.y
    };

    float closestDist = 1e6f;
    int closestAtomIndex = -1;

    for (size_t i = 0; i < atoms.size(); ++i) {
        Vector3 pos = {atoms[i].x, atoms[i].y, atoms[i].z};
        Vector3 shifted = Vector3Subtract(pos, com);
        shifted = Vector3RotateByQuaternion(shifted, rotation);
        Vector3 rotatedPos = Vector3Add(shifted, com);

        Vector2 screenPos = GetWorldToScreenEx(rotatedPos, camera,
            (float)viewTexture.texture.width, (float)viewTexture.texture.height);

        float dist = Vector2Distance(mousePos, screenPos);
        if (dist < threshold && dist < closestDist) {
            closestDist = dist;
            closestAtomIndex = (int)i;
        }
    }
    return closestAtomIndex;
}

void Measurement::UpdateDistance(const std::vector<Atom>& atoms,
                                 const Quaternion& rotation,
                                 const Vector3& com,
                                 const Camera3D& camera,
                                 const RenderTexture2D& viewTexture,
                                 std::string &distanceLabel) {
    int closestAtomIndex = ClosestAtomToMouse(atoms, rotation, com, camera, viewTexture);

    if (closestAtomIndex != -1 && numSelectedDistance < 2) {
        selectedAtomsDistance[numSelectedDistance] = closestAtomIndex;
        std::cout << "Selected Atom: " << closestAtomIndex << std::endl;
        numSelectedDistance++;

        if (numSelectedDistance == 2) {
            const Atom &a1 = atoms[selectedAtomsDistance[0]];
            const Atom &a2 = atoms[selectedAtomsDistance[1]];
            float dist3d = CalculateDistance(a1, a2);

            std::ostringstream oss;
            oss << "Distance: " << std::fixed << std::setprecision(5) << dist3d << " Å";
            std::cout  << "Distance: " << std::fixed << std::setprecision(5) << dist3d << " Å" << std::endl;
            distanceLabel = oss.str();
        }
    }

}

void Measurement::UpdateDihedral(const std::vector<Atom>& atoms,
                                 const Quaternion& rotation,
                                 const Vector3& com,
                                 const Camera3D& camera,
                                 const RenderTexture2D& viewTexture, std::string &dihedLabel) {



    int closestAtomIndex = ClosestAtomToMouse(atoms, rotation, com, camera, viewTexture);
    if (closestAtomIndex != -1) {
        if (numSelectedDihedral < 4) {
            selectedAtomsDihedral[numSelectedDihedral++] = closestAtomIndex;
            std::cout << "Selected atom " << numSelectedDihedral << ": " << closestAtomIndex << std::endl;
        }
        if (numSelectedDihedral == 4) {
            const Atom &A = atoms[selectedAtomsDihedral[0]];
            const Atom &B = atoms[selectedAtomsDihedral[1]];
            const Atom &C = atoms[selectedAtomsDihedral[2]];
            const Atom &D = atoms[selectedAtomsDihedral[3]];

            float angle = CalculateDihedralAngle(A, B, C, D);
            std::ostringstream oss_dihed;
            oss_dihed << "Dihedral Angle: " << std::fixed << std::setprecision(2) << angle << "°";
            std::cout << "Dihedral Angle: " << std::fixed << std::setprecision(2) << angle << "°" << std::endl;
            dihedLabel = oss_dihed.str();
        }
    }
}

// void Measurement::Draw(const std::vector<Atom>& atoms) {
//     rlDisableDepthTest();
//     rlSetBlendMode(RL_BLEND_ADDITIVE);
//
//     if (numSelected > 1) {
//         Vector3 pos[4];
//         for (int i = 0; i < numSelected; ++i) {
//             int idx = selectedAtoms[i];
//             pos[i] = {atoms[idx].x, atoms[idx].y, atoms[idx].z};
//         }
//
//         int segments = 30;
//         for (int i = 0; i < numSelected - 1; ++i) {
//             for (int j = 0; j < segments; j += 2) {
//                 float t1 = (float)j / segments;
//                 float t2 = (float)(j + 1) / segments;
//                 Vector3 start = Vector3Lerp(pos[i], pos[i + 1], t1);
//                 Vector3 end = Vector3Lerp(pos[i], pos[i + 1], t2);
//                 DrawCylinderBetweenPoints(start, end, 0.08f, YELLOW);
//             }
//         }
//     }
//
//     rlSetBlendMode(RL_BLEND_ALPHA);
//     rlEnableDepthTest();
// }

void Measurement::DrawDistance(const std::vector<Atom>& atoms) {
    if (numSelectedDistance < 2) return;

    rlDisableDepthTest();
    rlSetBlendMode(RL_BLEND_ADDITIVE);
    Vector3 pos[2];
    for (int i = 0; i < 2; ++i) {
        int idx = selectedAtomsDistance[i];
        pos[i] = {atoms[idx].x, atoms[idx].y, atoms[idx].z};
    }

    int segments = 30;
    for (int j = 0; j < segments; j += 2) {
        float t1 = (float)j / segments;
        float t2 = (float)(j + 1) / segments;
        Vector3 start = Vector3Lerp(pos[0], pos[1], t1);
        Vector3 end = Vector3Lerp(pos[0], pos[1], t2);
        DrawCylinderBetweenPoints(start, end, 0.08f, YELLOW);
    }
    rlSetBlendMode(RL_BLEND_ALPHA);
    rlEnableDepthTest();
}

void Measurement::DrawDihedral(const std::vector<Atom>& atoms) {
    if (numSelectedDihedral < 2) return;

    rlDisableDepthTest();
    rlSetBlendMode(RL_BLEND_ADDITIVE);
    Vector3 pos[4];
    for (int i = 0; i < numSelectedDihedral; ++i) {
        int idx = selectedAtomsDihedral[i];
        pos[i] = {atoms[idx].x, atoms[idx].y, atoms[idx].z};
    }

    int segments = 30;
    for (int i = 0; i < numSelectedDihedral - 1; ++i) {
        for (int j = 0; j < segments; j += 2) {
            float t1 = (float)j / segments;
            float t2 = (float)(j + 1) / segments;
            Vector3 start = Vector3Lerp(pos[i], pos[i + 1], t1);
            Vector3 end = Vector3Lerp(pos[i], pos[i + 1], t2);
            DrawCylinderBetweenPoints(start, end, 0.08f, ORANGE);
        }
    }
    rlSetBlendMode(RL_BLEND_ALPHA);
    rlEnableDepthTest();
}





void Measurement::UpdateDisanceLabel(const std::vector<Atom>& atoms, std::string &distanceLabel) {
    if (numSelectedDistance == 2) {
        const Atom &a1 = atoms[selectedAtomsDistance[0]];
        const Atom &a2 = atoms[selectedAtomsDistance[1]];
        float dist3d = CalculateDistance(a1, a2);

        std::ostringstream oss;
        oss << "Distance: " << std::fixed << std::setprecision(5) << dist3d << " Å";
        std::cout  << "Distance: " << std::fixed << std::setprecision(5) << dist3d << " Å" << std::endl;
        distanceLabel = oss.str();
    }
}
