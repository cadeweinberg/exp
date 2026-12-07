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

execute_process(
  COMMAND git rev-parse --short HEAD 
  OUTPUT_VARIABLE EXP_GIT_REVISION
  OUTPUT_STRIP_TRAILING_WHITESPACE
)

string(TIMESTAMP EXP_BUILD_TIME "%Y-%m-%d %H:%M:%S")

set(EXP_VERSION_STRING "")
string(APPEND EXP_VERSION_STRING 
"exp version ("
${EXP_VERSION_MAJOR}
"."
${EXP_VERSION_MINOR}
"."
${EXP_VERSION_PATCH}
") built at ("
${EXP_BUILD_TIME}
") git revision ("
${EXP_GIT_REVISION}
")"
)

configure_file(
  ${EXPC_INCLUDE_DIR}/support/config.h.in 
  ${EXPC_INCLUDE_DIR}/support/config.h
)

set(SOURCE_FILES 
  ${EXPC_SOURCE_DIR}/adt/graph.c

  ${EXPC_SOURCE_DIR}/analysis/infer_types.c
  ${EXPC_SOURCE_DIR}/analysis/infer_lifetimes.c
  
  ${EXPC_SOURCE_DIR}/codegen/GAS/directives.c
  ${EXPC_SOURCE_DIR}/codegen/IR/codegen.c
  ${EXPC_SOURCE_DIR}/codegen/IR/directives.c
  ${EXPC_SOURCE_DIR}/codegen/x86/codegen.c
  ${EXPC_SOURCE_DIR}/codegen/x86/emit.c
  ${EXPC_SOURCE_DIR}/codegen/x86/env/context.c
  ${EXPC_SOURCE_DIR}/codegen/x86/env/symbols.c
  ${EXPC_SOURCE_DIR}/codegen/x86/intrinsics/copy.c
  ${EXPC_SOURCE_DIR}/codegen/x86/intrinsics/get_element_address.c
  ${EXPC_SOURCE_DIR}/codegen/x86/intrinsics/load.c
  ${EXPC_SOURCE_DIR}/codegen/x86/instruction/add.c
  ${EXPC_SOURCE_DIR}/codegen/x86/instruction/call.c
  ${EXPC_SOURCE_DIR}/codegen/x86/instruction/div.c
  ${EXPC_SOURCE_DIR}/codegen/x86/instruction/dot.c
  ${EXPC_SOURCE_DIR}/codegen/x86/instruction/let.c
  ${EXPC_SOURCE_DIR}/codegen/x86/instruction/mod.c
  ${EXPC_SOURCE_DIR}/codegen/x86/instruction/mul.c
  ${EXPC_SOURCE_DIR}/codegen/x86/instruction/neg.c
  ${EXPC_SOURCE_DIR}/codegen/x86/instruction/ret.c
  ${EXPC_SOURCE_DIR}/codegen/x86/instruction/sub.c
  ${EXPC_SOURCE_DIR}/codegen/x86/imr/address.c
  ${EXPC_SOURCE_DIR}/codegen/x86/imr/allocation.c
  ${EXPC_SOURCE_DIR}/codegen/x86/imr/allocator.c
  ${EXPC_SOURCE_DIR}/codegen/x86/imr/bytecode.c
  ${EXPC_SOURCE_DIR}/codegen/x86/imr/function.c
  ${EXPC_SOURCE_DIR}/codegen/x86/imr/instruction.c
  ${EXPC_SOURCE_DIR}/codegen/x86/imr/location.c
  ${EXPC_SOURCE_DIR}/codegen/x86/imr/operand.c
  ${EXPC_SOURCE_DIR}/codegen/x86/imr/registers.c

  ${EXPC_SOURCE_DIR}/core/analyze.c
  ${EXPC_SOURCE_DIR}/core/assemble.c
  ${EXPC_SOURCE_DIR}/core/codegen.c
  ${EXPC_SOURCE_DIR}/core/compile.c
  ${EXPC_SOURCE_DIR}/core/evaluate.c
  ${EXPC_SOURCE_DIR}/core/link.c

  ${EXPC_SOURCE_DIR}/env/artifact.c
  ${EXPC_SOURCE_DIR}/env/cli_options.c
  ${EXPC_SOURCE_DIR}/env/context.c
  ${EXPC_SOURCE_DIR}/env/error.c
  ${EXPC_SOURCE_DIR}/env/labels.c
  ${EXPC_SOURCE_DIR}/env/string_interner.c
  ${EXPC_SOURCE_DIR}/env/symbol_table.c
  ${EXPC_SOURCE_DIR}/env/type_interner.c
  ${EXPC_SOURCE_DIR}/env/constants.c

  ${EXPC_SOURCE_DIR}/imr/bytecode.c
  ${EXPC_SOURCE_DIR}/imr/function.c
  ${EXPC_SOURCE_DIR}/imr/instruction.c
  ${EXPC_SOURCE_DIR}/imr/local.c
  ${EXPC_SOURCE_DIR}/imr/locals.c
  ${EXPC_SOURCE_DIR}/imr/operand.c
  ${EXPC_SOURCE_DIR}/imr/tuple.c
  ${EXPC_SOURCE_DIR}/imr/type.c
  ${EXPC_SOURCE_DIR}/imr/value.c

  ${EXPC_SOURCE_DIR}/intrinsics/align_of.c
  ${EXPC_SOURCE_DIR}/intrinsics/size_of.c
  ${EXPC_SOURCE_DIR}/intrinsics/type_of.c

  ${EXPC_SOURCE_DIR}/scanning/lexer.c
  ${EXPC_SOURCE_DIR}/scanning/parser.c

  ${EXPC_SOURCE_DIR}/support/allocation.c
  ${EXPC_SOURCE_DIR}/support/array_growth.c
  ${EXPC_SOURCE_DIR}/support/bitset.c
  ${EXPC_SOURCE_DIR}/support/cli_option_parser.c
  ${EXPC_SOURCE_DIR}/support/constant_string.c
  ${EXPC_SOURCE_DIR}/support/dir.c
  ${EXPC_SOURCE_DIR}/support/hash.c
  ${EXPC_SOURCE_DIR}/support/io.c
  ${EXPC_SOURCE_DIR}/support/message.c
  ${EXPC_SOURCE_DIR}/support/nearest_power.c
  ${EXPC_SOURCE_DIR}/support/numeric_conversions.c
  ${EXPC_SOURCE_DIR}/support/panic.c
  ${EXPC_SOURCE_DIR}/support/path.c
  ${EXPC_SOURCE_DIR}/support/process.c
  ${EXPC_SOURCE_DIR}/support/random.c
  ${EXPC_SOURCE_DIR}/support/scalar.c
  ${EXPC_SOURCE_DIR}/support/string_view.c
  ${EXPC_SOURCE_DIR}/support/string.c
)

add_library(expc
  ${SOURCE_FILES}
)
target_include_directories(expc PUBLIC 
  ${EXPC_INCLUDE_DIR}
)
# Resolve executable and runtime artifact paths from their CMake targets.
target_compile_definitions(expc PRIVATE
  EXP_EXPRT_PATH="$<TARGET_FILE:exprt>"
  EXP_EXPS_PATH="$<TARGET_FILE:exps>"
)
target_compile_options(expc PUBLIC ${EXP_COMPILE_OPTIONS})
target_link_options(expc PUBLIC ${EXP_LINK_OPTIONS})
target_link_libraries(expc PUBLIC m)

