//
// Created by Saikat Roy on 29/06/25.
//

#include <unordered_map>
#include <string>
#include "raylib.h"
#ifndef ATOMIC_DATA_H
#define ATOMIC_DATA_H


inline float getAtomicRadius(const std::string& atomType) {
    float scale = 40.0f;
    // Covalent radii in picometers (pm) scaled down
    if (atomType == "H")  return 53.0f  / scale;  // Hydrogen
    if (atomType == "He") return 31.0f  / scale;  // Helium
    if (atomType == "Li") return 167.0f / scale;  // Lithium
    if (atomType == "Be") return 112.0f / scale;  // Beryllium
    if (atomType == "B")  return 87.0f  / scale;  // Boron
    if (atomType == "C")  return 67.0f  / scale;  // Carbon
    if (atomType == "N")  return 56.0f  / scale;  // Nitrogen
    if (atomType == "O")  return 48.0f  / scale;  // Oxygen
    if (atomType == "F")  return 42.0f  / scale;  // Fluorine
    if (atomType == "Ne") return 38.0f  / scale;  // Neon
    if (atomType == "Na") return 190.0f / scale;  // Sodium
    if (atomType == "Mg") return 145.0f / scale;  // Magnesium
    if (atomType == "Al") return 118.0f / scale;  // Aluminum
    if (atomType == "Si") return 111.0f / scale;  // Silicon
    if (atomType == "P")  return 98.0f  / scale;  // Phosphorus
    if (atomType == "S")  return 88.0f  / scale;  // Sulfur
    if (atomType == "Cl") return 79.0f  / scale;  // Chlorine
    if (atomType == "Ar") return 71.0f  / scale;  // Argon
    if (atomType == "K")  return 243.0f / scale;  // Potassium
    if (atomType == "Ca") return 194.0f / scale;  // Calcium
    if (atomType == "Sc") return 184.0f / scale;  // Scandium
    if (atomType == "Ti") return 176.0f / scale;  // Titanium
    if (atomType == "V")  return 171.0f / scale;  // Vanadium
    if (atomType == "Cr") return 166.0f / scale;  // Chromium
    if (atomType == "Mn") return 161.0f / scale;  // Manganese
    if (atomType == "Fe") return 156.0f / scale;  // Iron
    if (atomType == "Co") return 152.0f / scale;  // Cobalt
    if (atomType == "Ni") return 149.0f / scale;  // Nickel
    if (atomType == "Cu") return 145.0f / scale;  // Copper
    if (atomType == "Zn") return 142.0f / scale;  // Zinc
    if (atomType == "Ga") return 136.0f / scale;  // Gallium
    if (atomType == "Ge") return 125.0f / scale;  // Germanium
    if (atomType == "As") return 114.0f / scale;  // Arsenic
    if (atomType == "Se") return 103.0f / scale;  // Selenium
    if (atomType == "Br") return 94.0f  / scale;  // Bromine
    if (atomType == "Kr") return 88.0f  / scale;  // Krypton
    if (atomType == "Rb") return 265.0f / scale;  // Rubidium
    if (atomType == "Sr") return 219.0f / scale;  // Strontium
    if (atomType == "Y")  return 212.0f / scale;  // Yttrium
    if (atomType == "Zr") return 206.0f / scale;  // Zirconium
    if (atomType == "Nb") return 198.0f / scale;  // Niobium
    if (atomType == "Mo") return 190.0f / scale;  // Molybdenum
    if (atomType == "Tc") return 183.0f / scale;  // Technetium
    if (atomType == "Ru") return 178.0f / scale;  // Ruthenium
    if (atomType == "Rh") return 173.0f / scale;  // Rhodium
    if (atomType == "Pd") return 169.0f / scale;  // Palladium
    if (atomType == "Ag") return 165.0f / scale;  // Silver
    if (atomType == "Cd") return 161.0f / scale;  // Cadmium
    if (atomType == "In") return 156.0f / scale;  // Indium
    if (atomType == "Sn") return 145.0f / scale;  // Tin
    if (atomType == "Sb") return 133.0f / scale;  // Antimony
    if (atomType == "Te") return 123.0f / scale;  // Tellurium
    if (atomType == "I")  return 115.0f / scale;  // Iodine
    if (atomType == "Xe") return 108.0f / scale;  // Xenon
    if (atomType == "Cs") return 298.0f / scale;  // Cesium
    if (atomType == "Ba") return 253.0f / scale;  // Barium
    if (atomType == "La") return 226.0f / scale;  // Lanthanum
    if (atomType == "Ce") return 210.0f / scale;  // Cerium
    if (atomType == "Pr") return 247.0f / scale;  // Praseodymium
    if (atomType == "Nd") return 206.0f / scale;  // Neodymium
    if (atomType == "Pm") return 205.0f / scale;  // Promethium
    if (atomType == "Sm") return 238.0f / scale;  // Samarium
    if (atomType == "Eu") return 231.0f / scale;  // Europium
    if (atomType == "Gd") return 233.0f / scale;  // Gadolinium
    if (atomType == "Tb") return 225.0f / scale;  // Terbium
    if (atomType == "Dy") return 228.0f / scale;  // Dysprosium
    if (atomType == "Ho") return 226.0f / scale;  // Holmium
    if (atomType == "Er") return 226.0f / scale;  // Erbium
    if (atomType == "Tm") return 222.0f / scale;  // Thulium
    if (atomType == "Yb") return 222.0f / scale;  // Ytterbium
    if (atomType == "Lu") return 217.0f / scale;  // Lutetium
    if (atomType == "Hf") return 208.0f / scale;  // Hafnium
    if (atomType == "Ta") return 200.0f / scale;  // Tantalum
    if (atomType == "W")  return 193.0f / scale;  // Tungsten
    if (atomType == "Re") return 188.0f / scale;  // Rhenium
    if (atomType == "Os") return 185.0f / scale;  // Osmium
    if (atomType == "Ir") return 180.0f / scale;  // Iridium
    if (atomType == "Pt") return 177.0f / scale;  // Platinum
    if (atomType == "Au") return 174.0f / scale;  // Gold
    if (atomType == "Hg") return 171.0f / scale;  // Mercury
    if (atomType == "Tl") return 156.0f / scale;  // Thallium
    if (atomType == "Pb") return 154.0f / scale;  // Lead
    if (atomType == "Bi") return 143.0f / scale;  // Bismuth
    if (atomType == "Po") return 135.0f / scale;  // Polonium
    if (atomType == "At") return 127.0f / scale;  // Astatine
    if (atomType == "Rn") return 120.0f / scale;  // Radon
    if (atomType == "Fr") return 348.0f / scale;  // Francium
    if (atomType == "Ra") return 283.0f / scale;  // Radium
    if (atomType == "Ac") return 260.0f / scale;  // Actinium
    if (atomType == "Th") return 237.0f / scale;  // Thorium
    if (atomType == "Pa") return 243.0f / scale;  // Protactinium
    if (atomType == "U")  return 240.0f / scale;  // Uranium
    if (atomType == "Np") return 221.0f / scale;  // Neptunium
    if (atomType == "Pu") return 243.0f / scale;  // Plutonium
    if (atomType == "Am") return 244.0f / scale;  // Americium
    if (atomType == "Cm") return 245.0f / scale;  // Curium
    if (atomType == "Bk") return 246.0f / scale;  // Berkelium
    if (atomType == "Cf") return 247.0f / scale;  // Californium
    if (atomType == "Es") return 248.0f / scale;  // Einsteinium
    if (atomType == "Fm") return 249.0f / scale;  // Fermium
    if (atomType == "Md") return 250.0f / scale;  // Mendelevium
    if (atomType == "No") return 251.0f / scale;  // Nobelium
    if (atomType == "Lr") return 252.0f / scale;  // Lawrencium

    // Default radius for unknown or unsupported atoms
    return 150.0f / scale;
}


inline  Color getColorForAtom(const std::string& element) {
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
#endif //ATOMIC_DATA_H
