#include "imgui.h"


void DoMainMenu() {
    bool Quit = false;
    if (ImGui::BeginMainMenuBar()) {
        // File Menu
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("Exit"))
                Quit = true;
            ImGui::EndMenu();
        }
        // Edit Menu
        if (ImGui::BeginMenu("Edit")) {
            if (ImGui::MenuItem("Undo"))
                Quit = true;
            if (ImGui::MenuItem("Redo"))
                Quit = true;
            if (ImGui::MenuItem("Cut"))
                Quit = true;
            if (ImGui::MenuItem("Copy"))
                Quit = true;
            if (ImGui::MenuItem("Paste"))
                Quit = true;
            ImGui::EndMenu();
        }
        // View Menu
        if (ImGui::BeginMenu("View")) {
            if (ImGui::MenuItem("Exit"))
                Quit = true;
            ImGui::EndMenu();
        }
        // Extension Menu
        if (ImGui::BeginMenu("Extension")) {
            if (ImGui::MenuItem("Q-Chem"))
                Quit = true;
            ImGui::EndMenu();
        }
        // About Menu
        if (ImGui::BeginMenu("About")) {
            if (ImGui::MenuItem("Project"))
                Quit = true;
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }
}
