#pragma once

#include "ui/tab/tab.hpp"
#include <memory>
#include <string>
#include <vector>

class TabManager {
public:
    TabManager() = default;
    ~TabManager() = default;

    // Tab management
    void addTab(const std::shared_ptr<Tab>& tab);
    void removeTab(const std::shared_ptr<Tab>& tab);
    void closeTab(const std::string& name);
    void closeAllTabs();

    // Tab queries
    bool hasTab(const std::string& name) const;
    bool isEmpty() const {
        return tabs.empty();
    }
    size_t getTabCount() const {
        return tabs.size();
    }

    const std::vector<std::shared_ptr<Tab>>& getTabs() const {
        return tabs;
    }

    // UI rendering
    void renderTabs();

private:
    std::vector<std::shared_ptr<Tab>> tabs;
};
