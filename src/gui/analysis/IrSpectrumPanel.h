#pragma once

#include "VibrationControls.h"

#include <string>

VibrationPanelAction DrawIrSpectrumPanel(std::span<const VibrationalMode> modes, const std::string& sourcePath,
                                         VibrationPanelState state, float& amplitude);
