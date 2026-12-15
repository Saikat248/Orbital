#pragma once

#include "MoleculeData.h"

#include <span>

// Photon energy times wavelength, in eV nm.
inline constexpr double PhotonEvNanometers = 1239.8419843320026;

struct AbsorptionSpectrum {
    std::vector<double> wavelengthsNm;
    std::vector<double> intensities;
};

AbsorptionSpectrum BroadenAbsorptionSpectrum(std::span<const AbsorptionTransition> transitions, double fwhmEv);
