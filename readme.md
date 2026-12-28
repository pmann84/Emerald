# Project Emerald

## Overview
Emerald is a typed, compiled programming language that aims for the power of C++, the safety of Rust and the ease of use 
of Go or Python. This repository holds the compiler, and will hold the standard library and tools too.

It is at an early stage. These documents describe where it is going:
- [Requirements](docs/requirements/README.md): what Emerald should be, and the order it will be built in
- [The middle layer](docs/middle-layer/README.md): how the compiler works between reading a program and writing assembly
- [Debugging](docs/debugging/README.md): how to step through a program with GDB or Visual Studio
- [Decision records](docs/adr): why the larger choices were made
- [Audit](docs/audit/README.md): the state of the compiler in December 2026, before this work began

## Language Overview
You can see the language grammar in the [`docs` folder of this repo](docs/Grammar.md). Currently, Emerald supports the following programming constructs:
- Single and Multiline comments (using `#` and `#*...*#` respectively)
- Whole numbers (`int`), decimals (`float`) and `true` or `false` (`bool`)
- Variables, using `def` for ones that never change and `mut` for ones that can
- Basic mathematical expressions using `+`, `-`, `*`, `/`
- If/else-if/else statements (`if (...) {} else if (...) {} else {}`)
- While loops (`while (...) {}`)
- For loops that count up (`for (0 <= i < 10) {}`)
- Comparisons (`==`, `!=`, `<`, `>`, `<=`, `>=`)
- Functions (`fn area(width: int, height: int) -> int {}`)

### Up-and-Coming Features
- Variable assignment in if/while expression (`if (def a = ...) {}` etc)
- External code
- and more...

### Examples
Every feature has a small program in the [`examples` folder](examples/README.md). They also run as tests.

## Tech Stack & Dependencies
The compiler itself will start in C++ (in the far-flung future maybe we will build the compiler in Emerald but this 
is a far off dream for now), and will use various homebrew C++ libraries of my own for certain aspects. The main 
thing here is that we most of the compiler sections will be written from scratch not using any lexing or parsing 
frameworks. 

The compiler builds on Linux and Windows with CMake 3.22 or later and a C++23 compiler. Compiled programs run on the 
system they were compiled on, and need `nasm` plus a linker: `ld` on Linux, or `link.exe` from Visual Studio on Windows.

## Compiling a file
To compile a simple Emerald file, run
```bash
Emerald <path/to/emd file> -out test
```
here the argument passed to `-out` will be the name of the executable. You can then run your program with the command 
```bash
./test; echo $?
```
which will also print out the error code. On Windows the program is `test.exe`. The compiler itself exits with 1 if anything goes wrong.

To see how the compiler understands your program, print its [middle layer](docs/middle-layer/README.md) with
```bash
Emerald <path/to/emd file> --emit ir
```

You can step through a program in GDB or Visual Studio. The [debugging guide](docs/debugging/README.md) shows how.

## Compiler Development
### Checkout
To build the compiler checkout the source code use
```shell
git clone --recursive https://github.com/pmann84/Emerald.git
```
to pull down the submodule dependencies. If you forget you can use
```shell
git clone https://github.com/pmann84/Emerald.git
cd Emerald
git submodule update --init --recursive
```
Then configure and build with
```shell
cmake -S . -B build -DPROJECTEMERALD_ENABLE_TESTS=ON
cmake --build build --parallel
```

### Running the tests
```shell
ctest --test-dir build --output-on-failure
```
The [`tests` folder](tests/README.md) explains the different kinds of test and how to add one. They run on Linux and Windows 
for every pull request.

### Coding standards
The compiler follows the C++ Core Guidelines. The [coding standards](docs/coding-standards/README.md) cover the rules that 
matter most here, and how to check your changes.

### Agent skills
The repo includes [Matt Pocock's skills](.claude/skills/README.md) for working on Emerald with a coding agent such as Claude Code.

### Setup on Windows
I use CLion with the MSVC or MinGW toolchain. Install
- Visual Studio 2022 or its Build Tools, with the C++ tools and the Windows SDK. Emerald finds the newest version itself
- CMake, if your IDE doesn't include it
- NASM, from the [website](https://www.nasm.us), and add its folder to your path

You can also follow the Linux steps in WSL. CLion finds a WSL toolchain on its own.

### Setup on Linux
- C++ and tools `sudo apt-get install build-essential gdb`, with GCC 13 or later for C++23
- CMake `sudo apt-get install cmake`
- NASM `sudo apt-get install nasm`

If your version of Ubuntu has an older GCC, add a newer one with
```shell
sudo add-apt-repository ppa:ubuntu-toolchain-r/test
sudo apt-get install gcc-13 g++-13
```
and pass `-DCMAKE_C_COMPILER=gcc-13 -DCMAKE_CXX_COMPILER=g++-13` when you configure.
