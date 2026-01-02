LOCAL_PATH := $(call my-dir)

# --- Include Dobby (Prebuilt) ---
include $(CLEAR_VARS)
LOCAL_MODULE := dobby
# Use TARGET_ARCH_ABI for multi-ABI support
LOCAL_SRC_FILES := mlbs_core/lib/$(TARGET_ARCH_ABI)/libdobby.a
include $(PREBUILT_STATIC_LIBRARY)

# --- Main Zygisk Module ---
include $(CLEAR_VARS)
LOCAL_MODULE := mystyle_zygisk

# --- Compiler Flags ---
# -std=c++17 is needed for some modern C++ features.
# -fvisibility=hidden is a good practice for preventing symbol conflicts.
LOCAL_CPPFLAGS := -std=c++17 -fvisibility=hidden -DNDEBUG -O2 -Wno-psabi -fexceptions
LOCAL_LDLIBS := -llog -landroid -lEGL -lGLESv2 -lGLESv3

# --- Static Libraries ---
LOCAL_STATIC_LIBRARIES := dobby

# --- Include Paths ---
# A comprehensive and accurate list of all directories containing headers.
LOCAL_C_INCLUDES += $(LOCAL_PATH)
LOCAL_C_INCLUDES += $(LOCAL_PATH)/mlbs_core
LOCAL_C_INCLUDES += $(LOCAL_PATH)/mlbs_core/feature
LOCAL_C_INCLUDES += $(LOCAL_PATH)/mlbs_core/Il2Cpp
LOCAL_C_INCLUDES += $(LOCAL_PATH)/mlbs_core/include
LOCAL_C_INCLUDES += $(LOCAL_PATH)/mlbs_core/include/Hook/Dobby
LOCAL_C_INCLUDES += $(LOCAL_PATH)/mlbs_core/include/Hook/KittyMemory
LOCAL_C_INCLUDES += $(LOCAL_PATH)/mlbs_core/include/Utils
LOCAL_C_INCLUDES += $(LOCAL_PATH)/mlbs_core/include/Utils/Unity
LOCAL_C_INCLUDES += $(LOCAL_PATH)/mlbs_core/include/Utils/Unity/ByNameModding
LOCAL_C_INCLUDES += $(LOCAL_PATH)/mlbs_core/include/xdl
LOCAL_C_INCLUDES += $(LOCAL_PATH)/mlbs_core/include/nlohmann
LOCAL_C_INCLUDES += $(LOCAL_PATH)/mlbs_core/include/ImGui
LOCAL_C_INCLUDES += $(LOCAL_PATH)/mlbs_core/include/ImGui/font
LOCAL_C_INCLUDES += $(LOCAL_PATH)/mlbs_core/include/ImGui/backends

# --- Source Files ---
# Add only the necessary .cpp files for the mod to function
LOCAL_SRC_FILES := \
    main_zygisk.cpp \
    mlbs_core/ConfigManager.cpp \
    mlbs_core/PathManager.cpp \
    mlbs_core/WebServer.cpp \
    mlbs_core/Il2Cpp/il2cpp_dump.cpp \
    mlbs_core/include/Utils/Unity/ByNameModding/Il2Cpp.cpp \
    mlbs_core/include/Utils/Unity/ByNameModding/fake_dlfcn.cpp \
    mlbs_core/src/ImGui/imgui.cpp \
    mlbs_core/src/ImGui/imgui_draw.cpp \
    mlbs_core/src/ImGui/imgui_tables.cpp \
    mlbs_core/src/ImGui/imgui_widgets.cpp \
    mlbs_core/src/ImGui/backends/imgui_impl_android.cpp \
    mlbs_core/src/ImGui/backends/imgui_impl_opengl3.cpp \
    mlbs_core/src/Hook/KittyMemory/KittyMemory.cpp \
    mlbs_core/src/Hook/KittyMemory/KittyScanner.cpp \
    mlbs_core/src/Hook/KittyMemory/KittyUtils.cpp \
    mlbs_core/src/Hook/KittyMemory/MemoryPatch.cpp \
    mlbs_core/src/xdl/xdl.c \
    mlbs_core/src/xdl/xdl_iterate.c \
    mlbs_core/src/xdl/xdl_linker.c \
    mlbs_core/src/xdl/xdl_lzma.c \
    mlbs_core/src/xdl/xdl_util.c

# --- Build ---
include $(BUILD_SHARED_LIBRARY)
