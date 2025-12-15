#pragma once

#include <optional>
#include <string>

class FileDialog {
public:
    FileDialog() = default;
    ~FileDialog() = default;

    // Initialize/cleanup NFD
    static bool initialize();
    static void cleanup();

    // File operations
    static std::optional<std::string> openFile(const char* filterList = nullptr,
                                               const char* defaultPath = nullptr);
    static std::optional<std::string> saveFile(const char* filterList = nullptr,
                                               const char* defaultPath = nullptr,
                                               const char* defaultName = nullptr);

private:
    static bool isInitialized;
};
