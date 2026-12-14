---
title: "Measuring and Tuning Performance: Timers, Profilers, Branch Hints, register, and volatile"
slug: "profiling-for-performance-tuning-in-c"
date: "2023-12-31T04:27:54.004Z"
updated: "2026-12-13"
description: "How to time C code with clock, clock_gettime and timespec_get, find the hot spot with gprof and perf, and understand what branch prediction, __builtin_expect, register and volatile tell the compiler and the processor."
tags: [c-programming, performance, profiling, gprof, perf, clock-gettime, branch-prediction, builtin-expect, register, volatile, signals]
series: "c-programming"
series_order: 37
teaches: [cpu-time-vs-wall-time, clock-and-clocks-per-sec, clock-gettime-monotonic, timespec-get, benchmarking-pitfalls, optimization-levels, gprof-workflow, perf-record-report, builtin-expect-likely-unlikely, register-keyword, volatile-semantics, volatile-sig-atomic-t, volatile-not-for-threads]
mentions: [as-if-rule, dead-code-elimination, amdahls-law, inlining, branch-misprediction-penalty, two-bit-saturating-counter, conditional-move, vectorization, profile-guided-optimization, signals, sigaction, async-signal-safety, data-race, stdatomic, memory-mapped-io, setjmp-longjmp, sieve-of-eratosthenes, qsort-comparator]
prerequisites: [how-do-functions-work-in-c, the-c-preprocessor, function-pointers-are-easy, dynamic-memory-in-c]
merged_from: [profiling-for-performance-tuning-in-c, timestamps-for-measuring-time-taken-in-c, branch-prediction-in-c-using-gcc, faster-variables, are-you-volatile]
---

Before you change a line of a slow program, you need two facts: how slow it is, and where in the code the time goes. This chapter gets the first from the clocks of the C library and POSIX and the second from the profilers gprof and perf. It then studies one effect that profiles often expose, the mispredicted branch, and three ways to tell the compiler something it cannot see for itself: `__builtin_expect`, `register` and `volatile`.

**Prerequisites:** [Functions and the Call Stack](/how-do-functions-work-in-c) for calls and inlining, [The C Preprocessor](/the-c-preprocessor) for function-like macros, [Function Pointers and Callbacks](/function-pointers-are-easy#qsort) for `qsort`, and [Dynamic Memory](/dynamic-memory-in-c) for `calloc` in the final exercise.

## Wall-clock time and CPU time {#wall-vs-cpu}

"How long did it take?" has two different answers, and choosing the wrong one makes a measurement useless.

Wall-clock time, also called elapsed or real time, is what a clock on the wall shows between the start and the end. It includes every moment of waiting: for the disk, the network, the keyboard, a `sleep` call, or other programs that the operating system runs first. CPU time, also called processor time, counts only the moments when a processor was executing the program's instructions. It is usually split into user time, spent in your own code and libraries, and system time, spent in the kernel on the program's behalf.

![A one-second run: computing from 0 to 0.25 s, waiting from 0.25 to 0.75 s, computing from 0.75 to 1.0 s](figures/wall-vs-cpu.svg)

*Figure 1. Wall-clock time spans the whole run; CPU time adds up only the computing parts.*

In Figure 1 the program computes for 0.25 s, waits for 0.5 s, and computes for another 0.25 s. The wall-clock time is 1.0 s and the CPU time is 0.5 s. For a program with one thread, CPU time can never exceed wall-clock time. With several threads it can, because every busy core adds its own CPU time.

CPU time measures the cost of a computation and changes little when the machine is busy, so it suits comparisons of algorithms. Wall-clock time is what a user waits for, and it is the right measure for code that does I/O or runs several threads. The shell's `time` command prints both: `real` is wall-clock time, and `user` plus `sys` is CPU time.

<Quiz id="q1" />

## Reading the clocks in C {#reading-clocks}

C and POSIX provide several clocks, which differ in what they count, in their resolution, and in whether they can jump.

### clock and CLOCKS_PER_SEC {#clock}

The standard function `clock()`, declared in `<time.h>`, returns the processor time used by the program so far, as a value of the arithmetic type `clock_t`. The units are ticks; dividing by the macro `CLOCKS_PER_SEC` gives seconds. Only the difference between two calls is meaningful, because the starting point of the count is left to the implementation. If processor time is not available, `clock()` returns `(clock_t)(-1)`.

On Linux `clock_t` is an integer type, so the division needs care. Suppose the two calls return 250000 and 750000 and `CLOCKS_PER_SEC` is 1000000, the value POSIX systems use. Then `(c1 - c0) / CLOCKS_PER_SEC` divides 500000 by 1000000 in integer arithmetic and gives 0. Converting first, as in `(double)(c1 - c0) / CLOCKS_PER_SEC`, gives 0.5.

### clock_gettime and the monotonic clock {#clock-gettime}

For wall-clock intervals, POSIX provides `clock_gettime(clock_id, &ts)`. It fills a `struct timespec`, which has two members: `tv_sec`, whole seconds, and `tv_nsec`, nanoseconds from 0 to 999999999. The first argument selects the clock:

| Clock | What it counts | Can it jump? |
|---|---|---|
| `CLOCK_REALTIME` | calendar time since 1970 | yes, when the system time is set |
| `CLOCK_MONOTONIC` | time since an unspecified start, usually boot | no, it only moves forward |
| `CLOCK_PROCESS_CPUTIME_ID` | CPU time of the whole process | no |
| `CLOCK_THREAD_CPUTIME_ID` | CPU time of the calling thread | no |

A time-synchronisation service can set the calendar clock forward or back at any moment, and an interval measured across such a change comes out wrong, possibly negative. For intervals, use `CLOCK_MONOTONIC`.

The program below measures a one-second `sleep` with both kinds of clock. Its first line asks for the POSIX declarations of `clock_gettime` and `sleep`, which `-std=c17` hides, as [File descriptors](/inputouput-in-c#file-descriptors) explained.

```c title="wall_cpu.c"
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <time.h>
#include <unistd.h>

static double seconds_between(struct timespec a, struct timespec b) {
    return (double)(b.tv_sec - a.tv_sec) + (b.tv_nsec - a.tv_nsec) / 1e9;
}

int main(void) {
    struct timespec w0, w1;
    clock_t c0 = clock();
    clock_gettime(CLOCK_MONOTONIC, &w0);

    sleep(1);                       /* waiting, not computing */

    clock_gettime(CLOCK_MONOTONIC, &w1);
    clock_t c1 = clock();
    printf("wall: %.1f s\n", seconds_between(w0, w1));
    printf("cpu:  %.1f s\n", (double)(c1 - c0) / CLOCKS_PER_SEC);
    return 0;
}
```

It prints `wall: 1.0 s` and `cpu:  0.0 s`: while the program sleeps, it uses almost no processor time.

`seconds_between` subtracts seconds and nanoseconds separately. The nanosecond difference may be negative, and the next question shows why that is correct.

**Question.** A timer reads 5 s and 900000000 ns at the start and 7 s and 100000000 ns at the end. What does `seconds_between` return?

> [!SOLUTION] Show solution
> 1. The start is 5.9 s and the end is 7.1 s, so the answer should be 1.2 s.
> 2. The seconds part gives $7 - 5 = 2$. The nanosecond part is negative, because $10^8 < 9 \times 10^8$:
>
>    $$
>    \begin{aligned}
>    \Delta &= (7 - 5) + \frac{10^8 - 9 \times 10^8}{10^9}\\
>    &= 2 - 0.8\\
>    &= 1.2 \text{ s}
>    \end{aligned}
>    $$
>
> 3. The negative nanosecond difference "borrows" from the seconds, exactly as in subtraction by hand. Code that keeps the nanosecond difference in an unsigned variable gets this case wrong.

### timespec_get, the clock in ISO C {#timespec-get}

C11 added `timespec_get(&ts, TIME_UTC)` to `<time.h>`. It fills the same `struct timespec` and returns `TIME_UTC` on success and 0 on failure. Being ISO C, it also works without POSIX, for example with Microsoft's compiler. `TIME_UTC` is calendar time, so it can jump like `CLOCK_REALTIME`. C23 adds an optional `TIME_MONOTONIC` base.

Older code also uses `time()`, which counts whole seconds, and `gettimeofday()`, an obsolescent POSIX calendar clock in microseconds that can jump.

> [!DEEPER] Going deeper: traps in clock()
> - On Linux, `clock()` adds up the CPU time of every thread in the process. A parallel section that runs four threads for 1 s of wall-clock time reports about 4 s.
> - Microsoft's C library implements `clock()` as wall-clock time since the program started, and its `CLOCKS_PER_SEC` is 1000, so the same measurement means different things on Windows and on Linux.
> - Where `clock_t` is a 32-bit signed integer and `CLOCKS_PER_SEC` is one million, the count overflows after $2^{31} / 10^6 \approx 2147$ s, about 36 minutes of CPU time.
> - `clock_getres(clock_id, &ts)` reports the resolution of a POSIX clock. Even a clock that counts in nanoseconds cannot time a single very short operation, because reading the clock takes longer than the operation; time many repetitions instead.

<Quiz id="q2" />

## What the optimiser may do to a benchmark {#optimiser-and-benchmarks}

A benchmark is a program written to be timed, and the compiler can quietly change what it measures.

The C standard describes the meaning of a program in terms of an abstract machine and allows the compiler to generate any code that produces the same observable behaviour. Observable behaviour consists of accesses to `volatile` objects, the data written to files, and the input and output of interactive devices. This is called the as-if rule. Time is not on the list. A computation whose result never reaches any output can be deleted, a computation on constants can be done at compile time, and code can move across a call to a timer as long as the output stays the same.

Consider a loop that adds the numbers from 0 to 999999999 into `sum`, between two calls to `clock_gettime`, and then prints only the elapsed time. Built without optimisation, the program performs all billion additions. Built with `-O2`, gcc deletes the loop, because the value of `sum` never reaches any output, and the program reports a time of zero. gcc gives no warning, and clang only warns that `sum` is set but never used.

### Optimisation levels {#optimization-levels}

The `-O` options of gcc and clang select how hard the compiler works on the generated code.

| Option | What it does | Typical use |
|---|---|---|
| `-O0` | no optimisation; variables are kept in memory | the default; debugging |
| `-Og` | optimisations that keep debugging accurate | debug builds |
| `-O1` | basic optimisations, quick to compile | rare on its own |
| `-O2` | nearly all optimisations that do not trade size for speed | release builds |
| `-O3` | `-O2` plus more aggressive loop transformations | numeric code, after measuring |
| `-Os` | like `-O2`, but prefers smaller code | embedded systems |
| `-Ofast` | `-O3` plus floating-point shortcuts that break IEEE rules | only with care |

Timings at `-O0` mostly measure loads and stores that an optimised build keeps in registers, so measure the build you ship, usually `-O2`. [Debugging with gdb](/simple-debugging-with-gdb#compile-with-debug-info) explains why debugging works best at `-O0` or `-Og`; for profiling, add `-g` to the `-O2` build so that the profiler can show source lines.

### A checklist for honest measurements {#benchmark-pitfalls}

1. Use every result: print it, or store it in a `volatile` variable (see the [volatile section](#volatile)). This makes the result observable, but it does not by itself make the work happen, because the compiler may compute the same value more cheaply.
2. Read inputs from the command line or a file when the compiler could otherwise fold them into constants. Even that may not be enough: clang replaces the summing loop above with the closed formula for the sum even when the bound is read at run time, so time work that the compiler cannot shortcut.
3. Repeat the work until the measured time is at least a tenth of a second, so that reading the clock costs a negligible fraction.
4. Run several times and report the minimum or the median. The first run pays for page faults, cold caches and a processor that has not yet raised its clock frequency.
5. Change one thing at a time, on an otherwise quiet machine.
6. Test realistic data. The same code on the same values can run ten times faster in one order than in another, as the [branch prediction section](#branch-prediction) shows.

<Quiz id="q3" />

## Finding the hot spot with gprof and perf {#profilers}

A timer tells you how long a program takes; a profiler tells you which functions and lines take that time. The difference matters because speeding up code that runs rarely saves almost nothing. If a program runs for 10 s and function `f` accounts for 9 s of it, making `f` twice as fast brings the total to $1 + 4.5 = 5.5$ s. Making the remaining 1 s of code infinitely fast would only bring it to 9 s. This limit is Amdahl's law, which [the CPU performance equation](/the-cpu-performance-equation#amdahl) develops further.

The program below adds up the primes up to 2000000 by trial division; the sum is 142913828922. It needs `long long`: the sum is far beyond the range of a 32-bit integer, and `long` is only 32 bits wide on 64-bit Windows.

```c title="prime_sum.c"
#include <stdbool.h>
#include <stdio.h>

bool is_prime(int n) {
    if (n < 2)
        return false;
    for (int i = 2; i * i <= n; i++)
        if (n % i == 0)
            return false;
    return true;
}

long long sum_primes(int limit) {
    long long sum = 0;
    for (int n = 2; n <= limit; n++)
        if (is_prime(n))
            sum += n;
    return sum;
}

int main(void) {
    int limit = 2000000;
    printf("sum of primes up to %d = %lld\n", limit, sum_primes(limit));
    return 0;
}
```

### gprof {#gprof}

gprof, part of the GNU binutils, needs three steps:

1. Compile and link with `-pg`. The compiler inserts a call to a counting routine at the entry of every function, and the startup code arranges for the program counter to be sampled about 100 times per second.
2. Run the program. When it exits through `return` from `main` or through `exit`, it writes the counts and samples to a file named `gmon.out` in the current directory. A program killed by a signal writes nothing.
3. Run `gprof ./prime_sum gmon.out` to print the report. The option `-b` leaves out the long explanations of each column.

The flat profile lists each function with its share of the samples (`% time`, `self seconds`) and its exact number of calls. The call graph shows each function's callers and callees and how the time divides between them.

> [!REALRUN] On a real machine
> gcc on x86-64 Linux, flat profiles only. The first build uses `-O2 -pg`; the second adds `-fno-inline`, which stops gcc from copying small functions into their callers.
>
> ```text
> $ gcc -O2 -pg prime_sum.c -o ps_O2 && ./ps_O2
> sum of primes up to 2000000 = 142913828922
> $ gprof -b ps_O2 gmon.out
> Each sample counts as 0.01 seconds.
>   %   cumulative   self              self     total
>  time   seconds   seconds    calls  ms/call  ms/call  name
> 100.00      0.20     0.20        1   200.00   200.00  sum_primes
>
> $ gcc -O2 -fno-inline -pg prime_sum.c -o ps_O2noinline && ./ps_O2noinline
> sum of primes up to 2000000 = 142913828922
> $ gprof -b ps_O2noinline gmon.out
> Each sample counts as 0.01 seconds.
>   %   cumulative   self              self     total
>  time   seconds   seconds    calls  ms/call  ms/call  name
> 100.00      0.20     0.20  1999999     0.00     0.00  is_prime
>   0.00      0.20     0.00        1     0.00   200.00  sum_primes
> ```
>
> In the first profile `is_prime` is missing: at `-O2` gcc inlined it into `sum_primes`, so its time is charged to the caller. With inlining turned off, `is_prime` takes all 20 samples and is called 1999999 times, once for each $n$ from 2 to 2000000. Twenty samples of 0.01 s each are a coarse picture; a run of several seconds gives a steadier one.

> [!DEEPER] Going deeper: the limits of gprof
> - Call counts are exact, but times are estimates from sampling. gprof divides a function's time among its callers in proportion to the call counts, which is wrong when some calls are much more expensive than others.
> - Time spent inside shared libraries and the kernel is usually missing, because those parts were not compiled with `-pg`.
> - gprof handles multithreaded programs poorly; typically only the main thread's activity is recorded.
> - On some older Linux toolchains, gprof produced empty flat profiles for position-independent executables, the default on many distributions; linking with `-no-pie` was the workaround.

### perf {#perf}

On Linux, `perf` is the standard modern profiler. It needs no recompilation: it uses the processor's hardware performance counters to interrupt the program thousands of times per second and record where it was, including time in shared libraries and, with enough permission, the kernel. Three commands cover most uses:

- `perf stat ./prime_sum` prints totals for events such as cycles, instructions, branches and branch misses.
- `perf record -g ./prime_sum` samples the program and its call stacks into a file `perf.data`, and `perf report` then shows the functions sorted by their share of samples.
- `perf annotate sum_primes` shows the source lines and machine instructions of one function, each with its share of the samples; at `-O2` the loop of the inlined `is_prime` appears inside it.

Build with `-O2 -g` so that perf can match the instructions of the code you ship to source lines. The compiler's `-g` adds debugging information, such as variable names, types and the map from instructions to source lines, without changing the generated code. The `-g` of `perf record` is a different flag: it finds callers by following frame pointers, which gcc and clang omit from optimised x86-64 code, so for call stacks also compile with `-fno-omit-frame-pointer` or record with `perf record --call-graph dwarf`. The kernel's usual default lets ordinary users profile their own user-space code but not the kernel, and some distributions restrict perf further. Valgrind's `callgrind` tool is an alternative that counts every instruction exactly, at the price of running dozens of times more slowly.

<Quiz id="q4" />

## Sorted data runs faster: branch prediction {#branch-prediction}

Profiles sometimes point at a loop that does very little work per iteration and still runs slowly. One common cause is a branch the processor cannot predict.

The function below scans 32768 random values from 0 to 255 and copies the ones that are at least 128 into an array `out`. It repeats the scan 5000 times and returns the total number of values kept. The complete program fills the data with `rand`, times `keep_big` once, sorts the data with `qsort`, and times it again.

```c title="filter_bench.c (key part)"
static long long keep_big(const int *data) {
    long long kept = 0;
    for (int r = 0; r < REPS; r++) {
        int k = 0;
        for (int i = 0; i < N; i++)
            if (data[i] >= 128)     /* the branch under test */
                out[k++] = data[i];
        kept += k;
    }
    return kept;
}
```

<details><summary>Full program</summary>

```c title="filter_bench.c"
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define N 32768
#define REPS 5000

int out[N];                 /* external, so the stores cannot be dropped */

static int cmp_int(const void *a, const void *b) {
    int x = *(const int *)a, y = *(const int *)b;
    return (x > y) - (x < y);
}

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + t.tv_nsec / 1e9;
}

static long long keep_big(const int *data) {
    long long kept = 0;
    for (int r = 0; r < REPS; r++) {
        int k = 0;
        for (int i = 0; i < N; i++)
            if (data[i] >= 128)     /* the branch under test */
                out[k++] = data[i];
        kept += k;
    }
    return kept;
}

int main(void) {
    static int data[N];
    srand(1);
    for (int i = 0; i < N; i++)
        data[i] = rand() % 256;

    for (int pass = 0; pass < 2; pass++) {
        double t0 = now();
        long long kept = keep_big(data);
        double t1 = now();
        printf("%-8s kept = %lld, %.3f s\n",
               pass == 0 ? "unsorted" : "sorted", kept, t1 - t0);
        qsort(data, N, sizeof data[0], cmp_int);
    }
    return 0;
}
```

</details>

Both passes do the same comparisons and copies on the same values; only the order of the values differs.

> [!REALRUN] On a real machine
> An Intel Core i9-13900K running Linux. `f_O2` is the gcc build at `-O2`, `fc_O2` the clang build at `-O2`, and `f_O0` the gcc build without optimisation.
>
> ```text
> $ ./f_O2
> unsorted kept = 82300000, 0.377 s
> sorted   kept = 82300000, 0.035 s
> $ ./fc_O2
> unsorted kept = 82300000, 0.305 s
> sorted   kept = 82300000, 0.028 s
> $ ./f_O0
> unsorted kept = 82300000, 0.521 s
> sorted   kept = 82300000, 0.091 s
> ```
>
> Repeated runs of `f_O2` gave unsorted times within 2 percent of the one shown. The sorted pass is about ten times faster with both compilers. Since $82300000 / 5000 = 16460$, almost exactly half of the 32768 values pass the test, so on random data the predictor can only guess, and about half of the
>
> $$
> 32768 \times 5000 \approx 1.64 \times 10^8
> $$
>
> branches are mispredicted, about $8.2 \times 10^7$ of them. The extra time is $0.377 - 0.035 = 0.342$ s, so each misprediction costs
>
> $$
> \frac{0.342 \text{ s}}{8.2 \times 10^7} \approx 4.2 \text{ ns},
> $$
>
> roughly 20 clock cycles at the 5 GHz or so at which this processor runs.

### How the predictor guesses {#predictor}

A modern processor works on many instructions at once in a pipeline, fetching and decoding the next instructions while earlier ones execute. Whether a conditional branch jumps is known only when its comparison executes, many cycles after the processor needed the instructions that follow. So the processor predicts the outcome and continues along the predicted path. A right guess costs nothing. A wrong one throws away the work on the wrong path and restarts fetching at the correct address, which on current desktop processors costs 15 to 20 cycles or more, in line with the estimate above.

A static predictor uses a fixed rule, such as "backward branches, which usually close loops, are taken; forward branches are not". A dynamic predictor learns from history. The simplest dynamic scheme keeps a two-bit counter for each branch, shown in Figure 2.

![Four states 00, 01, 10, 11; T moves right, N moves left; states 10 and 11 predict taken](figures/two-bit-counter.svg)

*Figure 2. A two-bit saturating counter: from a strong state, two wrong guesses in a row are needed to change its prediction.*

With sorted data the condition `data[i] >= 128` is false for the whole first half of the array and true for the whole second half, so the counter mispredicts only around the boundary. With random data the outcome is a coin toss and the counter cannot follow it. Figure 3 runs both cases for eight values.

![Sorted outcomes NNNNTTTT give 2 misses; random outcomes TNNTNTTN give 5 misses](figures/branch-patterns.svg)

*Figure 3. The same counter mispredicts 2 of 8 sorted outcomes and 5 of 8 random ones.*

Real predictors are far more elaborate: they combine the history of the branch with the outcomes of recent other branches, and they recognise repeating patterns. [Branch prediction](/branch-prediction) and [instruction-level parallelism](/instruction-level-parallelism) describe those designs, and [the MIPS pipeline chapter](/delving-deeper-into-the-mips-pipeline) shows where the penalty comes from. No design can predict outcomes that are truly random, which is why the unsorted pass stays slow.

When you benchmark branches, check that the branch is still in the generated code; the box below shows how the compiler can remove it.

> [!DEEPER] Going deeper: when the compiler removes the branch
> If the loop body is `sum += data[i]` instead of a copy, gcc at `-O1` selects the value to add with a conditional-move instruction, and at `-O2` it handles several values at once with vector compare and mask instructions. Neither version branches on the data, so sorting makes no difference. The copy in `keep_big` stores to a position that depends on the condition, so its branch survives at every level.

**Question.** A loop executes 100 million conditional branches. With random input, half of them are mispredicted, each misprediction costs 20 cycles, and the processor runs at 2 GHz. How much time do the mispredictions cost?

> [!SOLUTION] Show solution
> 1. Count the mispredictions:
>
>    $$
>    10^8 \times 0.5 = 5 \times 10^7
>    $$
>
> 2. Multiply by the penalty to get the lost cycles:
>
>    $$
>    5 \times 10^7 \times 20 = 10^9 \text{ cycles}
>    $$
>
> 3. At 2 GHz the processor completes $2 \times 10^9$ cycles per second:
>
>    $$
>    \frac{10^9}{2 \times 10^9} = 0.5 \text{ s}
>    $$
>
> 4. If the input were sorted, the same loop would mispredict only a handful of times per pass, and almost all of that half second would disappear.

<Quiz id="q5" />

## Telling the compiler which way a branch goes {#builtin-expect}

The compiler guesses which side of an `if` is common from heuristics: a path that calls `abort` is probably rare, and a loop probably repeats. When you know better, gcc and clang accept a hint through the built-in function `__builtin_expect`.

> [!DEFINITION] __builtin_expect
> `long __builtin_expect(long exp, long c)` returns the value of `exp` and tells the compiler that `exp` is expected to be equal to `c`. It does not change what the program computes.

Code normally wraps it in two macros, a convention popularised by the Linux kernel:

```c title="likely.c"
#include <stdio.h>

#if defined(__GNUC__)
#define LIKELY(x)   __builtin_expect(!!(x), 1)
#define UNLIKELY(x) __builtin_expect(!!(x), 0)
#else
#define LIKELY(x)   (x)
#define UNLIKELY(x) (x)
#endif

static int digit_value(char c, int *out) {
    if (UNLIKELY(c < '0' || c > '9')) return -1;   /* rare: bad input */
    *out = c - '0';
    return 0;
}

int main(void) {
    int sum = 0, d;
    for (const char *p = "2024x7"; *p != '\0'; p++)
        if (LIKELY(digit_value(*p, &d) == 0))
            sum += d;
        else
            printf("skipping '%c'\n", *p);
    printf("digit sum = %d\n", sum);
#if defined(__GNUC__)
    printf("__builtin_expect(4, 1) = %ld\n", __builtin_expect(4, 1));
#endif
}
```

The program prints `skipping 'x'`, then `digit sum = 15` (from $2 + 0 + 2 + 4 + 7$), then `__builtin_expect(4, 1) = 4`. The last line shows that the built-in simply passes its first argument through.

That line also explains the `!!` in the macros. `__builtin_expect` compares its first argument with the expected value as an integer. A condition such as `flags & 4` is true when nonzero, but its value is 4, which never equals 1, so `__builtin_expect(flags & 4, 1)` gives a wrong hint. Applying `!` twice turns every nonzero value into 1 and leaves 0 as 0. Code that uses only the macros stays portable: on compilers without the built-in, the `#else` branch drops the hint, and the demonstration line is compiled only where the built-in exists.

The hint changes the compiler's estimate of how often each side runs, and the compiler uses that estimate to arrange the code: the likely path falls straight through without a jump, the unlikely path moves out of the way (after the function's return, or into a section for cold code), and register use is planned around the common case. The hint does not program the processor's dynamic predictor, which learns from each branch's actual history.

Hint only branches that go one way nearly always, such as error checks, and base the hint on a profile. A wrong hint puts the common case on the slow layout.

> [!DEEPER] Going deeper: other hints, probabilities and the linear search
> - In `likely.c` gcc had already judged the `printf` path rare without any hint and placed it after the return; adding the hints changed only its choice of registers.
> - Profile-guided optimisation usually beats hand-written hints. Build with `-fprofile-generate`, run on typical input, and rebuild with `-fprofile-use`; the compiler then knows the real frequency of every branch.
> - Mark error-handling functions `__attribute__((cold))`, and every branch leading to a call of one is treated as unlikely.
> - `__builtin_expect` is a GNU extension. C++20 has the attributes `[[likely]]` and `[[unlikely]]`, but C23 has no equivalent, so in C the macros above remain the usual approach.
> - Both gcc and clang also provide `__builtin_expect_with_probability`, which takes a third argument `p`, a probability between 0.0 and 1.0, for branches that are taken often but not nearly always.
> - A classic example of a reasonable hint is a linear search through a long array in which the key is usually absent: `if (UNLIKELY(a[i] == key)) return true;`. The hint concerns only how often the comparison succeeds. Whether the array is sorted makes no difference to a linear search; a sorted array calls for binary search instead.

<Quiz id="q6" />

## The register keyword {#register}

In the 1970s, compilers did little analysis of their own, and the storage-class specifier `register` told them which local variables to keep in processor registers. The C standard still describes it as a suggestion that access to the object be as fast as possible, and leaves the effect of the suggestion to the implementation.

```c title="register_demo.c"
#include <stdio.h>

int main(void) {
    register int sum = 0;
    for (register int i = 1; i <= 10; i++)
        sum += i;
    printf("sum = %d\n", sum);
    printf("sizeof sum = %zu\n", sizeof sum);
    /* int *p = &sum;   error: address of a register variable */
    return 0;
}
```

<SeeLink src="verify/see/register_demo.c" label="Step through this in See" />

The program prints `sum = 55` and `sizeof sum = 4`. Uncommenting the line with `&sum` makes gcc and clang reject the program, because the C standard forbids applying `&` to an object declared `register`. This prohibition is the keyword's only portable effect on a correct program, and it applies even if the variable ends up in memory. See keeps the commented line in its copy and gives the same error when you remove the markers. The other rules are these:

- `register` may appear only on block-scope variables and function parameters. At file scope it is an error.
- It can never be combined with `static` or `extern`.
- `sizeof` works as usual, as the program shows, because it needs no address.

gcc keeps `register` variables in registers when it is not optimising, so the keyword can change an `-O0` build. From `-O1` on, the register allocator decides for itself, and hot loop counters end up in registers with or without the keyword. Leave `register` out of new code. C++17 removed it from C++; C23 keeps it.

> [!DEEPER] Going deeper: register arrays and explicit register variables
> - An array declared `register` is nearly useless. Indexing it requires converting the array to a pointer to its first element, and the C standard leaves that conversion undefined for a `register` array. gcc accepts `a[1]` on such an array, while clang rejects it.
> - Before C23 a declaration may carry only one storage-class specifier, apart from `_Thread_local` with `static` or `extern`. C23 also allows `constexpr` with `register`, as in `register constexpr int x = 5;`.
> - GNU C extends the syntax to name a specific register, as in `register int x asm("ebx");`. This is used in kernels and runtime systems that must tie a variable to one register, and it is unrelated to the standard keyword's role as a hint. The error that gcc gives for `register` at file scope, "register name not specified", comes from this extension: a global register variable must name its register.

<Quiz id="q7" />

## volatile: values that change outside the program's view {#volatile}

The as-if rule lets the compiler keep a variable in a register as long as no code it can see changes the variable. Sometimes something outside that code does change it: a signal handler, a hardware device, or a `longjmp` back into a function. The qualifier `volatile` tells the compiler that the object can change, or be observed, in ways it cannot see.

> [!DEFINITION] volatile
> Every read and every write of a `volatile`-qualified object is a side effect, part of the program's observable behaviour. The compiler must perform each access that the source code performs, in the same number and in the same order relative to other `volatile` accesses, and it may not keep the value in a register between accesses. Which machine operations count as one "access" is implementation-defined.

### A flag set by a signal handler {#volatile-signal}

A signal is a notification that the operating system delivers to a process at an unpredictable moment, for example when the user presses Ctrl+C (`SIGINT`) or when a timer expires (`SIGALRM`). A process can install a handler, a [callback](/function-pointers-are-easy#callbacks) that runs when the signal arrives, interrupting whatever the program was doing. The program below asks for `SIGALRM` after one second and waits in a loop until the handler sets a flag.

```c title="spin.c"
#define _POSIX_C_SOURCE 200809L
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

#ifdef NO_VOLATILE
static sig_atomic_t done = 0;           /* wrong: may be read only once */
#else
static volatile sig_atomic_t done = 0;
#endif

static void on_alarm(int sig) {
    (void)sig;
    done = 1;
}

int main(void) {
    struct sigaction sa = {0};
    sa.sa_handler = on_alarm;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGALRM, &sa, NULL);
    alarm(1);                           /* SIGALRM in one second */
    while (!done)
        ;                               /* wait for the handler */
    printf("alarm handled, loop ended\n");
    return 0;
}
```

Built normally, it prints `alarm handled, loop ended` after one second. Built with `-DNO_VOLATILE`, which removes the qualifier, the result depends on the optimiser. Without optimisation the program still ends after one second. With gcc at `-O2` it never ends and has to be killed: nothing in the loop writes to `done`, and gcc cannot know that a handler runs in between, so it reads `done` once and, if it was 0, compiles the loop into a jump to itself, as Figure 4 shows. clang at `-O2` happened to keep reading `done`, but nothing obliges it to, and a bug that appears only in optimised builds is hard to find.

![Without volatile, gcc reads done once and jumps to itself forever; with volatile, the loop reads done on every pass](figures/volatile-loop.svg)

*Figure 4. The wait loop of spin.c as gcc compiles it at -O2, without and with volatile.*

The type matters as much as the qualifier. The C standard says that a signal handler may refer to an object with static storage duration only by assigning to a `volatile sig_atomic_t` variable or by using a lock-free atomic object; anything else is undefined behaviour. `sig_atomic_t`, from `<signal.h>`, is an integer type that is read and written in one indivisible step even when a signal arrives, and it holds at least the values 0 to 127. The handler should only set the flag. Calling `printf` from a handler is unsafe, because the signal may have interrupted a `printf` in the main program that is using the same internal buffers.

> [!DEEPER] Going deeper: signal versus sigaction
> The program installs its handler with the POSIX function `sigaction`. The ISO C function [`signal`](/function-pointers-are-easy#typedef) leaves many details to the implementation, including whether the handler stays installed after the first signal (older System V systems reset it), while `sigaction` specifies them. The operating systems series covers signals in full.

### What volatile does not do {#volatile-limits}

`volatile` controls only what the compiler does with each access. It provides none of the guarantees that threads need.

- **No atomicity.** `count++` on a `volatile long` is still a read, an add and a write. Two threads that each increment a shared `volatile` counter a million times usually end well short of two million, because their steps interleave and updates are lost. With an `atomic_long` from `<stdatomic.h>` and `atomic_fetch_add`, the total is always exactly two million.
- **No ordering of other memory.** The compiler may move ordinary accesses across a `volatile` one, and the processor may reorder memory operations as other cores see them, so a `volatile` "ready" flag does not guarantee that another thread sees the data written before it.
- **No synchronisation.** Unsynchronised accesses to one object from two threads, at least one of them a write, are a [data race](/synchronization#bank-race), which is undefined behaviour since C11, `volatile` or not.
- **No effect on caches.** A `volatile` read is a real load instruction, which the caches serve as usual.

For data shared between threads, use `_Atomic` types and the functions of `<stdatomic.h>`, or protect the data with a mutex. The operating systems series covers [race conditions](/synchronization), [busy waiting and volatile](/synchronization#busy-waiting-volatile), [mutexes](/mutexes) and [semaphores](/semaphores) in detail.

> [!DEEPER] Going deeper: where volatile is the right tool
> - **Memory-mapped hardware registers.** A device status register changes on its own, and a write to a command register has an effect even if nothing reads it back. Embedded code reaches them through pointers to `volatile`, such as `volatile uint32_t *status`. As with [`const`](/const-void-and-invalid-pointers#const-placement), position matters: `volatile int *p` points to a volatile `int`, while `int *volatile p` is a volatile pointer to an ordinary `int`. A read-only status register is often `const volatile`: the program may not write it, yet its value can change.
> - **setjmp and longjmp.** After `longjmp` returns control to a `setjmp`, a local variable of the function that called `setjmp` that was changed between the two calls has an indeterminate value unless it is `volatile`.
> - **Benchmark sinks.** Assigning a result to a `volatile` variable makes the result observable, so the optimiser cannot delete the computation outright, but it may compute the same value more cheaply.
> - **Wiping secrets.** A `memset` that clears a password buffer just before the buffer dies can be removed as dead code. [Defensive C](/secure-coding-in-c#secrets) shows functions designed to survive optimisation.
> - Microsoft's compiler, with its `/volatile:ms` option (the default on x86), gives `volatile` extra ordering guarantees between threads. That is a property of one compiler, and code that relies on it is not portable C.

> [!SEE] Practice in See
> - [A signal handler as a callback](see:example/funcptr/signal-handler) sets a `volatile sig_atomic_t` flag that the main loop polls; step into `raise` to watch the handler run.
> - [Catching signals raised with raise](see:example/stdlib/signal-raise) keeps the handler to one flag assignment, the discipline described above. See delivers the signal at the call to `raise`, so it shows the flag's job but not the optimiser's effect.

<Quiz id="q8" />

## Exercise: speed up the prime sum {#exercise-sieve}

The profile of `prime_sum.c` charged all of the time to `is_prime`. Before rewriting anything, estimate the work. Count the trial divisions that `is_prime` performs for the primes up to $N = 2 \times 10^6$, compare that number with the work of the sieve of Eratosthenes, and then write a sieve version that prints the same sum. The sieve marks every multiple of each prime $p$, starting at $p^2$, as composite, and takes every number that is never marked as prime.

> [!SOLUTION] Show solution
> 1. By the prime number theorem there are about $N / \ln N$ primes up to $N$. With $\ln(2 \times 10^6) \approx 14.5$:
>
>    $$
>    \frac{2 \times 10^6}{14.5} \approx 138000
>    $$
>
>    The exact count is 148933.
> 2. For a prime $p$, `is_prime` tries every divisor from 2 to $\sqrt{p}$, about $\sqrt{p}$ divisions. Averaged over the range, $\sqrt{p}$ is about two thirds of $\sqrt{N} \approx 1414$, roughly 943. The divisions for primes alone are therefore about
>
>    $$
>    138000 \times 943 \approx 1.3 \times 10^8
>    $$
>
>    Composites usually stop at a small divisor and add less. Exact counts: 136290089 divisions for the primes, 179492732 in total.
> 3. The sieve marks about $N \ln \ln N$ entries. With $\ln 14.5 \approx 2.67$:
>
>    $$
>    2 \times 10^6 \times 2.67 \approx 5.3 \times 10^6
>    $$
>
>    The exact count is 4347778 marks, about 40 times fewer operations, and each mark is cheaper than a division.
> 4. `calloc` provides one zeroed flag byte per number, and the indices are `long long` so that $n \times n$ cannot overflow:
>
> ```c title="prime_sieve.c"
> #include <stdio.h>
> #include <stdlib.h>
>
> long long sum_primes(int limit) {
>     char *composite = calloc((size_t)limit + 1, 1);
>     if (composite == NULL)
>         return -1;
>     long long sum = 0;
>     for (long long n = 2; n <= limit; n++) {
>         if (composite[n])
>             continue;
>         sum += n;
>         for (long long m = n * n; m <= limit; m += n)
>             composite[m] = 1;
>     }
>     free(composite);
>     return sum;
> }
>
> int main(void) {
>     int limit = 2000000;
>     printf("sum of primes up to %d = %lld\n", limit, sum_primes(limit));
>     return 0;
> }
> ```
>
> 5. It prints the same sum as before, 142913828922. Time both versions with the shell's `time` command or the [monotonic clock](#clock-gettime) to check the predicted factor. The sieve trades memory for speed: about 2 MB of flags, where trial division needs almost none.

The [C Practice Workbook](/c-practice-workbook) that follows collects output puzzles and graded problems from the whole series, including several on `volatile` and on what the optimiser may assume.
