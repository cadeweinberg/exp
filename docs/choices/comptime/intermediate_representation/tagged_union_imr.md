# Tagged-Union In-Memory Representation

This document explores an intermediate representation (IR) in which each
instruction is a tagged union, and each operand is also a tagged union. Unlike
the dense design in `dense_imr.md`, this design does not impose a fixed
instruction size. The goal is to let each instruction and operand express its
meaning directly, while examining the costs that creates for the rest of the
compiler.

The tag identifies which union member is active. An instruction tag selects
the operation and its operand layout. An operand tag identifies whether its
payload is an SSA value, constant, label, immediate, symbol, or another kind
of entity.

## A starting shape

A conceptual C representation could look like this:

```c
typedef enum OperandKind {
    OPERAND_SSA_VALUE,
    OPERAND_CONSTANT,
    OPERAND_BLOCK,
    OPERAND_SYMBOL,
    OPERAND_U64,
    OPERAND_I64,
    OPERAND_F64,
} OperandKind;

typedef struct Operand {
    OperandKind kind;
    union {
        uint32_t ssa_value;
        uint32_t constant;
        uint32_t block;
        uint32_t symbol;
        uint64_t u64;
        int64_t i64;
        double f64;
    } data;
} Operand;

typedef enum Opcode {
    OP_RETURN,
    OP_CALL,
    OP_LOAD,
    OP_ADD,
    OP_BRANCH,
} Opcode;

typedef struct Instruction {
    Opcode opcode;
    Operand *operands;
    size_t operand_count;
} Instruction;
```

This illustrates the tags and payloads, but is not necessarily a good final
layout. A pointer and count for every instruction add allocation and pointer
chasing. A practical form might use a common fixed operand array, a flexible
array member, or an instruction-specific payload union. The representation
should reflect the operations the compiler actually supports.

For example, a tagged instruction union might have an `ADD` variant with a
destination and two inputs, a `RETURN` variant with zero or one value, and a
`CALL` variant with a callee plus a variable-length argument list. This avoids
storing unused operand slots for short operations, but variants can have
different sizes and alignment requirements.

### Fixed inline operand capacity

A related variant gives every instruction a fixed number of inline operand
slots, while placing any excess or variable-length data in supporting
structures. The fixed capacity could be a small maximum shared by all
instructions, or operation-specific fields could provide exactly the common
operand count for each opcode.

For example, an instruction might contain an opcode, a result ID, and up to
three tagged operands inline. A call could store its callee and a few common
arguments there, then refer to an argument-array range for additional
arguments. A `phi` could similarly refer to a range of incoming edge/value
pairs. Fixed-arity arithmetic and comparison instructions would need no
separate operand allocation or pointer lookup.

This reduces pointer chasing in common operations compared with giving every
operand its own separately allocated object. It also makes basic traversal
more local: the instruction and its common operands are read together. The
tradeoff is that short instructions may carry unused slots if all opcodes
share one maximum capacity. Operation-specific union variants avoid some
wasted slots, but make generic traversal and mutation more opcode-aware.

The supporting storage needs a clear indexing scheme and update policy.
Offsets and counts into a function-level operand arena are compact, but
inserting or deleting entries can invalidate later ranges unless the arena is
append-only, segmented, or rebuilt. Pointers to separately allocated tails
avoid shifting ranges but reintroduce indirection and ownership concerns.
The compiler should measure how often operations exceed the inline capacity
before choosing its size.

## Instruction tags and operand tags

The instruction tag answers: **what operation is this, and which fields are
valid?** The operand tag answers: **what does this operand refer to, and how
should it be interpreted?** Keeping those roles explicit prevents the opcode
from having to encode every operand category.

An operand might represent:

- An SSA value ID, local to a function.
- A constant-pool ID.
- A basic-block ID.
- A symbol or global ID.
- A small immediate value.
- A type ID, if types are operands for some operations.
- A target-specific value in a later machine IR.

It may be useful to separate value operands from immediates. For example,
`ADD` could require two value operands, while `ADD_IMMEDIATE` could encode a
literal directly. Alternatively, one arithmetic opcode can accept either
tagged form and validate operand combinations during construction or
verification. The former makes operation semantics more explicit; the latter
can reduce opcode proliferation.

Tags should be validated. Invalid combinations such as a branch target tagged
as a floating-point value should be rejected by an IR verifier or prevented
by typed builder APIs. A union does not itself guarantee that the correct
member is read.

## Variable arity and operation-specific data

Tagged unions naturally accommodate operations with different shapes. A
return may use no operand or one value; a branch may have one target; a
conditional branch may have a condition and two targets; and a call may have
many arguments.

There are several layout choices:

- Store a pointer and count for variable-length operands on the instruction.
- Store operands in a block- or function-level arena and give the instruction
  a range into it.
- Give common operations inline fields and use an external range for uncommon
  variable-length data.
- Use per-opcode payload structs, including flexible storage for calls or
  other variadic operations.

Inline fields reduce indirection for common operations but make the largest
variant determine the size of the instruction union. External ranges keep
instructions smaller when variable data is rare, but require range management
when instructions are edited. A pointer-based design is simple to express,
but can scatter allocations throughout memory.

## Constants and immediate values

Tagged operands can directly hold integer or floating-point immediates. This
is convenient for construction and evaluation, but every operand must be large
enough for its largest supported member, plus a tag and alignment. If most
operands are small IDs, direct storage of wide values may increase memory use.

An alternative is to keep only small immediates inline and put larger or
shareable constants in a constant pool. The operand then carries either an
immediate payload or a constant ID. Pool ownership and lifetime still need to
be defined. If constants are shared or pools are merged, IDs must remain
stable or all references must be updated.

Pointers can fit in a union member, but an IR should be careful about storing
raw pointers as durable identifiers. Moving or serializing the IR, compiling
in parallel, or using arenas with phase-based lifetimes may invalidate them.
IDs or handles usually make ownership and remapping clearer.

## Values and register allocation

SSA value operands identify compiler values; they are not machine registers.
Definitions and uses can refer to function-local IDs, with type and use
information kept in value tables or derived by passes. Register allocation
later maps those values to machine registers, stack slots, or other locations.

An interpreter for the IR may have a separate runtime value representation,
such as a tagged union or a value table indexed by SSA ID. That runtime
representation need not be identical to the compile-time `Operand` union.
Compile-time operands identify entities in the program; runtime values hold
the data produced when the program executes.

## Basic blocks and control flow

Instructions should still be organized into basic blocks with explicit
terminators and a control-flow graph (CFG). A block can own an instruction
sequence, while branch operands carry block IDs. The CFG can store successor
and predecessor lists for analyses.

In SSA form, values crossing block boundaries need `phi` nodes or block
parameters. A tagged instruction can have a `PHI` variant, but the number of
incoming `(predecessor, value)` pairs may vary. It can store an array of pairs,
or refer to a range in a function-level edge-argument table. Passes that alter
the CFG must keep those incoming values consistent with the predecessor
edges.

## Editing and transformation model

The absence of a fixed instruction size makes ordinary vector operations
possible, but it does not settle how edits should work. A block can store a
vector of instruction records, with each instruction owning or referencing
its operands. This is straightforward to traverse, but insertion and deletion
can move records and invalidate pointers into the vector.

Possible storage strategies include:

- **Per-block vectors.** Simple iteration and local rewriting, with movement
  when the vector grows or elements are erased.
- **Instruction arena plus block order arrays.** Instructions live in stable
  slots; blocks store instruction IDs in execution order. Reordering updates
  the order array and traversal follows an extra level of indirection.
- **Chunked or segmented storage.** Reduces movement during edits, with more
  complex iteration and less uniform access.
- **Rebuilt output streams.** A pass emits a new sequence and associated
  metadata, which can simplify invariants at the cost of copying and remapping.

Stable instruction IDs are especially useful when side tables or passes retain
references across reordering. If IDs are array indices, deletion and reuse
need care; a generation counter or free-list policy can prevent stale handles
from silently naming a different instruction. Alternatively, keep stable IDs
only for values and blocks, and let instruction positions be temporary.

Inlining remains more than copying instruction records. The inliner must
remap the callee's local values and blocks, transfer or deduplicate constants,
rewrite branches and returns, and update CFG and metadata. Tagged operands
make the kinds explicit, but every operand kind that refers to a local entity
must participate in remapping.

## Frontend shape

A tagged-union IR does not require the parser to build a conventional
pointer-heavy AST. The parser could lower directly into IR, build a compact
syntax arena first, or use a hybrid. The choice depends on whether name
resolution, type checking, error recovery, and diagnostics need source-level
structure before lowering.

Direct emission can avoid some allocations, but nested expressions,
forward references, and structured control flow require temporary state or
patching. Source spans and debug locations can live in side tables keyed by
stable instruction or value IDs. A flexible IR representation should not
implicitly make source locations or syntax nodes part of every operand.

## Analyses, types, and metadata

The tagged union holds operation and operand data, but optimizations also need
relationships and metadata:

- Function and block tables, including CFG edges.
- Value definition and use information.
- Type IDs and operation-specific type rules.
- Constant pools and symbol tables.
- Source locations and debug metadata.
- Call graph and module-level information.

These may be stored in tables or computed as needed. Every pass that changes
operands, terminators, or blocks must state which analyses it preserves and
which it invalidates. An IR verifier can check opcode-specific arity, operand
tags, type constraints, definitions, and CFG consistency after transformations.

The tagged structure can make illegal states easier to avoid if construction
goes through typed APIs. If callers can freely set tags and union fields, it
can instead make invalid states easier to create. Encapsulation and
verification are therefore part of the representation design.

## Backend consequences

A tagged-union IR can serve as a target-independent optimization IR. The
backend can lower it into a target-specific machine IR whose instructions
represent addressing modes, implicit registers, condition-code effects, and
relocations. That machine IR may use a different representation and need not
share the same operand variants.

Keeping high-level and machine-level operands distinct avoids overloading one
union with every concept from the source language through final code
emission. It also gives the backend room to use compact target-specific forms
if profiling shows that instruction density matters there.

## Module and parallel compilation model

Function-local SSA values and block IDs work well with independently built
function IR. Module symbols, types, and constants can live in module tables;
function operands refer to them with IDs or handles. Workers can build
function bodies in local arenas while reading immutable module interfaces.

If instructions or operands contain pointers into worker-owned arenas, those
pointers must not outlive the arena or cross into another worker without a
clear ownership transfer. IDs make merging, serialization, and linking more
explicit, though they may require lookup tables. Imports, circular
dependencies, generics, and cross-module inlining still determine how module
interfaces are collected and resolved.

## Tradeoffs to measure

The tagged-union approach is attractive when explicit operand kinds, varied
operation shapes, and convenient IR construction matter. Its costs may include
larger instruction records, alignment padding, allocation overhead, pointer
chasing, and more complicated ownership for variable-length payloads.

Measure more than the size of `Instruction`:

1. Total bytes for instructions, operand storage, side tables, and allocator
   overhead.
2. IR construction and destruction time.
3. Traversal and analysis time for common optimization passes.
4. Time and complexity of insertion, deletion, replacement, and reordering.
5. Frequency of each instruction and operand variant.
6. Compile time and peak memory on representative source programs.
7. Cost of converting to the backend's machine representation.

Compare a pointer-rich per-instruction layout against an arena or inline
payload layout. They have the same tagged-union semantics but very different
locality and allocation behavior.

## Current working hypothesis

A plausible starting point is a function-local SSA IR with explicit
instruction variants, tagged operands, and typed builder APIs. Fixed-arity
common instructions can store operands inline in opcode-specific payloads;
variable-arity instructions can refer to ranges in an arena-owned operand
table. Blocks own instruction IDs in execution order, while values, blocks,
constants, symbols, types, and source locations use clearly scoped IDs or
handles.

This is a hypothesis, not a performance conclusion. The main question is
whether the clearer operation-specific representation and easier support for
varied operands justify the larger or more indirect data structures for the
compiler's actual passes.
