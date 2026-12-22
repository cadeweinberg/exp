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
#ifndef EXP_UTILITY_PROCESS_H
#define EXP_UTILITY_PROCESS_H

#include "support/scalar.h"
#include "support/string.h"
#include "support/error.h"

typedef enum _ProcessCode {
    EXP_PROCESS_CODE_EXITED,
    EXP_PROCESS_CODE_KILLED,
    EXP_PROCESS_CODE_DUMPED,
    EXP_PROCESS_CODE_STOPPED,
    EXP_PROCESS_CODE_TRAPPED,
    EXP_PROCESS_CODE_CONTINUED,
    EXP_PROCESS_CODE_UNKNOWN,
} ProcessCode;

typedef enum _ProcessStreamRedirectKind {
    EXP_PROCESS_STREAM_REDIRECT_KIND_DEFAULT,
    EXP_PROCESS_STREAM_REDIRECT_KIND_TEXT,
    EXP_PROCESS_STREAM_REDIRECT_KIND_FILE,
} ProcessStreamRedirectKind;

typedef struct _ProcessStreamRedirect {
    ProcessStreamRedirectKind kind;
    union {
        StringView path;
        StringView text;
    };
} ProcessStreamRedirect;

typedef struct _ProcessStreamResult {
    ProcessStreamRedirectKind kind;
    union {
        StringView path;
        String     text;
    };
} ProcessStreamResult;

typedef struct _ProcessResult {
    ProcessCode code;
    i32         status;
    ProcessStreamResult output;
    ProcessStreamResult error;
} ProcessResult;

// #TODO: ProcessInfo
typedef struct _ProcessState {
    char const  **argv;
    ProcessStreamRedirect input;
    ProcessStreamRedirect output;
    ProcessStreamRedirect error;
} ProcessState;

typedef struct _SpawnResult {
    bool success;
    InternalError error;
} SpawnResult;

/**
 * @brief spawn a new process using the given command, using the given state to
 * set up the new process.
 *
 * @note blocks until the process returns.
 *
 * @pre argv must have NULL at the end.
 * @post process result will hold the reason the process exited (normal exit,
 * killed by signal) and the status (the exit code or signal number). It will
 * also hold the output to the process, either the path to the file that was
 * used as the output redirect, (the same pointer as was given as input) or a
 * dynamic String which holds the data the process wrote to the output and error
 * redirects.
 */
SpawnResult spawn_process_blocking(char const *cmd,
                                   ProcessState *state,
                                   ProcessResult *result);

/**
 * @brief fork/execvp the given file, passing args
 *
 * I called it process as a nod to the stdlib function
 * process, but that is a symbol conflict, so lets use
 * something else
 *
 * @warning args must have a NULL at the end
 *
 * @param executable
 * @param args
 * @return i32
 */
i32 process(char const *executable, i32 argc, char const *argv[]);

#endif // !EXP_UTILITY_PROCESS_H
