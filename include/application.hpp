#pragma once

#include "app_state.hpp"
#include "imgui.h"
#include "models/environment.hpp"
#include "platform/platform_interface.hpp"
#include "themes.hpp"
#include "ui/sidebar.hpp"
#include "ui/tab_manager.hpp"
#include "utils/file_dialog.hpp"
#include <GLFW/glfw3.h>
#include <memory>
#include <vector>

class Application {
public:
    static Application& getInstance();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    // Main app life-cycle
    bool initialize();
    void run();
    void cleanup();

    // Getters for managers and state
    [[nodiscard]] TabManager* getTabManager() const {
        return tabManager.get();
    }
    [[nodiscard]] Sidebar* getSidebar() const {
        return sidebar.get();
    }
    [[nodiscard]] FileDialog* getFileDialog() const {
        return fileDialog.get();
    }
    [[nodiscard]] AppState* getAppState() const {
        return appState.get();
    }

    // Theme management
    [[nodiscard]] bool isDarkTheme() const {
        return darkTheme;
    }
    void setDarkTheme(bool dark);
    [[nodiscard]] const Theme::Colors& getCurrentColors() const;

    // Environment management
    [[nodiscard]] Environment* getActiveEnvironment() const {
        return activeEnvironment_;
    }
    void setActiveEnvironment(Environment* env) {
        activeEnvironment_ = env;
    }

    // UI state
    [[nodiscard]] bool isDockingLayoutInitialized() const {
        return dockingLayoutInitialized;
    }
    void setDockingLayoutInitialized(const bool initialized) {
        dockingLayoutInitialized = initialized;
    }
    void resetDockingLayout() {
        dockingLayoutInitialized = false;
    }

    // Window reference
    [[nodiscard]] GLFWwindow* getWindow() const {
        return window;
    }

    // Sidebar visibility
    [[nodiscard]] bool isSidebarVisible() const {
        return sidebarVisible;
    }
    void setSidebarVisible(const bool visible) {
        if (sidebarVisible != visible) {
            sidebarVisible = visible;
            targetSidebarWidth = visible ? 0.25f : 0.0f;
        }
    }

    // Workspace management
    [[nodiscard]] int getCurrentWorkspaceId() const {
        return currentWorkspaceId;
    }
    [[nodiscard]] std::string getCurrentWorkspaceName() const;
    void setCurrentWorkspace(int workspaceId);
    [[nodiscard]] std::vector<Workspace> getWorkspaces() const;
    int createWorkspace(const std::string& name, const std::string& description = "");
    bool deleteWorkspace(int workspaceId);

    // Open a request in a new tab
    void openRequest(const HttpRequest& request);
    void openNewRequest();

    // Platform-specific methods
#ifdef __APPLE__
    void onSidebarToggleClicked() const;
    [[nodiscard]] float getTitlebarHeight() const;
    void updateWorkspaceDropdown() const;
#endif

private:
    Application() = default;
    ~Application() = default;

    // Core components
    GLFWwindow* window = nullptr;
    std::unique_ptr<TabManager> tabManager;
    std::unique_ptr<Sidebar> sidebar;
    std::unique_ptr<FileDialog> fileDialog;
    std::unique_ptr<AppState> appState;
    std::unique_ptr<PlatformInterface> platform_;

    // Application state
    bool darkTheme = true;
    bool sidebarVisible = true;
    float sidebarWidth = 0.25f;
    float targetSidebarWidth = 0.25f;
    float animationSpeed = 12.0f;
    ImGuiID leftDockId = 0;
    ImGuiID centerDockId = 0;
    ImGuiID rightDockId = 0;
    bool dockingLayoutInitialized = false;

    // Environment
    Environment* activeEnvironment_ = nullptr;

    // Workspace
    int currentWorkspaceId = 1;

    // Private helper methods
    bool initializeGLFW();
    bool initializeImGui() const;
    static void setupFonts();
    void setupDockingLayout(ImGuiID dockSpaceId);
    void setupSidebarCallbacks();

public:
    void renderMainUI();
};
