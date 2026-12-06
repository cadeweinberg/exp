// Copyright (C) 2024 Cade Weinberg
//
// This file is part of exp.
//
// exp is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// exp is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with exp.  If not, see <http://www.gnu.org/licenses/>.
#ifndef EXP_UTILITY_PANIC_H
#define EXP_UTILITY_PANIC_H

#include "support/string_view.h"

/**
 * @brief write msg to stderr and abort the current process
 *
 * @note if compiled in debug mode, a breakpoint is emitted,
 * which should cause the program to halt under debugging at 
 * the point of panic.
 *
 * @note the msg is written using the "message" subroutine
 * and thus is formatted as: "[fatal @ <file>:<line>] <msg>\n"
 *
 * @param msg the message to print before exit
 * @param file the filename where the panic is called from
 * @param line the line number where the panic is called from
 */
[[noreturn]] void panic(StringView msg, const char *file, i32 line);

/**
 * @brief write msg and the current error stored in errno at the point 
 * when panic is called to stderr and abort the current process
 *
 * @note if compiled in debug mode, a breakpoint is emitted,
 * which should cause the program to halt under debugging at 
 * the point of panic.
 *
 * @note the msg is written using the "message" subroutine
 * and thus is formatted as: 
 * "[fatal @ <file>:<line>] <msg> :: <strerror(errno)>\n"
 *
 * @param msg the message to print before exit
 * @param file the filename where the panic is called from
 * @param line the line number where the panic is called from
 */
[[noreturn]] void panic_errno(StringView msg, const char *file, i32 line);

#define PANIC(msg)       panic(SV(msg), __FILE__, __LINE__)
#define PANIC_ERRNO(msg) panic_errno(SV(msg), __FILE__, __LINE__)

#endif // !EXP_UTILITY_PANIC_H
