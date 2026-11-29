/**
 * Copyright (C) 2026 Cade Weinberg
 *
 * This file is part of exp.
 *
 * exp is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * exp is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with exp.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef EXP_SUPPORT_PATH_H
#define EXP_SUPPORT_PATH_H

#include <stdbool.h>

#include "support/string.h"

/**
 * @brief Returns a borrowed view of the component after the final slash.
 *
 * A path without a slash is its own leaf. An empty path or a path ending
 * in a slash has an empty leaf.
 */
StringView path_leaf(StringView path);

/**
 * @brief Returns a borrowed view of the leaf with its final extension removed.
 *
 * A leaf without an extension is returned in full. The special components
 * "." and ".." have empty stems.
 */
StringView path_stem(StringView path);

/**
 * @brief Returns a borrowed view of the leaf's final extension, including
 *        the leading dot.
 *
 * A dot at the start of the leaf alone does not introduce an extension,
 * so ".profile" has no extension. A trailing dot counts as the extension
 * ".". The special components "." and ".." have no extension.
 */
StringView path_extension(StringView path);

/**
 * @brief Returns the portion of the path before its final slash.
 *
 * A path without a slash has an empty parent. A slash at the start of an
 * absolute path is preserved, so the parent of "/file" is "/". A trailing
 * slash participates in the split, so the parent of "dir/" is "dir".
 *
 * @return A borrowed view. No allocation is performed.
 */
StringView path_parent(StringView path);

/**
 * @brief Returns a new path with the leaf's final extension replaced.
 *
 * An empty extension removes the existing suffix. If the path has no
 * extension, a nonempty extension is appended.
 *
 * @pre The path has a nonempty leaf other than "." or "..".
 * @pre A nonempty extension begins with a dot and contains no slash.
 * @return An owning String. Release it with string_destroy().
 */
String path_with_extension(StringView path, StringView extension);

/**
 * @brief Returns a new path formed by appending one leaf to a parent path.
 *
 * A slash is inserted when the parent is nonempty and has no trailing
 * slash. An empty parent yields a copy of the leaf.
 *
 * @pre The leaf is nonempty, contains no slash, and is neither "." nor "..".
 * @return An owning String. Release it with string_destroy().
 */
String path_join(StringView parent, StringView leaf);

#endif // EXP_SUPPORT_PATH_H

