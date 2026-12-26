# Use LLVM for code generation

Emerald is meant to be used for real projects and to run at speeds close to C++. The compiler will therefore generate
LLVM IR and let LLVM optimise it and produce assembly, instead of emitting NASM text itself. The tokeniser, parser,
type checker and safety checks stay hand-written.

## Considered Options

- **Our own backend:** keeps everything from scratch, but programs would run well behind C++ for years, and every
  platform would be a lot of extra work.
- **Our own backend first, LLVM later:** good for learning, but means building and testing two backends.

## Consequences

- LLVM becomes a large build dependency of the compiler.
- The existing NASM generator will be replaced.
