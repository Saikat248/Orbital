#pragma once

#include "AbsorptionSpectrum.h"
#include "CriticalPoints.h"
#include "NciAnalysis.h"
#include "OrbitalGrid.h"
#include "VibrationPlayback.h"

enum class AnalysisPanel {
    None, Trajectory, Frequency, Occupation, IrSpectrum, MolecularOrbitals, UvVisSpectrum, CriticalPoints, Nci
};

class AnalysisState {
public:
    void Load(MoleculeAnalysis analysis);
    const MoleculeAnalysis& Data() const { return data; }
    AnalysisPanel Panel() const { return panel; }
    bool SetPanel(AnalysisPanel next);
    bool PanelUsesAnalysisGeometry() const;
    void OnFrameChanged();

    std::optional<std::size_t> SelectedMode() const { return selectedMode; }
    bool SelectMode(std::size_t index);
    bool CanAnimateVibration() const;
    bool StartVibration();
    bool StopVibration() { return playback.Stop(); }
    bool IsVibrationAnimating() const { return playback.IsPlaying(); }
    bool AdvanceVibration(float seconds) { return playback.Advance(seconds, vibrationAmplitude); }
    const std::vector<Atom>& AnimatedAtoms() const { return playback.AnimatedAtoms(); }
    float VibrationAmplitude() const { return vibrationAmplitude; }
    void SetVibrationAmplitude(float amplitude) { vibrationAmplitude = amplitude; }

    std::span<const OrbitalWavefunction> OrbitalWavefunctions() const;
    std::optional<std::size_t> SelectedOrbital() const { return selectedOrbital; }
    bool SelectOrbital(std::size_t index);
    OrbitalGridQuality OrbitalQuality() const { return orbitalQuality; }
    void SetOrbitalQuality(OrbitalGridQuality quality) { orbitalQuality = quality; }
    float PreferredOrbitalCutoff() const { return preferredOrbitalCutoff; }
    void SetPreferredOrbitalCutoff(float cutoff) { preferredOrbitalCutoff = cutoff; }

    float UvVisFwhmEv() const { return uvVisFwhmEv; }
    const AbsorptionSpectrum& UvVisCurve(float fwhmEv);
    bool AnalyzeDensity(const CubeGrid& grid, bool confirmUnknownCube = false);
    void StartWavefunctionDensity();
    bool AdvanceWavefunctionDensity();
    std::optional<float> WavefunctionSearchProgress() const;
    const std::optional<std::vector<CriticalPoint>>& DensityCriticalPoints() const { return densityCriticalPoints; }
    std::optional<std::size_t> SelectedCriticalPoint() const { return selectedCriticalPoint; }
    void SelectCriticalPoint(std::size_t index);
    std::optional<CriticalPointType> CriticalPointFilter() const { return criticalPointFilter; }
    void SetCriticalPointFilter(std::optional<CriticalPointType> type) { criticalPointFilter = type; }
    void StartBondPathSearch();
    bool AdvanceBondPathSearch(const CubeGrid* grid);
    std::optional<float> BondPathSearchProgress() const;
    const std::optional<std::vector<BondPath>>& BondPaths() const { return bondPaths; }
    bool BondPathsVisible() const { return bondPathsVisible; }
    void SetBondPathsVisible(bool visible) { bondPathsVisible = visible; }
    NciGridQuality GetNciGridQuality() const { return nciGridQuality; }
    void SetNciGridQuality(NciGridQuality quality) { nciGridQuality = quality; }
    bool StartNciSearch(const CubeGrid* grid, bool confirmedUnknown);
    bool AdvanceNciSearch(const CubeGrid* grid);
    void CancelNciSearch() { nciSearch.reset(); }
    std::optional<float> NciSearchProgress() const;
    const std::optional<NciPlot>& NciResult() const { return nciResult; }

private:
    MoleculeAnalysis data;
    AnalysisPanel panel = AnalysisPanel::None;
    std::optional<std::size_t> selectedMode;
    VibrationPlayback playback;
    float vibrationAmplitude = 0.25f;
    std::optional<std::size_t> selectedOrbital;
    OrbitalGridQuality orbitalQuality = OrbitalGridQuality::Medium;
    float preferredOrbitalCutoff = 0.035f;
    float uvVisFwhmEv = 0.30f;
    AbsorptionSpectrum uvVisCurve;
    std::optional<std::vector<CriticalPoint>> densityCriticalPoints;
    std::optional<std::size_t> selectedCriticalPoint;
    std::optional<CriticalPointType> criticalPointFilter;
    std::optional<WavefunctionCriticalPointSearch> wavefunctionSearch;
    std::optional<BondPathSearch> bondPathSearch;
    std::optional<std::vector<BondPath>> bondPaths;
    bool bondPathsVisible = false;
    NciGridQuality nciGridQuality = NciGridQuality::Low;
    std::optional<NciSearch> nciSearch;
    std::optional<NciPlot> nciResult;
};
