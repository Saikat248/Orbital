#pragma once

#include "MoleculeData.h"

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

enum class MoleculeItemKind { Atom, Bond };

struct MoleculeItem {
    MoleculeItemKind kind;
    std::size_t index;

    bool operator==(const MoleculeItem&) const = default;
};

class MoleculeSelection {
public:
    void Select(std::optional<MoleculeItem> item, bool connected, bool additive, std::size_t atomCount,
                std::span<const Bond> bonds);
    void SelectArea(std::span<const MoleculeItem> items, bool additive, std::size_t atomCount,
                    std::size_t bondCount);
    void Clear();
    std::optional<MoleculeItem> ClickedItem() const { return clickedItem; }
    bool Empty() const;
    bool IsHighlighted(MoleculeItemKind kind, std::size_t index) const;
    std::vector<Atom> CopyAtoms(std::span<const Atom> atoms, std::span<const Bond> bonds) const;
    void DeleteFrom(std::vector<Atom>& atoms, std::vector<Bond>& bonds) const;

private:
    void BeginSelection(bool additive, std::size_t atomCount, std::size_t bondCount);
    void HighlightComponent(MoleculeItem item, std::size_t atomCount, std::span<const Bond> bonds);

    std::optional<MoleculeItem> clickedItem;
    std::vector<bool> selectedAtoms;
    std::vector<bool> selectedBonds;
    std::vector<bool> connectedAtoms;
    std::vector<bool> connectedBonds;
};
