# Copyright (C) 2024 Cade Weinberg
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

set(EXENAME tests)
set(EXP_TESTS_SOURCES 
  ${EXP_TESTS_SOURCE_DIR}/tests/bitset.c
  ${EXP_TESTS_SOURCE_DIR}/tests/fixtures.c
  ${EXP_TESTS_SOURCE_DIR}/tests/main.c
)

add_executable(${EXENAME})
target_sources(${EXENAME} PRIVATE
  ${EXP_TESTS_SOURCES}
)
target_include_directories(${EXENAME} PRIVATE
  ${EXP_TESTS_INCLUDE_DIR}
  ${EXPT_INCLUDE_DIR}
)
target_compile_options(${EXENAME} PRIVATE ${EXP_COMPILE_OPTIONS})
target_link_options(${EXENAME} PRIVATE ${EXP_LINK_OPTIONS})
target_link_libraries(${EXENAME} PRIVATE expc expt m)

add_test(NAME /bitset/set_and_clear COMMAND ${EXENAME} /bitset/set_and_clear)

add_dependencies(tests exp)
