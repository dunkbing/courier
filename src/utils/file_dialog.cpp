#include "utils/file_dialog.hpp"
#include <iostream>
#include <nfd.h>

bool FileDialog::isInitialized = false;

bool FileDialog::initialize() {
    if (!isInitialized) {
        NFD_Init();
        isInitialized = true;
    }
    return true;
}

void FileDialog::cleanup() {
    if (isInitialized) {
        NFD_Quit();
        isInitialized = false;
    }
}

std::optional<std::string> FileDialog::openFile(const char* filterList, const char* defaultPath) {
    nfdchar_t* outPath = nullptr;

    nfdfilteritem_t filterItems[1];
    int filterCount = 0;

    if (filterList) {
        filterItems[0] = {filterList, filterList};
        filterCount = 1;
    }

    const nfdresult_t result =
        NFD_OpenDialog(&outPath, filterCount > 0 ? filterItems : nullptr, filterCount, defaultPath);

    if (result == NFD_OKAY) {
        std::string path(outPath);
        NFD_FreePath(outPath);
        return path;
    }
    if (result == NFD_CANCEL) {
        return std::nullopt;
    }

    std::cerr << "File dialog error: " << NFD_GetError() << std::endl;
    return std::nullopt;
}

std::optional<std::string> FileDialog::saveFile(const char* filterList, const char* defaultPath,
                                                const char* defaultName) {
    nfdchar_t* outPath = nullptr;

    nfdfilteritem_t filterItems[1];
    int filterCount = 0;

    if (filterList) {
        filterItems[0] = {filterList, filterList};
        filterCount = 1;
    }

    const nfdresult_t result = NFD_SaveDialog(&outPath, filterCount > 0 ? filterItems : nullptr,
                                              filterCount, defaultPath, defaultName);

    if (result == NFD_OKAY) {
        std::string path(outPath);
        NFD_FreePath(outPath);
        return path;
    }
    if (result == NFD_CANCEL) {
        return std::nullopt;
    }

    std::cerr << "File dialog error: " << NFD_GetError() << std::endl;
    return std::nullopt;
}
