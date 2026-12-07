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

#include "env/artifact.h"
#include "support/assert.h"
#include "support/path.h"


void artifact_ctor(Artifact *artifact,
                   ArtifactPlan plan,
                   StringView source_path) {
    exp_assert(artifact != NULL);
    artifact->plan             = plan;
    artifact->paths.source     = string_from_view(source_path);
    artifact->paths.ir         = string_create();
    artifact->paths.assembly   = string_create();
    artifact->paths.object     = string_create();
    artifact->paths.library    = string_create();
    artifact->paths.executable = string_create();
}

char const *artifact_source_path(Artifact const *artifact) {
    exp_assert(artifact != NULL);
    return string_to_cstring(&artifact->paths.source);
}

char const *artifact_executable_path(Artifact const *artifact) {
    exp_assert(artifact != NULL);
    return string_to_cstring(&artifact->paths.executable);
}

static void derive_intermediate_path(String      *out,
                                     StringView   extension,
                                     StringView   temp,
                                     StringView   retain,
                                     ArtifactMode mode) {
    switch (mode) {
    case EXP_ARTIFACT_MODE_UNUSED: {
        *out = string_create();
        break;
    }

    case EXP_ARTIFACT_MODE_TEMPORARY: {
        // if the given path names a file, then we use path_with_extension
        // if the given path names a directory, then we use path_join, then
        // path_with_extension.
        *out = path_with_extension(temp, extension);
        break;
    }

    case EXP_ARTIFACT_MODE_RETAINED: {
        *out = path_with_extension(retain, extension);
        break;
    }

    // the primary artifact is normally, the only one that is 
    // retained. it just also has the special honor of being the 
    // last one we create during a mode. It's the goal/target artifact
    // during a compilation mode
    case EXP_ARTIFACT_MODE_PRIMARY: {
        *out = path_with_extension(retain, extension);
        break;
    }

    default: {
        PANIC("unknown artifact mode");
        break;
    }
    }
}

void artifact_derive_intermediate_paths(Artifact *artifact,
                                        StringView temp_dir,
                                        StringView stem) {
    exp_assert(artifact != NULL);
    StringView retain  = string_to_view(&artifact->paths.source);
    String temp_string = path_join(temp_dir, stem);
    StringView temp    = string_to_view(&temp_string);
    string_destroy(&artifact->paths.ir);
    string_destroy(&artifact->paths.assembly);
    string_destroy(&artifact->paths.object);
    string_destroy(&artifact->paths.library);
    string_destroy(&artifact->paths.executable);
    derive_intermediate_path(&artifact->paths.ir,
                             EXP_ARTIFACT_EXTENSION_IR,
                             temp,
                             retain,
                             artifact->plan.ir);
    derive_intermediate_path(&artifact->paths.assembly,
                             EXP_ARTIFACT_EXTENSION_ASSEMBLY,
                             temp,
                             retain,
                             artifact->plan.assembly);
    derive_intermediate_path(&artifact->paths.object,
                             EXP_ARTIFACT_EXTENSION_OBJECT,
                             temp,
                             retain,
                             artifact->plan.object);
    derive_intermediate_path(&artifact->paths.library,
                             EXP_ARTIFACT_EXTENSION_LIBRARY,
                             temp,
                             retain,
                             artifact->plan.library);
    derive_intermediate_path(&artifact->paths.executable,
                             EXP_ARTIFACT_EXTENSION_EXECUTABLE,
                             temp,
                             retain,
                             artifact->plan.executable);
    string_destroy(&temp_string);
}

void artifact_dtor(Artifact *artifact) {
    string_destroy(&artifact->paths.source);
    string_destroy(&artifact->paths.ir);
    string_destroy(&artifact->paths.assembly);
    string_destroy(&artifact->paths.object);
    string_destroy(&artifact->paths.library);
    string_destroy(&artifact->paths.executable);
    artifact->plan = (ArtifactPlan){0};
}


