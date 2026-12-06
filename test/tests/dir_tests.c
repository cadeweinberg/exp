#include <errno.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "support/dir.h"
#include "support/path.h"

static bool expect_dir_panic(String const *path, bool create) {
    pid_t child = fork();
    if (child < 0) {
        perror("fork");
        return false;
    }
    if (child == 0) {
        const struct rlimit no_core = {0, 0};
        if (setrlimit(RLIMIT_CORE, &no_core) != 0) { _exit(2); }
        if (create) {
            String directory = dir_create_temp(string_to_view(path), SV("child-"));
            dir_remove(string_to_cstring(&directory));
            string_destroy(&directory);
        } else {
            dir_remove(string_to_cstring(path));
        }
        _exit(EXIT_SUCCESS);
    }

    int status;
    pid_t waited;
    do {
        waited = waitpid(child, &status, 0);
    } while (waited < 0 && errno == EINTR);
    if (waited < 0) {
        perror("waitpid");
        return false;
    }

#ifdef NDEBUG
    return WIFEXITED(status) && WEXITSTATUS(status) == EXIT_FAILURE;
#else
    return WIFSIGNALED(status) && WTERMSIG(status) == SIGILL;
#endif
}

i32 dir_tests([[maybe_unused]] int argc, [[maybe_unused]] char **argv) {
    String parent = dir_create_temp(SV("/tmp"), SV("exp-dir-tests-"));
    StringView parent_view = string_to_view(&parent);
    String first = dir_create_temp(parent_view, SV("child-"));
    String second = dir_create_temp(parent_view, SV("child-"));
    String missing = path_join(parent_view, SV("missing"));

    struct stat info;
    bool failed =
        string_eq(&first, string_to_view(&second)) ||
        !string_view_equal(path_parent(string_to_view(&first)), parent_view) ||
        !string_view_equal(path_parent(string_to_view(&second)), parent_view) ||
        strncmp(path_leaf(string_to_view(&first)).ptr, "child-", 6) != 0 ||
        stat(string_to_cstring(&first), &info) != 0 || !S_ISDIR(info.st_mode);
    if (failed) { fputs("Unexpected temporary directory layout\n", stderr); }

    if (!expect_dir_panic(&missing, true)) {
        fputs("Creating a temporary directory under a missing parent should panic\n", stderr);
        failed = true;
    }
    if (!expect_dir_panic(&parent, false)) {
        fputs("Removing a nonempty directory should panic\n", stderr);
        failed = true;
    }

    dir_remove(string_to_cstring(&first));
    dir_remove(string_to_cstring(&second));
    dir_remove(string_to_cstring(&parent));
    if (stat(string_to_cstring(&parent), &info) == 0 || errno != ENOENT) {
        fputs("Temporary directory remained after removal\n", stderr);
        failed = true;
    }
    string_destroy(&missing);
    string_destroy(&second);
    string_destroy(&first);
    string_destroy(&parent);
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
