---
title: "Structures, typedef, and Unions"
slug: "you-need-structures"
date: "2023-12-19T06:50:30.885Z"
updated: "2026-12-13"
description: "A structure groups related values of different types into one object that can be initialised, copied, passed and returned as a unit. This chapter covers structures, typedef, padding, unions, tagged unions and bit-fields."
tags: [c-programming, struct, typedef, designated-initializers, arrow-operator, padding, alignment, union, tagged-union, bit-fields]
series: "c-programming"
series_order: 28
teaches: [struct-definition, struct-initialization, designated-initializers, struct-assignment-copy, nested-structs, arrays-of-structs, typedef, pass-and-return-struct, arrow-operator, struct-padding-alignment, struct-comparison, unions, tagged-unions, bit-fields]
mentions: [compound-literal, incomplete-type, self-referential-struct, offsetof, alignof, shallow-copy, memcmp, type-punning, anonymous-union, flexible-array-member, packed-struct, enum, wswitch-warning, qsort-comparator, linked-list]
prerequisites: [an-introduction-to-pointers, pointer-arithmetic-and-arrays, strings-in-c-are-special, string-functions-and-text-processing, if-you-are-bored-with-if-then-else-just-switch]
merged_from: [you-need-structures, build-your-structures-differently, unions-arent-always-scary, basic-structure-programming-questions]
---

A student record has an id, a name and a date of birth. With only the types seen so far, a program keeps three parallel arrays, `ids[]`, `names[][16]` and `births[]`, and every function that handles a student needs all three. Sorting one array and forgetting another silently mixes up the records.

A structure collects related values, possibly of different types, into one object that can be initialised, copied, passed and returned as a unit. This chapter covers structures, `typedef`, the padding between members, and two relatives: unions, whose members share storage, and bit-fields, which are a few bits wide.

**Prerequisites:** [Pointers in C](/an-introduction-to-pointers) for `&`, `*` and passing an address; [Pointer Arithmetic, Arrays and Two-Dimensional Arrays](/pointer-arithmetic-and-arrays#array-parameters) for arrays as function parameters; [Strings](/strings-in-c-are-special) for character arrays and [The String and Character Libraries](/string-functions-and-text-processing) for `strcpy` and `strcmp`; [Making Decisions](/if-you-are-bored-with-if-then-else-just-switch) for `enum` and `switch`.

## Declaring a structure type {#struct-definition}

The declaration `struct point { int x; int y; };` introduces a type called `struct point`. The word after `struct`, here `point`, is the structure's tag, and the declarations inside the braces are its members.

The declaration describes a layout and reserves no memory; `struct point a;` defines a variable of that type, and the member access operator `.` names its members: `a.x` is an lvalue of type `int`, usable like any `int` variable. Variables can also be defined together with the type, as in `struct point { int x, y; } p1, p2;`.

The members are stored in declaration order at increasing addresses, the first at the very start of the structure. If `a` sits at address 1000 on a machine with a 4-byte `int`, then `a.x` occupies bytes 1000 to 1003, `a.y` occupies 1004 to 1007, and `sizeof(struct point)` is 8. Converting `&a` to a pointer to the first member's type gives `&a.x`, because both refer to address 1000. The compiler may add unused bytes between members and after the last one, as [the section on padding](#padding-alignment) explains.

A structure cannot contain a member of its own type, since it would contain another, without end. The type is incomplete until its closing brace: if `struct node`, which holds an `int value`, declares a member `struct node next;`, gcc reports `field 'next' has incomplete type`. A pointer has a fixed size, so `struct node *next;` compiles, and on a 64-bit machine the structure then has size 16 bytes. Such self-referential structures build linked lists, which need [dynamic memory](/dynamic-memory-in-c#heap-structs) to grow; [Freeing a linked list](/memory-leaks-can-leave-you-broke#freeing-a-list) builds and frees a short one. A declaration `struct opaque;` without braces declares an incomplete type: a program can pass a `struct opaque *` around but cannot create the object or apply `sizeof` to it, which lets a library hide a structure's members behind a [header](/my-c-file-is-too-big-multifile-source-compilation#header-and-source).

## Initialising a structure {#struct-initialization}

An automatic structure whose members are never set holds leftover bytes, so a reliable program gives every structure a value when it is created.

An initialiser is a brace-enclosed list. Without names, the values go to the members in declaration order: `struct point a = {10, 20};` sets `x` to 10 and `y` to 20. Members the list leaves out are set to zero (0 for integers, 0.0 for floating types, a null pointer for pointers), just as a global or other static structure starts with every member zero. So `struct point z = {0};` zeroes every member, and C23 also accepts the empty braces `{}`.

A designated initialiser names the member: `{.y = 20, .x = 10}` and `{.x = 10, .y = 20}` mean the same thing. Designated initialisers, standard since C99 and supported by every current compiler, stay correct when members are added or reordered and show which value goes where.

```c title="point.c"
#include <stdio.h>

struct point {
    int x;
    int y;
};

int main(void) {
    struct point a = {10, 20};
    struct point b = {.y = 5};
    struct point c;

    c.x = 1;
    c.y = 2;
    printf("a = (%d, %d)\n", a.x, a.y);
    printf("b = (%d, %d)\n", b.x, b.y);
    printf("c = (%d, %d)\n", c.x, c.y);

    c = a;
    a.x = 99;
    printf("a = (%d, %d), c = (%d, %d)\n",
           a.x, a.y, c.x, c.y);
    printf("sizeof(struct point) = %zu\n", sizeof(struct point));
    return 0;
}
```

The program prints `a = (10, 20)`, then `b = (0, 5)`, because `b.x` was not named and so became 0, then `c = (1, 2)`. The last line reports a size of 8, and `c = a` is the subject of [the next section](#struct-assignment).

An initialiser belongs to a declaration and is not an expression, so `c = {1, 2};` does not compile (gcc says `expected expression before '{' token`). To assign a whole new value, write a compound literal, a type name in parentheses followed by an initialiser list: `c = (struct point){1, 2};`. It creates an unnamed object of that type, which the assignment copies into `c`.

> [!DEEPER] Going deeper: how designators and positions mix
> - After a designator, positional values continue with the next member. With `struct p3 { int x, y, z; }`, the initialiser `{.y = 9, 4}` sets `y` to 9 and `z` to 4, and leaves `x` at 0.
> - Naming a member twice is allowed and the last value wins; gcc warns with `-Woverride-init`, which `-Wextra` enables.
> - Designators also index arrays and can be chained: for `struct p3 arr[3]`, the initialiser `{[2] = {.x = 5}, [0].y = 6}` sets `arr[2].x` and `arr[0].y` and zeroes everything else.
> - A positional value past the last member is a constraint violation; gcc and clang report `excess elements in struct initializer`, as a warning by default, and drop the value.

<Quiz id="q1" />

## Copying a structure with = {#struct-assignment}

C refuses to assign one array to another (`b = a;` with two `int[3]` arrays gives `assignment to expression with array type`), but it allows assigning a structure to another of the same type, which copies every member, arrays inside the structure included.

In `point.c`, `c = a;` copies 10 and 20 into `c`. The two objects stay independent, so the later `a.x = 99` leaves `c` alone, and the program prints `a = (99, 20), c = (10, 20)`. No temporary structure is involved: the compiler copies the members, usually as a block of bytes, straight from `a` to `c`. Member-by-member copying or `memcpy(&c, &a, sizeof c)` gives the same result, but assignment is clearer and type-checked.

The copy is shallow. A pointer member is copied as an address, so after the copy both structures point at the same data:

```c title="copy.c"
#include <stdio.h>
#include <string.h>

struct label {
    char name[8];
    char *note;
};

int main(void) {
    char text[] = "draft";
    struct label a = {"alpha", text};
    struct label b = a;

    strcpy(b.name, "beta");
    b.note[0] = 'D';
    printf("a: %s, %s\n", a.name, a.note);
    printf("b: %s, %s\n", b.name, b.note);
    printf("a.note == b.note: %d\n", a.note == b.note);
    return 0;
}
```

<SeeLink src="verify/see/copy.c" label="Step through this in See" />

The output is `a: alpha, Draft`, then `b: beta, Draft`, then `a.note == b.note: 1`. The `name` array lives inside each structure, so `b` got its own copy and `a.name` stays `alpha`. The `note` member holds only the address of `text`, so the change made through `b.note` shows up through `a.note`. A deep copy, which duplicates the pointed-to data too, must be written by hand with [dynamic memory](/dynamic-memory-in-c#heap-structs).

**Interview question.** C does not let a function take or return an array by value. Is there a way to pass a whole array of three `int`s to a function as a copy?

> [!SOLUTION] Show solution
> 1. Wrap the array in a structure, `struct triple { int v[3]; };`. A structure is copied whole, array included, when it is passed, returned or assigned, so a large array costs a full copy on every call ([parameters](#pass-and-return)).
> 2. A function `struct triple twice(struct triple t)` doubles each element of its copy `t` and returns it.
> 3. With `a` holding 1, 2, 3, the call `b = twice(a)` leaves `a` unchanged and gives `b` the values
>
>    $$
>    2 \cdot (1, 2, 3) = (2, 4, 6)
>    $$

<Quiz id="q2" />

## Naming types with typedef {#typedef}

Writing `struct student` everywhere is long; the `typedef` keyword gives an existing type a second, shorter or more meaningful name.

A `typedef` declaration looks like a variable declaration with `typedef` in front, and the declared name becomes a type name. After `typedef struct student Student;`, `Student` and `struct student` denote the same type. The standard headers define `size_t` and `uint32_t` the same way.

The type and the typedef can be declared together, and the tag may be left out, as in `typedef struct { ... } Date;`, where the braces hold `int day, month, year;`; then `Date` is the type's only name. A self-referential type needs the tag, because the typedef name does not exist until the declaration ends: write `typedef struct node { ... } Node;` and declare the link inside the braces as `struct node *next;`.

Tags have a name space of their own, each structure type has another for its members, and typedef names share the ordinary name space with variables and functions. So two structure types can both have a member `x`, `struct point point;` is a legal (if confusing) declaration, and `typedef struct point point;` lets `point` and `struct point` name the same type. After that typedef, a local variable named `point` hides the type name for the rest of its block, and clang then reports `must use 'struct' tag`.

Many projects typedef every structure, while the Linux kernel avoids it to keep `struct` visible; POSIX reserves names ending in `_t`, so portable programs avoid that suffix.

**Interview question.** A file contains `#define IPTR int *` and `typedef int *iptr;`, and later declares `IPTR a, b;` and `iptr c, d;`. How many of `a`, `b`, `c` and `d` are pointers?

> [!SOLUTION] Show solution
> 1. The preprocessor replaces `IPTR` with the text `int *`, so the third line becomes `int * a, b;`. The star belongs to `a` only, which makes `a` an `int *` and `b` a plain `int`.
> 2. `iptr` is a real type name for "pointer to `int`", so `iptr c, d;` gives both `c` and `d` that type.
> 3. On a 64-bit machine `sizeof` reports 8, 4, 8 and 8 for `a`, `b`, `c` and `d`, so three of the four are pointers.

The same difference explains a `const` surprise. After `typedef int *iptr;`, the declaration `const iptr p = &x;` makes `p` itself constant, an `int *const`, because `const` applies to the whole type `iptr`. So `*p = 5;` compiles, while `p = &y;` is rejected with `assignment of read-only variable 'p'`. [const and pointers](/const-void-and-invalid-pointers#const-conversions) explains the two places `const` can go.

<Quiz id="q3" />

## Structures as parameters and return values {#pass-and-return}

A function can receive a structure or its address and can return a whole structure. C passes every argument by value, so a structure parameter is a new structure holding a copy of every member, and a function that must change the caller's structure takes its address, as [Pointers in C](/an-introduction-to-pointers#pass-by-address) showed for `int`s.

```c title="move.c"
#include <stdio.h>

typedef struct { int x, y; } Point;

void move_copy(Point p) {
    p.x = 100;
    p.y = 200;
}

void move_point(Point *p) {
    (*p).x = 100;
    p->y = 200;
}

Point midpoint(Point a, Point b) {
    Point m = {(a.x + b.x) / 2, (a.y + b.y) / 2};
    return m;
}

int main(void) {
    Point pt = {10, 20};
    move_copy(pt);
    printf("after move_copy:  %d,%d\n", pt.x, pt.y);
    move_point(&pt);
    printf("after move_point: %d,%d\n", pt.x, pt.y);
    Point m = midpoint(pt, (Point){0, 0});
    printf("midpoint: %d,%d\n", m.x, m.y);
    return 0;
}
```

<SeeLink src="verify/see/move.c" label="Step through this in See" />

The program prints `after move_copy:  10,20`, then `after move_point: 100,200`, then `midpoint: 50,100`. `midpoint` returns a copy of its local `m`; its second argument is a compound literal holding 0 and 0.

![Upper panel: pt at 1000 holds 10, 20 and move_copy's p is a separate copy set to 100, 200. Lower panel: move_point's p holds 1000 and points to pt, which becomes 100, 200](figures/by-value-by-pointer.svg)

*Figure 1. move_copy works on its own copy of pt; move_point holds pt's address and changes pt itself.*

> [!REALRUN] On a real machine
> gcc on x86-64 Linux, compiling `move.c` with `-Wall -Wextra`, notices that `move_copy` stores into its parameter and never reads it:
>
> ```text
> move.c: In function ‘move_copy’:
> move.c:5:22: warning: parameter ‘p’ set but not used [-Wunused-but-set-parameter]
> ```
>
> Such stores usually mean the function was meant to take a pointer. clang compiled the same file silently, so a clean compile does not prove such a function correct.

Copying has a cost that grows with the structure. A `struct big { int v[1000]; }` occupies

$$
1000 \times 4 = 4000 \text{ bytes}
$$

with a 4-byte `int`, and passing it by value copies all 4000 bytes on every call. A function that only reads such a structure should take a pointer to `const`, as in `long sum(const struct big *b)`: the call copies 8 bytes, and the compiler rejects any store through `b`. Small structures such as `Point` are cheap and clear to pass by value.

> [!DEEPER] Going deeper: how structures travel
> The C standard says only that the value is copied. On x86-64 Linux the calling convention passes and returns a structure of up to 16 bytes in registers, so a `Point` costs no more than two `int`s. Larger structures are passed in memory, and a function returning one receives a hidden pointer to space the caller has reserved for the result. A call that returns a structure gives a value without an address, so `midpoint(a, b).x` can be read, while `midpoint(a, b).x = 1;` does not compile.

### The arrow operator {#arrow-operator}

C has a short spelling for reaching members through a pointer: for a pointer `p` to a structure, `p->x` means exactly `(*p).x`. The parentheses matter, because postfix `.` binds more tightly than unary `*`: `*p.x` means `*(p.x)`, member `x` of a pointer, and gcc rejects it with a message that ends in `did you mean to use '->'?`. The arrow combines with other postfix operators from left to right, so `p->born.year`, `roster[i].name` and `(&pt)->x` all read naturally. The pointer itself is still passed by value: `p = NULL;` inside `move_point` changes only its copy, and the caller's pointer keeps the value 1000.

**Question.** In `move_point`, `p` holds 1000, the address of `pt`. What does `&p->y` evaluate to?

> [!SOLUTION] Show solution
> 1. The `->` binds more tightly than the unary `&`, so `&p->y` means `&(p->y)`, the address of `pt.y`.
> 2. Member `y` sits 4 bytes after the start of the structure:
>
>    $$
>    1000 + 4 = 1004
>    $$

> [!SEE] Practice in See
> - [By value or by pointer](see:lesson/struct-pass) copies a struct into the new frame, then passes only its address.
> - [Passing a struct by value or by pointer](see:example/structs/value-or-pointer) steps through both calls side by side.
> - [Copying a struct that holds a pointer](see:example/bugs/shallow-copy-struct) has one bug to find, caused by the shallow copy.

<Quiz id="q4" />

## Nested structures and arrays of structures {#nested-and-arrays}

Real records contain other records, and programs keep many records of one kind. In the roster below, each `Student` contains a `Date`, and an array of `Student`s is searched by id.

```c title="roster.c"
#include <stdio.h>

typedef struct { int day, month, year; } Date;
typedef struct { int id; char name[16]; Date born; } Student;

const Student *find(const Student *s, size_t n, int id) {
    for (size_t i = 0; i < n; i++)
        if (s[i].id == id)
            return &s[i];
    return NULL;
}

int main(void) {
    Student roster[] = {
        {101, "Asha", {12, 3, 2005}},
        {102, "Ravi", {.year = 2004, .month = 11, .day = 30}},
        {103, "Meera", {1, 1, 2006}},
    };
    size_t n = sizeof roster / sizeof roster[0];
    const Student *p = find(roster, n, 102);
    if (p != NULL)
        printf("%d %s %d/%d/%d\n", p->id, p->name,
               p->born.day, p->born.month, p->born.year);
    printf("%zu students, %zu bytes each, %c\n",
           n, sizeof roster[0], roster[2].name[0]);
    return 0;
}
```

It prints `102 Ravi 30/11/2004` and then `3 students, 32 bytes each, M`.

Each element of the initialiser is a brace list, and the nested `Date` gets inner braces, which may use designators. A string literal fills `char name[16]` with its characters and a null character, and the rest becomes zero. Like every array parameter, `s` in `find` is a pointer to the first element, and the `const` promises that no record is changed through it. Postfix operators apply from left to right, so `roster[2].name[0]` means `((roster[2]).name)[0]`, the first character of Meera's name.

A `Student` holds an `int` (4 bytes), 16 characters and a `Date` of three `int`s (12 bytes), so

$$
4 + 16 + 12 = 32
$$

bytes, with no padding, because every member here needs only 4-byte alignment. Array elements sit back to back, so `roster[i]` starts $32i$ bytes after `roster[0]`.

**Question.** `roster` starts at address 1000. At what address is `roster[2].born.month`?

> [!SOLUTION] Show solution
> 1. Each element takes 32 bytes, so `roster[2]` starts at $1000 + 2 \times 32 = 1064$.
> 2. Inside a `Student`, `id` takes offsets 0 to 3 and `name` takes 4 to 19, so `born` starts at offset 20. Inside a `Date`, `month` follows `day` at offset 4.
> 3. Adding the three parts:
>
>    $$
>    \begin{aligned}
>    &1000 + 2 \times 32 + 20 + 4\\
>    &= 1088
>    \end{aligned}
>    $$

> [!SEE] Practice in See
> - [A struct inside a struct](see:lesson/struct-nested) shows a whole `struct date` stored inside the outer struct.
> - [Arrays of structs and ->](see:lesson/struct-array-arrow) lays the elements out back to back and walks a pointer across them.
> - [A struct pointer that points nowhere](see:example/bugs/uninit-pointer) is a bug to find before the pointer is followed.

Reading records from the keyboard needs the care described in [scanf with a width and a scanset](/strings-in-c-are-special#scanf-scanset): for `char name[16]`, the width in `scanf("%15s", s.name)` leaves room for the null character, and the return value of `scanf` must be checked. Without the width, a long name overruns the array into the next member or record. Sorting records by a member uses `qsort`, shown in [Sorting with qsort](/function-pointers-are-easy#qsort).

## Alignment and padding {#padding-alignment}

Interviewers like to ask for the `sizeof` of a structure, which is often larger than the sum of its members because of padding.

Many processors load an `int` fastest from an address that is a multiple of 4, and some cannot load it from any other address. That required multiple is the type's alignment: on x86-64 Linux, 1 for `char`, 4 for `int` and 8 for `double`, as `_Alignof(int)` reports (C23 also spells it `alignof`). The compiler inserts unused padding bytes between members to keep each aligned, and pads the end so that every element of an array of structures stays aligned.

```c title="layout.c"
#include <stdio.h>
#include <stddef.h>

struct loose { char a; int b; char c; };
struct tight { int b; char a; char c; };

int main(void) {
    printf("alignof(int) = %zu\n", _Alignof(int));
    printf("loose: size %zu, a@%zu b@%zu c@%zu\n",
           sizeof(struct loose), offsetof(struct loose, a),
           offsetof(struct loose, b), offsetof(struct loose, c));
    printf("tight: size %zu, b@%zu a@%zu c@%zu\n",
           sizeof(struct tight), offsetof(struct tight, b),
           offsetof(struct tight, a), offsetof(struct tight, c));
    struct loose arr[2];
    printf("arr[1] starts %td bytes after arr[0]\n",
           (char *)&arr[1] - (char *)&arr[0]);
    return 0;
}
```

<SeeLink src="verify/see/layout.c" label="Step through this in See" />

`offsetof` from `<stddef.h>` gives a member's byte offset from the start of the structure. On x86-64 the program prints `alignof(int) = 4`, then `loose: size 12, a@0 b@4 c@8`, then `tight: size 8, b@0 a@4 c@5`, and finally `arr[1] starts 12 bytes after arr[0]`. In See, a 32-bit machine, the last three lines print the same; the `alignof` line is left out because C89 has no `_Alignof`.

![Byte cells from address 1000. struct loose: a, three padding bytes, b over four bytes, c, three padding bytes, 12 in total. struct tight: b over four bytes, a, c, two padding bytes, 8 in total](figures/padding.svg)

*Figure 2. The same three members take 12 bytes in one order and 8 in another.*

The compiler cannot reorder members, because the C standard keeps them in declaration order, so the usual advice is to declare members in decreasing order of alignment.

> [!THEOREM] The layout rule
> On x86-64 and the other common ABIs (System V, Windows, ARM AAPCS), members are placed in declaration order. Each member starts at the smallest offset at or after the end of the previous member that is a multiple of the member's alignment; the first member is at offset 0. The structure's alignment is the largest member alignment, and its size is the end of the last member rounded up to a multiple of that alignment. The C standard itself fixes only the member order and offset 0 for the first member; the amount of padding is implementation-defined.

**Question.** On x86-64, what is `sizeof` of a structure `struct mix` whose members are `char tag`, `short s`, `int n`, `char c` and `double d`, in this order, where `short` has size and alignment 2?

> [!SOLUTION] Show solution
> 1. `tag` takes offset 0. `s` needs a multiple of 2, so offset 1 is padding and `s` takes 2 and 3. `n` needs a multiple of 4 and the next free offset is 4, so `n` takes 4 to 7, and `c` takes 8.
> 2. `d` needs a multiple of 8. The next free offset is 9, so bytes 9 to 15 are padding and `d` takes 16 to 23.
> 3. The largest alignment is 8, and the end of `d` is already a multiple of 8:
>
>    $$
>    \text{size} = 16 + 8 = 24
>    $$
>
>    The members need 16 bytes and the padding adds 8 more. Moving `c` to just after `tag` saves 8 bytes.

> [!DEEPER] Going deeper: packing, flexible arrays and leaked bytes
> - The gcc and clang extension `__attribute__((packed))` removes padding: a packed `struct loose` has size 6 with `b` at offset 1. Accesses to `b` are then misaligned, and following a plain `int *` to it is undefined behaviour, because the compiler assumes every `int *` is aligned.
> - A last member declared without a size, as in `struct buf { int n; int data[]; };`, is a flexible array member. `sizeof(struct buf)` is 4, and the program allocates room for the elements with [dynamic memory](/dynamic-memory-in-c#heap-structs).
> - Padding bytes have unspecified values. Writing a whole structure to a file or socket sends them too, which can leak old memory contents, and the layout differs between compilers. [Binary records with fread and fwrite](/files-as-databases-writing-and-reading-files#fread-fwrite) shows such a file, padding included; portable formats write each member separately.

> [!SEE] Practice in See
> - [Padding and alignment](see:lesson/struct-padding) shows why a `char`, a `double` and a `char` take 24 bytes, and how reordering makes it 16.
> - [Struct padding and offsetof](see:example/memory/struct-padding) prints the holes with `offsetof` and then reorders the members.

<Quiz id="q5" />

## Comparing two structures {#struct-comparison}

Structures can be assigned with `=`, but `a == b` on two `struct point`s fails with `invalid operands to binary ==`, because the C standard defines no equality for structures. The reliable way is a function that compares the members that matter, each in the right way: `==` for integers, `strcmp` for strings (from [the string library](/string-functions-and-text-processing#comparing)), and a tolerance for floating-point values. The tempting shortcut `memcmp(&a, &b, sizeof a)` compares raw bytes, including the padding.

```c title="equal.c"
#include <stdio.h>
#include <string.h>
#include <stdbool.h>

struct rec { char c; int n; };

bool rec_equal(const struct rec *x, const struct rec *y) {
    return x->c == y->c && x->n == y->n;
}

int main(void) {
    struct rec a, b;
    memset(&a, 0x00, sizeof a);
    memset(&b, 0xAA, sizeof b);
    a.c = b.c = 'k';
    a.n = b.n = 7;

    printf("rec_equal: %d\n", rec_equal(&a, &b));
    printf("memcmp == 0: %d\n", memcmp(&a, &b, sizeof a) == 0);
    unsigned char *pa = (unsigned char *)&a;
    unsigned char *pb = (unsigned char *)&b;
    printf("byte 1: %02x vs %02x\n", pa[1], pb[1]);
    return 0;
}
```

`struct rec` has 3 padding bytes after `c`. The `memset` calls fill `a` and `b` with different bytes before both get the same member values, so `rec_equal` must report them equal, while `memcmp` also compares the padding, whose value the C standard leaves unspecified.

> [!REALRUN] On a real machine
> `equal.c`, built with gcc and clang on x86-64 Linux, without optimisation and with `-O2`, printed the same three lines every time:
>
> ```text output-of="equal.c"
> rec_equal: 1
> memcmp == 0: 0
> byte 1: 00 vs aa
> ```
>
> Byte 1, the first padding byte, still holds what each `memset` wrote, so the members match while the padding differs. A local structure set member by member, without `memset`, can have any bytes at all in its padding.

Floating-point members break byte comparison even without padding. The values `0.0` and `-0.0` compare equal with `==` but have different bit patterns, and a NaN compares unequal to itself with `==` while its bytes match. An equality function states what equality means for each type.

<Quiz id="q6" />

## Unions {#unions}

Some data takes one of several forms: a shape is either a circle or a rectangle. A structure with a member per form wastes space on the unused ones; a union gives all its members one shared block of storage.

A union is declared like a structure, with `union` in place of `struct`. Every member starts at offset 0, so the members overlap, and the union is just large enough for its largest member, rounded up to the union's alignment. Storing into one member overwrites the others, so at any moment only the member stored last holds a meaningful value.

![struct both with int i and float f takes 8 bytes, i at 1000 and f at 1004; union num with the same members takes 4 bytes, and i and f both cover 1000 to 1003](figures/struct-vs-union.svg)

*Figure 3. The structure gives each member its own bytes; the union lays them over the same bytes.*

With `union num { int i; float f; } v;` at address 1000, both `v.i` and `v.f` occupy bytes 1000 to 1003, and `sizeof v` is 4, while the structure with the same two members takes 8. A union initialiser without a designator sets the first member, so `union num a = {65};` sets `a.i`, and `{.f = 2.5f}` picks `f`.

A union with two `float` members, `celsius` and `fahrenheit`, cannot hold a temperature in both scales: after storing 28.5 in `celsius` and the converted 83.3 in `fahrenheit`, reading `celsius` gives 83.30. One value in one fixed scale, converted on demand, models the problem correctly.

Reading a member other than the one stored last reinterprets its bytes as the other type; the C standard allows this, often called type punning, as a way to view an object's representation. After `{.f = 1.0f}` initialises a union with members `float f` and `uint32_t u`, reading `v.u` gives `0x3f800000`, the IEEE 754 bit pattern of 1.0 explained in [Looking at the bits from C](/know-your-floats-better#type-punning). C++ forbids this; in both languages `memcpy` between objects is the portable alternative.

> [!WARNING]
> Type punning does not convert the value: storing the `int` 65 and reading the `float` member does not give 65.0. On a little-endian machine such as x86-64 an `unsigned char b[4]` member overlaying `1.0f` shows the bytes in the order `00 00 80 3f`. Code that depends on the byte order is not portable to big-endian machines.

<Quiz id="q7" />

### Tagged unions {#tagged-unions}

A union does not record which member was stored last, so the program must. A tagged union pairs the union with an `enum` tag in a structure, and every function checks the tag before touching the union.

```c title="shapes.c"
#include <stdio.h>

enum kind { CIRCLE, RECT };

struct shape {
    enum kind kind;
    union {
        double radius;
        struct { double w, h; } rect;
    };
};

double area(const struct shape *s) {
    switch (s->kind) {
    case CIRCLE: return 3.14159 * s->radius * s->radius;
    case RECT:   return s->rect.w * s->rect.h;
    }
    return 0.0;
}

int main(void) {
    struct shape a = {.kind = CIRCLE, .radius = 1.0};
    struct shape b = {.kind = RECT, .rect = {2.0, 3.0}};
    printf("areas: %.2f %.2f\n", area(&a), area(&b));
    printf("sizeof(struct shape) = %zu\n", sizeof(struct shape));
    return 0;
}
```

<SeeLink src="verify/see/shapes.c" label="Step through this in See" />

The program prints `areas: 3.14 6.00` and `sizeof(struct shape) = 24`. The union has no name; such an anonymous union (standard since C11) lets the code write `s->radius` instead of `s->u.radius`; the See version, being C89, names the union `u` and writes `s->u.radius`. If a `TRIANGLE` were added to the `enum` but not to `area`, `-Wall` would warn that the enumeration value `'TRIANGLE'` is not handled in the switch, a reason to leave `default` out of such a switch.

The tag takes 4 bytes, 4 bytes of padding bring the union to its 8-byte alignment, and the union is as large as its largest member, `rect`, at 16 bytes:

$$
4 + 4 + 16 = 24
$$

A structure with separate `radius`, `w` and `h` members would need $4 + 4 + 8 + 16 = 32$ bytes. Nothing stops code from reading `s->radius` of a rectangle, so a tagged union is safe only if the tag and the active member are always set together, ideally in one initialiser or one constructor function.

> [!SEE] Practice in See
> - [Unions share the same bytes](see:lesson/unions) writes an `int` into a union and reads the same four bytes back as `char`s and as a `float`.
> - [Shapes as a tagged union](see:example/structs/tagged-shapes) keeps a kind tag next to the union, as `shapes.c` does.

## Bit-fields {#bit-fields}

Some members need only a few values: a day of the month fits in 5 bits and a yes-or-no flag in 1. A bit-field is a structure member declared with an explicit width in bits, and the compiler packs adjacent bit-fields into shared storage units.

```c title="flags.c"
#include <stdio.h>

struct date {
    unsigned day : 5;
    unsigned month : 4;
    unsigned year : 12;
};

struct perm {
    unsigned read : 1;
    unsigned write : 1;
    unsigned exec : 1;
};

int main(void) {
    struct date d = {30, 11, 2004};
    struct perm p = {.read = 1, .exec = 1};
    unsigned m = 17;

    printf("%u/%u/%u in %zu bytes\n",
           d.day, d.month, d.year, sizeof d);
    printf("r=%u w=%u x=%u in %zu bytes\n",
           p.read, p.write, p.exec, sizeof p);
    d.month = m;
    printf("month after storing 17: %u\n", d.month);
    return 0;
}
```

On x86-64 the program prints `30/11/2004 in 4 bytes`, then `r=1 w=0 x=1 in 4 bytes`, then `month after storing 17: 1`. An `unsigned` bit-field of width $w$ holds the values 0 to $2^w - 1$, so `day` covers 0 to 31, `month` 0 to 15 and `year` 0 to 4095. The three widths add up to $5 + 4 + 12 = 21$ bits, which fit in one 4-byte unit. Storing a value that does not fit keeps only the low $w$ bits, which is arithmetic modulo $2^w$, just as for any unsigned type:

$$
17 \bmod 2^4 = 17 - 16 = 1
$$

![A 32-bit unit: bits 4 to 0 hold day 30, bits 8 to 5 hold month 11, bits 20 to 9 hold year 2004, bits 31 to 21 unused; the unit's value is 0x000FA97E](figures/bit-fields.svg)

*Figure 4. gcc on x86-64 places the first bit-field in the lowest bits of the unit.*

Bit-fields have rules that ordinary members do not:

- The allowed types are `_Bool`, `signed int` and `unsigned int`, plus any others the implementation allows. Whether a plain `int` bit-field is signed is implementation-defined, so a field meant to be signed should say `signed int`.
- A bit-field has no address of its own, so `&d.month` and `sizeof d.month` do not compile (gcc says `cannot take address of bit-field 'month'`), and there are no arrays of bit-fields or pointers to them.
- Which end of the unit is filled first, how large the unit is and whether a field may straddle two units are all implementation-defined. An unnamed field of width 0, `unsigned : 0;`, makes the next bit-field start in a new unit.

Because another compiler may place the fields differently, bit-fields are a poor fit for a fixed external format such as a hardware register or a network header; those need an unsigned integer with the masks and shifts from [Masks: set, clear, toggle and test](/are-you-logical#bit-masks). Bit-fields suit data that stays inside one program, saving memory in large arrays of records at the cost of a few extra instructions per access.

<Quiz id="q8" />

## Practice: records with structures {#practice}

Each exercise asks for a structure and a few functions on it; try each one before opening a solution.

1. **Student database.** Name, roll number and marks in five subjects (an array member); read a student with a checked `scanf` and a width on `%s`, and print the average.
2. **Employee records.** Up to 50 employees (id, name, salary, designation) in an array with a count, with `add`, `remove_by_id` and `print_all`.
3. **Book inventory.** Title, author and price; add a book and list every book under a given price.
4. **Bank account.** Number, holder and balance, with `deposit` and `withdraw`; a withdrawal larger than the balance must fail.
5. **Rectangle.** Length and width, with functions for the area and the perimeter.
6. **Date validation.** Decide whether a day, month and year form a real calendar date.
7. **Time conversion.** Convert between 12-hour and 24-hour times, in both directions.
8. **Points in space.** The distance and the midpoint of two points in three dimensions.
9. **Temperature.** A temperature that can be read in Celsius or Fahrenheit, stored once in one scale (see [Unions](#unions)).
10. **Address book.** Contacts (name, address, phone) with add, delete and search by name.

Solutions to exercises 4, 6 and 7 follow.

**Exercise 4: bank account.**

> [!SOLUTION] Show solution
> 1. Use a structure `Account` with an `int number`, a `char holder[32]` and a `long long balance`, and keep the balance in paise (hundredths of a rupee), so that sums are exact integers; a `float` balance accumulates rounding error.
> 2. Both functions change the caller's account, so each takes an `Account *` and returns a `bool` for success; a failed call changes nothing.
> 3. `deposit` rejects amounts that are not positive, and `withdraw` also rejects an amount larger than `a->balance`.
> 4. Starting from 50000 paise, a deposit of 2500 succeeds, a withdrawal of 60000 fails, and a withdrawal of 12500 succeeds:
>
>    $$
>    \begin{aligned}
>    &50000 + 2500 - 12500\\
>    &= 40000 \text{ paise}
>    \end{aligned}
>    $$

**Exercise 6: date validation.**

> [!SOLUTION] Show solution
> 1. Check that the month is between 1 and 12 and the day is at least 1, then compare the day with the month's length from a table, `{31, 28, 31, 30, 31, 30}` for January to June and `{31, 31, 30, 31, 30, 31}` for July to December, adding one day for February in a leap year. The dates 31/4 and 31/2 fail on the month length, which a check of `day <= 31` alone would miss.
> 2. In the Gregorian calendar a year $y$ is a leap year if 4 divides it and 100 does not, or if 400 divides it:
>
>    $$
>    \begin{aligned}
>    \text{leap} = {}&(4 \mid y \land 100 \nmid y)\\
>    &\lor\ 400 \mid y
>    \end{aligned}
>    $$
>
>    So 29/2/2024 and 29/2/2000 are valid, while 29/2/2023 and 29/2/1900 are not.

**Exercise 7: time conversion.**

> [!SOLUTION] Show solution
> 1. A 12-hour time needs a structure `Time12` holding `int hours, minutes, seconds;` and a `bool pm`, without which 3:45 could be 03:45 or 15:45.
> 2. In 12-hour form, 12 AM is midnight and 12 PM is noon. Taking the hour modulo 12 maps 12 to 0, and PM adds 12:
>
>    $$
>    \begin{aligned}
>    h_{24} &= (h_{12} \bmod 12)\\
>      &\quad + 12 \cdot \text{pm}
>    \end{aligned}
>    $$
>
>    So 12:00 AM gives 00:00, 12:30 PM gives 12:30 and 3:45 PM gives 15:45.
> 3. In the other direction, `pm` is $h_{24} \ge 12$, and the hour must cycle through 12, 1, ..., 11, which adding 11, taking the remainder and adding 1 achieves:
>
>    $$
>    \begin{aligned}
>    s &= h_{24} + 11\\
>    h_{12} &= (s \bmod 12) + 1
>    \end{aligned}
>    $$
>
>    Hour 0 gives 12 AM, hour 12 gives 12 PM and hour 23 gives 11 PM.

The roster, the inventory and the address book have fixed capacities; [Dynamic Memory](/dynamic-memory-in-c#heap-structs) shows how to size an array of structures at run time, and its [growable array](/dynamic-memory-in-c#growable-array) grows as records arrive.
