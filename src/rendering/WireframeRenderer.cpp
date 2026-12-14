#include "WireframeRenderer.h"

#include "Geometry.h"
#include "core/element_radii.h"
#include "raylib.h"
#include "raymath.h"

#include <algorithm>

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
        const Vector3 start = AtomPosition(atoms[bond.atom1]);
        const Vector3 end = AtomPosition(atoms[bond.atom2]);
        if (selection.IsHighlighted(MoleculeItemKind::Bond, i)) {
            drawBond(start, end, SelectionColor);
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
        const Color color = DisplayAtomColor(style, atom.type, selection.IsHighlighted(MoleculeItemKind::Atom, i),
                                            std::ranges::find(measuredAtoms, i) != measuredAtoms.end());
        const float radius = MoleculeRadii::BaseAtomRadius * getAtomicRadius(atom.type) * radii.atomScale;
        DrawSphereWires(AtomPosition(atom), radius, 8, 8, Fade(color, atomOpacity));
    }
}
