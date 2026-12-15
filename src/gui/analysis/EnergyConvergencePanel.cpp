#include "EnergyConvergencePanel.h"

#include "imgui.h"
#include "implot.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

std::optional<int> DrawEnergyConvergencePanel(std::span<const MoleculeFrame> frames, int currentFrame) {
    std::optional<int> frameSelection;
    if (!ImPlot::GetCurrentContext()) ImPlot::CreateContext();
    if (currentFrame < 0 || static_cast<std::size_t>(currentFrame) >= frames.size()) currentFrame = -1;
    double minimum = std::numeric_limits<double>::infinity();
    double maximum = -minimum;
    for (const auto& frame : frames) {
        if (frame.energyHartree) {
            minimum = std::min(minimum, *frame.energyHartree);
            maximum = std::max(maximum, *frame.energyHartree);
        }
    }
    if (!std::isfinite(minimum)) {
        ImGui::TextWrapped("No energies in this trajectory.");
    } else {
        const double padding = std::max(0.1 * (maximum - minimum), 1e-6);
        const int count = static_cast<int>(frames.size());
        std::vector<double> plotted;
        plotted.reserve(frames.size());
        for (const auto& frame : frames) {
            plotted.push_back(frame.energyHartree.value_or(std::numeric_limits<double>::quiet_NaN()));
        }
        constexpr ImPlotFlags flags = ImPlotFlags_NoLegend | ImPlotFlags_NoMouseText | ImPlotFlags_NoBoxSelect;
        const ImVec2 available = ImGui::GetContentRegionAvail();
        const float lineHeight = ImGui::GetTextLineHeightWithSpacing();
        const float readoutHeight = 2.0f * lineHeight + ImGui::GetStyle().ItemSpacing.y;
        const float plotHeight = std::clamp(available.y - readoutHeight, 3.0f * lineHeight,
                                            22.0f * ImGui::GetFontSize());
        const ImVec2 plotSize{std::max(1.0f, available.x),
                              plotHeight};
        if (ImPlot::BeginPlot("##Energy vs Frame", plotSize, flags)) {
            ImPlot::SetupAxes("Frame", "Energy (Ha)");
            ImPlot::SetupAxisLimits(ImAxis_X1, 0.5, count + 0.5, ImPlotCond_Always);
            ImPlot::SetupAxisLimits(ImAxis_Y1, minimum - padding, maximum + padding,
                                    ImPlotCond_Always);
            if (count == 1) {
                const double onlyFrame = 1.0;
                ImPlot::SetupAxisTicks(ImAxis_X1, &onlyFrame, 1);
            } else if (count <= 8) {
                ImPlot::SetupAxisTicks(ImAxis_X1, 1.0, count, count);
            }

            if (ImPlot::IsPlotHovered()) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                    const double frame = std::clamp(ImPlot::GetPlotMousePos().x, 1.0, static_cast<double>(count));
                    currentFrame = static_cast<int>(std::lround(frame)) - 1;
                    frameSelection = currentFrame;
                }
            }
            ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 2.0f);
            ImPlot::PlotLine("Energy", plotted.data(), count, 1.0, 1.0);
            if (currentFrame >= 0 && frames[currentFrame].energyHartree) {
                const double frame = currentFrame + 1;
                ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 5.0f, {1.0f, 0.25f, 0.25f, 1.0f}, 1.5f,
                                           {1.0f, 1.0f, 1.0f, 1.0f});
                ImPlot::PlotScatter("Current frame", &frame, &plotted[currentFrame], 1);
            }
            ImPlot::EndPlot();
        }
    }
    if (currentFrame >= 0) {
        ImGui::Separator();
        ImGui::Text("Frame %d / %zu", currentFrame + 1, frames.size());
        const auto energy = frames[currentFrame].energyHartree;
        if (energy) {
            ImGui::Text("Energy %.6f Ha", *energy);
        } else {
            ImGui::TextUnformatted("Energy unavailable");
        }
    }
    return frameSelection;
}
