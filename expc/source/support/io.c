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
 * along with exp.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "support/config.h"

#if defined(EXP_HOST_SYSTEM_LINUX)
#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 63
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <assert.h>
#include <string.h>
#include <errno.h>

#include "support/assert.h"
#include "support/allocation.h"
#include "support/io.h"
#include "support/numeric_conversions.h"
#include "support/panic.h"

bool file_alias(char const *restrict a, char const *restrict b) {
    size_t alen = strlen(a);
    size_t blen = strlen(b);
    if (alen == blen) {
        if (strncmp(a, b, alen) == 0) {
            return true;
        }
    }

    struct stat ast;
    if (stat(a, &ast) < 0) {
        if (errno == ENOENT) {
            return false;
        }
        PANIC_ERRNO("stat");
    }

    struct stat bst;
    if (stat(b, &bst) < 0) {
        if (errno == ENOENT) {
            return false;
        }
        PANIC_ERRNO("stat");
    }

    return ast.st_dev == bst.st_dev && ast.st_ino == bst.st_ino;
}

FILE *file_open(char const *restrict path, char const *restrict modes) {
    assert(path != NULL);
    assert(modes != NULL);
    FILE *file = fopen(path, modes);
    if (file == NULL) { PANIC_ERRNO("fopen failed"); }
    return file;
}

void file_close(FILE *restrict file) {
    assert(file != NULL);
    if (fclose(file) == EOF) { PANIC_ERRNO("fclose failed"); }
}

void file_remove(char const *restrict path) {
    if (remove(path)) { PANIC_ERRNO("remove failed"); }
}

void file_write(StringView view, FILE *restrict stream) {
    fwrite(view.ptr, sizeof(*view.ptr), view.length, stream);
    if (ferror(stream)) { PANIC_ERRNO("fputs failed"); }
}

void file_write_i64(i64 value, FILE *restrict stream) {
    u64  buflen          = i64_safe_strlen(value);
    char buf[buflen + 1] = {};
    if (i64_to_str(value, buf) == NULL) { PANIC("i64_to_str failed"); }
    file_write(string_view(buf, buflen), stream);
}

void file_write_u64(u64 value, FILE *restrict stream) {
    u64  buflen                          = u64_safe_strlen(value);
    char buf[u64_safe_strlen(value) + 1] = {};
    if (u64_to_str(value, buf) == NULL) { PANIC("u64_to_str failed"); }
    file_write(string_view(buf, buflen), stream);
}

u64 file_read(char *restrict buffer, u64 length, FILE *restrict stream) {
    u64 count = fread(buffer, sizeof(*buffer), length, stream);
    int error = ferror(stream);
    if (error != 0) { PANIC(strerror(error)); }

    return count;
}




void file_copy(char const *restrict target, char const *restrict source) {
    int in = open(source, O_RDONLY);
    if (in < 0) { PANIC_ERRNO("open"); }

    struct stat st;
    if (fstat(in, &st) < 0) {
        close(in);
        PANIC_ERRNO("fstat");
    }

    int out = open(target, O_WRONLY | O_CREAT | O_TRUNC, st.st_mode & 0777);
    if (out < 0) {
        close(out);
        PANIC_ERRNO("open");
    }

    ssize_t ret;
    off_t len = st.st_size;
    do {
        ret = copy_file_range(in, NULL, out, NULL, (size_t)len, 0);
        if (ret < 0) {
            close(in);
            close(out);
            PANIC_ERRNO("copy_file_range");
        }
        len -= ret;
    } while(len > 0 && ret > 0);

    close(in);
    close(out);
}

u64 file_length(FILE *restrict file) {
    i32 fd = fileno(file);

    struct stat info;
    if (fstat(fd, &info) != 0) { PANIC_ERRNO("fstat failed"); }

    return (u64)info.st_size;
}

bool file_exists(char const *restrict path) {
    exp_assert(path != NULL);
    return access(path, F_OK) == 0;
}

#else
#error "unsupported host OS"
/*
u64 file_length(FILE *restrict file) {
    if (fseek(file, 0L, SEEK_END) != 0) { PANIC_ERRNO("fseek failed"); }

    i64 size = ftell(file);
    if (size == -1L) { PANIC_ERRNO("ftell failed"); }

    rewind(file);
    return (u64)size;
}

bool file_exists(char const *restrict path) {
    exp_assert(path != NULL);
    FILE *file = fopen(path, "r");
    if (file != NULL) {
        file_close(file);
        return true;
    } 
    return false;
}
*/
#endif
