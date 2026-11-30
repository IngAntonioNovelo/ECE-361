# AI Usage - Homework 9

I used ChatGPT as a learning and programming assistant
while completing this assignment.

## Conceptual Understanding

I used AI to help me understand:

- Hash functions and modulo arithmetic.
- Hash collisions and separate chaining.
- Single and double pointers.
- Dynamic memory allocation.
- The difference between distinct keys and occurrence counts.
- Linked list traversal and insertion.
- Memory deallocation and use-after-free errors.

Before implementing the functions, I worked through
pseudocode, diagrams, and understanding checkpoints.
AI graded my responses and explained mistakes in my
understanding.

## Implementation

AI assisted with generating and explaining the following:

- ht.h
- ht_create()
- ht_add()
- ht_count()
- ht_size()
- ht_longest_chain()
- ht_destroy()
- tests/test_ht.c
- Makefile
- README.md
- AI_USAGE.md

I reviewed the functions and their purpose throughout
the implementation process.

## Testing and Debugging

AI helped me troubleshoot linker errors caused by missing
function implementations and develop tests covering the
required cases in the assignment.

I compiled and tested the program locally using GCC
in WSL Ubuntu.

The program passed all 17 functional tests and all 17
sanitizer tests without reported memory errors or leaks.
# AI usage

OpenAI Codex assisted with comments and documentation for this update. It read
the existing implementation, header, tests, Makefile, and pseudocode; added
explanations of ownership, allocation failures, occurrence counts, collision
chains, cleanup, build targets, and test expectations; and expanded the
pseudocode and README to describe the existing behavior.

This update did not change the hash-table algorithm, public signatures, test
conditions, or build commands. Codex ran `make test` after the edits: 17 checks
passed, zero failed, with no GCC warnings under the configured C11 flags.
That result describes the normal test suite; it does not claim a sanitizer run.
No commit or push was performed by Codex.
