cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
project(WorshipBoard VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # no extra installs on friends' PCs

if(DEFINED JUCE_DIR_LOCAL)
  add_subdirectory(${JUCE_DIR_LOCAL} JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.12 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

set(FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND FORMATS AU)
endif()

juce_add_plugin(WorshipBoard
  PRODUCT_NAME "Worship Board"
  COMPANY_NAME "Worship Board"
  BUNDLE_ID com.worshipboard.plugin
  PLUGIN_MANUFACTURER_CODE Wshp
  PLUGIN_CODE Wbrd
  FORMATS ${FORMATS}
  AU_MAIN_TYPE kAudioUnitType_Effect
  VST3_CATEGORIES Fx
  MICROPHONE_PERMISSION_ENABLED TRUE
  MICROPHONE_PERMISSION_TEXT "Worship Board needs audio input to hear your guitar.")

target_sources(WorshipBoard PRIVATE Source/Processor.cpp Source/Editor.cpp)
target_compile_definitions(WorshipBoard PUBLIC JUCE_WEB_BROWSER=0 JUCE_ASIO=1 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(WorshipBoard PRIVATE juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Windows low-latency driver support (optional): -DASIO_SDK_DIR=path/to/asiosdk
if(WIN32 AND DEFINED ASIO_SDK_DIR)
  target_compile_definitions(WorshipBoard PUBLIC JUCE_ASIO=1)
  target_include_directories(WorshipBoard PRIVATE "${ASIO_SDK_DIR}/common")
endif()

option(BUILD_TESTS "Build offline test" OFF)
if(BUILD_TESTS)
  add_executable(BoardTest Tests/test.cpp)
  target_link_libraries(BoardTest PRIVATE WorshipBoard)
  target_include_directories(BoardTest PRIVATE Source $<TARGET_PROPERTY:WorshipBoard,INCLUDE_DIRECTORIES>)
  target_compile_definitions(BoardTest PRIVATE $<TARGET_PROPERTY:WorshipBoard,COMPILE_DEFINITIONS>)
endif()
