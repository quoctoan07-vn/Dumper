# Dumper

`libdumper.so` — an Android native tool that dumps a loaded library **twice** (default `libil2cpp.so`), compares the two dumps, and outputs the list of **RVAs** whose bytes changed. It is typically used to locate code regions that a game decrypts / patches after the library loads.

## How it works

1. The library's constructor spawns a background thread and waits for the target library to appear in `/proc/self/maps`.
2. Dump #1 of all readable segments → `1.bin`.
3. Wait `delay.txt` seconds so the game has time to decrypt / patch code.
4. Dump #2 → `2.bin`, keeping the exact layout of dump #1 and appending new regions at the end.
5. Compare the two files and write the changed regions to `offset.txt`.

Result files live in the app's data directory:

```
/storage/emulated/0/Android/data/<package-name>/
├── 1.bin         # dump #1
├── 2.bin         # dump #2
├── offset.txt    # comparison result
├── libdump.txt   # (auto-created) target library name
└── delay.txt     # (auto-created) seconds to wait between dumps
```

## `offset.txt` format

```
// OFFSET: 0x1a2b3c  HEX: 20 00 80 D2 ...
// NEW: 0x5000  SIZE: 0x3000
```

- `OFFSET` is the real RVA (`address - loadBase`), taken from dump #2's segment table.
- `NEW` is a region that appears only in dump #2 (absent from dump #1), expressed as an RVA.
- Each `OFFSET` line includes up to the first 16 bytes of the changed region.

## Configuration

| File | Default | Meaning |
| --- | --- | --- |
| `libdump.txt` | `libil2cpp.so` | Name of the library to dump |
| `delay.txt` | `5` | Seconds to wait between the two dumps (minimum 5) |

Both files are auto-created with default values on first run; edit them directly in the data directory and run again.

## Build

Requirements: Android NDK (r21+), C++17.

```bash
# From the project root (the directory containing jni/)
ndk-build
```

Or specify paths explicitly:

```bash
ndk-build NDK_PROJECT_PATH=. APP_BUILD_SCRIPT=jni/Android.mk NDK_APPLICATION_MK=jni/Application.mk
```

Output:

```
libs/armeabi-v7a/libdumper.so
libs/arm64-v8a/libdumper.so
```

ABIs and platform are configured in `jni/Application.mk` (`armeabi-v7a`, `arm64-v8a`, `android-21`).

## Usage

1. Build `libdumper.so`.
2. Copy it to the device, then load it into the game process with your injector / `dlopen` tool.
3. The library runs automatically in its constructor: waits for `libil2cpp.so` to load → dumps twice → writes `offset.txt`.
4. Watch the `LibDumper` log tag (`adb logcat -s LibDumper`) to follow progress.

## Technical notes

- Dump files contain only the actual bytes of readable segments and **do not pad** gaps between `PT_LOAD` segments (protector gaps can be several GB).
- Dump #2 preserves dump #1's segment order and only appends new regions at the end, so the `[0, size_of_dump_1)` range of both files always stays aligned.
- Regions that belong to the old layout but are unreadable in dump #2 are zero-filled and marked `gone`, avoiding false offset reports.
- `-Wl,--no-gc-sections` in `Android.mk` prevents LLD from removing the `"1.bin"`, `"2.bin"` string literals from `.rodata` (LLD references them via ABS64).

## Disclaimer

This project is for educational and security-research purposes only. Users are responsible for complying with applicable laws and third-party terms of service.

## License

[MIT](LICENSE)
