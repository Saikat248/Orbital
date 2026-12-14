#pragma once

#include "MoleculeData.h"

Position3 CenterOfMolecule(const std::vector<Atom>& atoms);
float CalculateDistance(const Atom& a, const Atom& b);
float CalculateBondAngle(const Atom& a, const Atom& b, const Atom& c);
void CalculateBonds(const std::vector<Atom>& atoms, std::vector<Bond>& bonds, float tolerance);
float CalculateDihedralAngle(const Atom& a, const Atom& b, const Atom& c, const Atom& d);
