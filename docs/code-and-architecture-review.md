# exp code and architecture review

The original review covered revision `a94a31b` on Linux x86-64. This document
tracks follow-up work through `9ac991a`. The primary goal moving forward is
to use EXP to study how compiler architecture choices affect performance.

## Continuing work checklist

### Research infrastructure and experiments

- [ ] Use the current direct-to-bytecode implementation as a baseline.
  Build a repeatable profiling suite with representative workloads and record
  the build configuration, workload, and measurements for each run.
- [ ] Define an IR API for creating, inspecting, and modifying instructions,
  basic blocks, and related metadata. Migrate parser, analysis, optimization,
  and codegen callers so they can work independently of the storage layout.
- [ ] Make IR implementations selectable at build time through preprocessor
  defines or an equivalent build option. Run the same correctness checks and
  profiling workloads across configurations and collect comparable data.
- [ ] Compare AST or object-based IR with fixed-length bytecode instructions.
- [ ] Compare lowering strategies through the target-lowering interface.
- [ ] Compare memory allocators and document which allocations each
  configuration controls. Record the compiler support needed for each
  experiment as new research questions arise.

### Target-independent input and canonical IR

- [ ] Define a lower-level, target-independent grammar for instructions,
  basic blocks, and the metadata needed to produce build artifacts, including
  debug information.
- [ ] Define the handoff from a separate language frontend. The frontend
  produces target-independent IR for EXP to lower and emit as build artifacts.
- [ ] Emit IR in a canonical textual format. Use the reader and writer to
  format incoming IR, and test that reading canonical output preserves the IR
  and formatting it again produces identical text.

### Target lowering backends

- [ ] Define an interface for lowering target-independent IR to target-specific
  IR. A `Codegen` struct with function pointers and backend-owned state is one
  option. The exact dispatch mechanism is open.
- [ ] Adapt x86 lowering to the interface first. Use the same driver and pass
  infrastructure when adding another backend or lowering strategy.

### Error reporting and cleanup

- [ ] Introduce an internal error mechanism for failures the driver can handle.
  Propagate failures from stages and support APIs so the driver can release
  resources and remove temporary artifacts before returning.
- [ ] Collect multiple user-facing diagnostics and internal errors during a
  compilation. Decide where the collection lives and whether it is a vector,
  list, or another structure. Preserve collected diagnostics when a stage
  has to stop.
- [ ] Preserve the original failure and report cleanup failures alongside it.
  Distinguish subprocess exit codes, signals, and launch failures.

### Existing review follow-ups

- [ ] Fix x86 lowering for wide `i64` immediates and verify machine operands
  before emission.
- [ ] Define and diagnose function fallthrough in the current input language.
- [ ] Return a failing exit status when the CLI receives no input.
- [ ] Add regressions for artifact preservation and source alias rejection.
- [ ] Add the reporting-only coverage target described below.

## Code findings

### P1 — Lexer reads beyond the source buffer

- [x] Fixed the lexer lookahead bounds. Follow-up sanitizer runs did not
  reproduce the original read.

AddressSanitizer reported a heap-buffer-overflow in both the parser test and the
end-to-end compiler test on the existing
[line-comment fixture](../test/resources/comment/line_comment.123.exp). The
comment scanner dereferences the cursor before testing for EOF. The next-byte
helper also checks the current cursor before reading one byte ahead. The file
loader can allocate exactly the source length, so the lexer cannot assume a
readable sentinel.

Make lookahead honor the input length inside the lexer helpers, and cover EOF at
token boundaries with length-delimited buffers.

Sources [lexer.c, lookahead helpers and whitespace scanner][source-1] ·
[string.c, file loader](../exp/source/support/string.c#L107)

### P1 — A normal compile deletes pre-existing sibling artifacts

- [x] The compiler and fixture runner use private temporary directories.

The original compiler overwrote pre-existing sibling `example.s` and
`example.o` files and removed them after linking. Add a regression test
that checks the contents of both files after compilation.

Sources [compile.c, path derivation](../exp/source/core/compile.c#L223) ·
[compile.c, cleanup](../exp/source/core/compile.c#L382)

### P1 — Wide i64 addition fails at assembly time

The compiler accepts `fn main() { return 1 + 2147483648; }`, but GNU `as`
rejects the emitted `addq` operand. The lowering emits the full literal as an
immediate. The instruction accepts a sign-extended immediate of at most 32 bits.

Materialize out-of-range literals in a register and share operand legality
checks across arithmetic lowering. Test values on both sides of the signed
32-bit boundaries and check the full 64-bit result where possible.

Source [add.c, immediate addition][source-2]

### P2 — A function without a return aborts the compiler

`fn main() {}` passes parsing and triggers an assertion in `type_of_function()`
in the Debug build. Inference completes with a null return type when it sees no
return instruction.

Define the fallthrough rule in analysis. Emit a source diagnostic if a return is
required, or lower an implicit return if the language permits one. Cover both
empty bodies and nonempty bodies without a return.

Sources [parser.c, block parsing](../exp/source/scanning/parser.c#L384) ·
[infer_types.c, return inference](../exp/source/analysis/infer_types.c#L353) ·
[type_of.c, function type construction][source-3]

### P2 — The test harness can accept a crash as exit status 1

The subprocess API maps abnormal termination to `EXIT_FAILURE`. The resource
harness compares that same integer with the program’s expected exit status, so a
crash can satisfy a fixture expecting status 1. The fixture runner now
requires a successful compiler exit before running the generated program.

Preserve normal exit and abnormal termination as distinct outcomes. Require
normal status zero from the compiler and normal termination from the generated
executable before comparing its status.

Sources [process.c, status handling](../exp/source/support/process.c#L50) ·
[test_exp.c, resource execution](../test/libexp_test/test_exp.c#L96)

### P2 — Build instrumentation selection

- [x] Select `Sanitize` and `Profile` as explicit build configurations.

The original CMake branches mixed configure-time conditions with generator
expressions. The fix selects instrumentation with `CMAKE_BUILD_TYPE`.

Source [CMakeLists.txt, build flags](../CMakeLists.txt#L48)

### CLI follow-ups

- [x] `-o` overrides the primary artifact path. The driver rejects an output
  that aliases the source.
- [ ] With no input, `exp` prints an error and returns status zero.

Sources [cli_options.c, help and option parsing][source-4] ·
[compile.c, source alias check](../exp/source/core/compile.c#L174)

### Memory ownership

- [x] Fixed the reported leaks in local and type destruction, the parser and
  byte-copy tests, and malformed tuple parsing. The expected-type diagnostic
  now lets malformed tuple types reach driver cleanup.

## Architecture recommendations

**Validate the analysis boundary.** Use direct bytecode generation as the
research baseline. Verify target-independent IR before lowering, starting
with function termination, resolved operand types, and supported return forms.
Pass the current function explicitly through inference. Nested inference
currently replaces the single
`Context.current_function` pointer, and leaving the nested function clears it.
Explicit function state would support deliberate dependency traversal and cycle
diagnostics.

Sources [compile.c, stage entry points](../exp/source/core/compile.c#L65) ·
[infer_types.c, label dependency inference][source-5] ·
[context.c, current function state](../exp/source/env/context.c#L298)

**Check machine instructions before GAS emission.** Share rules for immediate
widths, register constraints, and legal memory operands across the existing
per-opcode lowerers. A verifier before emission can catch invalid operand
combinations closer to their source. Extend backend coverage with wide integers,
spills, and values live across calls. Exit-code-only fixtures observe only the
low eight bits of the result.

Sources
[add.c, operand selection](../exp/source/codegen/x86/instruction/add.c#L32) ·
[instruction.c, operand emission][source-6] ·
[test_exp.c, result comparison](../test/libexp_test/test_exp.c#L110)

**Put artifact ownership in the driver.** Keep translation-unit state in
`Context` and have the driver supply output destinations and manage subprocess
status and cleanup. The driver and fixture runner now isolate temporary
artifacts. Artifact emission still appears in both `Context` and dedicated
backend entry points.

Sources [context.c, artifact emission](../exp/source/env/context.c#L135) ·
[codegen.c, x86 backend entry point][source-7] ·
[test_resources.c, fixture discovery][source-8]

**Return operational errors to the driver through a shared internal API.** The
current directory helpers follow the file I/O convention of panicking on
failure. A future refactor can introduce a shared result type for filesystem and
subprocess operations. Capture the operation, any relevant path, and the system
error code at the failure site. For subprocesses, carry the exit status or
terminating signal separately. The driver can then run cleanup on every exit
path, report the original failure, and include cleanup failures as secondary
diagnostics. Keep panics for violated internal invariants. Temporary directory
creation and artifact cleanup are useful first callers for this API because both
already have clear ownership boundaries.

Sources [io.c, file operations](../exp/source/support/io.c#L32) ·
[process.c, child status handling](../exp/source/support/process.c#L45) ·
[compile.c, artifact cleanup](../exp/source/core/compile.c#L382)

## Proposal for a reporting-only coverage target

Add a dedicated GCC `Coverage` build configuration and a `coverage` build
target. The target builds the compiler and tests, runs the existing CTest suite
once, and prints the percentage and counts of production C lines exercised. The
initial report establishes a baseline without a minimum coverage threshold.

```sh
cmake -S . -B build/Coverage -G Ninja -DCMAKE_BUILD_TYPE=Coverage
cmake --build build/Coverage --target coverage
```

1. Compile production C with `--coverage -O0 -g` and link both the compiler and
   test executables with `--coverage`. Unit tests call `exp_common` directly,
   while resource tests launch the compiler as a subprocess. Keep coverage
   instrumentation in its own build configuration.
2. Clear stale `.gcda` counters in the coverage build before each run, then use
   `gcovr` to summarize line coverage for C sources under `exp/source/`.
   Exclude test code, generated sources, and runtime assembly from the initial
   metric. Require `gcovr` only for coverage builds.
3. If CTest fails, still print the coverage summary, mark it as coming from a
   failing run, and return a failing status from the target. A low percentage
   alone leaves the target successful.

The aggregate summary should show covered lines and total instrumented lines
alongside the percentage. Once a baseline is available, per-file or branch
coverage can guide follow-up tests.

## Verification

The leak-fix follow-up passed all 17 CTest entries in an unsandboxed
`Sanitize` build with ASan, UBSan, and LeakSanitizer enabled. The malformed
tuple type check reported the expected-type diagnostic, exited with status 1,
and removed its temporary directory without a leak report.

At the original review revision:

- **Fresh GCC 16.2.1 and Ninja Debug build**. 15 of 15 CTest entries passed.
  Generated compile flags omitted sanitizers.
- **Fresh GCC 16.2.1 and Ninja Release build**. 15 of 15 CTest entries passed.
- **Explicit Sanitize build**. Build succeeded. LeakSanitizer could not run
  inside the sandbox used for that run.
- **Sanitize CTest with `ASAN_OPTIONS=detect_leaks=0`**. 13 of 15 entries
  passed. `parse_tests` and `resource_tests` both reported the lexer
  out-of-bounds read.
- **Scratch CLI checks**. Confirmed sibling artifact deletion, wide-addition
  assembler failure, empty-function assertion, and zero exit status for missing
  input.

[source-1]: ../exp/source/scanning/lexer.c#L85
[source-2]: ../exp/source/codegen/x86/instruction/add.c#L123
[source-3]: ../exp/source/intrinsics/type_of.c#L45
[source-4]: ../exp/source/env/cli_options.c#L53
[source-5]: ../exp/source/analysis/infer_types.c#L169
[source-6]: ../exp/source/codegen/x86/imr/instruction.c#L114
[source-7]: ../exp/source/codegen/x86/codegen.c#L160
[source-8]: ../test/libexp_test/test_resources.c#L20
