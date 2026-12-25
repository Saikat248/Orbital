#include "AnalysisSidebar.h"

#include "CriticalPointsPanel.h"
#include "FrequencyPanel.h"
#include "IrSpectrumPanel.h"
#include "MolecularOrbitalsPanel.h"
#include "NciPanel.h"
#include "OccupationPanel.h"
#include "TrajectoryPanel.h"
#include "UvVisSpectrumPanel.h"
#include "imgui.h"
#include "viewport/OrbViewWindow.h"

#include <array>
#include <utility>

namespace {
void DrawVibrationAnalysis(OrbViewWindow& view, bool spectrum) {
    ImGui::SeparatorText(spectrum ? "IR Spectrum" : "Vibrational Frequencies");
    const VibrationPanelState playback{view.SelectedVibrationalMode(), view.IsVibrationAnimating(),
                                       view.CanAnimateVibration()};
    float amplitude = view.VibrationAmplitude();
    const auto action = spectrum
        ? DrawIrSpectrumPanel(view.VibrationalModes(), view.CurrentFilePath(), playback, amplitude)
        : DrawFrequencyPanel(view.VibrationalModes(), playback, amplitude);
    view.SetVibrationAmplitude(amplitude);
    if (action.selectedMode) view.SelectVibrationalMode(*action.selectedMode);
    if (action.playback == VibrationCommand::Stop) view.StopVibrationAnimation();
    if (action.playback == VibrationCommand::Start) view.StartVibrationAnimation();
}
}

void DrawAnalysisMenu(OrbViewWindow& view) {
    constexpr std::array items{
        std::pair{"Trajectory", AnalysisPanel::Trajectory},
        std::pair{"Frequency", AnalysisPanel::Frequency},
        std::pair{"Occupation", AnalysisPanel::Occupation},
        std::pair{"MO", AnalysisPanel::MolecularOrbitals},
        std::pair{"IR Spectrum", AnalysisPanel::IrSpectrum},
        std::pair{"UV/Vis Spectrum", AnalysisPanel::UvVisSpectrum},
    };
    for (const auto& [label, panel] : items) {
        if (ImGui::MenuItem(label, nullptr, view.CurrentAnalysisPanel() == panel)) view.ToggleAnalysisPanel(panel);
    }
    if (ImGui::BeginMenu("QTAIM")) {
        if (ImGui::MenuItem("Critical Points", nullptr, view.CurrentAnalysisPanel() == AnalysisPanel::CriticalPoints))
            view.ToggleAnalysisPanel(AnalysisPanel::CriticalPoints);
        if (ImGui::MenuItem("NCI", nullptr, view.CurrentAnalysisPanel() == AnalysisPanel::Nci))
            view.ToggleAnalysisPanel(AnalysisPanel::Nci);
        ImGui::EndMenu();
    }
}

void DrawAnalysisSidebar(OrbViewWindow& view) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::GetStyleColorVec4(ImGuiCol_WindowBg));
    if (ImGui::BeginChild("Analysis sidebar", {0.0f, 0.0f}, ImGuiChildFlags_Borders, ImGuiWindowFlags_NoMove)) {
        switch (view.CurrentAnalysisPanel()) {
            case AnalysisPanel::Frequency:
                DrawVibrationAnalysis(view, false);
                break;
            case AnalysisPanel::IrSpectrum:
                DrawVibrationAnalysis(view, true);
                break;
            case AnalysisPanel::Occupation:
                ImGui::SeparatorText("Orbital Occupation");
                DrawOccupationPanel(view.Orbitals(), view.CurrentFilePath());
                break;
            case AnalysisPanel::MolecularOrbitals:
                DrawMolecularOrbitalsPanel(view);
                break;
            case AnalysisPanel::CriticalPoints:
                DrawCriticalPointsPanel(view);
                break;
            case AnalysisPanel::Nci:
                DrawNciPanel(view);
                break;
            case AnalysisPanel::UvVisSpectrum:
                ImGui::SeparatorText("UV/Vis Spectrum");
                DrawUvVisSpectrumPanel(view);
                break;
            case AnalysisPanel::Trajectory:
                ImGui::SeparatorText("Trajectory");
                if (const auto frame = DrawTrajectoryPanel(view.TrajectoryFrames(), view.CurrentFrame()))
                    view.SetFrame(*frame);
                break;
            case AnalysisPanel::None:
                break;
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
}
