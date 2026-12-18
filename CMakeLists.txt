cmake_minimum_required(VERSION 3.22)

# macOS : un seul binaire universel (Apple Silicon + Intel)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")

project(Patina VERSION 1.0.1 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Compilation locale avec un JUCE deja present :  cmake -B build -DJUCE_DIR=/chemin/vers/JUCE
if(DEFINED JUCE_DIR)
  add_subdirectory(${JUCE_DIR} juce)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.15
    GIT_SHALLOW    ON)
  FetchContent_MakeAvailable(JUCE)
endif()

# visuel (tools/make_art.py), calques des potards (tools/make_knobs.py) et police Poppins integres au plugin
set(PATINA_ASSETS
  background.jpg
  knob_small_shadow.png knob_small_cap.png knob_small_marker.png knob_small_highlight.png
  knob_big_shadow.png knob_big_cap.png knob_big_marker.png knob_big_highlight.png
  Poppins-Regular.ttf Poppins-Medium.ttf Poppins-Bold.ttf)
juce_add_binary_data(PatinaAssets SOURCES ${PATINA_ASSETS})
set_target_properties(PatinaAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

juce_add_plugin(Patina
  VERSION                    ${PROJECT_VERSION}
  COMPANY_NAME               "NINE HANDS | DSP"
  PLUGIN_MANUFACTURER_CODE   Wiga
  PLUGIN_CODE                Ptna
  FORMATS                    VST3
  VST3_CATEGORIES            Fx Distortion
  BUNDLE_ID                  com.ninehands.patina
  IS_SYNTH                   FALSE
  NEEDS_MIDI_INPUT           TRUE
  NEEDS_MIDI_OUTPUT          FALSE
  IS_MIDI_EFFECT             FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  PRODUCT_NAME               "Patina"
  COPY_PLUGIN_AFTER_BUILD    FALSE)

target_sources(Patina PRIVATE
  PluginProcessor.cpp
  PluginEditor.cpp)

# verrou de taille de la fenetre du DAW (jamais sous 60 %, jamais au-dela de 150 %)
if(APPLE)
  target_sources(Patina PRIVATE WindowMinSize.mm)
  target_link_libraries(Patina PRIVATE "-framework Cocoa")
else()
  target_sources(Patina PRIVATE WindowMinSize.cpp)
endif()
if(WIN32)
  target_link_libraries(Patina PRIVATE comctl32 user32)
endif()
if(MSVC)
  target_compile_options(Patina PRIVATE /utf-8)
endif()

target_compile_definitions(Patina PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0
  JUCE_REPORT_APP_USAGE=0)

target_link_libraries(Patina
  PRIVATE
    PatinaAssets
    juce::juce_audio_utils
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)
