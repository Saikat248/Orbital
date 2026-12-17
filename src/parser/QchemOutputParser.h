#pragma once

#include "core/MoleculeData.h"

#include <iosfwd>
#include <string_view>

bool IsQchemOutputBanner(std::string_view line);
std::optional<ParsedMolecule> ParseQchemOutput(std::istream& file);
std::optional<ParsedMolecule> ParseQchemOutputAfterBanner(std::istream& file);
