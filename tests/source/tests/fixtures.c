/**
 * Copyright (C) 2026 cade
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
 * along with exp.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "tests/fixtures.h"

#define EXP_FIXTURE_NAME_RETURN_IMMEDIATE_0 "/return/immediate/0"
#define EXP_FIXTURE_PATH_RETURN_IMMEDIATE_0 "/fixtures/return/immediate/0.exp"

static FixtureProcess fixture_process_return_immediate_0 = {
    .exit_kind   = EXP_FIXTURE_EXIT_KIND_EXIT,
    .exit_status = 0,
    .stdout_check = EXP_FIXTURE_TEXT_IS_EMPTY,
    .stderr_check = EXP_FIXTURE_TEXT_IS_EMPTY,
    .stdout_text = {.length = 0, .ptr = ""},
    .stderr_text = {.length = 0, .ptr = ""},
};

// The MunitTest expects a MunitParameterEnum, which is 
// struct { char *name; char **values; }
// so we store the name as an entry in an array of char *
// and we store that array as the value of the parameter with name
// "fixture_name" so we can ask munit for the "fixture_name" parameter
// and get the fixtures name, such that is can be searched in the registry.
static char *fixture_parameter_fixture_name_return_immediate_0[] = {
    EXP_FIXTURE_NAME_RETURN_IMMEDIATE_0,
    NULL,
};

static MunitParameterEnum fixture_parameters_return_immediate_0[] = {
    {
        .name  = FIXTURE_PARAMETER_FIXTURE_NAME,
        .values = fixture_parameter_fixture_name_return_immediate_0,
    },
    {0},
};

Fixture fixture_registry[] = {
    {
        .name = EXP_FIXTURE_NAME_RETURN_IMMEDIATE_0,
        .source = EXP_FIXTURE_PATH_RETURN_IMMEDIATE_0,
        .compiler = {
            .exit_kind   = EXP_FIXTURE_EXIT_KIND_EXIT,
            .exit_status = 0,
            .stdout_check = EXP_FIXTURE_TEXT_IS_EMPTY,
            .stderr_check = EXP_FIXTURE_TEXT_IS_EMPTY,
            .stdout_text = {.length = 0, .ptr = ""},
            .stderr_text = {.length = 0, .ptr = ""},
        },
        .program = &fixture_process_return_immediate_0,
        .artifact = {
           .plan = {
                .ir         = EXP_ARTIFACT_MODE_UNUSED,
                .assembly   = EXP_ARTIFACT_MODE_TEMPORARY,
                .object     = EXP_ARTIFACT_MODE_TEMPORARY,
                .library    = EXP_ARTIFACT_MODE_TEMPORARY,
                .executable = EXP_ARTIFACT_MODE_PRIMARY,
            },
        },
    },
    {0},
};

MunitTest fixture_tests[] = {
    {
        .name       = EXP_FIXTURE_NAME_RETURN_IMMEDIATE_0,
        .test       = expt_fixture_test,
        .setup      = expt_fixture_ctor,
        .tear_down  = expt_fixture_dtor,
        .options    = MUNIT_TEST_OPTION_NONE,
        .parameters = fixture_parameters_return_immediate_0,
    },
    {0},
};







