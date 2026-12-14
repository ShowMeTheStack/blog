---
title: "Strings: Character Arrays, Literals, and the Null Terminator"
slug: "strings-in-c-are-special"
date: "2023-12-23T21:28:45.527Z"
updated: "2026-12-13"
description: "A C string is a char array that ends with a zero byte. This chapter shows how strings are laid out, where string literals live and why they must not be changed, how char arrays differ from char pointers, and how to pass and read strings safely."
tags: [c-programming, strings, null-terminator, string-literals, char-pointer, const, fgets, scanf]
series: "c-programming"
series_order: 26
teaches: [null-terminated-string, string-literal-storage, char-array-vs-char-pointer, modifying-literals-ub, const-char-pointer, string-input-fgets, scanf-scanset-width, stripping-newline, passing-strings-to-functions, buffer-size-parameter, string-interning]
mentions: [array-decay, sizeof-operator, storage-duration, static-local-variables, const-qualified-pointers, dangling-pointer, array-parameters, unsigned-wraparound, scanf-return-value, input-buffer-newline-pitfall, strlen, strcpy-strncpy, strcspn, snprintf, gets-removed, malloc, argc-argv, stdio-buffering-modes, segmentation-fault, hash-table]
prerequisites: [introduction-to-arrays, an-introduction-to-pointers, pointer-arithmetic-and-arrays, const-void-and-invalid-pointers, basic-inputoutput-channels]
merged_from: [strings-in-c-are-special, where-do-your-strings-live, you-want-to-input-a-string-with-spaces]
---

Many languages have a string type that knows its own length. C does not have one. A string in C is an agreement about how text is stored: the characters sit in a `char` array, and a byte with value zero follows the last one. Every function that reads a string, from `printf` to the library functions of [the next chapter](/string-functions-and-text-processing), finds the end by looking for that zero byte.

**Prerequisites:** [Arrays](/introduction-to-arrays); the three pointer chapters, [Pointers in C](/an-introduction-to-pointers), [Pointer Arithmetic, Arrays and Two-Dimensional Arrays](/pointer-arithmetic-and-arrays) and [const, void and invalid pointers](/const-void-and-invalid-pointers); and `scanf` from [Talking to the Terminal](/basic-inputoutput-channels). The pictures place objects at small round addresses such as 1000, and pointers take 8 bytes, as on a typical 64-bit machine.

## A string is a char array that ends in a zero byte {#null-terminated}

An array does not record how many elements are in use, and a function that receives an array gets only a pointer to its first element, as [the arrays-and-pointers section](/pointer-arithmetic-and-arrays#array-parameters) showed. Text therefore needs its own way to mark where it ends. C stores a character with value 0 right after the last character. That character is called the null character and is written `'\0'`.

> [!DEFINITION] String
> A string is a contiguous sequence of characters terminated by and including the first null character. The length of a string is the number of characters before the null character. A pointer to a string is a pointer to its first character.

The declaration `char word[] = "hello";` creates an array of six `char`s: the five letters and the terminator. The brackets are empty, so the compiler counts the characters of the literal, adds one for the terminator, and uses 6 as the size. If `word` starts at address 1000, the letters occupy 1000 to 1004 and the terminator sits at 1005.

![Six bytes at addresses 1000 to 1005 holding h, e, l, l, o and the null character](figures/hello-bytes.svg)

*Figure 1. The string "hello" takes six bytes: five characters and the terminator. Its length is 5.*

Each character is stored as a small integer, its code in the machine's character set. On every common system that set is ASCII or a superset of it such as UTF-8, where `'h'` is 104. The program below walks along `word` with a pointer until it reaches the zero byte, printing each character and its code.

```c title="hello_bytes.c"
#include <stdio.h>

int main(void) {
    char word[] = "hello";
    const char *p = word;
    size_t len = 0;

    while (*p != '\0') {
        printf("word[%zu] = '%c' = %d\n", len, *p, *p);
        p++;
        len++;
    }
    printf("word[%zu] = %d, the terminator\n", len, *p);
    printf("length %zu, sizeof word %zu\n", len, sizeof word);

    char odd[] = "ab\0cd";
    printf("sizeof odd %zu, printed as \"%s\"\n", sizeof odd, odd);
    return 0;
}
```

<SeeLink src="verify/see/hello_bytes.c" label="Step through this in See" />

The initialisation `const char *p = word;` uses the array-to-pointer conversion, so `p` starts at `&word[0]`, which is 1000. The loop prints five lines, from `word[0] = 'h' = 104` to `word[4] = 'o' = 111`, and stops when `*p` is the zero byte at 1005. The program then prints `word[5] = 0, the terminator` and `length 5, sizeof word 6`. Counting characters up to the terminator in this way is exactly what the library function `strlen` does.

The last two lines show that length and size are different properties. The literal `"ab\0cd"` contains an explicit null character, so the array `odd` has six elements (five characters and the automatic terminator), and `sizeof odd` is 6. Yet `printf` shows only `ab`, because the string ends at the first null character. The size is a property of the array type and is known when the program is compiled. The length is a property of the contents and is found at run time by scanning.

### Characters that look like zero {#zero-lookalikes}

Five spellings of "zero" or "nothing" appear around strings, and interviewers like to mix them up.

| Written | What it is | Value or size |
|---|---|---|
| `'\0'` | the null character, an integer constant | value 0 |
| `'0'` | the digit zero | value 48 in ASCII |
| `""` | the empty string, an array of one `char` | `sizeof` 1, length 0 |
| `"0"` | a string with one character | `sizeof` 2, length 1 |
| `NULL` | a null pointer, which points to no object | not a string |

`const char *s = "";` gives a valid string of length 0: `s` points at a single zero byte. `const char *t = NULL;` gives no string at all, and passing `t` to a function that expects a string, such as `printf("%s", t)`, is undefined behaviour, as [the section on null pointers](/const-void-and-invalid-pointers#null-pointers) explained.

**Question.** After `char s[10] = "hi";`, what are `sizeof s`, the length of the string in `s`, and the values of `s[2]` to `s[9]`?

> [!SOLUTION] Show solution
> 1. The size is given explicitly, so `sizeof s` is 10, whatever the initialiser.
> 2. The literal supplies three characters, `'h'`, `'i'` and the terminator, so `s[0]` and `s[1]` hold the letters and `s[2]` holds `'\0'`. The length is 2.
> 3. When an initialiser supplies fewer elements than the array has, C sets the rest to zero, just as `int a[5] = {1};` does. The number of zero-filled elements after the terminator is
>
>    $$
>    10 - 3 = 7
>    $$
>
>    so `s[2]` to `s[9]` all hold 0. Only `s[2]` matters to string functions, because they stop at the first zero byte.

> [!DEEPER] Going deeper: an initialiser with no room for the terminator
> - `char s[5] = "hello";` is valid C. When an array of known size has room for the characters but not for the terminator, C copies only the characters. `s` then holds five `char`s and no zero byte, so it is not a string, and `printf("%s", s)` reads past the end of the array, which is undefined behaviour. C++ rejects the same line as an error. Recent versions of gcc and clang warn about it under `-Wextra`.
> - In C a character constant such as `'a'` has type `int`, so `sizeof 'a'` is 4 on a machine with a 4-byte `int`. In C++ it has type `char` and `sizeof 'a'` is 1.
> - A `char` holds one byte, and in UTF-8 a character outside ASCII, such as é, takes two or more bytes. The length of a string therefore counts bytes, which equals the number of visible characters only for plain ASCII text.

<Quiz id="q1" />

## String literals {#string-literals}

Every quoted string in a program is a string literal, and literals follow different rules from the arrays you declare. [Data Types](/types-in-c#char-constants) introduced their escape sequences; this section explains what a literal is as an object.

For each literal, the compiler creates an unnamed array of `char` with static storage duration: the array exists for the whole run of the program, like a global variable. `"hello"` is an array of 6 `char`s, so `sizeof "hello"` is 6 and `sizeof ""` is 1. Like any other array, a literal converts to a pointer to its first character in most expressions. That conversion is what makes `const char *p = "hello";` work, and it is also why `"abc"[1]` is the character `'b'`.

Two literals written next to each other are joined into one while the program is compiled, so `"Hello, " "world"` is the single literal `"Hello, world"`, with 12 characters and `sizeof` 13. This lets you split a long message across several source lines without any run-time cost.

### Writing to a literal is undefined {#modifying-literals}

The C standard says that if a program attempts to modify the array of a string literal, the behaviour is undefined. The type of `"Hello"` in C is `char[6]`, without `const`, so the compiler does not reject a store into it. The program below contrasts an array that holds a copy of a literal with a pointer to the literal itself.

```c title="literal_write.c"
#include <stdio.h>

int main(void) {
    char copy[] = "Hello";
    char *lit = "Hello";

    copy[0] = 'J';
    printf("%s\n", copy);
    lit[0] = 'J';            /* undefined behaviour */
    printf("%s\n", lit);
    return 0;
}
```

<SeeLink src="verify/see/literal_write.c" fault="write to read-only memory" label="Step through this in See" />

The array `copy` is a new object whose six elements are initialised from the literal, so changing `copy[0]` is fine, and the first `printf` shows `Jello`. The pointer `lit` holds the address of the literal's own array, so `lit[0] = 'J'` attempts to change the literal. The program compiles cleanly even with `-Wall -Wextra`. On Linux and other systems with memory protection it crashes at that store: compilers place literals in a section of the executable that the operating system maps without write permission, and the processor refuses the write.

> [!REALRUN] On a real machine
> gcc on x86-64 Linux, without optimisation. The first build gives no diagnostic. Then the program runs, and a second build adds `-Wwrite-strings`:
>
> ```text
> $ gcc -std=c17 -Wall -Wextra -o literal_write literal_write.c
> $ ./literal_write
> Jello
> Segmentation fault (core dumped)
> $ gcc -std=c17 -Wall -Wextra -Wwrite-strings -o lw2 literal_write.c
> literal_write.c: In function 'main':
> literal_write.c:5:17: warning: initialization discards 'const' qualifier from pointer target type [-Wdiscarded-qualifiers]
>     5 |     char *lit = "Hello";
>       |                 ^~~~~~~
> ```
>
> The shell reported exit status 139, which is $128 + 11$, where 11 is the number of the signal SIGSEGV that stopped the program. A program built with clang behaved the same way. In the executable, the bytes `Hello` and the terminator sit in the section `.rodata`, which is loaded into a segment marked readable but not writable.

Why is the type `char[N]` and not `const char[N]`? Literals are older than the `const` keyword, and giving them a `const` type would have broken the many programs that pass them to functions with `char *` parameters. C++ made the break: there a literal has type `const char[N]`, and `char *p = "text";` is ill-formed, although g++ and clang++ accept it with a warning by default. In C, gcc's `-Wwrite-strings` option, shown above, gives literals the `const` type so that the dangerous initialisation draws a warning.

On a system without memory protection, such as a small microcontroller, the store may succeed, and because identical literals may share one array (see [string interning](#interning)), every other `"Hello"` in the program might then print `Jello`.

> [!DEEPER] Going deeper: the vanishing "Jello"
> If you run `literal_write` with its output sent to a pipe or a file, as in `./literal_write | cat`, you will usually see no output at all, and the `Jello` line is missing too. When standard output is a terminal, `printf` sends each line out as soon as it ends with `\n`. When standard output is a pipe or a file, the C library collects output in a buffer and writes it in large blocks, and a crash discards whatever was still in the buffer. A missing line before a crash therefore does not prove that the line was never reached. [Line versus full buffering](/inputouput-in-c#line-vs-full) covers these buffering modes.

<Quiz id="q2" />

> [!SEE] Practice in See
> - [Writing into a literal](see:lesson/string-literal-write) steps up to the store and shows See stopping at the read-only literal.
> - [Capitalising a string literal](see:example/bugs/string-literal-write) works on an array and crashes on a pointer; watch where each arrow leads.
> - [Where string literals live](see:example/memory/literal-pool) prints the addresses of literals, arrays and a pointer side by side.

## Array or pointer: three declarations {#array-vs-pointer}

The three declarations below all mention `"hello"`, and they create three different objects. Most string bugs, and many interview questions, come from treating them as the same thing.

```c title="three_decls.c"
#include <stdio.h>

int main(void) {
    const char *p = "hello";
    char a[] = "hello";
    char b[16] = "hello";

    printf("sizeof p = %zu\n", sizeof p);
    printf("sizeof a = %zu\n", sizeof a);
    printf("sizeof b = %zu\n", sizeof b);

    a[0] = 'j';      /* a is the program's own copy */
    p = "world";     /* p now points at another literal */
    printf("%s %s %s\n", p, a, b);
    printf("b[5] = %d, b[15] = %d\n", b[5], b[15]);
    return 0;
}
```

<SeeLink src="verify/see/three_decls.c" label="Step through this in See" />

The program prints `sizeof p = 8`, `sizeof a = 6`, `sizeof b = 16`, then `world jello hello`, then `b[5] = 0, b[15] = 0`. In See, a 32-bit machine, `sizeof p` prints 4, because a pointer there takes 4 bytes.

![A pointer p at 2000 holding 1000 points at the literal in read-only data; the array a at 2008 holds its own copy of hello](figures/array-vs-pointer.svg)

*Figure 2. p stores only an address; a stores its own six characters.*

| | `const char *p = "hello";` | `char a[] = "hello";` | `char b[16] = "hello";` |
|---|---|---|---|
| Object created | a pointer to the literal | an array of 6 | an array of 16 |
| `sizeof` | 8, the size of a pointer | 6 | 16 |
| Change a character | no, it is the literal | yes | yes |
| Assign with `=` | yes, the pointer moves | no | no |

The elements of `b` after the copied characters are zero, as in any partly initialised array. An array name cannot appear on the left of `=`: the line `a = "world";` fails to compile, and gcc reports `assignment to expression with array type`. To give an array new text, copy characters into it, element by element or with `strcpy` or `snprintf` from [the next chapter](/string-functions-and-text-processing#copying). In the other direction, `p = a;` is fine: `a` converts to `&a[0]`, and `p` then points at the array's characters. Two of the three exceptions to array-to-pointer conversion from [where an array is not a pointer](/pointer-arithmetic-and-arrays#array-is-not-pointer) appear here: `sizeof a` measures the whole array, and a string literal that initialises a `char` array is copied into it instead of decaying to a pointer. The third is the `&` operator: `&a` is a pointer to the whole array, with type `char (*)[6]`, which differs from `char **`.

**Interview question.** Given `char *p = "hi";` and `char a[] = "hi";` on a 64-bit machine, what are `sizeof p` and `sizeof a`? Which of `p[0] = 'H';`, `a[0] = 'H';`, `p = a;` and `a = p;` compile, and which of those that compile are well defined?

> [!SOLUTION] Show solution
> 1. `p` is a pointer, so `sizeof p` is 8. `a` is an array of the two letters and the terminator, so
>
>    $$
>    \texttt{sizeof a} = 2 + 1 = 3
>    $$
>
> 2. `p[0] = 'H';` compiles, because `p` has type `char *`, but it writes into the literal, which is undefined behaviour.
> 3. `a[0] = 'H';` compiles and is well defined: `a` is an ordinary array holding its own copy.
> 4. `p = a;` compiles and is well defined: `p` now points at `a[0]`, and `p[0] = 'H'` would then be fine as well.
> 5. `a = p;` does not compile, because an array cannot be assigned.

<Quiz id="q3" />

### Where each string lives {#where-strings-live}

Whether a string can be changed, and how long it lasts, depends on its storage duration, which [Scope, Lifetime, and Where Variables Live](/you-cannot-get-it-everywhere-scopes#storage-duration) introduced. Whether the characters come from a literal makes no difference to an array: the array is a new object, and its storage duration comes from where and how it is declared.

| Declaration | Storage duration | Typical location | Writable |
|---|---|---|---|
| the literal `"hello"` itself | static | read-only data | no |
| `char a[] = "hello";` inside a function | automatic | the function's stack frame | yes |
| `static char a[] = "hello";` inside a function | static | the data segment | yes |
| `char a[] = "hello";` outside any function | static | the data segment | yes |
| a block from `malloc` filled by the program | allocated | the heap | yes |

A `static` or file-scope array is initialised once, before `main` starts. An automatic array is initialised again each time its declaration is reached and disappears when the block ends, so a pointer to it must not outlive the block, as [dangling pointers](/const-void-and-invalid-pointers#dangling-pointers) explained. A buffer from `malloc` lasts until the program calls `free`, as [Dynamic Memory](/dynamic-memory-in-c#allocated-storage) shows. The strings that `main` receives through `argv` are also writable: the C standard says a program may modify them.

<Quiz id="q4" />

### const char * for text you only read {#const-char-pointer}

Because a literal's type lacks `const`, the compiler cannot protect it unless you add the protection yourself. Declare every pointer to a literal as `const char *`. Then a mistaken store such as `p[0] = 'J';` is a compile-time error, and gcc reports `assignment of read-only location`.

The same rule applies to parameters: a function that only reads a string should take a `const char *`. C converts `char *` to `const char *` without a cast, as [const and pointers](/const-void-and-invalid-pointers#const-conversions) showed, so such a function accepts literals, arrays and `malloc` buffers alike, and it promises callers that the characters come back unchanged. Casting the `const` away and writing into a literal brings back the undefined behaviour.

> [!SEE] Practice in See
> - [char s[] versus char *p](see:lesson/string-array-vs-pointer) shows an array that owns its characters beside a pointer that holds an address.
> - [char s[] versus char *s](see:example/memory/array-or-literal) prints `sizeof` and the addresses for both forms.
> - [String literals and const globals](see:lesson/read-only-data) follows the read-only data that `const char *` protects.

## Passing strings to functions {#passing-strings}

A function cannot receive an array. A parameter written as `char s[]` or `char s[100]` is adjusted to `char *s`, so inside the function `sizeof s` is the size of a pointer, 8 on a 64-bit machine, however large the caller's array is. gcc warns about `sizeof` on such a parameter, but the mistake is easy to make in code that computes a buffer size.

A function that only reads a string does not need its length. The terminator marks the end, so the function walks until it meets `'\0'`, as `hello_bytes.c` did. There are three situations where a separate length parameter is still the right design:

1. **The bytes may contain zero.** Data read from a binary file or a network connection can contain zero bytes as ordinary values. Such data is a buffer of bytes that does not form a string, and only an explicit length says where it ends.
2. **Only part of the text is wanted.** `printf("%.*s", 3, "Hello")` prints `Hel`: the precision, passed as an argument, limits how many characters `%s` prints, and with a precision the array does not even need a terminator.
3. **The length is already known.** Finding the length costs one pass over the string. A loop written as `for (i = 0; i < strlen(s); i++)` calls `strlen` on every iteration, so for a string of $n$ characters it does about $n^2$ steps instead of $n$, unless the optimiser can prove that the string does not change. Computing the length once, or passing it in, avoids the repeated scans.

<Quiz id="q5" />

### A function that writes needs the buffer size {#buffer-size}

A function that writes a string into the caller's array faces a harder problem. It receives only a pointer, so it cannot know how many bytes the caller provided, and writing past the end of an array is undefined behaviour that attackers have exploited for decades. The fix is a contract: the caller passes the buffer's size, and the function never writes more than that many bytes, terminator included.

```c title="copy_bounded.c"
#include <stdio.h>

/* Copies src into dst, which has room for size chars.
   Returns 0 if all of src fit, -1 if it was cut short. */
int copy_bounded(char *dst, size_t size, const char *src) {
    if (size == 0)
        return -1;
    size_t i = 0;
    while (src[i] != '\0' && i < size - 1) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
    return src[i] == '\0' ? 0 : -1;
}

int main(void) {
    char name[8];
    int r = copy_bounded(name, sizeof name, "Ada");
    printf("%2d [%s]\n", r, name);
    r = copy_bounded(name, sizeof name, "Ada Lovelace");
    printf("%2d [%s]\n", r, name);
    return 0;
}
```

<SeeLink src="verify/see/copy_bounded.c" label="Step through this in See" />

The caller passes `sizeof name`, which is correct here because `name` is an array in `main`. Inside `copy_bounded`, `sizeof dst` would give 8, the size of the pointer, for every buffer.

The program prints ` 0 [Ada]` and then `-1 [Ada Lov]`. In the second call the loop copies at most $8 - 1 = 7$ characters, `Ada Lov`, writes the terminator into `dst[7]`, the last element, and then finds that `src[7]` is `'e'`, so the copy was incomplete and the function returns -1. The result is always a valid string, and the return value tells the caller whether it lost anything.

**Question.** Why does `copy_bounded` test `size == 0` before the loop? What would happen without the test?

> [!SOLUTION] Show solution
> 1. With `size` equal to 0 the caller has provided no bytes at all, so even the terminator must not be written. Without the test, an empty `src` would still lead to `dst[0] = '\0'`, a write one element past a zero-length buffer.
> 2. There is a second, worse problem. `size` is a `size_t`, an unsigned type, and unsigned arithmetic wraps around instead of going negative:
>
>    $$
>    \begin{aligned}
>    \texttt{size} - 1 &= 0 - 1\\
>    &= \texttt{SIZE\_MAX}
>    \end{aligned}
>    $$
>
>    which is about $1.8 \times 10^{19}$ on a 64-bit machine. The condition `i < size - 1` would then never stop the loop, and the function would copy all of `src` into memory it does not own.
> 3. With the test, a zero size returns -1 and touches nothing. [Conversions](/type-promotion-in-c#overflow) covers unsigned wraparound.

> [!DEEPER] Going deeper: strncpy is a different contract
> The standard function `strncpy(dst, src, n)` looks like a bounded copy, but when `src` is too long it writes no terminator, so it does not keep the contract of `copy_bounded`. [Copying: strcpy, strncpy, and snprintf](/string-functions-and-text-processing#copying) in the next chapter compares it with `snprintf(d, sizeof d, "%s", s)`, the usual bounded copy in standard C, and with `strlcpy` from BSD and POSIX, whose contract is that of `copy_bounded` except that it returns the length of `src`. [Strings without overflow](/secure-coding-in-c#safe-strings) covers buffer overflows.

## Reading a line of text {#reading-strings}

Programs often need a whole line from the user: a name, an address, a sentence. The conversion `%s` that [Talking to the Terminal](/basic-inputoutput-channels#scanf) introduced is a poor fit for two reasons. It skips leading white space and then stops at the next space, tab or newline, so typing `Ada Lovelace` stores only `Ada`. And without a width it stores as many characters as the input supplies, whatever the size of the array, which is a buffer overflow waiting for a long input. The function `gets`, which read a whole line with no size limit at all, was so dangerous that C11 removed it from the language ([gets was removed from C](/string-functions-and-text-processing#gets-removed)).

### scanf with a width and a scanset {#scanf-scanset}

A width written between `%` and the conversion letter limits how many characters `scanf` stores. For `char word[8]`, the conversion `%7s` stores at most 7 characters and then the terminator. The width can be at most one less than the array size, and it has to be written into the format as a number.

A scanset, written `%[...]`, reads a run of characters that belong to a set. `%[^\n]` means "any characters except a newline", so it reads the rest of the line, spaces included, and leaves the newline in the input. A scanset behaves differently from `%s` in two ways. It does not skip leading white space. And if the first character does not belong to the set, it matches nothing, which is a matching failure: `scanf` stops and returns the number of items assigned so far. A space in the format before the scanset, as in `" %15[^\n]"`, skips any amount of white space first, including the newline left behind by the previous line.

```c title="scanset.c"
#include <stdio.h>

int main(void) {
    char word[8], line[16];

    if (scanf("%7s", word) != 1)
        return 1;
    printf("word: [%s]\n", word);
    while (scanf(" %15[^\n]", line) == 1)
        printf("line: [%s]\n", line);
    return 0;
}
```

With the two input lines `Grace Brewster Hopper` and `Ada Lovelace, first programmer`, the program prints:

| Output | Characters stored |
|---|---|
| `word: [Grace]` | 5, up to the space |
| `line: [Brewster Hopper]` | 15, the rest of line 1 |
| `line: [Ada Lovelace, f]` | 15, the width limit |
| `line: [irst programmer]` | 15, the rest of line 2 |

After the last line, the leading space in the format consumes the final newline and then meets the end of the input, so `scanf` returns `EOF` and the loop ends. The width did its job: no call stored more than 15 characters into `line`. The long second line arrived in two pieces, though, and a program that needs whole lines must detect that. The leading space also skips blank lines and the spaces at the start of a line, so this loop cannot read an empty line.

**Question.** The same input is read with the leading space removed, as `while (scanf("%15[^\n]", line) == 1)`, and no `%7s` call before it. How many lines does the loop read, and what are they?

> [!SOLUTION] Show solution
> 1. The first call starts at `G` and reads up to the width limit. The first line has 21 characters, so it stores the first 15, `Grace Brewster ` with its trailing space.
> 2. The second call continues where the first stopped and reads `Hopper`. It stops before the newline, because the newline is not in the set, and leaves it in the input.
> 3. The third call meets that newline first. A scanset does not skip white space, and the newline is not in the set, so nothing matches. `scanf` returns 0, the loop ends, and the newline stays unread.
> 4. The loop reads 2 items, `Grace Brewster ` and `Hopper`, and the second input line is never read. This is the classic newline trap: without the space before `%[`, a scanset cannot get past the end of a line.

<Quiz id="q6" />

### fgets and the trailing newline {#fgets}

The standard function `fgets` is designed for reading lines safely. `fgets(buf, n, stdin)` reads characters into `buf` until one of three things happens: it has stored $n - 1$ characters, it has stored a newline, or the input ends. It then writes a terminator after the last character stored, so `buf` always holds a string. The newline, when there is one, is kept in the buffer. `fgets` returns `buf` on success, and returns `NULL` when the input ends before it can read any character, or when a read error occurs.

![fgets with an 8-byte buffer: for "Ada\n" it stores A, d, a, newline and the terminator; for "Grace Hopper\n" it stores seven characters and the terminator, leaving the rest in stdin](figures/fgets-buffer.svg)

*Figure 3. fgets with an 8-byte buffer keeps the newline of a short line and splits a long one.*

Figure 3 shows the two cases a program must handle. If the line fits, the buffer ends with `'\n'` and the terminator, and the program usually removes the newline. If the line is too long, the buffer holds the first $n - 1$ characters with no newline, and the rest of the line is still waiting in the input. The program below handles both.

```c title="readline.c"
#include <stdio.h>
#include <string.h>

int main(void) {
    char buf[8];

    while (fgets(buf, sizeof buf, stdin) != NULL) {
        size_t n = strcspn(buf, "\n");
        if (buf[n] == '\n') {
            buf[n] = '\0';          /* strip the newline */
        } else if (n == sizeof buf - 1) {
            int c;                  /* line too long: drop the rest */
            while ((c = getchar()) != '\n' && c != EOF)
                ;
            printf("(cut) ");
        }
        printf("[%s]\n", buf);
    }
    return 0;
}
```

`strcspn(buf, "\n")` from `<string.h>` returns the number of characters at the start of `buf` that are not a newline. If `buf` contains a newline, `n` is its index; if not, `n` is the index of the terminator. Either way `buf[n] = '\0'` is a safe write, which makes this a common one-line idiom for stripping the newline. A version written as `buf[strlen(buf) - 1] = '\0'` removes the last character whether it is a newline or not. Worse, if the input starts with a zero byte, `strlen(buf)` is 0 and the index `strlen(buf) - 1` wraps around to `SIZE_MAX`, outside the array. That store is undefined behaviour; on a typical machine the address wraps around too, and the store lands on the byte just before `buf`, the classic one-byte underwrite.

If there is no newline and the buffer is full, the line was too long, and the inner loop reads and discards the rest of it. The variable `c` must be an `int`, because `getchar` returns `EOF` as well as every possible byte value, more results than a `char` can hold; [getchar returns an int](/string-functions-and-text-processing#getchar-int) shows what goes wrong with a `char`. The test `c != EOF` matters too: if the last line is too long and has no newline, `getchar` returns `EOF` on every call, and without the test the loop would never end.

Given the input lines `Ada`, `Grace Hopper`, an empty line, and `last` with no newline at the end, the program prints `[Ada]`, then `(cut) [Grace H]`, then `[]` for the empty line, and `[last]`. The last line has no newline either, but the buffer is not full, so the program treats it as a complete line at the end of the input.

**Question.** What does `readline.c` print for a line of exactly 7 characters, such as `Hopper!`, followed by a newline?

> [!SOLUTION] Show solution
> 1. The buffer has 8 bytes, so `fgets` stores at most
>
>    $$
>    8 - 1 = 7
>    $$
>
>    characters. It stores `Hopper!` and the terminator. The newline does not fit and stays in the input.
> 2. There is no newline in `buf`, so `n` is 7, which equals `sizeof buf - 1`. The program concludes that the line was too long.
> 3. The discard loop reads one character, the newline, and stops. Nothing was lost, but the program prints `(cut) [Hopper!]`.
> 4. A line of exactly $n - 1$ characters looks the same as a longer line until the next character is read. A precise version reads one more character with `getchar` and reports a cut only if that character is neither `'\n'` nor `EOF`.

`fgets` works the same way on any open file, as [Reading lines: fgets and fputs](/files-as-databases-writing-and-reading-files#fgets-fputs) shows. Reading every line with `fgets` and then taking it apart with `sscanf` or the functions of [the next chapter](/string-functions-and-text-processing) avoids the newline traps of `scanf` altogether.

<Quiz id="q7" />

> [!SEE] Practice in See
> - [The command that never matches](see:example/bugs/fgets-newline) has one mistake: look at the newline `fgets` keeps in the buffer.
> - [Robust input: fgets then sscanf](see:example/files/validate-lines-sscanf) reads a line first and takes it apart afterwards.

## Equal strings, equal addresses: string interning {#interning}

The operator `==` applied to two strings compares two pointers. It asks whether they point at the same character. Whether the two texts are equal is a separate question.

```c title="interning.c"
#include <stdio.h>

int main(void) {
    const char *a = "hello";
    const char *b = "hello";
    char c[] = "hello";

    printf("a == b: %d\n", a == b);
    printf("a == c: %d\n", a == c);
    printf("a[0] == c[0]: %d\n", a[0] == c[0]);
    return 0;
}
```

The program prints `a == b: 1`, `a == c: 0` and `a[0] == c[0]: 1` with both gcc and clang. `c` is an array with its own copy of the characters, so its address differs from the literal's, even though the texts are equal. The interesting line is the first. The C standard says that it is unspecified whether two string literals with the same characters are distinct arrays. Here the compiler stored `"hello"` once and gave `a` and `b` the same address, a form of string interning, but a program cannot rely on it. gcc warns that a direct comparison such as `"hello" == "hello"` has an unspecified result. To compare the contents of two strings, use `strcmp` from [the next chapter](/string-functions-and-text-processing#comparing).

Within one source file, gcc and clang normally store identical literals once. Across files, the answer depends on the compiler and its options, because the sharing then has to be done by the linker.

> [!REALRUN] On a real machine
> `intern_other.c` holds a single function, `other`, whose body is `return "hello";`. `intern_main.c` compares its own `"hello"` with the pointer that `other()` returns and prints the result of `==`. Built on x86-64 Linux with gcc and clang:
>
> ```text
> $ gcc -O0 intern_main.c intern_other.c -o intern && ./intern
> same address: 0
> $ gcc -O2 intern_main.c intern_other.c -o intern && ./intern
> same address: 1
> $ clang -O0 intern_main.c intern_other.c -o intern && ./intern
> same address: 1
> ```
>
> Without optimisation gcc put each file's literals in a plain read-only section, so the linker kept two copies. With `-O2` it put them in a section marked as holding mergeable strings, and the linker kept one copy of each distinct string. clang shared the literal even without optimisation.

As a general technique, interning stores one copy of each distinct string and hands out pointers to it. Two interned strings are then equal exactly when their pointers are equal, so a comparison takes one step instead of a scan of up to $n$ characters; compiler symbol tables and the Java and Python runtimes use it for that reason. It requires that the strings never change, since one modification would alter every user's copy. C does nothing of the kind at run time. A program that wants it keeps a table of the strings stored so far, usually a hash table, and returns the existing copy when a new string is already there.

<Quiz id="q8" />

## Exercise: which returned strings survive {#exercise-returned-strings}

Each of the three functions below returns a pointer to the text `ok`. Which of them returns a pointer that the caller may use, and which may the caller also write through? What does the program print, and which compiler warning do you expect?

```c title="returns.c"
#include <stdio.h>

const char *f1(void) {
    return "ok";
}

char *f2(void) {
    char s[] = "ok";
    return s;
}

char *f3(void) {
    static char s[] = "ok";
    return s;
}

int main(void) {
    char *p = f3();
    p[0] = 'O';
    printf("%s %s\n", f1(), f3());
    return 0;
}
```

> [!SOLUTION] Show solution
> 1. `f1` returns the address of a literal. A literal has static storage duration, so the pointer stays valid for the whole run. The caller must not write through it, and the return type `const char *` makes the compiler enforce that.
> 2. `f2` returns the address of an automatic array. The array ends when `f2` returns, so the pointer is dangling and any use of it is undefined behaviour. gcc warns that the function returns the address of a local variable, and clang gives a similar warning. `main` never calls `f2`, which is why the program still behaves.
> 3. `f3` returns the address of a static array. It lives for the whole run and is writable, so the caller may both read and write it.
> 4. `main` changes the first character through `p`, and the later call `f3()` returns the same array, so the program prints `ok Ok`.
> 5. That last point is the catch with `f3`: every call shares one buffer, so one caller's change is visible to all, and a second call overwrites what the first returned. Some standard functions, such as `asctime` and `ctime`, return a pointer to a static buffer in the same way. When each caller needs its own copy, the caller passes in a buffer and its size, as `copy_bounded` does, or the function allocates memory with [`malloc`](/dynamic-memory-in-c#ownership) and the caller frees it.

[The next chapter](/string-functions-and-text-processing) turns to the library that works on these strings, `<string.h>` and `<ctype.h>`, and writes the main functions by hand to show how each one walks to the terminator.
