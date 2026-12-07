# Copyright (C) 2026 Cade Weinberg
# 
# This file is part of exp.
# 
# exp is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
# 
# exp is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
# 
# You should have received a copy of the GNU General Public License
# along with exp.  If not, see <https://www.gnu.org/licenses/>.
cmake_minimum_required(VERSION 3.20)

if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
  set(EXP_HOST_SYSTEM_LINUX true)
  execute_process(
    COMMAND uname -m
    OUTPUT_VARIABLE HOST_CPU
    OUTPUT_STRIP_TRAILING_WHITESPACE
  )
else()
  set(EXP_HOST_SYSTEM_LINUX false)
  message(FATAL_ERROR "Unsupported Host System: ${CMAKE_HOST_SYSTEM_NAME}")
endif()

if(HOST_CPU STREQUAL "x86_64")
  set(EXP_HOST_CPU_x64 true)
else()
  set(EXP_HOST_CPU_x64 false)
  message(FATAL_ERROR "Unsupported Host CPU: ${HOST_CPU}")
endif()

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

project(EXP 
  LANGUAGES C ASM 
  VERSION 0.2.0 
  DESCRIPTION "A research programming language."
)

set(EXP_BASE_DIR    ${PROJECT_SOURCE_DIR})
# exp is the target executable
set(EXP_DIR         ${EXP_BASE_DIR}/exp)
set(EXP_INCLUDE_DIR ${EXP_DIR}/include)
set(EXP_SOURCE_DIR  ${EXP_DIR}/source)

# expc is the common library holding the implementation details
set(EXPC_DIR         ${EXP_BASE_DIR}/expc)
set(EXPC_INCLUDE_DIR ${EXPC_DIR}/include)
set(EXPC_SOURCE_DIR  ${EXPC_DIR}/source)

# exprt is the runtime library required for built executables
set(EXPRT_DIR         ${EXP_BASE_DIR}/exprt)
set(EXPRT_INCLUDE_DIR ${EXPRT_DIR}/include)
set(EXPRT_SOURCE_DIR  ${EXPRT_DIR}/source)

# exps is the start shim library for running built executables
set(EXPS_DIR         ${EXP_BASE_DIR}/exps)
set(EXPS_INCLUDE_DIR ${EXPS_DIR}/include)
set(EXPS_SOURCE_DIR  ${EXPS_DIR}/source)

# expt is the testing support library
set(EXPT_DIR         ${EXP_BASE_DIR}/expt)
set(EXPT_INCLUDE_DIR ${EXPT_DIR}/include)
set(EXPT_SOURCE_DIR  ${EXPT_DIR}/source)

# tests holds all of the unit test code and fixtures
set(EXP_TESTS_DIR          ${EXP_BASE_DIR}/tests)
set(EXP_TESTS_INCLUDE_DIR  ${EXP_TESTS_DIR}/include)
set(EXP_TESTS_SOURCE_DIR   ${EXP_TESTS_DIR}/source)
set(EXP_TESTS_FIXTURES_DIR ${EXP_TESTS_DIR}/fixtures)

set(EXP_WARNINGS -Wall -Wdeprecated -Wextra -Wpedantic -Wconversion -Werror)
set(EXP_SANITIZERS -fsanitize=address,undefined,leak)
set(EXP_PROFILE -pg)
set(EXP_COVERAGE 
  -fprofile-arcs
  -ftest-coverage
  -fprofile-abs-path
)
set(EXP_O0 -O0)
set(EXP_O1 -O1)
set(EXP_O2 -O2)
set(EXP_O3 -O3)
set(EXP_DEBUG -g)
set(EXP_PIC -fPIC)

if (CMAKE_BUILD_TYPE STREQUAL "Sanitize")
  set(EXP_COMPILE_OPTIONS 
    ${EXP_WARNINGS}
    ${EXP_O0}
    ${EXP_DEBUG}
    ${EXP_PIC}
    ${EXP_SANITIZERS}
  )
  set(EXP_LINK_OPTIONS ${EXP_SANITIZERS})
elseif (CMAKE_BUILD_TYPE STREQUAL "Profile")
  set(EXP_COMPILE_OPTIONS 
    ${EXP_WARNINGS} 
    ${EXP_O0}
    ${EXP_DEBUG}
    ${EXP_PIC}
    ${EXP_PROFILE}
  )
  set(EXP_LINK_OPTIONS ${EXP_PROFILE})
elseif (CMAKE_BUILD_TYPE STREQUAL "Coverage")
  set(EXP_COMPILE_OPTIONS 
    ${EXP_WARNINGS} 
    ${EXP_O0}
    ${EXP_DEBUG}
    ${EXP_PIC}
    ${EXP_COVERAGE}
  )
  set(EXP_LINK_OPTIONS ${EXP_COVERAGE})
else() # Release, Debug, RelWithDebInfo, MinSizeRel
  set(EXP_COMPILE_OPTIONS 
    ${EXP_WARNINGS}
    ${EXP_PIC}
  )
  set(EXP_LINK_OPTIONS)
endif()

# NOTE: !!order matters here!!
# first add the rt (runtime) and s (start) libraries
# because c (common) library requires their location
add_subdirectory(${EXPRT_DIR})
add_subdirectory(${EXPS_DIR})

add_subdirectory(${EXPC_DIR})
add_subdirectory(${EXP_DIR})

# t (test) requires the location of the executable (exp)
add_subdirectory(${EXPT_DIR})


include(CTest)
add_subdirectory(${EXP_TESTS_DIR})


