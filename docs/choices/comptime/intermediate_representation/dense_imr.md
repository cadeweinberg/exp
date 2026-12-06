# Dense In-Memory Representation: An 8-Byte Instruction Design

This document explores one deliberately strict design constraint for a
compiler's intermediate representation (IR): **every instruction occupies
exactly 8 bytes**. The constraint is a starting point for examining the rest
of the compiler, not a claim that 8-byte instructions are automatically
faster or that this is the final representation.

The question is not only how to squeeze an opcode and operands into 64 bits.
It is what the rest of the compiler must look like when instructions are
compact, operands are usually IDs, and important information may live in side
tables or other structures.

## What the constraint buys, and what it costs

An 8-byte instruction gives a dense, contiguous instruction stream. A block
of 64 bytes can hold eight instructions, assuming the instruction array is
suitably aligned. Passes that scan instructions can make predictable memory
accesses, and copying or comparing an instruction is cheap.

The constraint does not make insertions and deletions free. Inserting into the
middle of one flat array still moves later instructions. Nor does density by
itself determine compile speed: decoding tags, following IDs, and consulting
side tables all have costs. The design should be judged by the operations the
compiler performs and measured on representative programs.

The central trade is therefore:

- Keep the instruction itself small and regular.
- Put larger, less common, or independently managed data elsewhere.
- Make the compiler's passes understand the relationships between
  instructions, blocks, values, and side tables.

## A starting encoding

One possible 64-bit layout is:

```text
 63                         48 47       40 39       32 31        0
+----------------------------+-----------+-----------+------------+
| opcode (16)                 | flags (8) | aux (8)   | payload(32)|
+----------------------------+-----------+-----------+------------+
```

This is only a sketch. It reserves 16 bits for the opcode, leaving 48 bits for
instruction-specific information. A common instruction could interpret those
bits as three 16-bit value IDs; another could use one 32-bit destination and
one 16-bit immediate plus flags. The `aux` and `flags` fields could instead be
incorporated into an opcode-specific format.

Another possible uniform format is:

```c
typedef struct Instruction {
    uint16_t opcode;
    uint16_t a;
    uint16_t b;
    uint16_t c;
} Instruction;
```

This is easy to inspect and gives three 16-bit fields, but it leaves each
field's meaning to the opcode. For example, `ADD dst, lhs, rhs` can use all
three as value IDs, while a branch might use `a` as a condition and `b`/`c` as
block IDs. A load might need a base value, an offset, and a result, or it might
need a separate memory-operand record.

This struct has a nominal size of 8 bytes with these fixed-width integer
members, but the implementation should still assert the size
(`_Static_assert(sizeof(Instruction) == 8, ...)`) and avoid C bitfields for the
serialized layout. Bitfield ordering and packing are implementation-defined.
If the exact bit representation matters, use explicit shifts and masks on a
64-bit integer or the four fixed-width fields above.

## IDs, ranges, and overflow

With 16-bit fields, a uniform three-operand format has a hard range of 65,536
encodable values per field. The compiler needs to decide what those IDs
identify and how functions exceeding that range are handled.

Possible policies include:

1. **Function-local IDs.** SSA values and basic blocks are numbered per
   function. This allows each function to use the full range independently
   and avoids global coordination.
2. **Reserved encodings.** Some field values identify immediates, constants,
   special registers, or absent operands. This reduces the available ID
   range.
3. **Extension records.** Instructions with wide operands refer to a side
   table. This keeps the common case dense but adds an indirection and makes
   the rare case more complex.
4. **Multiple instruction forms.** Reserve opcode ranges for formats with
   different field widths, such as three 16-bit IDs, a 32-bit immediate, or a
   pair of wide IDs.
5. **Explicit limit or splitting.** Reject, split, or otherwise handle
   functions that exceed a documented limit. A silent wraparound is never
   acceptable.

The choice should be driven by expected function sizes and by which operands
commonly need more than 16 bits. Opcode space is also a budget: opcode-specific
formats can recover flexibility, but make decoding more involved.

## Constants and immediates

Embedding all integer widths and floating-point values directly into each
operand does not fit a simple three-ID instruction. A dense design therefore
separates *small immediates* from *general constants*.

- Small integers can be encoded in an instruction-specific immediate form,
  perhaps sign-extended from 16 bits.
- Larger integers, floating-point values, strings, and addresses can live in
  a constant pool. An instruction carries a constant ID.
- Repeated constants can share one pool entry, though deduplication has its
  own construction cost and semantic constraints (for example,
  relocation-bearing addresses may not be freely shared).

The constant pool should have a clear owner and lifetime, likely a function or
module. If values are referenced by compact IDs, rewriting or merging the pool
must update those references or preserve stable IDs. This is one reason to
define the IR's ownership model before relying on integer handles.

## Values and register allocation

The 16-bit fields in the sketch are best understood as **IR value IDs**, not
machine registers. In SSA form, a definition creates a value ID and uses refer
to it. Those IDs are normally local to a function. They can be dense integers
assigned during construction, even if the source has many nested scopes.

Machine registers are chosen later by register allocation. Keeping the two
concepts separate allows early optimization passes to work with SSA values
without pretending the target has 65,536 physical registers. The backend may
map values to machine registers, stack slots, rematerialized constants, or
spilled locations.

An interpreter that executes the IR is a different design again. Its runtime
value storage may be a tagged union or a table indexed by value ID; that
representation does not need to be embedded in the 8-byte instruction. The
instruction identifies a value, while the interpreter/runtime defines how a
value is stored and interpreted.

## Basic blocks and control flow

Instructions should be grouped into basic blocks. A block has one entry and
ends in a terminator such as a branch, conditional branch, or return. The
function also owns a control-flow graph (CFG) describing successor and
predecessor relationships.

Block IDs can be function-local compact integers. Branch instructions refer to
block IDs, while block metadata records where each block's instruction
sequence is stored. This gives analyses an explicit graph without forcing
graph pointers into every instruction.

SSA values crossing block boundaries require `phi` nodes or an equivalent
block-parameter representation. A `phi`/block parameter associates incoming
values with predecessor edges. Its variable number of inputs does not fit
naturally in one fixed-width instruction, so likely choices are:

- A compact instruction refers to a side-table range of incoming `(block,
  value)` pairs.
- Block parameters are stored in a separate table keyed by block and
  parameter index.
- The IR uses a sequence of fixed-size instructions to encode the incoming
  pairs.

The first option is compact, but side-table ranges must remain valid when
blocks or edges change. The third is uniform, but larger `phi` nodes consume
more instructions. This choice affects SSA construction, CFG updates, and many
optimization passes.

## Editing and transformation model

An 8-byte instruction makes replacing one instruction with another same-size
instruction simple. It does not solve variable-length edits. The surrounding
representation should make insertion, deletion, and movement manageable.

Several structures can support this:

- **Per-block growable arrays.** Blocks own instruction vectors. Local
  rewrites are straightforward; moving blocks or maintaining stable
  instruction references needs care.
- **Function-wide instruction array plus block ranges.** Sequential traversal
  is simple and compact. Insertion may shift later instructions and require
  updating ranges.
- **Stable instruction storage plus an order array.** Store instructions in
  stable slots, and let each block's order array contain instruction IDs in
  execution order. Reordering updates the order array without moving the
  instruction records. Traversal adds an indirection, and moving an entry in
  a contiguous order array may still shift later IDs. If passes need to find
  an instruction's current position quickly, maintain an ID-to-position map
  and update it when the order changes. This can help scheduling or code
  motion passes that keep references to instructions while changing their
  order; it adds bookkeeping and is less useful if reordering is uncommon.
- **Chunked or segmented instruction storage.** Edits can avoid moving the
  whole function, at the cost of less contiguous traversal and more complex
  iteration.
- **Immutable pass snapshots or rebuilds.** A pass emits a new instruction
  stream and updated metadata. This simplifies invariants but can copy more
  data.

Stable instruction IDs are useful when metadata points to instructions, but
they should not be confused with physical array positions. If every insertion
shifts positions, any side table keyed by position must be updated.
Alternatively, restrict long-lived references to values and blocks, and treat
instruction indices as temporary cursors within a pass.

Function inlining is a useful stress case: it imports a callee's blocks,
values, constants, and control flow, then connects the new entry and returns to
the caller. A compact instruction format does not make that operation just a
byte splice. The inliner needs remapping tables for local value IDs and block
IDs, as well as updates to CFG and any side tables.

## Frontend shape

Avoiding a conventional heap-allocated AST is possible, but the parser still
needs a way to represent nested syntax and defer decisions until names and
types are known. An 8-byte final IR does not imply that every compiler phase
must use the same representation.

Possible frontend paths include:

1. Parse into a compact syntax arena or flat node array, then lower to the
   dense IR.
2. Parse directly into IR for constructs whose meaning is already known,
   while keeping temporary parser structures for unresolved or nested
   constructs.
3. Use a hybrid: retain a small syntax representation for declarations and
   expressions, then lower each function body into blocks and SSA values.

Direct emission can reduce intermediate allocation, but forward references,
nested control flow, error recovery, and source-level diagnostics require
bookkeeping. Source spans and debug locations should be stored in a side table
or compact location table, since they are valuable but not needed in every
optimization instruction.

## Analyses and metadata

The dense instruction stream is only one part of the IR. Useful compiler
passes may also need:

- Function and block tables, including block boundaries and CFG edges.
- Value definition and use information, or a way to compute it efficiently.
- Type information for values and operations.
- Constant and global symbol tables.
- Source locations and debug metadata.
- Call graph or module-level symbol information.

These structures should be designed with invalidation rules. If a pass changes
an instruction's operands, use-def chains may be stale. If it changes
branches, CFG edges and dominance information may be stale. A pass manager can
track which analyses a transformation preserves or invalidates.

It is not necessary for every analysis to be stored permanently. Some are
cheap enough to recompute, while others are expensive and useful across
several passes. The right choice depends on compile time, memory use, and
implementation complexity.

## Type checking and lowering

Type checking can operate on typed syntax before IR construction, or the IR
can carry type IDs in a parallel value table. Encoding a type in every
instruction operand wastes space when the type is a property of a value or
operation. A likely layout is:

- Instructions encode opcode and value/block/constant IDs.
- A function-local value table associates each SSA ID with a type ID and
  optional attributes.
- Type definitions live in a module-level type table.

This adds lookups during some passes. It also avoids repeating the same type
information at every use. The compiler must specify when an operation's type
is inferred from its operands and when it is recorded explicitly.

## Backend consequences

The dense IR should be a target-independent representation if it is intended
to support multiple backends. Machine instruction selection then maps
operations and types to target instructions. Register allocation maps SSA
values to machine resources, and scheduling orders machine instructions
subject to dependencies and target constraints.

These backend stages may need a different, richer representation than the
8-byte IR. For example, machine instructions can have target-specific
addressing modes, implicit operands, condition-code effects, and relocation
data. It is reasonable for lowering to produce a target-specific machine IR
with a different instruction size and layout. The 8-byte constraint need
only apply to the chosen high-level or mid-level IR unless the project
explicitly extends it.

## Module and parallel compilation model

Compact function-local IDs fit naturally with compiling function bodies
independently. A module-level symbol table can assign stable symbol IDs to
declarations; function-local IR refers to them through calls, globals, and
relocations.

Parallel compilation is easier when each worker owns its function or
source-file IR and its local allocation arenas. Shared state can be limited to
immutable or synchronized module interfaces, such as symbol and type
declarations. A final linking or module-IR phase resolves references.
Re-parsing the same source file to give every worker a complete environment is
usually avoidable if declarations are collected into an interface or
symbol-indexing phase first.

The precise arrangement depends on language semantics: imports, circular
dependencies, templates/generics, and cross-module inlining can all require
coordination. These are module-system questions rather than consequences of
the 8-byte instruction itself.

## Questions to answer in a prototype

Before fixing a bit layout, a prototype should establish:

1. Are IDs local to a function, block, or module? What realistic upper bounds
   are needed?
2. Which operations need three value operands, and which need immediates,
   symbols, types, or variable-length data?
3. How are large constants and `phi`/block parameters represented?
4. Are instructions stored in per-block vectors, one function-wide array, or
   another editable structure?
5. Which references must remain stable across transformations?
6. Which metadata and analyses are stored, and what invalidates them?
7. Does parsing lower directly, use a compact syntax form, or use a hybrid?
8. Is the dense IR for optimization, interpretation, or both?

Then compare realistic workloads on more than instruction traversal: total IR
memory, construction time, optimization time, time spent updating metadata,
code generation time, and total compile time. Also track how often extended
operands, side tables, and overflow paths are used. The constraint is useful
only if its whole-system costs are acceptable.

## Current working hypothesis

A plausible first design is a function-local SSA IR with 8-byte fixed-width
instructions, compact block IDs, and a separate value/type table, constant
pool, source-location table, and block metadata. Basic blocks own contiguous
instruction ranges during a pass, while edits are performed through
block-aware builders or rebuilt output streams. Rare wide operands and
variable-arity constructs use explicit side tables or alternate instruction
forms.

This is a hypothesis to implement and measure. It preserves dense scans while
making the surrounding structures explicit, and it avoids requiring evaluator
values, source locations, types, and machine registers to fit inside each
instruction.
