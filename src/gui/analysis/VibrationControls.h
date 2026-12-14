#pragma once

#include "core/MoleculeData.h"

#include <cstddef>
#include <optional>
#include <span>

struct VibrationPanelState {
    std::optional<std::size_t> selectedMode;
    bool playing;
    bool canAnimate;
};

enum class VibrationCommand { None, Start, Stop };

struct VibrationPanelAction {
    std::optional<std::size_t> selectedMode;
    VibrationCommand playback = VibrationCommand::None;
};

float VibrationControlsHeight();
VibrationCommand DrawVibrationControls(std::span<const VibrationalMode> modes, VibrationPanelState state,
                                       float& amplitude, const char* selectionHint);
