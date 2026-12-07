LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)

# Tên module -> output libdumper.so
LOCAL_MODULE           := dumper

LOCAL_CFLAGS           := -fvisibility=hidden -ffunction-sections -fdata-sections
LOCAL_CFLAGS           += -fno-rtti -fno-exceptions -fpermissive
LOCAL_CPPFLAGS         := $(LOCAL_CFLAGS) -std=c++17

LOCAL_ARM_MODE         := arm
# TAT --gc-sections: LLD loai bo chuoi literal tham chieu bang ABS64
# (vi du "1.bin", "2.bin") khoi .rodata.str1.1 -> sai ten file dump.
LOCAL_LDFLAGS          := -Wl,--no-gc-sections -Wl,--strip-all
LOCAL_LDLIBS           := -llog

LOCAL_C_INCLUDES       := $(LOCAL_PATH)

LOCAL_SRC_FILES        := Main.cpp \
                          Dumper/Platform.cpp \
                          Dumper/MemoryDump.cpp \
                          Dumper/BinaryDiff.cpp

include $(BUILD_SHARED_LIBRARY)
