#pragma once

#include "models/collection.hpp"
#include "models/environment.hpp"
#include "models/request.hpp"
#include <memory>
#include <sqlite3.h>
#include <string>
#include <vector>

struct Workspace {
    int id = 0;
    std::string name;
    std::string description;
    std::string createdAt;
    std::string lastUsed;
};

class AppState {
public:
    AppState();
    ~AppState();

    // Initialize the app state database
    bool initialize();

    // Collection CRUD
    std::string saveCollection(const ApiCollection& collection);
    bool updateCollection(const ApiCollection& collection);
    [[nodiscard]] std::vector<ApiCollection> getCollections(int workspaceId = 1);
    bool deleteCollection(const std::string& id);

    // Request CRUD
    std::string saveRequest(const HttpRequest& request);
    bool updateRequest(const HttpRequest& request);
    [[nodiscard]] std::vector<HttpRequest> getRequests(const std::string& collectionId);
    [[nodiscard]] std::vector<HttpRequest> getAllRequests(int workspaceId = 1);
    bool deleteRequest(const std::string& id);

    // Folder CRUD
    std::string saveFolder(const Folder& folder);
    bool updateFolder(const Folder& folder);
    [[nodiscard]] std::vector<Folder> getFolders(const std::string& collectionId);
    bool deleteFolder(const std::string& id);

    // Environment CRUD
    std::string saveEnvironment(const Environment& env);
    bool updateEnvironment(const Environment& env);
    [[nodiscard]] std::vector<Environment> getEnvironments(int workspaceId = 1);
    [[nodiscard]] Environment* getActiveEnvironment(int workspaceId = 1);
    bool setActiveEnvironment(const std::string& id, int workspaceId = 1);
    bool deleteEnvironment(const std::string& id);

    // History
    void addToHistory(const HttpRequest& request, int statusCode, int durationMs);
    [[nodiscard]] std::vector<HistoryEntry> getHistory(int limit = 100);
    bool clearHistory();

    // Settings management
    bool setSetting(const std::string& key, const std::string& value);
    [[nodiscard]] std::string getSetting(const std::string& key,
                                         const std::string& defaultValue = "");

    // Workspace management
    [[nodiscard]] int saveWorkspace(const Workspace& workspace);
    [[nodiscard]] std::vector<Workspace> getWorkspaces();
    [[nodiscard]] bool deleteWorkspace(int workspaceId);
    bool updateWorkspaceLastUsed(int workspaceId);
    bool ensureDefaultWorkspace();

    // Generate UUID
    static std::string generateUuid();

private:
    sqlite3* db_ = nullptr;
    std::string dbPath_;

    // Cached active environment
    std::unique_ptr<Environment> activeEnv_;
    int activeEnvWorkspaceId_ = -1;

    bool createTables();
    bool executeSQL(const std::string& sql);

    // JSON serialization helpers
    static std::string serializeKeyValues(const std::vector<KeyValue>& items);
    static std::vector<KeyValue> deserializeKeyValues(const std::string& json);
    static std::string serializeAuth(const AuthConfig& auth);
    static AuthConfig deserializeAuth(const std::string& json);
    static std::string serializeBody(const RequestBody& body);
    static RequestBody deserializeBody(const std::string& json);
    static std::string serializeEnvVariables(const std::vector<EnvVariable>& vars);
    static std::vector<EnvVariable> deserializeEnvVariables(const std::string& json);
};
