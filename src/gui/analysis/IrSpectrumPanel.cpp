#include "IrSpectrumPanel.h"

#include "imgui.h"
#include "implot.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {
constexpr ImVec4 peakColor{0.44f, 0.67f, 0.92f, 1.0f};
constexpr ImVec4 selectedPeakColor{0.64f, 0.96f, 0.88f, 1.0f};

bool HasIrPeak(const VibrationalMode& mode) {
    return std::isfinite(mode.frequency) && mode.frequency > 0.0 && mode.irIntensity &&
           std::isfinite(*mode.irIntensity) && *mode.irIntensity > 0.0;
}

void HighlightPeak(const VibrationalMode& mode, ImU32 color) {
    const auto base = ImPlot::PlotToPixels(mode.frequency, 0.0);
    const auto tip = ImPlot::PlotToPixels(mode.frequency, *mode.irIntensity);
    ImDrawList* drawList = ImPlot::GetPlotDrawList();
    ImPlot::PushPlotClipRect();
    drawList->AddLine(base, tip, color, 2.5f);
    drawList->AddCircleFilled(tip, 3.0f, color);
    ImPlot::PopPlotClipRect();
}
}

VibrationPanelAction DrawIrSpectrumPanel(std::span<const VibrationalMode> modes, const std::string& sourcePath,
                                         VibrationPanelState state, float& amplitude) {
    VibrationPanelAction action;
    std::vector<double> wavenumbers;
    std::vector<double> intensities;
    std::vector<std::size_t> modeIndices;
    wavenumbers.reserve(modes.size());
    intensities.reserve(modes.size());
    modeIndices.reserve(modes.size());
    for (std::size_t index = 0; index < modes.size(); ++index) {
        const auto& mode = modes[index];
        if (!HasIrPeak(mode)) continue;
        wavenumbers.push_back(mode.frequency);
        intensities.push_back(*mode.irIntensity);
        modeIndices.push_back(index);
    }
    if (modeIndices.empty()) {
        ImGui::TextWrapped("No positive IR intensities in the current file.");
        return action;
    }

    const auto selectedMode = state.selectedMode.value_or(modes.size());
    if (selectedMode >= modes.size() || !HasIrPeak(modes[selectedMode])) state.selectedMode.reset();
    if (!ImPlot::GetCurrentContext()) ImPlot::CreateContext();
    const ImVec2 available = ImGui::GetContentRegionAvail();
    const ImVec2 plotSize{std::max(1.0f, available.x),
                          std::max(4.0f * ImGui::GetTextLineHeight(), available.y - VibrationControlsHeight())};
    constexpr auto flags = ImPlotFlags_NoLegend | ImPlotFlags_NoMouseText | ImPlotFlags_NoBoxSelect;
    ImGui::PushID(sourcePath.c_str());
    if (ImPlot::BeginPlot("##IR peaks", plotSize, flags)) {
        const auto [minWavenumber, maxWavenumber] = std::ranges::minmax(wavenumbers);
        const double padding = std::max(5.0, (maxWavenumber - minWavenumber) * 0.04);
        ImPlot::SetupAxes("Wavenumber (cm^-1)", "IR intensity (km/mol)", ImPlotAxisFlags_Invert);
        ImPlot::SetupAxesLimits(std::max(0.0, minWavenumber - padding), maxWavenumber + padding, 0.0,
                                std::ranges::max(intensities) * 1.12, ImPlotCond_Once);
        ImPlot::SetNextLineStyle(peakColor, 1.3f);
        ImPlot::PlotStems("IR intensity", wavenumbers.data(), intensities.data(), static_cast<int>(modeIndices.size()));

        if (ImPlot::IsPlotHovered()) {
            const auto limits = ImPlot::GetPlotLimits();
            const auto mouse = ImGui::GetMousePos();
            std::optional<std::size_t> hovered;
            float nearestSquared = 64.0f;
            for (const auto index : modeIndices) {
                const auto& mode = modes[index];
                if (mode.frequency < limits.X.Min || mode.frequency > limits.X.Max) continue;
                const auto tip = ImPlot::PlotToPixels(mode.frequency, *mode.irIntensity);
                const auto base = ImPlot::PlotToPixels(mode.frequency, 0.0);
                const float dx = mouse.x - tip.x;
                const auto [top, bottom] = std::minmax(tip.y, base.y);
                const float dy = mouse.y - std::clamp(mouse.y, top, bottom);
                const float squared = dx * dx + dy * dy;
                if (squared < nearestSquared) {
                    hovered = index;
                    nearestSquared = squared;
                }
            }
            if (hovered) {
                const auto& mode = modes[*hovered];
                HighlightPeak(mode, ImGui::GetColorU32(ImGuiCol_Text));
                if (ImGui::BeginTooltip()) {
                    ImGui::Text("Mode %d", mode.number);
                    ImGui::Text("%.2f cm^-1", mode.frequency);
                    ImGui::Text("%.2f km/mol", *mode.irIntensity);
                    if (mode.displacements.empty()) ImGui::TextDisabled("Displacements unavailable");
                    ImGui::EndTooltip();
                }
                if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
                    const auto drag = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left);
                    if (drag.x == 0.0f && drag.y == 0.0f) {
                        action.selectedMode = hovered;
                        action.playback = VibrationCommand::Start;
                    }
                }
            }
        }
        if (state.selectedMode) {
            HighlightPeak(modes[*state.selectedMode], ImGui::GetColorU32(selectedPeakColor));
        }
        ImPlot::EndPlot();
    }
    ImGui::PopID();

    const auto controls = DrawVibrationControls(modes, state, amplitude, "Click a peak to animate");
    if (controls != VibrationCommand::None) action.playback = controls;
    return action;
}
