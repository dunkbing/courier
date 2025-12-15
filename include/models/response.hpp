#pragma once

#include "models/http_types.hpp"
#include <chrono>
#include <string>
#include <vector>

struct HttpResponse {
    int statusCode = 0;
    std::string statusText;
    std::vector<KeyValue> headers;
    std::string body;
    std::string contentType;
    size_t bodySize = 0;
    std::chrono::milliseconds duration{0};
    std::chrono::system_clock::time_point timestamp;
    std::string error;
    bool success = false;

    HttpResponse() : timestamp(std::chrono::system_clock::now()) {}

    // Check if response is successful (2xx status code)
    [[nodiscard]] bool isSuccess() const {
        return statusCode >= 200 && statusCode < 300;
    }

    // Check if response is redirect (3xx status code)
    [[nodiscard]] bool isRedirect() const {
        return statusCode >= 300 && statusCode < 400;
    }

    // Check if response is client error (4xx status code)
    [[nodiscard]] bool isClientError() const {
        return statusCode >= 400 && statusCode < 500;
    }

    // Check if response is server error (5xx status code)
    [[nodiscard]] bool isServerError() const {
        return statusCode >= 500 && statusCode < 600;
    }

    // Get a header value by name (case-insensitive)
    [[nodiscard]] std::string getHeader(const std::string& name) const {
        for (const auto& header : headers) {
            // Case-insensitive comparison
            if (header.key.size() == name.size()) {
                bool match = true;
                for (size_t i = 0; i < name.size(); ++i) {
                    if (std::tolower(header.key[i]) != std::tolower(name[i])) {
                        match = false;
                        break;
                    }
                }
                if (match)
                    return header.value;
            }
        }
        return "";
    }

    // Check if response body is JSON
    [[nodiscard]] bool isJson() const {
        return contentType.find("application/json") != std::string::npos ||
               contentType.find("text/json") != std::string::npos;
    }

    // Check if response body is HTML
    [[nodiscard]] bool isHtml() const {
        return contentType.find("text/html") != std::string::npos;
    }

    // Check if response body is XML
    [[nodiscard]] bool isXml() const {
        return contentType.find("application/xml") != std::string::npos ||
               contentType.find("text/xml") != std::string::npos;
    }

    // Get formatted size string
    [[nodiscard]] std::string getFormattedSize() const {
        if (bodySize < 1024) {
            return std::to_string(bodySize) + " B";
        } else if (bodySize < 1024 * 1024) {
            return std::to_string(bodySize / 1024) + "." +
                   std::to_string((bodySize % 1024) * 10 / 1024) + " KB";
        } else {
            return std::to_string(bodySize / (1024 * 1024)) + "." +
                   std::to_string((bodySize % (1024 * 1024)) * 10 / (1024 * 1024)) + " MB";
        }
    }

    // Get formatted duration string
    [[nodiscard]] std::string getFormattedDuration() const {
        auto ms = duration.count();
        if (ms < 1000) {
            return std::to_string(ms) + " ms";
        } else {
            return std::to_string(ms / 1000) + "." + std::to_string((ms % 1000) / 100) + " s";
        }
    }

    // Get status text for display
    [[nodiscard]] std::string getStatusDisplay() const {
        if (!error.empty()) {
            return "Error: " + error;
        }
        return std::to_string(statusCode) + " " + statusText;
    }
};
