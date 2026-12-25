#pragma once

#include "DefaultViewWindow.h"
#include "core/AnalysisState.h"
#include "core/Measurement.h"
#include "core/MoleculeSelection.h"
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
    using AnalysisPanel = ::AnalysisPanel;

    explicit OrbViewWindow(ShaderAssets& sharedAssets);
    static void RegisterSettings();
    void Setup() override;
    void Shutdown() override;
    void ReleaseViewport();
    void Show() override;
    void Update() override;
    void ToggleAnalysisPanel(AnalysisPanel panel);
    void SetAnalysisPanel(AnalysisPanel panel);
    AnalysisPanel CurrentAnalysisPanel() const { return analysis.Panel(); }
    void StepFrame(int offset);
    void SetFrame(int frame);
    int CurrentFrame() const { return currentFrame; }
    const std::vector<MoleculeFrame>& TrajectoryFrames() const { return trajectory.frames; }
    void LoadMolecule(ParsedMolecule molecule, std::string path);
    const std::string& CurrentFilePath() const { return filePath; }
    std::string DisplayedCoordinatesXyz() const;
    bool HasSelection() const { return !selection.Empty(); }
    std::string SelectedCoordinatesXyz() const;
    std::span<const Atom> VisibleAtoms() const { return DisplayedAtoms(); }
    MoleculeFileType CurrentFileType() const { return fileType; }
    const std::string& CurrentFileVersion() const { return fileVersion; }
    const std::vector<VibrationalMode>& VibrationalModes() const { return analysis.Data().vibrationalModes; }
    const std::vector<MolecularOrbital>& Orbitals() const { return analysis.Data().orbitals; }
    std::span<const AbsorptionTransition> AbsorptionTransitions() const { return analysis.Data().absorptionTransitions; }
    float UvVisFwhmEv() const { return analysis.UvVisFwhmEv(); }
    const AbsorptionSpectrum& UvVisCurve(float fwhmEv) { return analysis.UvVisCurve(fwhmEv); }
    std::optional<CubeFieldType> CubeField() const {
        if (cubeGrid) return cubeGrid->fieldType;
        return std::nullopt;
    }
    bool HasWavefunctionDensity() const { return analysis.Data().cartesianWavefunction.has_value(); }
    bool AnalyzeCriticalPoints(bool confirmUnknownCube = false);
    void AdvanceCriticalPointSearch();
    auto CriticalPointSearchProgress() const { return analysis.WavefunctionSearchProgress(); }
    const auto& DensityCriticalPoints() const { return analysis.DensityCriticalPoints(); }
    auto SelectedCriticalPoint() const { return analysis.SelectedCriticalPoint(); }
    void SelectCriticalPoint(std::size_t index);
    auto CriticalPointFilter() const { return analysis.CriticalPointFilter(); }
    void SetCriticalPointFilter(std::optional<CriticalPointType> type);
    void StartBondPathSearch();
    auto BondPathSearchProgress() const { return analysis.BondPathSearchProgress(); }
    const auto& BondPaths() const { return analysis.BondPaths(); }
    bool BondPathsVisible() const { return analysis.BondPathsVisible(); }
    void SetBondPathsVisible(bool visible);
    auto NciQuality() const { return analysis.GetNciGridQuality(); }
    void SetNciQuality(NciGridQuality quality) { analysis.SetNciGridQuality(quality); }
    bool StartNciSearch(bool confirmedUnknown = false) {
        return analysis.StartNciSearch(cubeGrid ? &*cubeGrid : nullptr, confirmedUnknown);
    }
    void AdvanceNciSearch();
    void CancelNciSearch() { analysis.CancelNciSearch(); }
    auto NciSearchProgress() const { return analysis.NciSearchProgress(); }
    const auto& NciResult() const { return analysis.NciResult(); }
    struct NciSurfaceSettings {
        float isovalue = NciSurfaceDefaultIsovalue;
        float opacity = 1.0f;
        float colorMin = NciSurfaceDefaultColorMin;
        float colorMax = NciSurfaceDefaultColorMax;
        bool operator==(const NciSurfaceSettings&) const = default;
    };
    NciSurfaceSettings GetNciSurfaceSettings() const { return nciSurfaceSettings; }
    void SetNciSurfaceSettings(NciSurfaceSettings settings);
    bool NciSurfaceEnabled() const { return nciSurfaceEnabled; }
    void SetNciSurfaceEnabled(bool enabled);
    bool HasNciSurfaceMesh() const { return nciSurface.IsLoaded(); }
    std::span<const OrbitalWavefunction> OrbitalWavefunctions() const { return analysis.OrbitalWavefunctions(); }
    std::optional<std::size_t> SelectedOrbital() const { return analysis.SelectedOrbital(); }
    void SelectOrbital(std::size_t index);
    OrbitalGridQuality OrbitalQuality() const { return analysis.OrbitalQuality(); }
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
    std::optional<std::size_t> SelectedVibrationalMode() const { return analysis.SelectedMode(); }
    void SelectVibrationalMode(std::size_t index);
    bool CanAnimateVibration() const { return analysis.CanAnimateVibration(); }
    bool IsVibrationAnimating() const { return analysis.IsVibrationAnimating(); }
    float VibrationAmplitude() const { return analysis.VibrationAmplitude(); }
    void SetVibrationAmplitude(float amplitude) { analysis.SetVibrationAmplitude(amplitude); }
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
    bool HasVisibleIsosurface() const;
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
    bool IsNciSurfaceActive() const { return analysis.Panel() == AnalysisPanel::Nci && nciSurfaceEnabled; }
    void RebuildNciSurface();
    void HideOrbitalSurface();
    void RefreshGeometry(bool resetMeasurement);
    void ResetMeasurement();
    void DeleteSelection();
    void SwapFrameEdit(FrameEdit& edit);
    void UpdateSelection(const BallAndStickRender& renderer, Vector2 mousePos, bool clicked);
#ifdef __EMSCRIPTEN__
    bool UpdatePinchZoom(bool windowHovered);
#endif
    Ray MoleculeRay(Vector2 mousePos) const;
    void DrawMeasurementReadout() const;
    void DrawLabels(const std::vector<Atom>& atoms, int width, int height, float scale, Color labelColor);
    std::optional<Vector2> ProjectAnalysisPoint(Position3 position, int width, int height, Vector3 forward) const;
    void DrawBondPaths(int width, int height, Vector3 forward) const;
    void DrawCriticalPointOverlay(int width, int height, Vector3 forward) const;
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
    AnalysisState analysis;
    bool showingAnalysisGeometry = false;
    std::vector<Bond> analysisBonds;
    std::optional<RenderedOrbital> renderedOrbital;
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
#ifdef __EMSCRIPTEN__
    struct PinchZoom {
        int firstTouch;
        int secondTouch;
        float distance;
        bool startedInView;
    };
    std::optional<PinchZoom> pinchZoom;
    bool suppressTouchPointer = false;
#endif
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
    CubeOrbitalSurface nciSurface;
    NciSurfaceSettings nciSurfaceSettings;
    bool nciSurfaceEnabled = false;
    std::optional<CubeGrid> cubeGrid;
    std::map<RenderedOrbital, Isosurface> orbitalSurfaces;
    // Only the current orbital needs a grid for editing its cutoff. Cached meshes draw without one.
    std::optional<CubeGrid> activeOrbitalGrid;
    IsosurfaceAppearance isosurfaceAppearance;
    Measurement measurement;
};
