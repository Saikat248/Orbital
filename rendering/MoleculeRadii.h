#pragma once

struct MoleculeRadii {
    static constexpr float MinScale = 0.25f;
    static constexpr float MaxScale = 2.0f;
    static constexpr float BaseAtomRadius = 0.2f;
    static constexpr float BaseBondRadius = 0.09f;

    float atomScale = 1.0f;
    float bondScale = 1.0f;
};
