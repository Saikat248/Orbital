#include "core/AbsorptionSpectrum.h"
#include "core/LengthUnits.h"
#include "core/OrbitalGrid.h"
#include "parser/MoleculeParser.h"
#include "parser/OrcaOutputParser.h"
#include "parser/XyzParser.h"

#include <cmath>
#include <iostream>
#include <numbers>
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

bool CheckPrintedOrbitals() {
    const std::string output = R"(* O   R   C   A *
CARTESIAN COORDINATES (ANGSTROEM)
-----
H 0 0 0

BASIS SET IN INPUT FORMAT
-----
NewGTO H
S 1
 1 1.0D+00 0.5
P 1
 1 1.0 1.0
D 1
 1 1.0 1.0
end;
MOLECULAR ORBITALS
-----
0 1
-0.5 0.5
2.0 0.0
--------  --------
0H 1s 1.0 0.0
0H 1pz 0.0 0.0
0H 1px 0.0 0.0
0H 1py 0.0 0.0
0H 1dz2 0.0 0.0
  0H   1dxz       0.000000-12.000000
0H 1dyz 0.0 0.0
0H 1dx2y2 0.0 0.0
0H 1dxy 0.0 0.0
)";
    std::istringstream file(output);
    const auto result = ParseOrcaOutput(file);
    if (!result || !result->analysis.geometry || !result->analysis.wavefunction) return false;
    const auto& wf = *result->analysis.wavefunction;
    if (wf.orbitals.size() != 2 || wf.orbitals[0].occupation != 2.0 || wf.orbitals[1].energyHartree != 0.5 ||
        wf.orbitals[1].coefficients.size() != 9 || wf.orbitals[1].coefficients[5] != -12.0f) return false;
    const auto& atoms = result->analysis.geometry->atoms;
    const auto s = SampleMolecularOrbital(atoms, wf, 0);
    const auto dxz = SampleMolecularOrbital(atoms, wf, 1);
    if (!s || !dxz) return false;
    const auto low = SampleMolecularOrbital(atoms, wf, 0, OrbitalGridQuality::Low);
    const auto high = SampleMolecularOrbital(atoms, wf, 0, OrbitalGridQuality::High);
    if (!low || !high || !(low->values.size() < s->values.size() && s->values.size() < high->values.size()) ||
        low->origin.x != high->origin.x || low->origin.y != high->origin.y || low->origin.z != high->origin.z)
        return false;

    const auto [nx, ny, nz] = s->dimensions;
    const int ix = 3 * nx / 5, iy = ny / 2, iz = 2 * nz / 5;
    const std::size_t index = (static_cast<std::size_t>(ix) * ny + iy) * nz + iz;
    const double x = (s->origin.x + ix * s->axes[0].x) / BohrToAngstrom;
    const double y = (s->origin.y + iy * s->axes[1].y) / BohrToAngstrom;
    const double z = (s->origin.z + iz * s->axes[2].z) / BohrToAngstrom;
    const double reference = std::pow(2.0 / std::numbers::pi, 0.75) * std::exp(-(x*x + y*y + z*z));
    const double referenceDxz = -12.0 * 4.0 * x * z * reference;

    auto incomplete = output;
    incomplete.erase(incomplete.find("0H 1dxy"));
    std::istringstream badFile(incomplete);
    const auto bad = ParseOrcaOutput(badFile);
    return bad && !bad->analysis.wavefunction && std::abs(s->values[index] - reference) < 1e-6 &&
           std::abs(dxz->values[index] - referenceDxz) < 1e-5;
}

bool CheckAbsorptionSpectrum() {
    const std::string header = R"(* O   R   C   A *
CARTESIAN COORDINATES (ANGSTROEM)
-----
H 0 0 0

ABSORPTION SPECTRUM VIA TRANSITION ELECTRIC DIPOLE MOMENTS
-----
)";
    std::istringstream legacy(header + R"(State Energy Wavelength fosc T2 TX TY TZ
      (cm-1) (nm)       (au**2) (au) (au) (au)
-----
   1  45989.1 217.4 0.000000000 0 0 0 0
   6  65496.5 152.7 1.012908142 5.09129 2.25422 -0.09270 0.03421

ABSORPTION SPECTRUM VIA TRANSITION VELOCITY DIPOLE MOMENTS
-----
State Energy Wavelength fosc P2 PX PY PZ
   6  65496.5 152.7 0.45 0 0 0 0
)");
    const auto parsed = ParseOrcaOutput(legacy);
    if (!parsed || !parsed->analysis.geometry) return false;
    const auto& lines = parsed->analysis.absorptionTransitions;
    if (lines.size() != 2 || lines[0].label != "1" || lines[0].oscillatorStrength != 0.0 ||
        lines[1].label != "6" || lines[1].oscillatorStrength != 1.012908142 ||
        std::abs(PhotonEvNanometers / lines[1].energyEv - 152.68) > 0.01) return false;

    std::istringstream modern(header + R"(Transition Energy Energy Wavelength fosc(D2) D2 DX DY DZ
           (eV)   (cm-1) (nm)                    (au**2) (au) (au) (au)
-----
  0-1A -> 2-1A 5.000000 40327.7 248.0 0.100000000 0 0 0 0
  0-1A -> 3-1A 5.000000 40327.7 248.0 0.200000000 0 0 0 0
)");
    const auto modernParsed = ParseOrcaOutput(modern);
    if (!modernParsed || modernParsed->analysis.absorptionTransitions.size() != 2) return false;
    const auto& modernLines = modernParsed->analysis.absorptionTransitions;
    if (modernLines[0].label != "0-1A -> 2-1A" || modernLines[0].energyEv != 5.0 ||
        modernLines[0].oscillatorStrength != 0.1) return false;
    const auto curve = BroadenAbsorptionSpectrum(modernLines, 0.32);
    const auto midpoint = curve.intensities.size() / 2;
    // The 512-interval sample spans six FWHM and contains both the peak and its near-half-maximum neighbors.
    const auto nearHalfMaximum = midpoint + 43;
    return curve.wavelengthsNm.front() < curve.wavelengthsNm.back() &&
           std::abs(curve.wavelengthsNm[midpoint] - PhotonEvNanometers / 5.0) < 1e-9 &&
           std::abs(curve.intensities[midpoint] - 0.3) < 1e-9 &&
           std::abs(curve.intensities[nearHalfMaximum] - 0.15) < 0.002;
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
    if (!CheckPrintedOrbitals()) {
        std::cerr << "ORCA coefficients or normalized basis evaluation did not match the orbital reference\n";
        return 1;
    }
    if (!CheckAbsorptionSpectrum()) {
        std::cerr << "ORCA absorption transitions or Gaussian broadening did not match the spectrum reference\n";
        return 1;
    }
    if (!CheckXyzStream() || argc != 3 || !CheckXyz(argv[1]) || !CheckXyzFixture(argv[2])) {
        std::cerr << "XYZ trajectory energies did not match their frames\n";
        return 1;
    }
}
