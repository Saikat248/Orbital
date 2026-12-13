#pragma once

#include <string>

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
