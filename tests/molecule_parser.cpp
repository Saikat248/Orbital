#include "core/AbsorptionSpectrum.h"
#include "core/LengthUnits.h"
#include "core/OrbitalGrid.h"
#include "parser/CubeParser.h"
#include "parser/MoleculeParser.h"
#include "parser/OrcaOutputParser.h"
#include "parser/QchemOutputParser.h"
#include "parser/XyzParser.h"

#include <cmath>
#include <filesystem>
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

bool CheckQchemOptimization() {
    const std::string header = "Welcome to Q-Chem\r\n Q-Chem 6.3 (devel)\r\n";
    const auto orientation = [](const char* x) {
        return std::string{" Standard Nuclear Orientation (Angstroms)\n"
                           " I Atom X Y Z\n"
                           " -----------\n"
                           " 1 H 0 0 0\n"
                           " 2 H "} + x + " 0 0\n -----------\n";
    };
    const std::string optimizationSteps = header + orientation("1.0") + orientation("1.0") +
        " Total energy = -0.9\n RMS gradient           =       4.908E-02\n"
        " OPTIMIZATION CYCLE:\t1\n" + orientation("0.75") +
        " Total energy = -1.1\n RMS gradient           =       4.108E-05\n Energy is -1.12345\n";
    std::istringstream complete(optimizationSteps + " Final energy is -1.123456789\n"
                               " ** OPTIMIZATION CONVERGED **\n" + orientation("0.75"));
    const auto parsed = ParseQchemOutput(complete);
    if (!parsed || parsed->type != MoleculeFileType::QchemOutput || parsed->version != "6.3" ||
        parsed->trajectory.frames.size() != 2 ||
        std::string_view{MoleculeFileTypeName(parsed->type)} != "Q-Chem output") return false;
    const auto& frames = parsed->trajectory.frames;
    if (frames[0].atoms.at(1).x != 1.0f || frames[0].energyHartree != -0.9 ||
        frames[0].rmsGradientHartreePerBohr != 4.908e-2 ||
        frames[1].atoms.at(1).x != 0.75f || frames[1].energyHartree != -1.123456789 ||
        frames[1].rmsGradientHartreePerBohr != 4.108e-5) return false;

    std::istringstream interrupted(optimizationSteps + " OPTIMIZATION CYCLE: 2\n"
                                  " Standard Nuclear Orientation (Angstroms)\n I Atom X Y Z\n"
                                  " -----------\n 1 H 0 0 0\n");
    const auto partial = ParseQchemOutput(interrupted);
    std::istringstream missingGradient(optimizationSteps + " OPTIMIZATION CYCLE: 2\n" + orientation("0.7") +
                                       " Total energy = -1.125\n RMS gradient = -1.0\n");
    const auto missing = ParseQchemOutput(missingGradient);
    std::istringstream singlePoint(header + orientation("0.75") +
                                   " Total energy in the final basis set = -1.12345\n"
                                   " Total energy for state 1: -0.5 au\n");
    const auto single = ParseQchemOutput(singlePoint);
    return partial && partial->trajectory.frames.size() == 2 &&
           partial->trajectory.frames.back().energyHartree == -1.12345 &&
           missing && missing->trajectory.frames.size() == 3 &&
           !missing->trajectory.frames.back().rmsGradientHartreePerBohr &&
           single && single->trajectory.frames.size() == 1 &&
           single->trajectory.frames.front().energyHartree == -1.12345 &&
           !single->trajectory.frames.front().rmsGradientHartreePerBohr;
}

bool CheckQchemFrequencies() {
    std::istringstream file(R"(Welcome to Q-Chem
 Standard Nuclear Orientation (Angstroms)
 I Atom X Y Z
 -----------
 1 C 0 0 0
 2 H 1 0 0
 -----------
 Total energy = -38.0
 **  VIBRATIONAL ANALYSIS  **

 Mode:            1                   2
 Frequency:    -22.31              607.21
 IR Intens:      0.000              79.798
                X     Y     Z       X     Y     Z
 C            0.1   0.2   0.3    -0.4   0.5  -0.6
 H           -0.1   0.3   0.2     0.3   0.4   0.5
 TransDip     0.0   0.0   0.0     0.0   0.1   0.0

 Mode:            3
 Frequency:    820.73
 IR Intens:      1.835
                X     Y     Z
 C            0.3  -0.2   0.1
 C            0.2   0.3  -0.1
 TransDip     0.0   0.1   0.0

 Mode:            4
 Frequency:   1032.42
                X     Y     Z
 C           -0.1  -0.2   0.3
 H            0.1   0.2  -0.3
 TransDip     0.0   0.0   0.0

 STANDARD THERMODYNAMIC QUANTITIES
)");
    const auto parsed = ParseQchemOutput(file);
    if (!parsed || !parsed->analysis.geometry || parsed->trajectory.frames.size() != 1) return false;
    const auto& geometry = *parsed->analysis.geometry;
    const auto& modes = parsed->analysis.vibrationalModes;
    return geometry.atoms.size() == 2 && geometry.atoms[1].x == 1.0f && geometry.energyHartree == -38.0 &&
           modes.size() == 4 && modes[0].number == 1 && modes[0].frequency == -22.31 && modes[0].irIntensity == 0.0 &&
           modes[0].displacements.size() == 2 && modes[0].displacements[1][1] == 0.3f &&
           modes[1].number == 2 && modes[1].frequency == 607.21 && modes[1].irIntensity == 79.798 &&
           modes[1].displacements.size() == 2 && modes[1].displacements[0][2] == -0.6f &&
           modes[2].frequency == 820.73 && modes[2].irIntensity == 1.835 && modes[2].displacements.empty() &&
           modes[3].number == 4 && !modes[3].irIntensity && modes[3].displacements.size() == 2;
}

bool CheckQchemAbsorptionSpectrum() {
    const std::string tda = R"(Welcome to Q-Chem
 Standard Nuclear Orientation (Angstroms)
 I Atom X Y Z
 -----------
 1 C 0 0 0
 -----------
 Total energy = -38.0
 -----------
 TDDFT/TDA Excitation Energies
 -----------

 Excited state   1: excitation energy (eV) = 5.2639
    Strength   : 0.11
 Excited state   2: excitation energy (eV) = 6.2794
    Strength   : 0.08
 -----------
)";
    std::istringstream tdaOnly(tda);
    const auto fallback = ParseQchemOutput(tdaOnly);
    if (!fallback || fallback->analysis.absorptionTransitions.size() != 2 ||
        fallback->analysis.absorptionTransitions[0].energyEv != 5.2639) return false;

    std::istringstream full(tda + R"(
 -----------
 TDDFT Excitation Energies
 -----------

 Excited state   1: excitation energy (eV) = 5.2417
 Total energy for state   1: -37.8 au
    Strength   : 0.0
 Excited state   2: excitation energy (eV) = 6.0065
 Excited state   3: excitation energy (eV) = 7.0770
    Strength   : 5.482374573E-01
 Excited state   4: excitation energy (eV) = -1.0
    Strength   : 0.2
 Excited state   5: excitation energy (eV) = 8.0
 -----------
    Strength   : 0.3
)");
    const auto parsed = ParseQchemOutput(full);
    if (!parsed || !parsed->analysis.geometry || parsed->analysis.geometry->energyHartree != -38.0)
        return false;
    const auto& transitions = parsed->analysis.absorptionTransitions;
    return transitions.size() == 2 &&
           transitions[0].label == "1" && transitions[0].energyEv == 5.2417 &&
           transitions[0].oscillatorStrength == 0.0 &&
           transitions[1].label == "3" && transitions[1].energyEv == 7.0770 &&
           transitions[1].oscillatorStrength == 0.5482374573;
}

bool CheckQchemOccupations() {
    const std::string header = R"(Welcome to Q-Chem
 Standard Nuclear Orientation (Angstroms)
 I Atom X Y Z
 -----------
 1 H 0 0 0
 -----------
 There are 1 alpha and 1 beta electrons
)";
    const std::string energyTable = R"(Orbital Energies (a.u.)
 -----------
 Alpha MOs
 -- Occupied --
 -0.5000
 -- Virtual --
 0.1250 0.2500
 -----------
)";
    std::istringstream closed(header + " A restricted SCF calculation will be\n" + energyTable);
    const auto parsed = ParseQchemOutput(closed);
    if (!parsed || !parsed->analysis.geometry || parsed->analysis.wavefunction) return false;
    const auto& levels = parsed->analysis.orbitals;
    if (levels.size() != 3 || levels[0].number != 1 || !levels[0].alpha || !levels[0].beta ||
        levels[0].alpha->energyHartree != -0.5 || std::abs(levels[0].alpha->energyEv + 13.605693122994) > 1e-9 ||
        levels[0].alpha->occupation != 1.0 || levels[0].beta->occupation != 1.0 ||
        !levels[1].beta || levels[1].beta->energyHartree != 0.125 || levels[1].beta->occupation != 0.0) return false;

    std::istringstream open(header + " An unrestricted SCF calculation will be\n" + energyTable + R"(
 Beta MOs
 -- Occupied --
 -0.3750
 -- Virtual --
 0.3750
 -----------
)");
    const auto spinResolved = ParseQchemOutput(open);
    if (!spinResolved || spinResolved->analysis.orbitals.size() != 3) return false;
    const auto& spinLevels = spinResolved->analysis.orbitals;
    if (!spinLevels[0].beta || spinLevels[0].beta->energyHartree != -0.375 ||
        !spinLevels[1].beta || spinLevels[1].beta->occupation != 0.0 || spinLevels[2].beta) return false;

    const std::string finalStep = header + " A restricted SCF calculation will be\n" + energyTable + R"(
 OPTIMIZATION CYCLE: 1
 Standard Nuclear Orientation (Angstroms)
 I Atom X Y Z
 -----------
 1 H 1 0 0
 -----------
 A restricted SCF calculation will be
 Orbital Energies (a.u.)
 -----------
 Alpha MOs
 -- Occupied --
 -0.75
 -- Virtual --
  0.25
 -----------
 ** OPTIMIZATION CONVERGED **
 Standard Nuclear Orientation (Angstroms)
 I Atom X Y Z
 -----------
)";
    std::istringstream repeated(finalStep + " 1 H 1 0 0\n -----------\n");
    std::istringstream changed(finalStep + " 1 H 2 0 0\n -----------\n");
    const auto same = ParseQchemOutput(repeated);
    const auto different = ParseQchemOutput(changed);
    return same && same->trajectory.frames.size() == 2 && same->analysis.geometry &&
           same->analysis.geometry->atoms[0].x == 1.0f && same->analysis.orbitals.size() == 2 &&
           same->analysis.orbitals[0].alpha && same->analysis.orbitals[0].alpha->energyHartree == -0.75 &&
           different && different->trajectory.frames.size() == 3 && different->analysis.orbitals.empty();
}

bool CheckQchemPrintedOrbitals() {
    const std::string header = R"(Welcome to Q-Chem
 Standard Nuclear Orientation (Angstroms)
 I Atom X Y Z
 -----------
 1 C 0 0 0
 -----------
 There are 1 alpha and 1 beta electrons
 Basis set in general basis input format:
 -----
 $basis
 C 0
 S 1 1.0
 1.0D+00 1.0
 P 1 1.0
 2.0 1.0
 D 1 1.0
 3.0 1.0
 ****
 $end
)";
    const auto printMatrices = [](const char* spin, int sign) {
        std::ostringstream output;
        for (const bool coefficients : {false, true}) {
            output << " Final " << spin << (coefficients ? " MO Coefficients\n" : " MO Eigenvalues\n");
            for (int first : {1, 7}) {
                const int last = first == 1 ? 6 : 9;
                for (int column = first; column <= last; ++column) output << ' ' << column;
                output << '\n';
                for (int row = 1; row <= (coefficients ? 9 : 1); ++row) {
                    output << row;
                    for (int column = first; column <= last; ++column) {
                        if (coefficients) output << ' ' << sign * (10 * column + row);
                        else output << ' ' << column - 2.5;
                    }
                    output << '\n';
                }
            }
        }
        return output.str();
    };
    const auto basisCount = " There are 3 shells and 9 basis functions\n";
    const auto restricted = " A restricted SCF calculation will be\n";
    const auto alpha = printMatrices("Alpha", 1);
    std::istringstream closed(header + basisCount + restricted + alpha + R"( Total energy = -37.5
 Orbital Energies (a.u.)
 -----------
 Alpha MOs
 -- Occupied --
 -1.49
 -- Virtual --
 -0.49 0.51 1.51 2.51 3.51 4.51 5.51 6.51
 -----------
)");
    const auto parsed = ParseQchemOutput(closed);
    if (!parsed || !parsed->analysis.geometry || !parsed->analysis.wavefunction ||
        parsed->analysis.geometry->energyHartree != -37.5) return false;
    const auto& wavefunction = *parsed->analysis.wavefunction;
    if (wavefunction.shells.size() != 3 || wavefunction.shells[0].primitives[0].exponent != 1.0 ||
        wavefunction.orbitals.size() != 9 || wavefunction.orbitals[0].spin != OrbitalSpin::Shared ||
        wavefunction.orbitals[0].occupation != 2.0 || wavefunction.orbitals[1].occupation != 0.0) return false;
    const auto& levels = parsed->analysis.orbitals;
    if (levels.size() != 9 || !levels[0].alpha || !levels[0].beta ||
        levels[0].alpha->energyHartree != wavefunction.orbitals[0].energyHartree ||
        levels[0].beta->energyHartree != -1.5 || levels[0].beta->occupation != 1.0) return false;
    const auto& last = wavefunction.orbitals.back();
    if (last.number != 9 || last.energyHartree != 6.5 ||
        last.coefficients != std::vector<float>{91, 94, 92, 93, 97, 98, 96, 99, 95}) return false;

    std::istringstream open(header + basisCount + " An unrestricted SCF calculation will be\n" +
                            alpha + printMatrices("Beta", -1));
    const auto spinResolved = ParseQchemOutput(open);
    if (!spinResolved || !spinResolved->analysis.wavefunction) return false;
    const auto& spinOrbitals = spinResolved->analysis.wavefunction->orbitals;
    if (spinOrbitals.size() != 18 || spinOrbitals[0].spin != OrbitalSpin::Alpha ||
        spinOrbitals[0].occupation != 1.0 || spinOrbitals[9].spin != OrbitalSpin::Beta ||
        spinOrbitals[9].occupation != 1.0 || spinOrbitals[9].coefficients[4] != -17.0f) return false;

    std::istringstream cartesian(header + " There are 3 shells and 10 basis functions\n" + restricted + alpha);
    const auto lastRow = alpha.rfind('\n', alpha.size() - 2) + 1;
    std::istringstream truncated(header + basisCount + restricted + alpha.substr(0, lastRow));
    const auto unsupported = ParseQchemOutput(cartesian);
    const auto incomplete = ParseQchemOutput(truncated);
    return unsupported && !unsupported->analysis.wavefunction && incomplete && !incomplete->analysis.wavefunction;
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

bool CheckOutputDispatch(const std::filesystem::path& fixtures) {
    const auto orca = ParseMoleculeFile((fixtures / "orca-session.txt").string());
    if (!orca || orca->type != MoleculeFileType::OrcaOutput || orca->version != "5.0.4" ||
        orca->trajectory.frames.size() != 1 || orca->trajectory.frames[0].energyHartree != -0.5) return false;

    const auto qchem = ParseMoleculeFile((fixtures / "qchem-session.data").string());
    if (!qchem || qchem->type != MoleculeFileType::QchemOutput || qchem->version != "6.3" ||
        qchem->trajectory.frames.size() != 1 || qchem->trajectory.frames[0].energyHartree != -0.6) return false;

    const auto cube = ParseMoleculeFile((fixtures / "dispatch.CUB").string());
    return !ParseMoleculeFile((fixtures / "unrecognized.out").string()) &&
           cube && cube->type == MoleculeFileType::Cube && cube->cube &&
           cube->cube->fieldType == CubeFieldType::Unknown &&
           cube->cube->values.size() == 1 && cube->cube->values[0] == 0.5f;
}

bool CheckCubeFieldTypes() {
    const auto parse = [](std::string comments, bool indexed) {
        comments += indexed ? "-1 0 0 0\n" : "1 0 0 0\n";
        comments += "1 1 0 0\n1 0 1 0\n1 0 0 1\n1 0 0 0 0\n";
        if (indexed) comments += "1 21\n";
        comments += "0.5\n";
        std::istringstream input{comments};
        return ParseCube(input);
    };
    const auto indexedMo = parse("Title\nCube comment\n", true);
    const auto labelledMo = parse("Title\nAlpha MO coefficients\n", false);
    const auto density = parse("Title\n  Total Electron Density  \n", false);
    const auto spin = parse("Title\nSpin density\n", false);
    const auto ambiguous = parse("Molecular orbital 21\nElectron density\n", false);
    return indexedMo && indexedMo->cube && indexedMo->cube->fieldType == CubeFieldType::MolecularOrbital &&
           indexedMo->cube->orbitalLabel == "MO 21" && indexedMo->cube->values[0] == 0.5f &&
           labelledMo && labelledMo->cube && labelledMo->cube->fieldType == CubeFieldType::MolecularOrbital &&
           density && density->cube && density->cube->fieldType == CubeFieldType::ElectronDensity &&
           spin && spin->cube && spin->cube->fieldType == CubeFieldType::Other &&
           ambiguous && ambiguous->cube && ambiguous->cube->fieldType == CubeFieldType::Unknown;
}
}

int main(int argc, char** argv) {
    if (!CheckOptimization()) {
        std::cerr << "Optimization frames and stationary-point analysis were not kept distinct\n";
        return 1;
    }
    if (!CheckQchemOptimization()) {
        std::cerr << "Q-Chem geometries and energies did not match their optimization frames\n";
        return 1;
    }
    if (!CheckQchemFrequencies()) {
        std::cerr << "Q-Chem frequencies, IR intensities, or normal-mode vectors did not match their modes\n";
        return 1;
    }
    if (!CheckQchemAbsorptionSpectrum()) {
        std::cerr << "Q-Chem absorption transitions did not match their excited states or preferred TDDFT table\n";
        return 1;
    }
    if (!CheckQchemPrintedOrbitals()) {
        std::cerr << "Q-Chem MO eigenvalues, occupations, or reordered basis coefficients did not match\n";
        return 1;
    }
    if (!CheckQchemOccupations()) {
        std::cerr << "Q-Chem orbital occupations did not match the spin tables or final geometry\n";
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
    if (!CheckOutputDispatch(std::filesystem::path(argv[2]).parent_path())) {
        std::cerr << "File dispatch did not select the parser for the format or first recognized banner\n";
        return 1;
    }
    if (!CheckCubeFieldTypes()) {
        std::cerr << "Cube field types did not match the dataset or header metadata\n";
        return 1;
    }
}
