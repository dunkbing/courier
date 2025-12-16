#pragma once

#include "http/http_client.hpp"
#include "models/environment.hpp"
#include "models/request.hpp"
#include "models/response.hpp"
#include "ui/tab/tab.hpp"
#include "ui/widgets/key_value_editor.hpp"
#include "ui/widgets/response_viewer.hpp"
#include <imgui.h>
#include <memory>
#include <optional>

class RequestTab final : public Tab {
public:
    explicit RequestTab(const std::string& name, std::shared_ptr<HttpRequest> request = nullptr);
    ~RequestTab() override;

    void render() override;

    // Request actions
    void sendRequest();
    void cancelRequest();

    // Access the request
    std::shared_ptr<HttpRequest> getRequest() const {
        return request_;
    }

    // Set environment for variable resolution
    void setEnvironment(Environment* env) {
        environment_ = env;
    }

private:
    void renderUrlBar();
    void renderRequestPanel();
    void renderResponsePanel();

    // Request panel tabs
    void renderParamsTab();
    void renderHeadersTab();
    void renderBodyTab();
    void renderAuthTab();

    // Body type renderers
    void renderJsonBody();
    void renderFormDataBody();
    void renderUrlEncodedBody();
    void renderRawBody();

    // Auth type renderers
    void renderBearerAuth();
    void renderBasicAuth();
    void renderApiKeyAuth();

    // Helpers
    void updateUrlFromParams();
    void parseParamsFromUrl();
    static const char* getMethodName(HttpMethod method);
    static ImVec4 getMethodColor(HttpMethod method);

    // Data
    std::shared_ptr<HttpRequest> request_;
    std::unique_ptr<HttpClient> httpClient_;
    std::optional<HttpResponse> response_;
    Environment* environment_ = nullptr;

    // UI State
    char urlBuffer_[4096] = {0};
    char nameBuffer_[256] = {0};
    bool editingName_ = false;
    int selectedMethod_ = 0;
    int activeRequestTab_ = 0; // 0=Params, 1=Headers, 2=Body, 3=Auth
    int bodyTypeIndex_ = 0;    // Corresponds to BodyType enum
    int authTypeIndex_ = 0;    // Corresponds to AuthType enum
    float splitterPos_ = 0.5f; // Vertical splitter position

    // Body content buffer for raw/JSON editing
    char bodyBuffer_[65536] = {0};

    // Auth buffers
    char bearerTokenBuffer_[2048] = {0};
    char basicUsernameBuffer_[256] = {0};
    char basicPasswordBuffer_[256] = {0};
    char apiKeyBuffer_[2048] = {0};
    char apiKeyHeaderBuffer_[256] = {0};

    // Widgets
    KeyValueEditor paramsEditor_;
    KeyValueEditor headersEditor_;
    KeyValueEditor formDataEditor_;
    KeyValueEditor urlEncodedEditor_;
    ResponseViewer responseViewer_;

    // Method names for combo box
    static constexpr const char* methodNames_[] = {"GET",    "POST", "PUT",    "PATCH",
                                                   "DELETE", "HEAD", "OPTIONS"};
    static constexpr int methodCount_ = 7;
};
