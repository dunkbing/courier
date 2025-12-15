#include "ui/widgets/key_value_editor.hpp"
#include <imgui.h>
#include <sstream>

bool KeyValueEditor::render(std::vector<KeyValue>& items, const std::string& keyLabel,
                            const std::string& valueLabel, bool showDescription) {
    return render("kv", items, keyLabel, valueLabel, showDescription);
}

bool KeyValueEditor::render(const std::string& idPrefix, std::vector<KeyValue>& items,
                            const std::string& keyLabel, const std::string& valueLabel,
                            bool showDescription) {
    bool changed = false;
    deleteIndex_ = -1;

    ImGui::PushID(idPrefix.c_str());

    // Header row with labels
    float checkboxWidth = 30.0f;
    float buttonWidth = 25.0f;
    float availWidth = ImGui::GetContentRegionAvail().x;
    float fieldWidth =
        (availWidth - checkboxWidth - buttonWidth - 20.0f) / (showDescription ? 3.0f : 2.0f);

    // Toolbar
    if (showBulkEdit_) {
        if (ImGui::Button("Bulk Edit")) {
            strncpy(bulkEditBuffer_, toBulkText(items).c_str(), sizeof(bulkEditBuffer_) - 1);
            bulkEditOpen_ = true;
            ImGui::OpenPopup("BulkEditPopup");
        }
        ImGui::SameLine();
    }

    ImGui::Text("%zu items", items.size());

    ImGui::Separator();

    // Column headers
    ImGui::Dummy(ImVec2(checkboxWidth, 0));
    ImGui::SameLine();
    ImGui::Text("%s", keyLabel.c_str());
    ImGui::SameLine(checkboxWidth + fieldWidth + 10.0f);
    ImGui::Text("%s", valueLabel.c_str());
    if (showDescription) {
        ImGui::SameLine(checkboxWidth + fieldWidth * 2 + 15.0f);
        ImGui::Text("Description");
    }

    ImGui::Separator();

    // Render each row
    for (size_t i = 0; i < items.size(); ++i) {
        renderRow(idPrefix, items[i], static_cast<int>(i), changed, showDescription);
    }

    // Handle deletion after iteration
    if (deleteIndex_ >= 0 && deleteIndex_ < static_cast<int>(items.size())) {
        items.erase(items.begin() + deleteIndex_);
        changed = true;
    }

    // Add button
    renderAddButton(idPrefix, items);

    // Bulk edit popup
    renderBulkEditPopup(idPrefix, items, changed);

    ImGui::PopID();
    return changed;
}

void KeyValueEditor::renderRow(const std::string& idPrefix, KeyValue& item, int index,
                               bool& changed, bool showDescription) {
    ImGui::PushID(index);

    float checkboxWidth = 30.0f;
    float buttonWidth = 25.0f;
    float availWidth = ImGui::GetContentRegionAvail().x;
    float fieldWidth =
        (availWidth - checkboxWidth - buttonWidth - 20.0f) / (showDescription ? 3.0f : 2.0f);

    // Enable checkbox
    if (ImGui::Checkbox("##enabled", &item.enabled)) {
        changed = true;
    }
    ImGui::SameLine();

    // Key input
    ImGui::SetNextItemWidth(fieldWidth);
    char keyBuf[512];
    strncpy(keyBuf, item.key.c_str(), sizeof(keyBuf) - 1);
    keyBuf[sizeof(keyBuf) - 1] = '\0';
    if (ImGui::InputText("##key", keyBuf, sizeof(keyBuf))) {
        item.key = keyBuf;
        changed = true;
    }
    ImGui::SameLine();

    // Value input
    ImGui::SetNextItemWidth(fieldWidth);
    char valueBuf[2048];
    strncpy(valueBuf, item.value.c_str(), sizeof(valueBuf) - 1);
    valueBuf[sizeof(valueBuf) - 1] = '\0';
    if (ImGui::InputText("##value", valueBuf, sizeof(valueBuf))) {
        item.value = valueBuf;
        changed = true;
    }

    // Description input (optional)
    if (showDescription) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(fieldWidth);
        char descBuf[512];
        strncpy(descBuf, item.description.c_str(), sizeof(descBuf) - 1);
        descBuf[sizeof(descBuf) - 1] = '\0';
        if (ImGui::InputText("##desc", descBuf, sizeof(descBuf))) {
            item.description = descBuf;
            changed = true;
        }
    }

    // Delete button
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.6f, 0.2f, 0.2f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.8f, 0.3f, 0.3f, 1.0f));
    if (ImGui::Button("X", ImVec2(buttonWidth, 0))) {
        deleteIndex_ = index;
    }
    ImGui::PopStyleColor(2);

    ImGui::PopID();
}

void KeyValueEditor::renderAddButton(const std::string& idPrefix, std::vector<KeyValue>& items) {
    (void)idPrefix;

    ImGui::Spacing();
    if (ImGui::Button("+ Add")) {
        items.push_back(KeyValue{"", "", true});
    }
}

void KeyValueEditor::renderBulkEditPopup(const std::string& idPrefix, std::vector<KeyValue>& items,
                                         bool& changed) {
    (void)idPrefix;

    if (ImGui::BeginPopupModal("BulkEditPopup", &bulkEditOpen_,
                               ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Edit key-value pairs (one per line, format: key:value)");
        ImGui::Separator();

        ImGui::InputTextMultiline("##bulkedit", bulkEditBuffer_, sizeof(bulkEditBuffer_),
                                  ImVec2(500, 300));

        ImGui::Separator();

        if (ImGui::Button("Apply", ImVec2(100, 0))) {
            items = fromBulkText(bulkEditBuffer_);
            changed = true;
            bulkEditOpen_ = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(100, 0))) {
            bulkEditOpen_ = false;
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

std::string KeyValueEditor::toBulkText(const std::vector<KeyValue>& items) {
    std::ostringstream ss;
    for (const auto& item : items) {
        if (!item.key.empty() || !item.value.empty()) {
            ss << item.key << ":" << item.value << "\n";
        }
    }
    return ss.str();
}

std::vector<KeyValue> KeyValueEditor::fromBulkText(const std::string& text) {
    std::vector<KeyValue> items;
    std::istringstream ss(text);
    std::string line;

    while (std::getline(ss, line)) {
        // Skip empty lines
        if (line.empty())
            continue;

        // Find first colon
        size_t colonPos = line.find(':');
        if (colonPos != std::string::npos) {
            std::string key = line.substr(0, colonPos);
            std::string value = line.substr(colonPos + 1);

            // Trim whitespace from key
            size_t start = key.find_first_not_of(" \t");
            size_t end = key.find_last_not_of(" \t");
            if (start != std::string::npos) {
                key = key.substr(start, end - start + 1);
            } else {
                key.clear();
            }

            // Trim leading whitespace from value
            start = value.find_first_not_of(" \t");
            if (start != std::string::npos) {
                value = value.substr(start);
            }

            items.push_back(KeyValue{key, value, true});
        } else {
            // No colon found, treat whole line as key
            items.push_back(KeyValue{line, "", true});
        }
    }

    return items;
}
