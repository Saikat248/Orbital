#pragma once

#include "viewport/OrbViewWindow.h"

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

class MoleculeTabs {
public:
    void Setup();
    void Shutdown();
    bool Open(const std::string& path, std::string_view displayName = {});
    bool PasteXyz(std::string text);
    OrbViewWindow* Active() const {
        return activeView && activeView->CurrentFileType() != MoleculeFileType::Unknown ? activeView : nullptr;
    }
    bool IsClosingTab() const { return pendingClose != nullptr; }
    void Draw();

private:
    struct Tab {
        std::unique_ptr<OrbViewWindow> view;
        std::size_t id;
        std::string label;
    };

    void Load(ParsedMolecule molecule, std::string path, std::string_view title);
    void AddTab(std::unique_ptr<OrbViewWindow> view, std::string_view title);
    void Select(OrbViewWindow* view);
    void Close(OrbViewWindow* view);

    ShaderAssets assets;
    std::vector<Tab> tabs;
    OrbViewWindow* activeView = nullptr;
    OrbViewWindow* pendingClose = nullptr;
    std::size_t nextTabId = 0;
    bool selectActiveTab = false;
};
