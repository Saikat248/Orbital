//
// Created by Saikat Roy on 31/08/25.
//

#ifndef MEASUREMENT_H
#define MEASUREMENT_H
#include "raylib.h"
#include "loader.h"


class Measurement {

public:
    Measurement();
    // int numSelected = 0;
    // int selectedAtoms[4] = {-1, -1, -1, -1};

    // void ResetDistance() {
    //     numSelectedDistance = 0;
    //     std::fill(std::begin(selectedAtomsDistance), std::end(selectedAtomsDistance), -1);
    // }
    //
    // void ResetDihedral() {
    //     numSelectedDihedral = 0;
    //     std::fill(std::begin(selectedAtomsDihedral), std::end(selectedAtomsDihedral), -1);
    // }

    void ResetDistance();
    void ResetDihedral();

private:
    int closetAtomIndex = -1;
    // Distance measurement
    int selectedAtomsDistance[2] = {-1, -1};
    int numSelectedDistance = 0;

    // Dihedral measurement
    int selectedAtomsDihedral[4] = {-1, -1, -1, -1};
    int numSelectedDihedral = 0;


private:
    int ClosestAtomToMouse(const std::vector<Atom>& atoms, const Quaternion& rotation,
                            const Vector3& com, const Camera3D& camera,
                            const RenderTexture2D& viewTexture, float threshold = 10.0f);


public:
    void UpdateDistance(const std::vector<Atom>& atoms, const Quaternion& rotation,
                    const Vector3& com, const Camera3D& camera,
                    const RenderTexture2D& viewTexture, std::string &distanceLabel);

    void UpdateDihedral(const std::vector<Atom>& atoms, const Quaternion& rotation,
                    const Vector3& com, const Camera3D& camera,
                    const RenderTexture2D& viewTexture, std::string &dihedLabel);

    void DrawDistance(const std::vector<Atom>& atoms);
    void DrawDihedral(const std::vector<Atom>& atoms);

    void UpdateDisanceLabel(const std::vector<Atom>& atoms, std::string &disanceLabel);


};



#endif //MEASUREMENT_H
