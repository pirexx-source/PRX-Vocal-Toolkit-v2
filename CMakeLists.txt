cmake_minimum_required(VERSION 3.22)
project(PRXVocalToolkit VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
if(MSVC)
  add_compile_options(/utf-8)
endif()
if(EXISTS "${CMAKE_SOURCE_DIR}/JUCE/CMakeLists.txt")
  add_subdirectory(JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

set(PRX_FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND PRX_FORMATS AU)
endif()

juce_add_plugin(PRX
  PRODUCT_NAME "PRX Vocal Toolkit"
  COMPANY_NAME "PRX"
  PLUGIN_MANUFACTURER_CODE Prxa
  PLUGIN_CODE Pvtk
  FORMATS ${PRX_FORMATS}
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  VST3_CATEGORIES Fx Vocals
  MICROPHONE_PERMISSION_ENABLED TRUE)

juce_add_binary_data(PRXAssets SOURCES Assets/logo_prx.png)
set_target_properties(PRXAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)
target_sources(PRX PRIVATE Source/PluginProcessor.cpp Source/ui/Editor.cpp)
target_link_libraries(PRX PRIVATE PRXAssets)
target_compile_definitions(PRX PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(PRX PRIVATE juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

option(PRX_TESTS "Compilar pruebas" ON)
if(PRX_TESTS)
  juce_add_console_app(PRXTests)
  target_sources(PRXTests PRIVATE Tests/Tests.cpp)
  target_link_libraries(PRXTests PRIVATE PRX juce::juce_recommended_config_flags)
  target_include_directories(PRXTests PRIVATE $<TARGET_PROPERTY:PRX,INCLUDE_DIRECTORIES>)
  target_compile_definitions(PRXTests PRIVATE $<TARGET_PROPERTY:PRX,COMPILE_DEFINITIONS>)
endif()
