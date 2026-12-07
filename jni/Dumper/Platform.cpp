#include "Platform.h"

#include "Logger.h"

#include <cstdio>
#include <cstring>

namespace Platform {

namespace {

constexpr char kMapsPath[] = "/proc/self/maps";
constexpr char kCmdlinePath[] = "/proc/self/cmdline";
constexpr char kDataRoot[] = "/storage/emulated/0/Android/data/";

} // namespace

std::string packageName() {
    FILE *fp = fopen(kCmdlinePath, "r");
    if (fp == nullptr) {
        LOGE("Cannot open %s", kCmdlinePath);
        return {};
    }

    char buf[256] = {0};
    const size_t read = fread(buf, 1, sizeof(buf) - 1, fp);
    fclose(fp);
    buf[read] = '\0';

    return std::string(buf);
}

std::string dataDir() {
    return std::string(kDataRoot) + packageName() + "/";
}

std::string dataPath(const std::string &fileName) {
    return dataDir() + fileName;
}

bool isLibraryLoaded(const char *libraryName) {
    FILE *fp = fopen(kMapsPath, "r");
    if (fp == nullptr) {
        return false;
    }

    char line[512];
    bool found = false;
    while (fgets(line, sizeof(line), fp) != nullptr) {
        if (strstr(line, libraryName) != nullptr) {
            found = true;
            break;
        }
    }
    fclose(fp);

    return found;
}

} // namespace Platform
