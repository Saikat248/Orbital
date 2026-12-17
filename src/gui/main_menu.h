#pragma once

#ifdef __EMSCRIPTEN__
void InitializeBrowserMoleculeImport();
#endif

class OrbViewWindow;
class MoleculeTabs;

void OpenMoleculePicker(const OrbViewWindow* view);
bool DrawMenus(MoleculeTabs& tabs);
