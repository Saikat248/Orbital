#include "TrajectoryPanel.h"

#include "imgui.h"
#include "implot.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace {
std::optional<int> DrawConvergencePlot(const char* id, const char* axisLabel, const char* tickFormat,
                                       std::span<const double> values, int currentFrame, ImVec2 size,
                                       double minimumPadding) {
    double minimum = std::numeric_limits<double>::infinity();
    double maximum = -minimum;
    for (const double value : values) {
        if (std::isfinite(value)) {
            minimum = std::min(minimum, value);
            maximum = std::max(maximum, value);
        }
    }
    if (!std::isfinite(minimum)) return std::nullopt;

    constexpr ImPlotFlags flags = ImPlotFlags_NoLegend | ImPlotFlags_NoMouseText | ImPlotFlags_NoBoxSelect;
    if (!ImPlot::BeginPlot(id, size, flags)) return std::nullopt;

    const int count = static_cast<int>(values.size());
    const double range = tickFormat && minimum == maximum ? std::abs(maximum) : maximum - minimum;
    const double padding = std::max(0.1 * range, minimumPadding);
    ImPlot::SetupAxes("Frame", axisLabel);
    ImPlot::SetupAxisLimits(ImAxis_X1, 0.5, count + 0.5, ImPlotCond_Always);
    ImPlot::SetupAxisLimits(ImAxis_Y1, minimum - padding, maximum + padding, ImPlotCond_Always);
    if (tickFormat) ImPlot::SetupAxisFormat(ImAxis_Y1, tickFormat);
    if (count <= 8) {
        constexpr double frameTicks[] = {1, 2, 3, 4, 5, 6, 7, 8};
        ImPlot::SetupAxisTicks(ImAxis_X1, frameTicks, count);
    }

    std::optional<int> selectedFrame;
    if (ImPlot::IsPlotHovered()) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            const double frame = std::clamp(ImPlot::GetPlotMousePos().x, 1.0, static_cast<double>(count));
            selectedFrame = static_cast<int>(std::lround(frame)) - 1;
            currentFrame = *selectedFrame;
        }
    }

    ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 2.0f);
    ImPlot::PlotLine("Values", values.data(), count, 1.0, 1.0);
    if (currentFrame >= 0) {
        const double frame = currentFrame + 1;
        ImPlot::SetNextLineStyle({1.0f, 0.25f, 0.25f, 0.55f});
        ImPlot::PlotInfLines("Current frame", &frame, 1);
        if (std::isfinite(values[currentFrame])) {
            ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 5.0f, {1.0f, 0.25f, 0.25f, 1.0f}, 1.5f,
                                       {1.0f, 1.0f, 1.0f, 1.0f});
            ImPlot::PlotScatter("Current value", &frame, &values[currentFrame], 1);
        }
    }
    ImPlot::EndPlot();
    return selectedFrame;
}
}

std::optional<int> DrawTrajectoryPanel(std::span<const MoleculeFrame> frames, int currentFrame) {
    if (!ImPlot::GetCurrentContext()) ImPlot::CreateContext();
    if (currentFrame < 0 || static_cast<std::size_t>(currentFrame) >= frames.size()) currentFrame = -1;

    const bool hasEnergy = std::ranges::any_of(frames, [](const MoleculeFrame& frame) {
        return frame.energyHartree.has_value();
    });
    const bool hasGradient = std::ranges::any_of(frames, [](const MoleculeFrame& frame) {
        return frame.rmsGradientHartreePerBohr.has_value();
    });

    if (!hasEnergy) ImGui::TextWrapped("No energies in this trajectory.");
    const int plotCount = static_cast<int>(hasEnergy) + static_cast<int>(hasGradient);
    std::optional<int> selectedFrame;
    if (plotCount > 0) {
        const float lineHeight = ImGui::GetTextLineHeightWithSpacing();
        const float readoutHeight = (hasGradient ? 3.0f : 2.0f) * lineHeight + ImGui::GetStyle().ItemSpacing.y;
        const ImVec2 available = ImGui::GetContentRegionAvail();
        const float fontSize = ImGui::GetFontSize();
        const float plotSpacing = (plotCount - 1) * ImGui::GetStyle().ItemSpacing.y;
        const float plotHeight = (available.y - readoutHeight - plotSpacing) / plotCount;
        const ImVec2 size{std::max(1.0f, available.x), std::clamp(plotHeight, 10.0f * fontSize, 22.0f * fontSize)};
        std::vector<double> values;
        values.reserve(frames.size());
        constexpr double missing = std::numeric_limits<double>::quiet_NaN();

        if (hasEnergy) {
            for (const auto& frame : frames) values.push_back(frame.energyHartree.value_or(missing));
            selectedFrame = DrawConvergencePlot("##Energy", "Energy (Ha)", nullptr, values, currentFrame, size, 1e-6);
        }
        if (hasGradient) {
            values.clear();
            for (const auto& frame : frames) values.push_back(frame.rmsGradientHartreePerBohr.value_or(missing));
            if (const auto gradientSelection = DrawConvergencePlot("RMS gradient##Gradient", "Ha/bohr", "%.1e",
                    values, selectedFrame.value_or(currentFrame), size, 1e-12)) {
                selectedFrame = gradientSelection;
            }
        }
    }

    currentFrame = selectedFrame.value_or(currentFrame);
    if (currentFrame >= 0) {
        ImGui::Separator();
        ImGui::Text("Frame %d / %zu", currentFrame + 1, frames.size());
        const auto& frame = frames[currentFrame];
        if (frame.energyHartree) ImGui::Text("Energy %.6f Ha", *frame.energyHartree);
        else ImGui::TextUnformatted("Energy unavailable");
        if (hasGradient) {
            if (frame.rmsGradientHartreePerBohr)
                ImGui::Text("RMS gradient %.3e Ha/bohr", *frame.rmsGradientHartreePerBohr);
            else ImGui::TextUnformatted("RMS gradient unavailable");
        }
    }
    return selectedFrame;
}
