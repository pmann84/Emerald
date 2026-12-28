# Debugging a program

A debugger can stop at the first line of any statement that can run, and step through the program a statement at a time. There is
nothing to turn on, because every program has the information that debuggers need.

Debuggers can't show Emerald variables by name yet.

## With GDB on Linux

```shell
Emerald examples/while_loops.emd -out while_loops
gdb ./while_loops
```

Give the file name as well as the line when you add the first breakpoint:

```
(gdb) break while_loops.emd:8
(gdb) run
Breakpoint 1, _start () at /home/me/Emerald/examples/while_loops.emd:8
8	    total = total + number;
(gdb) next
9	    number = number + 1;
(gdb) next
7	while (number <= 10) {
```

`starti` stops at the start of the program instead. `step` goes into a function, `finish` runs to the end of it, and `bt`
lists the calls that led to where you are. GDB calls a function such as `area` by its name in the assembly, `fn_area`, and
the program itself `_start`.

## With Visual Studio on Windows

The compiler writes a `.pdb` file next to the program. Keep the two together.

1. In Visual Studio, choose **File > Open > Project/Solution** and open the `.exe`.
2. Open the `.emd` file and click in the margin to add a breakpoint.
3. Press **F5** to run to the breakpoint, and **F10** to step.

The tests check what is in the `.pdb` file, but nobody has tried these steps in Visual Studio yet.

## How it works

The parser notes the line that each statement starts on, and the [middle layer](../middle-layer/README.md) keeps it with
every step. The backend writes it into the assembly as `%line` directives. NASM turns those into the formats that
debuggers read, which are DWARF on Linux and CodeView on Windows. `link.exe` puts the second one in the `.pdb` file.

The full path of the source goes in too, so a debugger won't find the source if you move it. On Windows it might not find
one in a folder with accented or non-Latin letters in its name either.
