# C++ coding standards

The compiler follows the [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines), edited by 
Bjarne Stroustrup and Herb Sutter. When this page and the guidelines disagree, this page wins.

You don't need to read them from start to finish. Look up the rule when a check or a review mentions one.

## The rules that matter most here
- **Ownership is visible in the type.** Use `std::unique_ptr` or a container for anything that owns memory, and never 
  `new` or `delete` ([R.11](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#rr-newdelete)). A raw pointer or 
  reference only borrows ([R.3](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#rr-ptr)). Syntax tree nodes 
  are owned by the `ArenaAllocator`, so pointers to them are borrowed too.
- **Resources clean up after themselves**, in a destructor 
  ([R.1](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#rr-raii)).
- **Everything starts with a value** ([ES.20](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#res-always)), 
  and is `const` unless it changes ([Con.1](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#rconst-immutable)).
- **Mistakes in an Emerald program are reported through `ErrorHandler`**, with the line and position, so that one run can 
  report several. Don't let an exception for one reach the user.
- **No `const` or reference members in a class that can be copied or moved** 
  ([C.12](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#rc-constref)). Keep a pointer instead.
- **Every header includes what it needs**, so that it compiles on its own 
  ([SF.11](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#rs-contained)). The check compiles a header by 
  itself when lines are added to it, and fails if it can't.
- **No casts that hide a problem** ([ES.48](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#res-casts)).

## Where we differ
- **No Guidelines Support Library.** The guidelines suggest a small library called GSL. Emerald keeps its dependencies to a 
  minimum, so use the standard library instead, such as `std::span`. The checks that can only be satisfied with GSL are off.
- **Names.** New code uses `snake_case` for types, functions and variables, and `m_` for private members. Older code uses 
  `PascalCase` types and `camelCase` functions. Match the file you are in.

## Checking your changes
[clang-tidy](https://clang.llvm.org/extra/clang-tidy/) checks many of the rules, using the settings in 
[`.clang-tidy`](../../.clang-tidy). It runs on every pull request, on **the lines that the pull request changes**. Code from 
before these standards is left alone until somebody changes it.

To run it yourself on Linux or in WSL:
```shell
sudo apt-get install clang-tidy-19
scripts/checkStandards.sh
```
It compares with `origin/main`. Code inside `#ifdef _WIN32` is not checked, because the check runs on Linux.

If a check is wrong about a line, turn off that one check there and say why:
```cpp
// posix_spawnp takes char* but never writes to it
// NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
argv.push_back(const_cast<char*>(argument.c_str()));
```

### Checks that are off
| Check | Why |
|---|---|
| `cppcoreguidelines-pro-bounds-array-to-pointer-decay` | Asks for GSL |
| `cppcoreguidelines-pro-bounds-constant-array-index` | Asks for GSL |
| `bugprone-easily-swappable-parameters` | Objects to any two parameters of the same type in a row |
| `bugprone-unchecked-optional-access` | Can't follow a check made in another function, as the parser does |
| `cppcoreguidelines-avoid-magic-numbers`, in tests only | Expected values are clearer written out |
| `performance-enum-size` | Saves a few bytes at the cost of noisier enums |

## Layout
[`.clang-format`](../../.clang-format) describes the layout most of the code uses: 4 spaces, and braces on their own line 
except after a namespace or a lambda. Most editors, CLion included, can use it to format the lines you select. To format only 
the lines you changed, stage them and run
```shell
sudo apt-get install clang-format-19
git clang-format-19 --binary clang-format-19
```
Pull requests are not checked for layout, because clang-format has no setting that keeps the way we write 
`std::visit(overloaded{ ... })`. Leave those as they are, with `// clang-format off` and `// clang-format on` if needed.
