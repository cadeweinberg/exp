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

#include <string.h>

#include "expt/expt.h"

#include "env/artifact.h"
#include "support/io.h"
#include "support/path.h"
#include "support/dir.h"
#include "support/process.h"
#include "support/unreachable.h"


MunitResult expt_fixture_test([[maybe_unused]] MunitParameter const params[], void *data) {
    // So, we are given the test fixture as data
    Fixture *fixture = (Fixture *)data;

    // step 1. run the compiler using the given source file.
    // step 2. assert the compiler exits in the expected manner
    // if applicable:
    // step 3. run the executable the compiler produced
    // step 4. assert the executable exits in the expected manner.
    //
    // the temporary directory, and built artifacts are owned by the 
    // test fixture. (I'm not sure how to say that). I mean, the 
    // temporary directory and a copy of the source file fixture are 
    // created by expt_fixture_ctor, and both the copied fixture, the 
    // retained build artifacts, and the temporary directory are cleaned 
    // up by expt_fixture_dtor. So we need to ensure that we do not 
    // cause an assertion failure, causing the run of the fixture to 
    // exit early, causing the cleanup to not happen.
    char const *cmd = EXP_EXECUTABLE_PATH;
    char const **argv;
    char const *compiler_argv[] = {
        cmd,
        artifact_source_path(&fixture->artifact),
        NULL,
    };
    argv = compiler_argv;

    SpawnResult spawn_result = 
        spawn_process_blocking(cmd, argv);
    FixtureProcess *compiler = &fixture->compiler;
    switch (compiler->exit_kind) {
    case EXP_FIXTURE_EXIT_KIND_EXIT: {
        // require the compiler invokation to succeed, and the 
        // exit code to match.
        munit_assert(spawn_result.success == true);

        // if the compilation process didn't exit normally,
        // then the fixture failed
        munit_assert(spawn_result.process.code == EXP_PROCESS_CODE_EXITED);
        
        // exit status matches
        munit_assert(compiler->exit_status == spawn_result.process.status);
        break;
    }

    case EXP_FIXTURE_EXIT_KIND_SIGNAL: {
        munit_assert(spawn_result.success == true);

        // if the compilation process wasn't killed by a signal,
        // then the fixture failed.
        munit_assert(spawn_result.process.code != EXP_PROCESS_CODE_EXITED);
 
        // signale number matches
        munit_assert(compiler->exit_status == spawn_result.process.status);
        break;
    }

    default: {
        EXP_UNREACHABLE();
    }
    }

    // we aren't running the executable
    if (fixture->program == NULL) {
        return MUNIT_OK;
    }

    cmd = artifact_executable_path(&fixture->artifact);
    char const *executable_argv[] = {
        cmd,
        NULL,
    };
    argv = executable_argv;
    SpawnResult executable_result = spawn_process_blocking(cmd, argv);
    FixtureProcess const *program = fixture->program;
    switch (program->exit_kind) {
    case EXP_FIXTURE_EXIT_KIND_EXIT: {
        munit_assert(executable_result.success == true);
        munit_assert(executable_result.process.code == EXP_PROCESS_CODE_EXITED);
        munit_assert(executable_result.process.status == program->exit_status);
        break;
    }

    case EXP_FIXTURE_EXIT_KIND_SIGNAL: {
        munit_assert(executable_result.success == true);
        munit_assert(executable_result.process.code != EXP_PROCESS_CODE_EXITED);
        munit_assert(executable_result.process.status == program->exit_status);
        break;
    }

    default: {
        EXP_UNREACHABLE();
    }
    }

    return MUNIT_OK;
}

static Fixture *expt_fixture_get(Fixture *registry, char const *name) {
    size_t length = strlen(name);
    while (registry->name != NULL) {
        if (strncmp(registry->name, name, length) == 0) {
            return registry;
        }

        registry += 1;
    }

    return NULL;
}

void *expt_fixture_ctor(MunitParameter const params[], void *data) {
    // we expect data to be a pointer to the fixture registry
    Fixture *registry = (Fixture *)data;
    // we expect to be passed a single parameter, the name of the fixture
    char const *name = 
        munit_parameters_get(params, FIXTURE_PARAMETER_FIXTURE_NAME);

    Fixture *fixture = expt_fixture_get(registry, name);
    // we will use NULL to signal errors, and let the test signal failure
    if (fixture == NULL) { return NULL; }
    // A fixture that only tests the compiler, and doesn't test the resulting
    // executable will have the fixture process == NULL. However, given that 
    // we are still compiling something, this will still involve producing 
    // build artifacts, so we still need to track them in either case for 
    // cleanup.
    //
    // create the temp directory for the test to use for artifacts.
    fixture->temp          = dir_create_temp(SV("/tmp"), SV("exp-fixture"));
    StringView temp_dir    = string_to_view(&fixture->temp);
    StringView source_path = string_view_from_cstring(fixture->source);
    StringView source_stem = path_stem(source_path);
    StringView source_leaf = path_leaf(source_path);
    // create the source path for the temp source file.
    String source = path_join(temp_dir, source_leaf);

    // copy the fixture into the temporary directory
    file_copy(string_to_cstring(&source), fixture->source);

    artifact_ctor(&fixture->artifact,
                  fixture->artifact.plan,
                  string_to_view(&source));
    string_destroy(&source);
    
    // at this point, the fixture is retrieved, the temp directory has been 
    // created, the source fixture is copied into the temp directory, we need 
    // to derive the paths of the retained files so we can clean them up.
    // The compiler itself will create another temporary directory, and 
    // place temporary intermediates into it. We only care about the retained
    // artifacts, and so the path we pass in here, is not used. Technically
    // speaking, the correct path, is the one the compiler generates. However,
    // We can't know that at this point in time. It's okay, only because the 
    // retained artifacts will use the temporary directory that we created, 
    // because the source path we are using was derived from the temp directory
    // we created.
    artifact_derive_intermediate_paths(&fixture->artifact,
                                       temp_dir,
                                       source_stem);

    // I think the fixture has been fully initialized, and we can call the 
    // test code.
    return fixture;
}

static void cleanup_artifact(char const *path, ArtifactMode mode) {
    if ((mode == EXP_ARTIFACT_MODE_RETAINED)
     || (mode == EXP_ARTIFACT_MODE_PRIMARY)) {
        if (file_exists(path)) {
            file_remove(path);
        }
    }
    // TEMPORARY & UNUSED are not removed (they aleady were)
}

void expt_fixture_dtor(void *data) {
    if (data == NULL) { return; } // NULL means no fixture was found.
    Fixture *fixture = (Fixture *)data;
    // we need to free all allocated memory held by the fixture, and cleanup 
    // the temporary files that the fixture created.
    // The source file was copied from it's original position into the temp
    // directory, so we can always remove it.
    Artifact *artifact = &fixture->artifact;
    char const *source_path = string_to_cstring(&artifact->paths.source);
    if (file_exists(source_path)) {
        file_remove(source_path);
    }

    // any file that was retained will be placed by the compiler into the 
    // temporary directory that we created. So we are responsible for cleaning
    // them.
    cleanup_artifact(string_to_cstring(&artifact->paths.ir),
                     artifact->plan.ir);
    cleanup_artifact(string_to_cstring(&artifact->paths.assembly),
                     artifact->plan.assembly);
    cleanup_artifact(string_to_cstring(&artifact->paths.object),
                     artifact->plan.object);
    cleanup_artifact(string_to_cstring(&artifact->paths.library),
                     artifact->plan.library);
    cleanup_artifact(string_to_cstring(&artifact->paths.executable),
                     artifact->plan.executable);

    // finally remove the temporary directory.
    dir_remove(string_to_cstring(&fixture->temp));

    // #NOTE: when considering a build graph, it may be noted that this step
    //        as above must be repeated for each participating artifact within
    //        the build graph. So when we derive a data structure to represent
    //        the build graph, we will necessarily define helpers for cleaning
    //        up after each build artifact. There is subtlety between the needs 
    //        of the compiler and the needs of the test environment, and so we 
    //        may define multiple sets of helpers, as we have here, with the 
    //        correct implementation for each particular circumstance. Given 
    //        the distinct requirements, I see no way around multiple 
    //        implementations, only a choice of how to choose.

    // so, we have cleaned the build artifacts from 'disk' (if /tmp is ramfs
    // then we have avoided disk entirely during the build and we will be going 
    // very fast :D )
    //
    // So what's left to clean?
    // the artifact's strings
    // the temp directory string
    artifact_dtor(artifact);
    string_destroy(&fixture->temp);
}





