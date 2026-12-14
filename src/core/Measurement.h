#pragma once

#include "MoleculeData.h"

#include <array>
#include <cstddef>
#include <span>
#include <string>

class Measurement {
public:
    void AddAtom(std::size_t atomIndex, bool restart);
    void Reset();
    std::span<const std::size_t> SelectedAtoms() const { return {atomIndices.data(), count}; }
    std::string Readout(std::span<const Atom> atoms) const;

private:
    std::array<std::size_t, 4> atomIndices{};
    std::size_t count = 0;
};
