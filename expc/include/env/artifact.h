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

#ifndef EXP_ENV_ARTIFACT_H
#define EXP_ENV_ARTIFACT_H

#include "support/string.h"

//typedef enum _ArtifactTarget {
//    EXP_ARTIFACT_TARGET_EXECUTABLE,
//    EXP_ARTIFACT_TARGET_LIBRARY,
//    EXP_ARTIFACT_TARGET_OBJECT,
//    EXP_ARTIFACT_TARGET_ASSEMBLY,
//    EXP_ARTIFACT_TARGET_IR,
//} ArtifactTarget;

// #TODO: are these best as #defines or do they need more consideration?
#define EXP_ARTIFACT_EXTENSION_IR         SV(".eir")
#define EXP_ARTIFACT_EXTENSION_ASSEMBLY   SV(".s")
#define EXP_ARTIFACT_EXTENSION_OBJECT     SV(".o")
#define EXP_ARTIFACT_EXTENSION_LIBRARY    SV(".a")
#define EXP_ARTIFACT_EXTENSION_EXECUTABLE SV("")

// When we consider taking multiple artifacts together and producing a single 
// primary artifact, we are going to have to get more complicated here.
// There is going to be a build graph, and we have to stage compilation.
// it's more than just, add an enum and call the linker passing in all the 
// object files.

typedef enum _ArtifactMode {
    EXP_ARTIFACT_MODE_UNUSED,     // The artifact is not generated
    EXP_ARTIFACT_MODE_TEMPORARY,  // The artifact is temporary for the build
    EXP_ARTIFACT_MODE_RETAINED,   // The artifact is retained after the build
    EXP_ARTIFACT_MODE_PRIMARY,    // The primary build artifact
} ArtifactMode;

typedef struct _ArtifactPlan {
    ArtifactMode ir;
    ArtifactMode assembly;
    ArtifactMode object;
    ArtifactMode library;
    ArtifactMode executable;
} ArtifactPlan;

typedef struct _ArtifactPaths {
    String source;
    String ir;
    String assembly;
    String object;
    String library;
    String executable;
} ArtifactPaths;

typedef struct _Artifact {
    ArtifactPlan  plan;
    ArtifactPaths paths;
} Artifact;

// we could say, an artifact is a single entity, so only needing one path
// and The compilerproduces multiple artifacts, and so we would need another
// entity to represent all possible artifacts that could come from a single 
// source file. Or, we could just use Artifact to mean the second thing,
// and accept that a string is used to represent paths. The construction
// and destruction of this structure should NOT be tied to creating and 
// destroying the underlying files, because those files may be retained or not,
// and that behavior is specific to the build process. I guess, the fixture test
// needs to clean up what is retained by the compiler. Reason that the compiler
// is going to create a second temporary directory, and do it's cleanup, then 
// the test code is going to test the "retained" files, and then clean those up.
// So, we are going to repeat the logic of retain some of these intermediate 
// files, then clean them up after. However, I don't think we can reuse the 
// logic from the driver code directly. because that is derived from program 
// options. Hold up though, we could factor out all of that, from CLIOptions,
// to driver, to Context, into this artifact struct.
// okay, if we do that however, we do need to handle multiple source files 
// being brought together into the primary artifact. And I suppose that means
// we could have the compiler retain the intermediary files from each build
// artifact. (imagine bring together multiple source files, each source is 
// going to go through the full build process. If we bring together multiple 
// objects, each object will only be used directly and will not generate
// any artifacts.) Note that "sidecar" or "temporary" or "intermidiate" files
// So we have cases:
// 1. single to single a single input source/ir/assembly/object producing a 
//    single library/executable.
// 2. a single input source/ir/assembly/object producing one or more 
//    intermediate files alongside the primary library/executable.
// 3. more than one source/ir/assembly/object producing a single primary
//    library/executable.
// 4. more than one source/ir/assembly/object producing more than one 
//    intermediary file alongside the primary library/executable.
//
// an Artifact is meant to capture the state of a single Artifact along with 
// any intermediary files it produces. Such that a set of Artifacts holds the 
// state necessary to describe the above cases.
//
// so, a single source producing a single executable/library has
// the source, plus each intermediary artifact. The compiler produces 
// all of the intermediate artifacts. cleaning up anything temporary.
// the test suite needs to keep track of everything retained by the compiler
// and clean those up after testing.
//
// The CLIOptions can use an interface to select the primary artifact and 
// mark intermediate artifacts for retention. And so can the test suites.
//
// The command line interface can hold the ArtifactPlan, and fill it in as
// options are processed, that is fine. The Source Path is also fine to 
// fill in. However the Rest of the paths are potentially held within a temp
// directory which we do not know about until the driver creates it.
// And we don't want to make Artifact responsible for the temporary directory.
// As there are potentially many artifacts all using the temporary directory.
//
// The Artifact can still be responsible for holding the strings.
// But, we need the temp directory to be passed in before we can derive the 
// paths of the intermediary files. files marked as retain are derived based 
// on the source file, whereas files marked temporary are derived based on 
// the given temporary path

void artifact_ctor(Artifact *artifact,
                   ArtifactPlan plan,
                   StringView source_path);
char const *artifact_source_path(Artifact const *artifact);
char const *artifact_executable_path(Artifact const *artifact);
void artifact_derive_intermediate_paths(Artifact *artifact, 
                                        StringView temp_dir,
                                        StringView stem);
void artifact_dtor(Artifact *artifact);

#endif // !EXP_ENV_ARTIFACT_H


