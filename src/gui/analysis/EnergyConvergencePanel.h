#pragma once

#include "core/MoleculeData.h"

#include <optional>
#include <span>

std::optional<int> DrawEnergyConvergencePanel(std::span<const MoleculeFrame> frames, int currentFrame);
