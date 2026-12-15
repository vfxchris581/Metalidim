# Metalidim VST3 plugin + standalone application (one JUCE project, one shared engine).
# Enable with -DMETALIDIM_BUILD_APP=ON.
include(FetchContent)

set(METALIDIM_JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (leave empty to download JUCE 8.0.4)")
if(METALIDIM_JUCE_DIR)
  add_subdirectory(${METALIDIM_JUCE_DIR} ${CMAKE_BINARY_DIR}/juce)
else()
  FetchContent_Declare(juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(juce)
endif()

set(METALIDIM_FORMATS VST3 Standalone CACHE STRING "Plugin formats to build")

juce_add_plugin(Metalidim
  PRODUCT_NAME "Metalidim"
  COMPANY_NAME "Metalidim"
  COMPANY_WEBSITE "https://github.com/vfxchris581/Metalidim"
  BUNDLE_ID "com.metalidim.metalidim"
  PLUGIN_MANUFACTURER_CODE Mtld
  PLUGIN_CODE Mtdm
  VERSION ${PROJECT_VERSION}
  FORMATS ${METALIDIM_FORMATS}
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT TRUE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS TRUE
  COPY_PLUGIN_AFTER_BUILD FALSE
  VST3_CATEGORIES Instrument Drum Generator
  MICROPHONE_PERMISSION_ENABLED FALSE)

target_sources(Metalidim PRIVATE
  src/PluginProcessor.cpp
  src/PluginEditor.cpp
  src/AppState.cpp
  src/Theme.cpp
  src/ControlPanel.cpp
  src/Timeline.cpp
  src/SectionInspector.cpp
  src/DrumGrid.cpp
  src/MappingEditor.cpp
  src/ExportBar.cpp
  src/DrumSynth.cpp
  src/KitPlayer.cpp
  src/KitEditor.cpp
  src/Playback.cpp
  src/DrumMixer.cpp
  src/MixerView.cpp)

target_compile_definitions(Metalidim PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0
  JUCE_USE_FLAC=1
  JUCE_USE_OGGVORBIS=0
  JUCE_MODAL_LOOPS_PERMITTED=1)

juce_add_binary_data(MetalidimArt NAMESPACE MetalidimArt HEADER_NAME BinaryData.h SOURCES resources/background.jpg)
set_target_properties(MetalidimArt PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_link_libraries(Metalidim
  PRIVATE
    MetalidimArt
    metalidim_engine
    juce::juce_audio_utils
    juce::juce_gui_extra
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# Headless plugin integration tests (same processor/editor classes as the VST3 and standalone).
if(METALIDIM_BUILD_TESTS)
  add_executable(MetalidimPluginTests)
  target_sources(MetalidimPluginTests PRIVATE tests/PluginTests.cpp)
  # Link against the plugin's shared code (which already contains the compiled JUCE modules).
  target_compile_definitions(MetalidimPluginTests PRIVATE $<TARGET_PROPERTY:Metalidim,INTERFACE_COMPILE_DEFINITIONS>
                             JUCE_MODAL_LOOPS_PERMITTED=1)
  target_include_directories(MetalidimPluginTests PRIVATE $<TARGET_PROPERTY:Metalidim,INCLUDE_DIRECTORIES>)
  target_link_libraries(MetalidimPluginTests PRIVATE Metalidim metalidim_engine juce::juce_recommended_config_flags)
  add_test(NAME plugin COMMAND MetalidimPluginTests ${CMAKE_BINARY_DIR}/metalidim_ui.png)
endif()
