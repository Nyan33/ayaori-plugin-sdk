# SPDX-License-Identifier: GPL-3.0-only
cmake_minimum_required(VERSION 3.20)
project(AyaoriSDK VERSION 2.2.0 LANGUAGES C CXX)
include(CMakePackageConfigHelpers)
include(CTest)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
  add_compile_options(/utf-8)
elseif(MINGW)
  add_link_options(-static)
endif()

set(h "${CMAKE_CURRENT_SOURCE_DIR}/include/ayaori")
add_library(ayaori_sdk INTERFACE)
add_library(Ayaori::SDK ALIAS ayaori_sdk)
target_include_directories(ayaori_sdk INTERFACE "${h}")
include(cmake/Plugin.cmake)
include(cmake/Editor.cmake)
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/AyaoriSDKConfigVersion.cmake"
  VERSION "${PROJECT_VERSION}" COMPATIBILITY SameMajorVersion)
install(FILES "${h}/ayeditor.h" "${h}/ay_editor_export.h" "${h}/plugin_data.hpp"
        "${h}/aypreset.hpp" "${h}/ay_sha256.hpp"
        "${h}/ay_editor_bank_v1.h" "${h}/aycheck_editor_bank_v1.h"
        "${h}/ay_editor_state_v1.h" "${h}/aycheck_editor_state_v1.h"
        "${h}/ay_editor_media_v1.h" "${h}/aycheck_editor_media_v1.h" DESTINATION include/ayaori)
install(FILES "${h}/ayplug.h" "${h}/ayplug_v2.h" "${h}/aycheck_v2.h" "${h}/aystate_v2.h"
        DESTINATION include/ayaori)
install(FILES cmake/AyaoriSDKConfig.cmake cmake/Plugin.cmake cmake/PackV2.cmake cmake/Editor.cmake cmake/PackEditor.cmake
  "${CMAKE_CURRENT_BINARY_DIR}/AyaoriSDKConfigVersion.cmake" DESTINATION lib/cmake/AyaoriSDK)
install(FILES LICENSE CONTRACT.md PRESETS.md DESTINATION share/AyaoriSDK)
add_library(ayaori_catalog STATIC catalog.cpp)
target_include_directories(ayaori_catalog PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
if(BUILD_TESTING)
  add_executable(contract tests/layout.c tests/layout.cpp)
  target_link_libraries(contract PRIVATE Ayaori::SDK)
  add_test(NAME sdk_abi COMMAND contract)
  add_executable(media_checks tests/media_checks.c)
  target_link_libraries(media_checks PRIVATE Ayaori::SDK)
  add_test(NAME sdk_media_checks COMMAND media_checks)
  add_executable(index_test tests/catalog.cpp)
  target_link_libraries(index_test PRIVATE ayaori_catalog)
  add_test(NAME sdk_catalog COMMAND index_test "${CMAKE_CURRENT_SOURCE_DIR}/fixtures" "${CMAKE_CURRENT_BINARY_DIR}/scratch")
endif()
option(AY_BUILD_EXAMPLES "Build the trusted source examples" ON)
if(AY_BUILD_EXAMPLES)
  add_subdirectory(examples)
  add_subdirectory(examples/editor)
  add_subdirectory(examples/media)
  add_subdirectory(examples/state)
  add_subdirectory(examples/effect)
  if(BUILD_TESTING)
    add_test(NAME sdk_editor_contract COMMAND editor_contract)
    add_test(NAME sdk_media_editor COMMAND media_editor_contract)
    add_test(NAME sdk_state_editor COMMAND state_editor_contract)
  endif()
endif()
install(DIRECTORY examples DESTINATION share/AyaoriSDK FILES_MATCHING PATTERN "*.c" PATTERN "*.cpp" PATTERN "CMakeLists.txt" PATTERN "README.md")

find_package(Threads REQUIRED)
add_library(ayaori_host STATIC host.cpp media.cpp)
target_link_libraries(ayaori_host PUBLIC ayaori_catalog Ayaori::SDK PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
function(ay_sdk_test test)
  add_executable(${test}_test tests/${test}.cpp)
  target_link_libraries(${test}_test PRIVATE ayaori_host)
  add_dependencies(${test}_test Reed_bundle Trim_bundle)
  add_test(NAME sdk_${test} COMMAND ${test}_test
      "$<TARGET_GENEX_EVAL:Reed,$<TARGET_PROPERTY:Reed,AYAORI_PACKAGE>>"
      "$<TARGET_GENEX_EVAL:Trim,$<TARGET_PROPERTY:Trim,AYAORI_PACKAGE>>"
      "${CMAKE_CURRENT_BINARY_DIR}/scratch")
endfunction()
if(BUILD_TESTING AND AY_BUILD_EXAMPLES)
  ay_sdk_test(trust)
  ay_sdk_test(audio)
  ay_sdk_test(realtime)
  ay_sdk_test(state)
  ay_sdk_test(presets)
  if(CMAKE_CXX_FLAGS MATCHES "sanitize")
    target_compile_definitions(realtime_test PRIVATE AY_NO_INTERPOSE=1)
  endif()
endif()
if(BUILD_TESTING)
  ayaori_add_plugin(Bank ID org.ayaori.bank VENDOR Ayaori VERSION 1.0.0 ROLE instrument SOURCES tests/bank.c)
  foreach(test media editor_bank)
    add_executable(${test}_test tests/${test}.cpp)
    target_link_libraries(${test}_test PRIVATE ayaori_host)
    add_dependencies(${test}_test Bank_bundle)
    add_test(NAME sdk_${test} COMMAND ${test}_test "$<TARGET_GENEX_EVAL:Bank,$<TARGET_PROPERTY:Bank,AYAORI_PACKAGE>>"
             "${CMAKE_CURRENT_BINARY_DIR}/scratch")
  endforeach()
endif()
add_executable(ayplug main.cpp)
target_link_libraries(ayplug PRIVATE ayaori_host)
install(TARGETS ayplug RUNTIME DESTINATION bin)
if(BUILD_TESTING AND AY_BUILD_EXAMPLES)
  add_executable(extensions_test tests/extensions.cpp)
  target_link_libraries(extensions_test PRIVATE ayaori_host)
  add_dependencies(extensions_test ToneLamp_bundle Trim_bundle Bank_bundle)
  add_test(NAME sdk_extensions COMMAND extensions_test
    "$<TARGET_GENEX_EVAL:ToneLamp,$<TARGET_PROPERTY:ToneLamp,AYAORI_PACKAGE>>"
    "$<TARGET_GENEX_EVAL:Trim,$<TARGET_PROPERTY:Trim,AYAORI_PACKAGE>>"
    "$<TARGET_GENEX_EVAL:Bank,$<TARGET_PROPERTY:Bank,AYAORI_PACKAGE>>")
  add_test(NAME sdk_portable COMMAND "${CMAKE_COMMAND}"
    "-Dexe=$<TARGET_FILE:ayplug>"
    "-Dsynth=$<TARGET_GENEX_EVAL:Reed,$<TARGET_PROPERTY:Reed,AYAORI_PACKAGE>>"
    "-Dfx=$<TARGET_GENEX_EVAL:Trim,$<TARGET_PROPERTY:Trim,AYAORI_PACKAGE>>"
    "-Dscratch=${CMAKE_CURRENT_BINARY_DIR}/scratch" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/portable.cmake")
  add_test(NAME sdk_effect_cli COMMAND "${CMAKE_COMMAND}"
    "-Dexe=$<TARGET_FILE:ayplug>"
    "-Dsynth=$<TARGET_GENEX_EVAL:Reed,$<TARGET_PROPERTY:Reed,AYAORI_PACKAGE>>"
    "-Dfx=$<TARGET_GENEX_EVAL:Trim,$<TARGET_PROPERTY:Trim,AYAORI_PACKAGE>>"
    "-Dgate=$<TARGET_GENEX_EVAL:PulseGate,$<TARGET_PROPERTY:PulseGate,AYAORI_PACKAGE>>"
    "-Dscratch=${CMAKE_CURRENT_BINARY_DIR}/scratch" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/effect.cmake")
  add_test(NAME sdk_pack_editor COMMAND "${CMAKE_COMMAND}"
    "-Dscratch=${CMAKE_CURRENT_BINARY_DIR}/scratch" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/pack_editor.cmake")
  add_test(NAME sdk_cli COMMAND "${CMAKE_COMMAND}"
    "-Dexe=$<TARGET_FILE:ayplug>"
    "-Dsynth=$<TARGET_GENEX_EVAL:Reed,$<TARGET_PROPERTY:Reed,AYAORI_PACKAGE>>"
    "-Dfx=$<TARGET_GENEX_EVAL:Trim,$<TARGET_PROPERTY:Trim,AYAORI_PACKAGE>>"
    "-Dbank=$<TARGET_GENEX_EVAL:Bank,$<TARGET_PROPERTY:Bank,AYAORI_PACKAGE>>"
    "-Dscratch=${CMAKE_CURRENT_BINARY_DIR}/scratch" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli.cmake")
endif()
