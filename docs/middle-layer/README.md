# The middle layer

The middle layer is how the compiler holds a program between reading it and writing assembly. It is a list of small
typed steps, simple enough for the compiler to reason about. Safety checks and optimisations will work on it. It is often
called an intermediate representation, or IR.

```mermaid
flowchart LR
    A[Source] --> B[Tokens] --> C[Syntax tree] --> D[Middle layer] --> E[Assembly] --> F[Program]
```

## An example

This program

```
mut number = 1;
mut total = 0;
while (number <= 3) {
    total = total + number;
    number = number + 1;
}
return total;
```

is printed like this by `Emerald program.emd --emit ir`:

```
fn main() -> int {
    slot number: int
    slot total: int

start:
    store number, 1
    store total, 0
    jump loop

loop:
    %1: int = load number
    %2: bool = less_equal %1, 3
    branch %2, body, done

body:
    %3: int = load total
    %4: int = load number
    %5: int = add %3, %4
    store total, %5
    %6: int = load number
    %7: int = add %6, 1
    store number, %7
    jump loop

done:
    %8: int = load total
    return %8
}
```

## The parts

- A **slot** holds a variable, or the end of a `for` loop, which is printed as `i.end`. It can be written to many times. A
  second variable called `x` is printed as `x.2`. Slots that are never needed at the same time can share a place in
  memory, which isn't printed.
- A **value**, such as `%1`, is the result of one step. It is set once, and only used later in the same block. Anything
  that has to last longer goes in a slot.
- A **function** starts with its inputs, which are slots that the caller fills in. `main` is the program itself, meaning
  everything outside the other functions.
- A **block**, such as `loop`, is a run of steps that always happen together. It ends by going to another block or
  leaving the function.

Each step and each end of a block also remembers which line of the source it came from, for
[debuggers](../debugging/README.md). `--emit ir` leaves that out.

| Step | What it does |
|---|---|
| `load` | Reads a slot |
| `store` | Writes to a slot |
| `add` `subtract` `multiply` `divide` | Arithmetic |
| `equal` `not_equal` `less` `less_equal` `greater` `greater_equal` | Compares, giving a `bool` |
| `convert` | Turns a `bool` into an `int`: 1 for true and 0 for false. Used when a program returns a `bool` |
| `call` | Runs another function with the inputs in brackets, and gives its result if it has one |

| End of a block | What it does |
|---|---|
| `jump` | Goes to a block |
| `branch` | Goes to the first block if the condition is true, or an `int` that isn't 0. Goes to the second if not |
| `return` | Leaves the function, with its result if it has one. Leaving `main` ends the program |

Every slot and value has a type, and the checker makes sure that they fit together:

| Type | What it holds |
|---|---|
| `int` | A signed 64-bit whole number |
| `float` | A 64-bit number with a decimal point |
| `bool` | `true` or `false` |

## The code

| File | Job |
|---|---|
| `lib/ir/ir.hpp`, `lib/ir/ir.cpp` | The parts described above |
| `lib/ir/printer.cpp` | Prints them |
| `lib/ir/checker.cpp` | Finds mistakes that the compiler made while building them. It runs on every program |
| `src/ir_generator.cpp` | Turns the syntax tree into the middle layer, and reports mistakes in what the program means, such as undeclared variables, types that don't fit, changes to a `def` and functions that can end without a result |
| `src/nasm_backend.cpp` | Turns the middle layer into assembly for Linux and Windows |

The backend is as simple as possible. Every slot and value lives on the stack, and each step loads what it needs into
registers and stores its result. Keeping values in registers is a later step.

## How functions use the stack

Each call gets its own part of the stack, which goes away when the function returns:

| Where | What is there |
|---|---|
| `rbp + 16` and up | The inputs, which the caller puts there. The first one is the lowest |
| `rbp + 8` | Where to go back to in the caller |
| `rbp` | The caller's own `rbp` |
| Below `rbp` | Slots, then values |

The result comes back in `rax`, and floats are passed as their 64 bits like everything else. When a scope ends, its slots
can give their places to later ones. A program gets 8 MB of stack on Windows, and usually the same on Linux. Functions that
call themselves too many times still run out of it, which stops the program.

In the assembly, a function called `area` has the label `fn_area`, so that it can't clash with a register or an
instruction.

## Adding a new step

1. Add it to `ir.hpp`.
2. The printer, the checker and the backend each stop compiling until they handle it. The same goes for a new operation
   in `ir.cpp`, the printer, `ir_generator.cpp` and the backend.
3. Tell the backend's `stack_layout` which values it uses and sets. This won't compile either until you do.
4. Produce it in `ir_generator.cpp`, and add a test to `tests/ir`.
