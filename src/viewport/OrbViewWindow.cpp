#include "OrbViewWindow.h"

#include "MouseControl.h"
#include "core/MoleculeGeometry.h"
#include "rendering/BallAndStickRender.h"
#include "rendering/Geometry.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "raymath.h"
#include "rlgl.h"
#include "rlImGui.h"

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <limits>
#include <locale>
#include <utility>

OrbViewWindow::OrbViewWindow(ShaderAssets& sharedAssets) : assets(sharedAssets) {}

namespace {
void WriteAtomCoordinates(std::ostream& xyz, std::span<const Atom> atoms) {
    int labelWidth = 3;
    for (const Atom& atom : atoms) labelWidth = std::max(labelWidth, static_cast<int>(atom.type.size()));
    for (const Atom& atom : atoms) {
        xyz << std::left << std::setw(labelWidth) << atom.type << std::right
            << ' ' << std::setw(12) << atom.x << ' ' << std::setw(12) << atom.y
            << ' ' << std::setw(12) << atom.z << '\n';
    }
}

struct SavedViewSettings {
    MoleculeStyle moleculeStyle = MoleculeStyle::Default;
    int displayType = 0;
    OrbViewWindow::Background background = OrbViewWindow::Background::Dark;
    MoleculeRadii radii;
    float atomOpacity = 1.0f;
    std::string exportDirectory;
};

SavedViewSettings savedViewSettings;

void ReadViewSettingsInit(ImGuiContext*, ImGuiSettingsHandler* handler) {
    auto& settings = *static_cast<SavedViewSettings*>(handler->UserData);
    settings.moleculeStyle = MoleculeStyle::Default;
    settings.displayType = 0;
    settings.background = OrbViewWindow::Background::Dark;
    settings.radii = {};
    settings.atomOpacity = 1.0f;
    settings.exportDirectory.clear();
}

// Percent-escape characters that cannot appear literally in an ImGui settings line.
std::string EncodeExportDirectory(std::string_view path) {
    std::string encoded;
    for (const char ch : path) {
        if (ch == '%') encoded += "%25";
        else if (ch == '\n') encoded += "%0A";
        else if (ch == '\r') encoded += "%0D";
        else encoded += ch;
    }
    return encoded;
}

std::string DecodeExportDirectory(std::string_view path) {
    std::string decoded;
    while (!path.empty()) {
        const auto escape = path.substr(0, 3);
        if (escape == "%25" || escape == "%0A" || escape == "%0D") {
            decoded += escape == "%25" ? '%' : escape == "%0A" ? '\n' : '\r';
            path.remove_prefix(3);
        } else {
            decoded += path.front();
            path.remove_prefix(1);
        }
    }
    return decoded;
}

void* ReadViewSettingsOpen(ImGuiContext*, ImGuiSettingsHandler* handler, const char* name) {
    return std::strcmp(name, "View") == 0 ? handler->UserData : nullptr;
}

void ReadViewSettingsLine(ImGuiContext*, ImGuiSettingsHandler*, void* entry, const char* line) {
    auto& settings = *static_cast<SavedViewSettings*>(entry);
    if (std::strncmp(line, "MoleculeStyle=", 14) == 0) {
        const std::string_view value = line + 14;
        if (value == "PyMOL") settings.moleculeStyle = MoleculeStyle::PyMol;
        else if (value == "VmdCpk") settings.moleculeStyle = MoleculeStyle::VmdCpk;
        else settings.moleculeStyle = MoleculeStyle::Default;
    } else if (std::strncmp(line, "DisplayType=", 12) == 0) {
        settings.displayType = std::strcmp(line + 12, "Wireframe") == 0 ? 1 : 0;
    } else if (std::strncmp(line, "Background=", 11) == 0) {
        settings.background = std::strcmp(line + 11, "White") == 0
            ? OrbViewWindow::Background::White : OrbViewWindow::Background::Dark;
    } else if (std::strncmp(line, "BallAndStickRadii=", 18) == 0) {
        MoleculeRadii radii;
        if (std::sscanf(line + 18, "%f %f", &radii.atomScale, &radii.bondScale) == 2 &&
            std::isfinite(radii.atomScale) && std::isfinite(radii.bondScale)) {
            settings.radii.atomScale = std::clamp(radii.atomScale, radii.MinScale, radii.MaxScale);
            settings.radii.bondScale = std::clamp(radii.bondScale, radii.MinScale, radii.MaxScale);
        }
    } else if (std::strncmp(line, "AtomOpacity=", 12) == 0) {
        float opacity;
        if (std::sscanf(line + 12, "%f", &opacity) == 1 && std::isfinite(opacity))
            settings.atomOpacity = std::clamp(opacity, 0.0f, 1.0f);
    } else if (std::strncmp(line, "ExportDirectory=", 16) == 0) {
        settings.exportDirectory = DecodeExportDirectory(line + 16);
    }
}

void WriteViewSettings(ImGuiContext*, ImGuiSettingsHandler* handler, ImGuiTextBuffer* output) {
    const auto& settings = *static_cast<SavedViewSettings*>(handler->UserData);
    const char* style = settings.moleculeStyle == MoleculeStyle::VmdCpk
        ? "VmdCpk" : MoleculeStyleName(settings.moleculeStyle).data();
    output->appendf("[Orbital][View]\nMoleculeStyle=%s\nDisplayType=%s\nBackground=%s\n"
                    "BallAndStickRadii=%.2f %.2f\nAtomOpacity=%.2f\nExportDirectory=%s\n\n", style,
        settings.displayType == 1 ? "Wireframe" : "BallAndStick",
        settings.background == OrbViewWindow::Background::White ? "White" : "Dark",
        settings.radii.atomScale, settings.radii.bondScale, settings.atomOpacity,
        EncodeExportDirectory(settings.exportDirectory).c_str());
}

}

void OrbViewWindow::RegisterSettings() {
    if (ImGui::FindSettingsHandler("Orbital")) return;
    ImGuiSettingsHandler handler;
    handler.TypeName = "Orbital";
    handler.TypeHash = ImHashStr(handler.TypeName);
    handler.ReadInitFn = ReadViewSettingsInit;
    handler.ReadOpenFn = ReadViewSettingsOpen;
    handler.ReadLineFn = ReadViewSettingsLine;
    handler.WriteAllFn = WriteViewSettings;
    handler.UserData = &savedViewSettings;
    ImGui::AddSettingsHandler(&handler);
}

void OrbViewWindow::SetMoleculeStyle(MoleculeStyle style) {
    moleculeStyle = style;
    batchedMoleculeRenderer.Invalidate();
    savedViewSettings.moleculeStyle = style;
    ImGui::MarkIniSettingsDirty();
}

void OrbViewWindow::SetDisplayType(DisplayType type) {
    displayType = type;
    batchedMoleculeRenderer.Invalidate();
    savedViewSettings.displayType = type == DisplayType::Wireframe ? 1 : 0;
    ImGui::MarkIniSettingsDirty();
}

void OrbViewWindow::SetBackground(Background choice) {
    background = choice;
    savedViewSettings.background = choice;
    ImGui::MarkIniSettingsDirty();
}

void OrbViewWindow::SetMoleculeRadii(MoleculeRadii radii) {
    const bool changed = savedViewSettings.radii.atomScale != radii.atomScale ||
                         savedViewSettings.radii.bondScale != radii.bondScale;
    moleculeRadii = radii;
    batchedMoleculeRenderer.Invalidate();
    sceneDirty = true;
    if (changed) {
        savedViewSettings.radii = radii;
        ImGui::MarkIniSettingsDirty();
    }
}

void OrbViewWindow::SetAtomOpacity(float opacity) {
    atomOpacity = opacity;
    batchedMoleculeRenderer.Invalidate();
    sceneDirty = true;
    if (savedViewSettings.atomOpacity != opacity) {
        savedViewSettings.atomOpacity = opacity;
        ImGui::MarkIniSettingsDirty();
    }
}

const std::vector<Atom>& OrbViewWindow::CurrentAtoms() const {
    static const std::vector<Atom> empty;
    if (showingAnalysisGeometry) return analysis.Data().geometry->atoms;
    return currentFrame < 0 ? empty : trajectory.frames[currentFrame].atoms;
}

std::string OrbViewWindow::DisplayedCoordinatesXyz() const {
    const auto& atoms = DisplayedAtoms();
    if (atoms.empty()) return {};

    std::ostringstream xyz;
    xyz.imbue(std::locale::classic());
    xyz << atoms.size() << "\nXYZ coordinate from Orbital\n" << std::fixed << std::setprecision(5);
    WriteAtomCoordinates(xyz, atoms);
    return xyz.str();
}

std::string OrbViewWindow::SelectedCoordinatesXyz() const {
    if (!HasSelection()) return {};
    const auto atoms = selection.CopyAtoms(DisplayedAtoms(), CurrentBonds());
    if (atoms.empty()) return {};

    std::ostringstream xyz;
    xyz.imbue(std::locale::classic());
    xyz << atoms.size() << "\nOrbital selection\n" << std::setprecision(std::numeric_limits<float>::max_digits10);
    WriteAtomCoordinates(xyz, atoms);
    return xyz.str();
}

const std::vector<Atom>& OrbViewWindow::DisplayedAtoms() const {
    return IsVibrationAnimating() ? analysis.AnimatedAtoms() : CurrentAtoms();
}

const std::vector<Bond>& OrbViewWindow::CurrentBonds() const {
    if (showingAnalysisGeometry) return analysisBonds;
    const auto edited = editedBonds.find(currentFrame);
    return edited == editedBonds.end() ? inferredBonds : edited->second;
}

void OrbViewWindow::Isosurface::Load(const CubeGrid& grid, float preferredCutoff, Shader shader) {
    maximum = 0.0f;
    for (const float value : grid.values) maximum = std::max(maximum, std::abs(value));
    cutoff = preferredCutoff > 0.0f ? std::clamp(preferredCutoff, maximum * 0.001f, maximum * 0.8f)
                                    : maximum * 0.025f;
    mesh.Load(grid, cutoff, shader);
}

const OrbViewWindow::Isosurface& OrbViewWindow::CurrentIsosurface() const {
    return renderedOrbital ? orbitalSurfaces.at(*renderedOrbital) : cubeSurface;
}

void OrbViewWindow::SetIsosurfaceCutoff(float cutoff) {
    auto& surface = renderedOrbital ? orbitalSurfaces.at(*renderedOrbital) : cubeSurface;
    if (surface.maximum <= 0.0f || !std::isfinite(cutoff)) return;
    cutoff = std::clamp(cutoff, surface.maximum * 0.001f, surface.maximum);
    if (cutoff == surface.cutoff) return;
    if (renderedOrbital && !activeOrbitalGrid) {
        activeOrbitalGrid = SampleMolecularOrbital(analysis.Data().geometry->atoms, *analysis.Data().wavefunction,
                                                  renderedOrbital->index, renderedOrbital->quality);
    }
    const auto& grid = renderedOrbital ? activeOrbitalGrid : cubeGrid;
    if (!grid) return;
    surface.cutoff = cutoff;
    surface.mesh.Load(*grid, cutoff, assets.shinyShader);
    if (renderedOrbital) analysis.SetPreferredOrbitalCutoff(cutoff);
    sceneDirty = true;
    exportBoundsDirty = true;
}

void OrbViewWindow::SetIsosurfaceAppearance(const IsosurfaceAppearance& appearance) {
    isosurfaceAppearance = appearance;
    sceneDirty = true;
    exportBoundsDirty = true;
}

void OrbViewWindow::HideOrbitalSurface() {
    renderedOrbital.reset();
    activeOrbitalGrid.reset();
    sceneDirty = true;
    exportBoundsDirty = true;
}

void OrbViewWindow::LoadMolecule(ParsedMolecule molecule, std::string path) {
    batchedMoleculeRenderer.Invalidate();
    HideOrbitalSurface();
    orbitalSurfaces.clear();
    cubeSurface.mesh.Unload();
    nciSurface.Unload();
    nciSurfaceSettings = {};
    nciSurfaceEnabled = false;
    cubeSurface.maximum = cubeSurface.cutoff = 0.0f;
    cubeGrid = std::move(molecule.cube);
    if (cubeGrid) cubeSurface.Load(*cubeGrid, 0.0f, assets.shinyShader);
    filePath = std::move(path);
    fileType = molecule.type;
    fileVersion = std::move(molecule.version);
    currentFrame = -1;
    trajectory = std::move(molecule.trajectory);
    analysis.Load(std::move(molecule.analysis));
    showingAnalysisGeometry = false;
    analysisBonds.clear();
    editedBonds.clear();
    editHistory.clear();
    historyPosition = 0;
    ResetMeasurement();
    rotation = cubeSurface.mesh.IsLoaded()
        ? QuaternionFromEuler(30.0f * DEG2RAD, -20.0f * DEG2RAD, 0.0f)
        : QuaternionIdentity();
    targetRotation = rotation;
    isDragging = false;
    isPanning = false;
    lastRotationPosition.reset();
    SetFrame(static_cast<int>(trajectory.frames.size() - 1));

    float radius = 0.0f;
    for (const auto& atom : CurrentAtoms())
        radius = std::max(radius, Vector3Distance({atom.x, atom.y, atom.z}, com));
    Camera.target = com;
    const float initialDistance = std::max(6.0f, (radius + 0.8f) * 3.0f);
    Camera.position = Vector3Add(com, {0.0f, 0.0f, initialDistance});
    maxZoomDistance = std::max(50.0f, initialDistance * 3.0f);
}

void OrbViewWindow::SetFrame(int frame) {
    if (frame < 0 || static_cast<std::size_t>(frame) >= trajectory.frames.size() ||
        (frame == currentFrame && !showingAnalysisGeometry)) return;

    analysis.OnFrameChanged();
    if (renderedOrbital) HideOrbitalSurface();
    const bool resetMeasurement = showingAnalysisGeometry || CurrentAtoms().size() != trajectory.frames[frame].atoms.size();
    showingAnalysisGeometry = false;
    currentFrame = frame;
    RefreshGeometry(resetMeasurement);
}

void OrbViewWindow::RefreshGeometry(bool resetMeasurement) {
    batchedMoleculeRenderer.Invalidate();
    sceneDirty = true;
    exportBoundsDirty = true;
    const auto& atoms = CurrentAtoms();
    const auto center = CenterOfMolecule(atoms);
    com = {center.x, center.y, center.z};
    if (showingAnalysisGeometry) CalculateBonds(atoms, analysisBonds);
    else if (!editedBonds.contains(currentFrame)) CalculateBonds(atoms, inferredBonds);
    selection.Clear();
    selectionGesture.reset();
    lastMeasuredAtom.reset();
    if (resetMeasurement) ResetMeasurement();
}

void OrbViewWindow::ResetMeasurement() {
    batchedMoleculeRenderer.Invalidate();
    sceneDirty = true;
    measurement.Reset();
    lastMeasuredAtom.reset();
    pendingMeasurementClick.reset();
    pendingMeasurementDoubleClick = false;
}

void OrbViewWindow::DeleteSelection() {
    if (showingAnalysisGeometry || currentFrame < 0 || selection.Empty()) return;

    FrameEdit edit{currentFrame, CurrentAtoms(), CurrentBonds()};
    selection.DeleteFrom(edit.atoms, edit.bonds);
    editedBonds.try_emplace(currentFrame, inferredBonds);
    editHistory.resize(historyPosition);
    editHistory.push_back(std::move(edit));
    SwapFrameEdit(editHistory.back());
    ++historyPosition;
}

void OrbViewWindow::SwapFrameEdit(FrameEdit& edit) {
    StopVibrationAnimation();
    // Swapping retains the other side of the edit in the same history entry.
    trajectory.frames[edit.frame].atoms.swap(edit.atoms);
    editedBonds.at(edit.frame).swap(edit.bonds);
    selection.Clear();
    selectionGesture.reset();
    ResetMeasurement();
    SetFrame(edit.frame);
}

void OrbViewWindow::Undo() {
    if (!CanUndo()) return;
    SwapFrameEdit(editHistory[historyPosition - 1]);
    --historyPosition;
}

void OrbViewWindow::Redo() {
    if (!CanRedo()) return;
    SwapFrameEdit(editHistory[historyPosition]);
    ++historyPosition;
}

void OrbViewWindow::StepFrame(int offset) {
    SetFrame(currentFrame + offset);
}

void OrbViewWindow::ShowAnalysisGeometry() {
    if (!analysis.Data().geometry || showingAnalysisGeometry) return;
    currentFrame = static_cast<int>(trajectory.frames.size() - 1);
    showingAnalysisGeometry = true;
    RefreshGeometry(true);
}

void OrbViewWindow::SelectVibrationalMode(std::size_t index) {
    const bool wasPlaying = IsVibrationAnimating();
    if (analysis.SelectMode(index) && wasPlaying) sceneDirty = true;
}

void OrbViewWindow::StartVibrationAnimation() {
    if (!analysis.StartVibration()) return;
    ShowAnalysisGeometry();
    sceneDirty = true;
}

void OrbViewWindow::StopVibrationAnimation() {
    if (analysis.StopVibration()) sceneDirty = true;
}

void OrbViewWindow::ToggleSelection() {
    selectionMode = !selectionMode;
    measurementMode = false;
    ResetMeasurement();
    selectionGesture.reset();
    isDragging = false;
    isPanning = false;
}

void OrbViewWindow::ToggleRotation() {
	rotationMode = selectionMode || !rotationMode;
    selectionMode = false;
    selectionGesture.reset();
    isDragging = false;
    isPanning = false;
}

void OrbViewWindow::ToggleMeasurement() {
    measurementMode = !measurementMode;
    selectionMode = false;
    if (measurementMode) rotationMode = false;
    selectionGesture.reset();
    isDragging = false;
    isPanning = false;
    ResetMeasurement();
}

void OrbViewWindow::Setup() {
    Camera = Camera3D{{0.0f, 0.0f, 20.0f}, {}, {0.0f, 1.0f, 0.0f}, 45.0f, CAMERA_PERSPECTIVE};
    moleculeStyle = savedViewSettings.moleculeStyle;
    background = savedViewSettings.background;
    moleculeRadii = savedViewSettings.radii;
    atomOpacity = savedViewSettings.atomOpacity;
    displayType = savedViewSettings.displayType == 1 ? DisplayType::Wireframe : DisplayType::BallAndStick;
}

void OrbViewWindow::Shutdown() {
    if (font.texture.id && font.texture.id != GetFontDefault().texture.id) UnloadFont(font);
    HideOrbitalSurface();
    orbitalSurfaces.clear();
    cubeSurface.mesh.Unload();
    nciSurface.Unload();
    batchedMoleculeRenderer.Unload();
    ReleaseViewport();
}

void OrbViewWindow::ReleaseViewport() {
    if (ViewTexture.id) UnloadRenderTexture(ViewTexture);
    ViewTexture = {};
    Focused = false;
    isDragging = false;
    isPanning = false;
    targetRotation = rotation;
    lastRotationPosition.reset();
    selectionGesture.reset();
    pendingMeasurementClick.reset();
    pendingMeasurementDoubleClick = false;
#ifdef __EMSCRIPTEN__
    pinchZoom.reset();
    suppressTouchPointer = false;
#endif
}

void OrbViewWindow::Show() {
    const ImVec2 size = ImGui::GetContentRegionAvail();
    const int width = static_cast<int>(size.x);
    const int height = static_cast<int>(size.y);
    if (width <= 0 || height <= 0) return;
    constexpr int maxSupersampledEdge = 4096;
    const bool smoothBackground = background == Background::White || exportPreview.has_value();
    const int scale = smoothBackground && std::max(width, height) <= maxSupersampledEdge / 2 ? 2 : 1;
    if (viewWidth != width || viewHeight != height || requestedTextureScale != scale || !ViewTexture.id) {
        viewWidth = width;
        viewHeight = height;
        requestedTextureScale = scale;
        if (ViewTexture.id > 0) UnloadRenderTexture(ViewTexture);
        ViewTexture = LoadRenderTexture(width * scale, height * scale);
        if (scale == 2 && (!IsRenderTextureValid(ViewTexture) || !rlFramebufferComplete(ViewTexture.id))) {
            if (ViewTexture.id) UnloadRenderTexture(ViewTexture);
            ViewTexture = LoadRenderTexture(width, height);
        }
        if (ViewTexture.texture.id) SetTextureFilter(ViewTexture.texture, TEXTURE_FILTER_BILINEAR);
        sceneDirty = true;
        exportBoundsDirty = true;
    }

    Focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows);
    if (ViewTexture.texture.id == 0) return;

    const ImVec2 origin = ImGui::GetCursorScreenPos();
    viewOrigin = {origin.x, origin.y};
    rlImGuiImageRect(&ViewTexture.texture, width, height,
                     {0, 0, static_cast<float>(ViewTexture.texture.width), -static_cast<float>(ViewTexture.texture.height)});

    if (exportPreview) return;
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    char frameRate[32];
    std::snprintf(frameRate, sizeof(frameRate), "%d FPS", GetFPS());
    const ImVec2 rateSize = ImGui::CalcTextSize(frameRate);
    const float rateRight = origin.x + size.x - 14.0f;
    const float rateLeft = rateRight - rateSize.x - 16.0f;
    const float rateTop = origin.y + 14.0f;
    drawList->AddRectFilled({rateLeft, rateTop}, {rateRight, rateTop + rateSize.y + 10.0f},
                            IM_COL32(26, 34, 46, 235), 5.0f);
    drawList->AddText({rateLeft + 8.0f, rateTop + 5.0f}, IM_COL32(172, 186, 203, 255), frameRate);
}

void OrbViewWindow::DrawMeasurementReadout() const {
    const std::string readout = measurement.Readout(CurrentAtoms());
    if (readout.empty()) return;

    const ImVec2 textSize = ImGui::CalcTextSize(readout.c_str());
    const float right = viewOrigin.x + viewWidth - 14.0f;
    const float bottom = viewOrigin.y + viewHeight - 14.0f;
    const float left = right - textSize.x - 20.0f;
    const float top = bottom - textSize.y - 12.0f;
    auto* drawList = ImGui::GetWindowDrawList();
    drawList->AddRectFilled({left, top}, {right, bottom}, IM_COL32(26, 34, 46, 235), 5.0f);
    drawList->AddText({left + 10.0f, top + 6.0f}, ImGui::GetColorU32(ImGuiCol_Text), readout.c_str());
}

void OrbViewWindow::DrawLabels(const std::vector<Atom>& atoms, int width, int height, float scale, Color labelColor) {
    if (showLabels) {
        if (font.texture.id == 0) {
            if (const char* home = std::getenv("HOME")) {
                const std::string path = std::string(home) + "/.orbital/font/Inter-Bold.ttf";
                if (FileExists(path.c_str())) font = LoadFont(path.c_str());
            }
            if (font.texture.id == 0 || font.texture.id == GetFontDefault().texture.id) {
                const std::string path = std::string(GetApplicationDirectory()) + "Inter-Bold.ttf";
                font = LoadFont(path.c_str());
            }
            if (font.texture.id == 0) font = GetFontDefault();
        }
        for (size_t i = 0; i < atoms.size(); ++i) {
            const Atom& atom = atoms[i];
            Vector3 pos = { atom.x, atom.y + 0.4f, atom.z };
            Vector3 shifted = Vector3Subtract(pos, com);
            shifted = Vector3RotateByQuaternion(shifted, rotation);
            Vector3 rotatedPos = Vector3Add(shifted, com);

            Vector2 screenPos = GetWorldToScreenEx(rotatedPos, Camera, width, height);
            screenPos.y -= 10.0f * scale;

            std::string label = atom.type + std::to_string(i);
            DrawTextEx(font, label.c_str(), screenPos, 16.0f * scale, scale, labelColor);
        }
    }
}

void OrbViewWindow::ToggleAnalysisPanel(AnalysisPanel panel) {
    SetAnalysisPanel(analysis.Panel() == panel ? AnalysisPanel::None : panel);
}

void OrbViewWindow::SelectOrbital(std::size_t index) {
    if (analysis.SelectOrbital(index)) ShowCachedSelectedOrbital();
}

void OrbViewWindow::SetOrbitalQuality(OrbitalGridQuality quality) {
    analysis.SetOrbitalQuality(quality);
    ShowCachedSelectedOrbital();
}

float OrbViewWindow::OrbitalCutoff() const {
    const auto selected = SelectedOrbital();
    if (selected && renderedOrbital == RenderedOrbital{*selected, OrbitalQuality()})
        return IsosurfaceCutoff();
    return analysis.PreferredOrbitalCutoff();
}

void OrbViewWindow::SetOrbitalCutoff(float cutoff) {
    if (!(cutoff > 0.0f) || !std::isfinite(cutoff)) return;
    const auto selected = SelectedOrbital();
    if (selected && renderedOrbital == RenderedOrbital{*selected, OrbitalQuality()}) {
        SetIsosurfaceCutoff(cutoff);
    } else {
        analysis.SetPreferredOrbitalCutoff(cutoff);
    }
}

bool OrbViewWindow::IsOrbitalCached(std::size_t index, OrbitalGridQuality quality) const {
    return orbitalSurfaces.contains({index, quality});
}

void OrbViewWindow::ShowCachedSelectedOrbital() {
    const auto selected = SelectedOrbital();
    if (selected && IsOrbitalCached(*selected, OrbitalQuality())) RenderSelectedOrbital();
}

bool OrbViewWindow::RenderSelectedOrbital() {
    const auto selected = SelectedOrbital();
    const auto& data = analysis.Data();
    if (analysis.Panel() != AnalysisPanel::MolecularOrbitals || !selected ||
        !data.wavefunction || !data.geometry) return false;
    const RenderedOrbital selection{*selected, OrbitalQuality()};
    if (renderedOrbital == selection) return true;
    if (IsOrbitalCached(selection.index, selection.quality)) {
        activeOrbitalGrid.reset();
    } else {
        auto grid = SampleMolecularOrbital(data.geometry->atoms, *data.wavefunction, selection.index, selection.quality);
        if (!grid) return false;
        const auto entry = orbitalSurfaces.try_emplace(selection).first;
        entry->second.Load(*grid, analysis.PreferredOrbitalCutoff(), assets.shinyShader);
        if (!entry->second.mesh.IsLoaded()) {
            orbitalSurfaces.erase(entry);
            return false;
        }
        activeOrbitalGrid = std::move(grid);
    }
    ShowAnalysisGeometry();
    renderedOrbital = selection;
    sceneDirty = true;
    exportBoundsDirty = true;
    return true;
}

void OrbViewWindow::SetAnalysisPanel(AnalysisPanel panel) {
    const bool wasPlaying = IsVibrationAnimating();
    const auto previousPanel = analysis.Panel();
    if (!analysis.SetPanel(panel)) return;
    if (wasPlaying) sceneDirty = true;
    if (previousPanel == AnalysisPanel::CriticalPoints || panel == AnalysisPanel::CriticalPoints ||
        previousPanel == AnalysisPanel::Nci || panel == AnalysisPanel::Nci) {
        sceneDirty = true;
        exportBoundsDirty = true;
    }
    if (renderedOrbital) HideOrbitalSurface();
    if (analysis.PanelUsesAnalysisGeometry()) {
        ShowAnalysisGeometry();
        if (panel == AnalysisPanel::MolecularOrbitals) ShowCachedSelectedOrbital();
    } else if (showingAnalysisGeometry) {
        SetFrame(currentFrame);
    }
}

void OrbViewWindow::AdvanceNciSearch() {
    if (analysis.AdvanceNciSearch(cubeGrid ? &*cubeGrid : nullptr)) {
        nciSurface.Unload();
        if (nciSurfaceEnabled) RebuildNciSurface();
    }
}

bool OrbViewWindow::HasVisibleIsosurface() const {
    if (IsNciSurfaceActive()) return nciSurface.IsLoaded() && nciSurfaceSettings.opacity > 0;
    return CurrentIsosurface().mesh.IsLoaded() && isosurfaceAppearance.opacity > 0;
}

void OrbViewWindow::SetNciSurfaceEnabled(bool enabled) {
    if (nciSurfaceEnabled == enabled) return;
    nciSurfaceEnabled = enabled;
    if (enabled && !nciSurface.IsLoaded()) RebuildNciSurface();
    sceneDirty = true;
    exportBoundsDirty = true;
}

void OrbViewWindow::SetNciSurfaceSettings(NciSurfaceSettings settings) {
    if (!std::isfinite(settings.isovalue) || settings.isovalue <= 0 ||
        !std::isfinite(settings.opacity) || !std::isfinite(settings.colorMin) ||
        !std::isfinite(settings.colorMax) || settings.colorMax - settings.colorMin <= 1e-6f) return;
    settings.opacity = std::clamp(settings.opacity, 0.0f, 1.0f);
    if (settings == nciSurfaceSettings) return;
    const bool changedLevel = settings.isovalue != nciSurfaceSettings.isovalue;
    nciSurfaceSettings = settings;
    if (changedLevel) {
        nciSurface.Unload();
        if (nciSurfaceEnabled) RebuildNciSurface();
    }
    sceneDirty = true;
    exportBoundsDirty = true;
}

void OrbViewWindow::RebuildNciSurface() {
    const auto& result = analysis.NciResult();
    if (result)
        nciSurface.LoadMapped(result->rdgGrid, result->signedDensity,
                              nciSurfaceSettings.isovalue, assets.shinyShader);
    sceneDirty = true;
    exportBoundsDirty = true;
}

bool OrbViewWindow::AnalyzeCriticalPoints(bool confirmUnknownCube) {
    if (HasWavefunctionDensity()) {
        analysis.StartWavefunctionDensity();
        return true;
    }
    if (!cubeGrid || !analysis.AnalyzeDensity(*cubeGrid, confirmUnknownCube)) return false;
    sceneDirty = true;
    exportBoundsDirty = true;
    return true;
}

void OrbViewWindow::AdvanceCriticalPointSearch() {
    const bool pointsReady = analysis.AdvanceWavefunctionDensity();
    const bool pathsReady = analysis.AdvanceBondPathSearch(cubeGrid ? &*cubeGrid : nullptr);
    if (pointsReady || pathsReady) {
        sceneDirty = true;
        exportBoundsDirty = true;
    }
}

void OrbViewWindow::StartBondPathSearch() {
    analysis.StartBondPathSearch();
    SetBondPathsVisible(true);
}

void OrbViewWindow::SetBondPathsVisible(bool visible) {
    if (visible && analysis.CriticalPointFilter()) analysis.SetCriticalPointFilter(CriticalPointType::Bond);
    analysis.SetBondPathsVisible(visible);
    sceneDirty = true;
    exportBoundsDirty = true;
}

void OrbViewWindow::SelectCriticalPoint(std::size_t index) {
    analysis.SelectCriticalPoint(index);
    sceneDirty = true;
    exportBoundsDirty = true;
}

void OrbViewWindow::SetCriticalPointFilter(std::optional<CriticalPointType> type) {
    if (analysis.CriticalPointFilter() == type) return;
    analysis.SetCriticalPointFilter(type);
    sceneDirty = true;
    exportBoundsDirty = true;
}

Ray OrbViewWindow::MoleculeRay(Vector2 mousePos) const {
    Ray ray = GetScreenToWorldRayEx(mousePos, Camera, viewWidth, viewHeight);
    const Quaternion inverse = QuaternionInvert(rotation);
    ray.position = Vector3Add(com, Vector3RotateByQuaternion(Vector3Subtract(ray.position, com), inverse));
    ray.direction = Vector3RotateByQuaternion(ray.direction, inverse);
    return ray;
}

void OrbViewWindow::UpdateSelection(const BallAndStickRender& renderer, Vector2 mousePos, bool clicked) {
    constexpr auto button = ImGuiMouseButton_Left;
    const auto& io = ImGui::GetIO();
    if (clicked) {
        // ImGui normalizes Command to its Ctrl modifier on macOS.
        selectionGesture = SelectionGesture{mousePos, io.KeyCtrl, ImGui::IsMouseDoubleClicked(button)};
    }
    if (!selectionGesture) return;

    const bool released = ImGui::IsMouseReleased(button);
    if (!released && !ImGui::IsMouseDown(button)) {
        selectionGesture.reset();
        return;
    }
    if (!ImGui::IsMousePosValid()) {
        if (released) selectionGesture.reset();
        return;
    }

    auto& gesture = *selectionGesture;
    gesture.dragging = gesture.dragging ||
        Vector2DistanceSqr(mousePos, gesture.start) >= io.MouseDragThreshold * io.MouseDragThreshold;
    const int width = viewWidth;
    const int height = viewHeight;
    if (gesture.dragging) {
        const float x = std::clamp(mousePos.x, 0.0f, static_cast<float>(width));
        const float y = std::clamp(mousePos.y, 0.0f, static_cast<float>(height));
        const Rectangle area{std::min(gesture.start.x, x), std::min(gesture.start.y, y),
                             std::abs(gesture.start.x - x), std::abs(gesture.start.y - y)};
        if (released) {
            const Matrix aroundCenter = MatrixMultiply(
                MatrixMultiply(MatrixTranslate(-com.x, -com.y, -com.z), QuaternionToMatrix(rotation)),
                MatrixTranslate(com.x, com.y, com.z));
            const auto items = renderer.PickArea(area, Camera, width, height, aroundCenter, DisplayedAtoms(), CurrentBonds());
            selection.SelectArea(items, gesture.additive, CurrentAtoms().size(), CurrentBonds().size());
        } else {
            const ImVec2 topLeft{viewOrigin.x + area.x, viewOrigin.y + area.y};
            const ImVec2 bottomRight{topLeft.x + area.width, topLeft.y + area.height};
            auto* drawList = ImGui::GetWindowDrawList();
            drawList->AddRectFilled(topLeft, bottomRight, IM_COL32(55, 150, 255, 45));
            drawList->AddRect(topLeft, bottomRight, IM_COL32(90, 172, 255, 230));
        }
    } else if (released) {
        const auto item = renderer.Pick(MoleculeRay(gesture.start), DisplayedAtoms(), CurrentBonds());
        const bool connected = !gesture.additive && gesture.doubleClick && item == selection.ClickedItem();
        selection.Select(item, connected, gesture.additive, CurrentAtoms().size(), CurrentBonds());
    }
    if (released) {
        selectionGesture.reset();
        batchedMoleculeRenderer.Invalidate();
        sceneDirty = true;
    }
}

#ifdef __EMSCRIPTEN__
bool OrbViewWindow::UpdatePinchZoom(bool windowHovered) {
    const int touchCount = GetTouchPointCount();
    // Suppress the mouse events generated by the pinch until all fingers are lifted.
    const bool suppressPointer = touchCount >= 2 || suppressTouchPointer;
    suppressTouchPointer = suppressPointer && touchCount > 0;
    if (touchCount != 2) {
        pinchZoom.reset();
        return suppressPointer;
    }

    const Vector2 firstPosition = GetTouchPosition(0);
    const Vector2 secondPosition = GetTouchPosition(1);
    const auto [firstTouch, secondTouch] = std::minmax({GetTouchPointId(0), GetTouchPointId(1)});
    const float distance = Vector2Distance(firstPosition, secondPosition);
    if (!pinchZoom || pinchZoom->firstTouch != firstTouch || pinchZoom->secondTouch != secondTouch) {
        const Rectangle viewport{viewOrigin.x, viewOrigin.y, static_cast<float>(viewWidth), static_cast<float>(viewHeight)};
        const bool startedInView = windowHovered && CheckCollisionPointRec(firstPosition, viewport) &&
                                   CheckCollisionPointRec(secondPosition, viewport);
        pinchZoom = PinchZoom{firstTouch, secondTouch, distance, startedInView};
    } else {
        if (pinchZoom->startedInView && pinchZoom->distance >= 1.0f && distance >= 1.0f &&
            distance != pinchZoom->distance) {
            const float currentDistance = Vector3Distance(Camera.position, Camera.target);
            SetZoomDistance(Camera, currentDistance * pinchZoom->distance / distance, maxZoomDistance);
        }
        pinchZoom->distance = distance;
    }
    return suppressPointer;
}
#endif

void OrbViewWindow::Update() {
    if (ViewTexture.id == 0) return;
    const int width = viewWidth;
    const int height = viewHeight;
    const float aspect = static_cast<float>(width) / height;
    constexpr float baseFov = 45.0f;
    Camera.fovy = 2.0f * RAD2DEG * std::atan(std::tan(baseFov * DEG2RAD / 2.0f) / std::min(aspect, 1.0f));

    if (exportPreview) {
#ifdef __EMSCRIPTEN__
        pinchZoom.reset();
        suppressTouchPointer = GetTouchPointCount() >= 2 || (suppressTouchPointer && GetTouchPointCount() > 0);
#endif
        if (exportBoundsDirty) {
            RenderScene(ViewTexture, false, &*exportPreview, true);
            const Image capture = LoadImageFromTexture(ViewTexture.texture);
            exportContentBounds = SceneContentBounds(capture);
            if (capture.data) UnloadImage(capture);
            exportBoundsDirty = false;
            sceneDirty = true;
        }
        if (sceneDirty) {
            RenderScene(ViewTexture, false, &*exportPreview);
            sceneDirty = false;
        }
        DrawExportCropGuide();
        return;
    }

    if (analysis.AdvanceVibration(ImGui::GetIO().DeltaTime)) sceneDirty = true;
    const ImVec2 imguiMousePos = ImGui::GetMousePos();
    Vector2 mousePos = {imguiMousePos.x - viewOrigin.x, imguiMousePos.y - viewOrigin.y};
    bool mouseInWindow = mousePos.x >= 0 && mousePos.x < width && mousePos.y >= 0 && mousePos.y < height;
    bool windowHovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);
    const Quaternion previousRotation = rotation;
    const Vector3 previousPosition = Camera.position;
    bool suppressPointer = false;
    bool deferMeasurement = rotationMode;
#ifdef __EMSCRIPTEN__
    suppressPointer = UpdatePinchZoom(windowHovered);
    deferMeasurement = deferMeasurement || GetTouchPointCount() > 0;
    if (suppressPointer) {
        isPanning = false;
        selectionGesture.reset();
        pendingMeasurementClick.reset();
        pendingMeasurementDoubleClick = false;
    }
#endif
    const bool clicked = !suppressPointer && mouseInWindow && windowHovered &&
                         ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    MouseRotation(lastRotationPosition, mousePos, rotationMode && !selectionMode && !suppressPointer,
                  mouseInWindow && windowHovered, mouseInWindow, isDragging, targetRotation, rotation);
    if (!selectionMode && !suppressPointer) {
        MousePan(lastPanPosition, mousePos, rotationMode, isPanning, Focused, mouseInWindow, windowHovered,
                 Camera, static_cast<float>(height));
    }
    MouseZoom(mouseInWindow, Focused, windowHovered, Camera, maxZoomDistance);
    const bool cameraMoved = Vector4DistanceSqr(previousRotation, rotation) > 0.0f ||
                             Vector3DistanceSqr(previousPosition, Camera.position) > 0.0f;
    if (cameraMoved) {
        sceneDirty = true;
    }
    const BallAndStickRender pickingRenderer(assets.atomModel, assets.bondModel, assets.shinyShader,
                                            assets.locBaseColor, moleculeStyle, moleculeRadii);
    if (selectionMode && !suppressPointer) UpdateSelection(pickingRenderer, mousePos, clicked);
    bool deletePressed = ImGui::IsKeyPressed(ImGuiKey_Delete, false);
#if defined(__APPLE__)
    deletePressed = deletePressed || ImGui::IsKeyPressed(ImGuiKey_Backspace, false);
#endif
    if (selectionMode && !selectionGesture && deletePressed && !ImGui::GetIO().WantTextInput &&
        ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) {
        DeleteSelection();
    }

    auto addMeasurementAt = [&](Vector2 position, bool doubleClick) {
        const auto item = pickingRenderer.Pick(MoleculeRay(position), DisplayedAtoms(), {});
        if (item) {
            const bool restart = doubleClick && lastMeasuredAtom == item->index;
            measurement.AddAtom(item->index, restart);
            batchedMoleculeRenderer.Invalidate();
            sceneDirty = true;
            lastMeasuredAtom = item->index;
        } else {
            lastMeasuredAtom.reset();
        }
    };
    if (measurementMode && clicked) {
        if (deferMeasurement) {
            pendingMeasurementClick = mousePos;
            pendingMeasurementDoubleClick = ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
        } else {
            addMeasurementAt(mousePos, ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left));
        }
    }
    if (pendingMeasurementClick) {
        const Vector2 delta{mousePos.x - pendingMeasurementClick->x, mousePos.y - pendingMeasurementClick->y};
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left) && Vector2Length(delta) > 4.0f) {
            pendingMeasurementClick.reset();
            pendingMeasurementDoubleClick = false;
        } else if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
            const Vector2 position = *pendingMeasurementClick;
            const bool doubleClick = pendingMeasurementDoubleClick;
            pendingMeasurementClick.reset();
            pendingMeasurementDoubleClick = false;
            addMeasurementAt(position, doubleClick);
        }
    }

    DrawMeasurementReadout();
    constexpr std::size_t motionDetailThreshold = 256;
    const bool motionDetail = displayType == DisplayType::BallAndStick &&
        CurrentAtoms().size() >= motionDetailThreshold && (cameraMoved || isDragging || isPanning || IsVibrationAnimating());
    // ImGui still updates each frame. Reuse the 3D texture while the scene is unchanged.
    if (!sceneDirty && renderedLabels == showLabels && renderedStyle == moleculeStyle &&
        renderedDisplayType == displayType && renderedMotionDetail == motionDetail &&
        renderedBackground == background) return;
    sceneDirty = false;
    renderedLabels = showLabels;
    renderedStyle = moleculeStyle;
    renderedDisplayType = displayType;
    renderedMotionDetail = motionDetail;
    renderedBackground = background;

    RenderScene(ViewTexture, motionDetail);
}

bool OrbViewWindow::CanExportScene() const {
    return ViewTexture.id != 0 && !CurrentAtoms().empty();
}

const std::string& OrbViewWindow::LastExportDirectory() const {
    return savedViewSettings.exportDirectory;
}

void OrbViewWindow::SetExportPreview(std::optional<SceneExportSettings> settings) {
    if (exportPreview == settings) return;
    if (settings.has_value() != exportPreview.has_value()) {
        exportBoundsDirty = true;
        isDragging = false;
        isPanning = false;
        lastRotationPosition.reset();
        targetRotation = rotation;
        selectionGesture.reset();
        pendingMeasurementClick.reset();
        pendingMeasurementDoubleClick = false;
    }
    if (!exportPreview || !settings || settings->shininess != exportPreview->shininess ||
        settings->brightness != exportPreview->brightness || settings->contrast != exportPreview->contrast ||
        settings->fillLight != exportPreview->fillLight || settings->lightAngle != exportPreview->lightAngle ||
        settings->depthFade != exportPreview->depthFade)
        sceneDirty = true;
    exportPreview = settings;
}

void OrbViewWindow::DrawExportCropGuide() {
    if (!exportContentBounds) return;
    const float scale = static_cast<float>(viewWidth) / ViewTexture.texture.width;
    const auto& content = *exportContentBounds;
    const Rectangle bounds{content.x * scale, content.y * scale, content.width * scale, content.height * scale};
    const float padding = std::max(bounds.width, bounds.height) * exportPreview->paddingPercent / 100.0f;
    const ImVec2 minimum{viewOrigin.x + bounds.x - padding, viewOrigin.y + bounds.y - padding};
    const ImVec2 maximum{minimum.x + bounds.width + 2.0f * padding,
                         minimum.y + bounds.height + 2.0f * padding};
    auto* drawList = ImGui::GetWindowDrawList();
    drawList->AddRect(minimum, maximum, IM_COL32(27, 127, 117, 190));
}

bool OrbViewWindow::ExportScene(const std::string& path, SceneExportFormat format, int longEdge,
                                const SceneExportSettings& settings) {
    if (!CanExportScene() || longEdge < 600 || longEdge > 3600) return false;
    const double scale = static_cast<double>(longEdge) / std::max(viewWidth, viewHeight);
    const int width = std::max(1, static_cast<int>(std::lround(viewWidth * scale)));
    const int height = std::max(1, static_cast<int>(std::lround(viewHeight * scale)));

    // Try twice the output resolution for antialiasing and fall back on smaller GPUs.
    for (const int samples : {2, 1}) {
        const auto target = LoadRenderTexture(width * samples, height * samples);
        if (IsRenderTextureValid(target) && rlFramebufferComplete(target.id)) {
            RenderScene(target, false, &settings, true);
            const Image capture = LoadImageFromTexture(target.texture);
            UnloadRenderTexture(target);
            if (capture.data) {
                const bool written = WriteSceneExport(capture, samples, path, format, settings.paddingPercent);
                UnloadImage(capture);
                if (written) {
                    std::error_code error;
                    const auto absolutePath = std::filesystem::absolute(path, error);
                    if (!error) {
                        savedViewSettings.exportDirectory = absolutePath.parent_path().string();
                        ImGui::MarkIniSettingsDirty();
                    }
                }
                return written;
            }
        } else if (target.id) {
            UnloadRenderTexture(target);
        }
    }
    return false;
}

void OrbViewWindow::RenderScene(RenderTexture2D target, bool motionDetail, const SceneExportSettings* exportSettings,
                                bool transparentExport) {
    const bool forExport = exportSettings != nullptr;
    const int width = target.texture.width;
    const int height = target.texture.height;
    const auto& atoms = forExport ? CurrentAtoms() : DisplayedAtoms();
    BeginTextureMode(target);
    const Color canvas = background == Background::White ? WHITE : Color{15, 20, 30, 255};
    ClearBackground(transparentExport ? BLANK : forExport ? WHITE : canvas);
    const auto forward = Vector3Normalize(Vector3Subtract(Camera.target, Camera.position));
    const Vector3 localForward = Vector3RotateByQuaternion(forward, QuaternionInvert(rotation));
    const bool showNciSurface = IsNciSurfaceActive();
    const bool hasSurface = HasVisibleIsosurface();
    const auto& surface = showNciSurface ? nciSurface : CurrentIsosurface().mesh;
    auto appearance = isosurfaceAppearance;
    if (showNciSurface) appearance.opacity = nciSurfaceSettings.opacity;
    const bool translucent = atomOpacity > 0.0f && atomOpacity < 1.0f;
    const bool translucentSurface = hasSurface && appearance.opacity < 1.0f;
    const bool blend = translucent || forExport || translucentSurface;
    if (blend) {
        // Exports accumulate coverage in alpha. The viewport keeps its existing opaque alpha.
        rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA,
                                  transparentExport ? RL_ONE : RL_ZERO,
                                  transparentExport ? RL_ONE_MINUS_SRC_ALPHA : RL_ONE,
                                  RL_FUNC_ADD, RL_FUNC_ADD);
        BeginBlendMode(BLEND_CUSTOM_SEPARATE);
    }
    const bool showCriticalPoints = analysis.Panel() == AnalysisPanel::CriticalPoints;
    // Draw the curves before the 3D pass so molecule geometry covers overlapping pixels.
    if (showCriticalPoints) DrawBondPaths(width, height, forward);

    const bool shadedExport = forExport && (displayType == DisplayType::BallAndStick || hasSurface);
    Vector3 lightOffset{0.0f, -0.9f, 0.0f};
    if (shadedExport) {
        const Vector2 offset = Vector2Rotate({0.45f, -0.55f}, exportSettings->lightAngle);
        lightOffset = {offset.x, offset.y, 0.0f};
        assets.SetExportLighting({exportSettings->shininess, exportSettings->brightness,
                                  exportSettings->contrast, exportSettings->fillLight});
        float nearDepth = 0.0f;
        float farDepth = 1.0f;
        float strength = 0.0f;
        if (exportSettings->depthFade > 0.0f && (hasSurface || !atoms.empty())) {
            nearDepth = std::numeric_limits<float>::infinity();
            farDepth = -nearDepth;
            const float centerDepth = Vector3DotProduct(Vector3Subtract(com, Camera.position), forward);
            for (const Atom& atom : atoms) {
                const auto offset = Vector3Subtract({atom.x, atom.y, atom.z}, com);
                const float depth = centerDepth + Vector3DotProduct(offset, localForward);
                nearDepth = std::min(nearDepth, depth);
                farDepth = std::max(farDepth, depth);
            }
            if (hasSurface) {
                const float originDepth = centerDepth - Vector3DotProduct(com, localForward);
                surface.ExpandDepthRange(localForward, originDepth, nearDepth, farDepth);
            }
            const float span = farDepth - nearDepth;
            strength = exportSettings->depthFade * std::min(span, 1.0f);
            nearDepth += 0.12f * span;
            farDepth = std::max(farDepth, nearDepth + 0.5f);
        }
        assets.SetExportDepth(forward, nearDepth, farDepth, strength);
    }
    const auto lightDir = Vector3Normalize(Vector3Add(forward, lightOffset));
    assets.SetViewPos(Camera.position);
    assets.SetLightDir(lightDir);
    using Lighting = ShaderAssets::LightingMode;
    const auto moleculeLighting = moleculeStyle == MoleculeStyle::PyMol
        ? Lighting::Illustration : Lighting::Publication;
    if (shadedExport) assets.SetLightingMode(moleculeLighting);
    BeginMode3D(Camera);

    const Matrix transform = QuaternionToMatrix(rotation);
    rlPushMatrix();
    rlTranslatef(com.x, com.y, com.z);
    rlMultMatrixf(MatrixToFloat(transform));
    rlTranslatef(-com.x, -com.y, -com.z);

    const MoleculeSelection emptySelection;
    const auto& visibleSelection = forExport ? emptySelection : selection;
    const auto measuredAtoms = forExport ? std::span<const std::size_t>{} : measurement.SelectedAtoms();
    const auto drawSurface = [&] {
        // The molecule's illustration style adds ink contours that obscure smooth orbital shading.
        if (shadedExport) assets.SetLightingMode(Lighting::Publication);
        surface.Draw(assets, appearance, showNciSurface
            ? std::optional<Vector2>{{nciSurfaceSettings.colorMin, nciSurfaceSettings.colorMax}} : std::nullopt);
        if (shadedExport) assets.SetLightingMode(moleculeLighting);
    };
    if (hasSurface && !translucentSurface) drawSurface();
    if (displayType == DisplayType::BallAndStick) {
        const Model& sphere = motionDetail ? assets.motionAtomModel
            : (forExport || background == Background::White) ? assets.DetailedSphere() : assets.atomModel;
        const bool canUseBatchedMotionView = motionDetail && !forExport && !IsVibrationAnimating() &&
            atomOpacity >= 1.0f && atoms.size() >= 5000;
        if (!canUseBatchedMotionView || !batchedMoleculeRenderer.Draw(
                atoms, CurrentBonds(), visibleSelection, measuredAtoms, moleculeStyle, moleculeRadii,
                Camera, Vector3Normalize(Vector3Add(forward, lightOffset)))) {
            const BallAndStickRender renderer(sphere, assets.bondModel, assets.shinyShader,
                                              assets.locBaseColor, moleculeStyle, moleculeRadii);
            renderer.Draw(atoms, CurrentBonds(), visibleSelection, measuredAtoms, atomOpacity, localForward);
        }
    } else {
        WireframeRenderer{}.Draw(atoms, CurrentBonds(), visibleSelection, measuredAtoms, moleculeStyle,
                                 moleculeRadii, atomOpacity);
    }
    if (translucentSurface) drawSurface();
    if (!forExport) DrawMeasurementGuides(atoms, measuredAtoms);
    rlPopMatrix();
    EndMode3D();
    if (shadedExport) assets.SetLightingMode(Lighting::Viewport);

    if (showCriticalPoints) DrawCriticalPointOverlay(width, height, forward);

    if (!forExport) DrawCoordinateAxes(assets, rotation, static_cast<float>(width) / height);
    const float labelScale = static_cast<float>(height) / viewHeight;
    DrawLabels(atoms, width, height, labelScale, forExport || background == Background::White ? BLACK : WHITE);
    if (blend) EndBlendMode();
    EndTextureMode();
}

std::optional<Vector2> OrbViewWindow::ProjectAnalysisPoint(Position3 position, int width, int height,
                                                          Vector3 forward) const {
    const Vector3 offset = Vector3RotateByQuaternion(
        Vector3Subtract({position.x, position.y, position.z}, com), rotation);
    const Vector3 world = Vector3Add(com, offset);
    if (Vector3DotProduct(Vector3Subtract(world, Camera.position), forward) <= 0) return std::nullopt;
    return GetWorldToScreenEx(world, Camera, width, height);
}

void OrbViewWindow::DrawBondPaths(int width, int height, Vector3 forward) const {
    const auto filter = analysis.CriticalPointFilter();
    const auto& paths = analysis.BondPaths();
    if (!analysis.BondPathsVisible() || (filter && filter != CriticalPointType::Bond) || !paths) return;
    const float scale = static_cast<float>(height) / viewHeight;
    for (const auto& path : *paths) {
        const bool selected = analysis.SelectedCriticalPoint() == path.saddle;
        const Color color = selected ? YELLOW : ORANGE;
        const float thickness = (selected ? 3.0f : 2.0f) * scale;
        std::optional<Vector2> previous;
        for (const auto& position : path.positions) {
            const auto current = ProjectAnalysisPoint(position, width, height, forward);
            if (previous && current) DrawLineEx(*previous, *current, thickness, color);
            previous = current;
        }
    }
}

void OrbViewWindow::DrawCriticalPointOverlay(int width, int height, Vector3 forward) const {
    const auto& points = analysis.DensityCriticalPoints();
    if (!points) return;
    const auto filter = analysis.CriticalPointFilter();
    const float scale = static_cast<float>(height) / viewHeight;
    constexpr std::array colors{SKYBLUE, RED, GOLD, PURPLE};
    for (std::size_t i = 0; i < points->size(); ++i) {
        const auto& point = (*points)[i];
        if (filter && point.type != *filter) continue;
        if (const auto marker = ProjectAnalysisPoint(point.position, width, height, forward)) {
            const bool selected = analysis.SelectedCriticalPoint() == i;
            DrawCircleV(*marker, (selected ? 8.0f : 5.0f) * scale, BLACK);
            DrawCircleV(*marker, (selected ? 6.0f : 4.0f) * scale, colors[static_cast<int>(point.type)]);
        }
    }
}
