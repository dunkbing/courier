#include "ui/tab/request_tab.hpp"
#include <imgui.h>

RequestTab::RequestTab(const std::string& name, std::shared_ptr<HttpRequest> request)
    : Tab(request ? request->id : "", name, TabType::REQUEST),
      request_(request ? request : std::make_shared<HttpRequest>()),
      httpClient_(std::make_unique<HttpClient>()) {
    // Initialize buffers from request
    strncpy(nameBuffer_, request_->name.c_str(), sizeof(nameBuffer_) - 1);
    strncpy(urlBuffer_, request_->url.c_str(), sizeof(urlBuffer_) - 1);

    // Set method index
    selectedMethod_ = static_cast<int>(request_->method);

    // Set body type index
    bodyTypeIndex_ = static_cast<int>(request_->body.type);
    strncpy(bodyBuffer_, request_->body.content.c_str(), sizeof(bodyBuffer_) - 1);

    // Set auth type index and buffers
    authTypeIndex_ = static_cast<int>(request_->auth.type);
    strncpy(bearerTokenBuffer_, request_->auth.token.c_str(), sizeof(bearerTokenBuffer_) - 1);
    strncpy(basicUsernameBuffer_, request_->auth.username.c_str(),
            sizeof(basicUsernameBuffer_) - 1);
    strncpy(basicPasswordBuffer_, request_->auth.password.c_str(),
            sizeof(basicPasswordBuffer_) - 1);
    strncpy(apiKeyBuffer_, request_->auth.apiKey.c_str(), sizeof(apiKeyBuffer_) - 1);
    strncpy(apiKeyHeaderBuffer_, request_->auth.apiKeyHeader.c_str(),
            sizeof(apiKeyHeaderBuffer_) - 1);
}

RequestTab::~RequestTab() {
    if (httpClient_ && httpClient_->isRunning()) {
        httpClient_->cancel();
    }
}

void RequestTab::render() {
    // Check for async request completion
    if (httpClient_->checkStatus()) {
        response_ = httpClient_->getLastResponse();
    }

    // URL bar at top
    renderUrlBar();

    ImGui::Separator();

    // Splitter between request and response panels
    float availHeight = ImGui::GetContentRegionAvail().y;
    float requestHeight = availHeight * splitterPos_;
    float responseHeight = availHeight * (1.0f - splitterPos_) - 8.0f;

    // Request panel
    if (ImGui::BeginChild("RequestPanel", ImVec2(0, requestHeight), ImGuiChildFlags_None,
                          ImGuiWindowFlags_None)) {
        renderRequestPanel();
    }
    ImGui::EndChild();

    // Splitter handle
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.3f, 0.3f, 0.3f, 1.0f));
    ImGui::Button("##splitter", ImVec2(-1, 4));
    ImGui::PopStyleColor();

    if (ImGui::IsItemActive()) {
        float delta = ImGui::GetIO().MouseDelta.y / availHeight;
        splitterPos_ += delta;
        splitterPos_ = std::clamp(splitterPos_, 0.1f, 0.9f);
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
    }

    // Response panel
    if (ImGui::BeginChild("ResponsePanel", ImVec2(0, responseHeight), ImGuiChildFlags_None,
                          ImGuiWindowFlags_None)) {
        renderResponsePanel();
    }
    ImGui::EndChild();
}

void RequestTab::renderUrlBar() {
    float availWidth = ImGui::GetContentRegionAvail().x;
    float methodWidth = 100.0f;
    float sendButtonWidth = 80.0f;
    float urlWidth = availWidth - methodWidth - sendButtonWidth - 20.0f;

    // Editable name label (above the URL bar)
    if (editingName_) {
        ImGui::SetNextItemWidth(300.0f);
        if (ImGui::InputText("##name", nameBuffer_, sizeof(nameBuffer_),
                             ImGuiInputTextFlags_EnterReturnsTrue |
                                 ImGuiInputTextFlags_AutoSelectAll)) {
            request_->name = nameBuffer_;
            setName(nameBuffer_);
            editingName_ = false;
        }
        if (!ImGui::IsItemActive() && ImGui::IsMouseClicked(0)) {
            request_->name = nameBuffer_;
            setName(nameBuffer_);
            editingName_ = false;
        }
        if (ImGui::IsItemActive() == false && editingName_) {
            ImGui::SetKeyboardFocusHere(-1);
        }
    } else {
        std::string displayName = request_->name.empty() ? "Untitled" : request_->name;

        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.3f, 0.3f, 0.3f, 0.3f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.3f, 0.3f, 0.3f, 0.5f));
        if (ImGui::Button(displayName.c_str())) {
            // Single click does nothing
        }
        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) {
            editingName_ = true;
            strncpy(nameBuffer_, request_->name.c_str(), sizeof(nameBuffer_) - 1);
        }
        ImGui::PopStyleColor(3);
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Double-click to rename");
        }
    }

    // Method selector
    ImGui::PushStyleColor(ImGuiCol_FrameBg, getMethodColor(request_->method));
    ImGui::SetNextItemWidth(methodWidth);
    if (ImGui::Combo("##method", &selectedMethod_, methodNames_, methodCount_)) {
        request_->method = static_cast<HttpMethod>(selectedMethod_);
    }
    ImGui::PopStyleColor();

    ImGui::SameLine();

    // URL input
    ImGui::SetNextItemWidth(urlWidth);
    if (ImGui::InputText("##url", urlBuffer_, sizeof(urlBuffer_),
                         ImGuiInputTextFlags_EnterReturnsTrue)) {
        request_->url = urlBuffer_;
        sendRequest();
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        request_->url = urlBuffer_;
    }

    ImGui::SameLine();

    // Send/Cancel button
    if (httpClient_->isRunning()) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.8f, 0.3f, 0.3f, 1.0f));
        if (ImGui::Button("Cancel", ImVec2(sendButtonWidth, 0))) {
            cancelRequest();
        }
        ImGui::PopStyleColor();
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.6f, 0.9f, 1.0f));
        if (ImGui::Button("Send", ImVec2(sendButtonWidth, 0))) {
            sendRequest();
        }
        ImGui::PopStyleColor();
    }

    // Loading indicator
    if (httpClient_->isRunning()) {
        ImGui::SameLine();
        ImGui::Text("Sending...");
    }
}

void RequestTab::renderRequestPanel() {
    if (ImGui::BeginTabBar("RequestTabs")) {
        if (ImGui::BeginTabItem("Params")) {
            activeRequestTab_ = 0;
            renderParamsTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Headers")) {
            activeRequestTab_ = 1;
            renderHeadersTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Body")) {
            activeRequestTab_ = 2;
            renderBodyTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Auth")) {
            activeRequestTab_ = 3;
            renderAuthTab();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
}

void RequestTab::renderResponsePanel() {
    if (!response_.has_value()) {
        ImGui::TextDisabled("Send a request to see the response");
        return;
    }

    responseViewer_.render(response_.value());
}

void RequestTab::renderParamsTab() {
    ImGui::TextDisabled("Query parameters will be appended to the URL");
    ImGui::Separator();

    if (paramsEditor_.render("params", request_->queryParams, "Parameter", "Value")) {
        updateUrlFromParams();
    }
}

void RequestTab::renderHeadersTab() {
    ImGui::TextDisabled("HTTP headers to send with the request");
    ImGui::Separator();

    headersEditor_.render("headers", request_->headers, "Header", "Value");
}

void RequestTab::renderBodyTab() {
    // Body type selector
    ImGui::Text("Body Type:");
    ImGui::SameLine();

    if (ImGui::RadioButton("none", bodyTypeIndex_ == 0)) {
        bodyTypeIndex_ = 0;
        request_->body.type = BodyType::NONE;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("JSON", bodyTypeIndex_ == 1)) {
        bodyTypeIndex_ = 1;
        request_->body.type = BodyType::JSON;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("form-data", bodyTypeIndex_ == 2)) {
        bodyTypeIndex_ = 2;
        request_->body.type = BodyType::FORM_DATA;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("x-www-form-urlencoded", bodyTypeIndex_ == 3)) {
        bodyTypeIndex_ = 3;
        request_->body.type = BodyType::URL_ENCODED;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("raw", bodyTypeIndex_ == 4)) {
        bodyTypeIndex_ = 4;
        request_->body.type = BodyType::RAW;
    }

    ImGui::Separator();

    // Render appropriate body editor
    switch (static_cast<BodyType>(bodyTypeIndex_)) {
    case BodyType::NONE:
        ImGui::TextDisabled("This request does not have a body");
        break;
    case BodyType::JSON:
        renderJsonBody();
        break;
    case BodyType::FORM_DATA:
        renderFormDataBody();
        break;
    case BodyType::URL_ENCODED:
        renderUrlEncodedBody();
        break;
    case BodyType::RAW:
        renderRawBody();
        break;
    default:
        break;
    }
}

void RequestTab::renderAuthTab() {
    // Auth type selector
    ImGui::Text("Auth Type:");
    ImGui::SameLine();

    if (ImGui::RadioButton("None", authTypeIndex_ == 0)) {
        authTypeIndex_ = 0;
        request_->auth.type = AuthType::NONE;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("Bearer Token", authTypeIndex_ == 1)) {
        authTypeIndex_ = 1;
        request_->auth.type = AuthType::BEARER;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("Basic Auth", authTypeIndex_ == 2)) {
        authTypeIndex_ = 2;
        request_->auth.type = AuthType::BASIC;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("API Key", authTypeIndex_ == 3)) {
        authTypeIndex_ = 3;
        request_->auth.type = AuthType::API_KEY;
    }

    ImGui::Separator();

    // Render appropriate auth editor
    switch (static_cast<AuthType>(authTypeIndex_)) {
    case AuthType::NONE:
        ImGui::TextDisabled("No authentication");
        break;
    case AuthType::BEARER:
        renderBearerAuth();
        break;
    case AuthType::BASIC:
        renderBasicAuth();
        break;
    case AuthType::API_KEY:
        renderApiKeyAuth();
        break;
    }
}

void RequestTab::renderJsonBody() {
    ImGui::TextDisabled("Enter JSON body (Content-Type: application/json)");

    ImVec2 size = ImGui::GetContentRegionAvail();
    size.y -= 10;

    if (ImGui::InputTextMultiline("##jsonbody", bodyBuffer_, sizeof(bodyBuffer_), size)) {
        request_->body.content = bodyBuffer_;
    }
}

void RequestTab::renderFormDataBody() {
    ImGui::TextDisabled("Form data (Content-Type: multipart/form-data)");

    formDataEditor_.render("formdata", request_->body.formData, "Key", "Value");
}

void RequestTab::renderUrlEncodedBody() {
    ImGui::TextDisabled("URL encoded (Content-Type: application/x-www-form-urlencoded)");

    urlEncodedEditor_.render("urlencoded", request_->body.urlEncoded, "Key", "Value");
}

void RequestTab::renderRawBody() {
    ImGui::TextDisabled("Raw body content");

    // Content type selector
    ImGui::Text("Content-Type:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(200);
    static const char* contentTypes[] = {"text/plain", "text/html", "text/xml", "application/xml",
                                         "application/javascript"};
    static int contentTypeIndex = 0;
    if (ImGui::Combo("##contenttype", &contentTypeIndex, contentTypes, 5)) {
        request_->body.contentType = contentTypes[contentTypeIndex];
    }

    ImVec2 size = ImGui::GetContentRegionAvail();
    size.y -= 10;

    if (ImGui::InputTextMultiline("##rawbody", bodyBuffer_, sizeof(bodyBuffer_), size)) {
        request_->body.content = bodyBuffer_;
    }
}

void RequestTab::renderBearerAuth() {
    ImGui::Text("Token:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputText("##bearertoken", bearerTokenBuffer_, sizeof(bearerTokenBuffer_))) {
        request_->auth.token = bearerTokenBuffer_;
    }

    ImGui::TextDisabled("The token will be sent as: Authorization: Bearer <token>");
}

void RequestTab::renderBasicAuth() {
    ImGui::Text("Username:");
    ImGui::SameLine(100);
    ImGui::SetNextItemWidth(300);
    if (ImGui::InputText("##basicuser", basicUsernameBuffer_, sizeof(basicUsernameBuffer_))) {
        request_->auth.username = basicUsernameBuffer_;
    }

    ImGui::Text("Password:");
    ImGui::SameLine(100);
    ImGui::SetNextItemWidth(300);
    if (ImGui::InputText("##basicpass", basicPasswordBuffer_, sizeof(basicPasswordBuffer_),
                         ImGuiInputTextFlags_Password)) {
        request_->auth.password = basicPasswordBuffer_;
    }

    ImGui::TextDisabled("Credentials will be Base64 encoded and sent in the Authorization header");
}

void RequestTab::renderApiKeyAuth() {
    ImGui::Text("Key:");
    ImGui::SameLine(100);
    ImGui::SetNextItemWidth(300);
    if (ImGui::InputText("##apikey", apiKeyBuffer_, sizeof(apiKeyBuffer_))) {
        request_->auth.apiKey = apiKeyBuffer_;
    }

    ImGui::Text("Header Name:");
    ImGui::SameLine(100);
    ImGui::SetNextItemWidth(300);
    if (ImGui::InputTextWithHint("##apikeyheader", "X-API-Key", apiKeyHeaderBuffer_,
                                 sizeof(apiKeyHeaderBuffer_))) {
        request_->auth.apiKeyHeader = apiKeyHeaderBuffer_;
    }

    ImGui::Checkbox("Add to Header", &request_->auth.apiKeyInHeader);
    if (!request_->auth.apiKeyInHeader) {
        ImGui::SameLine();
        ImGui::TextDisabled("(Will be added as query parameter)");
    }
}

void RequestTab::sendRequest() {
    if (httpClient_->isRunning()) {
        return;
    }

    // Update request from buffers
    request_->url = urlBuffer_;

    // Execute async
    httpClient_->executeAsync(*request_, environment_);
}

void RequestTab::cancelRequest() {
    httpClient_->cancel();
}

void RequestTab::updateUrlFromParams() {
    // Reconstruct URL with query params
    std::string baseUrl = request_->url;

    // Strip existing query string
    size_t queryPos = baseUrl.find('?');
    if (queryPos != std::string::npos) {
        baseUrl = baseUrl.substr(0, queryPos);
    }

    // Build query string from params
    std::string queryString;
    for (const auto& param : request_->queryParams) {
        if (!param.enabled || param.key.empty())
            continue;

        if (!queryString.empty()) {
            queryString += "&";
        }
        queryString += param.key + "=" + param.value;
    }

    // Combine
    if (!queryString.empty()) {
        baseUrl += "?" + queryString;
    }

    request_->url = baseUrl;
    strncpy(urlBuffer_, request_->url.c_str(), sizeof(urlBuffer_) - 1);
}

void RequestTab::parseParamsFromUrl() {
    std::string url = request_->url;
    size_t queryPos = url.find('?');

    if (queryPos == std::string::npos) {
        return;
    }

    std::string queryString = url.substr(queryPos + 1);
    request_->queryParams.clear();

    size_t pos = 0;
    while (pos < queryString.length()) {
        size_t ampPos = queryString.find('&', pos);
        if (ampPos == std::string::npos) {
            ampPos = queryString.length();
        }

        std::string pair = queryString.substr(pos, ampPos - pos);
        size_t eqPos = pair.find('=');

        KeyValue kv;
        kv.enabled = true;
        if (eqPos != std::string::npos) {
            kv.key = pair.substr(0, eqPos);
            kv.value = pair.substr(eqPos + 1);
        } else {
            kv.key = pair;
        }

        request_->queryParams.push_back(kv);
        pos = ampPos + 1;
    }
}

const char* RequestTab::getMethodName(HttpMethod method) {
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

ImVec4 RequestTab::getMethodColor(HttpMethod method) {
    switch (method) {
    case HttpMethod::GET:
        return ImVec4(0.2f, 0.6f, 0.3f, 0.8f); // Green
    case HttpMethod::POST:
        return ImVec4(0.8f, 0.6f, 0.2f, 0.8f); // Orange
    case HttpMethod::PUT:
        return ImVec4(0.2f, 0.5f, 0.8f, 0.8f); // Blue
    case HttpMethod::PATCH:
        return ImVec4(0.6f, 0.4f, 0.8f, 0.8f); // Purple
    case HttpMethod::DELETE_:
        return ImVec4(0.8f, 0.3f, 0.3f, 0.8f); // Red
    case HttpMethod::HEAD:
        return ImVec4(0.2f, 0.7f, 0.7f, 0.8f); // Cyan
    case HttpMethod::OPTIONS:
        return ImVec4(0.5f, 0.5f, 0.5f, 0.8f); // Gray
    default:
        return ImVec4(0.4f, 0.4f, 0.4f, 0.8f);
    }
}
