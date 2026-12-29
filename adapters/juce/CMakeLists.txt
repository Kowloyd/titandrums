# VST3, AU and Standalone through JUCE. The DSP comes from titan::core only.
# JUCE is found in this order: TITAN_JUCE_PATH, otherwise it is downloaded.
set(TITAN_JUCE_PATH "" CACHE PATH "Existing JUCE 8 checkout (empty: download)")
set(TITAN_JUCE_TAG "8.0.12" CACHE STRING "JUCE version to download")
option(TITAN_LINUX_MINIMAL_X11 "Linux: build without the ALSA, Xrandr, Xinerama and Xcursor headers (no Standalone)" OFF)

if(TITAN_JUCE_PATH)
  add_subdirectory(${TITAN_JUCE_PATH} ${CMAKE_BINARY_DIR}/JUCE EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG ${TITAN_JUCE_TAG} GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

set(formats VST3)
if(NOT TITAN_LINUX_MINIMAL_X11)
  list(APPEND formats Standalone)
endif()
if(APPLE)
  list(APPEND formats AU)
endif()

juce_add_plugin(TitanDrums
  PRODUCT_NAME "TITAN DRUMS"
  COMPANY_NAME "Titan Audio"
  BUNDLE_ID com.titanaudio.titandrums
  PLUGIN_MANUFACTURER_CODE Ttan
  PLUGIN_CODE Tdrm
  FORMATS ${formats}
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  VST3_CATEGORIES Instrument Drum Synth
  AU_MAIN_TYPE kAudioUnitType_MusicDevice
  COPY_PLUGIN_AFTER_BUILD FALSE)

set(gui ${CMAKE_SOURCE_DIR}/gui)
target_sources(TitanDrums PRIVATE PluginProcessor.cpp PluginEditor.cpp
  ${gui}/Themes/TitanLook.cpp ${gui}/Components/ValueBar.cpp ${gui}/Components/PatternModel.cpp ${gui}/Components/StepGrid.cpp
  ${gui}/Components/ParameterControl.cpp ${gui}/Components/SoundView.cpp
  ${gui}/Pages/MainPage.cpp ${gui}/Pages/EnginePage.cpp ${gui}/Pages/SequencerPage.cpp ${gui}/Pages/PresetsPage.cpp)
target_include_directories(TitanDrums PRIVATE ${CMAKE_SOURCE_DIR}/gui)
target_compile_definitions(TitanDrums PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0)
if(TITAN_LINUX_MINIMAL_X11)
  target_compile_definitions(TitanDrums PUBLIC JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_ALSA=0)
endif()
target_link_libraries(TitanDrums
  PRIVATE titan::core juce::juce_audio_utils
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

option(TITAN_BUILD_PLUGIN_TESTS "Build a small VST3 host that checks the finished plugin" OFF)
if(TITAN_BUILD_PLUGIN_TESTS)
  juce_add_console_app(titan_plugin_host_test)
  target_sources(titan_plugin_host_test PRIVATE tests/HostTest.cpp)
  target_compile_definitions(titan_plugin_host_test PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  if(TITAN_LINUX_MINIMAL_X11)
    target_compile_definitions(titan_plugin_host_test PRIVATE JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
  endif()
  target_link_libraries(titan_plugin_host_test PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)

  # Uses the plugin classes directly to draw the editor into a picture.
  add_executable(titan_editor_test tests/EditorTest.cpp)
  target_include_directories(titan_editor_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} $<TARGET_PROPERTY:TitanDrums,INCLUDE_DIRECTORIES>)
  target_compile_definitions(titan_editor_test PRIVATE $<TARGET_PROPERTY:TitanDrums,COMPILE_DEFINITIONS>)
  target_link_libraries(titan_editor_test PRIVATE TitanDrums titan::core)
endif()
