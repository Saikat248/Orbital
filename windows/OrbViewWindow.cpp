#include "OrbViewWindow.h"

#include "MouseControl.h"
#include "rendering/BallAndStickRender.h"
#include "rendering/Geometry.h"
#include "imgui.h"
#include "implot.h"
#include "raymath.h"
#include "rlgl.h"
#include "rlImGui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <utility>

OrbViewWindow::OrbViewWindow(std::string filepath) : xyzPath(std::move(filepath)) {}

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
    const auto& atoms = CurrentAtoms();
    const auto center = CenterOfMolecule(atoms);
    com = {center.x, center.y, center.z};
    if (!editedBonds.contains(currentFrame)) CalculateBonds(atoms, inferredBonds, 0.5f);
    selection.Clear();
    selectionGesture.reset();

    if (atoms.size() != previousAtomCount) {
        ResetMeasurements();
    } else {
        measurement.UpdateDisanceLabel(atoms, distanceLabel);
    }
}

void OrbViewWindow::ResetMeasurements() {
    measurement.ResetDistance();
    measurement.ResetDihedral();
    distanceLabel.clear();
    dihedLabel.clear();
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
    ResetMeasurements();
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
    selectionGesture.reset();
    isDragging = false;
}

void OrbViewWindow::ToggleRotation() {
    rotationMode = selectionMode || !rotationMode;
    selectionMode = false;
    selectionGesture.reset();
    isDragging = false;
}

void OrbViewWindow::ToggleDistance() {
    showDistance = selectionMode || !showDistance;
    selectionMode = false;
    selectionGesture.reset();
    measurement.ResetDistance();
    distanceLabel.clear();
}

void OrbViewWindow::ToggleDihedral() {
    showDihedral = selectionMode || !showDihedral;
    selectionMode = false;
    selectionGesture.reset();
    measurement.ResetDihedral();
    dihedLabel.clear();
}

void OrbViewWindow::Setup() {
    const char* home = std::getenv("HOME");
    Camera = Camera3D{{0.0f, 0.0f, 20.0f}, {}, {0.0f, 1.0f, 0.0f}, 45.0f, CAMERA_PERSPECTIVE};
    assets.LoadShaders(home ? home : ".");
    ViewTexture = LoadRenderTexture(400, 400);
    font = GetFontDefault();
    if (home != nullptr) {
        const std::string fontPath = std::string(home) + "/.orbital/font/Inter-Bold.ttf";
        font = LoadFont(fontPath.c_str());
    }
    SetupFromXYZ(xyzPath);
}

void OrbViewWindow::Shutdown() {
    if (font.texture.id != GetFontDefault().texture.id) UnloadFont(font);
    assets.Unload();
    UnloadRenderTexture(ViewTexture);
}

void OrbViewWindow::Show() {
    const ImVec2 size = ImGui::GetContentRegionAvail();
    const int width = static_cast<int>(size.x);
    const int height = static_cast<int>(size.y);
    if (width <= 0 || height <= 0) return;
    if (ViewTexture.texture.width != width || ViewTexture.texture.height != height) {
        if (ViewTexture.id > 0) UnloadRenderTexture(ViewTexture);
        ViewTexture = LoadRenderTexture(width, height);
    }

    Focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows);
    if (ViewTexture.texture.id == 0) return;

    const ImVec2 origin = ImGui::GetCursorScreenPos();
    viewOrigin = {origin.x, origin.y};
    rlImGuiImageRenderTexture(&ViewTexture);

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

    float bottom = origin.y + size.y - 14.0f;
    for (const std::string* label : {&dihedLabel, &distanceLabel}) {
        if (label->empty()) continue;
        const ImVec2 textSize = ImGui::CalcTextSize(label->c_str());
        const float right = origin.x + size.x - 14.0f;
        const float left = right - textSize.x - 20.0f;
        const float top = bottom - textSize.y - 12.0f;
        drawList->AddRectFilled({left, top}, {right, bottom}, IM_COL32(26, 34, 46, 235), 5.0f);
        drawList->AddText({left + 10.0f, top + 6.0f}, ImGui::GetColorU32(ImGuiCol_Text), label->c_str());
        bottom = top - 6.0f;
    }
}

void OrbViewWindow::DrawLabels() {
    const auto& atoms = CurrentAtoms();
    if (showLabels) {
        for (size_t i = 0; i < atoms.size(); ++i) {
            const Atom& atom = atoms[i];
            Vector3 pos = { atom.x, atom.y + 0.4f, atom.z };
            Vector3 shifted = Vector3Subtract(pos, com);
            shifted = Vector3RotateByQuaternion(shifted, rotation);
            Vector3 rotatedPos = Vector3Add(shifted, com);

            Vector2 screenPos = GetWorldToScreenEx(rotatedPos, Camera,
                                                   (float) ViewTexture.texture.width,
                                                   (float) ViewTexture.texture.height);
            screenPos.y -= 10.0f;

            std::string label = atom.type + std::to_string(i);
            DrawTextEx(font, label.c_str(), screenPos, 16.0f, 1.0f, WHITE);
        }
    }
}

void OrbViewWindow::DrawEnergyPlot() {
    if (!showEnergyPlot) return;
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
            const double offset = minimum;
            const double padding = std::max(0.1 * (maximum - minimum), 1e-6);
            const int count = static_cast<int>(energies.size());
            std::vector<double> plotted;
            plotted.reserve(energies.size());
            for (const auto energy : energies) {
                plotted.push_back(energy ? *energy - offset : std::numeric_limits<double>::quiet_NaN());
            }
            char energyAxis[64] = "Energy (Ha)";
            if (offset != 0.0) {
                std::snprintf(energyAxis, sizeof(energyAxis), "Energy relative to %.6f Ha", offset);
            }
            constexpr ImPlotFlags flags = ImPlotFlags_NoLegend | ImPlotFlags_NoMouseText | ImPlotFlags_NoBoxSelect;
            const float readoutHeight = 2.0f * ImGui::GetTextLineHeightWithSpacing() +
                                        ImGui::GetStyle().ItemSpacing.y;
            if (ImPlot::BeginPlot("##Energy vs Frame", {-1.0f, -readoutHeight}, flags)) {
                ImPlot::SetupAxes("Frame", energyAxis);
                ImPlot::SetupAxisLimits(ImAxis_X1, 0.5, count + 0.5, ImPlotCond_Always);
                ImPlot::SetupAxisLimits(ImAxis_Y1, minimum - offset - padding, maximum - offset + padding,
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
    const int width = ViewTexture.texture.width;
    const int height = ViewTexture.texture.height;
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
        Ray ray = GetScreenToWorldRayEx(gesture.start, Camera, width, height);
        const Quaternion inverse = QuaternionInvert(rotation);
        ray.position = Vector3Add(com, Vector3RotateByQuaternion(Vector3Subtract(ray.position, com), inverse));
        ray.direction = Vector3RotateByQuaternion(ray.direction, inverse);
        const auto item = renderer.Pick(ray, CurrentAtoms(), CurrentBonds());
        const bool connected = !gesture.additive && gesture.doubleClick && item == selection.ClickedItem();
        selection.Select(item, connected, gesture.additive, CurrentAtoms().size(), CurrentBonds());
    }
    if (released) selectionGesture.reset();
}

void OrbViewWindow::Update() {
    if (ViewTexture.id == 0) return;
    const int width = ViewTexture.texture.width;
    const int height = ViewTexture.texture.height;
    const float aspect = static_cast<float>(width) / height;
    constexpr float baseFov = 45.0f;
    Camera.fovy = 2.0f * RAD2DEG * std::atan(std::tan(baseFov * DEG2RAD / 2.0f) / std::min(aspect, 1.0f));

    const ImVec2 imguiMousePos = ImGui::GetMousePos();
    Vector2 mousePos = {imguiMousePos.x - viewOrigin.x, imguiMousePos.y - viewOrigin.y};
    bool mouseInWindow = mousePos.x >= 0 && mousePos.x < width && mousePos.y >= 0 && mousePos.y < height;
    bool windowHovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);
    const bool clicked = mouseInWindow && windowHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);

    if (!selectionMode) {
        MouseRotation(lastMousePos, mousePos, rotationMode, isDragging, Focused, mouseInWindow, windowHovered, rotation);
    }
    MouseZoom(mouseInWindow, Focused, windowHovered, Camera);

    const BallAndStickRender renderer(assets.atomModel, assets.bondModel, assets.shinyShader, assets.locBaseColor);
    if (selectionMode) UpdateSelection(renderer, mousePos, clicked);
    bool deletePressed = ImGui::IsKeyPressed(ImGuiKey_Delete, false);
#if defined(__APPLE__)
    deletePressed = deletePressed || ImGui::IsKeyPressed(ImGuiKey_Backspace, false);
#endif
    if (selectionMode && !selectionGesture && deletePressed && !ImGui::GetIO().WantTextInput &&
        ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) {
        DeleteSelection();
    }

    const auto& atoms = CurrentAtoms();
    if (!selectionMode && clicked) {
        if (showDistance) measurement.UpdateDistance(atoms, rotation, com, Camera, ViewTexture, mousePos, distanceLabel);
        if (showDihedral) measurement.UpdateDihedral(atoms, rotation, com, Camera, ViewTexture, mousePos, dihedLabel);
    }

    BeginTextureMode(ViewTexture);
    ClearBackground({15, 20, 30, 255});
    const auto forward = Vector3Normalize(Vector3Subtract(Camera.target, Camera.position));
    const auto lightDir = Vector3Normalize(Vector3Add(forward, {0.0f, -0.9f, 0.0f}));
    assets.SetViewPos(Camera.position);
    assets.SetLightDir(lightDir);
    BeginMode3D(Camera);

    const Matrix transform = QuaternionToMatrix(rotation);
    rlPushMatrix();
    rlTranslatef(com.x, com.y, com.z);
    rlMultMatrixf(MatrixToFloat(transform));
    rlTranslatef(-com.x, -com.y, -com.z);

    renderer.Draw(atoms, CurrentBonds(), selection);
    measurement.DrawDistance(atoms);
    measurement.DrawDihedral(atoms);
    rlPopMatrix();
    EndMode3D();

    DrawCoordinateAxes(assets, rotation, aspect);

    DrawLabels();
    EndTextureMode();
}
