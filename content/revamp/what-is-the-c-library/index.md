---
title: "Libraries and Linking: libc, Static vs Shared, Finding Packages, and Using GLib and zlib"
slug: "what-is-the-c-library"
date: "2023-12-15T02:43:51.753Z"
updated: "2026-12-13"
description: "Where the code behind printf lives, how the linker and the dynamic loader find libraries, what changes between static and shared linking, and how to find, build against and use third-party libraries such as GLib and zlib."
tags: [c-programming, libraries, linking, glibc, static-linking, shared-libraries, dynamic-loader, pkg-config, glib, zlib]
series: "c-programming"
series_order: 35
teaches: [standard-library-vs-implementation, glibc-musl, headers-vs-libraries, link-time-symbol-resolution, static-archives-ar, shared-objects, dynamic-loader-ld-so, ldd-nm-objdump, library-link-flags, library-order-on-command-line, rpath-and-ld-library-path, static-vs-dynamic-tradeoffs, finding-package-files, pkg-config]
mentions: [hosted-vs-freestanding, posix, libm, gcc-driver-adds-lc, linker-scripts, as-needed, library-path-env, soname, position-independent-code, plt-got, lazy-binding, ldconfig, origin-rpath, runpath-vs-rpath, ld-debug, vdso, printf-to-puts, fortify-source, static-glibc-nss, apt-file, dpkg, man-pages, glib-ghashtable, glib-garray, glib-gstring, gint-to-pointer, destroy-notifiers, zlib-z-stream, deflate-inflate, zlib-vs-gzip-format, compress-bound, assert-ndebug, callbacks, hashing]
prerequisites: [compile-time-versus-run-time, global-variables-are-one-of-a-kind, my-c-file-is-too-big-multifile-source-compilation, function-pointers-are-easy, files-as-databases-writing-and-reading-files]
merged_from: [what-is-the-c-library, which-library-do-i-need, static-compilation-where-is-my-printf, convenience-glib-for-lists-sets-maps-and-strings, file-compression-and-decompression-in-c-using-zlib]
---

Every program in this series has called `printf`, yet none contained the code that formats and writes the text. That code lives in a library, a file of compiled functions that the linker and the operating system attach to your program. Most link errors, "cannot open shared object file" messages and "which package do I install?" questions come from not knowing which tool looks for which file, and when.

This chapter starts with the C library itself, builds a small library in static and shared form, follows the linker and the dynamic loader as they search for it, and then uses two third-party libraries, GLib for containers and zlib for compression.

**Prerequisites:** [Compile Time vs Run Time](/compile-time-versus-run-time#object-files) for object files, `nm` and what the linker does; [Multi-File Programs](/my-c-file-is-too-big-multifile-source-compilation) for headers and separate compilation; [Function Pointers and Callbacks](/function-pointers-are-easy#callbacks) for the callbacks GLib takes; [Working with Files](/files-as-databases-writing-and-reading-files) for `fread` and `fwrite`.

## The C library is a standard and an implementation {#standard-and-implementations}

The phrase "the C library" means two different things. The C standard describes a library: a list of headers, and the types, macros and functions each one must provide, with their exact behaviour. It describes no files. A hosted implementation, the kind that runs programs under an operating system, must supply all of it. A freestanding implementation, such as the toolchain for a small microcontroller, needs, up to C17, only a few headers that contain no functions at all, such as `<stddef.h>`, `<stdint.h>` and `<limits.h>`; C23 adds a handful of functions such as `memcpy` and `strlen` to that minimum.

An implementation of the C library is compiled code written for one family of systems. Most Linux distributions use the GNU C Library, glibc, whose main file is `libc.so.6`. Alpine Linux and many static builds use musl, a smaller implementation; the BSDs have their own libc, macOS has libSystem, and Windows has the Universal C Runtime. Each adds functions from other standards. glibc, for instance, also provides the POSIX functions `open`, `fork` and `getpwnam`. The first two are thin layers over requests to the kernel, and [System Calls](/system-calls#libc-wrappers) shows what happens on the other side of that boundary.

The table lists the headers you will use most. Some declare functions whose code is in the library; others contain only types and macros, which need no library code at all.

| Header | Provides | Examples |
|---|---|---|
| `<stdio.h>` | streams and formatted input/output | `printf`, `fopen`, `fgets`, `perror`; type `FILE`; macro `EOF` |
| `<stdlib.h>` | memory, conversions, sorting, exit | `malloc`, `free`, `strtol`, `qsort`, `exit` |
| `<string.h>` | strings and byte arrays | `strlen`, `strcmp`, `memcpy`, `strerror` |
| `<ctype.h>` | character classes | `isdigit`, `toupper` |
| `<math.h>` | mathematical functions | `sqrt`, `pow`, `sin` |
| `<time.h>` | time and dates | `time`, `clock`, `strftime` |
| `<errno.h>` | error codes | macro `errno`; constants `EDOM`, `ERANGE` |
| `<assert.h>`, `<stdarg.h>` | assertions, variable arguments | macros `assert`, `va_start`, `va_arg` |
| `<limits.h>`, `<float.h>` | ranges of the arithmetic types | macros only: `INT_MAX`, `CHAR_BIT`, `DBL_MAX` |
| `<stddef.h>`, `<stdint.h>`, `<stdbool.h>` | common types | types and macros only: `size_t`, `NULL`, `offsetof`, `int32_t`, `bool` |

For documentation, `man 3 printf` shows the page for one function (section 3 holds library functions), and `man 7 libc` gives an overview of the C libraries on Linux. The complete GNU C Library manual is published online.

> [!DEEPER] Going deeper: how glibc is split into files
> - The maths functions live in a separate file, `libm.so.6`, hence `-lm`. The C standard says nothing about this split; on musl and macOS the maths functions are in the main C library.
> - Since the August 2021 release of glibc (version 2.34), `pthread_create` and `dlopen` are inside `libc.so.6`. The old `libpthread.so.0` and `libdl.so.2` remain for older programs, and `-lpthread` is now unnecessary.
> - The file the linker opens for `-lc` is `libc.so`, which on glibc is a short text file, a linker script, naming `libc.so.6` and a small archive, `libc_nonshared.a`, holding a few functions such as `atexit` that must be linked into the program itself; like any archive, its members are copied only when the program needs them. `libm.so` is a linker script too.

<Quiz id="q1" />

## Headers declare, libraries define {#headers-vs-libraries}

A header tells the compiler that a function exists and what types it takes, while the library holds its machine code; different stages of the build use them, so each mistake produces its own message.

The program below computes the hypotenuse of a right triangle from two sides given on the command line, using `sqrt` from `<math.h>`.

```c title="hyp.c"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s a b\n", argv[0]);
        return 1;
    }
    double a = strtod(argv[1], NULL);
    double b = strtod(argv[2], NULL);
    printf("hypotenuse = %g\n", sqrt(a * a + b * b));
    return 0;
}
```

Compiling with `gcc -c hyp.c` succeeds, because the compiler needs only the declarations in the headers, and `nm hyp.o` lists `sqrt` as `U`, undefined here, alongside `printf`, `fprintf`, `strtod` and `stderr`. Linking with `gcc hyp.o -o hyp` then fails with ``undefined reference to `sqrt'``, while `printf` causes no trouble: gcc, acting as a driver, always passes `-lc` to the linker, but the maths library must be requested. `gcc hyp.o -o hyp -lm` links, and `./hyp 3 4` prints `hypotenuse = 5`.

The option `-lname` asks the linker for a library called `libname.so` or `libname.a`. So `-lm` means `libm`, `-lz` means `libz`, and `-lstats` means `libstats`. The `lib` prefix and the extension are added by the linker, so writing `-llibm` or `-lm.so` is wrong.

Now remove `#include <math.h>` instead. The compiler stops before any object file exists, with ``implicit declaration of function 'sqrt'`` and a note suggesting the include. Since C99 a function must be declared before it is called, and recent versions of gcc treat a missing declaration as an error.

**Question.** For each broken build, which stage fails, and what does the message mention? (a) `hyp.c` without `#include <math.h>`, built with `-lm`. (b) `hyp.c` with the include, built without `-lm`. (c) `hyp.c` complete, built as `gcc -lm hyp.c -o hyp`.

> [!SOLUTION] Show solution
> 1. In (a) the compiler sees a call to an undeclared function. It reports an implicit declaration of `sqrt`, with a file name and line number, because it is reading source code. The linker never runs.
> 2. In (b) compilation succeeds and `hyp.o` contains an undefined symbol. The linker searches its inputs, finds no definition of `sqrt`, and reports ``undefined reference to `sqrt'``. Linker messages name symbols and object files, since the linker never sees the source.
> 3. In (c) the library is named, but before the file that needs it. `libm` is a shared library here, and on Ubuntu gcc passes the option `--as-needed` to the linker, which [a later section](#link-order) explains: when the linker reads `libm`, nothing yet needs `sqrt`, so the library is dropped. The result is the same undefined reference as in (b). On distributions whose gcc does not pass that option, such as Fedora, this command links. Writing each kind of input in its place gives a command that works everywhere:
>
>    $$
>    \underbrace{\texttt{hyp.c}}_{\text{uses sqrt}}\ \ \underbrace{\texttt{-lm}}_{\text{defines sqrt}}
>    $$

<Quiz id="q2" />

## Building a static library {#static-archives}

A library that you write yourself makes the mechanics visible. The small statistics library below has one header and one source file per function.

```c title="stats.h"
#ifndef STATS_H
#define STATS_H

#include <stddef.h>

double stats_mean(const double *x, size_t n);
double stats_max(const double *x, size_t n);

#endif
```

```c title="mean.c"
#include "stats.h"

double stats_mean(const double *x, size_t n) {
    double sum = 0.0;
    for (size_t i = 0; i < n; i++)
        sum += x[i];
    return n > 0 ? sum / n : 0.0;
}
```

<details><summary>maxval.c, the other library file</summary>

```c title="maxval.c"
#include "stats.h"

double stats_max(const double *x, size_t n) {
    double best = n > 0 ? x[0] : 0.0;
    for (size_t i = 1; i < n; i++)
        if (x[i] > best)
            best = x[i];
    return best;
}
```

</details>

The program that uses the library calls only `stats_mean`.

```c title="usestats.c"
#include <stdio.h>
#include "stats.h"

int main(void) {
    double marks[] = {62.0, 75.0, 88.0, 91.0};
    size_t n = sizeof marks / sizeof marks[0];
    printf("mean of %zu marks: %.2f\n", n, stats_mean(marks, n));
    return 0;
}
```

A static library on Unix-like systems is an archive, a single `.a` file that bundles object files together with an index of the symbols they define. The tool `ar` creates it: `r` inserts the named files, `c` creates the archive if needed, and `s` writes the index.

```sh
gcc -std=c17 -Wall -Wextra -c mean.c maxval.c
ar rcs libstats.a mean.o maxval.o
gcc -std=c17 -Wall -Wextra usestats.c -L. -lstats -o usestats
./usestats
```

The program prints `mean of 4 marks: 79.00`, since the four marks add up to 316 and $316 / 4 = 79$. `ar t libstats.a` lists the two members, `mean.o` and `maxval.o`. The option `-L.` adds the current directory to the places the linker searches for `-l` libraries.

The executable does not contain the whole archive: `nm usestats` shows `stats_mean` as a `T` symbol and no `stats_max` at all, because the linker copies only the archive members that define a symbol it still needs. The unit of copying is the member: if `mean.c` had also defined `stats_max`, both functions would have come along. This is why libraries such as the C library put roughly one function in each source file.

## How the linker searches archives, and why order matters {#link-order}

The GNU linker, which gcc uses on Linux, reads its inputs once, from left to right, and keeps a set of symbols that are used but not yet defined. An object file named on the command line is always included in full: its definitions are added and its undefined symbols join the set. For an archive, the linker looks through the index for members that define something in the set, includes those members, adds their own undefined symbols to the set, and repeats until the archive offers nothing more. Then it moves on and does not come back to that archive.

![Two link commands. With -lreport before -lstats, report.o is taken and then maxval.o, leaving nothing undefined. With -lstats first, nothing is taken from libstats.a, and stats_max is still undefined at the end.](figures/archive-scan.svg)

*Figure 1. The linker takes members from an archive only for symbols that are already needed when it reaches that archive.*

Two practical rules follow. First, a library must come after the object files that use it, which is why `gcc -L. -lstats usestats.c` fails with ``undefined reference to `stats_mean'``: when the linker reached `libstats.a`, the set of undefined symbols was empty. Second, when one library uses another, the user goes first. The `-L` options are an exception to the ordering rule; each one applies to every `-l` on the line.

Shared libraries are not searched member by member, but on Ubuntu, and on some other distributions, gcc passes `--as-needed` to the linker. That option drops a shared library from the program if nothing needed it at the moment the linker read it, so `gcc -L. -lstats usestats.c` fails in the same way with `libstats.so`. LLVM's lld and the macOS linker behave differently: they search earlier archives too, so the failing commands above link there. Writing libraries last, in dependency order, works for both kinds of library and with every linker.

**Question.** A second library, `libreport.a`, holds `report.o`, whose function `report` prints the top mark by calling `stats_max`. The program `usereport.c` calls only `report`. Which of `gcc usereport.c -L. -lstats -lreport` and `gcc usereport.c -L. -lreport -lstats` links, and which members are copied?

> [!SOLUTION] Show solution
> 1. Write $U$ for the set of undefined symbols. After `usereport.o`, $U = \{\texttt{report}\}$.
> 2. With `-lstats -lreport`, the linker reaches `libstats.a` first. Neither member defines `report`, so nothing is taken. Then `libreport.a` supplies `report.o`, which adds `stats_max`, and no archive is left to define it. The link fails with ``undefined reference to `stats_max'``, reported from inside `libreport.a(report.o)`.
> 3. With `-lreport -lstats`, the set changes at each step:
>
>    $$
>    \begin{aligned}
>    U_0 &= \{\texttt{report}\}\\
>    U_1 &= \{\texttt{stats\_max}\}\\
>    U_2 &= \varnothing
>    \end{aligned}
>    $$
>
>    `libreport.a` contributes `report.o`, and `libstats.a` contributes `maxval.o` only. The program prints `top mark: 91.00`.

> [!DEEPER] Going deeper: circular dependencies
> If `libA.a` needs `libB.a` and `libB.a` also needs `libA.a`, no single order works. Naming a library twice, as in `-lA -lB -lA`, solves it, as does the GNU linker's group option: put the libraries between `-Wl,--start-group` and `-Wl,--end-group`, and the linker rescans the group until no new member is taken. Rescanning costs link time, so a dependency cycle between libraries is usually a sign that they should be one library. A related interview question asks why an object file can appear anywhere in the command: object files are included unconditionally, so only archives and as-needed shared libraries are sensitive to position.

<Quiz id="q3" />

## Shared libraries and the dynamic loader {#shared-objects}

A static library is copied into each program at link time. A shared library, or shared object, stays a separate file that programs load when they start. On Linux it has the extension `.so`; Windows calls it a DLL.

The same two source files make a shared library when `gcc` is given `-shared` and `-fPIC` together with `-o libstats.so`. The option `-fPIC` asks for position-independent code, which works wherever it lands, since the address of a shared library is chosen when a program starts and differs between programs. Linking the program looks the same as before, `gcc usestats.c -L. -lstats -o usestats`. If `libstats.so` and `libstats.a` sit in the same directory, the linker takes the `.so`; to insist on the archive, write `-l:libstats.a`, or link the whole program with `-static`.

This time the linker copies no code. It checks that `libstats.so` defines `stats_mean` and writes an entry called `NEEDED` that names `libstats.so` into the executable. Running the program then fails with an error while loading shared libraries: `libstats.so` cannot be opened, `No such file or directory`.

The program never reached `main`, and the shell reports exit status 127. The message came from the dynamic loader, `/lib64/ld-linux-x86-64.so.2` on x86-64 Linux, which the kernel starts before your program. The loader reads the `NEEDED` entries, finds each library, maps it into memory and connects the calls. It searches its own list of places, and the `-L.` you gave the linker is not among them. Figure 2 sets the two searches side by side.

![Two boxes. Link time: ld searches -L directories, LIBRARY_PATH and built-in directories. Run time: ld.so searches DT_RPATH, LD_LIBRARY_PATH, DT_RUNPATH, ld.so.cache and default directories.](figures/link-vs-load.svg)

*Figure 2. The linker and the loader search different places, and neither uses the other's settings.*

There are three common fixes. For a quick test, `LD_LIBRARY_PATH=. ./usestats` adds a directory for that one run. For a program shipped together with its library, the link option `-Wl,-rpath,'$ORIGIN'` records a run path inside the executable; `$ORIGIN` means "the directory that contains this executable", so the program finds `libstats.so` next to itself wherever the pair is copied. For a library installed system-wide, put it in a standard directory such as `/usr/local/lib` and run `ldconfig`, which rebuilds `/etc/ld.so.cache`, the loader's index of installed libraries.

> [!REALRUN] On a real machine
> On x86-64 Linux with gcc and glibc, `usestats_so` is `usestats.c` linked against `libstats.so` with no run path, and `usestats_rp` is the same program linked with `-Wl,-rpath,'$ORIGIN'`. `ldd` lists what the loader would load for the first, `readelf` shows the dynamic section of the second, and `objdump` shows that the calls in its `main` go through stubs marked `@plt` (the Going deeper box below explains them).
>
> ```text
> $ ldd ./usestats_so
> 	linux-vdso.so.1 (0x0000707b117dc000)
> 	libstats.so => not found
> 	libc.so.6 => /usr/lib/x86_64-linux-gnu/libc.so.6 (0x0000707b11400000)
> 	/lib64/ld-linux-x86-64.so.2 (0x0000707b117de000)
> $ readelf -d usestats_rp | grep -E 'NEEDED|RPATH|RUNPATH'
>  0x0000000000000001 (NEEDED)             Shared library: [libstats.so]
>  0x0000000000000001 (NEEDED)             Shared library: [libc.so.6]
>  0x000000000000001d (RUNPATH)            Library runpath: [$ORIGIN]
> $ objdump -d --no-show-raw-insn usestats_rp | grep -E 'call.*<(stats_mean|printf)'
>     11ee:	call   1090 <stats_mean@plt>
>     1213:	call   1080 <printf@plt>
> ```
>
> `linux-vdso.so.1` is a tiny library that the kernel maps into every process so that calls such as reading the clock avoid a full system call. The bracketed addresses change on every run because of address space randomisation, met in [Pointers in C](/an-introduction-to-pointers#printing-addresses). The `$ORIGIN` build ran correctly, still ran when copied together with `libstats.so` into a new directory, and failed with the loader error when copied alone.

An installed library has a real file, such as `libz.so.1.x.y` for zlib, and symbolic links to it: `libz.so.1`, the name programs record and the loader opens, and the bare `libz.so`, which only the linker uses and which Debian-based systems therefore put in the development package.

> [!DEEPER] Going deeper: PLT, sonames, RPATH, RUNPATH and ldd
> - A call such as `stats_mean@plt` jumps to a small stub in the procedure linkage table (PLT). The stub jumps through an address kept in the global offset table (GOT), and the loader writes the real address of `stats_mean` there, either while the program starts or at the first call (lazy binding), depending on how the program was linked.
> - The name a program records comes from the library itself: `libz.so.1.x.y` records its soname, `libz.so.1`, and the linker copies the soname into the program's `NEEDED` entry. A bug-fix release replaces the real file and moves the link, and every program picks it up at its next start without being rebuilt; an incompatible release would get a new soname, `libz.so.2`.
> - The `-rpath` option produces one of two entries. Recent toolchains on Ubuntu write `DT_RUNPATH`, which the loader consults after `LD_LIBRARY_PATH`. The older `DT_RPATH` entry, produced with `-Wl,--disable-new-dtags`, is consulted before `LD_LIBRARY_PATH`, so a user cannot override it. With a second `libstats.so` whose `stats_mean` returns -1 placed in `alt/`, `LD_LIBRARY_PATH=alt` changed the output of the RUNPATH build to `-1.00` and left the RPATH build at `79.00`.
> - The variable `LIBRARY_PATH` is the build-time counterpart: gcc passes its directories to the linker as if they were `-L` options. `LD_LIBRARY_PATH` has no effect on how `-lstats` is resolved, and a build that relies on it fails with `cannot find -lstats`.
> - `ldd` works by asking the loader to trace the program, and for some executables it can end up running code from the file. Use `readelf -d` or `objdump -p` to list the `NEEDED` entries of a program you do not trust.
> - Setting `LD_DEBUG=libs` makes the loader print every directory it tries.

<Quiz id="q4" />

## Static or dynamic: what changes {#static-vs-dynamic}

The option `-static` asks for a program with no shared libraries at all: every library, including the C library, is taken from its `.a` archive. Building `usestats.c` both ways makes the differences concrete.

![Top: two static programs, each with its own copy of printf and malloc. Bottom: two dynamic programs sharing one libc.so.6.](figures/static-vs-shared.svg)

*Figure 3. A static program carries its own copy of the library code; dynamic programs share one copy.*

> [!REALRUN] On a real machine
> `dyn` was built normally (with `-l:libstats.a`, so only the C library is shared) and `stat` with `-static`, on x86-64 Linux with gcc and glibc. `size` reports the bytes of code (`text`), initialised data and zero-initialised data.
>
> ```text
> $ size dyn stat
>    text	   data	    bss	    dec	    hex	filename
>    1897	    608	      8	   2513	    9d1	dyn
>  699603	  22776	  22560	 744939	  b5deb	stat
> $ ldd ./stat
> 	not a dynamic executable
> $ nm dyn | grep -wE 'printf|stats_mean'
>                  U printf@GLIBC_2.2.5
> 0000000000001213 T stats_mean
> $ nm stat | grep -wE 'printf|stats_mean|stats_max'
> 0000000000405100 T printf
> 00000000004018ef T stats_mean
> $ objdump -d --no-show-raw-insn stat | awk '/<main>:/,/ret/' | grep call
>   4018aa:	call   4018ef <stats_mean>
>   4018cf:	call   405100 <_IO_printf>
>   4018e8:	call   41ab90 <__stack_chk_fail>
> ```
>
> The files were 16,072 and 816,896 bytes. In `dyn`, `printf` is undefined and carries a symbol version, `GLIBC_2.2.5`, the first glibc release for x86-64, which every later glibc still provides. In `stat`, `printf` is defined at a fixed address, and the disassembler labels the call with `_IO_printf`, an internal glibc name for the same address, so searching for `<printf>` finds nothing. A link map (`-Wl,-Map=stat.map`) showed that 426 of the 2,233 object files in glibc's `libc.a` were copied.

**Question.** How much larger is the static file, and why does it contain more than `printf` and `stats_mean`?

> [!SOLUTION] Show solution
> 1. Divide the two file sizes:
>
>    $$
>    \frac{816\,896}{16\,072} \approx 50.8
>    $$
>
>    so the static program is about 50 times larger. The code alone grew from 1,897 to 699,603 bytes.
> 2. The linker copies whole members, and each member brings its own undefined symbols. `printf.o` needs the formatting engine in `vfprintf-internal.o`, which in turn needs buffered output, number conversion and locale support; the link map also lists `malloc.o`. The startup code that runs before `main` and the exit code that runs after it bring further dependencies. Following all of them pulls in 426 members.
> 3. 426 of 2,233 members is about a fifth of the archive, so even a static program contains only what it can reach, which is far from the whole C library.

The trade-offs follow from Figure 3.

| | Static | Shared |
|---|---|---|
| File size | larger: carries its library code | small: refers to libraries by name |
| Needs on the target machine | nothing besides the kernel (with the glibc caveat below) | the right library versions, found by the loader |
| Security and bug fixes in a library | rebuild and redistribute every program | update the library once; programs use it at the next start |
| Memory for many different programs | each has its own copy of the library code | one copy of the code pages, shared by all |
| Start-up | no loader work | the loader finds and maps libraries and resolves symbols |

Running several copies of one static program does not multiply its code in memory, because the operating system shares the read-only pages of an executable file between all processes that run it ([Loading and linking libraries](/understanding-memory-in-computing-from-physical-to-virtual#libraries)); the waste appears across different programs, each holding its own `printf`.

> [!DEEPER] Going deeper: static glibc is not fully self-contained
> glibc implements user and host lookups (`getpwnam`, `getaddrinfo`) through plug-in modules that it loads at run time, so linking such a program with `-static` produces a warning that names `getpwnam` and says that statically linked applications need, at run time, the shared libraries of the glibc version used for linking. The glibc developers discourage static linking for this reason. Projects that want fully static binaries often build against musl instead.

**Question.** `hello.c` contains only `printf("hello\n");` in `main`. After `gcc -c hello.c`, `nm hello.o` shows `U puts` and no `printf`. Why?

> [!SOLUTION] Show solution
> 1. gcc knows the meaning of standard functions such as `printf`, and it may replace a call with an equivalent cheaper one. A format string with no conversions that ends in a newline prints exactly the same text as `puts` with the newline removed, since `puts` appends one:
>
>    $$
>    \begin{aligned}
>    &\texttt{printf("hello\textbackslash n")}\\
>    \equiv\ &\texttt{puts("hello")}
>    \end{aligned}
>    $$
>
> 2. The object file therefore needs `puts`, and a search of the disassembly for calls to `printf` finds none.
> 3. Compiling with `-fno-builtin` turns the substitution off, and `nm` shows `U printf` again. With `-O2` on Ubuntu, the call becomes `__printf_chk`, a checking version of `printf` that gcc uses when the hardening option `_FORTIFY_SOURCE` is on, which [Defensive C](/secure-coding-in-c#hardening-flags) covers.

<Quiz id="q5" />

## Finding the package that provides a header or library {#finding-packages}

A compile error that ends in `zlib.h: No such file or directory`, or a link error such as `cannot find -lz`, usually means that a package is missing. On Debian and Ubuntu a library is split into packages by purpose. The runtime package, such as `zlib1g`, holds only what running programs need: the real file `libz.so.1.x.y` and the `libz.so.1` link. The development package, `zlib1g-dev`, holds what building needs: the headers `zlib.h` and `zconf.h`, the linker name `libz.so`, the static archive `libz.a`, the pkg-config file `zlib.pc` and a manual page. Installing [build-essential](/c-development-environment#apt-packages) gave you the development package of the C library; every other library's `-dev` package must be installed by name.

Four commands answer the common questions.

- `apt-file search zlib.h` finds which package, installed or not, contains a file with that name; `apt-file` is a separate package and needs `apt-file update` once to download its index.
- `dpkg -S /usr/include/zlib.h` names the installed package that owns a file; here it prints `zlib1g-dev:amd64: /usr/include/zlib.h`.
- `dpkg -L zlib1g-dev` lists every file a package installed, which shows where its headers, libraries and examples went.
- `nm -D --defined-only` on a shared library such as `libz.so.1` lists the functions it exports from its dynamic symbol table; an archive such as `libz.a` has none, so use plain `nm`.

### Asking pkg-config for the flags {#pkg-config}

The right flags for a library depend on where it put its headers and what it depends on. Most libraries install a small plain-text `.pc` file that records them as `Cflags` and `Libs`, and `pkg-config` prints them.

`pkg-config --cflags --libs glib-2.0` prints several `-I` options, among them `-I/usr/include/glib-2.0`, then `-pthread` and `-lglib-2.0`. The `-I` options are for the compiler, which [the preprocessor chapter](/the-c-preprocessor#include) showed adds a directory to the header search, and the `-l` option is for the linker. For zlib it prints only `-lz`, because zlib's header is in a standard directory.

Because the output contains linker options, the command substitution `$(pkg-config --cflags --libs glib-2.0)` goes after `words.c`, by the [link-order rule](#link-order). Other useful options are `--modversion` to print the installed version, `--atleast-version=2.68` to test it in a build script, and `--static` to list the extra libraries a fully static link would need. For a library installed under your home directory or `/opt`, add the directory holding its `.pc` file to the `PKG_CONFIG_PATH` variable.

> [!DEEPER] Going deeper: inside a .pc file
> `zlib.pc` starts by defining variables such as `prefix=/usr` and `includedir=${prefix}/include`, then gives the name and a `Version:` line, and ends with the two lines that matter, `Libs: -L${libdir} -L${sharedlibdir} -lz` and `Cflags: -I${includedir}`. pkg-config drops `-I` and `-L` options that name directories the compiler and linker search anyway. A `Requires:` line, empty for zlib, names other packages whose flags must be added too.

<Quiz id="q6" />

## GLib: ready-made containers for C {#glib}

The C library has no growable array, no hash table and no string type that manages its own memory. GLib, the C utility library underneath GTK and GNOME, provides all three; on Ubuntu, `libglib2.0-dev` installs it. The program below counts words with a hash table and edits a string with `GString`.

```c title="words.c"
#include <glib.h>
#include <stdio.h>

int main(void) {
    char **words = g_strsplit("the cat saw the dog and the cat ran", " ", -1);
    GHashTable *counts = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    for (char **w = words; *w != NULL; w++) {
        int old = GPOINTER_TO_INT(g_hash_table_lookup(counts, *w));
        g_hash_table_replace(counts, g_strdup(*w), GINT_TO_POINTER(old + 1));
    }
    g_strfreev(words);
    printf("distinct words: %u\n", g_hash_table_size(counts));
    printf("the: %d, cat: %d, owl: %d\n",
           GPOINTER_TO_INT(g_hash_table_lookup(counts, "the")),
           GPOINTER_TO_INT(g_hash_table_lookup(counts, "cat")),
           GPOINTER_TO_INT(g_hash_table_lookup(counts, "owl")));
    g_hash_table_destroy(counts);    /* calls g_free on every key */

    GString *s = g_string_new("hello world");
    g_string_append(s, ", hello C");
    guint n = g_string_replace(s, "hello", "goodbye", 0);
    printf("%s (%u replaced, length %zu)\n", s->str, n, s->len);
    g_string_free(s, TRUE);
    return 0;
}
```

Built with the flags from `pkg-config`, it prints the number of distinct words, three counts and the edited string.

```console output-of="words.c"
$ gcc -std=c17 -Wall -Wextra words.c -o words $(pkg-config --cflags --libs glib-2.0)
$ ./words
distinct words: 6
the: 3, cat: 2, owl: 0
goodbye world, goodbye C (2 replaced, length 24)
```

A `GHashTable` stores keys and values as `gpointer`, GLib's name for `void *`. The two functions given at creation decide how keys are compared: `g_str_hash` computes a number from the characters of a string and `g_str_equal` compares two strings with `strcmp`. The table uses these [callbacks](/function-pointers-are-easy#callbacks) to place each key in a bucket, the technique that [Introduction to Hashing](/introduction-to-hashing) analyses. To store a small integer as a value, `GINT_TO_POINTER` converts it to a pointer and `GPOINTER_TO_INT` converts it back. A missing key makes `g_hash_table_lookup` return `NULL`, which converts to 0, so the count for `owl` is 0.

Ownership is the part to get right, because the table stores pointers and does not copy what they point to. Each key here is a copy made with `g_strdup`, since `g_strfreev` frees the split strings on the next line. The last two arguments of `g_hash_table_new_full` are destroy notifiers, functions the table calls when it discards a key or a value. With `g_free` as the key notifier, the table frees each key when it is replaced, removed, or destroyed with the table. A table made with plain `g_hash_table_new` has no notifiers, so `g_hash_table_destroy` frees only the table's own memory and the caller's keys leak. A key that is still in a table must not be freed by the caller either; remove it first and let the notifier free it.

`GString` holds a null-terminated `char *` called `str`, its length `len` and its allocated size, and grows the buffer as text is added. `g_string_replace`, available since GLib 2.68, replaces occurrences of its second argument with its third; the last argument limits how many, with 0 meaning all, and it returns the count. `g_string_free(s, TRUE)` frees the structure and the text; with `FALSE` it frees only the structure and returns the text, which the caller later releases with `g_free`.

GLib has no separate set type. A hash table whose keys are also its values serves as one, and `g_hash_table_add` stores a key that way. The next program removes duplicates with such a set and collects the first occurrence of each number in a `GArray`, a growable array of fixed-size elements.

<details><summary>numbers.c, the full program</summary>

```c title="numbers.c"
#include <glib.h>
#include <stdio.h>

static gint cmp_int(gconstpointer a, gconstpointer b) {
    int x = *(const int *)a, y = *(const int *)b;
    return (x > y) - (x < y);
}

int main(void) {
    int data[] = {42, 7, 19, 7, 42, 3};
    GArray *arr = g_array_new(FALSE, FALSE, sizeof(int));
    GHashTable *seen = g_hash_table_new(g_direct_hash, g_direct_equal);
    for (size_t i = 0; i < G_N_ELEMENTS(data); i++)
        if (g_hash_table_add(seen, GINT_TO_POINTER(data[i])))
            g_array_append_val(arr, data[i]);
    g_array_sort(arr, cmp_int);
    for (guint i = 0; i < arr->len; i++)
        printf("%d ", g_array_index(arr, int, i));
    printf("\n%u distinct of %zu, contains 19: %d\n", arr->len, G_N_ELEMENTS(data),
           g_hash_table_contains(seen, GINT_TO_POINTER(19)));
    g_hash_table_destroy(seen);
    g_array_free(arr, TRUE);
    return 0;
}
```

</details>

It prints `3 7 19 42` and then `4 distinct of 6, contains 19: 1`. `g_hash_table_add` returns `TRUE` only when the key was new, so each number is appended once, and `g_direct_hash` with `g_direct_equal` treat the pointer value itself as the key, which suits integers stored with `GINT_TO_POINTER`. `g_array_new` takes two flags, for a zero element at the end and for clearing new elements, and the element size; `g_array_index` is a macro, which is why it can take a type name.

> [!DEEPER] Going deeper: insert, replace, the key 0 and GArray details
> - When the key is already present, `g_hash_table_insert` keeps the old key and calls the key notifier on the new one you passed, while `g_hash_table_replace` keeps the new key and frees the old one. With `g_free` as the notifier, both are safe. Without a notifier, the rejected key from `insert` leaks.
> - `GINT_TO_POINTER(0)` is a null pointer, so in a table whose values are integers, `g_hash_table_lookup` returns `NULL` both for a missing key and for a stored 0. A set of integers containing 0 shows the same ambiguity: lookup gives `NULL` while `g_hash_table_contains` gives `TRUE`. Use `g_hash_table_contains` or `g_hash_table_lookup_extended` when 0 is a possible value.
> - `cmp_int` is the overflow-safe comparator from [Comparators that cannot overflow](/function-pointers-are-easy#safe-comparator); `g_array_sort` calls it as `qsort` would.
> - `g_array_free(arr, TRUE)` frees the element storage with the array; blocks that elements point to would still be yours to free.

<Quiz id="q7" />

## zlib: compressing a stream of bytes {#zlib}

zlib implements DEFLATE, the compression method inside gzip files, ZIP archives and PNG images. Its API centres on a structure, `z_stream`. You give it input through `next_in` and `avail_in`, the address of the first unread byte and how many there are, and space for output through `next_out` and `avail_out`. Each call to `deflate` consumes some input, writes some output and moves all four fields forward. Because the structure remembers its place between calls, two fixed-size buffers can compress a file of any size.

![fread fills in[], deflate moves bytes from in[] to out[], fwrite empties out[] into the output file, in two nested loops.](figures/zlib-stream.svg)

*Figure 4. Data flows from the input file through the z_stream to the output file, one buffer at a time.*

The function below is the compressing half of a small tool that follows the structure of `zpipe.c`, the public-domain example by Mark Adler that ships with zlib. The outer loop reads one chunk of 16,384 bytes with `fread`, tests `ferror` and `feof` as [End of file versus a read error](/files-as-databases-writing-and-reading-files#feof-ferror) recommends, and marks the last chunk with `Z_FINISH`. The inner loop calls `deflate` until it hands back an output buffer that is not full, which means it has consumed all the input it was given.

```c title="zpipe.c (compressing half)"
static int compress_stream(FILE *src, FILE *dst) {
    unsigned char in[CHUNK], out[CHUNK];
    z_stream s = {0};                     /* zalloc, zfree, opaque: defaults */
    int ret = deflateInit(&s, Z_DEFAULT_COMPRESSION);
    if (ret != Z_OK) return ret;
    int flush;
    do {
        s.avail_in = (uInt)fread(in, 1, CHUNK, src);
        if (ferror(src)) { deflateEnd(&s); return Z_ERRNO; }
        flush = feof(src) ? Z_FINISH : Z_NO_FLUSH;
        s.next_in = in;
        do {                              /* run deflate until out is not full */
            s.avail_out = CHUNK;
            s.next_out = out;
            ret = deflate(&s, flush);
            size_t have = CHUNK - s.avail_out;
            if (fwrite(out, 1, have, dst) != have) { deflateEnd(&s); return Z_ERRNO; }
        } while (s.avail_out == 0);
    } while (flush != Z_FINISH);
    deflateEnd(&s);
    return ret == Z_STREAM_END ? Z_OK : Z_STREAM_ERROR;
}
```

<details><summary>Full program</summary>

```c title="zpipe.c"
/* Stream compression with zlib. The structure follows zpipe.c,
   the public-domain example by Mark Adler in the zlib distribution. */
#include <stdio.h>
#include <string.h>
#include <zlib.h>

#define CHUNK 16384

static int compress_stream(FILE *src, FILE *dst) {
    unsigned char in[CHUNK], out[CHUNK];
    z_stream s = {0};                     /* zalloc, zfree, opaque: defaults */
    int ret = deflateInit(&s, Z_DEFAULT_COMPRESSION);
    if (ret != Z_OK) return ret;
    int flush;
    do {
        s.avail_in = (uInt)fread(in, 1, CHUNK, src);
        if (ferror(src)) { deflateEnd(&s); return Z_ERRNO; }
        flush = feof(src) ? Z_FINISH : Z_NO_FLUSH;
        s.next_in = in;
        do {                              /* run deflate until out is not full */
            s.avail_out = CHUNK;
            s.next_out = out;
            ret = deflate(&s, flush);
            size_t have = CHUNK - s.avail_out;
            if (fwrite(out, 1, have, dst) != have) { deflateEnd(&s); return Z_ERRNO; }
        } while (s.avail_out == 0);
    } while (flush != Z_FINISH);
    deflateEnd(&s);
    return ret == Z_STREAM_END ? Z_OK : Z_STREAM_ERROR;
}

static int decompress_stream(FILE *src, FILE *dst) {
    unsigned char in[CHUNK], out[CHUNK];
    z_stream s = {0};
    int ret = inflateInit(&s);
    if (ret != Z_OK) return ret;
    do {
        s.avail_in = (uInt)fread(in, 1, CHUNK, src);
        if (ferror(src)) { inflateEnd(&s); return Z_ERRNO; }
        if (s.avail_in == 0) break;       /* input ended before the stream did */
        s.next_in = in;
        do {
            s.avail_out = CHUNK;
            s.next_out = out;
            ret = inflate(&s, Z_NO_FLUSH);
            if (ret == Z_NEED_DICT) ret = Z_DATA_ERROR;
            if (ret == Z_DATA_ERROR || ret == Z_MEM_ERROR || ret == Z_STREAM_ERROR) {
                inflateEnd(&s);
                return ret;
            }
            size_t have = CHUNK - s.avail_out;
            if (fwrite(out, 1, have, dst) != have) { inflateEnd(&s); return Z_ERRNO; }
        } while (s.avail_out == 0);
    } while (ret != Z_STREAM_END);
    inflateEnd(&s);
    return ret == Z_STREAM_END ? Z_OK : Z_DATA_ERROR;   /* truncated input */
}

int main(int argc, char *argv[]) {
    if (argc != 4 || (strcmp(argv[1], "c") != 0 && strcmp(argv[1], "d") != 0)) {
        fprintf(stderr, "usage: %s c|d input output\n", argv[0]);
        return 2;
    }
    FILE *src = fopen(argv[2], "rb");
    if (src == NULL) { perror(argv[2]); return 1; }
    FILE *dst = fopen(argv[3], "wb");
    if (dst == NULL) { perror(argv[3]); fclose(src); return 1; }
    int ret = argv[1][0] == 'c' ? compress_stream(src, dst) : decompress_stream(src, dst);
    fclose(src);
    if (fclose(dst) != 0 && ret == Z_OK) ret = Z_ERRNO;
    if (ret != Z_OK) {
        fprintf(stderr, "%s: %s\n", argv[0], ret == Z_ERRNO ? "I/O error" : zError(ret));
        return 1;
    }
    return 0;
}
```

</details>

Initialising the structure with `{0}` sets its allocator fields to null, so zlib uses `malloc` and `free`. `deflate` returns `Z_OK` while it has more to do, `Z_BUF_ERROR` (harmless here) when a call makes no progress, and `Z_STREAM_END` once the final block is written; every exit path calls `deflateEnd` to release zlib's memory. `decompress_stream` mirrors it with `inflateInit`, `inflate` and `inflateEnd`, and treats corrupt input (`Z_DATA_ERROR`), lack of memory and a stream that never reached `Z_STREAM_END` as failures, which `main` reports with a message and exit status 1.

> [!DEEPER] Going deeper: how main guards against mistakes
> `main` checks the mode before it opens the output file, so a mistyped command cannot truncate an existing file. Errors travel through return values rather than `assert`, because an `assert` disappears when a program is compiled with `-DNDEBUG`, as release builds often are.

The program is built with the usual warning options, `zpipe.c` and then `-lz`. The file of the numbers 1 to 10,000, one per line, made with `seq 1 10000 > numbers.txt`, is 48,894 bytes. `./zpipe c numbers.txt numbers.z` writes 22,188 bytes, and `./zpipe d numbers.z back.txt` restores a file that `cmp` finds identical to the original. Cutting the compressed file to its first 1,000 bytes and decompressing it prints `./zpipe: data error` and exits with status 1, as does decompressing a file that was never compressed.

Running `gzip -dc numbers.z` fails with `not in gzip format`. DEFLATE data can be wrapped in three ways: raw, in the zlib format (a 2-byte header, here `78 9c`, and a 4-byte checksum at the end), or in the gzip format (a header of at least 10 bytes starting with `1f 8b`, and an 8-byte trailer). `deflateInit` writes the zlib format, which is what PNG and HTTP's `deflate` encoding expect; command-line `gzip` reads only the gzip format.

**Question.** What fraction of its original size is `numbers.z`, and why does compressing 100,000 random bytes give a file of 100,041 bytes?

> [!SOLUTION] Show solution
> 1. The compressed size over the original size is
>
>    $$
>    \frac{22\,188}{48\,894} \approx 0.454
>    $$
>
>    so the file shrinks to about 45% of its size. Decimal digits and newlines use only 11 of the 256 byte values, and DEFLATE gives the common symbols short codes and replaces repeated strings with references to earlier copies.
> 2. Random bytes have no such structure. DEFLATE then stores the data in uncompressed blocks, each with a few bytes of header, and the zlib wrapper adds its 6 bytes, so the output is slightly larger than the input.
> 3. No lossless compressor can shrink every input. There are $2^{n}$ different inputs of $n$ bits but only $2^{n} - 1$ outputs shorter than $n$ bits, so at least one input of each length cannot get shorter. `compressBound(1000)` returns 1013, an upper bound on what zlib can produce from 1,000 bytes, so a buffer of that size is always enough for the one-call function `compress2`.

<Quiz id="q8" />

## Exercise: make zpipe write gzip files {#exercise-gzip}

Change one call in `compress_stream` so that the output can be read by `gzip -dc`. The zlib manual says that `deflateInit2` takes, among other arguments, `windowBits`, the base-2 logarithm of the history window (8 to 15, with 15 the default), and that adding 16 to it selects a gzip wrapper. Predict the size of `numbers.gz` from the size of `numbers.z`, then check it.

> [!SOLUTION] Show solution
> 1. Replace the call to `deflateInit` with a call to `deflateInit2` whose arguments are `&s`, `Z_DEFAULT_COMPRESSION`, `Z_DEFLATED`, `15 + 16`, `8` and `Z_DEFAULT_STRATEGY`. The method `Z_DEFLATED`, memory level 8 and the default strategy are the values `deflateInit` uses, so only the wrapper changes.
> 2. The compressed data is the same; only the wrapper around it differs. The zlib wrapper adds $2 + 4 = 6$ bytes, and a minimal gzip wrapper adds $10 + 8 = 18$ bytes, so the prediction is
>
>    $$
>    \begin{aligned}
>    22\,188 - 6 + 18 &= 22\,200
>    \end{aligned}
>    $$
>
> 3. The modified program writes a 22,200-byte file that starts with the bytes `1f 8b 08` (the gzip magic number and the DEFLATE method), and `gzip -dc numbers.gz` reproduces `numbers.txt` exactly.
> 4. On the reading side, the zlib manual describes the same convention for `inflateInit2`: a `windowBits` of 15 + 16 decodes only the gzip format, and 15 + 32 detects either wrapper from the header. Plain `inflateInit` accepts only the zlib wrapper.

Every library here trusts its callers to pass valid pointers, correct sizes and well-formed format strings; [Defensive C](/secure-coding-in-c) covers what happens when they do not, and the hardening options that limit the damage.
