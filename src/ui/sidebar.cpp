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

    // Add padding to tree items
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 4));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4, 3));

    // Collections tree
    if (collections_.empty()) {
        ImGui::TextDisabled("No collections yet");
        ImGui::TextDisabled("Click '+ New' to create one");
    } else {
        for (auto& collection : collections_) {
            renderCollection(collection);
        }
    }

    ImGui::PopStyleVar(2);
}

void Sidebar::renderEnvironmentsPanel() {
    // Toolbar
    if (ImGui::Button("+ New Environment")) {
        memset(newEnvironmentName_, 0, sizeof(newEnvironmentName_));
        showNewEnvironmentDialog_ = true;
    }

    ImGui::Separator();

    // Add padding to items
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 4));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4, 3));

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

        if (ImGui::Selectable(env.name.c_str(), isActive)) {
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

    ImGui::PopStyleVar(2);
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

    // Add padding to items
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 4));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4, 3));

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

        // Truncate URL for display
        std::string displayUrl = entry.request.url;
        if (displayUrl.length() > 30) {
            displayUrl = displayUrl.substr(0, 27) + "...";
        }

        // Combine method and URL for selectable
        std::string label = methodStr.substr(0, 3) + " " + displayUrl;

        ImGui::PushID(&entry);
        ImGui::PushStyleColor(ImGuiCol_Text, methodColor);

        if (ImGui::Selectable(label.c_str())) {
            if (onRequestOpen_) {
                onRequestOpen_(entry.request);
            }
        }

        ImGui::PopStyleColor();
        ImGui::PopID();
    }

    ImGui::PopStyleVar(2);
}

void Sidebar::renderCollection(ApiCollection& collection) {
    ImGuiTreeNodeFlags flags =
        ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick;

    bool isSelected = (selectedCollectionId_ == collection.id);
    if (isSelected) {
        flags |= ImGuiTreeNodeFlags_Selected;
    }

    bool open = ImGui::TreeNodeEx(collection.id.c_str(), flags, "%s", collection.name.c_str());

    // Drop target for requests and folders (drop to collection root) - must be immediately after
    // TreeNodeEx
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(PAYLOAD_REQUEST)) {
            std::string requestId(static_cast<const char*>(payload->Data), payload->DataSize - 1);
            handleRequestDrop(requestId, collection.id, "");
        }
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(PAYLOAD_FOLDER)) {
            std::string folderId(static_cast<const char*>(payload->Data), payload->DataSize - 1);
            handleFolderDrop(folderId, collection.id, "");
        }
        ImGui::EndDragDropTarget();
    }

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

        // Drop zone at the end of collection - for dropping items into this collection
        ImGui::Indent(ImGui::GetTreeNodeToLabelSpacing());
        ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.3f, 0.3f, 0.8f, 0.3f));
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0.3f, 0.3f, 0.8f, 0.5f));

        std::string dropZoneId = "##dropzone_" + collection.id;
        ImGui::Selectable(dropZoneId.c_str(), false, ImGuiSelectableFlags_None, ImVec2(0, 4));

        if (ImGui::BeginDragDropTarget()) {
            // Show visual feedback when dragging over
            ImGui::GetWindowDrawList()->AddRectFilled(
                ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), IM_COL32(100, 100, 200, 100));

            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(PAYLOAD_REQUEST)) {
                std::string requestId(static_cast<const char*>(payload->Data),
                                      payload->DataSize - 1);
                handleRequestDrop(requestId, collection.id, "");
            }
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(PAYLOAD_FOLDER)) {
                std::string folderId(static_cast<const char*>(payload->Data),
                                     payload->DataSize - 1);
                handleFolderDrop(folderId, collection.id, "");
            }
            ImGui::EndDragDropTarget();
        }

        ImGui::PopStyleColor(2);
        ImGui::Unindent(ImGui::GetTreeNodeToLabelSpacing());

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

    // Drag source for folder - must be immediately after TreeNodeEx
    if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_None)) {
        ImGui::SetDragDropPayload(PAYLOAD_FOLDER, folder.id.c_str(), folder.id.size() + 1);
        ImGui::Text("Move: %s", folder.name.c_str());
        ImGui::EndDragDropSource();
    }

    // Drop target for requests and folders
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(PAYLOAD_REQUEST)) {
            std::string requestId(static_cast<const char*>(payload->Data), payload->DataSize - 1);
            handleRequestDrop(requestId, collection.id, folder.id);
        }
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(PAYLOAD_FOLDER)) {
            std::string draggedFolderId(static_cast<const char*>(payload->Data),
                                        payload->DataSize - 1);
            // Don't allow dropping folder into itself
            if (draggedFolderId != folder.id) {
                handleFolderDrop(draggedFolderId, collection.id, folder.id);
            }
        }
        ImGui::EndDragDropTarget();
    }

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
    bool isSelected = (selectedRequestId_ == request.id);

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

    // Add indent to align with tree nodes
    ImGui::Indent(ImGui::GetTreeNodeToLabelSpacing());

    ImGui::PushID(request.id.c_str());
    ImGui::PushStyleColor(ImGuiCol_Text, methodColor);

    if (ImGui::Selectable(label.c_str(), isSelected, ImGuiSelectableFlags_None)) {
        selectedRequestId_ = request.id;
        if (onRequestOpen_) {
            onRequestOpen_(request);
        }
    }

    // Drag source - immediately after Selectable
    if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_None)) {
        ImGui::SetDragDropPayload(PAYLOAD_REQUEST, request.id.c_str(), request.id.size() + 1);
        ImGui::TextColored(methodColor, "%s", label.c_str());
        ImGui::EndDragDropSource();
    }

    ImGui::PopStyleColor();

    // Context menu
    if (ImGui::BeginPopupContextItem()) {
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

    ImGui::PopID();
    ImGui::Unindent(ImGui::GetTreeNodeToLabelSpacing());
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

void Sidebar::handleRequestDrop(const std::string& requestId, const std::string& targetCollectionId,
                                const std::string& targetFolderId) {
    AppState appState;
    if (!appState.initialize()) {
        return;
    }

    // Find the request in all collections
    auto allRequests = appState.getAllRequests();
    for (auto& req : allRequests) {
        if (req.id == requestId) {
            // Update the request's location
            req.collectionId = targetCollectionId;
            req.folderId = targetFolderId;
            appState.updateRequest(req);
            break;
        }
    }

    refresh();
}

void Sidebar::handleFolderDrop(const std::string& folderId, const std::string& targetCollectionId,
                               const std::string& targetParentFolderId) {
    AppState appState;
    if (!appState.initialize()) {
        return;
    }

    // Get all folders to find the one being dragged
    for (auto& coll : collections_) {
        auto folders = appState.getFolders(coll.id);
        for (auto& folder : folders) {
            if (folder.id == folderId) {
                // Check for circular reference - don't allow dropping into own children
                if (isChildFolder(folderId, targetParentFolderId, folders)) {
                    return; // Can't drop a folder into its own child
                }

                // Update the folder's location
                folder.collectionId = targetCollectionId;
                folder.parentId = targetParentFolderId;
                appState.updateFolder(folder);

                // If moving to a different collection, also move all requests in this folder
                if (coll.id != targetCollectionId) {
                    auto requests = appState.getRequests(coll.id);
                    for (auto& req : requests) {
                        if (req.folderId == folderId) {
                            req.collectionId = targetCollectionId;
                            appState.updateRequest(req);
                        }
                    }
                }

                refresh();
                return;
            }
        }
    }
}

bool Sidebar::isChildFolder(const std::string& parentId, const std::string& checkId,
                            const std::vector<Folder>& folders) {
    if (checkId.empty()) {
        return false;
    }

    // Find the folder we're checking
    for (const auto& folder : folders) {
        if (folder.id == checkId) {
            if (folder.parentId == parentId) {
                return true; // Direct child
            }
            // Check recursively
            return isChildFolder(parentId, folder.parentId, folders);
        }
    }

    return false;
}
