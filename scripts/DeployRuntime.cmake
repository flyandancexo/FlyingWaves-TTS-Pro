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

if(POLICY CMP0207)
  cmake_policy(SET CMP0207 NEW)
endif()

if(NOT DEFINED APP_DIR OR APP_DIR STREQUAL "")
  message(FATAL_ERROR "APP_DIR was not provided")
endif()
if(NOT DEFINED UCRT_BIN OR UCRT_BIN STREQUAL "")
  message(FATAL_ERROR "UCRT_BIN was not provided")
endif()
if(NOT DEFINED OBJDUMP OR OBJDUMP STREQUAL "")
  message(FATAL_ERROR "OBJDUMP was not provided")
endif()

get_filename_component(APP_DIR "${APP_DIR}" ABSOLUTE)
get_filename_component(UCRT_BIN "${UCRT_BIN}" ABSOLUTE)
get_filename_component(OBJDUMP "${OBJDUMP}" ABSOLUTE)
file(TO_CMAKE_PATH "$ENV{SystemRoot}" WINDOWS_ROOT)
set(APP_EXE "${APP_DIR}/FlyingWavesTTSPro.exe")
set(ESPEAK_EXE "${APP_DIR}/espeak-ng.exe")
set(FFMPEG_EXE "${APP_DIR}/ffmpeg.exe")

if(NOT EXISTS "${APP_EXE}")
  message(FATAL_ERROR "Executable not found: ${APP_EXE}")
endif()
if(NOT EXISTS "${OBJDUMP}")
  message(FATAL_ERROR "objdump not found: ${OBJDUMP}")
endif()

set(CMAKE_GET_RUNTIME_DEPENDENCIES_PLATFORM "windows+pe")
set(CMAKE_GET_RUNTIME_DEPENDENCIES_TOOL "objdump")
set(CMAKE_GET_RUNTIME_DEPENDENCIES_COMMAND "${OBJDUMP}")

set(RUNTIME_EXECUTABLES "${APP_EXE}")
if(EXISTS "${ESPEAK_EXE}")
  list(APPEND RUNTIME_EXECUTABLES "${ESPEAK_EXE}")
endif()
if(EXISTS "${FFMPEG_EXE}")
  list(APPEND RUNTIME_EXECUTABLES "${FFMPEG_EXE}")
endif()

set(TOTAL_COPIED 0)
set(PASS 1)
set(MAX_PASSES 4)

while(PASS LESS_EQUAL MAX_PASSES)
  file(GLOB ROOT_DLLS LIST_DIRECTORIES FALSE "${APP_DIR}/*.dll")
  file(GLOB_RECURSE ALL_DLLS LIST_DIRECTORIES FALSE "${APP_DIR}/*.dll")
  set(MODULE_DLLS ${ALL_DLLS})
  foreach(root_dll IN LISTS ROOT_DLLS)
    list(REMOVE_ITEM MODULE_DLLS "${root_dll}")
  endforeach()

  unset(RESOLVED)
  unset(UNRESOLVED)
  unset(CONFLICTS_FILENAMES)

  file(GET_RUNTIME_DEPENDENCIES
    EXECUTABLES ${RUNTIME_EXECUTABLES}
    LIBRARIES ${ROOT_DLLS}
    MODULES ${MODULE_DLLS}
    DIRECTORIES "${APP_DIR}" "${UCRT_BIN}"
    PRE_EXCLUDE_REGEXES
      "^api-ms-win-.*"
      "^ext-ms-win-.*"
    POST_EXCLUDE_REGEXES
      "^${WINDOWS_ROOT}/.*"
    RESOLVED_DEPENDENCIES_VAR RESOLVED
    UNRESOLVED_DEPENDENCIES_VAR UNRESOLVED
    CONFLICTING_DEPENDENCIES_PREFIX CONFLICTS
  )

  if(CONFLICTS_FILENAMES)
    message(STATUS "Runtime dependency name conflicts detected:")
    foreach(name IN LISTS CONFLICTS_FILENAMES)
      message(STATUS "  ${name}")
    endforeach()
  endif()

  set(COPIED_THIS_PASS 0)
  foreach(dep IN LISTS RESOLVED)
    file(TO_CMAKE_PATH "${dep}" dep_norm)
    file(TO_CMAKE_PATH "${UCRT_BIN}" ucrt_norm)
    string(FIND "${dep_norm}" "${ucrt_norm}/" in_ucrt)
    if(in_ucrt EQUAL 0)
      get_filename_component(name "${dep}" NAME)
      set(dest "${APP_DIR}/${name}")
      if(NOT EXISTS "${dest}")
        message(STATUS "Copying runtime dependency: ${name}")
        file(COPY_FILE "${dep}" "${dest}" ONLY_IF_DIFFERENT)
        math(EXPR COPIED_THIS_PASS "${COPIED_THIS_PASS} + 1")
        math(EXPR TOTAL_COPIED "${TOTAL_COPIED} + 1")
      endif()
    endif()
  endforeach()

  set(REAL_UNRESOLVED)
  foreach(dep IN LISTS UNRESOLVED)
    string(TOLOWER "${dep}" dep_lower)
    if(dep_lower MATCHES "^api-ms-win-" OR dep_lower MATCHES "^ext-ms-win-")
      continue()
    endif()
    list(APPEND REAL_UNRESOLVED "${dep}")
  endforeach()

  if(COPIED_THIS_PASS GREATER 0)
    message(STATUS "Runtime deployment pass ${PASS}: copied ${COPIED_THIS_PASS} DLL(s); rescanning.")
    math(EXPR PASS "${PASS} + 1")
    continue()
  endif()

  if(REAL_UNRESOLVED)
    message(STATUS "Runtime DLLs that could not be found or copied:")
    foreach(dep IN LISTS REAL_UNRESOLVED)
      message(STATUS "  ${dep}")
    endforeach()
    message(FATAL_ERROR "Runtime deployment could not resolve the DLLs listed above.")
  endif()

  message(STATUS "Runtime deployment complete. Copied ${TOTAL_COPIED} DLL(s).")
  break()
endwhile()

if(PASS GREATER MAX_PASSES)
  message(FATAL_ERROR "Runtime deployment did not converge after ${MAX_PASSES} passes.")
endif()
