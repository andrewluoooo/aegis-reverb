cmake_minimum_required(VERSION 3.25)
project(AegisReverb VERSION 1.0.0)

# Generate compile_commands.json for clang-tidy (see scripts/lint.sh).
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
    enable_language(OBJCXX)
endif()

set(VST3_SDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/vst3sdk" CACHE PATH "Path to the Steinberg VST3 SDK")
if(NOT EXISTS "${VST3_SDK_ROOT}/CMakeLists.txt")
    message(FATAL_ERROR "VST3 SDK not found at '${VST3_SDK_ROOT}'. Clone it with: git clone --recursive https://github.com/steinbergmedia/vst3sdk.git vst3sdk")
endif()

set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES  OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VST3_HOSTING_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VSTGUI_SUPPORT        ON  CACHE BOOL "" FORCE)

if(APPLE AND NOT DEFINED ENV{XCODE_VERSION})
    execute_process(COMMAND xcodebuild -version RESULT_VARIABLE _xcode_result OUTPUT_QUIET ERROR_QUIET)
    if(NOT _xcode_result EQUAL 0)
        set(ENV{XCODE_VERSION} "16.0")
        set(XCODE_VERSION "16.0")
    endif()
endif()

add_subdirectory(${VST3_SDK_ROOT} vst3sdk_build EXCLUDE_FROM_ALL)

if(NOT MSVC)
    target_compile_options(vstgui PRIVATE -Wno-deprecated-declarations)
endif()

set(PLUGIN_SOURCES
    src/entry.cpp
    src/processor.cpp
    src/controller.cpp
    src/editor.cpp
)

if(APPLE)
    list(APPEND PLUGIN_SOURCES ${VST3_SDK_ROOT}/public.sdk/source/main/macmain.cpp)
elseif(WIN32)
    list(APPEND PLUGIN_SOURCES ${VST3_SDK_ROOT}/public.sdk/source/main/dllmain.cpp)
else()
    list(APPEND PLUGIN_SOURCES ${VST3_SDK_ROOT}/public.sdk/source/main/linuxmain.cpp)
endif()

smtg_add_vst3plugin(AegisReverb ${PLUGIN_SOURCES})
set_target_properties(AegisReverb PROPERTIES CXX_STANDARD 23)
target_include_directories(AegisReverb PRIVATE src ${VST3_SDK_ROOT})
target_link_libraries(AegisReverb PRIVATE sdk base pluginterfaces vstgui_support)

if(UNIX AND NOT APPLE)
    target_link_libraries(AegisReverb PRIVATE pthread)
endif()

set_target_properties(AegisReverb PROPERTIES
    BUNDLE                      TRUE
    BUNDLE_EXTENSION            vst3
    MACOSX_BUNDLE_BUNDLE_NAME          "AegisReverb"
    MACOSX_BUNDLE_BUNDLE_VERSION       "1.0.0"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "1.0.0"
    MACOSX_BUNDLE_GUI_IDENTIFIER       "com.aegisaudio.aegisreverb"
    MACOSX_BUNDLE_COPYRIGHT            "Copyright 2026 AegisAudio"
)

if(APPLE)
    add_custom_command(TARGET AegisReverb POST_BUILD
        COMMENT "Re-signing bundle with Info.plist bound..."
        COMMAND codesign --force --deep --sign - "$<TARGET_BUNDLE_DIR:AegisReverb>"
    )
endif()
