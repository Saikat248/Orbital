#include "FrequencyPanel.h"

#include "imgui.h"

#include <algorithm>
#include <cstdio>

namespace {
constexpr ImVec4 selectedFrequency{0.08f, 0.42f, 0.39f, 1.0f};
constexpr ImVec4 selectedFrequencyHover{0.10f, 0.48f, 0.44f, 1.0f};
}

VibrationPanelAction DrawFrequencyPanel(std::span<const VibrationalMode> modes,
                                        VibrationPanelState state, float& amplitude) {
    VibrationPanelAction action;
    const auto selectedMode = state.selectedMode.value_or(modes.size());
    if (modes.empty()) {
        ImGui::TextUnformatted("No vibrational frequencies in the current file.");
    } else {
        constexpr auto flags = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
                               ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp;
        const float tableHeight = std::max(ImGui::GetTextLineHeight(),
                                           ImGui::GetContentRegionAvail().y - VibrationControlsHeight());
        if (ImGui::BeginTable("Frequency results", 3, flags, {0.0f, tableHeight})) {
            ImGui::TableSetupColumn("Mode");
            ImGui::TableSetupColumn("Frequency\n(cm^-1)");
            ImGui::TableSetupColumn("IR intensity\n(km/mol)");
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableHeadersRow();
            ImGuiListClipper clipper;
            clipper.Begin(static_cast<int>(modes.size()));
            while (clipper.Step()) {
                for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
                    const auto& mode = modes[row];
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    char label[32];
                    std::snprintf(label, sizeof(label), "%d##mode", mode.number);
                    const bool selected = selectedMode == static_cast<std::size_t>(row);
                    if (selected) {
                        ImGui::PushStyleColor(ImGuiCol_Header, selectedFrequency);
                        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, selectedFrequencyHover);
                        ImGui::PushStyleColor(ImGuiCol_HeaderActive, selectedFrequencyHover);
                    }
                    if (ImGui::Selectable(label, selected, ImGuiSelectableFlags_SpanAllColumns)) {
                        action.selectedMode = static_cast<std::size_t>(row);
                    }
                    if (selected) ImGui::PopStyleColor(3);
                    ImGui::TableSetColumnIndex(1);
                    ImGui::Text("%.2f", mode.frequency);
                    ImGui::TableSetColumnIndex(2);
                    if (mode.irIntensity) ImGui::Text("%.2f", *mode.irIntensity);
                    else ImGui::TextDisabled("Not reported");
                }
            }
            ImGui::EndTable();
        }
    }

    action.playback = DrawVibrationControls(modes, state, amplitude, "Select a mode to animate");
    return action;
}
