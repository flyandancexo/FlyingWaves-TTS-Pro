# ============================================================================
#  FLYINGWAVES TTS PRO
#  Flyandance JZ @ 2026
#  Copyright (C) 2026 Flyandance JZ
#  ----------------------------------------------------------------------------
#  This file is part of FlyingWaves TTS Pro.
#  Licensed under the GNU General Public License v3.0 or later.
#  SPDX-License-Identifier: GPL-3.0-or-later
#  Full license: licenses/GPL-3.0.txt
# ============================================================================

cmake_minimum_required(VERSION 3.24)

project(FlyingWavesTTSPro VERSION 3.2.20 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

if(WIN32)
  enable_language(RC)
endif()

find_package(Qt6 6.11 REQUIRED COMPONENTS Widgets Concurrent)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LAME REQUIRED IMPORTED_TARGET lame)

set(KOKORO_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(KOKORO_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(KOKORO_STATIC ON CACHE BOOL "" FORCE)
set(KOKORO_VULKAN ON CACHE BOOL "" FORCE)
set(GGML_VULKAN ON CACHE BOOL "" FORCE)
set(KOKORO_METAL OFF CACHE BOOL "" FORCE)
set(KOKORO_CUDA OFF CACHE BOOL "" FORCE)

add_subdirectory(deps/kokoro.cpp EXCLUDE_FROM_ALL)

file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/resources/ui/FlyingWaves.ico" FLYINGWAVES_ICON_PATH)
configure_file(
  resources/ui/FlyingWaves.rc.in
  "${CMAKE_CURRENT_BINARY_DIR}/FlyingWaves.rc"
  @ONLY
)

add_executable(FlyingWavesTTSPro WIN32
  src/main.cpp
  src/MainWindow.h
  src/MainWindow.cpp
  src/WaveformWidget.h
  src/WaveformWidget.cpp
  src/MicrophoneRecorder.h
  src/MicrophoneRecorder.cpp
  src/Mp3Encoder.h
  src/Mp3Encoder.cpp
  src/AudioExporter.h
  src/AudioExporter.cpp
  src/IpaConverter.h
  src/IpaConverter.cpp
  src/RuntimeLog.h
  src/RuntimeLog.cpp
  src/TtsSynthesis.h
  src/TtsSynthesis.cpp
  "${CMAKE_CURRENT_BINARY_DIR}/FlyingWaves.rc"
)

set_target_properties(FlyingWavesTTSPro PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/app"
)

target_link_libraries(FlyingWavesTTSPro PRIVATE
  Qt6::Widgets
  Qt6::Concurrent
  kokoro::kokoro
  PkgConfig::LAME
  winmm
  dbghelp
)

if(MINGW)
  target_compile_options(FlyingWavesTTSPro PRIVATE -Wall -Wextra -Wpedantic)
endif()
