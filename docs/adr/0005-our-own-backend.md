# Our own backend

Emerald is an educational project as well as a language for real use, and its author wants to own the whole compiler and
depend only on their own libraries where possible. The compiler will therefore turn programs into assembly itself. The
parser's output goes into a typed middle layer, and a backend of our own turns that into assembly.

## Considered Options

- **LLVM:** chosen first, on 26 December 2026, because it gives near C++ speed and many processors for little work.
  Dropped on 27 December, before any of it was built, because it is a huge dependency and the most interesting part of
  the compiler would not be ours.

## Consequences

- Programs will probably run well behind C++ for years. Speed improves as we add register allocation and optimisations.
- Each new kind of processor needs its own backend, so Mac support would be a large piece of work.
- Backend work takes time that would otherwise go into language features.
- The middle layer keeps the rest of the compiler separate from the backend, so another backend could be added later.
