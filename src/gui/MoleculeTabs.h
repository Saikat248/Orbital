#pragma once

#include "viewport/OrbViewWindow.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

class MoleculeTabs {
public:
    void Setup();
    void Shutdown();
    bool Open(const std::string& path);
    OrbViewWindow* Active() const { return activeView; }
    bool IsClosingTab() const { return pendingClose != nullptr; }
    void Draw();

private:
    struct Tab {
        std::unique_ptr<OrbViewWindow> view;
        std::string label;
    };

    void Select(OrbViewWindow* view);
    void Close(OrbViewWindow* view);

    ShaderAssets assets;
    std::vector<Tab> tabs;
    OrbViewWindow* activeView = nullptr;
    OrbViewWindow* pendingClose = nullptr;
    std::size_t nextTabId = 0;
    bool selectActiveTab = false;
};
