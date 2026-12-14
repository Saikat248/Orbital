#include "OccupationPanel.h"

#include "imgui.h"
#include "implot.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace {
constexpr ImVec4 occupiedMarkerColor{0.64f, 0.96f, 0.88f, 1.0f};

void DrawSpinOrbital(const std::optional<SpinOrbital>& spin) {
    const float textHeight = ImGui::GetTextLineHeight();
    const float radius = textHeight * 0.2f;
    ImGui::BeginGroup();
    const ImVec2 marker = ImGui::GetCursorScreenPos();
    ImGui::Dummy({radius * 2.0f, textHeight});
    if (ImGui::IsItemVisible() && spin && spin->occupation.value_or(0.0) > 0.0) {
        ImGui::GetWindowDrawList()->AddCircleFilled({marker.x + radius, marker.y + textHeight * 0.5f},
                                                   radius, ImGui::GetColorU32(occupiedMarkerColor));
    }
    ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
    if (spin) ImGui::Text("%.4f", spin->energyEv);
    else ImGui::TextDisabled("—");
    ImGui::EndGroup();
    if (spin && spin->occupation) ImGui::SetItemTooltip("Occupation %.4f", *spin->occupation);
    else if (spin) ImGui::SetItemTooltip("Spin occupation unavailable");
}

void DrawOccupationDiagram(std::span<const MolecularOrbital> orbitals, bool allLevels) {
    constexpr double infinity = std::numeric_limits<double>::infinity();
    double minimum = infinity;
    double maximum = -infinity;
    double highestOccupied = -infinity;
    double lowestVirtual = infinity;
    for (const auto& orbital : orbitals) {
        for (const auto* spin : {&orbital.alpha, &orbital.beta}) {
            if (!*spin) continue;
            const double energy = (*spin)->energyHartree;
            minimum = std::min(minimum, energy);
            maximum = std::max(maximum, energy);
            const auto occupation = (*spin)->occupation;
            if (occupation && *occupation > 0.0) highestOccupied = std::max(highestOccupied, energy);
            if (occupation && *occupation == 0.0) lowestVirtual = std::min(lowestVirtual, energy);
        }
    }
    if (!allLevels && std::isfinite(highestOccupied) && std::isfinite(lowestVirtual)) {
        minimum = std::min(highestOccupied, lowestVirtual);
        maximum = std::max(highestOccupied, lowestVirtual);
    }
    const double padding = std::max(0.08, (maximum - minimum) * 0.08);
    const ImVec2 available = ImGui::GetContentRegionAvail();
    const ImVec2 size{std::max(1.0f, available.x), std::max(1.0f, available.y)};
    constexpr auto flags = ImPlotFlags_NoLegend | ImPlotFlags_NoMouseText | ImPlotFlags_NoBoxSelect;
    if (!ImPlot::BeginPlot(allLevels ? "##All orbital levels" : "##Frontier orbital levels", size, flags)) return;

    constexpr double spinPositions[]{0.0, 1.0};
    constexpr const char* spinLabels[]{"Alpha", "Beta"};
    ImPlot::SetupAxes(nullptr, "Energy (Ha)", ImPlotAxisFlags_NoGridLines, ImPlotAxisFlags_NoInitialFit);
    ImPlot::SetupAxisTicks(ImAxis_X1, spinPositions, 2, spinLabels);
    ImPlot::SetupAxisLimits(ImAxis_X1, -0.5, 1.5, ImPlotCond_Always);
    ImPlot::SetupAxisLimits(ImAxis_Y1, minimum - padding, maximum + padding, ImPlotCond_Once);

    const auto limits = ImPlot::GetPlotLimits();
    const bool plotHovered = ImPlot::IsPlotHovered();
    const ImVec2 mouse = ImGui::GetMousePos();
    const SpinOrbital* hoveredOrbital = nullptr;
    const char* hoveredSpin = nullptr;
    int hoveredNumber = 0;
    float hoverDistance = 6.0f;
    ImDrawList* drawList = ImPlot::GetPlotDrawList();
    ImPlot::PushPlotClipRect();
    for (const auto& orbital : orbitals) {
        const std::array spins{&orbital.alpha, &orbital.beta};
        for (std::size_t column = 0; column < spins.size(); ++column) {
            if (!*spins[column]) continue;
            const auto& spin = **spins[column];
            const double energy = spin.energyHartree;
            if (energy < limits.Y.Min || energy > limits.Y.Max) continue;
            const auto center = ImPlot::PlotToPixels(spinPositions[column], energy);
            const auto edge = ImPlot::PlotToPixels(spinPositions[column] + 0.24, energy);
            const float halfWidth = edge.x - center.x;
            const bool occupied = spin.occupation.value_or(0.0) > 0.0;
            const ImU32 line = occupied ? IM_COL32(132, 198, 227, 255) : IM_COL32(106, 132, 198, 255);
            drawList->AddLine({center.x - halfWidth, center.y}, edge, line, 1.5f);
            if (occupied) drawList->AddCircleFilled(center, 3.5f, ImGui::GetColorU32(occupiedMarkerColor));

            const float distance = std::abs(mouse.y - center.y);
            if (plotHovered && std::abs(mouse.x - center.x) <= halfWidth && distance < hoverDistance) {
                hoverDistance = distance;
                hoveredOrbital = &spin;
                hoveredSpin = spinLabels[column];
                hoveredNumber = orbital.number;
            }
        }
    }
    ImPlot::PopPlotClipRect();
    if (hoveredOrbital && ImGui::BeginTooltip()) {
        ImGui::Text("%s orbital %d", hoveredSpin, hoveredNumber);
        ImGui::Text("%.6f Ha  /  %.4f eV", hoveredOrbital->energyHartree, hoveredOrbital->energyEv);
        if (hoveredOrbital->occupation) ImGui::Text("Occupation %.4f", *hoveredOrbital->occupation);
        else ImGui::TextUnformatted("Spin occupation unavailable");
        ImGui::EndTooltip();
    }
    ImPlot::EndPlot();
}

void DrawOccupationTable(std::span<const MolecularOrbital> orbitals) {
    constexpr auto flags = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
                           ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchSame;
    if (ImGui::BeginTable("Orbital occupations", 3, flags)) {
        ImGui::TableSetupColumn("Orbital", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Alpha (eV)");
        ImGui::TableSetupColumn("Beta (eV)");
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableHeadersRow();
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(orbitals.size()));
        while (clipper.Step()) {
            for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
                const auto& orbital = orbitals[row];
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::Text("%d", orbital.number);
                ImGui::TableSetColumnIndex(1);
                DrawSpinOrbital(orbital.alpha);
                ImGui::TableSetColumnIndex(2);
                DrawSpinOrbital(orbital.beta);
            }
        }
        ImGui::EndTable();
    }
}

}

void DrawOccupationPanel(std::span<const MolecularOrbital> orbitals, const std::string& sourcePath) {
    if (orbitals.empty()) {
        ImGui::TextWrapped("No orbital energies for the final geometry in this file.");
        return;
    }
    if (!ImPlot::GetCurrentContext()) ImPlot::CreateContext();
    if (ImGui::BeginTabBar("Occupation views")) {
        ImGui::PushID(sourcePath.c_str());
        if (ImGui::BeginTabItem("Frontier")) {
            DrawOccupationDiagram(orbitals, false);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("All levels")) {
            DrawOccupationDiagram(orbitals, true);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Table")) {
            DrawOccupationTable(orbitals);
            ImGui::EndTabItem();
        }
        ImGui::PopID();
        ImGui::EndTabBar();
    }
}
