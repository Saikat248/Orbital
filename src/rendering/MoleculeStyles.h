//
// Created by Saikat Roy on 29/06/25.
//

#pragma once

#include <unordered_map>
#include <string>
#include <string_view>
#include "raylib.h"

enum class MoleculeStyle { Default, VmdCpk, PyMol };

inline constexpr Color SelectionColor{55, 150, 255, 255};
inline constexpr Color MeasurementColor{255, 190, 76, 255};

inline Color DefaultAtomColor(const std::string& element) {
    static const std::unordered_map<std::string, Color> cpkColors = {
        {"H", {255,255,255,255}},
        {"He", {217,255,255,255}},
        {"Li", {204,128,255,255}},
        {"Be", {194,255,0,255}},
        {"B", {255,181,181,255}},
        {"C", {144,144,144,255}},
        {"N", {48,80,248,255}},
        {"O", {255,13,13,255}},
        {"F", {144,224,80,255}},
        {"Ne", {179,227,245,255}},
        {"Na", {171,92,242,255}},
        {"Mg", {138,255,0,255}},
        {"Al", {191,166,166,255}},
        {"Si", {240,200,160,255}},
        {"P", {255,128,0,255}},
        {"S", {255,255,48,255}},
        {"Cl", {31,240,31,255}},
        {"Ar", {128,209,227,255}},
        {"K", {143,64,212,255}},
        {"Ca", {61,255,0,255}},
        {"Sc", {230,230,230,255}},
        {"Ti", {191,194,199,255}},
        {"V", {166,166,171,255}},
        {"Cr", {138,153,199,255}},
        {"Mn", {156,122,199,255}},
        {"Fe", {224,102,51,255}},
        {"Co", {240,144,160,255}},
        {"Ni", {80,208,80,255}},
        {"Cu", {200,128,51,255}},
        {"Zn", {125,128,176,255}},
        {"Ga", {194,143,143,255}},
        {"Ge", {102,143,143,255}},
        {"As", {189,128,227,255}},
        {"Se", {255,161,0,255}},
        {"Br", {166,41,41,255}},
        {"Kr", {92,184,209,255}},
        {"Rb", {112,46,176,255}},
        {"Sr", {0,255,0,255}},
        {"Y", {148,255,255,255}},
        {"Zr", {148,224,224,255}},
        {"Nb", {115,194,201,255}},
        {"Mo", {84,181,181,255}},
        {"Tc", {59,158,158,255}},
        {"Ru", {36,143,143,255}},
        {"Rh", {10,125,140,255}},
        {"Pd", {0,105,133,255}},
        {"Ag", {192,192,192,255}},
        {"Cd", {255,217,143,255}},
        {"In", {166,117,115,255}},
        {"Sn", {102,128,128,255}},
        {"Sb", {158,99,181,255}},
        {"Te", {212,122,0,255}},
        {"I", {148,0,148,255}},
        {"Xe", {66,158,176,255}},
        {"Cs", {87,23,143,255}},
        {"Ba", {0,201,0,255}},
        {"La", {112,212,255,255}},
        {"Ce", {255,255,199,255}},
        {"Pr", {217,255,199,255}},
        {"Nd", {199,255,199,255}},
        {"Pm", {163,255,199,255}},
        {"Sm", {143,255,199,255}},
        {"Eu", {97,255,199,255}},
        {"Gd", {69,255,199,255}},
        {"Tb", {48,255,199,255}},
        {"Dy", {31,255,199,255}},
        {"Ho", {0,255,156,255}},
        {"Er", {0,230,117,255}},
        {"Tm", {0,212,82,255}},
        {"Yb", {0,191,56,255}},
        {"Lu", {0,171,36,255}},
        {"Hf", {77,194,255,255}},
        {"Ta", {77,166,255,255}},
        {"W", {33,148,214,255}},
        {"Re", {38,125,171,255}},
        {"Os", {38,102,150,255}},
        {"Ir", {23,84,135,255}},
        {"Pt", {208,208,224,255}},
        {"Au", {255,209,35,255}},
        {"Hg", {184,184,208,255}},
        {"Tl", {166,84,77,255}},
        {"Pb", {87,89,97,255}},
        {"Bi", {158,79,181,255}},
        {"Po", {171,92,0,255}},
        {"At", {117,79,69,255}},
        {"Rn", {66,130,150,255}},
        {"Fr", {66,0,102,255}},
        {"Ra", {0,125,0,255}},
        {"Ac", {112,171,250,255}},
        {"Th", {0,186,255,255}},
        {"Pa", {0,161,255,255}},
        {"U", {0,143,255,255}},
        {"Np", {0,128,255,255}},
        {"Pu", {0,107,255,255}},
        {"Am", {84,92,242,255}},
        {"Cm", {120,92,227,255}},
        {"Bk", {138,79,227,255}},
        {"Cf", {161,54,212,255}},
        {"Es", {179,31,212,255}},
        {"Fm", {179,31,186,255}},
        {"Md", {179,13,166,255}},
        {"No", {189,13,135,255}},
        {"Lr", {199,0,102,255}},
        {"Rf", {204,0,89,255}},
        {"Db", {209,0,79,255}},
        {"Sg", {217,0,69,255}},
        {"Bh", {224,0,56,255}},
        {"Hs", {230,0,46,255}},
        {"Mt", {235,0,38,255}}
    };

    auto it = cpkColors.find(element);
    if (it != cpkColors.end())
        return it->second;
    else
        return GRAY; // fallback for unknown elements
}

inline Color VmdCpkAtomColor(const std::string& element) {
    static const std::unordered_map<std::string, Color> colors{
        {"H", {255, 255, 255, 255}}, {"C", {0, 255, 255, 255}},
        {"N", {0, 0, 255, 255}}, {"O", {255, 0, 0, 255}},
        {"F", {0, 255, 0, 255}}, {"P", {255, 165, 0, 255}},
        {"S", {255, 255, 0, 255}}, {"Cl", {0, 255, 0, 255}},
        {"Br", {165, 42, 42, 255}}, {"I", {148, 0, 148, 255}}
    };
    const auto it = colors.find(element);
    return it != colors.end() ? it->second : DefaultAtomColor(element);
}

inline Color AtomColor(MoleculeStyle style, const std::string& element) {
    if (style == MoleculeStyle::VmdCpk) return VmdCpkAtomColor(element);
    if (style == MoleculeStyle::PyMol) {
        // Colors used by Bobby Paton's PyMOL BallnStick preset.
        if (element == "C") return {217, 217, 217, 255};
        if (element == "H") return {250, 250, 250, 255};
        if (element == "N") return {128, 128, 255, 255};
    }
    return DefaultAtomColor(element);
}

inline Color DisplayAtomColor(MoleculeStyle style, const std::string& element, bool selected, bool measured) {
    if (measured) return MeasurementColor;
    return selected ? SelectionColor : AtomColor(style, element);
}

inline Color BondColor(MoleculeStyle style, const std::string& firstElement) {
    constexpr Color defaultBond{153, 153, 153, 255};
    if (style == MoleculeStyle::PyMol) return BLACK;
    return style == MoleculeStyle::VmdCpk ? VmdCpkAtomColor(firstElement) : defaultBond;
}

inline constexpr std::string_view MoleculeStyleName(MoleculeStyle style) {
    if (style == MoleculeStyle::PyMol) return "PyMOL";
    return style == MoleculeStyle::VmdCpk ? "VMD CPK" : "Default";
}
