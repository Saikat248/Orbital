#include "main_menu.h"

#include "imgui.h"
#include "ImGuiFileDialog/ImGuiFileDialog.h"
#include "parser/MoleculeParser.h"
#include "viewport/OrbViewWindow.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace {
class OrbitalFileDialog : public IGFD::FileDialog {
public:
    OrbitalFileDialog() {
        const char* home = std::getenv("HOME");
        if (!home || !*home) home = std::getenv("USERPROFILE");
        if (home && *home) {
            AddPlacesGroup("Locations", 0, false, true);
            IGFD::FileStyle homeStyle;
            homeStyle.icon = ICON_FA_HOUSE;
            GetPlacesGroupPtr("Locations")->AddPlace("Home", home, false, homeStyle);
        }
    }
};

class OpenFileDialog : public OrbitalFileDialog {
protected:
    void m_SelectableItem(int, std::shared_ptr<IGFD::FileInfos> file, bool selected,
                          const char* format, ...) override {
        if (!file) return;

        auto& dialog = m_FileDialogInternal;
        auto& files = dialog.fileManager;
        std::va_list args;
        va_start(args, format);
        std::vsnprintf(files.variadicBuffer, sizeof(files.variadicBuffer), format, args);
        va_end(args);

        if (!ImGui::Selectable(files.variadicBuffer, selected, ImGuiSelectableFlags_SpanAllColumns,
                               {-1.0f, 0.0f})) return;
        if (file->fileType.isDir()) {
            files.puPathClicked = files.SelectDirectory(file);
        } else {
            files.SelectFileName(dialog, file);
            dialog.isOk = true;
        }
    }
};

class ExportFolderDialog : public OrbitalFileDialog {
public:
    std::string BrowsedFolder() {
        return m_FileDialogInternal.fileManager.GetCurrentPath();
    }

protected:
    bool m_DrawFooter() override {
        const float startY = ImGui::GetCursorPosY();
        // File rows provide context. Only the explicit button accepts the browsed folder.
        m_FileDialogInternal.isOk = ImGui::Button("Use This Folder");
        ImGui::SameLine();
        const bool cancelled = ImGui::Button("Cancel") || m_FileDialogInternal.needToExitDialog;
        m_FileDialogInternal.footerHeight = ImGui::GetCursorPosY() - startY;
        return m_FileDialogInternal.isOk || cancelled;
    }
};

struct OpenMoleculeDialog {
    static constexpr const char* PickerKey = "orbital_open_molecule";
    static constexpr const char* OpenTitle = "Open Molecule";
    static constexpr const char* ErrorTitle = "Could not open molecule";
    OpenFileDialog picker;
    std::string pendingPath;
    std::string failedPath;
    bool opening = false;

    bool IsActive() const {
        return opening || picker.IsOpened(PickerKey) || !pendingPath.empty() || !failedPath.empty();
    }

    void Open(const std::string& currentPath) {
        std::error_code error;
        const auto folder = std::filesystem::absolute(currentPath, error).parent_path();
        IGFD::FileDialogConfig config;
        config.path = !error && std::filesystem::is_directory(folder, error) ? folder.string() : ".";
        config.flags = ImGuiFileDialogFlags_NoDialog | ImGuiFileDialogFlags_DontShowHiddenFiles |
                       ImGuiFileDialogFlags_CaseInsensitiveExtention | ImGuiFileDialogFlags_ReadOnlyFileNameField;
        picker.OpenDialog(PickerKey, OpenTitle, "Molecule files{.xyz,.out,.cube},.*", config);
        opening = true;
    }

    void Load(OrbViewWindow& view, const std::string& path) {
        if (!view.OpenMolecule(path)) failedPath = path;
    }

    void Draw(OrbViewWindow& view) {
        if (opening) {
            ImGui::OpenPopup(OpenTitle);
            opening = false;
        }
        if (picker.IsOpened(PickerKey)) {
            ImGui::SetNextWindowSize({660.0f, 420.0f}, ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSizeConstraints({380.0f, 260.0f}, {FLT_MAX, FLT_MAX});
            if (ImGui::BeginPopupModal(OpenTitle)) {
                if (picker.Display(PickerKey, ImGuiWindowFlags_None, {}, ImGui::GetContentRegionAvail())) {
                    if (picker.IsOk()) {
                        const auto file = picker.GetFilePathName(IGFD_ResultMode_KeepInputFile);
                        if (view.CanUndo()) pendingPath = file;
                        else Load(view, file);
                    }
                    picker.Close();
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }
        }
        if (!pendingPath.empty()) {
            ImGui::OpenPopup("Discard molecule edits?");
            if (ImGui::BeginPopupModal("Discard molecule edits?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                ImGui::TextUnformatted("Opening another file will discard edits to the current molecule.");
                if (ImGui::Button("Open file")) {
                    Load(view, pendingPath);
                    pendingPath.clear();
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel")) {
                    pendingPath.clear();
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }
        }
        if (!failedPath.empty()) {
            ImGui::OpenPopup(ErrorTitle);
            if (ImGui::BeginPopupModal(ErrorTitle, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 360.0f);
                ImGui::TextWrapped("Choose a readable XYZ, ORCA output, or Gaussian cube file.");
                ImGui::TextWrapped("%s", failedPath.c_str());
                ImGui::PopTextWrapPos();
                if (ImGui::Button("Close")) {
                    failedPath.clear();
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }
        }
    }
};

struct ExportDialog {
    static constexpr const char* PickerKey = "orbital_export_folder";
    SceneExportFormat format = SceneExportFormat::Png;
    std::array<char, 4096> path{};
    int pathRevision = 0;
    int longEdge = 3600;
    SceneExportSettings standardSettings;
    SceneExportSettings pymolSettings;
    bool open = false;
    std::string status;
    ExportFolderDialog picker;

    const char* Extension() const { return format == SceneExportFormat::Png ? ".png" : ".pdf"; }

    void ApplyFolder(const std::string& folder) {
        auto filename = std::filesystem::path(path.data()).filename();
        if (filename.empty() || filename == "." || filename == "..")
            filename = std::string("orbital-scene") + Extension();
        const auto destination = (std::filesystem::path(folder) / filename).string();
        if (destination.size() >= path.size()) {
            status = "The selected path is too long.";
            return;
        }
        std::snprintf(path.data(), path.size(), "%s", destination.c_str());
        // InputText owns an edit buffer while focused. Give external edits a fresh widget ID.
        ++pathRevision;
        status = "Folder selected: " + folder;
    }

    void Browse() {
        std::error_code error;
        auto folder = std::filesystem::path(path.data()).parent_path();
        if (folder.empty()) folder = ".";
        auto suggested = std::filesystem::absolute(folder, error);
        if (error || !std::filesystem::is_directory(suggested, error))
            suggested = std::filesystem::current_path(error);
        IGFD::FileDialogConfig config;
        config.path = error ? "." : suggested.string();
        config.flags = ImGuiFileDialogFlags_NoDialog | ImGuiFileDialogFlags_DontShowHiddenFiles;
        picker.OpenDialog(PickerKey, "Choose export folder", ".*", config);
        ImGui::OpenPopup("Choose export folder");
    }

    void Open(SceneExportFormat chosenFormat, const std::string& lastDirectory) {
        format = chosenFormat;
        const std::string filename = std::string("orbital-scene") + Extension();
        const auto suggested = (std::filesystem::path(lastDirectory) / filename).string();
        std::snprintf(path.data(), path.size(), "%s", suggested.size() < path.size() ? suggested.c_str() : filename.c_str());
        ++pathRevision;
        status.clear();
        open = true;
    }

    void Draw(OrbViewWindow& view) {
        if (open) {
            ImGui::OpenPopup("Export scene");
            open = false;
        }
        if (ImGui::IsPopupOpen("Export scene")) {
            const auto* viewport = ImGui::GetMainViewport();
            const ImVec2 corner{viewport->WorkPos.x + viewport->WorkSize.x - 16.0f, viewport->WorkPos.y + 64.0f};
            ImGui::SetNextWindowPos(corner, ImGuiCond_Appearing, {1.0f, 0.0f});
            ImGui::SetNextWindowSize({330.0f, 440.0f}, ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSizeConstraints({250.0f, 180.0f}, {FLT_MAX, FLT_MAX});
        }
        ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, ImVec4{0, 0, 0, 0});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {9.0f, 8.0f});
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {7.0f, 4.0f});
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {7.0f, 5.0f});
        const bool visible = ImGui::BeginPopupModal("Export scene");
        ImGui::PopStyleColor();
        if (!visible) {
            ImGui::PopStyleVar(3);
            view.SetExportPreview(std::nullopt);
            return;
        }

        const bool browsing = picker.IsOpened(PickerKey);
        ImGui::BeginDisabled(browsing);
        ImGui::TextUnformatted("Output path");
        const auto& style = ImGui::GetStyle();
        const float browseWidth = ImGui::CalcTextSize("Browse...").x + 2.0f * style.FramePadding.x;
        const float availableWidth = ImGui::GetContentRegionAvail().x;
        ImGui::SetNextItemWidth(std::max(1.0f, availableWidth - browseWidth - style.ItemSpacing.x));
        ImGui::PushID(pathRevision);
        if (ImGui::InputText("##outputPath", path.data(), path.size())) {
            status.clear();
        }
        if (path[0]) ImGui::SetItemTooltip("%s", path.data());
        ImGui::PopID();
        ImGui::SameLine();
        if (ImGui::Button("Browse...")) Browse();
        const float sliderWidth = std::clamp(availableWidth - 100.0f, 100.0f, 360.0f);
        ImGui::SetNextItemWidth(sliderWidth);
        ImGui::SliderInt("Render size", &longEdge, 600, 3600, "%d px", ImGuiSliderFlags_AlwaysClamp);
        const bool pymol = view.moleculeStyle == MoleculeStyle::PyMol;
        auto& settings = pymol ? pymolSettings : standardSettings;
        if (ImGui::CollapsingHeader("Appearance", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::PushItemWidth(sliderWidth);
            const bool hasLighting = view.displayType == OrbViewWindow::DisplayType::BallAndStick ||
                view.HasVisibleIsosurface();
            ImGui::BeginDisabled(!hasLighting);
            ImGui::SliderFloat("Shininess", &settings.shininess, 0.0f, 2.0f, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
            ImGui::SliderFloat("Brightness", &settings.brightness, 0.5f, 1.5f, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
            ImGui::SliderFloat("Contrast", &settings.contrast, 0.5f, 1.5f, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
            ImGui::SliderFloat("Fill light", &settings.fillLight, 0.0f, 2.0f, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
            ImGui::SliderAngle("Light angle", &settings.lightAngle, -180.0f, 180.0f, "%.0f deg", ImGuiSliderFlags_AlwaysClamp);
            ImGui::SliderFloat("Depth fade", &settings.depthFade, 0.0f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
            ImGui::SetItemTooltip("Fades distant geometry toward white.");
            ImGui::EndDisabled();
            if (!hasLighting) ImGui::TextDisabled("Lighting and depth fade apply to Ball and Stick and isosurfaces.");
            ImGui::SliderInt("Padding", &settings.paddingPercent, 0, 25, "%d%%", ImGuiSliderFlags_AlwaysClamp);
            ImGui::SetItemTooltip("The outline in the viewport marks the export crop.");
            ImGui::PopItemWidth();
            if (ImGui::Button("Reset appearance")) {
                settings = SceneExportSettings{};
            }
        }
        std::filesystem::path destination(path.data());
        if (!destination.empty() && destination.extension() != Extension()) destination += Extension();
        if (!status.empty()) ImGui::TextWrapped("%s", status.c_str());

        ImGui::BeginDisabled(destination.empty());
        if (ImGui::Button("Export")) {
            const bool saved = view.ExportScene(destination.string(), format, longEdge, settings);
            status = saved ? "Saved " + destination.string() : "Export failed. Check the output path and try again.";
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Close")) {
            ImGui::CloseCurrentPopup();
            view.SetExportPreview(std::nullopt);
        } else {
            view.SetExportPreview(settings);
        }
        ImGui::EndDisabled();
        if (picker.IsOpened(PickerKey)) {
            ImGui::SetNextWindowSize({660.0f, 420.0f}, ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSizeConstraints({380.0f, 260.0f}, {FLT_MAX, FLT_MAX});
            if (ImGui::BeginPopupModal("Choose export folder")) {
                if (picker.Display(PickerKey, ImGuiWindowFlags_None, {}, ImGui::GetContentRegionAvail())) {
                    if (picker.IsOk()) ApplyFolder(picker.BrowsedFolder());
                    picker.Close();
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }
        }
        ImGui::EndPopup();
        ImGui::PopStyleVar(3);
    }
};

void DrawRadiusMenu(OrbViewWindow& view) {
    if (!ImGui::BeginMenu("Atom and Bond Radius")) return;

    auto radii = view.GetMoleculeRadii();
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 10.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_GrabRounding, 9.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, 18.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {10.0f, 5.0f});
    ImGui::PushStyleColor(ImGuiCol_FrameBg, {0.14f, 0.19f, 0.25f, 1.0f});
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, {0.18f, 0.26f, 0.32f, 1.0f});
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, {0.15f, 0.28f, 0.32f, 1.0f});
    ImGui::PushStyleColor(ImGuiCol_SliderGrab, {0.24f, 0.68f, 0.59f, 1.0f});
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, {0.36f, 0.83f, 0.71f, 1.0f});
    ImGui::PushItemWidth(196.0f);

    ImGui::TextUnformatted("Atom radius");
    const bool atomChanged = ImGui::SliderFloat("##atomRadius", &radii.atomScale,
        MoleculeRadii::MinScale, MoleculeRadii::MaxScale, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
    ImGui::TextUnformatted("Bond radius");
    const bool bondChanged = ImGui::SliderFloat("##bondRadius", &radii.bondScale,
        MoleculeRadii::MinScale, MoleculeRadii::MaxScale, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
    float opacityPercent = view.GetAtomOpacity() * 100.0f;
    ImGui::TextUnformatted("Atom opacity");
    const bool opacityChanged = ImGui::SliderFloat("##atomOpacity", &opacityPercent, 0.0f, 100.0f,
        "%.0f%%", ImGuiSliderFlags_AlwaysClamp);

    ImGui::PopItemWidth();
    ImGui::PopStyleColor(5);
    ImGui::PopStyleVar(4);
    if (atomChanged || bondChanged) view.SetMoleculeRadii(radii);
    if (opacityChanged) view.SetAtomOpacity(opacityPercent / 100.0f);
    ImGui::EndMenu();
}

void DrawIsosurfaceMenu(OrbViewWindow& view) {
    const float maximum = view.IsosurfaceMaximum();
    if (!ImGui::BeginMenu("Isosurface", maximum > 0.0f)) return;

    auto appearance = view.GetIsosurfaceAppearance();
    const auto pickColor = [](const char* label, Color& color) {
        const Vector4 normalized = ColorNormalize(color);
        float rgb[] = {normalized.x, normalized.y, normalized.z};
        if (!ImGui::ColorEdit3(label, rgb, ImGuiColorEditFlags_NoInputs)) return false;
        color = ColorFromNormalized({rgb[0], rgb[1], rgb[2], 1.0f});
        return true;
    };
    const bool positiveChanged = pickColor("Positive phase", appearance.positive);
    const bool negativeChanged = pickColor("Negative phase", appearance.negative);

    ImGui::PushItemWidth(196.0f);
    float opacityPercent = appearance.opacity * 100.0f;
    const bool opacityChanged = ImGui::SliderFloat("Opacity", &opacityPercent, 0.0f, 100.0f,
        "%.0f%%", ImGuiSliderFlags_AlwaysClamp);
    if (positiveChanged || negativeChanged || opacityChanged) {
        appearance.opacity = opacityPercent / 100.0f;
        view.SetIsosurfaceAppearance(appearance);
    }

    float cutoff = view.IsosurfaceCutoff();
    if (ImGui::SliderFloat("Cutoff", &cutoff, maximum * 0.001f, maximum, "%.6g",
                          ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_NoRoundToFormat))
        view.SetIsosurfaceCutoff(cutoff);
    ImGui::SetItemTooltip("Surface levels are +cutoff and -cutoff in the cube's field units.");
    ImGui::PopItemWidth();
    ImGui::EndMenu();
}
}

bool DrawMenus(OrbViewWindow& view) {
    static ExportDialog exportDialog;
    static OpenMoleculeDialog openDialog;
    static bool showDebugLog = false;
    const auto& io = ImGui::GetIO();
    if (!io.WantTextInput && !view.IsExportPreviewActive() && !openDialog.IsActive()) {
        // ImGui maps the physical Command key to ImGuiMod_Ctrl on macOS.
        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_O, ImGuiInputFlags_RouteGlobal))
            openDialog.Open(view.CurrentFilePath());
        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Z, ImGuiInputFlags_RouteGlobal)) view.Undo();
        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_R, ImGuiInputFlags_RouteGlobal)) view.Redo();
    }

    bool exitRequested = false;
    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("Open...", io.ConfigMacOSXBehaviors ? "Cmd+O" : "Ctrl+O"))
            openDialog.Open(view.CurrentFilePath());
        ImGui::Separator();
        if (ImGui::BeginMenu("Export", view.CanExportScene())) {
            if (ImGui::MenuItem("PNG")) exportDialog.Open(SceneExportFormat::Png, view.LastExportDirectory());
            if (ImGui::MenuItem("PDF")) exportDialog.Open(SceneExportFormat::Pdf, view.LastExportDirectory());
            ImGui::EndMenu();
        }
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
        if (ImGui::MenuItem("Energy plot", nullptr,
                            view.CurrentAnalysisPanel() == OrbViewWindow::AnalysisPanel::EnergyConvergence)) {
            view.ToggleEnergyPlot();
        }
        if (ImGui::BeginMenu("Style")) {
            for (const auto style : {MoleculeStyle::Default, MoleculeStyle::VmdCpk, MoleculeStyle::PyMol}) {
                if (ImGui::MenuItem(MoleculeStyleName(style).data(), nullptr, view.moleculeStyle == style))
                    view.SetMoleculeStyle(style);
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Display")) {
            if (ImGui::MenuItem("Ball and Stick", nullptr,
                                view.displayType == OrbViewWindow::DisplayType::BallAndStick))
                view.SetDisplayType(OrbViewWindow::DisplayType::BallAndStick);
            if (ImGui::MenuItem("Wireframe", nullptr,
                                view.displayType == OrbViewWindow::DisplayType::Wireframe))
                view.SetDisplayType(OrbViewWindow::DisplayType::Wireframe);
            ImGui::EndMenu();
        }
        DrawRadiusMenu(view);
        DrawIsosurfaceMenu(view);
        if (ImGui::BeginMenu("Background")) {
            using Background = OrbViewWindow::Background;
            if (ImGui::MenuItem("White", nullptr, view.background == Background::White))
                view.SetBackground(Background::White);
            if (ImGui::MenuItem("Dark", nullptr, view.background == Background::Dark))
                view.SetBackground(Background::Dark);
            ImGui::EndMenu();
        }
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
    if (ImGui::BeginMenu("Help")) {
        ImGui::MenuItem("Debug Log", nullptr, &showDebugLog);
        ImGui::EndMenu();
    }
    openDialog.Draw(view);
    exportDialog.Draw(view);
    if (showDebugLog) {
        ImGui::SetNextWindowSize({360.0f, 140.0f}, ImGuiCond_FirstUseEver);
        if (ImGui::Begin("Debug Log", &showDebugLog)) {
            const auto filename = std::filesystem::path(view.CurrentFilePath()).filename().u8string();
            ImGui::TextWrapped("Filename: %s", filename.empty() ? "No file" :
                reinterpret_cast<const char*>(filename.c_str()));
            ImGui::Text("File type: %s", MoleculeFileTypeName(view.CurrentFileType()));
            if (view.CurrentFileType() == MoleculeFileType::OrcaOutput) {
                const auto& version = view.CurrentFileVersion();
                ImGui::Text("ORCA version: %s", version.empty() ? "Unavailable" : version.c_str());
            }
        }
        ImGui::End();
    }
    return exitRequested;
}
