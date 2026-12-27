# No C libraries

Emerald programs and the standard library are written in Emerald and do not use C libraries. The one exception is the
operating system: the standard library, and only the standard library, may call the system libraries and graphics
drivers. Windows and GPUs can only be reached that way.

## Considered Options

- **Declaring C functions by hand:** the quickest way to a rich standard library, but any program could then depend
  on C.
- **Importing C headers directly:** very convenient, but adds Clang to the compiler.
- **No system libraries either:** would rule out Windows and GPU graphics.

## Consequences

- Graphics, web and secure connections take longer to build, because no existing library can be reused.
- User programs cannot call system libraries, so anything they need must be offered by the standard library.
- This covers Emerald programs, not the compiler, which is C++ and uses LLVM.
