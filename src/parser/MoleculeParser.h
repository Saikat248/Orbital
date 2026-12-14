#pragma once

#include "core/MoleculeData.h"

std::optional<ParsedMolecule> ParseMoleculeFile(const std::string& path);
const char* MoleculeFileTypeName(MoleculeFileType type);
