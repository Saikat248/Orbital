#include "CubeParser.h"
#include "OutputParserText.h"
#include "core/LengthUnits.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace {
std::string ElementSymbol(int atomicNumber) {
    static constexpr std::array<const char*, 37> symbols{
        "", "H", "He", "Li", "Be", "B", "C", "N", "O", "F", "Ne", "Na", "Mg", "Al",
        "Si", "P", "S", "Cl", "Ar", "K", "Ca", "Sc", "Ti", "V", "Cr", "Mn", "Fe", "Co",
        "Ni", "Cu", "Zn", "Ga", "Ge", "As", "Se", "Br", "Kr"};
    return atomicNumber > 0 && static_cast<std::size_t>(atomicNumber) < symbols.size()
        ? symbols[atomicNumber] : "X";
}

bool ReadVectorLine(std::istream& file, int& count, Position3& vector) {
    return static_cast<bool>(file >> count >> vector.x >> vector.y >> vector.z) && count != 0 &&
           std::isfinite(vector.x) && std::isfinite(vector.y) && std::isfinite(vector.z);
}

CubeFieldType CommentFieldType(std::string comment) {
    std::ranges::transform(comment, comment.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    const auto label = OutputParserText::Trim(comment);
    if (label.starts_with("mo=") || label.find(" mo=") != std::string_view::npos ||
        (label.starts_with("mo ") && label.size() > 3 && std::isdigit(static_cast<unsigned char>(label[3]))) ||
        label.starts_with("mo coefficients") || label.starts_with("alpha mo coefficients") ||
        label.starts_with("beta mo coefficients") || label == "molecular orbital" ||
        label.starts_with("molecular orbital ") || label.starts_with("molecular orbital:"))
        return CubeFieldType::MolecularOrbital;
    if (label.starts_with("spin density") || label.starts_with("alpha density") ||
        label.starts_with("beta density") || label.starts_with("alpha electron density") ||
        label.starts_with("beta electron density") || label.starts_with("electrostatic potential"))
        return CubeFieldType::Other;
    if (label == "electron density" || label == "total electron density" || label == "scf total density")
        return CubeFieldType::ElectronDensity;
    return CubeFieldType::Unknown;
}

CubeFieldType IdentifyScalarField(const std::string& firstComment, const std::string& secondComment) {
    const auto first = CommentFieldType(firstComment);
    const auto second = CommentFieldType(secondComment);
    if (first == CubeFieldType::Unknown) return second;
    if (second == CubeFieldType::Unknown || first == second) return first;
    return CubeFieldType::Unknown;
}
}

std::optional<ParsedMolecule> ParseCube(std::istream& file) {
    std::string comment;
    std::string orbitalComment;
    if (!std::getline(file, comment) || !std::getline(file, orbitalComment)) return std::nullopt;

    int atomCount = 0;
    CubeGrid grid;
    if (!(file >> atomCount >> grid.origin.x >> grid.origin.y >> grid.origin.z) || atomCount == 0 ||
        !std::isfinite(grid.origin.x) || !std::isfinite(grid.origin.y) || !std::isfinite(grid.origin.z))
        return std::nullopt;
    std::int64_t pointCount = 1;
    bool angstromUnits = false;
    for (int axis = 0; axis < 3; ++axis) {
        int count = 0;
        if (!ReadVectorLine(file, count, grid.axes[axis])) return std::nullopt;
        if (axis == 0) angstromUnits = count < 0;
        grid.dimensions[axis] = std::abs(count);
        pointCount *= grid.dimensions[axis];
        if (pointCount > 100'000'000) return std::nullopt;
    }

    const int numAtoms = std::abs(atomCount);
    std::vector<Atom> atoms;
    atoms.reserve(numAtoms);
    for (int i = 0; i < numAtoms; ++i) {
        int atomicNumber = 0;
        double charge = 0.0;
        Atom atom{};
        if (!(file >> atomicNumber >> charge >> atom.x >> atom.y >> atom.z) || atomicNumber < 0 ||
            !std::isfinite(atom.x) || !std::isfinite(atom.y) || !std::isfinite(atom.z)) return std::nullopt;
        atom.type = ElementSymbol(atomicNumber);
        atoms.push_back(std::move(atom));
    }

    if (atomCount < 0) {
        int orbitalCount = 0;
        if (!(file >> orbitalCount) || orbitalCount != 1) return std::nullopt;
        int orbitalNumber = 0;
        if (!(file >> orbitalNumber)) return std::nullopt;
        grid.orbitalLabel = "MO " + std::to_string(orbitalNumber);
        grid.fieldType = CubeFieldType::MolecularOrbital;
    } else {
        grid.orbitalLabel = orbitalComment;
        grid.fieldType = IdentifyScalarField(comment, orbitalComment);
    }

    const float scale = angstromUnits ? 1.0f : BohrToAngstrom;
    grid.origin.x *= scale; grid.origin.y *= scale; grid.origin.z *= scale;
    for (auto& axis : grid.axes) {
        axis.x *= scale; axis.y *= scale; axis.z *= scale;
    }
    for (auto& atom : atoms) {
        atom.x *= scale; atom.y *= scale; atom.z *= scale;
    }

    grid.values.resize(static_cast<std::size_t>(pointCount));
    for (float& value : grid.values) {
        if (!(file >> value) || !std::isfinite(value)) return std::nullopt;
    }
    MoleculeFrame frame{std::move(atoms), std::nullopt};
    MoleculeTrajectory trajectory{{frame}};
    ParsedMolecule parsed{MoleculeFileType::Cube, std::move(trajectory), {}, {}};
    parsed.cube = std::move(grid);
    return parsed;
}
