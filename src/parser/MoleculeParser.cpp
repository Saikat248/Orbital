#include "MoleculeParser.h"
#include "OrcaOutputParser.h"
#include "CubeParser.h"
#include "QchemOutputParser.h"
#include "WfnParser.h"
#include "XyzParser.h"

#include <filesystem>
#include <fstream>
#include <algorithm>
#include <cctype>

std::optional<ParsedMolecule> ParseMoleculeFile(const std::string& path) {
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error)) return std::nullopt;

    std::ifstream file(path);
    if (!file) return std::nullopt;
    auto extension = std::filesystem::path(path).extension().string();
    std::ranges::transform(extension, extension.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    if (extension == ".cube" || extension == ".cub") {
        if (auto cube = ParseCube(file)) return cube;
        return std::nullopt;
    }
    if (extension == ".wfn") return ParseWfn(file);
    if (auto molecule = ParseXyz(file)) return molecule;

    file.clear();
    file.seekg(0);
    std::string line;
    while (std::getline(file, line)) {
        if (IsOrcaOutputBanner(line)) return ParseOrcaOutputAfterBanner(file);
        if (IsQchemOutputBanner(line)) return ParseQchemOutputAfterBanner(file);
    }
    return std::nullopt;
}

const char* MoleculeFileTypeName(MoleculeFileType type) {
    switch (type) {
        case MoleculeFileType::Xyz: return "XYZ";
        case MoleculeFileType::OrcaOutput: return "ORCA output";
        case MoleculeFileType::QchemOutput: return "Q-Chem output";
        case MoleculeFileType::Cube: return "Gaussian cube";
        case MoleculeFileType::Wfn: return "Gaussian WFN";
        case MoleculeFileType::Unknown: return "Unavailable";
    }
    return "Unavailable";
}
