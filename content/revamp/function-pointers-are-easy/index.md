---
title: "Function Pointers and Callbacks"
slug: "function-pointers-are-easy"
date: "2023-12-15T03:13:53.365Z"
updated: "2026-12-13"
description: "A function pointer holds the address of a function, so a program can decide while it runs which function to call. This chapter covers the declaration syntax, callbacks, comparators for qsort and bsearch, dispatch tables and table-driven state machines."
tags: [c-programming, function-pointers, callbacks, qsort, bsearch, dispatch-table, state-machine]
series: "c-programming"
series_order: 32
teaches: [function-pointer-syntax, function-designator-decay, typedef-for-function-pointers, callbacks, qsort-comparator, bsearch, dispatch-table, state-machine-table, runtime-selection, safe-comparator-without-overflow]
mentions: [void-pointer, typedef, designated-initializers, atexit, signal, qsort-stability, transitive-ordering, binary-search, indirect-call, non-prototype-declaration, ub-sanitizer, control-flow-integrity, context-pointer, insertion-sort]
prerequisites: [an-introduction-to-pointers, const-void-and-invalid-pointers, you-need-structures, string-functions-and-text-processing]
merged_from: [function-pointers-are-easy]
---

The standard library's `qsort` sorts arrays of any element type, in any order. It was compiled long before you wrote the structure you want to sort, so it asks you for a function that compares two elements. To accept a function as an argument, C needs a value that stands for a function: a function pointer.

A function pointer holds the address where a function's code begins, and it can be stored, passed, kept in an array, compared and called. After the declaration syntax, this chapter works through the patterns built on it: callbacks, comparators for `qsort` and `bsearch`, dispatch tables and table-driven state machines.

**Prerequisites:** [Pointers in C](/an-introduction-to-pointers) for addresses and `*`; [const, void and invalid pointers](/const-void-and-invalid-pointers#qsort-comparator) for `void *` and the first `qsort` comparator; [Structures, typedef, and Unions](/you-need-structures) for `typedef` and `->`; [The String and Character Libraries](/string-functions-and-text-processing#comparing) for `strcmp`.

## Functions live at addresses {#function-addresses}

Suppose a program must add or subtract two numbers, as the user asks. It needs a variable whose value says "use `add`" or "use `subtract`", and a way to call the function that variable names.

A running program's machine code sits in memory, normally in a read-only region described in [Scope, Lifetime, and Where Variables Live](/you-cannot-get-it-everywhere-scopes#memory-layout). A function's address is that of its first instruction, and calling through a function pointer makes the processor continue there.

![The variable op at 1000 holds 4000, the address where the code of add begins; the code of subtract begins at 4100](figures/function-pointer.svg)

*Figure 1. The function pointer op holds 4000, the address of add's code.*

In the pictures in this chapter the code of `add` starts at address 4000 and the code of `subtract` at 4100, and the pointer variable `op` sits at 1000. The program below stores each address in `op` in turn and calls through it.

```c title="basics.c"
#include <stdio.h>

int add(int a, int b) { return a + b; }
int subtract(int a, int b) { return a - b; }

int main(void) {
    int (*op)(int, int) = add;

    printf("op(7, 5)    = %d\n", op(7, 5));
    printf("(*op)(7, 5) = %d\n", (*op)(7, 5));

    op = &subtract;
    printf("op(7, 5)    = %d\n", op(7, 5));
    printf("op == subtract: %d\n", op == subtract);
    printf("op == add:      %d\n", op == add);
    printf("sizeof op = %zu\n", sizeof op);
    return 0;
}
```

<SeeLink src="verify/see/basics.c" label="Step through this in See" />

The first two lines print 12, the next prints 2, the comparisons print 1 and 0, and on a typical 64-bit machine `sizeof op` is 8. In See, a 32-bit machine, an address takes 4 bytes, so the last line prints 4.

The declaration `int (*op)(int, int)` makes `op` a pointer to a function that takes two `int` arguments and returns an `int`. The name `add`, written without a call, gives the address of `add`, 4000 in Figure 1, so `op(7, 5)` runs `add`. After `op = &subtract;` the pointer holds 4100. Two function pointers compare equal exactly when they point to the same function or are both null.

> [!DEFINITION] Function designator
> An expression of function type, such as the name `add`, is a function designator. Except when it is the operand of `&` (or of `sizeof`, where a function is not allowed at all), a function designator is converted to a pointer to the function. The function-call operator `( )` expects a pointer to a function on its left, so even in an ordinary call `add(7, 5)` the name `add` is first converted to a pointer.

So `add` and `&add` give the same value. The call `(*op)(7, 5)` also works: `*op` designates the function `add`, and as a function designator it is converted straight back into a pointer for the call. Writing `(*op)(...)` shows the reader that `op` is a pointer; both styles are common.

**Question.** With `void greet(void)` and `void (*fp)(void) = greet;`, which of `fp()`, `(*fp)()`, `(**fp)()` and `(&fp)()` call `greet`?

> [!SOLUTION] Show solution
> 1. `fp()` calls through the pointer `fp`, whose value is the address of `greet`.
> 2. In `(*fp)()`, the expression `*fp` designates `greet` and is converted back to a pointer, so this is the same call.
> 3. In `(**fp)()`, the inner `*fp` becomes a pointer again, so the outer `*` designates `greet` once more. Any number of stars gives the same call.
> 4. In `(&fp)()`, the operand of `&` is the variable `fp`, so the result is its address, of type `void (**)(void)`. That is a pointer to a pointer, which is not a pointer to a function, so the call does not compile.
> 5. Three of the four forms call `greet`. Counting the pointer levels makes the last one clear:
>
>    $$
>    \begin{aligned}
>    \texttt{fp} &: \text{1 level, callable}\\
>    \texttt{\&fp} &: \text{2 levels, not callable}
>    \end{aligned}
>    $$

> [!DEEPER] Going deeper: what a function pointer cannot do
> - A function has no size in C, and function pointers allow no arithmetic. `sizeof add` and `op + 1` are constraint violations; gcc accepts both as extensions (`sizeof add` gives 1) and reports them only with `-Wpedantic`.
> - A cast can convert a function pointer to any other function pointer type, and converting it back gives a pointer equal to the original, so `void (*)(void)` can store any function. Calling through a pointer whose type does not match the function is undefined behaviour, so convert back before calling.
> - The C standard does not define conversions between function pointers and `void *` ([void pointers](/const-void-and-invalid-pointers#void-rules)), so `%p` cannot portably print a function pointer. POSIX guarantees the conversion, so `(void *)op` works there.

<Quiz id="q1" />

### Declaring a function pointer {#declaring}

The parentheses around `*op` are essential. In `int *op(int, int);` the parentheses after the name bind more tightly than the star, so this declares a function named `op` that returns an `int *`. A later `op = add;` then fails, because a function is not a variable you can assign to; gcc reports "lvalue required as left operand of assignment".

The declaration syntax follows the rule from [the pointers chapter](/an-introduction-to-pointers#declarator-star): a declaration mirrors the way the name is used. `int (*op)(int, int);` says that the expression `(*op)(a, b)` has type `int`. So `*op` is a function taking two `int` arguments, and `op` is a pointer to such a function. Parameter names are optional and only document the meaning: `int (*op)(int a, int b)` declares the same type.

The function's type must match the pointer's type exactly, both in the return type and in every parameter type. `int (*op)(int, int) = sqrt;` mixes `int (int, int)` with `double (double)`. Recent gcc and clang reject this constraint violation as an incompatible pointer type; older gcc only warned. Treat that warning as an error: a call through the mismatched pointer passes two `int` values to a function that expects a `double`.

Empty parentheses are a trap in code written for C17 and earlier. There, `int (*fp)();` declares a pointer to a function with unspecified parameters, so the compiler checks nothing at the call. With `fp` pointing to `add`, gcc in C17 mode compiles `fp(1)` without a diagnostic, even with the usual warnings, although `add` needs two arguments; the call is undefined behaviour. clang warns that passing arguments to a function without a prototype is deprecated. C23 made `()` mean "no parameters", like `(void)`, so under C23 the initialisation `int (*fp)() = add;` is itself rejected. Write the parameter list in full, and `(void)` for a function that takes none, as [Functions and the Call Stack](/how-do-functions-work-in-c#empty-parens) recommends for prototypes.

<Quiz id="q2" />

## Naming function pointer types with typedef {#typedef}

Declarations become hard to read once a function pointer is itself an array element, a parameter or a return value. An array of four pointers to `int (int, int)` functions is `int (*ops[4])(int, int);`, and a function `pick` that takes a `char` and returns such a pointer is declared as `int (*pick(char c))(int, int);`.

To read either one, start at the name and work outwards. Inside any parentheses, read what follows the name (`[4]` for "array of", `(...)` for "function taking") before what precedes it (`*` for "pointer to"); then leave the parentheses and continue the same way. For `ops`: an array of 4, of pointers, to functions taking `(int, int)`, returning `int`. For `pick`: a function taking `(char c)`, returning a pointer, to a function taking `(int, int)`, returning `int`.

A `typedef`, introduced in [the structures chapter](/you-need-structures#typedef), gives the function pointer type a name and removes the nesting:

- `typedef int (*binop)(int, int);` names the pointer type. Then `binop ops[4];` and `binop pick(char c);` say what they mean.
- `typedef int binop_fn(int, int);` names the function type instead. A pointer is then written `binop_fn *op;`, which keeps the star visible at every use, a reason some style guides prefer it.

**Interview question.** The C library declares `signal`, which installs a handler for a signal number and returns the previous handler, as

```text
void (*signal(int sig, void (*func)(int)))(int);
```

What does this declaration say, and how would you write it with a typedef?

> [!SOLUTION] Show solution
> 1. Start at the name `signal`. It is followed by `(int sig, void (*func)(int))`, so `signal` is a function with two parameters: an `int`, and `func`, a pointer to a function that takes an `int` and returns nothing.
> 2. Leave those parentheses. What surrounds them, `void (* ... )(int)`, says that `signal` returns a pointer to a function taking an `int` and returning `void`. The second parameter and the return value have the same type, which fits a function that returns the old handler when it installs a new one.
> 3. Name the function type once, with `typedef void handler(int);`, and the declaration becomes `handler *signal(int sig, handler *func);`. A compiler accepts both declarations side by side in one file, so they declare the same function. Written as a mapping, the type is
>
>    $$
>    \begin{aligned}
>    \text{signal}&: (\texttt{int},\ \text{handler}\,{\ast})\\
>    &\to \text{handler}\,{\ast}
>    \end{aligned}
>    $$

<Quiz id="q3" />

> [!SEE] Practice in See
> - [Calling through a pointer](see:lesson/fn-pointer-call) shows the call following whichever address `op` holds, first `add`, then `mul`.
> - [typedef and returning a function](see:lesson/fn-typedef) turns a long declarator into a short name step by step.
> - [Which function is this pointer?](see:example/funcptr/compare-addresses) compares function pointers for equality, as the program above does with `op == add`.

## Callbacks: letting the caller supply the code {#callbacks}

Many functions do the same work every time except for one step: walking an array, sorting, searching, or reacting to an event. A callback is a function you pass in to perform that step; the receiving function supplies the loop or the algorithm. A small example is `greet(void (*callback)(const char *))`, which calls `callback("Hello World!")`; passing a function that prints in English or in Spanish changes what `greet` does without changing `greet`.

A callback in C receives only its parameters: unlike a lambda in Java or Python, a C function cannot capture local variables of the code that passes it. So functions that accept callbacks usually also take a context pointer, a `void *` passed unexamined to every call of the callback, which converts it back to the type it expects.

```c title="apply.c"
#include <stdio.h>

void for_each(const int *a, size_t n,
              void (*fn)(int, void *), void *ctx) {
    for (size_t i = 0; i < n; i++)
        fn(a[i], ctx);
}

void print_one(int x, void *ctx) { (void)ctx; printf("%d ", x); }

struct above { int limit; int count; };

void count_above(int x, void *ctx) {
    struct above *s = ctx;
    if (x > s->limit)
        s->count++;
}

int main(void) {
    int a[] = {4, 9, 1, 7, 3};
    struct above s = {.limit = 3, .count = 0};
    for_each(a, 5, print_one, NULL);
    for_each(a, 5, count_above, &s);
    printf("\n%d values above %d\n", s.count, s.limit);
    return 0;
}
```

<SeeLink src="verify/see/apply.c" label="Step through this in See" />

The program prints `4 9 1 7 3` and then `3 values above 3`. The first call passes `NULL` as context, which `print_one` ignores, saying so with `(void)ctx`. In the second call, with `s` at address 1000, `for_each` hands the value 1000 to each of the five calls of `count_above`, which converts it to `struct above *` and updates `main`'s structure. The values 4, 9 and 7 exceed 3, so `count` reaches 3.

`for_each` never learns what a `struct above` is. Keeping the state behind `ctx`, instead of in a global variable, lets two traversals run independently, for example one nested inside the other's callback.

In the standard library, `qsort` and `bsearch` take comparators, covered next. `atexit(f)` registers a function `f` of type `void (void)` to be called when the program ends normally, by returning from `main` or calling `exit`; they run in reverse order of registration. Signal handlers, like the one in `signal`'s declaration, are callbacks that the operating system triggers; [Measuring and Tuning Performance](/profiling-for-performance-tuning-in-c#volatile-signal) installs one.

<Quiz id="q4" />

## Sorting with qsort {#qsort}

`qsort` is declared in `<stdlib.h>` as

```text
void qsort(void *base, size_t n, size_t size,
           int (*cmp)(const void *, const void *));
```

It receives the address of the first element, the number of elements and the size of each, so it can compute $\text{addr}(i)$, the address of element $i$, without knowing the element type:

$$
\text{addr}(i) = \texttt{base} + i \cdot \texttt{size}
$$

To decide the order, it calls `cmp` with the addresses of two elements. The comparator knows the element type, reads both, and returns a negative value, zero or a positive value when the first belongs before, level with or after the second.

![An int array at 1000 holding 30, 10, 50, 20, 40; qsort calls cmp(1004, 1012), and cmp reads 10 and 20](figures/qsort-callback.svg)

*Figure 2. qsort computes element addresses; the comparator reads the elements and reports their order.*

The comparator in [the void pointer chapter](/const-void-and-invalid-pointers#qsort-comparator) sorted plain integers; records usually need several keys. The program below sorts students by score, highest first, and equal scores by name.

<details><summary>Full program</summary>

```c title="students.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct student { char name[8]; int score; };

static int cmp_student(const void *a, const void *b) {
    const struct student *x = a, *y = b;
    if (x->score != y->score)   /* higher score first */
        return (y->score > x->score) - (y->score < x->score);
    return strcmp(x->name, y->name);   /* then by name */
}

int main(void) {
    struct student s[] = {
        {"Ravi", 72}, {"Asha", 91}, {"Meera", 72},
        {"Dev", 85}, {"Kiran", 91},
    };
    size_t n = sizeof s / sizeof s[0];

    qsort(s, n, sizeof s[0], cmp_student);
    for (size_t i = 0; i < n; i++)
        printf("%-6s %d\n", s[i].name, s[i].score);
    return 0;
}
```

</details>

It prints Asha 91, Kiran 91, Dev 85, Meera 72 and Ravi 72, one per line. The comparator converts each `const void *` to `const struct student *`, implicitly and keeping the `const`. Comparing `y` with `x` reverses the order of the scores. For equal scores it returns the result of `strcmp`, so Asha comes before Kiran.

### Comparators that cannot overflow {#safe-comparator}

The shortest comparator for numbers, `return x - y;`, gives the right sign only while the difference fits in the return type. [The void pointer chapter](/const-void-and-invalid-pointers#qsort-comparator) showed the `int` case. The same mistake appears in other forms; a test program gave these results:

| Comparator body | Arguments | Returns | Correct sign |
|---|---|---|---|
| `return x - y;` with `int` | `INT_MIN`, 1 | 2147483647 | negative |
| `return x - y;` with `unsigned` | 3000000000, 1 | -1294967297 | positive |
| `return (int)(x - y);` with `long` | 4294967296, 0 | 0 | positive |
| `return (x > y) - (x < y);` | any integers | -1, 0 or 1 | always right |

The first row is signed overflow, which is undefined behaviour; the undefined behaviour sanitizer reports it. In the second row the unsigned subtraction is exact, but the difference 2999999999 does not fit in the `int` that the comparator returns. That conversion is implementation-defined, and gcc wraps the value modulo $2^{32}$:

$$
\begin{aligned}
2^{32} &= 4294967296\\
2999999999 - 2^{32} &= -1294967297
\end{aligned}
$$

In the third row the difference is $2^{32}$, whose low 32 bits are all zero, so the comparator claims that 4294967296 equals 0. The two comparisons in the last row each give 0 or 1, so their difference is always -1, 0 or 1, with the right sign for any integer type. For `double` it fails on a NaN, which compares unordered with everything and so is reported equal to every value; NaNs must be handled first, for example by sorting them to one end.

**Question.** Write a comparator that sorts `int` values in descending order. Why is `return y - x;` wrong, and why is negating the result of the safe comparator acceptable?

> [!SOLUTION] Show solution
> 1. Read `x` and `y` from the two pointers as in `cmp_int`, and swap their roles: `return (y > x) - (y < x);`. Calling the ascending comparator with its arguments swapped, `cmp_int(b, a)`, gives the same result.
> 2. `return y - x;` overflows for the same pairs as `x - y`. With $y = \texttt{INT\_MIN} = -2^{31}$ and $x = 1$, the exact difference is out of range:
>
>    $$
>    y - x = -2^{31} - 1 < \texttt{INT\_MIN}
>    $$
>
> 3. The safe comparator returns only -1, 0 or 1, and negating those values gives 1, 0 or -1, which always fit. Negating an arbitrary comparator result is not safe, because if a comparator returns `INT_MIN`, a value `strcmp` is allowed to return, then `-INT_MIN` overflows.

### What qsort requires of a comparator {#comparator-contract}

`qsort` relies on the comparator being consistent: comparing the same two elements again must give the same answer, and the answers together must describe one total ordering of the array, so if `a` comes before `b` and `b` before `c`, then `a` comes before `c`. Breaking these rules is undefined behaviour, so the damage can go beyond a wrongly sorted array. In 2024, security researchers showed that a non-transitive comparator could make the `qsort` of the GNU C library, used by most Linux distributions, write outside the array.

Three further rules matter in practice:

- The comparator must not change the elements, which is why it receives `const void *` pointers.
- `qsort` moves elements, so pointers into the array taken before the call no longer point at the same records afterwards.
- `qsort` is not required to be stable: elements that compare equal can end up in any order. The standard does not even fix the algorithm, despite the name. To keep equal elements in their original order, add their original position as a final tie-breaking key.

The most frequent comparator bug concerns arrays of strings. In `const char *w[] = {"pear", "fig", ...};` each element is a `char *`, so `qsort` passes the comparator the address of an element, a `const char *const *` converted to `const void *`. The tempting `return strcmp(a, b);` compiles without any warning, because `void *` converts implicitly to `const char *`, but it compares the bytes of the pointers themselves as if they were characters.

> [!REALRUN] On a real machine
> The same five words sorted twice with gcc on x86-64 Linux, first with `strcmp(a, b)` and then with the corrected comparator:
>
> ```text output-of="strcmp_bug"
> wrong: pear fig apple kiwi date
> right: apple date fig kiwi pear
> ```
>
> The wrong comparator compared the bytes of the pointers, which are addresses and have nothing to do with the words. Here the array came out unchanged; with other addresses it could come out in any order. The corrected comparator follows each pointer once: `const char *const *x = a, *const *y = b;` and then `return strcmp(*x, *y);`.

> [!DEEPER] Going deeper: a comparator that needs extra data
> Sorting points by their distance from a centre chosen at run time needs the centre inside the comparator, but `qsort` has no context parameter. Programs fall back on a file-scope variable, which breaks if two sorts run at once, or on `qsort_r`. POSIX.1-2024 standardises `qsort_r` with a `void *` context passed through to the comparator, in the GNU C library's argument order, which FreeBSD now also uses. macOS and older BSDs order its arguments differently, and the optional Annex K of C11 has `qsort_s`. A hand-written sort, like the one in the [exercise](#exercise-generic-sort), can take a context pointer the way `for_each` does.

<Quiz id="q5" />

## Searching a sorted array with bsearch {#bsearch}

Once an array is sorted, a lookup does not need to scan it. Binary search compares the key with the middle element and discards the half that cannot contain it, so each comparison halves the remaining range. The standard library's version has the same shape as `qsort`, with one extra argument for the key:

```text
void *bsearch(const void *key, const void *base, size_t n, size_t size,
              int (*cmp)(const void *, const void *));
```

It returns a pointer to a matching element, or a null pointer if there is none. If several elements match, it may return any of them. The comparator's first argument is always the key and its second an element of the array, so the key need not have the element type. Below, the elements are structures and the key is a plain string.

<details><summary>Full program</summary>

```c title="lookup.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct element { const char *symbol; int number; };

static const struct element table[] = {   /* sorted by symbol */
    {"C", 6}, {"Fe", 26}, {"H", 1}, {"He", 2},
    {"N", 7}, {"Na", 11}, {"O", 8}, {"S", 16},
};

static int cmp_symbol(const void *key, const void *elem) {
    const struct element *e = elem;
    return strcmp(key, e->symbol);
}

int main(void) {
    const char *keys[] = {"N", "Fe", "Xe"};
    for (int i = 0; i < 3; i++) {
        const struct element *e = bsearch(keys[i], table,
            sizeof table / sizeof table[0], sizeof table[0], cmp_symbol);
        if (e == NULL)
            printf("%-2s: not found\n", keys[i]);
        else
            printf("%-2s: number %2d at index %td\n",
                   keys[i], e->number, e - table);
    }
    return 0;
}
```

</details>

It prints `N : number  7 at index 4`, `Fe: number 26 at index 1` and `Xe: not found`. Subtracting the start of the table from the returned pointer gives the element's index, a `ptrdiff_t` printed with `%td`. The table must be sorted in the order that the comparator describes, here the order of `strcmp`, which is why "H" comes before "He" and "Fe" before "H".

**Question.** The GNU C library's `bsearch` probes the upper middle of the remaining range, index $\lfloor (lo + hi + 1)/2 \rfloor$ for indices $lo$ to $hi$. How many comparisons does it make over this 8-element table to find "Fe", and what is the largest number it can need for any key?

> [!SOLUTION] Show solution
> 1. The range is indices 0 to 7, and the upper middle is index 4, "N". "Fe" is less than "N", so the search continues in indices 0 to 3.
> 2. The upper middle of 0 to 3 is index 2, "H". "Fe" is less, so the range becomes 0 to 1.
> 3. The upper middle of 0 to 1 is index 1, "Fe", a match. That makes 3 comparisons. An instrumented comparator saw exactly these three calls. A search that takes the lower middle, $\lfloor (lo + hi)/2 \rfloor$, probes index 3, "He", and then index 1, "Fe", so it finds "Fe" in 2 comparisons.
> 4. Each comparison at least halves the range, so the search ends after at most
>
>    $$
>    \lfloor \log_2 n \rfloor + 1 = \lfloor \log_2 8 \rfloor + 1 = 4
>    $$
>
>    comparisons under either rule. With the upper middle, "C", at index 0, needs all 4: "N", "H", "Fe", then "C".

The C standard does not name the algorithm, but common libraries implement `bsearch` as a binary search. One comparator can serve both functions if the key has the element type: sort with `qsort`, then search with a `struct element` whose `symbol` member is set.

<Quiz id="q6" />

> [!SEE] Practice in See
> - [qsort and a callback](see:lesson/qsort-callback) steps into the comparator each time `qsort` calls it, so the two element addresses are visible.
> - [qsort and bsearch](see:lesson/qsort-bsearch) sorts an array and then searches it with the same kind of comparator.
> - [Spying on qsort with a counting comparator](see:example/funcptr/counting-comparator) counts the comparisons each call makes, the cost the bsearch question above asks about.

## Dispatch tables {#dispatch-table}

A program that chooses an operation from its input often uses a `switch` with one `case` per operation. A dispatch table replaces the `switch` with an array of function pointers indexed by the input, so adding an operation means adding one entry.

The calculator below reads lines such as `7 + 5` and looks up the operator character in a table with one entry for every possible `unsigned char` value.

```c title="calc.c"
#include <stdio.h>
#include <limits.h>

typedef int (*binop)(int, int);

static int add(int a, int b) { return a + b; }
static int sub(int a, int b) { return a - b; }
static int mul(int a, int b) { return a * b; }
static int quo(int a, int b) { return a / b; }

static const binop ops[UCHAR_MAX + 1] = {
    ['+'] = add, ['-'] = sub, ['*'] = mul, ['/'] = quo,
};

int main(void) {
    int a, b;
    char c;
    while (scanf("%d %c %d", &a, &c, &b) == 3) {
        binop f = ops[(unsigned char)c];
        if (f == NULL)
            printf("%d %c %d: unknown operator\n", a, c, b);
        else if (f == quo && b == 0)
            printf("%d / 0: division by zero\n", a);
        else
            printf("%d %c %d = %d\n", a, c, b, f(a, b));
    }
    return 0;
}
```

<SeeLink src="verify/see/calc.c" label="Step through this in See" />

For the input lines `7 + 5`, `7 % 2` and `1 / 0` it prints `7 + 5 = 12`, `7 % 2: unknown operator` and `1 / 0: division by zero`. The loop stops when `scanf` cannot read three items, at the end of the input.

![The 256-entry table ops: entries 42, 43, 45 and 47 point to mul, add, sub and quo; all others are NULL](figures/dispatch-table.svg)

*Figure 3. The operator character is the index; entries without an operation are null pointers.*

The table uses [designated initialisers](/introduction-to-arrays#designated) with character constants as indices. In ASCII, `'+'` is 43, so `['+'] = add` fills entry 43. Entries that are not named are initialised as in a static object, to null pointers, so 252 of the 256 entries are `NULL`, which marks an unknown operator. Because the table is `const`, it cannot be changed through `ops`. On Linux the compiler puts it in a section, `.data.rel.ro`, that the loader makes read-only once it has filled in the function addresses (RELRO, on by default on most distributions).

A structure whose members are function pointers, one per operation, lets different structures supply different implementations of the same operations. This is how C imitates the virtual methods of object-oriented languages; each device driver in the Linux kernel, for example, fills in a structure of pointers to its own open, read and write functions.

The cast `(unsigned char)c` matters. Plain `char` is signed on x86, so a byte such as 200 in the input would be stored as -56 and used as a negative index, outside the array. In general, any index that comes from input must be checked before it selects a function pointer. Calling through an entry outside the table jumps to whatever address its bytes happen to form, which is undefined behaviour and a classic way to take over a program. Attackers look for function pointers in writable memory for the same reason, as [Defensive C](/secure-coding-in-c#hardening-flags) explains.

The calculator still trusts its arithmetic: `mul` can overflow, and `quo` also fails for `INT_MIN / -1` ([Arithmetic and Assignment](/what-handles-operations-in-c#int-min-overflow)).

> [!DEEPER] Going deeper: what an indirect call costs
> When a function pointer's value depends on input, the compiler must emit an indirect call to whatever address the pointer holds at run time. When it can see which function the pointer holds, an optimiser may call that function directly or copy its body into the caller: with [`-O2`](/profiling-for-performance-tuning-in-c#optimization-levels), gcc compiled `basics.c` without any indirect call, while the loop of `calc.c` keeps one. `qsort` is compiled into the library, so it cannot copy your comparator into its loop, and each comparison is a full call.

<Quiz id="q7" />

## State machines as tables {#state-machine}

Many programs react to a stream of events, and what they do with an event depends on what happened before. A coin-operated turnstile is the standard small example. When it is locked, a coin frees the arm and a push sounds an alarm. When the arm is free, a push locks it again behind the person who passed, and another coin only earns a thank you. The history that matters is captured in a state, and each pair of state and event determines the next state and an action.

![State diagram with two states, locked arm and free arm: a coin frees a locked arm, a push locks it again, a push on a locked arm sounds the alarm and a coin on a free arm earns a thank you](figures/turnstile.svg)

*Figure 4. The turnstile: each arrow is an event and the action it triggers.*

The machine fits in a two-dimensional table whose rows are states, whose columns are events, and whose entries hold the next state and a pointer to the action. The core of the program is the table and the loop that consults it:

```c title="turnstile.c (key part)"
struct transition {
    enum state next;
    void (*action)(void);
};

static const struct transition table[NSTATES][NEVENTS] = {
    [LOCKED][COIN]   = {UNLOCKED, unlock},
    [LOCKED][PUSH]   = {LOCKED,   sound},
    [UNLOCKED][COIN] = {UNLOCKED, thank},
    [UNLOCKED][PUSH] = {LOCKED,   relock},
};

    /* in main: s is the current state, e the next event */
    table[s][e].action();
    s = table[s][e].next;
```

<details><summary>Full program</summary>

```c title="turnstile.c"
#include <stdio.h>

enum state { LOCKED, UNLOCKED, NSTATES };
enum event { COIN, PUSH, NEVENTS };

static void unlock(void) { printf("  unlock the arm\n"); }
static void relock(void) { printf("  lock the arm\n"); }
static void thank(void)  { printf("  thank you\n"); }
static void sound(void)  { printf("  sound the alarm\n"); }

struct transition {
    enum state next;
    void (*action)(void);
};

static const struct transition table[NSTATES][NEVENTS] = {
    [LOCKED][COIN]   = {UNLOCKED, unlock},
    [LOCKED][PUSH]   = {LOCKED,   sound},
    [UNLOCKED][COIN] = {UNLOCKED, thank},
    [UNLOCKED][PUSH] = {LOCKED,   relock},
};

int main(void) {
    const char *name[NSTATES] = {"LOCKED", "UNLOCKED"};
    enum state s = LOCKED;

    for (const char *p = "pcpccp"; *p != '\0'; p++) {
        enum event e = (*p == 'c') ? COIN : PUSH;
        printf("%s, %s\n", name[s], e == COIN ? "coin" : "push");
        table[s][e].action();
        s = table[s][e].next;
    }
    printf("final state: %s\n", name[s]);
    return 0;
}
```

<SeeLink src="verify/see/turnstile.c" label="Step through this in See" />

</details>

The enumerations from [the decisions chapter](/if-you-are-bored-with-if-then-else-just-switch#enums) number the states and events from 0, and the extra enumerators `NSTATES` and `NEVENTS` count them, so they give the table's dimensions. For the event string `pcpccp` (p for push, c for coin) the program prints each state and event, then runs the action, and ends in `LOCKED`.

Compared with nested `switch` statements, the table keeps the whole behaviour in one place, checkable against Figure 4 entry by entry, and adding a state or event adds entries while the loop stays the same. Parsers and network protocol handlers are often written this way.

**Question.** The turnstile starts in `LOCKED` and receives the events `c c p p c`. Which actions run, and in which state does it end?

> [!SOLUTION] Show solution
> 1. `LOCKED`, coin: the entry is `{UNLOCKED, unlock}`, so `unlock` runs and the state becomes `UNLOCKED`.
> 2. `UNLOCKED`, coin: `{UNLOCKED, thank}`, so it says thank you and stays.
> 3. `UNLOCKED`, push: `{LOCKED, relock}`, so it locks and moves to `LOCKED`.
> 4. `LOCKED`, push: `{LOCKED, sound}`, so it sounds the alarm and stays.
> 5. `LOCKED`, coin: `unlock` runs again and the state becomes `UNLOCKED`, where it ends. Of the five actions, three were caused by coins and two by pushes:
>
>    $$
>    \begin{aligned}
>    \text{coins} &: \text{unlock, thanks, unlock}\\
>    \text{pushes} &: \text{lock, alarm}
>    \end{aligned}
>    $$

> [!DEEPER] Going deeper: a state function that returns the next state function
> Another design makes each state a function that handles one event and returns the next state's function. A function type that returns a pointer to its own type cannot be written in C: the type would have to contain itself without end, and a `typedef` name cannot be used inside its own definition. The usual workaround wraps the pointer in a structure, which may refer to a type that is not yet complete: `struct state;`, then `typedef struct state state_fn(char c);`, then `struct state { state_fn *fn; };`. Each state function returns a `struct state`, and the loop is `s = s.fn(*p);`. The other common solution returns an `enum` index into an array of handlers.

<Quiz id="q8" />

> [!SEE] Practice in See
> - [A table of functions](see:lesson/fn-table) turns a menu choice into a call by indexing an array of function pointers.
> - [Calculator with a dispatch table](see:example/funcptr/calculator-dispatch) finds the operation by the operator character, as `calc.c` does.
> - [Number recogniser driven by a table](see:example/funcptr/state-machine-table) follows a state machine through its table one input character at a time.
> - [Traffic light where each state returns the next](see:example/funcptr/traffic-light) is the structure-wrapped design from the box above.

## Exercise: a generic insertion sort {#exercise-generic-sort}

Write `isort`, a sorting function with the same interface as `qsort`, using insertion sort: take each element in turn and move it left past every larger element. Equal elements must keep their original order, so the sort is stable, unlike `qsort`. Test it by sorting the `int` array `{5, -2, 9, 0, -2, 7}` with the safe comparator `cmp_int`.

> [!SOLUTION] Show solution
> 1. The signature copies that of `qsort`: the parameters `base`, `n`, `size` and `cmp`, where the comparator type `int (const void *, const void *)` is named `cmp_fn` with a `typedef`. Arithmetic on a `void *` is not allowed in standard C, so convert `base` to `unsigned char *` and compute element addresses in bytes. With the array at 1000 and 4-byte elements,
>
>    $$
>    \begin{aligned}
>    \text{addr}(j) &= 1000 + 4j\\
>    \text{addr}(3) &= 1012
>    \end{aligned}
>    $$
>
> 2. For each `i` from 1 to `n - 1`, compare element `j - 1` with element `j`, starting at `j = i`. While the comparator returns a positive value, swap the two and step `j` down.
> 3. Stop as soon as the comparator returns zero or less. Because equal elements are never swapped, a later element never passes an earlier equal one, so the sort is stable.
> 4. `isort` does not know the element type, so it swaps byte by byte, `size` bytes at a time.
> 5. In the worst case, an array in reverse order, element `i` passes all `i` elements before it, so the number of comparisons is
>
>    $$
>    1 + 2 + \dots + (n-1) = \frac{n(n-1)}{2}
>    $$
>
>    which is 15 for $n = 6$.
>
> 6. The program prints `-2 -2 0 5 7 9`. A second test with records `{key, tag}` given as 2a, 1b, 2c, 1d, 2e sorts by key to 1b, 1d, 2a, 2c, 2e, keeping equal keys in their original order.
>
> ```c title="isort.c (key part)"
> void isort(void *base, size_t n, size_t size, cmp_fn *cmp) {
>     unsigned char *b = base;
>     for (size_t i = 1; i < n; i++)
>         for (size_t j = i; j > 0; j--) {
>             unsigned char *left = b + (j - 1) * size;
>             unsigned char *right = b + j * size;
>             if (cmp(left, right) <= 0)
>                 break;
>             swap_bytes(left, right, size);
>         }
> }
> ```
>
> <details><summary>Full program</summary>
>
> ```c title="isort.c"
> #include <stdio.h>
>
> typedef int cmp_fn(const void *, const void *);
>
> static void swap_bytes(unsigned char *p, unsigned char *q, size_t size) {
>     while (size-- > 0) {
>         unsigned char t = *p;
>         *p++ = *q;
>         *q++ = t;
>     }
> }
>
> void isort(void *base, size_t n, size_t size, cmp_fn *cmp) {
>     unsigned char *b = base;
>     for (size_t i = 1; i < n; i++)
>         for (size_t j = i; j > 0; j--) {
>             unsigned char *left = b + (j - 1) * size;
>             unsigned char *right = b + j * size;
>             if (cmp(left, right) <= 0)
>                 break;
>             swap_bytes(left, right, size);
>         }
> }
>
> static int cmp_int(const void *a, const void *b) {
>     int x = *(const int *)a, y = *(const int *)b;
>     return (x > y) - (x < y);
> }
>
> int main(void) {
>     int a[] = {5, -2, 9, 0, -2, 7};
>     size_t n = sizeof a / sizeof a[0];
>
>     isort(a, n, sizeof a[0], cmp_int);
>     for (size_t i = 0; i < n; i++)
>         printf("%d ", a[i]);
>     printf("\n");
>     return 0;
> }
> ```
>
> </details>

Older code often writes a comparator with typed parameters, `int cmp(const int *a, const int *b)`, and casts it to the comparator type when passing it. The cast compiles silently and usually gives the right order, but the sort then calls through a pointer whose type does not match the function, which is undefined behaviour.

> [!REALRUN] On a real machine
> A copy of `isort` given the typed comparator `cmp_int_typed` through a cast, built with clang 21 and its function-type check `-fsanitize=function`, sorting `{3, 1, 2}`. The first line of the sanitizer's report and the program's output:
>
> ```text id="isort-cast-report"
> isort_cast.c:10:17: runtime error: call to function cmp_int_typed through pointer to incorrect function type 'int (*)(const void *, const void *)'
> 1 2 3
> ```
>
> The array was still sorted, because on x86-64 both pointer types are passed in the same registers. The sanitizer checks calls in code compiled with the check, such as `isort`; inside the C library's `qsort` it would see nothing, although the call there is just as undefined.

[The next chapter](/inputouput-in-c) looks underneath `printf` and `scanf`, at the buffers and file descriptors that the standard streams are built on.
