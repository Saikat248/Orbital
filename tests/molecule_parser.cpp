#include "parser/MoleculeParser.h"
#include "parser/OrcaOutputParser.h"
#include "parser/XyzParser.h"

#include <iostream>
#include <sstream>
#include <string>

namespace {
const std::string optimization = R"(* O   R   C   A *
Program Version 5.0.4
* GEOMETRY OPTIMIZATION CYCLE 1 *
CARTESIAN COORDINATES (ANGSTROEM)
-----
H 0 0 0
H 1.0 0 0

FINAL SINGLE POINT ENERGY -1.5
VIBRATIONAL FREQUENCIES
-----
0: 100.00 cm**-1

* GEOMETRY OPTIMIZATION CYCLE 2 *
CARTESIAN COORDINATES (ANGSTROEM)
-----
H 0 0 0
H 0.8 0 0

FINAL SINGLE POINT ENERGY -2.0
*** FINAL ENERGY EVALUATION AT THE STATIONARY POINT ***
)";

const std::string stationaryGeometry = R"(CARTESIAN COORDINATES (ANGSTROEM)
-----
H 0 0 0
H 0.75 0 0

FINAL SINGLE POINT ENERGY -2.1
)";

const std::string analysis = R"(Hartree-Fock type HFTyp .... RHF
ORBITAL ENERGIES
-----
NO OCC E(Eh) E(eV)
0 2.0000 -0.5 -13.6
1 0.0000  0.1   2.7

VIBRATIONAL FREQUENCIES
-----
0: 200.00 cm**-1

NORMAL MODES
-----
0
0 1.00
1 0.00
2 0.00
3 -1.00
4 0.00
5 0.00

IR SPECTRUM
-----
Mode freq eps Int
0: 200.00 0.0 0.50

)";

bool CheckOptimization() {
    std::istringstream file(optimization + stationaryGeometry + analysis);
    const auto result = ParseOrcaOutput(file);
    if (!result || result->trajectory.frames.size() != 2 || !result->analysis.geometry) return false;

    const auto& frames = result->trajectory.frames;
    const auto& geometry = *result->analysis.geometry;
    const auto& modes = result->analysis.vibrationalModes;
    const auto& orbitals = result->analysis.orbitals;
    return frames[0].atoms.at(1).x == 1.0f && frames[0].energyHartree == -1.5 &&
           frames[1].atoms.at(1).x == 0.8f && frames[1].energyHartree == -2.0 &&
           geometry.atoms.at(1).x == 0.75f && geometry.energyHartree == -2.1 &&
           modes.size() == 1 && modes[0].frequency == 200.0 && modes[0].irIntensity == 0.5 &&
           modes[0].displacements.size() == geometry.atoms.size() && modes[0].displacements[1][0] == -1.0f &&
           orbitals.size() == 2 && orbitals[0].alpha && orbitals[0].alpha->occupation == 1.0;
}

bool CheckMissingStationaryGeometry() {
    std::istringstream file(optimization + analysis);
    const auto result = ParseOrcaOutput(file);
    return result && result->trajectory.frames.size() == 2 && !result->analysis.geometry &&
           result->analysis.vibrationalModes.empty() && result->analysis.orbitals.empty();
}

bool CheckSinglePoint() {
    std::istringstream file("* O   R   C   A *\n" + stationaryGeometry + analysis);
    const auto result = ParseOrcaOutput(file);
    return result && result->trajectory.frames.size() == 1 && result->analysis.geometry &&
           result->analysis.geometry->atoms.at(1).x == result->trajectory.frames[0].atoms.at(1).x &&
           result->analysis.geometry->energyHartree == -2.1 && result->analysis.vibrationalModes.size() == 1;
}

bool CheckSpinOccupations() {
    std::istringstream file("* O   R   C   A *\n" + stationaryGeometry + R"(ORBITAL ENERGIES
-----
SPIN UP ORBITALS
NO OCC E(Eh) E(eV)
0 1.0000 -0.50 -13.60
1 0.0000  0.10   2.70

SPIN DOWN ORBITALS
NO OCC E(Eh) E(eV)
0 0.0000 -0.40 -10.80
1 0.2500  0.20   5.40
)");
    const auto result = ParseOrcaOutput(file);
    if (!result || result->analysis.orbitals.size() != 2) return false;
    const auto& alpha = result->analysis.orbitals[0].alpha;
    const auto& beta = result->analysis.orbitals[0].beta;
    const auto& fractional = result->analysis.orbitals[1].beta;
    return alpha && alpha->occupation == 1.0 && alpha->energyEv == -13.6 &&
           beta && beta->occupation == 0.0 && beta->energyEv == -10.8 &&
           fractional && fractional->occupation == 0.25 && fractional->energyHartree == 0.2;
}

bool CheckXyzStream() {
    std::istringstream file("\n1\nEnergy E -1.50\nH 0 0 0\n1\nNo energy\nH 1 0 0\n");
    const auto result = ParseXyz(file);
    if (!result || result->trajectory.frames.size() != 2) return false;
    const auto& frames = result->trajectory.frames;
    std::istringstream incomplete("1\nComplete frame\nH 0 0 0\n2\nIncomplete frame\nH 1 0 0\n");
    return frames[0].energyHartree == -1.5 && frames[0].atoms.at(0).x == 0.0f &&
           !frames[1].energyHartree && frames[1].atoms.at(0).x == 1.0f && !ParseXyz(incomplete);
}

bool CheckXyz(const char* path) {
    const auto result = ParseMoleculeFile(path);
    return result && result->type == MoleculeFileType::Xyz && result->trajectory.frames.size() == 55 &&
           result->trajectory.frames.front().energyHartree == -2623.826038195070 &&
           result->trajectory.frames.back().energyHartree == -2623.827062398947 && !result->analysis.geometry;
}

bool CheckXyzFixture(const char* path) {
    const auto result = ParseMoleculeFile(path);
    if (!result || result->type != MoleculeFileType::Xyz || result->trajectory.frames.size() != 2) return false;
    const auto& frames = result->trajectory.frames;
    return frames[0].energyHartree == -1.5 && frames[0].atoms.at(0).x == 0.0f &&
           frames[1].energyHartree == -1.25 && frames[1].atoms.at(0).x == 1.0f;
}
}

int main(int argc, char** argv) {
    if (!CheckOptimization()) {
        std::cerr << "Optimization frames and stationary-point analysis were not kept distinct\n";
        return 1;
    }
    if (!CheckMissingStationaryGeometry()) {
        std::cerr << "Analysis without stationary-point coordinates was attached to a trajectory frame\n";
        return 1;
    }
    if (!CheckSinglePoint()) {
        std::cerr << "Single-point analysis did not use its input coordinates\n";
        return 1;
    }
    if (!CheckSpinOccupations()) {
        std::cerr << "ORCA spin occupations or energies were paired incorrectly\n";
        return 1;
    }
    if (!CheckXyzStream() || argc != 3 || !CheckXyz(argv[1]) || !CheckXyzFixture(argv[2])) {
        std::cerr << "XYZ trajectory energies did not match their frames\n";
        return 1;
    }
}
