---
title: "Talking to the Terminal: printf, scanf, and the Standard Streams"
slug: "basic-inputoutput-channels"
date: "2023-12-24T10:16:40.553Z"
updated: "2026-12-13"
description: "Every C program starts with three open streams: stdin, stdout and stderr. This chapter shows how printf and scanf use them, how the format language works, and which input and output traps catch students and interview candidates."
tags: [c-programming, stdin, stdout, stderr, printf, scanf, format-specifiers, file-descriptor]
series: "c-programming"
series_order: 7
teaches: [stdin-stdout-stderr, file-streams-vs-descriptors, printf-format-specifiers, field-width-precision, length-modifiers, scanf-basics, scanf-return-value, input-buffer-newline-pitfall]
mentions: [shell-redirection, stdio-buffering-modes, fflush, default-argument-promotions, format-string-vulnerability, undefined-behaviour, variadic-functions, stdarg, eof, fgets, int-for-eof, inttypes-h, rounding-error, system-calls]
prerequisites: [a-very-gentle-introduction-to-c, compile-time-versus-run-time, types-in-c]
merged_from: [basic-inputoutput-channels, our-very-own-printf]
---

Almost every program in this series prints results, reads numbers or reports errors. C does not build any of this into the language. It comes from the standard library, through three ready-made channels and two workhorse functions, `printf` and `scanf`, both driven by a small language of format specifications that you must use correctly. When a format and its arguments disagree, the behaviour is undefined, and when the input does not match the format, `scanf` stops early and leaves the rest waiting. This chapter covers the channels, the format language, and the traps that catch beginners and come up in interviews.

**Prerequisites:** [A Gentle Tour of C](/a-very-gentle-introduction-to-c) for a first look at `printf` and `scanf`; [Compile Time vs Run Time](/compile-time-versus-run-time) for compiler warnings and undefined behaviour; [Data Types](/types-in-c) for the integer and floating types, `sizeof` and `size_t`.

## Three streams that are already open {#standard-streams}

When a C program starts, three streams are already open and ready to use. A stream is the C library's object for a source or a destination of characters. It keeps a buffer, a current position, and flags that record errors and the end of the input. The header `<stdio.h>` declares the three standard streams as expressions of type `FILE *`, a pointer to such an object:

- `stdin`, standard input, where the program reads its input. By default it is the keyboard.
- `stdout`, standard output, where the program writes its results. By default it is the terminal window.
- `stderr`, standard error, where the program writes error messages and diagnostics. By default it is the same terminal window.

You never look inside a `FILE`. You hand the pointer to library functions and they do the work. `fprintf(stream, format, ...)` writes formatted text to any output stream, and `printf(format, ...)` is the same call with `stdout` already chosen. `fputs(s, stream)` writes a string unchanged, `puts(s)` writes a string and then a newline to `stdout`, and `putchar(c)` writes one character. On the input side, `scanf(format, ...)` reads from `stdin`, and `getchar()` reads one character.

Results and error messages go to different streams so that they can be separated. When the output is saved to a file or fed into another program, messages written to `stderr` still appear on the screen and stay out of the data.

![Four columns, program, FILE stream, descriptor and device, with stdin, stdout and stderr connected to descriptors 0, 1 and 2](figures/streams-and-descriptors.svg)

*Figure 1. Each standard stream is a FILE object in the C library, and under it is a file descriptor of the operating system.*

### Streams and file descriptors {#streams-vs-descriptors}

On Linux, macOS and other POSIX systems there is a second layer under the streams. The operating system identifies each open file by a small non-negative integer called a file descriptor. Every process starts with descriptors 0, 1 and 2 open, and the C library builds `stdin` on descriptor 0, `stdout` on descriptor 1 and `stderr` on descriptor 2. The header `<unistd.h>` names them `STDIN_FILENO`, `STDOUT_FILENO` and `STDERR_FILENO`.

The two layers have different types and different functions. A stream is a `FILE *`, used with `fprintf`, `fputs` and `scanf`, and it does formatting and buffering. A descriptor is an `int`, used with the POSIX function `write(fd, bytes, count)`, which hands raw bytes to the operating system at once. So `stdout` and `1` are not interchangeable: `fprintf(1, "hi")` is diagnosed by the compiler, because an `int` is not a `FILE *`. The C standard itself defines only streams. Descriptors belong to POSIX, which is why `<unistd.h>` is not available everywhere. [Standard Streams, Buffering, and File Descriptors](/inputouput-in-c#file-descriptors) works with descriptors directly, and [system calls](/system-calls) shows what `write` asks the kernel to do.

The program below writes four lines: two through `stdout`, one through `stderr`, and one straight to descriptor 1 with `write`. Each line is numbered in the order the statements run.

```c title="order.c"
#include <stdio.h>
#include <unistd.h>

int main(void) {
    const char msg[] = "3: write to descriptor 1\n";

    printf("1: printf to stdout\n");
    fprintf(stderr, "2: fprintf to stderr\n");
    if (write(STDOUT_FILENO, msg, sizeof msg - 1) < 0)
        return 1;
    printf("4: printf to stdout\n");
    return 0;
}
```

The `sizeof msg - 1` counts the 25 characters of the message without the terminating null character that ends every string. The order in which the lines finally appear depends on where descriptors 1 and 2 lead, as the next section shows.

<Quiz id="q1" />

### Redirection and buffering {#redirection-and-buffering}

The shell can connect the descriptors of a program to files or to other programs before the program starts. `./order > out.txt` connects descriptor 1 to the file `out.txt`, `2> err.txt` does the same for descriptor 2, `2>&1` makes descriptor 2 go wherever descriptor 1 goes, and `./order | cat` connects descriptor 1 to the standard input of `cat`. The program does not change at all. [Pipes and text processing](/linux-pipes-and-text-processing) covers these shell operators in detail.

Each trip to the operating system has a fixed cost, so a stream collects characters in a buffer and passes them to its descriptor in batches. A stream works in one of three modes:

- unbuffered: each character is passed on as soon as it is written;
- line buffered: the buffer is passed on at every newline, or when it fills up;
- fully buffered: the buffer is passed on only when it is full, often after 4096 bytes.

The C standard says that, as initially opened, `stderr` is not fully buffered, and `stdin` and `stdout` are fully buffered if and only if the library can tell they do not refer to an interactive device such as a terminal. A program can change any of these modes with [`setvbuf`](/inputouput-in-c#setvbuf). The GNU C library, used by most Linux systems, makes `stdout` line buffered on a terminal and leaves `stderr` unbuffered. A buffer is also emptied, or flushed, by `fflush(stdout)` and when the program ends normally by returning from `main`.

> [!REALRUN] On a real machine
> `order.c` built with gcc on x86-64 Linux with the GNU C library, run four ways.
>
> ```text
> $ ./order
> 1: printf to stdout
> 2: fprintf to stderr
> 3: write to descriptor 1
> 4: printf to stdout
> $ ./order > out.txt
> 2: fprintf to stderr
> $ cat out.txt
> 3: write to descriptor 1
> 1: printf to stdout
> 4: printf to stdout
> $ ./order 2> err.txt
> 1: printf to stdout
> 3: write to descriptor 1
> 4: printf to stdout
> $ ./order | cat
> 2: fprintf to stderr
> 3: write to descriptor 1
> 1: printf to stdout
> 4: printf to stdout
> ```
>
> On the terminal `stdout` is line buffered, so each `printf` line leaves at its newline and the lines appear in program order. With `> out.txt` only the `stderr` line reaches the screen. Inside the file the `write` line comes first: `stdout` is now fully buffered, so lines 1 and 4 wait in the buffer until `main` returns, while `write` skips the buffer. With `2> err.txt`, `stdout` is still the terminal, and the error line goes to `err.txt`. The pipe behaves like the file, because a pipe is not a terminal either.

Three practical rules follow from this behaviour.

1. After a prompt that does not end in a newline, such as `printf("Enter a number: ")`, call `fflush(stdout)` before reading. Many C libraries flush `stdout` before they wait for terminal input, but the C standard does not promise it.
2. Write debugging messages to `stderr`. If the program crashes, whatever is still sitting in the `stdout` buffer is lost.
3. Do not mix `write` and `printf` on the same descriptor unless you call `fflush` in between, or the output can come out in a different order.

**Question.** A program runs `printf("step 1\n");` and then crashes with a segmentation fault. Run in a terminal, it shows `step 1`. Run as `./prog > log.txt`, it leaves `log.txt` empty. Why?

> [!SOLUTION] Show solution
> 1. In the terminal, `stdout` is line buffered, so the newline at the end of `step 1` sends the line to descriptor 1 before the crash.
> 2. With `> log.txt`, `stdout` is fully buffered. The line is 7 characters long, far less than the buffer, so it stays in the buffer:
>
>    $$
>    7 \text{ bytes} < 4096 \text{ bytes}
>    $$
>
> 3. A crash ends the process without the normal exit steps, so the buffer is never flushed and the 7 bytes never reach the file. Writing the message with `fprintf(stderr, ...)`, or calling `fflush(stdout)` after it, makes it survive the crash.

<Quiz id="q2" />

## printf and its format string {#printf}

`printf` takes a format string followed by any number of arguments. It copies the ordinary characters of the format to the output, and each `%` starts a conversion specification that takes the next argument and converts it to text. It returns the number of characters it wrote, or a negative value if an output error occurred.

| Conversion | Argument type | Output for the example |
|---|---|---|
| `%d`, `%i` | `int` | `42` as `42` |
| `%u` | `unsigned int` | `3000000000u` as `3000000000` |
| `%o` | `unsigned int`, in octal | `42` as `52` |
| `%x`, `%X` | `unsigned int`, in hexadecimal | `42` as `2a` or `2A` |
| `%c` | `int`, printed as a character | `'A'` as `A` |
| `%s` | pointer to the first character of a string | `"hello"` as `hello` |
| `%f` | `double`, fixed notation | `3.14159` as `3.141590` |
| `%e` | `double`, scientific notation | `3.14159` as `3.141590e+00` |
| `%g` | `double`, `%f` or `%e` style by size | `3.14159` as `3.14159` |
| `%p` | `void *` | an address, in a form the library chooses |
| `%%` | none | a single `%` |

The program below prints each conversion next to its own name. In the format, `%%d` prints the text `%d`, and the `%d` after it prints the value.

```c title="formats.c"
#include <stdio.h>

int main(void) {
    int n = 42;
    unsigned int u = 3000000000u;
    char c = 'A';
    const char *s = "hello";
    double x = 3.14159;

    printf("%%d %d   %%i %i   %%u %u\n", n, n, u);
    printf("%%o %o   %%x %x   %%X %X\n", n, n, n);
    printf("%%c %c   as %%d %d\n", c, c);
    printf("%%s %s\n", s);
    printf("%%f %f   %%e %e   %%g %g\n", x, x, x);
    int len = printf("%d%%\n", n);
    printf("the line above was %d characters\n", len);
    return 0;
}
```

```text output-of="formats.c"
%d 42   %i 42   %u 3000000000
%o 52   %x 2a   %X 2A
%c A   as %d 65
%s hello
%f 3.141590   %e 3.141590e+00   %g 3.14159
42%
the line above was 4 characters
```

Octal 52 is $5 \cdot 8 + 2 = 42$, and hexadecimal 2a is $2 \cdot 16 + 10 = 42$. The `42%` line counts as 4 characters, because the newline is one of them. `%f` and `%e` print six digits after the decimal point unless told otherwise, and `%e` puts exactly one digit before it. `%g` prints six significant digits, chooses between the two styles according to the exponent, and drops trailing zeros. The same `char` printed with `%c` and `%d` gives `A` and `65`, its character code. With `%p`, the GNU C library prints addresses in hexadecimal with a `0x` prefix and prints a null pointer as `(nil)`; [the pointers chapter](/an-introduction-to-pointers#printing-addresses) shows why the argument must be converted to `void *`.

### When the format and the arguments disagree {#format-mismatch}

The declaration of `printf` is `int printf(const char *format, ...);`, and the `...` means "any number of further arguments of any type". Nothing in the declaration tells the compiler or the library what those types should be. `printf` learns them only from the format string, and it takes each argument out as the type that the conversion names. If you pass a `double` to `%d`, or a `long` to `%d`, or too few arguments, the behaviour is undefined. On x86-64 Linux and macOS (the System V calling convention), for example, a `double` argument travels in a different register from an `int`, so `%d` prints whatever happens to be in the integer register. Other calling conventions pass it differently, which is exactly why the behaviour is undefined rather than predictable. Extra arguments beyond the last conversion are evaluated and ignored.

Because the format is usually a string literal, the compiler can check it. gcc and clang do this with `-Wformat`, which `-Wall` turns on.

> [!REALRUN] On a real machine
> gcc on x86-64 Linux, compiling `badformat.c` with `-Wall`. The program contains `printf("%d\n", d)` with a `double d`, `printf("%f\n", n)` with an `int n`, `printf("%d\n", big)` with a `long big`, `scanf("%f", &d)`, and `scanf("%d", n)`. The caret diagrams under each warning are omitted.
>
> ```text
> badformat.c:8:14: warning: format ‘%d’ expects argument of type ‘int’, but argument 2 has type ‘double’ [-Wformat=]
> badformat.c:9:14: warning: format ‘%f’ expects argument of type ‘double’, but argument 2 has type ‘int’ [-Wformat=]
> badformat.c:10:14: warning: format ‘%d’ expects argument of type ‘int’, but argument 2 has type ‘long int’ [-Wformat=]
> badformat.c:11:17: warning: format ‘%f’ expects argument of type ‘float *’, but argument 2 has type ‘double *’ [-Wformat=]
> badformat.c:13:17: warning: format ‘%d’ expects argument of type ‘int *’, but argument 2 has type ‘int’ [-Wformat=]
> ```
>
> The program still compiles, since these are warnings, and every one of the five lines has undefined behaviour at run time. The same compiler accepted `printf("%x", -1)` without a warning and printed `ffffffff`.

> [!DEEPER] Going deeper: signed values with %x
> `%x`, `%o` and `%u` expect an `unsigned int`. A non-negative `int` is fine, because its value is the same in both types. For a negative `int` the C standard gives no promise, although common machines print its bit pattern, as the warning-free `ffffffff` above shows. Write `(unsigned int)n` when the bit pattern is what you want, and [the next chapter](/type-promotion-in-c#integer-conversions) explains what that conversion does.

One rule about variadic calls explains some details of the table. When an argument matches the `...` part of a declaration, a `char` or a `short` is converted to `int`, and a `float` is converted to `double`. These are the default argument promotions, and [the next chapter](/type-promotion-in-c#casts) treats them with the other conversion rules. So `%c` receives an `int`, and `printf` has no conversion for `float` at all: `%f` prints a `float` and a `double` alike. Writing `%lf` in `printf` is allowed and means exactly the same as `%f`.

A string that came from outside the program must not be used as the format itself. `printf(name)` treats any `%` inside `name` as a conversion and goes looking for arguments that were never passed. Write `printf("%s", name)` or `fputs(name, stdout)`. [Defensive C](/secure-coding-in-c#format-string) shows how attackers exploit this mistake.

<Quiz id="q3" />

## Field width, precision and flags {#width-precision}

Tables and reports need aligned columns and sensibly rounded numbers. Between the `%` and the conversion letter, a specification can carry up to four optional parts, always in the same order: flags, a minimum field width, a precision written as a dot followed by a number, and a length modifier.

![The specification %-10.3Lf split into start, flag, width, precision, length and conversion, with the ten-cell field it produces](figures/conversion-anatomy.svg)

*Figure 2. A conversion specification has up to four optional parts between % and the conversion letter.*

The width is a minimum. A shorter result is padded with spaces on the left, so it is right-aligned in the field, and a longer result is printed in full without being cut. The precision means different things for different conversions:

- for `%f` and `%e`, the number of digits after the decimal point (6 by default), with rounding;
- for `%g`, the number of significant digits;
- for `%d`, `%u` and `%x`, the minimum number of digits, padded with leading zeros;
- for `%s`, the maximum number of characters taken from the string.

The flags change the padding and the sign. `-` left-aligns the result inside the field. `0` pads numbers with zeros instead of spaces. `+` prints a sign for positive numbers too, and a space prints a space where the `+` would go. `#` selects an alternate form: a `0x` prefix for `%x`, a leading `0` for `%o`, and a decimal point that is always printed for `%f`. A `*` in place of the width or the precision takes the number from the next argument, which must be an `int`.

```c title="width.c"
#include <stdio.h>

int main(void) {
    printf("[%5d] [%-5d] [%05d]\n", 42, 42, 42);
    printf("[%+d] [% d] [%+d]\n", 42, 42, -42);
    printf("[%2d] [%.3d]\n", 12345, 7);
    printf("[%8.3f] [%-8.1f] [%.0f]\n", 3.14159, 3.14159, 3.14159);
    printf("[%.0f] [%.0f] [%.0f]\n", 0.5, 1.5, 2.5);
    printf("[%.2s] [%6s] [%-6s]\n", "hello", "abc", "abc");
    printf("[%*d] [%.*f]\n", 6, 42, 2, 3.14159);
    printf("[%#x] [%#o] [%#.0f]\n", 255, 8, 3.0);
    return 0;
}
```

```text output-of="width.c"
[   42] [42   ] [00042]
[+42] [ 42] [-42]
[12345] [007]
[   3.142] [3.1     ] [3]
[0] [2] [2]
[he] [   abc] [abc   ]
[    42] [3.14]
[0xff] [010] [3.]
```

The brackets show the edges of each field. `%2d` prints all five digits of 12345 even though the field asks for two. `%.3d` turns 7 into `007`. The fifth line rounds three numbers that lie exactly halfway between two integers, and gets `0`, `2` and `2`. The GNU C library rounds an exact tie to the even neighbour, as the default rounding of IEEE floating-point arithmetic does; some other C libraries round such ties away from zero, so portable code does not depend on the tie rule.

**Question.** `printf("[%5.1f]", 9.96)` prints `[ 10.0]`. Why does a number below 10 print as `10.0`, and why is there exactly one space?

> [!SOLUTION] Show solution
> 1. The precision `.1` keeps one digit after the decimal point. The two candidates closest to 9.96 are 9.9 and 10.0, and 9.96 is nearer to 10.0:
>
>    $$
>    \begin{aligned}
>    9.96 - 9.9 &= 0.06\\
>    10.0 - 9.96 &= 0.04
>    \end{aligned}
>    $$
>
> 2. Rounding carries into the integer part, so the text is `10.0`, four characters.
> 3. The width 5 asks for at least five characters, so one space is added on the left:
>
>    $$
>    5 - 4 = 1
>    $$
>
>    A width chosen for numbers below 10 can therefore be one character short after rounding, which is a common cause of ragged columns.

**Interview question.** Why does `printf("%.2f", 2.675)` print `2.67`, while `printf("%.2f", 0.375)` prints `0.38` and `printf("%.2f", 0.125)` prints `0.12`?

> [!SOLUTION] Show solution
> 1. `printf` rounds the value that is actually stored, and a `double` stores a binary fraction. 2.675 has no exact binary form, and the nearest `double` is slightly smaller:
>
>    $$
>    2.675 \to 2.67499999\ldots
>    $$
>
>    That is below the halfway point between 2.67 and 2.68, so it rounds down to `2.67`.
> 2. 0.375 and 0.125 are sums of powers of two, so they are stored exactly, and each is an exact tie:
>
>    $$
>    \begin{aligned}
>    0.375 &= 2^{-2} + 2^{-3}\\
>    0.125 &= 2^{-3}
>    \end{aligned}
>    $$
>
> 3. The GNU C library breaks a tie toward the even last digit: 0.375 lies between 0.37 and 0.38 and goes to `0.38`, and 0.125 lies between 0.12 and 0.13 and goes to `0.12`. [Floating-Point Numbers](/know-your-floats-better#printing) explains why most decimal fractions are not stored exactly, and how `%.17g` and `%a` show the stored value.

> [!SEE] Practice in See
> - [printf and its formats](see:lesson/printf-formats) steps through one call after another and shows the text each specification produces.
> - [Widths, precision and flags in printf](see:example/basics/printf-width-precision) is a program to edit: change a width or a flag and watch the columns move.
> - [The printf conversions](see:example/basics/printf-formats) prints one value through each conversion letter from the table.

<Quiz id="q4" />

## Length modifiers: naming the exact type {#length-modifiers}

On its own, `%d` means `int` and `%u` means `unsigned int`. For any other integer type, a length modifier between the precision and the conversion letter names the type, and for `long double` the modifier `L` does the same with `%f`, `%e` and `%g`.

| Modifier | With `d` or `i` | With `u`, `o`, `x` | With `f`, `e`, `g` |
|---|---|---|---|
| `hh` | `signed char` | `unsigned char` | |
| `h` | `short` | `unsigned short` | |
| `l` | `long` | `unsigned long` | no effect (`double`) |
| `ll` | `long long` | `unsigned long long` | |
| `z` | signed type of the same size as `size_t` | `size_t` | |
| `t` | `ptrdiff_t` | | |
| `j` | `intmax_t` | `uintmax_t` | |
| `L` | | | `long double` |

The fixed-width types from `<stdint.h>` have no letter of their own, because the underlying type varies: `int64_t`, for example, is `long` on 64-bit Linux but `long long` on Windows and macOS. The header `<inttypes.h>` provides macros such as `PRId64` that expand to the right letters as a string literal. Adjacent string literals are joined into one, so `"%" PRId64 "\n"` becomes a complete format.

The program `length.c` in the box below gives a `short`, a `long`, a `long long`, an `unsigned long long`, a `size_t`, a `long double` and an `int64_t` each its modifier, and every value prints unchanged. Its last line, `printf("%hhu %hu\n", 300, 70000)`, is different: it prints `44 4464`.

<details><summary>Full program</summary>

```c title="length.c"
#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>

int main(void) {
    short sh = -7;
    long lg = 2000000000L;
    long long ll = 9000000000LL;
    unsigned long long ull = 18446744073709551615ULL;
    size_t sz = sizeof(long double);
    long double ld = 2.5L;
    int64_t i64 = -5000000000;

    printf("%hd %ld %lld\n", sh, lg, ll);
    printf("%llu\n", ull);
    printf("%zu %Lf\n", sz, ld);
    printf("%" PRId64 "\n", i64);
    printf("%hhu %hu\n", 300, 70000);
    return 0;
}
```

```text output-of="length.c"
-7 2000000000 9000000000
18446744073709551615
16 2.500000
-5000000000
44 4464
```

</details>

For the `size_t` the program prints `sizeof(long double)`, which comes out as `16` on x86-64 Linux, as [Data Types](/types-in-c) explained. The last line needs a closer look. The arguments 300 and 70000 arrive as `int`, because they are `int` constants. `%hhu` tells `printf` to convert the value to `unsigned char` before printing it, and `%hu` to convert it to `unsigned short`.

**Question.** With an 8-bit `unsigned char` and a 16-bit `unsigned short`, derive the outputs `44` and `4464`.

> [!SOLUTION] Show solution
> 1. Converting a value to an unsigned type with $n$ bits keeps its remainder modulo $2^n$. For `unsigned char`, $2^8 = 256$; for `unsigned short`, $2^{16} = 65536$.
> 2. 300 is between 256 and 511, so one subtraction of 256 brings it into range:
>
>    $$
>    300 - 256 = 44
>    $$
>
> 3. 70000 is between 65536 and 131071, so one subtraction of 65536 does the same:
>
>    $$
>    70000 - 65536 = 4464
>    $$

The modifiers matter for portability. `long` is 64 bits on 64-bit Linux and macOS but 32 bits on 64-bit Windows, so `%ld` is correct for a `long` everywhere, while `%ld` for a `long long` is a mismatch that happens to print correctly on 64-bit Linux, where the two types have the same size. In the same way, `%zu` is the only correct choice for `size_t` on every system. A classic interview question asks what is wrong with `printf("%d", sizeof x)`: `sizeof` yields a `size_t`, which is a 64-bit unsigned type on common 64-bit systems, so `%d` does not match it.

<Quiz id="q5" />

## scanf: reading formatted input {#scanf}

`scanf` reads characters from `stdin`, converts them according to its format, and stores the results. It must change variables that belong to the caller, so each argument after the format is the address of a variable, written with `&`: `scanf("%d", &n)`. [The pointers chapter](/an-introduction-to-pointers#out-parameters) explains why an address is needed. Forgetting the `&` is undefined behaviour, and the last warning in the compiler output above caught it.

| Conversion | Argument | Accepts |
|---|---|---|
| `%d` | `int *` | an optional sign and decimal digits |
| `%i` | `int *` | like `%d`, but `0x` means hexadecimal and a leading `0` means octal |
| `%u`, `%x`, `%o` | `unsigned int *` | decimal, hexadecimal or octal digits |
| `%ld`, `%lld`, `%zu` | `long *`, `long long *`, `size_t *` | as above, for the larger types |
| `%f`, `%e`, `%g` | `float *` | a floating-point number |
| `%lf` | `double *` | a floating-point number |
| `%Lf` | `long double *` | a floating-point number |
| `%c` | `char *` | the next character, whatever it is |
| `%s` | `char *` to an array | one word, up to the next whitespace |

Here `printf` and `scanf` differ, a favourite interview point. `printf` receives values, and a `float` is promoted to `double`, so `%f` serves both. `scanf` receives addresses, which are never promoted, so the conversion must name the exact type stored: `%f` for a `float`, `%lf` for a `double`, `%Lf` for a `long double`. Reading into a `double` with `%f` stores a 4-byte `float` into an 8-byte object, which is undefined behaviour and gives nonsense values in practice. With the input `1.5 2.25 3.125`, `scanf("%f %lf %Lf", &f, &d, &ld)` stores all three numbers correctly.

Four rules describe how `scanf` walks through the input.

1. Every conversion except `%c`, `%[` and `%n` first skips any whitespace: spaces, tabs and newlines. So the input `3`, then an empty line, then `   4` reads the same as `3 4` for `"%d %d"`.
2. A whitespace character in the format skips any amount of whitespace in the input, including none.
3. Any other ordinary character in the format must match the next input character exactly, or `scanf` stops.
4. A conversion reads as many characters as can belong to its item and stops at the first one that cannot. That character stays in the input for the next read.

`%s` reads a word into a `char` array, and the array name already stands for the address of its first element, so no `&` is written. Without a width it writes as many characters as the user types and can run past the end of the array. For `char name[20]`, write `%19s`, which leaves room for the null character at the end. [Strings](/strings-in-c-are-special#scanf-scanset) covers widths, scan sets such as `%[^\n]`, and reading whole lines.

**Interview question.** `scanf("%d %i %i", &a, &b, &c)` reads the input `010 010 0x1F`. What are `a`, `b` and `c`?

> [!SOLUTION] Show solution
> 1. `%d` always reads decimal, so the leading zero changes nothing and `a` is 10.
> 2. `%i` reads a leading `0` as the octal prefix, so `b` gets the octal value of 10:
>
>    $$
>    010_8 = 1 \cdot 8 + 0 = 8
>    $$
>
> 3. `%i` reads `0x` as the hexadecimal prefix, and F stands for 15:
>
>    $$
>    \texttt{0x1F} = 1 \cdot 16 + 15 = 31
>    $$
>
> 4. So `a` is 10, `b` is 8 and `c` is 31, and `scanf` returns 3. A test program with this call prints `r = 3, a = 10, b = 8, c = 31`. In `printf`, `%d` and `%i` are identical; in `scanf` they differ, and a user who types a leading zero gets an unexpected value from `%i`.

### The return value of scanf {#scanf-return}

`scanf` reports how well it did through its return value, which is the number of input items it converted and stored. When an input character does not fit the conversion, which is called a matching failure, `scanf` stops and returns how many items it stored so far, possibly 0. When the input ends, or a read error occurs, before the first conversion is complete, it returns `EOF`, a negative constant from `<stdio.h>` that is -1 in common C libraries. At a Linux or macOS terminal, Ctrl-D at the start of a line ends the input; on Windows it is Ctrl-Z followed by Enter.

```c title="readnum.c"
#include <stdio.h>

int main(void) {
    int a, b;

    printf("Enter two integers: ");
    fflush(stdout);
    int got = scanf("%d %d", &a, &b);
    printf("scanf returned %d\n", got);

    if (got == 2)
        printf("sum = %d\n", a + b);
    else if (got == EOF)
        printf("input ended before the first number\n");
    else
        printf("expected two integers\n");
    return 0;
}
```

The program was run with each of these inputs:

| Input | `scanf` returned | Last line printed |
|---|---|---|
| `3 4` | 2 | `sum = 7` |
| `3`, an empty line, `   4` | 2 | `sum = 7` |
| `3,4` | 1 | `expected two integers` |
| `12 abc` | 1 | `expected two integers` |
| `abc` | 0 | `expected two integers` |
| nothing (end of input) | -1 | `input ended before the first number` |

With `3,4`, `%d` reads 3 and stops at the comma. The space in the format matches no whitespace, which is allowed, and the second `%d` fails on the comma, so one item was stored. With `abc`, the first conversion fails at once. In both cases `b` was never given a value, and with `abc` neither was `a`. Such a variable's contents are indeterminate: its value is garbage that the standard does not pin down, and reading it can even be undefined behaviour. That is why the sum is computed only when `got == 2`.

The correct test compares the return value with the number of conversions you asked for. Two common shortcuts are wrong. `if (scanf("%d", &n))` treats `EOF` as success, because -1 is non-zero and so counts as true. `if (scanf("%d", &n) != EOF)` treats a return of 0, the matching failure, as success.

> [!DEEPER] Going deeper: conversions that store nothing
> A `*` after the `%` reads and converts an item but stores it nowhere, and such an item is not counted. `%n` stores the number of characters read so far into an `int`, and it is not counted either. With the input `10 20 30`, `scanf("%d %*d %d%n", &a, &b, &used)` returns 2 and sets `a` to 10, `b` to 30 and `used` to 8, the length of `10 20 30`.

<Quiz id="q6" />

## The newline that scanf leaves behind {#newline-pitfall}

A frequent beginner question about `scanf` is why a program skips a prompt. A user types `20` and presses Enter, and the input now holds three characters: `2`, `0` and a newline. `%d` reads the digits and stops at the newline, which stays in the input, according to rule 4. If the next call is `scanf("%c", &c)`, it reads that newline at once, because `%c` does not skip whitespace. The user never gets a chance to type the character the program asked for.

![Four rows of the input buffer 2, 0, newline, B, newline, showing what %d, %c and space-%c consume](figures/input-buffer.svg)

*Figure 3. %d leaves the newline unread; %c takes it, and a space before %c skips it.*

```c title="newline.c"
#include <stdio.h>

int main(void) {
    int age;
    char c;

    if (scanf("%d", &age) != 1)
        return 1;
    if (scanf("%c", &c) != 1)
        return 1;
    printf("age = %d, c has code %d\n", age, c);

    if (scanf(" %c", &c) != 1)
        return 1;
    printf("next read: c = '%c'\n", c);

    if (scanf("%d", &age) != 1)
        return 1;
    if (scanf(" %c", &c) != 1)
        return 1;
    printf("age = %d, c = '%c'\n", age, c);
    return 0;
}
```

<SeeLink src="verify/see/newline.c" label="Step through this in See" />

With the input `20`, `B`, `21`, `C`, each on its own line, the program prints three lines: `age = 20, c has code 10`, then `next read: c = 'B'`, then `age = 21, c = 'C'`. The first `%c` stored the newline, whose character code is 10. The `B` was still waiting, so the next read, `" %c"`, found it. The last pair shows the fix working as intended: the space before `%c` skipped the newline after `21`, and `%c` read `C`. The same leftover newline also defeats a later call that reads a whole line, which then sees an empty line. [Strings](/strings-in-c-are-special#fgets) shows how to handle that case.

**Interview question.** A program reads a number with `scanf("%d\n", &n)`. At a terminal the user types `42` and presses Enter, and the program seems to hang. Why, and when does the call return?

> [!SOLUTION] Show solution
> 1. `%d` reads `42` and stops at the newline, exactly as before.
> 2. The `\n` in the format is a whitespace character, so by rule 2 it skips any amount of whitespace, which is much more than the single newline the programmer had in mind.
> 3. To know that the whitespace has ended, `scanf` has to see a character that is not whitespace. The user's Enter supplied only more whitespace, so `scanf` waits for the next line. Every further press of Enter gives it more whitespace to skip.
> 4. The call returns when the user types something that is not whitespace and presses Enter, or ends the input. That character is left unread for the next call. With the input `42`, two lines holding only whitespace, and `7`, the program stores 42 and leaves `7` in the input. The fix is to delete the `\n` from the format.

<Quiz id="q7" />

### Recovering from input that does not match {#bad-input}

A matching failure leaves the offending characters in the input. If the program simply calls `scanf` again, the same characters fail again, and a loop that keeps asking can spin forever without ever waiting for the user. The program below shows this, then clears the line and reads successfully.

```c title="retry.c"
#include <stdio.h>

int main(void) {
    int n = 0;

    int r1 = scanf("%d", &n);
    int r2 = scanf("%d", &n);
    printf("r1 = %d, r2 = %d, n = %d\n", r1, r2, n);

    int ch;
    while ((ch = getchar()) != '\n' && ch != EOF)
        ;   /* throw away the rest of the line */

    int r3 = scanf("%d", &n);
    printf("r3 = %d, n = %d\n", r3, n);
    return 0;
}
```

<SeeLink src="verify/see/retry.c" label="Step through this in See" />

With the input `abc` on one line and `42` on the next, the program prints `r1 = 0, r2 = 0, n = 0` and then `r3 = 1, n = 42`. Both calls failed on the same `a`, and `n` kept the value 0 it was given at its declaration. The `while` loop reads and discards characters up to and including the newline. It also stops at `EOF`, so it cannot run forever when the input ends. The variable `ch` is declared `int` because `getchar` returns either a character code or `EOF`, and only an `int` can keep all of those values apart; [Working with Files](/files-as-databases-writing-and-reading-files#int-for-eof) explains this in detail. [Loops](/loops-in-c#input-validation) builds this into a complete loop that keeps asking until the input is valid.

You will see `fflush(stdin)` recommended for this job. The C standard defines `fflush` only for output streams, so calling it on `stdin` is undefined behaviour. Some C libraries give it a meaning and others do nothing, so code that relies on it is not portable. A sturdier design reads a whole line with `fgets` and then converts it with `sscanf` or `strtol`, which [Strings](/strings-in-c-are-special#fgets) and [The String and Character Libraries](/string-functions-and-text-processing) introduce.

> [!SEE] Practice in See
> - [Reading input with scanf](see:lesson/scanf-input) follows the input position and the return value through each call.
> - [A read_int helper that will not take no for an answer](see:example/functions/read-int-helper) is the retry loop of this section, finished.
> - [scanf without the ampersand](see:example/bugs/scanf-no-ampersand) has one mistake for See to catch.

<Quiz id="q8" />

## A printf of your own {#my-printf}

Writing a small `printf` answers an interview question that comes up often: how does `printf` know how many arguments it was given? The function receives no count at all. The header `<stdarg.h>` gives a variadic function the four tools it needs here: a `va_list` variable that walks through the arguments, `va_start` to begin after the last named parameter, `va_arg(ap, type)` to take the next argument as the given type, and `va_end` to finish. Nothing records how many arguments were passed or what their types are. The format string is the only description, so `my_printf` below walks through it, and each `%` tells it what to take next.

For `%c` the function asks for `va_arg(ap, int)`, because a `char` argument has already been promoted to `int`, and a `%f` case would ask for a `double` for the same reason. If a caller passes a `double` where the format says `%d`, `va_arg` takes an `int` from wherever an `int` argument would have been, which is the undefined behaviour the compiler warned about earlier.

The program uses loops, a `switch` and a helper function, covered in [Loops](/loops-in-c#for-loop), [Making Decisions](/if-you-are-bored-with-if-then-else-just-switch#switch) and [Functions](/how-do-functions-work-in-c). It supports `%d`, `%c`, `%s` and `%%`, and it returns the number of characters written, as `printf` does.

<details><summary>Full program</summary>

```c title="myprintf.c"
#include <stdio.h>
#include <stdarg.h>

static int put_int(int v) {
    char digits[12];
    int count = 0, len = 0;
    unsigned int u = (unsigned int)v;

    if (v < 0) {
        putchar('-');
        count++;
        u = 0u - u;               /* magnitude, safe even for INT_MIN */
    }
    do {
        digits[len++] = (char)('0' + u % 10);
        u /= 10;
    } while (u != 0);
    while (len > 0) {
        putchar(digits[--len]);
        count++;
    }
    return count;
}

int my_printf(const char *fmt, ...) {
    va_list ap;
    int count = 0;

    va_start(ap, fmt);
    for (; *fmt != '\0'; fmt++) {
        if (*fmt != '%') {
            putchar(*fmt);
            count++;
            continue;
        }
        fmt++;
        if (*fmt == '\0')
            break;
        switch (*fmt) {
        case 'd':
            count += put_int(va_arg(ap, int));
            break;
        case 'c':
            putchar(va_arg(ap, int));   /* a char argument arrives as int */
            count++;
            break;
        case 's':
            for (const char *s = va_arg(ap, const char *); *s; s++) {
                putchar(*s);
                count++;
            }
            break;
        default:                        /* %% and anything unknown */
            putchar(*fmt);
            count++;
            break;
        }
    }
    va_end(ap);
    return count;
}

int main(void) {
    int n = my_printf("%s scored %d%% (grade %c), change %d\n",
                      "Asha", 42, 'B', -2147483647 - 1);
    my_printf("my_printf wrote %d characters\n", n);
    n = printf("%s scored %d%% (grade %c), change %d\n",
               "Asha", 42, 'B', -2147483647 - 1);
    printf("printf wrote %d characters\n", n);
    return 0;
}
```

</details>

Both calls print the same line, which begins with `Asha scored 42%` and ends with `-2147483648`, and both report 46 characters, so the two functions agree on the text and on the count. `put_int` collects the digits from the least significant end by repeated division by 10 and then prints them in reverse. It works with an `unsigned int` because the most negative `int`, -2147483648, has no positive counterpart in `int`: negating it as an `int` overflows, which is undefined behaviour, while the unsigned subtraction `0u - u` is well defined. [The next chapter](/type-promotion-in-c#integer-conversions) explains the conversion between `int` and `unsigned int` that this relies on.

## Exercise: add %x to my_printf {#exercise-hex}

Extend `my_printf` with a `case 'x'` that prints an `unsigned int` in lowercase hexadecimal, without a prefix, as `printf` does. Say which type the case must pass to `va_arg`, describe how the digits are produced, and work out the output for the arguments 255 and 42.

> [!SOLUTION] Show solution
> 1. `%x` expects an `unsigned int`, and that type is not changed by the default argument promotions, so the case takes `va_arg(ap, unsigned int)`.
> 2. The digits come from the same loop as in `put_int`, with 16 in place of 10: the last digit is `u % 16`, then `u` becomes `u / 16`, until `u` is 0. Each remainder from 0 to 15 is turned into a character by indexing the string `"0123456789abcdef"`, and the collected digits are printed in reverse. No sign handling is needed.
> 3. For 255 the loop runs twice:
>
>    $$
>    \begin{aligned}
>    255 &= 15 \cdot 16 + 15\\
>    15 &= 0 \cdot 16 + 15
>    \end{aligned}
>    $$
>
>    Both remainders are 15, the digit `f`, so the output is `ff`.
> 4. For 42 the remainders are 10 and then 2:
>
>    $$
>    \begin{aligned}
>    42 &= 2 \cdot 16 + 10\\
>    2 &= 0 \cdot 16 + 2
>    \end{aligned}
>    $$
>
>    Printed in reverse they give `2a`, the same text that `printf("%x", 42)` produced in `formats.c`.

The default argument promotions that decided what `va_arg` may ask for are one part of C's conversion rules. [Conversions](/type-promotion-in-c) covers the rest: integer promotion, the usual arithmetic conversions, and casts.
