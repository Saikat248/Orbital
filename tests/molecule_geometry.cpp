#include "core/MoleculeGeometry.h"

#include <cmath>
#include <iostream>

int main() {
    const std::vector<Atom> water{
        {"O", 0.0f, 0.0f, 0.0f},
        {"H", 0.9572f, 0.0f, 0.0f},
        {"H", -0.2400f, 0.9266f, 0.0f},
    };
    std::vector<Bond> bonds;
    CalculateBonds(water, bonds);
    if (bonds.size() != 2 || bonds[0].atom1 != 0 || bonds[0].atom2 != 1 ||
        bonds[1].atom1 != 0 || bonds[1].atom2 != 2 ||
        std::abs(bonds[0].distance - 0.9572f) > 1e-5f) {
        std::cerr << "Expected two O-H bonds and no H-H bond in water\n";
        return 1;
    }

    const std::vector<Atom> hydrogen{{"H", 0.0f, 0.0f, 0.0f}, {"H", 0.7414f, 0.0f, 0.0f}};
    CalculateBonds(hydrogen, bonds);
    if (bonds.size() != 1 || bonds[0].atom1 != 0 || bonds[0].atom2 != 1) {
        std::cerr << "Expected an H-H bond in molecular hydrogen\n";
        return 1;
    }

    // The starting geometry of the Q-Chem benzene optimization has stretched C-H bonds.
    const std::vector<Atom> stretchedCH{{"C", 0.0f, 0.0f, 0.0f}, {"H", 1.2955f, 0.0f, 0.0f}};
    CalculateBonds(stretchedCH, bonds);
    if (bonds.size() != 1) {
        std::cerr << "Expected the stretched C-H bond to be retained\n";
        return 1;
    }
}
