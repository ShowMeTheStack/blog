---
title: "A Gentle Tour of C"
slug: "a-very-gentle-introduction-to-c"
date: "2023-12-25T23:51:56.348Z"
updated: "2026-12-13"
description: "A quick tour of C in eight short programs: main, variables and types, arithmetic, scanf and if, loops and arrays, strings, structures, functions, and a swap through pointers. Each section states the rules that matter and points to the chapter that covers the topic in full."
tags: [c-programming, getting-started, printf, scanf, arrays, strings, structures, functions, pointers]
series: "c-programming"
series_order: 3
teaches: [hello-world-anatomy, variables-intro, printf-scanf-intro, arithmetic-intro, if-else-intro, loops-intro, arrays-intro, structs-intro, strings-intro, functions-intro, pointers-intro, swap-by-pointer]
mentions: [preprocessor, exit-status, main-signatures, empty-parens-vs-void, indeterminate-value, integer-division-truncation, remainder-sign-rule, signed-overflow-ub, float-vs-double-choice, scanf-return-value, assignment-in-condition-bug, ternary-operator, short-circuit-evaluation, out-of-bounds-ub, address-sanitizer, zero-fill-initialization, multidimensional-arrays, null-terminated-string, buffer-overflow, string-literal-readonly, strcmp, typedef, designated-initializers, struct-assignment-copy, struct-padding, function-prototype, pass-by-value, address-of-operator, dereference-operator, percent-p-void-pointer]
prerequisites: [your-first-steps-into-c-programming, c-development-environment]
merged_from: [a-very-gentle-introduction-to-c]
---

This chapter is a quick tour of the C language. Each section takes one idea, shows it in a short complete program, and states the rules you need to use it correctly from the start. Every idea returns later in the series in a chapter of its own, and each section names that chapter.

You should already be able to compile and run a program from the terminal, as shown in [Your First Steps](/your-first-steps-into-c-programming), with the tools from [Building Your C Workbench](/c-development-environment) installed. [Seeing C Run](/see-the-c-workbench#first-program) showed how to watch a program in See, and the "Step through this in See" links below open these programs there. The programs grow from one line of output to a small record of student scores held in arrays, strings and structures.

## Hello, World, line by line {#hello-world}

Every C program you write has the shape of this one, so it is worth knowing what each line does.

```c title="hello.c"
#include <stdio.h>

/* A first program: print one line of text. */
int main(void) {
    printf("Hello, World!\n");   // \n ends the line
    return 0;
}
```

Compile it with `gcc -Wall -Wextra hello.c -o hello` and run it with `./hello`, as in [the first chapter](/your-first-steps-into-c-programming#compile-and-run); it prints `Hello, World!` and a line break. `-Wall -Wextra` turn on the warnings that catch the most common mistakes. This series also adds `-std=c17`, the C standard that [Seeing C Run](/see-the-c-workbench#c89-vs-c17) compares with See's C89, so `gcc -std=c17 -Wall -Wextra` is the command for every program.

1. `#include <stdio.h>` is a preprocessor directive. Before compilation, the preprocessor replaces this line with the contents of the header `stdio.h`, which declares `printf` and the other input and output functions. The header holds declarations only; the code of `printf` lives in the C library, which gcc links in automatically.
2. `/* ... */` and `// ...` are comments, which the compiler discards. A `/* */` comment may span lines and ends at the first `*/`, so it cannot be nested; a `//` comment runs to the end of its line.
3. `int main(void)` defines the function `main`, where execution starts. `int` is the type of value it returns, and `void` in the parentheses says it takes no parameters. The braces enclose its body, and each statement ends with a semicolon.
4. `printf("Hello, World!\n");` calls `printf` with a string literal. Inside the quotes, the escape sequence `\n` stands for one newline character.
5. `return 0;` ends `main` and gives 0 to the operating system as the program's exit status. By convention 0 means success and any other value means failure, and `echo $?` shows it, as in [the first chapter](/your-first-steps-into-c-programming#exit-status).

> [!DEEPER] Going deeper: the rules for main
> - On an ordinary operating system `main` must return `int`; `void main` from old textbooks is not standard C. [Anatomy of a C Program](/structure-of-a-c-program#main) lists the standard forms of `main`, including the one that receives the command-line words.
> - If `main` reaches its closing brace without a `return`, it returns 0. This rule applies to `main` only; any other function declared to return a value must return one.
> - `int main()` also compiles, but in C17 empty parentheses do not tell the compiler that a function takes no parameters, so the compiler need not check calls to it: gcc with `-std=c17` accepts extra arguments without a word, while clang warns. Write `(void)`, as this series does; [Functions and the Call Stack](/how-do-functions-work-in-c#empty-parens) shows the difference.

<Quiz id="q1" />

## Variables and types {#variables}

A program needs places to keep the values it works with. A variable is a named piece of memory with a type. The type decides how many bytes the variable occupies, how those bytes are read as a value, and which operations make sense on it.

![int total at address 1000 takes 4 bytes, double price at 1008 takes 8 bytes, char grade at 1016 takes 1 byte](figures/variables-in-memory.svg)

*Figure 1. Three variables in memory; the address of each is the number of its first byte.*

Figure 1 uses friendly addresses; real ones are much larger, and the compiler decides where each variable goes. The declaration `int total = 17;` reserves 4 bytes, names them `total`, and stores 17 there. A declaration such as `int count;` creates a variable, an initialisation such as `= 17` gives it a value as it is created, and an assignment such as `count = 5;` stores a new value later.

A variable declared inside a function without an initialiser holds an indeterminate value, whatever bits happened to be in those bytes. Reading it before storing something is a bug, which gcc reports under `-Wall` when it can see it. Give every variable a value when you declare it, or soon after.

C has four basic types that you will use from the first week.

| Type | Holds | Typical size | `printf` conversion |
|---|---|---|---|
| `char` | one character, stored as a small integer | 1 byte | `%c`, or `%d` for its code |
| `int` | a whole number | 4 bytes | `%d` |
| `float` | a real number, about 7 significant digits | 4 bytes | `%f` |
| `double` | a real number, about 16 significant digits | 8 bytes | `%f` |

The size of `char` is 1 by definition. The other sizes are those of current desktop and server machines; the C standard only guarantees minimum ranges, such as −32767 to 32767 for `int`, as the full table in [Data Types](/types-in-c#integer-types) shows. The operator `sizeof` gives a size in bytes, printed with `%zu`.

> [!NOTE]
> C sorts its types into basic types (`char`, `int` with its `short`, `long` and `unsigned` relatives, `float`, `double`, and `_Bool`) and derived types built from other types: arrays, structures, pointers and functions. C has no string type. A string is a convention, a `char` array that ends with a zero byte, as the [strings section](#strings) shows. The keyword `void` means "no value": a function declared `void` returns nothing, and `(void)` lists no parameters. You cannot declare a variable of type `void`.

Use `double` for real numbers unless you have a reason to save space. Ten divided by three, printed with 17 digits, shows 3.3333332538604736 when stored in a `float` and 3.3333333333333335 when stored in a `double`. [Floating-Point Numbers](/know-your-floats-better#choosing) explains where these digits come from.

### Arithmetic {#arithmetic}

The next program applies the arithmetic operators `+`, `-`, `*`, `/` and `%`.

```c title="arith.c"
#include <stdio.h>

int main(void) {
    int total = 17;      /* declared and initialised */
    int count;           /* declared only */
    count = 5;           /* given a value later */
    char grade = 'B';
    double price = 2.5;

    printf("%d %d %d\n", total + count, total - count, total * count);
    printf("17 / 5 = %d, 17 %% 5 = %d\n", total / count, total % count);
    printf("-17 / 5 = %d, -17 %% 5 = %d\n", -total / count, -total % count);
    printf("as double: %f\n", (double)total / count);
    printf("grade %c has code %d, price %.2f\n", grade, grade, price);
    printf("sizes: %zu %zu %zu\n", sizeof(int), sizeof(double), sizeof(char));
    return 0;
}
```

| Line of output | Why |
|---|---|
| `22 12 85` | sum, difference and product |
| `17 / 5 = 3, 17 % 5 = 2` | integer division drops the fraction |
| `-17 / 5 = -3, -17 % 5 = -2` | the quotient is truncated toward zero |
| `as double: 3.400000` | one operand converted to `double` first |
| `grade B has code 66, price 2.50` | a `char` is a small integer |
| `sizes: 4 8 1` | `sizeof` in bytes |

Several rules show up here at once.

- **Integer division truncates toward zero.** When both operands of `/` are integers, the fraction is dropped: 17 / 5 is 3, and −17 / 5 is −3.
- **The remainder follows from the quotient.** The operator `%` works on integers only, and C defines it so that quotient and remainder rebuild the dividend whenever the quotient is representable:

  $$
  (a / b) \cdot b + a \,\%\, b = a
  $$

  With $a = -17$ and $b = 5$ the quotient is −3, so the remainder must be $-17 - 5 \cdot (-3) = -2$. The remainder takes the sign of the dividend ([Arithmetic and Assignment](/what-handles-operations-in-c#remainder) derives the rule).
- **A cast converts a value.** `(double)total` turns 17 into 17.0 before the division, so the division is done in `double` and gives 3.4. Writing `(double)(total / count)` would give 3.0, because the integer division has already happened.
- **A `char` is a number.** Printed with `%c`, `grade` shows B; printed with `%d`, it shows 66, its code in ASCII. In a format string, `%%` prints a percent sign and `%.2f` prints two decimal places.

**Question.** A program computes the average of two scores with `int a = 7, b = 8;` and `double avg = (a + b) / 2;`. What is stored in `avg`, and how do you fix the line?

> [!SOLUTION] Show solution
> 1. The parentheses are evaluated first. Both operands of `+` are `int`, so $a + b = 15$, an `int`.
> 2. Both operands of `/` are `int`, so the division is integer division and drops the fraction:
>
>    $$
>    15 / 2 = 7
>    $$
>
> 3. Only then is the `int` 7 converted to `double` to initialise `avg`, so `avg` holds 7.0. The type of the variable on the left does not change how the right side is computed.
> 4. Make one operand a `double`, for example `(a + b) / 2.0`. Then the other operand is converted too, the division is done in `double`, and `avg` holds 7.5.

> [!DEEPER] Going deeper: arithmetic that has no defined result
> - Integer division by zero, and `%` by zero, are undefined behaviour: the C standard places no requirement at all on what the program does. On x86 machines a division by zero computed at run time usually stops the program with an arithmetic exception, but the compiler may also assume it never happens.
> - An `int` has a largest value, 2147483647 when it is 4 bytes. Signed integer overflow, such as adding 1 to that value, is undefined behaviour as well. Unsigned integers instead wrap around modulo a power of two. [Conversions](/type-promotion-in-c#overflow) covers both.
> - The smallest 4-byte `int` divided by −1 would be 2147483648, which does not fit, so that division is undefined too.
> - Before C99 the direction of rounding for negative quotients was left to the compiler. Since C99 it is always toward zero, which is why −17 / 5 is −3 everywhere today. [Arithmetic and Assignment](/what-handles-operations-in-c) treats `/`, `%` and the `<math.h>` functions in full, and [Data Types](/types-in-c#integer-types) lists every type and its range.

<Quiz id="q2" />

## Reading input and making decisions {#input-and-if}

A program becomes useful when it reacts to its input. The next program reads a score, checks that it really got one, and prints a grade.

```c title="grade.c"
#include <stdio.h>

int main(void) {
    int score;
    printf("Enter a score (0-100): ");
    if (scanf("%d", &score) != 1) {
        printf("That was not a whole number.\n");
        return 1;
    }
    if (score < 0 || score > 100) {
        printf("%d is out of range.\n", score);
        return 1;
    }
    if (score >= 90) {
        printf("Grade A\n");
    } else if (score >= 75) {
        printf("Grade B\n");
    } else {
        printf("Grade C\n");
    }
    printf("%s\n", score >= 40 ? "pass" : "fail");
    printf("score >= 40 has the value %d\n", score >= 40);
    return 0;
}
```

| Input | Printed after the prompt | Exit status |
|---|---|---|
| `82` | `Grade B`, `pass`, `score >= 40 has the value 1` | 0 |
| `90` | `Grade A`, `pass`, `score >= 40 has the value 1` | 0 |
| `35` | `Grade C`, `fail`, `score >= 40 has the value 0` | 0 |
| `150` | `150 is out of range.` | 1 |
| `abc` | `That was not a whole number.` | 1 |
| end of input | `That was not a whole number.` | 1 |

`scanf("%d", &score)` skips spaces and newlines, reads a decimal integer, and stores it in `score`. The `&` gives `scanf` the address of `score`, the place where the number must go; the [pointers section](#pointers) explains why `scanf` needs an address while `printf` needs only a value.

`scanf` returns the number of items it stored. For `abc` it returns 0, and at the end of the input it returns the negative constant `EOF`; in both cases `score` was never set, so the program must not use it. With `scanf("%d %d", &a, &b)`, the input `3 x` gives 1, because only `a` received a value. Compare the result with the number of conversions every time.

An `if` statement runs its block when the condition in parentheses is non-zero, and the `else` block when it is zero. An `else if` chain is tested from the top and only the first true branch runs, so 90 prints `Grade A` alone, although 90 is also at least 75.

The relational operators `<`, `>`, `<=`, `>=`, `==` (equal) and `!=` (not equal) produce the `int` 1 when the comparison holds and 0 when it does not, as the last line of output shows. Any non-zero value counts as true, so `if (-3)` runs its block. The logical operators `&&` (and), `||` (or) and `!` (not) combine conditions, and `&&` and `||` evaluate their right operand only when the left one has not decided the answer. The conditional operator `c ? x : y` has the value `x` when `c` is true and `y` otherwise.

> [!WARNING]
> `if (x = 0)` assigns 0 to `x` and then tests that 0, so the block never runs and `x` is overwritten. The comparison is `if (x == 0)`. gcc warns about an assignment used as a condition under `-Wall`, and [Making Decisions](/if-you-are-bored-with-if-then-else-just-switch#assignment-in-condition) shows the habits that avoid it.

The conversion in the format string must match the type of the argument. `printf` and `scanf` differ in one place that interviewers like to ask about.

| Type | `printf` | `scanf` |
|---|---|---|
| `int` | `%d` | `%d` with `&n` |
| `char` | `%c` | `%c` with `&c` |
| `float` | `%f` | `%f` with `&f` |
| `double` | `%f` (or `%lf`) | `%lf` with `&d` |
| `size_t`, the type of `sizeof` | `%zu` | `%zu` |

`printf("%f", x)` works for both `float` and `double` because a `float` argument to `printf` is converted to `double` on the way in. `scanf` receives an address and must know whether 4 or 8 bytes live there, so a `double` needs `%lf`. A mismatch is undefined behaviour, which gcc reports under `-Wall` when the format is a string literal. [Talking to the Terminal](/basic-inputoutput-channels#printf) lists every conversion.

> [!DEEPER] Going deeper: what a failed scanf leaves behind
> When `%d` meets `abc`, `scanf` stops at the first character that cannot start a number and leaves it in the input. The next `scanf("%d", ...)` meets the same `abc` and fails again, so a loop that retries without discarding the bad characters never ends. `scanf` also leaves the newline you typed after a number waiting in the input, which surprises programs that next read a single character. [Talking to the Terminal](/basic-inputoutput-channels#newline-pitfall) shows how to handle both, [Making Decisions](/if-you-are-bored-with-if-then-else-just-switch) covers `if`, `else` and `switch` in full, and [Truth, Logic, and Bits](/are-you-logical#short-circuit) explains when `&&` and `||` skip their right operand.

<Quiz id="q3" />

## Arrays and loops {#arrays-and-loops}

An array stores several values of one type next to each other under one name, and a loop visits them in turn.

```c title="scores.c"
#include <stdio.h>

int main(void) {
    int scores[5] = {72, 85, 90, 64, 89};
    int n = sizeof scores / sizeof scores[0];
    int sum = 0, best = scores[0];

    for (int i = 0; i < n; i++) {
        sum += scores[i];
        if (scores[i] > best)
            best = scores[i];
    }
    printf("n = %d, sum = %d, best = %d\n", n, sum, best);
    printf("average = %.1f\n", (double)sum / n);

    int k = n;
    while (k > 0) {          /* walk backwards */
        k--;
        printf("%d ", scores[k]);
    }
    printf("\n");
    do {                     /* the body runs once */
        printf("do-while body, k = %d\n", k);
    } while (k > 0);
    return 0;
}
```

<SeeLink src="verify/see/scores.c" label="Step through this in See" />

The program prints four lines: `n = 5, sum = 400, best = 90`, then `average = 80.0`, then the scores in reverse order, `89 64 90 85 72`, and finally `do-while body, k = 0`. The statement `sum += scores[i];` is short for `sum = sum + scores[i];`, and `i++` adds 1 to `i`.

### Arrays {#arrays}

The declaration `int scores[5]` creates five `int` objects stored one after another. The elements are numbered from 0, so they are `scores[0]` to `scores[4]`. Each `int` takes 4 bytes, so if the array starts at 1000, element `i` starts at $1000 + 4i$.

![Five cells holding 72, 85, 90, 64, 89 at indices 0 to 4 and addresses 1000 to 1016, and a dashed cell for index 5 at 1020](figures/array-layout.svg)

*Figure 2. The array scores in memory; index 5 lies past its end.*

- **The size is part of the type.** `sizeof scores` is $5 \times 4 = 20$ bytes and `sizeof scores[0]` is 4, so their quotient counts the elements. Inside a function that received the array as a parameter this trick fails, as [Arrays](/introduction-to-arrays#passing) explains.
- **Missing initialisers become zero.** `int a[10] = {1, 2};` sets `a[0]` and `a[1]` and fills the other eight elements with 0.
- **There is no bounds check.** Reading or writing `scores[5]` is undefined behaviour: the program may print a wrong number, overwrite another variable, crash, or appear to work.
- **Arrays cannot be assigned.** For two arrays, `b = a;` does not compile; copy element by element or with `memcpy`.
- **Arrays can have more than one dimension.** `int m[2][3] = {{1, 2, 3}, {4, 5, 6}};` is an array of two rows of three `int`s, stored row after row; `m[1][2]` is 6 and `sizeof m` is 24 ([more in Arrays](/introduction-to-arrays#multidimensional)).

<Quiz id="q4" />

### for, while and do-while {#loops}

A `for` loop has three parts in its parentheses: an initialisation, a test and a step. Figure 3 shows the order in which they run.

![Flow chart: int i = 0 runs once, then the test i < n; if true the body and then i++ run and control returns to the test; if false control leaves the loop](figures/for-loop-flow.svg)

*Figure 3. A for loop tests before every pass, and runs its step after every pass.*

The initialisation `int i = 0` runs once. The test `i < n` is checked before every pass, and after each pass the step `i++` runs. With `n = 5` the body runs for `i` from 0 to 4, and the test fails when `i` reaches 5. A variable declared in the initialisation, like this `i`, exists only inside the loop.

A `while` loop has only the test, checked before every pass; the initialisation and the step become ordinary statements before and inside the loop. Either form can be rewritten as the other. By convention `for` steps a counter through a range, and `while` runs until some condition changes.

A `do`-`while` loop tests after the body, so the body runs at least once. In `scores.c`, `k` is already 0 when the `do` loop starts, yet the body prints one line. This form suits "read input, then check it".

The most common loop bug is an [off-by-one](/loops-in-c#off-by-one) test. Writing `i <= n` instead of `i < n` makes the last pass read `scores[5]`, the dashed cell in Figure 2. Compiled normally, the program may print a wrong sum or appear to work. The address sanitizer, a checking mode of gcc and clang enabled with `-fsanitize=address`, stops it at the bad read.

> [!REALRUN] On a real machine
> The summing loop with `i <= 5`, built by gcc with `-fsanitize=address` on x86-64 Linux. The report is shortened.
>
> ```text
> ==2==ERROR: AddressSanitizer: stack-buffer-overflow on address 0x76baae1f0034 ...
> READ of size 4 at 0x76baae1f0034 thread T0
>     #0 0x5b071051b476 in main
> ...
>   This frame has 1 object(s):
>     [32, 52) 'scores' (line 4) <== Memory access at offset 52 overflows this variable
> ```
>
> The array occupies bytes 32 to 51 of `main`'s frame, which is $5 \times 4 = 20$ bytes, and the read of 4 bytes at offset 52 starts right after its last byte: it is `scores[5]`.

[Loops](/loops-in-c) adds `break`, `continue`, nested loops and input-validation loops, and [Debugging with gdb](/simple-debugging-with-gdb) shows how to step through a loop one pass at a time.

> [!SEE] Practice in See
> - [Indexing in a loop](see:lesson/array-loop) steps a `for` loop over an array and shows which element each pass reads.
> - [One past the end](see:lesson/array-past-end) runs the `i <= n` mistake and stops at the bad read.
> - [Squares table that writes one too many](see:example/bugs/off-by-one-squares) has an off-by-one loop for you to find.

<Quiz id="q5" />

## Strings are char arrays {#strings}

Names, words and messages are text, and C stores text in `char` arrays. A string is a sequence of characters followed by the null character `'\0'`, a byte with value 0 that marks the end. A string literal such as `"Asha"` therefore occupies five bytes: four characters and the terminator.

![char first[] = "Asha" holds A, s, h, a and \0 at addresses 2000 to 2004; strlen counts 4 and sizeof counts 5](figures/string-layout.svg)

*Figure 4. A string ends at its null character.*

```c title="strings.c"
#include <stdio.h>
#include <string.h>

int main(void) {
    char first[] = "Asha";
    char full[20];

    int len = 0;
    while (first[len] != '\0')    /* count up to the terminator */
        len++;
    printf("counted %d, strlen %zu, sizeof %zu\n",
           len, strlen(first), sizeof first);

    strcpy(full, first);          /* full = "Asha" */
    strcat(full, " Rao");         /* full = "Asha Rao" */
    printf("full = \"%s\", strlen %zu\n", full, strlen(full));

    printf("same text: %d\n", strcmp(full, "Asha Rao") == 0);
    printf("apple before banana: %d\n", strcmp("apple", "banana") < 0);
    return 0;
}
```

<SeeLink src="verify/see/strings.c" label="Step through this in See" />

The program prints `counted 4, strlen 4, sizeof 5`, then `full = "Asha Rao", strlen 8`, then 1 for each of the two comparisons.

- **Length and size differ.** The `while` loop counts characters up to `'\0'`, which is what `strlen` does, so both give 4. `sizeof first` is 5, because `char first[] = "Asha"` makes the array just large enough for the literal and its terminator.
- **The library functions are declared in `<string.h>`.** `strcpy(dst, src)` copies a string including its terminator, `strcat(dst, src)` appends one, and `strcmp(s, t)` compares two. `printf` prints a string with `%s`, reading characters until the terminator.
- **The destination must have room.** `strcpy` and `strcat` do not know how big `full` is. `"Asha Rao"` needs 9 bytes and `full` has 20, so this program is safe. Copying `"Asha"` into `char small[4]` writes 5 bytes into 4, which is a buffer overflow and undefined behaviour. gcc warns when it can see both sizes, and the overflowing program may still print `Asha` as if nothing were wrong.
- **Compare strings with `strcmp`.** `strcmp` returns 0 when the strings are equal, a negative value when the first comes earlier in dictionary order of character codes, and a positive value when it comes later. Only the sign is guaranteed, so test `< 0` or `== 0` rather than `== -1` ([more on comparing](/string-functions-and-text-processing#comparing)). Writing `a == b` with two arrays compares their addresses, which differ for two different arrays even when the text is the same.
- **Quotes matter.** `'A'` is a character constant, the number 65, while `"A"` is a string literal, an array of two bytes, `'A'` and `'\0'`.

> [!DEEPER] Going deeper: an array of char and a pointer to a literal
> `char s[] = "Asha";` creates an array of your own and copies the literal into it, so `s[0] = 'U';` is fine. `char *p = "Asha";` instead makes `p` point at the literal itself, and modifying a string literal is undefined behaviour; on Linux the attempt usually stops the program with a segmentation fault, because the literals sit in read-only memory. Declare such pointers as `const char *p`, so that the compiler rejects the write. [Strings](/strings-in-c-are-special#modifying-literals) covers literals, input with spaces and passing strings to functions, and [The String and Character Libraries](/string-functions-and-text-processing#copying) covers `strncpy`, `snprintf` and the safer ways to build strings.

> [!SEE] Practice in See
> - [A string is chars and a NUL](see:lesson/string-bytes) shows the terminator byte in memory and what `sizeof` and `strlen` count.
> - [Name badge with a buffer that is too small](see:example/bugs/strcpy-small-buffer) overruns a buffer with `strcpy`.
> - [Password check with ==](see:example/bugs/string-equals) compares two addresses where `strcmp` was needed.

<Quiz id="q6" />

## Structures group related values {#structs}

A student has a name and a score. Keeping them in two separate arrays works, but nothing in the code says that `names[2]` belongs with `scores[2]`. A structure groups values of different types into one object, and each value is called a member.

```c title="student.c"
#include <stdio.h>
#include <string.h>

struct student {
    char name[20];
    int score;
};

typedef struct student Student;

int main(void) {
    struct student a = {"Asha", 82};
    Student b = {.score = 91, .name = "Ben"};
    Student c = a;               /* copies every member */

    strcpy(c.name, "Chen");
    c.score += 5;

    printf("%s %d\n", a.name, a.score);
    printf("%s %d\n", b.name, b.score);
    printf("%s %d\n", c.name, c.score);
    printf("sizeof(Student) = %zu\n", sizeof(Student));
    return 0;
}
```

The program prints `Asha 82`, `Ben 91`, `Chen 87` and `sizeof(Student) = 24`.

- **A definition describes a new type.** `struct student { ... };` creates no variable; it describes the type `struct student`, which has a 20-byte `name` and an `int` `score`.
- **Members are reached with a dot.** `a.name` and `a.score` name the members of `a`.
- **Initialisers can list values in order or by name.** `{"Asha", 82}` follows the order of the members. `{.score = 91, .name = "Ben"}` uses designated initialisers, which name each member and may come in any order; members you leave out become zero.
- **`typedef` gives a type a second name.** After `typedef struct student Student;`, the words `Student` and `struct student` mean the same type.
- **Initialisation and assignment copy the whole structure, arrays included.** `Student c = a;` copies `a.name` and `a.score` into `c`, and the later changes to `c` leave `a` untouched. An array member is copied too, even though two arrays cannot be assigned on their own.
- **Structures cannot be compared with `==`.** `p == q` with two structures does not compile; compare the members one by one.
- **Size is at least the sum of the members.** Here $20 + 4 = 24$ bytes. In general the compiler may insert padding between members, so `sizeof` can be larger, as [Structures, typedef, and Unions](/you-need-structures#padding-alignment) explains along with arrays of structures and the `->` operator.

The `#include <string.h>` line is required for `strcpy`. Without it, `strcpy` has no declaration, and current gcc and clang refuse the call with the same "implicit declaration" error that [Your First Steps](/your-first-steps-into-c-programming#compiler-errors) showed for `printf` without `<stdio.h>`.

<Quiz id="q7" />

## Functions {#functions}

A function gives a name to a piece of work, so that the work is written once and used wherever it is needed. The program below tests numbers for primality with one function and prints the primes up to a limit with another.

```c title="primes.c"
#include <stdio.h>

int is_prime(int n);             /* prototypes */
void print_primes(int limit);

int main(void) {
    print_primes(20);
    printf("is_prime(91) = %d\n", is_prime(91));
    return 0;
}

int is_prime(int n) {
    if (n < 2)
        return 0;
    for (int d = 2; d * d <= n; d++)
        if (n % d == 0)
            return 0;
    return 1;
}

void print_primes(int limit) {
    for (int n = 2; n <= limit; n++)
        if (is_prime(n))
            printf("%d ", n);
    printf("\n");
}
```

<SeeLink src="verify/see/primes.c" label="Step through this in See" />

The program prints `2 3 5 7 11 13 17 19` and then `is_prime(91) = 0`, because $91 = 7 \times 13$.

- **A definition has a return type, a name, parameters and a body.** `int is_prime(int n) { ... }` returns an `int` and takes one `int` parameter, `n`. `print_primes` returns nothing, so its return type is `void`.
- **A prototype declares a function before its use.** `main` calls both functions before their definitions appear, so the two lines at the top give the compiler their parameter and return types, and it checks every call against them ([more on prototypes](/how-do-functions-work-in-c#prototypes)). [Functions and the Call Stack](/how-do-functions-work-in-c#call-stack) explains what happens in memory during a call.
- **`return` ends the function and supplies its value.** `is_prime` returns 0 as soon as it finds a divisor, and returns 1 only after the loop has found none.
- **Arguments are copied.** In the call `is_prime(91)`, the parameter `n` is a new variable that starts as a copy of 91, so changing a parameter leaves the caller's variable alone, as the [pointers section](#pointers) shows.

The loop stops at the square root of `n`. If $n = d \cdot e$ with $d \le e$, then $d \cdot d \le d \cdot e = n$, so every composite number has a divisor $d$ with $d \cdot d \le n$. Testing larger `d` would only find the partner $e$ of a divisor already tested.

**Question.** How many divisions does `is_prime(97)` perform, and how many does `is_prime(91)` perform?

> [!SOLUTION] Show solution
> 1. The loop runs while $d \cdot d \le n$. For $n = 97$:
>
>    $$
>    \begin{aligned}
>    9 \cdot 9 &= 81 \le 97\\
>    10 \cdot 10 &= 100 > 97
>    \end{aligned}
>    $$
>
>    so `d` takes the values 2 to 9, which is 8 values.
> 2. None of 2, 3, ..., 9 divides 97, so all 8 tests run and the function returns 1.
> 3. For $n = 91$ the loop could also run up to 9, but it tests 2, 3, 4, 5, 6 and then 7, and 91 % 7 is 0. It returns 0 after 6 divisions.

> [!DEEPER] Going deeper: when d * d overflows
> For `n` close to the largest `int`, 2147483647 with a 4-byte `int`, the test `d * d <= n` breaks. That number is prime, so the loop keeps going until `d` reaches 46341, and
>
> $$
> \begin{aligned}
> 46341^2 &= 2147488281\\
> &> 2147483647
> \end{aligned}
> $$
>
> The product does not fit in an `int`, which is signed overflow and therefore undefined behaviour. The test `d <= n / d` asks the same question without ever forming the product, and gcc's `-fsanitize=undefined` option reports the overflow in the original version at run time. Interviewers like this question because the bug hides until the input is enormous.

## Pointers and a swap function {#pointers}

A function receives copies of its arguments, so a function that must change the caller's variables needs something else: their addresses. A pointer is a variable that holds an address.

```c title="swap.c"
#include <stdio.h>

void swap_copies(int a, int b) { int t = a; a = b; b = t; }
void swap(int *a, int *b) { int t = *a; *a = *b; *b = t; }

int main(void) {
    int x = 10, y = 20;
    int *p = &x;                 /* p holds the address of x */

    printf("x = %d, *p = %d\n", x, *p);
    printf("p = %p\n", (void *)p);
    *p = 15;                     /* stores into x */
    printf("x is now %d\n", x);

    swap_copies(x, y);
    printf("after swap_copies: x = %d, y = %d\n", x, y);
    swap(&x, &y);
    printf("after swap:        x = %d, y = %d\n", x, y);
    return 0;
}
```

<SeeLink src="verify/see/swap.c" label="Step through this in See" />

| Line | What it shows | Explanation |
|---|---|---|
| 1 | `x = 10, *p = 10` | `*p` reads the variable that `p` points at |
| 2 | `p = 0x` and hex digits | an address, different on every run |
| 3 | `x is now 15` | `*p = 15` stored into `x` |
| 4 | `x = 15, y = 20` after `swap_copies` | the function swapped its own copies |
| 5 | `x = 20, y = 15` after `swap` | the function swapped `main`'s variables |

- **`&` gives an address.** If `x` sits at 1000, then `&x` is 1000. The declaration `int *p = &x;` makes `p` a "pointer to `int`" and stores 1000 in it.
- **`*` follows an address.** In an expression, `*p` is the object whose address `p` holds, here `x`. Reading `*p` gives the value of `x`, and `*p = 15;` stores into `x`. The star in the declaration `int *p` means "pointer to"; the star in `*p = 15` means "follow".
- **`%p` prints an address and expects a `void *`.** The cast `(void *)p` converts the `int *` to the generic pointer type. Passing an `int *` directly happens to work on common machines, but the C standard does not promise it. The printed address changes from run to run because the operating system places a program's memory at a random position at each start.

![main's x at 1000 changes from 15 to 20 and y at 1004 from 20 to 15; swap's a holds 1000 and points to x, b holds 1004 and points to y, t holds 15](figures/swap-by-pointer.svg)

*Figure 5. During swap(&x, &y), a and b hold copies of the addresses of x and y.*

`swap_copies(x, y)` exchanges its own copies, 15 and 20, and discards them when it returns, so `main` sees no change. `swap(&x, &y)` receives 1000 and 1004. Its parameters are still copies, but copies of addresses, and following a copy of an address reaches the original variable. With the addresses of Figure 5:

1. `int t = *a;` follows 1000 and copies 15 from `x` into `t`.
2. `*a = *b;` follows 1004, reads 20 from `y`, and stores it at 1000, in `x`.
3. `*b = t;` stores 15 at 1004, in `y`.

C passes every argument [by value](/how-do-functions-work-in-c#pass-by-value). Passing an address by value has the effect of the "pass by reference" of other languages, and it is why `scanf` needs `&score`: it must store into `main`'s variable. Forgetting the `&` hands `scanf` the value of `score` to use as an address, which is undefined behaviour; gcc warns under `-Wall`.

[Pointers in C](/an-introduction-to-pointers) starts the full treatment, including [the swap in detail](/an-introduction-to-pointers#swap), [printing addresses](/an-introduction-to-pointers#printing-addresses) and [functions that return several results](/an-introduction-to-pointers#out-parameters).

> [!SEE] Practice in See
> - [& and *: a pointer holds an address](see:lesson/ptr-address) draws the arrow from `p` to `x` as you step.
> - [Arguments are copies](see:lesson/args-copies) follows the parameter that dies with its frame, the reason `swap_copies` fails.
> - [Swap with pointers](see:lesson/ptr-swap) steps into both frames of the version that works.
> - [scanf without the ampersand](see:example/bugs/scanf-no-ampersand) is the bug from the end of this section.

<Quiz id="q8" />

## Exercise: find the bugs {#exercise-find-bugs}

Each fragment below compiles, possibly with a warning, but contains a bug that this chapter has covered. Say what goes wrong and how to fix it.

1. `int n; scanf("%d", n);`
2. `if (n = 0) printf("zero\n");`
3. With `int a[5];`: `for (int i = 0; i <= 5; i++) a[i] = 0;`
4. `char name[4]; strcpy(name, "Asha");`
5. `if (name == "Asha") printf("hello\n");`
6. `double d; scanf("%f", &d);`

> [!SOLUTION] Show solution
> 1. `scanf` receives the value of `n`, which is indeterminate, and treats it as an address. Pass `&n`, and check the result: `if (scanf("%d", &n) == 1)`.
> 2. `=` assigns 0 and the condition is then always false. Write `n == 0`.
> 3. The test `i <= 5` lets `i` reach 5, and `a[5]` lies past the end of a 5-element array. Write `i < 5`.
> 4. `"Asha"` needs room for 4 characters and the terminator:
>
>    $$
>    4 + 1 = 5 > 4
>    $$
>
>    so `strcpy` writes one byte past the end of `name`. Declare `char name[5]` or larger.
> 5. `==` compares the address of the array with the address of the literal, which are never equal here. Use `strcmp(name, "Asha") == 0`.
> 6. `%f` in `scanf` stores a `float`, 4 bytes, into an 8-byte `double`. Use `%lf` for a `double`.

[Anatomy of a C Program](/structure-of-a-c-program) comes next. It returns to the first program and looks closely at the parts that this tour passed over quickly: the overall layout of a source file, comments, the forms of `main` and its command-line arguments, and the rules for naming things.
