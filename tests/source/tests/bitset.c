/**
 * Copyright (C) 2025 cade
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

#include "tests/bitset.h"
#include "support/bitset.h"

static MunitResult test_set_and_clear(
    [[maybe_unused]] const MunitParameter params[],
    [[maybe_unused]] void *fixture) {
    Bitset bitset = bitset_create();
    bitset_set(&bitset, 0);
    bitset_set(&bitset, 1);

    munit_assert_true(bitset_check(&bitset, 0));
    munit_assert_true(bitset_check(&bitset, 1));
    munit_assert_false(bitset_check(&bitset, 2));
    munit_assert_false(bitset_check(&bitset, 3));

    bitset_clear(&bitset, 0);
    bitset_clear(&bitset, 1);
    munit_assert_false(bitset_check(&bitset, 0));
    munit_assert_false(bitset_check(&bitset, 1));

    return MUNIT_OK;
}

MunitTest bitset_tests[] = {
    {.name = "/set_and_clear", .test = test_set_and_clear},
    {0},
};
