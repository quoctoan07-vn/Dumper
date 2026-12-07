#include "BinaryDiff.h"

#include "Logger.h"

#include <algorithm>
#include <cstring>
#include <cinttypes>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace BinaryDiff {

namespace {

constexpr std::streamoff kStep = 2;
constexpr size_t kStepBytes = static_cast<size_t>(kStep);
// Cap hex trong 1 dòng để file không có dòng dài hàng nghìn byte.
constexpr size_t kHexBytesPerLine = 32;

bool nextChunk(std::ifstream &file, char *buf) {
    file.read(buf, static_cast<std::streamsize>(kStepBytes));
    return static_cast<size_t>(file.gcount()) == kStepBytes;
}

void appendHex(std::ostringstream &out, const char *buf, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        out << std::uppercase << std::hex << std::setw(2) << std::setfill('0')
            << static_cast<unsigned>(static_cast<unsigned char>(buf[i])) << " ";
    }
}

} // namespace

size_t writeChangedOffsets(const std::string &before,
                           const std::string &after,
                           const std::string &outPath,
                           const MemoryDump::DumpInfo &info,
                           uintptr_t compareSize) {
    std::ifstream fileBefore(before, std::ios::binary);
    std::ifstream fileAfter(after, std::ios::binary);
    if (!fileBefore.is_open() || !fileAfter.is_open()) {
        LOGE("Cannot open %s / %s", before.c_str(), after.c_str());
        return 0;
    }

    std::ofstream out(outPath);
    if (!out.is_open()) {
        LOGE("Cannot create %s", outPath.c_str());
        return 0;
    }

    const std::streamoff limit = static_cast<std::streamoff>(compareSize);
    fileBefore.seekg(0, std::ios::beg);
    fileAfter.seekg(0, std::ios::beg);

    char bufBefore[kStepBytes];
    char bufAfter[kStepBytes];
    bool hasBefore = nextChunk(fileBefore, bufBefore);
    bool hasAfter = nextChunk(fileAfter, bufAfter);
    std::streamoff pos = 0;

    size_t regions = 0;
    size_t goneCount = 0;

    // ===== Phần 1: byte có mặt ở cả hai lần dump (cùng layout) =====
    while (hasBefore && hasAfter && pos + kStep <= limit) {
        if (std::memcmp(bufBefore, bufAfter, kStepBytes) == 0) {
            pos += kStep;
            hasBefore = nextChunk(fileBefore, bufBefore);
            hasAfter = nextChunk(fileAfter, bufAfter);
            continue;
        }

        const std::streamoff regionStart = pos;
        std::ostringstream hex;
        while (hasBefore && hasAfter && pos + kStep <= limit
               && hex.str().size() < kHexBytesPerLine) {
            if (std::memcmp(bufBefore, bufAfter, kStepBytes) == 0) {
                break;
            }
            appendHex(hex, bufAfter, kStepBytes);
            pos += kStep;
            hasBefore = nextChunk(fileBefore, bufBefore);
            hasAfter = nextChunk(fileAfter, bufAfter);
        }

        const uintptr_t regionFileOffset = static_cast<uintptr_t>(regionStart);

        if (info.isGone(regionFileOffset)) {
            // Vùng mất quyền đọc ở lần 2 → byte 0 không phải code thật.
            ++goneCount;
        } else {
            uintptr_t rva = 0;
            if (info.fileOffsetToRva(regionFileOffset, rva)) {
                out << "// OFFSET: 0x" << std::hex << rva
                    << "  HEX: " << hex.str() << '\n';
                ++regions;
            }
        }

        pos += kStep;
        hasBefore = nextChunk(fileBefore, bufBefore);
        hasAfter = nextChunk(fileAfter, bufAfter);
    }

    // ===== Phần 2: byte chỉ có ở lần 2 (vùng mới được giải mã) =====
    if (info.size > compareSize) {
        out << "\n// === VUNG MOI (khong co o lan dump 1) ===\n";
        uintptr_t cursor = 0;
        for (const MemoryDump::Segment &segment : info.segments) {
            const uintptr_t segStart = cursor;
            const uintptr_t segEnd = cursor + (segment.end - segment.start);
            cursor = segEnd;
            if (segEnd <= compareSize) {
                continue;
            }
            const uintptr_t freshStart = std::max(segStart, compareSize);
            uintptr_t rva = 0;
            if (info.fileOffsetToRva(freshStart, rva)) {
                out << "// NEW: 0x" << std::hex << rva
                    << "  SIZE: 0x" << std::hex << (segEnd - freshStart) << '\n';
            }
        }
    }

    LOGI("Diff xong: %zu OFFSET, %zu vung mat quyen doc -> %s",
         regions, goneCount, outPath.c_str());
    return regions;
}

} // namespace BinaryDiff
