#pragma once

// Toàn bộ hằng số cấu hình của dumper.
// File/thư mục tính tương đối so với data dir của app đang chạy
// (/storage/emulated/0/Android/data/<package-name>/).

namespace Config {

// --- Thư viện đích ---------------------------------------------------------
constexpr char kDefaultLibFile[] = "libil2cpp.so";

// --- File cấu hình người dùng chỉnh -----------------------------------------
constexpr char kLibNameFile[] = "libdump.txt";
constexpr char kDelayFile[] = "delay.txt";

// --- Thời gian chờ (giây) ---------------------------------------------------
// Chờ tối thiểu giữa 2 lần dump để game kịp giải mã / patch code.
constexpr int kMinWaitSec = 5;
// Giá trị mặc định của delay.txt.
constexpr int kDefaultDelaySec = 5;

// --- File kết quả ----------------------------------------------------------
constexpr char kDumpBeforeFile[] = "1.bin";
constexpr char kDumpAfterFile[] = "2.bin";
constexpr char kOffsetFile[] = "offset.txt";

} // namespace Config
