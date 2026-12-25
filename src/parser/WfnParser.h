#pragma once

#include "core/MoleculeData.h"

#include <iosfwd>

std::optional<ParsedMolecule> ParseWfn(std::istream& file);
