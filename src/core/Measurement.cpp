#include "Measurement.h"
#include "MoleculeGeometry.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
std::string AngleReadout(const char* name, float angle) {
    if (!std::isfinite(angle)) return std::string(name) + ": undefined";
    char text[64];
    std::snprintf(text, sizeof(text), "%s: %.2f\xC2\xB0", name, angle);
    return text;
}
}

void Measurement::AddAtom(std::size_t atomIndex, bool restart) {
    if (restart) Reset();
    const auto selected = SelectedAtoms();
    if (count == atomIndices.size() || std::ranges::find(selected, atomIndex) != selected.end()) return;
    atomIndices[count++] = atomIndex;
}

void Measurement::Reset() {
    count = 0;
}

std::string Measurement::Readout(std::span<const Atom> atoms) const {
    if (count < 2) return {};
    const Atom& first = atoms[atomIndices[0]];
    const Atom& second = atoms[atomIndices[1]];
    char text[256];
    std::snprintf(text, sizeof(text), "Distance: %.5f \xC3\x85", CalculateDistance(first, second));
    std::string readout = text;
    if (count == 2) return readout;

    const Atom& third = atoms[atomIndices[2]];
    readout += "\n" + AngleReadout("Angle", CalculateBondAngle(first, second, third));
    if (count == 3) return readout;
    readout += "\n" + AngleReadout("Dihedral angle", CalculateDihedralAngle(first, second, third, atoms[atomIndices[3]]));
    return readout;
}
