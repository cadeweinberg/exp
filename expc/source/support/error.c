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
// along with exp.  If not, see <http://www.gnu.org/licenses/>.

#include <string.h>

#include "support/assert.h"
#include "support/error.h"

void internal_error_ctor(InternalError *error) {
    exp_assert(error != NULL);
    memset(error, 0, sizeof(*error));
}

bool internal_error_set_message(InternalError *error, StringView message) {
    exp_assert(error != NULL);
    if (message.length >= INTERNAL_ERROR_BUFFER_SIZE - 1) { return false; }
    memcpy(error->buffer, message.ptr, message.length);
    return true;
}

void internal_error_print(FILE *stream, InternalError *error) {
    exp_assert(stream != NULL);
    exp_assert(error  != NULL);

    char const *libc_error   = NULL;
    size_t libc_error_length = 0;
    if (error->error_number > 0) {
        libc_error        = strerror(error->error_number);
        libc_error_length = strlen(libc_error);
    }

    // buffer(':' <libc_error>)?
    size_t buffer_length = strlen(error->buffer);
    size_t message_length = buffer_length + 1 + libc_error_length + 1;
    char message_buffer[message_length + 1] = {0};
    char *cursor = message_buffer;
    memcpy(cursor, error->buffer, buffer_length);
    cursor += buffer_length;
    if (error->error_number > 0) {
        memcpy(cursor, ':', 1);
        cursor += 1;
        memcpy(cursor, libc_error, libc_error_length);
        cursor += libc_error_length;
    }
    *cursor = '\0';

    message(MESSAGE_ERROR,
            error->file,
            error->line,
            string_view(message_buffer, message_length));
}
