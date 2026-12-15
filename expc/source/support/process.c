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

#include <stdlib.h>
#include <string.h>
#include <errno.h>

#include "support/message.h"
#include "support/panic.h"
#include "support/process.h"
#include "support/error.h"

#include <sys/types.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <unistd.h>

typedef struct _ProcessStreamRedirectImpl {
    ProcessStreamRedirectKind kind;
    union {
        int file_descriptor;
        int pipe[2];
    };
} ProcessStreamRedirectImpl;

typedef struct _Process {
    int error_pipe[2];
    ProcessStreamRedirectImpl stdin;
    ProcessStreamRedirectImpl stdout;
    ProcessStreamRedirectImpl stderr;
} Process;

static bool write_error(Process *process,
                        ProcessSpawnError error,
                        SpawnResult *result) {
    unsigned char *cursor = (unsigned char *)&error;
    size_t total = 0;

    while (total < sizeof(error)) {
        ssize_t n = write(process->errno_pipe[1],
                          cursor,
                          sizeof(error) - total);
    
        if (n >= 0) {
            total  += (size_t)n;
            cursor += (size_t)n;
        } else {
            if (errno == EINTR) {
                continue;
            }

            spawn_result->success       = false;
            spawn_result->failure.msg   = "write";
            spawn_result->failure.value = errno;
            return false;
        }
    }

    return true;
}

static bool read_error(Process *process,
                       ProcessSpawnError* error,
                       SpawnResult *spawn_result) {
    unsigned char *cursor = (unsigned char *)error;
    size_t total = 0;

    while (total < sizeof(*error)) {
        ssize_t n = read(fd, cursor + total, sizeof(*error) - total);

        if (n > 0) {
            total += (size_t)n;
        } else if (n == 0) {
            // EOF: all write ends are closed and buffered data is drained.
            if (total == 0) {
                return true;
            }
            spawn_result->success       = false;
            spawn_result->failure.msg   = "read";
            spawn_result->failure.value = 0;
            return false;
        } else if (errno == EINTR) {
            continue;
        } else {
            spawn_result->success       = false;
            spawn_result->failure.msg   = "read";
            spawn_result->failure.value = errno;
            return false;
        }
    }

    spawn_result->success       = false;
    spawn_result->failure.msg   = "child";
    spawn_result->failure.value = *error;
    return false;
}


static bool redirect_stream(ProcessStreamRedirect *redirect,
                            SpawnResult *spawn_result) {
    switch (target->mode) {
    case EXP_PROCESS_STREAM_MODE_UNCAPTURED: {
        break;
    }

    case EXP_PROCESS_STREAM_MODE_FILE: {
        if (dup2(target->file, stream) < 0) {
            return false;
        }
        break;
    }

    default: {
        PANIC("unknown ProcessStreamMode");
    }
    }

    return true;
}

static bool redirect_stdio(ProcessState *state,
                           SpawnResult *spawn_result) {
    if (!redirect_stream(&state->input, STDIN_FILENO)) {
        return false;
    }

    if (!redirect_stream(&state->output, STDOUT_FILENO)) {
        return false;
    }

    if (!redirect_stream(&state->error, STDERR_FILENO)) {
        return false;
    }

    return true;
}

SpawnResult spawn_process_blocking(char const *process_path,
                                   ProcessState *process_state,
                                   ProcessResult *process_result) {
    SpawnResult spawn_result = {};

    if (!redirect_stdio(state, &spawn_result)) {
        return spawn_result;
    }

    int fds[2];
    if (pipe2(fds, O_CLOEXEC) < 0) {
        result.success       = false;
        result.failure.msg   = "pipe2";
        result.failure.value = errno;
        return result;
    }

    pid_t pid = fork();
    if (pid < 0) {
        int fork_error = errno;
        result.success       = false;
        result.failure.msg   = "fork";
        result.failure.value = fork_error;

        // Ignore cleanup errors. On Linux, close releases a valid descriptor
        // even when it reports an error, so do not retry it.
        close(fds[0]);
        close(fds[1]);

        return result;
    } else if (pid == 0) {
        // child
        close(fds[0]);

        if (!redirect_stdio(state)) {
            write_errno(fds[1], &errno);
            _exit(EXIT_FAILURE);
        }

        execvp(cmd, (char *const *)state->argv);

        write_errno(fds[1], &errno);
        _exit(EXIT_FAILURE);
    } else {
        // parent
        // Ignore cleanup errors; do not retry close on Linux.
        close(fds[1]);

        int error = 0;
        ReadExecErrorResult exec_error_result =
            read_exec_error(fds[0], &error);

        close(fds[0]);

        SpawnFailure failure = {};
        bool has_failure = false;
        switch (exec_error_result) {
        case EXP_READ_EXEC_ERROR_RESULT_EXEC_SUCCESS: {
            result.success = true;
            break;
        }

        case EXP_READ_EXEC_ERROR_RESULT_EXEC_FAILED: {
            failure.msg   = "child: errno";
            failure.value = error;
            has_failure   = true;
            break;
        }

        case EXP_READ_EXEC_ERROR_RESULT_READ_TRUNCATED: {
            failure.msg   = "parent: exec error report truncated";
            failure.value = 0;
            has_failure   = true;
            break;
        }

        case EXP_READ_EXEC_ERROR_RESULT_READ_ERROR: {
            failure.msg   = "parent: read error";
            failure.value = error;
            has_failure   = true;
            break;
        }

        default: {
            PANIC("unknown ReadExecErrorResult");
        }
        }

        siginfo_t status = {};
        int wait_error = 0;
        while (waitid(P_PID, (id_t)pid, &status, WEXITED) < 0) {
            if (errno == EINTR) {
                continue;
            }

            wait_error = errno;
            break;
        }

        if (wait_error != 0 && !has_failure) {
            failure.msg   = "parent: waitid";
            failure.value = wait_error;
            has_failure   = true;
        }

        if (has_failure) {
            result.success = false;
            result.failure = failure;
            return result;
        }

        switch(status.si_code) {
        case CLD_EXITED: {
            result.process.code = EXP_PROCESS_CODE_EXITED;
            break;
        }

        case CLD_KILLED: {
            result.process.code = EXP_PROCESS_CODE_KILLED;
            break;
        }

        case CLD_DUMPED: {
            result.process.code = EXP_PROCESS_CODE_DUMPED;
            break;
        }

        default: {
            result.process.code = EXP_PROCESS_CODE_UNKNOWN;
            break;
        }
        }

        // either the signal number or the childs exit status
        result.process.status = status.si_status;
        return result;
    }
}

i32 process(char const *cmd, i32 argc, char const *argv[]) {
    pid_t pid = fork();
    if (pid < 0) {
        PANIC_ERRNO("fork failed");
    } else if (pid == 0) {
        // child process
        execvp(cmd, (char *const *)argv);

        message(MESSAGE_ERROR, NULL, 0, SV("execvp failed"), stderr);
        trace_command(string_view_from_cstring(cmd), argc, argv, stderr);
        abort();
    } else {
        // parent process
        siginfo_t status = {};
        if (waitid(P_PID, (id_t)pid, &status, WEXITED | WSTOPPED) == -1) {
            PANIC_ERRNO("waitid failed");
        }

        switch (status.si_code) {
        case CLD_EXITED: {
            i32 result = status.si_status;
            return result;
        }

        case CLD_KILLED: {
            message(
                MESSAGE_ERROR, NULL, 0, SV("child killed by signal."), stderr);
            trace_command(string_view_from_cstring(cmd), argc, argv, stderr);
            return EXIT_FAILURE;
        }

        case CLD_DUMPED: {
            message(MESSAGE_ERROR, NULL, 0, SV("child dumped core."), stderr);
            trace_command(string_view_from_cstring(cmd), argc, argv, stderr);
            return EXIT_FAILURE;
        }

        case CLD_STOPPED: {
            message(MESSAGE_ERROR, NULL, 0, SV("child stopped."), stderr);
            trace_command(string_view_from_cstring(cmd), argc, argv, stderr);
            return EXIT_FAILURE;
        }

        case CLD_TRAPPED: {
            message(MESSAGE_ERROR, NULL, 0, SV("child trapped."), stderr);
            trace_command(string_view_from_cstring(cmd), argc, argv, stderr);
            return EXIT_FAILURE;
        }

        case CLD_CONTINUED: {
            message(MESSAGE_ERROR, NULL, 0, SV("child continued."), stderr);
            trace_command(string_view_from_cstring(cmd), argc, argv, stderr);
            return EXIT_FAILURE;
        }

        default: {
            message(
                MESSAGE_ERROR, NULL, 0, SV("unknown child status."), stderr);
            trace_command(string_view_from_cstring(cmd), argc, argv, stderr);
            return EXIT_FAILURE;
        }
        }
    }
}

#else
#error "unsupported host OS"
#endif
