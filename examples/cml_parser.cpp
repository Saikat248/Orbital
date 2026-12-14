#include <iostream>
#include <libxml/parser.h>
#include <libxml/tree.h>
#include <string>
#include <vector>

// This Code is for testing CML parsing for the visualizer written in Data
// Oriented Design

struct MoleculeData {
  std::vector<std::string> atom_ids;
  std::vector<std::string> elements;
  std::vector<double> x, y, z;

  std::vector<std::string> bond_atom1;
  std::vector<std::string> bond_atom2;
  std::vector<std::string> bond_order;
};

// Note: This Parser still don;t parse formal charge and hydrogen count tose
// were present in some openbabel xml file format
void ParseCML(const std::string &filename, MoleculeData &mol) {

  xmlDocPtr doc = xmlReadFile(filename.c_str(), nullptr, 0);
  if (!doc) {
    std::cerr << "Error: Could not parse " << filename << std::endl;
    return;
  }

  xmlNodePtr root = xmlDocGetRootElement(doc);
  if (!root || (xmlStrcmp(root->name, BAD_CAST "cml") &&
                xmlStrcmp(root->name, BAD_CAST "molecule"))) {
    std::cout << "Root element name: " << root->name << std::endl;
    std::cerr << "Error: Not a valid CML file." << std::endl;
    xmlFreeDoc(doc);
    return;
  }

  // Handle both cases: <cml><molecule>...</molecule></cml> or
  // <molecule>...</molecule>
  xmlNodePtr molNode = nullptr;
  if (!xmlStrcmp(root->name, BAD_CAST "molecule")) {
    molNode = root;
  } else {
    for (xmlNodePtr n = root->children; n; n = n->next) {
      if (n->type == XML_ELEMENT_NODE &&
          !xmlStrcmp(n->name, BAD_CAST "molecule")) {
        molNode = n;
        break;
      }
    }
  }

  if (!molNode) {
    std::cerr << "No <molecule> node found." << std::endl;
    xmlFreeDoc(doc);
    return;
  }

  // ROOT is the molecule tag
  for (xmlNodePtr node = molNode->children; node; node = node->next) {
    if (node->type != XML_ELEMENT_NODE)
      continue;

    // ----- AtomArray ------
    if (!xmlStrcmp(node->name, BAD_CAST "atomArray")) {
      for (xmlNodePtr atomNode = node->children; atomNode;
           atomNode = atomNode->next) {
        if (atomNode->type != XML_ELEMENT_NODE ||
            xmlStrcmp(atomNode->name, BAD_CAST "atom"))
          continue;
        xmlChar *id = xmlGetProp(atomNode, BAD_CAST "id");
        xmlChar *el = xmlGetProp(atomNode, BAD_CAST "elementType");
        xmlChar *x3 = xmlGetProp(atomNode, BAD_CAST "x3");
        xmlChar *y3 = xmlGetProp(atomNode, BAD_CAST "y3");
        xmlChar *z3 = xmlGetProp(atomNode, BAD_CAST "z3");

        mol.atom_ids.push_back(id ? (const char *)id : "");
        mol.elements.push_back(el ? (const char *)el : "");
        mol.x.push_back(x3 ? atof((const char *)x3) : 0.0);
        mol.y.push_back(y3 ? atof((const char *)y3) : 0.0);
        mol.z.push_back(z3 ? atof((const char *)z3) : 0.0);

        xmlFree(id);
        xmlFree(el);
        xmlFree(x3);
        xmlFree(y3);
        xmlFree(z3);
      }
    }

    // ---- BondArray ----

    if (!xmlStrcmp(node->name, BAD_CAST "bondArray")) {
      for (xmlNodePtr bondNode = node->children; bondNode;
           bondNode = bondNode->next) {
        if (bondNode->type != XML_ELEMENT_NODE ||
            xmlStrcmp(bondNode->name, BAD_CAST "bond"))
          continue;

        xmlChar *arefs = xmlGetProp(bondNode, BAD_CAST "atomRefs2");
        xmlChar *order = xmlGetProp(bondNode, BAD_CAST "order");

        std::string a1, a2;
        if (arefs) {
          std::string refs = (const char *)arefs;
          size_t spacePosition = refs.find(" ");
          if (spacePosition != std::string::npos) {
            a1 = refs.substr(0, spacePosition);
            a2 = refs.substr(spacePosition + 1);
          }
        }

        mol.bond_atom1.push_back(a1);
        mol.bond_atom2.push_back(a2);
        mol.bond_order.push_back(order ? (const char *)order : "1");

        xmlFree(arefs);
        xmlFree(order);
      }
    }
  }

  xmlFreeDoc(doc);
}

int main(int argc, char** argv) {

  MoleculeData mol;
  ParseCML(argc > 1 ? argv[1] : "tests/fixtures/bigmol.cml", mol);

  std::cout << "Loaded " << mol.atom_ids.size() << " atoms\n";
  for (size_t i = 0; i < mol.atom_ids.size(); ++i)
    std::cout << mol.atom_ids[i] << " " << mol.elements[i] << " " << mol.x[i]
              << " " << mol.y[i] << " " << mol.z[i] << "\n";

  std::cout << "\nLoaded " << mol.bond_atom1.size() << " bonds\n";
  std::cout << std::endl;
  for (size_t i = 0; i < mol.bond_atom1.size(); ++i)
    std::cout << mol.bond_atom1[i] << " - " << mol.bond_atom2[i] << " (order "
              << mol.bond_order[i] << ")\n";

  std::cout << "This is a test" << std::endl;
  return 0;
}
