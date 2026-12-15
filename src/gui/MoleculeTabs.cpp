#include "MoleculeTabs.h"

#include "imgui.h"
#include "main_menu.h"

#include <algorithm>
#include <filesystem>
#include <iterator>
#include <utility>

void MoleculeTabs::Setup() {
    assets.LoadShaders();
}

void MoleculeTabs::Shutdown() {
    for (auto& tab : tabs) tab.view->Shutdown();
    tabs.clear();
    activeView = nullptr;
    pendingClose = nullptr;
    assets.Unload();
}

bool MoleculeTabs::Open(const std::string& path) {
    auto view = std::make_unique<OrbViewWindow>(assets);
    view->Setup();
    if (!view->OpenMolecule(path)) return false;

    const auto filename = std::filesystem::path(path).filename().u8string();
    std::string label;
    // Keep literal hashes visible because ImGui treats consecutive hashes as a label delimiter.
    constexpr auto zeroWidthSpace = "\xE2\x80\x8B";
    for (const char8_t ch : filename) {
        if (ch == u8'#' && label.ends_with('#')) label += zeroWidthSpace;
        label += static_cast<char>(ch);
    }
    if (label.ends_with('#')) label += zeroWidthSpace;
    label += "###MoleculeTab" + std::to_string(nextTabId++);
    tabs.push_back({std::move(view), std::move(label)});
    Select(tabs.back().view.get());
    selectActiveTab = true;
    return true;
}

void MoleculeTabs::Select(OrbViewWindow* view) {
    if (view == activeView) return;
    if (activeView) activeView->ReleaseViewport();
    activeView = view;
}

void MoleculeTabs::Close(OrbViewWindow* view) {
    const auto tab = std::ranges::find_if(tabs, [view](const Tab& entry) { return entry.view.get() == view; });
    if (view == activeView) {
        const auto next = std::next(tab);
        if (next != tabs.end()) Select(next->view.get());
        else Select(tab == tabs.begin() ? nullptr : std::prev(tab)->view.get());
        selectActiveTab = activeView != nullptr;
    }
    tab->view->Shutdown();
    tabs.erase(tab);
}

void MoleculeTabs::Draw() {
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{11.0f, 7.0f});
    ImGui::PushStyleVar(ImGuiStyleVar_TabRounding, 7.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_TabBarOverlineSize, 2.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_TabBarBorderSize, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_Tab, ImVec4{0.10f, 0.14f, 0.19f, 1.0f});
    ImGui::PushStyleColor(ImGuiCol_TabHovered, ImVec4{0.15f, 0.22f, 0.28f, 1.0f});
    ImGui::PushStyleColor(ImGuiCol_TabSelected, ImVec4{0.13f, 0.22f, 0.27f, 1.0f});
    ImGui::PushStyleColor(ImGuiCol_TabSelectedOverline, ImVec4{0.39f, 0.87f, 0.79f, 1.0f});

    constexpr float topPadding = 6.0f;
    const ImVec2 stripStart = ImGui::GetCursorScreenPos();
    const ImVec2 stripEnd{stripStart.x + ImGui::GetContentRegionAvail().x,
                          stripStart.y + topPadding + ImGui::GetFrameHeight()};
    auto* drawList = ImGui::GetWindowDrawList();
    constexpr ImU32 stripTop = IM_COL32(19, 28, 39, 255);
    constexpr ImU32 stripBottom = IM_COL32(15, 23, 33, 255);
    drawList->AddRectFilledMultiColor(stripStart, stripEnd, stripTop, stripTop, stripBottom, stripBottom);
    drawList->AddLine({stripStart.x, stripEnd.y - 0.5f}, {stripEnd.x, stripEnd.y - 0.5f},
                      IM_COL32(42, 58, 73, 255));
    ImGui::SetCursorScreenPos({stripStart.x + 12.0f, stripStart.y + topPadding});

    OrbViewWindow* closeRequested = nullptr;
    if (ImGui::BeginTabBar("Molecule tabs", ImGuiTabBarFlags_FittingPolicyScroll | ImGuiTabBarFlags_DrawSelectedOverline)) {
        for (const auto& tab : tabs) {
            auto* view = tab.view.get();
            bool open = true;
            ImGuiTabItemFlags flags = ImGuiTabItemFlags_NoTooltip;
            if (view->CanUndo()) flags |= ImGuiTabItemFlags_UnsavedDocument;
            if (selectActiveTab && view == activeView) flags |= ImGuiTabItemFlags_SetSelected;
            if (ImGui::BeginTabItem(tab.label.c_str(), &open, flags)) {
                if (!selectActiveTab) Select(view);
                ImGui::EndTabItem();
            }
            ImGui::SetItemTooltip("%s", view->CurrentFilePath().c_str());
            if (!open) closeRequested = view;
        }
        ImGui::PushStyleColor(ImGuiCol_Tab, ImVec4{0.11f, 0.24f, 0.27f, 1.0f});
        ImGui::PushStyleColor(ImGuiCol_TabHovered, ImVec4{0.15f, 0.34f, 0.36f, 1.0f});
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{0.67f, 0.97f, 0.91f, 1.0f});
        const bool openPicker = ImGui::TabItemButton("+###OpenMoleculeTab", ImGuiTabItemFlags_Trailing);
        ImGui::PopStyleColor(3);
        if (openPicker)
            OpenMoleculePicker(activeView);
        ImGui::SetItemTooltip("Open molecule in a new tab");
        ImGui::EndTabBar();
        selectActiveTab = false;
    }
    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar(4);

    if (closeRequested) {
        if (closeRequested->CanUndo()) {
            pendingClose = closeRequested;
            ImGui::OpenPopup("Discard molecule edits?");
        } else {
            Close(closeRequested);
        }
    }
    if (ImGui::BeginPopupModal("Discard molecule edits?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("Closing this tab will discard its molecule edits.");
        if (ImGui::Button("Discard and close")) {
            Close(pendingClose);
            pendingClose = nullptr;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            pendingClose = nullptr;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}
