# Project Emerald

## Overview
Emerald is a typed, compiled programming language that aims for the power of C++, the safety of Rust and the ease of use 
of Go or Python. This repository holds the compiler, and will hold the standard library and tools too.

It is at an early stage. These documents describe where it is going:
- [Requirements](docs/requirements/README.md): what Emerald should be, and the order it will be built in
- [Decision records](docs/adr): why the larger choices were made
- [Audit](docs/audit/README.md): the state of the compiler in December 2026, before this work began

## Language Overview
You can see the language grammar in the [`docs` folder of this repo](docs/Grammar.md). Currently, Emerald supports the following programming constructs:
- Single and Multiline comments (using `#` and `#*...*#` respectively)
- Integer data types ONLY
- Variable assignment and reassignment (assignment using `let`)
- Basic mathematical expressions using `+`, `-`, `*`, `/`
- If/else-if/else statements (`if (...) {} else if (...) {} else {}`)

### Features in progress
- While loop (`while (...) {}`)
- Relational and equality expressions (`==`, `!=`, `<`, `>`, `<=`, `>=`)

### Up-and-Coming Features
- For loop
- Basic Functions
- Variable assignment in if/while expression (`if (let a = ...) {}` etc)
- External code
- and more...

### Examples
Every feature has a small program in the [`examples` folder](examples/README.md). They also run as tests.

## Tech Stack & Dependencies
The compiler itself will start in C++ (in the far-flung future maybe we will build the compiler in Emerald but this 
is a far off dream for now), and will use various homebrew C++ libraries of my own for certain aspects. The main 
thing here is that we most of the compiler sections will be written from scratch not using any lexing or parsing 
frameworks. 

The compiler builds on Linux and Windows with CMake 3.22 or later and a C++23 compiler. The programs it produces run on 
Linux only for now, and need `nasm` and `ld` to assemble and link them. LLVM will replace that step and add Windows 
programs.

## Compiling a file
To compile a simple Emerald file, launch a WSL terminal and simply run
```bash
Emerald <path/to/emd file> -out test
```
here the argument passed to `-out` will be the name of the executable. You can then run your program with the command 
```bash
./test; echo $?
```
which will also print out the error code. The compiler itself exits with 1 if anything goes wrong.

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

### Setting up for Windows
The compiler builds on Windows, but the programs it produces need Linux, so use WSL to run them. To set up CLion with WSL
- Install a WSL instance (I use Ubuntu but whatever you like)
- Setup your WSL instance for C++ development
  - C++ and tools `sudo apt-get install build-essential gdb`
  - CMake `sudo apt-get install cmake`
  - nasm `sudo apt install nasm`
- Open CLion and create build configurations using the WSL toolchain (should auto-detect everything).
