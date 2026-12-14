---
title: "Dynamic Memory: malloc, calloc, realloc, and free"
slug: "dynamic-memory-in-c"
date: "2024-03-11T10:05:25.847Z"
updated: "2026-12-13"
description: "How a C program asks for memory while it runs, resizes it and gives it back, and how to build heap arrays, arrays of structures, two-dimensional tables and a growable array whose pushes cost constant time on average."
tags: [c-programming, dynamic-memory, malloc, calloc, realloc, free, heap, dynamic-array, amortized-analysis]
series: "c-programming"
series_order: 29
teaches: [heap-allocation, malloc, calloc, realloc, free, sizeof-star-p-idiom, null-check, realloc-temp-pattern, ownership-and-lifetime, returning-heap-memory, heap-arrays-of-structs, dynamic-2d-arrays, jagged-arrays, growable-array]
mentions: [storage-duration, automatic-storage, static-storage, process-memory-layout, void-pointer, size-t, dangling-pointer, pointer-to-pointer, out-parameter, arrow-operator, struct-assignment-copy, flexible-array-member, variable-length-arrays, integer-overflow, address-sanitizer, memory-leak, double-free, use-after-free, amortized-analysis, linked-list]
prerequisites: [an-introduction-to-pointers, pointer-arithmetic-and-arrays, const-void-and-invalid-pointers, you-need-structures, you-cannot-get-it-everywhere-scopes]
merged_from: [dynamic-memory-in-c, need-more-memory-dynamic-memory-to-the-rescue, i-can-do-it-all-struct-array-dynamic-allocation-pointer-arithmetic, basic-dynamic-memory-allocation-programming-questions, bigger-example-3-dynamic-array]
---

The objects in the programs so far have had two limits. Their sizes were mostly fixed when the program was compiled, so a local array `int a[100]` always holds 100 elements, and a local object disappears when its function returns. A program that reads a list of numbers does not know how many will arrive, and a function that builds a table for its caller needs that table to survive the return.

C solves both problems with four functions declared in `<stdlib.h>`: `malloc`, `calloc`, `realloc` and `free`. This chapter covers them, the habits that keep their use correct, and the structures built from them, ending with a growable array.

**Prerequisites:** [Pointers in C](/an-introduction-to-pointers) for addresses and pointers to pointers; [Pointer Arithmetic, Arrays and Two-Dimensional Arrays](/pointer-arithmetic-and-arrays) for `p[i]` and row pointers; [const, void and invalid pointers](/const-void-and-invalid-pointers) for `void *` and dangling pointers; [Structures, typedef, and Unions](/you-need-structures) for `struct` and `->`; [Scope, Lifetime, and Where Variables Live](/you-cannot-get-it-everywhere-scopes) for storage duration and the stack and heap regions.

## A third kind of lifetime {#allocated-storage}

[Scope, Lifetime, and Where Variables Live](/you-cannot-get-it-everywhere-scopes#storage-duration) described two storage durations: automatic, for a local variable that lives until its block ends, and static, for a global that lives for the whole run. The C standard defines a third, allocated storage duration. An allocated object begins to exist when the program calls an allocation function and ends when the program passes its address to `free`, tied to no function and no block, and its size can be any value computed at run time. The C standard does not say where allocated objects live. On Linux and other common systems they come from a region called the heap, which sits above the program's global data and well below the stack ([the process memory layout](/you-cannot-get-it-everywhere-scopes#memory-layout)), and which the C library manages on the program's behalf.

So a function can create an object and return its address, and the object outlives the function's frame:

| duration | begins | ends | size set |
|---|---|---|---|
| automatic | block entry | block exit | compile time |
| static | program start | program end | compile time |
| allocated | allocation call | `free` | run time |

A variable length array is the one automatic object whose size is set at run time. Nothing frees an allocated object automatically: if the program loses every copy of its address before calling `free`, the memory stays reserved until the program exits. That is a memory leak, one of the heap bugs that [Memory Bugs](/memory-leaks-can-leave-you-broke#memory-leaks) covers.

## malloc and free {#malloc-free}

The basic pair is declared as `void *malloc(size_t size);` and `void free(void *ptr);`. `malloc(size)` reserves a block of `size` bytes and returns the address of its first byte, or a null pointer if it cannot. `free(ptr)` gives the block back so that a later allocation can reuse it. The type `size_t` is the unsigned type that `sizeof` produces, described in [Data Types](/types-in-c#size-t).

The program below reads a count, allocates that many `int`s, fills them with squares, prints them and frees the block.

```c title="squares.c"
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    int n;
    if (scanf("%d", &n) != 1 || n <= 0) {
        fprintf(stderr, "need a positive count\n");
        return 1;
    }
    int *a = malloc(n * sizeof *a);
    if (a == NULL) {
        fprintf(stderr, "out of memory\n");
        return 1;
    }
    for (int i = 0; i < n; i++)
        a[i] = i * i;
    for (int i = 0; i < n; i++)
        printf("%d ", a[i]);
    printf("\n");
    free(a);
    a = NULL;
    return 0;
}
```

Given the input 5, it prints `0 1 4 9 16`. With a 4-byte `int`, the call asks for $5 \times 4 = 20$ bytes. Suppose `malloc` returns 5000. Then `a[0]` is the `int` at 5000, `a[1]` the one at 5004, and `a[4]` the one at 5016, by exactly the pointer arithmetic of [the earlier chapter](/pointer-arithmetic-and-arrays#subscript-equivalence). A heap block used through an `int *` behaves like an array of `int`.

Four details of this program are habits worth copying.

1. **No cast.** `malloc` returns `void *`, which C converts to any object pointer type without a cast, as [void pointers](/const-void-and-invalid-pointers#void-pointers) explains. C++ requires the cast `(int *)malloc(...)`. In C it adds noise, and in older C it could hide a missing `#include <stdlib.h>`, because an undeclared `malloc` was assumed to return `int`, which can truncate a 64-bit pointer.
2. **`sizeof *a` instead of `sizeof(int)`.** The size follows the pointer that receives the block, so the line stays correct if `a` later becomes a `long *` or a structure pointer. `sizeof` does not evaluate its operand (unless it has a variable length array type), so `*a` is never followed and is safe before `a` has a value.
3. **Check for `NULL`** before the first use, because writing through the null pointer of a failed allocation is undefined behaviour.
4. **Free exactly once, then forget the address.** After `free(a)`, `a` still holds 5000, now a [dangling pointer](/const-void-and-invalid-pointers#dangling-pointers). Setting `a = NULL` makes an accidental later use fault immediately on common systems instead of quietly reading reused memory ([use after free](/memory-leaks-can-leave-you-broke#use-after-free)), and makes an accidental second `free(a)` harmless, since `free(NULL)` does nothing.

> [!DEFINITION] The rules of malloc and free
> `malloc(size)` returns a pointer to a new object of `size` bytes, or a null pointer on failure. The contents are indeterminate: a fresh block can hold leftovers, so printing `a[0]` before storing into it is a bug even if it prints 0 on your machine ([Reading uninitialised heap memory](/memory-leaks-can-leave-you-broke#uninitialized)). The pointer is suitably aligned for any object type with a fundamental alignment. `free(ptr)` ends the lifetime of the object; `ptr` must be a null pointer, in which case nothing happens, or exactly a value returned by an allocation function (`malloc`, `calloc`, `realloc` or `aligned_alloc`) that has not already been freed. Any other argument is undefined behaviour.

**Question.** A programmer writes `double *d = malloc(10 * sizeof(int));` to hold 10 doubles. What goes wrong on a machine with a 4-byte `int` and an 8-byte `double`, and how does the `sizeof *d` idiom prevent it?

> [!SOLUTION] Show solution
> 1. The block holds 40 bytes, while 10 doubles need 80:
>
>    $$
>    \begin{aligned}
>    \text{have} &= 10 \times 4 = 40\\
>    \text{need} &= 10 \times 8 = 80
>    \end{aligned}
>    $$
>
> 2. `d[0]` to `d[4]` fit in the 40 bytes. `d[5]` starts at byte 40, past the end of the block, so writing `d[5]` to `d[9]` is a heap buffer overflow, which is undefined behaviour and may corrupt the allocator's own records.
> 3. With `malloc(10 * sizeof *d)` the size is 10 times the size of whatever `d` points to, 80 bytes for `double`. The type is written once, in the declaration of `d`, and the allocation cannot disagree with it.

> [!DEEPER] Going deeper: zero-size requests, alignment and why free needs no size
> - `malloc(0)` returns either a null pointer or a unique pointer that must not be dereferenced; which one is implementation-defined. The GNU C library returns a non-null pointer, which must still be freed.
> - "Suitably aligned" means a multiple of `_Alignof(max_align_t)`, 16 on x86-64 Linux, so one block can hold any type.
> - `free` takes only a pointer, so the allocator must remember each block's size; typical allocators, including the GNU C library's, keep it in a small header just before the returned address. `free(a + 1)` would read a header that is not there, one reason the C standard makes it undefined ([invalid free](/memory-leaks-can-leave-you-broke#double-free)). [Writing Your Own malloc and free](/bigger-example-1-custom-memory-allocator#pool-and-header) builds such an allocator.
> - On Linux a large `malloc` can succeed even when memory is short, because the kernel supplies pages only when they are first touched ([demand paging](/demand-paging-and-copy-on-write#demand-paging)). The `NULL` check still catches failures the allocator can see, such as an impossible size.

> [!SEE] Practice in See
> - [malloc gives you a heap block](see:lesson/heap-malloc) shows the new block appear and the pointer reach it.
> - [malloc(n) for n ints](see:example/bugs/malloc-forgot-sizeof) asks for bytes where it meant ints; See stops the overflowing write.
> - [calloc zeroes, malloc does not](see:lesson/heap-calloc) sets a fresh `malloc` block, leftovers and all, beside a zeroed one.

<Quiz id="q1" />

<Quiz id="q2" />

## calloc: a zeroed array with an overflow check {#calloc}

`calloc` takes the element count and the element size as separate arguments, `void *calloc(size_t nmemb, size_t size);`, allocates an array of `nmemb` objects of `size` bytes each, and sets every byte to zero. `calloc(5, sizeof(int))` gives 20 zero bytes, so all five `int`s read as 0. Freeing works as for `malloc`.

The separate arguments matter for a second reason. The product `n * sizeof(int)` is computed in `size_t`, an unsigned type, and unsigned arithmetic wraps around: a result too large for 64 bits silently loses its high bits. `calloc` multiplies internally and returns a null pointer if the true product does not fit, as the C standard requires (explicitly since C23). A hand-written `malloc(n * size)` gets the wrapped number and has no way to know.

```c title="wrap.c"
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    size_t n; /* an element count read at run time */
    if (scanf("%zu", &n) != 1)
        return 1;
    size_t bytes = n * sizeof(int);
    printf("n * 4 = %zu bytes\n", bytes);

    int *m = malloc(bytes);
    printf("malloc: %s\n", m ? "a block" : "NULL");
    int *c = calloc(n, sizeof(int));
    printf("calloc: %s\n", c ? "a block" : "NULL");

    int *z = calloc(4, sizeof *z);
    if (z != NULL)
        printf("zeroed: %d %d %d %d\n",
               z[0], z[1], z[2], z[3]);
    free(m);
    free(c);
    free(z);
    return 0;
}
```

With the input 5, both allocations succeed with 20 bytes. Now feed it $n = 2^{62} + 1$, which is 4611686018427387905. On a machine with a 64-bit `size_t`, the product wraps:

$$
\begin{aligned}
4n &= 2^{64} + 4\\
4n \bmod 2^{64} &= 4
\end{aligned}
$$

The program prints `n * 4 = 4 bytes`, `malloc: a block`, `calloc: NULL` and `zeroed: 0 0 0 0`. `malloc` got a request for 4 bytes and succeeded, so code that trusted `n` would write far beyond a block holding one `int`.

> [!REALRUN] On a real machine
> A variant of `wrap.c` that writes `m[0]` and `m[1]` after the `malloc`, built with gcc and AddressSanitizer on x86-64 Linux (report shortened at `...`, paths cut to the file name):
>
> ```text
> $ gcc -fsanitize=address -g -o wrap_write wrap_write.c
> $ echo 4611686018427387905 | ./wrap_write
> ==2==ERROR: AddressSanitizer: heap-buffer-overflow ...
> WRITE of size 4 at 0x7953591e0014 thread T0
>     #0 0x64d43c04e44e in main wrap_write.c:13
> ...
> 0x7953591e0014 is located 0 bytes after 4-byte region [0x7953591e0010,0x7953591e0014)
> ```
>
> The 4-byte region is the whole block `malloc` returned, and line 13 is the write to `m[1]`. Without the sanitizer the program printed `1 2` and exited normally, so the overflow went unnoticed. [Sanitizers](/simple-debugging-with-gdb#sanitizers) introduces them.

When you must use `malloc` for an array, check before multiplying: if `n > SIZE_MAX / sizeof *p`, the product would not fit and the request should be treated as failed. `SIZE_MAX` is defined in `<stdint.h>`. [Integer overflow in sizes and checks](/secure-coding-in-c#integer-overflow) treats such overflows as the security bugs they often are.

**Interview question.** Is `calloc(n, size)` the same as `malloc(n * size)` followed by `memset` to zero?

> [!SOLUTION] Show solution
> 1. When both succeed the result is the same, $n \times \text{size}$ zero bytes. When the product overflows, `calloc` returns `NULL`, while `malloc(n * size)` may succeed with the wrapped, smaller number, and `memset` then clears only that small block.
> 2. Speed can differ. Large blocks often come straight from the operating system as pages already filled with zeros, so `calloc` can skip the clearing that `memset` always does.
> 3. All-bits-zero is 0 for every integer type. It is also 0.0 for IEEE 754 doubles and the null pointer on every common platform, but the C standard guarantees neither, so portable code assigns `0.0` and `NULL` explicitly.

<Quiz id="q3" />

## realloc: growing and shrinking a block {#realloc}

A program that reads values until the input ends cannot know the final count in advance. It allocates some space and, when that fills up, asks for a larger block with `realloc`, declared as `void *realloc(void *ptr, size_t size);`. `realloc(ptr, size)` returns a pointer to a block of `size` bytes whose first bytes, up to the smaller of the old and new sizes, hold the old contents; any new bytes are indeterminate. Figure 1 shows the two ways the library can do this: extend the block where it is, or copy the contents to a new block and free the old one.

![Before: a holds 5000 with 10, 20, 30. Case A: next bytes free, the block grows in place and realloc returns 5000. Case B: next bytes in use, realloc copies 10, 20, 30 to a new block at 6000, frees 5000 and returns 6000.](figures/realloc-move.svg)

*Figure 1. realloc either extends the block in place or moves it, and the caller cannot choose which.*

The caller cannot tell in advance which case will happen, so after every successful call it must use only the returned pointer and treat the old pointer, and any saved pointer into the old block such as `&a[2]`, as dangling.

If `realloc` fails, it returns a null pointer and leaves the old block allocated and unchanged. So the obvious line `a = realloc(a, 6 * sizeof *a);` is a bug: on failure the null result overwrites `a`, the only copy of the old block's address, so the block leaks and its data is lost. The correct pattern keeps the result in a temporary until it is known to be good.

```c title="grow.c"
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    int *a = malloc(3 * sizeof *a);
    if (a == NULL)
        return 1;
    a[0] = 10; a[1] = 20; a[2] = 30;

    int *tmp = realloc(a, 6 * sizeof *a);
    if (tmp == NULL) {
        free(a); /* a is still valid here */
        return 1;
    }
    a = tmp;
    a[3] = 40; a[4] = 50; a[5] = 60;

    for (int i = 0; i < 6; i++)
        printf("%d ", a[i]);
    printf("\n");
    free(a);
    return 0;
}
```

<SeeLink src="verify/see/grow.c" label="Step through this in See" />

It prints `10 20 30 40 50 60`: `realloc` carried over the first three values, and the last three were stored after the call.

Two special cases complete the rules. `realloc(NULL, size)` behaves exactly like `malloc(size)`, so a growing buffer can start as a null pointer, as the growable array below does. `realloc(ptr, 0)` is a trap: in C17 whether it frees the block and what it returns are implementation-defined, and C23 makes it undefined. The GNU C library frees the block and returns `NULL`. To release a block, call `free`.

> [!REALRUN] On a real machine
> A program doubled a block of `int`s from 1 element to $2^{20}$, with a small block allocated right after it, and recorded the address before and after each `realloc`. It saved the old address as a `uintptr_t` before the call, because after a successful call even comparing the old pointer is undefined. Selected lines from a gcc build on x86-64 Linux with the GNU C library:
>
> ```text
>        2 ints: 0x5be910423010 -> 0x5be910423010 in place
>        4 ints: 0x5be910423010 -> 0x5be910423010 in place
>        8 ints: 0x5be910423010 -> 0x5be910424060 moved
>       16 ints: 0x5be910424060 -> 0x5be910424060 in place
> ...
>    16384 ints: 0x5be910424060 -> 0x5be910424060 in place
>    32768 ints: 0x5be910424060 -> 0x792cf816f010 moved
>    65536 ints: 0x792cf816f010 -> 0x792cf812e010 moved
> ```
>
> The first request, 4 bytes, got a chunk with room for 24, so growing to 8 and 16 bytes needed no work. At 32 bytes the small neighbour was in the way and the block moved; in its new place it grew in place up to 64 KiB. From 128 KiB (32768 ints) the library takes memory straight from the operating system, and every growth moved the block. An AddressSanitizer build moved it at every step, because that allocator never grows a block in place.

**Question.** `a` holds 5000 and points to 3 ints. After `int *tmp = realloc(a, 6 * sizeof *a);` succeeds and returns 5000, may the program keep using `a` without the assignment `a = tmp;`?

> [!SOLUTION] Show solution
> 1. The C standard says that a successful `realloc` deallocates the old object and returns a pointer to a new one. That holds even when both addresses are 5000:
>
>    $$
>    \begin{aligned}
>    \texttt{tmp} &= 5000 \text{ (new)}\\
>    \texttt{a} &= 5000 \text{ (freed)}
>    \end{aligned}
>    $$
>
> 2. The value in `a` is therefore indeterminate, and using it is undefined behaviour, even though it would happen to work here on most machines.
> 3. The next run may take case B of Figure 1, where `a` really does point at freed memory. Always assign the checked result back.

> [!SEE] Practice in See
> - [realloc grows an array](see:lesson/heap-realloc) shows the old contents carried into the bigger block.
> - [Losing the block when realloc fails](see:example/bugs/realloc-lost) assigns the result straight back to the only pointer; watch it become null.
> - [A pointer into a growing array](see:example/bugs/dangling-after-realloc) keeps an element's address across a move.

<Quiz id="q4" />

<Quiz id="q5" />

## Who frees it: ownership and returning heap memory {#ownership}

A heap block can be created in one function and freed in another, so a program needs a rule for which part of the code is responsible for each block, its owner. The owner frees the block exactly once, and nobody uses it afterwards.

The common case is a function that allocates for its caller. A function cannot return a pointer to its own local array, which dies at the return, but a heap block has no such limit. The function below builds an array on the heap, hands it to the caller through an out-parameter, a pointer to the caller's pointer, as in [pointers to pointers](/an-introduction-to-pointers#pointer-to-pointer), and reports success or failure in its return value.

```c title="owner.c"
#include <stdio.h>
#include <stdlib.h>

/* On success stores a new array in *out and
   returns 0. The caller must free the array. */
int make_range(int n, int **out) {
    int *p = malloc(n * sizeof *p);
    if (p == NULL)
        return -1;
    for (int i = 0; i < n; i++)
        p[i] = i * 10;
    *out = p;
    return 0;
}

int main(void) {
    int *r = NULL;
    if (make_range(5, &r) != 0)
        return 1;
    printf("%d %d %d\n", r[0], r[1], r[4]);
    free(r);
    return 0;
}
```

<SeeLink src="verify/see/owner.c" label="Step through this in See" />

It prints `0 10 40`. Figure 2 follows the block's address. During the call, `make_range`'s `p` holds 5000 and `out` holds 9000, the address of `main`'s `r`, so `*out = p` stores 5000 into `r`. At the return the frame disappears with `p`, but the block at 5000 is untouched and `r` still points at it.

![Inside make_range, p holds 5000 and points at the heap block 0 10 20 30 40; after the return, make_range's frame is gone and main's r holds 5000, pointing at the unchanged block.](figures/heap-outlives-call.svg)

*Figure 2. The frame of the allocating function disappears at the return; the heap block stays until someone frees it.*

The address can pass up through any number of frames; exactly one function at the end of the chain calls `free`. C has no garbage collector and no type that records ownership, so the rule lives in conventions:

- A function that returns a new block says so, as `make_range` does, and the caller frees it. `strdup`, which copies a string into a new block (standard since C23, long available on POSIX systems), works this way.
- A type that needs several allocations comes with create and destroy functions, and callers never free its parts directly; the growable array below has `vec_free`.
- A function that only uses a block it was given does not free it; a `const` pointer parameter makes this visible.

[Ownership: deciding who frees a block](/memory-leaks-can-leave-you-broke#ownership) in the next chapter extends these into a complete set of conventions.

**Interview question.** Name three ways for a function to give its caller an array of values whose length it decides, and say who frees the memory in each.

> [!SOLUTION] Show solution
> 1. Return a heap block, as in `int *make(int n)`, or store it through an out-parameter, as `make_range` does. The caller frees it.
> 2. Let the caller pass its own buffer and size, as in `int fill(int *buf, size_t cap)`. The function frees nothing; the caller frees the buffer if it came from the heap.
> 3. Return a pointer to a `static` array in the function. Nobody frees it, but every call reuses the same fixed-size array, so a second call overwrites the first result.

<Quiz id="q6" />

## Structures on the heap {#heap-structs}

A structure is allocated like any other object. `Person *p = malloc(sizeof *p);` reserves one, and its members are reached with `->`, as [Structures, typedef, and Unions](/you-need-structures) showed. An array of $n$ structures is one block of `n * sizeof *people` bytes. `sizeof` of a structure already includes any padding, so `people[i]` and `(people + i)->age` land on the right element. If a `Point3D` of three floats is 12 bytes and the block starts at 5000, `pts[2]` starts at $5000 + 2 \times 12 = 5024$.

A structure often owns further heap blocks through pointer members. Below, each `Person` holds a `char *name` with its own block, so the program makes four allocations: one for the array and one per name.

<details><summary>Full program</summary>

```c title="people.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *name;
    int age;
} Person;

int main(void) {
    const char *src[] = {"Ada", "Brian", "Grace"};
    int n = 3, made = 0;
    Person *people = malloc(n * sizeof *people);
    if (people == NULL)
        return 1;
    for (; made < n; made++) {
        size_t len = strlen(src[made]);
        people[made].name = malloc(len + 1);
        if (people[made].name == NULL)
            break;
        memcpy(people[made].name, src[made], len + 1);
        people[made].age = 20 + made;
    }
    for (int i = 0; i < made; i++)
        printf("%s is %d\n", people[i].name,
               people[i].age);
    for (int i = 0; i < made; i++)
        free(people[i].name);
    free(people);
    return made == n ? 0 : 1;
}
```

</details>

<SeeLink src="verify/see/people.c" label="Step through this in See" />

It prints `Ada is 20`, `Brian is 21` and `Grace is 22`. Three points in it apply to every nested allocation.

1. Each name needs `len + 1` bytes for its terminating `'\0'` ([Strings](/strings-in-c-are-special#null-terminated)), which copying `len + 1` bytes with `memcpy` brings along.
2. The inner blocks are freed before the outer one, because the pointers to the names live inside the array and cannot be read after `free(people)`.
3. If an allocation fails halfway, `made` counts the names that exist, and the same cleanup loops free exactly those, so nothing leaks.

> [!DEEPER] Going deeper: shallow copies and flexible array members
> - Structure assignment copies the members ([Copying a structure with =](/you-need-structures#struct-assignment)), so after `Person b = people[0];` the member `b.name` holds the same address as `people[0].name` and both share one name block. Changing the name through one changes the other, and freeing both is a [double free](/memory-leaks-can-leave-you-broke#double-free). A deep copy allocates a new block for `b.name` and copies the characters.
> - A structure whose last member is an array of unspecified size, such as `struct str { size_t len; char data[]; };`, has a flexible array member. `sizeof(struct str)` counts only the fixed part and padding, and `malloc(sizeof(struct str) + n)` makes one block with room for `n` characters in `data`, released by a single `free`.

## Two-dimensional arrays on the heap {#dynamic-2d}

A table whose shape is known only at run time can be built in two ways, shown in Figure 3. They differ in the number of allocations, in whether rows may differ in length, and in how elements are addressed.

![Part A: t holds 5000, an array of three row pointers 5100, 5200 and 5300, each pointing at a separately allocated row of length 1, 2 and 3. Part B: g holds 6000, the start of one block of twelve ints stored row after row; element (1, 2), index 6, is at 6024.](figures/two-d-layouts.svg)

*Figure 3. Row pointers allow rows of different lengths; one block keeps the whole table contiguous.*

### An array of row pointers {#row-pointers}

The first way allocates an array of `rows` pointers and then one block per row. The result has type `int **`, and `t[i][j]` works in two steps: `t[i]` reads a pointer from the pointer array, and `[j]` indexes the row it leads to. [Why int ** is not a 2-D array](/pointer-arithmetic-and-arrays#int-pp-vs-2d) explained why this needs real pointers to exist, and here they do.

Because each row is its own block, the rows may have different lengths. Such a table is called a jagged array. The program below stores the first five rows of Pascal's triangle, where row $i$ has $i + 1$ entries and each inner entry is the sum of the two entries above it.

<details><summary>Full program</summary>

```c title="jagged.c"
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    int rows = 5;
    int **t = malloc(rows * sizeof *t);
    if (t == NULL)
        return 1;
    for (int i = 0; i < rows; i++) {
        t[i] = malloc((i + 1) * sizeof *t[i]);
        if (t[i] == NULL) {
            while (i > 0)
                free(t[--i]);
            free(t);
            return 1;
        }
        t[i][0] = t[i][i] = 1;
        for (int j = 1; j < i; j++)
            t[i][j] = t[i - 1][j - 1] + t[i - 1][j];
    }
    for (int i = 0; i < rows; i++) {
        for (int j = 0; j <= i; j++)
            printf("%d ", t[i][j]);
        printf("\n");
    }
    for (int i = 0; i < rows; i++)
        free(t[i]);
    free(t);
    return 0;
}
```

</details>

<SeeLink src="verify/see/jagged.c" label="Step through this in See" />

It prints the rows `1`, `1 1`, `1 2 1`, `1 3 3 1` and `1 4 6 4 1`. Note the two sizes: `sizeof *t` is the size of an `int *`, for the pointer array, and `sizeof *t[i]` the size of an `int`, for a row; the `sizeof *p` idiom prevents the classic bug of mixing them up. If row 3 fails to allocate, the `while` loop frees rows 2, 1 and 0 and then the pointer array, so the failure path leaks nothing.

This layout costs $\text{rows} + 1$ allocations and as many calls to `free`, plus one pointer per row, and the rows may lie far apart in memory.

### One contiguous block {#contiguous-2d}

The second way allocates all `rows * cols` elements as one block and computes positions itself. Element $(i, j)$ of a table stored row after row (row-major order) is at index $i \times \text{cols} + j$, so if `a` holds the result of `malloc(rows * cols * sizeof *a)` the element is `a[i * cols + j]`. In Figure 3 the block starts at 6000 and has 4 columns of 4-byte ints, so element $(1, 2)$ has index $1 \times 4 + 2 = 6$ and

$$
\begin{aligned}
\text{address} &= 6000 + 4 \cdot 6\\
&= 6024
\end{aligned}
$$

One allocation and one `free` handle the whole table, and walking it row by row touches memory in order, which suits the processor's caches. The price is that every row has the same length.

> [!DEEPER] Going deeper: a pointer to a row of run-time length
> C99 added variable length arrays, covered in [Arrays](/introduction-to-arrays#vla), and with them pointer types whose array length is a run-time value. A pointer to a row of `cols` ints, `int (*g)[cols]`, lets the compiler do the index arithmetic for a single block, so `g[i][j]` works. The allocation writes `sizeof(int[cols])` instead of `sizeof *g`, because a `sizeof` operand of variable length array type is evaluated, and `g` has no value yet:
>
> ```c title="grid.c"
> #include <stdio.h>
> #include <stdlib.h>
>
> int main(void) {
>     int rows = 3, cols = 4;
>     int (*g)[cols] = malloc(rows * sizeof(int[cols]));
>     if (g == NULL)
>         return 1;
>     for (int i = 0; i < rows; i++)
>         for (int j = 0; j < cols; j++)
>             g[i][j] = 10 * i + j;
>     printf("g[2][3] = %d, sizeof *g = %zu\n", g[2][3], sizeof *g);
>     free(g);
>     return 0;
> }
> ```
>
> It prints `g[2][3] = 23, sizeof *g = 16`: `*g` is one row of four ints, so `sizeof *g` is computed at run time as 16, after `g` has a value. C11 made variable length arrays optional; C23 requires these pointer types again, though local arrays of this kind remain optional. gcc and clang support both.

A third arrangement combines the two: one block for the elements plus a small array of row pointers set to `&a[i * cols]`, which keeps the `t[i][j]` syntax with only two allocations.

**Question.** For a table of 3 rows and 4 columns of 4-byte ints on a machine with 8-byte pointers, how many bytes does each layout allocate, and how many calls to `free` does each need?

> [!SOLUTION] Show solution
> 1. The elements take the same space in both layouts:
>
>    $$
>    3 \times 4 \times 4 = 48 \text{ bytes}
>    $$
>
> 2. The row-pointer layout adds an array of 3 pointers:
>
>    $$
>    48 + 3 \times 8 = 72 \text{ bytes}
>    $$
>
>    It is spread over 4 blocks, one for the pointers and one per row, so it needs 4 calls to `free`, rows first.
> 3. The single block takes 48 bytes and needs 1 call to `free`.
> 4. Each block also carries an allocator header, typically 8 to 16 bytes, which adds up over many small rows.

<Quiz id="q7" />

## Project: a growable array {#growable-array}

The patterns so far combine into an array that grows as elements are appended, like C++'s `std::vector` or Python's list. A structure holds a pointer to a heap block, the number of elements in use (`size`) and the number the block can hold (`cap`); an empty array is `{NULL, 0, 0}`. Appending, usually called pushing, stores the element at `data[size]`, but when `size == cap` the block is full and must grow first. This is the key part:

```c title="vec.c (excerpt)"
typedef struct {
    int *data;
    size_t size, cap; /* elements in use, elements allocated */
} IntVec;

static size_t copies; /* elements moved by resizes */

static int vec_reserve(IntVec *v, size_t new_cap) {
    if (new_cap > SIZE_MAX / sizeof *v->data)
        return -1;
    int *tmp = realloc(v->data, new_cap * sizeof *tmp);
    if (tmp == NULL)
        return -1; /* v is unchanged */
    copies += v->size;
    v->data = tmp;
    v->cap = new_cap;
    return 0;
}

static int vec_push(IntVec *v, int x) {
    if (v->size == v->cap) {
        size_t new_cap = v->cap ? 2 * v->cap : 1;
        if (vec_reserve(v, new_cap) != 0)
            return -1;
    }
    v->data[v->size++] = x;
    return 0;
}
```

The first `realloc` receives a null pointer and acts as `malloc`. The size is checked for overflow before the multiplication, and the result of `realloc` goes into a temporary, so a failure leaves the array intact. The counter `copies`, used only by the analysis below, adds up the elements each resize may have to copy, the worst case of Figure 1.

The full program adds bounds-checked access, insertion and removal at any index, shrinking, and `vec_free`. Its `main` pushes 17 values, removes some, inserts 99 at the front, removes index 2 and pushes a million values:

```text output-of="vec"
17 pushes: cap 32, copies 31
size  5 cap 16: 0 1 2 3 4
size  6 cap 16: 99 0 1 2 3 4
size  5 cap 16: 99 0 2 3 4
1000000 pushes: cap 1048576, copies 1048575
```

<details><summary>Full program</summary>

```c title="vec.c"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    int *data;
    size_t size, cap; /* elements in use, elements allocated */
} IntVec;

#define MIN_CAP 4
static size_t copies; /* elements moved by resizes */

static int vec_reserve(IntVec *v, size_t new_cap) {
    if (new_cap > SIZE_MAX / sizeof *v->data)
        return -1;
    int *tmp = realloc(v->data, new_cap * sizeof *tmp);
    if (tmp == NULL)
        return -1; /* v is unchanged */
    copies += v->size;
    v->data = tmp;
    v->cap = new_cap;
    return 0;
}

static int vec_push(IntVec *v, int x) {
    if (v->size == v->cap) {
        size_t new_cap = v->cap ? 2 * v->cap : 1;
        if (vec_reserve(v, new_cap) != 0)
            return -1;
    }
    v->data[v->size++] = x;
    return 0;
}

static int vec_get(const IntVec *v, size_t i, int *out) {
    if (i >= v->size)
        return -1;
    *out = v->data[i];
    return 0;
}

static int vec_insert(IntVec *v, size_t i, int x) {
    if (i > v->size)
        return -1;
    if (vec_push(v, 0) != 0) /* grow by one slot */
        return -1;
    for (size_t k = v->size - 1; k > i; k--)
        v->data[k] = v->data[k - 1];
    v->data[i] = x;
    return 0;
}

static int vec_remove(IntVec *v, size_t i) {
    if (i >= v->size)
        return -1;
    for (size_t k = i; k + 1 < v->size; k++)
        v->data[k] = v->data[k + 1];
    v->size--;
    if (v->cap > MIN_CAP && v->size <= v->cap / 4)
        vec_reserve(v, v->cap / 2); /* may fail */
    return 0;
}

static void vec_free(IntVec *v) {
    free(v->data);
    v->data = NULL;
    v->size = v->cap = 0;
}

static void show(const IntVec *v) {
    printf("size %2zu cap %2zu:", v->size, v->cap);
    for (size_t i = 0; i < v->size; i++) {
        int x;
        vec_get(v, i, &x);
        printf(" %d", x);
    }
    printf("\n");
}

int main(void) {
    IntVec v = {NULL, 0, 0};
    for (int i = 0; i < 17; i++) {
        if (vec_push(&v, i) != 0) {
            vec_free(&v);
            return 1;
        }
    }
    printf("17 pushes: cap %zu, copies %zu\n",
           v.cap, copies);
    while (v.size > 5)
        vec_remove(&v, v.size - 1);
    show(&v);
    vec_insert(&v, 0, 99);
    show(&v);
    vec_remove(&v, 2);
    show(&v);
    vec_free(&v);

    copies = 0;
    for (int i = 0; i < 1000000; i++)
        if (vec_push(&v, i) != 0)
            break;
    printf("1000000 pushes: cap %zu, copies %zu\n",
           v.cap, copies);
    vec_free(&v);
    return 0;
}
```

</details>

`vec_insert` pushes a placeholder to make room, then shifts the elements from index `i` one place right, starting from the end so nothing is overwritten before it moves; `vec_remove` shifts later elements left. Both take time proportional to the elements moved, so only pushing at the end is cheap.

### Why doubling makes a push cost constant time {#amortized}

Most pushes store one element, but a push that finds the array full also copies every element already present, which gets expensive as the array grows. Figure 4 counts the copies over the first 17 pushes, while the capacity goes 1, 2, 4, 8, 16, 32: only the pushes that find the array full copy anything, and each copies twice as many elements as the one before.

![Bar chart of elements copied by pushes 1 to 17: zero except push 2 (1), push 3 (2), push 5 (4), push 9 (8) and push 17 (16), totalling 31.](figures/doubling-copies.svg)

*Figure 4. With doubling, each expensive push is twice as far from the previous one as the one before it.*

> [!THEOREM] Amortized cost of doubling
> Starting from an empty array, $n$ pushes with doubling copy fewer than $2n$ elements in total, so the average cost per push is bounded by a constant.

> [!PROOF]
> The resizes happen when the size reaches $1, 2, 4, \dots, 2^k$, where $2^k$ is the largest power of two below $n$, and each copies that many elements. The total is a geometric series:
>
> $$
> \begin{aligned}
> C &= 1 + 2 + 4 + \dots + 2^k\\
> &= 2^{k+1} - 1
> \end{aligned}
> $$
>
> Since $2^k < n$, we get $C < 2n$. Adding the $n$ stores of the new elements, the whole sequence does fewer than $3n$ element writes, which is at most 3 per push on average.

The output above agrees: 31 copies for 17 pushes, below $2 \times 17 = 34$, and 1048575 for a million. An average taken over a whole sequence of operations like this is called the amortized cost, so a push takes amortized constant time even though a single push occasionally takes time proportional to $n$.

Growing by a fixed amount instead, say 16 elements at a time, looks thriftier but is much worse. The resizes happen at sizes $16, 32, 48, \dots$, about $n/16$ of them, and the $m$-th copies $16m$ elements:

$$
\begin{aligned}
C &\approx 16\,(1 + 2 + \dots + \tfrac{n}{16})\\
&\approx \frac{n^2}{32}
\end{aligned}
$$

For a million pushes that comes to about 31 billion copies (exactly 31 249 500 000), against about one million with doubling. The total grows with $n^2$, so the average push costs time proportional to $n$. Growing by exactly the amount needed, a common first attempt at reading text of unknown length, behaves the same way.

### Shrinking without thrashing {#shrinking}

`vec_remove` halves the capacity when the array becomes at most a quarter full. Shrinking at half full would thrash. With capacity 8 holding 8 elements: a push doubles it to 16, copying 8; a remove brings the size to 8, half of 16, so it would shrink and copy 8 again, and alternating push and remove would copy 8 elements on every operation. With the quarter rule, the array is half full right after any resize, so many cheap operations must pass before the next one.

The array also never shrinks below `MIN_CAP` elements. Without that floor, a remove that empties an array of capacity 1 would halve the capacity to 0 and call `realloc` with size 0, the trap described in [realloc](#realloc). The GNU C library would free the block and return `NULL`, `vec_reserve` would report a failure, and `v->data` would be left pointing at freed memory. The floor also spares a nearly empty array a string of tiny resizes.

> [!DEEPER] Going deeper: growth factors and moving blocks
> - Many libraries grow by 1.5 instead of 2. The argument works for any constant factor $g > 1$, because $1 + g + \dots + g^k$ is at most $g/(g-1)$ times its last term. A smaller factor wastes less space, and below about 1.6 the blocks freed by earlier growths can eventually add up to room for a later one, which never happens with doubling.
> - Because `realloc` may move the block, a pointer to an element, such as `int *p = &v.data[3];`, dangles after any push that resizes. Store indices instead while the array can grow; for the same reason C++ invalidates the iterators of a `std::vector` that reallocates.

> [!SEE] Practice in See
> - [A growing array that moves](see:example/dynamic/growing-array) prints the block's address at each doubling.
> - [Reading every line, however many](see:example/dynamic/read-all-lines) grows a buffer for input of unknown length.

<Quiz id="q8" />

## Practice: strings, matrices and lists on the heap {#practice}

These problems use this chapter's functions and the string functions of [The String and Character Libraries](/string-functions-and-text-processing); linked lists, built from one `malloc` per node, belong to the data-structures series, and reading a whole file into a heap block to [Working with Files](/files-as-databases-writing-and-reading-files#practice).

**Problem 1.** Write a function `concat` that takes two strings `a` and `b`, both of type `const char *`, and returns a `char *` to a new string holding `a` followed by `b`, allocating exactly the bytes needed. How many bytes does `concat("hello", "world")` allocate?

> [!SOLUTION] Show solution
> 1. The result holds every character of both strings plus one terminating `'\0'`, so it needs `strlen(a) + strlen(b) + 1` bytes:
>
>    $$
>    5 + 5 + 1 = 11 \text{ bytes}
>    $$
>
> 2. Copy `a` without its terminator to the start, then `b` with its terminator to position `strlen(a)`; two `memcpy` calls do this without scanning the strings again.
> 3. The caller owns the result, as the comment says. The program prints `helloworld (10 chars)`.
>
> <details><summary>Full program</summary>
>
> ```c title="concat.c"
> #include <stdio.h>
> #include <stdlib.h>
> #include <string.h>
>
> /* Returns a new string a followed by b; the caller frees it. */
> char *concat(const char *a, const char *b) {
>     size_t la = strlen(a), lb = strlen(b);
>     char *s = malloc(la + lb + 1);
>     if (s == NULL)
>         return NULL;
>     memcpy(s, a, la);
>     memcpy(s + la, b, lb + 1); /* copies b's '\0' too */
>     return s;
> }
>
> int main(void) {
>     char *s = concat("hello", "world");
>     if (s == NULL)
>         return 1;
>     printf("%s (%zu chars)\n", s, strlen(s));
>     free(s);
>     return 0;
> }
> ```
>
> </details>

**Problem 2.** Using row-pointer matrices, write functions that allocate a matrix, add two matrices and multiply two matrices, each returning a new matrix or `NULL`. Test them with $A$ of shape $2 \times 3$ holding 1 to 6 and $B$ of shape $3 \times 2$ holding 7 to 12. Which operations are defined, and what is $AB$?

> [!SOLUTION] Show solution
> 1. Addition needs equal shapes, so $A + B$ is undefined here and `add` must return `NULL`; $A + A$ is fine and has shape $2 \times 3$.
> 2. The product $AB$ needs the columns of $A$ to match the rows of $B$, $3 = 3$, and has shape $2 \times 2$, the rows of $A$ by the columns of $B$. The result must be allocated with that shape.
> 3. Each entry is a row of $A$ times a column of $B$. Row 1 of $A$ is $(1, 2, 3)$ and column 1 of $B$ is $(7, 9, 11)$, so
>
>    $$
>    \begin{aligned}
>    (AB)_{11} &= 7 + 18 + 33\\
>    &= 58
>    \end{aligned}
>    $$
>
>    In the same way the other entries are 64, 139 and 154.
> 4. The allocator must check every `malloc` and, if row $i$ fails, free rows $0$ to $i-1$ and the pointer array before returning `NULL`. Using `calloc` for the rows makes the product's running sums start at 0.
> 5. The program prints the product, `A + B: shapes differ`, and $A + A$, whose rows are `2 4 6` and `8 10 12`.
>
> <details><summary>Full program</summary>
>
> ```c title="matrix.c"
> #include <stdio.h>
> #include <stdlib.h>
>
> static void free_matrix(int **m, int rows) {
>     if (m == NULL)
>         return;
>     for (int i = 0; i < rows; i++)
>         free(m[i]);
>     free(m);
> }
>
> /* rows x cols matrix of zeros, or NULL with nothing leaked */
> static int **alloc_matrix(int rows, int cols) {
>     int **m = malloc(rows * sizeof *m);
>     if (m == NULL)
>         return NULL;
>     for (int i = 0; i < rows; i++) {
>         m[i] = calloc(cols, sizeof *m[i]);
>         if (m[i] == NULL) {
>             free_matrix(m, i); /* rows 0..i-1 exist */
>             return NULL;
>         }
>     }
>     return m;
> }
>
> static int **from_flat(const int *v, int rows, int cols) {
>     int **m = alloc_matrix(rows, cols);
>     if (m != NULL)
>         for (int i = 0; i < rows; i++)
>             for (int j = 0; j < cols; j++)
>                 m[i][j] = v[i * cols + j];
>     return m;
> }
>
> /* a is r1 x c1, b is r2 x c2; the sum needs equal shapes */
> static int **add(int **a, int r1, int c1, int **b, int r2, int c2) {
>     if (r1 != r2 || c1 != c2)
>         return NULL;
>     int **s = alloc_matrix(r1, c1);
>     if (s != NULL)
>         for (int i = 0; i < r1; i++)
>             for (int j = 0; j < c1; j++)
>                 s[i][j] = a[i][j] + b[i][j];
>     return s;
> }
>
> /* the product needs c1 == r2 and has shape r1 x c2 */
> static int **multiply(int **a, int r1, int c1, int **b, int r2, int c2) {
>     if (c1 != r2)
>         return NULL;
>     int **p = alloc_matrix(r1, c2);
>     if (p != NULL)
>         for (int i = 0; i < r1; i++)
>             for (int j = 0; j < c2; j++)
>                 for (int k = 0; k < c1; k++)
>                     p[i][j] += a[i][k] * b[k][j];
>     return p;
> }
>
> static void print_matrix(int **m, int rows, int cols) {
>     for (int i = 0; i < rows; i++) {
>         for (int j = 0; j < cols; j++)
>             printf("%5d", m[i][j]);
>         printf("\n");
>     }
> }
>
> int main(void) {
>     const int va[] = {1, 2, 3, 4, 5, 6};
>     const int vb[] = {7, 8, 9, 10, 11, 12};
>     int **a = from_flat(va, 2, 3);
>     int **b = from_flat(vb, 3, 2);
>     int **p = NULL, **s = NULL, **t = NULL;
>     int status = 1;
>     if (a == NULL || b == NULL)
>         goto cleanup;
>
>     p = multiply(a, 2, 3, b, 3, 2);
>     s = add(a, 2, 3, b, 3, 2);
>     t = add(a, 2, 3, a, 2, 3);
>     if (p == NULL || t == NULL)
>         goto cleanup;
>     printf("A x B (2 x 2):\n");
>     print_matrix(p, 2, 2);
>     printf("A + B: %s\n", s == NULL ? "shapes differ" : "computed");
>     printf("A + A (2 x 3):\n");
>     print_matrix(t, 2, 3);
>     status = 0;
>
> cleanup:
>     free_matrix(a, 2);
>     free_matrix(b, 3);
>     free_matrix(p, 2);
>     free_matrix(s, 2);
>     free_matrix(t, 2);
>     return status;
> }
> ```
>
> </details>

**Problem 3.** Write `char *read_line(void)` that reads one line of any length from standard input, which a fixed `fgets` buffer ([fgets and the trailing newline](/strings-in-c-are-special#fgets)) would cut, and returns it without the newline in a new block, or `NULL` at the end of input. Make sure a final line without a newline is still returned and that the function cannot loop forever at the end of input.

> [!SOLUTION] Show solution
> 1. Grow the block by doubling with the temporary pattern, starting at 16 bytes and always keeping one byte for the `'\0'`. By the theorem above, a line of $L$ characters costs time proportional to $L$.
> 2. Stop at `'\n'` or `EOF`. If `EOF` comes before any character, free the block and return `NULL`, which ends the caller's loop. Otherwise terminate and return the string, so a last line without a newline is kept.
> 3. Given `short`, 100 `x` characters, an empty line and `last line without newline` with no final newline, the program prints the lengths 5, 100, 0 and 25.
>
> <details><summary>Full program</summary>
>
> ```c title="readline.c"
> #include <stdio.h>
> #include <stdlib.h>
> #include <string.h>
>
> /* Reads one line of any length from standard input, without the '\n'.
>    Returns a new string the caller must free, or NULL at end of input
>    or when memory runs out. */
> char *read_line(void) {
>     size_t len = 0, cap = 16;
>     char *s = malloc(cap);
>     if (s == NULL)
>         return NULL;
>     int c;
>     while ((c = getchar()) != EOF && c != '\n') {
>         if (len + 1 == cap) { /* keep room for the '\0' */
>             char *tmp = realloc(s, 2 * cap);
>             if (tmp == NULL) {
>                 free(s);
>                 return NULL;
>             }
>             s = tmp;
>             cap *= 2;
>         }
>         s[len++] = (char)c;
>     }
>     if (c == EOF && len == 0) {
>         free(s);
>         return NULL;
>     }
>     s[len] = '\0';
>     return s;
> }
>
> int main(void) {
>     char *line;
>     while ((line = read_line()) != NULL) {
>         printf("%zu: %.20s%s\n", strlen(line), line,
>                strlen(line) > 20 ? "..." : "");
>         free(line);
>     }
>     return 0;
> }
> ```
>
> </details>

**Problem 4.** Build a growable list of strings, `char **items` with `size` and `cap`, that owns a copy of every string added. Write `list_add`, `list_find` (returning the index or -1), `list_remove` and `list_free`. Add `malloc`, `calloc`, `realloc`, `free` and `sizeof`, then remove `calloc`. Where is `free` afterwards, and what are the size and capacity if the first allocation holds 4 pointers and later ones double it?

> [!SOLUTION] Show solution
> 1. `list_add` grows the pointer array as `vec_push` does and stores a copy of `strlen(s) + 1` bytes, so the list owns the array and every string.
> 2. The capacity goes from 0 to 4 at the first add and to 8 at the fifth:
>
>    $$
>    0 \to 4 \to 8
>    $$
>
> 3. `list_remove` frees the string and shifts the later pointers left, so `free` moves to index 2 and the size is 4. Nothing shrinks the array, so the capacity stays 8.
> 4. `list_free` frees every string and then the pointer array, inner before outer as in `people.c`. The program prints `free is at 2, calloc at -1`, then `malloc realloc free sizeof` and `(size 4, cap 8)`.
>
> <details><summary>Full program</summary>
>
> ```c title="strlist.c"
> #include <stdio.h>
> #include <stdlib.h>
> #include <string.h>
>
> typedef struct {
>     char **items; /* each item is a string the list owns */
>     size_t size, cap;
> } StrList;
>
> int list_add(StrList *l, const char *s) {
>     if (l->size == l->cap) {
>         size_t new_cap = l->cap ? 2 * l->cap : 4;
>         char **tmp = realloc(l->items, new_cap * sizeof *tmp);
>         if (tmp == NULL)
>             return -1;
>         l->items = tmp;
>         l->cap = new_cap;
>     }
>     size_t len = strlen(s);
>     char *copy = malloc(len + 1);
>     if (copy == NULL)
>         return -1;
>     memcpy(copy, s, len + 1);
>     l->items[l->size++] = copy;
>     return 0;
> }
>
> long list_find(const StrList *l, const char *s) {
>     for (size_t i = 0; i < l->size; i++)
>         if (strcmp(l->items[i], s) == 0)
>             return (long)i;
>     return -1;
> }
>
> int list_remove(StrList *l, const char *s) {
>     long i = list_find(l, s);
>     if (i < 0)
>         return -1;
>     free(l->items[i]); /* the string first */
>     for (size_t k = (size_t)i; k + 1 < l->size; k++)
>         l->items[k] = l->items[k + 1];
>     l->size--;
>     return 0;
> }
>
> void list_free(StrList *l) {
>     for (size_t i = 0; i < l->size; i++)
>         free(l->items[i]);
>     free(l->items);
>     l->items = NULL;
>     l->size = l->cap = 0;
> }
>
> int main(void) {
>     StrList l = {NULL, 0, 0};
>     const char *words[] = {"malloc", "calloc", "realloc", "free", "sizeof"};
>     for (int i = 0; i < 5; i++)
>         if (list_add(&l, words[i]) != 0) {
>             list_free(&l);
>             return 1;
>         }
>     list_remove(&l, "calloc");
>     printf("free is at %ld, calloc at %ld\n",
>            list_find(&l, "free"), list_find(&l, "calloc"));
>     for (size_t i = 0; i < l.size; i++)
>         printf("%s ", l.items[i]);
>     printf("(size %zu, cap %zu)\n", l.size, l.cap);
>     list_free(&l);
>     return 0;
> }
> ```
>
> </details>

Every program in this chapter frees what it allocates, and the reasoning that guarantees it is done by hand. [Memory Bugs: Leaks, Dangling Pointers, Double Free, and the Tools That Catch Them](/memory-leaks-can-leave-you-broke) shows what happens when that reasoning slips, and how Valgrind and the sanitizers find the slip.
