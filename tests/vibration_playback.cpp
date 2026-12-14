#include "core/VibrationPlayback.h"

#include <array>
#include <cmath>
#include <iostream>
#include <limits>

namespace {
bool CheckPlayback() {
    const std::array atoms{Atom{"H", 0.0f, 0.0f, 0.0f}, Atom{"O", 2.0f, -1.0f, 0.0f}};
    const std::array shifts{std::array{2.0f, 0.0f, 0.0f}, std::array{0.0f, -1.0f, 0.0f}};
    VibrationPlayback playback;
    playback.SetDisplacements(shifts);
    if (playback.Start(std::span(atoms).first(1)) || !playback.Start(atoms)) return false;
    if (!playback.Advance(0.25f, 0.4f)) return false;
    const auto& displayed = playback.AnimatedAtoms();
    if (std::abs(displayed[0].x - 0.4f) > 1e-6f ||
        std::abs(displayed[1].y + 1.2f) > 1e-6f || displayed[1].type != "O") return false;
    if (!playback.Advance(0.5f, 0.4f) || std::abs(displayed[0].x + 0.4f) > 1e-6f) return false;
    if (!playback.Stop() || playback.IsPlaying() || playback.Advance(0.25f, 0.4f)) return false;
    if (!playback.Start(atoms) || displayed[0].x != atoms[0].x || displayed[1].y != atoms[1].y) return false;

    const std::array<std::array<float, 3>, 2> zero{};
    playback.SetDisplacements(zero);
    if (playback.IsPlaying() || playback.CanStart(atoms.size())) return false;
    auto invalid = shifts;
    invalid[1][0] = std::numeric_limits<float>::quiet_NaN();
    playback.SetDisplacements(invalid);
    return !playback.CanStart(atoms.size());
}
}

int main() {
    if (!CheckPlayback()) {
        std::cerr << "Vibration playback produced an incorrect coordinate or state transition\n";
        return 1;
    }
}
