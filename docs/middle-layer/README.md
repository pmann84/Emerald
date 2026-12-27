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
let number = 1;
let total = 0;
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
    v1: int = load number
    v2: int = less_equal v1, 3
    branch v2, body, done

body:
    v3: int = load total
    v4: int = load number
    v5: int = add v3, v4
    store total, v5
    v6: int = load number
    v7: int = add v6, 1
    store number, v7
    jump loop

done:
    v8: int = load total
    return v8
}
```

## The parts

- A **slot** holds a variable. It can be written to many times. A second variable called `x` is printed as `x.2`.
- A **value**, such as `v1`, is the result of one step. It is set once, and only used later in the same block. Anything
  that has to last longer goes in a slot.
- A **block**, such as `loop`, is a run of steps that always happen together. It ends by going to another block or
  leaving the function.

| Step | What it does |
|---|---|
| `load` | Reads a slot |
| `store` | Writes to a slot |
| `add` `subtract` `multiply` `divide` | Arithmetic |
| `equal` `not_equal` `less` `less_equal` `greater` `greater_equal` | Compares, giving 1 for true and 0 for false |

| End of a block | What it does |
|---|---|
| `jump` | Goes to a block |
| `branch` | Goes to the first block if the condition isn't 0, and to the second if it is |
| `return` | Leaves the function. Leaving `main` ends the program |

`int`, a signed 64-bit number, is the only type so far.

## The code

| File | Job |
|---|---|
| `lib/ir/ir.hpp` | The parts described above |
| `lib/ir/printer.cpp` | Prints them |
| `lib/ir/checker.cpp` | Finds mistakes that the compiler made while building them. It runs on every program |
| `src/ir_generator.cpp` | Turns the syntax tree into the middle layer, and reports undeclared and repeated variables |
| `src/nasm_backend.cpp` | Turns the middle layer into assembly for Linux and Windows |

The backend is as simple as possible. Every slot and value lives on the stack, and each step loads what it needs into
registers and stores its result. Keeping values in registers is a later step.

## Adding a new step

1. Add it to `ir.hpp`.
2. The printer, the checker and the backend each stop compiling until they handle it.
3. Tell the backend's `stack_layout` which values it uses and sets.
4. Produce it in `ir_generator.cpp`, and add a test to `tests/ir`.
