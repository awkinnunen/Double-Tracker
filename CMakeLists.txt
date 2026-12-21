# SPDX-License-Identifier: GPL-3.0-only
cmake_minimum_required(VERSION 3.22)
project(DoubleTracker VERSION 0.2.1 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
execute_process(COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tools/prepare.py" COMMAND_ERROR_IS_FATAL ANY)
if(MSVC)
    add_compile_definitions(NOMINMAX _USE_MATH_DEFINES _CRT_SECURE_NO_WARNINGS)
    add_compile_options(/bigobj /utf-8 /EHsc)
else()
    add_compile_options(-ffp-contract=off)
endif()
set(formats VST3)
if(APPLE)
    list(APPEND formats AU)
    execute_process(COMMAND "${Python3_EXECUTABLE}" tools/mac.py WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" COMMAND_ERROR_IS_FATAL ANY)
elseif(UNIX)
    list(APPEND formats LV2)
endif()
if(DEFINED LOCAL_JUCE)
    include("${LOCAL_JUCE}")
else()
    add_subdirectory(vendor/JUCE EXCLUDE_FROM_ALL)
endif()
juce_add_binary_data(Artwork SOURCES desktop/mark.png)
juce_add_plugin(DoubleTracker
    COMPANY_NAME "awkinnunen" COMPANY_WEBSITE "https://awkinnunen.github.io/audio-plugins/"
    BUNDLE_ID "io.github.awkinnunen.doubletracker"
    PLUGIN_MANUFACTURER_CODE Awki PLUGIN_CODE DbTk
    FORMATS ${formats} PRODUCT_NAME "Double Tracker"
    LV2URI "urn:plugarikehitys:double-tracker-desktop"
    VST3_CATEGORIES Fx Spatial AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(DoubleTracker PRIVATE desktop/Processor.cpp dwarf/plugin.cpp
    src/double_tracker.cpp src/stereo_field.cpp src/output_stage.cpp)
target_include_directories(DoubleTracker PRIVATE src dwarf dwarf/include dwarf/build)
target_compile_definitions(DoubleTracker PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0
    TRACKER_DESKTOP=1)
target_link_libraries(DoubleTracker PRIVATE juce::juce_audio_processors Artwork)
