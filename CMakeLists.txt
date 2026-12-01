cmake_minimum_required(VERSION 3.22)
project(RicochetFill VERSION 0.1 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED YES)
include(FetchContent)
set(RICOCHET_JUCE_PATH "" CACHE PATH "Optional JUCE checkout")
set(RICOCHET_CLAP_PATH "" CACHE PATH "Optional clap-juce-extensions checkout with submodules")
option(RICOCHET_BUILD_CLAP "Build the CLAP plug-in" ON)
set(FUN_BILLIARDS_RELEASE_REPOSITORY "jerryuhoo/fun-billiards" CACHE STRING "Public GitHub release repository (owner/name)")
if(FUN_BILLIARDS_RELEASE_REPOSITORY AND NOT FUN_BILLIARDS_RELEASE_REPOSITORY MATCHES "^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$")
  message(FATAL_ERROR "FUN_BILLIARDS_RELEASE_REPOSITORY must be in owner/name format")
endif()
set(fun_billiards_use_curl 0)
if(FUN_BILLIARDS_RELEASE_REPOSITORY AND (CMAKE_SYSTEM_NAME STREQUAL "Linux" OR CMAKE_SYSTEM_NAME MATCHES ".*BSD"))
  set(fun_billiards_use_curl 1)
endif()
if(RICOCHET_JUCE_PATH)
  add_subdirectory("${RICOCHET_JUCE_PATH}" "${CMAKE_BINARY_DIR}/juce")
else()
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.3 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()
set(formats Standalone VST3)
if(APPLE)
  list(APPEND formats AU)
endif()
juce_add_plugin(RicochetFill COMPANY_NAME "Blue Wings Music"
    BUNDLE_ID "audio.ricochetlab.ricochetfill" PLUGIN_MANUFACTURER_CODE RcLb PLUGIN_CODE RcFl
    FORMATS ${formats} PRODUCT_NAME "Fun Billiards"
    NEEDS_CURL ${fun_billiards_use_curl}
    IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(RicochetFill PRIVATE Source/Plugin.cpp Source/Editor.cpp Source/SampleAssets.cpp Source/UpdateCheck.cpp)
target_compile_definitions(RicochetFill
    PRIVATE FUN_BILLIARDS_RELEASE_REPOSITORY="${FUN_BILLIARDS_RELEASE_REPOSITORY}"
    PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=${fun_billiards_use_curl} JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_USE_MP3AUDIOFORMAT=1)
juce_add_binary_data(FunBilliardsBrand HEADER_NAME FunBilliardsBrand.h NAMESPACE FunBilliardsBrand
    SOURCES Assets/blue-wings.svg)
target_link_libraries(RicochetFill PRIVATE juce::juce_audio_utils FunBilliardsBrand)
if(RICOCHET_BUILD_CLAP)
  if(RICOCHET_CLAP_PATH)
    add_subdirectory("${RICOCHET_CLAP_PATH}" "${CMAKE_BINARY_DIR}/clap-juce-extensions" EXCLUDE_FROM_ALL)
  else()
    # This revision includes the JUCE 9 compatibility fixes.
    FetchContent_Declare(clap_juce_extensions
      GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
      GIT_TAG 3837f4a6ed2ab0ba46aba69ae5b7041c7c64ce74
      GIT_SUBMODULES_RECURSE TRUE)
    FetchContent_MakeAvailable(clap_juce_extensions)
  endif()
  clap_juce_extensions_plugin(TARGET RicochetFill
    CLAP_ID "audio.ricochetlab.ricochetfill"
    CLAP_FEATURES instrument synthesizer)
endif()
if(APPLE)
  # Seal the complete bundles, including the VST3 manifest and CLAP resources.
  foreach(format IN ITEMS AU VST3 CLAP Standalone)
    if(TARGET RicochetFill_${format})
      add_custom_command(TARGET RicochetFill_${format} POST_BUILD
        COMMAND /usr/bin/codesign --force --sign - --timestamp=none
          "$<TARGET_BUNDLE_DIR:RicochetFill_${format}>"
        COMMAND /usr/bin/codesign --verify --deep --strict
          "$<TARGET_BUNDLE_DIR:RicochetFill_${format}>"
        VERBATIM)
    endif()
  endforeach()
endif()
include(CTest)
if(BUILD_TESTING)
  add_executable(ricochet_engine_tests Tests/EngineTests.cpp)
  add_test(NAME engine COMMAND ricochet_engine_tests)
  add_executable(ricochet_selective_dice_tests Tests/SelectiveDiceTests.cpp)
  add_executable(ricochet_capture_start_tests Tests/CaptureStartTests.cpp)
  add_test(NAME selective_dice COMMAND ricochet_selective_dice_tests)
  add_test(NAME capture_start COMMAND ricochet_capture_start_tests)
  add_executable(ricochet_club_tests Tests/ClubGameTests.cpp)
  add_test(NAME club_game COMMAND ricochet_club_tests)
  add_executable(ricochet_drum_tests Tests/DrumBankTests.cpp)
  add_test(NAME drum_bank COMMAND ricochet_drum_tests)
endif()
option(RICOCHET_INTEGRATION_TESTS "Build the JUCE processor smoke test" OFF)
if(RICOCHET_INTEGRATION_TESTS)
  add_executable(ricochet_smoke Tests/ProcessorSmoke.cpp)
  target_include_directories(ricochet_smoke PRIVATE $<TARGET_PROPERTY:RicochetFill,INCLUDE_DIRECTORIES>)
  target_compile_definitions(ricochet_smoke PRIVATE $<TARGET_PROPERTY:RicochetFill,COMPILE_DEFINITIONS>)
  target_link_libraries(ricochet_smoke PRIVATE RicochetFill)
  if(BUILD_TESTING)
    add_test(NAME processor_editor COMMAND ricochet_smoke --ctest)
    set_tests_properties(processor_editor PROPERTIES LABELS integration TIMEOUT 420)
  endif()
endif()
