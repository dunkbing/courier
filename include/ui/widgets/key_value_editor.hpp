#pragma once

#include "models/http_types.hpp"
#include <functional>
#include <string>
#include <vector>

class KeyValueEditor {
public:
    KeyValueEditor() = default;
    ~KeyValueEditor() = default;

    // Render the editor and return true if data changed
    bool render(std::vector<KeyValue>& items, const std::string& keyLabel = "Key",
                const std::string& valueLabel = "Value", bool showDescription = false);

    // Render with custom ID prefix for multiple editors
    bool render(const std::string& idPrefix, std::vector<KeyValue>& items,
                const std::string& keyLabel = "Key", const std::string& valueLabel = "Value",
                bool showDescription = false);

    // Configuration
    void setShowBulkEdit(bool show) {
        showBulkEdit_ = show;
    }
    void setAllowFileSelect(bool allow) {
        allowFileSelect_ = allow;
    }

private:
    void renderRow(const std::string& idPrefix, KeyValue& item, int index, bool& changed,
                   bool showDescription);
    void renderAddButton(const std::string& idPrefix, std::vector<KeyValue>& items);
    void renderBulkEditPopup(const std::string& idPrefix, std::vector<KeyValue>& items,
                             bool& changed);

    // Convert between vector and bulk text format
    static std::string toBulkText(const std::vector<KeyValue>& items);
    static std::vector<KeyValue> fromBulkText(const std::string& text);

    int deleteIndex_ = -1;
    bool showBulkEdit_ = true;
    bool allowFileSelect_ = false;

    // Bulk edit state
    char bulkEditBuffer_[8192] = {0};
    bool bulkEditOpen_ = false;
};
