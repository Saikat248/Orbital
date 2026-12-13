#include "OrbViewWindow.h"

#include "MouseControl.h"
#include "rendering/BallAndStickRender.h"
#include "rendering/Geometry.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "implot.h"
#include "raymath.h"
#include "rlgl.h"
#include "rlImGui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <limits>
#include <utility>

OrbViewWindow::OrbViewWindow(std::string filepath) : xyzPath(std::move(filepath)) {}

namespace {
struct SavedViewSettings {
    OrbViewWindow* view = nullptr;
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

void ApplyViewSettings(ImGuiContext*, ImGuiSettingsHandler* handler) {
    auto& settings = *static_cast<SavedViewSettings*>(handler->UserData);
    if (!settings.view) return;
    settings.view->moleculeStyle = settings.moleculeStyle;
    settings.view->background = settings.background;
    settings.view->SetMoleculeRadii(settings.radii);
    settings.view->SetAtomOpacity(settings.atomOpacity);
    settings.view->displayType = settings.displayType == 1 ? OrbViewWindow::DisplayType::Wireframe
                                                           : OrbViewWindow::DisplayType::BallAndStick;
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

void RegisterViewSettingsHandler() {
    if (ImGui::FindSettingsHandler("Orbital")) return;
    ImGuiSettingsHandler handler;
    handler.TypeName = "Orbital";
    handler.TypeHash = ImHashStr(handler.TypeName);
    handler.ReadInitFn = ReadViewSettingsInit;
    handler.ReadOpenFn = ReadViewSettingsOpen;
    handler.ReadLineFn = ReadViewSettingsLine;
    handler.ApplyAllFn = ApplyViewSettings;
    handler.WriteAllFn = WriteViewSettings;
    handler.UserData = &savedViewSettings;
    ImGui::AddSettingsHandler(&handler);
}
}

void OrbViewWindow::SetMoleculeStyle(MoleculeStyle style) {
    moleculeStyle = style;
    savedViewSettings.moleculeStyle = style;
    ImGui::MarkIniSettingsDirty();
}

void OrbViewWindow::SetDisplayType(DisplayType type) {
    displayType = type;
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
    sceneDirty = true;
    if (changed) {
        savedViewSettings.radii = radii;
        ImGui::MarkIniSettingsDirty();
    }
}

void OrbViewWindow::SetAtomOpacity(float opacity) {
    atomOpacity = opacity;
    sceneDirty = true;
    if (savedViewSettings.atomOpacity != opacity) {
        savedViewSettings.atomOpacity = opacity;
        ImGui::MarkIniSettingsDirty();
    }
}

const std::vector<Atom>& OrbViewWindow::CurrentAtoms() const {
    static const std::vector<Atom> empty;
    return currentFrame < 0 ? empty : trajectory.frames[currentFrame];
}

const std::vector<Bond>& OrbViewWindow::CurrentBonds() const {
    const auto edited = editedBonds.find(currentFrame);
    return edited == editedBonds.end() ? inferredBonds : edited->second;
}

void OrbViewWindow::SetupFromXYZ(const std::string& path) {
    trajectory = loadXYZTrajectory(path);
    if (trajectory.frames.empty()) {
        std::cerr << "Failed to load any atoms from " << path << '\n';
        return;
    }
    SetFrame(0);
}

void OrbViewWindow::SetFrame(int frame) {
    if (frame == currentFrame || frame < 0 || static_cast<std::size_t>(frame) >= trajectory.frames.size()) return;

    const auto previousAtomCount = CurrentAtoms().size();
    currentFrame = frame;
    sceneDirty = true;
    exportBoundsDirty = true;
    const auto& atoms = CurrentAtoms();
    const auto center = CenterOfMolecule(atoms);
    com = {center.x, center.y, center.z};
    if (!editedBonds.contains(currentFrame)) CalculateBonds(atoms, inferredBonds, 0.5f);
    selection.Clear();
    selectionGesture.reset();
    lastMeasuredAtom.reset();
    if (atoms.size() != previousAtomCount) ResetMeasurement();
}

void OrbViewWindow::ResetMeasurement() {
    sceneDirty = true;
    measurement.Reset();
    lastMeasuredAtom.reset();
    pendingMeasurementClick.reset();
    pendingMeasurementDoubleClick = false;
}

void OrbViewWindow::DeleteSelection() {
    if (currentFrame < 0 || selection.Empty()) return;

    FrameEdit edit{currentFrame, CurrentAtoms(), CurrentBonds()};
    selection.DeleteFrom(edit.atoms, edit.bonds);
    editedBonds.try_emplace(currentFrame, inferredBonds);
    editHistory.resize(historyPosition);
    editHistory.push_back(std::move(edit));
    SwapFrameEdit(editHistory.back());
    ++historyPosition;
}

void OrbViewWindow::SwapFrameEdit(FrameEdit& edit) {
    // Swapping retains the other side of the edit in the same history entry.
    trajectory.frames[edit.frame].swap(edit.atoms);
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
    RegisterViewSettingsHandler();
    savedViewSettings.view = this;
    Camera = Camera3D{{0.0f, 0.0f, 20.0f}, {}, {0.0f, 1.0f, 0.0f}, 45.0f, CAMERA_PERSPECTIVE};
    assets.LoadShaders();
    SetupFromXYZ(xyzPath);
}

void OrbViewWindow::Shutdown() {
    if (ImGui::GetIO().IniFilename) ImGui::SaveIniSettingsToDisk(ImGui::GetIO().IniFilename);
    savedViewSettings.view = nullptr;
    if (font.texture.id && font.texture.id != GetFontDefault().texture.id) UnloadFont(font);
    depthBlur.Unload();
    assets.Unload();
    UnloadRenderTexture(ViewTexture);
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

void OrbViewWindow::DrawLabels(int width, int height, float scale, Color labelColor) {
    const auto& atoms = CurrentAtoms();
    if (showLabels) {
        if (font.texture.id == 0) {
            if (const char* home = std::getenv("HOME")) {
                const std::string path = std::string(home) + "/.orbital/font/Inter-Bold.ttf";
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

void OrbViewWindow::DrawEnergyPlot() {
    if (!showEnergyPlot) return;
    if (!ImPlot::GetCurrentContext()) ImPlot::CreateContext();
    const auto& energies = trajectory.energies;
    const ImVec2 belowToolbar = ImGui::GetCursorScreenPos();
    ImGui::SetNextWindowPos({belowToolbar.x + 14.0f, belowToolbar.y + 12.0f}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({400.0f, 300.0f}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Energy Convergence##EnergyWindow", &showEnergyPlot)) {
        double minimum = std::numeric_limits<double>::infinity();
        double maximum = -minimum;
        for (const auto energy : energies) {
            if (energy) {
                minimum = std::min(minimum, *energy);
                maximum = std::max(maximum, *energy);
            }
        }
        if (!std::isfinite(minimum)) {
            ImGui::TextUnformatted("No energies in this trajectory.");
        } else {
            const double padding = std::max(0.1 * (maximum - minimum), 1e-6);
            const int count = static_cast<int>(energies.size());
            std::vector<double> plotted;
            plotted.reserve(energies.size());
            for (const auto energy : energies) {
                plotted.push_back(energy ? *energy : std::numeric_limits<double>::quiet_NaN());
            }
            constexpr ImPlotFlags flags = ImPlotFlags_NoLegend | ImPlotFlags_NoMouseText | ImPlotFlags_NoBoxSelect;
            const float readoutHeight = 2.0f * ImGui::GetTextLineHeightWithSpacing() +
                                        ImGui::GetStyle().ItemSpacing.y;
            if (ImPlot::BeginPlot("##Energy vs Frame", {-1.0f, -readoutHeight}, flags)) {
                ImPlot::SetupAxes("Frame", "Energy (Ha)");
                ImPlot::SetupAxisLimits(ImAxis_X1, 0.5, count + 0.5, ImPlotCond_Always);
                ImPlot::SetupAxisLimits(ImAxis_Y1, minimum - padding, maximum + padding,
                                        ImPlotCond_Always);
                if (count == 1) {
                    const double onlyFrame = 1.0;
                    ImPlot::SetupAxisTicks(ImAxis_X1, &onlyFrame, 1);
                } else if (count <= 8) {
                    ImPlot::SetupAxisTicks(ImAxis_X1, 1.0, count, count);
                }

                if (ImPlot::IsPlotHovered()) {
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                        const double frame = std::clamp(ImPlot::GetPlotMousePos().x, 1.0, static_cast<double>(count));
                        SetFrame(static_cast<int>(std::lround(frame)) - 1);
                    }
                }
                ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 2.0f);
                ImPlot::PlotLine("Energy", plotted.data(), count, 1.0, 1.0);
                if (currentFrame >= 0 && energies[currentFrame]) {
                    const double frame = currentFrame + 1;
                    ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 5.0f, {1.0f, 0.25f, 0.25f, 1.0f}, 1.5f,
                                               {1.0f, 1.0f, 1.0f, 1.0f});
                    ImPlot::PlotScatter("Current frame", &frame, &plotted[currentFrame], 1);
                }
                ImPlot::EndPlot();
            }
        }
        if (currentFrame >= 0) {
            ImGui::Separator();
            ImGui::Text("Frame %d / %zu", currentFrame + 1, trajectory.frames.size());
            const auto energy = energies[currentFrame];
            if (energy) {
                ImGui::Text("Energy %.6f Ha", *energy);
            } else {
                ImGui::TextUnformatted("Energy unavailable");
            }
        }
    }
    ImGui::End();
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
            const auto items = renderer.PickArea(area, Camera, width, height, aroundCenter, CurrentAtoms(), CurrentBonds());
            selection.SelectArea(items, gesture.additive, CurrentAtoms().size(), CurrentBonds().size());
        } else {
            const ImVec2 topLeft{viewOrigin.x + area.x, viewOrigin.y + area.y};
            const ImVec2 bottomRight{topLeft.x + area.width, topLeft.y + area.height};
            auto* drawList = ImGui::GetWindowDrawList();
            drawList->AddRectFilled(topLeft, bottomRight, IM_COL32(55, 150, 255, 45));
            drawList->AddRect(topLeft, bottomRight, IM_COL32(90, 172, 255, 230));
        }
    } else if (released) {
        const auto item = renderer.Pick(MoleculeRay(gesture.start), CurrentAtoms(), CurrentBonds());
        const bool connected = !gesture.additive && gesture.doubleClick && item == selection.ClickedItem();
        selection.Select(item, connected, gesture.additive, CurrentAtoms().size(), CurrentBonds());
    }
    if (released) {
        selectionGesture.reset();
        sceneDirty = true;
    }
}

void OrbViewWindow::Update() {
    if (ViewTexture.id == 0) return;
    const int width = viewWidth;
    const int height = viewHeight;
    const float aspect = static_cast<float>(width) / height;
    constexpr float baseFov = 45.0f;
    Camera.fovy = 2.0f * RAD2DEG * std::atan(std::tan(baseFov * DEG2RAD / 2.0f) / std::min(aspect, 1.0f));

    if (exportPreview) {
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

    const ImVec2 imguiMousePos = ImGui::GetMousePos();
    Vector2 mousePos = {imguiMousePos.x - viewOrigin.x, imguiMousePos.y - viewOrigin.y};
    bool mouseInWindow = mousePos.x >= 0 && mousePos.x < width && mousePos.y >= 0 && mousePos.y < height;
    bool windowHovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);
    const bool clicked = mouseInWindow && windowHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);

    const Quaternion previousRotation = rotation;
    const Vector3 previousPosition = Camera.position;
    MouseRotation(lastRotationPosition, mousePos, rotationMode && !selectionMode,
                  mouseInWindow && windowHovered, mouseInWindow, isDragging, targetRotation, rotation);
    if (!selectionMode) {
        MousePan(lastPanPosition, mousePos, rotationMode, isPanning, Focused, mouseInWindow, windowHovered,
                 Camera, static_cast<float>(height));
    }
    MouseZoom(mouseInWindow, Focused, windowHovered, Camera);
    const bool cameraMoved = Vector4DistanceSqr(previousRotation, rotation) > 0.0f ||
                             Vector3DistanceSqr(previousPosition, Camera.position) > 0.0f;
    if (cameraMoved) {
        sceneDirty = true;
    }
    const BallAndStickRender pickingRenderer(assets.atomModel, assets.bondModel, assets.shinyShader,
                                            assets.locBaseColor, moleculeStyle, moleculeRadii);
    if (selectionMode) UpdateSelection(pickingRenderer, mousePos, clicked);
    bool deletePressed = ImGui::IsKeyPressed(ImGuiKey_Delete, false);
#if defined(__APPLE__)
    deletePressed = deletePressed || ImGui::IsKeyPressed(ImGuiKey_Backspace, false);
#endif
    if (selectionMode && !selectionGesture && deletePressed && !ImGui::GetIO().WantTextInput &&
        ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) {
        DeleteSelection();
    }

    const auto& atoms = CurrentAtoms();
    auto addMeasurementAt = [&](Vector2 position, bool doubleClick) {
        const auto item = pickingRenderer.Pick(MoleculeRay(position), atoms, {});
        if (item) {
            const bool restart = doubleClick && lastMeasuredAtom == item->index;
            measurement.AddAtom(item->index, restart);
            sceneDirty = true;
            lastMeasuredAtom = item->index;
        } else {
            lastMeasuredAtom.reset();
        }
    };
    if (measurementMode && clicked) {
        if (rotationMode) {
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
        atoms.size() >= motionDetailThreshold && (cameraMoved || isDragging || isPanning);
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
    if (settings && exportPreview && settings->depthBlur != exportPreview->depthBlur)
        exportBoundsDirty = true;
    if (!settings || settings->depthBlur <= 0.0f) depthBlur.ReleaseSource();
    if (!exportPreview || !settings || settings->shininess != exportPreview->shininess ||
        settings->brightness != exportPreview->brightness || settings->contrast != exportPreview->contrast ||
        settings->fillLight != exportPreview->fillLight || settings->lightAngle != exportPreview->lightAngle ||
        settings->depthBlur != exportPreview->depthBlur)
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
            if (settings.depthBlur > 0.0f && !depthBlur.Prepare(target.texture.width, target.texture.height)) {
                UnloadRenderTexture(target);
                continue;
            }
            RenderScene(target, false, &settings, true);
            const Image capture = LoadImageFromTexture(target.texture);
            UnloadRenderTexture(target);
            depthBlur.ReleaseSource();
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
    const auto& atoms = CurrentAtoms();
    const bool blur = forExport && exportSettings->depthBlur > 0.0f && depthBlur.Prepare(width, height);
    const bool captureAlpha = transparentExport || blur;
    BeginTextureMode(blur ? depthBlur.Source() : target);
    const Color canvas = background == Background::White ? WHITE : Color{15, 20, 30, 255};
    ClearBackground(captureAlpha ? BLANK : forExport ? WHITE : canvas);
    const auto forward = Vector3Normalize(Vector3Subtract(Camera.target, Camera.position));
    const bool shadedExport = forExport && displayType == DisplayType::BallAndStick;
    Vector3 lightOffset{0.0f, -0.9f, 0.0f};
    if (shadedExport) {
        const Vector2 offset = Vector2Rotate({0.45f, -0.55f}, exportSettings->lightAngle);
        lightOffset = {offset.x, offset.y, 0.0f};
        assets.SetExportLighting({exportSettings->shininess, exportSettings->brightness,
                                  exportSettings->contrast, exportSettings->fillLight});
    }
    const auto lightDir = Vector3Normalize(Vector3Add(forward, lightOffset));
    assets.SetViewPos(Camera.position);
    assets.SetLightDir(lightDir);
    if (shadedExport) {
        using Lighting = ShaderAssets::LightingMode;
        assets.SetLightingMode(moleculeStyle == MoleculeStyle::PyMol ? Lighting::Illustration : Lighting::Publication);
    }
    BeginMode3D(Camera);

    const Matrix transform = QuaternionToMatrix(rotation);
    rlPushMatrix();
    rlTranslatef(com.x, com.y, com.z);
    rlMultMatrixf(MatrixToFloat(transform));
    rlTranslatef(-com.x, -com.y, -com.z);

    const MoleculeSelection emptySelection;
    const auto& visibleSelection = forExport ? emptySelection : selection;
    const auto measuredAtoms = forExport ? std::span<const std::size_t>{} : measurement.SelectedAtoms();
    const bool translucent = atomOpacity > 0.0f && atomOpacity < 1.0f;
    if (translucent || forExport) {
        // Exports accumulate coverage in alpha. The viewport keeps its existing opaque alpha.
        rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA,
                                  captureAlpha ? RL_ONE : RL_ZERO,
                                  captureAlpha ? RL_ONE_MINUS_SRC_ALPHA : RL_ONE,
                                  RL_FUNC_ADD, RL_FUNC_ADD);
        BeginBlendMode(BLEND_CUSTOM_SEPARATE);
    }
    if (displayType == DisplayType::BallAndStick) {
        const Model& sphere = motionDetail ? assets.motionAtomModel
            : (forExport || background == Background::White) ? assets.DetailedSphere() : assets.atomModel;
        const BallAndStickRender renderer(sphere, assets.bondModel, assets.shinyShader,
                                          assets.locBaseColor, moleculeStyle, moleculeRadii);
        const Vector3 localForward = Vector3RotateByQuaternion(forward, QuaternionInvert(rotation));
        renderer.Draw(atoms, CurrentBonds(), visibleSelection, measuredAtoms, atomOpacity, localForward);
        if (blur && translucent) {
            // Transparent spheres are drawn without depth writes. Capture their front surfaces for blur.
            rlDrawRenderBatchActive();
            rlColorMask(false, false, false, false);
            renderer.Draw(atoms, {}, visibleSelection, measuredAtoms, 1.0f, localForward);
            rlColorMask(true, true, true, true);
        }
    } else {
        WireframeRenderer{}.Draw(atoms, CurrentBonds(), visibleSelection, measuredAtoms, moleculeStyle,
                                 moleculeRadii, atomOpacity);
    }
    if (!forExport) DrawMeasurementGuides(atoms, measuredAtoms);
    rlPopMatrix();
    EndMode3D();
    if (shadedExport) assets.SetLightingMode(ShaderAssets::LightingMode::Viewport);

    if (!forExport) DrawCoordinateAxes(assets, rotation, static_cast<float>(width) / height);
    const float labelScale = static_cast<float>(height) / viewHeight;
    if (blur) {
        EndBlendMode();
        EndTextureMode();
        BeginTextureMode(target);
        ClearBackground(transparentExport ? BLANK : WHITE);
        const Vector3 localForward = Vector3RotateByQuaternion(forward, QuaternionInvert(rotation));
        float halfDepth = 0.5f;
        for (const Atom& atom : atoms) {
            const auto offset = Vector3Subtract({atom.x, atom.y, atom.z}, com);
            halfDepth = std::max(halfDepth, std::abs(Vector3DotProduct(offset, localForward)));
        }
        const float centerDepth = Vector3DotProduct(Vector3Subtract(com, Camera.position), forward);
        depthBlur.Draw(centerDepth - 0.25f * halfDepth, halfDepth, exportSettings->depthBlur, transparentExport);
        rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA,
                                  transparentExport ? RL_ONE : RL_ZERO,
                                  transparentExport ? RL_ONE_MINUS_SRC_ALPHA : RL_ONE,
                                  RL_FUNC_ADD, RL_FUNC_ADD);
        BeginBlendMode(BLEND_CUSTOM_SEPARATE);
    }
    DrawLabels(width, height, labelScale, forExport || background == Background::White ? BLACK : WHITE);
    if (translucent || forExport) EndBlendMode();
    EndTextureMode();
}
