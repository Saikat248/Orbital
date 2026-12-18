#include "MoleculeSelection.h"

#include <algorithm>
#include <utility>

namespace {
bool Contains(const std::vector<bool>& mask, std::size_t index) {
    return index < mask.size() && mask[index];
}
}

void MoleculeSelection::BeginSelection(bool additive, std::size_t atomCount, std::size_t bondCount) {
    if (!additive) Clear();
    connectedAtoms.clear();
    connectedBonds.clear();
    selectedAtoms.resize(atomCount);
    selectedBonds.resize(bondCount);
    clickedItem.reset();
}

void MoleculeSelection::Select(std::optional<MoleculeItem> item, bool connected, bool additive,
                               std::size_t atomCount, std::span<const Bond> bonds) {
    if (additive && !item) return;
    BeginSelection(additive, atomCount, bonds.size());
    if (!item) return;

    auto& mask = item->kind == MoleculeItemKind::Atom ? selectedAtoms : selectedBonds;
    mask[item->index] = !additive || !mask[item->index];
    if (!additive) clickedItem = item;
    if (connected) HighlightComponent(*item, atomCount, bonds);
}

void MoleculeSelection::SelectArea(std::span<const MoleculeItem> items, bool additive,
                                   std::size_t atomCount, std::size_t bondCount) {
    BeginSelection(additive, atomCount, bondCount);
    for (const auto item : items) {
        auto& mask = item.kind == MoleculeItemKind::Atom ? selectedAtoms : selectedBonds;
        mask[item.index] = true;
    }
}

void MoleculeSelection::HighlightComponent(MoleculeItem item, std::size_t atomCount, std::span<const Bond> bonds) {
    std::vector<std::vector<std::size_t>> incidentBonds(atomCount);
    for (std::size_t i = 0; i < bonds.size(); ++i) {
        incidentBonds[bonds[i].atom1].push_back(i);
        incidentBonds[bonds[i].atom2].push_back(i);
    }

    const auto start = item.kind == MoleculeItemKind::Atom
        ? item.index : static_cast<std::size_t>(bonds[item.index].atom1);
    connectedAtoms.resize(atomCount);
    connectedBonds.resize(bonds.size());
    connectedAtoms[start] = true;
    std::vector<std::size_t> pending{start};
    for (std::size_t i = 0; i < pending.size(); ++i) {
        const auto atomIndex = pending[i];
        for (const auto bondIndex : incidentBonds[atomIndex]) {
            connectedBonds[bondIndex] = true;
            const auto& bond = bonds[bondIndex];
            const auto first = static_cast<std::size_t>(bond.atom1);
            const auto second = static_cast<std::size_t>(bond.atom2);
            const auto neighbor = first == atomIndex ? second : first;
            if (!connectedAtoms[neighbor]) {
                connectedAtoms[neighbor] = true;
                pending.push_back(neighbor);
            }
        }
    }
}

void MoleculeSelection::Clear() {
    clickedItem.reset();
    selectedAtoms.clear();
    selectedBonds.clear();
    connectedAtoms.clear();
    connectedBonds.clear();
}

bool MoleculeSelection::Empty() const {
    return std::ranges::find(selectedAtoms, true) == selectedAtoms.end() &&
           std::ranges::find(selectedBonds, true) == selectedBonds.end();
}

bool MoleculeSelection::IsHighlighted(MoleculeItemKind kind, std::size_t index) const {
    if (kind == MoleculeItemKind::Atom) {
        return Contains(selectedAtoms, index) || Contains(connectedAtoms, index);
    }
    return Contains(selectedBonds, index) || Contains(connectedBonds, index);
}

std::vector<Atom> MoleculeSelection::CopyAtoms(std::span<const Atom> atoms, std::span<const Bond> bonds) const {
    std::vector<bool> included(atoms.size());
    for (std::size_t i = 0; i < atoms.size(); ++i) {
        included[i] = IsHighlighted(MoleculeItemKind::Atom, i);
    }
    for (std::size_t i = 0; i < bonds.size(); ++i) {
        if (!IsHighlighted(MoleculeItemKind::Bond, i)) continue;
        included[bonds[i].atom1] = true;
        included[bonds[i].atom2] = true;
    }

    std::vector<Atom> copied;
    for (std::size_t i = 0; i < atoms.size(); ++i) {
        if (included[i]) copied.push_back(atoms[i]);
    }
    return copied;
}

void MoleculeSelection::DeleteFrom(std::vector<Atom>& atoms, std::vector<Bond>& bonds) const {
    std::vector<int> remapped(atoms.size(), -1);
    std::size_t atomCount = 0;
    for (std::size_t i = 0; i < atoms.size(); ++i) {
        if (Contains(selectedAtoms, i) || Contains(connectedAtoms, i)) continue;
        if (atomCount != i) atoms[atomCount] = std::move(atoms[i]);
        remapped[i] = static_cast<int>(atomCount++);
    }
    atoms.resize(atomCount);

    std::size_t bondCount = 0;
    for (std::size_t i = 0; i < bonds.size(); ++i) {
        const Bond& bond = bonds[i];
        const int first = remapped[bond.atom1];
        const int second = remapped[bond.atom2];
        if (Contains(selectedBonds, i) || Contains(connectedBonds, i) || first < 0 || second < 0) continue;
        bonds[bondCount++] = {first, second, bond.distance};
    }
    bonds.resize(bondCount);
}
