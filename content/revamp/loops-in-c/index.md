---
title: "Loops: for, while, do-while, break, and continue"
slug: "loops-in-c"
date: "2023-12-15T04:00:45.033Z"
updated: "2026-12-13"
description: "How C's three loop statements run, step by step, how break, continue and goto change that flow, and how to write loops that run the right number of times and then stop."
tags: [c-programming, loops, for-loop, while-loop, do-while-loop, break, continue, goto, off-by-one, loop-invariant]
series: "c-programming"
series_order: 14
teaches: [for-loop, while-loop, do-while-loop, loop-choice, nested-loops, break, continue-statement, infinite-loops, off-by-one, loop-invariants-intro, input-validation-loop, goto-for-cleanup]
mentions: [scanf-return-value, input-buffer-newline-pitfall, short-circuit-evaluation, comma-operator, switch-statement, enum-declaration, block-scope, function-scope-labels, arrays-intro, out-of-bounds-ub, unsigned-wraparound, signed-overflow-ub, rounding-error, sanitizers, optimization-levels, do-while-zero-macro, fopen-modes, malloc, free, leak-on-error-path, recursion-vs-iteration, sieve-of-eratosthenes, euclid-gcd]
prerequisites: [basic-inputoutput-channels, are-you-logical, who-wins, if-you-are-bored-with-if-then-else-just-switch]
merged_from: [loops-in-c]
---

Printing the numbers from 1 to 1000 with one `printf` per number would take a thousand lines; a loop runs a few lines as many times as the data requires. C has three loop statements, `for`, `while` and `do`-`while`, and two jump statements, `break` and `continue`, that change a loop's flow. This chapter covers all five, `goto` in the two situations where it is still good style, and the common mistakes: loops that run one time too many or too few, and loops that never stop.

**Prerequisites:** [Talking to the Terminal](/basic-inputoutput-channels) for `scanf`, its return value and the input buffer; [Truth, Logic, and Bits](/are-you-logical) for conditions and short-circuit evaluation; [Who Wins?](/who-wins) for the comma operator; [Making Decisions](/if-you-are-bored-with-if-then-else-just-switch) for `if`, `switch` and `enum`.

## The for loop {#for-loop}

Many repetitions are driven by a counter: rows 1 to 5, or every second number up to 20. The `for` statement puts everything that controls the counter on one line, so a reader sees where it starts, when it stops and how it moves before reading the body.

A `for` loop has three expressions in its header and a body, `for (init; cond; step) body`, run in the order of Figure 1: `init` once, then `cond`. While `cond` is true (nonzero), the body runs, then `step`, then `cond` again; once it is false (equal to 0), the loop ends.

![Flowchart: init once, then cond; true leads to body, then step, then back to cond; false leads to after the loop. Dashed arrows: continue from body to step, break from body to after the loop.](figures/for-flow.svg)

*Figure 1. The order in which a for loop runs its parts, with the paths taken by continue and break.*

The program below adds up the squares of 1 to 5 and prints the running total.

```c title="squares.c"
#include <stdio.h>

int main(void) {
    int sum = 0;
    for (int n = 1; n <= 5; n++) {
        sum += n * n;
        printf("n = %d, n * n = %2d, sum = %2d\n", n, n * n, sum);
    }
    printf("1 + 4 + 9 + 16 + 25 = %d\n", sum);
    return 0;
}
```

```text output-of="squares.c"
n = 1, n * n =  1, sum =  1
n = 2, n * n =  4, sum =  5
n = 3, n * n =  9, sum = 14
n = 4, n * n = 16, sum = 30
n = 5, n * n = 25, sum = 55
1 + 4 + 9 + 16 + 25 = 55
```

<SeeLink src="verify/see/squares.c" label="Step through this in See" />

Stepping shows `n++` and the test `n <= 5` running between passes.

After the fifth pass `n++` makes `n` equal to 6, the test `6 <= 5` fails, and the loop ends. The body ran five times and the test six times: a loop that ends through its condition tests once more than it runs the body.

The body is a single statement; braces turn several statements into one, and without them only the first statement after the header belongs to the loop. A variable declared in the header, as C99 allows, exists only inside the loop, so a counter needed after the loop must be declared before it ([Scope, Lifetime, and Where Variables Live](/you-cannot-get-it-everywhere-scopes#block-scope) explains block scope).

Any of the three expressions may be left out. A missing `init` or `step` does nothing; a missing `cond` counts as true, so `for (;;)` repeats until something in the body leaves the loop. A header may drive two variables with the comma operator from [Who Wins?](/who-wins#comma-separator): in `for (int i = 0, j = 9; i < j; i++, j--)`, the first comma separates two declarators and the one in `i++, j--` is the comma operator.

> [!DEFINITION] The for statement
> In `for (A; B; C) S`, the clause `A`, an expression or a declaration, is evaluated once, first. The controlling expression `B` is evaluated before each execution of the body `S`, and the loop continues while `B` compares unequal to 0. `C` is evaluated after each execution of `S`, and its value is discarded. A variable declared in `A` is in scope only until the end of the `for` statement. An omitted `B` is replaced by a nonzero constant.

Interviews test iteration counting directly. For `for (i = a; i <= b; i += s)` with $s > 0$ and $a \le b$, the counter takes the values $a, a + s, a + 2s, \dots$ up to the largest that does not exceed $b$, so

$$
\text{count} = \left\lfloor \frac{b - a}{s} \right\rfloor + 1
$$

With `<`, $b$ itself is excluded, and for $a < b$ the count is $\lceil (b - a)/s \rceil$. If the first test fails, the count is 0.

**Question.** How many times does the body of `for (int i = 2; i <= 20; i += 3)` run, and what is `i` during the last pass?

> [!SOLUTION] Show solution
> 1. The counter starts at $a = 2$, moves in steps of $s = 3$, and the test is `<=` with $b = 20$.
> 2. Apply the formula:
>
>    $$
>    \begin{aligned}
>    \text{count} &= \left\lfloor \frac{20 - 2}{3} \right\rfloor + 1\\
>    &= 6 + 1 = 7
>    \end{aligned}
>    $$
>
> 3. The values are 2, 5, 8, 11, 14, 17 and 20. The last pass has `i` equal to 20, because 20 still satisfies `i <= 20`. Then `i` becomes 23 and the test fails.

<Quiz id="q1" />

## The while loop {#while-loop}

Some loops have no counter: a program that reads scores until the user types 0 cannot know how many there will be. `while (cond) body` tests `cond`, runs the body if it is true, and repeats; if the condition is false at the first test, the body never runs.

A value that marks the end of the data, such as this 0, is called a sentinel. The program below also stops if the input ends or a non-number arrives.

```c title="sentinel.c"
#include <stdio.h>

int main(void) {
    int x, count = 0, sum = 0;

    printf("Enter scores, 0 to finish:\n");
    while (scanf("%d", &x) == 1 && x != 0) {
        sum += x;
        count++;
    }
    if (count > 0)
        printf("%d scores, sum %d, average %.2f\n",
               count, sum, (double)sum / count);
    else
        printf("no scores\n");
    return 0;
}
```

Given the input `4 8 15 0`, the program prints the following.

```text output-of="sentinel.c"
Enter scores, 0 to finish:
3 scores, sum 27, average 9.00
```

<SeeLink src="verify/see/sentinel.c" label="Step through this in See" />

With the same input, stepping shows `scanf` filling `x` before `x != 0` is tested.

The condition does two jobs, and their order matters. `scanf` returns the number of items it stored, so `== 1` means that `x` really received a number. Only then does `&&` evaluate `x != 0`; if `scanf` fails, [short-circuit evaluation](/are-you-logical#short-circuit) skips that test, so the program never looks at an unset value. The loop therefore ends at the sentinel, at the end of the input (Ctrl-D on an empty line in a Linux terminal), or at the first item that is not a number: with the input `4 8 x 15 0` it stops at the `x` and reports 2 scores with sum 12.

A sentinel must be a value that can never be real data. Zero works if every score is positive; if negative scores were legal, a sentinel of -1 would swallow a genuine -1. The test `count > 0` keeps the program from dividing by zero when there are no scores.

## The do-while loop {#do-while-loop}

Sometimes the body must run before the test makes sense: a program cannot check a number until it has asked for it. `do body while (cond);` runs its body first and tests afterwards, so the body runs at least once, even when the condition is false from the start (Figure 2). The semicolon after `while (cond)` ends the statement; leaving it out is a syntax error.

![Two flowcharts. while: cond is tested first, true runs body and returns to cond, false goes to after. do-while: body runs first, then cond; true goes back to body, false goes to after.](figures/while-vs-do.svg)

*Figure 2. A while loop tests before the body; a do-while loop tests after it.*

If the body contains no `break` or `continue`, `do S while (B);` behaves like `S` followed by `while (B) S`. So for a condition without side effects, the two loops differ only when the condition is false at the first test: `while` runs the body zero times, `do`-`while` once. With `int k = 10;`, `do { k++; } while (k < 5);` runs once and leaves `k` at 11. A condition with side effects makes the difference reach further: from `int i = 0;`, `while (i++ < 3) c++;` runs its body 3 times but `do c++; while (i++ < 3);` runs it 4 times, because both test four times and the `do`-`while` runs its body before every test.

The form `do { ... } while (0)`, whose body runs exactly once, has a special use in macros, explained in [the preprocessor chapter](/the-c-preprocessor#debug-macro).

### Validating input with a loop {#input-validation}

A `do`-`while` loop is the natural shape for asking until the answer is acceptable. [Talking to the Terminal](/basic-inputoutput-channels#bad-input) showed that a failed `scanf("%d", ...)` leaves the offending characters in the input buffer, so a loop that simply asks again fails on them forever. The program below handles each result `scanf` can return.

```c title="choose.c"
#include <stdio.h>

int main(void) {
    int n, rc;
    do {
        printf("Enter a number from 1 to 5: ");
        rc = scanf("%d", &n);
        if (rc == EOF) {
            printf("\nno more input\n");
            return 1;
        }
        if (rc == 0)
            printf("that is not a number\n");
        else if (n < 1 || n > 5)
            printf("%d is out of range\n", n);
        int c;
        while ((c = getchar()) != '\n' && c != EOF)
            ;   /* discard the rest of the line */
    } while (rc != 1 || n < 1 || n > 5);
    printf("You chose %d\n", n);
    return 0;
}
```

Given the input lines `abc`, `9` and `3` from a pipe, it prints the lines below; piped input is not echoed, so each prompt is followed directly by the reply.

```text output-of="choose.c"
Enter a number from 1 to 5: that is not a number
Enter a number from 1 to 5: 9 is out of range
Enter a number from 1 to 5: You chose 3
```

Each result of `scanf` has its own branch. `EOF` means the input has ended, so the program gives up. A result of 0 means the next characters do not form a number, and 1 means `n` holds a number that may still be out of range.

The inner `while` loop's empty body is a lone `;` with a comment, so nobody mistakes it for a typo. It discards the rest of the line, newline included, so the next attempt starts afresh, and it stops at `EOF`, so it cannot hang. `c` is an `int` because `getchar` returns a character or `EOF`, which a `char` cannot keep apart. An input line `3abc` is therefore accepted as 3. In the final condition, when `rc != 1` is true, `||` skips the comparisons on `n`, which may hold no value after a failed read.

> [!DEEPER] Going deeper: numbers too large for int
> For an input number that an `int` cannot represent, such as `99999999999`, the C standard leaves the behaviour of `scanf` with `%d` undefined, so `choose.c` cannot handle it. Robust programs read a line with `fgets`, covered in [Strings](/strings-in-c-are-special), and convert it with `strtol`, which reports a value out of range.

<Quiz id="q2" />

> [!SEE] Practice in See
> - [do-while: test at the end](see:lesson/do-while) shows the body running once before the first test.
> - [Keep asking until the answer is valid](see:example/control/menu-input-check) checks only the range and ignores what `scanf` returns; compare it with `choose.c` and work out what a letter would do to it.
> - [Guess the number](see:example/control/guess-the-number) loops until the guess is right, with the test at the bottom.

## break and continue {#break-continue}

A loop's condition is checked at one point, but sometimes the reason to stop or to skip appears in the middle of the body. Two jump statements handle this.

`break` ends the innermost enclosing loop or `switch` at once, and the program continues after it. `continue` ends only the current iteration by jumping to the end of the loop body. In a `while` or `do`-`while` loop, the condition is tested next; in a `for` loop, the step runs first and then the condition, as the dashed arrows in Figure 1 show.

```c title="skip.c"
#include <stdio.h>

int main(void) {
    for (int i = 0; i < 10; i++) {
        if (i == 5)
            break;
        if (i % 2 == 0)
            continue;
        printf("%d ", i);
    }
    printf("\n");

    int j = 0;
    while (j < 10) {
        int cur = j++;   /* update first, so continue cannot skip it */
        if (cur == 5)
            break;
        if (cur % 2 == 0)
            continue;
        printf("%d ", cur);
    }
    printf("\n");
    return 0;
}
```

<SeeLink src="verify/see/skip.c" label="Step through this in See" />

Both loops print `1 3`. In the `for` loop, `i = 0` is even, so `continue` sends control to `i++` and then to the test. The values 1 and 3 are printed, 2 and 4 are skipped, and at `i = 5` the `break` ends the loop before 5 can be printed.

The `while` version shows why the two kinds of `continue` matter. Moving `i++` to the bottom of a `while` body looks like a natural translation, but then `continue` jumps over the increment: starting from 0, which is even, the counter stays at 0 forever, and the program prints nothing until stopped with Ctrl-C. Updating the counter before any `continue`, as `skip.c` does with `cur`, or keeping the `for`, avoids the problem.

Inside a `switch` within a loop, the two statements differ. A `break` in a `case` leaves only the `switch`, as [Making Decisions](/if-you-are-bored-with-if-then-else-just-switch#fall-through) explained, and the loop carries on. A `continue` has no meaning for a `switch`, so it applies to the enclosing loop. To leave the loop from inside a `switch`, use a flag, `return`, or the `goto` described [later in this chapter](#goto).

<Quiz id="q3" />

<Quiz id="q4" />

## Choosing a loop {#loop-choice}

Any loop can be written with any of the three statements, so the choice is about readability. The usual conventions are:

| Situation | Usual choice |
|---|---|
| A counter or index moves through a known range | `for` |
| Repeat while a condition holds, possibly zero times | `while` |
| The body must run once before the test makes sense | `do`-`while` |
| Repeat until something inside the body says stop | `for (;;)` or `while (1)` with `break` |

C enforces none of this, and condition-driven `for` loops are common idioms, such as `for (;;)` or a loop that follows a chain of items to its end, which later chapters write as `for (p = first; p != NULL; p = p->next)`. Rewriting a `for` loop as a `while` loop shows exactly how the two differ.

> [!THEOREM] for in terms of while
> If the body `S` contains no `continue`, then `for (A; B; C) S` behaves like `{ A; while (B) { S C; } }`. The outer braces give a variable declared in `A` the same limited scope. With a `continue` in `S` the rewrite is wrong, because there `continue` skips `C`. A missing `B` becomes `while (1)`, because `while ()` is a syntax error.

### Leaving by the condition or by break {#exit-by-break}

The sentinel loop of [the while section](#while-loop) can also be written as `for (;;)` whose body starts with the negated test and a `break`, followed by `sum += x; count++;`. For the input `4 8 15 0` both versions find 3 scores with sum 27. The condition form states everything that can end the loop in one place. The `break` form, called a "loop and a half", helps when the test needs work done inside the loop first, such as reading a value; a plain `while (x != 0)` would need one read before the loop and another at the end of the body. Its cost is that a loop with several exits no longer shows why it ended. Put the exit in the condition when it fits, and use `break` when the test belongs in the middle of the body.

## Nested loops and patterns {#nested-loops}

A loop body can contain another loop. The inner loop runs to completion for each pass of the outer one, which is how a program visits every row and column of a table: three rows of three columns give $3 \times 3 = 9$ visits. The inner `init` runs each time the inner loop starts, so its counter is reset on every outer pass.

Pattern printing is the classic exercise. In the pyramid below, row `i` of 4 has `4 - i` spaces followed by `2i - 1` stars, so each row needs two inner loops.

<details><summary>Full program</summary>

```c title="pyramid.c"
#include <stdio.h>

int main(void) {
    int rows = 4;
    for (int i = 1; i <= rows; i++) {
        for (int s = 0; s < rows - i; s++)
            putchar(' ');
        for (int k = 0; k < 2 * i - 1; k++)
            putchar('*');
        putchar('\n');
    }
    return 0;
}
```

```text output-of="pyramid.c"
   *
  ***
 *****
*******
```

</details>

`putchar` writes a single character. To design such a program, write down how many of each character row `i` needs, and give each count its own inner loop.

**Question.** How many times does `putchar('*')` run for 4 rows, and for $n$ rows?

> [!SOLUTION] Show solution
> 1. Row $i$ prints $2i - 1$ stars, so for 4 rows the total is $1 + 3 + 5 + 7 = 16$.
> 2. For $n$ rows, add the row counts:
>
>    $$
>    \begin{aligned}
>    \sum_{i=1}^{n} (2i - 1) &= 2 \cdot \frac{n(n+1)}{2} - n\\
>    &= n^2
>    \end{aligned}
>    $$
>
> 3. With $n = 4$ this gives 16, matching step 1. The work grows with the square of the number of rows, as is typical of two nested loops whose bounds both depend on $n$.

When the inner bound depends on the outer counter, as in `for (j = 0; j < i; j++)` inside `for (i = 0; i < n; i++)`, the inner body runs $0 + 1 + \dots + (n - 1) = n(n-1)/2$ times, which is still proportional to $n^2$.

<Quiz id="q5" />

> [!SEE] Practice in See
> - [Nested loops and a table](see:lesson/nested-loops) shows the inner counter reset on every outer pass.
> - [Four star triangles](see:example/control/star-triangles) gives four patterns whose inner bound depends on the outer counter.
> - [Multiplication square](see:example/control/times-table) visits every row and column of a table.

### Example: the sieve of Eratosthenes {#prime-sieve}

Finding every prime up to $N$ is a good test of nested loops. The sieve of Eratosthenes writes down the numbers from 2 to $N$, takes the smallest number not yet crossed out (it must be prime), crosses out its multiples, and repeats. Figure 3 shows the result for $N = 50$.

![The numbers 1 to 50 in ten columns. Primes are dark; composites are struck out and shaded by the prime that crosses them out first: 2, 3, 5 or 7.](figures/sieve-50.svg)

*Figure 3. The sieve up to 50. Each composite number is shaded by its smallest prime factor, the prime whose pass crosses it out first.*

The program needs one flag per number, so it uses an array ([A Gentle Tour of C](/a-very-gentle-introduction-to-c#arrays) introduced them, [Arrays](/introduction-to-arrays) covers them in full), sized by an `enum` constant as in [the previous chapter](/if-you-are-bored-with-if-then-else-just-switch#enums).

<details><summary>Full program</summary>

```c title="sieve.c"
#include <stdio.h>

enum { N = 50 };

int main(void) {
    char composite[N + 1] = {0};   /* 1 once k is crossed out */

    for (int i = 2; i * i <= N; i++) {
        if (composite[i])
            continue;
        for (int m = i * i; m <= N; m += i)
            composite[m] = 1;
    }
    int count = 0;
    for (int k = 2; k <= N; k++) {
        if (!composite[k]) {
            printf("%d ", k);
            count++;
        }
    }
    printf("\n%d primes up to %d\n", count, N);
    return 0;
}
```

```text output-of="sieve.c"
2 3 5 7 11 13 17 19 23 29 31 37 41 43 47 
15 primes up to 50
```

</details>

Two details keep the work small. The inner loop starts at $i \cdot i$, because every smaller multiple $k \cdot i$ with $k < i$ has the smaller factor $k$ and was crossed out on an earlier pass: for $i = 5$, the multiples 10, 15 and 20 are already gone, so crossing starts at 25. The outer loop stops once $i \cdot i > N$, because every composite number up to $N$ has a prime factor no larger than $\sqrt{N}$. For $N = 50$ the outer loop runs for $i$ from 2 to 7, and `continue` skips 4 and 6, already crossed out.

> [!DEEPER] Going deeper: how fast the sieve is
> For $N = 50$ the inner loop does 45 crossings for the 34 composite numbers, since some, such as 30, are crossed by 2, 3 and 5. A naive version that crosses out the multiples of every $i$ from 2 to 50, starting at $2i$, does 108. In general, the pass for a prime $p$ crosses out about $N/p$ numbers. Adding $N/p$ over all primes $p \le \sqrt{N}$ gives a total proportional to $N \log \log N$, which grows only slightly faster than $N$ itself. Testing each number by trial division is much slower for large $N$, which is why the sieve is the standard interview answer for all primes below a limit. Its weakness is memory: it needs one flag per number up to $N$.

## Leaving nested loops with goto {#goto}

A `break` leaves only the innermost loop. In a two-dimensional search that is not enough: once the inner loop finds the answer, the outer loop must stop too. The program below looks for two digits `a <= b` whose sum is 10 and whose product is 21.

```c title="find.c"
#include <stdio.h>

int main(void) {
    int a, b;
    for (a = 1; a <= 9; a++)
        for (b = a; b <= 9; b++)
            if (a + b == 10 && a * b == 21)
                goto found;
    printf("no pair\n");
    return 0;
found:
    printf("a = %d, b = %d\n", a, b);
    return 0;
}
```

<SeeLink src="verify/see/find.c" label="Step through this in See" />

It prints `a = 3, b = 7`. The statement `goto found;` jumps to the statement labelled `found:`, leaving both loops at once with `a` and `b` unchanged. A label is an identifier followed by a colon, and it is visible throughout the function that contains it, even before its definition ([function scope](/you-cannot-get-it-everywhere-scopes#function-scope)). A `goto` cannot leave the function, and it may not jump into the scope of a variable-length array.

The common alternative is a flag tested in both conditions, as in `for (a = 1; a <= 9 && !found; a++)` with the same addition to the inner loop. Its trap is that each loop runs its step before its test sees the flag, so both counters end one past the answer (`a = 4, b = 8` for this search), and the flag version must save the pair when it finds it.

A third option is to put the search in a function and `return` from inside both loops ([Functions and the Call Stack](/how-do-functions-work-in-c#return-values)). Jumping backwards with `goto` to build a loop is legal but hard to follow; the loop statements do that job more clearly.

<Quiz id="q6" />

### goto for cleanup {#goto-cleanup}

The second accepted use of `goto` is releasing resources when something fails. A function that opens a file and then allocates memory must close the file if the allocation fails, and release both if a later step fails. Writing each release at every failure point duplicates code and invites mistakes, so the releases are written once, at the end, in reverse order of acquisition, and each failure jumps to the first release it needs.

The program below uses `fopen`, `fgets`, `malloc` and `free`, explained in [Working with Files](/files-as-databases-writing-and-reading-files#fopen) and [Dynamic Memory](/dynamic-memory-in-c#malloc-free); here only its control flow matters.

<details><summary>Full program</summary>

```c title="cleanup.c"
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    int status = 1;
    char *line = NULL;
    FILE *f = fopen("data.txt", "r");
    if (f == NULL) {
        printf("cannot open data.txt\n");
        goto done;
    }
    line = malloc(100);
    if (line == NULL)
        goto close_file;
    if (fgets(line, 100, f) == NULL)
        goto free_line;
    printf("first line: %s", line);
    status = 0;
free_line:
    free(line);
close_file:
    fclose(f);
done:
    return status;
}
```

</details>

With an empty file, `fgets` fails, the jump lands on `free_line:`, and both resources are still released. Each failure jumps to the label that releases exactly what has been acquired so far, and the success path falls through the same releases. Large C code bases such as the Linux kernel use this pattern widely. [Memory Bugs](/memory-leaks-can-leave-you-broke#error-paths) shows the leaks that appear when an error path forgets a release.

## Infinite loops {#infinite-loops}

A loop whose condition never becomes false runs until something else stops it. Sometimes that is the design: a server waits for requests, or a menu runs until the user picks "quit". Such loops are written `for (;;)` or `while (1)` and end, if at all, through `break`, `return`, or the program being stopped.

More often an infinite loop is a bug with one of a few causes.

- The update is missing or skipped, as in the naive `while` translation of `skip.c`, where `continue` jumped over the increment.
- A stray semicolon gives the loop an empty body. In `while (n > 0);` the `;` is the body, so if `n` is positive the condition stays true and the block below never runs. With `for (i = 0; i < 3; i++);` the loop ends, but the indented `printf` below it runs once, after the loop, with `i` equal to 3. Both gcc and clang warn about this with `-Wall`.
- A floating-point counter is compared with `!=`. Ten additions of 0.1 to 0.0 give 0.99999999999999989, so `for (x = 0.0; x != 1.0; x += 0.1)` steps over 1.0 and never stops. Count with an integer and compute `x = i / 10.0` instead. [Floating-Point Numbers](/know-your-floats-better#exercise-loop) works through this loop.
- An unsigned counter is tested with `>= 0`, which is always true.

The last pattern looks correct, so it deserves a closer look. Counting down from 3 to 0 with `for (unsigned u = 3; u >= 0; u--)` prints 3, 2, 1 and 0, and then `u--` turns 0 into the largest `unsigned` value, because unsigned arithmetic wraps around, as [Conversions](/type-promotion-in-c#overflow) explained.

> [!REALRUN] On a real machine
> gcc on x86-64 Linux, with `-Wextra`, warns about the test, and the first six lines of output show the wraparound:
>
> ```text
> countdown_bad.c:4:28: warning: comparison of unsigned expression in ‘>= 0’ is always true [-Wtype-limits]
>     4 |     for (unsigned u = 3; u >= 0; u--)
>       |                            ^~
> 3
> 2
> 1
> 0
> 4294967295
> 4294967294
> ```
>
> The value after 0 is $2^{32} - 1 = 4294967295$ for a 32-bit `unsigned`. clang, given the same warning options, printed no warning for this file.

A correct unsigned countdown tests before it decrements: `for (unsigned u = 4; u-- > 0; )` prints `3 2 1 0`. The test compares the old value of `u` with 0, and the body sees the decremented value, so the loop visits 3 down to 0 and stops when the old value is 0. The same shape walks the indices of an `n`-element array backwards.

Signed counters fail differently. Overflowing a signed `int` is undefined behaviour, so a loop whose termination depends on an overflow has no defined meaning. The loop `for (int i = 1; i > 0; i *= 2)` counts how many doublings keep `i` positive. Before the overflow, `i` takes the values $2^0, 2^1, \dots, 2^{30}$, which is 31 passes, and the next doubling would be $2^{31}$, one more than the largest 32-bit `int`.

> [!REALRUN] On a real machine
> The doubling loop, counting its passes in `n` and then printing `n`, was built with gcc and clang on x86-64 Linux, without optimisation and with `-O2`.
>
> | Build | What happened |
> |---|---|
> | gcc, no optimisation | printed `31 iterations` |
> | gcc `-O2` | printed nothing, still running when stopped after 3 seconds |
> | clang, no optimisation | printed `31 iterations` |
> | clang `-O2` | printed nothing and exited with status 232 |
>
> Without optimisation the multiplication happened to wrap to a negative number and the loop stopped. With `-O2`, gcc may assume that no overflow happens; a positive `int` doubled without overflow stays positive, so it treated `i > 0` as always true and the loop never ended. clang's optimised build did something else again. Built with gcc's undefined-behaviour sanitizer, which [Debugging with gdb](/simple-debugging-with-gdb#sanitizers) introduces, the program names the exact operation and then prints `31 iterations`:
>
> ```text
> overflow_loop.c:5:30: runtime error: signed integer overflow: 1073741824 * 2 cannot be represented in type 'int'
> ```

> [!DEEPER] Going deeper: loops the compiler may assume to finish
> The C standard lets the compiler assume that a loop terminates if its controlling expression is not a constant expression and the loop performs no input or output, accesses no `volatile` objects, and does no synchronisation or atomic operations. An empty loop such as `while (flag == 0) { }`, waiting for a plain variable to change, may therefore be removed or transformed. A loop with a constant condition, such as `while (1)`, is exempt, which is why `for (;;)` and `while (1)` are the safe ways to write a deliberate endless loop. [Measuring and Tuning Performance](/profiling-for-performance-tuning-in-c#volatile) discusses `volatile`.

<Quiz id="q7" />

## Off-by-one errors {#off-by-one}

The most common loop bug is running one time too many or too few. The classic illustration is a fence 5 metres long with a post every metre: it has 5 gaps but 6 posts, and a loop must be clear about which of the two it counts.

![A fence with 6 posts numbered 0 to 5 and 5 gaps. A bracket under posts 0 to 4 is labelled i < 5, 5 values; a bracket under posts 0 to 5 is labelled i <= 5, 6 values.](figures/fence-post.svg)

*Figure 4. The loop with i < 5 visits five values; the loop with i <= 5 visits six.*

C programs avoid most of these errors with half-open ranges. The loop `for (i = 0; i < n; i++)` visits $0, 1, \dots, n - 1$, which is exactly $n$ values and exactly the valid indices of an $n$-element array. In general a half-open range from $a$ up to but excluding $b$ contains $b - a$ values, and a closed range from $a$ to $b$ contains $b - a + 1$. Writing `i <= n` over an array of $n$ elements touches element $n$, which does not exist; [Arrays](/introduction-to-arrays#out-of-bounds) explains why that is undefined behaviour.

The fence also appears in output. Printing `1, 2, 3, 4, 5` needs 5 numbers but only 4 separators, so a loop that prints `", "` after every number leaves one at the end. Print the separator before every number except the first: in `for (int i = 1; i <= 5; i++)`, the body `if (i > 1) printf(", ");` runs before `printf("%d", i);`, and the output is `1, 2, 3, 4, 5`.

The increment operators from [Arithmetic and Assignment](/what-handles-operations-in-c#increment) create another off-by-one pair. Starting from `t = 5`, the loop `while (t--)` tests 5, 4, 3, 2, 1 and then 0, so its body runs 5 times, and `t` ends at -1 because the final test still decrements. The loop `while (--t)` tests 4, 3, 2, 1 and then 0, so its body runs only 4 times, and `t` ends at 0.

A reliable habit is to trace every loop at its boundaries: the first pass, the last pass, and the case where it should not run at all, such as $n = 0$.

**Question.** A loop must print the even numbers from 2 to 20 inclusive, one per line. Write its header and say how many lines it prints.

> [!SOLUTION] Show solution
> 1. The first value is 2, the last is 20 and the step is 2, and 20 must be included, so the header is `for (int i = 2; i <= 20; i += 2)`.
> 2. The count formula from [the for section](#for-loop) gives
>
>    $$
>    \left\lfloor \frac{20 - 2}{2} \right\rfloor + 1 = 10
>    $$
>
> 3. Check the boundaries: the first pass prints 2, the last prints 20, and then `i` becomes 22 and the test fails. Writing `i < 20` would lose the line for 20 and print only 9 lines.

<Quiz id="q8" />

> [!SEE] Practice in See
> - [Squares table that writes one too many](see:example/bugs/off-by-one-squares) has a loop whose bound is one too large, for See to catch.
> - [while and for: watching the counter](see:lesson/while-for) traces the counter through the first and last passes.

## Loop invariants {#loop-invariants}

Tracing checks a loop for one input. To be sure it works for every input, you need a loop invariant: a statement about the loop's variables that holds every time the condition is about to be tested.

Take a loop that computes $b^e$ by repeated multiplication. With `b = 3`, `e = 4`, `result = 1` and `i = 0`, the loop is `while (i < e) { result *= b; i++; }`. Printed at each test, the variables go through $(i, \text{result}) = (0, 1), (1, 3), (2, 9), (3, 27), (4, 81)$. In every pair, $\text{result} = 3^i$. That is the invariant, and three checks show that it makes the loop correct.

> [!PROOF]
> 1. **It holds at the first test.** Before the loop, $i = 0$ and $\text{result} = 1 = b^0$.
> 2. **Each pass keeps it true.** If $\text{result} = b^i$ before a pass, the pass multiplies by $b$ and adds 1 to $i$, so afterwards
>
>    $$
>    \text{result} = b^i \cdot b = b^{i+1}
>    $$
>
>    which is the invariant for the new $i$.
> 3. **At the exit it gives the answer.** The loop stops when $i < e$ is false. Since $i$ starts at 0, rises by 1 and $e \ge 0$, it stops with $i = e$, and the invariant then says $\text{result} = b^e$.
> 4. **The loop does stop.** The quantity $e - i$ is a non-negative integer that falls by 1 on every pass, so it reaches 0 after $e$ passes.

The quantity $e - i$ in step 4 is called a variant: a non-negative integer that strictly decreases with every pass, which proves that the loop terminates. The same reasoning applies to `squares.c`, whose invariant at each test is $\text{sum} = 1^2 + 2^2 + \dots + (n-1)^2$. You do not need proofs for every loop, but asking "what is true each time around?" is the quickest way to find off-by-one errors, and interviewers often ask for the invariant of a loop you have just written.

## Exercise: Euclid's algorithm {#exercise-gcd}

The loop below computes the greatest common divisor of two non-negative integers, the largest integer that divides both: `while (b != 0)` with the body `{ int r = a % b; a = b; b = r; }`. Trace it for `a = 84` and `b = 36`. Then state an invariant that explains why the final `a` is the greatest common divisor, and a variant that shows the loop stops.

> [!SOLUTION] Show solution
> 1. The trace has two passes:
>
>    | Test with | `r = a % b` | New `a`, `b` |
>    |---|---|---|
>    | `a = 84, b = 36` | 12 | 36, 12 |
>    | `a = 36, b = 12` | 0 | 12, 0 |
>    | `a = 12, b = 0` | (loop ends) | |
>
>    So the result is 12, and indeed $84 = 12 \cdot 7$ and $36 = 12 \cdot 3$.
> 2. Invariant: $\gcd(a, b)$ equals $\gcd(84, 36)$ at every test. It holds at the start. In a pass, $r = a - qb$ for the quotient $q$, so any number that divides $a$ and $b$ also divides $r$, and any number that divides $b$ and $r$ also divides $a = qb + r$. The pairs $(a, b)$ and $(b, r)$ therefore have the same common divisors:
>
>    $$
>    \gcd(a, b) = \gcd(b, a \bmod b)
>    $$
>
> 3. At the exit $b = 0$, and every integer divides 0, so $\gcd(a, 0) = a$. With the invariant, the final $a$ is $\gcd(84, 36) = 12$.
> 4. Variant: $b$ itself. The remainder satisfies $0 \le r < b$, so $b$ strictly decreases with each pass and stays non-negative, and it must reach 0.

The loops in this chapter are short enough to trace on paper. For longer ones it helps to watch the variables change while the program runs, and [the next chapter](/simple-debugging-with-gdb#next-vs-step) shows how to step through a loop one iteration at a time with gdb.
