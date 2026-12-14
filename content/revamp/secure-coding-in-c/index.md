---
title: "Defensive C: Secure Coding and Common Mistakes"
slug: "secure-coding-in-c"
date: "2023-12-28T01:35:20.236Z"
updated: "2026-12-13"
description: "C checks almost nothing at run time, so array bounds, string sizes, integer ranges and format strings are the programmer's job. This chapter shows how each classic weakness corrupts memory, how to write code that avoids it, and which compiler options and tools catch what slips through."
tags: [c-programming, security, buffer-overflow, stack-canary, format-string, integer-overflow, input-validation, hardening, static-analysis]
series: "c-programming"
series_order: 36
teaches: [buffer-overflow, stack-smashing, bounds-checking, safe-string-handling, integer-overflow, format-string-vulnerability, input-validation, checking-return-values, secrets-handling, hardening-flags, fortify-source, relro-pie, static-analysis, common-c-mistakes]
mentions: [stack-frame, return-address, aslr, nx-stack, return-oriented-programming, gets-removed, fgets, strncpy, strncat, snprintf, strlcpy, annex-k, size-t, signed-overflow-ub, ckd-add, strtol, errno, atoi, toctou, constant-time-comparison, dead-store-elimination, explicit-bzero, memset-explicit, rand-srand, got, address-sanitizer, undefined-behavior-sanitizer, gcc-fanalyzer, clang-static-analyzer, cppcheck, least-privilege, typedef, const-qualified-pointers, variable-length-arrays]
prerequisites: [how-do-functions-work-in-c, string-functions-and-text-processing, dynamic-memory-in-c, type-promotion-in-c, what-is-the-c-library]
merged_from: [secure-coding-in-c, common-mistakes]
---

C checks almost nothing at run time. An array access does not compare the index with the length, `strcpy` does not know how large its destination is, and `printf` cannot tell how many arguments it was given. With friendly input these gaps cause the occasional crash; with hostile input they let an attacker rewrite memory, read secrets or run code of their choosing. This chapter takes the classic weaknesses in turn, with the code, compiler options and tools that stop each, and ends with a gallery of common mistakes.

**Prerequisites:** [Functions and the Call Stack](/how-do-functions-work-in-c), [The String and Character Libraries](/string-functions-and-text-processing), [Dynamic Memory](/dynamic-memory-in-c), [Conversions](/type-promotion-in-c) and [Libraries and Linking](/what-is-the-c-library).

## How a buffer overflow takes over a function {#buffer-overflow}

A buffer overflow is a write past the end of an array, the oldest widely exploited bug in C: the Morris worm of 1988 spread partly by overflowing a buffer that the fingerd network service filled with `gets`. In `greet` below, `strcpy` copies the argument into a 16-byte array until it has copied the terminator, however many bytes that takes.

```c title="overflow.c"
#include <stdio.h>
#include <string.h>

void greet(const char *name) {
    char buf[16];
    strcpy(buf, name);              /* no size check */
    printf("Hello, %s!\n", buf);
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s name\n", argv[0]);
        return 1;
    }
    greet(argv[1]);
    printf("greet returned normally\n");
    return 0;
}
```

<SeeLink src="verify/see/overflow.c" fault="write just past the end" label="Step through this in See" />

`./overflow Ada` prints `Hello, Ada!` and `greet returned normally`. For longer names, Figure 1 shows the frame of `greet` as gcc lays it out on x86-64 without optimisation, at friendly addresses: above `buf` and an unused gap come an 8-byte canary (next section), the saved frame pointer of `main`, and the return address, where execution continues in `main`.

![The frame of greet: buf at 1000 to 1015, unused 1016 to 1023, canary at 1024, saved frame pointer at 1032, return address at 1040](figures/stack-frame-overflow.svg)

*Figure 1. strcpy writes from buf toward higher addresses, where the canary and the return address are.*

The stack grows toward lower addresses, but `strcpy` writes toward higher ones. A name of $L$ characters makes it write $L + 1$ bytes, from 1000 up to $1000 + L$:

- With 15 characters, the 16 bytes fill 1000 to 1015 exactly.
- With 16 characters, the terminator lands on 1016: already undefined behaviour, but in unused space, so nothing visible happens.
- With 40 characters, the copy runs from 1000 to 1040, through the canary and the saved frame pointer, and the terminator lands on the first byte of the return address.

When `greet` returns, the processor loads the 8 bytes at 1040 and jumps there, so a name long enough to cover them decides where the program goes next. Early exploits put machine code in the buffer and jumped to it; modern ones chain short pieces of code already in the program and its libraries, called return-oriented programming (ROP).

> [!REALRUN] On a real machine
> `overflow.c` built with gcc on x86-64 Linux as `ov_O0` (no optimisation), `ov_nosp` (also `-fno-stack-protector`) and `ov_O2` (`-O2`), each given 40 `A` characters:
>
> ```text
> $ ./ov_O0 AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA
> *** stack smashing detected ***: terminated
> $ ./ov_nosp AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA
> $ ./ov_O2 AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA
> *** buffer overflow detected ***: terminated
> ```
>
> None reached `greet returned normally`. The first and third exited with status 134 ($128 + 6$, the abort signal): the canary stopped the first at the return, the checked `strcpy` of the [hardening section](#hardening-flags) the third during the copy. Without the protector the frame has no canary or gap, so the return address sits 24 bytes above `buf` and the `A`s filled all of it; the second build returned to `0x4141414141414141` and died with status 139 ($128 + 11$, a segmentation fault). Output went to a file, where `stdout` is [fully buffered](/inputouput-in-c#line-vs-full): the first two builds printed their `Hello` line into the buffer, and it was lost when they died without flushing it. The third stopped inside the copy and never printed one. In a terminal `stdout` is line buffered, so the first two show their `Hello` line before they die.

### The stack canary {#stack-canary}

On entry, a protected function stores a random value, chosen at program start, between its arrays and the saved registers, and checks it just before returning. A contiguous overflow from `buf` cannot reach the return address without changing this canary, so the check fails, `__stack_chk_fail` prints `stack smashing detected`, and the program aborts.

gcc offers three levels: `-fstack-protector` instruments functions that call `alloca` or have a `char` array of at least 8 bytes, `-fstack-protector-strong` adds any local array or address-taken local, and `-fstack-protector-all` instruments every function. The strong level is the usual choice, costing a load and a comparison per call.

The canary has limits. It notices damage only at the return, after a corrupted local pointer may already have been used. Overflowing `buf` into a neighbouring `int is_admin` changes the flag but not the canary. It misses heap overflows and writes that skip over it, such as `buf[i] = c` with an attacker's `i`. An attacker who can read the canary, say through the [format string bug](#format-string), can write it back unchanged.

**Question.** In Figure 1, a name of 24 characters makes `strcpy` write 25 bytes. Which bytes, and why did such a program still print `greet returned normally`?

> [!SOLUTION] Show solution
> 1. The copy writes $L + 1$ bytes starting at 1000, so the terminator lands at
>
>    $$
>    1000 + 24 = 1024
>    $$
>
> 2. Bytes 1000 to 1023 are `buf` and the gap; byte 1024 is the canary's first byte, its lowest-order byte on little-endian x86-64.
> 3. The GNU C library always makes that byte zero, so string functions stop at it and `%s` cannot print the canary. The terminator writes 0 over 0, the canary still matches, and the function returns. The overflow is still undefined behaviour; it simply left no trace.

> [!DEEPER] Going deeper: which functions get a canary
> Of four small test functions, `-fstack-protector` protected only the one with `char b[16]`; the strong level also protected those with `int a[2]` and `char b[4]` and one that passed `&x` to another function.

> [!DEEPER] Going deeper: NX, ASLR and return-oriented programming
> The operating system maps the stack without execute permission (NX, "no execute"), so code written into `buf` cannot run. Address space layout randomisation (ASLR), met in [Pointers in C](/an-introduction-to-pointers#printing-addresses), places the stack, heap, libraries and, for a position-independent executable, the program itself at random addresses on every run, so the attacker does not know which address to write. ROP sidesteps NX by reusing executable code but needs real addresses, so attackers first hunt for a leaked one. Neither NX nor ASLR removes the overflow; both make exploits harder. [Defences against stack smashing](/the-security-problem-and-program-threats#defenses) gives the operating system's view.

<Quiz id="q1" />

> [!SEE] Practice in See
> - [strcpy and a buffer too small](see:lesson/string-strcpy-overflow) shows the copy running off the array.
> - [Five letters in five boxes](see:example/bugs/char-array-no-room) leaves no room for the terminator.

## Bounds checking {#bounds-checking}

Every index from outside the program must be checked against the array's length before use; C does not, and an out-of-bounds access is undefined behaviour ([Arrays](/introduction-to-arrays#out-of-bounds)).

With `size_t` for index and length, one comparison suffices. A `get(a, n, i, out)` that starts with `if (i >= n) return -1;` rejects index 5 of a 5-element array, and also a mistaken negative index: converted to `size_t`, -1 becomes `SIZE_MAX`, which is not less than `n`. An `int` index needs `i >= 0 && i < n`, and comparing it with a `sizeof` length mixes signedness, which `-Wextra` reports.

Two mistakes defeat most hand-written checks:

- **Off by one.** Valid indices run from 0 to $n - 1$, so the test is `i < n`; the loop `for (i = 0; i <= n; i++)` writes one past the end.
- **A lost length.** An array passed to a function arrives as a pointer, and `sizeof` of the parameter is a pointer's size, so the length must travel as a separate argument, as in every safe string function below.

## Strings without overflow {#safe-strings}

Most overflows happen in string handling, where the user's input decides the length.

`gets(buf)` reads a line of any length, so no caller can make it safe; [C11 removed it](/string-functions-and-text-processing#gets-removed), and current gcc rejects it under `-std=c17`. Its replacement `fgets(buf, sizeof buf, stdin)` stores at most `sizeof buf - 1` characters plus a terminator and leaves the rest of a long line unread, so check whether the newline arrived ([Strings](/strings-in-c-are-special#fgets)).

`strcpy(dst, src)` is safe only after checking that `strlen(src)` is less than the size of `dst`. Its look-alike `strncpy` writes no terminator when the source is too long ([The String and Character Libraries](/string-functions-and-text-processing#copying)), so follow it with `dst[size - 1] = '\0'`.

`strncat(dst, src, n)` has the most misleading parameter: `n` caps the characters appended, and a terminator always follows them. For an array of `size` bytes already holding `strlen(dst)` characters, the bound is

$$
n = \text{size} - \text{strlen(dst)} - 1
$$

Passing `sizeof dst` is a common bug, which gcc reports when optimising. Plain `strcat` is fine when the result is known to fit: `"Hello, "` and `"World!"`, 7 and 6 characters, need 14 bytes with the terminator and fit in a 20-byte array.

When you cannot know whether the text fits, use [`snprintf`](/string-functions-and-text-processing#copying), whose return value tells you; `append` below wraps it and reports truncation.

```c title="append.c"
#include <stdio.h>
#include <string.h>

/* Appends src to the string in dst, an array of size bytes.
   Returns 0 on success and -1 if the result was cut short. */
int append(char *dst, size_t size, const char *src) {
    const char *end = memchr(dst, '\0', size);
    if (end == NULL) return -1;          /* dst holds no string */
    size_t used = (size_t)(end - dst);
    int n = snprintf(dst + used, size - used, "%s", src);
    if (n < 0 || (size_t)n >= size - used) return -1;
    return 0;
}

int main(void) {
    char big[20] = "Hello, ";
    char small[10] = "Hello, ";
    int r1 = append(big, sizeof big, "World!");
    int r2 = append(small, sizeof small, "World!");
    printf("big:   \"%s\" (%zu chars), result %d\n", big, strlen(big), r1);
    printf("small: \"%s\" (%zu chars), result %d\n", small, strlen(small), r2);
    return 0;
}
```

It prints `Hello, World!` for `big` with result 0 and `Hello, Wo` for `small` with result -1. `memchr` finds the terminator without reading past `size` bytes, which `strlen` could not promise if `dst` were corrupt.

**Question.** Follow `append(small, 10, "World!")`. What do `used`, `size - used` and `n` come out as, and why does the test use `>=` rather than `>`?

> [!SOLUTION] Show solution
> 1. `small` holds `"Hello, "`, so the terminator is at index 7 and `used` is 7. The room left, terminator included, is
>
>    $$
>    \text{size} - \text{used} = 10 - 7 = 3
>    $$
>
> 2. `snprintf` writes at most $3 - 1 = 2$ characters, `W` and `o`, then a terminator, and returns the full length the text would have had, so `n` is 6.
> 3. The text fits only if $n + 1 \le 3$, or $n < 3$, so truncation is $n \ge 3$, hence `>=`. With `>`, a source of exactly 3 characters would lose its last character unreported.

Truncation is safer than overflow but not harmless: a path `/home/ada/report.txt.bak` cut to `/home/ada/report.txt` makes the program overwrite the wrong file, so treat truncation as an error.

> [!DEEPER] Going deeper: strlcpy and Annex K
> BSD's `strlcpy(dst, src, size)` and `strlcat` always terminate and return the length they tried to create, so truncation shows as with `snprintf`; the GNU C library added them in version 2.38, and POSIX in its 2024 edition. The C standard's optional Annex K defines `strcpy_s` and relatives, but few libraries implement it, the GNU one not among them.

<Quiz id="q2" />

> [!SEE] Practice in See
> - [The strncpy NUL trap](see:example/strings/strncpy-trap) shows when the terminator is left out.
> - [strncpy that leaves no terminator](see:example/bugs/strncpy-no-terminator) prints what lies beyond the text.

## Integer overflow in sizes and checks {#integer-overflow}

Sizes are often computed from user-supplied numbers; if the arithmetic goes wrong, the program allocates or checks less than it uses, and a buffer overflow follows. Unsigned and signed arithmetic fail differently ([Conversions](/type-promotion-in-c#overflow)).

**Unsigned sizes wrap around.** `malloc(n * sizeof *p)` computes the product in `size_t`, which drops the high bits of a product too large. With a 32-bit `size_t`, a request for $n = 2^{30} + 1 = 1{,}073{,}741{,}825$ elements of 4 bytes becomes

$$
\begin{aligned}
n \cdot 4 &= 2^{32} + 4\\
&\equiv 4 \pmod{2^{32}}
\end{aligned}
$$

so `malloc` returns a 4-byte block, and the loop that fills $n$ elements writes far past it. Check before multiplying: if `n > SIZE_MAX / sizeof *p`, refuse the request. `calloc` does this itself ([Dynamic Memory](/dynamic-memory-in-c#calloc)).

**Signed overflow is undefined.** The compiler may assume it never happens, so a check phrased in terms of the overflowed result, like `naive_fits` below, can vanish.

```c title="intcheck.c"
#include <limits.h>
#include <stdint.h>
#include <stdio.h>

int naive_fits(int a) {              /* wrong: relies on overflow */
    return a + 100 > a;
}

int safe_fits(int a) {
    return a <= INT_MAX - 100;
}

int main(void) {
    printf("naive_fits(INT_MAX) = %d\n", naive_fits(INT_MAX));
    printf("safe_fits(INT_MAX)  = %d\n", safe_fits(INT_MAX));

    size_t n = SIZE_MAX / 4 + 2;     /* elements of 4 bytes each */
    size_t bytes = n * 4;            /* wraps around */
    printf("n = %zu\n", n);
    printf("n * 4 = %zu\n", bytes);
    printf("n > SIZE_MAX / 4 is %d\n", n > SIZE_MAX / 4);
    return 0;
}
```

<SeeLink src="verify/see/intcheck.c" label="Step through this in See" />

The program prints `naive_fits(INT_MAX) = 1` and `safe_fits(INT_MAX)  = 0`. The author of `naive_fits` expected `INT_MAX + 100` to wrap to a negative number, but gcc reasoned that $a + 100 > a$ holds whenever the sum is defined and folded the function to "return 1", even at `-O0`; the `-O2` code is just `mov eax, 1; ret`. `safe_fits` compares before adding: `a + b` overflows exactly when `a > INT_MAX - b` for positive `b`, or `a < INT_MIN - b` for negative `b`. With `-fsanitize=undefined`, the program reports the signed overflow in `naive_fits`.

The second half uses a 64-bit `size_t`: $n = 2^{62} + 1$ gives `n * 4 = 4`, and the check `n > SIZE_MAX / 4` prints 1, refusing the request. In See, a 32-bit machine, $n$ is $2^{30} + 1 = 1{,}073{,}741{,}825$ as in the example worked earlier, and the first line prints 0, because See carries out the wrapped addition instead of reasoning from the undefined behaviour.

The two traps meet when an `int` length reaches `memcpy` or `malloc`: converted to `size_t`, a length of -1 from a corrupt file header becomes `SIZE_MAX`. Validate lengths while they are signed, then keep sizes in `size_t`.

> [!DEEPER] Going deeper: checked arithmetic
> gcc and clang provide `__builtin_add_overflow(a, b, &r)`, with `_sub_` and `_mul_` siblings, which store the wrapped result in `r` and return true if the true result did not fit. C23 standardises them in `<stdckdint.h>` as `ckd_add(&r, a, b)`, `ckd_sub` and `ckd_mul`: `ckd_add(&r, INT_MAX, 100)` returned true with $r = -2147483549$, and `ckd_add(&r, 2000, 100)` false with $r = 2100$.

<Quiz id="q3" />

> [!SEE] Practice in See
> - [Signed integer overflow](see:lesson/signed-overflow) passes the largest `int`, beside an unsigned value that wraps by rule.
> - [Factorials that wrap around](see:example/bugs/factorial-overflow) goes wrong partway down a table.

## Format string vulnerabilities {#format-string}

`printf` learns the number and types of its arguments only from the conversions in its format string, so a user who supplies the format decides what `printf` reads. The program below prints its argument correctly and then with the bug.

```c title="fmt.c"
#include <stdio.h>

int main(int argc, char *argv[]) {
    if (argc < 2) return 1;
    printf("as data:   ");
    printf("%s", argv[1]);          /* correct */
    printf("\nas format: ");
    printf(argv[1]);                /* the bug */
    printf("\n");
    return 0;
}
```

For text such as `hello`, both lines match. For text containing `%`, each conversion makes `printf(argv[1])` fetch an argument from where the caller would have put one; nothing was put there, so it reads whatever that place holds (Figure 2).

![The three %p conversions in a user's format string each read an argument slot that the caller never filled](figures/format-string-slots.svg)

*Figure 2. printf(s) reads one argument per conversion in s, whether or not the caller passed one.*

What an attacker gains depends on the conversion:

- `%p` and `%x` print leftover values: stack addresses, pointers into the C library, the canary. Each leaked address undoes part of ASLR.
- `%s` prints the string at a leftover value, or crashes if it is not a valid address.
- `%n` stores the count of characters printed so far through the next argument, taken as an `int *`; a carefully built format makes this a write of a chosen value to a chosen address.

Honest input fails too: `100% sure` contains `% s`, a `%s` with a space flag, and printed `100` followed by stray bytes from memory.

The fix keeps the user's text out of the format: `printf("%s", s)`, or `fputs(s, stdout)`, which does no formatting, and likewise for `fprintf`, `snprintf` and every other function taking a format. gcc's `-Wformat-security`, part of `-Wformat=2` and on by default in some Linux distributions, flags the dangerous call.

> [!REALRUN] On a real machine
> `fmt.c` built with gcc on x86-64 Linux, without optimisation (`fmt_O0`) and with `-O2` (`fmt_O2`):
>
> ```text
> $ ./fmt_O0 '%p %p %p %p %p %p %p %p'
> as data:   %p %p %p %p %p %p %p %p
> as format: 0x7fff96f07381 (nil) (nil) 0x20 0x4 0x7fff96f07678 0x200000000 0x7fff96f075f0
> $ ./fmt_O2 '%n'
> *** %n in writable segments detected ***
> ```
>
> The first run printed eight values nobody passed, three of them stack addresses beginning `0x7fff`. At `-O2`, the checked `printf` of `_FORTIFY_SOURCE` refused `%n` in a writable format and aborted, which stops the write but not the leak.

> [!DEEPER] Going deeper: checking your own printf-like functions
> A logging function `void log_msg(const char *fmt, ...)` that hands its format to `vprintf` hides the same bug one level down. Declaring it with `__attribute__((format(printf, 1, 2)))` tells gcc and clang that argument 1 is the format and the variable arguments start at 2, so its calls are checked like `printf` calls.

<Quiz id="q4" />

## Validating input {#input-validation}

Arguments, environment variables, files, network messages and other programs' output are all under someone else's control. Validating input means checking, before use, its length, syntax, range and sense in context. Reject bad input instead of repairing it, since a repair is a second parser with its own bugs, and list what is allowed (an allowlist), because a list of what is forbidden is never complete.

`atoi("80x")` returns 80 without complaint, and `atoi` of an out-of-range number is undefined behaviour, so it is unfit for untrusted text. `strtol` tells a validator where the number ended, through its second argument, and sets `errno` to `ERANGE` when the value does not fit in a `long`; the [Caesar cipher](/files-as-databases-writing-and-reading-files#caesar) checked its shift this way.

```c title="port.c"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

/* Parses text as a port number from 1 to 65535. Returns 0 on success. */
int parse_port(const char *text, int *port) {
    char *end;
    errno = 0;
    long v = strtol(text, &end, 10);
    if (end == text) return -1;                  /* no digits at all */
    if (*end != '\0') return -1;                 /* junk after the number */
    if (errno == ERANGE || v < 1 || v > 65535) return -1;
    *port = (int)v;
    return 0;
}

int main(void) {
    const char *tests[] = {"8080", "", "80x", "-1", "65536", "99999999999999999999", " 443"};
    for (size_t i = 0; i < sizeof tests / sizeof tests[0]; i++) {
        int port;
        if (parse_port(tests[i], &port) == 0)
            printf("\"%s\" -> %d\n", tests[i], port);
        else
            printf("\"%s\" -> rejected\n", tests[i]);
    }
    return 0;
}
```

<SeeLink src="verify/see/port.c" label="Step through this in See" />

The program accepts `"8080"`, rejects the next five, and accepts `" 443"` as 443, because `strtol` skips leading white space; if spaces are forbidden, test the first character with `isdigit`. `*port` is written only on success. With `scanf`, the same discipline means checking its return value ([Talking to the Terminal](/basic-inputoutput-channels#scanf-return)).

**Question.** For each of `""`, `"80x"`, `"-1"`, `"65536"` and `"99999999999999999999"`, which test in `parse_port` rejects it?

> [!SOLUTION] Show solution
> 1. `""` has no digits, so `end` stays equal to `text`: the first test.
> 2. `"80x"` parses as 80, but `end` stops at the `x`: the second test.
> 3. `"-1"` parses completely as -1, less than 1: the range test.
> 4. `"65536"` parses completely, and $65536 > 65535$: the range test.
> 5. `"99999999999999999999"`, about $10^{20}$, exceeds the largest 64-bit `long`, about $9.2 \times 10^{18}$, so `strtol` returns `LONG_MAX` and sets `errno` to `ERANGE`: the third test, on both grounds. The `errno` test matters when the valid range reaches the limit of `long`, where a clamped `LONG_MAX` would look legitimate.

> [!DEEPER] Going deeper: checking, then using
> A check helps only if the thing checked is the thing used. Testing a file with `access(path, R_OK)` and then opening `path` leaves a gap in which another process can swap the file for a link, a race called time-of-check to time-of-use (TOCTOU). Open first, then check the open file through its descriptor; likewise, copy shared data into a local, validate the copy, and use only the copy.

<Quiz id="q5" />

## Checking return values {#return-values}

Most C library functions report failure through their return value, and nothing forces the caller to look:

| Function | Signals failure by | If ignored |
|---|---|---|
| `malloc`, `calloc` | returning `NULL` | null pointer dereference |
| `realloc` | returning `NULL`, old block kept | leak, if the result overwrote the pointer |
| `fopen` | returning `NULL`, setting `errno` | crash at the first read |
| `fgets` | returning `NULL` | buffer left with old contents |
| `scanf` | returning fewer items, or `EOF` | variables never set |
| `fread`, `fwrite` | returning fewer items | partial data treated as whole |
| `snprintf` | returning a negative value or one $\ge$ size | silent truncation |
| `fclose` | returning `EOF` | buffered data lost |

As the last row warns, output is [buffered](/inputouput-in-c#fflush), so `fprintf` usually just copies bytes into memory, and the real write may wait until `fclose`. Every write to Linux's `/dev/full` fails as if the disk were full; writing `hello\n` there, `fprintf` returned 6 and `fclose` returned `EOF` with `No space left on device`, so a program ignoring `fclose` would report success for data never written.

`errno` usually says why a call failed, and `perror` or `strerror(errno)` turns it into text. Tell the user "could not open configuration" and keep paths, internal state and addresses for the operator's log. On the error path, release what was acquired in reverse order, with the cleanup pattern of [Loops](/loops-in-c#goto-cleanup) and [Memory Bugs](/memory-leaks-can-leave-you-broke#error-paths).

> [!DEEPER] Going deeper: making the compiler insist
> gcc and clang warn when the result of a function marked `__attribute__((warn_unused_result))` is discarded, and the GNU C library marks `realloc` this way; C23 standardises `[[nodiscard]]`. A cast to `(void)` documents a deliberate discard.

## Keeping secrets {#secrets}

**Not in the source.** A string literal sits in the executable as plain bytes: `strings`, run on a compiled `strcmp(password, "mySecretPassword")`, prints `mySecretPassword`. Anyone with the binary or the repository has the secret, and changing it means rebuilding.

**Somewhere with access control.** Keep secrets in a file only the program's own account can read (permissions `0600`) or in the platform's secret store. Environment variables are a weaker middle ground: child processes inherit them, crash reports often include them, and other processes of the same user may be able to read them.

> [!DEEPER] Going deeper: where secrets leak
> Moving the literal into a local array does not hide it: gcc built the array with instructions, and `strings` still found the halves `mySecret` and `Password` in them. On Linux, any process of the same user can read another's environment from `/proc/<pid>/environ`.

**Store a hash, compare in constant time.** A server should keep only salted hashes made with a deliberately slow function such as bcrypt, scrypt or Argon2. `memcmp` and `strcmp` stop at the first differing byte, so their running time reveals how many leading bytes were right, and an attacker who can measure it guesses one byte at a time. A constant-time comparison examines every byte.

```c title="secret.c"
#include <stdio.h>

/* Compares n bytes; the time taken does not depend on where they differ. */
int ct_equal(const unsigned char *a, const unsigned char *b, size_t n) {
    unsigned char diff = 0;
    for (size_t i = 0; i < n; i++)
        diff |= a[i] ^ b[i];
    return diff == 0;
}

/* Overwrites n bytes with stores the compiler must keep. */
void wipe(void *p, size_t n) {
    volatile unsigned char *v = p;
    while (n--)
        *v++ = 0;
}

int main(void) {
    unsigned char expected[8] = {0x3a, 0x91, 0x07, 0xc4, 0x5e, 0x22, 0xd8, 0x6b};
    unsigned char received[8] = {0x3a, 0x91, 0x07, 0xc4, 0x5e, 0x22, 0xd8, 0x6c};
    printf("equal: %d\n", ct_equal(expected, received, sizeof expected));
    wipe(expected, sizeof expected);
    printf("expected[0] after wipe: %d\n", expected[0]);
    return 0;
}
```

It prints `equal: 0` and `expected[0] after wipe: 0`. The values differ only in the last byte, yet `ct_equal` takes the same eight steps as for a difference in the first, collecting differences with `|` and deciding at the end.

**Wipe it when done.** A secret left in memory can surface in a core dump, in swap or in a later read of uninitialised memory. A final `memset(key, 0, sizeof key)` may not survive optimisation: nothing reads the array again, so the stores are dead, and gcc at `-O2` deleted such a call in a small test. `wipe` writes through a pointer to `volatile` bytes, which tells the compiler that every store is observable, so it must perform each one, even at `-O2`; [volatile](/profiling-for-performance-tuning-in-c#volatile) is covered in full in the next chapter. Library alternatives are `explicit_bzero` (GNU C library and BSDs) and C23's `memset_explicit`.

Finally, do not print or log secrets, even in error messages, and do not use `rand` for anything an attacker must not predict: it is a simple formula that, without `srand`, repeats the same sequence every run, as if `srand(1)` had been called. Take keys and tokens from the operating system's random source, such as `getrandom` on Linux, or a cryptographic library.

<Quiz id="q6" />

## Hardening flags {#hardening-flags}

Hardening options make the bugs that remain harder to exploit. Figure 3 places each against the attack step it blocks.

![Three attack steps, write past a buffer, overwrite a return address or GOT entry, jump to chosen code, each with its defences](figures/attack-and-defences.svg)

*Figure 3. Careful code stops the first step; compiler, linker and operating-system defences stand in front of the later ones.*

A typical hardened build:

```bash
gcc -std=c17 -Wall -Wextra -Wformat=2 -O2 -D_FORTIFY_SOURCE=3 \
    -fstack-protector-strong -fstack-clash-protection \
    -fPIE -pie -Wl,-z,relro,-z,now -o overflow overflow.c
```

| Option | Effect |
|---|---|
| `-Wall -Wextra -Wformat=2` | warnings, including `-Wformat-security` |
| `-D_FORTIFY_SOURCE=3` with `-O1` or higher | checked versions of `strcpy`, `memcpy`, `sprintf` and others |
| `-fstack-protector-strong` | canaries in functions that have arrays or address-taken locals |
| `-fstack-clash-protection` | touches each page of a large stack allocation, so it cannot jump the guard page |
| `-fPIE -pie` | position-independent executable, so ASLR moves the program's own code |
| `-Wl,-z,relro,-z,now` | full RELRO: library addresses resolved at start-up, then made read-only |

**`_FORTIFY_SOURCE`.** Where the compiler knows a destination's size, the headers substitute a checked call: at `-O2`, `strcpy(buf, name)` became `__strcpy_chk`, which also receives the 16-byte size of `buf` and aborted with `buffer overflow detected` before the return address was touched. The sizes come from the optimiser, so the macro needs `-O1` or higher; the unoptimised build had no checked calls. Level 2 uses sizes known at compile time; level 3 adds sizes known only at run time, such as a `malloc` block's.

**PIE.** ASLR can move a program's own code only if it runs at any address: `-fPIE` makes the compiler generate such code and `-pie` makes the linker build a position-independent executable; both are needed.

**RELRO.** Calls into shared libraries go through the global offset table (GOT), filled in by the dynamic loader ([Libraries and Linking](/what-is-the-c-library#shared-objects)); overwrite the `printf` entry of a writable GOT, and the next `printf` call goes where the attacker wants. `-z relro` makes part of the data read-only after relocation (partial RELRO); `-z now` also resolves every library function at start-up, so the whole table becomes read-only (full RELRO). The same protection covers a `const` table of function pointers, such as a [dispatch table](/function-pointers-are-easy#dispatch-table), once the loader has filled it in. ROP, which goes through the stack, is a separate problem.

Some systems enable most of this by default: Ubuntu's gcc builds position-independent executables with full RELRO and strong canaries, and adds `_FORTIFY_SOURCE=3` when optimising, which is why `overflow.c` had a canary without any options. Spell the options out anyway so every build is hardened.

> [!DEEPER] Going deeper: NX, readelf and control-flow protection
> The linker marks the stack non-executable (NX) by default: `readelf -l` shows `RW` on the `GNU_STACK` header, and linking with `-z execstack`, almost never wanted, changed it to `RWE`. `readelf -h` shows PIE: with `-fPIE` alone where the default is a fixed-address executable (simulated with `-no-pie`), the program stayed an `EXEC` file; with `-pie` it became `DYN`.
>
> On x86-64, `-fcf-protection` marks the valid targets of indirect jumps and calls and supports a shadow stack, a processor-kept copy of return addresses; where enforced, a corrupted return address or a jump into the middle of a function stops the program. Sanitizers are not hardening: AddressSanitizer typically halves speed, uses several times the memory and changes the layout, so it belongs in test builds.

<Quiz id="q7" />

## Static analysis, sanitizers and review {#static-analysis}

Static analysis examines source code without running it: an analyser follows paths through each function, tracks what each variable may hold, and reports paths that go wrong, such as following a null pointer or never freeing a block. gcc has one built in (`-fanalyzer`); the Clang Static Analyzer runs with `clang --analyze` or `scan-build`; cppcheck and clang-tidy are free stand-alone tools.

Tools differ. Take a `main` that declares `int x;` and `int *y = NULL;`, then prints `*y` and then `x`. gcc's `-Wall` reports `x` used uninitialised, and `-fanalyzer` adds the null dereference, labelled CWE-476. `clang --analyze` reports only the null dereference, because an analyser stops following a path where the program would crash, and the read of `x` comes later.

Analysers have false positives, warnings about impossible paths, and false negatives, missed bugs, so a clean report raises confidence without proving correctness. Dynamic tools watch a real run instead: built with `-fsanitize=address`, `overflow.c` given 40 `A` characters stops with `AddressSanitizer: stack-buffer-overflow` and a `WRITE of size 41` in `strcpy`, called from `greet` at line 6. [Debugging with gdb](/simple-debugging-with-gdb#sanitizers) introduces the sanitizers, and [Memory Bugs](/memory-leaks-can-leave-you-broke#tools) compares them with Valgrind.

Tools work best inside a process: review code against a checklist built from this chapter; run each program under its own account with the least privilege it needs, acquiring any privileged resource, such as a protected port, before dropping its rights; and use established TLS and cryptography libraries instead of home-made ones.

> [!DEEPER] Going deeper: a second analyser test
> In a second test, a function copied a string into `malloc(strlen(s) + 1)` without a `NULL` check and `main` never freed the result; gcc's analyser reported the possibly null pointer, the Clang analyser the leak.

## A gallery of common mistakes {#mistake-gallery}

Each of the five definitions above `main` below hides a classic memory, string or pointer mistake, though the program compiles and runs; gcc warns about three with `-Wall -Wextra` and a fourth at `-O2`. Find all five first.

```c title="gallery.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

size_t count(int arr[]) { return sizeof arr / sizeof arr[0]; }

int same(const char *a, const char *b) { return a == b; }

char *copy(const char *s) {
    char *p = malloc(strlen(s));
    strcpy(p, s);
    return p;
}

int *counter(void) { int n = 0; n++; return &n; }

char code[4] = "ABCD";

int main(void) {
    int a[10] = {0};
    char s[] = "yes", t[] = "yes";
    printf("count(a) = %zu\n", count(a));
    printf("same(s, t) = %d\n", same(s, t));
    return 0;
}
```

It prints `count(a) = 2` and `same(s, t) = 0`, although `a` has 10 elements and the strings are equal.

**Question.** Name the mistake in each of `count`, `same`, `copy`, `counter` and `code`, and give the fix.

> [!SOLUTION] Show solution
> 1. `count`: `int arr[]` is really `int *arr`, so `sizeof arr` is 8, the size of a pointer, and the result is $8 / 4 = 2$ (`-Wsizeof-array-argument`). Fix: pass `sizeof a / sizeof a[0]`, computed where the array is declared, as a `size_t`.
> 2. `same`: `a == b` compares addresses; `s` and `t` are different arrays, so the result is 0 although the text is equal. Fix: `return strcmp(a, b) == 0;`.
> 3. `copy`: `malloc(strlen(s))` has no room for the terminator, so `strcpy` writes one byte past the block (`-Wstringop-overflow` at `-O2`), and the result of `malloc` is used unchecked. Fix: allocate `strlen(s) + 1` bytes and return `NULL` if `malloc` fails.
> 4. `counter`: it returns the address of `n`, whose lifetime ends with the call, leaving a dangling pointer (`-Wreturn-local-addr`). Fix: return the value, or make `n` `static` if it must persist.
> 5. `code`: `"ABCD"` needs 5 bytes with its terminator. C accepts the initialiser and drops the terminator, so `code` is not a string and `strlen(code)` reads past it; C++ rejects the line, and current gcc warns with `-Wunterminated-string-initialization`. Fix: `char code[5] = "ABCD";` or `char code[] = "ABCD";`.

More mistakes from the same families:

| Fragment | What actually happens | Fix |
|---|---|---|
| `int *p = malloc(sizeof *p); *p = 5;` | follows `NULL` if allocation fails | test `p == NULL` first |
| `int x; printf("%d", x);` | undefined: `x` has no value | initialise every local |
| `typedef int *IntPtr;` `IntPtr p = &x, q;` | `q` is also an `int *` | one declaration per line |
| `const int a = 10;` `int *const p = &a;` | discards `const`; writing `*p` is undefined | `const int *p = &a;` |
| `int f(void) { }` | warning; undefined only if the caller uses the result | return a value on every path |
| `printf("%d", sizeof x);` | `size_t` passed for `%d` | `%zu` |
| `int n = 5; int v[n];` `sizeof v` | 20, computed at run time | correct as written |

Operator and control-flow mistakes live with their features: `=` against `==` in [Making Decisions](/if-you-are-bored-with-if-then-else-just-switch#assignment-in-condition), a missing `break` in [Fall-through and break](/if-you-are-bored-with-if-then-else-just-switch#fall-through), precedence in [Who Wins?](/who-wins#precedence-traps), floating-point comparison in [Floating-Point Numbers](/know-your-floats-better#comparing), mismatched conversions in [Talking to the Terminal](/basic-inputoutput-channels#format-mismatch), and integer division by zero, which is undefined, in [Arithmetic and Assignment](/what-handles-operations-in-c#int-min-overflow).

<Quiz id="q8" />

## Exercise: review a login routine {#exercise}

A colleague's login function declares `char pw[16]`, reads the password with `gets(pw)`, and compares it with `strcmp(pw, "admin123")`. On a mismatch it calls `printf(pw)` and then `printf(" is wrong\n")`. The program is built with `gcc -O0 login.c`. List every weakness and its fix.

> [!SOLUTION] Show solution
> 1. `gets` cannot limit the input, so a password longer than 15 characters overflows `pw`, and current gcc rejects the call. Use `fgets(pw, sizeof pw, stdin)`, strip the newline, and reject input that did not fit.
> 2. `"admin123"` sits in the executable for `strings` to find. Store a salted hash from a slow password-hashing function in a file only the service account can read.
> 3. The timing of `strcmp` leaks how much of a guess was right. Compare hashes with a constant-time function such as `ct_equal`.
> 4. `printf(pw)` makes the input a format string (`%p` leaks, `%n` writes). Use `printf("%s", pw)`, or better, do not echo a rejected password, often close to the real one.
> 5. The password stays in `pw`; clear it with `wipe`, `explicit_bzero` or `memset_explicit`, since a plain `memset` may be optimised away.
> 6. At `-O0`, `_FORTIFY_SOURCE` does nothing, and no other hardening is explicit. Use the hardened command line above, and test with `-fsanitize=address,undefined` before release.
