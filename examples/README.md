# Emerald examples

One small program for each feature of the language. Each one is also a test, so they always work with the current
compiler.

| Program | Shows |
|---|---|
| [comments.emd](comments.emd) | Single line and multi-line comments |
| [variables.emd](variables.emd) | Creating fixed variables with `def`, and ones that can change with `mut` |
| [types.emd](types.emd) | `int`, `float` and `bool`, worked out by the compiler or written after the name |
| [arithmetic.emd](arithmetic.emd) | `+ - * /`, order of operations and negative numbers |
| [scopes.emd](scopes.emd) | Inner scopes, and variables that hide outer ones |
| [if_else.emd](if_else.emd) | Choosing between blocks with `if`, `else if` and `else` |
| [comparisons.emd](comparisons.emd) | `== != < > <= >=` |
| [while_loops.emd](while_loops.emd) | Repeating a block while a condition is true |
| [for_loops.emd](for_loops.emd) | Counting up through a range of numbers |
| [functions.emd](functions.emd) | Creating and calling functions with `fn` |
| [tour.emd](tour.emd) | Everything above in one program |

## Running one

```shell
Emerald examples/variables.emd -out variables
./variables; echo $?
```

In PowerShell on Windows, run the last line as `./variables.exe; $LASTEXITCODE`.

Emerald can't print yet, so each program returns its answer as its exit code. On Linux an exit code only goes from 0 to
255.

## Adding one

Add a `.emd` file to this folder with the exit code you expect in a comment, and list it in the table above:

```
# expect-exit: 42
return 42;
```

The next build picks it up as a test.
