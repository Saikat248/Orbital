#pragma once

#include "VibrationControls.h"

VibrationPanelAction DrawFrequencyPanel(std::span<const VibrationalMode> modes,
                                        VibrationPanelState state, float& amplitude);
