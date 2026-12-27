# Emerald tests

| Where | What it checks |
|---|---|
| `tokeniserTests.cpp` | How source text is split into tokens |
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
