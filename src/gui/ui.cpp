#include "ui.h"

#include "MoleculeTabs.h"
#include "analysis/EnergyConvergencePanel.h"
#include "analysis/FrequencyPanel.h"
#include "analysis/IrSpectrumPanel.h"
#include "analysis/MolecularOrbitalsPanel.h"
#include "analysis/OccupationPanel.h"
#include "analysis/UvVisSpectrumPanel.h"
#include "extras/IconsFontAwesome6.h"
#include "imgui.h"
#include "main_menu.h"
#include "rlImGui.h"
#include "viewport/OrbViewWindow.h"

#ifdef ORBITAL_HAS_SFTP
#include "RemoteMoleculePanel.h"
#endif

#include <algorithm>
#include <array>
#include <optional>
#include <string>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

namespace {
using AnalysisPanel = OrbViewWindow::AnalysisPanel;

constexpr ImVec4 selectedTool{0.12f, 0.29f, 0.30f, 1.0f};
constexpr ImVec4 selectedToolHover{0.16f, 0.36f, 0.36f, 1.0f};
constexpr ImVec4 selectedToolText{0.64f, 0.96f, 0.88f, 1.0f};
constexpr ImVec4 selectedToolBorder{0.38f, 0.68f, 0.66f, 1.0f};
constexpr float sidebarGripWidth = 8.0f;

enum ToolbarIcon { Selection, Rotation, Label, Measurement, Trajectory, Analysis, IconCount };
constexpr std::array<const char*, IconCount> toolbarIconFiles{
    "selection.png", "rotation.png", "label.png",
    "measurement.png", "trajectory.png", "analysis.png"
};
std::array<Texture2D, IconCount> toolbarIcons;

float DrawSidebarResizeGrip(const char* id, const char* tooltip, float height) {
    ImGui::InvisibleButton(id, {sidebarGripWidth, height});
    const bool active = ImGui::IsItemActive();
    const bool hovered = ImGui::IsItemHovered();
    if (hovered || active) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    ImGui::SetItemTooltip("%s", tooltip);

    const ImVec2 topLeft = ImGui::GetItemRectMin();
    const float centerX = topLeft.x + sidebarGripWidth * 0.5f;
    const float centerY = topLeft.y + height * 0.5f;
    const float halfGripHeight = std::min(16.0f, height * 0.4f);
    const ImU32 color = ImGui::GetColorU32(hovered || active ? ImGuiCol_Text : ImGuiCol_TextDisabled);
    ImGui::GetWindowDrawList()->AddLine({centerX, centerY - halfGripHeight},
                                       {centerX, centerY + halfGripHeight}, color, 2.0f);
    return active && !ImGui::IsItemActivated() ? ImGui::GetIO().MouseDelta.x : 0.0f;
}

struct Tool {
    ToolbarIcon icon;
    const char* iconButton;
    const char* tooltip;
    bool selected;
    void (*activate)(OrbViewWindow&);
};

void DrawToolButton(const Tool& tool, OrbViewWindow* view, float size) {
    if (tool.selected) {
        ImGui::PushStyleColor(ImGuiCol_Button, selectedTool);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, selectedToolHover);
        ImGui::PushStyleColor(ImGuiCol_Text, selectedToolText);
        ImGui::PushStyleColor(ImGuiCol_Border, selectedToolBorder);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    }
    const Texture2D& icon = toolbarIcons[tool.icon];
    const bool hasIcon = IsTextureValid(icon);
    ImGui::PushID(tool.iconButton);
    const bool pressed = ImGui::Button(hasIcon ? "##icon" : tool.iconButton, {size, size});
    if (hasIcon && ImGui::IsItemVisible()) {
        constexpr float padding = 2.0f;
        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();
        ImGui::GetWindowDrawList()->AddImage(ImTextureID(icon.id),
            {min.x + padding, min.y + padding}, {max.x - padding, max.y - padding},
            {0.0f, 0.0f}, {1.0f, 1.0f}, ImGui::GetColorU32(IM_COL32_WHITE));
    }
    ImGui::PopID();
    if (tool.selected) {
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(4);
    }
    if (pressed && view) {
        tool.activate(*view);
    }
    ImGui::SetItemTooltip("%s", tool.tooltip);
}

void DrawToolbar(OrbViewWindow* view) {
    const char* selectionTooltip = ImGui::GetIO().ConfigMacOSXBehaviors
        ? "Select atoms or bonds\nCommand-click to toggle items\nDrag a box to select, or Command-drag to add\nDelete removes selected items"
        : "Select atoms or bonds\nCtrl-click to toggle items\nDrag a box to select, or Ctrl-drag to add\nDelete removes selected items";
    const std::array tools{
        Tool{Selection, ICON_FA_ARROW_POINTER "###selection", selectionTooltip, view && view->selectionMode, [](OrbViewWindow& v) { v.ToggleSelection(); }},
        Tool{Rotation, ICON_FA_ROTATE "###rotation", "Left-drag to rotate; right-drag to pan", view && view->rotationMode && !view->selectionMode, [](OrbViewWindow& v) { v.ToggleRotation(); }},
        Tool{Label, ICON_FA_TAG "###labels", "Atom labels", view && view->showLabels, [](OrbViewWindow& v) { v.showLabels = !v.showLabels; }},
        Tool{Measurement, ICON_FA_RULER "###measurement", "Measurement\nPick 2 atoms for distance, 3 for angle, or 4 for dihedral\nDouble-click an atom to start over", view && view->measurementMode, [](OrbViewWindow& v) { v.ToggleMeasurement(); }},
        Tool{Trajectory, ICON_FA_CHART_LINE "###energy", "Toggle energy convergence sidebar\nClick the plot to jump to a frame", view && view->CurrentAnalysisPanel() == AnalysisPanel::EnergyConvergence, [](OrbViewWindow& v) { v.ToggleEnergyPlot(); }},
        Tool{Analysis, ICON_FA_MICROSCOPE "###analysis", "Analysis", false, [](OrbViewWindow&) { ImGui::OpenPopup("Analysis"); }},
    };

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {10.0f, 6.0f});
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {9.0f, 6.0f});
    ImGui::PushStyleColor(ImGuiCol_ChildBg, {0.08f, 0.10f, 0.14f, 1.0f});
    if (ImGui::BeginChild("Molecule toolbar", {},
            ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysAutoResize | ImGuiChildFlags_AlwaysUseWindowPadding,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        ImGui::BeginDisabled(view == nullptr);
        const float buttonSize = ImGui::GetFrameHeight() + 4.0f;
        const float spacing = ImGui::GetStyle().ItemSpacing.x;
        const float rightEdge = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
        bool first = true;
        for (const Tool& tool : tools) {
            if (!first && ImGui::GetItemRectMax().x + spacing + buttonSize <= rightEdge) {
                ImGui::SameLine();
            }
            DrawToolButton(tool, view, buttonSize);
            first = false;
        }
        ImGui::EndDisabled();
        if (view && ImGui::BeginPopup("Analysis")) {
            if (ImGui::MenuItem("Energy Convergence", nullptr, view->CurrentAnalysisPanel() == AnalysisPanel::EnergyConvergence)) {
                view->ToggleEnergyPlot();
            }
            const bool showingFrequencies = view->CurrentAnalysisPanel() == AnalysisPanel::Frequency;
            if (ImGui::MenuItem("Frequency", nullptr, showingFrequencies)) {
                view->SetAnalysisPanel(showingFrequencies ? AnalysisPanel::None : AnalysisPanel::Frequency);
            }
            const bool showingOccupation = view->CurrentAnalysisPanel() == AnalysisPanel::Occupation;
            if (ImGui::MenuItem("Occupation", nullptr, showingOccupation)) {
                view->SetAnalysisPanel(showingOccupation ? AnalysisPanel::None : AnalysisPanel::Occupation);
            }
            const bool showingOrbitals = view->CurrentAnalysisPanel() == AnalysisPanel::MolecularOrbitals;
            if (ImGui::MenuItem("MO", nullptr, showingOrbitals)) {
                view->SetAnalysisPanel(showingOrbitals ? AnalysisPanel::None : AnalysisPanel::MolecularOrbitals);
            }
            const bool showingIrSpectrum = view->CurrentAnalysisPanel() == AnalysisPanel::IrSpectrum;
            if (ImGui::MenuItem("IR Spectrum", nullptr, showingIrSpectrum)) {
                view->SetAnalysisPanel(showingIrSpectrum ? AnalysisPanel::None : AnalysisPanel::IrSpectrum);
            }
            const bool showingUvVis = view->CurrentAnalysisPanel() == AnalysisPanel::UvVisSpectrum;
            if (ImGui::MenuItem("UV/Vis Spectrum", nullptr, showingUvVis)) {
                view->SetAnalysisPanel(showingUvVis ? AnalysisPanel::None : AnalysisPanel::UvVisSpectrum);
            }
            ImGui::EndPopup();
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
}
}

void InitOrbitalUi() {
    rlImGuiBeginInitImGui();
#ifdef __EMSCRIPTEN__
    ImGui::GetIO().ConfigMacOSXBehaviors = EM_ASM_INT({ return Module['macKeyboard'] ? 1 : 0; }) != 0;
#endif
    ImGui::StyleColorsDark();
    const std::string fontPath = std::string(GetApplicationDirectory()) + "Inter-Regular.ttf";
    if (FileExists(fontPath.c_str())) {
        auto& io = ImGui::GetIO();
        io.FontDefault = io.Fonts->AddFontFromFileTTF(fontPath.c_str(), 15.0f);
    }
    rlImGuiEndInitImGui();
#ifdef ORBITAL_HAS_SFTP
    RegisterRemoteMoleculeSettings();
#endif

    const std::string toolbarPath = std::string(GetApplicationDirectory()) + "toolbar/";
    for (std::size_t i = 0; i < toolbarIcons.size(); ++i) {
        toolbarIcons[i] = LoadTexture((toolbarPath + toolbarIconFiles[i]).c_str());
        if (IsTextureValid(toolbarIcons[i])) {
            GenTextureMipmaps(&toolbarIcons[i]);
            SetTextureFilter(toolbarIcons[i], TEXTURE_FILTER_TRILINEAR);
        }
    }

    auto& style = ImGui::GetStyle();
    style.WindowPadding = {12.0f, 10.0f};
    style.FramePadding = {9.0f, 9.0f};
    style.ItemSpacing = {7.0f, 7.0f};
    style.WindowRounding = 7.0f;
    style.PopupRounding = 7.0f;
    style.FrameRounding = 5.0f;
    style.GrabRounding = 4.0f;

    auto& colors = style.Colors;
    colors[ImGuiCol_Text] = {0.88f, 0.91f, 0.94f, 1.0f};
    colors[ImGuiCol_TextDisabled] = {0.50f, 0.55f, 0.61f, 1.0f};
    colors[ImGuiCol_WindowBg] = {0.06f, 0.08f, 0.12f, 1.0f};
    colors[ImGuiCol_PopupBg] = {0.10f, 0.13f, 0.18f, 1.0f};
    colors[ImGuiCol_MenuBarBg] = {0.10f, 0.13f, 0.18f, 1.0f};
    colors[ImGuiCol_Border] = {0.20f, 0.25f, 0.32f, 1.0f};
    colors[ImGuiCol_Separator] = colors[ImGuiCol_Border];
    colors[ImGuiCol_Button] = {0.15f, 0.19f, 0.25f, 1.0f};
    colors[ImGuiCol_ButtonHovered] = {0.20f, 0.26f, 0.34f, 1.0f};
    colors[ImGuiCol_ButtonActive] = selectedToolHover;
    colors[ImGuiCol_Header] = colors[ImGuiCol_Button];
    colors[ImGuiCol_HeaderHovered] = colors[ImGuiCol_ButtonHovered];
    colors[ImGuiCol_HeaderActive] = selectedToolHover;
    colors[ImGuiCol_CheckMark] = selectedToolText;
    colors[ImGuiCol_SliderGrab] = selectedToolHover;
    colors[ImGuiCol_SliderGrabActive] = selectedToolText;
    colors[ImGuiCol_TitleBg] = colors[ImGuiCol_MenuBarBg];
    colors[ImGuiCol_TitleBgActive] = colors[ImGuiCol_MenuBarBg];
}

void ShutdownOrbitalUi() {
    for (Texture2D& icon : toolbarIcons) {
        if (IsTextureValid(icon)) UnloadTexture(icon);
        icon = {};
    }
    rlImGuiShutdown();
}

bool DrawMenuBar(MoleculeTabs& tabs) {
    if (!ImGui::BeginMainMenuBar()) return false;
    auto* view = tabs.Active();
    if (view && !ImGui::GetIO().WantTextInput && !view->IsExportPreviewActive()) {
        constexpr ImGuiInputFlags frameNavigationFlags = ImGuiInputFlags_RouteGlobal | ImGuiInputFlags_Repeat;
        if (ImGui::Shortcut(ImGuiKey_P, frameNavigationFlags)) view->StepFrame(-1);
        if (ImGui::Shortcut(ImGuiKey_N, frameNavigationFlags)) view->StepFrame(1);
    }

    const bool exitRequested = DrawMenus(tabs);
    ImGui::EndMainMenuBar();
    return exitRequested;
}

namespace {
void DrawMoleculeWorkspace(OrbViewWindow& view) {
    static std::optional<float> sidebarWidthFraction;
    const auto analysisPanel = view.CurrentAnalysisPanel();
    const bool showAnalysisPanel = analysisPanel != AnalysisPanel::None;
    const ImVec2 workspaceSize = ImGui::GetContentRegionAvail();
    if (workspaceSize.x <= 0.0f || workspaceSize.y <= 0.0f) return;
    const float fontSize = ImGui::GetFontSize();
    const float minimumSidebarWidth = fontSize * 16.0f;
    const float minimumViewWidth = fontSize * 18.0f;
    const float availableSplitWidth = workspaceSize.x - sidebarGripWidth;
    const float maximumSidebarWidth = availableSplitWidth - minimumViewWidth;
    const bool stackAnalysisPanel = showAnalysisPanel && availableSplitWidth < 2.0f * minimumViewWidth;
    float sidebarWidth = 0.0f;
    ImVec2 viewSize{};
    if (stackAnalysisPanel) {
        const float availableHeight = workspaceSize.y - ImGui::GetStyle().ItemSpacing.y;
        const float panelHeight = std::min(availableHeight * 0.38f, fontSize * 21.0f);
        viewSize.y = std::max(1.0f, availableHeight - panelHeight);
    } else if (showAnalysisPanel) {
        const float preferredWidth = sidebarWidthFraction
            ? availableSplitWidth * *sidebarWidthFraction
            : std::min(availableSplitWidth * 0.28f, fontSize * 25.0f);
        sidebarWidth = std::clamp(preferredWidth, minimumSidebarWidth, maximumSidebarWidth);
        viewSize.x = availableSplitWidth - sidebarWidth;
    }
    const bool viewVisible = ImGui::BeginChild("3D View", viewSize, ImGuiChildFlags_None,
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    if (viewVisible) {
        view.Show();
        view.Update();
    }
    ImGui::EndChild();
    if (showAnalysisPanel) {
        if (!stackAnalysisPanel) {
            ImGui::SameLine(0.0f, 0.0f);
            const float widthDelta = DrawSidebarResizeGrip("##Resize analysis panel",
                "Drag to resize the analysis panel", std::max(1.0f, workspaceSize.y));
            if (widthDelta != 0.0f) {
                sidebarWidthFraction = std::clamp(sidebarWidth - widthDelta, minimumSidebarWidth,
                                                  maximumSidebarWidth) / availableSplitWidth;
            }
            ImGui::SameLine(0.0f, 0.0f);
        }
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::GetStyleColorVec4(ImGuiCol_WindowBg));
        if (ImGui::BeginChild("Analysis sidebar", {0.0f, 0.0f}, ImGuiChildFlags_Borders,
                              ImGuiWindowFlags_NoMove)) {
            if (analysisPanel == AnalysisPanel::Frequency || analysisPanel == AnalysisPanel::IrSpectrum) {
                const bool spectrum = analysisPanel == AnalysisPanel::IrSpectrum;
                ImGui::SeparatorText(spectrum ? "IR Spectrum" : "Vibrational Frequencies");
                const VibrationPanelState playback{view.SelectedVibrationalMode(),
                    view.IsVibrationAnimating(), view.CanAnimateVibration()};
                const auto action = spectrum
                    ? DrawIrSpectrumPanel(view.VibrationalModes(), view.CurrentFilePath(), playback, view.vibrationAmplitude)
                    : DrawFrequencyPanel(view.VibrationalModes(), playback, view.vibrationAmplitude);
                if (action.selectedMode) view.SelectVibrationalMode(*action.selectedMode);
                if (action.playback == VibrationCommand::Stop) view.StopVibrationAnimation();
                if (action.playback == VibrationCommand::Start) view.StartVibrationAnimation();
            } else if (analysisPanel == AnalysisPanel::Occupation) {
                ImGui::SeparatorText("Orbital Occupation");
                DrawOccupationPanel(view.Orbitals(), view.CurrentFilePath());
            } else if (analysisPanel == AnalysisPanel::MolecularOrbitals) {
                DrawMolecularOrbitalsPanel(view);
            } else if (analysisPanel == AnalysisPanel::UvVisSpectrum) {
                ImGui::SeparatorText("UV/Vis Spectrum");
                DrawUvVisSpectrumPanel(view);
            } else {
                ImGui::SeparatorText("Energy Convergence");
                if (const auto frame = DrawEnergyConvergencePanel(view.TrajectoryFrames(), view.CurrentFrame())) {
                    view.SetFrame(*frame);
                }
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleColor();
    }
}

void DrawMoleculeArea(MoleculeTabs& tabs) {
    if (auto* view = tabs.Active()) {
        ImGui::PushID(view);
        DrawMoleculeWorkspace(*view);
        ImGui::PopID();
    } else {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 12.0f);
        ImGui::TextDisabled("Drop a molecule file here or use File > Open.");
    }
}

#ifdef ORBITAL_HAS_SFTP
void DrawWorkspaceWithRemotePanel(MoleculeTabs& tabs) {
    static float preferredWidth = 0.0f;
    const auto available = ImGui::GetContentRegionAvail();
    const float fontSize = ImGui::GetFontSize();
    const float maxWidth = std::max(1.0f, (available.x - sidebarGripWidth) * 0.55f);
    const float minWidth = std::min(fontSize * 12.0f, maxWidth);
    const float width = std::clamp(preferredWidth > 0.0f ? preferredWidth : fontSize * 18.0f, minWidth, maxWidth);

    ImGui::PushStyleColor(ImGuiCol_ChildBg, {0.08f, 0.10f, 0.14f, 1.0f});
    if (ImGui::BeginChild("Remote explorer", {width, 0.0f},
                          ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding)) {
        DrawRemoteMoleculePanel();
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::SameLine(0.0f, 0.0f);
    const float delta = DrawSidebarResizeGrip("##Resize remote explorer",
        "Drag to resize the remote file sidebar", std::max(1.0f, available.y));
    if (delta != 0.0f) preferredWidth = std::clamp(width + delta, minWidth, maxWidth);
    ImGui::SameLine(0.0f, 0.0f);
    if (ImGui::BeginChild("Molecule area", {}, ImGuiChildFlags_None,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        DrawMoleculeArea(tabs);
    }
    ImGui::EndChild();
}
#endif
}

void DrawMainWindow(MoleculeTabs& tabs) {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    const bool visible = ImGui::Begin("Orbital workspace", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(3);
    if (visible) {
        DrawToolbar(tabs.Active());
        tabs.Draw();
#ifdef ORBITAL_HAS_SFTP
        if (IsRemoteMoleculePanelOpen()) DrawWorkspaceWithRemotePanel(tabs);
        else
#endif
            DrawMoleculeArea(tabs);
    }
    ImGui::End();
}
