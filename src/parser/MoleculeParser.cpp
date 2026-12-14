#include "MoleculeParser.h"
#include "OrcaOutputParser.h"
#include "XyzParser.h"

#include <filesystem>
#include <fstream>

std::optional<ParsedMolecule> ParseMoleculeFile(const std::string& path) {
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error)) return std::nullopt;

    std::ifstream file(path);
    if (!file) return std::nullopt;
    if (auto molecule = ParseXyz(file)) return molecule;

    file.clear();
    file.seekg(0);
    return file ? ParseOrcaOutput(file) : std::nullopt;
}

const char* MoleculeFileTypeName(MoleculeFileType type) {
    switch (type) {
        case MoleculeFileType::Xyz: return "XYZ";
        case MoleculeFileType::OrcaOutput: return "ORCA output";
        case MoleculeFileType::Unknown: return "Unavailable";
    }
    return "Unavailable";
}
