#include "VibrationPlayback.h"

#include <algorithm>
#include <cmath>
#include <numbers>

void VibrationPlayback::SetDisplacements(std::span<const std::array<float, 3>> displacements) {
    Stop();
    directions.clear();
    float largest = 0.0f;
    for (const auto& shift : displacements) {
        const float length = std::hypot(shift[0], shift[1], shift[2]);
        if (!std::isfinite(length)) return;
        largest = std::max(largest, length);
    }
    if (largest == 0.0f) return;

    directions.reserve(displacements.size());
    for (const auto& shift : displacements) {
        directions.push_back({shift[0] / largest, shift[1] / largest, shift[2] / largest});
    }
}

bool VibrationPlayback::CanStart(std::size_t atomCount) const {
    return atomCount != 0 && directions.size() == atomCount;
}

bool VibrationPlayback::Start(std::span<const Atom> atoms) {
    if (!CanStart(atoms.size())) return false;
    equilibrium.assign(atoms.begin(), atoms.end());
    animatedAtoms = equilibrium;
    phase = 0.0f;
    return true;
}

bool VibrationPlayback::Stop() {
    if (!IsPlaying()) return false;
    equilibrium.clear();
    animatedAtoms.clear();
    return true;
}

bool VibrationPlayback::Advance(float seconds, float amplitude) {
    if (!IsPlaying() || !std::isfinite(seconds) || !std::isfinite(amplitude)) return false;
    // Use one cycle per second so the mode can be inspected visually.
    phase = std::fmod(phase + seconds, 1.0f);
    const float offset = amplitude * std::sin(2.0f * std::numbers::pi_v<float> * phase);
    for (std::size_t i = 0; i < animatedAtoms.size(); ++i) {
        animatedAtoms[i].x = equilibrium[i].x + offset * directions[i][0];
        animatedAtoms[i].y = equilibrium[i].y + offset * directions[i][1];
        animatedAtoms[i].z = equilibrium[i].z + offset * directions[i][2];
    }
    return true;
}
