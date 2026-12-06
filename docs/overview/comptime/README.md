# Compile-Time Overview

This branch describes the intended process and boundaries of the compiler.
It answers how source input should become a compiled artifact. See the
[architecture overview](Architecture.md) for the pipeline.

Subsystem areas are grouped by their place in that process: source files,
compiler driver, scanning, semantic analysis, intermediate representation,
optimization, and code generation.
