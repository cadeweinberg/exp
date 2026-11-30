# exp code and architecture review

This review covers revision `a94a31b` on Linux x86-64, from CLI argument
handling through parsing, type and lifetime analysis, x86-64 lowering, assembly,
linking, and the test harness. The first fixes should address the lexer’s
out-of-bounds read, the driver’s deletion of pre-existing files, and x86
lowering for wide `i64` immediates.

## Code findings

### P1 — Lexer reads beyond the source buffer

- [x] fixed, lexer has been modified internally so it does not read past the 
end of any view it is working with.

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

Compiling a scratch copy of `example.exp` with pre-existing `example.s` and
`example.o` overwrote both files and then removed them after linking. The
compiler derives intermediate names from the source and cleans up by pathname,
regardless of whether the file existed before the invocation.

Use invocation-private paths for temporary artifacts and clean them up on
success and failure. Keep explicitly requested output paths under the driver’s
control. Add an end-to-end test that checks the contents of pre-existing sibling
files after compilation.

Sources [context.c, path derivation](../exp/source/env/context.c#L58) ·
[emit.c, assembly output](../exp/source/codegen/x86/emit.c#L64) ·
[compile.c, cleanup](../exp/source/core/compile.c#L110)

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
crash can satisfy a fixture expecting status 1. The helper also proceeds after a
compiler exit with a nonzero status other than `EXIT_FAILURE`. Both behaviors
follow from source inspection.

Preserve normal exit and abnormal termination as distinct outcomes. Require
normal status zero from the compiler and normal termination from the generated
executable before comparing its status.

Sources [process.c, status handling](../exp/source/support/process.c#L50) ·
[test_exp.c, resource execution](../test/libexp_test/test_exp.c#L96)

### P2 — Debug configuration omits sanitizers

- [x] removed cmake generator expressions from configuration.
    Sanitize and Profile are now required to be specified if that build 
    configuration is desired.

The generated Ninja flags for a fresh Debug build contain no sanitizer flags.
The explicit Sanitize configuration includes them. CMake evaluates the `if()`
condition during configuration, where the `$<CONFIG:Debug>` expression is
unevaluated. The profiling condition has the same structure.

Apply configuration-specific options to targets using generator expressions and
check the generated compile and link flags for the supported configurations.

Source [CMakeLists.txt, build flags](../CMakeLists.txt#L48)

### CLI follow-ups

With no input, `exp` prints an error and returns status zero. The help text
advertises `-o`, but the option string excludes it. Correct the status and
resolve the output-option contract alongside artifact handling.

Source [cli_options.c, help and option parsing][source-4]

## Architecture recommendations

**Keep direct bytecode generation and validate the analysis boundary.** The
current language fits the direct parser-to-bytecode design, and the separate
machine instruction representation gives the backend a clear boundary. Verify
typed bytecode before lowering, starting with function termination, resolved
operand types, and supported return forms. Pass the current function explicitly
through inference. Nested inference currently replaces the single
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
status and cleanup. Artifact emission currently appears in both `Context` and
dedicated backend entry points. Consolidating that responsibility also gives the
resource harness a straightforward way to compile into isolated directories.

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
[compile.c, artifact cleanup](../exp/source/core/compile.c#L110)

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

- **Fresh GCC 16.2.1 and Ninja Debug build**. 15 of 15 CTest entries passed.
  Generated compile flags omitted sanitizers.
- **Fresh GCC 16.2.1 and Ninja Release build**. 15 of 15 CTest entries passed.
- **Explicit Sanitize build**. Build succeeded. LeakSanitizer could not run in
  the review environment, so leak checks remain unverified.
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
