#include "AnalysisState.h"

#include <utility>

void AnalysisState::Load(MoleculeAnalysis analysis) {
    // Keep the tab's vibration amplitude when replacing its molecule.
    const float amplitude = vibrationAmplitude;
    *this = AnalysisState{};
    vibrationAmplitude = amplitude;
    data = std::move(analysis);
}

bool AnalysisState::SetPanel(AnalysisPanel next) {
    if (next == panel) return false;
    StopVibration();
    panel = next;

    const auto orbitals = OrbitalWavefunctions();
    if (panel == AnalysisPanel::MolecularOrbitals && !selectedOrbital && !orbitals.empty()) {
        std::size_t preferred = 0;
        for (std::size_t i = 1; i < orbitals.size(); ++i) {
            if (orbitals[i].occupation > 0.0 &&
                (orbitals[preferred].occupation <= 0.0 || orbitals[i].energyHartree >= orbitals[preferred].energyHartree))
                preferred = i;
        }
        selectedOrbital = preferred;
    }
    return true;
}

bool AnalysisState::PanelUsesAnalysisGeometry() const {
    if (!data.geometry) return false;
    switch (panel) {
        case AnalysisPanel::Frequency:
        case AnalysisPanel::IrSpectrum: return !data.vibrationalModes.empty();
        case AnalysisPanel::Occupation: return !data.orbitals.empty();
        case AnalysisPanel::MolecularOrbitals: return !OrbitalWavefunctions().empty();
        case AnalysisPanel::UvVisSpectrum: return !data.absorptionTransitions.empty();
        case AnalysisPanel::None:
        case AnalysisPanel::CriticalPoints:
        case AnalysisPanel::Nci:
        case AnalysisPanel::Trajectory: return false;
    }
    return false;
}

bool AnalysisState::AnalyzeDensity(const CubeGrid& grid, bool confirmUnknownCube) {
    if (!DensityField::CanSampleElectronDensity(grid.fieldType, confirmUnknownCube)) return false;
    auto points = FindDensityCriticalPoints(grid);
    if (!points) return false;
    densityCriticalPoints = std::move(points);
    selectedCriticalPoint.reset();
    bondPathSearch.reset();
    bondPaths.reset();
    bondPathsVisible = false;
    return true;
}

void AnalysisState::StartWavefunctionDensity() {
    if (!data.cartesianWavefunction || wavefunctionSearch) return;
    wavefunctionSearch.emplace(*data.cartesianWavefunction);
    densityCriticalPoints.reset();
    selectedCriticalPoint.reset();
    bondPathSearch.reset();
    bondPaths.reset();
    bondPathsVisible = false;
}

bool AnalysisState::AdvanceWavefunctionDensity() {
    // Leave part of the frame for rendering and input while the search is active.
    constexpr std::chrono::milliseconds budget(10);
    if (!wavefunctionSearch ||
        !wavefunctionSearch->Advance(*data.cartesianWavefunction, budget)) return false;
    densityCriticalPoints = wavefunctionSearch->TakeResults();
    wavefunctionSearch.reset();
    return true;
}

std::optional<float> AnalysisState::WavefunctionSearchProgress() const {
    if (wavefunctionSearch) return wavefunctionSearch->Progress();
    return std::nullopt;
}

void AnalysisState::SelectCriticalPoint(std::size_t index) {
    if (densityCriticalPoints && index < densityCriticalPoints->size()) selectedCriticalPoint = index;
}

void AnalysisState::StartBondPathSearch() {
    if (!densityCriticalPoints || bondPathSearch || bondPaths) return;
    bondPathSearch.emplace(*densityCriticalPoints);
    bondPathsVisible = true;
}

bool AnalysisState::AdvanceBondPathSearch(const CubeGrid* grid) {
    if (!bondPathSearch) return false;
    constexpr std::chrono::milliseconds budget(6);
    const bool finished = data.cartesianWavefunction
        ? bondPathSearch->Advance(*densityCriticalPoints, *data.cartesianWavefunction, budget)
        : grid && bondPathSearch->Advance(*densityCriticalPoints, *grid, budget);
    if (!finished) return false;
    bondPaths = bondPathSearch->TakeResults();
    bondPathSearch.reset();
    return true;
}

std::optional<float> AnalysisState::BondPathSearchProgress() const {
    if (bondPathSearch) return bondPathSearch->Progress();
    return std::nullopt;
}

bool AnalysisState::StartNciSearch(const CubeGrid* grid, bool confirmedUnknown) {
    if (nciSearch) return false;
    if (data.cartesianWavefunction)
        nciSearch = NciSearch::FromWavefunction(*data.cartesianWavefunction, nciGridQuality);
    else if (grid)
        nciSearch = NciSearch::FromCube(*grid, confirmedUnknown);
    return nciSearch.has_value();
}

bool AnalysisState::AdvanceNciSearch(const CubeGrid* grid) {
    if (!nciSearch) return false;
    constexpr std::chrono::milliseconds budget(10);
    const bool completed = data.cartesianWavefunction
        ? nciSearch->Advance(*data.cartesianWavefunction, budget)
        : grid && nciSearch->Advance(*grid, budget);
    if (completed) {
        nciResult = nciSearch->TakePlot();
        nciSearch.reset();
    }
    return completed;
}

std::optional<float> AnalysisState::NciSearchProgress() const {
    if (nciSearch) return nciSearch->Progress();
    return std::nullopt;
}

void AnalysisState::OnFrameChanged() {
    StopVibration();
    if (panel == AnalysisPanel::MolecularOrbitals) panel = AnalysisPanel::None;
}

bool AnalysisState::SelectMode(std::size_t index) {
    if (index >= data.vibrationalModes.size() || selectedMode == index) return false;
    selectedMode = index;
    playback.SetDisplacements(data.vibrationalModes[index].displacements);
    return true;
}

bool AnalysisState::CanAnimateVibration() const {
    return selectedMode && data.geometry && data.vibrationalModes[*selectedMode].frequency != 0.0 &&
           playback.CanStart(data.geometry->atoms.size());
}

bool AnalysisState::StartVibration() {
    return CanAnimateVibration() && playback.Start(data.geometry->atoms);
}

std::span<const OrbitalWavefunction> AnalysisState::OrbitalWavefunctions() const {
    if (data.wavefunction) return data.wavefunction->orbitals;
    return {};
}

bool AnalysisState::SelectOrbital(std::size_t index) {
    if (index >= OrbitalWavefunctions().size()) return false;
    selectedOrbital = index;
    return true;
}

const AbsorptionSpectrum& AnalysisState::UvVisCurve(float fwhmEv) {
    if (uvVisCurve.wavelengthsNm.empty() || uvVisFwhmEv != fwhmEv) {
        uvVisFwhmEv = fwhmEv;
        uvVisCurve = BroadenAbsorptionSpectrum(data.absorptionTransitions, fwhmEv);
    }
    return uvVisCurve;
}
