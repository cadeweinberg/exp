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

#include <sys/types.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <unistd.h>

/*
Findings
- Successful launches hang while reading the exec-status pipe.
  [process.c (line 65)](/home/cade/Projects/programming/exp/exp/source/support/process.c:65) 
  keeps reading until it gets count bytes. When execvp succeeds, O_CLOEXEC closes 
  the child’s pipe end, so the parent gets EOF (read returns 0). The loop makes no 
  progress and never exits.

- success stays false even when the child exits normally.
  [process.c (line 89)](/home/cade/Projects/programming/exp/exp/source/support/process.c:89)
   zero-initializes the result, and the normal path never sets result.success = true. 
   Callers will see failure even after the pipe handling is fixed.

- The execvp failure path leaks the pipe descriptor and does not reap the child.
  [process.c (line 145)](/home/cade/Projects/programming/exp/exp/source/support/process.c:145)
   returns as soon as it reads the child’s error value. That bypasses both closing fds[0]
    and waitid, leaving a descriptor open and the exited child unreaped.

- Stopped children make this return before the process exits.
  [process.c (line 153)](/home/cade/Projects/programming/exp/exp/source/support/process.c:153)
   includes WSTOPPED, so waitid can report a stop event. The function then returns
    EXP_PROCESS_CODE_STOPPED while the child is still alive.

Other issues
- [process.c (line 145)](/home/cade/Projects/programming/exp/exp/source/support/process.c:145)
 treats EOF as an integer value read from the pipe. EOF is a return condition from read, not
  a value the child should send. The pipe protocol should distinguish “exec succeeded” from 
  “child reported an exec error” through the read result.

- [process.c (line 136)](/home/cade/Projects/programming/exp/exp/source/support/process.c:136)
 ignores failure to close the parent’s write end. If it remains open, it can prevent EOF from
  reaching the parent.

- The read, write, and wait calls treat EINTR as fatal; the loops should retry interrupted calls.
  write_blocking can also loop forever if write returns zero for a nonzero request.

- [process.c (line 134)](/home/cade/Projects/programming/exp/exp/source/support/process.c:134)
  calls exit in the post-`fork` child. _exit avoids running inherited atexit handlers or flushing
  copied stdio state.
*/

static size_t write_blocking(int fd, void *buffer, size_t count) {
    unsigned char *cursor = buffer; 
    size_t bytes_written = 0;
    size_t bytes_to_write = count;
    bool done_writing = false;
    while (!done_writing) {
        ssize_t wrote = write(fd, cursor, bytes_to_write);
        if (wrote < 0) {
            // #TODO: this is another spot where we have an error to report.
            //  Which is difficult, because this is a child process, and the 
            //  only mechanism to report is the write function which just
            //  failed. In this case, We can panic. or we can...?
            PANIC_ERRNO("write");
        }

        bytes_written  += (size_t)wrote;
        bytes_to_write -= (size_t)wrote;
        cursor         += (size_t)wrote;

        if (bytes_written == count) {
            done_writing = true;
        }
    }

    return bytes_written;
}

typedef enum _ReadExecErrorResult {
    EXP_READ_EXEC_ERROR_RESULT_EXEC_SUCCESS,
    EXP_READ_EXEC_ERROR_RESULT_EXEC_FAILED,
    EXP_READ_EXEC_ERROR_RESULT_READ_TRUNCATED,
    EXP_READ_EXEC_ERROR_RESULT_READ_ERROR,
} ReadExecErrorResult;

static ReadExecErrorResult read_exec_error(int fd, int *error_out) {
    unsigned char *cursor = (unsigned char *)error_out;
    size_t total = 0;

    while (total < sizeof(*error_out)) {
        ssize_t n = read(fd, cursor + total, sizeof(*error_out) - total);

        if (n > 0) {
            total += (size_t)n;
        } else if (n == 0) {
            // EOF: all write ends are closed and buffered data is drained.
            if (total == 0) {
                return EXP_READ_EXEC_ERROR_RESULT_EXEC_SUCCESS;
            }

            return EXP_READ_EXEC_ERROR_RESULT_READ_TRUNCATED;
        } else if (errno == EINTR) {
            continue;
        } else {
            *error_out = errno;
            return EXP_READ_EXEC_ERROR_RESULT_READ_ERROR;
        }
    }

    return EXP_READ_EXEC_ERROR_RESULT_EXEC_FAILED;
}

SpawnResult spawn_process_blocking(char const *cmd, char const *argv[]) {
    SpawnResult result = {};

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

        execvp(cmd, (char *const *)argv);

        int child_error = errno;
        write_blocking(fds[1], &child_error, sizeof(child_error));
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
            failure.msg   = "child: exec";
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
