#include "OptimizationInput.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>

namespace {
bool IsValidInputAtom(const Atom& atom) {
    return !atom.type.empty() && std::ranges::all_of(atom.type, [](char c) {
        return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
    }) && std::isfinite(atom.x) && std::isfinite(atom.y) && std::isfinite(atom.z);
}
}

std::string BuildOptimizationInput(OptimizationProgram program, std::span<const Atom> atoms,
                                   int charge, int multiplicity) {
    if (atoms.empty() || multiplicity < 1) return {};

    int labelWidth = 3;
    float largestCoordinate = 0.0f;
    for (const auto& atom : atoms) {
        if (!IsValidInputAtom(atom)) return {};
        labelWidth = std::max(labelWidth, static_cast<int>(atom.type.size()));
        largestCoordinate = std::max({largestCoordinate, std::abs(atom.x), std::abs(atom.y), std::abs(atom.z)});
    }

    constexpr int precision = 8;
    std::ostringstream widthSample;
    widthSample.imbue(std::locale::classic());
    widthSample << std::fixed << std::setprecision(precision) << largestCoordinate;
    const int coordinateWidth = 1 + static_cast<int>(widthSample.view().size()); // Include the sign.

    const bool orca = program == OptimizationProgram::Orca;
    std::ostringstream input;
    input.imbue(std::locale::classic());
    input << (orca ? "! B3LYP def2-SVP Opt\n\n* xyz " : "$molecule\n");
    input << charge << ' ' << multiplicity << '\n' << std::fixed << std::setprecision(precision);
    for (const auto& atom : atoms) {
        input << "  " << std::left << std::setw(labelWidth) << atom.type << std::right
              << "  " << std::setw(coordinateWidth) << atom.x
              << "  " << std::setw(coordinateWidth) << atom.y
              << "  " << std::setw(coordinateWidth) << atom.z << '\n';
    }
    input << (orca ? "*\n" : "$end\n\n$rem\n  JOBTYPE OPT\n  METHOD B3LYP\n  BASIS def2-SVP\n$end\n");
    return input.str();
}
