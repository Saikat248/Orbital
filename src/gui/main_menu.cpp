#include "main_menu.h"

#include "MoleculeTabs.h"
#include "core/OptimizationInput.h"
#include "imgui.h"
#include "parser/MoleculeParser.h"
#include "raylib.h"
#include "viewport/OrbViewWindow.h"

#ifdef ORBITAL_HAS_SFTP
#include "RemoteMoleculePanel.h"
#endif

#include <algorithm>
#include <array>
#include <cfloat>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#include "ImGuiFileDialog/ImGuiFileDialog.h"
#endif

namespace {
#ifdef __EMSCRIPTEN__
struct BrowserMoleculeSelection {
    std::string path;
    bool staged;
};

std::vector<BrowserMoleculeSelection> browserMoleculeSelections;
bool browserUndoAllowed = false;
bool browserUndoRequested = false;
MoleculeTabs* browserClipboardTabs = nullptr;
std::optional<std::string> browserPastedCoordinates;
bool browserDeckEditorActive = false;
std::string browserPastedDeckText;
std::string browserClipboardError;

EM_JS(void, WriteBrowserMoleculeClipboard, (const char* text), {
    const xyz = UTF8ToString(text);
    if (!navigator.clipboard?.writeText) {
        _OrbitalBrowserClipboardFailed(0);
        return;
    }
    navigator.clipboard.writeText(xyz).catch(() => _OrbitalBrowserClipboardFailed(0));
});

EM_JS(void, InstallBrowserClipboardHandlers, (), {
    function handlesClipboardEvent(event) {
        return !event.defaultPrevented && event.clipboardData &&
            !(event.target instanceof HTMLElement &&
              (event.target.isContentEditable || event.target.closest('input, textarea, dialog[open]')));
    }

    function queuePaste(text, allowDeckEditor = false) {
        // Clipboard text can be larger than the WebAssembly stack.
        const size = lengthBytesUTF8(text) + 1;
        const buffer = _malloc(size);
        if (!buffer) {
            _OrbitalBrowserClipboardFailed(1);
            return false;
        }
        try {
            stringToUTF8(text, buffer, size);
            return _OrbitalBrowserPasteText(buffer, Number(allowDeckEditor)) !== 0;
        } finally {
            _free(buffer);
        }
    }

    window.addEventListener('copy', event => {
        if (!handlesClipboardEvent(event)) return;
        const xyz = _OrbitalBrowserCopyCoordinates();
        if (!xyz) return;
        event.clipboardData.setData('text/plain', UTF8ToString(xyz));
        event.preventDefault();
    });

    window.addEventListener('paste', event => {
        if (!handlesClipboardEvent(event) || !event.clipboardData.types.includes('text/plain')) return;
        if (queuePaste(event.clipboardData.getData('text/plain'), true)) event.preventDefault();
    });

    Module['readMoleculeClipboard'] = async () => {
        try {
            queuePaste(await navigator.clipboard.readText());
        } catch {
            _OrbitalBrowserClipboardFailed(1);
        }
    };
});

EM_JS(void, ReadBrowserMoleculeClipboard, (), {
    Module['readMoleculeClipboard']();
});

enum class BrowserExportState { Idle, Choosing, Ready, Writing, Saved, Downloaded, Cancelled, Failed };
BrowserExportState browserExportState = BrowserExportState::Idle;

EM_JS(void, ChooseBrowserExportDestination, (const char* filename, const char* mimeType, const char* extension), {
    Module['chooseExportDestination'](UTF8ToString(filename), UTF8ToString(mimeType), UTF8ToString(extension))
        .then(_OrbitalBrowserExportDestination)
        .catch(error => {
            console.error('Could not choose an export destination:', error);
            _OrbitalBrowserExportDestination(-1);
        });
});

EM_JS(void, SaveBrowserExport, (const char* path, const char* filename, const char* mimeType), {
    try {
        const bytes = FS.readFile(UTF8ToString(path));
        const blob = new Blob([bytes], {type: UTF8ToString(mimeType)});
        Module['saveExport'](UTF8ToString(filename), blob)
            .then(_OrbitalBrowserExportCompleted)
            .catch(error => {
                console.error('Could not save the export:', error);
                _OrbitalBrowserExportCompleted(0);
            });
    } catch (error) {
        console.error('Could not read the export:', error);
        _OrbitalBrowserExportCompleted(0);
    }
});

EM_JS(void, DebugBrowserMoleculeLoaded, (const char* path, int loaded), {
    Module['debugMoleculeImport']?.('application load', UTF8ToString(path), loaded === 1);
});

EM_JS(void, OpenBrowserMoleculePicker, (), {
    Module['openMoleculePicker']();
});
#endif

#ifndef __EMSCRIPTEN__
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
                          const char* label, ...) override {
        if (!file) return;

        auto& dialog = m_FileDialogInternal;
        auto& files = dialog.fileManager;
        if (!ImGui::Selectable(label, selected, ImGuiSelectableFlags_SpanAllColumns)) return;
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

#endif

struct OpenMoleculeDialog {
    static constexpr const char* ErrorTitle = "Could not open molecule";
    std::vector<std::string> failedPaths;

#ifdef __EMSCRIPTEN__
    bool IsActive() const { return !failedPaths.empty(); }

    void LoadBrowserSelections(MoleculeTabs& tabs) {
        for (const auto& selection : browserMoleculeSelections) {
            if (!selection.staged) {
                DebugBrowserMoleculeLoaded(selection.path.c_str(), 0);
                failedPaths.push_back(selection.path);
                continue;
            }

            const std::filesystem::path path(selection.path);
            const auto displayName = path.filename().string();
            const bool loaded = tabs.Open(selection.path, displayName);
            DebugBrowserMoleculeLoaded(selection.path.c_str(), loaded ? 1 : 0);
            if (!loaded) failedPaths.push_back(displayName);
            std::error_code error;
            std::filesystem::remove(path, error);
            std::filesystem::remove(path.parent_path(), error);
        }
        browserMoleculeSelections.clear();
    }
#else
    static constexpr const char* PickerKey = "orbital_open_molecule";
    static constexpr const char* OpenTitle = "Open Molecule";
    OpenFileDialog picker;
    bool opening = false;

    bool IsActive() const {
        return opening || picker.IsOpened(PickerKey) || !failedPaths.empty();
    }

    void Open(const std::string& currentPath) {
        std::error_code error;
        const auto folder = std::filesystem::absolute(currentPath, error).parent_path();
        IGFD::FileDialogConfig config;
        config.path = !error && std::filesystem::is_directory(folder, error) ? folder.string() : ".";
        config.flags = ImGuiFileDialogFlags_NoDialog | ImGuiFileDialogFlags_DontShowHiddenFiles |
                       ImGuiFileDialogFlags_CaseInsensitiveExtention | ImGuiFileDialogFlags_ReadOnlyFileNameField;
        picker.OpenDialog(PickerKey, OpenTitle, "Molecule files{.xyz,.out,.cube,.cub},.*", config);
        opening = true;
    }
#endif

    void Load(MoleculeTabs& tabs, const std::string& path, const std::string& displayName = {}) {
        if (!tabs.Open(path)) failedPaths.push_back(displayName.empty() ? path : displayName);
    }

    void Draw([[maybe_unused]] MoleculeTabs& tabs) {
#ifndef __EMSCRIPTEN__
        if (opening) {
            ImGui::OpenPopup(OpenTitle);
            opening = false;
        }
        if (picker.IsOpened(PickerKey)) {
            ImGui::SetNextWindowSize({660.0f, 420.0f}, ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSizeConstraints({380.0f, 260.0f}, {FLT_MAX, FLT_MAX});
            if (ImGui::BeginPopupModal(OpenTitle)) {
                if (picker.Display(PickerKey, ImGuiWindowFlags_None, {}, ImGui::GetContentRegionAvail())) {
                    if (picker.IsOk())
                        Load(tabs, picker.GetFilePathName(IGFD_ResultMode_KeepInputFile));
                    picker.Close();
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }
        }
#endif
        if (!failedPaths.empty()) {
            ImGui::OpenPopup(ErrorTitle);
            if (ImGui::BeginPopupModal(ErrorTitle, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 360.0f);
                ImGui::TextWrapped("Choose a readable XYZ, ORCA output, Q-Chem output, or Gaussian cube file.");
                for (const auto& path : failedPaths) ImGui::TextWrapped("%s", path.c_str());
                ImGui::PopTextWrapPos();
                if (ImGui::Button("Close")) {
                    failedPaths.clear();
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }
        }
    }
};

OpenMoleculeDialog& MoleculePicker() {
    static OpenMoleculeDialog picker;
    return picker;
}

void CopyTextToClipboard(const char* text) {
#ifdef __EMSCRIPTEN__
    WriteBrowserMoleculeClipboard(text);
#else
    ImGui::SetClipboardText(text);
#endif
}

void CopyMoleculeSelection(const OrbViewWindow& view) {
    const auto xyz = view.SelectedCoordinatesXyz();
    if (!xyz.empty()) CopyTextToClipboard(xyz.c_str());
}

struct OptimizationInputWindow {
    bool open = false;
    bool templateAvailable = false;
    OptimizationProgram program = OptimizationProgram::Orca;
    std::string source;
    std::string input;
    int editorRevision = 0;

    static int EditText(ImGuiInputTextCallbackData* data) {
        if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
            auto& text = *static_cast<std::string*>(data->UserData);
            text.resize(data->BufTextLen);
            data->Buf = text.data();
            return 0;
        }
#ifdef __EMSCRIPTEN__
        if (!browserPastedDeckText.empty()) {
            // The browser delivers clipboard text through its paste event.
            auto pasted = std::exchange(browserPastedDeckText, {});
            std::erase(pasted, '\r');
            const auto [start, end] = std::minmax(data->SelectionStart, data->SelectionEnd);
            const int insertionPoint = start == end ? data->CursorPos : start;
            if (start < end) data->DeleteChars(start, end - start);
            data->InsertChars(insertionPoint, pasted.data(), pasted.data() + pasted.size());
        }
#endif
        return 0;
    }

    void Open(OptimizationProgram chosenProgram, const MoleculeFrame& frame, int frameIndex,
              const std::string& filePath) {
        program = chosenProgram;
        auto filename = std::filesystem::path(filePath).filename().u8string();
        source.assign(filename.begin(), filename.end());
        if (!source.empty()) source += " · ";
        source += "Frame " + std::to_string(frameIndex + 1);
        input = BuildOptimizationInput(program, frame.atoms, 0, 1);
        templateAvailable = !input.empty();
        ++editorRevision;
        open = true;
    }

    void Draw() {
#ifdef __EMSCRIPTEN__
        browserDeckEditorActive = false;
#endif
        if (!open) return;
        const char* title = program == OptimizationProgram::Orca
            ? "ORCA optimization input###optimization-input"
            : "Q-Chem optimization input###optimization-input";
        ImGui::SetNextWindowSize({530.0f, 400.0f}, ImGuiCond_FirstUseEver);
        if (ImGui::Begin(title, &open)) {
            ImGui::TextUnformatted(source.c_str());
            ImGui::BeginDisabled(input.empty());
            if (ImGui::Button("Copy input")) CopyTextToClipboard(input.c_str());
            ImGui::EndDisabled();
            if (!templateAvailable && input.empty()) {
                ImGui::TextWrapped("Could not generate input from this frame. Check its atom labels and coordinates.");
            }

            ImGui::PushID(editorRevision);
            // rlImGui loads the built-in monospace font before Orbital loads Inter.
            ImGui::PushFont(ImGui::GetIO().Fonts->Fonts[0]);
            ImGuiInputTextFlags flags = ImGuiInputTextFlags_CallbackResize;
#ifdef __EMSCRIPTEN__
            if (!browserPastedDeckText.empty()) flags |= ImGuiInputTextFlags_CallbackAlways;
            auto& platform = ImGui::GetPlatformIO();
            const auto getClipboard = platform.Platform_GetClipboardTextFn;
            const auto setClipboard = platform.Platform_SetClipboardTextFn;
            platform.Platform_GetClipboardTextFn = [](ImGuiContext*) -> const char* { return nullptr; };
            platform.Platform_SetClipboardTextFn = [](ImGuiContext*, const char* text) { CopyTextToClipboard(text); };
#endif
            ImGui::InputTextMultiline("##input-deck", input.data(), input.capacity() + 1,
                                      ImGui::GetContentRegionAvail(), flags, EditText, &input);
#ifdef __EMSCRIPTEN__
            platform.Platform_GetClipboardTextFn = getClipboard;
            platform.Platform_SetClipboardTextFn = setClipboard;
            browserDeckEditorActive = open && ImGui::IsItemActive();
#endif
            ImGui::PopFont();
            ImGui::PopID();
        }
        ImGui::End();
#ifdef __EMSCRIPTEN__
        if (!browserDeckEditorActive) browserPastedDeckText.clear();
#endif
    }
};

struct ExportDialog {
    SceneExportFormat format = SceneExportFormat::Png;
    std::array<char, 4096> path{};
    int pathRevision = 0;
    int longEdge = 3600;
    SceneExportSettings standardSettings;
    SceneExportSettings pymolSettings;
    bool open = false;
    std::string status;
#ifdef __EMSCRIPTEN__
    std::string exportFilename;
#else
    static constexpr const char* PickerKey = "orbital_export_folder";
    ExportFolderDialog picker;
#endif

    const char* Extension() const { return format == SceneExportFormat::Png ? ".png" : ".pdf"; }

#ifdef __EMSCRIPTEN__
    const char* MimeType() const { return format == SceneExportFormat::Png ? "image/png" : "application/pdf"; }

    void UpdateBrowserExport(OrbViewWindow& view, const SceneExportSettings& settings) {
        switch (browserExportState) {
            case BrowserExportState::Ready: {
                const std::string temporaryPath = std::string("/tmp/orbital-export") + Extension();
                browserExportState = BrowserExportState::Writing;
                if (view.ExportScene(temporaryPath, format, longEdge, settings)) {
                    SaveBrowserExport(temporaryPath.c_str(), exportFilename.c_str(), MimeType());
                } else {
                    browserExportState = BrowserExportState::Failed;
                }
                std::error_code error;
                std::filesystem::remove(temporaryPath, error);
                return;
            }
            case BrowserExportState::Saved: status = "Export saved."; break;
            case BrowserExportState::Downloaded: status = "Download requested."; break;
            case BrowserExportState::Cancelled: status = "Save canceled."; break;
            case BrowserExportState::Failed: status = "Could not export the scene."; break;
            default: return;
        }
        browserExportState = BrowserExportState::Idle;
    }
#else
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
#endif

    void Open(SceneExportFormat chosenFormat, [[maybe_unused]] const std::string& lastDirectory) {
        format = chosenFormat;
        const std::string filename = std::string("orbital-scene") + Extension();
#ifdef __EMSCRIPTEN__
        const auto& suggested = filename;
#else
        const auto suggested = (std::filesystem::path(lastDirectory) / filename).string();
#endif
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

#ifdef __EMSCRIPTEN__
        const bool browsing = browserExportState == BrowserExportState::Choosing ||
                              browserExportState == BrowserExportState::Ready ||
                              browserExportState == BrowserExportState::Writing;
        ImGui::BeginDisabled(browsing);
        ImGui::TextUnformatted("Filename");
        const float availableWidth = ImGui::GetContentRegionAvail().x;
        ImGui::SetNextItemWidth(availableWidth);
#else
        const bool browsing = picker.IsOpened(PickerKey);
        ImGui::BeginDisabled(browsing);
        ImGui::TextUnformatted("Output path");
        const auto& style = ImGui::GetStyle();
        const float browseWidth = ImGui::CalcTextSize("Browse...").x + 2.0f * style.FramePadding.x;
        const float availableWidth = ImGui::GetContentRegionAvail().x;
        ImGui::SetNextItemWidth(std::max(1.0f, availableWidth - browseWidth - style.ItemSpacing.x));
#endif
        ImGui::PushID(pathRevision);
        if (ImGui::InputText("##outputPath", path.data(), path.size())) {
            status.clear();
        }
        if (path[0]) ImGui::SetItemTooltip("%s", path.data());
        ImGui::PopID();
#ifndef __EMSCRIPTEN__
        ImGui::SameLine();
        if (ImGui::Button("Browse...")) Browse();
#endif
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
#ifdef __EMSCRIPTEN__
        destination = destination.filename();
        if (destination == "." || destination == "..") destination.clear();
        UpdateBrowserExport(view, settings);
#endif
        if (!destination.empty() && destination.extension() != Extension()) destination += Extension();
        if (!status.empty()) ImGui::TextWrapped("%s", status.c_str());

        ImGui::BeginDisabled(destination.empty());
        if (ImGui::Button("Export")) {
#ifdef __EMSCRIPTEN__
            exportFilename = destination.string();
            status.clear();
            browserExportState = BrowserExportState::Choosing;
            ChooseBrowserExportDestination(exportFilename.c_str(), MimeType(), Extension());
#else
            const bool saved = view.ExportScene(destination.string(), format, longEdge, settings);
            status = saved ? "Saved " + destination.string() : "Export failed. Check the output path and try again.";
#endif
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
#ifndef __EMSCRIPTEN__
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
#endif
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

#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE void OrbitalBrowserMoleculeSelected(const char* path, int staged) {
    if (path) browserMoleculeSelections.push_back({path, staged != 0});
}

extern "C" EMSCRIPTEN_KEEPALIVE int OrbitalBrowserRequestUndo() {
    if (!browserUndoAllowed) return 0;
    browserUndoRequested = true;
    return 1;
}

extern "C" EMSCRIPTEN_KEEPALIVE const char* OrbitalBrowserCopyCoordinates() {
    const auto* view = browserClipboardTabs ? browserClipboardTabs->Active() : nullptr;
    if (!view || !view->HasSelection()) return nullptr;
    static std::string xyz;
    xyz = view->SelectedCoordinatesXyz();
    return xyz.c_str();
}

extern "C" EMSCRIPTEN_KEEPALIVE int OrbitalBrowserPasteText(const char* text, int allowDeckEditor) {
    if (!text) return 0;
    if (allowDeckEditor && browserDeckEditorActive) {
        browserPastedDeckText = text;
        return 1;
    }
    if (!browserClipboardTabs) return 0;
    browserPastedCoordinates = text;
    return 1;
}

extern "C" EMSCRIPTEN_KEEPALIVE void OrbitalBrowserClipboardFailed(int reading) {
    browserClipboardError = reading ? "Could not read the clipboard. Try the paste shortcut."
                                    : "Could not write to the clipboard. Try the copy shortcut.";
}

extern "C" EMSCRIPTEN_KEEPALIVE void OrbitalBrowserExportDestination(int result) {
    if (result > 0) browserExportState = BrowserExportState::Ready;
    else browserExportState = result == 0 ? BrowserExportState::Cancelled : BrowserExportState::Failed;
}

extern "C" EMSCRIPTEN_KEEPALIVE void OrbitalBrowserExportCompleted(int result) {
    if (result == 2) browserExportState = BrowserExportState::Downloaded;
    else browserExportState = result == 1 ? BrowserExportState::Saved : BrowserExportState::Failed;
}
#endif

void OpenMoleculePicker([[maybe_unused]] const OrbViewWindow* view) {
    auto& picker = MoleculePicker();
    if (picker.IsActive()) return;
#ifdef __EMSCRIPTEN__
    OpenBrowserMoleculePicker();
#else
    picker.Open(view ? view->CurrentFilePath() : "");
#endif
}

bool DrawMenus(MoleculeTabs& tabs) {
    static ExportDialog exportDialog;
    static OptimizationInputWindow optimizationInput;
    auto& openDialog = MoleculePicker();
    static bool showDebugLog = false;
    static bool showCoordinates = false;
    static std::string clipboardError;
    const auto& io = ImGui::GetIO();
    auto* view = tabs.Active();
    const bool exporting = view && view->IsExportPreviewActive();
    const bool modalActive = exporting || tabs.IsClosingTab() || openDialog.IsActive() || !clipboardError.empty();
    const auto pasteCoordinates = [&](std::string xyz) {
        if (tabs.PasteXyz(std::move(xyz))) view = tabs.Active();
        else clipboardError = "The clipboard does not contain valid XYZ coordinates.";
    };
    const auto pasteFromMenu = [&] {
#ifdef __EMSCRIPTEN__
        ReadBrowserMoleculeClipboard();
#else
        const char* text = ImGui::GetClipboardText();
        pasteCoordinates(text ? text : "");
#endif
    };
#ifdef __EMSCRIPTEN__
    static const bool clipboardHandlersInstalled = (InstallBrowserClipboardHandlers(), true);
    (void)clipboardHandlersInstalled;
    if (std::exchange(browserUndoRequested, false) && view && !io.WantTextInput && !modalActive)
        view->Undo();
    if (!modalActive) {
        openDialog.LoadBrowserSelections(tabs);
        view = tabs.Active();
        if (browserPastedCoordinates && !io.WantTextInput) {
            auto xyz = std::exchange(browserPastedCoordinates, std::nullopt);
            pasteCoordinates(std::move(*xyz));
        }
        if (!browserClipboardError.empty()) clipboardError = std::exchange(browserClipboardError, {});
    }
#else
    if (IsFileDropped()) {
        const FilePathList files = LoadDroppedFiles();
        if (!modalActive && !openDialog.IsActive()) {
            for (unsigned int i = 0; i < files.count; ++i)
                openDialog.Load(tabs, files.paths[i]);
        }
        UnloadDroppedFiles(files);
        view = tabs.Active();
    }
#endif
    const bool shortcutsAllowed = !io.WantTextInput && !modalActive && !openDialog.IsActive() && clipboardError.empty();
    if (shortcutsAllowed) {
        // ImGui maps the physical Command key to ImGuiMod_Ctrl on macOS.
        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_O, ImGuiInputFlags_RouteGlobal))
            OpenMoleculePicker(view);
        if (view) {
#ifndef __EMSCRIPTEN__
            if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Z, ImGuiInputFlags_RouteGlobal)) view->Undo();
            if (view->HasSelection() && ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_C, ImGuiInputFlags_RouteGlobal))
                CopyMoleculeSelection(*view);
#endif
            if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_R, ImGuiInputFlags_RouteGlobal)) view->Redo();
        }
#ifndef __EMSCRIPTEN__
        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_V, ImGuiInputFlags_RouteGlobal))
            pasteFromMenu();
#endif
    }

    bool exitRequested = false;
    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("Open...", io.ConfigMacOSXBehaviors ? "Cmd+O" : "Ctrl+O"))
            OpenMoleculePicker(view);
#ifdef ORBITAL_HAS_SFTP
        if (ImGui::MenuItem("Open Remote by SFTP...", nullptr, IsRemoteMoleculePanelOpen(), !modalActive)) {
            ToggleRemoteMoleculePanel();
        }
#elif !defined(__EMSCRIPTEN__)
        ImGui::MenuItem("Open Remote by SFTP...", nullptr, false, false);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            ImGui::SetTooltip("Install the libssh development package and rebuild to enable SFTP.");
        }
#endif
        ImGui::Separator();
        if (ImGui::BeginMenu("Export", view && view->CanExportScene())) {
            if (ImGui::MenuItem("PNG")) exportDialog.Open(SceneExportFormat::Png, view->LastExportDirectory());
            if (ImGui::MenuItem("PDF")) exportDialog.Open(SceneExportFormat::Pdf, view->LastExportDirectory());
            ImGui::EndMenu();
        }
        exitRequested = ImGui::MenuItem("Exit");
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Edit")) {
        const char* undoShortcut = io.ConfigMacOSXBehaviors ? "Cmd+Z" : "Ctrl+Z";
        const char* redoShortcut = io.ConfigMacOSXBehaviors ? "Cmd+R" : "Ctrl+R";
        const char* copyShortcut = io.ConfigMacOSXBehaviors ? "Cmd+C" : "Ctrl+C";
        const char* pasteShortcut = io.ConfigMacOSXBehaviors ? "Cmd+V" : "Ctrl+V";
        if (ImGui::MenuItem("Undo", undoShortcut, false, view && view->CanUndo())) view->Undo();
        if (ImGui::MenuItem("Redo", redoShortcut, false, view && view->CanRedo())) view->Redo();
        ImGui::Separator();
        ImGui::MenuItem("Cut", nullptr, false, false);
        if (ImGui::MenuItem("Copy", copyShortcut, false, shortcutsAllowed && view && view->HasSelection()))
            CopyMoleculeSelection(*view);
        if (ImGui::MenuItem("Paste", pasteShortcut, false, shortcutsAllowed)) pasteFromMenu();
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("View", view != nullptr)) {
        ImGui::MenuItem("Atom labels", nullptr, &view->showLabels);
        if (ImGui::MenuItem("Trajectory", nullptr,
                            view->CurrentAnalysisPanel() == OrbViewWindow::AnalysisPanel::Trajectory)) {
            view->ToggleAnalysisPanel(AnalysisPanel::Trajectory);
        }
        if (ImGui::BeginMenu("Style")) {
            for (const auto style : {MoleculeStyle::Default, MoleculeStyle::VmdCpk, MoleculeStyle::PyMol}) {
                if (ImGui::MenuItem(MoleculeStyleName(style).data(), nullptr, view->moleculeStyle == style))
                    view->SetMoleculeStyle(style);
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Display")) {
            if (ImGui::MenuItem("Ball and Stick", nullptr,
                                view->displayType == OrbViewWindow::DisplayType::BallAndStick))
                view->SetDisplayType(OrbViewWindow::DisplayType::BallAndStick);
            if (ImGui::MenuItem("Wireframe", nullptr,
                                view->displayType == OrbViewWindow::DisplayType::Wireframe))
                view->SetDisplayType(OrbViewWindow::DisplayType::Wireframe);
            ImGui::EndMenu();
        }
        DrawRadiusMenu(*view);
        DrawIsosurfaceMenu(*view);
        if (ImGui::BeginMenu("Background")) {
            using Background = OrbViewWindow::Background;
            if (ImGui::MenuItem("White", nullptr, view->background == Background::White))
                view->SetBackground(Background::White);
            if (ImGui::MenuItem("Dark", nullptr, view->background == Background::Dark))
                view->SetBackground(Background::Dark);
            ImGui::EndMenu();
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Extension")) {
        if (ImGui::MenuItem("Coordinates...", nullptr, false, view != nullptr && !view->DisplayedCoordinatesXyz().empty()))
            showCoordinates = true;
        const int frameIndex = view ? view->CurrentFrame() : -1;
        const MoleculeFrame* frame = frameIndex >= 0 ? &view->TrajectoryFrames()[frameIndex] : nullptr;
        for (const auto program : {OptimizationProgram::QChem, OptimizationProgram::Orca}) {
            const char* name = program == OptimizationProgram::Orca ? "ORCA" : "Q-Chem";
            if (ImGui::BeginMenu(name, frame && !frame->atoms.empty())) {
                if (ImGui::MenuItem("Input"))
                    optimizationInput.Open(program, *frame, frameIndex, view->CurrentFilePath());
                ImGui::EndMenu();
            }
        }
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
    if (view) exportDialog.Draw(*view);
    openDialog.Draw(tabs);
    if (!clipboardError.empty()) {
        ImGui::OpenPopup("Clipboard");
        if (ImGui::BeginPopupModal("Clipboard", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted(clipboardError.c_str());
            if (ImGui::Button("Close")) {
                clipboardError.clear();
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }
    optimizationInput.Draw();
#ifdef ORBITAL_HAS_SFTP
    UpdateRemoteMoleculePanel(tabs, !tabs.IsClosingTab() && !openDialog.IsActive() &&
                              (!tabs.Active() || !tabs.Active()->IsExportPreviewActive()));
#endif
    view = tabs.Active();
#ifdef __EMSCRIPTEN__
    browserUndoAllowed = view && !io.WantTextInput && !view->IsExportPreviewActive() &&
                         !tabs.IsClosingTab() && !openDialog.IsActive();
    browserClipboardTabs = !io.WantTextInput && (!view || !view->IsExportPreviewActive()) &&
        !tabs.IsClosingTab() && !openDialog.IsActive() && clipboardError.empty() ? &tabs : nullptr;
#endif
    if (showDebugLog) {
        ImGui::SetNextWindowSize({360.0f, 140.0f}, ImGuiCond_FirstUseEver);
        if (ImGui::Begin("Debug Log", &showDebugLog)) {
            const auto filename = view ? std::filesystem::path(view->CurrentFilePath()).filename().u8string() : std::u8string{};
            ImGui::TextWrapped("Filename: %s", filename.empty() ? "No file" :
                reinterpret_cast<const char*>(filename.c_str()));
            ImGui::Text("File type: %s", MoleculeFileTypeName(view ? view->CurrentFileType() : MoleculeFileType::Unknown));
            if (view && (view->CurrentFileType() == MoleculeFileType::OrcaOutput ||
                         view->CurrentFileType() == MoleculeFileType::QchemOutput)) {
                const char* program = view->CurrentFileType() == MoleculeFileType::OrcaOutput ? "ORCA" : "Q-Chem";
                const auto& version = view->CurrentFileVersion();
                ImGui::Text("%s version: %s", program, version.empty() ? "Unavailable" : version.c_str());
            }
        }
        ImGui::End();
    }
    if (showCoordinates) {
        ImGui::SetNextWindowSize({440.0f, 420.0f}, ImGuiCond_FirstUseEver);
        if (ImGui::Begin("Molecular coordinates", &showCoordinates)) {
            view = tabs.Active();
            std::string xyz = view ? view->DisplayedCoordinatesXyz() : std::string{};
            ImGui::TextDisabled("XYZ format · coordinates in ångströms");
            if (ImGui::Button("Copy coordinates")) ImGui::SetClipboardText(xyz.c_str());
            ImGui::SameLine();
            const auto newlineCount = static_cast<std::size_t>(std::count(xyz.begin(), xyz.end(), '\n'));
            ImGui::TextDisabled("%zu atoms", !xyz.empty() && newlineCount >= 2 ? newlineCount - 2 : 0);
            ImGui::Separator();
            if (ImGui::BeginChild("##xyz-coordinates", ImGui::GetContentRegionAvail(), ImGuiChildFlags_Borders)) {
                if (view) {
                    ImGui::Text("%zu", view->VisibleAtoms().size());
                    const std::string filename = std::filesystem::path(view->CurrentFilePath()).filename().string();
                    ImGui::TextUnformatted(filename.empty() ? "Orbital coordinates" : filename.c_str());
                    const float rowHeight = ImGui::GetTextLineHeightWithSpacing();
                    const float regionWidth = ImGui::GetContentRegionAvail().x;
                    const float columnWidth = std::max(60.0f, (regionWidth - 130.0f) / 3.0f);
                    const float rightEdge = ImGui::GetCursorPosX() + regionWidth;
                    const float firstColumnX = rightEdge - columnWidth * 3.0f;
                    for (std::size_t i = 0; i < view->VisibleAtoms().size(); ++i) {
                        const Atom& atom = view->VisibleAtoms()[i];
                        const float rowY = ImGui::GetCursorPosY();
                        ImGui::TextUnformatted(atom.type.c_str());
                        const float values[] = {atom.x, atom.y, atom.z};
                        for (int column = 0; column < 3; ++column) {
                            const std::string value = TextFormat("%.5f", values[column]);
                            const float left = firstColumnX + columnWidth * column;
                            ImGui::SetCursorPos({left + columnWidth - ImGui::CalcTextSize(value.c_str()).x, rowY});
                            ImGui::TextUnformatted(value.c_str());
                        }
                        ImGui::SetCursorPosY(rowY + rowHeight);
                    }
                    ImGui::Dummy({regionWidth, 1.0f});
                }
            }
            ImGui::EndChild();
        }
        ImGui::End();
    }
    return exitRequested;
}
