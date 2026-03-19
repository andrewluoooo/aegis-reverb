cmake_minimum_required(VERSION 3.25)
project(AegisReverb VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# VSTGUI on macOS includes Objective-C++ (.mm) files
if(APPLE)
    enable_language(OBJCXX)
endif()

# ---------------------------------------------------------------------------
# VST3 SDK path — override via -DVST3_SDK_ROOT=<path> if SDK is elsewhere
# ---------------------------------------------------------------------------
if(NOT DEFINED VST3_SDK_ROOT)
    set(VST3_SDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/vst3sdk" CACHE PATH "Path to the Steinberg VST3 SDK")
endif()

if(NOT EXISTS "${VST3_SDK_ROOT}/CMakeLists.txt")
    message(FATAL_ERROR
        "VST3 SDK not found at '${VST3_SDK_ROOT}'.\n"
        "Clone it with:  git clone --recursive https://github.com/steinbergmedia/vst3sdk.git vst3sdk")
endif()

# ---------------------------------------------------------------------------
# Pull in the SDK via add_subdirectory — this is the correct way.
# It runs the SDK's own CMakeLists.txt which:
#   • detects the platform (defines SMTG_MAC / SMTG_WIN / SMTG_LINUX)
#   • registers all smtg_* cmake functions (incl. smtg_get_default_vst3_path)
#   • creates the 'sdk', 'base', 'pluginterfaces' library targets
# Disable extras we don't need to keep configure/build times short.
# ---------------------------------------------------------------------------
set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES  OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VST3_HOSTING_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VSTGUI_SUPPORT        ON  CACHE BOOL "" FORCE)

add_subdirectory(${VST3_SDK_ROOT} vst3sdk_build EXCLUDE_FROM_ALL)

# ---------------------------------------------------------------------------
# Plugin sources
# ---------------------------------------------------------------------------
set(PLUGIN_SOURCES
    src/entry.cpp
    src/processor.cpp
    src/processor.h
    src/controller.cpp
    src/controller.h
    src/editor.cpp
    src/editor.h
    src/parameters.h
    src/version.h
)
# Note: vstguieditor.cpp is already compiled inside vstgui_support

# Platform entry point — provides bundleEntry/bundleExit (macOS),
# DllMain (Windows), or ModuleEntry/ModuleExit (Linux).
if(APPLE)
    list(APPEND PLUGIN_SOURCES ${VST3_SDK_ROOT}/public.sdk/source/main/macmain.cpp)
elseif(WIN32)
    list(APPEND PLUGIN_SOURCES ${VST3_SDK_ROOT}/public.sdk/source/main/dllmain.cpp)
else()
    list(APPEND PLUGIN_SOURCES ${VST3_SDK_ROOT}/public.sdk/source/main/linuxmain.cpp)
endif()

# ---------------------------------------------------------------------------
# Create the VST3 plugin target using the SDK's helper macro.
# smtg_add_vst3plugin is now defined because add_subdirectory ran the SDK.
# ---------------------------------------------------------------------------
smtg_add_vst3plugin(AegisReverb ${PLUGIN_SOURCES})

target_include_directories(AegisReverb PRIVATE
    src
    ${VST3_SDK_ROOT}
)

target_link_libraries(AegisReverb PRIVATE
    sdk            # Steinberg VST3 SDK — defined by the SDK's own CMakeLists
    base
    pluginterfaces
    vstgui_support # VSTGUI for the custom editor UI
)

# ---------------------------------------------------------------------------
# Bundle metadata — required for macOS to treat this as a valid plugin bundle
# and for hosts like Ableton to recognize it.
# ---------------------------------------------------------------------------
set_target_properties(AegisReverb PROPERTIES
    BUNDLE                      TRUE
    BUNDLE_EXTENSION            vst3
    MACOSX_BUNDLE_BUNDLE_NAME          "AegisReverb"
    MACOSX_BUNDLE_BUNDLE_VERSION       "1.0.0"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "1.0.0"
    MACOSX_BUNDLE_GUI_IDENTIFIER       "com.aegisaudio.aegisreverb"
    MACOSX_BUNDLE_COPYRIGHT            "Copyright 2026 AegisAudio"
)

# ---------------------------------------------------------------------------
# Platform-specific settings
# ---------------------------------------------------------------------------
if(UNIX AND NOT APPLE)
    target_link_libraries(AegisReverb PRIVATE pthread)
endif()

# ---------------------------------------------------------------------------
# macOS: re-sign after build so Info.plist is bound to the signature.
# The initial adhoc sign from smtg_add_vst3plugin runs before Info.plist is
# fully written, leaving it unbound — which causes Ableton and other hosts
# to reject the plugin. This post-build step fixes that.
# ---------------------------------------------------------------------------
if(APPLE)
    add_custom_command(TARGET AegisReverb POST_BUILD
        COMMENT "Re-signing bundle with Info.plist bound..."
        COMMAND codesign --force --deep --sign -
            "$<TARGET_BUNDLE_DIR:AegisReverb>"
    )
endif()
