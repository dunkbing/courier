#pragma once

#include "app_state.hpp"
#include "models/collection.hpp"
#include "models/environment.hpp"
#include "models/request.hpp"
#include <functional>
#include <memory>
#include <string>
#include <vector>

class Sidebar {
public:
    Sidebar();
    ~Sidebar() = default;

    void render();
    void refresh();

    // Callbacks for when user interacts with items
    using RequestCallback = std::function<void(const HttpRequest&)>;
    using CollectionCallback = std::function<void(const ApiCollection&)>;
    using EnvironmentCallback = std::function<void(const Environment&)>;

    void setOnRequestOpen(RequestCallback callback) {
        onRequestOpen_ = std::move(callback);
    }
    void setOnRequestNew(RequestCallback callback) {
        onRequestNew_ = std::move(callback);
    }
    void setOnEnvironmentChange(EnvironmentCallback callback) {
        onEnvironmentChange_ = std::move(callback);
    }

    // Get active environment
    Environment* getActiveEnvironment() {
        return activeEnvironment_;
    }

private:
    void renderCollectionsPanel();
    void renderEnvironmentsPanel();
    void renderHistoryPanel();

    // Collection tree rendering
    void renderCollection(ApiCollection& collection);
    void renderFolder(Folder& folder, ApiCollection& collection);
    void renderRequest(const HttpRequest& request, const ApiCollection& collection);

    // Context menus
    void showCollectionContextMenu(ApiCollection& collection);
    void showFolderContextMenu(Folder& folder, ApiCollection& collection);
    void showRequestContextMenu(const HttpRequest& request, const ApiCollection& collection);

    // Dialogs
    void renderNewCollectionDialog();
    void renderNewRequestDialog();
    void renderNewFolderDialog();
    void renderRenameDialog();
    void renderDeleteConfirmDialog();
    void renderNewEnvironmentDialog();

    // Data
    std::vector<ApiCollection> collections_;
    std::vector<Environment> environments_;
    std::vector<HistoryEntry> history_;
    Environment* activeEnvironment_ = nullptr;

    // Selection state
    std::string selectedCollectionId_;
    std::string selectedFolderId_;
    std::string selectedRequestId_;

    // Dialog state
    bool showNewCollectionDialog_ = false;
    bool showNewRequestDialog_ = false;
    bool showNewFolderDialog_ = false;
    bool showRenameDialog_ = false;
    bool showDeleteConfirmDialog_ = false;
    bool showNewEnvironmentDialog_ = false;

    // Dialog buffers
    char newCollectionName_[256] = {0};
    char newCollectionDesc_[512] = {0};
    char newRequestName_[256] = {0};
    char newFolderName_[256] = {0};
    char renameBuffer_[256] = {0};
    char newEnvironmentName_[256] = {0};

    // Context for dialogs
    std::string dialogCollectionId_;
    std::string dialogFolderId_;
    std::string dialogItemId_;
    enum class DialogItemType { COLLECTION, FOLDER, REQUEST, ENVIRONMENT };
    DialogItemType dialogItemType_ = DialogItemType::COLLECTION;

    // Panel state
    int activePanel_ = 0; // 0=Collections, 1=Environments, 2=History

    // Drag/drop payload types
    static constexpr const char* PAYLOAD_REQUEST = "DND_REQUEST";
    static constexpr const char* PAYLOAD_FOLDER = "DND_FOLDER";

    // Drag/drop helper methods
    void handleRequestDrop(const std::string& requestId, const std::string& targetCollectionId,
                           const std::string& targetFolderId);
    void handleFolderDrop(const std::string& folderId, const std::string& targetCollectionId,
                          const std::string& targetParentFolderId);
    bool isChildFolder(const std::string& parentId, const std::string& checkId,
                       const std::vector<Folder>& folders);

    // Callbacks
    RequestCallback onRequestOpen_;
    RequestCallback onRequestNew_;
    EnvironmentCallback onEnvironmentChange_;
};
