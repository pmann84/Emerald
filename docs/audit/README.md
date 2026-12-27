# Repository audit, December 2026

State of the compiler at commit `9fa11a3` (February 2024), before the next phase of work. Every behaviour below was
reproduced by compiling and running a small program on Ubuntu 24.04 with GCC 13.3, unless marked *(read)*, which means
it was found by reading the code.

This is a snapshot. The build, test and bug findings were fixed in the step that followed it.

It covers `main` only. The `windows-support` branch, last changed in February 2024, was missed at the time. It has 15
later commits that parse `while` loops and comparisons, link Windows programs with a fixed Visual Studio 2019 path, and
replace `cppargparse` with Sage. Comparisons don't generate code there yet, so `x == 2` is true when `x` is 1. The
wrong answers listed below for shadowed reads and `5/1 + 7/2` are also in that branch.

## Summary

Emerald is a working prototype of about 1,600 lines of C++23 in `src` and `lib`. It turns integer arithmetic, variables, scopes and
`if`/`else` into x86-64 NASM assembly, and Linux executables. It has no types, functions, output, standard library or
build tool yet. The hand-written pipeline is a sound shape to keep. The code generator and AST need replacing before
types and functions can be added.

## What works

| Feature | State |
|---|---|
| `let`, reassignment, nested scopes | Works, except shadowing |
| `+ - * /`, precedence, parentheses | Works for non-negative values, except some divisions |
| `if` / `else if` / `else` | Works, tests for non-zero |
| `return` | Exits the process with the value |
| Comments | Works for simple cases |
| `while` | Keyword is recognised, then rejected as an invalid statement |
| `== != < > <= >=` | AST nodes exist, but nothing parses or generates them |
| `for` | Keyword only |

## The build and tests

- **The compiler does not build with GCC 13.** `lib/Token.hpp` needs `<cstdint>` and `lib/CompilerError.hpp` needs
  `<algorithm>`. The results below come from a build with those two headers forced in by compiler flags.
- **4 of the 7 tests fail.** They expect comments to become tokens, which stopped in commit `bcca034`. One of them
  also crashes, which stops a normal run of the suite before the later tests.
- Only the tokeniser has tests. The parser, generator and compiled programs have none.
- There is no CI and no licence file.
- The sample `programs/prog1.emd` does not compile, because it uses `while`.

## Bugs

### Wrong results in compiled programs

| Program | Expected | Actual | Cause |
|---|---|---|---|
| `return 5/1 + 7/2;` | 8 | Crashes (SIGFPE) | `rdx` is not cleared before `div` |
| `let a = 0-10; let b = a/2; if (b+5) { return 1; } return 0;` | 0 | 1 | Unsigned `div` used on a negative value |
| `let x = 1; { let x = 7; return x; }` | 7 | 1 | Lookup finds the outermost variable first |
| `let x = 1; { let x = 7; x = 9; } return x;` | 1 | 9 | Same |
| `let x = 1;` | Exit 0 | Segfault | No exit code is generated without a `return` |
| An empty `#` line | Ignored | The next line is silently skipped | The comment reader always consumes two characters |

### Compiler failures

- Any unknown character, including `_` and `@`, makes the compiler loop until it runs out of memory.
- `return ();` and a file ending in `#` abort the compiler with an uncaught exception.
- A 40,000-statement program crashes the compiler. The arena has a fixed 4 MB buffer and no bounds check.
- `#* a*b *#` ends the comment early, because any `*`, or any following `#`, stops it.
- The compiler exits with status 0 after a compile error, so scripts and build tools cannot detect failure.
- An undeclared variable is reported at line 0, column 0.
- The exit statuses of `nasm` and `ld` are ignored *(read)*.
- The output name goes into a shell command unquoted, so spaces and shell characters in it are unsafe *(read)*.
- The arena hands out raw memory without running constructors or respecting alignment, which is undefined
  behaviour *(read)*.

## Gaps against the goal

| Goal | Today |
|---|---|
| Typed | No type checker. Every value is a 64-bit integer |
| Blazingly fast | Every value goes through the stack. There is no register allocation or optimiser |
| Memory safe | No memory model has been chosen |
| Rich standard library | No functions, strings, modules or way to call the operating system or C |
| Tooling first | Command-line compiler only. No build tool, formatter, language server or debug information |
| Cross-platform | Linux x86-64 only |

## Recommendation

**Keep** C++23, CMake, the hand-written tokeniser, and the precedence-climbing parser.

**Replace** the AST storage and the generator. The generator emits assembly text directly while walking the
tree. A typed intermediate representation between the two is what makes type checking, safety checks, optimisation and
more than one target possible.

**Do first:** fix the build, repair the tests, add CI, and add tests that compile and run each example program and
check its result. Examples then serve as both the feature library and the regression suite.
