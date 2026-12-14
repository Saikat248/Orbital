#pragma once

#include "core/MoleculeData.h"

#include <istream>
#include <optional>

std::optional<ParsedMolecule> ParseCube(std::istream& file);
