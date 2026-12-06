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

#set (TestsToRun
#exp_byte_tests.c
#cli_options_tests.c
#cli_option_parser_tests.c
#constants_tests.c
#dir_tests.c
#graph_tests.c
#lexer_tests.c
#number_conversion_tests.c
#parse_tests.c
#path_tests.c
#resource_tests.c
#string_interner_tests.c
#string_tests.c
#symbol_table_tests.c
#type_interner_tests.c
#)

#create_test_sourcelist(Tests exp_tests.c ${TestsToRun})

#add_executable (tests ${Tests})
#target_include_directories(tests PUBLIC 
#  ${EXP_INCLUDE_DIR}
#  ${EXPT_INCLUDE_DIR}
#  ${EXPRT_INCLUDE_DIR}
#)
#target_compile_options(tests PUBLIC ${EXP_COMPILE_OPTIONS})
#target_link_options(tests PUBLIC ${EXP_LINK_OPTIONS})
#target_link_libraries(tests PUBLIC exp_common expt exprt m)

#foreach (test ${TestsToRun})
#  get_filename_component (TestName ${test} NAME_WE)
#  add_test (NAME ${TestName} COMMAND tests ${TestName})
#endforeach()

set(EXENAME tests)
set(TESTS_SOURCES 
  ${EXP_TESTS_SOURCE_DIR}/bitset.c
)

add_executable(${EXENAME})
target_include_directories(${EXENAME} PRIVATE 
  ${EXPT_INCLUDE_DIR}
)
target_compile_options(${EXENAME} PRIVATE ${EXP_COMPILE_OPTIONS})
target_link_options(${EXENAME} PRIVATE ${EXP_LINK_OPTIONS})
target_link_libraries(${EXENAME} PRIVATE exp_common expt m)

add_test(NAME /bitset/set_and_clear COMMAND ${EXENAME} /bitset/set_and_clear)
