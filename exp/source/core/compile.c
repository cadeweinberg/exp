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
 * along with exp.  If not, see <https://www.gnu.org/licenses/>.
 */
#include <stdlib.h>
#include <string.h>

#include "core/analyze.h"
#include "core/assemble.h"
#include "core/codegen.h"
#include "core/compile.h"
#include "core/link.h"
#include "env/cli_options.h"
#include "env/context.h"
#include "scanning/parser.h"
#include "support/dir.h"
#include "support/io.h"
#include "support/message.h"
#include "support/path.h"
#include "support/panic.h"


// #TODO: are these best as defines?
#define EXP_IR_EXTENSION  ".eir"
#define EXP_ASM_EXTENSION ".s"
#define EXP_OBJ_EXTENSION ".o"
#define EXP_EXE_EXTENSION ""
#define EXP_LIB_EXTENSION ".a"

typedef enum ArtifactDisposition {
    EXP_ARTIFACT_DISPOSITION_UNUSED,
    EXP_ARTIFACT_DISPOSITION_TEMPORARY,
    EXP_ARTIFACT_DISPOSITION_RETAINED,
    EXP_ARTIFACT_DISPOSITION_PRIMARY,
} ArtifactDisposition;

typedef struct ArtifactPlan {
    ArtifactDisposition ir;
    ArtifactDisposition assembly;
    ArtifactDisposition object;
    // ArtifactDisposition library;
    ArtifactDisposition executable;
} ArtifactPlan;

typedef struct Driver {
    CLIOptions   options;
    ArtifactPlan artifact_plan;
    String       temp_path;
    String       source_path;
    String       ir_path;
    String       assembly_path;
    String       object_path;
    String       executable_path;
    Context      context;
} Driver;

static void make_artifact_plan(Driver *driver) {
    if (driver->options.keep & EXP_ARTIFACT_RETAIN_IR) {
        driver->artifact_plan.ir = EXP_ARTIFACT_DISPOSITION_RETAINED;
    }

    switch (driver->options.mode) {
    case EXP_COMPILE_MODE_ASSEMBLY: {
        driver->artifact_plan.assembly = EXP_ARTIFACT_DISPOSITION_PRIMARY;
        if ((driver->options.keep & EXP_ARTIFACT_RETAIN_OBJECT)) {
            PANIC("Unable to retain artifacts not created during mode");
        }
        break;
    }

    case EXP_COMPILE_MODE_OBJECT: {
        driver->artifact_plan.assembly = 
            (driver->options.keep & EXP_ARTIFACT_RETAIN_ASSEMBLY) ?
                EXP_ARTIFACT_DISPOSITION_RETAINED :
                EXP_ARTIFACT_DISPOSITION_TEMPORARY;
        driver->artifact_plan.object   = EXP_ARTIFACT_DISPOSITION_PRIMARY;
        break;
    }

    case EXP_COMPILE_MODE_EXECUTABLE: {
        driver->artifact_plan.assembly   = 
            (driver->options.keep & EXP_ARTIFACT_RETAIN_ASSEMBLY) ?
                EXP_ARTIFACT_DISPOSITION_RETAINED :
                EXP_ARTIFACT_DISPOSITION_TEMPORARY;
        driver->artifact_plan.object     = 
            (driver->options.keep & EXP_ARTIFACT_RETAIN_OBJECT) ?
                EXP_ARTIFACT_DISPOSITION_RETAINED :
                EXP_ARTIFACT_DISPOSITION_TEMPORARY;
        driver->artifact_plan.executable = EXP_ARTIFACT_DISPOSITION_PRIMARY;
        break;
    }

    default:
        PANIC("unknown cli option compile mode");
        break;
    }
}

static void make_artifact_path(String *out,
                               StringView extension,
                               StringView temp,
                               StringView retain,
                               ArtifactDisposition disposition) {
    switch (disposition) {
    case EXP_ARTIFACT_DISPOSITION_UNUSED: {
        *out = string_create();
        break;
    }

    case EXP_ARTIFACT_DISPOSITION_TEMPORARY: {
        *out = path_with_extension(temp, extension);
        break;
    }

    case EXP_ARTIFACT_DISPOSITION_RETAINED: {
        *out = path_with_extension(retain, extension);
        break;
    }

    // the primary artifact is normally, the only one that is 
    // retained. it just also has the special honor of being the 
    // last one we create during a mode. It's the goal/target artifact
    // during a compilation mode
    case EXP_ARTIFACT_DISPOSITION_PRIMARY: {
        *out = path_with_extension(retain, extension);
        break;
    }

    default: {
        PANIC("unknown artifact disposition");
        break;
    }
    }
}

static void override_artifact_path(Driver *driver, StringView override) {
    switch (driver->options.mode) {
    case EXP_COMPILE_MODE_EXECUTABLE: {
        string_assign(&driver->executable_path, override);
        break;
    }

    case EXP_COMPILE_MODE_OBJECT: {
        string_assign(&driver->object_path, override);
        break;
    }

    case EXP_COMPILE_MODE_ASSEMBLY: {
        string_assign(&driver->assembly_path, override);
        break;
    }

    default: {
        PANIC("unknown compilation mode");
        break;
    }
    }
}

static bool alias_check(Driver *driver) {
    switch(driver->options.mode) {
    case EXP_COMPILE_MODE_EXECUTABLE: {
        if (file_alias(string_to_cstring(&driver->executable_path),
                       string_to_cstring(&driver->options.source))) {
            return true;
        }
        break;
    }

    case EXP_COMPILE_MODE_OBJECT: {
        if (file_alias(string_to_cstring(&driver->object_path),
                       string_to_cstring(&driver->options.source))) {
            return true;
        }
        break;
    }

    case EXP_COMPILE_MODE_ASSEMBLY: {
        if (file_alias(string_to_cstring(&driver->assembly_path),
                       string_to_cstring(&driver->options.source))) {
            return true;
        }
        break;
    }

    default: {
        PANIC("unknown compilation mode");
        break;
    }
    }

    return false;
}

static void make_artifact_paths(Driver *driver) {
    // the source file can be used to derive the rest of the file names,
    // once the source file has been copied into the temporary directory.
    // any files that we want to retain, by default, can have their paths 
    // derived from the original source file path. 
    // The output file path describes the file path of only the primary 
    // output file. once we allow the specification of a path for each 
    // build artifact, then we will simply have a single choice per output
    // file.
    // in short, temporary files go into the temp directory
    // retain files go into the source directory
    // primary file goes into the source directory, with the caveat that 
    //  -o overrides this location

    driver->temp_path      = dir_create_temp(SV("/tmp"), SV("exp-"));
    String temp_string     = path_join(
        string_to_view(&driver->temp_path), SV("unit"));
    StringView temp        = string_to_view(&temp_string);
    StringView retain      = string_to_view(&driver->options.source);
    StringView override    = string_to_view(&driver->options.output);
    StringView source_leaf = path_leaf(string_to_view(
        &driver->options.source));
    driver->source_path    = path_join(string_to_view(&driver->temp_path), 
                                       source_leaf);

    make_artifact_path(&driver->ir_path,
                       SV(EXP_IR_EXTENSION),
                       temp,
                       retain,
                       driver->artifact_plan.ir);

    make_artifact_path(&driver->assembly_path,
                       SV(EXP_ASM_EXTENSION),
                       temp,
                       retain,
                       driver->artifact_plan.assembly);

    make_artifact_path(&driver->object_path,
                       SV(EXP_OBJ_EXTENSION),
                       temp,
                       retain,
                       driver->artifact_plan.object);

    make_artifact_path(&driver->executable_path,
                       SV(EXP_EXE_EXTENSION),
                       temp, 
                       retain,
                       driver->artifact_plan.executable);

    if (!string_view_empty(override)) {
        override_artifact_path(driver, override); 
    }

    string_destroy(&temp_string);
}

static void driver_ctor(Driver *restrict driver, i32 argc, char const **argv) {
    memset(driver, 0, sizeof(Driver));
    cli_options_init(&driver->options);
    parse_cli_options(argc, argv, &driver->options);
    make_artifact_plan(driver);
    make_artifact_paths(driver);
    context_create(&driver->context);
    context_set_source_path(&driver->context, 
                            string_to_view(&driver->source_path));
    context_set_ir_path(&driver->context, 
                        string_to_view(&driver->ir_path));
    context_set_assembly_path(&driver->context, 
                              string_to_view(&driver->assembly_path));
    context_set_object_path(&driver->context, 
                            string_to_view(&driver->object_path));
    context_set_executable_path(&driver->context,
                                string_to_view(&driver->executable_path));
}

static void driver_dtor(Driver *restrict driver) {
    cli_options_destroy(&driver->options);
    string_destroy(&driver->temp_path);
    string_destroy(&driver->source_path);
    string_destroy(&driver->ir_path);
    string_destroy(&driver->assembly_path);
    string_destroy(&driver->object_path);
    string_destroy(&driver->executable_path);
    context_destroy(&driver->context);
}

static i32 parse(Driver *driver) {
    StringView source_path = string_to_view(&driver->source_path);
    FILE *source_file = file_open(source_path.ptr, "r");
    String buffer = string_from_file(source_file);
    file_close(source_file);

    Parser parser;
    parser_ctor(&parser, &driver->context);
    parser_set_view(&parser, string_to_view(&buffer));

    if (!parser_prime(&parser)) {
        error_print(context_current_error(&driver->context),
                    source_path,
                    parser_current_line(&parser));
        parser_dtor(&parser);
        string_destroy(&buffer);
        return EXIT_FAILURE;
    }

    while (!parser_finished(&parser)) {
        if (!parser_advance(&parser)) {
            error_print(context_current_error(&driver->context),
                        source_path,
                        parser_current_line(&parser));
            parser_dtor(&parser);
            string_destroy(&buffer);
            return EXIT_FAILURE;
        }
    }

    parser_dtor(&parser);
    string_destroy(&buffer);
    return EXIT_SUCCESS;
}

static i32 drive(Driver *driver) {
    i32 result = EXIT_FAILURE;

    if (alias_check(driver)) {
        return EXIT_FAILURE;
    }

    if ((result = parse(driver)) != EXIT_SUCCESS) {
        return result;
    }

    if ((result = analyze(&driver->context)) != EXIT_SUCCESS) {
        return result;
    }

    // if mode == parse early exit

    if ((result = codegen_assembly(&driver->context)) != EXIT_SUCCESS) {
        return result;
    }

    if (driver->options.mode == EXP_COMPILE_MODE_ASSEMBLY) {
        return result;
    }

    if ((result = assemble(&driver->context)) != EXIT_SUCCESS) {
        return result;
    }

    if (driver->options.mode == EXP_COMPILE_MODE_OBJECT) {
        return result;
    }

    // if mode == object early exit

    if ((result = link(&driver->context)) != EXIT_SUCCESS) {
        return result;
    }

    return result;
}

static void cleanup_artifact(char const *artifact_path, 
                             ArtifactDisposition disposition) {
    if (disposition == EXP_ARTIFACT_DISPOSITION_TEMPORARY) {
        if (file_exists(artifact_path)) {
            file_remove(artifact_path);
        }
    }
    // RETAIN & PRIMARY are not removed
}

static void cleanup(Driver *driver) {
    if (file_exists(string_to_cstring(&driver->source_path))) {
        file_remove(string_to_cstring(&driver->source_path));
    }

    cleanup_artifact(string_to_cstring(&driver->ir_path),
                     driver->artifact_plan.ir);
    cleanup_artifact(string_to_cstring(&driver->assembly_path),
                     driver->artifact_plan.assembly);
    cleanup_artifact(string_to_cstring(&driver->object_path),
                     driver->artifact_plan.object);
    cleanup_artifact(string_to_cstring(&driver->executable_path),
                     driver->artifact_plan.executable);
    // always remove the temp directory
    dir_remove(string_to_cstring(&driver->temp_path));
}

i32 compile(i32 argc, char const *argv[]) {
    Driver driver;
    driver_ctor(&driver, argc, argv);

    Context context;
    context_create(&context);
    
        // copy the source file.
    file_copy(string_to_cstring(&driver.source_path),
              string_to_cstring(&driver.options.source));

    // each of these functions needs to be refactored to use a 
    // yet to be defined internal error system.
    // user errors need to be accumulated.
    // the kind of assembly we produce needs to be specified
    //  (ir, machine)
    //  as well as the dialect (x86, RISCV, ARM, etc...)
    // calls to as and ld need to have their arguments dynamic
    // and they need to be able to be overriden with different 
    // programs to be called.
    // parse needs to be moved into core
    // (scanning can be removed entirely)
    // the backend code generation should be abstracted into a 
    // type generic form, so we can swap out the implementation
    // without modifying the driving code.

    i32 result = drive(&driver);
    cleanup(&driver);

    context_destroy(&context);
    driver_dtor(&driver);
    return result;
}
