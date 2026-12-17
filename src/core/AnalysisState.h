#pragma once

#include "AbsorptionSpectrum.h"
#include "OrbitalGrid.h"
#include "VibrationPlayback.h"

enum class AnalysisPanel { None, Trajectory, Frequency, Occupation, IrSpectrum, MolecularOrbitals, UvVisSpectrum };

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
};
