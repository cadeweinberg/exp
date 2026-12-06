<!--
 Copyright 2026 cade
 
 Licensed under the Apache License, Version 2.0 (the "License");
 you may not use this file except in compliance with the License.
 You may obtain a copy of the License at
 
     https://www.apache.org/licenses/LICENSE-2.0
 
 Unless required by applicable law or agreed to in writing, software
 distributed under the License is distributed on an "AS IS" BASIS,
 WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 See the License for the specific language governing permissions and
 limitations under the License.
-->

# Compiler Architecture: High-Level Overview

A compiler translates source code into a form that another system can execute.
For this project, the intended path is from source text to target assembly,
then through an assembler and linker to an executable. The compiler is a
pipeline of stages, with each stage turning one representation into another
and checking a different set of rules.

```text
source files
    |
    v
compiler driver and source management
    |
    v
scanning: lexing, then parsing
    |
    v
semantic analysis: names, declarations, and types
    |
    v
intermediate representation (IR)
    |
    v
optimization and lowering
    |
    v
code generation: target instructions or assembly
    |
    v
assembler
    |
    v
linker
    |
    v
executable
```

This is a conceptual pipeline, not a claim that every stage must be a separate
program or materialize a separate file. Some stages may be combined, and the
internal representations may change as the design develops. The boundaries
are useful because they identify responsibilities and make it possible to
replace or measure one part without redefining the entire compiler.

## 1. Driver and source management

The compiler driver accepts source files, options, and output settings. It
coordinates compilation, reports diagnostics, and decides whether to invoke
external tools such as the assembler and linker. A source manager owns or
indexes source text and provides file names, offsets, and line/column
information to later stages.

For multiple files, the driver also coordinates module interfaces and symbol
resolution. Independent function bodies or source files may be compiled in
parallel when their dependencies are known. Shared declarations and types
need a defined ownership and resolution model.

## 2. Scanning: lexing and parsing

The lexer converts characters into tokens such as identifiers, keywords,
operators, and literals. It handles whitespace and comments, and associates
tokens with source locations so errors can point back to the input.

The parser consumes tokens according to the language grammar. It checks
syntactic structure and identifies declarations, expressions, and statements.
Many compilers build an abstract syntax tree (AST) here. This project is
exploring whether parsing can instead construct a compact syntax form or lower
directly into an intermediate representation. Either way, the parser needs
enough temporary structure to handle nesting, forward references, and useful
error recovery.

## 3. Semantic analysis

Semantic analysis determines what parsed names and constructs mean. Typical
responsibilities include:

- Resolving names to declarations and checking scope rules.
- Checking types and validating operations and function calls.
- Checking control-flow constraints, such as valid returns.
- Collecting declarations needed for cross-file references.

This phase can operate on syntax structures, an IR, or a combination. The
architecture should make clear which checks happen before lowering and which
are represented as invariants of the IR. Diagnostics should retain links to
source locations through each transformation that needs to report an error.

## 4. Intermediate representation

The IR is the compiler's internal model of the program after parsing and
semantic checks. It gives later passes a representation suited to analysis,
transformation, and code generation. An IR may represent operations, values,
control flow, types, constants, and symbols.

The project is considering several instruction layouts, including dense
fixed-width instructions, tagged unions, and object-based instructions. Those
are alternative storage designs; they do not by themselves determine the
compiler's overall architecture. Regardless of layout, the IR needs defined
rules for values, basic blocks, control-flow edges, constants, source
locations, and mutation.

An IR may also have multiple levels. A source-oriented form can preserve
high-level operations, while a lower-level form can expose control flow and
machine-relevant details. Lowering between levels makes some optimizations
easier and separates language semantics from target-specific choices.

## 5. Optimization and lowering

Optimization transforms the IR while preserving program behavior. Early
passes can simplify expressions, propagate constants, remove unreachable or
unused work, and improve control flow. Later passes may specialize for a
target or prepare operations for code generation.

Lowering makes high-level constructs more explicit. For example, structured
loops may become branches and basic blocks, and abstract operations may become
operations that the target can implement directly. A pass must preserve the
IR's correctness rules and update or invalidate analysis data such as
definition-use information, dominance, and control-flow edges.

Optimization is optional in the sense that a correct compiler can generate
code without sophisticated optimization. It is not optional that each
transformation preserve the meaning of the program.

## 6. Code generation

Code generation maps the lowered program to a target. It commonly includes
instruction selection, register allocation, and instruction scheduling,
though the order and exact algorithms vary. Instruction selection chooses
target operations, register allocation assigns values to registers or stack
locations, and scheduling orders operations subject to dependencies and
target constraints.

The output may be assembly text or an object-file representation. The current
project notes describe macro expansion from IR instructions to assembly as a
starting strategy. A more capable backend may use a target-specific machine
IR between the language IR and final assembly.

## 7. Assembling and linking

The assembler translates assembly into object files containing machine code,
symbols, and relocation information. The linker combines object files and
libraries, resolves external symbols, applies relocations, and produces an
executable or another linkable artifact. These can be external tools; the
compiler's responsibility is to invoke them appropriately and report failures
clearly.

## Cross-cutting services

Several concerns span multiple stages rather than belonging to one pass:

- **Diagnostics:** preserve source locations and explain errors in source
  terms.
- **Memory ownership:** define lifetimes for tokens, IR objects, and analysis
  data, including cleanup after failed compilation.
- **Verification:** check invariants at stage boundaries and after complex
  transformations.
- **Target configuration:** keep target-specific rules available to codegen
  without leaking them unnecessarily into parsing and semantic analysis.
- **Parallelism:** define which data is local to a worker and which interfaces
  are shared or immutable.
- **Testing and measurement:** validate correctness at each boundary and
  measure total compile time and memory, not only an isolated representation.

## Working view of the architecture

The initial mental model is a sequence of transformations, from source text
through semantic analysis and IR to target code, followed by assembly and
linking. The architecture can evolve: the frontend may emit IR directly, the
IR may have multiple levels, and code generation may introduce its own
machine-level representation. Keeping stage responsibilities and invariants
explicit makes those changes easier to reason about.

