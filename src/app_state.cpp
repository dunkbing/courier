#include "app_state.hpp"
#include "http/variable_resolver.hpp"
#include <filesystem>
#include <iostream>
#include <nlohmann/json.hpp>

namespace fs = std::filesystem;
using json = nlohmann::json;

AppState::AppState() {
    fs::path dbPath;

#ifdef _WIN32
    const char* home = std::getenv("USERPROFILE");
#else
    const char* home = std::getenv("HOME");
#endif

    if (home) {
        dbPath = fs::path(home) / ".courier" / "app_state.db";
    } else {
        dbPath = fs::path("./app_state.db");
    }

    dbPath_ = dbPath.string();
}

AppState::~AppState() {
    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

bool AppState::initialize() {
    // Create directory if it doesn't exist
    if (const fs::path dir = fs::path(dbPath_).parent_path(); !fs::exists(dir)) {
        fs::create_directories(dir);
    }

    int rc = sqlite3_open(dbPath_.c_str(), &db_);
    if (rc != SQLITE_OK) {
        std::cerr << "Failed to open app state database: " << sqlite3_errmsg(db_) << std::endl;
        return false;
    }

    // Enable foreign keys
    executeSQL("PRAGMA foreign_keys = ON;");

    return createTables();
}

bool AppState::createTables() {
    // Collections table
    const std::string createCollections = R"(
        CREATE TABLE IF NOT EXISTS collections (
            id TEXT PRIMARY KEY,
            name TEXT NOT NULL,
            description TEXT,
            default_auth TEXT,
            default_headers TEXT,
            workspace_id INTEGER DEFAULT 1,
            created_at INTEGER,
            modified_at INTEGER
        );
    )";

    // Folders table
    const std::string createFolders = R"(
        CREATE TABLE IF NOT EXISTS folders (
            id TEXT PRIMARY KEY,
            collection_id TEXT NOT NULL,
            parent_id TEXT,
            name TEXT NOT NULL,
            sort_order INTEGER DEFAULT 0,
            FOREIGN KEY (collection_id) REFERENCES collections(id) ON DELETE CASCADE
        );
    )";

    // Requests table
    const std::string createRequests = R"(
        CREATE TABLE IF NOT EXISTS requests (
            id TEXT PRIMARY KEY,
            collection_id TEXT,
            folder_id TEXT,
            name TEXT NOT NULL,
            method TEXT NOT NULL,
            url TEXT NOT NULL,
            headers TEXT,
            query_params TEXT,
            body TEXT,
            auth TEXT,
            sort_order INTEGER DEFAULT 0,
            created_at INTEGER,
            modified_at INTEGER,
            FOREIGN KEY (collection_id) REFERENCES collections(id) ON DELETE CASCADE
        );
    )";

    // Environments table
    const std::string createEnvironments = R"(
        CREATE TABLE IF NOT EXISTS environments (
            id TEXT PRIMARY KEY,
            name TEXT NOT NULL,
            variables TEXT NOT NULL,
            workspace_id INTEGER DEFAULT 1,
            is_active INTEGER DEFAULT 0,
            created_at INTEGER
        );
    )";

    // History table
    const std::string createHistory = R"(
        CREATE TABLE IF NOT EXISTS history (
            id TEXT PRIMARY KEY,
            request_id TEXT,
            method TEXT NOT NULL,
            url TEXT NOT NULL,
            name TEXT,
            status_code INTEGER,
            duration_ms INTEGER,
            created_at INTEGER
        );
    )";

    // Settings table
    const std::string createSettings = R"(
        CREATE TABLE IF NOT EXISTS app_settings (
            key TEXT PRIMARY KEY,
            value TEXT NOT NULL,
            updated_at INTEGER
        );
    )";

    // Workspaces table
    const std::string createWorkspaces = R"(
        CREATE TABLE IF NOT EXISTS workspaces (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT NOT NULL UNIQUE,
            description TEXT,
            created_at INTEGER,
            last_used INTEGER
        );
    )";

    bool success = executeSQL(createCollections) && executeSQL(createFolders) &&
                   executeSQL(createRequests) && executeSQL(createEnvironments) &&
                   executeSQL(createHistory) && executeSQL(createSettings) &&
                   executeSQL(createWorkspaces);

    if (success) {
        ensureDefaultWorkspace();
    }

    return success;
}

bool AppState::executeSQL(const std::string& sql) {
    char* errMsg = nullptr;
    int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        std::cerr << "SQL error: " << errMsg << std::endl;
        sqlite3_free(errMsg);
        return false;
    }
    return true;
}

std::string AppState::generateUuid() {
    return VariableResolver::generateUuid();
}

// JSON Serialization helpers
std::string AppState::serializeKeyValues(const std::vector<KeyValue>& items) {
    json arr = json::array();
    for (const auto& item : items) {
        arr.push_back({{"key", item.key}, {"value", item.value}, {"enabled", item.enabled}});
    }
    return arr.dump();
}

std::vector<KeyValue> AppState::deserializeKeyValues(const std::string& jsonStr) {
    std::vector<KeyValue> items;
    if (jsonStr.empty())
        return items;

    try {
        json arr = json::parse(jsonStr);
        for (const auto& item : arr) {
            KeyValue kv;
            kv.key = item.value("key", "");
            kv.value = item.value("value", "");
            kv.enabled = item.value("enabled", true);
            items.push_back(kv);
        }
    } catch (...) {
    }

    return items;
}

std::string AppState::serializeAuth(const AuthConfig& auth) {
    json obj;
    obj["type"] = authTypeToString(auth.type);
    obj["token"] = auth.token;
    obj["username"] = auth.username;
    obj["password"] = auth.password;
    obj["apiKey"] = auth.apiKey;
    obj["apiKeyHeader"] = auth.apiKeyHeader;
    obj["apiKeyInHeader"] = auth.apiKeyInHeader;
    return obj.dump();
}

AuthConfig AppState::deserializeAuth(const std::string& jsonStr) {
    AuthConfig auth;
    if (jsonStr.empty())
        return auth;

    try {
        json obj = json::parse(jsonStr);
        auth.type = stringToAuthType(obj.value("type", "none"));
        auth.token = obj.value("token", "");
        auth.username = obj.value("username", "");
        auth.password = obj.value("password", "");
        auth.apiKey = obj.value("apiKey", "");
        auth.apiKeyHeader = obj.value("apiKeyHeader", "X-API-Key");
        auth.apiKeyInHeader = obj.value("apiKeyInHeader", true);
    } catch (...) {
    }

    return auth;
}

std::string AppState::serializeBody(const RequestBody& body) {
    json obj;
    obj["type"] = bodyTypeToString(body.type);
    obj["content"] = body.content;
    obj["contentType"] = body.contentType;
    obj["filePath"] = body.filePath;

    json formData = json::array();
    for (const auto& field : body.formData) {
        formData.push_back(
            {{"key", field.key}, {"value", field.value}, {"enabled", field.enabled}});
    }
    obj["formData"] = formData;

    json urlEncoded = json::array();
    for (const auto& param : body.urlEncoded) {
        urlEncoded.push_back(
            {{"key", param.key}, {"value", param.value}, {"enabled", param.enabled}});
    }
    obj["urlEncoded"] = urlEncoded;

    return obj.dump();
}

RequestBody AppState::deserializeBody(const std::string& jsonStr) {
    RequestBody body;
    if (jsonStr.empty())
        return body;

    try {
        json obj = json::parse(jsonStr);
        body.type = stringToBodyType(obj.value("type", "none"));
        body.content = obj.value("content", "");
        body.contentType = obj.value("contentType", "application/json");
        body.filePath = obj.value("filePath", "");

        if (obj.contains("formData")) {
            for (const auto& field : obj["formData"]) {
                KeyValue kv;
                kv.key = field.value("key", "");
                kv.value = field.value("value", "");
                kv.enabled = field.value("enabled", true);
                body.formData.push_back(kv);
            }
        }

        if (obj.contains("urlEncoded")) {
            for (const auto& param : obj["urlEncoded"]) {
                KeyValue kv;
                kv.key = param.value("key", "");
                kv.value = param.value("value", "");
                kv.enabled = param.value("enabled", true);
                body.urlEncoded.push_back(kv);
            }
        }
    } catch (...) {
    }

    return body;
}

std::string AppState::serializeEnvVariables(const std::vector<EnvVariable>& vars) {
    json arr = json::array();
    for (const auto& var : vars) {
        arr.push_back({{"key", var.key},
                       {"initialValue", var.initialValue},
                       {"currentValue", var.currentValue},
                       {"enabled", var.enabled},
                       {"isSecret", var.isSecret}});
    }
    return arr.dump();
}

std::vector<EnvVariable> AppState::deserializeEnvVariables(const std::string& jsonStr) {
    std::vector<EnvVariable> vars;
    if (jsonStr.empty())
        return vars;

    try {
        json arr = json::parse(jsonStr);
        for (const auto& item : arr) {
            EnvVariable var;
            var.key = item.value("key", "");
            var.initialValue = item.value("initialValue", "");
            var.currentValue = item.value("currentValue", var.initialValue);
            var.enabled = item.value("enabled", true);
            var.isSecret = item.value("isSecret", false);
            vars.push_back(var);
        }
    } catch (...) {
    }

    return vars;
}

// Collection CRUD
std::string AppState::saveCollection(const ApiCollection& collection) {
    std::string id = collection.id.empty() ? generateUuid() : collection.id;
    auto now = std::chrono::duration_cast<std::chrono::seconds>(
                   std::chrono::system_clock::now().time_since_epoch())
                   .count();

    std::string sql = R"(
        INSERT INTO collections (id, name, description, default_auth, default_headers, workspace_id, created_at, modified_at)
        VALUES (?, ?, ?, ?, ?, ?, ?, ?);
    )";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return "";
    }

    std::string authJson = serializeAuth(collection.defaultAuth);
    std::string headersJson = serializeKeyValues(collection.defaultHeaders);

    sqlite3_bind_text(stmt, 1, id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, collection.name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, collection.description.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, authJson.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, headersJson.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 6, collection.workspaceId);
    sqlite3_bind_int64(stmt, 7, now);
    sqlite3_bind_int64(stmt, 8, now);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE ? id : "";
}

bool AppState::updateCollection(const ApiCollection& collection) {
    auto now = std::chrono::duration_cast<std::chrono::seconds>(
                   std::chrono::system_clock::now().time_since_epoch())
                   .count();

    std::string sql = R"(
        UPDATE collections SET name = ?, description = ?, default_auth = ?, default_headers = ?, modified_at = ?
        WHERE id = ?;
    )";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }

    std::string authJson = serializeAuth(collection.defaultAuth);
    std::string headersJson = serializeKeyValues(collection.defaultHeaders);

    sqlite3_bind_text(stmt, 1, collection.name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, collection.description.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, authJson.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, headersJson.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 5, now);
    sqlite3_bind_text(stmt, 6, collection.id.c_str(), -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE;
}

std::vector<ApiCollection> AppState::getCollections(int workspaceId) {
    std::vector<ApiCollection> collections;

    std::string sql = R"(
        SELECT id, name, description, default_auth, default_headers, workspace_id, created_at, modified_at
        FROM collections WHERE workspace_id = ? ORDER BY name;
    )";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return collections;
    }

    sqlite3_bind_int(stmt, 1, workspaceId);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        ApiCollection col;
        col.id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        col.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));

        const char* desc = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        col.description = desc ? desc : "";

        const char* authJson = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        col.defaultAuth = deserializeAuth(authJson ? authJson : "");

        const char* headersJson = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
        col.defaultHeaders = deserializeKeyValues(headersJson ? headersJson : "");

        col.workspaceId = sqlite3_column_int(stmt, 5);

        // Load folders for this collection
        col.folders = getFolders(col.id);

        collections.push_back(col);
    }

    sqlite3_finalize(stmt);
    return collections;
}

bool AppState::deleteCollection(const std::string& id) {
    std::string sql = "DELETE FROM collections WHERE id = ?;";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_text(stmt, 1, id.c_str(), -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE;
}

// Request CRUD
std::string AppState::saveRequest(const HttpRequest& request) {
    std::string id = request.id.empty() ? generateUuid() : request.id;
    auto now = std::chrono::duration_cast<std::chrono::seconds>(
                   std::chrono::system_clock::now().time_since_epoch())
                   .count();

    std::string sql = R"(
        INSERT INTO requests (id, collection_id, folder_id, name, method, url, headers, query_params, body, auth, sort_order, created_at, modified_at)
        VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);
    )";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return "";
    }

    std::string methodStr = httpMethodToString(request.method);
    std::string headersJson = serializeKeyValues(request.headers);
    std::string paramsJson = serializeKeyValues(request.queryParams);
    std::string bodyJson = serializeBody(request.body);
    std::string authJson = serializeAuth(request.auth);

    sqlite3_bind_text(stmt, 1, id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, request.collectionId.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, request.folderId.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, request.name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, methodStr.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 6, request.url.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 7, headersJson.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 8, paramsJson.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 9, bodyJson.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 10, authJson.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 11, request.sortOrder);
    sqlite3_bind_int64(stmt, 12, now);
    sqlite3_bind_int64(stmt, 13, now);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE ? id : "";
}

bool AppState::updateRequest(const HttpRequest& request) {
    auto now = std::chrono::duration_cast<std::chrono::seconds>(
                   std::chrono::system_clock::now().time_since_epoch())
                   .count();

    std::string sql = R"(
        UPDATE requests SET name = ?, method = ?, url = ?, headers = ?, query_params = ?, body = ?, auth = ?, collection_id = ?, folder_id = ?, sort_order = ?, modified_at = ?
        WHERE id = ?;
    )";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }

    std::string methodStr = httpMethodToString(request.method);
    std::string headersJson = serializeKeyValues(request.headers);
    std::string paramsJson = serializeKeyValues(request.queryParams);
    std::string bodyJson = serializeBody(request.body);
    std::string authJson = serializeAuth(request.auth);

    sqlite3_bind_text(stmt, 1, request.name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, methodStr.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, request.url.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, headersJson.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, paramsJson.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 6, bodyJson.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 7, authJson.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 8, request.collectionId.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 9, request.folderId.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 10, request.sortOrder);
    sqlite3_bind_int64(stmt, 11, now);
    sqlite3_bind_text(stmt, 12, request.id.c_str(), -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE;
}

std::vector<HttpRequest> AppState::getRequests(const std::string& collectionId) {
    std::vector<HttpRequest> requests;

    std::string sql = R"(
        SELECT id, collection_id, folder_id, name, method, url, headers, query_params, body, auth, sort_order, created_at, modified_at
        FROM requests WHERE collection_id = ? ORDER BY sort_order, name;
    )";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return requests;
    }

    sqlite3_bind_text(stmt, 1, collectionId.c_str(), -1, SQLITE_TRANSIENT);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        HttpRequest req;
        req.id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        req.collectionId = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));

        const char* folderId = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        req.folderId = folderId ? folderId : "";

        req.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        req.method =
            stringToHttpMethod(reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4)));
        req.url = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 5));

        const char* headersJson = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 6));
        req.headers = deserializeKeyValues(headersJson ? headersJson : "");

        const char* paramsJson = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 7));
        req.queryParams = deserializeKeyValues(paramsJson ? paramsJson : "");

        const char* bodyJson = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 8));
        req.body = deserializeBody(bodyJson ? bodyJson : "");

        const char* authJson = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 9));
        req.auth = deserializeAuth(authJson ? authJson : "");

        req.sortOrder = sqlite3_column_int(stmt, 10);

        requests.push_back(req);
    }

    sqlite3_finalize(stmt);
    return requests;
}

std::vector<HttpRequest> AppState::getAllRequests(int workspaceId) {
    std::vector<HttpRequest> requests;

    std::string sql = R"(
        SELECT r.id, r.collection_id, r.folder_id, r.name, r.method, r.url, r.headers, r.query_params, r.body, r.auth, r.sort_order
        FROM requests r
        JOIN collections c ON r.collection_id = c.id
        WHERE c.workspace_id = ?
        ORDER BY r.sort_order, r.name;
    )";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return requests;
    }

    sqlite3_bind_int(stmt, 1, workspaceId);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        HttpRequest req;
        req.id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        req.collectionId = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));

        const char* folderId = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        req.folderId = folderId ? folderId : "";

        req.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        req.method =
            stringToHttpMethod(reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4)));
        req.url = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 5));

        const char* headersJson = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 6));
        req.headers = deserializeKeyValues(headersJson ? headersJson : "");

        const char* paramsJson = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 7));
        req.queryParams = deserializeKeyValues(paramsJson ? paramsJson : "");

        const char* bodyJson = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 8));
        req.body = deserializeBody(bodyJson ? bodyJson : "");

        const char* authJson = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 9));
        req.auth = deserializeAuth(authJson ? authJson : "");

        req.sortOrder = sqlite3_column_int(stmt, 10);

        requests.push_back(req);
    }

    sqlite3_finalize(stmt);
    return requests;
}

bool AppState::deleteRequest(const std::string& id) {
    std::string sql = "DELETE FROM requests WHERE id = ?;";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_text(stmt, 1, id.c_str(), -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE;
}

// Folder CRUD
std::string AppState::saveFolder(const Folder& folder) {
    std::string id = folder.id.empty() ? generateUuid() : folder.id;

    std::string sql = R"(
        INSERT INTO folders (id, collection_id, parent_id, name, sort_order)
        VALUES (?, ?, ?, ?, ?);
    )";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return "";
    }

    sqlite3_bind_text(stmt, 1, id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, folder.collectionId.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, folder.parentId.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, folder.name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 5, folder.sortOrder);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE ? id : "";
}

bool AppState::updateFolder(const Folder& folder) {
    std::string sql = "UPDATE folders SET name = ?, parent_id = ?, sort_order = ? WHERE id = ?;";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_text(stmt, 1, folder.name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, folder.parentId.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 3, folder.sortOrder);
    sqlite3_bind_text(stmt, 4, folder.id.c_str(), -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE;
}

std::vector<Folder> AppState::getFolders(const std::string& collectionId) {
    std::vector<Folder> folders;

    std::string sql = R"(
        SELECT id, collection_id, parent_id, name, sort_order
        FROM folders WHERE collection_id = ? ORDER BY sort_order, name;
    )";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return folders;
    }

    sqlite3_bind_text(stmt, 1, collectionId.c_str(), -1, SQLITE_TRANSIENT);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        Folder folder;
        folder.id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        folder.collectionId = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));

        const char* parentId = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        folder.parentId = parentId ? parentId : "";

        folder.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        folder.sortOrder = sqlite3_column_int(stmt, 4);

        folders.push_back(folder);
    }

    sqlite3_finalize(stmt);
    return folders;
}

bool AppState::deleteFolder(const std::string& id) {
    std::string sql = "DELETE FROM folders WHERE id = ?;";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_text(stmt, 1, id.c_str(), -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE;
}

// Environment CRUD
std::string AppState::saveEnvironment(const Environment& env) {
    std::string id = env.id.empty() ? generateUuid() : env.id;
    auto now = std::chrono::duration_cast<std::chrono::seconds>(
                   std::chrono::system_clock::now().time_since_epoch())
                   .count();

    std::string sql = R"(
        INSERT INTO environments (id, name, variables, workspace_id, is_active, created_at)
        VALUES (?, ?, ?, ?, ?, ?);
    )";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return "";
    }

    std::string varsJson = serializeEnvVariables(env.variables);

    sqlite3_bind_text(stmt, 1, id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, env.name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, varsJson.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 4, env.workspaceId);
    sqlite3_bind_int(stmt, 5, env.isActive ? 1 : 0);
    sqlite3_bind_int64(stmt, 6, now);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE ? id : "";
}

bool AppState::updateEnvironment(const Environment& env) {
    std::string sql =
        "UPDATE environments SET name = ?, variables = ?, is_active = ? WHERE id = ?;";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }

    std::string varsJson = serializeEnvVariables(env.variables);

    sqlite3_bind_text(stmt, 1, env.name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, varsJson.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 3, env.isActive ? 1 : 0);
    sqlite3_bind_text(stmt, 4, env.id.c_str(), -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    // Invalidate cache
    activeEnvWorkspaceId_ = -1;

    return rc == SQLITE_DONE;
}

std::vector<Environment> AppState::getEnvironments(int workspaceId) {
    std::vector<Environment> environments;

    std::string sql = R"(
        SELECT id, name, variables, workspace_id, is_active, created_at
        FROM environments WHERE workspace_id = ? ORDER BY name;
    )";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return environments;
    }

    sqlite3_bind_int(stmt, 1, workspaceId);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        Environment env;
        env.id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        env.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));

        const char* varsJson = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        env.variables = deserializeEnvVariables(varsJson ? varsJson : "");

        env.workspaceId = sqlite3_column_int(stmt, 3);
        env.isActive = sqlite3_column_int(stmt, 4) != 0;

        environments.push_back(env);
    }

    sqlite3_finalize(stmt);
    return environments;
}

Environment* AppState::getActiveEnvironment(int workspaceId) {
    // Return cached if valid
    if (activeEnvWorkspaceId_ == workspaceId && activeEnv_) {
        return activeEnv_.get();
    }

    std::string sql = R"(
        SELECT id, name, variables, workspace_id, is_active, created_at
        FROM environments WHERE workspace_id = ? AND is_active = 1 LIMIT 1;
    )";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return nullptr;
    }

    sqlite3_bind_int(stmt, 1, workspaceId);

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        activeEnv_ = std::make_unique<Environment>();
        activeEnv_->id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        activeEnv_->name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));

        const char* varsJson = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        activeEnv_->variables = deserializeEnvVariables(varsJson ? varsJson : "");

        activeEnv_->workspaceId = sqlite3_column_int(stmt, 3);
        activeEnv_->isActive = true;

        activeEnvWorkspaceId_ = workspaceId;
    } else {
        activeEnv_.reset();
        activeEnvWorkspaceId_ = workspaceId;
    }

    sqlite3_finalize(stmt);
    return activeEnv_.get();
}

bool AppState::setActiveEnvironment(const std::string& id, int workspaceId) {
    // Deactivate all environments in workspace
    std::string sql1 = "UPDATE environments SET is_active = 0 WHERE workspace_id = ?;";
    sqlite3_stmt* stmt1;
    if (sqlite3_prepare_v2(db_, sql1.c_str(), -1, &stmt1, nullptr) == SQLITE_OK) {
        sqlite3_bind_int(stmt1, 1, workspaceId);
        sqlite3_step(stmt1);
        sqlite3_finalize(stmt1);
    }

    // Activate the selected environment
    if (!id.empty()) {
        std::string sql2 = "UPDATE environments SET is_active = 1 WHERE id = ?;";
        sqlite3_stmt* stmt2;
        if (sqlite3_prepare_v2(db_, sql2.c_str(), -1, &stmt2, nullptr) != SQLITE_OK) {
            return false;
        }

        sqlite3_bind_text(stmt2, 1, id.c_str(), -1, SQLITE_TRANSIENT);
        int rc = sqlite3_step(stmt2);
        sqlite3_finalize(stmt2);

        if (rc != SQLITE_DONE) {
            return false;
        }
    }

    // Invalidate cache
    activeEnvWorkspaceId_ = -1;

    return true;
}

bool AppState::deleteEnvironment(const std::string& id) {
    std::string sql = "DELETE FROM environments WHERE id = ?;";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_text(stmt, 1, id.c_str(), -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    // Invalidate cache
    activeEnvWorkspaceId_ = -1;

    return rc == SQLITE_DONE;
}

// History
void AppState::addToHistory(const HttpRequest& request, int statusCode, int durationMs) {
    std::string id = generateUuid();
    auto now = std::chrono::duration_cast<std::chrono::seconds>(
                   std::chrono::system_clock::now().time_since_epoch())
                   .count();

    std::string sql = R"(
        INSERT INTO history (id, request_id, method, url, name, status_code, duration_ms, created_at)
        VALUES (?, ?, ?, ?, ?, ?, ?, ?);
    )";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return;
    }

    std::string methodStr = httpMethodToString(request.method);

    sqlite3_bind_text(stmt, 1, id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, request.id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, methodStr.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, request.url.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, request.name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 6, statusCode);
    sqlite3_bind_int(stmt, 7, durationMs);
    sqlite3_bind_int64(stmt, 8, now);

    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

std::vector<HistoryEntry> AppState::getHistory(int limit) {
    std::vector<HistoryEntry> history;

    std::string sql = R"(
        SELECT id, request_id, method, url, name, status_code, duration_ms, created_at
        FROM history ORDER BY created_at DESC LIMIT ?;
    )";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return history;
    }

    sqlite3_bind_int(stmt, 1, limit);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        HistoryEntry entry;
        entry.id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));

        const char* reqId = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        entry.requestId = reqId ? reqId : "";

        entry.request.method =
            stringToHttpMethod(reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2)));
        entry.request.url = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));

        const char* name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
        entry.request.name = name ? name : "";

        entry.statusCode = sqlite3_column_int(stmt, 5);
        entry.durationMs = sqlite3_column_int(stmt, 6);

        history.push_back(entry);
    }

    sqlite3_finalize(stmt);
    return history;
}

bool AppState::clearHistory() {
    return executeSQL("DELETE FROM history;");
}

// Settings
bool AppState::setSetting(const std::string& key, const std::string& value) {
    auto now = std::chrono::duration_cast<std::chrono::seconds>(
                   std::chrono::system_clock::now().time_since_epoch())
                   .count();

    std::string sql = R"(
        INSERT OR REPLACE INTO app_settings (key, value, updated_at)
        VALUES (?, ?, ?);
    )";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_text(stmt, 1, key.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, value.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 3, now);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE;
}

std::string AppState::getSetting(const std::string& key, const std::string& defaultValue) {
    std::string sql = "SELECT value FROM app_settings WHERE key = ?;";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return defaultValue;
    }

    sqlite3_bind_text(stmt, 1, key.c_str(), -1, SQLITE_TRANSIENT);

    std::string result = defaultValue;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        const char* value = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        if (value) {
            result = value;
        }
    }

    sqlite3_finalize(stmt);
    return result;
}

// Workspace
int AppState::saveWorkspace(const Workspace& workspace) {
    auto now = std::chrono::duration_cast<std::chrono::seconds>(
                   std::chrono::system_clock::now().time_since_epoch())
                   .count();

    std::string sql = R"(
        INSERT INTO workspaces (name, description, created_at, last_used)
        VALUES (?, ?, ?, ?);
    )";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return -1;
    }

    sqlite3_bind_text(stmt, 1, workspace.name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, workspace.description.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 3, now);
    sqlite3_bind_int64(stmt, 4, now);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc == SQLITE_DONE) {
        return static_cast<int>(sqlite3_last_insert_rowid(db_));
    }

    return -1;
}

std::vector<Workspace> AppState::getWorkspaces() {
    std::vector<Workspace> workspaces;

    std::string sql = "SELECT id, name, description, created_at, last_used FROM workspaces ORDER "
                      "BY last_used DESC;";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return workspaces;
    }

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        Workspace ws;
        ws.id = sqlite3_column_int(stmt, 0);
        ws.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));

        const char* desc = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        ws.description = desc ? desc : "";

        workspaces.push_back(ws);
    }

    sqlite3_finalize(stmt);
    return workspaces;
}

bool AppState::deleteWorkspace(int workspaceId) {
    if (workspaceId == 1)
        return false; // Protect default workspace

    // Move collections to default workspace
    std::string sql1 = "UPDATE collections SET workspace_id = 1 WHERE workspace_id = ?;";
    sqlite3_stmt* stmt1;
    if (sqlite3_prepare_v2(db_, sql1.c_str(), -1, &stmt1, nullptr) == SQLITE_OK) {
        sqlite3_bind_int(stmt1, 1, workspaceId);
        sqlite3_step(stmt1);
        sqlite3_finalize(stmt1);
    }

    // Move environments to default workspace
    std::string sql2 = "UPDATE environments SET workspace_id = 1 WHERE workspace_id = ?;";
    sqlite3_stmt* stmt2;
    if (sqlite3_prepare_v2(db_, sql2.c_str(), -1, &stmt2, nullptr) == SQLITE_OK) {
        sqlite3_bind_int(stmt2, 1, workspaceId);
        sqlite3_step(stmt2);
        sqlite3_finalize(stmt2);
    }

    // Delete workspace
    std::string sql3 = "DELETE FROM workspaces WHERE id = ?;";
    sqlite3_stmt* stmt3;
    if (sqlite3_prepare_v2(db_, sql3.c_str(), -1, &stmt3, nullptr) != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_int(stmt3, 1, workspaceId);
    int rc = sqlite3_step(stmt3);
    sqlite3_finalize(stmt3);

    return rc == SQLITE_DONE;
}

bool AppState::updateWorkspaceLastUsed(int workspaceId) {
    auto now = std::chrono::duration_cast<std::chrono::seconds>(
                   std::chrono::system_clock::now().time_since_epoch())
                   .count();

    std::string sql = "UPDATE workspaces SET last_used = ? WHERE id = ?;";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_int64(stmt, 1, now);
    sqlite3_bind_int(stmt, 2, workspaceId);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE;
}

bool AppState::ensureDefaultWorkspace() {
    std::string sql = "SELECT COUNT(*) FROM workspaces WHERE id = 1;";

    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }

    int count = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        count = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);

    if (count > 0)
        return true;

    auto now = std::chrono::duration_cast<std::chrono::seconds>(
                   std::chrono::system_clock::now().time_since_epoch())
                   .count();

    std::string insertSql = R"(
        INSERT INTO workspaces (id, name, description, created_at, last_used)
        VALUES (1, 'Default', 'Default workspace', ?, ?);
    )";

    sqlite3_stmt* stmt2;
    if (sqlite3_prepare_v2(db_, insertSql.c_str(), -1, &stmt2, nullptr) != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_int64(stmt2, 1, now);
    sqlite3_bind_int64(stmt2, 2, now);

    int rc = sqlite3_step(stmt2);
    sqlite3_finalize(stmt2);

    return rc == SQLITE_DONE;
}
