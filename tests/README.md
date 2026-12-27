# Emerald tests

| Where | What it checks |
|---|---|
| `tokeniserTests.cpp` | How source text is split into tokens |
| `irCheckerTests.cpp` | The checker finds mistakes in the middle layer |
| `nasmBackendTests.cpp` | The backend handles cases that no program produces yet |
| `checkEmitRejected.cmake` | Bad uses of `--emit` give an error and make nothing |
| [`ir`](ir) | Programs turn into the middle layer we expect |
| [`errors`](errors) | Broken programs give one clear error in the right place |
| [`programs`](programs) | Programs that once went wrong still give the right answer |
| [`../examples`](../examples) | Every example still works |

They all run on both Linux and Windows.

## Running them

```shell
cmake -S . -B build -DPROJECTEMERALD_ENABLE_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Add `-R errors` to run one group, or `-R errors/unclosed_comment` to run one test.

## Adding a program test

Add a `.emd` file to `errors` or `programs`. A comment in it says what should happen:

- `# expect-exit: 42` means it compiles, runs and exits with 42.
- `# expect-error: Ln 2:9: Expected ;` means the compiler reports exactly one error, and it contains that text.

## Adding a middle layer test

Add a `.emd` file to `ir`, and a `.ir` file with the same name that holds what `--emit ir` should print. You can write the
second one with the compiler, but read it through before you add it:

```shell
Emerald tests/ir/my_test.emd --emit ir > tests/ir/my_test.ir
```

In PowerShell on Windows, end the line with `| Out-File -Encoding ascii tests/ir/my_test.ir` instead of the `>` part.
