#pragma once
#include <cstdint>
#include <string>

#include "MemoryDump.h"

// So sánh hai lần dump, in ra các vùng byte thay đổi dạng:
//     // OFFSET: 0x1a2b3c  HEX: 20 00 80 D2 ...
// `OFFSET` là RVA (địa chỉ - loadBase), lấy đúng từ bảng segment trong `info`.
namespace BinaryDiff {

// So `before` với `after`, ghi ra `outPath`.
// `info` là DumpInfo của `after`; `compareSize` là số byte đầu cùng layout
// giữa hai file (byte đó là byte thật, không phụ thuộc gap giữa các PT_LOAD).
// Chỉ so phần [0, compareSize); phần "vùng mới" (sau compareSize) liệt kê
// riêng ở cuối file.
// Trả về số vùng OFFSET đã ghi.
size_t writeChangedOffsets(const std::string &before,
                           const std::string &after,
                           const std::string &outPath,
                           const MemoryDump::DumpInfo &info,
                           uintptr_t compareSize);

} // namespace BinaryDiff
