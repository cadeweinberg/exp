# Project Background

This page records the motivation and early ideas behind the language. For the
compiler pipeline, see the [architecture overview](Architecture.md). For the
current language definition, see the
[language specification](source_files/Language.md).

## Language motivation

The language idea began after I wrote my first interpreter. I followed a book
that used lambda calculus to explain computation, then wrote a small lambda
calculus calculator with integers as its only scalar type and functions as its
only construct. I tested it with basic functions for true and false, natural
numbers, addition, and multiplication. Seeing those ideas work in a small
program made me want to explore more functional concepts, including
continuations, tail recursion, and coroutines.

I was comfortable with C and curious about lambda calculus, so I wanted to
bring lambda calculus down to the level of C, or bring C up to the level of
lambda calculus: a low-level language with lambdas as a core construct. The
language has since moved away from that initial goal as I have learned more
about language and compiler design.

One early idea was to give every function a generic calling convention. From
the C perspective, a function might look like
`void *(*)(void *)`, with the return pointer referring to caller-allocated
storage and the argument pointer referring to a packed structure:

```c
struct {
    uint8_t argument_count;
    uint64_t argument_offsets[argument_count];
    uint8_t argument_space[size_of_all_arguments_combined];
};
```

The goal was to provide enough information for one assembly call path to
invoke closure objects generically. Encoding argument types and making this
calling convention practical remain open design questions.

The language currently looks more like a different take on C, with some
similarities to Zig. That direction is useful to explore even if it is less
novel than the original idea.

