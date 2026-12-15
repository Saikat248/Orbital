#pragma once

#include "DefaultViewWindow.h"
#include "core/Measurement.h"
#include "core/MoleculeSelection.h"
#include "core/VibrationPlayback.h"
#include "core/MoleculeData.h"
#include "rendering/ShaderAssets.h"
#include "rendering/SceneExport.h"
#include "rendering/CubeOrbitalSurface.h"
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
    enum class AnalysisPanel { None, EnergyConvergence, Frequency, Occupation, IrSpectrum };

    explicit OrbViewWindow(ShaderAssets& sharedAssets);
    static void RegisterSettings();
    void Setup() override;
    void Shutdown() override;
    void ReleaseViewport();
    void Show() override;
    void Update() override;
    void ToggleEnergyPlot();
    void SetAnalysisPanel(AnalysisPanel panel);
    AnalysisPanel CurrentAnalysisPanel() const { return analysisPanel; }
    void StepFrame(int offset);
    void SetFrame(int frame);
    int CurrentFrame() const { return currentFrame; }
    const std::vector<MoleculeFrame>& TrajectoryFrames() const { return trajectory.frames; }
    bool OpenMolecule(const std::string& path);
    const std::string& CurrentFilePath() const { return filePath; }
    MoleculeFileType CurrentFileType() const { return fileType; }
    const std::string& CurrentFileVersion() const { return fileVersion; }
    const std::vector<VibrationalMode>& VibrationalModes() const { return analysis.vibrationalModes; }
    const std::vector<MolecularOrbital>& Orbitals() const { return analysis.orbitals; }
    std::optional<std::size_t> SelectedVibrationalMode() const { return selectedVibrationalMode; }
    void SelectVibrationalMode(std::size_t index);
    bool CanAnimateVibration() const;
    bool IsVibrationAnimating() const { return vibrationPlayback.IsPlaying(); }
    void StartVibrationAnimation();
    void StopVibrationAnimation();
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
    float IsosurfaceMaximum() const { return isosurfaceMaximum; }
    bool HasVisibleIsosurface() const { return cubeSurface.IsLoaded() && isosurfaceAppearance.opacity > 0.0f; }
    float IsosurfaceCutoff() const { return isosurfaceCutoff; }
    void SetIsosurfaceCutoff(float cutoff);
    IsosurfaceAppearance GetIsosurfaceAppearance() const { return isosurfaceAppearance; }
    void SetIsosurfaceAppearance(const IsosurfaceAppearance& appearance);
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
    float vibrationAmplitude = 0.25f;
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

    void ShowAnalysisGeometry();
    void RefreshGeometry(bool resetMeasurement);
    void ResetMeasurement();
    void DeleteSelection();
    void SwapFrameEdit(FrameEdit& edit);
    void UpdateSelection(const BallAndStickRender& renderer, Vector2 mousePos, bool clicked);
    Ray MoleculeRay(Vector2 mousePos) const;
    void DrawMeasurementReadout() const;
    void DrawLabels(const std::vector<Atom>& atoms, int width, int height, float scale, Color labelColor);
    void RenderScene(RenderTexture2D target, bool motionDetail, const SceneExportSettings* exportSettings = nullptr,
                     bool transparentExport = false);
    void DrawExportCropGuide();
    const std::vector<Atom>& CurrentAtoms() const;
    const std::vector<Atom>& DisplayedAtoms() const;
    const std::vector<Bond>& CurrentBonds() const;

    std::string filePath;
    MoleculeFileType fileType = MoleculeFileType::Unknown;
    std::string fileVersion;
    MoleculeTrajectory trajectory;
    MoleculeAnalysis analysis;
    AnalysisPanel analysisPanel = AnalysisPanel::None;
    bool showingAnalysisGeometry = false;
    std::vector<Bond> analysisBonds;
    std::optional<std::size_t> selectedVibrationalMode;
    VibrationPlayback vibrationPlayback;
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
    ShaderAssets& assets;
    CubeOrbitalSurface cubeSurface;
    std::optional<CubeGrid> cubeGrid;
    float isosurfaceMaximum = 0.0f;
    float isosurfaceCutoff = 0.0f;
    IsosurfaceAppearance isosurfaceAppearance;
    Measurement measurement;
};
