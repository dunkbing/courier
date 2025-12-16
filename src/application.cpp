#include "application.hpp"
#include "im_anim.h"
#include "imgui_impl_glfw.h"
#include "platform/default_platform.hpp"
#include "platform/macos_platform.hpp"
#include "themes.hpp"
#include "ui/tab/request_tab.hpp"
#include "utils/file_dialog.hpp"
#include <algorithm>
#include <csignal>
#include <imgui_internal.h>
#include <iostream>

#if defined(__linux__) || defined(_WIN32)
#include "imgui_impl_opengl3.h"
#endif

#include "embedded_fonts.hpp"

static void signal_handler(const int signal) {
    if (signal == SIGTERM || signal == SIGINT) {
        Application::getInstance().cleanup();
        exit(0);
    }
}

Application& Application::getInstance() {
    static Application instance;
    return instance;
}

namespace {
    constexpr double kIdleActivationDelaySeconds = 0.25;
    constexpr double kMinimumWaitSeconds = 1.0 / 120.0;
    constexpr double kMaximumWaitSeconds = 0.2;

    bool isImGuiUserActive() {
        ImGuiIO& io = ImGui::GetIO();

        if (ImGui::IsAnyItemActive() || ImGui::IsAnyItemFocused() || ImGui::IsAnyItemHovered()) {
            return true;
        }

        if (ImGuiContext* ctx = ImGui::GetCurrentContext()) {
            if (ctx->MovingWindow != nullptr || ctx->DragDropActive) {
                return true;
            }

            if (ctx->LastActiveId != 0 && ctx->LastActiveIdTimer < 0.05f) {
                return true;
            }
        }

        const ImVec2 mouseDelta = io.MouseDelta;
        if (mouseDelta.x != 0.0f || mouseDelta.y != 0.0f || io.MouseWheel != 0.0f ||
            io.MouseWheelH != 0.0f) {
            return true;
        }

        for (bool down : io.MouseDown) {
            if (down) {
                return true;
            }
        }

        for (int key = ImGuiKey_NamedKey_BEGIN; key < ImGuiKey_NamedKey_END; ++key) {
            const ImGuiKeyData* keyData = ImGui::GetKeyData(static_cast<ImGuiKey>(key));
            if (keyData != nullptr && (keyData->Down || keyData->DownDuration == 0.0f)) {
                return true;
            }
        }

        if (io.InputQueueCharacters.Size > 0) {
            return true;
        }

        return false;
    }
} // namespace

bool Application::initialize() {
    std::cout << "ImGui version: " << IMGUI_VERSION << std::endl;
    std::cout << "Starting Courier..." << std::endl;

    if (!initializeGLFW()) {
        return false;
    }

    // Initialize platform-specific components
#ifdef __APPLE__
    platform_ = std::make_unique<MacOSPlatform>(this);
#else
    platform_ = std::make_unique<DefaultPlatform>(this);
#endif

    if (!platform_->initializePlatform(window)) {
        std::cerr << "Failed to initialize platform" << std::endl;
        return false;
    }

    if (!initializeImGui()) {
        return false;
    }

    // Initialize NFD
    if (!FileDialog::initialize()) {
        std::cerr << "Failed to initialize Native File Dialog" << std::endl;
        return false;
    }

    // Create managers
    tabManager = std::make_unique<TabManager>();
    sidebar = std::make_unique<Sidebar>();
    fileDialog = std::make_unique<FileDialog>();

    // Initialize app state
    appState = std::make_unique<AppState>();
    if (!appState->initialize()) {
        std::cerr << "Failed to initialize app state" << std::endl;
        return false;
    }

    // Restore current workspace from settings
    const std::string workspaceIdStr = appState->getSetting("current_workspace", "1");
    currentWorkspaceId = std::stoi(workspaceIdStr);

    // Get active environment
    activeEnvironment_ = appState->getActiveEnvironment(currentWorkspaceId);

    // Setup sidebar callbacks
    setupSidebarCallbacks();

    // Register signal handler
    signal(SIGTERM, signal_handler);
    signal(SIGINT, signal_handler);

    // Setup title bar after window creation
    platform_->setupTitlebar();

#ifdef __APPLE__
    updateWorkspaceDropdown();
#endif

#ifdef __APPLE__
    std::cout << "Application initialized successfully (with Metal backend)" << std::endl;
#else
    std::cout << "Application initialized successfully (with OpenGL backend)" << std::endl;
#endif
    return true;
}

void Application::setupSidebarCallbacks() {
    if (!sidebar)
        return;

    sidebar->setOnRequestOpen([this](const HttpRequest& request) { openRequest(request); });

    sidebar->setOnRequestNew([this](const HttpRequest& request) { openRequest(request); });

    sidebar->setOnEnvironmentChange([this](const Environment& env) {
        if (env.id.empty()) {
            activeEnvironment_ = nullptr;
        } else {
            activeEnvironment_ = appState->getActiveEnvironment(currentWorkspaceId);
        }
    });
}

void Application::openRequest(const HttpRequest& request) {
    // Check if a tab with this request ID already exists
    if (!request.id.empty()) {
        auto existingTab = tabManager->findTabById(request.id);
        if (existingTab) {
            existingTab->setShouldFocus(true);
            return;
        }
    }

    auto req = std::make_shared<HttpRequest>(request);
    auto tab =
        std::make_shared<RequestTab>(request.name.empty() ? "New Request" : request.name, req);
    tab->setEnvironment(activeEnvironment_);
    tabManager->addTab(tab);
}

void Application::openNewRequest() {
    auto tab = std::make_shared<RequestTab>("New Request");
    tab->setEnvironment(activeEnvironment_);
    tabManager->addTab(tab);
}

void Application::run() {
#if defined(__linux__) || defined(_WIN32)
    glClearColor(darkTheme ? 0.110f : 0.957f, darkTheme ? 0.110f : 0.957f,
                 darkTheme ? 0.137f : 0.957f, 0.98f);
#endif

    double lastInteractionTime = glfwGetTime();

    while (!glfwWindowShouldClose(window)) {
        const double frameStart = glfwGetTime();
        const double timeSinceInteraction = frameStart - lastInteractionTime;

        double waitTimeout = 0.0;
        const bool allowIdle = (timeSinceInteraction >= kIdleActivationDelaySeconds);
        if (allowIdle) {
            const double idleTime =
                std::max(0.0, timeSinceInteraction - kIdleActivationDelaySeconds);
            waitTimeout = std::clamp(idleTime, kMinimumWaitSeconds, kMaximumWaitSeconds);
        }

        if (waitTimeout > 0.0) {
            glfwWaitEventsTimeout(waitTimeout);
        } else {
            glfwPollEvents();
        }

#ifdef __APPLE__
        platform_->renderFrame();
#elif defined(__linux__) || defined(_WIN32)
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        renderMainUI();

        ImGui::Render();

        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
#endif

        const bool userActive = isImGuiUserActive();

        if (userActive) {
            lastInteractionTime = glfwGetTime();
        }
    }
}

void Application::cleanup() {
    std::cout << "Cleaning up Courier..." << std::endl;

    // Cleanup components
    tabManager.reset();
    sidebar.reset();
    fileDialog.reset();
    std::cout << "Components cleaned up" << std::endl;

    // Cleanup NFD
    FileDialog::cleanup();
    std::cout << "File dialog cleaned up" << std::endl;

    if (platform_) {
        platform_->shutdownImGui();
        platform_->cleanup();
        platform_.reset();
    }
    ImGui_ImplGlfw_Shutdown();
    std::cout << "ImGui GLFW backend shutdown" << std::endl;
    ImGui::DestroyContext();
    std::cout << "ImGui context destroyed" << std::endl;

    if (window) {
        glfwDestroyWindow(window);
    }
    glfwTerminate();

    std::cout << "Application cleanup completed" << std::endl;
}

void Application::setDarkTheme(const bool dark) {
    darkTheme = dark;
    Theme::ApplyNativeTheme(darkTheme ? Theme::NATIVE_DARK : Theme::NATIVE_LIGHT);
}

const Theme::Colors& Application::getCurrentColors() const {
    return darkTheme ? Theme::NATIVE_DARK : Theme::NATIVE_LIGHT;
}

bool Application::initializeGLFW() {
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW" << std::endl;
        return false;
    }

#ifdef __APPLE__
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
#elif defined(__linux__) || defined(_WIN32)
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

#ifdef NDEBUG
    const auto title = "Courier";
#else
    const auto title = "";
#endif
    window = glfwCreateWindow(1280, 720, title, nullptr, nullptr);
    if (!window) {
        std::cerr << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return false;
    }

#if defined(__linux__) || defined(_WIN32)
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
#endif

    std::cout << "GLFW window created successfully" << std::endl;
    return true;
}

bool Application::initializeImGui() const {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    setupFonts();

    ImGui::StyleColorsDark();
    Theme::ApplyNativeTheme(darkTheme ? Theme::NATIVE_DARK : Theme::NATIVE_LIGHT);

#ifdef __APPLE__
    ImGui_ImplGlfw_InitForOther(window, true);
#elif defined(__linux__) || defined(_WIN32)
    ImGui_ImplGlfw_InitForOpenGL(window, true);
#endif

    if (!platform_->initializeImGuiBackend()) {
        std::cerr << "Failed to initialize ImGui backend" << std::endl;
        return false;
    }

#ifdef __APPLE__
    std::cout << "ImGui initialized with Metal backend" << std::endl;
#elif defined(__linux__) || defined(_WIN32)
    std::cout << "ImGui initialized with OpenGL backend" << std::endl;
#endif

    return true;
}

void Application::setupFonts() {
    const ImGuiIO& io = ImGui::GetIO();

    const size_t embeddedFontCount = getEmbeddedFontCount();
    if (embeddedFontCount > 0) {
        ImFontConfig fontConfig;
        const EmbeddedFont* embeddedFonts = getEmbeddedFonts();
        for (size_t i = 0; i < embeddedFontCount; ++i) {
            const EmbeddedFont& font = embeddedFonts[i];

            const ImWchar* ranges = nullptr;
            std::string fontName = font.name;

            if (fontName.find("Cyrillic") != std::string::npos) {
                ranges = io.Fonts->GetGlyphRangesCyrillic();
            } else {
                ranges = io.Fonts->GetGlyphRangesDefault();
            }

            ImFontConfig embeddedFontConfig = fontConfig;
            embeddedFontConfig.FontDataOwnedByAtlas = false;

            const ImFont* loadedFont = io.Fonts->AddFontFromMemoryTTF(
                (void*)font.data, static_cast<int>(font.size), 16.0f, &embeddedFontConfig, ranges);
            if (!fontConfig.MergeMode) {
                fontConfig.MergeMode = true;
            }

            if (loadedFont) {
                std::cout << "Successfully loaded embedded font: " << font.name << std::endl;
            }
        }
    }

#if defined(__linux__) || defined(_WIN32)
    io.Fonts->Build();
#endif
}

void Application::setCurrentWorkspace(const int workspaceId) {
    if (currentWorkspaceId == workspaceId) {
        return;
    }

    currentWorkspaceId = workspaceId;

    if (appState) {
        appState->setSetting("current_workspace", std::to_string(currentWorkspaceId));
        appState->updateWorkspaceLastUsed(currentWorkspaceId);
    }

    // Refresh sidebar for new workspace
    if (sidebar) {
        sidebar->refresh();
    }

    activeEnvironment_ = appState->getActiveEnvironment(currentWorkspaceId);
}

std::vector<Workspace> Application::getWorkspaces() const {
    if (!appState) {
        return {};
    }
    return appState->getWorkspaces();
}

std::string Application::getCurrentWorkspaceName() const {
    if (!appState) {
        return "Default";
    }

    auto workspaces = appState->getWorkspaces();
    for (const auto& workspace : workspaces) {
        if (workspace.id == currentWorkspaceId) {
            return workspace.name;
        }
    }

    return "Default";
}

int Application::createWorkspace(const std::string& name, const std::string& description) {
    if (!appState) {
        return -1;
    }

    Workspace workspace;
    workspace.name = name;
    workspace.description = description;

    const int newWorkspaceId = appState->saveWorkspace(workspace);

    if (newWorkspaceId > 0) {
#ifdef __APPLE__
        updateWorkspaceDropdown();
#endif
        setCurrentWorkspace(newWorkspaceId);
    }

    return newWorkspaceId;
}

bool Application::deleteWorkspace(const int workspaceId) {
    if (!appState || workspaceId == 1) {
        return false;
    }

    bool success = appState->deleteWorkspace(workspaceId);

    if (success && currentWorkspaceId == workspaceId) {
        setCurrentWorkspace(1);
    }

    return success;
}

void Application::setupDockingLayout(const ImGuiID dockSpaceId) {
    if (dockingLayoutInitialized)
        return;

    ImGui::DockBuilderRemoveNode(dockSpaceId);
    ImGui::DockBuilderAddNode(dockSpaceId, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dockSpaceId, ImGui::GetMainViewport()->Size);

    const bool shouldUseSidebar = targetSidebarWidth > 0.01f;

    if (shouldUseSidebar) {
        ImGui::DockBuilderSplitNode(dockSpaceId, ImGuiDir_Left, sidebarWidth, &leftDockId,
                                    &centerDockId);

        ImGui::DockBuilderGetNode(leftDockId)->LocalFlags |=
            ImGuiDockNodeFlags_NoTabBar | ImGuiDockNodeFlags_NoDockingInCentralNode;

        ImGui::DockBuilderDockWindow("Collections", leftDockId);
        ImGui::DockBuilderDockWindow(getCurrentWorkspaceName().c_str(), centerDockId);

        for (const auto& tab : tabManager->getTabs()) {
            std::string windowId = tab->getName() + "###" + tab->getId();
            ImGui::DockBuilderDockWindow(windowId.c_str(), centerDockId);
        }

        rightDockId = 0;
    } else {
        ImGui::DockBuilderDockWindow(getCurrentWorkspaceName().c_str(), dockSpaceId);

        for (const auto& tab : tabManager->getTabs()) {
            std::string windowId = tab->getName() + "###" + tab->getId();
            ImGui::DockBuilderDockWindow(windowId.c_str(), dockSpaceId);
        }

        leftDockId = 0;
        centerDockId = 0;
        rightDockId = 0;
    }

    ImGui::DockBuilderFinish(dockSpaceId);
    dockingLayoutInitialized = true;
}

void Application::renderMainUI() {
    iam_update_begin_frame();

    const ImGuiViewport* viewport = ImGui::GetMainViewport();

    sidebarWidth = targetSidebarWidth;

    const bool shouldUseDocking = targetSidebarWidth > 0.01f;

    static bool lastSidebarVisible = false;
    const bool currentSidebarVisible = targetSidebarWidth > 0.01f;
    if (lastSidebarVisible != currentSidebarVisible) {
        dockingLayoutInitialized = false;
        lastSidebarVisible = currentSidebarVisible;
    }
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

    constexpr ImGuiWindowFlags window_flags =
        ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;

    ImGui::Begin("DockSpace Demo", nullptr, window_flags);

    ImGui::PopStyleVar(3);

    const auto& colors = darkTheme ? Theme::NATIVE_DARK : Theme::NATIVE_LIGHT;
    ImGui::PushStyleColor(ImGuiCol_TitleBg, colors.base);
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, colors.base);
    ImGui::PushStyleColor(ImGuiCol_TitleBgCollapsed, colors.base);

    if (shouldUseDocking) {
        ImGui::PushStyleColor(ImGuiCol_DockingEmptyBg, colors.base);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
        ImGui::PushStyleColor(ImGuiCol_Border, colors.overlay1);
    } else {
        ImGui::PushStyleColor(ImGuiCol_DockingEmptyBg, colors.base);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    }

    const ImGuiID dockSpaceId = ImGui::GetID("MyDockSpace");
    ImGui::DockSpace(dockSpaceId, ImVec2(0.0f, 0.0f));

    setupDockingLayout(dockSpaceId);

    const bool shouldShowSidebar = sidebarWidth > 0.01f;

    if (shouldShowSidebar) {
        ImGui::PushStyleColor(ImGuiCol_Tab, colors.surface0);
        ImGui::PushStyleColor(ImGuiCol_TabActive, colors.surface2);
        ImGui::PushStyleColor(ImGuiCol_TabHovered, colors.surface1);
        ImGui::PushStyleVar(ImGuiStyleVar_TabRounding, 0.0f);

        ImGui::SetNextWindowSizeConstraints(ImVec2(150, -1), ImVec2(500, -1));
        ImGui::Begin("Collections", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoTitleBar);

        sidebar->render();
        ImGui::End();

        ImGui::PopStyleVar(1);
        ImGui::PopStyleColor(3);
    }

    // Main workspace area
    ImGui::PushStyleColor(ImGuiCol_Tab, colors.surface0);
    ImGui::PushStyleColor(ImGuiCol_TabActive, colors.surface2);
    ImGui::PushStyleColor(ImGuiCol_TabHovered, colors.surface1);
    ImGui::PushStyleVar(ImGuiStyleVar_TabRounding, 0.0f);

    if (tabManager->isEmpty()) {
        const std::string workspaceTitle = getCurrentWorkspaceName();

        ImGui::PushStyleColor(ImGuiCol_WindowBg, colors.mantle);
        ImGui::Begin(workspaceTitle.c_str(), nullptr,
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoTitleBar |
                         ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

        // Empty state - prompt to create a request
        ImVec2 windowSize = ImGui::GetWindowSize();
        ImVec2 textSize = ImGui::CalcTextSize("Create a new request to get started");
        ImGui::SetCursorPos(ImVec2((windowSize.x - textSize.x) / 2, windowSize.y / 2 - 40));
        ImGui::TextDisabled("Create a new request to get started");

        ImVec2 buttonSize(200, 40);
        ImGui::SetCursorPos(ImVec2((windowSize.x - buttonSize.x) / 2, windowSize.y / 2));
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.6f, 0.9f, 1.0f));
        if (ImGui::Button("+ New Request", buttonSize)) {
            openNewRequest();
        }
        ImGui::PopStyleColor();

        ImGui::End();
        ImGui::PopStyleColor(1);
    } else {
        tabManager->renderTabs();
    }

    ImGui::PopStyleVar(1);
    ImGui::PopStyleColor(3);

    ImGui::PopStyleColor(3);

    if (shouldUseDocking) {
        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar(1);
    } else {
        ImGui::PopStyleColor(1);
        ImGui::PopStyleVar(1);
    }
    ImGui::End();
}

#ifdef __APPLE__
void Application::onSidebarToggleClicked() const {
    if (platform_) {
        platform_->onSidebarToggleClicked();
    }
}

float Application::getTitlebarHeight() const {
    if (platform_) {
        return platform_->getTitlebarHeight();
    }
    return 0.0f;
}

void Application::updateWorkspaceDropdown() const {
    if (platform_) {
        platform_->updateWorkspaceDropdown();
    }
}
#endif
