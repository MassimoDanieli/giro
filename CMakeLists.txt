cmake_minimum_required(VERSION 3.24)
project(Giro VERSION 0.2.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: use a local checkout if given (-DGIRO_JUCE_DIR=/path/to/JUCE), otherwise fetch 8.0.17-security from GitHub.
if(GIRO_JUCE_DIR)
  add_subdirectory(${GIRO_JUCE_DIR} juce)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.17-security GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

# Radice (NAM + IR bass rig), compiled in from its own repository at a fixed commit: only its
# sources are used, its CMake project is not. GIRO_NAM_COMMIT must match the one in Radice's CMakeLists.txt.
set(GIRO_RADICE_VERSION 0.5.3)
include(FetchContent)
FetchContent_Declare(radice GIT_REPOSITORY https://github.com/MassimoDanieli/radice.git
  GIT_TAG 7662142b4968ff7ec0f96f0f7a68ecbfe4c104a5 SOURCE_SUBDIR _giro_no_cmake)
set(GIRO_NAM_COMMIT 0b3d3c97b0859a3a8c92a8628c4dd89a25eb5842)
FetchContent_Declare(nam GIT_REPOSITORY https://github.com/sdatkinson/NeuralAmpModelerCore.git
  GIT_TAG ${GIRO_NAM_COMMIT} GIT_SUBMODULES Dependencies/eigen SOURCE_SUBDIR _giro_no_cmake)
FetchContent_MakeAvailable(radice nam)
file(GLOB NAM_SOURCES CONFIGURE_DEPENDS "${nam_SOURCE_DIR}/NAM/*.cpp" "${nam_SOURCE_DIR}/NAM/wavenet/*.cpp")
add_library(nam_core STATIC ${NAM_SOURCES})
target_compile_features(nam_core PUBLIC cxx_std_20)
target_include_directories(nam_core SYSTEM PUBLIC "${nam_SOURCE_DIR}" "${nam_SOURCE_DIR}/Dependencies/eigen" "${nam_SOURCE_DIR}/Dependencies/nlohmann")
target_compile_definitions(nam_core PUBLIC NAM_SAMPLE_FLOAT NAM_ENABLE_A2_FAST)
juce_add_binary_data(giro_radice_help HEADER_NAME LowlineHelpData.h NAMESPACE LowlineHelpData
  SOURCES "${radice_SOURCE_DIR}/docs/HELP_IT.md" "${radice_SOURCE_DIR}/docs/HELP_EN.md")

# The live bass input and the rig, compiled into each target that links it.
add_library(giro_live INTERFACE)
target_compile_features(giro_live INTERFACE cxx_std_20)
target_sources(giro_live INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/app/LiveBass.cpp"
  "${radice_SOURCE_DIR}/Source/Processor.cpp" "${radice_SOURCE_DIR}/Source/Editor.cpp" "${radice_SOURCE_DIR}/Source/Workbench.cpp")
target_include_directories(giro_live INTERFACE "${radice_SOURCE_DIR}/Source")
target_compile_definitions(giro_live INTERFACE JucePlugin_VersionString="${GIRO_RADICE_VERSION}")
# WHOLE_ARCHIVE: NAM architectures register themselves from static initialisers.
target_link_libraries(giro_live INTERFACE giro_radice_help "$<LINK_LIBRARY:WHOLE_ARCHIVE,nam_core>"
  juce::juce_audio_utils juce::juce_dsp juce::juce_cryptography)

set(GIRO_CORE core/theory.cpp core/chart.cpp core/midi.cpp core/patterns.cpp core/ireal.cpp)

# Impronta: analysis has no audio framework dependencies. Only the archive needs SQLite.
find_package(SQLite3 REQUIRED)
add_library(impronta STATIC impronta/Take.cpp impronta/Analysis.cpp impronta/History.cpp)
target_link_libraries(impronta PUBLIC SQLite::SQLite3)
add_executable(impronta_tests tests/test_impronta.cpp core/chart.cpp core/theory.cpp core/patterns.cpp)
target_link_libraries(impronta_tests PRIVATE impronta)

# --- tests (plain C++, no JUCE)
add_executable(giro_tests tests/test_core.cpp ${GIRO_CORE})
add_dependencies(giro_tests impronta_tests)
enable_testing()
add_test(NAME impronta COMMAND impronta_tests)
add_test(NAME core COMMAND giro_tests)
add_executable(giro_ireal_tests tests/test_ireal.cpp ${GIRO_CORE})
add_test(NAME ireal COMMAND giro_ireal_tests WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests)

# --- the app
juce_add_gui_app(Giro
  PRODUCT_NAME "Giro"
  COMPANY_NAME "Massimo Danieli"
  BUNDLE_ID com.massimodanieli.giro
  ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/app/icon.png"
  PLUGINHOST_AU TRUE
  MICROPHONE_PERMISSION_ENABLED TRUE
  MICROPHONE_PERMISSION_TEXT "Giro usa l'ingresso della scheda audio per Radice e, se premi Registra giro, per analizzare il basso con Impronta."
  DOCUMENT_EXTENSIONS "mid;midi")

target_sources(Giro PRIVATE
  app/Main.cpp app/MainComponent.cpp app/ImprontaPanel.cpp app/ChartComponent.cpp app/Engine.cpp app/Library.cpp
  ${GIRO_CORE})

target_compile_definitions(Giro PRIVATE
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
  JUCE_PLUGINHOST_AU=1 JUCE_PLUGINHOST_VST3=0 JUCE_PLUGINHOST_LADSPA=0
  JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:Giro,JUCE_PRODUCT_NAME>"
  JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:Giro,JUCE_VERSION>"
  JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Giro PRIVATE giro_live impronta
  juce::juce_gui_extra juce::juce_audio_utils juce::juce_audio_processors
  juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# --- engine test (offline render, no audio device)
juce_add_console_app(giro_engine_test PRODUCT_NAME "giro_engine_test")
target_sources(giro_engine_test PRIVATE tests/test_engine.cpp app/Engine.cpp ${GIRO_CORE})
target_compile_definitions(giro_engine_test PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_AU=1 JUCE_PLUGINHOST_VST3=0 JUCE_PLUGINHOST_LADSPA=0)
target_link_libraries(giro_engine_test PRIVATE juce::juce_audio_utils juce::juce_audio_processors juce::juce_recommended_config_flags)
add_test(NAME engine COMMAND giro_engine_test)

# --- live bass test: input -> Radice -> mix (offline, no audio device)
juce_add_console_app(giro_live_test PRODUCT_NAME "giro_live_test")
target_sources(giro_live_test PRIVATE tests/test_live.cpp app/ImprontaPanel.cpp
  core/theory.cpp core/chart.cpp core/patterns.cpp)
target_compile_definitions(giro_live_test PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(giro_live_test PRIVATE giro_live impronta juce::juce_recommended_config_flags)
add_test(NAME live COMMAND giro_live_test)
