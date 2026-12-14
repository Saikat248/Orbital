#pragma once

#include "core/MoleculeData.h"

#include <iosfwd>

std::optional<ParsedMolecule> ParseXyz(std::istream& file);
