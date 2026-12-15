# Error

## Internal Errors

(Dec, 12, 2026)
okay, so I have an idea in mind, that it would be useful to maintain some 
static or stack space within the InternalErrorStack for InternalErrors to 
be placed, without relying on dynamic allocation. So that, we create and 
report InternalErrors, such as OutOfMemory, without needing to allocate 
memory. InternalErrors, themselves, also, hold a buffer of bytes for their
message field, again, so that we can avoid dynamic allocation, as well as 
being able to pass an InternalError accross a pipe. Which is useful in 
certain circumstances. such as right now when I am working on the 
spawn_process_blocking function, which has a child process, that can fail 
before exec, and the exec can fail. we would like to know about and report 
those errors. now, we COULD have the child process do the printing, and just 
return a false or something to report failure. However, I am changing the 
error strategy throughout the compiler to rely on these stack structures.
WHy am I not printing errors at the point of failure? Well, Currently I do,
It's just also paired with a PANIC, which crashes immediately. THis has been 
fine for development, (Many of these errors are unrecoverable anyways) \
However, with the creation of intermediate files which need cleaned up before
exiting, THe control flow of the program must reach a cleanup block before 
calling exit. (I suppose we COULD register some _atexit functions which
cleanup, but doesn';t that rely on globally accessible data structures?)
regardless, I KNOW that if i place error stacks in the context, then the 
error stacks can be per-thread or per-process, depending on which we decide 
is right for parallel compilation. Thus, it makes sense to define a stack 
or list of errors, which may be appended to. THis additionally allows for 
the refactoring of the control flow to handle more than a single error.
(Individual errors will need to be refactored to allow for appending of 
additional context to the error, like with C/C++ reporting the files which 
are included to define a symbol that has an error.) This is a different 
discussion however, and influences the design and layout of UserError itself.
So, wrapping back around to the error stack, We want a static error stack,
and a dynamic one. I think this hybrid approach is simply confusing, (where
the first N elements are stored statically, it looks more like an 
optimization, and not a deliberate, "I need this error to be placed into
storage already allocated, because we are out of strage to allocate"
well, why not have an InternalStaticError and an InternalDynamicError?
That doesn't sound like a BAD idea. It clearly distinguishes the useage of
each type. 
um, one thing, i was thinking, is static really the right word here?
it isn't static like the keyword static. No it isn't, it's the antonym of 
dynamic that I thought of. What other words work as an antonym. (unchanging,
stagnant, fixed, stationary) These seem alright, maybe Fixed to reduce 
confusion between the existing keyword and the Type. Which may be static or 
stack allocated? It is kind of funny, Fixed has another meaning. a 
FixedError is not an error. because it's been fixed. 
As an alternative, what do we think about, InternalError implies Static,
and We have a Dynamic Error which is used for both internal and user errors,


## Error Codes

(Dec, 12, 2026)
expected, means some token was expected, say ')', and another was seen,
whatever, that pattern is common accross many of the errors in the parser,
right now we give each it's own code. I was thinking we could pack the char 
(8-bits) into the int (since we arent likely to use that much. However, that
fails to consider that some expected values are full tokens themselves.
such as expected Keyword, expected Expression, expected Identifier, etc.
and it is unclear how to represent that in a single char. We might be able to
repurpose the Token enum values themselves. however that introduces a 
coupling between errors and tokens, which is generally to be avoided.
so, while repetitive, and seemingly factorable, unless a bett option presents
itself, this is the solution with the least coupling, and the least bits to
represent it. (We are using full ints for our enums, and that is probably too
much for the error space, u16's or i16's could probably be plentiful for 
hardcoded error code values. especially since we introduced regions, which 
lets us reuse the space of values for each error code set.

## Error Recovery

(Dec, 15, 2026)
To properly handle allocation failures, we would need to pass this error 
context to any function which allocates errors (or make it globally 
accessable, but that has other considerations), Then if the allocation 
fails it will report a new internal error via the static stack. This 
allocation error would then unwind up to the failure recovery point of the
program and either cleanup and crash, or cleanup and attempt again. yet if
it's an allocation failure specifically, we can't really retry unless we
deallocate a lot of memory, so this is probably just a crash. So, my
assumption is that the static stack doesn't need to be large, because we
really only plan on having one error placed there, unwind, report, crash.
The error recovery path should be designed not to allocate memory, if at
all possible. If this stack gets full, we can simply fail to push, and
continue returning false because the failure happens, and just drop the
error. THough this would mean we hit 5 successive allocation failures in a
row. Which means the recovery/crash/cleanup path is allocating, which we are
going to try to design against.

relying on the first failure being reported, and subsequent errors during 
cleanup/crashing are allowed to drop.

The C library printing code may allocate, so we will report on a best-effort
basis.
