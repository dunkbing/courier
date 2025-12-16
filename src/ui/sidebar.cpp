#include "ui/sidebar.hpp"
#include <imgui.h>

Sidebar::Sidebar() {
    refresh();
}

void Sidebar::refresh() {
    AppState appState;
    if (appState.initialize()) {
        collections_ = appState.getCollections();
        environments_ = appState.getEnvironments();
        history_ = appState.getHistory(50);
        activeEnvironment_ = appState.getActiveEnvironment();
    }
}

void Sidebar::render() {
    // Panel tabs
    if (ImGui::BeginTabBar("SidebarTabs")) {
        if (ImGui::BeginTabItem("Collections")) {
            activePanel_ = 0;
            renderCollectionsPanel();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Environments")) {
            activePanel_ = 1;
            renderEnvironmentsPanel();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("History")) {
            activePanel_ = 2;
            renderHistoryPanel();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    // Render dialogs
    renderNewCollectionDialog();
    renderNewRequestDialog();
    renderNewFolderDialog();
    renderRenameDialog();
    renderDeleteConfirmDialog();
    renderNewEnvironmentDialog();
}

void Sidebar::renderCollectionsPanel() {
    // Toolbar
    if (ImGui::Button("+ New")) {
        ImGui::OpenPopup("NewItemPopup");
    }

    if (ImGui::BeginPopup("NewItemPopup")) {
        if (ImGui::MenuItem("New Collection")) {
            memset(newCollectionName_, 0, sizeof(newCollectionName_));
            memset(newCollectionDesc_, 0, sizeof(newCollectionDesc_));
            showNewCollectionDialog_ = true;
        }
        if (ImGui::MenuItem("New Request")) {
            memset(newRequestName_, 0, sizeof(newRequestName_));
            showNewRequestDialog_ = true;
        }
        ImGui::EndPopup();
    }

    ImGui::SameLine();
    if (ImGui::Button("Refresh")) {
        refresh();
    }

    ImGui::Separator();

    // Collections tree
    if (collections_.empty()) {
        ImGui::TextDisabled("No collections yet");
        ImGui::TextDisabled("Click '+ New' to create one");
    } else {
        for (auto& collection : collections_) {
            renderCollection(collection);
        }
    }
}

void Sidebar::renderEnvironmentsPanel() {
    // Toolbar
    if (ImGui::Button("+ New Environment")) {
        memset(newEnvironmentName_, 0, sizeof(newEnvironmentName_));
        showNewEnvironmentDialog_ = true;
    }

    ImGui::Separator();

    // No environment option
    bool noEnvSelected = (activeEnvironment_ == nullptr);
    if (ImGui::Selectable("No Environment", noEnvSelected)) {
        AppState appState;
        if (appState.initialize()) {
            appState.setActiveEnvironment("", 1);
            activeEnvironment_ = nullptr;
            if (onEnvironmentChange_) {
                onEnvironmentChange_(Environment{});
            }
        }
    }

    ImGui::Separator();

    // List environments
    for (auto& env : environments_) {
        bool isActive = (activeEnvironment_ && activeEnvironment_->id == env.id);

        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
        if (isActive) {
            flags |= ImGuiTreeNodeFlags_Selected;
        }

        ImGui::TreeNodeEx(env.id.c_str(), flags, "%s", env.name.c_str());

        if (ImGui::IsItemClicked()) {
            AppState appState;
            if (appState.initialize()) {
                appState.setActiveEnvironment(env.id, 1);
                activeEnvironment_ = appState.getActiveEnvironment();
                if (onEnvironmentChange_) {
                    onEnvironmentChange_(env);
                }
            }
        }

        // Context menu
        if (ImGui::BeginPopupContextItem(env.id.c_str())) {
            if (ImGui::MenuItem("Edit")) {
                // TODO: Open environment editor
            }
            if (ImGui::MenuItem("Duplicate")) {
                Environment dup = env;
                dup.id.clear();
                dup.name += " (copy)";
                AppState appState;
                if (appState.initialize()) {
                    appState.saveEnvironment(dup);
                    refresh();
                }
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Delete")) {
                dialogItemId_ = env.id;
                dialogItemType_ = DialogItemType::ENVIRONMENT;
                showDeleteConfirmDialog_ = true;
            }
            ImGui::EndPopup();
        }
    }
}

void Sidebar::renderHistoryPanel() {
    if (ImGui::Button("Clear History")) {
        AppState appState;
        if (appState.initialize()) {
            appState.clearHistory();
            history_.clear();
        }
    }

    ImGui::Separator();

    if (history_.empty()) {
        ImGui::TextDisabled("No history yet");
        return;
    }

    for (const auto& entry : history_) {
        // Method badge color
        ImVec4 methodColor;
        std::string methodStr = httpMethodToString(entry.request.method);

        if (entry.request.method == HttpMethod::GET) {
            methodColor = ImVec4(0.2f, 0.6f, 0.3f, 1.0f);
        } else if (entry.request.method == HttpMethod::POST) {
            methodColor = ImVec4(0.8f, 0.6f, 0.2f, 1.0f);
        } else if (entry.request.method == HttpMethod::PUT) {
            methodColor = ImVec4(0.2f, 0.5f, 0.8f, 1.0f);
        } else if (entry.request.method == HttpMethod::DELETE_) {
            methodColor = ImVec4(0.8f, 0.3f, 0.3f, 1.0f);
        } else {
            methodColor = ImVec4(0.5f, 0.5f, 0.5f, 1.0f);
        }

        ImGui::PushStyleColor(ImGuiCol_Text, methodColor);
        ImGui::Text("%-7s", methodStr.c_str());
        ImGui::PopStyleColor();

        ImGui::SameLine();

        // Truncate URL for display
        std::string displayUrl = entry.request.url;
        if (displayUrl.length() > 40) {
            displayUrl = displayUrl.substr(0, 37) + "...";
        }

        if (ImGui::Selectable(displayUrl.c_str())) {
            if (onRequestOpen_) {
                onRequestOpen_(entry.request);
            }
        }

        // Status and duration
        ImGui::SameLine(ImGui::GetContentRegionAvail().x - 80);
        if (entry.statusCode >= 200 && entry.statusCode < 300) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.2f, 0.8f, 0.2f, 1.0f));
        } else if (entry.statusCode >= 400) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.8f, 0.3f, 0.3f, 1.0f));
        } else {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.8f, 0.8f, 0.2f, 1.0f));
        }
        ImGui::Text("%d", entry.statusCode);
        ImGui::PopStyleColor();

        ImGui::SameLine();
        ImGui::TextDisabled("%dms", entry.durationMs);
    }
}

void Sidebar::renderCollection(ApiCollection& collection) {
    ImGuiTreeNodeFlags flags =
        ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick;

    bool isSelected = (selectedCollectionId_ == collection.id);
    if (isSelected) {
        flags |= ImGuiTreeNodeFlags_Selected;
    }

    bool open = ImGui::TreeNodeEx(collection.id.c_str(), flags, "%s", collection.name.c_str());

    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
        selectedCollectionId_ = collection.id;
        selectedFolderId_.clear();
        selectedRequestId_.clear();
    }

    showCollectionContextMenu(collection);

    if (open) {
        // Get folders for this collection
        AppState appState;
        std::vector<Folder> folders;
        std::vector<HttpRequest> requests;
        if (appState.initialize()) {
            folders = appState.getFolders(collection.id);
            requests = appState.getRequests(collection.id);
        }

        // Render root-level folders
        for (auto& folder : folders) {
            if (folder.parentId.empty()) {
                renderFolder(folder, collection);
            }
        }

        // Render root-level requests (no folder)
        for (const auto& request : requests) {
            if (request.folderId.empty()) {
                renderRequest(request, collection);
            }
        }

        ImGui::TreePop();
    }
}

void Sidebar::renderFolder(Folder& folder, ApiCollection& collection) {
    ImGuiTreeNodeFlags flags =
        ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick;

    bool isSelected = (selectedFolderId_ == folder.id);
    if (isSelected) {
        flags |= ImGuiTreeNodeFlags_Selected;
    }

    bool open = ImGui::TreeNodeEx(folder.id.c_str(), flags, "%s", folder.name.c_str());

    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
        selectedFolderId_ = folder.id;
        selectedRequestId_.clear();
    }

    showFolderContextMenu(folder, collection);

    if (open) {
        // Get requests in this folder
        AppState appState;
        if (appState.initialize()) {
            auto requests = appState.getRequests(collection.id);
            for (const auto& request : requests) {
                if (request.folderId == folder.id) {
                    renderRequest(request, collection);
                }
            }
        }

        ImGui::TreePop();
    }
}

void Sidebar::renderRequest(const HttpRequest& request, const ApiCollection& collection) {
    (void)collection;

    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;

    bool isSelected = (selectedRequestId_ == request.id);
    if (isSelected) {
        flags |= ImGuiTreeNodeFlags_Selected;
    }

    // Method color
    ImVec4 methodColor;
    switch (request.method) {
    case HttpMethod::GET:
        methodColor = ImVec4(0.2f, 0.6f, 0.3f, 1.0f);
        break;
    case HttpMethod::POST:
        methodColor = ImVec4(0.8f, 0.6f, 0.2f, 1.0f);
        break;
    case HttpMethod::PUT:
        methodColor = ImVec4(0.2f, 0.5f, 0.8f, 1.0f);
        break;
    case HttpMethod::PATCH:
        methodColor = ImVec4(0.6f, 0.4f, 0.8f, 1.0f);
        break;
    case HttpMethod::DELETE_:
        methodColor = ImVec4(0.8f, 0.3f, 0.3f, 1.0f);
        break;
    default:
        methodColor = ImVec4(0.5f, 0.5f, 0.5f, 1.0f);
    }

    std::string label = httpMethodToString(request.method).substr(0, 3) + " " + request.name;
    ImGui::PushStyleColor(ImGuiCol_Text, methodColor);
    ImGui::TreeNodeEx(request.id.c_str(), flags, "%s", label.c_str());
    ImGui::PopStyleColor();

    if (ImGui::IsItemClicked()) {
        selectedRequestId_ = request.id;
        if (onRequestOpen_) {
            onRequestOpen_(request);
        }
    }

    showRequestContextMenu(request, collection);
}

void Sidebar::showCollectionContextMenu(ApiCollection& collection) {
    if (ImGui::BeginPopupContextItem(collection.id.c_str())) {
        if (ImGui::MenuItem("New Request")) {
            // Create request immediately and open tab
            HttpRequest req;
            req.name = "New Request";
            req.collectionId = collection.id;
            req.method = HttpMethod::GET;

            AppState appState;
            if (appState.initialize()) {
                req.id = appState.saveRequest(req);
                refresh();
                if (onRequestOpen_ && !req.id.empty()) {
                    onRequestOpen_(req);
                }
            }
        }
        if (ImGui::MenuItem("New Folder")) {
            dialogCollectionId_ = collection.id;
            memset(newFolderName_, 0, sizeof(newFolderName_));
            showNewFolderDialog_ = true;
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Rename")) {
            dialogItemId_ = collection.id;
            dialogItemType_ = DialogItemType::COLLECTION;
            strncpy(renameBuffer_, collection.name.c_str(), sizeof(renameBuffer_) - 1);
            showRenameDialog_ = true;
        }
        if (ImGui::MenuItem("Duplicate")) {
            ApiCollection dup = collection;
            dup.id.clear();
            dup.name += " (copy)";
            AppState appState;
            if (appState.initialize()) {
                appState.saveCollection(dup);
                refresh();
            }
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Delete")) {
            dialogItemId_ = collection.id;
            dialogItemType_ = DialogItemType::COLLECTION;
            showDeleteConfirmDialog_ = true;
        }
        ImGui::EndPopup();
    }
}

void Sidebar::showFolderContextMenu(Folder& folder, ApiCollection& collection) {
    if (ImGui::BeginPopupContextItem(folder.id.c_str())) {
        if (ImGui::MenuItem("New Request")) {
            // Create request immediately and open tab
            HttpRequest req;
            req.name = "New Request";
            req.collectionId = collection.id;
            req.folderId = folder.id;
            req.method = HttpMethod::GET;

            AppState appState;
            if (appState.initialize()) {
                req.id = appState.saveRequest(req);
                refresh();
                if (onRequestOpen_ && !req.id.empty()) {
                    onRequestOpen_(req);
                }
            }
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Rename")) {
            dialogItemId_ = folder.id;
            dialogItemType_ = DialogItemType::FOLDER;
            strncpy(renameBuffer_, folder.name.c_str(), sizeof(renameBuffer_) - 1);
            showRenameDialog_ = true;
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Delete")) {
            dialogItemId_ = folder.id;
            dialogItemType_ = DialogItemType::FOLDER;
            showDeleteConfirmDialog_ = true;
        }
        ImGui::EndPopup();
    }
}

void Sidebar::showRequestContextMenu(const HttpRequest& request, const ApiCollection& collection) {
    (void)collection;

    if (ImGui::BeginPopupContextItem(request.id.c_str())) {
        if (ImGui::MenuItem("Open")) {
            if (onRequestOpen_) {
                onRequestOpen_(request);
            }
        }
        if (ImGui::MenuItem("Duplicate")) {
            HttpRequest dup = request;
            dup.id.clear();
            dup.name += " (copy)";
            AppState appState;
            if (appState.initialize()) {
                appState.saveRequest(dup);
                refresh();
            }
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Rename")) {
            dialogItemId_ = request.id;
            dialogItemType_ = DialogItemType::REQUEST;
            strncpy(renameBuffer_, request.name.c_str(), sizeof(renameBuffer_) - 1);
            showRenameDialog_ = true;
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Delete")) {
            dialogItemId_ = request.id;
            dialogItemType_ = DialogItemType::REQUEST;
            showDeleteConfirmDialog_ = true;
        }
        ImGui::EndPopup();
    }
}

void Sidebar::renderNewCollectionDialog() {
    if (!showNewCollectionDialog_)
        return;

    ImGui::OpenPopup("New Collection");
    if (ImGui::BeginPopupModal("New Collection", &showNewCollectionDialog_,
                               ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Name:");
        ImGui::SetNextItemWidth(300);
        ImGui::InputText("##collname", newCollectionName_, sizeof(newCollectionName_));

        ImGui::Text("Description:");
        ImGui::SetNextItemWidth(300);
        ImGui::InputTextMultiline("##colldesc", newCollectionDesc_, sizeof(newCollectionDesc_),
                                  ImVec2(300, 60));

        ImGui::Separator();

        if (ImGui::Button("Create", ImVec2(100, 0))) {
            if (strlen(newCollectionName_) > 0) {
                ApiCollection coll;
                coll.name = newCollectionName_;
                coll.description = newCollectionDesc_;

                AppState appState;
                if (appState.initialize()) {
                    appState.saveCollection(coll);
                    refresh();
                }
            }
            showNewCollectionDialog_ = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(100, 0))) {
            showNewCollectionDialog_ = false;
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

void Sidebar::renderNewRequestDialog() {
    if (!showNewRequestDialog_)
        return;

    ImGui::OpenPopup("New Request");
    if (ImGui::BeginPopupModal("New Request", &showNewRequestDialog_,
                               ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Name:");
        ImGui::SetNextItemWidth(300);
        ImGui::InputText("##reqname", newRequestName_, sizeof(newRequestName_));

        ImGui::Separator();

        if (ImGui::Button("Create", ImVec2(100, 0))) {
            if (strlen(newRequestName_) > 0) {
                HttpRequest req;
                req.name = newRequestName_;
                req.collectionId = dialogCollectionId_;
                req.folderId = dialogFolderId_;
                req.method = HttpMethod::GET;

                AppState appState;
                if (appState.initialize()) {
                    appState.saveRequest(req);
                    refresh();

                    if (onRequestNew_) {
                        onRequestNew_(req);
                    }
                }
            }
            showNewRequestDialog_ = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(100, 0))) {
            showNewRequestDialog_ = false;
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

void Sidebar::renderNewFolderDialog() {
    if (!showNewFolderDialog_)
        return;

    ImGui::OpenPopup("New Folder");
    if (ImGui::BeginPopupModal("New Folder", &showNewFolderDialog_,
                               ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Name:");
        ImGui::SetNextItemWidth(300);
        ImGui::InputText("##foldername", newFolderName_, sizeof(newFolderName_));

        ImGui::Separator();

        if (ImGui::Button("Create", ImVec2(100, 0))) {
            if (strlen(newFolderName_) > 0) {
                Folder folder;
                folder.name = newFolderName_;
                folder.collectionId = dialogCollectionId_;

                AppState appState;
                if (appState.initialize()) {
                    appState.saveFolder(folder);
                    refresh();
                }
            }
            showNewFolderDialog_ = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(100, 0))) {
            showNewFolderDialog_ = false;
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

void Sidebar::renderRenameDialog() {
    if (!showRenameDialog_)
        return;

    ImGui::OpenPopup("Rename");
    if (ImGui::BeginPopupModal("Rename", &showRenameDialog_, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("New name:");
        ImGui::SetNextItemWidth(300);
        ImGui::InputText("##newname", renameBuffer_, sizeof(renameBuffer_));

        ImGui::Separator();

        if (ImGui::Button("Save", ImVec2(100, 0))) {
            if (strlen(renameBuffer_) > 0) {
                AppState appState;
                if (appState.initialize()) {
                    switch (dialogItemType_) {
                    case DialogItemType::COLLECTION:
                        for (auto& coll : collections_) {
                            if (coll.id == dialogItemId_) {
                                coll.name = renameBuffer_;
                                appState.updateCollection(coll);
                                break;
                            }
                        }
                        break;
                    case DialogItemType::FOLDER:
                        // Need to find and update folder
                        break;
                    case DialogItemType::REQUEST:
                        // Need to find and update request
                        break;
                    default:
                        break;
                    }
                    refresh();
                }
            }
            showRenameDialog_ = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(100, 0))) {
            showRenameDialog_ = false;
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

void Sidebar::renderDeleteConfirmDialog() {
    if (!showDeleteConfirmDialog_)
        return;

    ImGui::OpenPopup("Confirm Delete");
    if (ImGui::BeginPopupModal("Confirm Delete", &showDeleteConfirmDialog_,
                               ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Are you sure you want to delete this item?");
        ImGui::Text("This action cannot be undone.");

        ImGui::Separator();

        if (ImGui::Button("Delete", ImVec2(100, 0))) {
            AppState appState;
            if (appState.initialize()) {
                switch (dialogItemType_) {
                case DialogItemType::COLLECTION:
                    appState.deleteCollection(dialogItemId_);
                    break;
                case DialogItemType::FOLDER:
                    appState.deleteFolder(dialogItemId_);
                    break;
                case DialogItemType::REQUEST:
                    appState.deleteRequest(dialogItemId_);
                    break;
                case DialogItemType::ENVIRONMENT:
                    appState.deleteEnvironment(dialogItemId_);
                    break;
                }
                refresh();
            }
            showDeleteConfirmDialog_ = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(100, 0))) {
            showDeleteConfirmDialog_ = false;
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

void Sidebar::renderNewEnvironmentDialog() {
    if (!showNewEnvironmentDialog_)
        return;

    ImGui::OpenPopup("New Environment");
    if (ImGui::BeginPopupModal("New Environment", &showNewEnvironmentDialog_,
                               ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Name:");
        ImGui::SetNextItemWidth(300);
        ImGui::InputText("##envname", newEnvironmentName_, sizeof(newEnvironmentName_));

        ImGui::Separator();

        if (ImGui::Button("Create", ImVec2(100, 0))) {
            if (strlen(newEnvironmentName_) > 0) {
                Environment env;
                env.name = newEnvironmentName_;

                AppState appState;
                if (appState.initialize()) {
                    appState.saveEnvironment(env);
                    refresh();
                }
            }
            showNewEnvironmentDialog_ = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(100, 0))) {
            showNewEnvironmentDialog_ = false;
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}
