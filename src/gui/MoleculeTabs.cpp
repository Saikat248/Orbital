#include "MoleculeTabs.h"

#include "imgui.h"
#include "parser/MoleculeParser.h"
#include "parser/XyzParser.h"

#include <algorithm>
#include <filesystem>
#include <iterator>
#include <locale>
#include <sstream>
#include <utility>

namespace {
std::string TabLabel(std::string_view title, std::size_t id) {
    std::string label;
    // Keep literal hashes visible because ImGui treats consecutive hashes as a label delimiter.
    constexpr auto zeroWidthSpace = "\xE2\x80\x8B";
    for (const char ch : title) {
        if (ch == '#' && label.ends_with('#')) label += zeroWidthSpace;
        label += ch;
    }
    if (label.ends_with('#')) label += zeroWidthSpace;
    label += "###MoleculeTab" + std::to_string(id);
    return label;
}
}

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

bool MoleculeTabs::Open(const std::string& path, std::string_view displayName) {
    auto molecule = ParseMoleculeFile(path);
    if (!molecule) return false;
    const auto localName = std::filesystem::path(path).filename().u8string();
    const auto filename = displayName.empty()
        ? std::string_view(reinterpret_cast<const char*>(localName.data()), localName.size()) : displayName;
    Load(std::move(*molecule), path, filename);
    return true;
}

bool MoleculeTabs::PasteXyz(std::string text) {
    std::istringstream input(std::move(text));
    input.imbue(std::locale::classic());
    auto molecule = ParseXyz(input);
    if (!molecule) return false;
    Load(std::move(*molecule), {}, "Untitled");
    return true;
}

void MoleculeTabs::Load(ParsedMolecule molecule, std::string path, std::string_view title) {
    if (activeView && !Active()) {
        activeView->LoadMolecule(std::move(molecule), std::move(path));
        const auto tab = std::ranges::find_if(tabs, [this](const Tab& entry) { return entry.view.get() == activeView; });
        tab->label = TabLabel(title, tab->id);
        return;
    }

    auto view = std::make_unique<OrbViewWindow>(assets);
    view->Setup();
    view->LoadMolecule(std::move(molecule), std::move(path));
    AddTab(std::move(view), title);
}

void MoleculeTabs::AddTab(std::unique_ptr<OrbViewWindow> view, std::string_view title) {
    const auto id = nextTabId++;
    tabs.push_back({std::move(view), id, TabLabel(title, id)});
    Select(tabs.back().view.get());
    selectActiveTab = true;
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
    bool newTabRequested = false;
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
            if (!view->CurrentFilePath().empty()) ImGui::SetItemTooltip("%s", view->CurrentFilePath().c_str());
            if (!open) closeRequested = view;
        }
        ImGui::PushStyleColor(ImGuiCol_Tab, ImVec4{0.11f, 0.24f, 0.27f, 1.0f});
        ImGui::PushStyleColor(ImGuiCol_TabHovered, ImVec4{0.15f, 0.34f, 0.36f, 1.0f});
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{0.67f, 0.97f, 0.91f, 1.0f});
        newTabRequested = ImGui::TabItemButton("+###NewMoleculeTab", ImGuiTabItemFlags_Trailing);
        ImGui::PopStyleColor(3);
        ImGui::SetItemTooltip("New blank tab");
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
    if (newTabRequested) {
        auto view = std::make_unique<OrbViewWindow>(assets);
        view->Setup();
        AddTab(std::move(view), "Untitled");
    }
}
