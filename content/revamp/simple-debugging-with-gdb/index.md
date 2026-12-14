---
title: "Debugging with gdb"
slug: "simple-debugging-with-gdb"
date: "2023-12-15T02:24:08.617Z"
updated: "2026-12-13"
description: "A debugger stops a running C program at a line you choose and shows its variables. This chapter finds two real loop bugs with gdb, reads a crash through a backtrace and a core file, and lets the sanitizers catch an error that produces no visible symptom."
tags: [c-programming, gdb, debugging, breakpoints, watchpoints, backtrace, core-dump, sanitizers, addresssanitizer]
series: "c-programming"
series_order: 15
teaches: [debugging-process, compile-with-debug-info, gdb-break-run, gdb-next-vs-step, gdb-print-display, gdb-watch, gdb-backtrace, core-dump-analysis, sanitizers, printf-debugging-vs-debugger]
mentions: [dwarf-debug-info, optimization-levels, conditional-breakpoint, temporary-breakpoint, gdb-finish, gdb-until, hardware-watchpoint, stack-frame, sigfpe, exit-status-signal, ulimit-core, apport, systemd-coredump, addresssanitizer, undefinedbehaviorsanitizer, shadow-memory, redzone, valgrind-memcheck, stdout-buffering, heisenbug, ptrace, gdb-attach, debuginfod, int3-breakpoint, unsigned-wraparound, regression-test]
prerequisites: [loops-in-c, a-very-gentle-introduction-to-c, compile-time-versus-run-time, c-development-environment]
merged_from: [simple-debugging-with-gdb]
---

A program that compiles without a single warning can still print the wrong answer or stop with a crash. Reading the source again often does not help, because the source shows what you meant, and the bug lives in what the program actually does. A debugger shows you that: it runs your program under its control, stops it at a line you choose, and lets you read every variable at that moment.

This chapter uses gdb, the GNU debugger, on short programs with loop bugs of the kind [the previous chapter](/loops-in-c) warned about. It then reads a crash with a backtrace and a core file, and adds the sanitizers, compiler options that make the program check itself while it runs.

**Prerequisites:** [Loops](/loops-in-c) for `for`, `while` and off-by-one errors; [A Gentle Tour of C](/a-very-gentle-introduction-to-c#functions) for the small functions in the examples; [Compile Time vs Run Time](/compile-time-versus-run-time) for warnings and undefined behaviour; [Building Your C Workbench](/c-development-environment#apt-packages) for installing gdb.

## How debugging proceeds {#debugging-process}

Changing lines until the output looks right is slow. The thing you notice, such as a wrong number on the screen, is the symptom. The cause is a line of code that computes a wrong value, and that value can travel through several variables and loop iterations before it becomes visible. Debugging works backwards from the symptom to the cause, in five steps:

1. **Reproduce.** Find an input or a command line that shows the failure every time. A bug that appears only sometimes cannot be confirmed as fixed.
2. **Hypothesise.** Make a specific guess, such as "at line 6, when `k` is 4, the loop body never runs".
3. **Observe.** Stop the program where the guess can be checked and look at the values. This is the step a debugger makes fast.
4. **Fix.** Change the code at the cause. Subtracting 2 from a total that comes out 2 too high only hides the symptom for this input.
5. **Re-test.** Run the failing input again, then the inputs that worked before, because a fix can break something else.

![Five steps from Reproduce to Re-test with arrows back to Hypothesise from Observe and from Re-test](figures/debugging-cycle.svg)

*Figure 1. The debugging cycle: every observation either confirms the guess or sends you back to make a better one.*

Keep the input that reproduced the bug and rerun it after every later change; such a saved failing case is a regression test. When the failing input is large, cut it in half and keep the half that still fails. Ten halvings shrink 1000 input lines to one.

<Quiz id="q1" />

## A loop that counts too many primes {#primes-bug}

The program below counts the primes from 1 to 10. Its function `is_prime` returns 1 when `k` is prime and 0 otherwise. It tries every divisor `d` from 2 while `d * d` is below `k`, because a number that has a divisor other than 1 and itself has one no larger than its square root.

```c title="primes.c"
#include <stdio.h>

int is_prime(int k) {
    if (k < 2)
        return 0;
    for (int d = 2; d * d < k; d++)
        if (k % d == 0)
            return 0;
    return 1;
}

int main(void) {
    int count = 0;
    for (int k = 1; k <= 10; k++)
        if (is_prime(k))
            count++;
    printf("primes up to 10: %d\n", count);
    return 0;
}
```

<SeeLink src="verify/see/primes.c" label="Step through this in See" />

It compiles without warnings and prints `primes up to 10: 6`. The primes up to 10 are 2, 3, 5 and 7, so the right answer is 4. The bug reproduces on every run, which settles step 1. A first hypothesis is that `is_prime` returns 1 for two numbers that are not prime. The next sections find out which two and why.

## Compiling for the debugger {#compile-with-debug-info}

A debugger works with machine instructions and memory addresses, while you think in lines and variable names. The option `-g` asks the compiler for a map between the two:

`gcc -Wall -Wextra -g primes.c -o primes`

With `-g`, gcc stores debugging information in extra sections of the executable, in a standard format called DWARF: a line table, which says which instructions came from which source line, and the name, type and location of every function, parameter and variable. Compiled with and without `-g` at the same optimisation level, the program's machine code is byte for byte the same; only the file grows. The source text is not copied in, so gdb reads the `.c` file from disk when it shows you a line.

Without `-g`, gdb still knows the function names from the symbol table, so `break is_prime` works and a backtrace lists `is_prime` and `main`. It cannot say which line is running or what the variables hold: `print k` answers `No symbol "k" in current context.`

The option `-O0`, which is also gcc's default, turns optimisation off. Each statement then becomes its own group of instructions, in source order, and every variable keeps a place in memory for its whole life. With `-O2` the compiler keeps values in registers, deletes variables, reorders work and copies small functions into their callers, which is called inlining, so the program no longer matches the source line by line. Built with `-g -O2`, `primes.c` behaves like this under gdb:

- `break is_prime` reports 3 locations, because the compiler placed copies of `is_prime` inside `main`.
- `print d` and `info locals` show `d = <optimized out>`: no register or memory location holds `d` at that point.
- `next` inside `is_prime` jumps straight back to line 14 in `main`, because the instructions for several lines were merged.

gcc also offers `-Og`, which keeps only the optimisations that do not get in the way of debugging. [Measuring and Tuning Performance](/profiling-for-performance-tuning-in-c#optimization-levels) covers what the levels do for speed.

> [!DEEPER] Going deeper: debug builds and release builds
> - `-g` and `-O2` can be combined, and release builds often are, so that a crash in production can still be mapped to source lines. The debugging information can be moved to a separate file (`objcopy --only-keep-debug`) and removed from the shipped binary with `strip`; gdb finds the separate file again through a build ID recorded in both.
> - A program with undefined behaviour, such as reading past the end of an array, may print the right answer at `-O0` and a wrong one at `-O2`, or the other way round. A bug that changes or vanishes when you add a debugger, a print statement or a different optimisation level is nicknamed a heisenbug, and undefined behaviour or an uninitialised variable is the usual cause.

<Quiz id="q2" />

## Stopping the program: break and run {#break-run}

`gdb ./primes` loads the program and waits at the `(gdb)` prompt without starting it. The option `-q` omits the copyright banner. You set breakpoints first, places where the program must stop, and then start it with `run`. A breakpoint on a line stops the program before that line executes, so at the stop the line's effects have not happened yet.

| Command | Short form | What it does |
|---|---|---|
| `break 15` | `b 15` | stop before line 15 runs |
| `break is_prime` | `b is_prime` | stop at the first line of the function's body |
| `break 15 if k == 4` | | stop at line 15 only when the condition is true |
| `tbreak 15` | | a breakpoint that is deleted after the first stop |
| `run` | `r` | start the program; `run < in.txt` redirects its input and `run 7` passes 7 as a command-line argument |
| `start` | | a temporary breakpoint on `main`, then `run` |
| `continue` | `c` | resume until the next stop |
| `info breakpoints` | `i b` | list breakpoints with their numbers and conditions |
| `delete 1`, `disable 1` | `d 1` | remove breakpoint 1, or switch it off and keep it |
| `list is_prime` | `l` | show the source lines around a function or line |
| `quit` | `q` | leave gdb, killing the program if it is still running |

Pressing Enter on an empty line repeats the last command. If the program is stuck in an infinite loop, Ctrl-C stops it and returns to the prompt.

A condition is any C expression over the variables visible at that line. `break 15 if k == 4` lets the loop run through `k` equal to 1, 2 and 3 and stops on the iteration you care about, which matters when that iteration is number 50,000. `list is_prime` prints lines 1 to 10 of `primes.c` with their numbers, which is how you find the number for `break`.

> [!DEEPER] Going deeper: how a breakpoint works
> gdb controls the program through the `ptrace` system call, which lets one process read and write another's memory and registers. On x86-64, a breakpoint replaces the first byte of the instruction at that line with `0xCC`, the one-byte `int3` trap instruction. When the program executes it, the processor traps, the kernel stops the program and tells gdb, and gdb restores the original byte. To continue, gdb executes the original instruction alone, puts the trap back and resumes. A conditional breakpoint stops the program every time and gdb resumes silently when the condition is false, so a condition inside a loop that runs millions of times slows the program a great deal. gdb also turns off address randomisation for the programs it starts, so their code addresses, such as `0x5555...`, repeat from run to run.

## Moving line by line: next, step and finish {#next-vs-step}

Once the program is stopped, three commands move it forward a little at a time. They differ in what they do when the current line calls a function.

- `next` (`n`) runs the current line completely, including any function it calls, and stops at the next line in the same function.
- `step` (`s`) also runs to the next line, but if the current line calls a function that has debugging information, it stops at the first line inside that function. A library function such as `printf` normally runs as a whole, because gdb has no line information for it. If the C library's debugging information is installed, or you accepted gdb's debuginfod offer to download it, `step` enters `printf` too; `finish` brings you back out.
- `finish` runs until the current function returns, stops in the caller and prints the value that was returned.

![Line 15 of main with arrows: next goes to line 16, step goes to line 4 of is_prime, and finish returns from line 9 to line 15](figures/next-vs-step.svg)

*Figure 2. At a line that calls a function, next stays in main, step enters is_prime, and finish brings you back.*

The transcript below tests the hypothesis on the number 4. The listings in this chapter leave out lines in which gdb prints code addresses and two start-up lines about threads.

```text
$ gdb -q ./primes
(gdb) break 15 if k == 4
(gdb) run

Breakpoint 1, main () at primes.c:15
15	        if (is_prime(k))
(gdb) step
is_prime (k=4) at primes.c:4
4	    if (k < 2)
(gdb) next
6	    for (int d = 2; d * d < k; d++)
(gdb) next
9	    return 1;
(gdb) print k
$1 = 4
(gdb) print 2 * 2 < k
$2 = 0
(gdb) print d
No symbol "d" in current context.
(gdb) finish
15	        if (is_prime(k))
Value returned is $3 = 1
(gdb) next
16	            count++;
```

`step` entered `is_prime` with its parameter shown as `k=4`. One `next` executed the false `if` on line 4. The second `next` went straight from line 6 to line 9, so lines 7 and 8, the body of the loop, never ran. `print 2 * 2 < k` evaluates the loop condition for the first divisor and gives 0, false: the loop gives up before it tries `d = 2`, the function returns 1, as `finish` confirms, and `next` reaches `count++`.

The cause is the condition `d * d < k`. For 4 the only divisor to try is 2, and $2 \times 2 = 4$ equals `k`, so the strict `<` excludes it. For 9 the loop tries 2 and stops before 3. Every square of a prime slips through this way. The fix is `d * d <= k`, and with it the program prints `primes up to 10: 4`.

`print d` failed because `d` is declared in the `for` statement and exists only inside the loop, which is over at line 9; gdb follows C's [scope rules](/you-cannot-get-it-everywhere-scopes#block-scope). Two more commands help with loops: `until`, typed at the end of a loop body, runs on until a line after the loop is reached, and `advance 17` runs until line 17.

<Quiz id="q3" />

## Looking at values: print, display and info {#print-display}

`print` (`p`) evaluates any C expression with the program's current values, even a call to one of its functions, such as `print is_prime(9)`. Each result is numbered, `$1`, `$2` and so on, and later expressions can use those names, as in `print $1 * 2`.

A format letter after a slash changes how the value is shown: `print/x k` prints hexadecimal, `print/t k` binary, `print/d` signed decimal and `print/u` unsigned decimal. `whatis` prints the type of an expression; `whatis 2 * 2 < k` answers `type = int`, because a comparison in C yields an `int` that is 0 or 1, as [Truth, Logic, and Bits](/are-you-logical#truth-values) explains.

`display k` makes gdb print `k` at every later stop, and `undisplay 1` removes display number 1. `info locals` prints every local variable of the current function, and `info args` prints its parameters.

You can also change the program's state. `set var count = 0` stores 0 in `count`, and the program continues with that value. This tests a hypothesis without recompiling: if the right value makes the output correct, the guess survives.

## Watching a variable change {#watch}

Sometimes you do not know which line to break on; you only know that a variable ends with the wrong value. A watchpoint stops the program whenever a chosen variable changes, wherever in the code that happens. In `primes.c` the variable `count` changes exactly when a number is counted as prime, so watching it lists those numbers. The program must be stopped inside `main` before you can name `count`, so the transcript starts with a stop at line 14.

```text
(gdb) break 14
(gdb) run

Breakpoint 1, main () at primes.c:14
14	    for (int k = 1; k <= 10; k++)
(gdb) watch count
Hardware watchpoint 2: count
(gdb) delete 1
(gdb) continue

Hardware watchpoint 2: count

Old value = 0
New value = 1
main () at primes.c:14
14	    for (int k = 1; k <= 10; k++)
(gdb) print k
$1 = 2
(gdb) display k
(gdb) continue

Hardware watchpoint 2: count

Old value = 1
New value = 2
main () at primes.c:14
14	    for (int k = 1; k <= 10; k++)
1: k = 3
```

Each stop reports the old and new value of `count`. The line shown is 14, where the `k++` of the `for` runs next, because gdb stops just after the instruction that stored the new value. Four more `continue` commands showed `k` equal to 4, 5, 7 and 9, so the numbers counted are 2, 3, 4, 5, 7 and 9, and the two that are not prime are 4 and 9; a final `continue` deletes the watchpoint as `main` returns.

> [!DEEPER] Going deeper: hardware and software watchpoints
> "Hardware watchpoint" means that the processor does the watching. An x86-64 processor has four debug address registers, each covering up to 8 bytes, and it traps after any write to those bytes, so the program runs at full speed. When gdb cannot use them, for example for a large structure or more than four locations, it falls back to a software watchpoint: it runs the program one instruction at a time and compares the value after each, which can be thousands of times slower. `rwatch` stops on reads and `awatch` on reads and writes; both need hardware support. `watch count if count > 4` adds a condition, and `watch -l` watches a memory location, which keeps working after the variable that named it goes out of scope.

> [!SEE] Practice in See
> - [Who changed this value?](see:lesson/watchpoint) sets a watch on a variable and stops at each write, as `watch count` did above.
> - [A total that starts from rubbish](see:example/bugs/uninit-sum) shows a first value nobody assigned; watch the total from the start of `main`.

<Quiz id="q4" />

## Reading a crash: backtrace and frames {#backtrace}

A crash stops the program at the instruction that failed; you need to know how it got there and with which values. The program below prints the average of 1 to `n` for `n` equal to 3, 2 and 1, and its outer loop has an off-by-one error.

```c title="avg.c"
#include <stdio.h>

int average(int total, int count) {
    return total / count;
}

int main(void) {
    for (int n = 3; n >= 0; n--) {
        int total = 0;
        for (int k = 1; k <= n; k++)
            total += k;
        printf("average of 1..%d is %d\n", n, average(total, n));
    }
    return 0;
}
```

<SeeLink src="verify/see/avg.c" fault="division by zero" label="Step through this in See" />

See stops at the same division and shows `average` above `main`.

Run on a terminal, it prints three correct lines, `average of 1..3 is 2`, `average of 1..2 is 1` and `average of 1..1 is 1`, and then the shell reports `Floating point exception (core dumped)`. The condition `n >= 0` lets the loop run a fourth time with `n` equal to 0, and `average` divides by 0. Integer division by zero is [undefined behaviour](/compile-time-versus-run-time#division-by-zero). On x86-64 the processor faults and the kernel stops the program with the signal `SIGFPE`, which, despite its name (floating-point exception), also reports integer division faults. The shell's `$?` is 136, because a shell reports death by signal $s$ as $128 + s$ and `SIGFPE` is signal 8; a segmentation fault, signal 11, gives 139.

Under gdb, the program stops at the faulting line instead of dying. `backtrace` (`bt`) prints the chain of function calls that are still active, one line per frame. A frame is the record of one call in progress: which function, with which arguments, and at which line it is executing; [Functions and the Call Stack](/how-do-functions-work-in-c#stack-frame) shows what a frame holds. Frame #0 is the innermost, the function that was running when the signal arrived, and each higher number is the caller of the frame below it.

![Frame 0 is average with total=0 and count=0 at line 4; frame 1 is main at line 12 with n = 0 and total = 0](figures/backtrace-frames.svg)

*Figure 3. The backtrace after the crash: average in frame 0, called from main in frame 1.*

The backtrace of `avg.c` has two frames: `#0 average (total=0, count=0) at avg.c:4` and `#1 main () at avg.c:12`. `print` and `info locals` look at the selected frame, which starts as #0. `frame 1` selects `main`, where `print n` gives 0, and `up` and `down` move one frame at a time. Frame 0 shows that `count` is 0, and frame 1 shows why: the loop in `main` reached `n = 0`. With the condition `n >= 1` the program prints its three lines and exits normally. A recursive function that forgets its base case produces thousands of frames of the same function, as [Recursion](/recursion-in-c#stack-overflow) shows.

> [!SEE] Practice in See
> - [Stepping back from a crash](see:lesson/step-back-after-crash) goes from the line that failed to the earlier line that set up the bad value.
> - [Average of no numbers](see:example/bugs/divide-by-zero) divides by a count that stayed zero because no scores were entered; when See stops at the division, look at `count` and `sum` in the frame of `main`.

<Quiz id="q5" />

## Core dumps: debugging after the fact {#core-dumps}

Some crashes happen where you cannot run a debugger: on a test server, on a user's machine, or once in a thousand runs. A core dump is a file containing the memory of the process and its registers at the moment it died, so gdb can show the backtrace and variables afterwards.

- The shell's limit on core file size must allow one. Many shells start with a limit of 0; `ulimit -c unlimited` lifts it for that shell and the programs it starts.
- The system decides where the core goes. Traditionally it is a file named `core` in the current directory, but many Linux distributions pass it to a crash collector, such as apport on Ubuntu or systemd-coredump, so the shell can print `(core dumped)` while no file appears. With systemd-coredump, `coredumpctl gdb` opens the latest dump.
- gdb's `generate-core-file` writes a core of the program it controls, and `gcore` does the same for a running process, given its process ID, without stopping it for good. `gdb -p PID` attaches to a running process, for example a hung one, and stops it where it is. On Ubuntu the Yama setting `ptrace_scope` normally allows this only for your own child processes or with `sudo`.

To open a core, give gdb the executable and the core file: `gdb ./avg avg.core`. It must be the same executable that crashed, built with `-g` for lines and variables. The program is not running, so `bt`, `frame`, `print` and `info locals` work, while `next`, `step` and `continue` do not.

> [!REALRUN] On a real machine
> `avg.c` built with gcc `-g -O0` on x86-64 Linux and run under gdb. The program stops at the signal, and `generate-core-file` saves a core, which a second gdb then opens. Abridged: start-up lines about threads, a `print` command, a warning and the program's full path are left out.
>
> ```text
> $ gdb -q ./avg
> (gdb) run
>
> Program received signal SIGFPE, Arithmetic exception.
> 0x000055555555515b in average (total=0, count=0) at avg.c:4
> 4	    return total / count;
> (gdb) bt
> #0  0x000055555555515b in average (total=0, count=0) at avg.c:4
> #1  0x00005555555551a6 in main () at avg.c:12
> (gdb) frame 1
> #1  0x00005555555551a6 in main () at avg.c:12
> 12	        printf("average of 1..%d is %d\n", n, average(total, n));
> (gdb) info locals
> total = 0
> n = 0
> (gdb) generate-core-file avg.core
> Saved corefile avg.core
> $ gdb -q ./avg avg.core
> Program terminated with signal SIGFPE, Arithmetic exception.
> #0  0x000055555555515b in average (total=0, count=0) at avg.c:4
> 4	    return total / count;
> (gdb) frame 1
> #1  0x00005555555551a6 in main () at avg.c:12
> 12	        printf("average of 1..%d is %d\n", n, average(total, n));
> (gdb) print n
> $1 = 0
> ```
>
> The hexadecimal numbers are code addresses: frame #0 stopped in the middle of line 4, at the division instruction, and frame #1 just after the call on line 12. The core reproduces the live session's frames and values. It was 794,456 bytes for this tiny program, because it holds the program's memory, including the C library's. Running `./avg` directly also printed `(core dumped)`, yet no `core` file appeared, because this Ubuntu system hands core dumps to its crash collector.

> [!WARNING]
> A core file contains everything that was in the program's memory, including any passwords, keys or personal data it was handling. Treat core files from real systems as confidential.

<Quiz id="q6" />

## Sanitizers: let the compiler add the checks {#sanitizers}

gdb shows what the program does, but only where you look, and some bugs give no hint at all. The program below adds four scores, and its loop runs one step too far.

```c title="sum.c"
#include <stdio.h>

int main(void) {
    int scores[4] = {6, 8, 10, 12};
    int sum = 0;
    for (int i = 0; i <= 4; i++)
        sum += scores[i];
    printf("sum = %d\n", sum);
    return 0;
}
```

<SeeLink src="verify/see/sum.c" fault="past the end" label="Step through this in See" />

See needs no compiler option for this: it stops at the read of the element after the last.

With `i <= 4` the loop reads `scores[4]`, an element that does not exist. Reading past the end of an array is [undefined behaviour](/introduction-to-arrays#out-of-bounds): the C standard says nothing about the result. Built with `-O0`, the program printed `sum = 36`, the correct total, because the 4 bytes after the array happened to hold 0, and a different compiler, optimisation level or neighbouring variable can change that. The `-O0` build compiled silently; with `-O2`, gcc warned that iteration 4 invokes undefined behavior and named the option `-Waggressive-loop-optimizations`.

A sanitizer is a compiler option that adds checking code to the program. The address sanitizer, enabled with `-fsanitize=address`, places a guard area called a redzone around every array. It records which bytes are valid in shadow memory, one shadow byte for every 8 bytes of program memory, and consults it before each load or store. An access to a redzone stops the program with a report naming the kind of error, the line and the variable.

![scores[0] to scores[3] at 1000 to 1012 holding 6, 8, 10, 12, followed by a redzone from 1016; scores[4] points into the redzone](figures/asan-redzone.svg)

*Figure 4. With the address sanitizer, the bytes just past the array are a poisoned redzone, so reading scores[4] is caught.*

With the array at 1000, `scores[i]` is at $1000 + 4i$, so `scores[4]` is at 1016, the first byte after the array and the first byte of the redzone.

> [!REALRUN] On a real machine
> `sum.c` built with gcc and `-g -fsanitize=address` into `sum_asan`, on x86-64 Linux. The report is abridged: the full one also lists the call chain and a map of shadow bytes with a legend.
>
> ```text
> $ ./sum_asan
> ==3==ERROR: AddressSanitizer: stack-buffer-overflow on address 0x7248402f0030 at pc 0x5ae283600425 bp 0x7ffe8b474560 sp 0x7ffe8b474550
> READ of size 4 at 0x7248402f0030 thread T0
>   This frame has 1 object(s):
>     [32, 48) 'scores' (line 4) <== Memory access at offset 48 overflows this variable
> =>0x7248402f0000: f1 f1 f1 f1 00 00[f3]f3 00 00 00 00 00 00 00 00
> ```
>
> The omitted call chain starts with `main` at `sum.c` line 7. The array occupies bytes 32 to 47 of `main`'s frame, and the 4-byte read at offset 48 is the first byte after it. In the shadow line each pair of hex digits describes 8 bytes: `f1` is the redzone before the array, the two `00` are the 16 bytes of `scores`, and `f3` is the redzone after it, bracketed where it was hit. The program exited with status 1 before printing the sum.
>
> The undefined behaviour sanitizer, `-fsanitize=undefined`, checks for signed overflow, division by zero, invalid shifts and out-of-range indexes into arrays of known size. Built with it, `avg.c` printed `runtime error: division by zero` for line 4 just before the `SIGFPE`. Both sanitizers can be enabled together with `-fsanitize=address,undefined`; built that way, `sum.c` first reported `runtime error: index 4 out of bounds` for line 7 and then the address sanitizer's report.

Sanitizers check only the code that a run executes, so they find the bugs your tests reach. The address sanitizer typically makes a program about twice as slow and uses much more memory, so sanitizers are for testing builds; the protections meant for release builds are in [Defensive C](/secure-coding-in-c#hardening-flags). Valgrind's Memcheck finds many of the same errors in an unmodified program, though not overruns of stack arrays like the one in `sum.c`, because it checks bounds only for heap blocks. It runs much more slowly and cannot be combined with the address sanitizer; [Memory Bugs](/memory-leaks-can-leave-you-broke#tools) compares the tools. A good default while developing is to build with `-g -fsanitize=address,undefined` and run every test that way.

> [!SEE] Practice in See
> - [Squares table that writes one too many](see:example/bugs/off-by-one-squares) stops with a memory error; see which element the loop was writing.
> - [Name badge with a buffer that is too small](see:example/bugs/strcpy-small-buffer) overruns an array that holds eight characters; watch where the extra bytes land.

<Quiz id="q7" />

## printf debugging and when to use the debugger {#printf-debugging}

The oldest debugging tool is a `printf` placed where you want to look. In `primes.c`, adding `printf("counted %d\n", k);` next to `count++` (with braces around the two statements) prints one `counted` line for each of 2, 3, 4, 5, 7 and 9, which identifies 4 and 9 as quickly as the watchpoint did. Print statements work in any build without extra tools and log a whole run, which suits long runs and bugs that depend on timing. They also have weaknesses:

- Every new question means editing, recompiling and rerunning, and the inserted lines have to be removed again.
- They change the program. Extra output changes timing and memory layout, which can hide a bug caused by undefined behaviour.
- Their output can be lost exactly when you need it most.

With glibc, `stdout` on a terminal is line buffered, so each line appears at its newline. Redirected to a file or a pipe it is fully buffered, and the text waits in the program's memory until the buffer fills or the program ends normally, as [Talking to the Terminal](/basic-inputoutput-channels#redirection-and-buffering) explains and [Standard Streams, Buffering, and File Descriptors](/inputouput-in-c#line-vs-full) covers in depth. A program killed by a signal never empties its buffer. Run as `./avg > log.txt`, the crashing program left `log.txt` empty, 0 bytes, although on a terminal the same run shows three lines. Debug output that must survive a crash goes to `stderr`, which the C standard never fully buffers (glibc leaves it unbuffered), as in `fprintf(stderr, "n = %d\n", n);`, or is followed by `fflush(stdout)`.

A debugger answers new questions without recompiling, stops on a condition or a change of value, and examines crashes and core files. A reasonable rule is to reach for the debugger when you do not yet know where to look, and for a few print statements when you know which values you want to follow across a whole run. The graphical debuggers of VS Code and CLion ([Building Your C Workbench](/c-development-environment#vscode-wsl)) drive gdb underneath, and `gdb -tui` shows the source above the prompt.

<Quiz id="q8" />

## Exercises: three loop bugs {#exercises}

Each program compiles and runs but gives a wrong result. Use gdb to confirm the cause before you change anything.

**Exercise 1.** This program should print the sum of the digits of 1234, which is 10. It prints `digit sum = 9`. Stop it at the `printf` and find out why.

```c title="digit_sum.c"
#include <stdio.h>

int main(void) {
    int n = 1234;
    int sum = 0;
    while (n > 9) {
        sum += n % 10;
        n /= 10;
    }
    printf("digit sum = %d\n", sum);
    return 0;
}
```

> [!SOLUTION] Show solution
> 1. `break 10` and `run` stop the program at the `printf`, after the loop. There `print n` gives `$1 = 1` and `print sum` gives `$2 = 9`. The loop has finished while one digit, 1, is still in `n`.
> 2. Follow the loop by hand. Each iteration adds the last digit and removes it:
>
>    $$
>    \begin{aligned}
>    n &: 1234 \to 123\\
>      &\to 12 \to 1\\
>    \text{sum} &= 4 + 3 + 2 = 9
>    \end{aligned}
>    $$
>
> 3. When `n` reaches 1 the condition `n > 9` is false, so the leading digit is never added. The loop must continue while any digit remains, which means while `n > 0`. With that change the program prints `digit sum = 10`.
> 4. Check the edge cases: for `n = 7` the fixed loop gives 7, and for `n = 0` it gives 0. A negative `n` needs its own handling, because `%` keeps the sign of the dividend.

**Exercise 2.** This countdown should print 5, 4, 3, 2, 1 and 0. Instead it never stops: after 0 it prints 4294967295, 4294967294 and so on. gcc's `-Wextra` already warned, under the option `-Wtype-limits`, that a comparison of an unsigned expression with `>= 0` is always true. Use a conditional breakpoint to stop at the first wrong value.

```c title="countdown.c"
#include <stdio.h>

int main(void) {
    unsigned int start = 5;
    for (unsigned int u = start; u >= 0; u--)
        printf("%u\n", u);
    return 0;
}
```

> [!SOLUTION] Show solution
> 1. A correct value never exceeds 5, so `break 6 if u > 5` stops at the first bad one. After `run`, gdb stops at line 6 and `print u` gives `$1 = 4294967295`, `print/x u` gives `$2 = 0xffffffff`, `print (int) u` gives `$3 = -1`, and `print u + 1` gives `$4 = 0`.
> 2. `u` is unsigned, so it can never be negative and `u >= 0` is always true, as the warning said. Arithmetic on a 32-bit `unsigned int` wraps around modulo $2^{32}$, so decrementing 0 gives the largest value:
>
>    $$
>    \begin{aligned}
>    0 - 1 &\equiv 2^{32} - 1\\
>          &= 4294967295
>    \end{aligned}
>    $$
>
> 3. The loop can never end. Without a breakpoint, Ctrl-C in gdb would stop the hung program and `print u` would show the runaway value.
> 4. One fix keeps the unsigned type and tests before decrementing: `for (unsigned u = start + 1; u-- > 0;)`. The test compares the old value with 0 and then decrements, so the body sees 5 down to 0. A signed `int` counter with `u >= 0` also works. [Conversions](/type-promotion-in-c#overflow) explains unsigned wraparound.

**Exercise 3.** This program reads integers until the input ends and prints the largest. Given `4 9 2` it prints `max = 9`, but given `-7 -3 -9` it prints `max = 0`. In gdb, `run < neg.txt` feeds the program a file containing `-7 -3 -9`. Watch `max` to find the bug.

```c title="max.c"
#include <stdio.h>

int main(void) {
    int x;
    int max = 0;
    while (scanf("%d", &x) == 1)
        if (x > max)
            max = x;
    printf("max = %d\n", max);
    return 0;
}
```

> [!SOLUTION] Show solution
> 1. `break 6`, `run < neg.txt` and `watch max` set a watchpoint once `max` exists. The next `continue` never stops for a change. The program prints `max = 0`, and gdb then reports that watchpoint 2 was deleted because `main` has returned. The variable was never assigned inside the loop.
> 2. The comparison `x > max` fails for every input, because even the largest input is below the starting value:
>
>    $$
>    \begin{aligned}
>    \max(-7, -3, -9) &= -3\\
>    -3 &< 0
>    \end{aligned}
>    $$
>
>    so `max` keeps the 0 it started with, a number that was never in the input.
> 3. Start `max` from the first number read: `if (scanf("%d", &max) != 1)` reports that there were no numbers and returns, and the loop compares the remaining numbers with it. The program then prints `max = -3` for this input and `no numbers` for an empty one.
> 4. Starting from `INT_MIN` from `<limits.h>` also gives -3 here, but an empty input would then print `INT_MIN` as if it had been read.

The frames in this chapter appeared and disappeared without any explanation of what a call does. [Functions and the Call Stack](/how-do-functions-work-in-c#call-stack) opens them up: how arguments are passed, where a return address is kept, and why a frame's local variables vanish when the function returns.
