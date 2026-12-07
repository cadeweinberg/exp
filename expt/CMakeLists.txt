# Copyright (C) 2025 Cade Weinberg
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

set(LIBNAME expt)

set(EXPT_SOURCES
  ${EXPT_SOURCE_DIR}/expt/expt.c
  ${EXPT_SOURCE_DIR}/expt/munit.c
)

add_library(${LIBNAME})
target_sources(${LIBNAME} PRIVATE
  ${EXPT_SOURCES}
)
target_include_directories(${LIBNAME} PUBLIC
${EXPC_INCLUDE_DIR}
${EXPT_INCLUDE_DIR}
)
target_compile_definitions(expt PRIVATE
  EXP_EXECUTABLE_PATH="$<TARGET_FILE:exp>"
)
target_compile_options(${LIBNAME} PRIVATE ${EXP_COMPILE_OPTIONS})
target_link_options(${LIBNAME} PRIVATE ${EXP_LINK_OPTIONS})
target_link_libraries(${LIBNAME} PRIVATE expc)

