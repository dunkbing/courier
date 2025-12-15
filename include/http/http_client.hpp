#pragma once

#include "core/async_helper.hpp"
#include "models/environment.hpp"
#include "models/request.hpp"
#include "models/response.hpp"
#include <chrono>
#include <memory>
#include <optional>
#include <string>

// Forward declaration
typedef void CURL;

class HttpClient {
public:
    HttpClient();
    ~HttpClient();

    // Non-copyable
    HttpClient(const HttpClient&) = delete;
    HttpClient& operator=(const HttpClient&) = delete;

    // Synchronous execution
    HttpResponse execute(const HttpRequest& request, const Environment* env = nullptr);

    // Asynchronous execution
    void executeAsync(const HttpRequest& request, const Environment* env = nullptr);
    bool checkStatus();
    [[nodiscard]] bool isRunning() const;
    void cancel();

    // Get last response (after async completion)
    [[nodiscard]] std::optional<HttpResponse> getLastResponse() const;

    // Configuration
    void setTimeout(std::chrono::milliseconds ms);
    void setFollowRedirects(bool follow);
    void setVerifySSL(bool verify);
    void setProxy(const std::string& proxy);

    // Get/set timeout
    [[nodiscard]] std::chrono::milliseconds getTimeout() const {
        return timeout_;
    }

private:
    // Build the full URL with query parameters and variable resolution
    std::string buildUrl(const HttpRequest& request, const Environment* env);

    // Apply authentication to request
    void applyAuth(CURL* curl, const AuthConfig& auth, const Environment* env);

    // Build headers list
    struct curl_slist* buildHeaders(const HttpRequest& request, const Environment* env);

    // Build request body
    std::string buildBody(const HttpRequest& request, const Environment* env);

    // Resolve variables in string
    std::string resolveVariables(const std::string& text, const Environment* env);

    // Parse response status line
    static void parseStatusLine(const std::string& line, int& statusCode, std::string& statusText);

    // Callbacks for libcurl
    static size_t writeCallback(void* contents, size_t size, size_t nmemb, void* userp);
    static size_t headerCallback(char* buffer, size_t size, size_t nitems, void* userp);

    // Internal execute (used by both sync and async)
    HttpResponse executeInternal(const HttpRequest& request, const Environment* env);

    // Async operation
    AsyncOperation<HttpResponse> requestOp_;
    std::optional<HttpResponse> lastResponse_;

    // Configuration
    std::chrono::milliseconds timeout_{30000};
    bool followRedirects_ = true;
    bool verifySSL_ = true;
    std::string proxy_;

    // Global curl init flag
    static bool curlInitialized_;
};
