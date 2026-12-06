# Object-Oriented In-Memory Representation

This document explores a classic object-oriented (OOP) representation for a
compiler's intermediate representation (IR). Each instruction is a complete
object, with an opcode and operand list, and pointers connect instructions to
related data structures such as operands, blocks, values, and control-flow
edges.

Unlike the dense design in `dense_imr.md`, this approach does not constrain
instruction size. Unlike the tagged-union design in `tagged_union_imr.md`, it
can represent each instruction and operand as a separate object with its own
type and behavior. The central question is how much this explicit structure
helps development and transformation, and what it costs in memory, allocation,
and traversal.

## A starting shape

A conceptual design might use a base instruction type with subclasses for
operations, plus separately allocated operands:

```cpp
struct Operand {
    virtual ~Operand() = default;
};

struct ValueOperand : Operand {
    Value *value;
};

struct ConstantOperand : Operand {
    Constant *constant;
};

struct Instruction {
    Opcode opcode;
    BasicBlock *parent;
    std::vector<Operand *> operands;
    Instruction *previous;
    Instruction *next;
};

struct BasicBlock {
    Function *parent;
    Instruction *first;
    Instruction *last;
    std::vector<BasicBlock *> predecessors;
    std::vector<BasicBlock *> successors;
};
```

This is only a sketch. An implementation might use subclasses such as
`AddInstruction`, `CallInstruction`, and `BranchInstruction`, each with
operation-specific fields and methods. It might also use a common instruction
class with an opcode and a general operand list. Those are meaningful variants
of the OOP approach: subclasses make operation structure explicit, while a
generic class reduces the number of concrete types.

## Object boundaries and ownership

The representation needs an ownership model for every object. A function
might own its blocks, blocks might own instructions, and a module might own
types, constants, and symbols. Operands can either be owned by instructions or
stored inline as objects within an instruction. Values are often referenced
by operands but owned by a function-level table or arena.

Raw pointers make navigation direct, but ownership by pointer is ambiguous
unless documented. A pointer may be owning, borrowed, weak, or valid only for
one compiler phase. Deleting an instruction can leave dangling pointers in
use-def lists, debug metadata, CFG edges, or pass worklists. Smart pointers,
arenas, and explicit handles can clarify lifetime, though each changes the
cost and complexity of access.

An arena can allocate many instruction and operand objects cheaply and free
them together. It reduces per-object allocation overhead, but individual
deletion may not reclaim storage. Transformations can mark objects dead and
compact later, or rebuild a function in a new arena. If pointers are used
across arena moves or rebuilds, they must be remapped.

## Instruction and operand design

There are two broad ways to express an instruction's operands:

- A generic instruction stores an opcode and a vector of operand pointers.
- Operation-specific subclasses store typed fields such as destination,
  left input, right input, or branch targets.

The generic form makes iteration and generic passes uniform, but callers must
validate operand count, kind, and ordering for each opcode. Subclasses can
provide typed accessors and reject invalid combinations earlier, but passes
may need type switches, visitors, or virtual methods to handle all operations.

Operands can likewise be objects such as `ValueOperand`, `ConstantOperand`,
and `BlockOperand`. This makes the operand kind explicit through the dynamic
type. It also means a common use may involve following several pointers: from
the block to the instruction, from the instruction to the operand object, and
from the operand to the value or constant. Inline operand fields or tagged
unions can reduce those hops while preserving explicit kinds.

The design should avoid duplicating information without a reason. For
example, an operand object's dynamic type may already identify its kind, so
storing a separate kind tag could be redundant. Conversely, an explicit tag
can simplify serialization, debugging, or dispatch without relying on runtime
type information.

## Traversal and locality

Pointer-linked instructions support local insertion and removal without
shifting later instructions. Walking a block follows `next` pointers. If each
instruction, operand, and value is separately allocated, traversal can jump
between distant memory locations. This may increase cache misses and make
prefetching less effective compared with arrays or arena-backed contiguous
storage.

The locality cost depends on allocation strategy. Allocating objects from
per-function or per-block arenas can place related records closer together.
Storing operands inline in instruction objects avoids a separate pointer hop.
Grouping objects by kind can improve scans that process one kind at a time.
These choices retain object identity while reducing some pointer chasing.

An OOP representation is not necessarily a linked list. Instructions can be
objects stored in a vector, with pointers between other structures, or objects
in an arena plus block-local order arrays. The key choice is whether traversal
follows physical adjacency, explicit links, or both.

## Editing and transformation model

Linked instructions make inserting or removing one instruction from a block
straightforward: update neighboring links and the block's endpoints. The
instruction object keeps its address, which can help worklists and metadata
retain references while order changes. However, every related pointer and
analysis must still be updated when the instruction's meaning or relationships
change.

Common transformations have distinct costs:

- **Replacement.** Mutate the existing object or allocate a new instruction
  and redirect users and metadata. Keeping identity is convenient but can
  confuse references if the instruction's semantics change substantially.
- **Insertion and deletion.** Update links and block endpoints. Clean up or
  invalidate operand objects, use-def chains, debug locations, and pass
  references as needed.
- **Reordering.** Relink instructions. Dependencies and scheduling constraints
  still need to be checked by the pass.
- **Inlining.** Allocate or clone instructions, then remap callee-local values,
  blocks, constants, and symbols. Pointer-rich structure does not remove the
  need for this remapping.

Stable object addresses are not the same as stable semantic identity. A
deleted object may still be referenced, and a reused arena slot may appear to
be the old object. Generation-counted handles or explicit invalidation can
help detect stale references.

## Basic blocks, values, and control flow

Blocks can own linked instruction sequences and maintain predecessor and
successor lists. Branch instruction objects point to target blocks. This makes
navigation explicit, but CFG updates must keep branch operands and edge lists
consistent. A verifier can check that terminators and CFG relationships agree.

In SSA form, a value can be an object with a defining instruction and a list
of uses. Each use may point to an operand object, which points back to the
value. This bidirectional structure makes use replacement and def-use walks
convenient, but every mutation must maintain both directions. Alternatively,
use lists can be computed when needed to reduce persistent bookkeeping.

`phi` nodes or block parameters can be objects with a variable number of
incoming `(predecessor, value)` pairs. Pointers make those pairs direct to
follow, while CFG changes still require updating the incoming set. The
representation must define whether a `phi` input is keyed by predecessor block
or by a specific CFG edge, especially if multiple edges connect the same
blocks.

## Frontend shape

An object-oriented IR does not dictate the parser's representation. The
frontend can construct instruction objects directly, lower from a compact
syntax tree, or use a hybrid. Direct construction may avoid a separate full
AST, but source-level name resolution, type checking, error recovery, and
diagnostics may still need temporary structures.

Source locations can be fields on instructions or entries in a side table.
Embedding locations makes them easy to access but increases every instruction
object, including ones where a location is not needed after parsing. Side
tables can be keyed by stable instruction handles, provided deletion and
cloning update those mappings.

## Analyses and metadata

Objects and pointers make relationships explicit, but do not eliminate the
need for analysis data. The compiler may still maintain:

- Definition-use chains for SSA values.
- CFG predecessor and successor lists.
- Dominator trees, loop information, and liveness data.
- Type information and constant pools.
- Source locations and debug metadata.
- Call graph and module symbol information.

Some of these can be represented as objects connected by pointers; others are
more naturally arrays, bitsets, or maps indexed by value or block ID. A
hybrid is reasonable. Each pass should state which relationships it updates
and which cached analyses it invalidates. A verifier should check object
ownership, parent links, instruction ordering, operand arity and kinds,
use-def consistency, and CFG consistency.

## Type checking and operation APIs

Operation-specific instruction classes can expose typed APIs. An
`AddInstruction` can require two value operands and a result type, while a
`BranchInstruction` can require a block target. This can make malformed IR
harder to construct and improve code readability.

The tradeoff is a larger class hierarchy and more dispatch machinery. Adding
an opcode may require a new subclass, visitor cases, cloning logic, printing,
serialization, and backend lowering. A generic opcode-plus-operands object
centralizes storage but pushes correctness checks into builders and
verifiers. The project should consider how often operations change and how
many passes need operation-specific behavior.

## Backend consequences

The OOP representation can be target-independent, with lowering producing
target-specific instruction objects later. Machine instruction objects may
need explicit register operands, addressing modes, implicit uses and defs,
condition-code effects, and relocation records.

Using object hierarchies through the entire backend can make target operations
readable, but may add allocation and dispatch costs in frequently traversed
passes. A backend can instead lower to compact target-specific arrays after
high-level optimization. The best boundary depends on whether ease of
transformation or dense iteration dominates each phase.

## Module and parallel compilation model

Function-owned arenas allow workers to build independent IR without sharing
instruction allocation. Shared module data, such as symbols and types, can be
immutable interfaces or use synchronized ownership. Cross-function pointers
need clear lifetime rules, particularly when modules are merged, serialized,
or unloaded.

IDs or handles can be safer than raw pointers for references that cross
function or module boundaries. They also make linking and remapping explicit.
The OOP design can use pointers for local relationships and IDs for durable
external references, rather than requiring one reference style everywhere.

## Tradeoffs to measure

The object-per-instruction approach can make local mutation, navigation, and
operation-specific APIs feel direct. Its likely costs include object headers,
alignment and allocator overhead, pointer chasing, virtual dispatch, and
bookkeeping to preserve relationships after edits. These costs depend heavily
on whether objects are separately allocated, arena-allocated, or grouped in
contiguous storage.

Measure more than the number of instruction objects:

1. Total memory for objects, operands, links, allocator metadata, and side
   tables.
2. Construction and destruction time.
3. Sequential pass traversal and random relationship lookup time.
4. Cost of insertion, deletion, replacement, and reordering.
5. Number of allocations and cache behavior under representative workloads.
6. Complexity of maintaining use-def chains and CFG edges.
7. Total compile time and peak memory.

Compare separately allocated objects with arena-backed objects and inline
operand storage. These share the object model but can behave quite differently.

## Current working hypothesis

A plausible prototype uses function-local arenas for instruction and value
objects, explicit basic-block ownership, and stable handles for references
that outlive a local transformation. Common fixed-arity operands could be
stored inline in instruction objects, while variable-arity operations use
arena-owned arrays. Blocks maintain instruction links or order arrays, and
analysis structures are added only where passes benefit from them.

This is a hypothesis to measure. The central question is whether object
identity and explicit relationships reduce the complexity of real compiler
passes enough to justify the memory and traversal costs.
