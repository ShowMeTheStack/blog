---
title: "Functions and the Call Stack"
slug: "how-do-functions-work-in-c"
date: "2023-12-15T04:06:42.909Z"
updated: "2026-12-13"
description: "How to define, declare and call functions in C, what passing by value means, and what the machine does during a call: stack frames, return addresses and calling conventions."
tags: [c-programming, functions, prototypes, pass-by-value, call-stack, stack-frame, calling-convention]
series: "c-programming"
series_order: 16
teaches: [function-definition, function-declaration-prototype, parameters-vs-arguments, return-values, void-functions, empty-parens-vs-void, pass-by-value, call-stack, stack-frame, return-address, calling-convention-overview, local-variable-lifetime]
mentions: [implicit-function-declaration, old-style-definitions, default-argument-promotions, variadic-functions, float-to-int-conversion, integer-division-truncation, unspecified-evaluation-order, sequence-points, undefined-behaviour, red-zone, caller-saved-registers, callee-saved-registers, inlining, startup-code, exit-status, static-local-variables, dangling-pointer, stack-overflow, stack-smashing, recursion, pass-address-by-value, out-parameter, integer-overflow]
prerequisites: [a-very-gentle-introduction-to-c, type-promotion-in-c, loops-in-c, simple-debugging-with-gdb]
merged_from: [how-do-functions-work-in-c, understanding-functions-memory-and-pointers-in-c-a-complete-guide, basic-function-programming-questions]
---

A C program is a set of functions that call one another, starting from `main`. A function gives a name to a piece of work, so the work is written once, tested once and used wherever it is needed. This chapter covers the language rules first (definitions, prototypes, parameters and return values) and then the machinery underneath: how a running program remembers where to return to and where each call keeps its variables.

**Prerequisites:** [A Gentle Tour of C](/a-very-gentle-introduction-to-c#functions) for a first look at functions; [Conversions](/type-promotion-in-c) for what happens when a value changes type; [Loops](/loops-in-c) for the loops in the examples; [Debugging with gdb](/simple-debugging-with-gdb#backtrace) for breakpoints and backtraces.

## Defining and calling a function {#function-definition}

The program below is used throughout the chapter. `main` calls `add_and_double`, which adds its two inputs and calls `multiply` to double the sum.

```c title="calls.c"
#include <stdio.h>

int multiply(int m, int n);
int add_and_double(int a, int b);

int main(void) {
    int x = 3;
    int y = 4;
    int result = add_and_double(x, y);
    printf("Result: %d\n", result);
    return 0;
}

int add_and_double(int a, int b) {
    int sum = a + b;
    int doubled = multiply(sum, 2);
    return doubled;
}

int multiply(int m, int n) {
    int product = m * n;
    return product;
}
```

It prints `Result: 14`, because $(3 + 4) \times 2 = 14$.

A function definition has four parts. In `int multiply(int m, int n) { ... }` the **return type** is `int`, the type of the value the function hands back. The **name** is `multiply`. The **parameter list** `(int m, int n)` declares two variables that receive the inputs, and the **body** between the braces is the code that runs on each call. The statement `return product;` ends the call and makes the value of `product` the value of the call expression.

A call such as `multiply(sum, 2)` is an expression whose value is the returned value, so it can appear anywhere an `int` can, even as an argument to another call.

> [!DEFINITION] Parameters and arguments
> A **parameter** is a variable declared in the function's parameter list, such as `m` and `n`. An **argument** is an expression written in a call, such as `sum` and `2` in `multiply(sum, 2)`. At each call, every parameter is created afresh and initialised with the value of the matching argument.

The names do not need to match. `main` passes `x` and `y`, and `add_and_double` receives them as `a` and `b`. Each function sees only its own names, so `add_and_double` cannot refer to `x`, and `main` cannot refer to `sum`.

ISO C does not allow one function to be defined inside another. Every function definition sits at the outermost level of the file. (gcc accepts nested functions as an extension, which portable code avoids.)

## Declarations and prototypes {#prototypes}

The compiler reads a source file from top to bottom. When it reaches the call `add_and_double(x, y)` in `main`, the definition of `add_and_double` is still further down the file. To check the call, the compiler must already know the function's return type and parameter types, and the two lines above `main` tell it.

> [!DEFINITION] Declaration, definition and prototype
> A **function declaration** states a function's name, return type and, optionally, its parameters, and ends with a semicolon: `int multiply(int m, int n);`. A **definition** also supplies the body. A **prototype** is a declaration that lists the parameter types. A definition is also a declaration, and a definition that declares its parameter types, or writes `(void)`, is also a prototype for the code that follows it (before C23, one with empty parentheses is not; see below).

Parameter names in a prototype are optional and only document the meaning: `int multiply(int, int);` declares the same function. A program contains exactly one definition of each function it calls, but it may declare the function many times, as long as the declarations agree. A header such as `<stdio.h>` is mostly a file of prototypes; `printf` is declared there and defined in the C library. [Multi-File Programs](/my-c-file-is-too-big-multifile-source-compilation#header-and-source) shows how to put your own prototypes in a header shared by several source files.

With a prototype in scope, the compiler checks the number of arguments in every call and converts each argument to its parameter's type, as the [next section](#arguments) explains. Without the two lines at the top, `main` would call `add_and_double` before any declaration. Early C silently assumed that an undeclared function returns `int` (an "implicit declaration"); C99 removed that rule, and current gcc and clang reject such a call with an error. Defining every function above its first caller, with `main` last, also works, but prototypes let you order the file for the reader.

<Quiz id="q1" />

### Empty parentheses and (void) {#empty-parens}

A function that takes no arguments, such as `int main(void)`, writes `void` between its parentheses. The shorter form `()` looks equivalent, and in the current C standard, C23, it is. In every C standard before C23 it means something different, and code written for those standards is still everywhere.

```c title="noproto.c"
#include <stdio.h>

int twice();

int main(void) {
    printf("%d\n", twice(21));
    printf("%d\n", twice());
    return 0;
}

int twice(int x) {
    return 2 * x;
}
```

Before C23, `int twice();` says only that `twice` returns an `int`. It is a declaration without a prototype, so the compiler cannot check the calls. Compiled as C17, the file builds with gcc without a single diagnostic, even with `-Wall -Wextra`, although the second call passes no argument to a function that reads one. The behaviour of that call is undefined: `x` takes whatever value happens to be where an argument would have been. clang at least warns that a declaration without a prototype is deprecated.

C23 changed the meaning: `()` in a declaration now means exactly `(void)`. The same file then fails to compile, because `twice(21)` passes one argument to a function declared to take none, and the definition with `int x` conflicts with the declaration. Recent releases of gcc compile in C23 mode by default, so older code that relied on `()` can stop building after a compiler upgrade.

The fix works in every version: write a real prototype, `int twice(int x);`. Then the call `twice()` is a compile-time error that reports too few arguments, and a function without parameters is declared and defined with `(void)`.

> [!DEEPER] Going deeper: old-style definitions
> Before prototypes existed, a definition listed only the parameter names and declared their types between the `)` and the body: `int twice(x) int x; { return 2 * x; }`. C89 kept this form for compatibility, and C23 finally removed it. A call to a function without a prototype applies the default argument promotions to each argument: `char` and `short` become `int`, and `float` becomes `double`, the same rule that [variadic functions such as printf](/basic-inputoutput-channels#my-printf) use for their extra arguments. If the promoted types do not match the definition's parameters, the behaviour is undefined. Before C23, a definition `int f() { ... }` defines a function with no parameters but still gives no prototype to the code after it, so `f(5)` later in the file need not be diagnosed. With `(void)` it must be.

<Quiz id="q2" />

## Arguments become parameters {#arguments}

The type of an argument does not have to match the type of its parameter. Each argument is evaluated, its value is converted to the parameter's type exactly as an assignment would convert it, and the result initialises the parameter. The value in a `return` statement is converted to the function's return type in the same way. Both conversions happen silently, which makes them a frequent source of wrong answers.

```c title="convert.c"
#include <stdio.h>

int half(int n) {
    return n / 2;
}

double average(int a, int b) {
    return (a + b) / 2;
}

int main(void) {
    printf("half(7.9)      = %d\n", half(7.9));
    printf("average(3, 4)  = %.1f\n", average(3, 4));
    printf("(3 + 4) / 2.0  = %.1f\n", (3 + 4) / 2.0);
    return 0;
}
```

The program prints 3, 3.0 and 3.5. In `half(7.9)`, the `double` 7.9 is converted to the `int` parameter `n`, which drops the fraction and gives 7, and the integer division 7 / 2 gives 3. In `average(3, 4)`, `(a + b) / 2` divides two `int` values, so it is an integer division that gives 3. Only then does `return` convert 3 to the return type `double`, which gives 3.0. The return type cannot reach back into the expression; the last line shows that one `double` operand inside the division is what produces 3.5.

gcc compiles this program without a warning. clang warns that the conversion of 7.9 changes the value. The rules for converting between floating and integer types, including the undefined case where the value does not fit, are in [Conversions](/type-promotion-in-c#float-int-conversions).

**Question.** Using `convert.c`, what are `half(-7.9)` and `average(-3, 4)`?

> [!SOLUTION] Show solution
> 1. Converting a floating value to an integer type discards the fraction, which moves the value toward zero, so the parameter `n` starts as -7.
> 2. Integer division also truncates toward zero, as [Arithmetic and Assignment](/what-handles-operations-in-c#integer-division) explains:
>
>    $$
>    \begin{aligned}
>    -7 \div 2 &= -3.5\\
>    \operatorname{trunc}(-3.5) &= -3
>    \end{aligned}
>    $$
>
>    So `half(-7.9)` is -3.
> 3. In `average(-3, 4)` the sum is 1, and the integer division 1 / 2 gives 0. The `return` converts 0 to `double`, so the result is 0.0, although the true average is 0.5.

> [!DEEPER] Going deeper: arguments without a parameter type
> In `int printf(const char *format, ...);` the `...` stands for further arguments that have no parameter type. They receive only the default argument promotions, so nothing converts `3.0` to `int` in `printf("%d", 3.0)`: the call passes a `double` where `printf` expects an `int`, which is undefined behaviour.

An array argument is the one case that looks different: the array is converted to a pointer to its first element, and that pointer is what the function receives. [Arrays](/introduction-to-arrays#passing) explains the consequences.

<Quiz id="q3" />

## Return values and void functions {#return-values}

A `return` statement evaluates its expression, converts the value to the return type, and ends the call at once, even from inside a loop. A function may contain several `return` statements, which is often the clearest way to handle special cases first.

A function whose return type is `void` returns no value. It ends when control reaches its closing brace, or earlier at a plain `return;`. Its call is an expression of type `void`, so writing `int r = print_report();` for a `void` function is a compile-time error. In the other direction, a caller may ignore a returned value: `printf` returns the number of characters it wrote, and most programs never look at it. Writing `(void)printf(...)` documents that the value is ignored on purpose.

A function returns a single value. When a computation produces two results, such as a quotient and a remainder, the function can return a structure that holds both ([Structures](/you-need-structures#pass-and-return)) or store the results through addresses that the caller passes in ([Pointers](/an-introduction-to-pointers#out-parameters)). A function cannot return an array.

A non-void function must return a value on every path that the caller relies on. Consider this function:

```c id="sign-fn"
int sign(int x) {
    if (x > 0)
        return 1;
    if (x < 0)
        return -1;
}
```

For `x == 0`, control reaches the closing brace without a `return`. gcc's `-Wall` reports this with the warning "control reaches end of non-void function". The C standard makes it undefined behaviour only if the caller uses the value of such a call, but that is what callers of `sign` do. `main` is a special case: since C99, reaching the closing brace of `main` behaves like `return 0;`, which reports success to the operating system, as [Anatomy of a C Program](/structure-of-a-c-program#exit-status) describes.

**Question.** `int r = sign(0);` compiles with a warning. What value does `r` get, and how should `sign` be fixed?

> [!SOLUTION] Show solution
> 1. For $x = 0$ both tests are false: $0 > 0$ and $0 < 0$ are each false. Control reaches the closing brace without a `return`.
> 2. The caller uses the value, so the behaviour is undefined. The language gives `r` no particular value. In practice the caller reads whatever happens to be in the place where return values are delivered, and an optimising compiler may assume the path is never taken and remove it.
> 3. The mathematical sign of 0 is 0, so add `return 0;` as the last statement. Then every path returns:
>
>    $$
>    \operatorname{sign}(x) =
>    \begin{cases}
>    1 & x > 0\\
>    -1 & x < 0\\
>    0 & x = 0
>    \end{cases}
>    $$

> [!SEE] Practice in See
> - [Functions that hand back an answer](see:example/functions/return-values) follows each result from the `return` back into the caller.
> - [A function that forgets to return](see:example/bugs/missing-return) is the mistake in `sign` above, with one path that has no `return`.
> - [What a prototype converts for you](see:example/functions/prototype-conversions) shows an argument changing type as it becomes a parameter.

<Quiz id="q4" />

## Pass by value {#pass-by-value}

Because every parameter is a new variable initialised with a copy of its argument, a function can change its parameters without affecting anything in the caller. C passes every argument this way, by value.

```c title="byvalue.c"
#include <stdio.h>

void try_reset(int n) {
    n = 0;
    printf("inside:  n = %d\n", n);
}

void try_swap(int a, int b) {
    int temp = a;
    a = b;
    b = temp;
    printf("inside:  a = %d, b = %d\n", a, b);
}

int main(void) {
    int x = 5, y = 9;
    try_reset(x);
    printf("after:   x = %d\n", x);
    try_swap(x, y);
    printf("after:   x = %d, y = %d\n", x, y);
    return 0;
}
```

<SeeLink src="verify/see/byvalue.c" label="Step through this in See" />

The program prints `inside:  n = 0` and then `after:   x = 5`. `try_reset` set its own `n` to 0, and `main`'s `x` was never involved. The swap behaves the same way: inside, it prints `a = 9, b = 5`, and back in `main` it prints `x = 5, y = 9`.

![main's frame holds x = 5 and y = 9; try_swap's frame holds a = 9, b = 5, temp = 5, with dashed arrows showing the copies](figures/pass-by-value.svg)

*Figure 1. The call copies x into a and y into b; the swap changes only the copies.*

Pass by value has a useful side: a function may use its parameters as scratch variables. Euclid's algorithm from [the loops chapter](/loops-in-c#exercise-gcd), wrapped in a function `gcd(int a, int b)`, overwrites `a` and `b` as it runs, and the caller's variables keep their values.

When a function must change a caller's variable, the caller passes the variable's address. The address is itself a value, copied like any other, and following the copy leads back to the original variable. [A Gentle Tour of C](/a-very-gentle-introduction-to-c#pointers) showed a swap that works this way, and [Pointers](/an-introduction-to-pointers#pass-by-address) explains it in full. A structure argument is copied as a whole, like an `int`.

> [!SEE] Practice in See
> - [Arguments are copies](see:lesson/args-copies) shows the parameter changing in its own frame while the caller's variable stays put.
> - [Why swap(a, b) does not swap](see:example/functions/swap-by-value) is the failing swap, followed by the version that works.

<Quiz id="q5" />

## The call stack {#call-stack}

A function can be called from many places, so when it finishes, the program must know which caller to go back to. While a call is in progress, the function also needs its own parameters and local variables, separate from those of every other call in progress. The data structure that provides both is the **call stack**.

Calls nest. In `calls.c`, `main` calls `add_and_double`, which calls `multiply`; `multiply` finishes first, then `add_and_double`, then `main`. The call that started last always finishes first, which is the last-in, first-out order of a stack. Each call in progress owns one entry on the stack, its **stack frame** (also called an activation record). A call pushes a new frame on top, and a return pops it.

![Six snapshots of the call stack of calls.c, from main alone, to main, add_and_double and multiply, and back to empty](figures/call-stack-snapshots.svg)

*Figure 2. The call stack while calls.c runs; the top frame belongs to the running function.*

Follow Figure 2 step by step.

1. The program starts and `main` gets a frame holding `x = 3` and `y = 4`.
2. `main` calls `add_and_double(x, y)`. A frame for `add_and_double` is pushed, and its parameters start as copies, `a = 3` and `b = 4`. `main` waits in the middle of its statement `int result = ...`.
3. `add_and_double` computes `sum = 7` and calls `multiply(sum, 2)`. A third frame is pushed with `m = 7` and `n = 2`. The stack is now at its deepest.
4. `multiply` returns 14. Its frame is popped, so `m`, `n` and `product` no longer exist, and `add_and_double` continues where it stopped and stores 14 in `doubled`.
5. `add_and_double` returns 14, its frame is popped, and `main` stores 14 in `result` and prints it.
6. `main` returns 0 and its frame is popped.

See, the workbench from [See the C Workbench](/see-the-c-workbench), simulates a 32-bit machine, so its addresses are 4 bytes wide, but the frames stack and unstack in the same order. Stepping into each call shows the six stages above one at a time.

<SeeLink src="verify/see/calls.c" label="Step through this in See" />

`main` is not the first code that runs. The operating system starts the program in the C library's startup code, which prepares the arguments, calls `main`, and passes its return value to `exit` as the process's exit status. So `main`'s frame sits on top of the startup code's frames.

gdb's `backtrace` command, from [Debugging with gdb](/simple-debugging-with-gdb#backtrace), prints exactly this stack, newest frame first. Because every call gets its own frame, a function can even call itself, and each active call keeps its own copy of the parameters; [Recursion](/recursion-in-c#frames) builds on this.

<Quiz id="q6" />

### What a stack frame holds {#stack-frame}

The C standard describes when local variables come into existence and when they disappear, and it does not mention a stack. Real implementations use one because it fits those lifetimes exactly. The details below are those of gcc on x86-64 Linux without optimisation; other compilers and processors differ in layout, but the parts are the same.

On x86-64 and on 64-bit ARM, the stack grows toward lower addresses: a new frame is placed below its caller's frame. Two registers track the stack. The stack pointer `rsp` holds the lowest address of the stack in use (a function that calls nothing may also use a small area just below it, the red zone described below), and the frame pointer `rbp` holds a fixed reference point inside the current frame. A frame contains

- the **return address**, the place in the caller's code where execution continues after the call;
- the **saved frame pointer**, the caller's `rbp`, so that it can be restored on return;
- the function's **local variables**, and, in an unoptimised build, copies of its parameters;
- saved copies of any registers the function must preserve for its caller, and space for arguments to calls it makes, when those arguments do not fit in registers.

In the friendly addresses of Figure 3, the stack starts at 1024 and every frame occupies the bytes just below its caller's. Each local sits at a fixed distance from `rbp`: in `multiply`, `rbp` is 928, `product` is at $928 - 4 = 924$, `m` at $928 - 20 = 908$ and `n` at $928 - 24 = 904$. The distances are the ones gcc really chose for `calls.c`.

![A column of memory from 1016 down to 904 divided into main's frame, add_and_double's frame and multiply's frame, each starting with a return address and a saved rbp](figures/frame-layout.svg)

*Figure 3. The three frames while multiply runs, with friendly addresses.*

**Question.** When `main` executes the call to `add_and_double`, `rsp` holds 992. The call stores an 8-byte return address, `add_and_double` stores the 8-byte `rbp`, copies `rsp` into `rbp`, and subtracts 32 from `rsp` to make room for its variables. Where do the return address and the saved `rbp` go, what are `rbp` and `rsp` afterwards, and how big is the frame?

> [!SOLUTION] Show solution
> 1. Each push first lowers `rsp` by 8 and then stores at the new `rsp`. The call stores the return address at
>
>    $$
>    992 - 8 = 984
>    $$
>
> 2. The push of `rbp` stores the caller's `rbp`, 1008, at
>
>    $$
>    984 - 8 = 976
>    $$
>
>    and copying `rsp` into `rbp` makes `rbp` 976.
> 3. Subtracting 32 reserves the space for `sum`, `doubled`, `a` and `b`:
>
>    $$
>    976 - 32 = 944
>    $$
>
> 4. The frame runs from 992 down to 944, so it occupies
>
>    $$
>    992 - 944 = 48 \text{ bytes}
>    $$
>
>    which is the 8-byte return address, the 8-byte saved `rbp` and the 32 bytes of locals. The variables sit at `rbp - 8` for `sum` (968), `rbp - 4` for `doubled` (972), `rbp - 20` for `a` (956) and `rbp - 24` for `b` (952), as in Figure 3. Both 992 and 944 are multiples of 16, because the x86-64 rules require `rsp` to be a multiple of 16 at every call.

### The return address {#return-address}

The processor finds its way back through the return address. On x86-64 the `call` instruction pushes the address of the instruction that follows it and then jumps to the function. The `ret` instruction at the end of the function pops that address and jumps to it. A complete call from `add_and_double` to `multiply` happens in this order:

1. The caller evaluates the arguments and places them where the convention says, here the registers `edi` (7) and `esi` (2).
2. `call multiply` pushes the return address and jumps to `multiply`.
3. `multiply`'s prologue pushes the caller's `rbp` and copies `rsp` into `rbp`. A function that calls others then lowers `rsp` to reserve space for its variables.
4. The body runs and leaves the result, 14, in `eax`.
5. The epilogue restores `rsp` and `rbp`, and `ret` pops the return address and jumps back.
6. The caller continues with the instruction after the call, which takes the result from `eax`.

So the return address is the last thing the caller side writes, and it sits above the callee's saved `rbp` and locals.

![Four snapshots of the slots at 944, 936 and 928: before the call, after call stores the return address at 936, after push rbp stores 976 at 928, and after ret with rsp back at 944](figures/call-sequence.svg)

*Figure 4. One call and return; nothing is erased, rsp simply moves back up.*

Popping a frame does not clear its memory: after `ret`, the old return address and saved `rbp` stay in their slots below `rsp` until the next call overwrites them.

> [!REALRUN] On a real machine
> gdb stopped at a breakpoint in `multiply` in `calls.c`, built with gcc without optimisation on x86-64 Linux. The two `up` commands move to the callers' frames and `frame 0` comes back. The lines those three commands print, some lines of `info frame`, and the location line that `finish` prints before the returned value are left out.
>
> ```text
> Breakpoint 1, multiply (m=7, n=2) at calls.c:21
> 21	    int product = m * n;
> (gdb) bt
> #0  multiply (m=7, n=2) at calls.c:21
> #1  0x00005f0021cf71c1 in add_and_double (a=3, b=4) at calls.c:16
> #2  0x00005f0021cf7172 in main () at calls.c:9
> (gdb) info frame
> Stack level 0, frame at 0x7ffe70265b70:
>  rip = 0x5f0021cf71d7 in multiply (calls.c:21); saved rip = 0x5f0021cf71c1
>  called by frame at 0x7ffe70265ba0
>  ...
>  Saved registers:
>   rbp at 0x7ffe70265b60, rip at 0x7ffe70265b68
> (gdb) print &product
> $1 = (int *) 0x7ffe70265b5c
> (gdb) up
> (gdb) print &sum
> $4 = (int *) 0x7ffe70265b88
> (gdb) up
> (gdb) print &x
> $6 = (int *) 0x7ffe70265ba4
> (gdb) frame 0
> (gdb) x/i *(void **)($rbp + 8)
>    0x5f0021cf71c1 <add_and_double+44>:	mov    %eax,-0x4(%rbp)
> (gdb) finish
> Value returned is $8 = 14
> ```
>
> The "saved rip" (gdb's name for the return address) is `0x...71c1`, the address that frame #1 shows, and `x/i` decodes the instruction there: the `mov` right after the call, which stores the result into `doubled`. The return address is stored at `0x...b68`, 8 bytes above the saved `rbp`.
>
> Subtracting `0x7ffe70265bc0` and adding 1024 turns each address into the friendly number of Figure 3: $\texttt{0xb5c} - \texttt{0xbc0} = -100$, and $1024 - 100 = 924$, the address of `product`. In the same way the frame starts at 944, the return address is at 936, `sum` at 968 and `x` at 996.

Because the return address lies in the same memory as the local variables, a program that writes past the end of a local array can overwrite it, and the `ret` then jumps wherever the overwritten bytes point. This is the classic stack-smashing attack, and [Defensive C](/secure-coding-in-c#buffer-overflow) covers the protections against it.

> [!SEE] Practice in See
> - [A call creates a frame](see:lesson/call-frame) steps into a function and shows its frame appear below `main`.
> - [Inside a stack frame](see:lesson/frame-layout) puts the arguments, the return address and the saved frame pointer in their places.
> - [Watching frames stack up](see:example/functions/call-chain) keeps four frames alive at once.
> - [Anatomy of a stack frame](see:example/memory/frame-anatomy) prints the addresses of parameters and locals, which you can compare with Figure 3.

## Calling conventions {#calling-convention}

The caller and the callee are often compiled separately, at different times and sometimes by different compilers; `printf` was compiled long before your program. They can cooperate only if both follow the same rules. A **calling convention**, part of each platform's application binary interface (ABI), fixes those rules: where the arguments go, where the return value comes back, which registers a function must restore before it returns, how the stack must be aligned, and who removes arguments that were placed on the stack.

| Convention | First integer arguments | Return value | Return address |
|---|---|---|---|
| x86-64 System V (Linux, macOS) | `rdi`, `rsi`, `rdx`, `rcx`, `r8`, `r9` | `rax` | pushed by `call` |
| x86-64 Windows | `rcx`, `rdx`, `r8`, `r9` | `rax` | pushed by `call` |
| 64-bit ARM | `x0` to `x7` | `x0` | register `x30` |
| 32-bit x86 cdecl | all on the stack | `eax` | pushed by `call` |

An `int` argument travels in the lower 32 bits of its register, which is why `calls.c` uses `edi` and `esi`, the lower halves of `rdi` and `rsi`. Floating-point arguments use separate registers (`xmm0` to `xmm7` on System V). Arguments beyond the register supply go on the stack, the last one pushed first. Windows also makes every caller reserve 32 bytes of "shadow space" on the stack for the callee. On 64-bit ARM, the call instruction `bl` puts the return address in the link register `x30`, and a function stores it in its frame only if it calls other functions. In 32-bit cdecl every argument is pushed, from right to left, and the caller removes them after the call.

> [!REALRUN] On a real machine
> gcc on x86-64 Linux, compiling with `-S` to see the assembly (the `-S` stage is covered in [Compile Time vs Run Time](/compile-time-versus-run-time#compile)), without optimisation and in Intel syntax. The first listing is `add_and_double` from `calls.c`. The second is a function `caller` whose only statement is `return sum8(1, 2, 3, 4, 5, 6, 7, 8);`, a call to a function with eight `long` parameters.
>
> ```text
> add_and_double:
> 	endbr64
> 	push	rbp
> 	mov	rbp, rsp
> 	sub	rsp, 32
> 	mov	DWORD PTR -20[rbp], edi
> 	mov	DWORD PTR -24[rbp], esi
> 	mov	edx, DWORD PTR -20[rbp]
> 	mov	eax, DWORD PTR -24[rbp]
> 	add	eax, edx
> 	mov	DWORD PTR -8[rbp], eax
> 	mov	eax, DWORD PTR -8[rbp]
> 	mov	esi, 2
> 	mov	edi, eax
> 	call	multiply
> 	mov	DWORD PTR -4[rbp], eax
> 	mov	eax, DWORD PTR -4[rbp]
> 	leave
> 	ret
> ```
>
> ```text
> caller:
> 	endbr64
> 	push	rbp
> 	mov	rbp, rsp
> 	push	8
> 	push	7
> 	mov	r9d, 6
> 	mov	r8d, 5
> 	mov	ecx, 4
> 	mov	edx, 3
> 	mov	esi, 2
> 	mov	edi, 1
> 	call	sum8@PLT
> 	add	rsp, 16
> 	leave
> 	ret
> ```
>
> In `add_and_double`, the prologue is `push rbp`, `mov rbp, rsp`, `sub rsp, 32`. The parameters arrive in `edi` and `esi` and are stored at `rbp - 20` and `rbp - 24`, the slots of `a` and `b` in Figure 3. The arguments for `multiply` go into `edi` and `esi` before `call`, and the result comes back in `eax`. `leave` restores `rsp` and `rbp`. (`endbr64` marks a valid jump target for a processor security feature.) In `caller`, six arguments go into registers and the last two are pushed, 8 first and then 7, before `call` pushes the return address; `add rsp, 16` removes them afterwards.

**Interview question.** In a 32-bit cdecl call `f(1, 2)`, `esp` (the 32-bit stack pointer) holds 1000 before the call. In what order are the arguments and the return address pushed, where does each one land, and where does `f` find its parameters after its prologue `push ebp; mov ebp, esp`?

> [!SOLUTION] Show solution
> 1. The arguments are pushed from right to left, and each push lowers `esp` by 4, so 2 goes first and 1 second:
>
>    $$
>    \begin{aligned}
>    \texttt{push 2}&: 2 \text{ at } 996\\
>    \texttt{push 1}&: 1 \text{ at } 992
>    \end{aligned}
>    $$
>
> 2. Only then does `call f` push the 4-byte return address, at $992 - 4 = 988$, and jump.
> 3. The prologue pushes the caller's `ebp` at $988 - 4 = 984$ and sets `ebp` to 984. Measured from `ebp`, the return address, the first argument and the second argument are at
>
>    $$
>    \begin{aligned}
>    \texttt{ebp} + 4 &= 988\\
>    \texttt{ebp} + 8 &= 992\\
>    \texttt{ebp} + 12 &= 996
>    \end{aligned}
>    $$
>
> 4. After `ret`, `esp` is 992 and the caller removes the arguments with `add esp, 8`, which brings `esp` back to 1000. Pushing from right to left puts the first argument at a fixed place, `ebp + 8`, however many arguments follow it, which is what lets variadic functions such as `printf` find their format string.

> [!DEEPER] Going deeper: registers, the red zone and optimisation
> - **Caller-saved and callee-saved registers.** On x86-64 System V, a function may freely overwrite `rax`, `rcx`, `rdx`, `rsi`, `rdi` and `r8` to `r11`, so a caller that needs their values after a call must save them first. The registers `rbx`, `rbp`, `r12` to `r15` and `rsp` must hold the same values after a call as before, so a function that uses them saves and restores them itself.
> - **The red zone.** In Figure 3, `multiply` stores `product`, `m` and `n` below `rsp` (928) without ever lowering it. System V guarantees that the 128 bytes below `rsp` are not disturbed by signal handlers, so a function that calls nothing (a leaf function) may use them without moving `rsp`. Windows has no red zone.
> - **Optimisation removes frames.** With `-O2`, gcc turns `add_and_double` into two instructions that add `edi` and `esi` and double the sum, with no frame at all, and `main` prints the constant 14 without calling either function, because it can compute the result at compile time. This is why gdb shows `<optimized out>` for some variables in optimised builds ([Debugging with gdb](/simple-debugging-with-gdb#compile-with-debug-info)), and why stepping through code is easiest without optimisation.

<Quiz id="q7" />

## The order in which arguments are evaluated {#argument-order}

All arguments are evaluated before the function's body starts, but C does not say in which order. In the program below, the two arguments of `sub` each call `show`, which prints a line.

```c title="order.c"
#include <stdio.h>

int show(int v) {
    printf("evaluating %d\n", v);
    return v;
}

int sub(int a, int b) {
    return a - b;
}

int main(void) {
    int r = sub(show(10), show(3));
    printf("r = %d\n", r);
    return 0;
}
```

<SeeLink src="verify/see/order.c" label="Step through this in See" />

Built with gcc on x86-64, the program prints `evaluating 3` before `evaluating 10`; built with clang, it prints them the other way round. Both are correct, because the order is unspecified: each compiler may choose, and the choice may change with the optimisation level or from one call to the next. The result `r = 7` is the same either way, because each value still goes to its own parameter, $10 - 3 = 7$.

The commas in a call separate arguments; they are not the comma operator, which would impose a left-to-right order. When two arguments modify the same variable, as in `sub(i++, i++)`, or one modifies a variable that another reads, as in `sub(i, i++)`, the behaviour is undefined, as [Who Wins?](/who-wins#unsequenced-ub) explains for expressions in general. If the order matters, evaluate the arguments into variables first and pass the variables.

<Quiz id="q8" />

## Local variables live only during the call {#local-lifetime}

A variable declared inside a function without `static`, including a parameter, has **automatic storage duration**: it comes into existence when execution enters its block, and its lifetime ends when the block is left. Each call creates fresh variables, so a function cannot use an ordinary local to remember anything from one call to the next.

```c title="lifetime.c"
#include <stdio.h>

int next_ticket(void) {
    int count = 0;
    count = count + 1;
    return count;
}

int main(void) {
    for (int i = 0; i < 3; i++)
        printf("ticket %d\n", next_ticket());
    return 0;
}
```

<SeeLink src="verify/see/lifetime.c" label="Step through this in See" />

The program prints `ticket 1` three times. Every call gets a new frame, a new `count` initialised to 0, and the 1 it computes disappears with the frame. To keep a value between calls, the function can declare `count` as a `static` local, which lives for the whole program and is initialised only once. [Scope, Lifetime, and Where Variables Live](/you-cannot-get-it-everywhere-scopes#static-locals) covers `static` locals, scope and the full memory layout of a process.

Three consequences of automatic lifetime come up often.

- **A local without an initialiser has an indeterminate value.** Reading it before assigning to it is undefined behaviour. In practice you usually see whatever an earlier frame left in its slot, such as the old data in Figure 4, but an optimising compiler may do stranger things. Initialise locals when you declare them.
- **A function must not return the address of one of its locals.** The variable's lifetime ends at the return, so the address refers to a slot that the next call will reuse, and using it is undefined behaviour. gcc and clang both warn about `return &local;`, and recent gcc versions make the function return a null pointer instead. [const, void and invalid pointers](/const-void-and-invalid-pointers#dangling-pointers) explains such dangling pointers.
- **The stack is limited.** On Linux the main thread's stack is usually 8 MiB. A very large local array, or a chain of calls that never ends, uses it up, and the program is stopped with a segmentation fault. [Recursion](/recursion-in-c#stack-overflow) shows this with a function that calls itself too deeply.

**Question.** A chain of nested calls is 100,000 deep, and each frame is the 48 bytes of `add_and_double`'s frame. How much stack does the chain use, and does it fit in 8 MiB?

> [!SOLUTION] Show solution
> 1. Each active call holds one frame, so the chain needs this many bytes:
>
>    $$
>    \begin{aligned}
>    &100{,}000 \times 48\\
>    &= 4{,}800{,}000
>    \end{aligned}
>    $$
>
> 2. The limit in bytes is
>
>    $$
>    \begin{aligned}
>    &8 \times 1024 \times 1024\\
>    &= 8{,}388{,}608
>    \end{aligned}
>    $$
>
> 3. Since $4{,}800{,}000 < 8{,}388{,}608$, the chain fits, using about 57% of the stack. At 200,000 calls it would need 9,600,000 bytes and overflow. A single local `int` array of 2,500,000 elements, $2{,}500{,}000 \times 4 = 10{,}000{,}000$ bytes, would overflow the stack on its own.

## Practice problems {#practice}

Each problem asks for one function and a short `main` that tests it; the complete program follows the problems. Exercises on arrays and strings appear in [Arrays](/introduction-to-arrays#practice) and [The String and Character Libraries](/string-functions-and-text-processing#practice).

**Problem 1: area of a circle.** Write `double circle_area(double r)`. What does it return for $r = 2$, and why is `double` a better choice than `float` here?

> [!SOLUTION] Show solution
> 1. The area is $\pi r^2$. Store $\pi$ in a `const double` with enough digits, because the standard C library does not guarantee a constant for it ([M_PI is not standard C](/what-handles-operations-in-c#m-pi)).
> 2. For $r = 2$:
>
>    $$
>    \pi \times 2^2 \approx 12.5664
>    $$
>
> 3. A `float` keeps only about 7 significant decimal digits and a `double` about 15 to 16, and for a single calculation like this one `double` costs about the same, so it is the usual choice.

**Problem 2: factorial.** Write a factorial function. With a 32-bit `int` result, what is the largest $n$ that works, and what return type extends the range?

> [!SOLUTION] Show solution
> 1. Multiply an accumulator that starts at 1 by every integer from 2 to $n$. This also gives $0! = 1! = 1$.
> 2. The largest 32-bit `int` is 2,147,483,647. Compare:
>
>    $$
>    \begin{aligned}
>    12! &= 479{,}001{,}600\\
>    13! &= 6{,}227{,}020{,}800
>    \end{aligned}
>    $$
>
>    $12!$ fits and $13!$ does not, so an `int` version works only up to $n = 12$. For $n = 13$ the multiplication overflows, which is undefined behaviour for a signed type. A typical build quietly prints a wrong number.
> 3. With `unsigned long long`, which has at least 64 bits, the limit is $2^{64} - 1 \approx 1.8 \times 10^{19}$. $20! = 2{,}432{,}902{,}008{,}176{,}640{,}000$ fits, and $21! \approx 5.1 \times 10^{19}$ does not. Unsigned arithmetic wraps around instead of being undefined, but the result for 21 is still wrong, so the function should document or check the limit $n \le 20$.

**Problem 3: power with a negative exponent.** Write `double power(double base, int exp)` using a loop. A loop `for (int i = 0; i < exp; i++)` alone returns 1 for every negative exponent. Make `power(2, -3)` correct.

> [!SOLUTION] Show solution
> 1. Compute $b^{|e|}$ with the loop, multiplying `result` by `base` $|e|$ times.
> 2. For a negative exponent, take the reciprocal:
>
>    $$
>    2^{-3} = \frac{1}{2^3} = \frac{1}{8} = 0.125
>    $$
>
> 3. Two edge cases remain. `power(0, -1)` divides 1.0 by 0.0, which gives infinity in IEEE floating-point arithmetic, and negating the `int` minimum, $-2^{31}$, overflows. Recursion gives a much faster version that needs only about $\log_2 |e|$ multiplications; [Recursion](/recursion-in-c#fast-power) develops it.

**Problem 4: the $n$-th Fibonacci number.** Write `long long fib(int n)` with $F_0 = 0$, $F_1 = 1$ and $F_n = F_{n-1} + F_{n-2}$, using a loop. What is the largest $n$ for which the result fits in a 64-bit `long long`?

> [!SOLUTION] Show solution
> 1. Return 0 for $n = 0$. Otherwise keep two consecutive terms in `a` and `b`, starting with $F_0 = 0$ and $F_1 = 1$. Each step replaces them with `b` and `a + b`, using a temporary, and after $n - 1$ steps `b` holds $F_n$.
> 2. Tracing the first terms gives 0, 1, 1, 2, 3, 5, 8, 13, 21, 34, 55 for $n = 0$ to 10.
> 3. The largest 64-bit signed value is about $9.22 \times 10^{18}$. $F_{92} \approx 7.54 \times 10^{18}$ fits and $F_{93} \approx 1.22 \times 10^{19}$ does not, so $n = 92$ is the limit. With a 32-bit `int`, the limit is $n = 46$, because $F_{47} = 2{,}971{,}215{,}073$.
> 4. Stopping after $n - 1$ steps matters. A loop that runs $n$ steps and returns `a` gives the same results, but its last step computes $F_{n+1}$, so for $n = 92$ it overflows (undefined behaviour) while computing a value it never returns. The recursive version that follows the definition directly takes exponential time, as [Recursion](/recursion-in-c#tree-recursion) shows.

**Problem 5: least common multiple.** Using a function `gcd(a, b)` that implements Euclid's algorithm, write `int lcm(int a, int b)` for positive `a` and `b`. Why is `a / gcd(a, b) * b` better than `a * b / gcd(a, b)`?

> [!SOLUTION] Show solution
> 1. For positive integers, $\gcd(a, b) \cdot \operatorname{lcm}(a, b) = a \cdot b$. For 84 and 36, the gcd is 12, so
>
>    $$
>    \begin{aligned}
>    \operatorname{lcm} &= 84 \div 12 \times 36\\
>    &= 7 \times 36\\
>    &= 252
>    \end{aligned}
>    $$
>
> 2. The division is exact, because the gcd divides `a`, so dividing first loses nothing.
> 3. Dividing first keeps the intermediate value small. For 50,000 and 60,000, $a \cdot b = 3 \times 10^9$ exceeds the largest 32-bit `int`, while $50{,}000 \div 10{,}000 \times 60{,}000 = 300{,}000$ never does.
> 4. `lcm` calls `gcd`, so for a moment three frames are active: `main`, `lcm` and `gcd`. `gcd` overwrites its parameters while it runs, and `lcm`'s `a` and `b` are unaffected, because `gcd` received copies.

<details><summary>Full program</summary>

```c title="practice.c"
#include <stdio.h>

double circle_area(double r) {
    const double pi = 3.14159265358979323846;
    return pi * r * r;
}

unsigned long long factorial(unsigned n) {
    unsigned long long f = 1;
    for (unsigned i = 2; i <= n; i++)
        f *= i;
    return f;
}

double power(double base, int exp) {
    double result = 1.0;
    int n = exp < 0 ? -exp : exp;
    for (int i = 0; i < n; i++)
        result *= base;
    return exp < 0 ? 1.0 / result : result;
}

long long fib(int n) {
    if (n == 0)
        return 0;
    long long a = 0, b = 1;
    for (int i = 1; i < n; i++) {
        long long next = a + b;
        a = b;
        b = next;
    }
    return b;
}

int gcd(int a, int b) {
    while (b != 0) {
        int r = a % b;
        a = b;
        b = r;
    }
    return a;
}

int lcm(int a, int b) {
    return a / gcd(a, b) * b;
}

int main(void) {
    printf("circle_area(2.0) = %.4f\n", circle_area(2.0));
    printf("factorial(12) = %llu\n", factorial(12));
    printf("factorial(13) = %llu\n", factorial(13));
    printf("factorial(20) = %llu\n", factorial(20));
    printf("factorial(21) = %llu\n", factorial(21));
    printf("power(2, 10) = %g, power(2, -3) = %g, power(0, -1) = %g\n",
           power(2, 10), power(2, -3), power(0, -1));
    printf("fib(0..10):");
    for (int i = 0; i <= 10; i++)
        printf(" %lld", fib(i));
    printf("\nfib(50) = %lld, fib(92) = %lld\n", fib(50), fib(92));
    printf("lcm(84, 36) = %d, lcm(4, 6) = %d\n", lcm(84, 36), lcm(4, 6));
    printf("lcm(50000, 60000) = %d\n", lcm(50000, 60000));
    return 0;
}
```

</details>

The program's output agrees with the solutions; `factorial(21)` prints a wrapped-around value and `power(0, -1)` prints `inf`.

A function that calls itself uses exactly the machinery of this chapter, with one frame for every call still in progress. [Recursion](/recursion-in-c#frames) follows such calls frame by frame, down to the base case and back.
