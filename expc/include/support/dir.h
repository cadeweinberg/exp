// Copyright (C) 2026 Cade Weinberg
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
// along with exp.  If not, see <https://www.gnu.org/licenses/>.

#ifndef EXP_SUPPORT_DIR_H
#define EXP_SUPPORT_DIR_H

#include "support/string.h"

/**
 * @brief create a temporary directory under the given parent directory
 * with the given prefix for the unique directory name
 *
 * @note panics on creation failure
 *
 * @returns String and owning string of the path to the temp directory
 */
String dir_create_temp(StringView parent, StringView prefix);

/**
 * @breif removes an empty directory
 *
 * @note panics on removal failure
 *
 * @param path the path to the empty directory
 */
void dir_remove(char const *restrict path);

#endif // !EXP_SUPPORT_DIR_H

