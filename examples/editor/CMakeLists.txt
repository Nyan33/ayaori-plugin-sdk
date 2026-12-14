# SPDX-License-Identifier: GPL-3.0-only
cmake_minimum_required(VERSION 3.20)
project(ToneLampExample LANGUAGES C CXX)
if(NOT TARGET Ayaori::SDK)
  find_package(AyaoriSDK 2.1 REQUIRED CONFIG)
endif()
ayaori_add_plugin(ToneLamp ID org.ayaori.tonelamp VENDOR Ayaori VERSION 1.0.0
  ROLE instrument MIDI SOURCES ToneLamp.c)
# The editor exercise is statically linked and never placed in the package.
add_executable(editor_contract Controller.c Exercise.cpp)
target_link_libraries(editor_contract PRIVATE Ayaori::SDK)
target_compile_features(editor_contract PRIVATE c_std_11 cxx_std_20)
