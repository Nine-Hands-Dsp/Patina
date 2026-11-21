# Outil hors plugin : compile le processeur + la fenetre de PATINA sous Linux et exporte des captures PNG (controle, notice)
#   cmake -B build-render -S tools/render -DJUCE_DIR=/chemin/vers/JUCE && cmake --build build-render -j2
#   build-render/PatinaRender_artefacts/PatinaRender <dossier de sortie>
cmake_minimum_required(VERSION 3.22)
project(PatinaRender VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
add_subdirectory(${JUCE_DIR} JUCE)
set(W ${CMAKE_CURRENT_SOURCE_DIR}/../..)
set(A background.jpg knob_small_shadow.png knob_small_cap.png knob_small_marker.png knob_small_highlight.png
      knob_big_shadow.png knob_big_cap.png knob_big_marker.png knob_big_highlight.png
      Poppins-Regular.ttf Poppins-Medium.ttf Poppins-Bold.ttf)
list(TRANSFORM A PREPEND ${W}/)
juce_add_binary_data(PatinaAssets SOURCES ${A})
juce_add_console_app(PatinaRender PRODUCT_NAME "PatinaRender")
target_sources(PatinaRender PRIVATE main.cpp ${W}/PluginProcessor.cpp ${W}/PluginEditor.cpp ${W}/WindowMinSize.cpp)
target_include_directories(PatinaRender PRIVATE ${W})
target_compile_definitions(PatinaRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_ALSA=0 JUCE_JACK=0
  JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XSHM=0 JucePlugin_Name="Patina" JucePlugin_Build_VST3=0
  JucePlugin_VersionString="1.0.0" JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(PatinaRender PRIVATE PatinaAssets juce::juce_audio_utils juce::juce_recommended_config_flags)
