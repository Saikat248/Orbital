#pragma once

#include "MoleculeData.h"

#include <span>
#include <string>

enum class OptimizationProgram { Orca, QChem };

// Returns an empty string for an empty geometry or invalid input fields.
std::string BuildOptimizationInput(OptimizationProgram program, std::span<const Atom> atoms,
                                   int charge, int multiplicity);
