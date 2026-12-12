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

typedef enum _ProcessCode {
    EXP_PROCESS_CODE_EXITED,
    EXP_PROCESS_CODE_KILLED,
    EXP_PROCESS_CODE_DUMPED,
    EXP_PROCESS_CODE_STOPPED,
    EXP_PROCESS_CODE_TRAPPED,
    EXP_PROCESS_CODE_CONTINUED,
    EXP_PROCESS_CODE_UNKNOWN,
} ProcessCode;

typedef enum _ProcessStreamMode {
    EXP_PROCESS_STREAM_MODE_DEFAULT,
    EXP_PROCESS_STREAM_MODE_REDIRECT_TEXT,
    EXP_PROCESS_STREAM_MODE_REDIRECT_FILE,
} ProcessStreamMode;

// We may redirect stdin/stdout/stderr to any valid file descriptor.
// this means we may point them to files on disk, or to pipes in memory.
// (and more) If we want to redirect to a file on disk, then we must 
// know the path to that file on disk. So we simply provide an API to 
// pass the path. we'll use a [char const *] c-string to be the lowest 
// common denominator method. (The caller can point this to static or 
// dynamic memory, allowing for paths to be built in at compile time, or 
// built at run time). If we want to pass in some text as the input.
// We can allow a user to pass a string of characters. the question is then, 
// what is the best way to get that string of characters into the programs
// stream? We could simply write to a file, and reuse the file redirect.
// we could also create a pipe, and write to that. However, don't pipes have 
// limited capacity? Oh no, that's right, we can call waitid in a non-blocking 
// manner, and continuously fill the pipes as necessary. Alright, so pipes
// sound like the right way of going about that. How do we want to accept the 
// string from the user? well, given the arguments for a file path as above,
// does it also make sense to take a c-string for the text being given directly
// as input? We could entirely avoid the union declaration, and just use the 
// enum to distinguish between what we treat the given c-string as. The benefit
// is entirely with the user, as they are free to write a file for input ahead 
// of time and use that for testing the input or output streams for a given 
// fixture. additionally, Our avoidance of placing a file descriptor into the 
// API of spawn-process-blocking allows the implementation to be slightly 
// easier to port to other platforms.
//
// okay, so that solves the input and setup problem. We allow the user to pass
// a file path, or some text, we redirect the std file descriptors to pipes or 
// files respectively. Then call the process. If we have redirected the input
// to a pipe or a file, then spawn-process-blocking is able to redirect the 
// stdin file descriptor to a file, and run the process. or it is able to 
// redirect to a pipe, and write to the pipe until out of data or the program
// returns. if the program returns early, that is probably something we should 
// signal somehow in the return structure. 
// The question I have is about the output, if we redirect the output to a 
// file, then the file path given can be the same as the file path passed in.
// Then, what about if we redirect to a pipe? well, then we would need somewhere
// to store that data into such that it may be returned to the user. We already
// worked hard to define a dynamic string object, so why not reuse that work and 
// return a string to the caller? Well, that sounds good. Do we want multiple 
// types to distinguish between the passed in paths/text from the returned 
// paths/text? Probably. Otherwise it's a little confusing isn't it?
// The text pointer passed in is non-owning, yet that same pointer when returned
// is either non-owning or owning depending on the mode. That's easy to get 
// wrong. If we make it a distinct type, and return a String even, then the 
// expectations are a little clearer.

/**
 * The model of a process stream, either we capture it into a file
 * or we leave it alone. (given that we use a file descriptor this could get
 * clever.)
 */
typedef struct _ProcessStreamRedirect {
    ProcessStreamMode mode;
    union {
        char const *path;
        char const *text;
    };
} ProcessStreamRedirect;

typedef struct _ProcessStreamResult {
    ProcessStreamMode mode;
    union {
        char const *path;
        String text;
    };
} ProcessStreamResult;

/**
 * @brief models the result of a successfully spawned process.
 */
typedef struct _ProcessResult {
    /**
     * @brief the way the process exited.
     */
    ProcessCode code;

    /**
     * @brief the exit code of the process or the signal number that killed it
     */
    i32         status;
    ProcessStreamResult output;
    ProcessStreamResult error;
} ProcessResult;


typedef struct _ProcessState {
    char const  **argv;
    ProcessStreamRedirect input;
    ProcessStreamRedirect output;
    ProcessStreamRedirect error;
} ProcessState;

typedef struct _SpawnFailure {
    char const *msg;
    int         value;
} SpawnFailure;

typedef struct _SpawnResult {
    bool success;
    SpawnFailure failure;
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
