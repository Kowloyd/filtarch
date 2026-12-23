cmake_minimum_required(VERSION 3.22)
project(FilterArchitect VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Staticki runtime: Windows korisniku ne treba Visual C++ Redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(FA_BUILD_PLUGIN "Izgradi JUCE plugin" ON)
option(FA_BUILD_TESTS "Izgradi testove" ON)
option(FA_MINIMAL_LINUX "Linux bez Xrandr/Xinerama/Xcursor/ALSA zaglavlja (samo VST3)" OFF)
set(FA_JUCE_PATH "" CACHE PATH "Lokalni JUCE; ako je prazno, preuzima se fiksirana verzija")

enable_testing()

# DSP jezgro ne zavisi od JUCE-a.
add_library(fa_dsp INTERFACE)
target_include_directories(fa_dsp INTERFACE Source)

if(FA_BUILD_TESTS)
  add_executable(DspTests Tests/DspTests.cpp)
  target_link_libraries(DspTests PRIVATE fa_dsp)
  add_test(NAME DspTests COMMAND DspTests)
  add_executable(ModulationTests Tests/ModulationTests.cpp)
  target_link_libraries(ModulationTests PRIVATE fa_dsp)
  add_test(NAME ModulationTests COMMAND ModulationTests)
  add_executable(SequencerTests Tests/SequencerTests.cpp)
  target_link_libraries(SequencerTests PRIVATE fa_dsp)
  add_test(NAME SequencerTests COMMAND SequencerTests)
  add_executable(FeedbackTests Tests/FeedbackTests.cpp)
  target_link_libraries(FeedbackTests PRIVATE fa_dsp)
  add_test(NAME FeedbackTests COMMAND FeedbackTests)
  add_executable(SpectralTests Tests/SpectralTests.cpp)
  target_link_libraries(SpectralTests PRIVATE fa_dsp)
  add_test(NAME SpectralTests COMMAND SpectralTests)
  add_executable(StereoGenerativeTests Tests/StereoGenerativeTests.cpp)
  target_link_libraries(StereoGenerativeTests PRIVATE fa_dsp)
  add_test(NAME StereoGenerativeTests COMMAND StereoGenerativeTests)
endif()

if(NOT FA_BUILD_PLUGIN)
  return()
endif()

if(FA_JUCE_PATH)
  add_subdirectory("${FA_JUCE_PATH}" JUCE EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 29396c22c93392d6738e021b83196283d6e4d850)   # 8.0.12
  FetchContent_MakeAvailable(JUCE)
endif()

set(FA_FORMATS VST3)
if(NOT FA_MINIMAL_LINUX)
  list(APPEND FA_FORMATS Standalone)
endif()
if(APPLE)
  list(APPEND FA_FORMATS AU)
endif()

# Kodovi ispod identifikuju plugin u hostu. Ne mijenjati nakon prvog izdanja.
juce_add_plugin(FilterArchitect
  COMPANY_NAME "Filter Architect"
  BUNDLE_ID com.filterarchitect.plugin
  PLUGIN_MANUFACTURER_CODE FaDv
  PLUGIN_CODE FlAr
  FORMATS ${FA_FORMATS}
  PRODUCT_NAME "Filter Architect"
  VST3_CATEGORIES Fx Filter
  AU_MAIN_TYPE kAudioUnitType_Effect
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(FilterArchitect PRIVATE
  Source/PluginProcessor.cpp
  Source/PluginEditor.cpp
  Source/SequencerPage.cpp
  Source/DrivePage.cpp
  Source/SpectralPage.cpp
  Source/MotionPage.cpp
  Source/Parameters/Parameters.cpp
  Source/UI/HardwareLookAndFeel.cpp
  Source/UI/ResponseDisplay.cpp
  Source/UI/LfoDisplay.cpp
  Source/UI/SequencerView.cpp
  Source/UI/TransferDisplay.cpp
  Source/UI/SpectrumDisplay.cpp
  Source/Presets/SequenceState.cpp
  Source/Presets/Randomizer.cpp
  Source/Presets/PresetManager.cpp
  Source/Presets/FactoryPresets.cpp
  Source/PresetBar.cpp)

target_compile_definitions(FilterArchitect PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0)
if(FA_MINIMAL_LINUX)
  target_compile_definitions(FilterArchitect PUBLIC
    JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_ALSA=0 JUCE_JACK=0)
endif()

# Podrazumijevani slucaj u switch-u je namjeran.
add_library(fa_warnings INTERFACE)
if(NOT MSVC)
  target_compile_options(fa_warnings INTERFACE -Wno-switch-enum)
endif()

target_link_libraries(FilterArchitect
  PRIVATE fa_dsp juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags fa_warnings)

if(FA_BUILD_TESTS)
  # Alati koji direktno koriste kod plugina: provjera procesora i slika interfejsa.
  foreach(tool ProcessorTest EditorSnapshot PresetTool)
    juce_add_console_app(${tool} PRODUCT_NAME "${tool}")
    target_sources(${tool} PRIVATE Tests/${tool}.cpp)
    target_include_directories(${tool} PRIVATE $<TARGET_PROPERTY:FilterArchitect,INCLUDE_DIRECTORIES>)
    target_compile_definitions(${tool} PRIVATE $<TARGET_PROPERTY:FilterArchitect,COMPILE_DEFINITIONS>)
    target_link_libraries(${tool} PRIVATE FilterArchitect)
  endforeach()
  set_target_properties(EditorSnapshot PresetTool PROPERTIES EXCLUDE_FROM_ALL ON)
  add_test(NAME ProcessorTest COMMAND ProcessorTest)

  # Ucitava izgradjeni .vst3 kao pravi host.
  juce_add_console_app(HostTest PRODUCT_NAME "HostTest")
  target_sources(HostTest PRIVATE Tests/HostTest.cpp)
  target_compile_definitions(HostTest PRIVATE
    JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    $<$<BOOL:${FA_MINIMAL_LINUX}>:JUCE_USE_XRANDR=0>
    $<$<BOOL:${FA_MINIMAL_LINUX}>:JUCE_USE_XINERAMA=0>
    $<$<BOOL:${FA_MINIMAL_LINUX}>:JUCE_USE_XCURSOR=0>)
  target_link_libraries(HostTest PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
  add_dependencies(HostTest FilterArchitect_VST3)
  add_test(NAME HostTest COMMAND HostTest
    "$<GENEX_EVAL:$<TARGET_PROPERTY:FilterArchitect_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>")
endif()
