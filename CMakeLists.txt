# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Nola Drift
cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
endif()
project(GravedriftPlugin VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# the synth: the firmware as plain C (tools/make_engine.sh). No signal handlers, no guard pages: a guest in someone's DAW
add_library(engine STATIC engine/gravedrift_engine.c engine/wasm-rt/wasm-rt-impl.c engine/wasm-rt/wasm-rt-mem-impl.c source/Engine.cpp source/Engine.h)
target_include_directories(engine PUBLIC engine engine/wasm-rt source)
target_compile_definitions(engine PUBLIC WASM_RT_USE_MMAP=0)
if(NOT MSVC)
    target_compile_options(engine PRIVATE $<$<COMPILE_LANGUAGE:C>:-w -O2>)
    if(NOT APPLE)
        target_link_libraries(engine PUBLIC m)
    endif()
else()
    target_compile_options(engine PRIVATE $<$<COMPILE_LANGUAGE:C>:/W0>)
endif()

enable_testing()
find_package(Threads REQUIRED)
add_executable(engine_test tests/engine_test.cpp)
target_link_libraries(engine_test PRIVATE engine Threads::Threads)
add_test(NAME engine COMMAND engine_test)

if(JUCE_DIR_LOCAL)
    add_subdirectory(${JUCE_DIR_LOCAL} juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE GIT_TAG 8.0.18-security GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(formats VST3 Standalone)
if(APPLE)
    list(PREPEND formats AU)
endif()
juce_add_plugin(Gravedrift
    PRODUCT_NAME "GRAVEDRIFT"
    COMPANY_NAME "Nola Drift"
    COMPANY_WEBSITE "https://noladrift.com"
    BUNDLE_ID com.noladrift.gravedrift
    PLUGIN_MANUFACTURER_CODE Nola
    PLUGIN_CODE Grvd
    DESCRIPTION "Play with Nola's machine"
    FORMATS ${formats}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Synth
    ICON_BIG assets/icon.png
    MICROPHONE_PERMISSION_ENABLED FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)
juce_add_binary_data(GravedriftAssets SOURCES assets/panel.png assets/Inter-SemiBold-subset.otf)
target_sources(Gravedrift PRIVATE source/Processor.cpp source/Processor.h source/Editor.cpp source/Editor.h)
target_compile_definitions(Gravedrift PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_REPORT_APP_USAGE=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:Gravedrift,JUCE_PRODUCT_NAME>" JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:Gravedrift,JUCE_VERSION>")
target_link_libraries(Gravedrift PRIVATE engine GravedriftAssets juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)


# the plugin itself, driven as a host would (and a picture of it): processor_test [PICTURE.png]
juce_add_console_app(processor_test PRODUCT_NAME processor_test)
target_sources(processor_test PRIVATE tests/processor_test.cpp source/Processor.cpp source/Editor.cpp)
target_compile_definitions(processor_test PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_REPORT_APP_USAGE=0)
target_link_libraries(processor_test PRIVATE engine GravedriftAssets juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
add_test(NAME plugin COMMAND processor_test)
