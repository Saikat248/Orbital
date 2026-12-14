#pragma once

#include "core/MoleculeData.h"

#include <iosfwd>

std::optional<ParsedMolecule> ParseOrcaOutput(std::istream& file);
