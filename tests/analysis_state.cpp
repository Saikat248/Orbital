#include "core/AnalysisState.h"

#include <cmath>
#include <iostream>

namespace {
MoleculeAnalysis ExampleAnalysis() {
    MoleculeAnalysis data;
    data.geometry = MoleculeFrame{{Atom{"H", 1.0f, 0.0f, 0.0f}}, std::nullopt, std::nullopt};
    data.vibrationalModes = {{1, 512.0, 1.25, {{1.0f, 0.0f, 0.0f}}},
                             {2, 600.0, 2.0, {{0.0f, 1.0f, 0.0f}}}};
    data.orbitals = {{1, SpinOrbital{-0.5, -13.6, 1.0}, SpinOrbital{-0.5, -13.6, 1.0}}};
    data.wavefunction.emplace();
    data.wavefunction->orbitals = {{1, OrbitalSpin::Shared, -0.9, 2.0, {}},
                                   {2, OrbitalSpin::Shared, -0.5, 2.0, {}},
                                   {3, OrbitalSpin::Shared, 0.2, 0.0, {}}};
    data.absorptionTransitions = {{"1", 2.0, 0.5}};
    return data;
}

bool CheckPanelTransitions() {
    AnalysisState state;
    state.Load(ExampleAnalysis());
    if (!state.SetPanel(AnalysisPanel::Frequency) || !state.PanelUsesAnalysisGeometry() ||
        state.CanAnimateVibration() || !state.SelectMode(0) || !state.StartVibration()) return false;
    if (!state.AdvanceVibration(0.25f) || std::abs(state.AnimatedAtoms()[0].x - 1.25f) > 1e-6f) return false;
    if (state.SetPanel(AnalysisPanel::Frequency) || !state.IsVibrationAnimating()) return false;
    if (!state.SelectMode(1) || state.IsVibrationAnimating() || !state.StartVibration()) return false;
    if (!state.SetPanel(AnalysisPanel::IrSpectrum) || state.IsVibrationAnimating() ||
        state.SelectedMode() != 1 || !state.PanelUsesAnalysisGeometry()) return false;
    if (!state.StartVibration()) return false;
    state.OnFrameChanged();
    if (state.IsVibrationAnimating() || state.Panel() != AnalysisPanel::IrSpectrum) return false;

    if (!state.SetPanel(AnalysisPanel::MolecularOrbitals) || state.SelectedOrbital() != 1 ||
        !state.PanelUsesAnalysisGeometry() || !state.SelectOrbital(2)) return false;
    state.OnFrameChanged();
    if (state.Panel() != AnalysisPanel::None || state.PanelUsesAnalysisGeometry() ||
        !state.SetPanel(AnalysisPanel::MolecularOrbitals) || state.SelectedOrbital() != 2) return false;
    if (!state.SetPanel(AnalysisPanel::Occupation) || !state.PanelUsesAnalysisGeometry()) return false;
    return state.SetPanel(AnalysisPanel::Trajectory) && !state.PanelUsesAnalysisGeometry();
}

bool CheckTabStateAndReload() {
    AnalysisState first;
    AnalysisState second;
    first.Load(ExampleAnalysis());
    second.Load(ExampleAnalysis());
    first.SetPanel(AnalysisPanel::Frequency);
    first.SelectMode(1);
    first.SetVibrationAmplitude(0.7f);
    if (!first.StartVibration()) return false;
    second.SetPanel(AnalysisPanel::MolecularOrbitals);
    second.SetOrbitalQuality(OrbitalGridQuality::Low);
    second.SetPreferredOrbitalCutoff(0.06f);
    if (!second.SelectOrbital(0) || second.SelectedMode() || second.IsVibrationAnimating() ||
        first.Panel() != AnalysisPanel::Frequency || first.SelectedOrbital() ||
        first.OrbitalQuality() != OrbitalGridQuality::Medium || first.SelectedMode() != 1 ||
        second.VibrationAmplitude() != 0.25f || !first.IsVibrationAnimating()) return false;

    first.SetPanel(AnalysisPanel::UvVisSpectrum);
    if (!first.PanelUsesAnalysisGeometry() || first.UvVisCurve(0.5f).intensities.empty() ||
        second.UvVisFwhmEv() != 0.3f) return false;

    first.Load({});
    return first.Panel() == AnalysisPanel::None && first.VibrationAmplitude() == 0.7f &&
           !first.SelectedMode() && !first.CanAnimateVibration() &&
           first.UvVisFwhmEv() == 0.3f && first.UvVisCurve(0.3f).intensities.empty() &&
           first.SetPanel(AnalysisPanel::MolecularOrbitals) && !first.PanelUsesAnalysisGeometry() &&
           !first.SelectedOrbital() && second.SelectedOrbital() == 0 &&
           second.PreferredOrbitalCutoff() == 0.06f;
}
}

int main() {
    if (!CheckPanelTransitions() || !CheckTabStateAndReload()) {
        std::cerr << "Analysis panel transitions or per-tab state did not match the expected behavior\n";
        return 1;
    }
}
