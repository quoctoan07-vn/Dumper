#include "MemoryDump.h"

#include "Logger.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cinttypes>
#include <link.h>
#include <vector>

namespace MemoryDump {

namespace {

constexpr size_t kChunkSize = 4096;

struct MapsScan {
    std::vector<Segment> readable; // theo địa chỉ tăng dần
    uintptr_t lowestMatch = 0;     // mapping thấp nhất bất kể quyền (nơi có ELF header)
};

MapsScan scanMaps(const char *libName) {
    MapsScan scan;
    FILE *maps = fopen("/proc/self/maps", "r");
    if (maps == nullptr) {
        LOGE("Cannot open /proc/self/maps");
        return scan;
    }

    char line[512];
    while (fgets(line, sizeof(line), maps) != nullptr) {
        if (strstr(line, libName) == nullptr) {
            continue;
        }
        uintptr_t start = 0, end = 0;
        char perms[5] = {0};
        if (sscanf(line, "%" SCNxPTR "-%" SCNxPTR " %4s", &start, &end, perms) != 3) {
            continue;
        }
        if (end <= start) {
            continue;
        }
        if (scan.lowestMatch == 0 || start < scan.lowestMatch) {
            scan.lowestMatch = start;
        }
        if (perms[0] == 'r') {
            scan.readable.push_back({start, end});
        }
    }
    fclose(maps);
    return scan;
}

// Load base thật của ELF. /proc/self/maps cho địa chỉ ảo đã nạp; RVA dùng
// trong cheat = so với load base = mapBase - p_vaddr của PT_LOAD đầu tiên.
// Lấy từ mapping thấp nhất (bất kể quyền) để ổn định giữa các lần dump.
uintptr_t findLoadBase(uintptr_t mapBase) {
    const auto *header = reinterpret_cast<const ElfW(Ehdr) *>(mapBase);
    if (memcmp(header->e_ident, ELFMAG, SELFMAG) != 0) {
        LOGW("Không phải ELF hợp lệ tại %#" PRIxPTR, mapBase);
        return mapBase;
    }
    if (header->e_phentsize != sizeof(ElfW(Phdr)) || header->e_phnum == 0) {
        return mapBase;
    }
    const auto *phdr = reinterpret_cast<const ElfW(Phdr) *>(
        reinterpret_cast<const char *>(header) + header->e_phoff);
    for (unsigned i = 0; i < header->e_phnum; ++i) {
        if (phdr[i].p_type == PT_LOAD && phdr[i].p_offset == 0) {
            return mapBase - static_cast<uintptr_t>(phdr[i].p_vaddr);
        }
    }
    return mapBase;
}

const Segment *findSegment(const std::vector<Segment> &segments, uintptr_t start) {
    for (const Segment &segment : segments) {
        if (segment.start == start) {
            return &segment;
        }
    }
    return nullptr;
}

bool writeRange(FILE *out, uintptr_t start, uintptr_t end, uintptr_t &written) {
    for (uintptr_t addr = start; addr < end; addr += kChunkSize) {
        const size_t len = static_cast<size_t>(std::min<uintptr_t>(kChunkSize, end - addr));
        if (fwrite(reinterpret_cast<const void *>(addr), 1, len, out) != len) {
            LOGE("Write failed at %#" PRIxPTR, addr);
            return false;
        }
        written += len;
    }
    return true;
}

bool writeZeros(FILE *out, uintptr_t start, uintptr_t end, uintptr_t &written) {
    const std::vector<uint8_t> zeros(kChunkSize, 0);
    for (uintptr_t addr = start; addr < end; addr += kChunkSize) {
        const size_t len = static_cast<size_t>(std::min<uintptr_t>(kChunkSize, end - addr));
        if (fwrite(zeros.data(), 1, len, out) != len) {
            LOGE("Padding write failed at %#" PRIxPTR, addr);
            return false;
        }
        written += len;
    }
    return true;
}

} // namespace

bool DumpInfo::fileOffsetToRva(uintptr_t fileOffset, uintptr_t &rva) const {
    uintptr_t cursor = 0;
    for (const Segment &segment : segments) {
        const uintptr_t length = segment.end - segment.start;
        if (fileOffset < cursor + length) {
            rva = (segment.start + (fileOffset - cursor)) - loadBase;
            return true;
        }
        cursor += length;
    }
    return false;
}

bool DumpInfo::isGone(uintptr_t fileOffset) const {
    uintptr_t cursor = 0;
    for (const Segment &segment : segments) {
        const uintptr_t length = segment.end - segment.start;
        if (fileOffset < cursor + length) {
            const uintptr_t address = segment.start + (fileOffset - cursor);
            for (const Segment &range : gone) {
                if (address >= range.start && address < range.end) {
                    return true;
                }
            }
            return false;
        }
        cursor += length;
    }
    return false;
}

bool dumpLibrary(const char *libName,
                 const std::string &outPath,
                 const DumpInfo *layoutHint,
                 DumpInfo *info) {
    const MapsScan scan = scanMaps(libName);
    if (scan.readable.empty()) {
        LOGW("No readable segment matched \"%s\"", libName);
        return false;
    }

    DumpInfo result;
    result.loadBase = findLoadBase(scan.lowestMatch);

    if (layoutHint != nullptr) {
        result.segments = layoutHint->segments;
    } else {
        result.segments = scan.readable;
    }

    FILE *out = fopen(outPath.c_str(), "wb");
    if (out == nullptr) {
        LOGE("Cannot create %s", outPath.c_str());
        return false;
    }

    // 1. Phần mang layout cũ — vị trí byte phải khớp tuyệt đối với lần trước.
    for (const Segment &segment : result.segments) {
        const bool readable = findSegment(scan.readable, segment.start) != nullptr;
        if (!readable) {
            result.gone.push_back(segment);
        }
        if (!readable ? !writeZeros(out, segment.start, segment.end, result.size)
                      : !writeRange(out, segment.start, segment.end, result.size)) {
            fclose(out);
            return false;
        }
        if (!readable) {
            LOGW("Segment %#" PRIxPTR "-%#" PRIxPTR " không còn đọc được, đệm 0",
                 segment.start, segment.end);
        }
    }
    result.carriedSize = result.size;

    // 2. Segment mới xuất hiện (protector vừa giải mã thêm) — nối vào cuối.
    for (const Segment &segment : scan.readable) {
        if (findSegment(result.segments, segment.start) != nullptr) {
            continue;
        }
        if (!writeRange(out, segment.start, segment.end, result.size)) {
            fclose(out);
            return false;
        }
        result.segments.push_back(segment);
        LOGI("  + vùng mới %#" PRIxPTR "-%#" PRIxPTR " (%#" PRIxPTR " byte)",
             segment.start, segment.end, segment.end - segment.start);
    }

    fclose(out);
    LOGI("Dump %s: %zu segment, loadBase=%#" PRIxPTR " tổng=%#" PRIxPTR
         " (mang layout cũ %#" PRIxPTR ")",
         outPath.c_str(), result.segments.size(), result.loadBase, result.size,
         result.carriedSize);

    if (info != nullptr) {
        *info = std::move(result);
    }
    return true;
}

} // namespace MemoryDump
