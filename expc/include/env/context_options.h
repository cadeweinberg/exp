// Copyright (C) 2024 Cade Weinberg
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
// along with exp.  If not, see <http://www.gnu.org/licenses/>.
#ifndef EXP_ENV_CONTEXT_OPTIONS_H
#define EXP_ENV_CONTEXT_OPTIONS_H

#include <stdbool.h>

#include "support/scalar.h"

/**
 * @brief Represents the mode the compiler is in. Used to specify the stopping
 * point of the compiler, and the produced artifact.
 */
typedef enum CompileMode {
    EXP_COMPILE_MODE_EXECUTABLE,
    // EXP_COMPILE_MODE_LIBRARY,
    EXP_COMPILE_MODE_OBJECT,
    EXP_COMPILE_MODE_ASSEMBLY,
} CompileMode;

/**
 * @brief Represents which intermediate or final artifacts to retain.
 */
typedef enum ArtifactRetentionFlag {
    EXP_ARTIFACT_RETAIN_IR       = 1u << 0,
    EXP_ARTIFACT_RETAIN_ASSEMBLY = 1u << 1,
    EXP_ARTIFACT_RETAIN_OBJECT   = 1u << 2,
} ArtifactRetentionFlag;

/**
 * @brief holds the options available that affect the compilation
 * of a given context.
 */
typedef struct Contextptions {
    u8   mode;
    u8   keep;
    bool prolix;
} ContextOptions;

#endif // !EXP_ENV_CONTEXT_OPTIONS_H
