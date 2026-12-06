#include <stdlib.h>

#include "support/path.h"

i32 path_tests([[maybe_unused]] int argc, [[maybe_unused]] char **argv) {
    const struct {
        StringView path;
        StringView parent;
        StringView leaf;
        StringView stem;
        StringView extension;
    } cases[] = {
        {SV(""), SV(""), SV(""), SV(""), SV("")},
        {SV("/"), SV("/"), SV(""), SV(""), SV("")},
        {SV("dir/"), SV("dir"), SV(""), SV(""), SV("")},
        {SV("file"), SV(""), SV("file"), SV("file"), SV("")},
        {SV("/file"), SV("/"), SV("file"), SV("file"), SV("")},
        {SV("dir.ext/file"), SV("dir.ext"), SV("file"), SV("file"), SV("")},
        {SV(".profile"), SV(""), SV(".profile"), SV(".profile"), SV("")},
        {SV("dir/."), SV("dir"), SV("."), SV(""), SV("")},
        {SV("dir/.."), SV("dir"), SV(".."), SV(""), SV("")},
        {SV("file."), SV(""), SV("file."), SV("file"), SV(".")},
        {SV("archive.tar.gz"), SV(""), SV("archive.tar.gz"), SV("archive.tar"), SV(".gz")},
    };

    bool failed = false;
    for (u64 i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        StringView path = cases[i].path;
        if (!string_view_equal(path_parent(path), cases[i].parent) ||
            !string_view_equal(path_leaf(path), cases[i].leaf) ||
            !string_view_equal(path_stem(path), cases[i].stem) ||
            !string_view_equal(path_extension(path), cases[i].extension)) {
            fprintf(stderr, "Unexpected path components for '%s'\n", path.ptr);
            failed = true;
        }
    }

    const struct {
        StringView path;
        StringView extension;
        StringView expected;
    } extensions[] = {
        {SV("dir.ext/file"), SV(".o"), SV("dir.ext/file.o")},
        {SV("file"), SV(""), SV("file")},
        {SV("archive.tar.gz"), SV(""), SV("archive.tar")},
        {SV(".profile"), SV(".o"), SV(".profile.o")},
        {SV("file."), SV(".o"), SV("file.o")},
    };
    for (u64 i = 0; i < sizeof(extensions) / sizeof(extensions[0]); ++i) {
        String result = path_with_extension(extensions[i].path,
                                            extensions[i].extension);
        if (!string_eq(&result, extensions[i].expected)) {
            fprintf(stderr, "Unexpected extension replacement for '%s'\n",
                    extensions[i].path.ptr);
            failed = true;
        }
        string_destroy(&result);
    }

    const struct {
        StringView parent;
        StringView expected;
    } joins[] = {
        {SV(""), SV("unit.s")},
        {SV("/"), SV("/unit.s")},
        {SV("dir"), SV("dir/unit.s")},
        {SV("dir/"), SV("dir/unit.s")},
    };
    for (u64 i = 0; i < sizeof(joins) / sizeof(joins[0]); ++i) {
        String result = path_join(joins[i].parent, SV("unit.s"));
        if (!string_eq(&result, joins[i].expected)) {
            fprintf(stderr, "Unexpected join for parent '%s'\n", joins[i].parent.ptr);
            failed = true;
        }
        string_destroy(&result);
    }
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
