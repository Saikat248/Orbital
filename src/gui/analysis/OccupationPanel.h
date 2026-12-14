#pragma once

#include "core/MoleculeData.h"

#include <span>
#include <string>

void DrawOccupationPanel(std::span<const MolecularOrbital> orbitals, const std::string& sourcePath);
