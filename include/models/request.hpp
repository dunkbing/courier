#pragma once

#include "models/http_types.hpp"
#include <chrono>
#include <string>
#include <vector>

struct HttpRequest {
    std::string id; // UUID
    std::string name;
    std::string url;
    HttpMethod method = HttpMethod::GET;
    std::vector<KeyValue> headers;
    std::vector<KeyValue> queryParams;
    RequestBody body;
    AuthConfig auth;
    std::string collectionId;
    std::string folderId;
    int sortOrder = 0;
    std::chrono::system_clock::time_point created;
    std::chrono::system_clock::time_point modified;

    HttpRequest() {
        auto now = std::chrono::system_clock::now();
        created = now;
        modified = now;
    }

    // Get full URL with query parameters resolved
    [[nodiscard]] std::string getFullUrl() const {
        if (queryParams.empty()) {
            return url;
        }

        std::string fullUrl = url;
        bool hasQuery = url.find('?') != std::string::npos;

        for (const auto& param : queryParams) {
            if (!param.enabled || param.key.empty())
                continue;

            fullUrl += hasQuery ? "&" : "?";
            hasQuery = true;
            fullUrl += param.key + "=" + param.value;
        }

        return fullUrl;
    }

    // Check if request has any content
    [[nodiscard]] bool hasBody() const {
        return body.type != BodyType::NONE &&
               (!body.content.empty() || !body.formData.empty() || !body.urlEncoded.empty());
    }

    // Get content type header value based on body type
    [[nodiscard]] std::string getContentType() const {
        switch (body.type) {
        case BodyType::JSON:
            return "application/json";
        case BodyType::FORM_DATA:
            return "multipart/form-data";
        case BodyType::URL_ENCODED:
            return "application/x-www-form-urlencoded";
        case BodyType::RAW:
            return body.contentType.empty() ? "text/plain" : body.contentType;
        case BodyType::BINARY:
            return "application/octet-stream";
        default:
            return "";
        }
    }
};

// History entry for request/response pair
struct HistoryEntry {
    std::string id;
    std::string requestId; // Optional reference to saved request
    HttpRequest request;   // Snapshot of request at execution time
    int statusCode = 0;
    std::string responseBody;
    int durationMs = 0;
    std::chrono::system_clock::time_point timestamp;

    HistoryEntry() : timestamp(std::chrono::system_clock::now()) {}
};
