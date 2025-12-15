#pragma once

#include "models/http_types.hpp"
#include <chrono>
#include <string>
#include <vector>

struct Folder {
    std::string id;
    std::string name;
    std::string collectionId;
    std::string parentId; // Empty if root level folder
    int sortOrder = 0;

    Folder() = default;
    Folder(std::string folderId, std::string folderName, std::string colId)
        : id(std::move(folderId)), name(std::move(folderName)), collectionId(std::move(colId)) {}
};

struct ApiCollection {
    std::string id;
    std::string name;
    std::string description;
    std::vector<Folder> folders;
    AuthConfig defaultAuth;
    std::vector<KeyValue> defaultHeaders;
    int workspaceId = 1;
    std::chrono::system_clock::time_point created;
    std::chrono::system_clock::time_point modified;

    // Runtime state (not persisted)
    bool expanded = false;

    ApiCollection() {
        auto now = std::chrono::system_clock::now();
        created = now;
        modified = now;
    }

    ApiCollection(std::string colId, std::string colName)
        : id(std::move(colId)), name(std::move(colName)) {
        auto now = std::chrono::system_clock::now();
        created = now;
        modified = now;
    }

    // Get root folders (folders with no parent)
    [[nodiscard]] std::vector<Folder*> getRootFolders() {
        std::vector<Folder*> roots;
        for (auto& folder : folders) {
            if (folder.parentId.empty()) {
                roots.push_back(&folder);
            }
        }
        return roots;
    }

    // Get child folders of a parent
    [[nodiscard]] std::vector<Folder*> getChildFolders(const std::string& parentId) {
        std::vector<Folder*> children;
        for (auto& folder : folders) {
            if (folder.parentId == parentId) {
                children.push_back(&folder);
            }
        }
        return children;
    }

    // Find folder by ID
    [[nodiscard]] Folder* findFolder(const std::string& folderId) {
        for (auto& folder : folders) {
            if (folder.id == folderId) {
                return &folder;
            }
        }
        return nullptr;
    }

    // Add a new folder
    void addFolder(Folder folder) {
        folder.collectionId = id;
        folders.push_back(std::move(folder));
    }

    // Remove a folder by ID
    bool removeFolder(const std::string& folderId) {
        auto it = std::remove_if(folders.begin(), folders.end(),
                                 [&folderId](const Folder& f) { return f.id == folderId; });
        if (it != folders.end()) {
            folders.erase(it, folders.end());
            return true;
        }
        return false;
    }
};

// Note: Do NOT use "Collection" as a type name - it conflicts with macOS CarbonCore
// Use ApiCollection directly throughout the codebase
