#include "munit_tests.h"

static MunitSuite suites[] = {
    {.prefix = "/bitset", .tests = bitset_tests, .iterations = 1},
    {0},
};

static const MunitSuite root = {
    .suites = suites,
    .iterations = 1,
};

int main(int argc, char **argv) {
    return munit_suite_main(&root, NULL, argc, argv);
}
