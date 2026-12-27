# Ownership without lifetime annotations

Emerald should have the speed of C++ and the safety of Rust, but be as easy to write as Go or Python. Every value
therefore has one owner and is freed automatically when that owner goes away, with no garbage collector. The compiler
checks borrowing, and the programmer never writes lifetimes. An `unsafe` block covers low-level work.

## Considered Options

- **Full Rust-style borrow checker:** allows references stored in structs, but requires lifetimes and has a steep
  learning curve.
- **Automatic reference counting:** easier to write, but counting costs speed and cycles leak.
- **Garbage collection:** easiest to write, but pauses and memory use work against graphics and the speed goal.

## Consequences

- References cannot be stored in structs. Graphs, and trees with parent links, need a shared type.
- The rules for passing and returning references still have to be designed.
