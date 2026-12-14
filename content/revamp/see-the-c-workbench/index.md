---
title: "Seeing C Run: Using the See Workbench"
slug: "see-the-c-workbench"
date: "2026-12-13"
updated: "2026-12-13"
description: "See is a C workbench in the browser that runs your program on a simulated 32-bit machine and draws its memory as it runs. This chapter shows how to step through a program, read stack frames and heap blocks, step back from a crash, and use See's lessons, library and reference alongside gcc."
tags: [c-programming, see, debugger, memory-picture, stack-frame, heap, c89, data-models]
series: "c-programming"
series_order: 3
teaches: [see-workbench, memory-picture, stack-frame-view, heap-block-view, step-back-debugging, see-lessons-and-library, c89-vs-c17, ilp32-vs-lp64]
mentions: [process-memory-layout, call-stack, stack-frame, return-address, calling-convention-overview, heap-allocation, malloc, free, memory-leak, out-of-bounds-ub, undefined-behavior-intro, sanitizers, breakpoints, watchpoints, sizeof-operator, lp64-vs-llp64, endianness, char-signedness, separate-compilation]
prerequisites: [your-first-steps-into-c-programming, c-development-environment]
merged_from: []
---

The workbench from the last two chapters compiles a program and runs it, and all you see is what it prints, plus any variable you ask [gdb](/c-development-environment#build-essential) to print. The hard part of learning C is what you cannot see: where each variable lives, what a function call puts on the stack, what `malloc` hands back, and what a loop that runs one step too far overwrites.

See is a C workbench in the web browser, written by the author of this series, that draws the whole memory of your program while it runs. This chapter shows how to use it beside gcc, and the two ways it differs from gcc: the C standard it speaks and the size of its machine.

**Prerequisites:** [Your First Steps](/your-first-steps-into-c-programming) for compiling and running with gcc, and [Building Your C Workbench](/c-development-environment) for the editor and terminal.

## See in one page {#what-see-is}

Open https://see.jyotiprakash.org in a desktop browser, a tablet or a phone. There is nothing to install and no account. Your files live in the browser's own storage, under a folder called `/home/user`, and nothing is sent to a server when you build or run.

Inside the page, See has its own compiler, linker and C library for C89, the first standard C, and a simulated 32-bit computer that runs the result. The machine is laid out like a classic Unix system on a 32-bit Intel processor, and function calls follow that processor's usual convention. The memory picture is drawn from the same bytes the program reads and writes, so it shows what the program really did.

The desktop studio has **Files** on the left (your projects, the sample projects under `/examples`, and the real C89 headers under `/usr/include`), the **editor** in the middle with the **Terminal**, **Problems** and **Build log** below it, and the **memory picture** on the right, with tabs for **Variables**, **Watch**, **Breakpoints** and **Bytes**, and the toolbar above holds the build, run and stepping buttons. On a phone the studio becomes four views, Files, Code, Run and Memory.

See works next to gcc. You will still compile every program with gcc, using the `-Wall -Wextra` of [Your First Steps](/your-first-steps-into-c-programming#compile-and-run) plus `-std=c17`, which selects C17, the C of work and interviews ([C89 in See, C17 with gcc](#c89-vs-c17) compares the two), and use See to watch it run.

## Build, run and debug a first program {#first-program}

The first program declares three whole-number variables, computes with them and prints the result. [A Gentle Tour of C](/a-very-gentle-introduction-to-c#hello-world) explains every line of programs like this; here it is something to watch.

```c title="first.c"
#include <stdio.h>

int main(void)
{
    int width = 3;
    int height = 4;
    int area;

    area = width * height;
    printf("area = %d\n", area);
    return 0;
}
```

```text output-of="first.c"
area = 12
```

<SeeLink src="verify/see/first.c" label="Open this in See" />

A button like this opens the program in See as your own project. There are three ways to start it:

- **Build** (Ctrl+B) compiles and links, and lists errors and warnings under **Problems**; double-click one to jump to its line.
- **Run** (Ctrl+F5) builds and runs at full speed, and `area = 12` appears in the terminal.
- **Debug** (F5) builds and stops just before the first line of `main` runs. The line about to run is highlighted in yellow.

While the program is paused, **Step over** (F10) runs the current line. **Step into** (F11) does the same, except that on a call to one of your functions it stops at the first line inside it. **Step out** (Shift+F11) finishes the current function and stops in its caller, and **Continue** (F5) runs on to the end or to a breakpoint.

Debug `first.c` and look at the memory picture before stepping. The frame of `main` already holds `width`, `height` and `area`, 4 bytes each at their own addresses, and all three values are red. Red means the variable has not been given a value yet; it holds whatever bytes were left in that memory, as on a real machine. Press F10 and `width` becomes 3, drawn in yellow, the colour for values the last step changed.

Point at a variable in the editor while paused, and a card shows its value, type, address and the line that last wrote it. Click any value, in the memory picture or in the card, to type a new one. Change `width` to 5 before line 9 runs and the program prints `area = 20`.

## The memory picture {#memory-picture}

The next program adds a function and two global variables to the first, so that every region of memory has something in it. [Functions and the Call Stack](/how-do-functions-work-in-c) and [Globals, extern and static](/global-variables-are-one-of-a-kind) teach these features; for now, `cost_of` takes two numbers and returns a result, and `calls` and `price` are variables declared outside any function.

```c title="carpet.c"
#include <stdio.h>

int calls;            /* no starting value: .bss */
int price = 5;        /* a starting value: .data */

int cost_of(int w, int h)
{
    int cost;

    calls = calls + 1;
    cost = w * h * price;
    return cost;
}

int main(void)
{
    int width = 3;
    int height = 4;
    int total;

    total = cost_of(width, height);
    printf("cost = %d after %d call\n", total, calls);
    return 0;
}
```

```text output-of="carpet.c"
cost = 60 after 1 call
```

See's machine has 32-bit addresses, from 0 to about four billion, and a program's pieces sit in separate regions of that range. Figure 1 shows them in the order the memory picture uses, high addresses at the top.

![A column of memory, high addresses at the top. The stack starts just below 0xc0000000 and grows down, holding the frames of main and cost_of. Below it is free space, then the heap, which grows up, then .bss with calls, .data with price = 5, read-only data with the string literals, and the code from 0x8048400 with main and cost_of.](figures/memory-map.svg)

*Figure 1. The regions of memory on See's 32-bit machine, as the memory picture arranges them.*

The left column of the memory picture is the **stack**. It starts just below address `0xc0000000` and grows down: `main`'s frame is at the top, and each call adds a frame below its caller's. A **frame** is the stack memory that one call of a function uses for its parameters and local variables.

The right column holds everything else, from high addresses to low:

- **The heap**, where `malloc` hands out blocks while the program runs. It starts just above the globals and grows up.
- **The globals.** A global that starts with a value, such as `price = 5`, lives in **.data**, whose bytes are stored in the program file. A global without one, such as `calls`, lives in **.bss**. C guarantees that such variables start at zero, so the file records only the size of .bss, and its bytes are zeroed when the program starts. See draws `calls` as 0 from the first step, unlike the red locals of `main`.
- **Read-only data** holds every string literal, such as the format string, and every `const` global. A program that writes here is stopped. [Strings](/strings-in-c-are-special#modifying-literals) explains why `char s[] = "hi"` may be changed and a string literal may not.
- **The code** sits at the bottom. A 32-bit Linux program is loaded at `0x8048000`, and See puts its first function just above, at `0x8048400`; the code lists every function with its address. A function is bytes in memory like everything else, the idea behind [function pointers](/function-pointers-are-easy#function-addresses).

> [!DEEPER] Going deeper
> Figure 1 is the classic layout of 32-bit Linux. A 64-bit process has the same regions at very different addresses, and modern systems move the stack, the heap and usually the code to a random place on every run (address space layout randomization), so real addresses change between runs. See keeps them fixed, so `main`'s first local is at the same address every time, which makes runs easy to compare. [Where Variables Live](/you-cannot-get-it-everywhere-scopes#memory-layout) covers the layout of a real process, and [Compile Time vs Run Time](/compile-time-versus-run-time#size) shows the `size` command reporting the sizes of `.text`, `.data` and `.bss` in a program file.

<Quiz id="q1" />

## Stack frames: watching a call {#stack-frames}

Debug `carpet.c`, press F10 twice to set `width` and `height` (the line that declares `total` has nothing to run, so the debugger skips it), and press F11 on the call. A second frame appears below `main`'s, and the editor jumps into `cost_of`. Figure 2 shows the memory picture two lines later, paused on `return cost;`.

<SeeLink src="verify/see/carpet.c" label="Step into cost_of in See" />

![See's memory picture paused at return cost in carpet.c. It shows main's frame (return address, saved frame pointer, width 3, height 4, total still red) and below it cost_of's frame (h 4, w 3, return address into main, saved frame pointer, cost 60), with the globals calls 1 and price 5, the format string in read-only data, and main and cost_of in the code.](figures/see-frames.png)

*Figure 2. See paused inside `cost_of`. Each call has its own frame, the newest at the bottom.*

Read `cost_of`'s frame from the top, that is, from higher to lower addresses:

1. **The arguments**, `h` and then `w`. The caller pushed copies of `height` and `width`, last argument first, so `w` is at the lower address. Changing `w` inside `cost_of` would leave `width` unchanged, which is what [pass by value](/how-do-functions-work-in-c#pass-by-value) means.
2. **The return address**: where in `main` the program continues when `cost_of` returns.
3. **The saved frame pointer**: the address of `main`'s frame, kept so it can be found again. `cost_of`'s own frame pointer (`fp` in the frame's title) points at this slot.
4. **The locals**, here `cost`, below the frame pointer.

[Functions and the Call Stack](/how-do-functions-work-in-c#stack-frame) returns to each of these slots when it teaches functions.

Figure 3 draws the two frames with friendly addresses, taking `cost_of`'s frame pointer to be 1000. Every slot is 4 bytes, so the arguments are at $1000 + 8 = 1008$ and $1000 + 12 = 1012$, the return address at 1004, and `cost` at $1000 - 4 = 996$.

![Ten 4-byte stack slots from 1032 down to 996. main's frame: return address at 1032, saved frame pointer at 1028, width = 3 at 1024, height = 4 at 1020, total not set at 1016. cost_of's frame: h = 4 at 1012, w = 3 at 1008, return address into main at 1004, saved frame pointer at 1000 where cost_of's frame pointer points, cost = 60 at 996.](figures/frame-layout.svg)

*Figure 3. The frames of `main` and `cost_of`, with friendly addresses. Arguments sit above the frame pointer, locals below it.*

Press Shift+F11 to step out. `cost_of`'s frame disappears, a note at the top of the stack says what it returned, and the next step stores 60 in `total`. The memory where the frame was is still there, and the next call reuses it. A pointer to a [local of a function that has returned](/how-do-functions-work-in-c#local-lifetime) therefore points at memory some later call will overwrite, and See stops any program that follows one.

The **Variables** tab lists every frame; select an older one, such as an earlier level of a [recursion](/recursion-in-c#frames), to see that call's own copies of its variables.

> [!DEEPER] Going deeper
> This layout is the [cdecl convention](/how-do-functions-work-in-c#calling-convention) of 32-bit x86: arguments are pushed from right to left, `call` pushes the return address, and the function saves the caller's frame pointer and makes room for its locals. On x86-64 Linux and macOS the first six integer arguments travel in registers (four on 64-bit Windows), and optimised code often has no frame pointer, so real 64-bit frames differ in detail; one frame per active call, a return address, and locals that vanish on return carry over unchanged. Overwriting the return address is the classic stack-smashing attack of [Defensive C](/secure-coding-in-c#buffer-overflow).
>
> The C standard leaves the order in which arguments are evaluated unspecified. See evaluates them right to left, as gcc does on 32-bit x86, so in `f(g(), h())`, where `g` and `h` both print, See prints `h`'s output first and another compiler may print `g`'s first; both are correct. `f(i++, i++)` is worse: it changes `i` twice with nothing ordering the two changes, which is undefined behaviour, so no answer is correct. [Who Wins?](/who-wins#unsequenced-ub) explains the difference.

**Problem.** In Figure 3, `cost_of`'s frame pointer holds 1000. `main`'s frame pointer points at `main`'s saved-frame-pointer slot. What is its address, and how many bytes apart are the two frame pointers?

> [!SOLUTION] Show solution
>
> 1. `width` is `main`'s first local, so it sits just below `main`'s saved-frame-pointer slot. From Figure 3, `width` is at 1024, so the slot is at
>
>    $$
>    1024 + 4 = 1028.
>    $$
>
> 2. The two frame pointers are therefore
>
>    $$
>    1028 - 1000 = 28
>    $$
>
>    bytes apart: 12 bytes for `main`'s three locals, 8 for the two arguments, 4 for the return address, and the 4-byte slot that `cost_of`'s frame pointer points at.

<Quiz id="q2" />

## Heap blocks: what malloc makes {#heap-blocks}

Memory that must outlive a call, or whose size is known only at run time, comes from the heap. The next program asks `malloc` for room for three `int` values, stores three scores, adds them and gives the memory back with `free`. [Pointers in C](/an-introduction-to-pointers) and [Dynamic Memory](/dynamic-memory-in-c#malloc-free) teach this properly; here, `scores` holds the address of the block, and `scores[0]` is the first `int` in it.

```c title="scores.c"
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    int *scores = malloc(3 * sizeof *scores);

    if (scores == NULL)
        return 1;
    scores[0] = 90;
    scores[1] = 75;
    scores[2] = 82;
    printf("sum = %d\n", scores[0] + scores[1] + scores[2]);
    free(scores);
    return 0;
}
```

The program prints `sum = 247`. Figure 4 shows the memory picture paused on the `printf` line.

<SeeLink src="verify/see/scores.c" label="Watch the heap block in See" />

![See's memory picture for scores.c. main's frame holds scores, and a blue arrow runs from it to heap block #1, 12 bytes, allocated by malloc at line 6 in main, shown as three ints: 90, 75 and 82. Read-only data holds the format string; the code holds main and the library functions.](figures/see-heap-block.png)

*Figure 4. A heap block in See: its number, size and allocating line, typed as three `int` values, with an arrow from the pointer that holds its address.*

The block's label reads block #1, 12 bytes, allocated by `malloc` at line 6 in `main`: three `int` values of 4 bytes each. Blocks are numbered in the order they were allocated. `malloc` hands back the address of untyped bytes, with no type attached, but See shows the block through the type of the pointer that holds it, so `scores` shows three `int` values rather than twelve loose bytes. The frame holds only the 4-byte address; if `scores` were overwritten, nothing in the program would know where the block was. The allocator keeps a small header in the bytes just before the block.

Step over `free(scores);` and the block is hatched: it has gone back to the allocator. `scores` still holds the same address and the arrow still points at the hatched block. Such a pointer is **dangling**, and See stops a program that reads or writes through it, frees it again, or passes `free` an address inside a block. Delete the `free` line instead and run: when the program ends, the terminal reports a memory leak of 1 block of 12 bytes, allocated by `malloc` at line 6. [Memory Bugs](/memory-leaks-can-leave-you-broke) covers these mistakes in native programs: [use after free](/memory-leaks-can-leave-you-broke#use-after-free), [double free](/memory-leaks-can-leave-you-broke#double-free) and [leaks](/memory-leaks-can-leave-you-broke#memory-leaks).

<Quiz id="q3" />

## Catching a mistake and stepping back {#step-back}

C does not check array bounds, and a loop that runs one step too far is among the commonest bugs in the language. The array here has four elements, `squares[0]` to `squares[3]`, and the condition `i <= 4` lets the loop write a fifth.

```c title="squares.c"
#include <stdio.h>

int main(void)
{
    int squares[4];
    int i;

    for (i = 0; i <= 4; i++)
        squares[i] = i * i;
    printf("last square = %d\n", squares[3]);
    return 0;
}
```

Run it in See. See checks every load and store against what that memory is, so the program stops at line 9 with a memory error that says what happened: a write just past the end of `squares`, an array of 4 ints whose last element is `squares[3]`.

<SeeLink src="verify/see/squares.c" fault="write just past the end" label="Run the overflow in See" />

To see how the program got there, go backwards. While you debug, See records every step. **Step back** (F8) undoes the last line, and memory, the heap, the frames, the input read and the output printed all go back with it. **Step back one statement** (Shift+F8) undoes a single statement. On this bug, debug the program (F5) and continue (F5) until See stops at the bad write. Press F8 once and See is back just before line 9 ran, with `i` already 4. Two more presses take you through the `for` line to the previous pass, where `i` is 3 and `squares[3]` is red again because it has not been written yet. Stepping forward from there with F10 shows `squares[3]` become 9, `i` become 4, and the test `i <= 4` let the body run a fifth time. The test is the mistake, and the fix is `i < 4`.

> [!REALRUN] On a real machine
> Compiled natively with gcc on x86-64 Linux, with no optimisation, the program printed this and exited with status 0, with no warning at compile time:
>
> ```text
> last square = 9
> ```
>
> With `-O2`, gcc spotted the problem while compiling:
>
> ```text
> squares.c:9:20: warning: iteration 4 invokes undefined behavior [-Waggressive-loop-optimizations]
> squares.c:9:16: warning: array subscript 4 is above array bounds of ‘int[4]’ [-Warray-bounds=]
> ```
>
> Built with AddressSanitizer (`-fsanitize=address`), it stopped at the write (three lines of the report):
>
> ```text
> ==2==ERROR: AddressSanitizer: stack-buffer-overflow on address 0x76ca3ccf0030 at pc 0x5b735b1fd32b bp 0x7ffdfe25afa0 sp 0x7ffdfe25af90
> WRITE of size 4 at 0x76ca3ccf0030 thread T0
>     [32, 48) 'squares' (line 5) <== Memory access at offset 48 overflows this variable
> ```

Writing past the end of an array is **[undefined behaviour](/compile-time-versus-run-time#undefined-behaviour)**: the C standard places no requirement on what happens. Natively, the fifth write hit other stack bytes and the program carried on. [Debugging with gdb](/simple-debugging-with-gdb#sanitizers) shows how sanitizers bring this kind of checking to native programs.

The same checks stop a program, at the exact statement, for a NULL pointer dereference, an access past either end of an array or a `malloc` block, use after `free` or a double `free`, following a pointer into a returned function's frame, writing to a string literal, runaway recursion, an overwritten return address, and integer division by zero. Reading a variable that was never set, signed integer overflow, a function that ends without returning its value, and blocks never freed produce warnings, and the program carries on. At build time See warns much as gcc does with `-Wall`.

The rest of the debugger is the usual set, the same ideas gdb offers in [Debugging with gdb](/simple-debugging-with-gdb#break-run). F9 sets a **breakpoint**, which a right-click makes conditional on a C expression such as `i == 3`; **Run to the cursor** is Ctrl+F10; **Animate** steps by itself. The **Watch** tab re-evaluates C expressions at every stop, and its eye button makes a **[watchpoint](/simple-debugging-with-gdb#watch)** that stops whenever that memory changes. The **Bytes** tab shows raw memory and, for each byte, the variable it belongs to and the line that wrote it last.

> [!SEE] Practice in See
> - [Stepping back from a crash](see:lesson/step-back-after-crash) walks through F8 and Shift+F8 after a program stops.
> - [Who changed this value? Watchpoints](see:lesson/watchpoint) finds the line that wrote a variable without stepping through every line.
> - [Average of no numbers](see:example/bugs/divide-by-zero) is a "find the bug" program: let See stop it at the division by zero, then step back to see why no score was ever counted.
> - [A total that starts from rubbish](see:example/bugs/uninit-sum) shows the warning for a variable read before it was set.

<Quiz id="q4" />

## C89 in See, C17 with gcc {#c89-vs-c17}

See implements C89, the first ANSI and ISO standard and the language of the classic textbooks. This series compiles with `gcc -std=c17`; C17 is a corrected edition of C11, which grew out of C99. Most of what changed since C89 is convenience, but a handful of differences decide whether a program builds in See:

| Feature | C89, as See treats it | C99 and later, gcc `-std=c17` |
|---|---|---|
| Line comments `//` | accepted with a warning | standard |
| Declarations after statements | accepted with a warning | standard |
| `for (int i = 0; ...)` | error | standard |
| `long long` | error | an integer of at least 64 bits |
| `snprintf` | no such function | declared in `<stdio.h>` |
| `<stdint.h>`, `<stdbool.h>` | no such header | standard |
| Designated initialisers | error | standard |
| Falling off the end of `main` | exit status undefined (See uses 0) | returns 0 |
| Calling an undeclared function | a warning (implicit declaration) | removed from the language |

Real C89 has neither of the two features See accepts with a warning; See takes them because so much C uses them. Converting a C17 program for See usually takes three edits: move each declaration to the start of its block, write comments as `/* ... */`, and declare loop counters before the loop.

<details><summary>Full program</summary>

The C17 version uses a line comment, a `long long`, a loop counter declared in the `for`, a declaration after a statement and `snprintf`:

```c title="modern.c"
#include <stdio.h>

int main(void)
{
    // C99 and later: a line comment, a long long, and a loop variable
    long long big = 1;
    printf("start\n");
    for (int i = 1; i <= 40; i++)
        big = big * 2;
    char line[32];
    snprintf(line, sizeof line, "2^40 = %lld", big);
    printf("%s\n", line);
    return 0;
}
```

The C89 version computes the same value in a `double`, which holds every whole number up to $2^{53}$ exactly, and formats it with `sprintf`:

```c title="classic.c"
#include <stdio.h>

int main(void)
{
    /* C89: declarations first, block comments, no long long */
    double big = 1.0;
    int i;
    char line[32];

    printf("start\n");
    for (i = 1; i <= 40; i++)
        big = big * 2.0;
    sprintf(line, "2^40 = %.0f", big);
    printf("%s\n", line);
    return 0;
}
```

Both print the same two lines, with gcc and in See:

```text output-of="classic.c"
start
2^40 = 1099511627776
```

</details>

gcc checks C89 for you before you paste a program into See: `-std=c89 -pedantic` turns on the old rules and reports every construct that is not C89.

> [!REALRUN] On a real machine
> gcc 15 on x86-64 Linux, compiling `modern.c` with `gcc -std=c89 -pedantic -Wall -Wextra` (notes and source lines trimmed):
>
> ```text
> modern.c:5:5: error: C++ style comments are not allowed in ISO C90
> modern.c:6:10: warning: ISO C90 does not support ‘long long’ [-Wlong-long]
> modern.c:8:5: error: ‘for’ loop initial declarations are only allowed in C99 or C11 mode
> modern.c:10:5: warning: ISO C90 forbids mixed declarations and code [-Wdeclaration-after-statement]
> modern.c:11:5: warning: implicit declaration of function ‘snprintf’ [-Wimplicit-function-declaration]
> ```
>
> `classic.c` compiles under the same flags with no messages.

> [!DEEPER] Going deeper
> Line comments change the meaning of some C89 programs, which is one reason a strict C89 compiler rejects them. Take a declaration whose line reads `int x = 10 //* divide? */ 2` and whose semicolon is on the next line. C89 has no `//` comment, so the compiler sees `10 /`, then the comment `/* divide? */`, then `2`, and `x` is 5. From C99 on, `//` starts a comment that runs to the end of the line, and `x` is 10. gcc gives 5 with `-std=c89` and 10 with `-std=c17`. See prints 10, with a warning that `//` comments are not part of C89, because it reads them as the later standards do.
>
> Two rules about `main` changed too. In C89, a `main` that reaches its closing brace without `return` gives the operating system an undefined exit status; from C99 on it returns 0. And C89 let a program call a function it had not declared, assuming the function returned `int`; C99 removed that rule, and recent gcc versions reject such calls by default. Writing `return 0;` and including the right headers is correct under every standard.

<Quiz id="q5" />

## Thirty-two bits and sixty-four: ILP32 and LP64 {#ilp32-vs-lp64}

The C standard sets only minimum sizes (at least 16 bits for `int`, 32 for `long`); the exact sizes are the platform's **data model**. This program prints the size in bytes of each basic type and of a pointer, using `sizeof` from [Data Types](/types-in-c#sizeof):

```c title="sizes.c"
#include <stdio.h>

int main(void)
{
    printf("char    %lu\n", (unsigned long) sizeof(char));
    printf("short   %lu\n", (unsigned long) sizeof(short));
    printf("int     %lu\n", (unsigned long) sizeof(int));
    printf("long    %lu\n", (unsigned long) sizeof(long));
    printf("pointer %lu\n", (unsigned long) sizeof(void *));
    printf("float   %lu\n", (unsigned long) sizeof(float));
    printf("double  %lu\n", (unsigned long) sizeof(double));
    return 0;
}
```

```text output-of="sizes.c"
char    1
short   2
int     4
long    8
pointer 8
float   4
double  8
```

That is gcc on 64-bit Linux. In See, a 32-bit machine, the same program prints 4 for `long` and 4 for `pointer`, and the other lines are unchanged. See follows **ILP32**: `int`, `long` and pointers are all 32 bits. 64-bit Linux and macOS follow **LP64**, where `long` and pointers grow to 64 bits and `int` stays at 32. 64-bit Windows, and so the MinGW-w64 compiler of [Building Your C Workbench](/c-development-environment#mingw), follows **LLP64**, where only pointers (and `long long`) are 64 bits. Figure 5 sets the three side by side.

![A grid with one row per type and one column per data model, one small box per byte. char 1, short 2 and int 4 everywhere. long is 4 in ILP32, 8 in LP64 and 4 in LLP64. A pointer is 4 in ILP32 and 8 in LP64 and LLP64. ILP32 is See and 32-bit Linux and Windows, LP64 is 64-bit Linux and macOS, LLP64 is 64-bit Windows.](figures/data-models.svg)

*Figure 5. The size in bytes of each type under the three common data models.*

The difference becomes a bug when code assumes one model:

- An address stored in an `int` loses half its bits on every 64-bit system. Stored in a `long`, it survives on LP64 and breaks on 64-bit Windows.
- `LONG_MAX` is about 2.1 billion under ILP32 and LLP64 and about $9.2 \times 10^{18}$ under LP64, so a `long` counter that is safe on Linux can overflow on Windows or in See.
- `sizeof` gives a [`size_t`](/types-in-c#size-t), an unsigned type that follows the pointer size, so printing it with `%d` is wrong everywhere. C99's `%zu` prints it directly; in C89, cast to `unsigned long` and print with `%lu`, as `sizes.c` does, which works in both worlds.

See's machine is also little-endian, like x86 and nearly every ARM system, so the low byte of an `int` comes first in memory, as the **Bytes** tab shows. Its plain `char` is [signed](/types-in-c#char-signedness), as with gcc on x86; on ARM Linux it is unsigned, another choice the standard leaves to the platform.

**Problem.** A program keeps a table of 250 `long` values and 250 pointers. How many bytes does it take in See (ILP32), on 64-bit Linux (LP64) and on 64-bit Windows (LLP64)?

> [!SOLUTION] Show solution
>
> 1. Under ILP32 a `long` and a pointer are both 4 bytes:
>
>    $$
>    250 \times 4 + 250 \times 4 = 2000 \text{ bytes.}
>    $$
>
> 2. Under LP64 both are 8 bytes:
>
>    $$
>    250 \times 8 + 250 \times 8 = 4000 \text{ bytes.}
>    $$
>
> 3. Under LLP64 a `long` is 4 bytes and a pointer 8:
>
>    $$
>    250 \times 4 + 250 \times 8 = 3000 \text{ bytes.}
>    $$
>
> The same source needs twice the memory on 64-bit Linux that it needs in See, one reason 64-bit builds of a program use more memory than 32-bit ones.

<Quiz id="q6" />

<Quiz id="q7" />

## Lessons, library, reference and tours {#learning-material}

See comes with a course of its own, reached from the **Learn** and **Help** menus, and the chapters of this series point into it.

**Lessons** (Learn, Lessons...) run from the first `printf` to pointers to pointers in 101 lessons and 15 units, through functions and the stack, pointers, strings, the heap, structs and the preprocessor to bugs and how to catch them. Each is a short program that the debugger steps through, explaining every step while the memory picture changes, and you can stop anywhere to change a value or the code.

The **example library** (Learn, Example library...) holds 657 commented programs in 22 categories, from first programs to data structures, files, the classic exercises of the K&R book and programs in several files. Programs that read input come with their answers. The **Find the bug** category has 36 programs with one classic mistake each, such as a missing `&` in `scanf`, strings compared with `==`, or a `switch` case without `break`. Predict the bug before you run the program, then let See confirm it: good practice for the code-reading questions interviewers like.

The **C reference** (F1 on a word in the editor) covers every function, macro, type and constant of the C89 library, every keyword and operator, and ideas such as sequence points and integer promotion, with the traps of each and, mostly, an example that runs with one click.

The **guided tours** (Learn, Guided tours...) walk through the studio; if See is new to you, take the first look and the tour of the memory picture.

From here on, a button under a key program opens a C89 copy of it in See, and a **Practice in See** box at the end of a major section lists lessons and library programs on its topic, usually with one "find the bug" program, to do after you have stepped through the chapter's own programs.

> [!SEE] Practice in See
> - [Hello, memory](see:lesson/hello) is the first lesson: three variables, red until they are set, and a value changed by hand.
> - [A call creates a frame](see:lesson/call-frame) steps into a function and watches its frame appear below `main`.
> - [malloc gives you a heap block](see:lesson/heap-malloc) shows a heap block and the pointer that is the only way to it.
> - [The map of memory](see:lesson/memory-map) visits every region of Figure 1 in one program.

## Projects, files and sharing {#projects-and-sharing}

A folder under `/home/user` is a project: Build compiles every `.c` file in it and links them, so `extern`, `static`, headers and link errors behave as with gcc, as [Multi-File Programs](/my-c-file-is-too-big-multifile-source-compilation#separate-compilation) will use. Samples, library programs and lessons are originals, and saving a changed one makes your own copy. The Build menu can **Show the preprocessed file**, the source after `#include` and macros (see [The C Preprocessor](/the-c-preprocessor#gcc-e)), and **Show what the linker made**, every function, global and string literal with its address. **Run with arguments...** passes [command-line arguments](/structure-of-a-c-program#argc-argv) to `main`.

Programs can read and write files with `<stdio.h>`, and the files appear in the Files panel. **Share** (File menu) packs a project into a link, compressed into the link itself with nothing uploaded, and whoever opens it gets their own copy.

The terminal behaves like a real one in a detail that puzzles beginners. While the program is paused, output still waiting in `stdout`'s buffer is drawn dimmed, because until a newline, a full buffer, an `fflush`, a read from the terminal or a normal exit, it has not really been written. If the program crashes, See says which buffered output was lost; [Standard Streams and Buffering](/inputouput-in-c#line-vs-full) explains why. When a program reads input, type a line and press Enter; Ctrl+D or the EOF button ends the input.

<Quiz id="q8" />

## Where See differs from your real machine {#limits}

See is a teaching machine, and a few of its choices set it apart from the compiled program on your laptop:

- **It checks everything.** Native C does not check bounds, freed memory or uninitialised reads, so a program that See stops may run to the end natively with plausible output, as `squares.c` did, and still be wrong. Undefined behaviour that looks harmless in See can also change when gcc optimises.
- **It is slow.** See does not optimise and checks every byte, so programs run a few hundred times slower than native code. Timing questions belong to gcc, as in [Measuring and Tuning Performance](/profiling-for-performance-tuning-in-c#wall-vs-cpu).
- **It runs [C89](#c89-vs-c17) with addresses fixed and 32 bits wide**, unlike a native 64-bit process, whose addresses [change between runs](#memory-picture).
- **A few corners are simplified**: `long double` is the same as `double`, there is no floating-point exception state, signals cannot arrive from outside, and wide characters work only in the "C" locale.

**Problem.** Add the line `total = total + cost_of(2, 5);` to `carpet.c` just after the first call, and make the format say "calls". Before stepping, predict what the program prints, whether the second call's frame lands at the same addresses as the first one's, and what See shows for `cost` when the second frame appears. Then debug it and check.

> [!SOLUTION] Show solution
>
> 1. The first call returns $3 \times 4 \times 5 = 60$ and the second $2 \times 5 \times 5 = 50$, so `total` is
>
>    $$
>    60 + 50 = 110,
>    $$
>
>    `calls` is 2, and the program prints `cost = 110 after 2 calls`.
> 2. Both calls come from `main` at the same depth, so the second frame is built in exactly the memory the first one used, and every slot has the same address as before.
> 3. `cost` has not been set in the second call, so See draws it red. The value inside is 60, the bytes left over from the first call. This is how an uninitialised local can seem to remember an earlier call, and why a program must not rely on it.

The next chapter, [A Gentle Tour of C](/a-very-gentle-introduction-to-c), starts writing real programs, and each of them can be watched this way.
