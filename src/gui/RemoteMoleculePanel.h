#pragma once

class MoleculeTabs;

void RegisterRemoteMoleculeSettings();
bool IsRemoteMoleculePanelOpen();
void ToggleRemoteMoleculePanel();
void UpdateRemoteMoleculePanel(MoleculeTabs& tabs, bool canImport);
void DrawRemoteMoleculePanel();
