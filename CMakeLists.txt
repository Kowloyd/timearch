cmake_minimum_required(VERSION 3.22)
project(TimeArch VERSION 0.1.0 LANGUAGES C CXX)
if(APPLE)
  enable_language(OBJC OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Static MSVC runtime: the plugin runs without the Visual C++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(TIMEARCH_BUILD_PLUGIN   "Build VST3 / AU / Standalone (needs JUCE)" ON)
option(TIMEARCH_BUILD_TESTS    "Build the test programs" ON)
option(TIMEARCH_COPY_PLUGIN    "Install the plugin into the user plug-in folder after building" OFF)
option(TIMEARCH_MINIMAL_LINUX  "Linux without ALSA/Xrandr/Xinerama/Xcursor headers (Standalone has no audio device)" OFF)
set(TIMEARCH_JUCE_DIR "" CACHE PATH "Existing JUCE checkout; empty = download JUCE 8.0.15")

# ---------------------------------------------------------------- DSP core: no JUCE, no platform code
file(GLOB TA_DSP CONFIGURE_DEPENDS Source/dsp/*.cpp Source/dsp/*.h)
add_library(timearch_dsp STATIC ${TA_DSP})
target_include_directories(timearch_dsp PUBLIC Source/dsp)
set_target_properties(timearch_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
  target_compile_options(timearch_dsp PRIVATE /W3 $<$<CONFIG:Release>:/O2>)
  target_compile_definitions(timearch_dsp PUBLIC _USE_MATH_DEFINES NOMINMAX)
else()
  target_compile_options(timearch_dsp PRIVATE -Wall -Wextra -Wno-misleading-indentation $<$<CONFIG:Release>:-O3>)
endif()

enable_testing()
if(TIMEARCH_BUILD_TESTS)
  add_executable(dsp_tests Tests/dsp_tests.cpp)
  target_link_libraries(dsp_tests PRIVATE timearch_dsp)
  foreach(t table decay density block freeze timeline robust params)
    add_test(NAME dsp_${t} COMMAND dsp_tests ${t})
  endforeach()
endif()

if(NOT TIMEARCH_BUILD_PLUGIN)
  return()
endif()

# ---------------------------------------------------------------- JUCE
if(TIMEARCH_JUCE_DIR)
  add_subdirectory(${TIMEARCH_JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

set(TA_FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND TA_FORMATS AU)
endif()

juce_add_plugin(TimeArch
  PRODUCT_NAME "TimeArch"
  COMPANY_NAME "TimeArch Audio"
  BUNDLE_ID "com.timearchaudio.timearch"
  PLUGIN_MANUFACTURER_CODE Tmar
  PLUGIN_CODE Tma1
  FORMATS ${TA_FORMATS}
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  # 'aufx' keeps the plugin in Logic's normal insert menu. Logic sends no MIDI to aufx; change to
  # kAudioUnitType_MusicEffect if MIDI-triggered timelines matter more than the insert slot.
  AU_MAIN_TYPE kAudioUnitType_Effect
  VST3_CATEGORIES Fx Reverb
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  MICROPHONE_PERMISSION_ENABLED TRUE
  MICROPHONE_PERMISSION_TEXT "TimeArch processes the selected audio input."
  COPY_PLUGIN_AFTER_BUILD ${TIMEARCH_COPY_PLUGIN})

file(GLOB TA_PLUG CONFIGURE_DEPENDS Source/plugin/*.cpp Source/plugin/*.h Source/gui/*.cpp Source/gui/*.h)
target_sources(TimeArch PRIVATE ${TA_PLUG})
target_include_directories(TimeArch PUBLIC Source/plugin Source/gui)
target_compile_definitions(TimeArch PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_REPORT_APP_USAGE=0
  JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_MODAL_LOOPS_PERMITTED=0)
if(TIMEARCH_MINIMAL_LINUX)
  target_compile_definitions(TimeArch PUBLIC JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
endif()
target_link_libraries(TimeArch
  PRIVATE juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_basics
  PUBLIC  timearch_dsp juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
if(NOT MSVC AND NOT TIMEARCH_MINIMAL_LINUX)
  target_link_libraries(TimeArch PUBLIC juce::juce_recommended_lto_flags)
endif()

if(TIMEARCH_BUILD_TESTS)
  juce_add_console_app(plugin_tests PRODUCT_NAME "plugin_tests")
  target_sources(plugin_tests PRIVATE Tests/plugin_tests.cpp ${TA_PLUG})
  target_include_directories(plugin_tests PRIVATE Source/plugin Source/gui)
  target_compile_definitions(plugin_tests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1
    JucePlugin_Name="TimeArch" JucePlugin_WantsMidiInput=1 TA_VST3_PATH="$<TARGET_FILE_DIR:TimeArch>/VST3/TimeArch.vst3"
    $<$<BOOL:${TIMEARCH_MINIMAL_LINUX}>:JUCE_ALSA=0> $<$<BOOL:${TIMEARCH_MINIMAL_LINUX}>:JUCE_JACK=0>
    $<$<BOOL:${TIMEARCH_MINIMAL_LINUX}>:JUCE_USE_XRANDR=0> $<$<BOOL:${TIMEARCH_MINIMAL_LINUX}>:JUCE_USE_XINERAMA=0> $<$<BOOL:${TIMEARCH_MINIMAL_LINUX}>:JUCE_USE_XCURSOR=0>)
  target_link_libraries(plugin_tests PRIVATE timearch_dsp juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_basics juce::juce_recommended_config_flags)
  add_dependencies(plugin_tests TimeArch_VST3)
  add_test(NAME plugin COMMAND plugin_tests)
endif()
