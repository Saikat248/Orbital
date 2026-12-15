#include "AbsorptionSpectrum.h"

#include <algorithm>
#include <cmath>
#include <numbers>

AbsorptionSpectrum BroadenAbsorptionSpectrum(std::span<const AbsorptionTransition> transitions, double fwhmEv) {
    if (transitions.empty() || !std::isfinite(fwhmEv) || fwhmEv <= 0.0) return {};

    const auto [lowest, highest] = std::ranges::minmax_element(transitions, {}, &AbsorptionTransition::energyEv);
    const double minEnergy = std::max(lowest->energyEv * 0.5, lowest->energyEv - 3.0 * fwhmEv);
    const double maxEnergy = highest->energyEv + 3.0 * fwhmEv;
    const double energyRange = maxEnergy - minEnergy;
    constexpr double samplesPerFwhm = 48.0;
    const auto intervals = static_cast<std::size_t>(
        std::clamp(std::ceil(samplesPerFwhm * energyRange / fwhmEv), 512.0, 16384.0));

    AbsorptionSpectrum spectrum;
    spectrum.wavelengthsNm.reserve(intervals + 1);
    spectrum.intensities.reserve(intervals + 1);
    for (std::size_t sample = 0; sample <= intervals; ++sample) {
        const double fraction = static_cast<double>(sample) / static_cast<double>(intervals);
        const double energy = std::lerp(maxEnergy, minEnergy, fraction);
        double intensity = 0.0;
        for (const auto& transition : transitions) {
            const double distance = (energy - transition.energyEv) / fwhmEv;
            if (std::abs(distance) <= 3.0) {
                intensity += transition.oscillatorStrength * std::exp(-4.0 * std::numbers::ln2 * distance * distance);
            }
        }
        spectrum.wavelengthsNm.push_back(PhotonEvNanometers / energy);
        spectrum.intensities.push_back(intensity);
    }
    return spectrum;
}
