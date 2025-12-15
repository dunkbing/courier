#pragma once

#include "models/response.hpp"
#include <string>

class ResponseViewer {
public:
    ResponseViewer() = default;
    ~ResponseViewer() = default;

    // Main render function
    void render(const HttpResponse& response);

    // Render individual sections
    void renderStatusBar(const HttpResponse& response);
    void renderBodyTab(const HttpResponse& response);
    void renderHeadersTab(const HttpResponse& response);

private:
    void renderJsonTree(const std::string& json, int depth = 0);
    void renderPrettyJson(const std::string& json);
    void renderRawBody(const HttpResponse& response);
    void renderHexView(const HttpResponse& response);

    // Format JSON with indentation
    static std::string formatJson(const std::string& json);

    // State
    int activeTab_ = 0; // 0=Body, 1=Headers, 2=Cookies
    int viewMode_ = 0;  // 0=Pretty, 1=Raw, 2=Preview, 3=Hex
    bool wordWrap_ = false;
    char searchBuffer_[256] = {0};
    bool showSearch_ = false;
};
