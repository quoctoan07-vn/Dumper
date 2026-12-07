#pragma once
#include <cstdint>
#include <string>
#include <vector>

// Ghi snapshot vùng nhớ của một thư viện đang nạp + giữ layout của lần trước,
// để hai lần dump (trước / sau khi game giải mã) luôn thẳng hàng.
//
// File kết quả chỉ chứa byte thật của các segment đọc được — KHÔNG đệm
// khoảng trống giữa các PT_LOAD (khoảng trống protector có thể vài GB).
namespace MemoryDump {

struct Segment {
    uintptr_t start = 0;
    uintptr_t end = 0;
};

// Mô tả file .bin vừa ghi, dùng để (1) giữ layout lần sau thẳng hàng,
// (2) đổi offset trong file sang RVA đúng, (3) bỏ qua vùng mất quyền đọc.
struct DumpInfo {
    std::vector<Segment> segments; // thứ tự đã ghi vào file
    std::vector<Segment> gone;     // vùng thuộc layout cũ nhưng nay không đọc được
    uintptr_t loadBase = 0;
    uintptr_t size = 0;           // tổng byte đã ghi
    uintptr_t carriedSize = 0;     // byte đầu mang layout của lần trước

    bool fileOffsetToRva(uintptr_t fileOffset, uintptr_t &rva) const;
    bool isGone(uintptr_t fileOffset) const;
};

// Ghi mọi segment đọc được của `libName` vào `outPath`.
// `layoutHint` = DumpInfo lần trước; nếu có, giữ đúng thứ tự segment đó
// (vùng mất quyền đọc được đệm 0) rồi mới nối segment mới vào cuối.
// Truyền nullptr cho lần dump đầu tiên.
bool dumpLibrary(const char *libName,
                 const std::string &outPath,
                 const DumpInfo *layoutHint = nullptr,
                 DumpInfo *info = nullptr);

} // namespace MemoryDump
