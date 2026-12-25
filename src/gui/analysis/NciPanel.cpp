#include "NciPanel.h"

#include "imgui.h"
#include "implot.h"
#include "viewport/OrbViewWindow.h"

#include <algorithm>
#include <limits>
#include <vector>

namespace {
void DrawSurfaceControls(OrbViewWindow& view) {
    bool enabled = view.NciSurfaceEnabled();
    if (ImGui::Checkbox("Show NCI surface", &enabled)) view.SetNciSurfaceEnabled(enabled);
    if (!enabled) return;

    auto settings = view.GetNciSurfaceSettings();
    bool changed = ImGui::InputFloat("RDG isovalue", &settings.isovalue, 0, 0, "%.3f", ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SetItemTooltip("Press Enter to rebuild the surface");
    changed |= ImGui::SliderFloat("Surface opacity", &settings.opacity, 0, 1);
    changed |= ImGui::DragFloatRange2("Signed density", &settings.colorMin, &settings.colorMax,
                                     0.001f, -0.5f, 0.5f, "%.3f", "%.3f");
    if (changed) view.SetNciSurfaceSettings(settings);
    settings = view.GetNciSurfaceSettings();
    if (!view.HasNciSurfaceMesh()) ImGui::TextWrapped("No surface at this isovalue. Try a different value or a finer grid.");

    const float width = ImGui::GetContentRegionAvail().x;
    const auto start = ImGui::GetCursorScreenPos();
    constexpr float height = 8.0f;
    const auto blue = IM_COL32(0, 0, 255, 255);
    const auto green = IM_COL32(0, 255, 0, 255);
    const auto red = IM_COL32(255, 0, 0, 255);
    auto* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilledMultiColor(start, {start.x + width / 2, start.y + height}, blue, green, green, blue);
    draw->AddRectFilledMultiColor({start.x + width / 2, start.y}, {start.x + width, start.y + height},
                                  green, red, red, green);
    ImGui::Dummy({width, height});
    ImGui::Text("sign(lambda2) rho  %.3f to %.3f a.u.", settings.colorMin, settings.colorMax);
}

void DrawScatter(const NciPlot& data) {
    if (!ImPlot::GetCurrentContext()) ImPlot::CreateContext();
    const auto available = ImGui::GetContentRegionAvail();
    if (!ImPlot::BeginPlot("##NCI plot", {-1.0f, std::max(160.0f, available.y)}, ImPlotFlags_NoLegend)) return;
    ImPlot::SetupAxes("sign(lambda2) rho (a.u.)", "Reduced density gradient");
    ImPlot::SetupAxesLimits(-NciDensityLimit, NciDensityLimit, 0, NciDefaultRdgLimit, ImPlotCond_Once);
    ImPlot::SetupAxisLimitsConstraints(ImAxis_Y1, 0, std::numeric_limits<double>::max());

    const auto limits = ImPlot::GetPlotLimits();
    const auto size = ImPlot::GetPlotSize();
    const int columns = std::clamp(static_cast<int>(size.x / 2), 1, 110);
    const int rows = std::clamp(static_cast<int>(size.y / 2), 1, 110);
    std::vector<bool> covered(static_cast<std::size_t>(columns * rows));
    const double xScale = columns / limits.X.Size();
    const double yScale = rows / limits.Y.Size();
    constexpr auto color = IM_COL32(76, 177, 212, 255);
    auto* draw = ImPlot::GetPlotDrawList();
    ImPlot::PushPlotClipRect();
    // Draw one actual sample per small screen cell to stay within the draw-list index budget.
    for (const auto& point : data.points) {
        if (!limits.Contains(point.signedDensity, point.reducedGradient)) continue;
        const auto x = std::min(columns - 1, static_cast<int>((point.signedDensity - limits.X.Min) * xScale));
        const auto y = std::min(rows - 1, static_cast<int>((point.reducedGradient - limits.Y.Min) * yScale));
        const auto cell = static_cast<std::size_t>(y * columns + x);
        if (covered[cell]) continue;
        covered[cell] = true;
        const auto pos = ImPlot::PlotToPixels(point.signedDensity, point.reducedGradient);
        draw->AddRectFilled({pos.x - 0.75f, pos.y - 0.75f}, {pos.x + 0.75f, pos.y + 0.75f}, color);
    }
    ImPlot::PopPlotClipRect();
    ImPlot::EndPlot();
}
}

void DrawNciPanel(OrbViewWindow& view) {
    ImGui::SeparatorText("NCI");
    const bool wavefunction = view.HasWavefunctionDensity();
    const auto field = view.CubeField();
    if ((!wavefunction && !field) || (!wavefunction && field != CubeFieldType::Unknown &&
                                       field != CubeFieldType::ElectronDensity)) {
        ImGui::TextWrapped("Open a Gaussian WFN or a total electron-density cube to make an NCI plot.");
        return;
    }

    ImGui::PushID(&view);
    view.AdvanceNciSearch();
    const auto progress = view.NciSearchProgress();
    const auto& result = view.NciResult();
    ImGui::BeginDisabled(progress.has_value());
    if (wavefunction) {
        int quality = static_cast<int>(view.NciQuality());
        constexpr const char* options[]{"Low (~125,000 nodes)", "Medium (~512,000 nodes)", "High (~1,728,000 nodes)"};
        ImGui::TextUnformatted("Grid resolution");
        ImGui::SetNextItemWidth(-1);
        if (ImGui::Combo("##NCI grid quality", &quality, options, IM_ARRAYSIZE(options)))
            view.SetNciQuality(static_cast<NciGridQuality>(quality));
    }
    bool invalidGrid = false;
    if (ImGui::Button(result ? "Recalculate NCI" : "Calculate NCI")) {
        if (!wavefunction && field == CubeFieldType::Unknown) ImGui::OpenPopup("Confirm NCI density cube");
        else invalidGrid = !view.StartNciSearch();
    }
    ImGui::EndDisabled();

    if (ImGui::BeginPopupModal("Confirm NCI density cube", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 26 * ImGui::GetFontSize());
        ImGui::TextWrapped("Continue only if this cube contains total electron density in e/bohr³.");
        ImGui::PopTextWrapPos();
        if (ImGui::Button("Calculate NCI")) {
            ImGui::CloseCurrentPopup();
            invalidGrid = !view.StartNciSearch(true);
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (invalidGrid) ImGui::OpenPopup("Unsupported NCI grid");
    if (ImGui::BeginPopup("Unsupported NCI grid")) {
        ImGui::TextWrapped(wavefunction ? "Try a lower grid resolution." :
                                          "Use a cube with at least three samples per axis and independent grid axes.");
        ImGui::EndPopup();
    }

    if (progress) {
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) view.CancelNciSearch();
        else ImGui::ProgressBar(*progress, {-1.0f, 0.0f});
    }
    if (result) {
        ImGui::Text("%zu points from %zu grid nodes", result->points.size(), result->samples);
        if (result->subsampledCube) ImGui::TextUnformatted("Large cube sampled on a subset of nodes.");
        DrawSurfaceControls(view);
        if (result->points.empty()) ImGui::TextWrapped("No plottable samples below the density cutoff of 0.05 a.u.");
        else DrawScatter(*result);
    }
    ImGui::PopID();
}
