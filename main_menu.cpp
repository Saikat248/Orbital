#include "main_menu.h"

#include "imgui.h"
#include "windows/OrbViewWindow.h"

bool DrawMenus(OrbViewWindow& view) {
    const auto& io = ImGui::GetIO();
    if (!io.WantTextInput) {
        // ImGui maps the physical Command key to ImGuiMod_Ctrl on macOS.
        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Z, ImGuiInputFlags_RouteGlobal)) view.Undo();
        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_R, ImGuiInputFlags_RouteGlobal)) view.Redo();
    }

    bool exitRequested = false;
    if (ImGui::BeginMenu("File")) {
        exitRequested = ImGui::MenuItem("Exit");
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Edit")) {
        const char* undoShortcut = io.ConfigMacOSXBehaviors ? "Cmd+Z" : "Ctrl+Z";
        const char* redoShortcut = io.ConfigMacOSXBehaviors ? "Cmd+R" : "Ctrl+R";
        if (ImGui::MenuItem("Undo", undoShortcut, false, view.CanUndo())) view.Undo();
        if (ImGui::MenuItem("Redo", redoShortcut, false, view.CanRedo())) view.Redo();
        ImGui::Separator();
        ImGui::MenuItem("Cut", nullptr, false, false);
        ImGui::MenuItem("Copy", nullptr, false, false);
        ImGui::MenuItem("Paste", nullptr, false, false);
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("View")) {
        ImGui::MenuItem("Atom labels", nullptr, &view.showLabels);
        ImGui::MenuItem("Energy plot", nullptr, &view.showEnergyPlot);
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Extension")) {
        ImGui::MenuItem("Q-Chem", nullptr, false, false);
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("About")) {
        ImGui::MenuItem("Project", nullptr, false, false);
        ImGui::EndMenu();
    }
    return exitRequested;
}
