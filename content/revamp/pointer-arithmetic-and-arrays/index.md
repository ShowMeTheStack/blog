---
title: "Pointer Arithmetic, Arrays and Two-Dimensional Arrays"
slug: "pointer-arithmetic-and-arrays"
date: "2023-12-23T21:41:24.973Z"
updated: "2026-12-13"
description: "What p + 1 means for different types, how pointers are subtracted and compared, and why going past the end of an array is undefined. Then how arrays turn into pointers, where they do not, and how two-dimensional arrays work as arrays of rows."
tags: [c-programming, pointers, pointer-arithmetic, arrays, multidimensional-arrays]
series: "c-programming"
series_order: 24
teaches: [pointer-arithmetic, pointer-scaling, pointer-subtraction, one-past-the-end, array-decay, subscript-equivalence, subscript-as-pointer-arithmetic, sizeof-array-vs-pointer, pointer-to-array, pointer-to-array-type, 2d-array-memory-layout, int-star-star-vs-int-array-of-array, array-parameter-adjustment]
mentions: [ptrdiff-t, pointer-comparison, increment-operators, struct-padding, undefined-behaviour, address-sanitizer, undefined-behavior-sanitizer, effective-type, alignment, little-endian, row-major-order, variable-length-array, string-literal-initialiser, jagged-array, typeof, unsequenced-modification-ub]
prerequisites: [an-introduction-to-pointers, introduction-to-arrays]
merged_from: [even-pointers-have-to-do-maths, whats-in-a-name, basic-pointer-programming-questions]
---

Most C code reaches array elements through pointers: loops move a pointer from element to element, and functions such as `memcpy` and `qsort` receive a pointer to the first element and a count. Two-dimensional arrays add questions of their own, such as what `m + 1` points at and why an `int **` cannot hold a matrix. This chapter builds all of these rules from one fact, that the elements of an array sit next to each other in memory.

**Prerequisites:** [Pointers in C](/an-introduction-to-pointers) for addresses, `&` and `*`, and [Arrays](/introduction-to-arrays) for declaring, initialising and looping over arrays and for row-major order. The diagrams place every array at address 1000; real addresses are longer, but the distances are the same.

## Adding an integer to a pointer {#pointer-arithmetic}

To visit every element of an array you can use an index, `a[i]`, or keep a pointer to the current element and move it along. Moving a pointer is called pointer arithmetic, and the same arithmetic is hidden inside every subscript.

If `p` points at an element of an array, then `p + 1` points at the following element. The compiler knows the element type from the type of `p`, so it knows how many bytes to skip: 1 for a `char`, 4 for an `int` and 8 for a `double` on a typical machine. You count in elements and the compiler converts the count into bytes.

Suppose `int a[5]` starts at address 1000 and `int *p = a;`, which makes `p` point at `a[0]`, so it holds 1000. Then `p + 1` holds 1004 and `p + 2` holds 1008. As a `double *`, the same `p + 1` would hold 1008, and for a 12-byte structure of three `float` members, such as `struct Point3D` in the program below, it would hold 1012.

![A byte ruler from 1000 to 1024 with four rows. For a char pointer p, p + 1 and p + 2 are at 1001 and 1002; for an int pointer at 1004 and 1008; for a double pointer at 1008 and 1016; for a pointer to struct Point3D at 1012 and 1024.](figures/stride-by-type.svg)

*Figure 1. The same 24 bytes seen through four pointer types. Each step of p + 1 covers one whole element.*

The program in the box below measures the step for four types. For now, read `(char *)q - (char *)p` as the number of bytes from `p` to `q`, and `%td` as the `printf` format for such a difference; the section on [subtraction](#pointer-subtraction) explains both.

<details><summary>Full program</summary>

```c title="stride.c"
#include <stdio.h>

struct Point3D { float x, y, z; };

int main(void)
{
    char c[3];
    int i[3];
    double d[3];
    struct Point3D s[3];

    /* bytes from p to p + 1 */
    printf("char     %td\n",
           (char *)(c + 1) - (char *)c);
    printf("int      %td\n",
           (char *)(i + 1) - (char *)i);
    printf("double   %td\n",
           (char *)(d + 1) - (char *)d);
    printf("Point3D  %td\n",
           (char *)(s + 1) - (char *)s);
    return 0;
}
```

On a typical 64-bit machine it prints:

```text output-of="stride.c"
char     1
int      4
double   8
Point3D  12
```

</details>

Padding changes nothing, because `sizeof` already counts it ([structures](/you-need-structures#padding-alignment)): consecutive elements are always exactly `sizeof(T)` bytes apart.

That gives the general rule. Let the array start at address $A$, let each element have size $s = \text{sizeof}(T)$, and let $P$ point at element $k$. Contiguity says that element $k$ starts $k$ steps of $s$ bytes after the start, so

$$
\begin{aligned}
\text{addr}(P) &= \text{addr}(a[k]) \\
&= A + k\,s \\
\text{addr}(P + N) &= A + (k + N)\,s \\
&= \text{addr}(P) + N\,s
\end{aligned}
$$

> [!DEFINITION] Pointer plus integer
> If `P` points at element $k$ of an array (an array name counts as a pointer to element 0) and $N$ is an integer, `P + N` points at element $k + N$, and its address is $\text{addr}(P) + N \cdot \text{sizeof}(*P)$. `P - N` points at element $k - N$. Both are defined only when the result stays inside the array or lands exactly one past its last element, a rule examined [below](#one-past-the-end).

**Worked problem 1.** `int a[5]` is at address 1000 and `int *p = a;`. What address does `p + 3` hold, and therefore where is `a[3]`? What address does `(char *)p + 1` hold?

> [!SOLUTION] Show solution
> 1. `p` has type `int *` and holds 1000, so each step is $\text{sizeof}(\text{int}) = 4$ bytes, and `p + 3` holds
>
>    $$
>    1000 + 3 \cdot 4 = 1012
>    $$
>
> 2. `p + 3` points at element 3, so `a[3]` is at 1012.
> 3. The cast happens first: `(char *)p` is a `char *` holding 1000. Adding 1 to a `char *` moves by $\text{sizeof}(\text{char}) = 1$ byte, so `(char *)p + 1` holds
>
>    $$
>    1000 + 1 \cdot 1 = 1001
>    $$

A `void *` has no element type and therefore no step. ISO C does not allow `p + 1` on it, although gcc and clang accept it as an extension that moves one byte; [const, void and invalid pointers](/const-void-and-invalid-pointers#void-rules) explains the rule.

<Quiz id="q1" />

### `*p++` and its relatives {#increment-forms}

Loops that copy or scan arrays are often written with `*p++`, which means "use the current element, then move to the next one". It works because postfix `++` binds more tightly than unary `*`, so `*p++` is read as `*(p++)`. The increment applies to `p`, and the `*` applies to the value that `p++` produces, which is the old value of `p`. The best-known use is the string copy loop `while ((*d++ = *s++)) ;`, which [The String and Character Libraries](/string-functions-and-text-processing#implementing) takes apart.

Three similar-looking expressions do different things. Each row of the table starts from the same state: `int a[] = {10, 20, 30};` at address 1000 and `int *p = a;`, so `p` holds 1000.

| Expression | Read as | Value | Afterwards |
|---|---|---|---|
| `*p++` | `*(p++)` | 10 | `p` is 1004 |
| `(*p)++` | `++` applied to `*p` | 10 | `a[0]` is 11 |
| `*++p` | `*(++p)` | 20 | `p` is 1004 |
| `++*p` | `++(*p)` | 11 | `a[0]` is 11 |

The first and third forms move the pointer; the second and fourth change `a[0]`. Prefix forms produce the value after the change, postfix forms the value before it. The same precedence rule applies without `++`: unary `*` binds more tightly than binary `+`, so `*p + 1` is `(*p) + 1`, which is 11, while `*(p + 1)` is `a[1]`, which is 20.

One caution applies to all four. An expression such as `*p++ + *p` modifies `p` and also reads it, with nothing to order the two accesses. The C standard calls such accesses unsequenced and makes the expression undefined, as [Who Wins?](/who-wins#unsequenced-ub) explains. Write two statements instead.

**Worked problem 2.** Starting again from `int a[] = {10, 20, 30};` at 1000 and `int *p = a;`, the program runs `int x = *p++;` and then `int y = ++*p;`. What are `x`, `y`, the address in `p`, and the contents of `a`?

> [!SOLUTION] Show solution
> 1. `*p++` is `*(p++)`. It produces the element at the old address 1000, so x is 10, and it moves `p` one `int` forward, so `p` now holds
>
>    $$
>    1000 + 1 \cdot 4 = 1004
>    $$
>
> 2. `++*p` is `++(*p)`. It increments the element at 1004, which is `a[1]`, and produces the new value, so $y = 20 + 1 = 21$.
> 3. The pointer is not moved by the second statement. At the end `p` holds 1004 and `a` is `{10, 21, 30}`.

<Quiz id="q2" />

## Subtracting and comparing pointers {#pointer-subtraction}

Subtracting pointers counts elements, which tells you how far apart two pointers are and, measured from the start of the array, which element a pointer points at. If `p` points at element $i$ and `q` at element $j$ of the same array, then `q - p` is $j - i$. The result has the signed integer type `ptrdiff_t`, declared in `<stddef.h>`, and `printf` prints it with `%td`.

![Eight 12-byte cells pts[0] to pts[7] from address 1000. p = &pts[2] points at 1024 and q = &pts[7] at 1084; a bracket between them reads 60 bytes = 5 elements of 12.](figures/pointer-subtraction.svg)

*Figure 2. Subtraction measures the bytes between two pointers and divides by the element size.*

In general, for two pointers of type `T *` into the same array,

$$
q - p = \frac{\text{addr}(q) - \text{addr}(p)}{\text{sizeof}(T)}
$$

and the division is always exact. Both addresses have the form $A + k\,s$, so their difference is a whole multiple of $s$. To count bytes instead of elements, convert both pointers to `char *` before subtracting.

**Worked problem 3.** `struct Point3D pts[10];` is at address 1000, with 12-byte elements, as in Figure 2. What are `&pts[7] - &pts[2]` and `&pts[2] - &pts[7]`, and what is the difference when both pointers are first converted to `char *`?

> [!SOLUTION] Show solution
> 1. Each element is 12 bytes, so
>
>    $$
>    \begin{aligned}
>    \&\text{pts}[2] &= 1000 + 2 \cdot 12 = 1024 \\
>    \&\text{pts}[7] &= 1000 + 7 \cdot 12 = 1084
>    \end{aligned}
>    $$
>
> 2. The byte distance is 60, and
>
>    $$
>    \begin{aligned}
>    \&\text{pts}[7] - \&\text{pts}[2]
>    &= \frac{1084 - 1024}{12} \\
>    &= \frac{60}{12} = 5
>    \end{aligned}
>    $$
>
> 3. Reversing the order gives $-5$.
> 4. As `char *` pointers they differ by 60, because the element size of `char` is 1.

These are the rules for combining two pointers.

- **Adding two pointers** is not allowed. The sum of addresses 1024 and 1084 does not name any element, and `p + q` is a compile-time error.
- **Subtracting** is defined only when both pointers point into the same array, or one past its last element, and their element types are the same apart from qualifiers such as `const`. So an `int *` minus a `const int *` is fine, but an `int *` minus a `char *` is a compile-time error. Subtracting pointers to two unrelated variables is undefined.
- **Equality**, `==` and `!=`, works for any two valid pointers of compatible type (in practice, pointers to the same type, or one of them `void *`), including pointers to different objects and null pointers. Two pointers to objects compare equal when they point at the same object.
- **Ordering**, `<`, `<=`, `>` and `>=`, is defined within one array (including the one-past-the-end position) and between members of one structure, where a member declared later compares greater. Ordering pointers into two different arrays is undefined.

For these rules a single variable that is not an array counts as an array of one element. So for `int x;` the expression `&x + 1` is a valid one-past-the-end pointer, and `(&x + 1) - &x` is 1.

> [!DEEPER] Going deeper
> Why would `p < q` be undefined for two different arrays when the machine can compare any two numbers? The rule allows for older segmented machines, whose addresses were a segment number plus an offset, and optimisers may assume that a valid program does not compare unrelated pointers. To order pointers across objects, convert each one to `void *` and then to the integer type `uintptr_t` from `<stdint.h>`, where the implementation provides it; the result is implementation-defined rather than undefined. A difference must also fit in `ptrdiff_t`, so subtracting the ends of a `char` array larger than `PTRDIFF_MAX` bytes is undefined.

<Quiz id="q3" />

## The one-past-the-end rule {#one-past-the-end}

Every loop over an array needs a place to stop, and with pointers the natural stopping point is the address just after the last element. C allows a pointer to that address to be formed and compared, under the conditions below.

For an array of $N$ elements, the valid results of pointer arithmetic are `a + 0` up to and including `a + N`. The last of these, the one-past-the-end pointer, may be formed, compared and subtracted, but it must not be dereferenced, because no element lives there. Any other result, such as `a + N + 1` or `a - 1`, is undefined even if it is never dereferenced. A block from `malloc` that holds $N$ elements counts as an array of $N$ for these rules ([Dynamic Memory](/dynamic-memory-in-c#malloc-free)).

With `int a[5]` at 1000, the pointer `a + 5` holds 1020. A loop may run `for (p = a; p < a + 5; p++)` and compare against 1020 on every step. Reading `*(a + 5)` is the [out-of-bounds read](/introduction-to-arrays#out-of-bounds) `a[5]` and is undefined, although many machines quietly return whatever bytes follow the array. Computing `a + 6`, the address 1024, is not allowed at all.

![int a[5] as five cells from 1000 to 1016. a + 5 at 1020 is a dashed empty cell labelled form, compare, subtract, do not read. a - 1 at 996 and a + 6 at 1024 are crossed out as positions that may not even be formed.](figures/one-past-the-end.svg)

*Figure 3. The six valid pointers into int a[5] are a + 0 to a + 5. Only the first five may be read through.*

The program below stops two loops at the one-past-the-end pointer `end`. The second walks two pointers side by side and gets each index by subtracting the start of the array.

```c title="walk.c"
#include <stdio.h>

int main(void)
{
    int arr[] = {10, 20, 35, 41, 50};
    size_t n = sizeof arr / sizeof arr[0];
    /* one past the end */
    int *end = arr + n;
    int sum = 0;

    for (int *p = arr; p < end; p++)
        sum += *p;
    printf("sum = %d, average = %.2f\n",
           sum, (double)sum / n);

    int *prev = arr;
    for (int *cur = arr + 1; cur < end; cur++) {
        printf("arr[%td] - arr[%td] = %d\n",
               cur - arr, prev - arr,
               *cur - *prev);
        prev++;
    }
    return 0;
}
```

<SeeLink src="verify/see/walk.c" label="Step through this in See" />

It prints `sum = 156, average = 31.20` and then the four differences `arr[1] - arr[0] = 10`, `arr[2] - arr[1] = 15`, `arr[3] - arr[2] = 6` and `arr[4] - arr[3] = 9`.

The next program breaks this rule. It intends to print every second element of an array of five doubles, but it takes five steps of two elements each.

```c title="every_second.c"
#include <stdio.h>

int main(void)
{
    double doubles[] = {1.1, 2.2, 3.3, 4.4, 5.5};
    double *ptr = doubles;

    for (int i = 0; i < 5; ++i) {
        printf("step %d: %.1f\n", i, *ptr);
        /* BUG: five steps of 2 run past the end */
        ptr += 2;
    }
    return 0;
}
```

<SeeLink src="verify/see/every_second.c" label="Step through this in See" />

Trace it with `doubles` at 1000. The array occupies the 40 bytes from 1000 up to 1039. Steps 0 to 2 visit 1000, 1016 and 1032, indices 0, 2 and 4, which are fine. Step 3 reads index 6 at 1048, 48 bytes from the start, and step 4 reads index 8 at 1064, 64 bytes in; See flags the second as a read of stack memory that was never given a value, while the first lands on bytes of the stack frame that already hold something else and goes unflagged. The program is undefined from the moment `ptr` moves beyond 1040, the one-past-the-end address, before anything is read.

Testing `ptr < doubles + 5` instead looks like a fix, but after index 4 the loop still computes `doubles + 6`, beyond one past the end. A strided loop should count with an index `i` that starts at 0 and grows by 2 while `i < 5`, forming `doubles + i` only when `i` is in range.

> [!REALRUN] On a real machine
> Built with gcc on x86-64 Linux, the plain program printed the three expected values, then two zeros read from beyond the array, and exited normally:
>
> ```text
> step 0: 1.1
> step 1: 3.3
> step 2: 5.5
> step 3: 0.0
> step 4: 0.0
> ```
>
> The same source built with AddressSanitizer (`-fsanitize=address`) stopped at the first bad read. These are the key lines of its report, with long lines shortened at `...`:
>
> ```text
> ERROR: AddressSanitizer: stack-buffer-overflow ...
> READ of size 8 at 0x7067ddff0060 thread T0
> ... located in stack of thread T0 at offset 96 in frame
>   This frame has 1 object(s):
>     [48, 88) 'doubles' (line 5) ...
> ```
>
> `doubles` occupies bytes 48 to 87 of the stack frame, and the read is at offset 96, which is $96 - 48 = 48$ bytes into the array, at index 6, as the trace predicted. Other compilers lay out the frame differently, and the plain run may print other values or crash. [Debugging with gdb](/simple-debugging-with-gdb#sanitizers) shows how to run the sanitizers.

**Worked problem 4.** With `int a[5];` and `int sum = 0;`, a loop starts at `int *p = a`, tests `p <= a + 5`, runs `sum += *p;` and then `p++`. What is wrong with it?

> [!SOLUTION] Show solution
> 1. The loop runs while `p <= a + 5`, so it also runs with `p == a + 5`. With `a` at 1000 it visits 1000, 1004 and so on in steps of 4, six addresses in all, and the last one is
>
>    $$
>    1000 + 4 \cdot 5 = 1020
>    $$
>
> 2. The last of these is the one-past-the-end address 1020. Forming and comparing it is fine, but `*p` at that point reads `a[5]`, which does not exist. The behaviour is undefined.
> 3. The fix is `p < a + 5`.

> [!DEEPER] Going deeper
> Forming a pointer like `a + 6` is undefined even though no memory is touched. On some older segmented machines, which split an address into a segment and an offset, merely loading an invalid address into a processor register caused a hardware trap, and optimisers rely on the rule: since a valid pointer stays within its array or one past it, the compiler may assume that `p + n < p` is false for positive `n` and delete a check written that way.
>
> The rule also breaks a common backward loop that starts at `a + n - 1` and runs `p--` while `p >= a`: its last `p--` forms `a - 1`, so a compiler may treat `p >= a` as always true. Starting with `p = a + n` and looping with `while (p > a) sum += *--p;` stays inside the rule.
>
> Finally, `&a[5]` is allowed and is exactly `a + 5`, because the C standard says that in `&E1[E2]` neither the `&` nor the implied `*` is evaluated. A bare `a[5]` reads beyond the array and is undefined.

> [!SEE] Practice in See
> - [Pointer arithmetic](see:lesson/ptr-arith) steps three pointers of different types and shows each `+ 1` covering one whole element.
> - [Pointer difference and comparison](see:lesson/ptr-difference) subtracts two pointers into an array and turns a pointer back into an index.
> - [One past the end](see:lesson/array-past-end) runs a loop one step too far and stops where the array ends.
> - [Binary search that looks one past the end](see:example/bugs/binary-search-past-end) hides a read of `a[n]` for you to find.

<Quiz id="q4" />

## Arrays and pointers {#arrays-and-pointers}

Arrays and pointers behave alike in most expressions, and the few places where they differ explain most surprises.

### Why `a[i]` means `*(a + i)` {#subscript-equivalence}

In most expressions, an array is converted automatically to a pointer to its first element: for `int a[5]`, writing `a` in `a + 1`, in `*a` or as a function argument produces an `int *` that points at `a[0]`. This is called array-to-pointer conversion, or informally decay.

The subscript operator is then defined in terms of pointer arithmetic. The C standard defines `E1[E2]` to mean `(*((E1) + (E2)))`. So `a[i]` means `*(a + i)`, where `a` first converts to `&a[0]`, the addition moves $i$ elements forward, and `*` reaches the element. Three consequences follow.

- `p[i]` works on any pointer, not only on array names, and a negative index such as `p[-1]` is allowed when the result stays inside the array.
- `a[i]` and `*(a + i)` are interchangeable everywhere.
- Since `a + 2` and `2 + a` are the same sum, `2[a]` means `*(2 + a)` and is legal, a popular interview question.

**Worked problem 5.** An `int a[5]` holding 10, 20, 30, 40 and 50 is at address 1000 and `int *p = &a[2];`. What are `p[-1]`, `p[1]` and `2[a]`?

> [!SOLUTION] Show solution
> 1. `p` points at `a[2]`, two ints after the start, so it holds
>
>    $$
>    1000 + 2 \cdot 4 = 1008
>    $$
>
> 2. `p[-1]` is `*(p - 1)`. The pointer `p - 1` holds $1008 - 4 = 1004$, the address of `a[1]`, so `p[-1]` is 20.
> 3. `p[1]` is `*(p + 1)`, the int at $1008 + 4 = 1012$, which is `a[3]` = 40.
> 4. `2[a]` is `*(2 + a)`, the same sum as `a + 2`, so it is `a[2]` = 30.

### Where an array is not a pointer {#array-is-not-pointer}

In a few places the array keeps its array type, and there the array and a pointer give different answers. An array is not converted when it is

1. the operand of `sizeof`, so `sizeof a` is the size of the whole array;
2. the operand of unary `&`, so `&a` is the address of the whole array, with its own type;
3. a string literal used to initialise an array, as in `char s[] = "hi";`. The literal `"hi"` is itself an array of 3 chars, and here it is not converted to a pointer; its characters are copied into `s` ([Strings](/strings-in-c-are-special#array-vs-pointer) covers strings).

Since C23 there is a fourth case: the operand of `typeof` or `typeof_unqual`, operators that name the type of an expression, so `typeof(a)` is `int[5]`.

An array is also not assignable. Given `int a[5], b[5];`, both `a = b;` and `a++` are compile-time errors, because `a` designates the block of five ints itself and there is no pointer variable to change; `p++` on `int *p = a;` compiles. And `sizeof(a + 0)` is 8 on a 64-bit machine, the size of a pointer, because the addition converts `a` before `sizeof` sees it.

The second exception gives `&a` a type of its own: it points at the whole array, so its type is pointer to array of five ints, written `int (*)[5]`. The type decides the step. With `a` at 1000, `a + 1` is 1004, one `int` further, while `&a + 1` is 1020, one whole array further, which is the one-past-the-end address of `a`.

![int a[5] as five cells from 1000 to 1020. Arrows show a, &a[0] and &a at 1000, a + 1 at 1004 and &a + 1 at 1020, one past the end.](figures/array-vs-address-of-array.svg)

*Figure 4. Three expressions share the address 1000. The step of + 1 depends on the type: 4 bytes for a pointer to int, 20 bytes for a pointer to the whole array.*

The next program checks these numbers.

```c title="arrays.c"
#include <stdio.h>

int main(void)
{
    int a[5] = {10, 20, 30, 40, 50};
    int *p = a;

    printf("sizeof a = %zu, sizeof p = %zu\n",
           sizeof a, sizeof p);
    printf("a == &a[0]: %d, a == &a: %d\n",
           (void *)a == (void *)&a[0],
           (void *)a == (void *)&a);
    printf("a + 1  is %td bytes after a\n",
           (char *)(a + 1) - (char *)a);
    printf("&a + 1 is %td bytes after a\n",
           (char *)(&a + 1) - (char *)a);
    printf("a[2] = %d, *(a + 2) = %d, ",
           a[2], *(a + 2));
    printf("2[a] = %d, p[2] = %d\n",
           2[a], p[2]);
    return 0;
}
```

```text output-of="arrays.c"
sizeof a = 20, sizeof p = 8
a == &a[0]: 1, a == &a: 1
a + 1  is 4 bytes after a
&a + 1 is 20 bytes after a
a[2] = 30, *(a + 2) = 30, 2[a] = 30, p[2] = 30
```

<SeeLink src="verify/see/arrays.c" label="Step through this in See" />

In See, a 32-bit machine, `sizeof p` is 4 and the other lines are the same.

The program compares the three addresses as `void *`, the generic pointer type, because `a == &a` written directly compares the incompatible types `int *` and `int (*)[5]`, which the compiler reports.

**Worked problem 6.** This one is asked in many interviews. An `int a[5]` holding 10, 20, 30, 40 and 50 is at address 1000, and `int *e = (int *)(&a + 1);`. What are the values of `*(a + 1)` and `*(e - 1)`?

> [!SOLUTION] Show solution
> 1. In `*(a + 1)` the array converts to `int *`, so `a + 1` holds 1004, the address of `a[1]`, and the value is 20.
> 2. In `&a` the array does not convert. `&a` has type `int (*)[5]`, so `&a + 1` steps by $\text{sizeof}(\text{int}[5]) = 20$ bytes:
>
>    $$
>    1000 + 1 \cdot 20 = 1020
>    $$
>
> 3. The cast to `int *` keeps the address 1020 but changes the step to $\text{sizeof}(\text{int}) = 4$. So `e - 1` holds
>
>    $$
>    1020 - 4 = 1016
>    $$
>
>    which is the address of `a[4]`, and `*(e - 1)` is 50.
> 4. The answer is 20 and 50. `e` itself is the one-past-the-end pointer of `a`, so `*e` would read beyond the array.

> [!DEEPER] Going deeper
> The common belief that an array name is a pointer breaks a classic program with two files. One defines `int a[5];` and the other declares `extern int *a;`. The second file reads the first 8 bytes of the array as a pointer, the same mistake as the `int **` cast [below](#int-pp-vs-2d). The build does not catch it, because the linker does not compare types; the declaration must match the definition, as in `extern int a[];`. [Globals, extern, and static](/global-variables-are-one-of-a-kind#extern) explains `extern`.

### Array parameters are pointers {#array-parameters}

A function cannot receive an array by value. A parameter declared with array syntax, as in `void show(int arr[], int n)`, is adjusted to `int *arr`, and a size inside the brackets, as in `int arr[10]`, is ignored. The same adjustment turns `char *argv[]` in `main` into `char **argv`, because the elements are pointers, while a 2-D parameter `int m[][4]` becomes `int (*m)[4]`, as the [section on 2-D parameters](#passing-2d) shows. The call `show(myArray, 5)` then passes `myArray` the usual way, converted to a pointer to its first element.

```c title="param.c"
#include <stdio.h>

void show(int arr[], int n)
{
    printf("in show: sizeof arr = %zu, n = %d\n",
           sizeof arr, n);
}

int main(void)
{
    int myArray[5] = {1, 2, 3, 4, 5};

    printf("in main: sizeof myArray = %zu\n",
           sizeof myArray);
    show(myArray, 5);
    return 0;
}
```

The program prints `in main: sizeof myArray = 20` and then `in show: sizeof arr = 8, n = 5`. Inside `show`, `arr` is a pointer, so `sizeof arr` is the size of a pointer, the trap that `count_inside` showed in [Arrays](/introduction-to-arrays#passing). This is why array functions take the element count as a separate parameter or rely on a terminator, as string functions do.

Passing `&myArray` instead is a type error: its type `int (*)[5]` does not match the `int *` parameter, so compilers reject `show(&myArray, 5)` or warn about it, even though the address is the same.

A function cannot return an array either. It can fill a buffer that the caller passes in, or return a structure that contains the array. Returning a pointer to a local array leaves the caller with a [dangling pointer](/const-void-and-invalid-pointers#dangling-pointers).

> [!DEEPER] Going deeper
> C99 lets you write `void f(int arr[static 5])`. The parameter is still `int *`, but every call promises a pointer to at least five elements. Breaking the promise, for example by passing a 3-element array or `NULL`, is undefined, and the compiler may assume `arr` is not null.

> [!SEE] Practice in See
> - [Walking an array with a pointer](see:example/pointers/array-walk) sums an array by index, by `*(a + i)` and by a moving pointer.
> - [sizeof and the vanishing array](see:example/arrays/sizeof-decay) prints `sizeof` of the same array in `main` and inside a function.
> - [sizeof on an array parameter](see:example/bugs/sizeof-pointer-param) is a `memset` that clears too much, for See to catch.

<Quiz id="q5" />

## Two-dimensional arrays {#two-d-arrays}

Two-dimensional arrays use the same rules one level deeper, where the wrong type can give a program that compiles and then crashes.

### Rows and a pointer to a row {#pointer-to-row}

C has no separate matrix type. `int m[3][4]` is an array of 3 rows, each of type `int[4]` and 16 bytes long, stored one after another as one 48-byte block in the row-major order described in [Arrays](/introduction-to-arrays#row-major). In the examples, `m` holds 10, 20, ..., 120 row by row, as in Figure 5.

Like any array, `m` converts to a pointer to its first element, and that element is a row. So `int (*rp)[4] = m;` makes `rp` a pointer to a row, of type `int (*)[4]`, and `rp + 1` moves 16 bytes, one whole row.

Read the declaration `int (*rp)[4]` from the name outward. The parentheses attach `*` to `rp` first, so `rp` is a pointer, 8 bytes on a typical 64-bit machine, and what it points at is an `int[4]`. Without them, `int *rp[4]` declares an array of four pointers to int, 32 bytes, because `[]` binds more tightly than unary `*` and attaches `[4]` to `rp` first.

![Top: int m[3][4] drawn as three rows, with rp, rp + 1 and rp + 2 pointing at the rows at 1000, 1016 and 1032. Bottom: the same twelve ints as one block from 1000, with m[2][3] at 1044 highlighted.](figures/2d-array-rows.svg)

*Figure 5. A pointer to a row moves 16 bytes per step. The element m[2][3] sits 32 + 12 bytes into the block.*

With `m` at 1000, row $i$ starts at $1000 + 16i$ and element $j$ of that row is $4j$ bytes further:

$$
\begin{aligned}
\text{addr}(m[i][j]) &= 1000 + 16i + 4j \\
\text{addr}(m[2][3]) &= 1000 + 32 + 12 \\
&= 1044
\end{aligned}
$$

The expression `*(*(rp + 2) + 3)` reaches the same element one type at a time.

**Worked problem 7.** With `m` at 1000 and `int (*rp)[4] = m;`, give the type and the address or value of each step of `*(*(rp + 2) + 3)`. Is `*(rp + 2)` an address?

> [!SOLUTION] Show solution
> 1. `rp + 2` has type `int (*)[4]` and holds $1000 + 2 \cdot 16 = 1032$.
> 2. `*(rp + 2)` is row 2 itself, an `int[4]` array that starts at 1032.
> 3. That array converts to an `int *` holding 1032.
> 4. `*(rp + 2) + 3` moves three ints, to $1032 + 3 \cdot 4 = 1044$.
> 5. The outer `*` gives the int at 1044, which is `m[2][3]` = 120.
> 6. `*(rp + i)` is often called the address of row `i`. Strictly, it is the row itself, an array, and it becomes an address only through the conversion in step 3.

For any `T m[R][C]` the same reasoning gives the general [row-major formula](/introduction-to-arrays#row-major).

The expressions around `m` differ in type, which decides both `sizeof` and the step. With `m` at 1000 and 8-byte pointers:

| Expression | Type | Value | sizeof |
|---|---|---|---|
| `m` | `int[3][4]` | 1000 | 48 |
| `m[0]` | `int[4]` | 1000 | 16 |
| `*m` | `int[4]` | 1000 | 16 |
| `&m` | `int (*)[3][4]` | 1000 | 8 |
| `m + 1` | `int (*)[4]` | 1016 | 8 |
| `&m[0][0]` | `int *` | 1000 | 8 |

The value column is the address after conversion, and `*m` is `m[0]` because `*m` means `*(m + 0)`. The first two `sizeof` values give the row count, as in the matrix program of [Arrays](/introduction-to-arrays#row-major), and only on the array itself.

The precedence rule from the declaration of `rp` applies in expressions too. With `rp` set to `m`, the expression `*rp[1]` means `*(rp[1])`, which is `m[1][0]` = 50, while `(*rp)[1]` is `m[0][1]` = 20.

### Passing a 2-D array to a function {#passing-2d}

To pass `m` to a function, the parameter must be a pointer to a row, `int (*m)[4]`, also written `int m[][4]`, with the row count as a separate argument. Every dimension except the first must be given, as [Arrays](/introduction-to-arrays#row-major) noted, because the function computes $16i$ from the row size. [Arrays](/introduction-to-arrays#vla) shows the variable-length array form, where the column count is a parameter too. The program below passes `m` this way and checks the row step and the value of `*(*(rp + 2) + 3)` from above.

```c title="matrix.c"
#include <stdio.h>

void print_matrix(int (*m)[4], int rows)
{
    for (int i = 0; i < rows; i++) {
        for (int j = 0; j < 4; j++)
            printf("%4d", m[i][j]);
        printf("\n");
    }
}

int main(void)
{
    int m[3][4] = {{10, 20, 30, 40},
                   {50, 60, 70, 80},
                   {90, 100, 110, 120}};
    int (*rp)[4] = m;

    print_matrix(m, 3);
    printf("rp + 1 is %td bytes after rp\n",
           (char *)(rp + 1) - (char *)rp);
    printf("*(*(rp + 2) + 3) = %d\n",
           *(*(rp + 2) + 3));
    return 0;
}
```

```text output-of="matrix.c"
  10  20  30  40
  50  60  70  80
  90 100 110 120
rp + 1 is 16 bytes after rp
*(*(rp + 2) + 3) = 120
```

<SeeLink src="verify/see/matrix.c" label="Step through this in See" />

> [!DEEPER] Going deeper
> The twelve ints are contiguous, but the rules of pointer arithmetic treat each row as a separate array of 4 ints, so one `int *` may not walk across all of them. In particular, `m[0][5]` is undefined even though its address, 1020, is that of `m[1][1]`, and an optimiser may assume that an index into a row stays below 4. Byte access through `unsigned char *` and `memcpy(dst, m, sizeof m)` always cover the whole matrix. Passing `&m[0][0]` with the count 12 to a function that takes an `int *` works on mainstream compilers and is common, but a strict reading of the standard limits that pointer to the first row.

<Quiz id="q6" />

### Why `int **` is not a 2-D array {#int-pp-vs-2d}

Since `m[i][j]` works on the array, and `p[i][j]` also compiles when `p` is an `int **`, it is tempting to store `m` in an `int **`. Recent gcc rejects the plain assignment `int **ptr = m;` as an incompatible pointer type, and clang warns. A cast, `int **ptr = (int **)m;`, silences it, and `ptr[0][0]` then compiles cleanly even though `m` holds no pointers.

![Top: good points at rows, whose three entries 1000, 1016 and 1032 point at the rows of m. Bottom: ptr, which is m cast to a pointer to pointer, reads the bytes 0a 00 00 00 14 00 00 00, the two ints 10 and 20, as one 64-bit value, 85 899 345 930.](figures/2d-array-vs-int-pp.svg)

*Figure 6. A pointer to pointer needs real pointers to follow. The cast makes ptr treat two ints as one address.*

To see what goes wrong, follow the types in the bottom half of Figure 6. `ptr` holds 1000. Because `ptr` is an `int **`, the expression `ptr[0]` means "read the `int *` stored at 1000", so it reads 8 bytes, although no pointer is stored there. Those 8 bytes are the ints `m[0][0]` = 10 and `m[0][1]` = 20, so `ptr[0]` reads the two ints as one 8-byte address. Then `ptr[0][0]` reads an `int` at that address. No object of the program lives there, so the behaviour is undefined.

> [!DEEPER] Going deeper
> On a little-endian machine, which includes x86-64 and most ARM systems, a multi-byte number is stored with its least significant byte at the lowest address. Written in hexadecimal, the 8 bytes are therefore `0a 00 00 00 14 00 00 00`, where hex `0a` is 10 and hex `14` is 20. Read as one 64-bit number, the first four bytes form its low half and the next four its high half, so the value is the low int plus the high int times $2^{32}$:
>
> $$
> \begin{aligned}
> \text{ptr}[0] &= \text{low} + \text{high} \cdot 2^{32} \\
> &= 10 + 20 \cdot 2^{32} \\
> &= 85\,899\,345\,930
> \end{aligned}
> $$
>
> Even this first read is undefined: reading an `int` as if it were an `int *` breaks C's effective-type rule, under which an object may be read only through its own type, a character type or a few related types.

There are two correct ways to reach the elements of `m` through a pointer; the top half of Figure 6 shows the second one.

1. A pointer to a row, `int (*rp)[4] = m;`, has the right type, so `rp[i][j]` uses the formula $1000 + 16i + 4j$ and needs no extra memory.
2. An array of row pointers. Declare `int *rows[3]`, initialise it with `m[0]`, `m[1]` and `m[2]`, and set `int **good = rows;`. Now real pointers exist: `good[i]` reads `rows[i]`, which holds 1000, 1016 or 1032, so `good[2][3]` reads the int at $1032 + 12 = 1044$, which is 120.

Both work because array-to-pointer conversion happens once, at the outer level only. An array of `T` converts to a `T *`. `rows` is an array of `int *`, so it converts to `int **`, while `m` is an array of `int[4]`, so it converts to `int (*)[4]`, a type different from `int **`.

The program below prints `good[2][3]` through the row pointers and then makes the bad cast.

```c title="bad_int_pp.c"
#include <stdio.h>

int main(void)
{
    int m[3][4] = {{10, 20, 30, 40},
                   {50, 60, 70, 80},
                   {90, 100, 110, 120}};
    int *rows[3] = {m[0], m[1], m[2]};
    int **good = rows;
    printf("good[2][3] = %d\n", good[2][3]);

    /* BUG: m holds ints, not pointers */
    int **ptr = (int **)m;
    /* the ints 10 and 20 read as one pointer */
    printf("ptr[0] holds %p\n", (void *)ptr[0]);
    /* show the lines so far before a crash */
    fflush(stdout);
    printf("ptr[0][0] = %d\n", ptr[0][0]);
    return 0;
}
```

> [!REALRUN] On a real machine
> Built with gcc on x86-64 Linux, the program printed two lines and was then killed by a segmentation fault, exit status 139 (128 + 11, the signal number of a segmentation fault):
>
> ```text
> good[2][3] = 120
> ptr[0] holds 0x140000000a
> ```
>
> This is the value of the 8 bytes read as one number, in hexadecimal: the high half `14` is 20 and the low half `0000000a` is 10. A build with UndefinedBehaviorSanitizer (`-fsanitize=undefined`) named the problem first; its long line is shortened at `...`:
>
> ```text
> good[2][3] = 120
> ptr[0] holds 0x140000000a
> bad_int_pp.c:18:5: runtime error: load of misaligned address ...
> 0x00140000000a: note: pointer points here
> <memory cannot be printed>
> ```
>
> The line it names is the last `printf`, which reads `ptr[0][0]`. The address ends in hexadecimal `a`, which is 10, and $10 \bmod 4 = 2$, so it is not a multiple of 4, the alignment that an `int` requires.

Programs that allocate each row separately on the heap, possibly with different lengths, use the same array-of-pointers form; [Dynamic Memory](/dynamic-memory-in-c#row-pointers) covers them.

> [!SEE] Practice in See
> - [Handing a 2D array to a function](see:example/arrays/passing-2d-arrays) passes one table three ways, one of them a pointer to a row.
> - [A 2D array is one long row](see:example/memory/grid-layout) compares `grid + 1` with `grid[0] + 1` at the same address; its single `int *` walk over all twelve ints is the common practice that the Going deeper box in [Passing a 2-D array](#passing-2d) calls formally out of bounds.
> - [A jagged array](see:lesson/heap-jagged) builds an array of row pointers on the heap, with a block for each row.

<Quiz id="q7" />

## Practice: extremes by pointer and 3-D addresses {#practice}

**Problem 1.** Write a function `min_max` with parameters `int *a`, `size_t n`, `int **min` and `int **max`. It stores the addresses of the smallest and the largest element in `*min` and `*max` and returns 0, or returns -1 when `n` is 0. Use pointers only, with no indices. Test it on an `int` array `v` holding 7, -3, 12, 0, 12, -8 and 4, and print each extreme with its index. When the largest value appears twice, report the first occurrence.

> [!SOLUTION] Show solution
> 1. Keep two candidate pointers, `lo` and `hi`. Start both at the first element and walk a pointer `p` from `a + 1` to the one-past-the-end pointer `a + n`. Replace a candidate only on a strict comparison, so a later equal value does not displace the first one.
> 2. Recover the index of a pointer by subtraction. With `v` at 1000, the minimum $-8$ is at 1020, which is 20 bytes in, and the first 12 is at 1008, which is 8 bytes in. Dividing by the 4-byte element size gives
>
>    $$
>    \begin{aligned}
>    \text{lo} - v &= 20 / 4 = 5 \\
>    \text{hi} - v &= 8 / 4 = 2
>    \end{aligned}
>    $$
>
> 3. When $n = 0$ there is no first element, so the function returns -1 before touching `*min` or `*max`.
> 4. The program prints the line: min -8 at index 5, max 12 at index 2.
>
> <details><summary>Full program</summary>
>
> ```c title="min_max.c"
> #include <stdio.h>
>
> int min_max(int *a, size_t n, int **min, int **max)
> {
>     if (n == 0)
>         return -1;
>     int *lo = a, *hi = a;
>     for (int *p = a + 1; p < a + n; p++) {
>         if (*p < *lo) lo = p;
>         if (*p > *hi) hi = p;
>     }
>     *min = lo;
>     *max = hi;
>     return 0;
> }
>
> int main(void)
> {
>     int v[] = {7, -3, 12, 0, 12, -8, 4};
>     int *lo, *hi;
>     if (min_max(v, sizeof v / sizeof v[0], &lo, &hi) == 0)
>         printf("min %d at index %td, max %d at index %td\n",
>                *lo, lo - v, *hi, hi - v);
>     return 0;
> }
> ```
>
> </details>

**Problem 2.** `int m[3][4]` is at address 1000. What is the address of `m[1][2]`, and what is the value of `(char *)(m + 2) - (char *)m`? Then carry the idea to three dimensions: for `int t[2][3][4]` at 1000, how many bytes do `t + 1` and `t[1] + 1` step, and where is `t[1][2][3]`?

> [!SOLUTION] Show solution
> 1. Each row of `m` is $4 \cdot 4 = 16$ bytes. Row 1 starts 16 bytes in, and element 2 of that row is $4 \cdot 2 = 8$ bytes further, so `m[1][2]` is at
>
>    $$
>    1000 + 16 + 8 = 1024
>    $$
>
> 2. `m` converts to `int (*)[4]`, so `m + 2` moves two rows and holds $1000 + 2 \cdot 16 = 1032$. Converting both pointers to `char *` measures the distance in bytes, $1032 - 1000 = 32$. Without the casts, `(m + 2) - m` would count rows and give 2.
> 3. `t` is an array of 2 elements of type `int[3][4]`, each $3 \cdot 16 = 48$ bytes. It converts to `int (*)[3][4]`, so `t + 1` steps 48 bytes.
> 4. `t[1]` is an `int[3][4]`, which converts to `int (*)[4]`, so `t[1] + 1` steps one row of 16 bytes.
> 5. `t[1][2][3]` is one block of 48, two rows of 16 and three ints of 4 from the start:
>
>    $$
>    \begin{aligned}
>    &1000 + 48 + 32 + 12 \\
>    &= 1092
>    \end{aligned}
>    $$

<Quiz id="q8" />

The next part, [const, void and invalid pointers](/const-void-and-invalid-pointers), adds `const` and `void *` to these rules and then looks at the pointers that must not be followed at all: null, uninitialised and dangling ones.
