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

#include <stdio.h>
#include <stdlib.h>

#include "support/assert.h"
#include "support/config.h"
#include "support/dir.h"
#include "support/path.h"

#if defined(EXP_HOST_SYSTEM_LINUX)
#include <unistd.h>

String dir_create_temp(StringView parent, StringView prefix) {
    String leaf = string_create();
    string_append(&leaf, prefix);
    string_append(&leaf, SV("XXXXXX"));

    String candidate = path_join(parent, string_to_view(&leaf));
    string_destroy(&leaf);

    char *template = (char *)string_to_cstring(&candidate);
    if (mkdtemp(template) == NULL) {
        PANIC_ERRNO("mkdtemp");
    }

    return candidate;
}

void dir_remove(char const *restrict path) {
    exp_assert(path != NULL);
    if (rmdir(path) != 0) {
        PANIC_ERRNO("rmdir");
    }
}
#else 
#error "Unsupported Host System"
#endif // defined(HOST_SYSTEM_LINUX)

