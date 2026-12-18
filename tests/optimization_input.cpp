#include "core/OptimizationInput.h"

#include <iostream>
#include <limits>

int main() {
    const std::vector<Atom> atoms{{"Cl", -0.25f, 0.0f, 0.5f}, {"H", 1.25f, -12.75f, 0.125f}};
    const std::string coordinates =
        "  Cl    -0.25000000    0.00000000    0.50000000\n"
        "  H      1.25000000  -12.75000000    0.12500000\n";
    const std::string orca = BuildOptimizationInput(OptimizationProgram::Orca, atoms, -1, 2);
    const std::string qchem = BuildOptimizationInput(OptimizationProgram::QChem, atoms, 0, 1);
    if (orca != "! B3LYP def2-SVP Opt\n\n* xyz -1 2\n" + coordinates + "*\n" ||
        qchem != "$molecule\n0 1\n" + coordinates +
                 "$end\n\n$rem\n  JOBTYPE OPT\n  METHOD B3LYP\n  BASIS def2-SVP\n$end\n") {
        std::cerr << "Expected program-specific DFT input with aligned coordinates in the original atom order\n";
        return 1;
    }

    const std::vector<Atom> invalidAtoms{{"$end", 0.0f, 0.0f, 0.0f}};
    const std::vector<Atom> invalidCoordinates{{"H", std::numeric_limits<float>::infinity(), 0.0f, 0.0f}};
    if (!BuildOptimizationInput(OptimizationProgram::Orca, {}, 0, 1).empty() ||
        !BuildOptimizationInput(OptimizationProgram::Orca, atoms, 0, 0).empty() ||
        !BuildOptimizationInput(OptimizationProgram::QChem, invalidAtoms, 0, 1).empty() ||
        !BuildOptimizationInput(OptimizationProgram::QChem, invalidCoordinates, 0, 1).empty()) {
        std::cerr << "Expected invalid input to be rejected\n";
        return 1;
    }
}
