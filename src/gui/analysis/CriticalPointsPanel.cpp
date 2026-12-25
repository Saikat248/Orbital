#include "CriticalPointsPanel.h"

#include "imgui.h"
#include "viewport/OrbViewWindow.h"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace {
void DrawBondPathControls(OrbViewWindow& view, std::size_t saddleCount) {
    if (const auto progress = view.BondPathSearchProgress()) {
        ImGui::ProgressBar(*progress, {-1.0f, 0.0f});
    } else if (const auto& paths = view.BondPaths()) {
        if (!paths->empty()) {
            ImGui::SameLine();
            const auto filter = view.CriticalPointFilter();
            const bool visible = view.BondPathsVisible() && (!filter || filter == CriticalPointType::Bond);
            if (ImGui::Button(visible ? "Hide bond paths" : "Show bond paths"))
                view.SetBondPathsVisible(!visible);
        }
        ImGui::Text("%zu of %zu bond paths traced", paths->size(), saddleCount);
    } else {
        ImGui::SameLine();
        if (ImGui::Button("Trace bond paths")) view.StartBondPathSearch();
    }
}

void DrawCriticalPointSection(OrbViewWindow& view, const std::vector<CriticalPoint>& points,
                              CriticalPointType type, const char* label) {
    std::vector<std::size_t> indices;
    for (std::size_t i = 0; i < points.size(); ++i)
        if (points[i].type == type) indices.push_back(i);

    char heading[96];
    std::snprintf(heading, sizeof(heading), "%s  ·  %zu###%s", label, indices.size(), label);
    if (!ImGui::CollapsingHeader(heading, ImGuiTreeNodeFlags_DefaultOpen)) return;
    ImGui::PushID(label);
    const bool isolated = view.CriticalPointFilter() == type;
    if (ImGui::Button(isolated ? "Show all###Visibility" : "Show###Visibility"))
        view.SetCriticalPointFilter(isolated ? std::nullopt : std::optional{type});
    if (indices.empty()) {
        ImGui::TextDisabled("No points found");
        ImGui::PopID();
        return;
    }
    if (type == CriticalPointType::Bond) DrawBondPathControls(view, indices.size());

    constexpr auto flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH;
    if (ImGui::BeginTable("Critical points", 3, flags)) {
        ImGui::TableSetupColumn("Point");
        ImGui::TableSetupColumn("Density");
        ImGui::TableSetupColumn("Position (Å)");
        ImGui::TableHeadersRow();
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(indices.size()));
        while (clipper.Step()) {
            for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
                const auto index = indices[row];
                const auto& point = points[index];
                char name[32];
                std::snprintf(name, sizeof(name), "CP %zu", index + 1);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                if (ImGui::Selectable(name, view.SelectedCriticalPoint() == index,
                                      ImGuiSelectableFlags_SpanAllColumns))
                    view.SelectCriticalPoint(index);
                if (type == CriticalPointType::Bond && view.BondPaths() && ImGui::IsItemHovered()) {
                    const auto& paths = *view.BondPaths();
                    const auto path = std::ranges::find(paths, index, &BondPath::saddle);
                    if (path != paths.end())
                        ImGui::SetTooltip("Connects CP %zu and CP %zu", path->attractors[0] + 1, path->attractors[1] + 1);
                    else
                        ImGui::SetTooltip("A path to a density maximum was not found on both sides.");
                }
                ImGui::TableNextColumn();
                ImGui::Text("%.6g", point.density);
                ImGui::TableNextColumn();
                ImGui::Text("%.3f, %.3f, %.3f", point.position.x, point.position.y, point.position.z);
            }
        }
        ImGui::EndTable();
    }
    ImGui::PopID();
}
}

void DrawCriticalPointsPanel(OrbViewWindow& view) {
    ImGui::SeparatorText("QTAIM Critical Points");
    const bool wavefunction = view.HasWavefunctionDensity();
    const auto field = view.CubeField();
    if (!wavefunction && !field) {
        ImGui::TextWrapped("Open a Gaussian WFN or total electron-density cube to run this analysis.");
        return;
    }
    if (!wavefunction && field == CubeFieldType::MolecularOrbital) {
        ImGui::TextWrapped("This cube contains a molecular orbital. Open a total electron-density cube or a Gaussian WFN for QTAIM.");
        return;
    }
    if (!wavefunction && field == CubeFieldType::Other) {
        ImGui::TextWrapped("This cube contains a different scalar field. QTAIM requires total electron density.");
        return;
    }

    view.AdvanceCriticalPointSearch();
    if (const auto progress = view.CriticalPointSearchProgress()) {
        ImGui::ProgressBar(*progress, {-1.0f, 0.0f});
        return;
    }
    const auto& results = view.DensityCriticalPoints();
    bool invalidGrid = false;
    if (!results && ImGui::Button("Find Critical Points")) {
        if (!wavefunction && field == CubeFieldType::Unknown) ImGui::OpenPopup("Confirm density cube");
        else invalidGrid = !view.AnalyzeCriticalPoints();
    }
    if (ImGui::BeginPopupModal("Confirm density cube", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 26 * ImGui::GetFontSize());
        ImGui::TextWrapped("The cube header does not identify its field. Continue only if the values are total electron density.");
        ImGui::PopTextWrapPos();
        if (ImGui::Button("Analyze as total electron density")) {
            ImGui::CloseCurrentPopup();
            invalidGrid = !view.AnalyzeCriticalPoints(true);
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (invalidGrid) ImGui::OpenPopup("Unsupported density grid");
    if (ImGui::BeginPopup("Unsupported density grid")) {
        ImGui::TextUnformatted("The grid needs at least four samples per axis and three independent axis vectors.");
        ImGui::EndPopup();
    }
    if (!results) return;

    if (wavefunction) {
        ImGui::TextWrapped("Density is in e/bohr³. The search starts at nuclei and between nearby nuclei.");
    } else {
        ImGui::TextWrapped("This search uses the grid interior and a density floor of one millionth of the peak.");
    }
    DrawCriticalPointSection(view, *results, CriticalPointType::Maximum, "Maxima (3,-3)");
    DrawCriticalPointSection(view, *results, CriticalPointType::Ring, "Ring critical points (3,+1)");
    DrawCriticalPointSection(view, *results, CriticalPointType::Bond, "Bond critical points (3,-1)");
}
