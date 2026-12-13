#include "ui.h"

#include "extras/IconsFontAwesome6.h"
#include "imgui.h"
#include "main_menu.h"
#include "rlImGui.h"
#include "windows/OrbViewWindow.h"

#include <array>
#include <string>

namespace {
constexpr ImVec4 selectedTool{0.12f, 0.29f, 0.30f, 1.0f};
constexpr ImVec4 selectedToolHover{0.16f, 0.36f, 0.36f, 1.0f};
constexpr ImVec4 selectedToolText{0.64f, 0.96f, 0.88f, 1.0f};

struct Tool {
    const char* iconButton;
    const char* tooltip;
    bool selected;
    void (*activate)(OrbViewWindow&);
};

void DrawToolButton(const Tool& tool, OrbViewWindow& view, float size) {
    if (tool.selected) {
        ImGui::PushStyleColor(ImGuiCol_Button, selectedTool);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, selectedToolHover);
        ImGui::PushStyleColor(ImGuiCol_Text, selectedToolText);
    }
    if (ImGui::Button(tool.iconButton, {size, size})) {
        tool.activate(view);
    }
    if (tool.selected) ImGui::PopStyleColor(3);
    ImGui::SetItemTooltip("%s", tool.tooltip);
}

void DrawToolbar(OrbViewWindow& view) {
    const char* selectionTooltip = ImGui::GetIO().ConfigMacOSXBehaviors
        ? "Select atoms or bonds\nCommand-click to toggle items\nDrag a box to select, or Command-drag to add\nDelete removes selected items"
        : "Select atoms or bonds\nCtrl-click to toggle items\nDrag a box to select, or Ctrl-drag to add\nDelete removes selected items";
    const std::array tools{
        Tool{ICON_FA_ARROW_POINTER "###selection", selectionTooltip, view.selectionMode, [](OrbViewWindow& v) { v.ToggleSelection(); }},
        Tool{ICON_FA_ROTATE "###rotation", "Left-drag to rotate; right-drag to pan", view.rotationMode && !view.selectionMode, [](OrbViewWindow& v) { v.ToggleRotation(); }},
        Tool{ICON_FA_TAG "###labels", "Atom labels", view.showLabels, [](OrbViewWindow& v) { v.showLabels = !v.showLabels; }},
        Tool{ICON_FA_RULER "###measurement", "Measurement\nPick 2 atoms for distance, 3 for angle, or 4 for dihedral\nDouble-click an atom to start over", view.measurementMode, [](OrbViewWindow& v) { v.ToggleMeasurement(); }},
        Tool{ICON_FA_CHART_LINE "###energy", "Energy plot\nClick the plot to jump to a frame", view.showEnergyPlot, [](OrbViewWindow& v) { v.showEnergyPlot = !v.showEnergyPlot; }},
        Tool{ICON_FA_CHEVRON_LEFT "###previous", "Previous frame (P)", false, [](OrbViewWindow& v) { v.StepFrame(-1); }},
        Tool{ICON_FA_CHEVRON_RIGHT "###next", "Next frame (N)", false, [](OrbViewWindow& v) { v.StepFrame(1); }},
    };

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {10.0f, 6.0f});
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {9.0f, 6.0f});
    ImGui::PushStyleColor(ImGuiCol_ChildBg, {0.08f, 0.10f, 0.14f, 1.0f});
    if (ImGui::BeginChild("Molecule toolbar", {},
            ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysAutoResize | ImGuiChildFlags_AlwaysUseWindowPadding,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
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
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
}
}

void InitOrbitalUi() {
    rlImGuiBeginInitImGui();
    ImGui::StyleColorsDark();
    const std::string fontPath = std::string(GetApplicationDirectory()) + "Inter-Regular.ttf";
    if (FileExists(fontPath.c_str())) {
        auto& io = ImGui::GetIO();
        io.FontDefault = io.Fonts->AddFontFromFileTTF(fontPath.c_str(), 15.0f);
    }
    rlImGuiEndInitImGui();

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

bool DrawMenuBar(OrbViewWindow& view) {
    if (!ImGui::BeginMainMenuBar()) return false;
    if (!ImGui::GetIO().WantTextInput && !view.IsExportPreviewActive()) {
        constexpr ImGuiInputFlags frameNavigationFlags = ImGuiInputFlags_RouteGlobal | ImGuiInputFlags_Repeat;
        if (ImGui::Shortcut(ImGuiKey_P, frameNavigationFlags)) view.StepFrame(-1);
        if (ImGui::Shortcut(ImGuiKey_N, frameNavigationFlags)) view.StepFrame(1);
    }

    const bool exitRequested = DrawMenus(view);
    ImGui::EndMainMenuBar();
    return exitRequested;
}

void DrawMainWindow(OrbViewWindow& view) {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    const bool visible = ImGui::Begin("Orbital workspace", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(3);
    if (visible) {
        DrawToolbar(view);
        view.DrawEnergyPlot();
        const bool viewVisible = ImGui::BeginChild("3D View", {}, ImGuiChildFlags_None,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        if (viewVisible && view.Open) {
            view.Show();
            view.Update();
        }
        ImGui::EndChild();
    }
    ImGui::End();
}
