# EXP development checklist

Use EXP to study how IR representation, lowering strategy, and allocation
affect compiler performance. Keep the current C and x86-64 implementation
as the baseline for comparisons.

## Current baseline

- [x] The compiler and resource fixtures use private temporary directories.
- [x] `-o` selects the primary artifact, with source alias checks.
- [x] Coverage instrumentation works with CTest and `gcovr`.
- [x] µnit is available in the test support library.
- [x] The renamed `exprt` and `expt` build works with the existing suite.

## Next milestone — Discoverable compiler fixtures

- [ ] Make building the test target also build the compiler and the runtime
  archives required by resource fixtures.
- [ ] Convert one existing unit suite to µnit. Add stable test listing and
  exact-name selection, then register the discovered cases with CTest.
- [ ] Give the fixture runner separate compiler and program outcomes.
  Capture stdout and stderr, and distinguish exit status, signal, and launch
  failure. Keep each fixture isolated in its own temporary directory.
- [ ] Register one fixture for each outcome: compile success, compile failure,
  program success, and program failure. Verify that a result above 255 can be
  tested through stdout and that an unexpected signal fails the test.
- [ ] Replace filename-encoded expectations with explicit fixture entries.
  Migrate the remaining unit tests and verify per-case reruns and CI reporting.
- [ ] Add a repeatable coverage report over the registered suite. Use uncovered
  behavior to guide tests for parsing, type inference, values, registers, and
  context ownership.

See [Testing direction](testing-direction.md).

## Error reporting and cleanup

- [ ] Return recoverable internal failures to the driver so it can clean up.
  Preserve the original failure and report cleanup errors alongside it.
- [ ] Collect multiple user diagnostics and internal errors. Decide where
  the collection lives and when each stage can safely continue.
- [ ] Test diagnostic identifiers and source spans. Use exact text tests for
  the diagnostic formatter.
- [ ] Add regressions for missing CLI input, function fallthrough, wide
  `i64` immediates, and preservation of sources and sibling artifacts.

## Target-independent IR and input

- [ ] Put instruction traversal, creation, and mutation behind an IR API.
  Start with one function that passes through parsing, analysis, lowering,
  and IR emission using that API.
- [ ] Expose IR emission through the driver. Round-trip one function through
  canonical text and verify that formatting it twice gives identical output.
- [ ] Develop the [grammar draft](grammar.md) into a target-independent
  input format for instructions, basic blocks, types, and metadata, including
  debug information. Define how a separate frontend hands IR to EXP.
- [ ] Introduce a target-lowering interface and adapt x86 lowering to it.
  Keep the dispatch mechanism open until the required operations are clear.

## Research experiments

- [ ] Establish repeatable workloads, correctness checks, and profiling runs.
- [ ] Compare object-based IR with fixed-length bytecode using the same API.
- [ ] Compare lowering strategies and allocators one change at a time.
- [ ] Record build settings and measurements for each variant.

## Design questions to revisit

- Which boundaries would benefit from separate libraries or a pass manager?
- Where should translation-unit ownership, tuple storage, and lifetime
  analysis results live?
- Which integer widths and target layout queries belong in the IR contract?
- What should EXP emit directly, and which runtime and linking responsibilities
  should belong to the frontend?
- Which lexer, instruction encoding, and naming changes support a concrete
  requirement or experiment?

See the [architecture review](code-and-architecture-review.md) for the
original findings, verification results, and research rationale.
