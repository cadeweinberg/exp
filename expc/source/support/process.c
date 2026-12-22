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

#define EXP_PIPE_READ_SIDE  0
#define EXP_PIPE_WRITE_SIDE 1

typedef enum _ProcessStdioKind {
    EXP_PROCESS_STDIO_KIND_IN,
    EXP_PROCESS_STDIO_KIND_OUT,
    EXP_PROCESS_STDIO_KIND_ERR,
} ProcessStdioKind;

typedef struct _ProcessStreamRedirectPipe {
    int    fds[2];
    String text;
    char  *cursor;
} ProcessStreamRedirectPipe;

typedef struct _ProcessStreamRedirectFile {
    int        fd;
    StringView path;
} ProcessStreamRedirectFile;

typedef struct _ProcessStreamRedirectImpl {
    ProcessStdioKind stdio; 
    ProcessStreamRedirectKind kind;
    union {
        ProcessStreamRedirectFile file;
        ProcessStreamRedirectPipe pipe;
    };
} ProcessStreamRedirectImpl;

typedef struct _Process {
    int                       error_pipe[2];
    ProcessStreamRedirectImpl stdio_in;
    ProcessStreamRedirectImpl stdio_out;
    ProcessStreamRedirectImpl stdio_err;
} Process;

static bool process_stdio_stream_redirect_file_descriptor
    (int source, int dest, InternalError *error) {
    if (dup2(source, dest) < 0) {
        error->code = errno;
        error->file = SV(__FILE__);
        error->line = __LINE__;
        internal_error_set_message(error, SV("dup2"));
        return false;
    }
    return true;
}

static bool process_stdio_stream_redirect_file
    (ProcessStreamRedirectImpl *redirect,
     [[maybe_unused]] ProcessStreamRedirect *info,
     InternalError *error) {
    switch (redirect->stdio) {
    case EXP_PROCESS_STDIO_KIND_IN: {
        return process_stdio_stream_redirect_file_descriptor
            (redirect->file.fd, STDIN_FILENO, error);
    }

    case EXP_PROCESS_STDIO_KIND_OUT: {
        return process_stdio_stream_redirect_file_descriptor
            (redirect->file.fd, STDOUT_FILENO, error);
    }

    case EXP_PROCESS_STDIO_KIND_ERR: {
        return process_stdio_stream_redirect_file_descriptor
            (redirect->file.fd, STDERR_FILENO, error);
    }

    default: {
        error->code = -1;
        error->line = __LINE__;
        error->file = SV(__FILE__);
        internal_error_set_message(error, SV("Unknown ProcessStdioKind"));
        return false;
    }
    }
}

static bool process_stdio_stream_redirect_pipe
    (ProcessStreamRedirectImpl *redirect,
     [[maybe_unused]] ProcessStreamRedirect *info,
     InternalError *error) {
    switch (redirect->stdio) {
    case EXP_PROCESS_STDIO_KIND_IN: {
        return process_stdio_stream_redirect_file_descriptor
            (redirect->pipe.fds[EXP_PIPE_READ_SIDE], STDIN_FILENO, error);
    }

    case EXP_PROCESS_STDIO_KIND_OUT: {
        return process_stdio_stream_redirect_file_descriptor
            (redirect->pipe.fds[EXP_PIPE_WRITE_SIDE], STDOUT_FILENO, error);
    }

    case EXP_PROCESS_STDIO_KIND_ERR: {
        return process_stdio_stream_redirect_file_descriptor
            (redirect->pipe.fds[EXP_PIPE_WRITE_SIDE], STDERR_FILENO, error);
    }

    default: {
        error->code = -1;
        error->line = __LINE__;
        error->file = SV(__FILE__);
        internal_error_set_message(error, SV("Unkown ProcessStdioKind"));
        return false;
    }
    }
}

static bool process_stdio_stream_redirect
    (ProcessStreamRedirectImpl *redirect,
     ProcessStreamRedirect *info,
     InternalError *error) {
    switch (info->kind) {
    case EXP_PROCESS_STREAM_REDIRECT_KIND_DEFAULT: {
        return true;
    }

    case EXP_PROCESS_STREAM_REDIRECT_KIND_FILE: {
        return process_stdio_stream_redirect_file
            (redirect, info, error);
    }

    case EXP_PROCESS_STREAM_REDIRECT_KIND_TEXT: {
        return process_stdio_stream_redirect_pipe
            (redirect, info, error);
    }

    default: {
        error->code = -1;
        error->line = __LINE__;
        error->file = SV(__FILE__);
        internal_error_set_message
                (error, SV("Unknown ProcessStreamRedirectKind"));
    }
    }
}

static bool process_stdio_streams_redirect
    (Process *process, ProcessState *info, InternalError *error) {
    if (!process_stdio_stream_redirect
            (&process->stdio_in, &info->input, error)) {
        return false;
    }

    if (!process_stdio_stream_redirect
            (&process->stdio_out, &info->output, error)) {
        return false;
    }

    if (!process_stdio_stream_redirect
            (&process->stdio_err, &info->error, error)) {
        return false;
    }

    return true;
}

static bool process_stdio_stream_file_open
    (int flags,
     ProcessStreamRedirectImpl *redirect,
     StringView path,
     InternalError *error) {
    char buffer[path.length + 1];
    memcpy(buffer, path.ptr, path.length);
    buffer[path.length] = 0;

    int fd = open(buffer, flags);
    if (fd < 0) {
        error->code = errno;
        error->file = SV(__FILE__);
        error->line = __LINE__;
        internal_error_set_message(error, SV("open"));
        return false;
    }
    redirect->file.fd   = fd;
    redirect->file.path = path;
    return true;
}

static bool process_stdio_stream_file
    (ProcessStreamRedirectImpl *redirect,
     StringView path,
     InternalError *error) {
    switch (redirect->stdio) {
    case EXP_PROCESS_STDIO_KIND_IN: {
        if (!process_stdio_stream_file_open
                (O_RDONLY, redirect, path, error)) {
            return false;
        }
        break;
    }

    case EXP_PROCESS_STDIO_KIND_OUT: {
        if (!process_stdio_stream_file_open
                (O_WRONLY, redirect, path, error)) {
            return false;
        }
        break;
    }
    
    case EXP_PROCESS_STDIO_KIND_ERR: {
        if (!process_stdio_stream_file_open
                (O_WRONLY, redirect, path, error)) {
            return false;
        }
        break;
    }

    default: {
        error->code = -1;
        error->file = SV(__FILE__);
        error->line = __LINE__;
        internal_error_set_message(error, SV("Unknown ProcessStdioKind"));
        return false;
    }
    }

    return true;
}

static bool process_stdio_stream_pipe
    (ProcessStreamRedirectImpl *redirect,
     StringView text,
     InternalError *error) {
    if (pipe(redirect->pipe.fds) < 0) {
        error->code = errno;
        error->file = SV(__FILE__);
        error->line = __LINE__;
        internal_error_set_message(error, SV("pipe"));
        return false;
    }
    string_assign(&redirect->pipe.text, text);
    redirect->pipe.cursor = (char *)string_to_cstring(&redirect->pipe.text);
    return true;
}

static bool process_stdio_stream_open(ProcessStdioKind stdio_kind,
                                      ProcessStreamRedirectImpl *redirect,
                                      ProcessStreamRedirect *specification,
                                      InternalError *error) {
    switch (specification->kind) {
    case EXP_PROCESS_STREAM_REDIRECT_KIND_DEFAULT: {
        redirect->stdio = stdio_kind;
        redirect->kind = EXP_PROCESS_STREAM_REDIRECT_KIND_DEFAULT;
        break;
    }

    case EXP_PROCESS_STREAM_REDIRECT_KIND_FILE: {
        redirect->stdio = stdio_kind;
        redirect->kind = EXP_PROCESS_STREAM_REDIRECT_KIND_FILE;
        if (!process_stdio_stream_file
                (redirect, specification->path, error)) {
            return false;
        }
        break;
    }

    case EXP_PROCESS_STREAM_REDIRECT_KIND_TEXT: {
        redirect->stdio = stdio_kind;
        redirect->kind = EXP_PROCESS_STREAM_REDIRECT_KIND_TEXT;
        if (!process_stdio_stream_pipe
                (redirect, specification->text, error)) {
            return false;
        }
        break;
    }

    default: {
        error->code = -1;
        error->file = SV(__FILE__);
        error->line = __LINE__;
        internal_error_set_message(error, 
                                   SV("Unknown ProcessStreamRedirectKind"));
        return false;
    }
    }

    return true;
}

static bool process_stdio_streams_open(Process *process,
                                       ProcessState *state,
                                       InternalError *error) {
    if (!process_stdio_stream_open(EXP_PROCESS_STDIO_KIND_IN,
                                       &process->stdio_in,
                                       &state->input,
                                       error)) {
        return false;
    }

    if (!process_stdio_stream_open(EXP_PROCESS_STDIO_KIND_OUT,
                                       &process->stdio_out,
                                       &state->output,
                                       error)) {
        return false;
    }

    if (!process_stdio_stream_open(EXP_PROCESS_STDIO_KIND_ERR,
                                       &process->stdio_err,
                                       &state->error,
                                       error)) {
        return false;
    }

    return true;
}

static void process_dtor_close_pipe(int pipe[2]) {
    close(pipe[EXP_PIPE_READ_SIDE]);
    close(pipe[EXP_PIPE_WRITE_SIDE]);
}

static void process_dtor_close_stream_redirect
    (ProcessStreamRedirectImpl *redirect) {
    switch (redirect->kind) {
    case EXP_PROCESS_STREAM_REDIRECT_KIND_DEFAULT: {
        break;
    }

    case EXP_PROCESS_STREAM_REDIRECT_KIND_FILE: {
        close(redirect->file.fd);
        break;
    }

    case EXP_PROCESS_STREAM_REDIRECT_KIND_TEXT: {
        process_dtor_close_pipe(redirect->pipe.fds);
        string_destroy(&redirect->pipe.text);
        break;
    }

    default: {
        break;
    }
    }
}

// #TODO: process_dtor
static void process_dtor(Process *process) {
    process_dtor_close_pipe(process->error_pipe);
    process_dtor_close_stream_redirect(&process->stdio_in);
    process_dtor_close_stream_redirect(&process->stdio_out);
    process_dtor_close_stream_redirect(&process->stdio_err);
}

static bool write_error(Process *process,
                        InternalError *error,
                        SpawnResult *result) {
    unsigned char *cursor = (unsigned char *)&error;
    size_t total = 0;

    while (total < sizeof(*error)) {
        ssize_t n = write(process->error_pipe[EXP_PIPE_WRITE_SIDE],
                          cursor,
                          sizeof(*error) - total);

        if (n >= 0) {
            total  += (size_t)n;
            cursor += (size_t)n;
        } else {
            if (errno == EINTR) {
                continue;
            }

            result->success    = false;
            result->error.code = errno;
            result->error.line = __LINE__;
            result->error.file = SV(__FILE__);
            internal_error_set_message(&result->error, SV("write"));
            return false;
        }
    }

    result->success = true;
    return true;
}

static bool read_error(Process *process,
                       InternalError* error,
                       SpawnResult *result) {
    unsigned char *cursor = (unsigned char *)error;
    size_t total = 0;

    while (total < sizeof(*error)) {
        ssize_t n = read(process->error_pipe[EXP_PIPE_READ_SIDE],
                         cursor + total,
                         sizeof(*error) - total);

        if (n > 0) {
            total += (size_t)n;
        } else if (n == 0) {
            // EOF: all write ends are closed and buffered data is drained.
            if (total == 0) {
                return true;
            }
            // This path is unlikely
            result->success    = false;
            result->error.code = -1;
            result->error.line = __LINE__;
            result->error.file = SV(__FILE__);
            internal_error_set_message(&result->error, SV("partial read"));
            return false;
        } else if (errno == EINTR) {
            continue;
        } else {
            result->success       = false;
            result->error.code = errno;
            result->error.line = __LINE__;
            result->error.file = SV(__FILE__);
            internal_error_set_message(&result->error, SV("read"));
            return false;
        }
    }

    // we successfully read an error from the pipe
    result->success = true;
    return false;
}

SpawnResult spawn_process_blocking(char const *process_path,
                                   ProcessState *process_state,
                                   ProcessResult *process_result) {
    // #TODO: validate inputs!
    SpawnResult spawn_result = {};
    Process process = {};

    if (pipe2(process.error_pipe, O_CLOEXEC) < 0) {
        spawn_result.success    = false;
        spawn_result.error.code = errno;
        spawn_result.error.line = __LINE__;
        spawn_result.error.file = SV(__FILE__);
        internal_error_set_message(&spawn_result.error, SV("pipe2"));
        return spawn_result;
    }

    // Open the streams to be associated with the new processes stdio
    // before we fork, so both the parent and child process will have 
    // access to the pipes.
    if (!process_stdio_streams_open
            (&process, process_state, &spawn_result.error)) {
        spawn_result.success    = false;
        process_dtor(&process);
        return spawn_result;
    }

    pid_t pid = fork();
    if (pid < 0) {
        spawn_result.success    = false;
        spawn_result.error.code = errno;
        spawn_result.error.line = __LINE__;
        spawn_result.error.file = SV(__FILE__);
        internal_error_set_message(&spawn_result.error, SV("fork"));
        process_dtor(&process);
        return spawn_result;
    } else if (pid == 0) {
        // child
        close(process.error_pipe[EXP_PIPE_READ_SIDE]);

        InternalError error;
        internal_error_ctor(&error);

        if (!process_stdio_streams_redirect(&process, process_state, &error)) {
            write_error(&process, &error, &spawn_result);
            process_dtor(&process);
            _exit(EXIT_FAILURE);
        }

        execvp(process_path, (char *const *)process_state->argv);

        write_error(&process, &error, &spawn_result);
        process_dtor(&process);
        _exit(EXIT_FAILURE);
    } else {
        // parent
        // Ignore cleanup errors; do not retry close on Linux.
        close(process.error_pipe[EXP_PIPE_WRITE_SIDE]);

        InternalError error;
        internal_error_ctor(&error);

        if (!read_error(&process, &error, &spawn_result)) {
            if (spawn_result.success == true) {
                memcpy(&spawn_result.error, &error, sizeof(error));
                spawn_result.success = false;
            }
            return spawn_result;
        }
        // we didn't read an error from the pipe, this is a good signal that
        // the child process has successfully redirected stdio, and exec'd
        // the given command. which means that now we can close the error_pipe
        // and begin pumping information into/out of the pipes as necessary
        close(process.error_pipe[EXP_PIPE_READ_SIDE]);

        siginfo_t status = {};
        int wait_error = 0;
        while (waitid(P_PID, (id_t)pid, &status, WEXITED | WNOHANG) < 0) {
            if (errno == EINTR) {
                continue;
            }

            wait_error = errno;
            break;
        }
/*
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
*/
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
