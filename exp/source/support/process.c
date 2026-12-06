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

#include <stdlib.h>
#include <errno.h>

#include "support/config.h"
#include "support/message.h"
#include "support/panic.h"
#include "support/process.h"

#if defined(EXP_HOST_SYSTEM_LINUX)
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

SpawnResult spawn_blocking(char const *cmd, i32 argc, char const *argv[]) {
    SpawnResult result = {};

    int fds[2];
    if (pipe2(fds, O_CLOEXEC) < 0) {
        result.success             = false;
        result.spawn_failure.msg   = "pipe2";
        result.spawn_failure.errno = errno;
        return result;
    }

    pid_t pid = fork();
    if (pid < 0) {
        result.success             = false;
        result.spawn_failure.msg   = "fork";
        result.spawn_failure.errno = errno;

        if (close(fds[0]) < 0) {
            // and this is the reason we need a dynamic list of errors.
            result.spawn_failure.msg   = "close";
            result.spawn_failure.errno = errno;
            return result;
        }

        if (close(fds[1]) < 0) {
            result.spawn_failure.msg   = "close";
            result.spawn_failure.errno = errno;
            return result;
        }

        return result;
    } else if (pid == 0) {
        // child
        if (close(fds[0]) < 0) {
            // #TODO: write errno to pipe with some mechanism for the 
            //  parent to understand it's an error. potentially not the last.
            //  This call can fail and it's more than likely that it is not
            //  a critical failure of the program as a whole. We are still 
            //  okay to attempt the execvp
        }

        execvp(cmd, (char *const *)argv);

        char buffer[sizeof(errno)];
        memcpy(buffer, &errno, sizeof(errno));

        ssize_t bytes_written = 0;
        size_t bytes_to_write = sizeof(errno);
        bool done_writing = false;
        while (!done_writing) {
            ssize_t wrote = write(fds[1],
                                  buffer + bytes_written,
                                  bytes_to_write);
            if (wrote < 0) {
                // #TODO: this is another spot where we have an error to report.
                //  Which is difficult, because this is a child process, and the 
                //  only mechanism to report is the write function which just
                //  failed. In this case, We can panic. or we can...?
                PANIC_ERRNO("write");
            }

            bytes_written  += wrote;
            bytes_to_write -= wrote;

            if (bytes_written == sizeof(errno)) {
                done_writing = true;
            }
        }

        exit(EXIT_FAILURE);
    } else {
        if (close(fds[1])) < 0) {
            // #NOTE: attempt to close the unused write end of the pipe.
        }

        i32 value = 0;
        char buffer[sizeof(value)];
        size_t bytes_to_read = sizeof(value);
        ssize_t total_bytes_read = 0;
        bool done_reading = 0;
        while (!done_reading) {
            ssize_t bytes_read = read(fds[0],
                                      buffer + total_bytes_read,
                                      bytes_to_read);
            if (bytes_read < 0) {
                PANIC_ERRNO("read");
            }

            bytes_to_read    -= bytes_read;
            total_bytes_read += bytes_read;

            if (total_bytes_read == sizeof(value)) {
                done_reading = true;
            }
        }

        memcpy(&value, buffer, sizeof(value));
        if (value != EOF) {
            result.success             = false;
            result.spawn_failure.msg   = "child";
            result.spawn_failure.errno = value;
            return value;
        }

        siginfo_t status = {};
        if (waitid(P_PID, (id_t)pid, &status, WEXITED | WSTOPPED) < 0) {
            PANIC_ERRNO("waitid");
        }

        ProcessResult result = {};
        switch(status.si_code) {
        case CLD_EXITED: {
            result.process_status = EXP_PROCESS_STATUS_EXITED;
            break;
        }

        case CLD_KILLED: {
            result.process_status = EXP_PROCESS_STATUS_KILLED;
            break;
        }

        case CLD_DUMPED: {
            result.process_status = EXP_PROCESS_STATUS_DUMPED;
            break;
        }

        case CLD_STOPPED: {
            result.process_status = EXP_PROCESS_STATUS_STOPPED;
            break;
        }

        case CLD_TRAPPED: {
            result.process_status = EXP_PROCESS_STATUS_TRAPPED;
            break;
        }

        case CLD_CONTINUED: {
            result.process_status = EXP_PROCESS_STATUS_CONTINUED;
            break;
        }

        default: {
            result.process_status = EXP_PROCESS_STATUS_UNKNOWN;
            break;
        }
        }

        result.process_code   = status.si_status;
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
