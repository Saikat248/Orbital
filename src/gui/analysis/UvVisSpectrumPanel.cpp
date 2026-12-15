#include "UvVisSpectrumPanel.h"

#include "imgui.h"
#include "implot.h"
#include "viewport/OrbViewWindow.h"

#include <algorithm>
#include <limits>

namespace {
constexpr ImVec4 transitionColor{0.46f, 0.69f, 1.0f, 1.0f};
constexpr ImVec4 spectrumColor{0.45f, 0.94f, 0.76f, 1.0f};

void ShowHoveredTransition(std::span<const AbsorptionTransition> transitions,
                           std::span<const double> wavelengths) {
    if (!ImPlot::IsPlotHovered()) return;

    const auto mouse = ImGui::GetMousePos();
    const auto limits = ImPlot::GetPlotLimits();
    float nearestSquared = 36.0f;
    const AbsorptionTransition* hovered = nullptr;
    ImVec2 hoveredBase{}, hoveredTip{};
    for (std::size_t i = 0; i < transitions.size(); ++i) {
        const auto& transition = transitions[i];
        const double wavelength = wavelengths[i];
        if (wavelength < limits.X.Min || wavelength > limits.X.Max || transition.oscillatorStrength <= 0.0) continue;
        const auto base = ImPlot::PlotToPixels(wavelength, 0.0);
        const auto tip = ImPlot::PlotToPixels(wavelength, transition.oscillatorStrength);
        const float dx = mouse.x - tip.x;
        const auto [top, bottom] = std::minmax(tip.y, base.y);
        const float dy = mouse.y - std::clamp(mouse.y, top, bottom);
        const float distanceSquared = dx * dx + dy * dy;
        if (distanceSquared < nearestSquared) {
            nearestSquared = distanceSquared;
            hovered = &transition;
            hoveredBase = base;
            hoveredTip = tip;
        }
    }
    if (!hovered) return;

    ImPlot::PushPlotClipRect();
    ImPlot::GetPlotDrawList()->AddLine(hoveredBase, hoveredTip, ImGui::GetColorU32(ImGuiCol_Text), 2.0f);
    ImPlot::PopPlotClipRect();
    if (ImGui::BeginTooltip()) {
        ImGui::Text("Transition %s", hovered->label.c_str());
        ImGui::Text("%.2f nm / %.4f eV", PhotonEvNanometers / hovered->energyEv, hovered->energyEv);
        ImGui::Text("Oscillator strength %.5g", hovered->oscillatorStrength);
        ImGui::EndTooltip();
    }
}

void DrawSpectrum(OrbViewWindow& view) {
    float fwhmEv = view.UvVisFwhmEv();
    ImGui::SetNextItemWidth(-ImGui::CalcTextSize("FWHM (eV)").x - ImGui::GetStyle().ItemInnerSpacing.x);
    const bool changedWidth = ImGui::SliderFloat("FWHM (eV)", &fwhmEv, 0.05f, 1.0f, "%.2f",
                                                ImGuiSliderFlags_AlwaysClamp);
    ImGui::SetItemTooltip("Gaussian full width at half maximum");
    const auto& curve = view.UvVisCurve(fwhmEv);
    const auto transitions = view.AbsorptionTransitions();

    if (!ImPlot::GetCurrentContext()) ImPlot::CreateContext();
    const ImVec2 available = ImGui::GetContentRegionAvail();
    const ImVec2 plotSize{std::max(1.0f, available.x), std::max(110.0f, available.y)};
    if (!ImPlot::BeginPlot("##UV/Vis spectrum", plotSize, ImPlotFlags_NoMouseText | ImPlotFlags_NoBoxSelect)) return;

    ImPlot::SetupAxes("Wavelength (nm)", "Relative intensity");
    ImPlot::SetupLegend(ImPlotLocation_North, ImPlotLegendFlags_Outside | ImPlotLegendFlags_Horizontal |
                        ImPlotLegendFlags_NoButtons);
    const double maxIntensity = std::ranges::max(curve.intensities);
    ImPlot::SetupAxisLimits(ImAxis_X1, curve.wavelengthsNm.front(), curve.wavelengthsNm.back(), ImPlotCond_Once);
    ImPlot::SetupAxisLimits(ImAxis_Y1, 0.0, maxIntensity > 0.0 ? maxIntensity * 1.12 : 1.0,
                            changedWidth ? ImPlotCond_Always : ImPlotCond_Once);
    ImPlot::SetupAxisLimitsConstraints(ImAxis_Y1, 0.0, std::numeric_limits<double>::max());

    std::vector<double> wavelengths;
    std::vector<double> strengths;
    wavelengths.reserve(transitions.size());
    strengths.reserve(transitions.size());
    for (const auto& transition : transitions) {
        wavelengths.push_back(PhotonEvNanometers / transition.energyEv);
        strengths.push_back(transition.oscillatorStrength);
    }
    ImPlot::SetNextLineStyle(spectrumColor, 2.0f);
    ImPlot::PlotLine("Gaussian", curve.wavelengthsNm.data(), curve.intensities.data(),
                     static_cast<int>(curve.intensities.size()));
    ImPlot::SetNextLineStyle(transitionColor, 1.5f);
    ImPlot::PlotStems("Transitions", wavelengths.data(), strengths.data(), static_cast<int>(transitions.size()));
    ShowHoveredTransition(transitions, wavelengths);
    ImPlot::EndPlot();
}

void DrawTransitions(std::span<const AbsorptionTransition> transitions) {
    constexpr auto flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerH;
    if (!ImGui::BeginTable("UV/Vis transitions", 4, flags)) return;

    ImGui::TableSetupColumn("Transition", ImGuiTableColumnFlags_WidthStretch, 1.25f);
    ImGui::TableSetupColumn("eV");
    ImGui::TableSetupColumn("nm");
    ImGui::TableSetupColumn("Osc. str.", ImGuiTableColumnFlags_WidthStretch, 1.20f);
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableHeadersRow();
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(transitions.size()));
    while (clipper.Step()) {
        for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
            const auto& transition = transitions[i];
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(transition.label.c_str());
            ImGui::SetItemTooltip("%s", transition.label.c_str());
            ImGui::TableNextColumn();
            ImGui::Text("%.4f", transition.energyEv);
            ImGui::TableNextColumn();
            ImGui::Text("%.2f", PhotonEvNanometers / transition.energyEv);
            ImGui::TableNextColumn();
            ImGui::Text("%.3g", transition.oscillatorStrength);
            ImGui::SetItemTooltip("Oscillator strength %.9g", transition.oscillatorStrength);
        }
    }
    ImGui::EndTable();
}
}

void DrawUvVisSpectrumPanel(OrbViewWindow& view) {
    const auto transitions = view.AbsorptionTransitions();
    if (transitions.empty()) {
        ImGui::TextWrapped("The current file has no electric-dipole absorption transitions.");
        return;
    }
    if (ImGui::BeginTabBar("UV/Vis views")) {
        if (ImGui::BeginTabItem("Spectrum")) {
            DrawSpectrum(view);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Transitions")) {
            DrawTransitions(transitions);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
}
