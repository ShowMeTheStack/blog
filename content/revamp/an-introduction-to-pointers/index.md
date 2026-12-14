---
title: "Pointers in C: Addresses, Dereferencing and Passing by Address"
slug: "an-introduction-to-pointers"
date: "2024-01-30T02:31:57.397Z"
updated: "2026-12-13"
description: "A pointer is a variable that holds the address of an object. This chapter shows how to take an address, follow it with *, and pass it to a function so that the function can change the caller's variables."
tags: [c-programming, pointers, address-of-operator, dereference-operator, pass-by-address, pointer-to-pointer, out-parameter]
series: "c-programming"
series_order: 23
teaches: [pointer, address-of-operator, dereference-operator, pointer-declaration, pointer-assignment, pass-address-by-value, pointer-to-pointer, out-parameter]
mentions: [null-pointer, uninitialised-pointer, address-space-layout-randomisation, printf-conversions, scanf, structure, typedef, integer-division, undefined-behaviour, xor-swap, aliasing, stack-frame, dangling-pointer, linked-list, argc-argv, function-pointer]
prerequisites: [a-very-gentle-introduction-to-c, how-do-functions-work-in-c, introduction-to-arrays]
merged_from: [an-introduction-to-pointers, some-pointers-on-pointers]
---

When you call a function in C, the function receives copies of the values you pass. A function handed `num1` from `main` gets a new variable that starts with the same number, so its assignments land in that copy, and the caller's `num1` keeps its old value.

Every object in memory has an address, and an address is a value that can be copied like any other. Following a copy of an address leads back to the original object. A pointer is a variable that holds an address. This chapter shows how to obtain an address, store it, follow it, and pass it to a function that must work on the caller's objects.

This is the first of three chapters on pointers. [Pointer Arithmetic, Arrays and Two-Dimensional Arrays](/pointer-arithmetic-and-arrays) comes next, and [const, void and invalid pointers](/const-void-and-invalid-pointers) completes the set.

**Prerequisites:** [A Gentle Tour of C](/a-very-gentle-introduction-to-c#pointers) for a first look at `&`, `*` and swap, and [Data Types](/types-in-c#sizeof) for `sizeof`; [Functions and the Call Stack](/how-do-functions-work-in-c#pass-by-value) for how a call passes its arguments; [Arrays](/introduction-to-arrays#declaring) for objects stored next to each other in memory.

## Every object has an address {#addresses}

A function that wants to reach a variable belonging to another function needs a way to say where that variable is. A name such as `num1` means something only inside the function that declares it, while a position in memory means the same thing everywhere in the program.

Memory is a long sequence of bytes, and each byte has a number called its address. An object that needs more than one byte, such as an `int`, occupies several consecutive bytes, and the address of the object is the address of its first byte. The unary operator `&`, read "address of", gives you that number.

![A column of bytes numbered 1000 to 1011, with int x occupying bytes 1000 to 1003](figures/memory-addresses.svg)

*Figure 1. An int occupies four consecutive bytes, and its address is the number of the first one.*

In the pictures in this chapter, the variable `x` declared by `int x = 42;` sits at address 1000. On a typical machine `sizeof x` is 4, so `x` occupies bytes 1000, 1001, 1002 and 1003, and `&x` is 1000. The next object can start at 1004 at the earliest. Real addresses are much larger numbers, but the reasoning does not depend on them.

> [!DEFINITION] The address-of operator
> The operand of unary `&` must be an lvalue, an expression that designates an object, such as the name of a variable. If the lvalue has type `T`, then `&` gives a value of type "pointer to `T`", written `T *`. When `x` is an `int`, `&x` has type `int *`.

A value that is not stored in an object has no address to give. The expressions `&42` and `&(x + 1)` do not compile, because `42` and `x + 1` are values that the program computes and does not keep anywhere you can point at.

## Declaring a pointer and following it {#declare-and-dereference}

Knowing that `x` lives at 1000 is useful only if the program can keep that number and use it later to reach `x`. A pointer variable keeps it.

The declaration `int *p = &x;` creates a variable `p` of type `int *`, "pointer to int", and stores 1000 in it. A pointer is an object like any other, so it has its own address and its own size. In the pictures `p` sits at 1008 and takes 8 bytes, the size of a pointer on a typical 64-bit machine. To use the stored address you write `*p`. The unary operator `*` follows the pointer: `*p` designates the object whose address `p` holds, which is `x`. Reading `*p` gives 42, and the assignment `*p = 43;` stores 43 in `x`.

![p at address 1008 holds 1000 and points to x at address 1000, which holds 42](figures/pointer-basics-memory.svg)

*Figure 2. The pointer p, stored at 1008, holds 1000, the address of x.*

The program below prints each of these values, one per line. The `(void *)` casts are needed because `%p` expects a generic pointer; the section on [printing addresses](#printing-addresses) explains why.

```c title="first.c"
#include <stdio.h>

int main(void) {
    int x = 42;
    int *p = &x;

    printf("x  = %d\n", x);
    printf("&x = %p\n", (void *)&x);
    printf("p  = %p\n", (void *)p);
    printf("&p = %p\n", (void *)&p);
    printf("*p = %d\n", *p);
    printf("sizeof x = %zu\n", sizeof x);
    printf("sizeof p = %zu\n", sizeof p);

    *p = 43;
    printf("after *p = 43: x = %d\n", x);
    return 0;
}
```

<SeeLink src="verify/see/first.c" label="Step through this in See" />

In See, a 32-bit machine, `sizeof p` prints 4, because a pointer there takes 4 bytes.

With the addresses of Figure 2, written as friendly decimal numbers, the eight lines would show these values. (Real programs print addresses in hexadecimal.)

| What the line shows | Value |
|---|---|
| `x` | 42 |
| `&x` | 1000 |
| `p` | 1000 |
| `&p` | 1008 |
| `*p` | 42 |
| `sizeof x` | 4 |
| `sizeof p` | 8 |
| `x` after `*p = 43` | 43 |

The values printed for `p` and `&x` are equal, because `p` holds the address of `x`. The value printed for `&p` is different: it is the address where `p` itself is stored. The picture leaves bytes 1004 to 1007 unused because a typical 64-bit machine places 8-byte pointers at addresses that are multiples of 8.

> [!DEFINITION] The indirection operator
> If `p` has type `T *` and points to an object, then `*p` is an lvalue of type `T` that designates that object. Because it is an lvalue, `*p` can be read and can appear on the left of `=`.

A pointer can also hold a special value that points at no object, the null pointer, written `NULL` (defined in `<stdio.h>` and other standard headers). You can test for it with `p == NULL`. Following it with `*` is undefined behaviour; on Linux the program is usually stopped with a segmentation fault. A local pointer declared without an initialiser, as in `int *p;`, holds no meaningful address, so give every pointer an address or `NULL` when you declare it. [const, void and invalid pointers](/const-void-and-invalid-pointers#null-pointers) covers both in detail.

> [!NOTE]
> The numbers in the pictures are for reasoning only. A program cannot write `int *p = 1000;`, because C does not convert an integer to a pointer implicitly. The one exception is an integer constant expression with value 0, such as `0`, which gives the null pointer described above. With a cast, `(int *)1000` compiles, but its meaning is implementation-defined (each compiler documents what it does), and on an ordinary system no object of the program lives there, so following it is undefined behaviour. In a program, addresses come from `&`, from arrays and from allocation functions.

**Question.** Use the addresses of Figure 2: `x` is at 1000 and holds 42, and `p` is at 1008 and holds 1000. Give the values of `p`, `&p`, `*p`, `*&x` and `&*p`.

> [!SOLUTION] Show solution
> 1. `p` is the number stored in `p`, which is 1000.
> 2. `&p` is the address where `p` itself is stored, which is 1008.
> 3. `*p` follows the address 1000 and reaches `x`, so reading it gives 42.
> 4. In `*&x`, the `&` gives 1000 and the `*` follows it back to `x`. In `&*p`, the `*` reaches `x` and the `&` gives its address:
>
>    $$
>    \begin{aligned}
>    {\ast}\&x &= x = 42\\
>    \&{\ast}p &= \&x = 1000
>    \end{aligned}
>    $$
>
> 5. Applied one after the other, `*` and `&` undo each other: `*&x` designates `x` itself, so `*&x = 5;` sets `x` to 5, and `&*p` has the value of `p`.

> [!DEEPER] Going deeper: edge cases of & and *
> - For `&*p` the C standard says that neither operator is evaluated and the result is simply the value of `p`. So `&*p` equals `p` even when `p` is a null pointer, where `*p` on its own would be undefined behaviour.
> - `&*p` is not an lvalue, so `&*p = q;` does not compile, while `p = q;` does.
> - A compound literal such as `(int){42}` is an unnamed object, so `&(int){42}` is valid, while `&42` is not.
> - `&` cannot be applied to a variable declared `register` (a hint to keep it in a processor register) or to a bit-field, a structure member with a width in bits such as `unsigned f : 3;`. For those, `*&x` does not compile.
> - The operand of `&` may also be the name of a function, which gives a pointer to that function. [Function Pointers and Callbacks](/function-pointers-are-easy#function-addresses) covers this.

### Why a pointer has a type {#pointer-types}

If every pointer holds an address, why does a pointer have a type at all? The type says what is stored at the address. When `p` is an `int *` holding 1000, reading `*p` fetches `sizeof(int)` bytes, 4 of them, starting at 1000, and interprets them as an `int`. A `double *` holding the same 1000 would fetch 8 bytes and interpret them as a `double`. For the same reason `int *p = &d;`, with `d` a `double`, draws a diagnostic about incompatible pointer types: recent versions of gcc reject it, and clang warns. [The next chapter](/pointer-arithmetic-and-arrays#pointer-arithmetic) shows that the type also decides how far `p + 1` moves.

**Interview question.** What are `sizeof(int *)`, `sizeof(char *)` and `sizeof(double *)` on a typical 64-bit machine? Does the C standard guarantee that they are equal?

> [!SOLUTION] Show solution
> 1. Each of them holds an address. On x86-64 and on 64-bit ARM an address is a 64-bit number, so each pointer takes
>
>    $$
>    64 \text{ bits} \div 8 = 8 \text{ bytes}
>    $$
>
>    On a 32-bit system, such as 32-bit x86 or ARM, an address is 32 bits and each pointer takes 4 bytes.
> 2. The C standard does not promise this. It guarantees equal representation only within certain groups, such as `void *` with `char *`, and all structure pointers with each other. Pointers to functions may differ from pointers to objects.
> 3. Some word-addressed machines, such as the older Prime minicomputers, used a larger `char *` than `int *`, because a pointer to a single byte needs extra bits to say which byte of a word it means.

<Quiz id="q1" />

### The star belongs to the name {#declarator-star}

The character `*` does two different jobs with pointers. In a declaration it means "pointer to". In an expression, unary `*` follows a pointer (and binary `*`, with an operand on each side, still multiplies). The two meanings fit together because a C declaration mirrors the way the name is used: `int *p;` says that the expression `*p` has type `int`, from which it follows that `p` is a pointer to `int`.

This reading explains a classic trap. In `int *a, b;` the type `int` at the front is shared by every name in the list, but each `*` belongs only to the name written right after it. So `a` is an `int *` and `b` is a plain `int`. To declare two pointers on one line you need two stars, `int *a, *b;`. Many style guides ask for one declaration per line, which avoids the question, and writing the star next to the name, as in `int *a`, keeps the rule visible.

**Question.** `x` starts at 5. For each `*` in `int *p = &x;` and `*p = *p * 3;`, say whether it declares a pointer, follows a pointer or multiplies. What is `x` afterwards?

> [!SOLUTION] Show solution
> 1. In `int *p = &x;` the star is part of a declaration, so it means "pointer to": `p` is an `int *` and holds the address of `x`.
> 2. In `*p = *p * 3;` the first and second stars each have a single operand, `p`, so each follows `p`. The left side designates `x`, and the right side reads its value, 5.
> 3. The third star has an operand on each side, so it multiplies. The statement stores the product in `x`:
>
>    $$
>    x = 5 \times 3 = 15
>    $$

> [!DEEPER] Going deeper: a macro or a typedef for int *
> Interviewers like to combine this rule with [the preprocessor](/the-c-preprocessor#object-like-macros). After `#define IPTR int *`, the line `IPTR a, b;` becomes `int * a, b;` by plain text substitution, so `b` is an `int`. A `typedef` creates a real type name instead: after `typedef int *iptr;`, the line `iptr c, d;` declares two pointers. [Structures, typedef, and Unions](/you-need-structures#typedef) introduces `typedef`.

<Quiz id="q2" />

### Assigning a pointer and assigning through it {#pointer-assignment}

Once a pointer exists, an assignment can change one of two things: the address stored in the pointer, or the object at that address. Confusing the two is one of the most common pointer bugs.

The initialiser in `int *p = &x;` belongs to `p`. The star there belongs to the declaration, so it gives `p` the value `&x` and stores nothing in `*p`. To make an existing pointer point somewhere else later, assign to the pointer without a star, as in `p = &y;`. Writing `*p = &x;` would try to store an address in the `int` that `p` points at, and recent versions of gcc and clang reject it.

Take `x` at 1000 holding 1, `y` at 1004 holding 2, `p` holding 1000 and `q` holding 1004, and compare two statements, each run from this starting point:

| Statement | `p`, `q` | `x`, `y` |
|---|---|---|
| (start) | 1000, 1004 | 1, 2 |
| `p = q;` | 1004, 1004 | 1, 2 |
| `*p = *q;` | 1000, 1004 | 2, 2 |

The statement `p = q;` copies an address, so both pointers now lead to `y` and `x` is untouched. A store through one is seen through the other: after `*p = 5;`, reading `*q` also gives 5. The statement `*p = *q;` instead copies the value 2 from `y` into `x`, and `p` still holds 1000.

Comparisons make the same distinction: `p == q` asks whether two pointers point at the same object, and `*p == *q` asks whether two objects hold equal values. After `*p = *q;` the second is true, since both objects hold 2, and the first is false, since 1000 and 1004 differ.

> [!SEE] Practice in See
> - [& and *: a pointer holds an address](see:lesson/ptr-address) draws the arrow from `p` to `x` as you step.
> - [Address-of and dereference](see:example/pointers/address-and-value) prints `&x`, `p` and `*p` side by side.
> - [NULL means "no object here"](see:example/pointers/null-checks) tests a pointer before following it.

<Quiz id="q3" />

## Printing addresses and why they change {#printing-addresses}

Printing addresses lets you compare your picture of memory with what the machine did, which often explains a pointer bug. gdb's `print &x` shows the same from outside the program ([Debugging with gdb](/simple-debugging-with-gdb#print-display)).

The `printf` [conversion](/basic-inputoutput-channels#printf) for a pointer is `%p`. It expects an argument of type `void *`, the generic object pointer type covered in [const, void and invalid pointers](/const-void-and-invalid-pointers#void-pointers), and that is why `first.c` casts each address with `(void *)`. Passing an `int *` instead is a type mismatch that happens to work on common machines, and gcc reports it only with the `-Wpedantic` option, but the C standard does not promise that it works. The text that `%p` produces is chosen by the C library. The GNU C library, used by most Linux distributions, prints hexadecimal with a `0x` prefix and prints a null pointer as `(nil)`.

If you run `first.c` twice, the address printed for `x` changes from run to run. Modern operating systems place the stack, where local variables usually live, at a randomly chosen position each time a program starts. This security measure, address space layout randomisation (ASLR), makes addresses hard for an attacker to predict.

**Question.** A program prints different addresses for the same variable on every run. Why, and what stays the same?

> [!SOLUTION] Show solution
> 1. ASLR moves the region that holds `main`'s variables to a new random position at every start. Call the address where `x` lands in a given run $B$.
> 2. The compiler decided once, when it compiled `main`, where `p` sits relative to `x`, say $d$ bytes above it ($d$ is negative if `p` is below `x`). So in every run
>
>    $$
>    \begin{aligned}
>    \text{addr of } x &= B\\
>    \text{addr of } p &= B + d
>    \end{aligned}
>    $$
>
>    and only $B$ changes: the addresses differ from run to run, while $d$ stays fixed and `p` always equals `&x`.

> [!REALRUN] On a real machine
> Two runs of `first.c` built with gcc (`./first`) and one run of the same program built with clang (`./first_clang`), on an x86-64 Linux machine, without optimisation. Only the address lines are shown.
>
> ```text
> $ ./first
> &x = 0x7ffd0010b65c
> p  = 0x7ffd0010b65c
> &p = 0x7ffd0010b660
> $ ./first
> &x = 0x7ffe8e78889c
> p  = 0x7ffe8e78889c
> &p = 0x7ffe8e7888a0
> $ ./first_clang
> &x = 0x7ffc0c4f3738
> p  = 0x7ffc0c4f3738
> &p = 0x7ffc0c4f3730
> ```
>
> In both gcc runs `p` sits 4 bytes above `x`, because $\texttt{0x60} - \texttt{0x5c} = 4$ and $\texttt{0xa0} - \texttt{0x9c} = 4$, so $d = 4$. The clang build put `p` 8 bytes below `x`, so $d = -8$. In all three runs `p` sits at a multiple of 8.

> [!DEEPER] Going deeper: where separate variables sit
> The layout of separate variables is the compiler's choice, so a correct program does not depend on it. A program also has no portable way to measure the distance. Subtracting two pointers is defined only when both point into the same array (or one past its end), and ordering them with `<` is defined only within one array (including one past its end), structure or union, as [the next chapter](/pointer-arithmetic-and-arrays#pointer-subtraction) explains. Writing `&p - &x` does not even compile, because `&p` is an `int **` (a pointer to a pointer, covered later in this chapter) and `&x` is an `int *`. Comparing two pointers of the same type with `==` or `!=` is defined even when they point to different objects.

<Quiz id="q4" />

## Passing an address to a function {#pass-by-address}

Suppose you want a function that exchanges the values of two variables. The obvious version, `swap_copies(int a, int b)` in the program below, exchanges its own parameters and has no effect on the caller. C passes every argument [by value](/how-do-functions-work-in-c#pass-by-value): each parameter is a new object, initialised with a copy of the argument's value. C has no reference parameters of the kind C++ offers, so the function cannot share the caller's `num1`. An array argument is no exception: it is converted to a pointer to its first element, and that pointer is passed by value, as [the next chapter](/pointer-arithmetic-and-arrays#array-parameters) shows.

What a function can receive is an address. If `num1` is at address 1000 and `main` passes `&num1`, the parameter starts as a copy of the value 1000. Following that copy reaches `num1`, so the function can change it.

### Swap through two pointers {#swap}

The program below defines both versions and calls each on the same two variables.

```c title="swap.c"
#include <stdio.h>

void swap_copies(int a, int b) {
    int temp = a;
    a = b;
    b = temp;
}

void swap(int *a, int *b) {
    int temp = *a;
    *a = *b;
    *b = temp;
}

int main(void) {
    int num1 = 10, num2 = 20;
    swap_copies(num1, num2);
    printf("%d %d\n", num1, num2);
    swap(&num1, &num2);
    printf("%d %d\n", num1, num2);
    return 0;
}
```

<SeeLink src="verify/see/swap.c" label="Step through this in See" />

After `swap_copies` the program prints `10 20`, so `num1` and `num2` are unchanged. After `swap` it prints `20 10`.

![main's num1 at 1000 and num2 at 1004, and swap's parameters a holding 1000 and b holding 1004, with temp holding 10](figures/swap-frames.svg)

*Figure 3. During swap(&num1, &num2), a and b hold copies of the addresses of num1 and num2.*

Follow the call with the addresses of Figure 3. The call initialises `a` with 1000 and `b` with 1004. Inside `swap`, `*a` designates `num1` and `*b` designates `num2`, so the three statements do the following:

1. `int temp = *a;` reads `num1` and copies 10 into `temp`.
2. `*a = *b;` reads `num2` and stores 20 into `num1`.
3. `*b = temp;` stores 10 into `num2`.

When `swap` returns, its parameters and `temp` no longer exist, but every change was made to `main`'s own variables, so the new values remain.

> [!DEEPER] Going deeper: lifetimes and dangling pointers
> The C standard describes this in terms of object lifetimes and does not mention a stack; [Functions and the Call Stack](/how-do-functions-work-in-c#stack-frame) shows the frames that most implementations use. A pointer that still held the address of one of the vanished variables, for example `&temp` returned by a variant of `swap`, would be dangling, and [const, void and invalid pointers](/const-void-and-invalid-pointers#dangling-pointers) explains why following it is undefined behaviour.

Assigning to a parameter itself changes only the copy. If `swap` ended with `a = NULL;`, only the parameter `a` would change; `num1` would still be at 1000 and still hold 20. Writing to `a` changes the copy of the address, while writing to `*a` changes the object at that address.

The same distinction explains a frequent bug. In `void inc(int *n) { *n++; }`, the expression `*n++` means `*(n++)`, so it makes `n` point at the next `int` along, which changes only the function's copy and leaves the caller's variable alone. The intended statement is `(*n)++;`. [The next chapter](/pointer-arithmetic-and-arrays#increment-forms) explains how a pointer moves and how these increment forms differ.

Structures follow the same rule, as [the structures chapter](/you-need-structures#pass-and-return) shows: a structure parameter is a new object initialised from the argument, so a function that must change the caller's structure takes its address.

**Question.** An interviewer asks whether C supports pass by reference. If it does not, how can `swap(&num1, &num2)` change `num1`?

> [!SOLUTION] Show solution
> 1. C passes every argument by value, and it has no reference parameters. The argument `&num1` is a value, the address 1000, so the parameter `a` starts as a copy of an address:
>
>    $$
>    a = \&\text{num1} = 1000
>    $$
>
> 2. Following that copy reaches `num1` itself, so `*a` designates `num1` and `*a = *b;` stores into `num1`.
> 3. The effect resembles pass by reference, but the mechanism is "pass an address by value", and assigning to `a` itself changes nothing in the caller.

> [!DEEPER] Going deeper: the XOR swap and aliasing
> A well-known interview trick swaps two integers without a temporary variable, using exclusive or (`^` in C, written $\oplus$ in mathematics). It works for two different objects, but it fails when both pointers refer to the same object, a situation called aliasing.
>
> ```c title="xor_swap.c"
> #include <stdio.h>
>
> void xor_swap(int *a, int *b) {
>     *a ^= *b;
>     *b ^= *a;
>     *a ^= *b;
> }
>
> int main(void) {
>     int x = 3, y = 5, z = 7;
>     xor_swap(&x, &y);
>     xor_swap(&z, &z);
>     printf("x = %d, y = %d\n", x, y);
>     printf("z = %d\n", z);
>     return 0;
> }
> ```
>
> The program prints `x = 5, y = 3` and then `z = 0`. When `a` and `b` hold the same address, the first statement stores the exclusive or of the value with itself into the one shared object, and every later step works on zeros:
>
> $$
> 7 \oplus 7 = 0
> $$
>
> The temporary-based `swap` reads the value into `temp` before it writes anything, so `swap(&z, &z)` leaves `z` at 7. The variant built from `+` and `-` also produces 0 in the aliasing case, and its sum can overflow, which is undefined behaviour for a signed `int`. An optimising compiler turns the ordinary `swap` into two loads and two stores, so neither trick saves any work.

<Quiz id="q5" />

### Returning more than one result {#out-parameters}

A function returns a single value, but some operations produce two results. Dividing 17 by 5 gives a quotient of 3 and a remainder of 2. The caller can solve this by passing the addresses of two variables in which the function should store its results. Parameters used this way are called out-parameters.

```c title="divmod.c"
#include <stdio.h>

int divmod(int a, int b, int *q, int *r) {
    if (b == 0) return -1;
    *q = a / b;
    *r = a % b;
    return 0;
}

void show(int a, int b) {
    int q, r;
    printf("%d / %d: ", a, b);
    if (divmod(a, b, &q, &r) == 0)
        printf("q = %d, r = %d\n", q, r);
    else
        printf("division by zero\n");
}

int main(void) {
    show(17, 5);
    show(-17, 5);
    show(1, 0);
    return 0;
}
```

The program prints `q = 3, r = 2` for 17 and 5, since $17 = 5 \times 3 + 2$, and a division-by-zero message for 1 and 0. The question below works out the middle line, for -17 and 5.

The call has the shape of Figure 3. If `show`'s `q` is at 1000 and its `r` at 1004, `divmod`'s parameters `q` and `r` start as 1000 and 1004, and the stores through them fill `show`'s variables.

**Question.** What does `divmod(-17, 5, &q, &r)` return, and what does it store in `q` and `r`?

> [!SOLUTION] Show solution
> 1. The divisor is not 0, so the function returns 0 and stores both results.
> 2. Integer division in C truncates toward zero, which means that it drops the fractional part:
>
>    $$
>    \begin{aligned}
>    -17 \div 5 &= -3.4\\
>    q &= \operatorname{trunc}(-3.4)\\
>      &= -3
>    \end{aligned}
>    $$
>
> 3. The remainder is whatever makes $a = b \cdot q + r$ hold:
>
>    $$
>    \begin{aligned}
>    r &= a - b \cdot q\\
>      &= -17 - 5 \cdot (-3)\\
>      &= -2
>    \end{aligned}
>    $$
>
> 4. So `q` is -3 and `r` is -2. The remainder takes the sign of the dividend. [Arithmetic and Assignment](/what-handles-operations-in-c#integer-division) explains these rules for `/` and `%`.

Two design decisions make `divmod` safe to use. It writes through `q` and `r` only when it succeeds, so a failed call leaves the caller's variables alone, and it reports success or failure through its return value, separately from the results. Returning the quotient and using -1 to mean "error" would not work, because -1 is also a legitimate quotient: dividing -5 by 5 gives -1.

> [!DEEPER] Going deeper: the other division that fails
> Division by zero is not the only failing case: `INT_MIN / -1` and `INT_MIN % -1` are undefined too, as [Arithmetic and Assignment](/what-handles-operations-in-c#int-min-overflow) explains. A fully robust `divmod` also rejects the case where `a` is `INT_MIN` and `b` is -1.

Some functions, such as the standard `strtol`, also let the caller pass `NULL` for a result it does not need, and write through that parameter only after checking `if (r != NULL)`. A pointer parameter that the function only reads through is declared `const int *`, which [const and pointers](/const-void-and-invalid-pointers#const-and-pointers) explains.

The same mechanism explains why `scanf("%d", &n)` needs the `&`, which [Talking to the Terminal](/basic-inputoutput-channels#scanf) asked you to take on trust. `scanf` must store the number it reads into `n`, a variable that belongs to the caller, so it needs the address of `n`. `printf("%d", n)` only needs the value of `n`, so a copy is enough. If you forget the `&`, `scanf` receives the value of `n` and treats it as an address, which is undefined behaviour; gcc and clang both warn.

The return value of `scanf` follows the `divmod` design: it reports success separately from the values stored, so `scanf("%d", &n) == 1` tells you that `n` was really set ([The return value of scanf](/basic-inputoutput-channels#scanf-return)).

> [!SEE] Practice in See
> - [Changing a variable through a pointer](see:lesson/ptr-write-through) shows the callee's write landing in the caller's variable.
> - [Swap with pointers](see:lesson/ptr-swap) steps into both frames of the version that works.
> - [Returning the address of a local array](see:example/bugs/return-local) has one mistake for See to catch.

<Quiz id="q6" />

## Pointers to pointers {#pointer-to-pointer}

Sometimes a function must change the caller's pointer itself, for example to set it to `NULL`. Passing the pointer gives the function only a copy, and assigning to that copy has no effect outside. The solution is the same as before: pass the address of the thing you want to change, which is now a pointer.

A pointer is an object with an address, so you can store that address in another variable. After `int **pp = &p;`, the variable `pp` has type `int **`, "pointer to pointer to int". Following it once, `*pp` designates `p`. Following it twice, `**pp` designates `x`.

![pp at 1016 holds 1008; p at 1008 holds 1000; x at 1000 holds 42](figures/pointer-chain.svg)

*Figure 4. A chain of two pointers: pp holds the address of p, and p holds the address of x.*

With the addresses of Figure 4, `pp` is 1008, `*pp` is the value stored at 1008, which is 1000, and `**pp` is the value stored at 1000, which is 42. The program below checks the chain and then uses it to change a caller's pointer.

```c title="reset.c"
#include <stdio.h>

void reset(int *p) { p = NULL; }
void reset2(int **pp) { *pp = NULL; }

int main(void) {
    int x = 42;
    int *p = &x;
    int **pp = &p;
    printf("*pp == p: %d, **pp: %d\n",
           *pp == p, **pp);
    **pp = 43;
    printf("x = %d\n", x);

    int *q = &x;
    reset(q);
    printf("reset(q):   q == &x is %d\n",
           q == &x);
    reset2(&q);
    printf("reset2(&q): q == NULL is %d\n",
           q == NULL);
    return 0;
}
```

<SeeLink src="verify/see/reset.c" label="Step through this in See" />

The program prints 1 for `*pp == p`, 42 for `**pp`, and then `x = 43`, stored through the chain. The call `reset(q)` leaves `q` holding `&x`, because `reset` assigned `NULL` to its own copy. The call `reset2(&q)` passes the address of `q`, so `*pp` inside `reset2` designates `q` itself, and after the call `q == NULL` is 1.

Compiling with extra warnings catches the broken version.

> [!REALRUN] On a real machine
> gcc on x86-64 Linux, compiling `reset.c` with `-Wall` and `-Wextra`, flags `reset`:
>
> ```text
> reset.c: In function ‘reset’:
> reset.c:3:17: warning: parameter ‘p’ set but not used [-Wunused-but-set-parameter]
> ```
>
> gcc names this warning `-Wunused-but-set-parameter`: nothing in `reset` ever reads `p`, so the assignment `p = NULL` has no effect outside `reset`. A parameter that is assigned but not read anywhere in the function suggests that the assignment was meant for the caller. If the function also reads the parameter, as in `if (p != NULL) p = NULL;`, the bug is the same but the warning does not fire.

Inserting a node at the front of a [linked list](/introduction-to-linked-lists) changes the caller's head pointer, so one common design has the insert function take the address of that pointer. A function that allocates [dynamic memory](/dynamic-memory-in-c#ownership) can hand the new block back the same way while its return value reports success or failure. And `main`'s optional parameter `char **argv` points to an array of `char *`, one for each word of the command line, ended by a null pointer, as [Anatomy of a C Program](/structure-of-a-c-program#argc-argv) shows.

> [!SEE] Practice in See
> - [A pointer to a pointer](see:example/pointers/pointer-to-pointer) follows `**pp` back to the variable through two arrows.
> - [Insert at the front](see:lesson/list-insert-front) passes the address of a list's head pointer, the same trick as `reset2`.

<Quiz id="q7" />

## Exercise: swap two pointers {#exercise-swap-pointers}

`main` has `int x = 5, y = 10;` and two pointers, `px` pointing at `x` and `py` pointing at `y`. Write a function `swap_ptrs` so that after the call `swap_ptrs(&px, &py)` the pointer `px` points at `y` and `py` points at `x`, while `x` and `y` keep their values. Printing `*px`, `*py`, `x` and `y` afterwards should give 10, 5, 5 and 10.

> [!SOLUTION] Show solution
> 1. The function must change `px` and `py`, which are `int *` variables in `main`, so it needs their addresses, and each parameter has type `int **`.
> 2. Use friendly addresses: `x` at 1000, `y` at 1004, `px` at 1008 holding 1000, and `py` at 1016 holding 1004. The call gives `a = 1008` and `b = 1016`, so `*a` designates `px` and `*b` designates `py`.
> 3. Swap the two pointers with a temporary of type `int *`, exactly as `swap` did with two ints:
>
>    $$
>    \begin{aligned}
>    \text{temp} &= {\ast}a = 1000\\
>    {\ast}a &= {\ast}b = 1004\\
>    {\ast}b &= \text{temp} = 1000
>    \end{aligned}
>    $$
>
> 4. Now `px` holds 1004, the address of `y`, and `py` holds 1000, the address of `x`. Nothing was written to 1000 or 1004, so `x` and `y` keep their values. The complete program prints `*px = 10, *py = 5` and then `x = 5, y = 10`.
>
> ```c title="swap_ptrs.c"
> #include <stdio.h>
>
> void swap_ptrs(int **a, int **b) {
>     int *temp = *a;
>     *a = *b;
>     *b = temp;
> }
>
> int main(void) {
>     int x = 5, y = 10;
>     int *px = &x, *py = &y;
>
>     swap_ptrs(&px, &py);
>     printf("*px = %d, *py = %d\n",
>            *px, *py);
>     printf("x = %d, y = %d\n", x, y);
>     return 0;
> }
> ```

<Quiz id="q8" />

So far, each pointer in the programs has pointed at a single variable. [The next chapter](/pointer-arithmetic-and-arrays) shows what `p + 1` means when a pointer points into an array.
