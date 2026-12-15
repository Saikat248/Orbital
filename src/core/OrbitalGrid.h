#pragma once

#include "MoleculeData.h"

#include <span>

enum class OrbitalGridQuality { Low, Medium, High };

std::optional<CubeGrid> SampleMolecularOrbital(std::span<const Atom> atoms,
                                               const MolecularWavefunction& wavefunction,
                                               std::size_t orbitalIndex,
                                               OrbitalGridQuality quality = OrbitalGridQuality::Medium);
