#pragma once

#include "core/MoleculeData.h"

#include <iosfwd>
#include <string_view>

bool IsOrcaOutputBanner(std::string_view line);
std::optional<ParsedMolecule> ParseOrcaOutput(std::istream& file);
std::optional<ParsedMolecule> ParseOrcaOutputAfterBanner(std::istream& file);
