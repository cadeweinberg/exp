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

#include "support/assert.h"
#include "support/path.h"

StringView path_leaf(StringView path) {
    u64 cursor = path.length;
    while (cursor > 0 && path.ptr[cursor - 1] != '/') { --cursor; }
    if (cursor == path.length) { return SV(""); }
    return string_view(path.ptr + cursor, path.length - cursor);
}

StringView path_stem(StringView path) {
    StringView leaf = path_leaf(path);
    if (string_view_equal(leaf, SV("."))
     || string_view_equal(leaf, SV(".."))) {
        return SV("");
    }

    // skip the first byte, so a leading dot stays part of the stem
    for (u64 cursor = leaf.length; cursor > 1; --cursor) {
        u64 dot = cursor - 1;
        if (leaf.ptr[dot] == '.') {
            return string_view(leaf.ptr, dot);
        }
    }

    return leaf;
}

StringView path_extension(StringView path) {
    StringView leaf = path_leaf(path);
    if (string_view_equal(leaf, SV(".")) 
     || string_view_equal(leaf, SV(".."))) { 
        return SV(""); 
    }

    // Skip the first byte, so a leading dot stays part of the leaf
    for (u64 cursor = leaf.length; cursor > 1; --cursor) {
        u64 dot = cursor - 1;
        if (leaf.ptr[dot] == '.') {
            return string_view(leaf.ptr + dot, leaf.length - dot);
        }
    }

    return SV("");
}

StringView path_parent(StringView path) {
    u64 cursor = path.length;
    while (cursor > 0 && path.ptr[cursor - 1] != '/') { --cursor; }
    if (cursor == 0) { return SV(""); } // file
    if (cursor == 1) { return SV("/"); } // /file
    return string_view(path.ptr, cursor - 1);
}

String path_with_extension(StringView path, StringView extension) {
    StringView leaf = path_stem(path);
    exp_assert(!string_view_empty(leaf));
    exp_assert(string_view_empty(extension) || extension.ptr[0] == '.');
    for (u64 i = 0; i < extension.length; ++i) {
        exp_assert(extension.ptr[i] != '/');
    }

    StringView old = path_extension(path);
    String result = string_from_view(
        string_view(path.ptr, path.length - old.length));
    string_append(&result, extension);
    return result;
}

String path_join(StringView parent, StringView leaf) {
    exp_assert(!string_view_empty(leaf));
    exp_assert(!string_view_equal(leaf, SV(".")));
    exp_assert(!string_view_equal(leaf, SV("..")));
    for (u64 i = 0; i < leaf.length; ++i) {
        exp_assert(leaf.ptr[i] != '/');
    }

    if (string_view_empty(parent)) {
        return string_from_view(leaf);
    }

    String result = string_from_view(parent);
    // make sure the result has '/' at the end
    if (parent.ptr[parent.length - 1] != '/') {
        string_append(&result, SV("/"));
    }

    string_append(&result, leaf);
    return result;
}


