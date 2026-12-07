#pragma once

#include <string>

// Các truy vấn nền tảng: tên package, đường dẫn output, trạng thái nạp lib.
namespace Platform {

// Package name của process hiện tại (đọc /proc/self/cmdline).
std::string packageName();

// "/storage/emulated/0/Android/data/<package-name>/"
std::string dataDir();

// dataDir() + fileName
std::string dataPath(const std::string &fileName);

// true nếu lib đã xuất hiện trong /proc/self/maps.
bool isLibraryLoaded(const char *libraryName);

} // namespace Platform
