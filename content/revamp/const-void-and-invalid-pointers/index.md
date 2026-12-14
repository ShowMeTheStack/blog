---
title: "const Pointers, void Pointers, and Pointers You Must Not Follow"
slug: "const-void-and-invalid-pointers"
date: "2023-12-24T21:22:54.724Z"
updated: "2026-12-13"
description: "How const in a pointer declaration limits what can be changed, how void * carries an address with no type, and which pointer values (null, uninitialised, dangling) must not be dereferenced, with the tools that find each mistake."
tags: ["c-programming", "pointers", "const", "void-pointer", "null-pointer", "dangling-pointer", "undefined-behaviour", "sanitizers"]
series: "c-programming"
series_order: 25
teaches: ["const-qualified-pointers", "void-pointer", "null-pointer", "uninitialised-pointer", "dangling-pointer"]
mentions: ["pointer", "pointer-arithmetic", "one-past-the-end", "qsort", "malloc-free", "realloc", "function-pointer", "endianness", "use-after-free", "address-sanitizer", "ub-sanitizer", "memory-sanitizer", "nullptr", "strict-aliasing", "type-punning", "alignment", "undefined-behaviour", "typedef", "restrict"]
prerequisites: ["an-introduction-to-pointers", "pointer-arithmetic-and-arrays"]
merged_from: ["constant-pointer-vs-pointer-to-a-constant", "void-pointers"]
---

A pointer lets a function reach an object that belongs to someone else, and a bug can use that access to change the wrong object. This chapter covers `const` pointers, `void *` (an address without a type) and the pointer values that must not be dereferenced, with the sanitizers from [Debugging with gdb](/simple-debugging-with-gdb#sanitizers) that find each mistake.

**Prerequisites:** [Pointers in C: Addresses, Dereferencing and Passing by Address](/an-introduction-to-pointers) and [Pointer Arithmetic, Arrays and Two-Dimensional Arrays](/pointer-arithmetic-and-arrays). The examples use small round addresses such as 1000 and assume a 4-byte `int`.

## const and pointers {#const-and-pointers}

### Two objects, two places for const {#const-placement}

When a caller lends an object for reading only, `const` lets the compiler enforce it. A pointer declaration names two objects: the pointer itself and the object it points to (the pointee). To read a declaration, start at the name and go right to left. Say "pointer to" for each `*`, and apply each `const` to the word just to its left, or to the type on its right if `const` comes first. So `int *const p` reads "p is a const pointer to int", and `const int *p` reads "p is a pointer to an int that is const". With a single `*`, a `const` before the `*` belongs to the pointee and a `const` after it belongs to the pointer.

Take `int x = 5;` at address 1000 and another int `y`. In each declaration below, `p` starts at 1000, and the table says whether the two assignments compile.

| declaration | `p = &y` | `*p = 7` |
|---|---|---|
| `const int *p` | allowed | error |
| `int const *p` | allowed | error |
| `int *const p` | error | allowed |
| `const int *const p` | error | error |

![Two panels. In both, p holds 1000 and points to x at 1000 holding 5. For const int *p the box for x is locked; for int *const p the box for p is locked](figures/const-placement.svg)

*Figure 1. A const before the * locks the pointee as seen through p; a const after it locks p.*

The first two rows are the same type, because the order of `const` and `int` does not matter. gcc reports each forbidden assignment as a write to a read-only location (`*p`) or variable (`p`).

The `const` in `int *const p` fixes the value stored in `p`, that is, which object it points to. The address of `p` itself never changes while `p` exists, const or not.

**Question.** In `char *const *pp`, which of `pp`, `*pp` and `**pp` can be assigned through this declaration?

> [!SOLUTION] Show solution
> 1. Read from `pp` right to left. The `*` next to `pp` gives "pointer to". The next `const` applies to the `*` on its left, giving "const pointer to", and then comes `char`. So `pp` is a pointer to a const pointer to char.
> 2. Nothing makes `pp` itself const, so `pp = &other` compiles.
> 3. `*pp` has type `char *const`, so assigning to it is an error.
> 4. `**pp` has type `char`, which is not const, so `**pp = 'c'` compiles.

<Quiz id="q1" />

### Which conversions are allowed {#const-conversions}

**Why functions take `const int *`.** A function such as `sum` in [Arrays](/introduction-to-arrays#passing), whose parameter `const int a[]` means `const int *a`, only reads through `a`, and the `const` is a promise the compiler checks. Since `int *` converts to `const int *` automatically, callers can pass const or non-const arrays.

The conversion rules follow from one idea. Adding `const` to the pointee type only removes permissions, so C does it automatically. Removing `const` would add a permission the original pointer lacked, so the C standard forbids the implicit conversion from `const int *` to `int *` and requires a diagnostic. gcc and clang only warn and still build the program, so add `-Werror`, which turns every warning into an error.

The program below shows what a pointer to const promises.

```c title="const_rules.c"
#include <stdio.h>

int main(void)
{
    int x = 5, y = 1;
    /* p points at x, which is not const */
    const int *p = &x;
    x = 6;
    printf("after x = 6:   *p = %d\n", *p);

    /* p itself can move */
    p = &y;
    printf("after p = &y:  *p = %d\n", *p);

    /* cp stays on x; write x through it */
    int *const cp = &x;
    *cp = 7;
    printf("after *cp = 7:  x = %d\n", x);

    /* cast away const: y is not const */
    int *w = (int *)p;
    *w = 8;
    printf("after *w = 8:   y = %d\n", y);
    return 0;
}
```

<SeeLink src="verify/see/const_rules.c" label="Step through this in See" />

The program prints `*p = 6`, then `*p = 1`, then `x = 7` and finally `y = 8`. The first line answers a common interview question: a pointer to const need not point at a constant. Through a `const int *` the int can only be read, but its own name can still change it between two reads.

See prints the same four lines, and watching `p` and `cp` as arrows there shows `p` move from `x` to `y` while `cp` stays on `x`.

The last step uses an explicit cast, `(int *)p`, which removes `const` silently. Whether a write through the result is allowed depends on the object it reaches:

- If the object was defined without `const`, as `y` was, the write is defined.
- If the object was defined with `const`, the write is undefined behaviour. The compiler may place such an object in read-only memory, or assume that its value stays the same.

gcc's `-Wcast-qual` warns about every cast that discards `const`. The program below writes through such a cast to an object defined `const`.

```c title="const_write_ub.c"
#include <stdio.h>

static const int limit = 100;

int main(void)
{
    /* the cast hides the const */
    int *w = (int *)&limit;
    printf("limit = %d, writing 5\n", limit);
    /* flush now: the next line may crash */
    fflush(stdout);
    /* undefined: limit is a const object */
    *w = 5;
    printf("limit = %d\n", limit);
    return 0;
}
```

> [!REALRUN] On a real machine
> Built with gcc on an x86-64 Linux machine (Intel Core i9-13900K):
>
> ```text
> $ gcc -O0 -o w0 const_write_ub.c
> $ ./w0
> limit = 100, writing 5
> Segmentation fault (core dumped) ./w0
> $ echo $?
> 139
> $ gcc -O2 -o w2 const_write_ub.c
> $ ./w2
> limit = 100, writing 5
> limit = 100
> ```
>
> Without optimisation, `limit` sat in a read-only part of the program, so the write raised a segmentation fault (exit status 139 is 128 plus signal 11). At `-O2`, the compiled `main` contained no write to `limit` at all, and the constant 100 went straight to both `printf` calls. clang behaved the same way.

A common mistake is `const int a = 10;` followed by `int *const ptr = &a;`. Initialising an `int *const` from `&a`, a `const int *`, discards the pointee's `const`, so gcc and clang warn. The correct declaration is `const int *const ptr = &a;`.

> [!DEEPER] Going deeper
> **A typedef hides the `*`.** After `typedef int *ip;`, the declaration `const ip p = &x;` makes `p` an `int *const`, because the `const` applies to the whole pointer type `ip`. So `*p = 1` compiles and `p = &y` does not. [Structures, typedef, and Unions](/you-need-structures#typedef) introduces `typedef`.
>
> **const on a parameter.** `void f(int *const p)` declares the same function as `void f(int *p)`, because that `const` only stops the body from changing its own copy. A `const` on the pointee changes the function's type.
>
> **Related questions.** A `const int n` is not a constant expression in C, so it cannot size a file-scope array or label a `case` ([The C Preprocessor](/the-c-preprocessor#macros-vs-alternatives)). A read-only hardware register is declared `const volatile` ([Measuring and Tuning Performance](/profiling-for-performance-tuning-in-c#volatile)).

**Question.** Can you modify a const variable through a pointer? Consider `int n = 1; const int *p = &n;` and `const int m = 1;`.

> [!SOLUTION] Show solution
> 1. `*p = 2` does not compile, because `p` is a pointer to const int.
> 2. `*(int *)p = 2` compiles and is defined, because `n` was not defined const.
> 3. `*(int *)&m = 2` also compiles, but `m` was defined const, so the behaviour is undefined, as for `limit` above.
> 4. So whether casting away `const` is safe depends on how the object was defined, which the pointer's type does not record.

<Quiz id="q2" />

### Why int ** does not convert to const int ** {#const-double-pointer}

Since `int *` converts to `const int *`, it seems natural that `int **` converts to `const int **`. C refuses, because otherwise the program below would change a const object without a cast.

```c title="const_hole.c"
int main(void)
{
    const int secret = 1;
    int *p;
    /* suppose C allowed this line */
    const int **pp = &p;
    /* *pp is a const int *: looks fine */
    *pp = &secret;
    /* p points at secret: it changes */
    *p = 2;
    return 0;
}
```

![Three steps with boxes pp at 1016, p at 1008 and the const int secret at 1000. After *pp = &secret, p holds 1000; after *p = 2, secret holds 2](figures/const-hole.svg)

*Figure 2. If C allowed the first line, the other two would type-check on their own, and together the three would change a const object.*

In Figure 2, `secret` is at 1000, `p` at 1008 and `pp` at 1016. The line `*pp = &secret` stores 1000 into `p`, which type-checks because `*pp` is a `const int *`. Now `*p = 2` writes to `secret` through a plain `int *`. The last two lines are legal on their own, so the only line C can reject is the conversion, and it does: seen through a `const int **`, `p` would accept the address of a `const int`, a permission its own type `int *` lacks.

Stated as a rule: a conversion may add `const` only to the pointed-to type as a whole. An `int **` points to an `int *`, and adding `const` to `int *` as a whole gives `int *const`, so `int **` converts to `int *const *` automatically. A `const int **` points to a `const int *`, whose `const` sits one level deeper, on the `int`. So the rule does not cover `int **` to `const int **`.

Recent gcc releases refuse to build the program. Older gcc releases and clang only warn, leaving the hole open without `-Werror`.

> [!DEEPER] Going deeper
> With `const int *const *pp`, the object `*pp` is itself const, so the line `*pp = &secret` is impossible and the conversion would be safe. C++ accepts it implicitly for that reason. C's rule looks only one level deep, so C still requires a cast, `(const int *const *)&p`. In practice, a function taking `const char **` cannot be passed a `char **` without a cast.

<Quiz id="q3" />

> [!SEE] Practice in See
> - [Reading declarations right to left](see:lesson/const-right-to-left) builds each declaration from the name outwards, which settles which thing is const.
> - [Pointer to const, const pointer](see:lesson/const-pointers) shows which of the two arrows the compiler lets you change.
> - [const tells you which way data flows](see:example/const/const-correct-copy) has a copy function whose source parameter is const and whose destination is not.

## void pointers {#void-pointers}

### What void * can and cannot do {#void-rules}

`malloc` returns memory for any type, and `memcpy` and `qsort` work on objects of any type. Each needs a type meaning "the address of some object, type unknown": `void *`.

An `int *` holding 1000 says "an int starts at 1000, and the next one is at 1004". A `void *` holding 1000 says only "something starts at 1000". The pointer itself is ordinary (8 bytes on a typical 64-bit machine), but `void` has no values and no size, which explains the rules:

- **Round trip.** A pointer to any object type converts to `void *` and back, and the result compares equal to the original. After `int x = 5;`, `void *vp = &x;` and `int *ip = vp;`, the test `ip == &x` is true and `*ip` is 5. Both directions are implicit in C, so assigning the result of [`malloc`](/dynamic-memory-in-c#malloc-free) to an `int *` needs no cast. Only the trip back to the original type is guaranteed; the compiler cannot check that the new type matches the object, and access through the wrong type is undefined ([see below](#where-the-model-breaks)).
- **Qualifiers.** A `const int *` converts to `const void *`. Converting it to `void *` would discard `const`, and the compiler reports it.
- **No dereference.** `*vp` would have type `void`, so both compilers reject `int y = *vp;`. Convert to a pointer to the real type first.
- **No arithmetic in standard C.** `vp + 1` would have to move by `sizeof(void)`, which does not exist. gcc and clang accept it as an extension that moves one byte, and warn under `-pedantic` (strict standard C).

> [!DEEPER] Going deeper
> **The cast on malloc.** C++ needs it and C does not. In older C it could hide a missing `#include <stdlib.h>`, since an undeclared function was assumed to return `int`.
>
> **Pointer sizes.** Besides the groups in [Why a pointer has a type](/an-introduction-to-pointers#pointer-types) (`void *` with `char *`, all structure pointers), all pointers to unions share one representation, as do `int *` and `const int *`; an `int *` or a function pointer may differ from `void *`. `sizeof(void)` is 1 only as a GNU extension.
>
> **`void **` is not generic.** It points to one specific type, `void *`, so `int **` does not convert to it. A helper `free_and_null(void **pp)` needs a cast to take `&ip` for an `int *ip` (current gcc rejects the call without one; clang warns), and through the cast it treats an `int *` as a `void *`, which is not portable. A macro, or `free(ip); ip = NULL;`, avoids this.
>
> **Function pointers.** Standard C does not define conversions between function pointers and `void *`, and gcc with `-pedantic` warns about them. POSIX requires them to work, because `dlsym` returns a function's address as a `void *`.
>
> **restrict.** The two `void *` parameters of `memcpy` are also declared `restrict`. Such a parameter promises that during the call, any object it is used to access that is also modified (by any means) is accessed only through it. So the regions given to `memcpy` must not overlap; `memmove` allows overlap ([Arrays](/introduction-to-arrays#copying)).

### Looking at bytes through unsigned char * {#byte-view}

The C standard allows any object to be inspected as a sequence of `unsigned char`. The function `show_bytes` below accepts the address of anything, converts it to `const unsigned char *` and prints each byte as two hexadecimal digits (`%02x`). `struct Point` stores two ints, `x` and `y`, one after the other.

```c title="show_bytes.c"
#include <stdio.h>

struct Point { int x, y; };

static void show_bytes(const void *p,
                       size_t n)
{
    const unsigned char *b = p;
    for (size_t i = 0; i < n; i++)
        printf("%02x ", b[i]);
    printf("\n");
}

int main(void)
{
    int n = 10;
    struct Point pt = {10, 20};
    show_bytes(&n, sizeof n);
    show_bytes(&pt, sizeof pt);
    return 0;
}
```

<SeeLink src="verify/see/show_bytes.c" label="Step through this in See" />

On an x86-64 machine the program prints `0a 00 00 00` for `n` and then `0a 00 00 00 14 00 00 00` for `pt`.

![The four bytes of n at 1000 to 1003 holding 0a 00 00 00. An int pointer steps from 1000 to 1004, an unsigned char pointer from 1000 to 1001, and a void pointer cannot step](figures/byte-view.svg)

*Figure 3. The same address seen through three pointer types.*

Ten is `0a` in hexadecimal, and it comes first because x86-64 is little-endian: the least significant byte is at the lowest address. The structure shows `x` (10) and then `y` (20, which is `0x14`). `show_bytes` takes `const void *` because it only reads, as `memcpy` does for its source.

See's simulated machine is little-endian too, so it prints the same bytes, and stepping through the loop there shows each byte of `n` being read through `b`.

**Question.** What does `show_bytes(&n, sizeof n)` print for `int n = 258` on the same machine?

> [!SOLUTION] Show solution
> 1. Write 258 in base 256, one byte per digit:
>
>    $$
>    258 = 1 \times 256 + 2 .
>    $$
>
> 2. As a 4-byte int, the bytes from most to least significant are `00 00 01 02`.
> 3. Little-endian stores the least significant byte first, so the output is `02 01 00 00`.

**Interview question.** Write a function `swap(a, b, n)` that swaps two objects of any type, each `n` bytes long.

> [!SOLUTION] Show solution
> 1. The function cannot know the type, so it takes two `void *` parameters, and because `void` has no size, the caller passes the size in bytes: `void swap(void *a, void *b, size_t n)`.
> 2. Convert both pointers to byte pointers with `unsigned char *x = a, *y = b;`.
> 3. Declare `unsigned char t`. For each `i` from 0 to `n - 1`, set `t = x[i]`, then `x[i] = y[i]` and `y[i] = t`. Swapping an `int` this way moves its 4 bytes one at a time.

<Quiz id="q4" />

### void * in qsort comparators {#qsort-comparator}

`qsort(base, n, size, cmp)` sorts an array of any element type. It calls your function `int cmp(const void *a, const void *b)` with the addresses of two elements, and the function returns a negative, zero or positive number when the first is less than, equal to or greater than the second. Writing the function's name without parentheses, as in `qsort(a, 3, sizeof a[0], cmp_int)`, passes its address ([Function Pointers and Callbacks](/function-pointers-are-easy#qsort)).

```c title="sort_ints.c"
#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *a,
                   const void *b)
{
    int x = *(const int *)a;
    int y = *(const int *)b;
    return (x > y) - (x < y);
}

int main(void)
{
    int a[3] = {3, -1, 2};
    qsort(a, 3, sizeof a[0], cmp_int);
    for (int i = 0; i < 3; i++)
        printf("%d ", a[i]);
    printf("\n");
    return 0;
}
```

It prints `-1 2 3`. With `a` at address 1000, `cmp_int(&a[0], &a[1])` receives the addresses 1000 and 1004 as `const void *` values. It converts each back to `const int *`, reads 3 and -1, and returns $(3 > -1) - (3 < -1) = 1 - 0 = 1$, which says that 3 belongs after -1.

**Interview question.** Why not simply return `x - y`?

> [!SOLUTION] Show solution
> 1. Take $x = \texttt{INT\_MIN} = -2^{31}$ and $y = 1$ with a 32-bit `int`. The exact difference is
>
>    $$
>    x - y = -2^{31} - 1 ,
>    $$
>
>    which is below `INT_MIN`. Signed overflow is undefined. On a typical machine the result wraps to $2^{31} - 1 = 2147483647$, so the comparator claims that `INT_MIN` is greater than 1 and `qsort` can misorder the array. UBSan reports "signed integer overflow".
> 2. The form `(x > y) - (x < y)` in `cmp_int` avoids this. Each comparison gives 0 or 1, so the result is -1, 0 or 1 and cannot overflow. [Comparators that cannot overflow](/function-pointers-are-easy#safe-comparator) applies the same idea to other types.

> [!DEEPER] Going deeper
> **Floating-point comparators.** For `double`, a comparator such as `double d = x - y;` followed by `return (d > 0) - (d < 0);` mishandles NaN. If `x` is NaN, so is `d`, both `d > 0` and `d < 0` are false, and it returns 0. It then reports a NaN as equal to both 1 and 2 while 1 is less than 2, which is not the consistent ordering `qsort` requires. [Floating-Point Numbers](/know-your-floats-better#special-values) explains NaN.

> [!SEE] Practice in See
> - [void pointers and casting](see:lesson/ptr-void) converts back and forth between `void *` and typed pointers, one step at a time.
> - [void pointers and a type tag](see:example/pointers/void-pointer) pairs a `void *` with a tag that records what it points at.
> - [qsort comparators and const void *](see:example/const/qsort-comparators) steps into a comparator and watches the `const void *` arguments become `int` reads.

## Pointer values that must not be followed {#invalid-pointers}

A pointer can hold five kinds of value (Figure 4), and only one allows `*p`. The one-past-the-end state comes from [Pointer Arithmetic, Arrays and Two-Dimensional Arrays](/pointer-arithmetic-and-arrays#one-past-the-end): for `int a[5]` at address 1000, `a + 5` holds 1020 and may be compared with other pointers into `a`, but no element of `a` lives at 1020.

![Five boxes for the states indeterminate, null, valid, one past the end and dangling, with arrows labelled initialise, p = NULL, p++ to the end and free / return](figures/pointer-states.svg)

*Figure 4. Only a valid pointer may be dereferenced. A null pointer may also be tested, unlike an indeterminate or dangling one.*

### Null pointers {#null-pointers}

A null pointer, introduced briefly in [Pointers in C](/an-introduction-to-pointers#declare-and-dereference), is the value that means "no object", such as the result of a failed search or the end of a linked list.

An integer constant expression (built only from constants, such as `0` or `1 - 1`; a variable, even a const one, does not count) with the value 0, or such an expression cast to `void *`, is a **null pointer constant**, and the macro `NULL` expands to one (with gcc and clang on Linux, `((void *)0)`). Converting a null pointer constant to a pointer type gives a **null pointer**. The C standard then guarantees:

- A null pointer compares unequal to a pointer to any object or function.
- Any two null pointers compare equal.
- A pointer with [static storage](/you-cannot-get-it-everywhere-scopes#static-storage), declared outside every function or with `static`, and given no initialiser starts as a null pointer. A plain local pointer does not ([next section](#uninitialised-pointers)).
- Dereferencing a null pointer is undefined.

Compilers report `int *p = z;` for an `int` variable `z` holding 0, because a variable is not a null pointer constant.

```c title="null.c"
#include <stdio.h>

int main(void)
{
    int *p = NULL;
    if (p == NULL)
        puts("p is null; testing it is fine");
    /* flush now: the next line may crash */
    fflush(stdout);
    /* undefined: there is no object */
    printf("*p = %d\n", *p);
    return 0;
}
```

<SeeLink src="verify/see/null.c" fault="NULL pointer dereference" label="Step through this in See" />

The test is defined and prints its message, but the dereference is undefined. In an ordinary program on Linux no memory exists at address 0, so an unoptimised build ends with a segmentation fault. An optimised build need not crash, because the optimiser may assume that undefined behaviour does not happen: gcc at `-O2` still crashes here, but clang at `-O2` removes the read from memory and prints a number.

See prints the first message and then stops at the dereference, reporting a null pointer dereference on that line.

> [!DEEPER] Going deeper
> **Integers and pointers.** As [Pointers in C](/an-introduction-to-pointers#declare-and-dereference) noted, no other integer converts to a pointer implicitly, and a cast such as `(int *)1000` has an implementation-defined result; embedded code uses such casts to reach hardware registers.
>
> **A late null test can disappear.** Because dereferencing a null pointer is undefined, a compiler that sees `int v = *p;` may assume that `p` is not null and delete a later `if (p == NULL)`. gcc and clang both do this at `-O2`, so test a pointer before dereferencing it.
>
> **Null pointers need not be all-zero bits.** On machines that used other patterns, `if (p)` still works, because the constant 0 is converted to the right null pointer, but zero bytes from `calloc` or `memset` are null pointers only on common platforms.
>
> **Other null traps.** With a null `p`, the C standard makes `p + 0` and `memcpy(d, p, 0)` undefined although they touch no memory (the draft of its next revision makes these two defined). `printf("%s", p)` is undefined too, although some C libraries print `(null)`. But `sizeof *p` is fine, because the operand of `sizeof` is not evaluated, so `p = malloc(n * sizeof *p)` is safe ([Dynamic Memory](/dynamic-memory-in-c#malloc-free)).

**Interview question.** What is the difference between `NULL`, `0`, `'\0'` and `nullptr`?

> [!SOLUTION] Show solution
> 1. `0` is an integer constant. Where a pointer is expected, it is also a null pointer constant, so `int *p = 0;` makes `p` a null pointer.
> 2. `NULL` expands to an implementation-defined null pointer constant, such as `((void *)0)` or `0`. The difference matters for `execl`, a POSIX function whose argument list ends with a null pointer. Like `printf`, `execl` takes a variable number of arguments, so the compiler does not know that a pointer is expected, and a plain `0` is passed as a 4-byte `int` on x86-64 while `execl` reads an 8-byte pointer. Portable code writes `(char *)NULL`.
> 3. `'\0'` is the null character that ends every string. It is an integer constant of type `int` with value 0, so it is also a null pointer constant, and clang warns about `int *p = '\0';`.
> 4. `nullptr`, a C23 keyword ([Anatomy of a C Program](/structure-of-a-c-program#keywords)), is a null pointer constant of its own type, `nullptr_t`, which has the same size and alignment as a `void *`. It converts to any pointer type, and `int i = nullptr;` is an error.

<Quiz id="q5" />

### Uninitialised pointers {#uninitialised-pointers}

An [automatic](/you-cannot-get-it-everywhere-scopes#automatic-storage) variable (a local declared without `static`) that has no initialiser holds an **indeterminate value**: for a pointer, whatever bytes were left in its memory. Such a pointer, often called a wild pointer, cannot be tested usefully: its leftover bits usually differ from `NULL`, so `p != NULL` is true although `p` points at nothing. For a local whose address is not taken, even reading the pointer's value, for example to compare it, is undefined, and following it is undefined in every case.

For `int *p; printf("%d\n", *p);` both compilers warn with `-Wall`. The harder case is a pointer set on only one path. Below, `(void)argv;` just marks `argv` as unused on purpose.

```c title="uninit_branch.c"
#include <stdio.h>

int main(int argc, char **argv)
{
    (void)argv;
    int x = 1;
    /* no initialiser */
    int *p;
    /* p is set on one path only */
    if (argc > 1)
        p = &x;
    printf("*p = %d\n", *p);
    return 0;
}
```

gcc with `-Wall` may give no warning here, while clang warns that `p` "is used uninitialized whenever 'if' condition is false". Run without arguments, an unoptimised build often crashes, but an optimised build can print `*p = 1`, because the optimiser may treat the only defined path as the only path.

AddressSanitizer and UBSan miss this bug: ASan flags only memory it has marked as forbidden, such as freed blocks, and a random address often lands in ordinary memory. clang's MemorySanitizer (`-fsanitize=memory -g`, built without optimisation) tracks which bytes have been written and reports "use-of-uninitialized-value" at the `printf` line.

The fix is to initialise every pointer, to a real address or to `NULL`, which can be tested.

<Quiz id="q6" />

### Dangling pointers {#dangling-pointers}

A pointer that outlives the object it points to is **dangling**: it still holds a plausible address, but no object lives there any more.

The most direct way is `return &local;`, which [Functions and the Call Stack](/how-do-functions-work-in-c#local-lifetime) warned against. Both compilers warn about it by default, and current gcc even returns a null pointer instead, so a later dereference crashes at once rather than quietly reading stale data. A block works the same way: a variable declared inside a block dies at its closing brace, so after `{ int x = 10; p = &x; }` the pointer `p` already dangles.

The address can also escape through a global. Below, `remember` stores the address of its local in `saved`. `other` has the same shape: it stores 7 in its local `junk` and the address of `junk` in `scratch`, which keeps `junk` in memory at the frame position that `local` had. The locals of a call live in its [stack frame](/how-do-functions-work-in-c#stack-frame), and the next call from `main` typically reuses that memory, so 7 lands where `saved` points.

```c title="dangling.c"
#include <stdio.h>

static int *saved, *scratch;

static void remember(void)
{
    int local = 42;
    saved = &local;
}

static void other(void)
{
    int junk = 7;
    scratch = &junk;
}

int main(int argc, char **argv)
{
    (void)argv;
    remember();
    if (argc > 1)
        other();
    printf("*saved = %d\n", *saved);
    return 0;
}
```

<SeeLink src="verify/see/dangling.c" fault="dangling pointer" label="Step through this in See" />

When `main` reads `*saved`, `remember` has returned, so `saved` dangles. Built without optimisation on a real machine, the program typically prints `*saved = 42`, and with an argument, when `other` runs first, `*saved = 7`, as Figure 5 shows with `local` at 1000.

See prints nothing here: it stops at the `printf` line and reports a read from the stack memory of a function that has already returned. Stepping out of `remember` shows the frame disappear while `saved` still points into it.

![Three time steps: remember running with local = 42 at 1000; remember returned with 42 still at 1000; other ran and left 7 at 1000, while saved still holds 1000](figures/dangling-slot-reuse.svg)

*Figure 5. The pointer keeps the address 1000, and the value it reads depends on which call used that memory last.*

Returning does not erase memory, so a dangling pointer can seem to work. An optimised build can print an unrelated number, because the optimiser may drop the write of 42, which no correct program can read. The C standard even makes the value of `saved` indeterminate there, so comparing it with another pointer is undefined. Recent gcc releases with `-Wall` warn about storing the address of a local in `saved`; clang gives no warning.

> [!REALRUN] On a real machine
> The same program built with gcc and AddressSanitizer on an x86-64 Linux machine. The report is shortened to its key lines, file paths are cut to the file name, and `...` marks what is left out:
>
> ```text
> $ gcc -fsanitize=address -g -o d dangling.c
> $ ./d
> ==4020==ERROR: AddressSanitizer: stack-use-after-return ...
> READ of size 4 at 0x79f10c4f0020 thread T0
>     #0 0x612a261704cd in main dangling.c:23
> ...
> Address 0x79f10c4f0020 is located in stack ...
>     #0 0x612a26170258 in remember dangling.c:6
> ...
>     [32, 36) 'local' (line 7) <== Memory access ...
> ...
> SUMMARY: AddressSanitizer: stack-use-after-return ...
> ...
> $ ASAN_OPTIONS=detect_stack_use_after_return=0 ./d
> *saved = 42
> ```
>
> Line 23 is the `printf` that reads `*saved`. The report names the dead variable `local` and identifies its function, `remember`, by the line of its opening brace, line 6. Setting the runtime option `detect_stack_use_after_return` to 0, as in the last command, turns this check off, and the program then printed `*saved = 42`.

**Heap memory.** `malloc(n)` reserves `n` bytes at run time and returns their address, and `free(p)` hands the block back for reuse ([Dynamic Memory](/dynamic-memory-in-c#malloc-free) covers both). A freed block holds no object, so every pointer into it dangles:

- Set `p = NULL` right after `free(p)`, so that a later use of `p` usually crashes at once. The C standard defines `free(NULL)` to do nothing, so a second `free(p)` is harmless, whereas freeing the same address twice is undefined.
- A copy made before the free, as in `int *copy = p;`, still dangles, and ASan reports reading through it as "heap-use-after-free".

> [!DEEPER] Going deeper
> [`realloc(p, n)`](/dynamic-memory-in-c#realloc) resizes a block, possibly by moving it to a new address. After a successful call, use only the pointer it returns. The old block counts as freed even when the new pointer holds the same address. [Memory Bugs](/memory-leaks-can-leave-you-broke#use-after-free) covers more heap bugs.

**Interview question.** What is the difference between a null pointer, a wild pointer and a dangling pointer?

> [!SOLUTION] Show solution
> 1. A null pointer holds a known value that means "no object", so a program can test for it.
> 2. A wild pointer has not been given a value, and a dangling pointer holds the address of an object whose lifetime has ended. No test can tell either apart from a valid pointer.
> 3. Dereferencing any of the three is undefined. Only the null pointer can be checked first, which is why pointers are initialised to `NULL` and reset to `NULL` after `free`.

**Interview question.** Each function below returns `s`. Which returns a pointer the caller can use?

- `f` declares `char s[] = "hi";`
- `g` declares `char *s = "hi";`
- `h` declares `static char s[] = "hi";`

> [!SOLUTION] Show solution
> 1. In `f`, `s` is a local array, so it dies when `f` returns and the result dangles. Both compilers warn.
> 2. In `g`, `s` points at a string literal, which lives for the whole program, so the result is valid. A literal must not be modified, so `const char *` is the better return type ([Strings](/strings-in-c-are-special#const-char-pointer)).
> 3. In `h`, `static` makes the array live for the whole program, so the result is valid. Every call returns the same array, so all callers share it: a change made through one result shows up in the others. A function that wrote a new result into such an array on each call would overwrite the earlier result, as the standard function `asctime` does.
> 4. Other fixes for `f` are to let the caller pass in its own buffer, or to use `malloc` and document who frees it.

<Quiz id="q7" />

### Which tool catches which pointer bug {#which-tool}

A sanitizer names each of these bugs, as well as the out-of-bounds read from [Pointer Arithmetic, Arrays and Two-Dimensional Arrays](/pointer-arithmetic-and-arrays#one-past-the-end):

| bug | sanitizer and its report |
|---|---|
| read past a stack array | ASan: `stack-buffer-overflow` |
| read after `free` | ASan: `heap-use-after-free` |
| local used after return | ASan: `stack-use-after-return` |
| null dereference | UBSan: `load of null pointer`; ASan: `SEGV` |
| uninitialised pointer | MemorySanitizer: `use-of-uninitialized-value` |
| subtracting comparator | UBSan: `signed integer overflow` |

> [!SEE] Practice in See
> - [NULL](see:lesson/ptr-null) follows a null pointer from its declaration to the test that guards it.
> - [Returning the address of a local array](see:example/bugs/return-local) stops where the returned pointer is followed after its frame is gone.
> - [Removing from a list and leaving a dangling link](see:example/bugs/list-remove-dangling) frees a node but leaves the link before it pointing at the freed block, so See stops later, far from the mistake.

## Where the flat-address picture breaks {#where-the-model-breaks}

This chapter and the two before it treated a pointer as a number that names a byte, as x86-64 machine code does. The C standard is stricter than the hardware, and optimisers rely on its rules.

- **Arithmetic stays inside one array.** A pointer may move only within one array object and to its one-past-the-end position, where a single variable counts as an array of one element ([Subtracting and comparing pointers](/pointer-arithmetic-and-arrays#pointer-subtraction)). Adjacent variables are not one array.
- **Objects are accessed through their own type.** Access an object only through a pointer to its own type (signed, unsigned and const versions are allowed) or a character type such as `unsigned char *`, as `show_bytes` does. Reading a `float` through an `int *` breaks this rule, called strict aliasing, and the optimiser assumes that the two pointer types do not share memory. To reinterpret the bytes, copy them with `memcpy` into an object of the other type, or use a union ([Floating-Point Numbers](/know-your-floats-better#type-punning)).
- **Alignment is required.** Converting a pointer to a pointer type whose alignment it does not meet is undefined. On x86-64 an `int` must sit at an address that is a multiple of 4, so converting a `char *` that holds 1001 to `int *` is undefined.

Because undefined behaviour can change with the optimisation level, test both a sanitizer build and a normal build at the level you ship.

<Quiz id="q8" />

The next chapter, [Strings](/strings-in-c-are-special), applies all of this to the most common pointer in C, the `char *` that walks along a string.
