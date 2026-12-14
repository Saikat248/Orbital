#include "VibrationControls.h"

#include "imgui.h"

#include <algorithm>

float VibrationControlsHeight() {
    return 2.0f * ImGui::GetTextLineHeightWithSpacing() +
           2.0f * ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;
}

VibrationCommand DrawVibrationControls(std::span<const VibrationalMode> modes, VibrationPanelState state,
                                       float& amplitude, const char* selectionHint) {
    const auto selectedMode = state.selectedMode.value_or(modes.size());
    ImGui::Separator();
    if (selectedMode < modes.size()) {
        const auto& mode = modes[selectedMode];
        constexpr ImVec4 selectedModeText{0.64f, 0.96f, 0.88f, 1.0f};
        ImGui::TextColored(selectedModeText, "Mode %d (%.2f cm^-1)", mode.number, mode.frequency);
    } else if (!modes.empty()) {
        ImGui::TextDisabled("%s", selectionHint);
    }
    ImGui::TextUnformatted("Amplitude:");
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::SliderFloat("##VibrationAmplitude", &amplitude, 0.0f, 1.0f, "%.2f Å",
                       ImGuiSliderFlags_AlwaysClamp);

    const float buttonWidth = ImGui::CalcTextSize("Start Animation").x + 2.0f * ImGui::GetStyle().FramePadding.x;
    const float offset = (ImGui::GetContentRegionAvail().x - buttonWidth) * 0.5f;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, offset));
    ImGui::BeginDisabled(!state.canAnimate || selectedMode >= modes.size());
    const bool clicked = ImGui::Button(
        state.playing ? "Stop Animation###VibrationAnimation" : "Start Animation###VibrationAnimation",
        {buttonWidth, 0.0f});
    ImGui::EndDisabled();
    if (!clicked) return VibrationCommand::None;
    return state.playing ? VibrationCommand::Stop : VibrationCommand::Start;
}
