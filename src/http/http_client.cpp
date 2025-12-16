#include "http/http_client.hpp"
#include "http/variable_resolver.hpp"
#include "utils/logger.hpp"
#include <curl/curl.h>
#include <format>
#include <sstream>

bool HttpClient::curlInitialized_ = false;

HttpClient::HttpClient() {
    if (!curlInitialized_) {
        curl_global_init(CURL_GLOBAL_ALL);
        curlInitialized_ = true;
    }
}

HttpClient::~HttpClient() {
    // Wait for any pending async operation
    if (requestOp_.isRunning()) {
        requestOp_.cancel();
    }
}

HttpResponse HttpClient::execute(const HttpRequest& request, const Environment* env) {
    return executeInternal(request, env);
}

void HttpClient::executeAsync(const HttpRequest& request, const Environment* env) {
    if (requestOp_.isRunning()) {
        return;
    }

    // Capture copies for async execution
    HttpRequest reqCopy = request;
    Environment envCopy;
    const Environment* envPtr = nullptr;
    if (env) {
        envCopy = *env;
        envPtr = &envCopy;
    }

    requestOp_.start([this, reqCopy, envCopy, envPtr]() mutable {
        const Environment* e = envPtr ? &envCopy : nullptr;
        return executeInternal(reqCopy, e);
    });
}

bool HttpClient::checkStatus() {
    return requestOp_.check([this](HttpResponse response) { lastResponse_ = std::move(response); });
}

bool HttpClient::isRunning() const {
    return requestOp_.isRunning();
}

void HttpClient::cancel() {
    requestOp_.cancel();
}

std::optional<HttpResponse> HttpClient::getLastResponse() const {
    return lastResponse_;
}

void HttpClient::setTimeout(std::chrono::milliseconds ms) {
    timeout_ = ms;
}

void HttpClient::setFollowRedirects(bool follow) {
    followRedirects_ = follow;
}

void HttpClient::setVerifySSL(bool verify) {
    verifySSL_ = verify;
}

void HttpClient::setProxy(const std::string& proxy) {
    proxy_ = proxy;
}

std::string HttpClient::resolveVariables(const std::string& text, const Environment* env) {
    return VariableResolver::resolve(text, env);
}

std::string HttpClient::buildUrl(const HttpRequest& request, const Environment* env) {
    std::string url = resolveVariables(request.url, env);

    // Add query parameters
    bool hasQuery = url.find('?') != std::string::npos;
    for (const auto& param : request.queryParams) {
        if (!param.enabled || param.key.empty())
            continue;

        url += hasQuery ? "&" : "?";
        hasQuery = true;

        // URL encode key and value
        CURL* curl = curl_easy_init();
        if (curl) {
            char* encodedKey =
                curl_easy_escape(curl, param.key.c_str(), static_cast<int>(param.key.length()));
            char* encodedValue =
                curl_easy_escape(curl, resolveVariables(param.value, env).c_str(), 0);

            if (encodedKey && encodedValue) {
                url += encodedKey;
                url += "=";
                url += encodedValue;
            }

            if (encodedKey)
                curl_free(encodedKey);
            if (encodedValue)
                curl_free(encodedValue);
            curl_easy_cleanup(curl);
        } else {
            url += param.key + "=" + resolveVariables(param.value, env);
        }
    }

    return url;
}

void HttpClient::applyAuth(CURL* curl, const AuthConfig& auth, const Environment* env) {
    switch (auth.type) {
    case AuthType::BEARER: {
        std::string token = resolveVariables(auth.token, env);
        std::string header = "Authorization: Bearer " + token;
        struct curl_slist* headers = nullptr;
        headers = curl_slist_append(headers, header.c_str());
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        break;
    }
    case AuthType::BASIC: {
        std::string username = resolveVariables(auth.username, env);
        std::string password = resolveVariables(auth.password, env);
        curl_easy_setopt(curl, CURLOPT_HTTPAUTH, CURLAUTH_BASIC);
        curl_easy_setopt(curl, CURLOPT_USERNAME, username.c_str());
        curl_easy_setopt(curl, CURLOPT_PASSWORD, password.c_str());
        break;
    }
    case AuthType::API_KEY: {
        // API key is handled via headers (added in buildHeaders)
        break;
    }
    default:
        break;
    }
}

struct curl_slist* HttpClient::buildHeaders(const HttpRequest& request, const Environment* env) {
    struct curl_slist* headers = nullptr;

    // Add request headers
    for (const auto& header : request.headers) {
        if (!header.enabled || header.key.empty())
            continue;

        std::string headerLine = header.key + ": " + resolveVariables(header.value, env);
        headers = curl_slist_append(headers, headerLine.c_str());
    }

    // Add Content-Type if body exists
    if (request.hasBody()) {
        std::string contentType = "Content-Type: " + request.getContentType();
        headers = curl_slist_append(headers, contentType.c_str());
    }

    // Add API Key header if auth type is API_KEY
    if (request.auth.type == AuthType::API_KEY && request.auth.apiKeyInHeader) {
        std::string apiKey = resolveVariables(request.auth.apiKey, env);
        std::string headerName =
            request.auth.apiKeyHeader.empty() ? "X-API-Key" : request.auth.apiKeyHeader;
        std::string headerLine = headerName + ": " + apiKey;
        headers = curl_slist_append(headers, headerLine.c_str());
    }

    return headers;
}

std::string HttpClient::buildBody(const HttpRequest& request, const Environment* env) {
    switch (request.body.type) {
    case BodyType::JSON:
    case BodyType::RAW:
        return resolveVariables(request.body.content, env);

    case BodyType::URL_ENCODED: {
        std::string body;
        for (const auto& param : request.body.urlEncoded) {
            if (!param.enabled || param.key.empty())
                continue;
            if (!body.empty())
                body += "&";

            CURL* curl = curl_easy_init();
            if (curl) {
                char* encodedKey =
                    curl_easy_escape(curl, param.key.c_str(), static_cast<int>(param.key.length()));
                char* encodedValue =
                    curl_easy_escape(curl, resolveVariables(param.value, env).c_str(), 0);

                if (encodedKey && encodedValue) {
                    body += encodedKey;
                    body += "=";
                    body += encodedValue;
                }

                if (encodedKey)
                    curl_free(encodedKey);
                if (encodedValue)
                    curl_free(encodedValue);
                curl_easy_cleanup(curl);
            }
        }
        return body;
    }

    case BodyType::FORM_DATA:
        // Form data is handled differently with curl_mime
        return "";

    default:
        return "";
    }
}

void HttpClient::parseStatusLine(const std::string& line, int& statusCode,
                                 std::string& statusText) {
    // Parse "HTTP/1.1 200 OK"
    std::istringstream iss(line);
    std::string httpVersion;
    iss >> httpVersion >> statusCode;
    std::getline(iss, statusText);

    // Trim leading whitespace from status text
    size_t start = statusText.find_first_not_of(" \t\r\n");
    if (start != std::string::npos) {
        statusText = statusText.substr(start);
    }

    // Trim trailing whitespace
    size_t end = statusText.find_last_not_of(" \t\r\n");
    if (end != std::string::npos) {
        statusText = statusText.substr(0, end + 1);
    }
}

size_t HttpClient::writeCallback(void* contents, size_t size, size_t nmemb, void* userp) {
    size_t realSize = size * nmemb;
    auto* response = static_cast<HttpResponse*>(userp);
    response->body.append(static_cast<char*>(contents), realSize);
    return realSize;
}

size_t HttpClient::headerCallback(char* buffer, size_t size, size_t nitems, void* userp) {
    size_t realSize = size * nitems;
    auto* response = static_cast<HttpResponse*>(userp);

    std::string line(buffer, realSize);

    // Check for status line
    if (line.starts_with("HTTP/")) {
        parseStatusLine(line, response->statusCode, response->statusText);
        return realSize;
    }

    // Parse header
    size_t colonPos = line.find(':');
    if (colonPos != std::string::npos) {
        std::string key = line.substr(0, colonPos);
        std::string value = line.substr(colonPos + 1);

        // Trim whitespace
        size_t start = value.find_first_not_of(" \t");
        size_t end = value.find_last_not_of(" \t\r\n");
        if (start != std::string::npos && end != std::string::npos) {
            value = value.substr(start, end - start + 1);
        }

        response->headers.emplace_back(key, value);

        // Capture content type
        if (key == "Content-Type" || key == "content-type") {
            response->contentType = value;
        }
    }

    return realSize;
}

HttpResponse HttpClient::executeInternal(const HttpRequest& request, const Environment* env) {
    HttpResponse response;
    auto startTime = std::chrono::steady_clock::now();

    CURL* curl = curl_easy_init();
    if (!curl) {
        response.error = "Failed to initialize curl";
        return response;
    }

    // Build URL
    std::string url = buildUrl(request, env);
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());

    // Set HTTP method
    switch (request.method) {
    case HttpMethod::GET:
        curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);
        break;
    case HttpMethod::POST:
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        break;
    case HttpMethod::PUT:
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "PUT");
        break;
    case HttpMethod::PATCH:
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "PATCH");
        break;
    case HttpMethod::DELETE_:
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "DELETE");
        break;
    case HttpMethod::HEAD:
        curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);
        break;
    case HttpMethod::OPTIONS:
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "OPTIONS");
        break;
    }

    // Set headers
    struct curl_slist* headers = buildHeaders(request, env);
    if (headers) {
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    }

    // Apply authentication
    applyAuth(curl, request.auth, env);

    // Set body for POST/PUT/PATCH
    std::string bodyData;
    curl_mime* mime = nullptr;

    if (request.hasBody() && request.method != HttpMethod::GET &&
        request.method != HttpMethod::HEAD) {
        if (request.body.type == BodyType::FORM_DATA) {
            // Use curl_mime for multipart form data
            mime = curl_mime_init(curl);
            for (const auto& field : request.body.formData) {
                if (!field.enabled)
                    continue;

                curl_mimepart* part = curl_mime_addpart(mime);
                curl_mime_name(part, field.key.c_str());
                curl_mime_data(part, resolveVariables(field.value, env).c_str(),
                               CURL_ZERO_TERMINATED);
            }
            curl_easy_setopt(curl, CURLOPT_MIMEPOST, mime);
        } else {
            bodyData = buildBody(request, env);
            curl_easy_setopt(curl, CURLOPT_POSTFIELDS, bodyData.c_str());
            curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, bodyData.length());
        }
    }

    // Set callbacks
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, headerCallback);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &response);

    // Configuration
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, timeout_.count());
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, followRedirects_ ? 1L : 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, verifySSL_ ? 1L : 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, verifySSL_ ? 2L : 0L);

    // Set proxy if configured
    if (!proxy_.empty()) {
        curl_easy_setopt(curl, CURLOPT_PROXY, proxy_.c_str());
    }

    // Perform request
    CURLcode res = curl_easy_perform(curl);

    const auto endTime = std::chrono::steady_clock::now();
    response.duration = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime);

    if (res != CURLE_OK) {
        response.error = curl_easy_strerror(res);
        response.success = false;
    } else {
        response.success = true;
        response.bodySize = response.body.size();
    }

    // Cleanup
    if (headers) {
        curl_slist_free_all(headers);
    }
    if (mime) {
        curl_mime_free(mime);
    }
    curl_easy_cleanup(curl);

    Logger::debug(std::format("HTTP {} {} -> {} ({} ms)", httpMethodToString(request.method), url,
                              response.statusCode, response.duration.count()));

    return response;
}
