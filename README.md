# Dumper

`libdumper.so` — công cụ native Android dump **hai lần** một thư viện đang nạp (mặc định `libil2cpp.so`), so sánh hai bản dump và xuất danh sách **RVA** có byte thay đổi. Thường dùng để tìm vùng code đã được game giải mã / patch sau khi thư viện load.

## Cách hoạt động

1. Constructor của lib tạo thread nền, chờ thư viện đích xuất hiện trong `/proc/self/maps`.
2. Dump lần 1 toàn bộ segment đọc được → `1.bin`.
3. Chờ `delay.txt` giây để game kịp giải mã / patch code.
4. Dump lần 2 → `2.bin`, giữ đúng layout của lần 1 rồi nối vùng mới vào cuối.
5. So sánh hai file, ghi các vùng thay đổi vào `offset.txt`.

File kết quả nằm trong data dir của app:

```
/storage/emulated/0/Android/data/<package-name>/
├── 1.bin         # dump lần 1
├── 2.bin         # dump lần 2
├── offset.txt    # kết quả so sánh
├── libdump.txt   # (tự tạo) tên thư viện đích
└── delay.txt     # (tự tạo) số giây chờ giữa 2 lần dump
```

## Định dạng `offset.txt`

```
// OFFSET: 0x1a2b3c  HEX: 20 00 80 D2 ...
// NEW: 0x5000  SIZE: 0x3000
```

- `OFFSET` là RVA thật (`địa chỉ - loadBase`), lấy từ bảng segment của lần dump 2.
- `NEW` là vùng mới xuất hiện ở lần dump 2 (chưa có ở lần 1), tính theo RVA.
- Mỗi dòng `OFFSET` kèm tối đa 16 byte đầu tiên của vùng thay đổi.

## Cấu hình

| File | Mặc định | Ý nghĩa |
| --- | --- | --- |
| `libdump.txt` | `libil2cpp.so` | Tên thư viện cần dump |
| `delay.txt` | `5` | Số giây chờ giữa 2 lần dump (tối thiểu 5) |

Cả hai file được tự tạo với giá trị mặc định ở lần chạy đầu; sửa trực tiếp trong data dir rồi chạy lại.

## Build

Yêu cầu: Android NDK (r21+), C++17.

```bash
# Từ thư mục gốc project (thư mục chứa jni/)
ndk-build
```

Hoặc chỉ định rõ đường dẫn:

```bash
ndk-build NDK_PROJECT_PATH=. APP_BUILD_SCRIPT=jni/Android.mk NDK_APPLICATION_MK=jni/Application.mk
```

Output:

```
libs/armeabi-v7a/libdumper.so
libs/arm64-v8a/libdumper.so
```

ABI và platform cấu hình trong `jni/Application.mk` (`armeabi-v7a`, `arm64-v8a`, `android-21`).

## Sử dụng

1. Build `libdumper.so`.
2. Copy vào thiết bị rồi nạp vào process game bằng công cụ inject / `dlopen` bạn đang dùng.
3. Lib tự chạy trong constructor: chờ `libil2cpp.so` load → dump 2 lần → ghi `offset.txt`.
4. Theo dõi log tag `LibDumper` (`adb logcat -s LibDumper`) để biết tiến trình.

## Ghi chú kỹ thuật

- File dump chỉ chứa byte thật của các segment đọc được, **không đệm** khoảng trống giữa các `PT_LOAD` (khoảng trống protector có thể lên tới vài GB).
- Lần dump 2 giữ nguyên thứ tự segment của lần 1 rồi mới nối vùng mới vào cuối, nên `[0, size_lần_1)` của hai file luôn thẳng hàng.
- Vùng thuộc layout cũ nhưng không đọc được ở lần 2 được đệm `0` và đánh dấu `gone`, tránh báo nhầm offset.
- `-Wl,--no-gc-sections` trong `Android.mk` để LLD không xoá các string literal `"1.bin"`, `"2.bin"` khỏi `.rodata` (LLD tham chiếu qua ABS64).

## Miễn trừ trách nhiệm

Dự án chỉ dùng cho mục đích học tập và nghiên cứu bảo mật. Người dùng tự chịu trách nhiệm tuân thủ pháp luật và điều khoản sử dụng của bên thứ ba.

## License

[MIT](LICENSE)
