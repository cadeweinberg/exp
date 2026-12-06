/**
 * Copyright (C) 2024 Cade Weinberg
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
 * along with exp.  If not, see <https://www.gnu.org/licenses/>.
 */
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "support/config.h"
#include "support/dir.h"
#include "support/io.h"
#include "support/numeric_conversions.h"
#include "support/panic.h"
#include "support/path.h"
#include "support/process.h"
#include "support/string.h"
#include "expt/test_exp.h"

static char const *exp_path = EXP_BINARY_DIR "/exp/source/exp";

i32 test_exp(StringView source_path, char const *contents, i32 expected_code) {
    i32 result = EXIT_SUCCESS;

    String exe = string_create();
    string_assign(&exe, source_path);
    string_replace_extension(&exe, SV(""));
    char const *exe_path = string_to_cstring(&exe);

    FILE *file = file_open(source_path.ptr, "w");
    file_write(string_view_from_cstring(contents), file);
    file_close(file);

    char const *exp_args[] = {exp_path, source_path.ptr, NULL};
    i32         exp_result = process(exp_path, 2, exp_args);
    result |= exp_result;

    if (result == EXIT_SUCCESS) {
        char const *test_args[] = {exe_path, NULL};
        i32         test_result = process(exe_path, 1, test_args);
        if (test_result != expected_code) {
            file_write(SV("expected code: "), stderr);
            file_write_i64(expected_code, stderr);
            file_write(SV(" actual code: "), stderr);
            file_write_i64(test_result, stderr);
            file_write(SV("\n"), stderr);
            result |= EXIT_FAILURE;
        }

        file_remove(exe_path);
    }

    file_remove(source_path.ptr);
    string_destroy(&exe);
    return result;
}

u8 parse_exit_code(StringView path) {
    StringView suffix = path_extension(path_stem(path));
    if (suffix.length < 2) { PANIC("path doesn't contain exit code"); }
    for (u64 i = 1; i < suffix.length; ++i) {
        if (!isdigit((unsigned char)suffix.ptr[i])) {
            PANIC("path doesn't contain exit code");
        }
    }

    i64 exit_code = 0;
    if (!str_to_i64(&exit_code, suffix.ptr + 1, suffix.length - 1)) {
        PANIC("exit code out of range");
    }
    if (!i64_in_range_u8(exit_code)) { PANIC("exit code out of range"); }

    return (u8)exit_code;
}

i32 test_source(StringView path) {
    u8 expected = parse_exit_code(path);

    String original = string_from_view(path);
    FILE *input = file_open(string_to_cstring(&original), "rb");
    String contents = string_from_file(input);
    file_close(input);
    string_destroy(&original);

    String directory = dir_create_temp(SV("/tmp"), SV("exp-test-"));
    StringView directory_view = string_to_view(&directory);
    String source = path_join(directory_view, SV("fixture.exp"));
    String executable = path_with_extension(string_to_view(&source), SV(""));
    char const *source_path = string_to_cstring(&source);
    char const *exe_path = string_to_cstring(&executable);

    FILE *output = file_open(source_path, "wb");
    file_write(string_to_view(&contents), output);
    file_close(output);
    string_destroy(&contents);

    char const *compile_args[] = {exp_path, source_path, nullptr};
    i32 result = EXIT_FAILURE;
    if (process(exp_path, 2, compile_args) == EXIT_SUCCESS) {
        char const *run_args[] = {exe_path, nullptr};
        i32 actual = process(exe_path, 1, run_args);
        if (actual == expected) {
            result = EXIT_SUCCESS;
        } else {
            file_write(SV("\ntest resource: "), stderr);
            file_write(path, stderr);
            file_write(SV("\nexpected exit code: "), stderr);
            file_write_i64(expected, stderr);
            file_write(SV(" actual exit code: "), stderr);
            file_write_i64(actual, stderr);
            file_write(SV("\n"), stderr);
        }
    }

    // A failure can leave intermediates or an already-linked executable.
    const StringView extensions[] = {SV(".eir"), SV(".s"), SV(".o")};
    for (u64 i = 0; i < sizeof(extensions) / sizeof(extensions[0]); ++i) {
        String artifact = path_with_extension(string_to_view(&source),
                                              extensions[i]);
        char const *artifact_path = string_to_cstring(&artifact);
        if (file_exists(artifact_path)) { file_remove(artifact_path); }
        string_destroy(&artifact);
    }
    if (file_exists(exe_path)) { file_remove(exe_path); }
    file_remove(source_path);
    dir_remove(string_to_cstring(&directory));
    string_destroy(&executable);
    string_destroy(&source);
    string_destroy(&directory);
    return result;
}
