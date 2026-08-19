#pragma once

#include <Arduino.h>
#include <LittleFS.h>

#include <vector>

#include "esp32-hal-log.h"

class LumicoreFileSystem {
   public:
    LumicoreFileSystem();
    ~LumicoreFileSystem();

    bool begin();
    void end();

    // File operations
    bool exists(const String& path);
    String readFile(const String& path);
    bool writeFile(const String& path, const String& content);
    bool deleteFile(const String& path);

    // Directory operations
    std::vector<String> listDirectory(const String& path);
    bool createDirectory(const String& path);
    bool deleteDirectory(const String& path);

    // System info
    size_t getTotalBytes();
    size_t getUsedBytes();
    size_t getFreeBytes();

    // Utility functions
    bool formatFileSystem();
    void printFileSystemInfo();

   private:
    bool initialized;
    bool createDirectoryStructure();

    static const char* TAG;
};