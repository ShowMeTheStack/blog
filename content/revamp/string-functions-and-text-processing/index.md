---
title: "The String and Character Libraries: string.h, ctype.h, and Tokenizing"
slug: "string-functions-and-text-processing"
date: "2023-12-24T08:31:25.038Z"
updated: "2026-12-13"
description: "How the functions in string.h and ctype.h work, what each one assumes about its buffers, and how to write the classic string interview problems correctly. Covers copying, appending, comparing, searching, tokenizing with strtok, snprintf, and character classification."
tags: [c-programming, strings, string-h, ctype-h, strtok, snprintf, buffer-overflow, interview-questions]
series: "c-programming"
series_order: 27
teaches: [strlen, strcpy-strncpy, strcat-strncat, strcmp-strncmp, strchr-strstr, strtok, snprintf, ctype-functions, unsigned-char-for-ctype, implementing-string-functions, gets-removed, string-compression, run-length-encoding]
mentions: [size-t, ptrdiff-t, strrchr, strspn-strcspn, strtok-r, strlcpy, strdup, memcpy, memmove, memset, getchar, putchar, puts, fgets, eof, locale, addresssanitizer, stack-protector, buffer-overflow, utf-8, strcasecmp, qsort]
prerequisites: [strings-in-c-are-special, an-introduction-to-pointers, pointer-arithmetic-and-arrays, basic-inputoutput-channels]
merged_from: [string-and-character-library-functions, split-a-string-by-a-delimiter, basic-string-programming-questions]
---

A C string is an array of `char` that ends with the null character `'\0'`, as [the previous chapter](/strings-in-c-are-special#null-terminated) defined it. The library functions in `<string.h>` all rely on that one convention: they find the end of a string by scanning for the terminator, and none of them knows how big your buffer is. Used with that in mind, they are short, fast and reliable. Used without it, they are the most common source of buffer overflows in C programs.

This chapter goes through the everyday functions and what each one assumes, writes the important ones by hand as interviewers ask, adds the `<ctype.h>` functions that classify single characters, and then solves the classic string problems: palindromes, splitting, run-length compression and duplicate removal.

**Prerequisites:** [Strings: Character Arrays, Literals, and the Null Terminator](/strings-in-c-are-special) for the null terminator, string literals and reading a line with `fgets`; [Pointers in C](/an-introduction-to-pointers) and [Pointer Arithmetic, Arrays and Two-Dimensional Arrays](/pointer-arithmetic-and-arrays) for walking a `char *` and subtracting pointers; [Talking to the Terminal](/basic-inputoutput-channels) for `printf` conversions such as `%zu`.

## Length: strlen and the scan for the terminator {#strlen}

Nearly every string function has to find where the string ends, and `strlen` is that search on its own. Knowing exactly what it counts, and what it costs, prevents a whole family of off-by-one bugs.

`strlen(s)` starts at the address in `s` and counts bytes until it reaches the first `'\0'`. The terminator itself is not counted. The result has type `size_t`, the unsigned type that `sizeof` also produces, so it is printed with `%zu`. Because `strlen` only scans, it needs a terminated string: given a `char` array without a `'\0'` inside it, it keeps reading past the end of the array, which is undefined behaviour.

The `sizeof` operator answers a different question. It gives the size of an object, decided when the program is compiled, and it knows nothing about where a terminator sits. The program below compares the two and includes a hand-written `my_strlen`, which walks a pointer to the terminator and subtracts.

```c title="lengths.c"
#include <stdio.h>
#include <string.h>

size_t my_strlen(const char *s) {
    const char *p = s;
    while (*p != '\0')
        p++;
    return (size_t)(p - s);
}

int main(void) {
    char word[20] = "hello";
    const char *lit = "hello";

    printf("strlen(word)    = %zu\n", strlen(word));
    printf("my_strlen(word) = %zu\n", my_strlen(word));
    printf("sizeof word     = %zu\n", sizeof word);
    printf("sizeof lit      = %zu\n", sizeof lit);
    printf("sizeof \"hello\"  = %zu\n", sizeof "hello");
    printf("strlen(\"\")      = %zu\n", strlen(""));
    return 0;
}
```

<SeeLink src="verify/see/lengths.c" label="Step through this in See" />

Both length functions give 5 for `word`. `sizeof word` is 20, the size of the whole array, of which the last 14 bytes are zero. `sizeof lit` is 8, the size of a pointer on a 64-bit machine, because `lit` is a pointer and not an array ([Array or pointer](/strings-in-c-are-special#array-vs-pointer)). In See, a 32-bit machine, it prints 4. `sizeof "hello"` is 6: a string literal is an array that includes its terminator. The empty string `""` has length 0 and still occupies one byte.

If `word` sits at address 1000, `p` in `my_strlen` stops at 1005, where `word[5]` holds `'\0'`, and $1005 - 1000 = 5$.

Each call to `strlen` is a fresh scan costing time proportional to the length, which is why a loop condition that calls `strlen` does quadratic work, as [Passing strings to functions](/strings-in-c-are-special#passing-strings) showed. Compute the length once before the loop. The exercise in [Characters that look like zero](/strings-in-c-are-special#zero-lookalikes) works through `sizeof` and the length for an array larger than its string.

> [!DEEPER] Going deeper: lengths in bytes and in size_t
> - `strlen` counts bytes, and a letter can take several of them ([Going deeper](/strings-in-c-are-special#zero-lookalikes) in the previous chapter). In UTF-8 the letter é takes two bytes, so `strlen("café")` is 5.
> - Because `size_t` is unsigned, subtracting two lengths never gives a negative number. `strlen("ab") - strlen("abc")` wraps around to the largest `size_t` value instead of giving -1, so a test such as `if (strlen(a) - strlen(b) > 0)` is true whenever the lengths differ. Compare the lengths with `<` or `>` instead. [Conversions](/type-promotion-in-c#overflow) explains unsigned wraparound.

<Quiz id="q1" />

> [!SEE] Practice in See
> - [strlen walks to the NUL](see:lesson/string-strlen) steps a pointer to the terminator.
> - [Three ways to write strlen](see:example/strings/my-strlen) compares an index loop with a pointer loop.

## Copying: strcpy, strncpy, and snprintf {#copying}

Copying a string into an array is the operation where buffer overflows usually start, because the destination's size is something the caller knows and the copying function does not.

`strcpy(dst, src)` copies the bytes of `src`, terminator included, to `dst`, and returns `dst`. It has no size parameter. The caller must guarantee that `dst` has room for `strlen(src) + 1` bytes; if it does not, `strcpy` writes past the end of the array. The two strings must not overlap either, or the behaviour is undefined.

`strncpy(dst, src, n)` looks like the bounded version, but it was designed for a different job: filling fixed-width fields, such as the 14-byte file names in early Unix directories, which did not need a terminator. It always writes exactly `n` bytes. If `src` is shorter than `n`, it pads the rest with `'\0'`; if `src` has `n` or more characters, it copies `n` of them and writes no terminator at all.

`snprintf(dst, size, "%s", src)`, the `printf` you know writing into an array, is the dependable way to copy with a limit. When `size` is greater than 0, it writes at most `size - 1` characters and always ends them with `'\0'`. Its return value is the number of characters it would have written with unlimited room, excluding the terminator. A return value of `size` or more therefore means the text was cut short.

![Two rows of eight bytes: strncpy leaves Programm with no terminator, snprintf leaves Program and a terminator](figures/strncpy-vs-snprintf.svg)

*Figure 1. Copying "Programming" into 8 bytes: strncpy leaves no terminator, snprintf truncates and terminates.*

The program below copies a long and a short source with both functions. It first fills each buffer with `'#'` using `memset` from `<string.h>`, which sets every byte of a region to one value, so that you can see exactly which bytes each function wrote.

```c title="copy.c"
#include <stdio.h>
#include <string.h>

static void show(const char *label, const char *buf) {
    printf("%-10s", label);
    for (int i = 0; i < 8; i++)
        printf(" %c%c", buf[i] ? ' ' : '\\', buf[i] ? buf[i] : '0');
    printf("\n");
}

void copy_demo(const char *src) {
    char a[8], b[8];
    memset(a, '#', sizeof a);              /* mark every byte */
    memset(b, '#', sizeof b);
    strncpy(a, src, sizeof a);
    int need = snprintf(b, sizeof b, "%s", src);
    show("strncpy:", a);
    show("snprintf:", b);
    printf("snprintf returned %d, truncated: %s\n", need,
           (size_t)need >= sizeof b ? "yes" : "no");
}

int main(void) {
    copy_demo("Programming");
    copy_demo("Hi");
    return 0;
}
```

For `"Programming"` the output is Figure 1, and `strlen(a)` would read past the unterminated array. For `"Hi"`, `strncpy` wrote `H`, `i` and six null bytes, while `snprintf` wrote `H`, `i` and one terminator and returned 2; with a large buffer, that padding is wasted work on every call.

With optimisation on, gcc warns that this `strncpy` bound equals the destination size, the case that leaves no terminator; if you must use `strncpy`, pass `sizeof d - 1` and then set `d[sizeof d - 1] = '\0'`. That works only for an array `d`, since for a `char *` parameter `sizeof d` is the size of a pointer, which is why functions that fill a caller's buffer take its size as a separate parameter.

**Question.** A function receives `char *dst` and `size_t size`, the size of the caller's buffer, and must copy `src` into it, report whether the copy was complete, and never overflow, the contract of `copy_bounded` in [the previous chapter](/strings-in-c-are-special#buffer-size). Write the body using `snprintf`.

> [!SOLUTION] Show solution
> 1. `snprintf` writes at most `size - 1` characters plus the terminator, so one call does the copy safely: `int n = snprintf(dst, size, "%s", src);`.
> 2. A negative `n` signals an encoding error. Otherwise `n` is the full length of `src`, and the copy was complete exactly when the text and its terminator fit:
>
>    $$
>    n + 1 \le \text{size} \iff n < \text{size}
>    $$
>
> 3. So the function returns `n >= 0 && (size_t)n < size`. The cast avoids comparing a signed `int` with an unsigned `size_t`, which `-Wextra` would warn about.

> [!DEEPER] Going deeper: other copying functions
> - When the length is already known, `memcpy(dst, src, len + 1)` copies the bytes and the terminator without scanning again. If the regions may overlap, as when shifting text left inside one buffer, use `memmove`; `strcpy` and `memcpy` are undefined on overlap.
> - `strlcpy` and `strlcat`, from BSD, take the full buffer size, always terminate, and return the length they tried to create. They are now in POSIX and in recent versions of the GNU C library, but not in ISO C.
> - C11's optional Annex K defines `strcpy_s` and `strcat_s`; few C libraries, and not the GNU C library, implement it.
> - C23 adds `strdup` and `strndup` to the standard library. They allocate a new copy on the heap, which the caller must free; [Dynamic Memory](/dynamic-memory-in-c#ownership) covers that.
> - `snprintf(NULL, 0, "%s", src)` writes nothing and returns the length that would be needed, a common way to size a buffer before allocating it.

<Quiz id="q2" />

## Appending: strcat and strncat {#appending}

Building a message out of pieces means appending one string to another, and the destination must have room for both.

`strcat(dst, src)` first scans `dst` for its terminator, then copies `src`, terminator included, starting at that position. The destination therefore needs `strlen(dst) + strlen(src) + 1` bytes. The classic mistake is to append to an array that was sized by its initialiser. In `char str1[] = "Hello, ";` the array has exactly 8 bytes, 7 characters and the terminator, so it has no room for anything more.

![An 8-byte array holding Hello, and the 14 bytes that strcat writes, six of them past the end](figures/strcat-overflow.svg)

*Figure 2. Appending "World!" to an 8-byte array writes 6 bytes past its end.*

Nothing in C stops the six-byte overrun, and the program may even print the expected text.

> [!REALRUN] On a real machine
> This bug, compiled with gcc on x86-64 Linux. A normal build is stopped by the stack protector, which Ubuntu enables by default and which notices the overwritten bytes after the local arrays:
>
> ```text
> $ ./strcat_overflow
> *** stack smashing detected ***: terminated
> ```
>
> With AddressSanitizer (`-fsanitize=address`) it stops at the faulty call (excerpt):
>
> ```text
> ==2==ERROR: AddressSanitizer: stack-buffer-overflow on address 0x7bc1e3df0048 ...
> WRITE of size 7 at 0x7bc1e3df0048 thread T0
> ...
>     [64, 72) 'str1' (line 6) <== Memory access at offset 72 overflows this variable
> ```
>
> The write of size 7 is `"World!"` and its terminator; `str1` occupies offsets 64 to 71, so offset 72 is the first byte past it. Neither check is part of C; [Sanitizers](/simple-debugging-with-gdb#sanitizers) shows how to use them routinely.

`strncat(dst, src, n)` appends at most `n` characters of `src` and then always writes a terminator, so it can write `n + 1` bytes. Unlike `strncpy`, it never pads. The common mistake is to pass the size of the whole buffer as `n`. The correct bound is the free space minus one byte for the terminator: `sizeof dst - strlen(dst) - 1`.

```c title="append.c"
#include <stdio.h>
#include <string.h>

int main(void) {
    char greet[16] = "Hello, ";          /* 7 characters, room for 15 */
    const char *name = "World!";

    strncat(greet, name, sizeof greet - strlen(greet) - 1);
    printf("\"%s\" (%zu chars)\n", greet, strlen(greet));

    strncat(greet, " How are you?", sizeof greet - strlen(greet) - 1);
    printf("\"%s\" (%zu chars)\n", greet, strlen(greet));

    char msg[16];
    int n = snprintf(msg, sizeof msg, "%s scored %d", "Asha", 95);
    printf("\"%s\" (snprintf returned %d)\n", msg, n);
    return 0;
}
```

The program prints `"Hello, World!" (13 chars)`, then `"Hello, World! H" (15 chars)`, then `"Asha scored 95" (snprintf returned 14)`. The second `strncat` had room for only 2 more characters and cut the text silently, with no sign of truncation. The last call shows the other strength of `snprintf`: it builds a string from mixed pieces, numbers included, in one bounded step.

**Interview question.** A loop builds a report by calling `strcat(buf, piece)` 1000 times, each piece 10 characters long, into a buffer large enough for all of them. Why is it slow, and how do you fix it?

> [!SOLUTION] Show solution
> 1. Each `strcat` first scans `buf` from the start to find its terminator. Before the $i$-th call, `buf` holds $(i-1)$ pieces of length $m = 10$.
> 2. Over $k = 1000$ calls the scans read
>
>    $$
>    \begin{aligned}
>    \sum_{i=1}^{k} (i-1)\,m &= m\,\frac{k(k-1)}{2}\\
>    &= 10 \cdot \frac{1000 \cdot 999}{2}\\
>    &= 4\,995\,000
>    \end{aligned}
>    $$
>
>    bytes, to produce a result of only 10 000 bytes. The work grows with the square of the number of pieces.
> 3. Keep the current length in a variable `len` and write each piece at `buf + len`, for example with `snprintf` called with destination `buf + len`, size `size - len` and format `"%s"`, adding the return value to `len` (after checking it for truncation). Each byte is then written once and never rescanned.

<Quiz id="q3" />

## Comparing: strcmp and strncmp {#comparing}

Programs compare strings to check passwords and commands, to sort names and to look up keys. The operator `==` cannot do this, because applied to two `char *` values it compares addresses, as [string interning](/strings-in-c-are-special#interning) showed.

`strcmp(a, b)` walks both strings together and stops at the first position where they differ or where both end. It returns 0 if the strings are equal, a negative value if `a` sorts first and a positive value if `b` sorts first. The C standard says the bytes are compared as `unsigned char` values, so a byte such as 233 counts as larger than any ASCII character. A string that is a prefix of another sorts first, because its terminator, 0, is smaller than any character.

![apple and apricot side by side, equal at indexes 0 and 1 and different at index 2](figures/strcmp-walk.svg)

*Figure 3. strcmp stops at index 2, where 'p' (112) is less than 'r' (114).*

```c title="compare.c"
#include <stdio.h>
#include <string.h>

static void cmp(const char *x, const char *y, const char *label) {
    int r = strcmp(x, y);
    printf("%-16s %s\n", label, r < 0 ? "< 0" : r > 0 ? "> 0" : "== 0");
}

int main(void) {
    char a[] = "apple", b[] = "apple";
    const char *p = a, *q = b;

    printf("p == q: %d\n", p == q);
    cmp(p, q, "apple, apple");
    cmp("apple", "apricot", "apple, apricot");
    cmp("abc", "abcd", "abc, abcd");
    cmp("Zebra", "apple", "Zebra, apple");
    cmp("\xe9", "e", "byte 233, 'e'");
    printf("strncmp(\"apricot\", \"apr\", 3) == 0: %d\n",
           strncmp("apricot", "apr", 3) == 0);
    return 0;
}
```

The program prints `p == q: 0`, then `== 0`, `< 0`, `< 0`, `< 0`, `> 0`, and 1 for the `strncmp` test. The arrays hold the same text at two addresses, so `p == q` is 0 while `strcmp` reports them equal; `a == b` on the arrays themselves draws a `-Wall` warning. `"Zebra"` sorts first because uppercase ASCII codes (65 to 90) are all smaller than lowercase ones (97 to 122), so `strcmp` order is not dictionary order. The byte 233 sorts after `'e'` (101) because it is compared as unsigned.

`strncmp(a, b, n)` compares at most `n` characters. Its typical use is a prefix test: `strncmp(s, "apr", 3) == 0` asks whether `s` starts with `"apr"`, and `strncmp(s, prefix, strlen(prefix)) == 0` works for any prefix.

Test the result of either function only against 0. The standard promises the sign and nothing else, so `if (strcmp(a, b) == -1)` is a bug; the [run later in this chapter](#ctype-functions) shows one comparison returning -1 in one place and -2 in another. For case-insensitive comparison, POSIX offers `strcasecmp` in `<strings.h>`, outside ISO C; a portable version compares `tolower` of each character ([below](#ctype-functions)). `strcmp` is also the usual basis of a `qsort` comparison function, which [Sorting with qsort](/function-pointers-are-easy#qsort) covers.

<Quiz id="q4" />

## Searching: strchr, strrchr, strstr, strspn and strcspn {#searching}

Parsing text is mostly finding things: the `=` in `key=value`, the last `/` in a path, a keyword in a line.

`strchr(s, c)` returns a pointer to the first occurrence of the character `c` in `s`, and `strrchr(s, c)` a pointer to the last; both return `NULL` if `c` does not occur. The terminator counts as part of the string, so `strchr(s, '\0')` returns a pointer to the end. `strstr(hay, needle)` returns a pointer to the first occurrence of the whole string `needle`, or `NULL`; an empty needle matches at the start. To turn a returned pointer into an index, subtract the start of the string. The result of subtracting two pointers has type `ptrdiff_t`, a signed type printed with `%td`.

Two more functions measure spans. `strspn(s, set)` gives the length of the initial part of `s` made only of characters in `set`, and `strcspn(s, set)` the length of the initial part containing none of them. The idiom for removing the newline that `fgets` keeps, from [fgets and the trailing newline](/strings-in-c-are-special#fgets), uses the second.

```c title="search.c"
#include <stdio.h>
#include <string.h>

int main(void) {
    const char *s = "Hello, World!";
    const char *p = strchr(s, 'o');
    const char *q = strrchr(s, 'o');
    const char *r = strstr(s, "World");

    printf("first 'o' at index %td\n", p - s);
    printf("last 'o' at index %td\n", q - s);
    printf("\"World\" at index %td\n", r - s);
    printf("'z': %s\n", strchr(s, 'z') == NULL ? "NULL" : "found");
    printf("'\\0' at index %td\n", strchr(s, '\0') - s);
    printf("\"\" at index %td\n", strstr(s, "") - s);
    printf("strspn(s, \"Hel\")  = %zu\n", strspn(s, "Hel"));
    printf("strcspn(s, \", \") = %zu\n", strcspn(s, ", "));
    return 0;
}
```

In `"Hello, World!"` the first `'o'` is at index 4, the last at 8, and `"World"` starts at 7. There is no `'z'`, so that line prints `NULL`. The terminator is at index 13, the length of the string, and the empty needle matches at index 0. `strspn` gives 4, since `H`, `e`, `l`, `l` all belong to the set `"Hel"` and `o` does not, and `strcspn` gives 5, the position of the comma. The subtractions are safe only because each search succeeds; in real code, test for `NULL` first.

**Question.** Using `strrchr`, write an expression that points to the extension of a file name such as `"notes.txt"`. What must the code check, and what does it give for `"Makefile"` and for `".bashrc"`?

> [!SOLUTION] Show solution
> 1. The extension starts after the last dot, so call `const char *dot = strrchr(name, '.');`. For `"notes.txt"` the dot is at index 5, so the extension starts at
>
>    $$
>    5 + 1 = 6
>    $$
>
>    and `dot + 1` points to `"txt"`.
> 2. `"Makefile"` has no dot, so `strrchr` returns `NULL`, and `dot + 1` would be undefined behaviour. The code must test `dot != NULL` first and treat the name as having no extension.
> 3. For `".bashrc"` the last dot is at index 0, so the expression gives `"bashrc"`. Whether a leading dot starts an extension is a convention of the program, so a careful version also checks `dot != name`.

> [!DEEPER] Going deeper: search complexity and const
> - A simple `strstr` compares the needle at every starting position, which in the worst case costs about $n \cdot m$ character comparisons for a text of length $n$ and a needle of length $m$. The GNU C library uses the Two-Way algorithm for longer needles, which runs in linear time.
> - `strchr`, `strrchr`, `strstr` and `strpbrk` take a `const char *` and return a plain `char *`, so they can silently remove `const`. C23 makes them return a `const`-qualified pointer when given one.

<Quiz id="q5" />

## Writing the library functions yourself {#implementing}

Interviews often ask you to write `strlen`, `strcpy`, `strcat`, `strcmp`, a substring search or an in-place reverse without the library. Each takes a few lines, and each has one detail that separates a correct answer from a nearly correct one. `my_strlen` appeared [above](#strlen); the key part of the others is below.

```c id="mystring-key" title="mystring.c"
char *my_strcpy(char *dst, const char *src) {
    char *d = dst;
    while ((*d++ = *src++) != '\0')
        ;
    return dst;
}

int my_strcmp(const char *a, const char *b) {
    const unsigned char *p = (const unsigned char *)a;
    const unsigned char *q = (const unsigned char *)b;
    while (*p != '\0' && *p == *q) {
        p++;
        q++;
    }
    return *p - *q;
}

void reverse(char *s) {
    size_t n = strlen(s);
    if (n < 2)
        return;
    for (size_t i = 0, j = n - 1; i < j; i++, j--) {
        char t = s[i];
        s[i] = s[j];
        s[j] = t;
    }
}
```

<SeeLink src="verify/see/mystring.c" label="Step through this in See" />

The loop in `my_strcpy` copies one character per test: `*d++ = *src++` stores a character and advances both pointers, and the loop stops after it has stored the `'\0'`, so the terminator is copied too. `my_strcat` is then one line, `my_strcpy(dst + strlen(dst), src)`, which starts the copy at the old terminator.

`my_strcmp` stops at the first difference or at the end of `a`; if `b` ends first, `*q` is 0 while `*p` is not, so the loop also stops there. The casts to `unsigned char` are the detail that matters. On x86-64 plain `char` is signed, so the byte 233 reads as $233 - 256 = -23$, and subtracting `'e'` (101) gives $-23 - 101 = -124$, the opposite sign from `strcmp` ([above](#comparing)). As `unsigned char`, both values promote to `int` in the range 0 to 255, so $233 - 101 = 132$, with no overflow.

`reverse` swaps from both ends toward the middle. The guard for strings shorter than 2 is required: for the empty string, `n - 1` with an unsigned `size_t` wraps around to the largest `size_t` value, so without the guard the loop would swap bytes far outside the string.

The full program adds `my_strcat` and a `my_strstr` that checks for a complete match before checking for the end of the text, so an empty needle matches at once, as with `strstr`.

<details><summary>Full program</summary>

```c title="mystring.c"
#include <stdio.h>
#include <string.h>

char *my_strcpy(char *dst, const char *src) {
    char *d = dst;
    while ((*d++ = *src++) != '\0')
        ;
    return dst;
}

char *my_strcat(char *dst, const char *src) {
    my_strcpy(dst + strlen(dst), src);
    return dst;
}

int my_strcmp(const char *a, const char *b) {
    const unsigned char *p = (const unsigned char *)a;
    const unsigned char *q = (const unsigned char *)b;
    while (*p != '\0' && *p == *q) {
        p++;
        q++;
    }
    return *p - *q;
}

const char *my_strstr(const char *hay, const char *needle) {
    for (;; hay++) {
        size_t i = 0;
        while (needle[i] != '\0' && hay[i] == needle[i])
            i++;
        if (needle[i] == '\0')
            return hay;
        if (*hay == '\0')
            return NULL;
    }
}

void reverse(char *s) {
    size_t n = strlen(s);
    if (n < 2)
        return;
    for (size_t i = 0, j = n - 1; i < j; i++, j--) {
        char t = s[i];
        s[i] = s[j];
        s[j] = t;
    }
}

int main(void) {
    char buf[32];
    my_strcpy(buf, "Hello, ");
    my_strcat(buf, "World!");
    printf("copy + cat: \"%s\"\n", buf);

    printf("my_strcmp(\"apple\", \"apricot\") = %d\n",
           my_strcmp("apple", "apricot"));
    printf("my_strcmp(\"\\xe9\", \"e\") = %d\n", my_strcmp("\xe9", "e"));

    const char *hit = my_strstr(buf, "World");
    printf("my_strstr \"World\": index %td\n", hit - buf);
    printf("my_strstr \"xyz\": %s\n",
           my_strstr(buf, "xyz") == NULL ? "NULL" : "found");

    char w[] = "Hello", e[] = "";
    reverse(w);
    reverse(e);
    printf("reversed: \"%s\", empty stays \"%s\"\n", w, e);
    return 0;
}
```

```text output-of="mystring.c"
copy + cat: "Hello, World!"
my_strcmp("apple", "apricot") = -2
my_strcmp("\xe9", "e") = 132
my_strstr "World": index 7
my_strstr "xyz": NULL
reversed: "olleH", empty stays ""
```

</details>

> [!SEE] Practice in See
> - [How strcmp decides](see:example/strings/my-strcmp) stops at the first differing byte.
> - [Reversing a string in place](see:example/strings/reverse-string) swaps from both ends toward the middle.
> - [Searching for a word inside text](see:example/strings/substring-search) tries each start position.
> - [String copy one byte short](see:example/bugs/malloc-strlen) has one missing byte for the terminator.

## Splitting a line into tokens with strtok {#strtok}

Commands, configuration lines and simple data files all need splitting into words or fields. The standard tool, `strtok`, works in a way that surprises most people the first time.

The first call, `strtok(line, delims)`, gets the string; every later call passes `NULL` to continue with the same string. The second argument is a set of delimiter characters, any one of which ends a token, so `" \t\n"` splits on spaces, tabs and newlines. Each call skips any delimiters, finds the end of the next token, writes a `'\0'` over the delimiter that follows it, remembers where to continue, and returns a pointer to the token. When no token is left, it returns `NULL`.

![The 16 bytes of red,green,,blue before and after strtok, with null bytes written at 1003 and 1009](figures/strtok-memory.svg)

*Figure 4. strtok writes null bytes into the string and returns pointers into it.*

```c title="tokens.c"
#include <stdio.h>
#include <string.h>

int main(void) {
    char line[] = "red,green,,blue";
    int n = 0;

    for (char *t = strtok(line, ","); t != NULL; t = strtok(NULL, ","))
        printf("token %d at index %td: \"%s\"\n", ++n, t - line, t);
    printf("line[3] is now %d, line[10] is still '%c'\n",
           line[3], line[10]);

    char words[] = "  This is\ta  sentence.\n";
    for (char *w = strtok(words, " \t\n"); w != NULL;
         w = strtok(NULL, " \t\n"))
        printf("[%s]", w);
    printf("\n");
    return 0;
}
```

<SeeLink src="verify/see/tokens.c" label="Step through this in See" />

The three tokens and their indexes are those of Figure 4. `line[3]`, which held a comma, now holds 0, while the comma at index 10 was skipped and left alone. The second loop prints `[This][is][a][sentence.]`: leading spaces, the tab, the double space and the final newline all disappear.

That one design has four consequences, and each comes up in interviews.

1. **The input is modified.** If you still need the original line, tokenize a copy. Passing a string literal, as in `char *s = "red,green"; strtok(s, ",");`, makes `strtok` write into the literal, which is undefined behaviour; on Linux the program is killed with a segmentation fault.
2. **Empty fields vanish.** Adjacent delimiters count as one, so `"red,green,,blue"` gives three tokens although it has four fields. For comma-separated data where an empty field means something, `strtok` is the wrong tool; the [practice problems](#practice) split with `strcspn` instead.
3. **There is one hidden position.** `strtok` keeps its place in a static variable inside the library, so you cannot tokenize two strings at once, a nested loop that calls `strtok` on each token breaks the outer loop, and two threads calling it interfere.
4. **Tokens point into the buffer.** Each token is part of the original array, so it is valid only while that array exists and is not overwritten.

> [!DEEPER] Going deeper: strtok_r for nested splitting
> POSIX provides `strtok_r(s, delims, &save)`, which keeps the position in a `char *` variable that you supply. Splitting `"a b,c d"` first on commas and then each group on spaces, the nested `strtok` version prints `[a][b]` and stops, because the inner loop's last call left the hidden position at the end of `"a b"`, so the outer loop's next call finds nothing more. The `strtok_r` version, with one save pointer per loop, prints `[a][b][c][d]`. Annex K of C11 has a `strtok_s` with a different signature, and BSD systems and the GNU C library offer `strsep`, which keeps empty fields.

**Question.** How many tokens does `strtok` return for `",a,,b,"` with the delimiter `","`, and which bytes of the string does it overwrite?

> [!SOLUTION] Show solution
> 1. The first call skips the leading comma at index 0 and finds the token `"a"` at index 1. It writes `'\0'` over the comma at index 2.
> 2. The next call continues at index 3, skips the comma there and finds `"b"` at index 4. It writes `'\0'` over the comma at index 5.
> 3. The next call continues at index 6, which is the terminator, so it returns `NULL`.
> 4. That is 2 tokens, and only indexes 2 and 5 were overwritten. The commas at 0 and 3 were skipped and stay in the string.

<Quiz id="q6" />

## Characters: getchar, ctype.h, and why the argument is unsigned char {#characters}

Counting letters, upper-casing input and checking that a field holds only digits all work one character at a time, with `getchar` to read and `<ctype.h>` to classify.

### getchar returns an int {#getchar-int}

`getchar()` reads one byte from standard input and returns it as an `unsigned char` value converted to `int`, so a byte comes back as a number from 0 to 255. At the end of the input it returns `EOF`, a negative constant defined in `<stdio.h>` that is -1 on common systems. The return type is `int` because the function needs 257 distinct results: 256 byte values and `EOF`.

Store the result in an `int`, as `readline.c` in [the previous chapter](/strings-in-c-are-special#fgets) did, since a `char` cannot hold 257 values. Where `char` is signed, as on x86-64, the byte 255 becomes -1 and equals `EOF`, so on the input `a`, `b`, 255, `c`, `d`, newline a `while ((ch = getchar()) != EOF)` loop with `char ch` counts 2 bytes, and with `int` it counts 6. Where `char` is unsigned, as on ARM Linux, `ch` never equals -1 and the loop never ends.

The output functions are simpler. `putchar(c)` writes one character, and `puts(s)` writes the string `s` followed by a newline; `fputs(s, stdout)` writes it without one.

### gets was removed from C {#gets-removed}

`gets(buf)` read a line with no way to say how big `buf` is, so any longer line overflowed it. A 2007 correction to C99 deprecated it, and C11 removed it from the language. With `-std=c17`, the GNU C library's `<stdio.h>` no longer declares it, so a program that calls it does not compile. Read lines with `fgets(buf, sizeof buf, stdin)`, as [fgets and the trailing newline](/strings-in-c-are-special#fgets) shows.

### Classifying characters with ctype.h {#ctype-functions}

Each classification function takes a character and returns nonzero if it belongs to the class, 0 if it does not.

| Function | True for (in the default "C" locale) |
|---|---|
| `isalpha` | letters `A`-`Z`, `a`-`z` |
| `isdigit` | digits `0`-`9` |
| `isalnum` | letters and digits |
| `isspace` | space, `\t`, `\n`, `\v`, `\f`, `\r` |
| `isupper`, `islower` | uppercase or lowercase letters |
| `ispunct` | printing characters that are not letters, digits or space |
| `isxdigit` | `0`-`9`, `a`-`f`, `A`-`F` |

`toupper(c)` returns the uppercase form of a lowercase letter and returns any other value unchanged; `tolower` works the other way. The classes depend on the current locale. A program starts in the "C" locale, where only the ASCII letters are letters, and in the GNU C library every byte from 128 to 255 is in no class; calling `setlocale` can change that. In particular, the bytes of a UTF-8 character such as é are not letters to these functions.

The program below counts the classes in its input and echoes it in uppercase.

```c title="classify.c"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    int c;                               /* int, so that EOF fits */
    long letters = 0, vowels = 0, digits = 0, spaces = 0, other = 0;

    while ((c = getchar()) != EOF) {
        if (isalpha(c)) {
            letters++;
            if (strchr("aeiou", tolower(c)) != NULL)
                vowels++;
        } else if (isdigit(c)) digits++;
        else if (isspace(c)) spaces++;
        else other++;
        putchar(toupper(c));
    }
    printf("letters %ld (vowels %ld, consonants %ld)\n",
           letters, vowels, letters - vowels);
    printf("digits %ld, spaces %ld, other %ld\n", digits, spaces, other);
    return 0;
}
```

Given the line `Hello, World! 42`, it prints `HELLO, WORLD! 42`, then `letters 10 (vowels 3, consonants 7)` and `digits 2, spaces 3, other 2`; the newline is the third space. The vowel test is safe because a letter is never `'\0'`, which `strchr` would find at the end of `"aeiou"`.

"Nonzero" means any nonzero value, so test the result with `if (isalpha(c))` rather than comparing it with `1` or `true`.

> [!REALRUN] On a real machine
> Raw return values from gcc on x86-64 Linux with the GNU C library. Each `strcmp` line compares two string literals in the source, then the same strings passed as command-line arguments, which exist only at run time.
>
> ```text
> strcmp("apple", "apricot"): constants -1, run time -2
> strcmp("abc", "abcd"):      constants -1, run time -100
> isalpha('A') = 1024
> isdigit('5') = 2048
> isupper('A') = 256
> isspace(' ') = 8192
> ```
>
> For the literals, gcc computed the result while compiling and substituted -1; the library's `strcmp` returned the difference of the first unequal bytes, $112 - 114 = -2$ for `'p'` and `'r'` and $0 - 100 = -100$ for the terminator against `'d'`. The `ctype` functions return one bit of a table entry, so `isalpha('A')` is 1024 and `isalpha(c) == 1` is false for every letter.

### Why the argument must be an unsigned char value {#unsigned-char}

The `<ctype.h>` functions take an `int`, and the C standard allows only two kinds of argument: `EOF`, or a value representable as an `unsigned char`, that is 0 to 255 with 8-bit bytes. Anything else is undefined behaviour. That is why `toupper` takes and returns an `int`: it must accept `EOF` and give it back unchanged, so that it can be applied directly to the result of `getchar`.

Values from `getchar` already satisfy the rule; characters taken from a `char` array may not, because where `char` is signed every byte above 127 is negative. A negative argument is undefined (the GNU C library tolerates it, others may not), and the byte 255 would be mistaken for `EOF`. The fix is a cast at every call on a `char`:

`isalpha((unsigned char)s[i])`

**Interview question.** A program checks a user name with `if (isalnum(name[i]))` and works in testing, then misbehaves when a user types a name containing é. Explain, and fix it.

> [!SOLUTION] Show solution
> 1. In Latin-1, é is the byte 233. Read through a signed `char`, it becomes
>
>    $$
>    233 - 256 = -23
>    $$
>
> 2. -23 is neither `EOF` nor an `unsigned char` value, so the call is undefined behaviour: a table-based implementation reads 23 entries before its table.
> 3. ASCII names have bytes 0 to 127, which are the same signed or unsigned, so testing never showed the bug.
> 4. The fix is `isalnum((unsigned char)name[i])`, which passes 233. In the "C" locale, 233 is not alphanumeric, so the name is rejected cleanly; accepting it needs a locale-aware or Unicode-aware check.

<Quiz id="q7" />

> [!SEE] Practice in See
> - [Classifying characters with ctype.h](see:example/stdlib/ctype-classify) shows what each classifier returns.
> - [Upper, lower and title case](see:example/strings/case-convert) converts one character at a time.

## Practice problems {#practice}

Each classic exercise below has a design point that interviewers look for. Try it before opening the solution; one program with all four solutions follows the last problem.

**Problem 1: palindrome.** Write `is_palindrome(s)` that ignores case and every character that is not a letter or digit, so that `"A man, a plan, a canal: Panama"` counts as a palindrome. The empty string counts as one too.

> [!SOLUTION] Show solution
> 1. Keep two indexes: `i` from the left, starting at 0, and `j` one past the right end, starting at `strlen(s)`. The character on the right is `s[j - 1]`. Using one-past-the-end avoids computing `0 - 1` in a `size_t` when the string is empty.
> 2. While `i < j`: if `s[i]` is not alphanumeric, advance `i`; if `s[j - 1]` is not, move `j` back; otherwise compare `tolower` of both and return false on a mismatch, then move both inward. Pass each byte through `(unsigned char)` before calling `isalnum` or `tolower`.
> 3. If the loop finishes, return true. Each character is visited once, so the time is proportional to the length $n$, and no extra memory is used. For `"radar"`, with $n = 5$, the loop compares
>
>    $$
>    \lfloor 5 / 2 \rfloor = 2
>    $$
>
>    pairs, `r` with `r` and `a` with `a`, and the middle `d` needs no partner.
> 4. The program reports `"radar"`, the Panama sentence and `""` as palindromes and `"hello"` as not one.

**Problem 2: split keeping empty fields.** Print the fields of `"red,green,,blue"` and of `"a,,b,"` separated by commas, including empty fields, without modifying the input.

> [!SOLUTION] Show solution
> 1. `strcspn(s, ",")` gives the length $n$ of the field starting at `s`, up to the next comma or the end. An empty field gives $n = 0$.
> 2. Print exactly $n$ characters with `printf("[%.*s]", (int)n, s)`; the precision `.*` takes the count from the argument list.
> 3. If `s[n]` is `'\0'`, that was the last field. Otherwise move past the comma with `s += n + 1` and repeat.
> 4. The input is only read, so this also works on string literals and needs no hidden state. The output is `[red][green][][blue]` and `[a][][b][]`. A string with $k$ commas always has $k + 1$ fields; `"a,,b,"` has 3 commas, so
>
>    $$
>    3 + 1 = 4
>    $$
>
>    fields, the last one empty.

**Problem 3: run-length compression.** Compress a string by writing each run of a repeated character as the character followed by the run length, and a single character as itself: `"aaabbbcc"` becomes `"a3b3c2"`. Write the result into a buffer whose size the caller passes, and make runs of 10 or more work.

> [!SOLUTION] Show solution
> 1. For each run, count its length `run` by advancing while the next character equals the first. A frequent shortcut writes the count as one character, `run + '0'`, which works only for runs of 2 to 9. For a run of 12 it gives
>
>    $$
>    48 + 12 = 60
>    $$
>
>    which is the code of `'<'`, so 12 `a`s followed by `bc` come out as `"a<bc"`.
> 2. Write the character and the count with one `snprintf` call whose destination is `out + len`, whose size is `cap - len` and whose format is `"%c%zu"` with `c` and `run` as arguments; it handles any number of digits, and its return value is added to `len`. Once `len` reaches `cap`, pass `NULL` and size 0 so that nothing more is written but the total keeps growing; returning it, as `snprintf` does, lets the caller detect truncation.
> 3. The program prints `"a3b3c2"` (6 characters), `"a12bc"` (5) and `"abc"` (3). Into a 4-byte buffer the second one gives `"a12"` with 5 reported as needed.
> 4. Two follow-ups are common. If every run, even of length 1, gets a count, the output can be longer than the input (`"abc"` becomes `"a1b1c1"`), so one common version returns the original whenever the compressed form is not shorter. And when single characters get no count, compressing in place is safe as long as nothing is written past the run being replaced. A run of length $k \ge 2$ produces the character plus $d(k)$ digits, never more than the run itself:
>
>    $$
>    1 + d(k) \le k \quad \text{for } k \ge 2
>    $$
>
>    For example, $k = 2$ gives $1 + 1 = 2$ and $k = 10$ gives $1 + 2 = 3 \le 10$. Write the digits without a terminator (format them into a small temporary array and copy them), and write the final `'\0'` once at the end. The `snprintf` of step 2 would put its terminator on the first byte of the next run when $k = 2$, so `"aabbbc"` would come out as `"a2"`.

**Problem 4: remove duplicate characters.** Remove every repeated character from a string in place, keeping the first occurrence of each, so that `"programming"` becomes `"progamin"`. First solve it with no extra data structure, then with one.

> [!SOLUTION] Show solution
> 1. Use a read index `r` and a write index `w`. The kept characters are `s[0]` to `s[w - 1]`.
> 2. Without extra storage, search the kept part for `s[r]`; if it is absent, copy it to `s[w]` and increment `w`. Finish by writing `'\0'` at `s[w]`. For a string of length $n$, the searches make at most
>
>    $$
>    0 + 1 + \dots + (n-1) = \frac{n(n-1)}{2}
>    $$
>
>    comparisons, so the time is quadratic.
> 3. With a table `bool seen[UCHAR_MAX + 1]`, one flag per byte value, each character is checked and marked in constant time, so the time is linear. Index the table with `(unsigned char)s[r]`: indexing with a plain `char` holding a byte above 127 would use a negative index on machines where `char` is signed.
> 4. Both versions turn `"programming"` into `"progamin"`. Some interviewers count a fixed 256-entry table as "no additional data structure" and others do not; ask which they mean.

<details><summary>Full program</summary>

```c title="practice.c"
#include <ctype.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

/* Problem 1: palindrome, ignoring case and anything that is not a letter or digit. */
bool is_palindrome(const char *s) {
    size_t i = 0, j = strlen(s);           /* j is one past the right end */
    while (i < j) {
        unsigned char a = (unsigned char)s[i];
        unsigned char b = (unsigned char)s[j - 1];
        if (!isalnum(a)) { i++; continue; }
        if (!isalnum(b)) { j--; continue; }
        if (tolower(a) != tolower(b))
            return false;
        i++;
        j--;
    }
    return true;
}

/* Problem 2: split on any delimiter character, keeping empty fields. */
void split_all(const char *s, const char *delims) {
    for (;;) {
        size_t n = strcspn(s, delims);
        printf("[%.*s]", (int)n, s);
        if (s[n] == '\0')
            break;
        s += n + 1;
    }
    printf("\n");
}

/* Problem 3: run-length compression. Writes at most cap bytes into out
   (always terminated when cap > 0) and returns the length it needed. */
size_t rle(const char *s, char *out, size_t cap) {
    size_t len = 0;
    if (cap > 0)
        out[0] = '\0';
    while (*s != '\0') {
        size_t run = 1;
        while (s[run] == s[0])
            run++;
        size_t room = len < cap ? cap - len : 0;
        char *at = room > 0 ? out + len : NULL;
        int w = run > 1 ? snprintf(at, room, "%c%zu", s[0], run)
                        : snprintf(at, room, "%c", s[0]);
        len += (size_t)w;
        s += run;
    }
    return len;
}

/* The digit trick count + '0', which works only for runs of 2 to 9. */
void rle_digit_trick(const char *s, char *out) {
    size_t k = 0;
    while (*s != '\0') {
        int run = 1;
        while (s[run] == s[0])
            run++;
        out[k++] = s[0];
        if (run > 1)
            out[k++] = (char)(run + '0');
        s += run;
    }
    out[k] = '\0';
}

/* Problem 4a: remove repeated characters with no extra storage, O(n^2). */
void dedup_in_place(char *s) {
    size_t w = 0;
    for (size_t r = 0; s[r] != '\0'; r++) {
        size_t k = 0;
        while (k < w && s[k] != s[r])
            k++;
        if (k == w)
            s[w++] = s[r];
    }
    s[w] = '\0';
}

/* Problem 4b: the same with a table of 256 flags, O(n). */
void dedup_table(char *s) {
    bool seen[UCHAR_MAX + 1] = {false};
    size_t w = 0;
    for (size_t r = 0; s[r] != '\0'; r++) {
        unsigned char c = (unsigned char)s[r];
        if (!seen[c]) {
            seen[c] = true;
            s[w++] = s[r];
        }
    }
    s[w] = '\0';
}

int main(void) {
    const char *pal[] = {"radar", "A man, a plan, a canal: Panama", "hello", ""};
    for (int i = 0; i < 4; i++)
        printf("\"%s\": %s\n", pal[i], is_palindrome(pal[i]) ? "palindrome" : "no");

    split_all("red,green,,blue", ",");
    split_all("a,,b,", ",");

    const char *runs[] = {"aaabbbcc", "aaaaaaaaaaaabc", "abc"};
    char out[32], small[4];
    for (int i = 0; i < 3; i++) {
        size_t need = rle(runs[i], out, sizeof out);
        printf("rle(\"%s\") = \"%s\" (%zu chars)\n", runs[i], out, need);
    }
    size_t need = rle("aaaaaaaaaaaabc", small, sizeof small);
    printf("into 4 bytes: \"%s\", needed %zu\n", small, need);
    rle_digit_trick("aaaaaaaaaaaabc", out);
    printf("digit trick on 12 a's: \"%s\"\n", out);

    char d1[] = "programming", d2[] = "programming";
    dedup_in_place(d1);
    dedup_table(d2);
    printf("dedup: \"%s\" and \"%s\"\n", d1, d2);
    return 0;
}
```

</details>

<Quiz id="q8" />

## Exercise: decode run-length text {#exercise-decode}

Write the inverse of Problem 3: given `"a12bc"`, produce `"aaaaaaaaaaaabc"`. Assume the original text contained no digits. How long is the decoded string, and what goes wrong if the original text could contain digits?

> [!SOLUTION] Show solution
> 1. Read one character `c`. While the next character satisfies `isdigit((unsigned char)*s)`, build the count with `count = count * 10 + (*s - '0')`; the C standard guarantees that `'0'` to `'9'` have consecutive codes, so `*s - '0'` is the digit's value. With no digits, the count is 1.
> 2. Write `c` that many times, checking the space left in the output buffer before each write, and continue until the terminator.
> 3. For `"a12bc"` the counts are 12, 1 and 1:
>
>    $$
>    12 + 1 + 1 = 14
>    $$
>
>    so the result has 14 characters and needs a 15-byte buffer.
> 4. If the original could contain digits, the encoding is ambiguous: `"a3"` might be three `a`s or the two characters `a` and `3`. Real formats avoid this by storing each count in a fixed-size field, such as one byte, or by marking runs with an escape character.

Every string in this chapter was a single array. [Structures, typedef, and Unions](/you-need-structures#struct-assignment) groups a name, a few numbers and other fields into one record, which is where fixed-size `char` arrays inside structures and the copying rules above meet again.
