#pragma once

#include "DefaultViewWindow.h"
#include "core/AbsorptionSpectrum.h"
#include "core/Measurement.h"
#include "core/MoleculeSelection.h"
#include "core/OrbitalGrid.h"
#include "core/VibrationPlayback.h"
#include "core/MoleculeData.h"
#include "rendering/ShaderAssets.h"
#include "rendering/SceneExport.h"
#include "rendering/BatchedMoleculeRenderer.h"
#include "rendering/CubeOrbitalSurface.h"
#include "rendering/MoleculeStyles.h"
#include "rendering/WireframeRenderer.h"

#include <compare>
#include <cstddef>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

class OrbViewWindow : public DefaultViewWindow {
public:
    enum class DisplayType { BallAndStick, Wireframe };
    enum class Background { Dark, White };
    enum class AnalysisPanel { None, EnergyConvergence, Frequency, Occupation, IrSpectrum, MolecularOrbitals, UvVisSpectrum };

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
    std::string DisplayedCoordinatesXyz() const;
    std::span<const Atom> VisibleAtoms() const { return DisplayedAtoms(); }
    MoleculeFileType CurrentFileType() const { return fileType; }
    const std::string& CurrentFileVersion() const { return fileVersion; }
    const std::vector<VibrationalMode>& VibrationalModes() const { return analysis.vibrationalModes; }
    const std::vector<MolecularOrbital>& Orbitals() const { return analysis.orbitals; }
    std::span<const AbsorptionTransition> AbsorptionTransitions() const { return analysis.absorptionTransitions; }
    float UvVisFwhmEv() const { return uvVisFwhmEv; }
    const AbsorptionSpectrum& UvVisCurve(float fwhmEv);
    std::span<const OrbitalWavefunction> OrbitalWavefunctions() const;
    std::optional<std::size_t> SelectedOrbital() const { return selectedOrbital; }
    void SelectOrbital(std::size_t index);
    OrbitalGridQuality OrbitalQuality() const { return orbitalQuality; }
    void SetOrbitalQuality(OrbitalGridQuality quality);
    float OrbitalCutoff() const;
    void SetOrbitalCutoff(float cutoff);
    bool RenderSelectedOrbital();
    struct RenderedOrbital {
        std::size_t index;
        OrbitalGridQuality quality;
        auto operator<=>(const RenderedOrbital&) const = default;
    };
    std::optional<RenderedOrbital> CurrentOrbitalSurface() const { return renderedOrbital; }
    bool IsOrbitalCached(std::size_t index, OrbitalGridQuality quality) const;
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
    float IsosurfaceMaximum() const { return CurrentIsosurface().maximum; }
    bool HasVisibleIsosurface() const { return CurrentIsosurface().mesh.IsLoaded() && isosurfaceAppearance.opacity > 0.0f; }
    float IsosurfaceCutoff() const { return CurrentIsosurface().cutoff; }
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
    struct Isosurface {
        CubeOrbitalSurface mesh;
        float maximum = 0.0f;
        float cutoff = 0.0f;

        void Load(const CubeGrid& grid, float preferredCutoff, Shader shader);
    };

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
    void ShowCachedSelectedOrbital();
    const Isosurface& CurrentIsosurface() const;
    void HideOrbitalSurface();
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
    float uvVisFwhmEv = 0.30f;
    AbsorptionSpectrum uvVisCurve;
    AnalysisPanel analysisPanel = AnalysisPanel::None;
    bool showingAnalysisGeometry = false;
    std::vector<Bond> analysisBonds;
    std::optional<std::size_t> selectedVibrationalMode;
    std::optional<std::size_t> selectedOrbital;
    OrbitalGridQuality orbitalQuality = OrbitalGridQuality::Medium;
    float newOrbitalCutoff = 0.035f;
    std::optional<RenderedOrbital> renderedOrbital;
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
    BatchedMoleculeRenderer batchedMoleculeRenderer;
    float atomOpacity = 1.0f;
    float maxZoomDistance = 50.0f;
    std::optional<std::size_t> lastMeasuredAtom;
    std::optional<Vector2> pendingMeasurementClick;
    bool pendingMeasurementDoubleClick = false;
    ShaderAssets& assets;
    Isosurface cubeSurface;
    std::optional<CubeGrid> cubeGrid;
    std::map<RenderedOrbital, Isosurface> orbitalSurfaces;
    // Only the current orbital needs a grid for editing its cutoff. Cached meshes draw without one.
    std::optional<CubeGrid> activeOrbitalGrid;
    IsosurfaceAppearance isosurfaceAppearance;
    Measurement measurement;
};
