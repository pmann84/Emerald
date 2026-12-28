# Emerald requirements

What Emerald should be, agreed in a question-and-answer session on 26 and 27 December 2026. The larger decisions have
their own records in [`docs/adr`](../adr). The starting point is described in the [audit](../audit/README.md).

## Goal

A typed, compiled language with the power of C++, the safety of Rust and the ease of use of Go or Python. It is an
educational project that is also for real use, mainly by its author, so the language can still change freely.

- The first real program to aim for is a command-line tool.
- Programs run on Linux and Windows from the start. Mac is undecided.
- Tooling is part of the language, not an extra.
- We build the whole thing ourselves. Dependencies are limited to the author's own libraries where possible.
- Programs should be as fast as our own compiler can make them. C++ speed is the aim, and will take years to approach.

## The language

| Topic | Decision |
|---|---|
| Layout | Braces, semicolons, and brackets around conditions |
| Comments | `#` for one line, `#* ... *#` for several |
| Variables | `def` is fixed, `mut` can change |
| Types | Written after the name. Optional on variables, required on function inputs and results |
| Counting loops | `for (0 <= i < 10)`. Each side is `<` or `<=`, so it shows whether that end is included |
| Functions | `fn area(width: int, height: int) -> int { }`, without the `->` part if there is no result |
| Where a program starts | At its first statement. There is no `main` function. It exits with 0 unless it uses `return` |
| Errors | `!` marks a result that can fail. `try` passes the error up, `catch` handles it. Ignoring one is a compile error. No exceptions |
| Missing values | `User?` may be `none` and must be checked before use. No null in safe code |
| Data and behaviour | Classes only, with several parents allowed. Inheriting the same data twice is a compile error |
| Generic code | Templates, checked when used. Errors show the call as well as the line in the template |
| Overflow | Stops the program in debug builds, wraps in release. List access is always checked |
| Concurrency | Operating system threads |

```
class Task {
    title: string;
    done: bool;
}

fn load(path: string) -> !string {
    def text = try read_file(path);
    return text;
}

fn finish(mut task: Task) {
    task.done = true;
}
```

## Memory

- Every object has one owner and is freed automatically when the owner goes away. There is no garbage collector.
- Assigning an object moves it. Keeping both needs a copy made by hand.
- Passing an object to a function lends it to be read. A `mut` parameter may change it, and an `own` parameter takes it.
- The programmer never writes lifetimes. References cannot be stored in classes, so graphs and parent links use a
  shared type.
- `unsafe` blocks cover low-level work.

## The compiler

- Stays in C++. The tokeniser, parser and syntax tree are kept and fixed. The code generator is replaced.
- A typed middle layer sits between the parser and the assembly. Safety checks and optimisations work on it.
- The backend is our own. It has no LLVM or other compiler framework in it.
- NASM and the system linkers (`ld` and `link.exe`) stay until we have written our own to replace them.
- The only libraries it uses are the author's own, such as Sage. GoogleTest is used for tests, and is not part of the
  compiler.

## Standard library

- Written in Emerald, with no C libraries. Only the standard library may call the operating system and graphics drivers.
- Strings, files, collections and errors come first, because a command-line tool needs them.
- Sockets, HTTP, web sockets and graphics follow.
- HTTPS is written in Emerald too. It must pass the published test vectors, and needs an expert security review before
  anyone relies on it.

## Tools

- One `emerald` command creates, builds, runs and tests projects.
- A small settings file gives the name, version and dependencies. There are no build scripts.
- Dependencies come from Git addresses or local folders. There is no package website.
- Debugger support comes first, for GDB on Linux and Visual Studio on Windows. Editor support and a formatter follow.

## How we work

- Documentation lives in the repository in `README.md` files.
- Every feature has an example program, and every example is also a test.
- Work goes one reviewed step at a time, and Emerald works after every pull request.

## Proposed build order

1. **Foundations:** build on Linux and Windows, fix the tokeniser and parser bugs in the audit, repair the tests, and
   run the examples as tests. The `windows-support` branch then adds Windows programs, `while` loops and comparisons.
2. **Backend:** a typed middle layer between the parser and the assembly, then line numbers for debuggers. Today's
   features only.
3. **Core language:** `def` and `mut`, basic types, `for` loops, functions, strings and printing.
4. **Project tool:** `emerald new`, `build`, `run` and `test`.
5. **Classes and memory:** ownership, lending, optional values and errors, then inheritance and templates.
6. **First command-line tool:** collections, files and program arguments.
7. **Threads, sockets, HTTP and web sockets.**
8. **Graphics.**
9. **HTTPS.**

Keeping values in registers comes after the core language, followed by other optimisations such as inlining, one at a
time.

Packages, editor support and the formatter fit in after step 6, in an order to be agreed.

## Not asked, filled in by assumption

These were not discussed. They are proposals until confirmed.

- `int` and `float` are 64-bit. Sized types such as `i8`, `u32` and `f32` also exist.
- Strings are UTF-8.
- A parent class with no data can be inherited by several routes, so it can act as an interface.
- The file ending stays `.emd`.

## Still to design

- How to make a copy by hand, and what the shared type is called.
- How a list holds objects of different child classes.
- How functions may return something that was lent to them.
- How threads share data safely.
- How code is split into modules, and what is public. Also where a program with several files starts, and what can go
  outside functions ([issue 12](https://github.com/pmann84/Emerald/issues/12)).
