//
// libdumper.so — dump 2 lần libil2cpp.so (trước / sau khi game giải mã),
// so sánh, ra danh sách OFFSET (RVA) có byte thay đổi:
//
//     // OFFSET: 0x1a2b3c  HEX: 20 00 80 D2 ...
//     // NEW: 0x5000  SIZE: 0x3000   <- vùng mới giải mã (chưa có ở lần 1)
//
// OFFSET là RVA (địa chỉ thật trong lib - loadBase), lấy từ bảng segment
// của lần dump 2. File kết quả:
//   /storage/emulated/0/Android/data/<package>/offset.txt
//

#include "Dumper/BinaryDiff.h"
#include "Dumper/Config.h"
#include "Dumper/Logger.h"
#include "Dumper/MemoryDump.h"
#include "Dumper/Platform.h"

#include <fstream>
#include <jni.h>
#include <pthread.h>
#include <string>
#include <unistd.h>

namespace {

// ===========================================================================
//  1. CẤU HÌNH — đọc/ghi các file chỉnh được trong data dir
// ===========================================================================

void ensureFile(const std::string &path, const std::string &defaultValue) {
    std::ifstream probe(path);
    if (probe.good()) {
        return;
    }
    probe.close();

    std::ofstream create(path);
    if (!create.is_open()) {
        LOGE("Không tạo được %s", path.c_str());
        return;
    }
    create << defaultValue;
    LOGI("Đã tạo %s = %s", path.c_str(), defaultValue.c_str());
}

std::string readLine(const std::string &path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        return {};
    }
    std::string value;
    std::getline(in, value);
    while (!value.empty() && (value.back() == '\r' || value.back() == '\n')) {
        value.pop_back();
    }
    return value;
}

int readInt(const std::string &path, int fallback) {
    std::ifstream in(path);
    int value = 0;
    if (in >> value) {
        return value;
    }
    return fallback;
}

// ===========================================================================
//  2. THƯ VIỆN ĐÍCH — chờ game nạp xong lib
// ===========================================================================

void waitForLibrary(const char *libName) {
    if (Platform::isLibraryLoaded(libName)) {
        LOGI("%s đã nạp", libName);
        return;
    }
    LOGI("Chờ %s được nạp ...", libName);
    while (!Platform::isLibraryLoaded(libName)) {
        sleep(1);
    }
    LOGI("%s đã nạp", libName);
}

// ===========================================================================
//  3. PIPELINE — dump 2 lần rồi so sánh
// ===========================================================================

void runPipeline(const char *libName, int extraDelaySec) {
    const std::string before = Platform::dataPath(Config::kDumpBeforeFile);
    const std::string after = Platform::dataPath(Config::kDumpAfterFile);
    const std::string result = Platform::dataPath(Config::kOffsetFile);

    // --- 3.1 Lần dump 1: trạng thái ban đầu ---
    MemoryDump::DumpInfo first;
    LOGI("Dump #1 -> %s", before.c_str());
    if (!MemoryDump::dumpLibrary(libName, before, nullptr, &first)) {
        LOGE("Dump #1 thất bại, dừng");
        return;
    }

    // --- 3.2 Chờ game giải mã / patch code ---
    const int waitSec = Config::kMinWaitSec + extraDelaySec;
    LOGI("Chờ %d giây trước lần dump thứ hai", waitSec);
    sleep(waitSec);

    // --- 3.3 Lần dump 2, bám đúng layout lần 1 ---
    // Lần 2 giữ nguyên thứ tự segment của lần 1 rồi mới nối vùng mới vào
    // cuối, nên [0, first.size) của 2 file luôn thẳng hàng.
    MemoryDump::DumpInfo second;
    LOGI("Dump #2 -> %s", after.c_str());
    if (!MemoryDump::dumpLibrary(libName, after, &first, &second)) {
        LOGE("Dump #2 thất bại, dừng");
        return;
    }

    // --- 3.4 So sánh, in ra OFFSET (RVA) có byte thay đổi ---
    LOGI("So sánh -> %s", result.c_str());
    BinaryDiff::writeChangedOffsets(before, after, result, second, first.size);

    LOGI("Xong. Mở %s", result.c_str());
}

} // namespace

// ===========================================================================
//  4. ENTRY — constructor của lib
// ===========================================================================

void *dumperThread(void *) {
    const std::string libFile = Platform::dataPath(Config::kLibNameFile);
    const std::string delayFile = Platform::dataPath(Config::kDelayFile);

    ensureFile(libFile, Config::kDefaultLibFile);
    ensureFile(delayFile, std::to_string(Config::kDefaultDelaySec));

    const std::string libName = readLine(libFile);
    if (libName.empty()) {
        LOGE("%s rỗng, dừng", libFile.c_str());
        return nullptr;
    }

    const int delaySec = readInt(delayFile, Config::kDefaultDelaySec);
    LOGI("package=%s | lib=%s | delay=%ds",
         Platform::packageName().c_str(), libName.c_str(), delaySec);

    waitForLibrary(libName.c_str());
    runPipeline(libName.c_str(), delaySec);

    return nullptr;
}

__attribute__((constructor)) static void libDumperInit() {
    pthread_t thread;
    if (pthread_create(&thread, nullptr, dumperThread, nullptr) == 0) {
        pthread_detach(thread);
    }
}

JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *vm, void *) {
    JNIEnv *env = nullptr;
    vm->GetEnv(reinterpret_cast<void **>(&env), JNI_VERSION_1_6);
    return JNI_VERSION_1_6;
}
