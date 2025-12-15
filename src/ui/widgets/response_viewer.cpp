#include "ui/widgets/response_viewer.hpp"
#include <imgui.h>
#include <nlohmann/json.hpp>
#include <sstream>

void ResponseViewer::render(const HttpResponse& response) {
    // Status bar at top
    renderStatusBar(response);

    ImGui::Separator();

    // Tab bar for Body/Headers/Cookies
    if (ImGui::BeginTabBar("ResponseTabs")) {
        if (ImGui::BeginTabItem("Body")) {
            activeTab_ = 0;
            renderBodyTab(response);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Headers")) {
            activeTab_ = 1;
            renderHeadersTab(response);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
}

void ResponseViewer::renderStatusBar(const HttpResponse& response) {
    // Status code with color coding
    ImVec4 statusColor;
    if (response.statusCode >= 200 && response.statusCode < 300) {
        statusColor = ImVec4(0.2f, 0.8f, 0.2f, 1.0f); // Green
    } else if (response.statusCode >= 300 && response.statusCode < 400) {
        statusColor = ImVec4(0.8f, 0.8f, 0.2f, 1.0f); // Yellow
    } else if (response.statusCode >= 400 && response.statusCode < 500) {
        statusColor = ImVec4(0.8f, 0.5f, 0.2f, 1.0f); // Orange
    } else if (response.statusCode >= 500) {
        statusColor = ImVec4(0.8f, 0.2f, 0.2f, 1.0f); // Red
    } else {
        statusColor = ImVec4(0.5f, 0.5f, 0.5f, 1.0f); // Gray
    }

    // Status badge
    ImGui::PushStyleColor(ImGuiCol_Button, statusColor);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, statusColor);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, statusColor);

    std::string statusText = std::to_string(response.statusCode) + " " + response.statusText;
    ImGui::Button(statusText.c_str());

    ImGui::PopStyleColor(3);

    // Duration
    ImGui::SameLine();
    ImGui::Text("Time: %lld ms", static_cast<long long>(response.duration.count()));

    // Size
    ImGui::SameLine();
    ImGui::Text("Size: %s", response.getFormattedSize().c_str());

    // Error message if any
    if (!response.error.empty()) {
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.3f, 0.3f, 1.0f));
        ImGui::Text("Error: %s", response.error.c_str());
        ImGui::PopStyleColor();
    }
}

void ResponseViewer::renderBodyTab(const HttpResponse& response) {
    // View mode selector
    ImGui::Text("View:");
    ImGui::SameLine();
    if (ImGui::RadioButton("Pretty", viewMode_ == 0))
        viewMode_ = 0;
    ImGui::SameLine();
    if (ImGui::RadioButton("Raw", viewMode_ == 1))
        viewMode_ = 1;
    ImGui::SameLine();
    if (ImGui::RadioButton("Hex", viewMode_ == 2))
        viewMode_ = 2;

    ImGui::SameLine(ImGui::GetContentRegionAvail().x - 150);
    ImGui::Checkbox("Word Wrap", &wordWrap_);

    ImGui::Separator();

    // Body content
    if (response.body.empty()) {
        ImGui::TextDisabled("No response body");
        return;
    }

    ImGuiWindowFlags flags = ImGuiWindowFlags_HorizontalScrollbar;
    if (wordWrap_) {
        flags = ImGuiWindowFlags_None;
    }

    if (ImGui::BeginChild("ResponseBody", ImVec2(0, 0), ImGuiChildFlags_None, flags)) {
        switch (viewMode_) {
        case 0: // Pretty
            if (response.isJson()) {
                renderPrettyJson(response.body);
            } else {
                renderRawBody(response);
            }
            break;
        case 1: // Raw
            renderRawBody(response);
            break;
        case 2: // Hex
            renderHexView(response);
            break;
        }
    }
    ImGui::EndChild();
}

void ResponseViewer::renderHeadersTab(const HttpResponse& response) {
    if (response.headers.empty()) {
        ImGui::TextDisabled("No headers");
        return;
    }

    // Headers table
    if (ImGui::BeginTable("HeadersTable", 2,
                          ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                              ImGuiTableFlags_Resizable)) {
        ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthFixed, 200.0f);
        ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();

        for (const auto& header : response.headers) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(header.key.c_str());
            ImGui::TableNextColumn();

            // Make value selectable for copying
            ImGui::PushID(header.key.c_str());
            if (ImGui::Selectable(header.value.c_str(), false,
                                  ImGuiSelectableFlags_AllowDoubleClick)) {
                if (ImGui::IsMouseDoubleClicked(0)) {
                    ImGui::SetClipboardText(header.value.c_str());
                }
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Double-click to copy");
            }
            ImGui::PopID();
        }

        ImGui::EndTable();
    }
}

void ResponseViewer::renderPrettyJson(const std::string& json) {
    try {
        auto parsed = nlohmann::json::parse(json);
        std::string formatted = parsed.dump(2);

        if (wordWrap_) {
            ImGui::TextWrapped("%s", formatted.c_str());
        } else {
            ImGui::TextUnformatted(formatted.c_str());
        }
    } catch (const nlohmann::json::exception&) {
        // Not valid JSON, render as raw
        if (wordWrap_) {
            ImGui::TextWrapped("%s", json.c_str());
        } else {
            ImGui::TextUnformatted(json.c_str());
        }
    }
}

void ResponseViewer::renderRawBody(const HttpResponse& response) {
    if (wordWrap_) {
        ImGui::TextWrapped("%s", response.body.c_str());
    } else {
        ImGui::TextUnformatted(response.body.c_str());
    }
}

void ResponseViewer::renderHexView(const HttpResponse& response) {
    const unsigned char* data = reinterpret_cast<const unsigned char*>(response.body.data());
    size_t size = response.body.size();

    const int bytesPerRow = 16;
    std::ostringstream ss;

    for (size_t i = 0; i < size; i += bytesPerRow) {
        // Offset
        ss << std::hex << std::setfill('0') << std::setw(8) << i << "  ";

        // Hex bytes
        for (int j = 0; j < bytesPerRow; ++j) {
            if (i + j < size) {
                ss << std::hex << std::setfill('0') << std::setw(2) << static_cast<int>(data[i + j])
                   << " ";
            } else {
                ss << "   ";
            }
            if (j == 7)
                ss << " ";
        }

        ss << " |";

        // ASCII representation
        for (int j = 0; j < bytesPerRow && i + j < size; ++j) {
            unsigned char c = data[i + j];
            ss << (c >= 32 && c < 127 ? static_cast<char>(c) : '.');
        }

        ss << "|\n";
    }

    ImGui::TextUnformatted(ss.str().c_str());
}

void ResponseViewer::renderJsonTree(const std::string& json, int depth) {
    (void)depth; // For future tree view implementation

    try {
        auto parsed = nlohmann::json::parse(json);
        std::string formatted = parsed.dump(2);
        ImGui::TextUnformatted(formatted.c_str());
    } catch (const nlohmann::json::exception&) {
        ImGui::TextUnformatted(json.c_str());
    }
}

std::string ResponseViewer::formatJson(const std::string& json) {
    try {
        auto parsed = nlohmann::json::parse(json);
        return parsed.dump(2);
    } catch (const nlohmann::json::exception&) {
        return json;
    }
}
