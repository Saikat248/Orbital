#pragma once

#include "DefaultViewWindow.h"
#include "Measurement.h"
#include "MoleculeSelection.h"
#include "loader.h"
#include "rendering/ShaderAssets.h"

#include <cstddef>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

class OrbViewWindow : public DefaultViewWindow {
public:
    explicit OrbViewWindow(std::string filepath);
    void Setup() override;
    void Shutdown() override;
    void Show() override;
    void Update() override;
    void DrawEnergyPlot();
    void StepFrame(int offset);
    bool CanUndo() const { return historyPosition > 0; }
    bool CanRedo() const { return historyPosition < editHistory.size(); }
    void Undo();
    void Redo();
    void ToggleSelection();
    void ToggleRotation();
    void ToggleDistance();
    void ToggleDihedral();

    bool rotationMode = true;
    bool selectionMode = false;
    bool showLabels = false;
    bool showDistance = false;
    bool showDihedral = false;
    bool showEnergyPlot = false;

private:
    struct FrameEdit {
        int frame;
        std::vector<Atom> atoms;
        std::vector<Bond> bonds;
    };

    struct SelectionGesture {
        Vector2 start;
        bool additive;
        bool doubleClick;
        bool dragging = false;
    };

    void SetupFromXYZ(const std::string& path);
    void SetFrame(int frame);
    void ResetMeasurements();
    void DeleteSelection();
    void SwapFrameEdit(FrameEdit& edit);
    void UpdateSelection(const BallAndStickRender& renderer, Vector2 mousePos, bool clicked);
    void DrawLabels();
    const std::vector<Atom>& CurrentAtoms() const;
    const std::vector<Bond>& CurrentBonds() const;

    std::string xyzPath;
    XYZTrajectory trajectory;
    int currentFrame = -1;
    std::vector<Bond> inferredBonds;
    std::unordered_map<int, std::vector<Bond>> editedBonds;
    std::vector<FrameEdit> editHistory;
    std::size_t historyPosition = 0;
    MoleculeSelection selection;
    std::optional<SelectionGesture> selectionGesture;
    Vector3 com{};
    Vector2 viewOrigin{};
    Vector2 lastMousePos{};
    bool isDragging = false;
    Quaternion rotation{0.0f, 0.0f, 0.0f, 1.0f};
    Font font{};
    std::string distanceLabel;
    std::string dihedLabel;
    ShaderAssets assets;
    Measurement measurement;
};
