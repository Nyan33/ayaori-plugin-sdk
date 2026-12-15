# SPDX-License-Identifier: GPL-3.0-only
cmake_minimum_required(VERSION 3.20)
project(MediaEditorExample LANGUAGES C CXX)
if(NOT TARGET Ayaori::SDK)
  find_package(AyaoriSDK 2.2 REQUIRED CONFIG)
endif()
# Linked test double: no companion is discovered, loaded or distributed.
add_executable(media_editor_contract Panel.c Exercise.cpp)
target_compile_features(media_editor_contract PRIVATE c_std_11 cxx_std_20)
target_link_libraries(media_editor_contract PRIVATE Ayaori::SDK)
