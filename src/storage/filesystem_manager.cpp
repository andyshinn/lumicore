#include "storage/filesystem_manager.h"

static const char* TAG = "FILESYSTEM";

const char* LumicoreFileSystem::TAG = "FILESYSTEM";

LumicoreFileSystem::LumicoreFileSystem() : initialized(false) {}

LumicoreFileSystem::~LumicoreFileSystem() {
    end();
}

bool LumicoreFileSystem::begin() {
    if (initialized) {
        return true;
    }

    ESP_LOGI(TAG, "Initializing LittleFS...");

    if (!LittleFS.begin(true)) {
        ESP_LOGE(TAG, "Failed to initialize LittleFS");
        return false;
    }

    initialized = true;

    // Create directory structure
    if (!createDirectoryStructure()) {
        ESP_LOGW(TAG, "Failed to create some directories");
    }

    printFileSystemInfo();
    return true;
}

void LumicoreFileSystem::end() {
    if (initialized) {
        LittleFS.end();
        initialized = false;
        ESP_LOGI(TAG, "LittleFS stopped");
    }
}

bool LumicoreFileSystem::exists(const String& path) {
    if (!initialized)
        return false;
    return LittleFS.exists(path);
}

String LumicoreFileSystem::readFile(const String& path) {
    if (!initialized) {
        ESP_LOGE(TAG, "FileSystem not initialized");
        return "";
    }

    File file = LittleFS.open(path, "r");
    if (!file) {
        ESP_LOGD(TAG, "Failed to open file for reading: %s", path.c_str());
        return "";
    }

    String content = file.readString();
    file.close();

    ESP_LOGD(TAG, "Read file %s (%d bytes)", path.c_str(), content.length());
    return content;
}

bool LumicoreFileSystem::writeFile(const String& path, const String& content) {
    if (!initialized) {
        ESP_LOGE(TAG, "FileSystem not initialized");
        return false;
    }

    File file = LittleFS.open(path, "w");
    if (!file) {
        ESP_LOGE(TAG, "Failed to open file for writing: %s", path.c_str());
        return false;
    }

    size_t written = file.print(content);
    file.close();

    if (written == content.length()) {
        ESP_LOGD(TAG, "Wrote file %s (%d bytes)", path.c_str(), written);
        return true;
    } else {
        ESP_LOGE(TAG, "Failed to write complete file %s", path.c_str());
        return false;
    }
}

bool LumicoreFileSystem::deleteFile(const String& path) {
    if (!initialized)
        return false;

    if (LittleFS.remove(path)) {
        ESP_LOGD(TAG, "Deleted file: %s", path.c_str());
        return true;
    } else {
        ESP_LOGW(TAG, "Failed to delete file: %s", path.c_str());
        return false;
    }
}

std::vector<String> LumicoreFileSystem::listDirectory(const String& path) {
    std::vector<String> files;

    if (!initialized)
        return files;

    File dir = LittleFS.open(path);
    if (!dir || !dir.isDirectory()) {
        ESP_LOGW(TAG, "Failed to open directory: %s", path.c_str());
        return files;
    }

    File file = dir.openNextFile();
    while (file) {
        files.push_back(String(file.name()));
        file = dir.openNextFile();
    }

    ESP_LOGD(TAG, "Listed directory %s: %d items", path.c_str(), files.size());
    return files;
}

bool LumicoreFileSystem::createDirectory(const String& path) {
    if (!initialized)
        return false;

    if (exists(path)) {
        return true;  // Already exists
    }

    if (LittleFS.mkdir(path)) {
        ESP_LOGD(TAG, "Created directory: %s", path.c_str());
        return true;
    } else {
        ESP_LOGW(TAG, "Failed to create directory: %s", path.c_str());
        return false;
    }
}

bool LumicoreFileSystem::deleteDirectory(const String& path) {
    if (!initialized)
        return false;

    if (LittleFS.rmdir(path)) {
        ESP_LOGD(TAG, "Deleted directory: %s", path.c_str());
        return true;
    } else {
        ESP_LOGW(TAG, "Failed to delete directory: %s", path.c_str());
        return false;
    }
}

size_t LumicoreFileSystem::getTotalBytes() {
    if (!initialized)
        return 0;
    return LittleFS.totalBytes();
}

size_t LumicoreFileSystem::getUsedBytes() {
    if (!initialized)
        return 0;
    return LittleFS.usedBytes();
}

size_t LumicoreFileSystem::getFreeBytes() {
    if (!initialized)
        return 0;
    return getTotalBytes() - getUsedBytes();
}

bool LumicoreFileSystem::formatFileSystem() {
    ESP_LOGW(TAG, "Formatting filesystem...");

    if (initialized) {
        LittleFS.end();
        initialized = false;
    }

    if (!LittleFS.format()) {
        ESP_LOGE(TAG, "Failed to format filesystem");
        return false;
    }

    ESP_LOGI(TAG, "Filesystem formatted successfully");
    return begin();
}

void LumicoreFileSystem::printFileSystemInfo() {
    if (!initialized)
        return;

    size_t total = getTotalBytes();
    size_t used = getUsedBytes();
    size_t free = getFreeBytes();

    ESP_LOGI(TAG, "FileSystem Info:");
    ESP_LOGI(TAG, "  Total: %d bytes", total);
    ESP_LOGI(TAG, "  Used:  %d bytes (%.1f%%)", used, (float)used / total * 100);
    ESP_LOGI(TAG, "  Free:  %d bytes (%.1f%%)", free, (float)free / total * 100);
}

bool LumicoreFileSystem::createDirectoryStructure() {
    const char* directories[] = {"/config",
                                 "/effects",
                                 "/effects/builtin",
                                 "/effects/custom",
                                 "/effects/metadata",
                                 "/palettes",
                                 "/palettes/builtin",
                                 "/palettes/custom",
                                 "/playlists"};

    bool success = true;

    for (const char* dir : directories) {
        if (!createDirectory(dir)) {
            success = false;
        }
    }

    if (success) {
        ESP_LOGI(TAG, "Directory structure created successfully");
    }

    return success;
}