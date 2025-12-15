#pragma once

#include <string>
#include <vector>

enum class HttpMethod {
    GET,
    POST,
    PUT,
    PATCH,
    DELETE_, // DELETE is a macro on some platforms
    HEAD,
    OPTIONS
};

enum class BodyType { NONE, JSON, FORM_DATA, URL_ENCODED, RAW, BINARY };

enum class AuthType { NONE, BEARER, BASIC, API_KEY };

struct KeyValue {
    std::string key;
    std::string value;
    bool enabled = true;
    std::string description;

    KeyValue() = default;
    KeyValue(std::string k, std::string v, bool e = true)
        : key(std::move(k)), value(std::move(v)), enabled(e) {}
    KeyValue(std::string k, std::string v, bool e, std::string desc)
        : key(std::move(k)), value(std::move(v)), enabled(e), description(std::move(desc)) {}
};

struct AuthConfig {
    AuthType type = AuthType::NONE;
    std::string token;                      // Bearer token
    std::string username;                   // Basic auth
    std::string password;                   // Basic auth
    std::string apiKey;                     // API key value
    std::string apiKeyHeader = "X-API-Key"; // API key header name
    bool apiKeyInHeader = true;             // true = header, false = query param
};

struct RequestBody {
    BodyType type = BodyType::NONE;
    std::string content;              // JSON, raw text
    std::vector<KeyValue> formData;   // Form fields
    std::vector<KeyValue> urlEncoded; // URL encoded params
    std::string filePath;             // Binary file path
    std::string contentType = "application/json";
};

// Helper functions for HTTP method conversion
inline std::string httpMethodToString(HttpMethod method) {
    switch (method) {
    case HttpMethod::GET:
        return "GET";
    case HttpMethod::POST:
        return "POST";
    case HttpMethod::PUT:
        return "PUT";
    case HttpMethod::PATCH:
        return "PATCH";
    case HttpMethod::DELETE_:
        return "DELETE";
    case HttpMethod::HEAD:
        return "HEAD";
    case HttpMethod::OPTIONS:
        return "OPTIONS";
    default:
        return "GET";
    }
}

inline HttpMethod stringToHttpMethod(const std::string& str) {
    if (str == "GET")
        return HttpMethod::GET;
    if (str == "POST")
        return HttpMethod::POST;
    if (str == "PUT")
        return HttpMethod::PUT;
    if (str == "PATCH")
        return HttpMethod::PATCH;
    if (str == "DELETE")
        return HttpMethod::DELETE_;
    if (str == "HEAD")
        return HttpMethod::HEAD;
    if (str == "OPTIONS")
        return HttpMethod::OPTIONS;
    return HttpMethod::GET;
}

inline std::string authTypeToString(AuthType type) {
    switch (type) {
    case AuthType::NONE:
        return "none";
    case AuthType::BEARER:
        return "bearer";
    case AuthType::BASIC:
        return "basic";
    case AuthType::API_KEY:
        return "api_key";
    default:
        return "none";
    }
}

inline AuthType stringToAuthType(const std::string& str) {
    if (str == "bearer")
        return AuthType::BEARER;
    if (str == "basic")
        return AuthType::BASIC;
    if (str == "api_key")
        return AuthType::API_KEY;
    return AuthType::NONE;
}

inline std::string bodyTypeToString(BodyType type) {
    switch (type) {
    case BodyType::NONE:
        return "none";
    case BodyType::JSON:
        return "json";
    case BodyType::FORM_DATA:
        return "form_data";
    case BodyType::URL_ENCODED:
        return "url_encoded";
    case BodyType::RAW:
        return "raw";
    case BodyType::BINARY:
        return "binary";
    default:
        return "none";
    }
}

inline BodyType stringToBodyType(const std::string& str) {
    if (str == "json")
        return BodyType::JSON;
    if (str == "form_data")
        return BodyType::FORM_DATA;
    if (str == "url_encoded")
        return BodyType::URL_ENCODED;
    if (str == "raw")
        return BodyType::RAW;
    if (str == "binary")
        return BodyType::BINARY;
    return BodyType::NONE;
}
