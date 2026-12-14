---
title: "Arrays: Contiguous Storage, Initialization, and Iteration"
slug: "introduction-to-arrays"
date: "2024-07-31T03:00:02.434Z"
updated: "2026-12-13"
description: "An array stores a fixed number of values of one type next to each other in memory. This chapter covers declaring, initialising, counting, iterating, copying and passing arrays, and then multidimensional and variable-length arrays."
tags: [c-programming, arrays, initialization, designated-initializers, sizeof, multidimensional-arrays, row-major-order, variable-length-arrays, memcpy]
series: "c-programming"
series_order: 22
teaches: [array-declaration, array-initialization, partial-initialization-zero-fill, designated-array-initializers, sizeof-element-count, zero-based-indexing, out-of-bounds-ub, multidimensional-arrays, row-major-order, copying-arrays-memcpy, variable-length-arrays, passing-arrays-to-functions]
mentions: [array-to-pointer-conversion, address-calculation-1d-2d, size-t, unsigned-wraparound, sanitizers, memmove, memcmp, memset, static-storage, indeterminate-values, stack-overflow, dynamic-2d-arrays, jagged-arrays, null-terminated-string, struct-assignment-copy, array-adt]
prerequisites: [types-in-c, loops-in-c, how-do-functions-work-in-c, you-cannot-get-it-everywhere-scopes]
merged_from: [introduction-to-arrays, disciplined-storage-arrays, build-your-arrays-differently-too, basic-array-programming-questions]
---

A program that handles the marks of five students could declare `mark0`, `mark1` and so on up to `mark4`, but it could not loop over them, and a class of 200 would need 200 names. An array gives a whole group of values one name and numbers its members, so a loop can visit them all.

This chapter shows how C lays an array out in memory and how to declare, initialise, count, iterate, copy and pass arrays, then covers arrays of arrays and arrays sized at run time.

**Prerequisites:** [Data Types](/types-in-c#sizeof) for `sizeof` and `size_t`, [Loops](/loops-in-c#off-by-one) for `for` loops and off-by-one errors, [Functions and the Call Stack](/how-do-functions-work-in-c#pass-by-value) for pass by value, and [Scope, Lifetime, and Where Variables Live](/you-cannot-get-it-everywhere-scopes#storage-duration) for automatic and static storage.

## Declaring an array {#declaring}

The declaration `int scores[5];` creates one object, an array of five `int` elements. Every element has the same type, and the elements sit next to each other in memory with no gaps between them. If `scores` starts at address 1000 and an `int` takes 4 bytes, element 0 occupies bytes 1000 to 1003, element 1 starts at 1004, and the last element starts at 1016. The whole array takes $5 \times 4 = 20$ bytes.

![Five int cells holding 10 to 50 at addresses 1000 to 1016, indexed 0 to 4, with a dashed cell at 1020 marked one past the end](figures/array-layout.svg)

*Figure 1. int scores[5] at address 1000. Element i starts 4 × i bytes after the start of the array.*

You reach an element with the subscript operator: `scores[i]` designates element `i`, and you can read it or assign to it like any variable. The program below fills the array in a loop, prints it, and asks `sizeof` about it.

```c title="first.c"
#include <stdio.h>

int main(void)
{
    int scores[5];

    for (int i = 0; i < 5; i++)
        scores[i] = 10 * (i + 1);

    printf("scores:");
    for (int i = 0; i < 5; i++)
        printf(" %d", scores[i]);
    printf("\n");

    printf("sizeof scores    = %zu\n", sizeof scores);
    printf("sizeof scores[0] = %zu\n", sizeof scores[0]);
    printf("element count    = %zu\n",
           sizeof scores / sizeof scores[0]);
    return 0;
}
```

```text output-of="first.c"
scores: 10 20 30 40 50
sizeof scores    = 20
sizeof scores[0] = 4
element count    = 5
```

<SeeLink src="verify/see/first.c" label="Step through this in See" />

`sizeof scores` is the size of the whole array, 20 bytes, and dividing by the size of one element gives the element count, an idiom [counting with sizeof](#sizeof-count) returns to.

> [!DEFINITION] Array declaration
> `T name[N];` declares an array of `N` elements of type `T`. For an ordinary array, `N` must be an integer constant expression greater than zero, such as `5` or a [macro](/the-c-preprocessor#object-like-macros) `#define N 5`; a `const int` does not qualify, as [The C Preprocessor](/the-c-preprocessor#macros-vs-alternatives) explains. `T` can be any complete object type: `char`, `double`, a structure, or another array. Arrays whose length is a run-time value are [variable-length arrays](#vla).

The layout gives arrays their main strength and weakness. Reaching `scores[i]` costs the same for every `i`, because the machine computes the address $1000 + 4i$ directly. But the size is fixed when the array is created, and inserting in the middle means shifting every later element. Growable arrays and an array type with insert and delete are built in [Dynamic Memory](/dynamic-memory-in-c) and [Arrays as a data structure](/dsa-arrays).

### Why indexing starts at 0 {#zero-based}

An index in C counts how many elements to skip from the start, so the first element has index 0 and the last element of an `N`-element array has index `N - 1`. With elements of size $s$ bytes and the array at address $B$, element $i$ is at

$$
\text{addr}(a[i]) = B + i \cdot s
$$

For `scores[3]` in Figure 1 that is $1000 + 3 \cdot 4 = 1012$. [The pointer arithmetic chapter](/pointer-arithmetic-and-arrays#subscript-equivalence) shows how C defines `a[i]` in terms of this formula.

**Question.** `double d[8]` starts at address 2000, and a `double` takes 8 bytes. What is the address of `d[5]`, what is `sizeof d`, and what is the largest valid index?

> [!SOLUTION] Show solution
> 1. Element 5 is 5 elements past the start:
>
>    $$
>    2000 + 5 \cdot 8 = 2040
>    $$
>
> 2. The array holds 8 doubles of 8 bytes each, so `sizeof d` is $8 \cdot 8 = 64$.
> 3. Indices run from 0 to $8 - 1 = 7$, so `d[7]` at $2000 + 56 = 2056$ is the last element. Its bytes end at 2063, the last byte of the 64-byte block.

<Quiz id="q1" />

## Initialising an array {#initialization}

A local array declared without an initialiser, like `scores` above, starts with indeterminate values, whatever bytes were in that memory, and reading them before assigning is a bug. An array with static storage duration (declared at file scope or with `static`) starts with every element zero, as [Scope, Lifetime, and Where Variables Live](/you-cannot-get-it-everywhere-scopes#static-storage) explains.

An initialiser is a list of values in braces after `=`. The values go to elements 0, 1, 2 and so on, and the rules for the remaining elements give several shortcuts.

- **Full list.** `int a[5] = {1, 2, 3, 4, 5};` sets every element.
- **Partial list.** `int part[5] = {1, 2};` sets elements 0 and 1, and every element without a value is set to zero, exactly as if the array had static storage.
- **All zeros.** `int zero[5] = {0};` is the partial rule applied with one value. C23 also allows the empty initialiser `{}` for the same purpose.
- **Size from the list.** `int deduced[] = {7, 8, 9};` leaves the size out, and the compiler counts the values, so `deduced` has 3 elements.

Storing values later, as in `scores[0] = 10;`, is assignment, one element at a time. For a local array the initialiser values may be any expressions, such as `{x, x * 2}`, while an array with static storage needs constant expressions.

An initialiser may not contain more values than the array has elements. The C standard requires a diagnostic for `int a[2] = {1, 2, 3};`, but gcc only warns ("excess elements in array initializer") and drops the extra value, so treat that warning as an error. An array also cannot be assigned as a whole: `a = b;` with another array `b` and `a = {1, 2, 3};` both fail to compile, and gcc reports "assignment to expression with array type" for the first. [Copying](#copying) shows the alternatives.

### Designated initialisers {#designated}

When only a few positions matter, as in a lookup table that is mostly zeros, an initialiser can name the index it sets with a designator `[index] =` (since C99). A value without a designator goes to the position after the previous one, and positions that receive no value are zero as before.

![Two arrays: part[5] = {1, 2} gives 1 2 0 0 0; desig[6] = {[1] = 10, [4] = 40, 50} gives 0 10 0 0 40 50](figures/initializers.svg)

*Figure 2. Values from the initialiser in blue and zero-filled elements in grey. In desig, the 50 has no designator, so it goes to index 5, after [4].*

The program below prints each form. The helper `show` takes the length as a separate argument, for reasons [passing arrays](#passing) explains.

```c title="init.c"
#include <stdio.h>

void show(int a[], size_t n)
{
    for (size_t i = 0; i < n; i++)
        printf(" %d", a[i]);
    printf("   (%zu elements)\n", n);
}

int main(void)
{
    int part[5] = {1, 2};
    int zero[5] = {0};
    int deduced[] = {7, 8, 9};
    int desig[6] = {[1] = 10, [4] = 40, 50};
    int sized[] = {[7] = 1};

    printf("part:   "); show(part, 5);
    printf("zero:   "); show(zero, 5);
    printf("deduced:"); show(deduced, sizeof deduced / sizeof deduced[0]);
    printf("desig:  "); show(desig, 6);
    printf("sized:  "); show(sized, sizeof sized / sizeof sized[0]);
    return 0;
}
```

```text output-of="init.c"
part:    1 2 0 0 0   (5 elements)
zero:    0 0 0 0 0   (5 elements)
deduced: 7 8 9   (3 elements)
desig:   0 10 0 0 40 50   (6 elements)
sized:   0 0 0 0 0 0 0 1   (8 elements)
```

The last line shows how the size is chosen when the brackets are empty: the array gets one element more than the largest index that the initialiser sets, so `{[7] = 1}` makes 8 elements.

> [!DEEPER] Going deeper: designator details
> - A designator must be a constant expression within the array's bounds, so `[n] = 1` with a variable `n` does not compile.
> - If two designators name the same element, the later value wins. In `int o[3] = {[1] = 1, [1] = 2};` element 1 is 2, and `-Wextra` warns "initialized field overwritten".
> - gcc and clang accept the range form `[0 ... 4] = 1`, which sets five elements to 1. It is a GNU extension, so `-Wpedantic` reports that ISO C forbids it.
> - Designators combine with [enumerations](/if-you-are-bored-with-if-then-else-just-switch#enums) to build tables indexed by name, such as a `names` array of strings initialised with `{[RED] = "red", [GREEN] = "green"}`, which stays correct if the enumerators are reordered.

**Question.** How many elements does `int w[] = {[2] = 5, 6, [0] = 1};` have, and what are they?

> [!SOLUTION] Show solution
> 1. `[2] = 5` sets element 2. The next value, 6, has no designator, so it goes to element 3.
> 2. `[0] = 1` jumps back and sets element 0. Element 1 receives no value, so it is 0.
> 3. The largest index set is 3, so the array has
>
>    $$
>    3 + 1 = 4 \text{ elements}
>    $$
>
>    and holds 1, 0, 5, 6.

<Quiz id="q2" />

> [!SEE] Practice in See
> - [Initialisers and the missing zeros](see:lesson/array-init) shows a partial list filling the rest of the array with zeros, one step at a time.
> - [Five numbers in a row](see:example/arrays/first-array) is a small array program to step through and watch the cells change.

## Counting elements with sizeof {#sizeof-count}

A literal loop bound such as `i < 5` goes stale when someone changes the declaration to `int scores[6]`. The expression `sizeof a / sizeof a[0]`, met in [Data Types](/types-in-c#sizeof), recomputes the count from the declaration. The compiler evaluates it, so it costs nothing at run time, and many programs wrap it in a [macro](/the-c-preprocessor#function-like-macros) `ARRAY_LEN(a)`, defined as `(sizeof (a) / sizeof (a)[0])`. The result has the unsigned type `size_t`, printed with `%zu`. Comparing it with an `int` index mixes signed and unsigned operands, and gcc's `-Wextra` warns "comparison of integer expressions of different signedness". The comparison is harmless here because `i` never goes negative, but a `size_t` index removes the warning.

Unsigned indices bring back a trap from [Conversions](/type-promotion-in-c#signed-unsigned-comparison) when a loop counts down. In `for (size_t i = n - 1; i >= 0; i--)` the test is always true, and after 0, `i--` wraps to the largest `size_t` value, so `a[i]` reads far outside the array. A correct downward loop tests before it decrements: `for (size_t i = n; i-- > 0; )` visits $n-1$ down to 0 and stops.

> [!WARNING]
> The `sizeof` idiom counts elements only where the name refers to the array itself. Inside a function that received the array as a parameter it gives a wrong answer, as [the section on passing arrays](#passing) shows.

<Quiz id="q3" />

## Walking an array with loops {#iteration}

Most array code is a `for` loop whose index runs from 0 while it is less than the length. These patterns appear in nearly every exam and interview.

- **Accumulate.** Start a sum at 0 and add `a[i]` for every `i`. For an average, divide in floating point, as in `(double)sum / n`, because `sum / n` with two `int` operands truncates.
- **Track an extreme.** Start `max` at `a[0]` and loop from index 1, replacing `max` whenever `a[i]` is larger; the array needs at least one element. Starting `max` at the value 0 instead would give a wrong answer for an all-negative array.
- **Search.** Compare each element with a target and `break` on the first match, remembering its index. Use -1, which no index can be, to mean "not found".
- **Two indices.** To reverse an array in place, start `i` at 0 and `j` at `n - 1`, swap `a[i]` and `a[j]`, and move them towards each other while `i < j`. Each swap fixes two elements, so the loop runs $\lfloor n/2 \rfloor$ times; for `{1, 2, 3, 4, 5}` that is 2 swaps, and the middle element stays where it is.

## Going out of bounds {#out-of-bounds}

C does not check indices. Writing `a[5]` for an `int a[5]` compiles, and the generated code computes $1000 + 5 \cdot 4 = 1020$ and uses whatever is there, in memory that belongs to something else or to nothing.

> [!IMPORTANT] Out-of-bounds access is undefined behaviour
> Reading or writing an element outside `0` to `N - 1` is undefined behaviour: the C standard places no requirement on what happens. A read may return a plausible value, a write may silently change another variable, the program may crash, and an optimising compiler may transform the code on the assumption that the access never happens. A negative index such as `a[-1]` is just as wrong.

The usual cause is an off-by-one loop bound, `<=` where `<` was meant:

```c title="oob.c"
#include <stdio.h>

int main(void)
{
    int a[5] = {1, 2, 3, 4, 5};
    int sum = 0;

    for (int i = 0; i <= 5; i++)   /* bug: should be i < 5 */
        sum += a[i];

    printf("sum = %d\n", sum);
    return 0;
}
```

<SeeLink src="verify/see/oob.c" fault="past the end" label="Step through this in See" />

In See the loop stops at the bad read with a memory error that names the array and the line, instead of printing a sum.

The dangerous part is that such a program often appears to work.

> [!REALRUN] On a real machine
> gcc on x86-64 Linux. Built without optimisation, `oob.c` printed the correct-looking `sum = 15`, because the 4 bytes after the array happened to hold 0. Built with `-O2`, gcc analysed the loop and warned:
>
> ```text
> oob.c:9:17: warning: iteration 5 invokes undefined behavior [-Waggressive-loop-optimizations]
> ```
>
> Built with AddressSanitizer (`-fsanitize=address`), the run stopped at the bad read, and the report pointed at line 9 of `oob.c`. Its key lines:
>
> ```text
> ==2==ERROR: AddressSanitizer: stack-buffer-overflow on address 0x7a14063f0034 ...
> READ of size 4 at 0x7a14063f0034 thread T0
> Address 0x7a14063f0034 is located in stack of thread T0 at offset 52 in frame
>   This frame has 1 object(s):
>     [32, 52) 'a' (line 5) <== Memory access at offset 52 overflows this variable
> ```
>
> The array occupies bytes 32 to 51 of `main`'s stack frame, $52 - 32 = 20$ bytes for five ints, and the read at offset 52 is the first byte after it, `a[5]`.

Compiler warnings catch some cases: with `-Wall` at `-O2`, gcc also reports a constant index such as `a[5]` with "array subscript 5 is above array bounds". AddressSanitizer catches them at run time on the inputs you test, as [Debugging with gdb](/simple-debugging-with-gdb#sanitizers) describes. Writing every loop as `i < n`, with `n` taken from the array, prevents most of them.

An out-of-bounds write is worse than a read. Local arrays usually live on the stack next to other locals and to the data a function needs to return, so writing past an array can change a neighbouring variable or redirect the program, the basis of the stack buffer overflow attacks in [Defensive C](/secure-coding-in-c#buffer-overflow).

> [!NOTE]
> The address one past the end, 1020 in Figure 1, has a special status. A program may compute it, for example as the end marker of a loop, but it may not read or write the element there. [The pointer arithmetic chapter](/pointer-arithmetic-and-arrays#one-past-the-end) explains the rule.

<Quiz id="q4" />

> [!SEE] Practice in See
> - [One past the end](see:lesson/array-past-end) walks the index off the array and shows what is, and is not, there.
> - [Squares table that writes one too many](see:example/bugs/off-by-one-squares) has a `<=` that See catches at the write.
> - [Binary search that looks one past the end](see:example/bugs/binary-search-past-end) hides the same mistake in a search.

## Copying, comparing and filling arrays {#copying}

Since `b = a;` does not compile, copying an array means copying its elements, either with a loop `for (int i = 0; i < n; i++) b[i] = a[i];` or with the byte-counting tools in `<string.h>`:

- `memcpy(dst, src, nbytes)` copies `nbytes` bytes. `memcpy(b, a, sizeof a)` copies the whole of `a`, and `b` must be at least as large. The two regions must not overlap; if they do, the behaviour is undefined.
- `memmove(dst, src, nbytes)` also handles overlapping regions, as if it copied through a temporary buffer, so shifting elements within one array needs it.
- `memcmp(p, q, nbytes)` compares bytes and returns 0 when they are all equal.
- `memset(dst, byte, nbytes)` sets every byte to the same value.

The program below copies `src` into `dst` with `memcpy`, checks the copy with `memcmp`, and shifts `dst` one place right with `memmove(&dst[1], &dst[0], ...)`, after which `dst` holds 1 1 2 3 4. It then fills a third array, `ones`, with `memset`, first with the byte 1 and then with the byte 0. With the byte 1, `ones[0]` comes out as 16843009.

<details><summary>Full program</summary>

```c title="copy.c"
#include <stdio.h>
#include <string.h>

int main(void)
{
    int src[5] = {1, 2, 3, 4, 5};
    int dst[5];
    int ones[5];

    memcpy(dst, src, sizeof src);
    printf("same contents: %d\n",
           memcmp(dst, src, sizeof src) == 0);

    memmove(&dst[1], &dst[0], 4 * sizeof dst[0]);
    printf("after memmove:");
    for (int i = 0; i < 5; i++)
        printf(" %d", dst[i]);
    printf("\n");

    memset(ones, 1, sizeof ones);
    printf("memset to 1: ones[0] = %d\n", ones[0]);
    memset(ones, 0, sizeof ones);
    printf("memset to 0: ones[0] = %d\n", ones[0]);
    return 0;
}
```

```text output-of="copy.c"
same contents: 1
after memmove: 1 1 2 3 4
memset to 1: ones[0] = 16843009
memset to 0: ones[0] = 0
```

</details>

`&dst[1]` is the address of element 1, written with the `&` you know from `scanf`. The `memmove` shifts the first four elements one place right, as an insertion at index 0 would. The same call with `memcpy` would be undefined because the regions overlap, and gcc warns about it. The `memset` result surprises many programmers, because `memset` writes bytes.

**Question.** Why does `memset(ones, 1, sizeof ones)` leave each element at 16843009?

> [!SOLUTION] Show solution
> 1. Each 4-byte `int` receives the byte value 1 in all four bytes, which is `0x01010101` in hexadecimal.
> 2. As a number, each byte contributes 1 times a power of 256:
>
>    $$
>    \begin{aligned}
>    &2^{24} + 2^{16} + 2^{8} + 1\\
>    &= 16777216 + 65536\\
>    &\quad + 256 + 1\\
>    &= 16843009
>    \end{aligned}
>    $$
>
> 3. `memset` therefore sets `int` elements to a chosen value only for 0, and for -1, which makes every bit 1 and so every element -1. For any other value, use a loop.

To test whether two arrays hold the same values, use a loop or `memcmp`. The expression `a == b` compiles, but it compares where the two arrays are, so for two different arrays it is always false; gcc's `-Wall` warns "comparison between two arrays".

> [!DEEPER] Going deeper: when byte tools are not enough
> - `memcmp` compares representations. For `double` arrays it calls `0.0` and `-0.0` different and two identical NaNs equal, the opposite of `==` in both cases, and for structures it also compares padding bytes. Compare such elements one by one.
> - `memset(d, 0, sizeof d)` gives 0.0 in a `double` array on machines with IEEE 754 floating point, which is nearly all, but the C standard does not promise it. An initialiser `{0}` is portable.
> - A structure containing an array can be assigned, and the array is copied with it, as [Structures, typedef, and Unions](/you-need-structures#struct-assignment) shows.

<Quiz id="q5" />

## Passing an array to a function {#passing}

A function such as `sum` must work on arrays of any length, and C makes this possible by passing the location of the array instead of a copy. In the call `sum(v, 5)`, C converts `v` to the address of its first element and passes that address by value. The parameter `int a[]` means "an array of int whose length I will be told", and `a[i]` inside the function reaches the caller's `v[i]`.

![main's v at 1000 to 1016 holding 1 to 5; during sum(v, 5) the parameter a holds 1000 and points to v[0], and n holds 5](figures/array-parameter.svg)

*Figure 3. During sum(v, 5), the parameter a holds 1000, where v starts. No copy of the five ints is made.*

Three consequences follow, and the program below shows the first two.

1. **Changes are visible to the caller.** Assigning to `a[i]` changes the caller's array, as `scale` does. A parameter declared `const int a[]` can only be read; the compiler rejects assignments to `a[i]`.
2. **The length must be passed separately.** `sizeof a` inside the function is the size of an address, 8 bytes on a 64-bit machine, as [Data Types](/types-in-c#sizeof) warned. A size in the brackets, as in `int a[10]`, is ignored by the language: the parameter still has type `int *`, so a call that passes 3 elements compiles and `sizeof` still gives the size of an address. gcc warns when a caller passes a smaller array.
3. **An array cannot be returned.** A function that produces an array fills one that the caller supplies.

```c title="pass.c"
#include <stdio.h>

int sum(const int a[], int n)
{
    int s = 0;
    for (int i = 0; i < n; i++)
        s += a[i];
    return s;
}

void scale(int a[], int n, int k)
{
    for (int i = 0; i < n; i++)
        a[i] *= k;
}

void count_inside(int a[])
{
    printf("inside:  %zu\n", sizeof a / sizeof a[0]);
}

int main(void)
{
    int v[5] = {1, 2, 3, 4, 5};
    printf("in main: %zu\n", sizeof v / sizeof v[0]);
    count_inside(v);
    scale(v, 5, 10);
    printf("v[0] = %d, sum = %d\n", v[0], sum(v, 5));
}
```

```text output-of="pass.c"
in main: 5
inside:  2
v[0] = 10, sum = 150
```

<SeeLink src="verify/see/pass.c" label="Step through this in See" />

In `main` the count is $20 / 4 = 5$. Inside `count_inside` it is $8 / 4 = 2$, the size of an address divided by the size of an `int`. The call `scale(v, 5, 10)` changed the caller's elements, so the sum became $10 \cdot 15 = 150$. In See, a 32-bit machine, an address takes 4 bytes, so `count_inside` prints 1.

> [!REALRUN] On a real machine
> Both major compilers recognise the mistake in `count_inside`. gcc on x86-64 Linux, with `-Wall -Wextra`:
>
> ```text
> pass.c:19:37: warning: ‘sizeof’ on array function parameter ‘a’ will return size of ‘int *’ [-Wsizeof-array-argument]
> ```
>
> clang reports the same warning and a second one:
>
> ```text
> pass.c:19:39: warning: 'sizeof a' will return the size of the pointer, not the array itself [-Wsizeof-pointer-div]
> ```
>
> `int *` is the type "address of an int", a pointer, so the parameter written `int a[]` really has that type.

The conversion of an array to a pointer to its first element is explained in [Pointers in C](/an-introduction-to-pointers#pass-by-address) and [the pointer arithmetic chapter](/pointer-arithmetic-and-arrays#array-parameters). Strings are `char` arrays that carry an end marker instead of a length, as [Strings](/strings-in-c-are-special#null-terminated) explains.

<Quiz id="q6" />

## Multidimensional arrays {#multidimensional}

Tables, matrices and game boards have rows and columns. C builds them by nesting: `int m[2][3];` declares an array of 2 elements, each an array of 3 ints. `m[1]` is the second row, an `int[3]`, and `m[1][2]` is element 2 of that row.

Initialisers follow the nesting. `{{1, 2, 3}, {4, 5, 6}}` gives one inner list per row. The zero-fill rule applies to each row, so `int p[2][3] = {{1}, {4}};` holds the rows 1 0 0 and 4 0 0. Without inner braces the values fill the elements in storage order, so `int q[2][3] = {1, 2, 3, 4};` holds 1 2 3 and 4 0 0, and gcc's `-Wall` warns "missing braces around initializer". Only the first size may be left out: `int r[][3] = {1, 2, 3, 4};` has 2 rows. Designators nest too, as in `{[1][2] = 6}`.

### Row-major order {#row-major}

Memory is a single sequence of bytes, so the six ints must be placed one after another. C stores all of row 0, then all of row 1, an arrangement called row-major order: the last index varies fastest.

![The 2 by 3 grid m with rows 1 2 3 and 4 5 6, and below it the same six ints in one block from 1000 to 1020, row 0 then row 1](figures/row-major.svg)

*Figure 4. int m[2][3] at address 1000. Row m[0] fills bytes 1000 to 1011 and row m[1] follows at 1012.*

For an array `T m[R][C]` at address $B$ with element size $s$, row $i$ starts $i \cdot C$ elements into the block, and element $j$ of that row is $j$ elements further:

$$
\begin{aligned}
\text{addr}(m[i][j]) &= B\\
&\quad + (i \cdot C + j) \cdot s
\end{aligned}
$$

In Figure 4, $m[1][2]$ is at $1000 + (1 \cdot 3 + 2) \cdot 4 = 1020$. The number of columns $C$ appears in the formula and the number of rows $R$ does not. [Arrays as a data structure](/dsa-arrays) works through more address calculations. The program below checks the layout by copying the matrix byte for byte into a one-dimensional array.

<details><summary>Full program</summary>

```c title="matrix.c"
#include <stdio.h>
#include <string.h>

int main(void)
{
    int m[2][3] = {{1, 2, 3}, {4, 5, 6}};
    int flat[6];

    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 3; j++)
            printf("%d ", m[i][j]);
        printf("\n");
    }
    printf("sizeof m = %zu, sizeof m[0] = %zu\n",
           sizeof m, sizeof m[0]);
    printf("rows = %zu, columns = %zu\n",
           sizeof m / sizeof m[0], sizeof m[0] / sizeof m[0][0]);

    memcpy(flat, m, sizeof m);
    printf("in memory:");
    for (int k = 0; k < 6; k++)
        printf(" %d", flat[k]);
    printf("\n");
    return 0;
}
```

```text output-of="matrix.c"
1 2 3 
4 5 6 
sizeof m = 24, sizeof m[0] = 12
rows = 2, columns = 3
in memory: 1 2 3 4 5 6
```

<SeeLink src="verify/see/matrix.c" label="Step through this in See" />

</details>

`sizeof m` is the whole block and `sizeof m[0]` one row, so $24 / 12$ gives 2 rows and $12 / 4$ gives 3 columns. The flat copy shows row-major order.

To pass a matrix to a function, every size except the first must appear in the parameter, as in `void print(int m[][3], int rows)`, because the function needs $C$ to locate `m[i][j]`. Writing `int m[][]` is an error; gcc says a multidimensional array "must have bounds for all dimensions except the first". The [variable-length array](#vla) form makes the column count a parameter too.

> [!DEEPER] Going deeper: loop order and indices that stay in their row
> - With `i` in the outer loop and `j` in the inner one, the loops visit elements in storage order. Swapping them jumps $C \cdot s$ bytes per step, which for matrices larger than the processor's caches is often much slower for the same arithmetic.
> - Each row is an array in its own right. `m[0][5]` has the address of `m[1][2]`, but the index 5 is outside row 0, so the access is undefined behaviour, and optimisers may assume that a column index stays below $C$. [The pointer arithmetic chapter](/pointer-arithmetic-and-arrays#passing-2d) discusses this.
> - Rows of different lengths, called jagged arrays, and matrices whose sizes are known only at run time are built with pointers and [dynamic memory](/dynamic-memory-in-c#dynamic-2d).

**Question.** `int t[3][4]` starts at address 1000 with 4-byte ints. What is the address of `t[2][1]`, and how many bytes does one row take?

> [!SOLUTION] Show solution
> 1. Here $C = 4$ and $s = 4$. One row holds 4 ints, so it takes $4 \cdot 4 = 16$ bytes.
> 2. Rows 0 and 1 come first, then one element of row 2:
>
>    $$
>    \begin{aligned}
>    i \cdot C + j &= 2 \cdot 4 + 1 = 9\\
>    \text{addr}(t[2][1]) &= 1000 + 9 \cdot 4\\
>    &= 1036
>    \end{aligned}
>    $$

<Quiz id="q7" />

> [!SEE] Practice in See
> - [Two-dimensional arrays](see:lesson/array-2d) lays the rows out in memory one after another.
> - [Pascal's triangle in a 2D array](see:example/arrays/pascal-triangle) fills a table whose cell `[i][j]` depends on the row above.
> - [Handing a 2D array to a function](see:example/arrays/passing-2d-arrays) shows why the column count must appear in the parameter.

## Variable-length arrays {#vla}

Sometimes the size is known only at run time, for example the number of rows a user asks for. C99 added variable-length arrays (VLAs): in a block, `int a[n];` with a variable `n` creates an array of `n` elements each time the declaration is reached, and the array disappears at the end of the block like any local variable. `sizeof a` is computed at run time.

VLA syntax also works for parameters. In the full program below, `transpose` declares its parameters as `int r, int c, int a[r][c], int t[c][r]`. The sizes are earlier parameters, which must come before the arrays that use them, so one function handles matrices of every shape.

The key part is the pair of VLA declarations, whose sizes are the function's parameters:

```c
void demo(int rows, int cols)
{
    int m[rows][cols], t[cols][rows];   /* two VLAs */
```

<details><summary>Full program</summary>

```c title="vla.c"
#include <stdio.h>

void transpose(int r, int c, int a[r][c], int t[c][r])
{
    for (int i = 0; i < r; i++)
        for (int j = 0; j < c; j++)
            t[j][i] = a[i][j];
}

void demo(int rows, int cols)
{
    int m[rows][cols], t[cols][rows];   /* two VLAs */

    for (int i = 0; i < rows; i++)
        for (int j = 0; j < cols; j++)
            m[i][j] = 10 * i + j;
    transpose(rows, cols, m, t);
    for (int i = 0; i < cols; i++) {
        for (int j = 0; j < rows; j++)
            printf("%4d", t[i][j]);
        printf("\n");
    }
    printf("sizeof m = %zu, sizeof t = %zu\n", sizeof m, sizeof t);
}

int main(void)
{
    demo(2, 3);
    demo(3, 4);
    return 0;
}
```

```text output-of="vla.c"
   0  10
   1  11
   2  12
sizeof m = 24, sizeof t = 24
   0  10  20
   1  11  21
   2  12  22
   3  13  23
sizeof m = 48, sizeof t = 48
```

</details>

Element `m[i][j]` holds $10i + j$, so row $j$ of `t` lists $j, 10 + j, \ldots$. The same declaration created arrays of two shapes, and `sizeof` followed: $2 \cdot 3 \cdot 4 = 24$ bytes, then $3 \cdot 4 \cdot 4 = 48$.

VLAs have restrictions that lead many projects to avoid them.

- **No failure report.** A local VLA usually lives on the stack, typically limited to 8 MB on Linux. A large `n` overflows it and crashes the program with no error value to check. For sizes that come from input, use [dynamic allocation](/dynamic-memory-in-c#malloc-free), which reports failure.
- **The size must be positive.** A size of zero or less is undefined behaviour.
- **Only in blocks.** A VLA cannot have static storage or file scope; `static int a[n];` gives "storage size of 'a' isn't constant".
- **No initialiser list.** `int a[n] = {0};` does not compile. C23 allows the empty initialiser `int a[n] = {};`, which zeroes every element.
- **Optional support.** C11 made VLAs optional, and a compiler without them defines `__STDC_NO_VLA__`. gcc and clang support them, Microsoft's compiler does not, and gcc's `-Wvla` flags every use. C23 again requires VLA parameter types such as `int a[r][c]`, while local VLA objects stay optional.

> [!DEEPER] Going deeper: sizeof with a side effect
> `sizeof` normally does not evaluate its operand, so `sizeof(fixed[k++])` leaves `k` unchanged. An operand of variable-length array type is the exception noted in [Data Types](/types-in-c#sizeof): its size must be computed at run time, so `sizeof(int[n++])` does increment `n`.

**Question.** A colleague writes `int n; scanf("%d", &n); int buf[n];` to read `n` values. Give two inputs for which this goes wrong, and a fix.

> [!SOLUTION] Show solution
> 1. If the user enters 0 or a negative number, the declaration has undefined behaviour, because a VLA size must be greater than zero. The same happens if `scanf` fails and `n` is never set.
> 2. If the user enters a large value such as 10000000, the array needs
>
>    $$
>    10^7 \cdot 4 = 4 \cdot 10^7 \text{ bytes}
>    $$
>
>    which is about 40 MB, far more than a typical stack of 8 MB, so the program crashes with no chance to report an error.
> 3. A fix checks that `scanf` returned 1 and that `n` lies between 1 and a sensible limit, or allocates with `malloc`, whose null return reports failure ([Dynamic Memory](/dynamic-memory-in-c#malloc-free)).

<Quiz id="q8" />

## Practice: ten classic exercises {#practice}

These ten exercises use the patterns from [walking an array](#iteration). Try each one before opening the solution.

1. Sum of the elements.
2. Average of the elements.
3. Largest element.
4. Smallest element.
5. Reverse the array in place.
6. Search for a value and print its index.
7. Count the even and the odd elements.
8. Copy one array into another.
9. Merge two arrays into a third.
10. Remove duplicates, keeping the first occurrence of each value.

The solution works on `{4, 7, 2, 7, 9, 4, 1}`, with every size taken from the macro `N`, so no array is a VLA. Exercise 10 keeps a count `k` of distinct values found so far and compares each new element with them, so its work grows with the square of the length.

<details><summary>Full program</summary>

```c title="practice.c"
#include <stdio.h>

#define N 7

int main(void)
{
    int a[N] = {4, 7, 2, 7, 9, 4, 1};
    int b[2] = {3, 5};
    int copy[N], merged[N + 2], uniq[N];

    /* 1-4, 7: sum, average, largest, smallest, even and odd counts */
    int sum = 0, max = a[0], min = a[0], even = 0;
    for (int i = 0; i < N; i++) {
        sum += a[i];
        if (a[i] > max) max = a[i];
        if (a[i] < min) min = a[i];
        if (a[i] % 2 == 0) even++;
    }
    printf("sum %d, average %.2f, max %d, min %d\n",
           sum, (double)sum / N, max, min);
    printf("even %d, odd %d\n", even, N - even);

    /* 6: linear search for the first 9 */
    int found = -1;
    for (int i = 0; i < N; i++)
        if (a[i] == 9) { found = i; break; }
    printf("9 found at index %d\n", found);

    /* 8: copy element by element */
    for (int i = 0; i < N; i++)
        copy[i] = a[i];

    /* 5: reverse the copy in place with two indices */
    for (int i = 0, j = N - 1; i < j; i++, j--) {
        int tmp = copy[i];
        copy[i] = copy[j];
        copy[j] = tmp;
    }
    printf("reversed:");
    for (int i = 0; i < N; i++) printf(" %d", copy[i]);
    printf("\n");

    /* 9: merge a and b into a third array */
    for (int i = 0; i < N; i++) merged[i] = a[i];
    for (int i = 0; i < 2; i++) merged[N + i] = b[i];
    printf("merged:");
    for (int i = 0; i < N + 2; i++) printf(" %d", merged[i]);
    printf("\n");

    /* 10: keep the first occurrence of each value */
    int k = 0;
    for (int i = 0; i < N; i++) {
        int seen = 0;
        for (int j = 0; j < k; j++)
            if (uniq[j] == a[i]) { seen = 1; break; }
        if (!seen) uniq[k++] = a[i];
    }
    printf("without duplicates:");
    for (int i = 0; i < k; i++) printf(" %d", uniq[i]);
    printf("\n");
    return 0;
}
```

```text output-of="practice.c"
sum 34, average 4.86, max 9, min 1
even 3, odd 4
9 found at index 4
reversed: 1 4 9 7 2 7 4
merged: 4 7 2 7 9 4 1 3 5
without duplicates: 4 7 2 9 1
```

</details>

## Interview problems {#interview}

These three problems are interview favourites, because each has a short answer that breaks on an edge case.

**Problem 1.** Find the second largest distinct value in `{12, 35, 1, 10, 34, 1}` in one pass. What should the function do for `{7, 7, 7}`?

> [!SOLUTION] Show solution
> 1. Keep the largest value so far, `first`, and the largest value below it, `second`. For each element `x`: if `x > first`, the old `first` becomes `second` and `x` becomes `first`; otherwise, if `x < first` and `x > second`, `x` becomes `second`.
> 2. On the example, the first element sets `first` to 12, and the later changes are
>
>    $$
>    \begin{aligned}
>    x = 35&:\ \text{first} = 35,\\
>    &\quad\ \text{second} = 12\\
>    x = 34&:\ \text{second} = 34
>    \end{aligned}
>    $$
>
>    The values 1, 10 and 1 change nothing, so the answer is 34.
> 3. `{7, 7, 7}` has no second distinct value, so the function must report "none" apart from the result. Using `INT_MIN` as a "not set yet" marker fails when `INT_MIN` is the answer, as in `{5, INT_MIN}`, so keep flags that record whether `first` and `second` have been set.

**Problem 2.** An array holds $n - 1$ distinct numbers taken from 1 to $n$. Find the missing one without a second array. For `{1, 2, 4, 6, 3, 7, 8}`, $n = 8$.

> [!SOLUTION] Show solution
> 1. The numbers 1 to $n$ add up to $n(n+1)/2$, so the missing number is that total minus the sum of the array:
>
>    $$
>    \begin{aligned}
>    \tfrac{8 \cdot 9}{2} &= 36\\
>    1+2+4+6+3+7+8 &= 31\\
>    36 - 31 &= 5
>    \end{aligned}
>    $$
>
> 2. With a 32-bit `int`, $n(n+1)$ exceeds $2^{31} - 1 = 2147483647$ once $n$ reaches 46341, and signed overflow is undefined. Compute in `long long`, or XOR together all numbers from 1 to $n$ and all array elements: each present number appears twice and cancels, since $x \oplus x = 0$, leaving the missing one, and XOR cannot overflow.

**Problem 3.** Remove duplicates from the sorted array `{1, 1, 2, 3, 3, 3, 4}` in place, and return the new length.

> [!SOLUTION] Show solution
> 1. In a sorted array equal values are adjacent, so each element only needs comparing with the last value kept. Keep a write index `k`, starting at 1 because `a[0]` is always kept.
> 2. For `i` from 1 to $n - 1$: if `a[i]` differs from `a[k - 1]`, copy it to `a[k]` and increase `k`.
> 3. `a[0]` = 1 is kept, and the values 2, 3 and 4 each differ from the last kept value once, so
>
>    $$
>    k = 1 + 3 = 4
>    $$
>
>    and the first four elements hold 1, 2, 3, 4; elements from index `k` on are leftovers. Each element is examined once, so the work grows linearly with $n$, against the square of $n$ for the unsorted method in the practice program.

## Exercise: a running maximum {#exercise}

Write a function `running_max` that takes `const int a[], int out[], int n`, returns nothing and stores in `out[i]` the largest of `a[0]` to `a[i]`. For `{3, 1, 4, 1, 5, 9, 2, 6}` it should produce `{3, 3, 4, 4, 5, 9, 9, 9}`. Then answer: may the caller pass the same array as both `a` and `out`?

> [!SOLUTION] Show solution
> 1. `out[0]` is `a[0]`. For each later `i`, the running maximum is either the previous one or the new element. Writing $m_i$ for `out[i]` and $a_i$ for `a[i]`:
>
>    $$
>    m_i = \max(m_{i-1},\ a_i)
>    $$
>
> 2. One loop from 1 to $n - 1$ computes it with the [extreme-tracking pattern](#iteration). The `const` on `a` documents that the function only reads it, and `n` comes from the caller because `sizeof` cannot recover it.
> 3. Passing one array as both arguments works here, because step $i$ reads `a[i]` before writing `out[i]` and never reads an earlier `a[j]` again. The `const` does not forbid the call; it only stops the function from writing through `a`.

Every array in this chapter was reached through an index. [Pointers in C](/an-introduction-to-pointers) introduces the addresses that an array parameter holds, and [the pointer arithmetic chapter](/pointer-arithmetic-and-arrays) shows that `a[i]` is defined as an address plus an offset.
