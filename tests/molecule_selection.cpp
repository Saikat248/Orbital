#include "core/MoleculeSelection.h"

#include <array>
#include <iostream>

int main() {
    const std::array<Atom, 4> atoms{{
        {"O", 0.0f, 0.0f, 0.0f}, {"H", 1.0f, 0.0f, 0.0f},
        {"H", 0.0f, 1.0f, 0.0f}, {"He", 4.0f, 0.0f, 0.0f},
    }};
    const std::array<Bond, 2> bonds{{{0, 1, 1.0f}, {0, 2, 1.0f}}};
    MoleculeSelection selection;
    if (!selection.CopyAtoms(atoms, bonds).empty()) {
        std::cerr << "Expected an empty selection to copy no atoms\n";
        return 1;
    }

    const std::array items{MoleculeItem{MoleculeItemKind::Bond, 1}, MoleculeItem{MoleculeItemKind::Atom, 0}};
    selection.SelectArea(items, false, atoms.size(), bonds.size());
    const auto partial = selection.CopyAtoms(atoms, bonds);
    if (partial.size() != 2 || partial[0].type != "O" || partial[1].y != 1.0f) {
        std::cerr << "Expected both bond endpoints in source order, with no duplicate atoms\n";
        return 1;
    }

    selection.Select(MoleculeItem{MoleculeItemKind::Atom, 1}, true, false, atoms.size(), bonds);
    const auto connected = selection.CopyAtoms(atoms, bonds);
    if (connected.size() != 3 || connected[0].type != "O" || connected[1].x != 1.0f || connected[2].y != 1.0f) {
        std::cerr << "Expected the selected connected molecule and no disconnected atoms\n";
        return 1;
    }
}
