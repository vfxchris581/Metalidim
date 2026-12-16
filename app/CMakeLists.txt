# Metalidim: the VST3 plugin (drum generator) and the desktop application (drum generator +
# studio: recording, mixing, VST3 hosting). One shared engine and UI code base.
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

set(METALIDIM_FORMATS VST3 CACHE STRING "Plugin formats to build (the desktop app is the Studio target)")
set(METALIDIM_ASIO_SDK "" CACHE PATH "Windows: path to the Steinberg ASIO SDK (enables ASIO in the desktop app)")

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

set(METALIDIM_UI_SOURCES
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
target_sources(Metalidim PRIVATE ${METALIDIM_UI_SOURCES})

target_compile_definitions(Metalidim PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0
  JUCE_USE_FLAC=1
  JUCE_USE_OGGVORBIS=0
  JUCE_MODAL_LOOPS_PERMITTED=1
  METALIDIM_VERSION="${PROJECT_VERSION}")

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

# ---------------------------------------------------------------------------------------------
# Desktop application: Metalidim (drum generator + studio). Hosts VST3 instruments and effects,
# records audio and MIDI, mixes and exports. Tests run inside the app: Metalidim --self-test.
juce_add_gui_app(MetalidimStudio
  PRODUCT_NAME "Metalidim"
  COMPANY_NAME "Metalidim"
  COMPANY_WEBSITE "https://github.com/vfxchris581/Metalidim"
  BUNDLE_ID "com.metalidim.studio"
  VERSION ${PROJECT_VERSION}
  ICON_BIG resources/icon.png
  DOCUMENT_EXTENSIONS mdaw
  MICROPHONE_PERMISSION_ENABLED TRUE
  MICROPHONE_PERMISSION_TEXT "Metalidim records audio from your audio interface."
  HARDENED_RUNTIME_ENABLED TRUE
  HARDENED_RUNTIME_OPTIONS com.apple.security.device.audio-input com.apple.security.cs.disable-library-validation com.apple.security.cs.allow-unsigned-executable-memory
  NEEDS_CURL FALSE
  NEEDS_WEB_BROWSER FALSE)

target_sources(MetalidimStudio PRIVATE
  ${METALIDIM_UI_SOURCES}
  daw/Main.cpp
  daw/SelfTest.cpp
  daw/DawEngine.cpp
  daw/Session.cpp
  daw/PluginHost.cpp
  daw/BuiltinInstruments.cpp
  daw/ArrangeView.cpp
  daw/PianoRoll.cpp
  daw/MixerPanel.cpp
  daw/MainComponent.cpp
  daw/StudioTools.cpp)

target_compile_definitions(MetalidimStudio PRIVATE
  JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:MetalidimStudio,JUCE_PRODUCT_NAME>"
  JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:MetalidimStudio,JUCE_VERSION>"
  METALIDIM_VERSION="${PROJECT_VERSION}"
  JUCE_PLUGINHOST_VST3=1
  JUCE_PLUGINHOST_AU=0
  JUCE_PLUGINHOST_LV2=0
  JUCE_PLUGINHOST_LADSPA=0
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_DISPLAY_SPLASH_SCREEN=0
  JUCE_USE_FLAC=1
  JUCE_USE_OGGVORBIS=1
  JUCE_USE_MP3AUDIOFORMAT=1
  JUCE_WASAPI=1
  JUCE_DIRECTSOUND=1
  JUCE_MODAL_LOOPS_PERMITTED=1)

if(WIN32 AND METALIDIM_ASIO_SDK)
  target_compile_definitions(MetalidimStudio PRIVATE JUCE_ASIO=1)
  target_include_directories(MetalidimStudio PRIVATE "${METALIDIM_ASIO_SDK}/common")
  message(STATUS "Metalidim: ASIO enabled (${METALIDIM_ASIO_SDK})")
endif()

target_link_libraries(MetalidimStudio PRIVATE
  MetalidimArt
  metalidim_engine
  juce::juce_audio_utils
  juce::juce_audio_processors
  juce::juce_audio_formats
  juce::juce_gui_extra
  juce::juce_recommended_config_flags
  juce::juce_recommended_lto_flags
  juce::juce_recommended_warning_flags)

if(METALIDIM_BUILD_TESTS)
  # Engine, recording, project, export, hosting (loads the freshly built VST3) and screenshots.
  get_target_property(_vst3_file Metalidim_VST3 JUCE_PLUGIN_ARTEFACT_FILE)
  set(_crash_args "")
  if(NOT APPLE)
    # A plug-in that crashes when loaded: the out-of-process scanner must survive it.
    add_library(metalidim_crash_vst3 MODULE tests/CrashPlugin.cpp)
    set_target_properties(metalidim_crash_vst3 PROPERTIES PREFIX "" OUTPUT_NAME "Crash")
    if(WIN32)
      set(_crash_dir "${CMAKE_BINARY_DIR}/Crash.vst3/Contents/x86_64-win")
      set(_crash_name "Crash.vst3")
    else()
      set(_crash_dir "${CMAKE_BINARY_DIR}/Crash.vst3/Contents/${CMAKE_SYSTEM_PROCESSOR}-linux")
      set(_crash_name "Crash.so")
    endif()
    add_custom_command(TARGET metalidim_crash_vst3 POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E make_directory "${_crash_dir}"
      COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:metalidim_crash_vst3>" "${_crash_dir}/${_crash_name}")
    add_dependencies(MetalidimStudio metalidim_crash_vst3)
    set(_crash_args --crash-plugin "${CMAKE_BINARY_DIR}/Crash.vst3")
  endif()
  add_test(NAME studio COMMAND MetalidimStudio --self-test "${_vst3_file}" ${_crash_args} --screenshots "${CMAKE_BINARY_DIR}/screenshots")
endif()
