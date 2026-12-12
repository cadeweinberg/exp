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
// along with exp.  If not, see <https://www.gnu.org/licenses/>.
#ifndef EXPT_H
#define EXPT_H

#include "expt/munit.h"

#include "env/artifact.h"

#include "support/string.h"
#include "support/string_view.h"
#include <stdint.h>


// #TODO: Checking for produced diagnostics will require adding a field 
//        which specifies a list of stable diagnostic IDs, which are expected
//        to be produced by a run of the compiler. These IDs will be 
//        looked for in the produced stderr from the compiler.

#define FIXTURE_PARAMETER_FIXTURE_NAME "fixture_name"

// Fixtures can hold the expectation we have of them
// case 1,2,3,4. and if they 

typedef enum _FixtureExitKind {
    EXP_FIXTURE_EXIT_KIND_EXIT,   // regular exit status
    EXP_FIXTURE_EXIT_KIND_SIGNAL, // signal exit (Ctrl+C, Ctrl+D, etc)
} FixtureExitKind;

typedef enum _FixtureDataKind {
    EXP_FIXTURE_DATA_KIND_NONE,
    EXP_FIXTURE_DATA_KIND_TEXT,
    EXP_FIXTURE_DATA_KIND_FILE,
} FixtureDataKind;

typedef struct _FixtureData {
    FixtureDataKind kind;
    union {
        StringView  text;
        char const *path;
    };
} FixtureData;

typedef enum _FixtureTestKind {
    EXP_FIXTURE_TEST_KIND_NONE,
    EXP_FIXTURE_TEST_KIND_IS_EMPTY,
    EXP_FIXTURE_TEST_KIND_IS_EXACTLY,
    // contains can be expanded to hold multiple values,
    // separated in some manner, to allow for multiple 
    // errors to be tested for. Alternatively, we may 
    // add another test kind for expressly this purpose.
    EXP_FIXTURE_TEST_KIND_CONTAINS,
} FixtureTestKind;

typedef struct _FixtureStreamTest {
    FixtureTestKind kind;
    FixtureData     data;
} FixtureStreamTest;

typedef struct _FixtureProcess {
    FixtureExitKind   exit_kind;
    int               exit_status;   // exit status or signal number
    FixtureData       input;
    FixtureStreamTest output;
    FixtureStreamTest error;
} FixtureProcess;

typedef struct _Fixture {
    char const           *name;     // unit test name
    char const           *source;   // relative path to fixture
    FixtureProcess        compiler; // expectations for the compiler
    FixtureProcess const *program;  // expectations for the fixture
} Fixture;

/*
 * @brief a fixture test is a run of the compiler passing in some predefined
 * source file, (the fixture) and then checking that the given source file 
 * causes the compiler to behave in a predictable manner.
 *
 * Fixtures are in one of four kinds, 
 * 1. The compiler runs, and fails to compile in some expected way
 * 2. The compiler runs, and succeeds in some expected way
 * 3. The produced program runs and fails in some expected way
 * 4. The produced program runs, and succeeds in some expected way
 *
 * in case 1, we have compilation failure. Usually we are expecting the test
 * fixture to be defective on purpose, (for instance there is a grammar mistake
 * in the source text) which causes the compiler to produce a diagnostic.
 * the fixture test then must check that the compiler exits with the expected 
 * failure code. distinguishing between a bug internal to the compiler and the 
 * expected defect held within the fixture. Further, the compiler is expected 
 * to produce one or more particular diagnostics, which are then looked for in
 * the output produced on stderr by the compiler.
 *
 * in case 2, we expect the compiler to succeed, in the usual case we expect no
 * diagnositcs, (however it could be that we want to check for warnings 
 * generated as well. And thus there will be a produced artifact. This 
 * artifact is at a minimum checked for existence, however, more commonly 
 * we then want to test the produced artifact.
 *
 * which leads to case 3. where the produced artifact is defective in some 
 * predictable way. Such as, the code is written to deliberately write/read
 * out of bounds of an array, and trigger the built in bounds check signal 
 * failure. This signal generated can then be tested for.
 *
 * and finally case 4. where the produced artifact is effective, and simply 
 * produces some output and a normal exit code. The exit code and output 
 * produced can both be tested by the fixture.
 *
 * There is a concern with this function having a lot of responsibility and 
 * branching paths, being that it is expected to be the common implementation 
 * for every fixture test. This can be mitigated if deemed necessary by perhaps
 * splitting the implementation into 4 functions for each case. And thus 
 * choosing between callbacks when declaring a new fixture in the registry.
 * We'll see if thats necessary.
 */
MunitResult expt_fixture_test(const MunitParameter params[], void *data);

/*
 * @brief munit testing allows for a setup callback to initialize user 
 * data for each individual test. This function takes as a parameter the 
 * fixtures ID, and as the data, the fixture registry. all this function 
 * does is then search the registry for the given name. and then returns that
 * fixture. This is then passed by munit as the user_data pointer into the 
 * individual test. (Which is 'expt_fixture_test')
 */
void *expt_fixture_ctor(const MunitParameter params[], void *data);

/*
 * @brief munit testing allows for a teardown callback to clean up user 
 * data for each individual test. This function takes the individual fixture
 * that was passed in and "cleans it up." Note that we are defining a static 
 * global Fixture registry, and as such the "cleanup" for a fixture includes 
 * removeing the build artifacts and the temp directory.
 */
void  expt_fixture_dtor(void *data);


#endif // !EXPT_H
 
