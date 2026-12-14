#pragma once

#include "core/MoleculeSelection.h"
#include "MoleculeRadii.h"
#include "MoleculeStyles.h"
#include "core/MoleculeData.h"

#include <cstddef>
#include <span>

class WireframeRenderer {
public:
    void Draw(std::span<const Atom> atoms, std::span<const Bond> bonds,
              const MoleculeSelection& selection, std::span<const std::size_t> measuredAtoms,
              MoleculeStyle style, MoleculeRadii radii, float atomOpacity) const;
};
