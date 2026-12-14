---
title: "Control Flow, Methods and Console I/O"
slug: "java-control-flow-and-methods"
date: "2026-12-14"
updated: "2026-12-14"
description: "How a Java program decides, repeats and splits its work: if and switch in both forms, the four loops with labeled break and continue, static methods, pass-by-value, varargs and recursion, and console input and output with Scanner and printf."
tags: [java, control-flow, switch, loops, methods, pass-by-value, varargs, recursion, scanner, printf]
series: "Java"
series_order: 4
teaches: [static-methods-and-return-values, pass-by-value-semantics, varargs-methods, recursion-in-java, labeled-break-and-continue, if-switch-switch-expressions, for-while-do-enhanced-for, scanner-input-pitfalls, printf-formatting]
mentions: [java-ternary-operator, string-concatenation-operator, overflow-detection-math-exact, references-not-pointers, arrays-and-jagged-arrays, method-overloading-resolution, switch-expressions-and-yield, pattern-matching-switch, case-null, enum-switch, stack-overflow, recursion-vs-iteration, try-catch-finally, iterators-and-fail-fast, matches-replaceall-split, static-fields-and-methods]
prerequisites: [basics-of-java-for-c-programmers, java-operators-and-expressions]
merged_from: []
---

The [previous chapter](/java-operators-and-expressions) showed how Java computes the value of an expression. A program also has to choose which statements to run, repeat work until a job is done, split the work into named pieces, and talk to the person at the keyboard. This chapter covers those four jobs: `if` and `switch`, the loops with `break` and `continue`, static methods with Java's rule for passing arguments, and console input and output with `Scanner` and `printf`. C programmers will recognise most of the syntax. The differences are few, and because interviewers like to ask about them, each one is pointed out where it occurs.

**Prerequisites:** [Java for C programmers](/basics-of-java-for-c-programmers) for types, arrays and references, and [operators and expressions](/java-operators-and-expressions).

## if and else {#if-else}

An `if` statement runs a statement only when a condition is true, and an optional `else` part runs when it is false. A chain of `else if` parts tests conditions in order and runs the first branch whose condition holds. Suppose a library charges nothing for a book returned on time, Rs 2 a day for a book up to 7 days late, and Rs 5 a day beyond that. The chain tests `daysLate == 0`, then `daysLate <= 7`, and ends with an `else`. For a book 10 days late both tests fail, so the `else` branch charges $10 \times 5 = 50$ rupees.

The condition must have type `boolean`. This is the first difference from C, where any number can stand for true or false. In Java, `if (count)` with an `int` variable does not compile; javac reports "incompatible types: int cannot be converted to boolean". The same rule catches most uses of `=` where `==` was meant, since `if (count = 0)` has type `int`. It does not catch all of them. When the variable is itself a `boolean`, `if (done = true)` assigns `true` and the condition is always true, and the compiler accepts it. Writing `if (done)` or `if (!done)` avoids the problem.

Each branch is one statement, and braces turn several statements into one block. Without braces an `else` belongs to the nearest `if` that has no `else` yet, whatever the indentation suggests. The [C chapter on the dangling else](/if-you-are-bored-with-if-then-else-just-switch#dangling-else) shows the trap, and Java has the same rule; braces on every branch avoid it. To choose between two values inside an expression, the [conditional operator](/java-operators-and-expressions#ternary) `?:` from the operators chapter is often shorter than an `if`.

## The switch statement and fall-through {#switch}

When one value selects among many fixed choices, a `switch` is clearer than a long `else if` chain. Java has two forms of `switch`. The older one, with a colon after each label, works like C's.

The selector expression in parentheses is evaluated once. Control then jumps to the `case` label whose constant equals the value, or to `default` if no label matches, or past the whole `switch` if there is no `default` either. From there the statements run in order until a `break` or the end of the `switch`. They do not stop at the next `case` label, because a label only marks a place to enter. Running on into the statements of the following labels is called **fall-through**.

Fall-through is occasionally what you want. In the first half of the program below, privileges accumulate: a level-3 member can do everything a level-2 member can, and a level-2 member everything a level-1 member can. The cases are ordered from the highest level down, and only the last one has a `break`. With `level` equal to 2, control enters at `case 2`, prints `borrow DVDs`, falls into `case 1`, prints `borrow books` and leaves at the `break`. The second half previews the arrow form of the [next section](#switch-expressions).

```java title="SwitchForms.java"
public class SwitchForms {
    public static void main(String[] args) {
        int level = 2;                    // a member's level, 1 to 3
        switch (level) {
            case 3:
                System.out.println("reserve rare books");
                // no break: fall through to the privileges of level 2
            case 2:
                System.out.println("borrow DVDs");
            case 1:
                System.out.println("borrow books");
                break;
        }

        String genre = "atlas";
        int loanDays = switch (genre) {
            case "novel", "poetry" -> 21;
            case "reference" -> 0;
            default -> {
                System.out.println("unknown genre " + genre + ", using the default");
                yield 14;
            }
        };
        System.out.println("Loan period for " + genre + ": " + loanDays + " days");
    }
}
```

```text output-of="SwitchForms"
borrow DVDs
borrow books
unknown genre atlas, using the default
Loan period for atlas: 14 days
```

Much more often, fall-through is a bug: a `break` was forgotten and the statements of the next case run as well. By default javac says nothing about it. Compiling with `-Xlint:fallthrough` turns on a warning for every label that can be reached by falling into it. When the fall-through is deliberate, a comment such as the one in the program tells the reader that the missing `break` is intended.

![Left: a colon-form switch on level 2. The arrow from the selector enters at case 2, runs borrow DVDs, continues through case 1 and borrow books, and leaves at break; case 3 is skipped. Right: an arrow-form switch expression on the genre atlas. Only the default arm runs, it prints a message, and yield 14 carries the value out to loanDays.](figures/switch-forms.svg)

*Figure 1. A colon label only marks where execution enters, so control falls through until a break. An arrow arm runs alone and, in a switch expression, produces the value.*

**What a switch can test.** The selector of a classic `switch` may be a `char`, `byte`, `short` or `int`, one of their wrapper classes (`Character`, `Byte`, `Short`, `Integer`), a `String` (since Java 7) or an enum. A selector of type `long`, `float`, `double` or `boolean` does not compile; for a `long`, javac reports "selector type long is not allowed". Each case label must be a compile-time constant of a compatible type, and no two labels may have the same value. A `String` switch compares with `equals`, so the match is exact and case-sensitive: `"Novel"` does not match `case "novel"`. When the selector is a `String`, a wrapper or an enum and its value is `null`, the switch throws a `NullPointerException` before any label is tested. Java 21 added `case null` and pattern labels, which remove the null restriction and allow a selector of any reference type; a selector of type `long`, `float`, `double` or `boolean` still does not compile. Both belong to [pattern matching for switch](/switch-and-pattern-matching).

> [!DEEPER] Going deeper
> javac compiles a `String` switch in two steps. It first switches on `hashCode()` of the selector, an `int`, and then calls `equals` to rule out a different string with the same hash code. That is also why a `null` selector fails at once: computing its hash code throws. An enum switch is compiled to a switch on the constant's position in its declaration, its ordinal. In Java 25, primitive patterns (JEP 507) are a preview feature that allows `long`, `float`, `double` and `boolean` selectors; preview features need `--enable-preview` and may still change, so this series does not use them in ordinary code.

<Quiz id="q1" />

## Arrow labels and switch expressions {#switch-expressions}

Java 14 added a second form. A label written `case X ->` is followed by exactly one expression, one block or one `throw` statement, and only that part runs. There is no fall-through, so no `break` is needed. Several constants can share one arm, separated by commas, as in `case "novel", "poetry" -> 21`. Arrow labels work in switch statements too, so the arrow form is the better default even when the switch produces no value.

The second half of `SwitchForms` uses a **switch expression**: the whole `switch` produces a value, here the loan period that is assigned to `loanDays`. An arm that needs more than one statement is written as a block and hands back its value with `yield`. In the program, the `default` arm prints a message and then yields 14, and that is the value the program prints for an atlas.

A switch expression must be **exhaustive**: every possible value of the selector needs an arm, because the expression has to produce a value. For an `int` or a `String` that means a `default` arm; without one, javac reports "the switch expression does not cover all possible input values". For an enum, arms for all its constants are enough, and the compiler adds a hidden default that throws if the enum later gains a constant this code has not seen; the [enums chapter](/java-enums#enum-switch) shows it. Inside a switch expression, `return` cannot leave the method and `break` cannot leave the switch: each arm either yields a value or throws. The colon form can also be used as an expression, with `yield` where `break` would be, but one switch cannot mix colons and arrows.

<Quiz id="q2" />

## Four loops {#loops}

Java has C's three loops and one more. A `while` loop tests its condition before each pass, so its body may run zero times. A `do`-`while` loop tests after each pass, so its body always runs at least once. A `for` loop gathers the three parts of a counting loop in its header: `for (int i = 0; i < 5; i++)` runs its body with `i` equal to 0, 1, 2, 3 and 4 in turn. A variable declared in the header exists only inside the loop. Any of the three parts may be left out, and `for (;;)` repeats until something in the body leaves the loop. As with `if`, every loop condition must be a `boolean`.

The difference between `while` and `do`-`while` shows only when the condition is false at the start. Counting the decimal digits of a number by dividing it by 10 until it reaches 0 is a good example. For 4096 both loops count 4 digits. For 0 the `while` loop counts 0 digits, because its test fails before the first pass, while the `do`-`while` loop counts 1, which is the right answer.

<details><summary>Full program and output: counting digits with while and do-while</summary>

```java title="Digits.java"
public class Digits {
    public static void main(String[] args) {
        for (int number : new int[] {4096, 0}) {
            int n = number;
            int whileCount = 0;
            while (n != 0) {               // tests first: may run zero times
                whileCount++;
                n /= 10;
            }

            n = number;
            int doCount = 0;
            do {                           // runs once before the first test
                doCount++;
                n /= 10;
            } while (n != 0);

            System.out.println(number + ": while counts " + whileCount + ", do-while counts " + doCount);
        }
    }
}
```

```text output-of="Digits"
4096: while counts 4, do-while counts 4
0: while counts 0, do-while counts 1
```

</details>

The **enhanced for** loop, added in Java 5, visits every element of an array or of a collection from first to last. `for (int fine : fines)` reads as "for each `fine` in `fines`". It is the clearest loop when the position does not matter, and it has two limits. The loop variable is a copy of the element, so assigning to it changes nothing in the array. And it gives no index, so a loop that needs the position, walks backwards or replaces elements uses an indexed `for`. Removing elements from a collection while an enhanced for walks it is an error that the iterator detects only on a best-effort basis: it usually throws a `ConcurrentModificationException`, but removing the second-to-last element of an `ArrayList` ends the loop silently instead; the [collections chapter](/collections-in-java#iterators) explains why.

> [!DEEPER] Going deeper
> Java rejects code that can never run. `while (false) { ... }` fails with `unreachable statement`, and so does any statement after `while (true) { ... }` when the body has no `break`. `if (false) { ... }` is allowed on purpose, so that a constant such as `static final boolean DEBUG = false;` can switch code off without an error. The compiler drops such a block from the class file, much as C's `#if 0` does.

**Problem.** An array holds the catalog numbers 101, 102, 103, 104 and 105. Reverse it in place, without a second array, and say how many swaps your loop makes.

> [!SOLUTION] Show solution
>
> 1. Keep two indices, `left` starting at 0 and `right` starting at the last index, 4.
> 2. While `left < right`, swap the elements at the two indices, then add 1 to `left` and subtract 1 from `right`. An indexed `for` or a `while` both work; an enhanced for cannot do it, because it gives neither the index nor a way to store into the array.
> 3. The swaps exchange 101 with 105 and 102 with 104. Then both indices reach 2, the middle element 103 stays where it is, and the loop stops. For an array of length $n$ the loop makes
>
>    $$
>    \lfloor n/2 \rfloor = \lfloor 5/2 \rfloor = 2
>    $$
>
>    swaps.

## Labeled break and continue {#labeled-jumps}

A `break` leaves the innermost loop or `switch` that contains it, and `continue` ends the current pass of the innermost loop and starts the next one. In a `for` loop, `continue` still runs the update part, so `i++` is not skipped; in a `while` loop it jumps straight to the condition. With nested loops the innermost loop is often the wrong one to leave. C programmers use a flag variable or a `goto` there. Java has no `goto`; the word is reserved so that nobody can use it as a name. It offers labels instead.

A **label** is a name followed by a colon, written in front of a loop. `break search;` leaves the loop labeled `search` completely, however deeply it is nested, and `continue shelf;` starts the next pass of the loop labeled `shelf`. The program below looks at three shelves of catalog numbers, with 0 marking an empty slot. The first loop stops at the first copy of book 205. A plain `break` would leave only the inner loop, and the outer loop would go on to the next shelf. The second loop counts the shelves that have at least one empty slot, and as soon as it finds a gap it skips the rest of that shelf.

```java id="labeled-key"
        search:
        for (int row = 0; row < shelves.length; row++) {
            for (int slot = 0; slot < shelves[row].length; slot++) {
                if (shelves[row][slot] == target) {
                    System.out.println("first " + target + " at shelf " + row + ", slot " + slot);
                    break search;              // leaves both loops
                }
            }
        }

        int shelvesWithGap = 0;
        shelf:
        for (int[] row : shelves) {
            for (int number : row) {
                if (number == 0) {
                    shelvesWithGap++;
                    continue shelf;            // next shelf, skip the rest of this one
                }
            }
        }
        System.out.println("shelves with an empty slot: " + shelvesWithGap);
```

Shelves and slots are numbered from 0, and the shelves are `{101, 102, 103}`, `{201, 0, 205}` and `{205, 0, 0}`. The search reports book 205 at shelf 1, slot 2, and never looks at shelf 2, which holds another copy. The count is 2: shelf 2 has two empty slots, but `continue shelf` makes sure it is counted once.

<details><summary>Full program and output</summary>

```java title="LabeledSearch.java"
public class LabeledSearch {
    public static void main(String[] args) {
        int[][] shelves = {
            {101, 102, 103},
            {201, 0, 205},
            {205, 0, 0}
        };
        int target = 205;

        search:
        for (int row = 0; row < shelves.length; row++) {
            for (int slot = 0; slot < shelves[row].length; slot++) {
                if (shelves[row][slot] == target) {
                    System.out.println("first " + target + " at shelf " + row + ", slot " + slot);
                    break search;              // leaves both loops
                }
            }
        }

        int shelvesWithGap = 0;
        shelf:
        for (int[] row : shelves) {
            for (int number : row) {
                if (number == 0) {
                    shelvesWithGap++;
                    continue shelf;            // next shelf, skip the rest of this one
                }
            }
        }
        System.out.println("shelves with an empty slot: " + shelvesWithGap);
    }
}
```

```text output-of="LabeledSearch"
first 205 at shelf 1, slot 2
shelves with an empty slot: 2
```

</details>

![Three shelves drawn as rows of three slots. Shelf 0 holds 101, 102, 103; shelf 1 holds 201, an empty slot and 205; shelf 2 holds 205 and two empty slots. The search visits the slots in order and stops at shelf 1, slot 2, where break search jumps past both loops. In the second pass, continue shelf jumps from the first empty slot on shelves 1 and 2 to the next shelf.](figures/labeled-jumps.svg)

*Figure 2. break with a label leaves the labeled loop; continue with a label starts its next pass.*

A label can stand in front of any statement, including a block, and `break` with that label then leaves the block; `continue` needs a labeled loop. Labels are rare in practice, because a search that needs one usually reads better as a method that returns as soon as it finds the answer, which is the subject of the next section.

<Quiz id="q3" />

## Static methods and return values {#methods}

A **method** is a named piece of code that takes parameters and may return a result. Splitting a program into methods gives each step a name, lets several places use the same step, and keeps `main` short enough to read. Until the chapters on objects, every method in this series is a **static method**: it belongs to the class itself, and `main` calls it by name without creating an object. The header `static long factorial(int n)` from the [recursion section](#recursion) has these parts:

- `static` says that the method belongs to the class. Methods without it are instance methods, which need an object; they start in the [chapter on classes and objects](/introduction-to-classes-objects-in-java#static).
- `long` is the **return type**, the type of the value the method hands back. A method that returns nothing has the return type `void`.
- `factorial` is the name, and `(int n)` is the parameter list. A method without parameters still needs the empty parentheses.

A `return` statement ends the method at once. In a method that is not `void` it also gives the caller a value, which must be assignable to the return type. A `void` method may use a bare `return;` to leave early. The compiler checks that a non-void method cannot reach its closing brace without returning. A method whose only `return` sits inside an `if` fails with `missing return statement`, even if the programmer knows that the condition is always true. Statements placed right after a `return` in the same block can never run, and the compiler rejects them as unreachable.

Each call gets its own **frame** on the thread's call stack, which holds the parameters and local variables of that call. The parameters start with the values of the arguments, and the frame disappears when the method returns. The [C chapter on recursion](/recursion-in-c#frames) draws these frames in detail. Java frames work the same way for primitive values and references, while the objects that references point to live on the heap.

The **signature** of a method is its name together with its parameter types. Two methods in one class may share a name when their parameter types differ, which is the subject of [overloading](#varargs) below.

## Java passes arguments by value {#pass-by-value}

Is Java pass-by-value or pass-by-reference? This is one of the most common Java interview questions, and the answer is short: Java always passes arguments by value. A parameter is a new variable that starts with a copy of the argument's value. The confusion comes from reference variables. The value of a reference variable is a [reference](/basics-of-java-for-c-programmers#references), so the copy is a second reference to the same object. Read the program and predict its two lines before you open the output.

```java title="PassByValue.java"
public class PassByValue {
    static void swap(int a, int b) {
        int temp = a;
        a = b;
        b = temp;
    }

    static void swap(int[] a, int[] b) {
        int[] temp = a;
        a = b;
        b = temp;
    }

    static void addFine(int[] fines, int amount) {
        fines[0] += amount;            // changes the array the caller sees
        fines = new int[] {999};       // changes only this method's copy
    }

    public static void main(String[] args) {
        int left = 1, right = 2;
        swap(left, right);
        System.out.println("left = " + left + ", right = " + right);
        int[] first = {10}, second = {20};
        swap(first, second);
        addFine(first, 30);
        System.out.println("first[0] = " + first[0] + ", second[0] = " + second[0]);
    }
}
```

<details><summary>Output</summary>

```text output-of="PassByValue"
left = 1, right = 2
first[0] = 40, second[0] = 20
```

</details>

- `swap(int a, int b)` receives copies of 1 and 2. It exchanges its copies and returns, and `left` and `right` in `main` are never touched.
- `swap(int[] a, int[] b)` receives copies of two references. It exchanges the copies, so inside the method `a` refers to the array that holds 20, but `first` and `second` in `main` still refer to the arrays they referred to before.
- `addFine` receives a copy of the reference in `first`. Through it, `fines[0] += amount` changes the array object itself, which `main` can see: 10 becomes 40. The next line makes the local `fines` refer to a new array holding 999, which affects nothing outside the method.

If the second `swap` had worked, `first` would refer to the array holding 20, `addFine` would raise it to 50, and `second[0]` would be 10. The program prints 40 and 20 instead.

![Two stack frames and the heap. In the frame of main, first refers to an array on the heap that holds 40 after the call, and second refers to an array holding 20. In the frame of addFine, the parameter fines first held a copy of the same reference, through which 30 was added; the dashed old arrow shows that copy. After the assignment, fines refers to a new array holding 999, while first in main still refers to the old array.](figures/pass-by-value.svg)

*Figure 3. addFine gets a copy of the reference. Changing the array through the copy is visible to main; pointing the copy at a new array is not.*

The precise rule: a method can change an object that its caller also sees, by assigning to the object's elements or fields through the copied reference or by calling methods on it. A method can never make the caller's variable hold a different value or refer to a different object. Java has no address operator and no reference parameters, so the C idiom `swap(&x, &y)` has no Java counterpart, and a method that must give back several values returns them in an array or an object. A `String` cannot be changed through a copied reference at all, because [strings are immutable](/arrays-strings-and-stringbuilder-in-java#immutability); a method that "modifies" a `String` parameter only changes its own copy.

<Quiz id="q4" />

## Overloading and varargs {#varargs}

Two methods in the same class may have the same name if their parameter lists differ in the number or the types of the parameters. This is **overloading**. `PassByValue` has two methods named `swap`, one for `int` and one for `int[]`, and `System.out.println` has separate versions for `int`, `long`, `double`, `char`, `boolean`, `String`, `Object` and a few other types. The compiler chooses the method at compile time from the declared types of the arguments. The return type plays no part. Two methods that differ only in their return type do not compile, since a call that discards the result could not tell them apart.

A **variable-arity** parameter, or **varargs** parameter, is written with three dots, as in `int... fines`, and accepts any number of arguments of that type, including none. Inside the method it is an ordinary `int[]`, which the compiler builds from the arguments at each call. A caller may also pass an existing array. Only the last parameter may be varargs, so a method has at most one. `System.out.printf` is the best-known varargs method, declared as `printf(String format, Object... args)`. Varargs arrived in Java 5, together with the enhanced for loop.

<details><summary>Full program and output: varargs and overload choice</summary>

```java title="Fees.java"
public class Fees {
    static int total(int... fines) {          // fines is an int[]
        int sum = 0;
        for (int fine : fines) {
            sum += fine;
        }
        return sum;
    }

    static String describe(int days)     { return "int " + days; }
    static String describe(long days)    { return "long " + days; }
    static String describe(int... days)  { return "varargs, " + days.length + " values"; }

    public static void main(String[] args) {
        System.out.println(total());
        System.out.println(total(20, 30, 50));
        System.out.println(total(new int[] {5, 15}));

        short week = 7;
        System.out.println(describe(week));   // short widens to int
        System.out.println(describe(7L));
        System.out.println(describe());
        System.out.println(describe(1, 2));
        System.out.printf("%d books, %d DVDs%n", 3, 2);   // printf is a varargs method too
    }
}
```

```text output-of="Fees"
0
100
20
int 7
long 7
varargs, 0 values
varargs, 2 values
3 books, 2 DVDs
```

</details>

In `Fees`, `total()` receives an empty array and returns 0, `total(20, 30, 50)` returns 100, and `total` with the array `{5, 15}` returns 20. When overloads compete, varargs comes last. The compiler first looks for a method that fits without boxing or varargs, allowing widening conversions such as `short` to `int`; then it allows boxing; and only then varargs. That is why `describe(week)` with a `short` argument picks `describe(int)` and `describe(7L)` picks `describe(long)`, while `describe()` and `describe(1, 2)` can only match the varargs version. The full rules, including calls the compiler rejects as ambiguous, are in the [classes and objects chapter](/introduction-to-classes-objects-in-java#resolution).

> [!WARNING]
> `total(null)` compiles, because `null` is a valid `int[]`. The method then receives a null array, and the enhanced for throws a `NullPointerException`. A varargs method that may be called this way should check its parameter.

<Quiz id="q5" />

## Recursion and the call stack {#recursion}

A method may call itself, which is called **recursion**. A recursive method needs a **base case** that returns without calling itself, and a recursive case that calls the method on a smaller problem, so that every chain of calls reaches the base case. The factorial is the standard example: $n! = 1 \times 2 \times \cdots \times n$, with $0! = 1$, and $n! = n \times (n-1)!$ for $n \ge 1$. The two methods below compute it with a loop and with recursion.

```java id="factorial-key"
    static long factorial(int n) {
        if (n < 0) {
            throw new IllegalArgumentException("n must be at least 0: " + n);
        }
        long result = 1;
        for (int i = 2; i <= n; i++) {
            result = Math.multiplyExact(result, i);   // throws instead of wrapping
        }
        return result;
    }

    static long factorialRecursive(int n) {
        if (n <= 1) {
            return 1;                                 // base case
        }
        return n * factorialRecursive(n - 1);         // a smaller problem
    }
```

Factorials grow fast, which makes them a good test of integer overflow. The largest `int` is $2^{31} - 1 = 2147483647$, and $13! = 6227020800$ does not fit. A loop that computes 13! in an `int` prints 1932053504 without any error, because the true value wraps around modulo $2^{32}$:

$$
6227020800 - 2^{32} = 1932053504.
$$

The largest `long` is $2^{63} - 1$, about $9.2 \times 10^{18}$. That is enough for $20! = 2432902008176640000$, but $21!$ is about $5.1 \times 10^{19}$ and overflows as well. The loop version therefore multiplies with `Math.multiplyExact`, which the [operators chapter](/java-operators-and-expressions#overflow) introduced: it throws an `ArithmeticException` with the message `long overflow` instead of wrapping around. It also rejects a negative `n`, which has no factorial. The recursive version uses a plain `*` and would silently wrap for 21. For results beyond 64 bits, `BigInteger` in the [chapter on big numbers](/dates-money-and-big-numbers) has no limit.

Every recursive call adds a frame, and the frames of unfinished calls stay on the stack until those calls return. Computing 20! recursively has 20 frames of `factorialRecursive` on the stack at the deepest point, one for each value of `n` from 20 down to 1. The stack of a thread has a fixed size, so a recursion that never reaches a base case, or merely goes very deep, runs out of room, and the JVM throws a `StackOverflowError`. The method `dive` in the full program has no base case at all. It catches the error in its deepest frame and returns its depth, and `main` checks that the depth exceeded 1000. The exact depth depends on the JVM, on the stack size and on how much each frame holds, so the program does not print it.

`StackOverflowError` is an `Error`, the kind of problem a program normally does not try to recover from. The program catches it only to show that it happens, using the `try` and `catch` that the [exceptions chapter](/java-exception-handling#try-catch-finally) explains. Java does not eliminate tail calls, so even a method whose recursive call is its last action uses one frame per call. A computation with a million steps belongs in a loop; [recursion or a loop?](/recursion-in-c#recursion-vs-iteration) compares the two in general, and the [C chapter](/recursion-in-c#stack-overflow) explains why the stack is limited.

<details><summary>Full program and output: overflow and stack overflow</summary>

```java title="Factorial.java"
public class Factorial {
    static long factorial(int n) {
        if (n < 0) {
            throw new IllegalArgumentException("n must be at least 0: " + n);
        }
        long result = 1;
        for (int i = 2; i <= n; i++) {
            result = Math.multiplyExact(result, i);   // throws instead of wrapping
        }
        return result;
    }

    static long factorialRecursive(int n) {
        if (n <= 1) {
            return 1;                                 // base case
        }
        return n * factorialRecursive(n - 1);         // a smaller problem
    }

    static int dive(int depth) {                      // no base case at all
        try {
            return dive(depth + 1);
        } catch (StackOverflowError e) {
            return depth;                             // the deepest frame catches it
        }
    }

    public static void main(String[] args) {
        int wrong = 1;
        for (int i = 2; i <= 13; i++) {
            wrong *= i;
        }
        System.out.println("13! in an int:  " + wrong);
        System.out.println("13! in a long:  " + factorial(13));
        System.out.println("20! recursively: " + factorialRecursive(20));
        try {
            factorial(21);
        } catch (ArithmeticException e) {
            System.out.println("21! fails: " + e.getMessage());
        }
        System.out.println("dive went deeper than 1000 calls: " + (dive(0) > 1000));
    }
}
```

```text output-of="Factorial"
13! in an int:  1932053504
13! in a long:  6227020800
20! recursively: 2432902008176640000
21! fails: long overflow
dive went deeper than 1000 calls: true
```

</details>

<Quiz id="q6" />

**Problem.** Write a method `printFibonacci(int terms)` that prints the first `terms` Fibonacci numbers 0, 1, 1, 2, 3, 5, … on one line and then ends the line. For 0 terms it must print no numbers, and for 1 term only the 0.

> [!SOLUTION] Show solution
>
> 1. Keep two variables, `current = 0` and `next = 1`, that hold two consecutive terms.
> 2. Repeat `terms` times: print `current`, then move one step along the sequence with `sum = current + next`, `current = next` and `next = sum`. Because the loop prints before it advances, 0 terms print nothing and 1 term prints only the 0, with no special cases.
> 3. Call `System.out.println()` after the loop, so that the line ends even when no number was printed.
> 4. Use `long`. The 48th term, 2971215073, is larger than the largest `int`, while a `long` holds the first 93 terms.
> 5. The recursive definition $F(n) = F(n-1) + F(n-2)$ also gives the right numbers, but each call makes two more calls, so the number of calls grows exponentially with $n$; the loop takes $n$ steps. The [C chapter on tree recursion](/recursion-in-c#tree-recursion) counts the calls.

<details><summary>Full program and output: Fibonacci</summary>

```java title="Fibonacci.java"
public class Fibonacci {
    static void printFibonacci(int terms) {
        System.out.print("n = " + terms + ":");
        long current = 0;
        long next = 1;
        for (int i = 0; i < terms; i++) {
            System.out.print(" " + current);
            long sum = current + next;
            current = next;
            next = sum;
        }
        System.out.println();                // end the line, even for n = 0
    }

    public static void main(String[] args) {
        for (int terms : new int[] {0, 1, 2, 10}) {
            printFibonacci(terms);
        }
    }
}
```

```text output-of="Fibonacci"
n = 0:
n = 1: 0
n = 2: 0 1
n = 10: 0 1 1 2 3 5 8 13 21 34
```

</details>

## Reading input with Scanner {#scanner}

`java.util.Scanner`, added in Java 5, reads text and converts it into values. Wrapped around `System.in`, the program's standard input, it reads what the user types: `new Scanner(System.in)`. It keeps the input in a buffer and reads from it in two different ways.

- The token methods `next`, `nextInt`, `nextDouble`, `nextBoolean` and their relatives skip any whitespace first, newlines included, then read one **token** (the characters up to the next whitespace) and convert it. They leave the whitespace after the token, including the newline, in the buffer.
- `nextLine` returns everything from the current position to the end of the line, and consumes the line separator without returning it.

Mixing the two causes the best-known Scanner bug. Run the program below with `25` on the first line of input and `Asha Rao` on the second.

```java title="ScannerTrap.java"
import java.util.Scanner;

public class ScannerTrap {
    public static void main(String[] args) {
        Scanner in = new Scanner(System.in);
        int age = in.nextInt();
        String name = in.nextLine();      // the rest of the first line
        System.out.println("age = " + age + ", name = [" + name + "]");

        name = in.nextLine();             // the second line
        System.out.println("age = " + age + ", name = [" + name + "]");
    }
}
```

The first line it prints is `age = 25, name = []`, and only the second is `age = 25, name = [Asha Rao]`. `nextInt` reads `25` and stops in front of the newline. The first `nextLine` finds that newline straight away and returns the empty rest of the first line; the second `nextLine` reads the name. In an interactive program the symptom is a program that seems to skip the question about the name.

<details><summary>Output</summary>

```text output-of="ScannerTrap"
age = 25, name = []
age = 25, name = [Asha Rao]
```

</details>

![The input as a row of characters: 2, 5, a newline, then A s h a, a space, R a o and a newline. A marker after the 5 shows where the position is after nextInt returns 25. The first nextLine covers only the newline and returns an empty string. The second nextLine covers Asha Rao and its newline and returns Asha Rao.](figures/scanner-buffer.svg)

*Figure 4. nextInt stops in front of the newline; nextLine reads up to and including the next newline.*

There are two fixes. Call `in.nextLine()` once after `nextInt` to throw away the rest of that line. Or read every line with `nextLine` and convert it yourself with `Integer.parseInt(line.trim())`, which keeps the reading line by line throughout.

**Validating input.** When the next token is not a number, `nextInt` throws an `InputMismatchException` and leaves the bad token in the buffer. A loop that catches the exception and calls `nextInt` again sees the same token every time and never ends. The safe pattern asks first. `hasNextInt()` returns `true` if the next token can be read as an `int`, and consumes nothing; if it returns `false`, `next()` reads the bad token and discards it. At the end of the input, `hasNext()` returns `false`, and calling `nextInt` there throws a `NoSuchElementException`, so a robust loop checks `hasNext()` as well. Given the tokens `twelve`, `-3` and `12`, the program below rejects the first two and accepts 12.

<details><summary>Full program and output: reading a valid number</summary>

```java title="ReadCopies.java"
import java.util.Scanner;

public class ReadCopies {
    public static void main(String[] args) {
        Scanner in = new Scanner(System.in);
        int copies = 0;
        while (copies < 1 && in.hasNext()) {
            if (in.hasNextInt()) {
                copies = in.nextInt();
                if (copies < 1) {
                    System.out.println("rejected " + copies + ": ask for at least 1 copy");
                }
            } else {
                String word = in.next();          // consume the bad token
                System.out.println("rejected \"" + word + "\": not a whole number");
            }
        }
        System.out.println("copies = " + copies);
    }
}
```

```text output-of="ReadCopies"
rejected "twelve": not a whole number
rejected -3: ask for at least 1 copy
copies = 12
```

</details>

Two more rules complete the picture. Create one `Scanner` for `System.in` and keep it for the whole program: closing a `Scanner` closes the stream it reads, and `System.in` cannot be opened again. And for input such as `1, 2, 3` on one line, read the line with `nextLine`, split it with `line.split(",")` and trim each piece; the [strings chapter](/arrays-strings-and-stringbuilder-in-java) covers `split`.

<Quiz id="q7" />

## Formatted output with printf {#printf}

`System.out.print` writes its argument as text, and `println` writes a line separator after it. Both take a single argument, and joining values with `+` turns them into one string, following the left-to-right rule of [string concatenation](/java-operators-and-expressions#string-concat). For columns, a fixed number of decimals and padding, `System.out.printf` works like C's `printf`, and it too arrived in Java 5. It takes a **format string** containing **format specifiers**, followed by the values, which it receives through its varargs parameter. Here `title` is `"Dune"`, `copies` is 3 and `fine` is 12.5.

```java id="printf-key"
        System.out.printf("%s: %d copies, fine Rs %.2f%n", title, copies, fine);
        System.out.printf("[%5d] [%-5d] [%05d] [%+d]%n", 42, 42, 42, 42);
        System.out.printf("[%8.3f] [%,d] [%x] [%b] [%c] 100%%%n", Math.PI, 1234567, 255, true, 'J');
        System.out.printf("[%-10s] [%10s]%n", title, title);
        System.out.printf(Locale.GERMANY, "%,d %.2f%n", 1234567, fine);

        String row = String.format("%-6s|%4d|%8.2f|", title, copies, fine);
        System.out.println(row);
        System.out.println("%s has %d copies".formatted(title, copies));
```

```text output-of="PrintfDemo"
Dune: 3 copies, fine Rs 12.50
[   42] [42   ] [00042] [+42]
[   3.142] [1,234,567] [ff] [true] [J] 100%
[Dune      ] [      Dune]
1.234.567 12,50
Dune  |   3|   12.50|
Dune has 3 copies
IllegalFormatConversionException: d != java.lang.Double
```

| Specifier | Prints |
|---|---|
| `%d` | any integer type in decimal, `long` included (Java has no `%ld`) |
| `%x` | an integer in hexadecimal |
| `%f`, `%.2f` | a `float` or `double`, with 6 decimals by default or as many as the precision asks, rounded half up |
| `%s` | any value as text, so `null` prints as `null` |
| `%c`, `%b` | a `char`, a `boolean` |
| `%n`, `%%` | the platform's line separator, a percent sign |

Between the `%` and the conversion letter come optional flags, a width and a precision. `%5d` pads the number with spaces on the left to 5 characters, `%-5d` pads on the right, `%05d` pads with zeros, `%+d` always shows the sign and `%,d` groups the thousands. `%8.3f` prints π with 3 decimals in a field 8 characters wide. `String.format` takes the same arguments and returns the string instead of printing it, and since Java 15 the instance method `formatted` does the same on the format string itself.

Java's `printf` differs from C's in four ways that matter:

- The arguments are checked at run time. A specifier that does not fit its argument throws an exception: `%d` with a `double` throws `IllegalFormatConversionException`, as the last line of the output shows, and a specifier with no argument left throws `MissingFormatArgumentException`. In C both mistakes are undefined behaviour.
- `%n` writes the platform's line separator, which is `\r\n` on Windows, while `\n` in a format string always writes one newline character. `%n` is the better choice in format strings.
- `%d` accepts every integer type and `%f` both floating-point types, so there are no length modifiers.
- Numbers follow the default locale. Under a German locale `%,d` groups with dots and `%.2f` uses a decimal comma, as the fifth line shows. Output meant for other programs can pass `Locale.ROOT` as the first argument of `printf` or `String.format`.

<details><summary>Full program</summary>

```java title="PrintfDemo.java"
import java.util.IllegalFormatConversionException;
import java.util.Locale;

public class PrintfDemo {
    public static void main(String[] args) {
        String title = "Dune";
        int copies = 3;
        double fine = 12.5;

        System.out.printf("%s: %d copies, fine Rs %.2f%n", title, copies, fine);
        System.out.printf("[%5d] [%-5d] [%05d] [%+d]%n", 42, 42, 42, 42);
        System.out.printf("[%8.3f] [%,d] [%x] [%b] [%c] 100%%%n", Math.PI, 1234567, 255, true, 'J');
        System.out.printf("[%-10s] [%10s]%n", title, title);
        System.out.printf(Locale.GERMANY, "%,d %.2f%n", 1234567, fine);

        String row = String.format("%-6s|%4d|%8.2f|", title, copies, fine);
        System.out.println(row);
        System.out.println("%s has %d copies".formatted(title, copies));

        try {
            System.out.printf("%d%n", fine);
        } catch (IllegalFormatConversionException e) {
            System.out.println("IllegalFormatConversionException: " + e.getMessage());
        }
    }
}
```

</details>

<Quiz id="q8" />

## A calculator from the pieces {#calculator}

The last program uses most of this chapter at once. It reads expressions such as `12 / 4` until the input runs out, computes each one with a switch expression, and prints the result with two decimals.

<details><summary>Full program and output: the calculator</summary>

```java title="Calculator.java"
import java.util.Scanner;

public class Calculator {
    static double apply(double left, char operator, double right) {
        return switch (operator) {
            case '+' -> left + right;
            case '-' -> left - right;
            case '*', 'x' -> left * right;
            case '/' -> left / right;
            default -> throw new IllegalArgumentException("unknown operator " + operator);
        };
    }

    public static void main(String[] args) {
        Scanner in = new Scanner(System.in);
        while (in.hasNextDouble()) {
            double left = in.nextDouble();
            char operator = in.next().charAt(0);
            double right = in.nextDouble();
            try {
                double result = apply(left, operator, right);
                System.out.printf("%s %c %s = %.2f%n", left, operator, right, result);
            } catch (IllegalArgumentException e) {
                System.out.println("error: " + e.getMessage());
            }
        }
    }
}
```

```text output-of="Calculator"
12.0 / 4.0 = 3.00
7.0 - 9.5 = -2.50
error: unknown operator ^
1.0 / 0.0 = Infinity
```

</details>

`apply` is a static method whose whole body is one `return` of a switch expression on a `char`. The arm `case '*', 'x'` accepts two spellings of multiplication, and the `default` arm throws, which a switch expression allows because a `throw` produces no value that would need a type. The loop in `main` runs while `hasNextDouble()` sees another number, so it ends cleanly at the end of the input. The three token reads per line work because token methods skip the newline that ends the previous line. For the input `3 ^ 2` the switch throws, and `main` catches the exception and prints the message. For `1 / 0` there is no exception at all: division by zero in `double` arithmetic gives `Infinity` under the IEEE 754 rules described in [know your floats better](/know-your-floats-better), while the same division on `int` values would throw an `ArithmeticException`, as the [operators chapter](/java-operators-and-expressions#arithmetic) showed. `%s` prints each `double` operand as `Double.toString` writes it, which is why 12 appears as `12.0`.

As a last exercise, add `%` for the remainder and `^` for powers with `Math.pow`, and make `apply` reject a division by zero with its own message instead of printing `Infinity`. The [next chapter](/introduction-to-object-oriented-programming-using-java) begins to group data and the methods that work on it into classes.
