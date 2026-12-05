# EXP testing direction

EXP should keep a test suite that can serve as a correctness baseline while
the compiler changes its IR representation, lowering strategy, or allocator.
Most tests should assert observable behavior or a documented compiler
contract. Coverage should show where those contracts are under-tested.

## µnit and CTest

Migrate the existing C unit tests and compiler fixtures to µnit. Use its
assertions and parameterized tests for focused cases, and keep CTest as the
entry point for local runs, coverage, and CI. The current build includes µnit
in the test support library and still registers the hand-written suites.
See [test support](../test/expt/CMakeLists.txt) and
[CTest registration](../test/tests/CMakeLists.txt).

Declare each resource fixture in one C registration table. Build the dynamic
`MunitTest` array from that table, with one stable name per fixture, such as
`/resource/tuple/constant`. Keep fixture metadata and names alive for the
duration of the test run. The table gives each fixture explicit expectations,
while the shared runner handles execution, reporting, and cleanup.

Give the test executable a listing command and exact-name selection. Listing
should produce stable names without executing tests. Selecting an unknown
name should return a failure. Use exact selection for CTest because the
vendored µnit selector accepts prefixes. Have CMake discover the cases from
the built executable and refresh the registration when the executable or
fixture inventory changes. CTest can then report and rerun each fixture
individually and produce JUnit results for CI.

## Fixture outcomes and output

Record compiler execution and generated-program execution as separate steps.
Each step can specify its expected termination and output. A fixture opts
into running the generated program after a successful compile.

| Fixture | Required outcome |
| --- | --- |
| Compile succeeds | Normal compiler exit with status zero |
| Program succeeds | Successful compile and normal program exit with zero |
| Compile fails | Expected compiler failure and diagnostic |
| Program fails | Successful compile and expected program failure |

For each step, distinguish a normal exit, a terminating signal, and a launch
failure. An expected nonzero exit must still be a normal exit. Include the
actual outcome and captured output in failure reports.

Capture stdout and stderr separately. Use program stdout for computation
results, including full-width integers printed as text. This removes the
eight-bit limit of using exit status as the computed result. Select a
supported way for fixtures to print results and cover a value above 255
during the migration. Compare stderr or an emitted artifact when that stream
or file is part of the fixture's contract. Keep short expectations in the
table and use golden files for longer output whose text is itself a contract.

Run each fixture in a private temporary directory and clean up after
compilation, execution, and comparison failures. Keep the original fixture
name available for reports. The current
[fixture runner](../test/expt/test_exp.c) already isolates compiler inputs and
outputs in temporary directories.

## Stable diagnostic expectations

Use a stable diagnostic identifier and, where relevant, a source span or
other structured fields. The existing `ERROR_*` codes are a starting point.
For example, a malformed tuple type can assert
`ERROR_PARSER_EXPECTED_TYPE` at the closing parenthesis. The message wording,
color, caret layout, and temporary source path can evolve independently.

Build a minimal fixture for each supported diagnostic code. Require ordering
or an exact diagnostic count for cases that test recovery, suppression, or
ordering. Use dedicated formatter tests for exact rendered text. If a
formatter expectation includes a temporary path, normalize that path
explicitly while preserving the rest of the output.

Parser and analysis tests can inspect structured records directly. When EXP
has a machine-readable CLI diagnostics format, the fixture runner can use
those same expectations end to end. This follows the planned error API,
which will support multiple diagnostics from one compilation.

## IR and assembly expectations

- **Program behavior.** Prefer running the generated program when the
  invariant is a computation. A wide-integer addition fixture should assemble
  successfully and print the full expected result. Register choice and
  instruction selection can vary.
- **IR properties.** Assert through the IR API or a verifier. Examples include
  a block having a terminator and a call carrying the expected argument types.
  Run these checks across IR representations as those become selectable.
- **Canonical IR text.** Test that reading and writing preserves IR semantics
  and that formatting canonical output again produces identical text. Use
  exact text when the canonical format is the contract.
- **Target-specific requirements.** Assert ABI behavior, instruction legality,
  or a required artifact property where that is the purpose of the test.
  For ABI cases, an independently assembled caller or callee can catch
  mismatches that two EXP-generated functions would share.

## Coverage and migration

1. [ ] Convert one existing unit suite and establish the µnit listing and
   exact-selection contract with CTest.
2. [ ] Add a fixture for each of the four outcomes. Include a result above
   255 and verify that an unexpected signal fails a normal-exit expectation.
3. [ ] Migrate the filename-encoded resource fixtures to explicit
   expectations, then convert the remaining unit suites.
4. [ ] Add diagnostic fixtures as structured records become available.
   Prioritize parser and inference failures, then use focused unit tests for
   values, register mappings, and context ownership.
5. [ ] Verify discovery, per-case reruns, CI reporting, and the full suite
   under Sanitize and Coverage. Keep coverage reporting informational while
   building the baseline.

Run the same registered suite for coverage. Make the report useful at both
the aggregate and file level, then choose new cases based on untested
contracts and error paths. Use the same behavioral fixtures across research
variants, and collect performance measurements in a separate run.
See the [architecture review](code-and-architecture-review.md) for the
coverage proposal and the research checklist.
