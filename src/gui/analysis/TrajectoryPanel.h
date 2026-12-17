#pragma once

#include "core/MoleculeData.h"

#include <optional>
#include <span>

std::optional<int> DrawTrajectoryPanel(std::span<const MoleculeFrame> frames, int currentFrame);
