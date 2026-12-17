#include "MolecularOrbitalsPanel.h"

#include "imgui.h"
#include "viewport/OrbViewWindow.h"

#include <algorithm>
#include <array>

namespace {
constexpr ImVec4 selectedOrbitalColor{0.08f, 0.42f, 0.39f, 1.0f};
constexpr ImVec4 selectedOrbitalHover{0.10f, 0.48f, 0.44f, 1.0f};
constexpr ImVec4 cachedOrbitalText{0.65f, 0.83f, 1.0f, 1.0f};
constexpr std::array qualityOptions{OrbitalGridQuality::Low, OrbitalGridQuality::Medium, OrbitalGridQuality::High};

const char* QualityName(OrbitalGridQuality quality) {
    switch (quality) {
        case OrbitalGridQuality::Low: return "Low";
        case OrbitalGridQuality::Medium: return "Medium";
        case OrbitalGridQuality::High: return "High";
    }
    return "Medium";
}

std::string OrbitalName(const OrbitalWavefunction& orbital) {
    std::string name = "MO " + std::to_string(orbital.number);
    if (orbital.spin == OrbitalSpin::Alpha) name += " (alpha)";
    if (orbital.spin == OrbitalSpin::Beta) name += " (beta)";
    return name;
}

std::string CachedQualities(const OrbViewWindow& view, std::size_t index) {
    std::string qualities;
    for (const auto quality : qualityOptions) {
        if (!view.IsOrbitalCached(index, quality)) continue;
        if (!qualities.empty()) qualities += ", ";
        qualities += QualityName(quality);
    }
    return qualities;
}

void DrawOrbitalTable(OrbViewWindow& view, std::span<const OrbitalWavefunction> orbitals, float height) {
    constexpr auto flags = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
                           ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp;
    if (!ImGui::BeginTable("Orbital results", 3, flags, {0.0f, height})) return;
    ImGui::TableSetupColumn("Orbital");
    ImGui::TableSetupColumn("Energy\n(Ha)");
    ImGui::TableSetupColumn("Occupation");
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableHeadersRow();

    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(orbitals.size()));
    while (clipper.Step()) {
        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
            const auto index = static_cast<std::size_t>(row);
            const auto& orbital = orbitals[index];
            const bool selected = view.SelectedOrbital() == index;
            const auto cached = CachedQualities(view, index);
            ImGui::TableNextRow();
            if (!cached.empty()) {
                const ImU32 background = view.IsOrbitalCached(index, view.OrbitalQuality())
                    ? IM_COL32(35, 57, 85, 255) : IM_COL32(34, 43, 57, 255);
                ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, background);
            }
            ImGui::TableSetColumnIndex(0);
            ImGui::PushID(row);
            if (selected) {
                ImGui::PushStyleColor(ImGuiCol_Header, selectedOrbitalColor);
                ImGui::PushStyleColor(ImGuiCol_HeaderHovered, selectedOrbitalHover);
                ImGui::PushStyleColor(ImGuiCol_HeaderActive, selectedOrbitalHover);
            }
            if (!cached.empty()) ImGui::PushStyleColor(ImGuiCol_Text, cachedOrbitalText);
            if (ImGui::Selectable(OrbitalName(orbital).c_str(), selected, ImGuiSelectableFlags_SpanAllColumns))
                view.SelectOrbital(index);
            if (!cached.empty()) ImGui::PopStyleColor();
            if (selected) ImGui::PopStyleColor(3);
            if (!cached.empty()) ImGui::SetItemTooltip("Rendered at %s", cached.c_str());
            ImGui::PopID();
            ImGui::TableSetColumnIndex(1);
            ImGui::Text("%.5f", orbital.energyHartree);
            ImGui::TableSetColumnIndex(2);
            ImGui::Text("%.3f", orbital.occupation);
        }
    }
    ImGui::EndTable();
}

void DrawControlLabel(const char* label, float inputX) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(inputX);
    ImGui::SetNextItemWidth(-1.0f);
}
}

void DrawMolecularOrbitalsPanel(OrbViewWindow& view) {
    ImGui::SeparatorText("Molecular Orbitals");
    const auto orbitals = view.OrbitalWavefunctions();
    if (orbitals.empty()) {
        ImGui::TextWrapped("Open an ORCA output with PrintBasis and PrintMOs, or a Q-Chem output with "
                           "PRINT_GENERAL_BASIS and SCF_FINAL_PRINT 2. The MO viewer supports spherical s, p, and d shells.");
        return;
    }

    const auto surface = view.CurrentOrbitalSurface();
    const auto& style = ImGui::GetStyle();
    const float controlsHeight = 3.0f * ImGui::GetFrameHeightWithSpacing() + style.ItemSpacing.y +
                                 (surface ? ImGui::GetTextLineHeightWithSpacing() : 0.0f);
    DrawOrbitalTable(view, orbitals,
                    std::max(ImGui::GetTextLineHeight(), ImGui::GetContentRegionAvail().y - controlsHeight));

    ImGui::Separator();
    const float inputX = ImGui::GetCursorPosX() + style.ItemSpacing.x +
                         std::max(ImGui::CalcTextSize("Cutoff").x, ImGui::CalcTextSize("Quality").x);
    const auto chosenOrbital = view.SelectedOrbital();
    DrawControlLabel("Cutoff", inputX);
    ImGui::PushID(static_cast<int>(chosenOrbital.value_or(orbitals.size())));
    ImGui::PushID(static_cast<int>(view.OrbitalQuality()));
    float cutoff = view.OrbitalCutoff();
    if (ImGui::InputFloat("##Orbital isosurface cutoff", &cutoff, 0.0f, 0.0f, "%.5g", ImGuiInputTextFlags_CharsScientific) &&
        ImGui::IsItemDeactivatedAfterEdit()) view.SetOrbitalCutoff(cutoff);
    ImGui::SetItemTooltip("Positive isosurface cutoff in atomic units. Press Enter to apply.");
    ImGui::PopID();
    ImGui::PopID();

    DrawControlLabel("Quality", inputX);
    const auto qualityName = [&](OrbitalGridQuality quality) {
        std::string label = QualityName(quality);
        if (chosenOrbital && view.IsOrbitalCached(*chosenOrbital, quality)) label += " (cached)";
        return label;
    };
    if (ImGui::BeginCombo("##Orbital grid quality", qualityName(view.OrbitalQuality()).c_str())) {
        for (const auto quality : qualityOptions) {
            const bool active = quality == view.OrbitalQuality();
            ImGui::PushID(static_cast<int>(quality));
            if (ImGui::Selectable(qualityName(quality).c_str(), active)) view.SetOrbitalQuality(quality);
            if (active) ImGui::SetItemDefaultFocus();
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }

    const bool cached = chosenOrbital && view.IsOrbitalCached(*chosenOrbital, view.OrbitalQuality());
    const std::string button = chosenOrbital ? "Render " + OrbitalName(orbitals[*chosenOrbital]) + "###RenderOrbital"
                                              : "Render###RenderOrbital";
    const float buttonWidth = ImGui::CalcTextSize(button.c_str(), nullptr, true).x + 2.0f * style.FramePadding.x;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, (ImGui::GetContentRegionAvail().x - buttonWidth) * 0.5f));
    ImGui::BeginDisabled(!chosenOrbital || cached);
    if (ImGui::Button(button.c_str(), {buttonWidth, 0.0f}) && !view.RenderSelectedOrbital())
        ImGui::OpenPopup("Could not render orbital");
    ImGui::EndDisabled();
    if (surface)
        ImGui::TextDisabled("Showing %s · %s", OrbitalName(orbitals[surface->index]).c_str(), QualityName(surface->quality));

    if (ImGui::BeginPopupModal("Could not render orbital", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("The orbital grid could not be generated.");
        if (ImGui::Button("Close")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}
