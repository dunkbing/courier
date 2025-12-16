#include "ui/tab_manager.hpp"
#include "application.hpp"
#include "imgui.h"
#include <algorithm>

void TabManager::addTab(const std::shared_ptr<Tab>& tab) {
    tabs.push_back(tab);
    tab->setShouldFocus(true);

    // Force docking layout to be rebuilt to include the new tab
    auto& app = Application::getInstance();
    app.resetDockingLayout();
}

void TabManager::removeTab(const std::shared_ptr<Tab>& tab) {
    const auto it = std::ranges::find(tabs, tab);
    if (it != tabs.end()) {
        tabs.erase(it);
    }
}

void TabManager::closeTabByName(const std::string& name) {
    const auto it = std::ranges::find_if(
        tabs, [&name](const std::shared_ptr<Tab>& tab) { return tab->getName() == name; });

    if (it != tabs.end()) {
        tabs.erase(it);
    }
}

void TabManager::closeTabById(const std::string& id) {
    const auto it = std::ranges::find_if(
        tabs, [&id](const std::shared_ptr<Tab>& tab) { return tab->getId() == id; });

    if (it != tabs.end()) {
        tabs.erase(it);
    }
}

void TabManager::closeAllTabs() {
    tabs.clear();
}

bool TabManager::hasTabWithId(const std::string& id) const {
    return std::ranges::any_of(
        tabs, [&id](const std::shared_ptr<Tab>& tab) { return tab->getId() == id; });
}

bool TabManager::hasTabWithName(const std::string& name) const {
    return std::ranges::any_of(
        tabs, [&name](const std::shared_ptr<Tab>& tab) { return tab->getName() == name; });
}

std::shared_ptr<Tab> TabManager::findTabById(const std::string& id) const {
    const auto it = std::ranges::find_if(
        tabs, [&id](const std::shared_ptr<Tab>& tab) { return tab->getId() == id; });
    return (it != tabs.end()) ? *it : nullptr;
}

std::shared_ptr<Tab> TabManager::findTabByName(const std::string& name) const {
    const auto it = std::ranges::find_if(
        tabs, [&name](const std::shared_ptr<Tab>& tab) { return tab->getName() == name; });
    return (it != tabs.end()) ? *it : nullptr;
}

void TabManager::renderTabs() {
    // Render each tab as a separate dockable window
    for (auto it = tabs.begin(); it != tabs.end();) {
        const auto& tab = *it;

        // Handle tab focusing by setting next window focus
        if (tab->shouldFocus()) {
            ImGui::SetNextWindowFocus();
            tab->setShouldFocus(false);
        }

        bool isOpen = tab->isOpen();

        // Create a dockable window for each tab
        // Use name###id format to allow same name with different IDs
        const std::string windowId = tab->getName() + "###" + tab->getId();

        constexpr ImGuiWindowFlags windowFlags = ImGuiWindowFlags_NoTitleBar |
                                                 ImGuiWindowFlags_NoScrollbar |
                                                 ImGuiWindowFlags_NoScrollWithMouse;

        if (ImGui::Begin(windowId.c_str(), &isOpen, windowFlags)) {
            tab->render();
        }
        ImGui::End();

        // Update tab open state
        tab->setOpen(isOpen);

        if (!isOpen) {
            it = tabs.erase(it);
        } else {
            ++it;
        }
    }
}
