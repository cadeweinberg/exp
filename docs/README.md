# Documentation Guide

The documentation has three viewpoints, each split between compile time and
runtime:

- **Overview:** What should happen, and what is the intended architecture?
- **Choices:** What approaches could achieve it, and what are their tradeoffs?
- **Implementation:** How is the selected approach represented and built?

Within each viewpoint, `comptime` covers work performed while compiling a
program. `runtime` covers the execution model and services used by compiled
programs.

## Overview

### Compile time

- [Compiler architecture](overview/comptime/Architecture.md)
- [Project background](overview/comptime/Project.md)
- [Language specification](overview/comptime/source_files/Language.md)
- [Source grammar](overview/comptime/source_files/Grammar.md)

### Runtime

- [Runtime overview](overview/runtime/README.md)

## Choices

### Compile time

- [IMR design space](choices/comptime/intermediate_representation/IMR.md)
- [Dense 8-byte IMR](
  choices/comptime/intermediate_representation/dense_imr.md)
- [Tagged-union IMR](
  choices/comptime/intermediate_representation/tagged_union_imr.md)
- [Object-oriented IMR](
  choices/comptime/intermediate_representation/object_imr.md)
- [Code-generation strategy](choices/comptime/code_generation/Codegen.md)

### Runtime

- [Heap allocation choices](choices/runtime/heap/Heap.md)

## Implementation

### Compile time

- [Scanning](implementation/comptime/scanning/Scanning.md)
- [Semantic analysis](implementation/comptime/semantic_analysis/Analysis.md)
- [Target and code-generation references](
  implementation/comptime/code_generation/Targets/Targets.md)
- [x86 target](implementation/comptime/code_generation/Targets/x86/x86.md)

### Runtime

- [Runtime implementation area](implementation/runtime/README.md)

## Project tracking

- [Questions](QUESTIONS.md)
- [TODO](TODO.md)
