cmake_minimum_required(VERSION 3.22)

# macOS : binaire universel (Apple Silicon + Intel), a fixer AVANT project()
if(APPLE)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "" FORCE)
endif()

project(Hitchord VERSION 1.2.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")     # pas de redistribuable Visual C++ a installer

# JUCE 8.0.15 : dossier local (JUCE/ ou -DJUCE_DIR=...), sinon archive telechargee
set(JUCE_DIR "" CACHE PATH "Copie locale de JUCE (optionnel)")
if(JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
  add_subdirectory(${JUCE_DIR} JUCE)
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
  add_subdirectory(JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE URL https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.15.zip DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

file(GLOB HITCHORD_ASSETS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/plugin/*.jpg" "${CMAKE_CURRENT_SOURCE_DIR}/assets/plugin/*.svg" "${CMAKE_CURRENT_SOURCE_DIR}/assets/plugin/*.ttf" "${CMAKE_CURRENT_SOURCE_DIR}/assets/samples/*.ogg" "${CMAKE_CURRENT_SOURCE_DIR}/assets/samples/samples.txt")
juce_add_binary_data(HitchordAssets SOURCES ${HITCHORD_ASSETS})
set_target_properties(HitchordAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

juce_add_plugin(Hitchord
  COMPANY_NAME "NINE HANDS | DSP"
  PLUGIN_MANUFACTURER_CODE Wiga
  PLUGIN_CODE NhHc
  BUNDLE_ID com.ninehandsdsp.hitchord
  FORMATS VST3
  VST3_CATEGORIES Instrument Synth
  PRODUCT_NAME "Hitchord"
  VERSION ${PROJECT_VERSION}
  DESCRIPTION "Chord synthesizer"
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT TRUE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Hitchord PRIVATE PluginProcessor.cpp PluginEditor.cpp)
if(APPLE)
  target_sources(Hitchord PRIVATE WindowMinSize.mm)
  target_link_libraries(Hitchord PRIVATE "-framework Cocoa")
else()
  target_sources(Hitchord PRIVATE WindowMinSize.cpp)
endif()
if(WIN32)
  target_link_libraries(Hitchord PRIVATE comctl32 user32)
endif()
if(MSVC)
  target_compile_options(Hitchord PRIVATE /utf-8)
endif()
target_include_directories(Hitchord PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(Hitchord PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(Hitchord PRIVATE HitchordAssets juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)
