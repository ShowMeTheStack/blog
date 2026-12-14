---
title: "Project: Writing Your Own malloc and free"
slug: "bigger-example-1-custom-memory-allocator"
date: "2023-12-28T04:08:07.470Z"
updated: "2026-12-13"
description: "Build a working allocator over a 1024-byte pool: block headers, a free list, splitting, coalescing, alignment and a checker that tests the allocator's invariants after every operation."
tags: [c-programming, memory-allocator, malloc, free-list, coalescing, alignment, project]
series: "c-programming"
series_order: 31
teaches: [memory-pool, block-header, free-list, block-splitting, coalescing, address-ordered-free-list, alignment, allocator-invariants]
mentions: [first-fit, best-fit, next-fit, internal-fragmentation, external-fragmentation, max-align-t, alignas, pointer-to-pointer, double-free, invalid-free, heap-overflow, use-after-free, undefined-behavior-sanitizer, effective-type, boundary-tags, size-classes, glibc-malloc, malloc-usable-size, calloc-overflow-check, realloc, internal-linkage]
prerequisites: [dynamic-memory-in-c, memory-leaks-can-leave-you-broke, you-need-structures, an-introduction-to-pointers, my-c-file-is-too-big-multifile-source-compilation]
merged_from: [bigger-example-1-custom-memory-allocator]
---

`malloc` and `free` are ordinary C functions. Underneath, an allocator is some pointer arithmetic over a large array of bytes plus bookkeeping that must stay exactly right, and most of the memory bugs of [the previous chapter](/memory-leaks-can-leave-you-broke) do their damage by corrupting that bookkeeping.

This chapter builds a working allocator over a pool of 1024 bytes, with block headers, a free list, splitting, coalescing, alignment and a function that tests its invariants after every operation, the design interviewers often ask for.

**Prerequisites:** [Dynamic Memory](/dynamic-memory-in-c) for what `malloc` and `free` promise; [Memory Bugs](/memory-leaks-can-leave-you-broke) for double and invalid frees; [Structures](/you-need-structures#padding-alignment) for alignment; [Pointers](/an-introduction-to-pointers#pointer-to-pointer) for pointers to pointers; [Multi-File Programs](/my-c-file-is-too-big-multifile-source-compilation) for splitting code into a header and a source file.

## A pool of bytes and a header for each block {#pool-and-header}

`malloc` must hand out memory from somewhere, and `free` receives nothing but a pointer, so the allocator must also remember how large each block is. A real C library obtains large regions from the operating system and carves them into blocks; the [operating-system memory chapter](/understanding-memory-in-computing-from-physical-to-virtual) shows where those regions come from. Our allocator replaces that region with a fixed array of 1024 bytes, the memory pool, and carves its blocks out of the array.

Each block starts with a small structure, the header, followed by the bytes the caller may use, the payload. The header records the payload size and, while the block is free, a pointer to the next free block. The free blocks therefore form a linked list that runs through the pool itself, the free list, and the allocator needs no memory outside the pool for its records.

The first part of `alloc.c` declares the header, the pool and the list, and turns the pool into one large free block.

```c title="alloc.c (part 1)"
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "alloc.h"

#define POOL_SIZE 1024
#ifndef ALIGN
#define ALIGN _Alignof(max_align_t)
#endif

typedef struct Block {
    size_t size;         /* payload bytes, a multiple of ALIGN */
    struct Block *next;  /* next free block, in address order */
} Block;

/* header size, rounded up so that every payload stays aligned */
#define HDR ((sizeof(Block) + ALIGN - 1) & ~(size_t)(ALIGN - 1))

static _Alignas(max_align_t) unsigned char pool[POOL_SIZE];
static Block *free_list = NULL;

void pool_init(void) {
    free_list = (Block *)pool;
    free_list->size = POOL_SIZE - HDR;
    free_list->next = NULL;
}
```

On a 64-bit machine a `size_t` and a pointer take 8 bytes each, so `sizeof(Block)` is 16. `ALIGN` is the alignment that the C standard requires of every pointer `malloc` returns, `_Alignof(max_align_t)`, which is 16 on x86-64 Linux. The [next section](#alignment) explains the rounding in `HDR` and the purpose of `#ifndef`. With both numbers at 16, `HDR` is 16, and `pool_init` writes one header at the start of the pool whose payload is everything else:

$$
1024 - 16 = 1008 \text{ bytes}
$$

Like every object declared outside a function, `pool` and `free_list` have static storage duration, so they last for the whole run. The `static` keyword gives them [internal linkage](/global-variables-are-one-of-a-kind#internal-linkage), so only `alloc.c` can name them. Callers use the functions declared in `alloc.h`, and the complete files are at the [end of the chapter](#full-program).

Positions are given as offsets from the pool's first byte, so the first header is at 0 and its payload at 16; a real address is the pool's address plus the offset. Figure 1 shows the pool after the three allocations that the next sections make.

![The pool from 0 to 1024: headers at 0, 32, 96 and 224; payloads a (16 bytes), b (48), c (112) and a free payload of 784; free_list points at 224](figures/pool-layout.svg)

*Figure 1. Each block is a 16-byte header followed by its payload; the free list starts at the header at 224.*

> [!DEFINITION] Block, header and payload
> A block is a header followed by a payload. The header is a `Block` structure holding the payload size and the free-list link. `my_malloc` returns the address of the first payload byte, which lies `HDR` bytes after the header, so the block whose payload starts at `p` has its header at `p - HDR`. A block is free exactly when it is on the free list.

A helper, `dump_heap`, walks the pool from offset 0, jumping from each header over its payload to the next header, and prints every block as its offset, its state and its payload size. A fresh pool prints `[0 free 1008]`.

**Question.** On a fresh pool, what is the largest `n` for which `my_malloc(n)` can succeed? Can `my_malloc(1009)` succeed?

> [!SOLUTION] Show solution
> 1. The only free block has a payload of 1008 bytes, so no single request can get more:
>
>    $$
>    n_{\max} = 1024 - 16 = 1008
>    $$
>
> 2. A request for 1009 bytes is rounded up to the next multiple of 16 (the next section explains why), which is 1024. That exceeds 1008, so `my_malloc(1009)` returns `NULL`, even though $1009 < 1024$.

> [!SEE] Practice in See
> - [A pool allocator with a free list](see:example/dynamic/node-pool) threads the unused nodes into a list through their own `next` fields, as our headers do.
> - [A memory pool with a free list inside the blocks](see:example/multifile/memory-pool) puts the same idea behind a header file.
> - [A bump arena on one malloc](see:example/dynamic/bump-arena) hands out pieces of one array and never takes them back, which shows what the free list adds.

<Quiz id="q1" />

## Alignment: rounding every size up {#alignment}

`malloc` promises a pointer that is suitably aligned for any object type, because the caller may store a `double`, a `long double` or a structure in the block, as [Dynamic Memory](/dynamic-memory-in-c#malloc-free) explains. Two kinds of objects in the pool must be aligned: the payloads, which hold the caller's data, and the headers, because a `Block` contains a `size_t` and a pointer and so has alignment 8 on x86-64.

Suppose `my_malloc(10)` gave out exactly 10 bytes. The payload would run from 16 to 26, and the next header would start at offset 26. That offset is not a multiple of 8, so every access to that header would be a misaligned access, which the C standard makes undefined behaviour. The fix is to round each payload size up to a multiple of `ALIGN`: the request for 10 bytes gets 16, the 6 extra bytes are padding, and the next header starts at 32.

![Two strips of the first 48 bytes. Without rounding, a 10-byte payload ends at 26 and the next header starts at 26. Rounded to 16, 10 bytes plus 6 bytes of padding end at 32, where the next header starts](figures/alignment.svg)

*Figure 2. Rounding each payload to 16 bytes keeps the next header on a multiple of 16.*

The pool itself must start at an aligned address too. A plain array of `unsigned char` needs alignment 1, so the compiler could place it anywhere. The alignment specifier `_Alignas(max_align_t)` makes the address of its first byte a multiple of 16.

> [!THEOREM] Every header and payload is aligned
> If the pool starts at a multiple of `ALIGN`, `HDR` is a multiple of `ALIGN`, and every payload size is a multiple of `ALIGN`, then every header and every payload in the pool starts at a multiple of `ALIGN`.

> [!PROOF]
> The first header is at offset 0. A block occupies `HDR + size` bytes, a sum of multiples of `ALIGN`, so the header after an aligned header is aligned too, and by induction every header is. Each payload starts `HDR` bytes after its header, so it is aligned as well. Splitting creates sizes `size - n - HDR` and merging creates sizes `size + HDR + size`, again multiples of `ALIGN`, so both operations keep the hypothesis true.

The rounding is the classic bit trick `round_up(n)`, which returns `(n + ALIGN - 1) & ~(size_t)(ALIGN - 1)`. When `ALIGN` is a power of two, $2^k$, the number `ALIGN - 1` consists of $k$ one bits, so `& ~(ALIGN - 1)` clears the low $k$ bits and rounds down to a multiple of `ALIGN`. Adding `ALIGN - 1` first carries every `n` that is not already a multiple past the next multiple, and leaves a multiple where it is. `HDR` uses the same expression on `sizeof(Block)`. [Bit masks](/are-you-logical#bit-masks) covers `&` and `~`. The trick fails when `ALIGN` is not a power of two, but the C standard requires every alignment to be one.

**Question.** With `ALIGN` equal to 16, compute `round_up(33)`, `round_up(32)` and `round_up(1)`.

> [!SOLUTION] Show solution
> 1. `ALIGN - 1` is 15, binary 1111, so the mask `~15` clears the low four bits.
> 2. For 33, add 15 and clear the low four bits:
>
>    $$
>    \begin{aligned}
>    33 + 15 &= 48 = 110000_2\\
>    \text{round\_up}(33) &= 48
>    \end{aligned}
>    $$
>
> 3. For 32, the sum stays below the next multiple:
>
>    $$
>    \begin{aligned}
>    32 + 15 &= 47 = 101111_2\\
>    \text{round\_up}(32) &= 100000_2 = 32
>    \end{aligned}
>    $$
>
> 4. For 1, the sum is $1 + 15 = 16$, already a multiple, so `round_up(1)` is 16. Even a one-byte request costs a 16-byte payload.

The addition can overflow. `round_up(SIZE_MAX)` computes `SIZE_MAX + 15`, which wraps around to 14 in unsigned arithmetic, and clearing the low bits gives 0. An allocator that rounded first and checked afterwards would treat a request for the largest possible size as a request for nothing. That is why `my_malloc` rejects any `n` larger than the pool before it rounds.

> [!REALRUN] On a real machine
> A short program calls `my_malloc(10)` and `my_malloc(sizeof(double))` and stores 3.14 through the second pointer. Built with `-DALIGN=1`, which switches the rounding off, and with gcc's undefined-behaviour sanitizer (`-fsanitize=undefined`, from [Debugging with gdb](/simple-debugging-with-gdb#sanitizers)), it reports 13 problems on x86-64 Linux. The first, for the header written at offset 26, and the two for the `double` are:
>
> ```text id="noalign-ubsan"
> alloc.c:47:24: runtime error: member access within misaligned address 0x5d2477185c2a for type 'struct Block', which requires 8 byte alignment
> noalign.c:9:8: runtime error: store to misaligned address 0x5d2477185c3a for type 'double', which requires 8 byte alignment
> noalign.c:10:5: runtime error: load of misaligned address 0x5d2477185c3a for type 'double', which requires 8 byte alignment
> x 3.14
> [0 used 10] [26 used 8] [50 free 958]
> ```
>
> The pool starts at `0x5d2477185c10`, so `0x...c2a` is offset 26, the header, and `0x...c3a` is offset 42, the payload holding the `double`. x86-64 handles misaligned accesses in hardware, so the program still prints `x 3.14`, but SPARC processors stop it with a bus error, and compilers may emit instructions that assume alignment. With the rounding restored, it prints `[0 used 16] [32 used 16] [64 free 944]` and no report.

> [!DEEPER] Going deeper: is a char array a legal place for headers?
> - The C standard lets any object be accessed through a character type, but not the reverse. `pool` is declared as an array of `unsigned char`, so under the effective-type rules (often called strict aliasing) accessing it through `Block` lvalues is undefined behaviour. Memory from `malloc`, or from the operating system, has no declared type and takes the type of whatever is stored in it, so real allocators avoid the problem. gcc and clang compile the pattern as intended, and teaching and embedded allocators use it widely; a cautious build adds `-fno-strict-aliasing`.
> - The x86-64 ABI used on Linux aligns every global array of 16 bytes or more to at least 16, so on that platform `pool` would be aligned even without `_Alignas`. The C standard promises nothing of the kind, and other platforms differ.

> [!SEE] Practice in See
> - [Alignment of every type](see:example/memory/alignment) measures the alignment of each basic type with the offset of a member after a `char`.
> - [Hex dump of a struct, padding and all](see:example/memory/struct-hexdump) shows the padding bytes that rounding a payload also creates.

<Quiz id="q2" />

## Finding a block with first fit {#first-fit}

To serve a request, the allocator must choose one free block that is large enough. The simplest rule, first fit, walks the free list from the start and takes the first block whose payload is at least the rounded size.

```c title="alloc.c (my_malloc)"
void *my_malloc(size_t n) {
    if (n == 0 || n > POOL_SIZE)
        return NULL;
    n = round_up(n);
    for (Block **link = &free_list; *link != NULL; link = &(*link)->next) {
        Block *b = *link;
        if (b->size < n)
            continue;
        if (b->size >= n + HDR + ALIGN) {          /* split */
            Block *rest = (Block *)((unsigned char *)b + HDR + n);
            rest->size = b->size - n - HDR;
            rest->next = b->next;
            b->size = n;
            *link = rest;
        } else {
            *link = b->next;                        /* take it whole */
        }
        b->next = NULL;
        return (unsigned char *)b + HDR;
    }
    return NULL;
}
```

The loop variable `link` is a pointer to a pointer. It holds the address of the pointer that leads to the current block: at first `&free_list`, and later the address of the previous free block's `next` field. Assigning to `*link` therefore replaces whichever pointer led to `b`, so removing the first block of the list needs no special case. The same technique was used to change a caller's pointer in [Pointers to pointers](/an-introduction-to-pointers#pointer-to-pointer).

The pointer arithmetic is done on `unsigned char *`, where adding 1 moves by one byte. Adding `HDR` to a `Block *` would move by `HDR` whole headers, 256 bytes.

`my_malloc(0)` returns `NULL`, one of the two behaviours the C standard allows ([malloc and free](/dynamic-memory-in-c#malloc-free)); the GNU C library chooses the other, a unique pointer.

First fit is one of several placement policies. Best fit searches the whole list for the smallest block that is large enough, worst fit takes the largest, and next fit resumes the search where the previous one stopped. They trade search time against fragmentation, and the operating-system chapter's [First fit, best fit and worst fit](/understanding-memory-in-computing-from-physical-to-virtual#fits) compares them.

### Splitting a large block {#splitting}

Handing out the whole of a much larger block would waste the rest, so the allocator splits it. The front part becomes the allocated block, and a new header written right after its payload turns the remainder into a free block, which takes the old block's place on the list. A split is made only if the remainder can hold a header and a payload of at least `ALIGN` bytes, the test `b->size >= n + HDR + ALIGN`; otherwise the caller receives the whole block.

![Before: a free block at 32 with a 976-byte payload. After my_malloc(40): the block at 32 has a 48-byte payload, a new header sits at 96, and a free block of 912 bytes follows](figures/split.svg)

*Figure 3. my_malloc(40) splits the free block at 32 into a used block of 48 bytes and a free block of 912.*

The program below makes three requests, frees them in the order `a`, `c`, `b`, prints the pool after each stage and finally asks for 1000 bytes.

<details><summary>Full program</summary>

```c title="demo.c"
#include <stdio.h>
#include "alloc.h"

int main(void) {
    pool_init();
    dump_heap();
    char *a = my_malloc(10);
    double *b = my_malloc(5 * sizeof *b);
    int *c = my_malloc(100);
    dump_heap();
    my_free(a);
    my_free(c);
    dump_heap();
    my_free(b);
    dump_heap();
    void *big = my_malloc(1000);
    printf("my_malloc(1000) %s\n", big ? "succeeded" : "failed");
    printf("heap %s\n", check_heap() ? "ok" : "corrupt");
    return 0;
}
```

</details>

Compiled together with `alloc.c` by gcc or clang, it prints:

```text output-of="demo"
[0 free 1008]
[0 used 16] [32 used 48] [96 used 112] [224 free 784]
[0 free 16] [32 used 48] [96 free 912]
[0 free 1008]
my_malloc(1000) succeeded
heap ok
```

<SeeLink src="verify/see/demo" label="Step through this in See" />

In See, a 32-bit machine, a `Block` is only 8 bytes, but the program there fixes `ALIGN` at 16, so `HDR` is 16 again and the output is the same. C89 has no `_Alignas`, so that version aligns the pool the older way, by declaring it inside a union with a `double`, a `long` and a pointer. Stepping shows the headers change in the pool as each request splits a block and each free merges one.

The second line comes from three splits. `my_malloc(10)` rounds to 16, keeps the block at 0 with a 16-byte payload, and writes a new header at $0 + 16 + 16 = 32$. The request for $5 \times 8 = 40$ bytes rounds to 48 and splits the block at 32, as Figure 3 shows. The request for 100 rounds to 112 and splits the block at 96, so the remaining free block starts at

$$
96 + 16 + 112 = 224
$$

with a payload of $1024 - 224 - 16 = 784$ bytes, the state of Figure 1.

The 6 bytes of padding in `a`'s block, and the 16-byte header of every block, are internal fragmentation: memory that is allocated but holds no data the caller asked for ([External and internal fragmentation](/understanding-memory-in-computing-from-physical-to-virtual#fragmentation)). `my_malloc(10)` consumes 32 bytes of the pool to provide 10 usable ones.

<Quiz id="q3" />

## Freeing and coalescing {#coalescing}

`free` must make a block available again and also undo splits. If freed blocks stayed separate, the pool would decay into many small free blocks, and a request for 1000 bytes could fail although more than 1000 bytes are free in total. This is [external fragmentation](/understanding-memory-in-computing-from-physical-to-virtual#fragmentation): free memory exists, but in pieces too small to use. Merging free blocks that sit next to each other in memory, called coalescing, prevents it. The third and fourth lines of the output show it working: freeing `c` merged it with the free block at 224 into one block of $112 + 16 + 784 = 912$ bytes, and freeing `b` merged all three blocks back into one.

### A free that forgets its neighbours {#unordered-free}

A tempting `free` pushes the block on the head of the free list and then merges any two list entries that happen to be adjacent in memory. It looks reasonable, and it is a common answer in interviews.

```c title="naive.c (naive_free)"
static void naive_free(void *p) {
    if (p == NULL) return;
    Block *b = (Block *)((unsigned char *)p - HDR);
    b->next = free_list;                  /* push on the head */
    free_list = b;
    for (Block *cur = free_list; cur != NULL && cur->next != NULL; ) {
        if (end_of(cur) == (unsigned char *)cur->next) {
            cur->size += HDR + cur->next->size;   /* merge list neighbours */
            cur->next = cur->next->next;
        } else {
            cur = cur->next;
        }
    }
}
```

`end_of(b)` returns the address just past `b`'s payload, `(unsigned char *)b + HDR + b->size`, where the next header in memory would start. With the same three allocations, freed in the order `a`, `c`, `b`, the naive version leaves:

```text output-of="naive"
free order acb: [0 free 16] [32 free 176] [224 free 784]
free list order: 32 0 224
my_malloc(1000) failed
```

<SeeLink src="verify/see/naive.c" label="Step through this in See" />

The whole pool is free, yet it consists of three blocks, and the request fails. The test merges `cur` with `cur->next` only when `cur->next` follows `cur` in memory, and an unordered list puts memory neighbours far apart or in the wrong order. Freeing `b` merged it with `c`, which was the next list entry and started at 96, where `b` ended. The block at 0 ends at 32, where `b` starts, but on the list it comes after `b`, so the test never compares the two in that direction.

![Top: with an address-ordered list, freeing b between free blocks at 0 and 96 merges all three into one block of 1008. Bottom: an unordered list leaves free blocks at 0, 32 and 224 side by side, in list order 32, 0, 224](figures/coalesce.svg)

*Figure 4. The same three frees leave one block with an address-ordered list and three with an unordered one.*

The result depends on the order of the frees. Freeing `a`, `b`, `c` merges nothing and leaves four free blocks. Freeing `c`, `b`, `a` merges everything, because each freed block lies just before the current head of the list. A design whose correctness depends on the order in which a program frees its memory is broken.

### Keeping the free list in address order {#address-ordered}

If the free list is sorted by address, a block's memory neighbours that are free are also its list neighbours: the free block just before it in memory is its predecessor on the list, and the free block just after it is its successor. `my_free` first calls `find_block` to turn the pointer into a header, then finds the place in the list where the block belongs, inserts it there, and checks both sides. The listing shows the part after `b` has been found; the whole function is in [the complete allocator](#full-program).

```c title="alloc.c (my_free)"
    Block *prev = NULL, *cur = free_list;
    while (cur != NULL && cur < b) {
        prev = cur;
        cur = cur->next;
    }
    if (cur == b) {
        fprintf(stderr, "my_free: double free\n");
        return;
    }
    b->next = cur;                                  /* insert in order */
    if (prev != NULL) prev->next = b; else free_list = b;
    if (cur != NULL && end_of(b) == (unsigned char *)cur) {
        b->size += HDR + cur->size;                 /* merge with next */
        b->next = cur->next;
    }
    if (prev != NULL && end_of(prev) == (unsigned char *)b) {
        prev->size += HDR + b->size;                /* merge with previous */
        prev->next = b->next;
    }
```

`find_block` returns the header of the block whose payload starts at `p`, or `NULL`; the section on [misuse](#misuse) explains why it searches instead of subtracting `HDR`. The loop stops at the first free block at a higher address than `b`, so `prev` is the closest free block below `b` and `cur` the closest free block above it.

Follow the last `my_free(b)` of `demo.c`. The free list holds the block at 0 with 16 bytes and the block at 96 with 912 bytes, and `b`'s header is at 32 with 48 bytes.

1. The loop stops with `prev` at 0 and `cur` at 96, and `b` is inserted between them.
2. `b` ends at $32 + 16 + 48 = 96$, which is `cur`, so `b` absorbs it and its size becomes $48 + 16 + 912 = 976$.
3. `prev` ends at $0 + 16 + 16 = 32$, which is `b`, so `prev` absorbs `b`, and its size becomes $16 + 16 + 976 = 1008$.

The merge with the next block is done first, so that the merge with the previous block absorbs the already enlarged `b`.

The price of ordering is the walk. `my_free` takes time proportional to the number of free blocks in front of `b`, where the naive version pushed in constant time and then walked the whole list anyway. The validation in `find_block` adds a walk over every block, which a production allocator would leave out.

> [!DEEPER] Going deeper: coalescing in constant time with boundary tags
> Knuth's boundary-tag method makes both merges constant-time without sorting. Every block also stores a copy of its size at its end, a footer, and a flag saying whether it is free. Because sizes are multiples of 16, the low four bits of the size field are always zero, and allocators keep the flag there. To find the block before `b`, `free` reads the footer just in front of `b`'s header, and to find the block after it, it adds `b`'s size. The free list is then made doubly linked so that a neighbour can be unlinked from the middle in constant time. The GNU C library uses this idea: its header holds the size with flag bits, and a free chunk records its size again at its end, where the next chunk can read it.

<Quiz id="q4" />

## Invariants and a heap consistency check {#invariants}

An allocator bug rarely crashes where it happens: a wrong size or a broken link stays hidden until a later allocation hands out memory that is still in use. The defence is to write down what must always be true of the pool and check it.

> [!DEFINITION] The allocator's invariants
> Between calls, the pool satisfies four conditions.
> 1. Tiling: walking from offset 0 by `HDR + size` visits headers that cover the pool exactly, ending at 1024.
> 2. Sizes: every payload size is a multiple of `ALIGN` and at least `ALIGN`.
> 3. Order: the free list visits free blocks in strictly increasing address order, and every list entry is one of the headers found by the walk.
> 4. Coalescing: no two free blocks are adjacent in memory.

`check_heap` tests all four in one pass. It walks the pool block by block and, at the same time, keeps a pointer `f` to the next expected entry of the free list. Because the list must be in address order, the walk meets the list's entries in list order, so a block is free exactly when it equals `f`.

```c title="alloc.c (check_heap)"
int check_heap(void) {
    const unsigned char *end = pool + POOL_SIZE;
    Block *f = free_list;
    int prev_free = 0;
    for (unsigned char *q = pool; q < end; ) {
        Block *b = (Block *)q;
        size_t room = (size_t)(end - q);
        if (room < HDR + ALIGN || b->size < ALIGN ||
            b->size % ALIGN != 0 || b->size > room - HDR)
            return fail("bad block size", q);
        int is_free = (b == f);
        if (is_free && prev_free)
            return fail("two free blocks side by side", q);
        if (is_free)
            f = f->next;
        prev_free = is_free;
        q += HDR + b->size;
    }
    if (f != NULL)
        return fail("free list out of order or not a block", NULL);
    return 1;
}
```

The helper `fail` prints the reason and the offset to the standard error stream and returns 0. The size test checks invariant 2, and its comparison with `room` guarantees that the walk never steps past the end of the pool, which gives invariant 1. A free list that is out of order, contains a cycle or points at something other than a header makes the walk miss an entry, so `f` is not `NULL` at the end, which catches violations of invariant 3. `prev_free` catches invariant 4. The walk and the list are both in address order, so one pass suffices, in the same way that merging two sorted lists takes one pass.

### Testing with random operations {#stress-test}

Hand-written tests rarely reach awkward states such as a block that fits exactly or a free between two free blocks, and a random test does. The program below keeps 32 slots. At each of 100,000 steps it picks a slot: an empty slot gets a block of 1 to 100 bytes filled with the slot number, and a full slot has its bytes checked and its block freed. After every step it calls `check_heap`.

<details><summary>Full program</summary>

```c title="stress.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "alloc.h"

#define SLOTS 32
#define STEPS 100000

int main(void) {
    unsigned char *slot[SLOTS] = {0};
    size_t len[SLOTS] = {0};
    long failed = 0;
    pool_init();
    srand(1);
    for (long step = 0; step < STEPS; step++) {
        int i = rand() % SLOTS;
        if (slot[i] == NULL) {
            len[i] = 1 + (size_t)(rand() % 100);
            slot[i] = my_malloc(len[i]);
            if (slot[i] != NULL) memset(slot[i], i, len[i]);
            else failed++;
        } else {
            for (size_t k = 0; k < len[i]; k++)
                if (slot[i][k] != i) { printf("slot %d overwritten\n", i); return 1; }
            my_free(slot[i]);
            slot[i] = NULL;
        }
        if (!check_heap()) { printf("step %ld: invariant broken\n", step); return 1; }
    }
    for (int i = 0; i < SLOTS; i++) my_free(slot[i]);
    printf("%d steps, %ld requests refused, heap ok\n", STEPS, failed);
    dump_heap();
    return 0;
}
```

</details>

After the loop, it frees every remaining block and prints the pool. The run printed `heap ok`, reported 21946 refused requests over the 100000 steps, which is expected since 32 blocks of up to 112 bytes do not fit in 1024, and ended with the single block `[0 free 1008]`.

Every slot kept its fill pattern, so no live block was overwritten by another; the invariants held after all 100,000 operations; and freeing everything coalesced the pool back into its original single block. The number of refusals depends on the C library's `rand`.

<Quiz id="q5" />

## Catching misuse: double free, foreign pointers and overflows {#misuse}

The GNU C library's `free` reads the header just before `p` and can check only whether it looks plausible. If a program passes a pointer that `malloc` never returned, that header is garbage, as [Memory Bugs](/memory-leaks-can-leave-you-broke#double-free) showed. Our allocator is small enough to be strict: `find_block` walks the pool from offset 0 and compares each payload address with `p`. Only `==` is used, which the C standard defines for any two pointers, so passing the address of a local variable is safe to test. Subtracting `HDR` from a pointer that does not point into the pool would already be undefined behaviour.

Each kind of misuse is caught at a different point:

1. A pointer that is not the start of a payload, such as the address of a local variable or `b + 1`, is not found by `find_block`.
2. A second `my_free` of a block that is still free and unmerged reaches `cur == b` in the list walk, because the block is already on the list.
3. A second `my_free` of a block that was merged into a neighbour is not found by `find_block`, because its header is no longer on the walk: it has become payload of the larger block.
4. Writing past the end of a payload overwrites the next header. `my_free` cannot see that, but `check_heap` finds the damaged size.

The test program `errors.c` provokes each case. It allocates two 4-byte blocks `a` (header at 0) and `b` (header at 32), frees `a` twice, frees `&local` and `b + 1`, checks the heap, and then writes 40 zero bytes into `b`, whose payload occupies 48 to 63. The writes run over the free block's header at 64:

```text output-of="errors_all"
my_free: double free
my_free: not a block from this pool
my_free: not a block from this pool
heap ok
check_heap: bad block size at offset 64
heap corrupt
```

<details><summary>Full program</summary>

```c title="errors.c"
#include <stdio.h>
#include <string.h>
#include "alloc.h"

int main(void) {
    pool_init();
    int *a = my_malloc(sizeof *a);
    int *b = my_malloc(sizeof *b);
    int local = 0;

    my_free(a);
    my_free(a);          /* double free */
    my_free(&local);     /* not from the pool */
    my_free(b + 1);      /* inside a block */
    printf("heap %s\n", check_heap() ? "ok" : "corrupt");

    memset(b, 0, 40);    /* 40 bytes into a 16-byte payload */
    printf("heap %s\n", check_heap() ? "ok" : "corrupt");
    return 0;
}
```

</details>

<SeeLink src="verify/see/errors" label="Step through this in See" />

See keeps the messages for the standard error stream apart from the two `heap` lines on the standard output. Stepping over the `memset` shows the zeros landing on the free block's header.

The naive version has no such checks. After `naive_free(a)` the list starts with `a`. A second `naive_free(a)` sets `a->next = free_list`, which is `a` itself, so the list becomes a cycle of one block. The merge loop then compares `a` with itself forever. The test run printed `calling naive_free(a) a second time` and nothing more until it was stopped after 10 seconds.

Some misuse escapes every check of this kind. If `a` is freed, handed out again by a later `my_malloc`, and then freed through the old pointer, the second call looks exactly like the new owner's legitimate free. A write into a freed payload, a [use after free](/memory-leaks-can-leave-you-broke#use-after-free), goes unnoticed while those bytes are still inside a free block's payload. Once a later split places a new header there, the same write corrupts that header, and only `check_heap` notices. An allocator that keeps its list links inside free payloads, as the GNU C library does, has those links overwritten even by the first such write. For the library's own `malloc`, AddressSanitizer catches both cases by keeping freed memory out of circulation for a while and marking it as poisoned, the [quarantine](/memory-leaks-can-leave-you-broke#tools) of the previous chapter.

**Question.** In `errors.c`, why does `check_heap` report offset 64, and what payload size does it find there?

> [!SOLUTION] Show solution
> 1. Each 4-byte request rounds to 16, so `a` is a block at 0 with payload 16 to 31 and `b` is a block at 32 with payload 48 to 63. The rest of the pool is one free block whose header starts at
>
>    $$
>    32 + 16 + 16 = 64
>    $$
>
> 2. `memset(b, 0, 40)` writes bytes 48 to 87. It fills the 16-byte payload and continues over the free block's header at 64 to 79 and 8 bytes of its payload.
> 3. The header's `size` field, bytes 64 to 71, is now 0, which is smaller than `ALIGN`, so `check_heap` stops there with `bad block size`. A later `my_malloc` that trusted this header would find a free block of size 0, and other bytes written there could make it hand out memory past the end of the pool.

> [!SEE] Practice in See
> - [Two owners, two frees](see:example/bugs/double-free-owners) stops at the second `free` of one block, the mistake our `my_free` reports.
> - [Freeing a pointer that has moved](see:example/bugs/free-middle) frees an address inside a block, as `my_free(b + 1)` does.

<Quiz id="q6" />

## How real allocators differ {#real-allocators}

The GNU C library's `malloc`, like other production allocators, rests on the same ideas of headers, splitting and coalescing, with several changes made for speed:

- Memory comes from the operating system. The main heap grows with the `brk` system call, and large requests, by default 128 KiB and more, get their own mapping from `mmap`, which `free` returns to the system directly.
- The header is 8 bytes. A chunk records only its size, with flag bits in the low bits, and the list links are stored inside the payload of a free chunk, where they cost nothing while the chunk is in use.
- Free chunks are sorted into bins by size, and each thread keeps a small cache of recently freed chunks, so most calls find a chunk of the right size without walking a list.

> [!REALRUN] On a real machine
> A program calls `malloc` twice for each of several sizes and prints the first address, the distance to the second chunk and `malloc_usable_size` of the first, a GNU extension that reports how many bytes the block really provides. With the GNU C library on x86-64 Linux:
>
> ```text output-of="glibc_gaps"
> malloc(  1): 0x5a369063d010, next  32 bytes later, usable  24
> malloc( 24): 0x5a369063e060, next  32 bytes later, usable  24
> malloc( 25): 0x5a369063e0a0, next  48 bytes later, usable  40
> malloc( 40): 0x5a369063e100, next  48 bytes later, usable  40
> malloc(100): 0x5a369063e160, next 112 bytes later, usable 104
> malloc(0) returns a pointer
> ```
>
> Every address ends in a hexadecimal 0, so it is a multiple of 16. A chunk is the request plus 8 bytes of header, rounded up to a multiple of 16, with a minimum of 32: $1 + 8$ and $24 + 8$ give 32, $25 + 8 = 33$ gives 48, and $100 + 8 = 108$ gives 112. The usable size is the chunk size minus 8, because a chunk may also use the first 8 bytes of the next chunk, a field that matters only while this chunk is free. So `malloc(24)` gets a 32-byte chunk with 24 usable bytes, and one byte more costs 16 more.

<details><summary>Full program</summary>

```c title="glibc_gaps.c"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <malloc.h>

int main(void) {
    size_t req[] = {1, 24, 25, 40, 100};
    void *keep[10];
    for (int i = 0; i < 5; i++) {
        void *p = malloc(req[i]), *q = malloc(req[i]);
        keep[2 * i] = p;
        keep[2 * i + 1] = q;
        printf("malloc(%3zu): %p, next %3ju bytes later, usable %3zu\n",
               req[i], p, (uintmax_t)((uintptr_t)q - (uintptr_t)p),
               malloc_usable_size(p));
    }
    for (int i = 0; i < 10; i++)
        free(keep[i]);
    void *z = malloc(0);
    printf("malloc(0) returns %s\n", z ? "a pointer" : "NULL");
    free(z);
    return 0;
}
```

</details>

So `malloc(1)` costs 32 bytes in both allocators, for different reasons: ours spends 16 on the header and 16 on the rounded payload, while the library's minimum chunk must have room for the list links it stores when the chunk is free.

<Quiz id="q7" />

## Exercise: my_calloc and my_realloc {#exercise}

Add two functions to `alloc.c`. `my_calloc(count, size)` must return a zeroed block of `count * size` bytes, or `NULL` if that product overflows `size_t`. `my_realloc(p, n)` must behave like `my_malloc(n)` when `p` is `NULL`, return `p` itself when its block is already large enough, and otherwise move the contents to a new block and free the old one. If it fails, it must return `NULL` and leave `p` valid. For `n` equal to 0, let it return `NULL` and leave the block alone. Test it with `SIZE_MAX` as the new size.

> [!SOLUTION] Show solution
> 1. For `my_calloc`, the product `count * size` overflows exactly when `count > SIZE_MAX / size` (for `size` not 0). Test that before multiplying, as [Dynamic Memory](/dynamic-memory-in-c#calloc) explains for the library `calloc`. With $2^{64} - 1$ for `SIZE_MAX`, the call `my_calloc(SIZE_MAX / 2, 4)` asks for about
>
>    $$
>    2^{63} \times 4 = 2^{65} \text{ bytes}
>    $$
>
>    which does not fit, so the test returns `NULL`. Without the test, other values make the product wrap around to a small number, and the caller then writes far past the block.
> 2. For `my_realloc`, find the block with `find_block`. Its payload size `b->size` is already a multiple of `ALIGN`, so `n` fits exactly when $n \le$ `b->size`, and comparing `n` directly avoids rounding. Rounding first would turn `n = SIZE_MAX` into 0, which "fits" every block.
> 3. Otherwise allocate a new block, copy `b->size` bytes (the old payload, which is smaller than the new one), and free the old block only after the copy succeeded.
>
> <details><summary>The two functions</summary>
>
> ```c title="alloc.c (my_calloc and my_realloc)"
> void *my_calloc(size_t count, size_t size) {
>     if (size != 0 && count > SIZE_MAX / size)
>         return NULL;                                /* count * size overflows */
>     void *p = my_malloc(count * size);
>     if (p != NULL)
>         memset(p, 0, count * size);
>     return p;
> }
>
> void *my_realloc(void *p, size_t n) {
>     if (p == NULL)
>         return my_malloc(n);
>     Block *b = find_block(p);
>     if (b == NULL || n == 0)
>         return NULL;
>     if (n <= b->size)
>         return p;                                   /* it already fits */
>     void *q = my_malloc(n);
>     if (q == NULL)
>         return NULL;                                /* p is still valid */
>     memcpy(q, p, b->size);
>     my_free(p);
>     return q;
> }
> ```
>
> </details>
>
> A test that copies `"hello"` into `my_malloc(6)`, grows it to 12 and then to 100, and finally asks for `SIZE_MAX`, prints `realloc(s, 12): hello, same block: 1`, then `realloc(t, 100): hello, same block: 0`, then `realloc(u, SIZE_MAX): NULL`. The first growth fits in the 16-byte payload; the second moves the string. After everything is freed, the pool is `[0 free 1008]` again.

A better `my_realloc` would grow the block in place when the free block at `end_of(b)` is large enough, which saves the copy.

<Quiz id="q8" />

### The complete allocator {#full-program}

<details><summary>Full program: alloc.h</summary>

```c title="alloc.h"
#ifndef ALLOC_H
#define ALLOC_H

#include <stddef.h>

void pool_init(void);
void *my_malloc(size_t n);
void my_free(void *p);
void *my_calloc(size_t count, size_t size);
void *my_realloc(void *p, size_t n);
int check_heap(void);    /* 1 if every invariant holds */
void dump_heap(void);

#endif
```

</details>

<details><summary>Full program: alloc.c</summary>

```c title="alloc.c"
/* alloc.c: a first-fit allocator over a fixed pool */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "alloc.h"

#define POOL_SIZE 1024
#ifndef ALIGN
#define ALIGN _Alignof(max_align_t)
#endif

typedef struct Block {
    size_t size;         /* payload bytes, a multiple of ALIGN */
    struct Block *next;  /* next free block, in address order */
} Block;

/* header size, rounded up so that every payload stays aligned */
#define HDR ((sizeof(Block) + ALIGN - 1) & ~(size_t)(ALIGN - 1))

static _Alignas(max_align_t) unsigned char pool[POOL_SIZE];
static Block *free_list = NULL;

static size_t round_up(size_t n) {
    return (n + ALIGN - 1) & ~(size_t)(ALIGN - 1);
}

static unsigned char *end_of(Block *b) {
    return (unsigned char *)b + HDR + b->size;
}

void pool_init(void) {
    free_list = (Block *)pool;
    free_list->size = POOL_SIZE - HDR;
    free_list->next = NULL;
}

void *my_malloc(size_t n) {
    if (n == 0 || n > POOL_SIZE)
        return NULL;
    n = round_up(n);
    for (Block **link = &free_list; *link != NULL; link = &(*link)->next) {
        Block *b = *link;
        if (b->size < n)
            continue;
        if (b->size >= n + HDR + ALIGN) {          /* split */
            Block *rest = (Block *)((unsigned char *)b + HDR + n);
            rest->size = b->size - n - HDR;
            rest->next = b->next;
            b->size = n;
            *link = rest;
        } else {
            *link = b->next;                        /* take it whole */
        }
        b->next = NULL;
        return (unsigned char *)b + HDR;
    }
    return NULL;
}

/* the block whose payload starts at p, or NULL */
static Block *find_block(const void *p) {
    unsigned char *q = pool;
    while (q < pool + POOL_SIZE) {
        Block *b = (Block *)q;
        if (q + HDR == p)
            return b;
        q = end_of(b);
    }
    return NULL;
}

void my_free(void *p) {
    if (p == NULL)
        return;
    Block *b = find_block(p);
    if (b == NULL) {
        fprintf(stderr, "my_free: not a block from this pool\n");
        return;
    }
    Block *prev = NULL, *cur = free_list;
    while (cur != NULL && cur < b) {
        prev = cur;
        cur = cur->next;
    }
    if (cur == b) {
        fprintf(stderr, "my_free: double free\n");
        return;
    }
    b->next = cur;                                  /* insert in order */
    if (prev != NULL) prev->next = b; else free_list = b;
    if (cur != NULL && end_of(b) == (unsigned char *)cur) {
        b->size += HDR + cur->size;                 /* merge with next */
        b->next = cur->next;
    }
    if (prev != NULL && end_of(prev) == (unsigned char *)b) {
        prev->size += HDR + b->size;                /* merge with previous */
        prev->next = b->next;
    }
}

void *my_calloc(size_t count, size_t size) {
    if (size != 0 && count > SIZE_MAX / size)
        return NULL;                                /* count * size overflows */
    void *p = my_malloc(count * size);
    if (p != NULL)
        memset(p, 0, count * size);
    return p;
}

void *my_realloc(void *p, size_t n) {
    if (p == NULL)
        return my_malloc(n);
    Block *b = find_block(p);
    if (b == NULL || n == 0)
        return NULL;
    if (n <= b->size)
        return p;                                   /* it already fits */
    void *q = my_malloc(n);
    if (q == NULL)
        return NULL;                                /* p is still valid */
    memcpy(q, p, b->size);
    my_free(p);
    return q;
}

static int fail(const char *why, const unsigned char *q) {
    if (q != NULL)
        fprintf(stderr, "check_heap: %s at offset %td\n", why, q - pool);
    else
        fprintf(stderr, "check_heap: %s\n", why);
    return 0;
}

int check_heap(void) {
    const unsigned char *end = pool + POOL_SIZE;
    Block *f = free_list;
    int prev_free = 0;
    for (unsigned char *q = pool; q < end; ) {
        Block *b = (Block *)q;
        size_t room = (size_t)(end - q);
        if (room < HDR + ALIGN || b->size < ALIGN ||
            b->size % ALIGN != 0 || b->size > room - HDR)
            return fail("bad block size", q);
        int is_free = (b == f);
        if (is_free && prev_free)
            return fail("two free blocks side by side", q);
        if (is_free)
            f = f->next;
        prev_free = is_free;
        q += HDR + b->size;
    }
    if (f != NULL)
        return fail("free list out of order or not a block", NULL);
    return 1;
}

void dump_heap(void) {
    Block *f = free_list;
    for (unsigned char *q = pool; q < pool + POOL_SIZE; ) {
        Block *b = (Block *)q;
        int is_free = (b == f);
        if (is_free)
            f = f->next;
        printf("[%td %s %zu] ", q - pool, is_free ? "free" : "used", b->size);
        q = end_of(b);
    }
    printf("\n");
}
```

</details>

Build each test program together with the allocator by naming both source files, as in `gcc demo.c alloc.c -o demo`; [Multi-File Programs](/my-c-file-is-too-big-multifile-source-compilation#separate-compilation) explains separate compilation.

This allocator serves one thread from one fixed pool. Two threads calling `my_malloc` at once could take the same block, so a real allocator adds a lock or per-thread pools, and it asks the operating system for more memory when a pool runs out. Another extension lets the caller choose first fit or best fit at run time by passing a function, as [Function Pointers and Callbacks](/function-pointers-are-easy#callbacks) shows.
