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

#include "expt/munit.h"
#include "tests/bitset.h"
#include "tests/fixtures.h"

static MunitSuite suites[] = {
    {.prefix = "/bitset", .tests = bitset_tests, .iterations = 1},
    {.prefix = "/fixture", .tests = fixture_tests, .iterations = 1},
    {0},
};

static const MunitSuite root = {
    .prefix = "exp",
    .suites = suites,
    .iterations = 1,
};

int main(int argc, char **argv) {
    return munit_suite_main(&root, fixture_registry, argc, argv);
}


