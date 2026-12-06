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

typedef enum _ProcessCode {
    EXP_PROCESS_CODE_EXITED,
    EXP_PROCESS_CODE_KILLED,
    EXP_PROCESS_CODE_DUMPED,
    EXP_PROCESS_CODE_STOPPED,
    EXP_PROCESS_CODE_TRAPPED,
    EXP_PROCESS_CODE_CONTINUED,
    EXP_PROCESS_CODE_UNKNOWN,
} ProcessCode;

typedef struct _ProcessResult {
    ProcessCode code;
    i32         status;
} ProcessResult;

typedef struct _SpawnFailure {
    char const *msg;
    int         value;
} SpawnFailure;

typedef struct _SpawnResult {
    bool success;
    union {
        ProcessResult process;
        SpawnFailure  failure;
    };
} SpawnResult;

/**
 * @brief spawn a new process using the given command, and passing in the given args.
 *
 * @note blocks until the process returns.
 *
 * @pre argv must have NULL at the end.
 * 
 */
SpawnResult spawn_process_blocking(char const *cmd, char const *argv[]);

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
