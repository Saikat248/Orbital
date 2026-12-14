#pragma once

#include "MoleculeData.h"

#include <array>
#include <cstddef>
#include <span>
#include <vector>

class VibrationPlayback {
public:
    void SetDisplacements(std::span<const std::array<float, 3>> displacements);
    bool CanStart(std::size_t atomCount) const;
    bool Start(std::span<const Atom> atoms);
    bool Stop();
    bool Advance(float seconds, float amplitude);
    bool IsPlaying() const { return !animatedAtoms.empty(); }
    const std::vector<Atom>& AnimatedAtoms() const { return animatedAtoms; }

private:
    std::vector<std::array<float, 3>> directions;
    std::vector<Atom> equilibrium;
    std::vector<Atom> animatedAtoms;
    float phase = 0.0f;
};
