#include "WireframeRenderer.h"

#include "Geometry.h"
#include "element_radii.h"
#include "raylib.h"
#include "raymath.h"

#include <algorithm>

namespace {
constexpr Color selectionBlue{55, 150, 255, 255};

Vector3 Position(const Atom& atom) {
    return {atom.x, atom.y, atom.z};
}
}

void WireframeRenderer::Draw(std::span<const Atom> atoms, std::span<const Bond> bonds,
                             const MoleculeSelection& selection, std::span<const std::size_t> measuredAtoms,
                             MoleculeStyle style, MoleculeRadii radii, float atomOpacity) const {
    const float bondRadius = MoleculeRadii::BaseBondRadius * radii.bondScale;
    const auto drawBond = [bondRadius](Vector3 start, Vector3 end, Color color) {
        if (Vector3DistanceSqr(start, end) < 1e-8f) return;
        DrawCylinderEx(start, end, bondRadius, bondRadius, 8, color);
    };
    for (std::size_t i = 0; i < bonds.size(); ++i) {
        const Bond& bond = bonds[i];
        const Vector3 start = Position(atoms[bond.atom1]);
        const Vector3 end = Position(atoms[bond.atom2]);
        if (selection.IsHighlighted(MoleculeItemKind::Bond, i)) {
            drawBond(start, end, selectionBlue);
        } else if (style == MoleculeStyle::VmdCpk) {
            const Vector3 midpoint = Vector3Lerp(start, end, 0.5f);
            drawBond(start, midpoint, BondColor(style, atoms[bond.atom1].type));
            drawBond(midpoint, end, BondColor(style, atoms[bond.atom2].type));
        } else {
            drawBond(start, end, BondColor(style, atoms[bond.atom1].type));
        }
    }

    if (atomOpacity <= 0.0f) return;
    for (std::size_t i = 0; i < atoms.size(); ++i) {
        const Atom& atom = atoms[i];
        Color color = selection.IsHighlighted(MoleculeItemKind::Atom, i)
            ? selectionBlue : AtomColor(style, atom.type);
        if (std::ranges::find(measuredAtoms, i) != measuredAtoms.end()) color = MeasurementColor;
        const float radius = MoleculeRadii::BaseAtomRadius * getAtomicRadius(atom.type) * radii.atomScale;
        DrawSphereWires(Position(atom), radius, 8, 8, Fade(color, atomOpacity));
    }
}
