#pragma once

#include "DefaultViewWindow.h"
#include "Measurement.h"
#include "MoleculeSelection.h"
#include "loader.h"
#include "rendering/ShaderAssets.h"
#include "rendering/SceneExport.h"
#include "rendering/ExportDepthBlur.h"
#include "rendering/MoleculeStyles.h"
#include "rendering/WireframeRenderer.h"

#include <cstddef>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

class OrbViewWindow : public DefaultViewWindow {
public:
    enum class DisplayType { BallAndStick, Wireframe };
    enum class Background { Dark, White };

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
    void ToggleMeasurement();
    void SetMoleculeStyle(MoleculeStyle style);
    void SetDisplayType(DisplayType type);
    void SetBackground(Background choice);
    MoleculeRadii GetMoleculeRadii() const { return moleculeRadii; }
    void SetMoleculeRadii(MoleculeRadii radii);
    float GetAtomOpacity() const { return atomOpacity; }
    void SetAtomOpacity(float opacity);
    bool CanExportScene() const;
    const std::string& LastExportDirectory() const;
    bool IsExportPreviewActive() const { return exportPreview.has_value(); }
    void SetExportPreview(std::optional<SceneExportSettings> settings);
    bool ExportScene(const std::string& path, SceneExportFormat format, int longEdge,
                     const SceneExportSettings& settings);

    bool rotationMode = true;
    bool selectionMode = false;
    bool showLabels = false;
    bool measurementMode = false;
    bool showEnergyPlot = false;
    MoleculeStyle moleculeStyle = MoleculeStyle::Default;
    DisplayType displayType = DisplayType::BallAndStick;
    Background background = Background::Dark;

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
    void ResetMeasurement();
    void DeleteSelection();
    void SwapFrameEdit(FrameEdit& edit);
    void UpdateSelection(const BallAndStickRender& renderer, Vector2 mousePos, bool clicked);
    Ray MoleculeRay(Vector2 mousePos) const;
    void DrawMeasurementReadout() const;
    void DrawLabels(int width, int height, float scale, Color labelColor);
    void RenderScene(RenderTexture2D target, bool motionDetail, const SceneExportSettings* exportSettings = nullptr,
                     bool transparentExport = false);
    void DrawExportCropGuide();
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
    int viewWidth = 0;
    int viewHeight = 0;
    int requestedTextureScale = 1;
    Vector2 lastPanPosition{};
    std::optional<Vector2> lastRotationPosition;
    bool isDragging = false;
    bool isPanning = false;
    Quaternion rotation{0.0f, 0.0f, 0.0f, 1.0f};
    Quaternion targetRotation = rotation;
    Font font{};
    bool sceneDirty = true;
    std::optional<SceneExportSettings> exportPreview;
    std::optional<Rectangle> exportContentBounds;
    bool exportBoundsDirty = true;
    bool renderedLabels = false;
    bool renderedMotionDetail = false;
    MoleculeStyle renderedStyle = MoleculeStyle::Default;
    DisplayType renderedDisplayType = DisplayType::BallAndStick;
    Background renderedBackground = Background::Dark;
    MoleculeRadii moleculeRadii;
    float atomOpacity = 1.0f;
    std::optional<std::size_t> lastMeasuredAtom;
    std::optional<Vector2> pendingMeasurementClick;
    bool pendingMeasurementDoubleClick = false;
    ShaderAssets assets;
    ExportDepthBlur depthBlur;
    Measurement measurement;
};
