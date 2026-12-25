#include "WfnParser.h"

#include "OutputParserText.h"
#include "core/LengthUnits.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <locale>
#include <sstream>
#include <utility>

namespace {
using OutputParserText::Trim;

bool ReadLine(std::istream& file, std::string& line) {
    while (std::getline(file, line)) {
        if (line.ends_with('\r')) line.pop_back();
        if (!Trim(line).empty()) return true;
    }
    return false;
}

void NormalizeExponents(std::string& line) {
    std::ranges::replace(line, 'D', 'E');
    std::ranges::replace(line, 'd', 'e');
}

template<class T>
bool ReadNumbers(std::string_view line, std::vector<T>& values, std::size_t count) {
    std::istringstream input{std::string(line)};
    input.imbue(std::locale::classic());
    while (input >> std::ws && !input.eof()) {
        T value{};
        if (values.size() == count || !(input >> value)) return false;
        values.push_back(value);
    }
    return true;
}

template<class T>
bool ReadBlock(std::istream& file, std::string_view label, std::size_t prefixWidth,
               std::size_t fieldWidth, std::size_t count, std::vector<T>& values) {
    std::string line;
    while (values.size() < count) {
        if (!ReadLine(file, line)) return false;
        if (label == "EXPONENTS" || label.empty()) NormalizeExponents(line);
        auto text = Trim(line);
        std::size_t start = 0;
        if (!label.empty()) {
            const bool centerLabel = label == "CENTRE ASSIGNMENTS" && text.starts_with("CENTER ASSIGNMENTS");
            if (centerLabel || text.starts_with(label)) {
                const auto labelStart = static_cast<std::size_t>(text.data() - line.data());
                text.remove_prefix(label.size());
                start = labelStart + prefixWidth;
                if (start > line.size() || !Trim(std::string_view(line).substr(labelStart + label.size(),
                                                                            prefixWidth - label.size())).empty())
                    start = line.size();
            } else {
                if (values.empty()) return false;
                start = prefixWidth;
                if (start > line.size() || !Trim(std::string_view(line).substr(0, start)).empty())
                    start = line.size();
            }
        }

        // WFN writers use fixed-width fields. Adjacent full-width integers
        // can have no separating whitespace.
        std::vector<T> row;
        bool fixed = start < line.size() && (line.size() - start) % fieldWidth == 0;
        if (fixed) {
            for (std::size_t pos = start; pos < line.size(); pos += fieldWidth) {
                const auto field = std::string_view(line).substr(pos, fieldWidth);
                if (Trim(field).empty()) continue;
                const auto before = row.size();
                if (!ReadNumbers(field, row, count - values.size()) || row.size() != before + 1) {
                    fixed = false;
                    break;
                }
            }
        }
        if (!fixed || row.empty()) {
            row.clear();
            if (!ReadNumbers(text, row, count - values.size()) || row.empty()) return false;
        }
        values.insert(values.end(), row.begin(), row.end());
    }
    return true;
}

std::optional<std::array<int, 3>> CartesianPowers(int type) {
    // WFN primitive types 1–35 use the format's explicit S through G order.
    constexpr std::array<std::array<int, 3>, 35> powers{{
        {0,0,0},
        {1,0,0}, {0,1,0}, {0,0,1},
        {2,0,0}, {0,2,0}, {0,0,2}, {1,1,0}, {1,0,1}, {0,1,1},
        {3,0,0}, {0,3,0}, {0,0,3}, {2,1,0}, {2,0,1}, {0,2,1}, {1,2,0}, {1,0,2}, {0,1,2}, {1,1,1},
        {4,0,0}, {0,4,0}, {0,0,4}, {3,1,0}, {3,0,1}, {1,3,0}, {0,3,1}, {1,0,3}, {0,1,3},
        {2,2,0}, {2,0,2}, {0,2,2}, {2,1,1}, {1,2,1}, {1,1,2},
    }};
    if (type >= 1 && type <= 35) return powers[type - 1];
    int code = 36;
    for (int x = 0; x <= 5; ++x)
        for (int y = 0; y <= 5 - x; ++y, ++code)
            if (code == type) return std::array{x, y, 5 - x - y};
    return std::nullopt;
}

bool ReadCenter(const std::string& line, Atom& atom, std::array<double, 3>& center) {
    const auto close = line.find(')');
    if (close == std::string::npos) return false;

    for (const unsigned char ch : Trim(line)) {
        if (!std::isalpha(ch)) break;
        atom.type.push_back(static_cast<char>(atom.type.empty() ? std::toupper(ch) : std::tolower(ch)));
    }
    if (atom.type.empty()) return false;

    const auto coordinates = std::string_view(line).substr(close + 1);
    auto fields = coordinates.substr(0, coordinates.find("CHARGE"));
    std::string text(fields);
    NormalizeExponents(text);
    std::vector<double> values;
    if (!ReadNumbers(text, values, 3) || values.size() != 3) {
        if (coordinates.size() < 37) return false;
        values.clear();
        for (std::size_t i = 0; i < 3; ++i)
            if (!ReadNumbers(coordinates.substr(1 + 12 * i, 12), values, i + 1)) return false;
        if (values.size() != 3) return false;
    }
    for (std::size_t i = 0; i < 3; ++i) {
        if (!std::isfinite(values[i]) || std::abs(values[i]) > std::numeric_limits<float>::max())
            return false;
        center[i] = values[i];
    }
    atom.x = static_cast<float>(center[0] * BohrToAngstrom);
    atom.y = static_cast<float>(center[1] * BohrToAngstrom);
    atom.z = static_cast<float>(center[2] * BohrToAngstrom);
    return true;
}

bool ReadOrbitalHeader(const std::string& line, double& occupation) {
    const auto label = line.find("OCC");
    const auto equals = label == std::string::npos ? label : line.find('=', label);
    if (!Trim(line).starts_with("MO") || equals == std::string::npos) return false;
    std::string fields = line.substr(equals + 1);
    NormalizeExponents(fields);
    std::istringstream input(fields);
    input.imbue(std::locale::classic());
    return (input >> occupation) && std::isfinite(occupation) && occupation >= 0.0;
}
}

std::optional<ParsedMolecule> ParseWfn(std::istream& file) {
    std::string line;
    if (!std::getline(file, line) || !ReadLine(file, line)) return std::nullopt;
    std::istringstream header(line);
    int orbitals = 0, primitives = 0, centers = 0;
    std::string basis, mol, orbitalLabel, primitiveLabel, nuclei;
    if (!(header >> basis >> orbitals >> mol >> orbitalLabel >> primitives >> primitiveLabel >> centers >> nuclei) ||
        basis != "GAUSSIAN" || mol != "MOL" || orbitalLabel != "ORBITALS" || primitiveLabel != "PRIMITIVES" ||
        nuclei != "NUCLEI" || orbitals <= 0 || primitives <= 0 || centers <= 0 ||
        static_cast<long long>(orbitals) * primitives > 20'000'000)
        return std::nullopt;

    CartesianGaussianWavefunction wavefunction;
    std::vector<Atom> atoms;
    for (int i = 0; i < centers; ++i) {
        Atom atom{};
        std::array<double, 3> center;
        if (!ReadLine(file, line) || !ReadCenter(line, atom, center)) return std::nullopt;
        atoms.push_back(std::move(atom));
        wavefunction.centersBohr.push_back(center);
    }

    std::vector<int> assignments, types;
    std::vector<double> exponents;
    if (!ReadBlock(file, "CENTRE ASSIGNMENTS", 20, 3, primitives, assignments) ||
        !ReadBlock(file, "TYPE ASSIGNMENTS", 20, 3, primitives, types) ||
        !ReadBlock(file, "EXPONENTS", 10, 14, primitives, exponents)) return std::nullopt;

    for (int i = 0; i < primitives; ++i) {
        const auto powers = CartesianPowers(types[i]);
        if (!powers || assignments[i] <= 0 || assignments[i] > centers ||
            !std::isfinite(exponents[i]) || exponents[i] <= 0) return std::nullopt;
        wavefunction.primitives.push_back({static_cast<std::size_t>(assignments[i] - 1), *powers, exponents[i]});
    }

    for (int i = 0; i < orbitals; ++i) {
        CartesianGaussianOrbital orbital{};
        if (!ReadLine(file, line) || !ReadOrbitalHeader(line, orbital.occupation) ||
            !ReadBlock(file, "", 0, 16, primitives, orbital.coefficients) ||
            !std::ranges::all_of(orbital.coefficients, [](double value) { return std::isfinite(value); }))
            return std::nullopt;
        if (orbital.occupation > 0) wavefunction.orbitals.push_back(std::move(orbital));
    }
    if (!ReadLine(file, line) || Trim(line) != "END DATA" || wavefunction.orbitals.empty()) return std::nullopt;

    std::optional<double> energy;
    while (ReadLine(file, line)) {
        const auto text = Trim(line);
        if (text == "[Cell]" || text == "[cell]" || text == "[CELL]") return std::nullopt;
        const auto energyLabel = text.find("ENERGY");
        if (!energy && energyLabel != std::string_view::npos) {
            const auto equals = text.find('=', energyLabel);
            if (equals == std::string_view::npos) continue;
            std::string fields(text.substr(equals + 1));
            NormalizeExponents(fields);
            std::istringstream input(fields);
            input.imbue(std::locale::classic());
            double value = 0;
            if (input >> value && std::isfinite(value)) energy = value;
        }
    }

    ParsedMolecule molecule{MoleculeFileType::Wfn, {{{std::move(atoms), energy}}}, {}, {}};
    molecule.analysis.cartesianWavefunction = std::move(wavefunction);
    return molecule;
}
