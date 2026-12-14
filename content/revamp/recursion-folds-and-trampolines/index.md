---
title: "Recursion, Folds and Trampolines"
slug: "recursion-folds-and-trampolines"
date: "2026-12-14"
updated: "2026-12-14"
description: "Recursive data invites recursive functions, but every pending call costs a stack frame and the JVM does not eliminate tail calls. This chapter writes structural recursion with pattern switch, measures where it overflows, and shows the ways out: loops, trampolines, folds, unfolds and memoization."
tags: [java, recursion, structural-recursion, tail-calls, stack-overflow, trampolines, folds, unfolds, memoization, catamorphisms]
series: "Java"
series_order: 58
teaches: [structural-recursion, no-tail-call-optimization, trampolines, folds, unfolds, memoized-recursion, catamorphisms-and-anamorphisms]
mentions: [recursion-in-java, recursion-vs-iteration, stack-overflow, thread-stacks-and-frames, recursive-adts, record-patterns, guarded-patterns, pattern-dominance, persistent-data-structures, javap-disassembly, reduce, three-argument-reduce, reduction-laws, builtin-gatherers, stream-iterate-generate-builder, memoization, computeifabsent-memoization, fibonacci-call-tree, event-sourcing-as-fold, supplier-as-thunk]
prerequisites: [recursion-in-java, recursive-adts, sealed-interfaces-with-records, record-patterns, reduce]
merged_from: []
---

[Algebraic data types](/algebraic-data-types) ended with types that refer to themselves. A list is either empty or an element followed by a list, and a tree is either a leaf or a node with two subtrees. Functions over such types are recursive almost by necessity, and Java programmers are often taught to be wary of recursion. Both sides have a point. Recursion is the clearest way to say what a function over recursive data does, but on the JVM every call that has not yet returned occupies a stack frame, and the stack is small.

This chapter writes recursive functions that follow the shape of their data, measures where they break, and then shows the ways out: loops, trampolines and folds. Folds turn out to be the idea that connects `Stream.reduce`, the tree fold of the previous chapters and the way a small ledger program computes its balances. Unfolds, memoized recursion and the general names for all of this complete the picture.

**Prerequisites:** [recursion in Java](/java-control-flow-and-methods#recursion) (base case and recursive case), [records](/java-records) and [sealed interfaces](/sealed-types), [record patterns](/record-and-unnamed-patterns) in a `switch`, and [`Stream.reduce`](/stream-terminal-operations#reduce).

## Recursive data, recursive functions {#recursive-data}

A directory holds files and other directories. A type for it says exactly that, and a function that measures a directory says the same thing: the size of a file is its byte count, and the size of a directory is the sum of the sizes of its children.

```java id="tree"
public sealed interface FileTree {
    record File(String name, long bytes) implements FileTree { }

    record Dir(String name, List<FileTree> children)
            implements FileTree {
        public Dir {
            children = List.copyOf(children);
        }
    }

    static long size(FileTree tree) {
        return switch (tree) {
            case File f -> f.bytes();
            case Dir d -> d.children().stream()
                    .mapToLong(FileTree::size)
                    .sum();
        };
    }

    static Stream<String> paths(FileTree tree, String prefix) {
        return switch (tree) {
            case File f -> Stream.of(prefix + f.name());
            case Dir d -> d.children().stream()
                    .flatMap(c -> paths(c, prefix + d.name() + "/"));
        };
    }
}
```

Neither function could be written without calling itself, because neither knows how deep the tree goes. Recursion handles any depth with code that describes only one level. The two functions also show how naturally streams mix with recursion. `size` maps each child to its size by a recursive call and sums the results. `paths` flat-maps each child to the stream of its own paths, so the output of a recursive call becomes the input of a stream operation. The compact constructor of `Dir` copies the list of children with `List.copyOf`, so a tree cannot change after it is built.

The demo builds a small home directory: `notes.txt` of 1,200 bytes, a `photos` directory with `cat.jpg` of 350,000 bytes and a subdirectory holding `sea.jpg` of 420,000 bytes, and an empty directory. `size` returns $1200 + 350000 + 420000 = 771200$ bytes, and `paths` lists the three files with their full paths. The empty directory needs no special case: its stream of children is empty, so it sums to zero and contributes no paths.

<details><summary>The demo and its output</summary>

```java id="tree-use"
    static Dir dir(String name, FileTree... children) {
        return new Dir(name, List.of(children));
    }

    static void main(String[] args) {
        var home = dir("home",
                new File("notes.txt", 1_200),
                dir("photos",
                        new File("cat.jpg", 350_000),
                        dir("2026", new File("sea.jpg", 420_000))),
                dir("empty"));
        System.out.println(size(home) + " bytes");
        paths(home, "").forEach(System.out::println);
    }
}
```

```text id="tree-out" output-of="filetree"
771200 bytes
home/notes.txt
home/photos/cat.jpg
home/photos/2026/sea.jpg
```

</details>

## Structural recursion with pattern switch {#structural}

The rest of the chapter uses a generic list type called `ConsList`, the integer list of the algebraic data types chapter made generic. *Cons* is the traditional name, from Lisp, for an element placed in front of a list. Functions over it follow a recipe called **structural recursion**: write one `switch` case for each alternative of the type, and make a recursive call wherever the type refers to itself.

```java id="cons-core"
public sealed interface ConsList<T> {
    record Nil<T>() implements ConsList<T> {
    }
    record Cons<T>(T head, ConsList<T> tail) implements ConsList<T> {
        public Cons {
            Objects.requireNonNull(tail, "tail");
        }
    }
    static int sum(ConsList<Integer> list) {
        return switch (list) {
            case Nil() -> 0;
            case Cons(var head, var tail) -> head + sum(tail);
        };
    }
    static <T> ConsList<T> append(ConsList<T> xs, ConsList<T> ys) {
        return switch (xs) {
            case Nil() -> ys;                  // ys is shared
            case Cons(var head, var tail) ->
                    new Cons<>(head, append(tail, ys));
        };
    }
}
```

Both records also override `toString` to print a list as its elements in brackets; those lines are left out here. The cases use record patterns (Java 21): `Nil()` matches the empty list, and `Cons(var head, var tail)` matches a cell and takes it apart.

The compiler enforces the first half of the recipe. A `switch` over a sealed type must be exhaustive, so forgetting `Nil` is a compile error. The second half makes the function terminate: each recursive call receives the tail, a strictly smaller list, and every list ends in `Nil`.

These functions read almost like their specifications. The sum of an empty list is 0, and the sum of any other list is its head plus the sum of its tail. `map` has the same shape: `Nil` maps to `Nil`, and a cell maps to a new cell holding `f.apply(head)` in front of the mapped tail. `append` shows a quiet benefit of immutable data. It copies the cells of the first list and ends with the second list itself, so nothing in `ys` is copied, which is safe because neither list can change. This is **structural sharing**, the idea behind [persistent data structures](/immutability-in-java#persistent), and it makes `append` cost time proportional to the length of the first list only. Figure 1 shows it for `[1, 2]` and `[3, 4]`.

![Three rows of list cells. xs holds 1 and 2, ys holds 3 and 4. The result of append(xs, ys) has new copies of the cells 1 and 2, and the copy of 2 points to the first cell of ys, so the cells 3 and 4 are shared.](figures/cons-sharing.svg)

*Figure 1. append copies the two cells of xs and points the copy of the last one at ys, which both lists then share.*

The recipe also works with patterns more than one level deep. A nested record pattern can look at the first two cells at once, which makes rules about neighbours as easy to state as rules about single elements. The function `dedupe` drops each element that equals the one before it, so a list a, a, b, b, b, c becomes a, b, c. Its first case matches a list whose first two elements are equal and recurses on the list without the first of them. Its second case matches any other non-empty list, keeps the head and recurses on the tail.

<details><summary>The dedupe function</summary>

```java id="dedupe"
    /** Drops each element that equals the one before it. */
    static <T> ConsList<T> dedupe(ConsList<T> list) {
        return switch (list) {
            case Cons(var a, Cons(var b, var rest))
                    when a.equals(b) -> dedupe(new Cons<>(b, rest));
            case Cons(var a, var rest) -> new Cons<>(a, dedupe(rest));
            case Nil<T> nil -> nil;
        };
    }
```

</details>

The order of the cases matters. The guarded case must come first, because the unguarded `Cons(var a, var rest)` matches every list that the guarded case matches, and javac rejects a case that an earlier case [dominates](/switch-and-pattern-matching#dominance).

<Quiz id="q1" />

## The stack, and why Java does not eliminate tail calls {#stack}

Every call that has not yet returned owns a **frame** on its [thread's stack](/inside-the-jvm-memory-class-loading-and-gc#frames), which holds its parameters, its local variables and the place to return to; [frames in C](/recursion-in-c#frames) work the same way. `sum` on a list of $n$ elements is $n + 1$ calls deep before the innermost one returns, because each call must wait for the sum of its tail before it can add its head. Figure 2 shows the frames for `[1, 2, 3]`.

![Left: four stacked frames of the recursive sum, from sum([1, 2, 3]) at the bottom, waiting to add 1, up to sum([]) at the top, which returns 0. Right: the loop has one frame whose total goes 0, 1, 3, 6.](figures/stack-frames.svg)

*Figure 2. The recursive sum keeps a frame for every element still waiting to be added; the loop needs one frame.*

The stack has a fixed size, chosen when the thread starts. HotSpot's default is 1 MiB on 64-bit x86 Linux and 2 MiB on 64-bit ARM (Linux and macOS), and the `-Xss` option changes it. When a thread runs out, the JVM throws `StackOverflowError`. It is an `Error` rather than an `Exception`, which says that a program should not normally try to recover from it; a [stack overflow in C](/recursion-in-c#stack-overflow) is undefined behaviour with no catchable error, and on common systems the process is killed by a segmentation fault.

How many frames fit depends on the size of each frame, and that depends on whether the method is still interpreted or already compiled by the JIT compiler. The depth at which a program fails therefore varies from run to run. The demos in this chapter run their recursion on a thread with a deliberately small stack of 256 KiB, so that they fail quickly and at a predictable order of magnitude. The four-argument `Thread` constructor takes the requested stack size as its last argument; its documentation calls the value a request that some platforms ignore, and HotSpot honours it.

With that small stack, the recursive `sum` handles the numbers 1 to 100 and returns 5050, the same call on 1 to 100,000 ends in `StackOverflowError`, and `sumLoop`, which walks down the list with a variable instead of a call per element, returns 5000050000 for the long list.

<details><summary>The small-stack helper, the loop and their output</summary>

```java id="small-stack"
    /** Returns the result, or the name of the error it ended with. */
    public static String run(Supplier<?> work) {
        var outcome = new AtomicReference<String>();
        Runnable task = () -> {
            try {
                outcome.set(String.valueOf(work.get()));
            } catch (StackOverflowError e) {
                outcome.set("StackOverflowError");
            }
        };
        var thread = new Thread(null, task, "small", 256 * 1024);
        thread.start();
        try {
            thread.join();
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
        }
        return outcome.get();
    }
```

```java id="stack-depth"
public class StackDepth {

    static long sumLoop(ConsList<Integer> list) {
        long total = 0;
        while (list instanceof ConsList.Cons<Integer>(var h, var t)) {
            total += h;
            list = t;
        }
        return total;
    }

    public static void main(String[] args) {
        var small = ConsList.range(100);
        var large = ConsList.range(100_000);

        System.out.println("recursive, 100:     "
                + SmallStack.run(() -> ConsList.sum(small)));
        System.out.println("recursive, 100,000: "
                + SmallStack.run(() -> ConsList.sum(large)));
        System.out.println("loop, 100,000:      "
                + SmallStack.run(() -> sumLoop(large)));
    }
}
```

```text id="stack-out" output-of="stackdepth"
recursive, 100:     5050
recursive, 100,000: StackOverflowError
loop, 100,000:      5000050000
```

</details>

### Tail calls {#tail-calls}

Look again at `sum`. After the recursive call returns there is still work to do, namely adding the head, and that pending addition is why each frame must be kept. A function whose recursive call is the last thing it does, with nothing left to do afterwards, is called **tail-recursive**. The usual way to get one is to pass the partial result down in an extra parameter, an **accumulator**. The method `count(n, acc)` in the program below returns `acc` when `n` is 0 and otherwise returns `count(n - 1, acc + 1)`.

When `count` calls itself, its own frame is dead. No variable in it will be read again, and its result is exactly the result of the call it makes. A compiler that notices this can reuse the frame and turn the call into a jump. Many language implementations do exactly that and call it **tail-call optimization**. It is the reason why Scheme, Haskell and Scala programmers write loops as recursion without a second thought.

Java makes no such promise, and it is easy to check that HotSpot does not do it either. The program below calls `count(100_000, 0)` on the small stack, catches the error and checks the method name of every frame recorded in it. Then it runs the JDK's own `javap` on its own class file, through `ToolProvider` so that the output can be captured, and prints the bytecode of `count`.

<details><summary>Full program and its output</summary>

```java id="notail"
package vf.ch33;

import java.io.ByteArrayOutputStream;
import java.io.PrintStream;
import java.nio.file.Path;
import java.util.Arrays;
import java.util.spi.ToolProvider;

public class NoTailCalls {

    /** Tail-recursive: the call is the very last thing it does. */
    static long count(long n, long acc) {
        return n == 0 ? acc : count(n - 1, acc + 1);
    }

    public static void main(String[] args) throws Exception {
        var outcome = SmallStack.run(() -> {
            try {
                return count(100_000, 0);
            } catch (StackOverflowError e) {
                StackTraceElement[] frames = e.getStackTrace();
                boolean allCount = Arrays.stream(frames)
                        .allMatch(f -> f.getMethodName()
                                        .equals("count"));
                return "overflow; " + frames.length
                        + " frames recorded, all count: " + allCount;
            }
        });
        System.out.println(outcome);

        var classes = Path.of(NoTailCalls.class.getProtectionDomain()
                .getCodeSource().getLocation().toURI());
        var bytes = new ByteArrayOutputStream();
        ToolProvider.findFirst("javap").orElseThrow().run(
                new PrintStream(bytes), System.err,
                "-c", "-cp", classes.toString(), "vf.ch33.NoTailCalls");
        bytes.toString().lines()
                .dropWhile(line -> !line.contains("long count("))
                .takeWhile(line -> !line.isBlank())
                .forEach(System.out::println);
    }
}
```

```text id="notail-out" output-of="notailcalls"
overflow; 1024 frames recorded, all count: true
  static long count(long, long);
    Code:
         0: lload_0
         1: lconst_0
         2: lcmp
         3: ifne          10
         6: lload_2
         7: goto          19
        10: lload_0
        11: lconst_1
        12: lsub
        13: lload_2
        14: lconst_1
        15: ladd
        16: invokestatic  #7                  // Method count:(JJ)J
        19: lreturn
```

</details>

The stack overflows, and every frame recorded in the error is a frame of `count`. There are 1,024 of them because HotSpot records at most 1,024 frames in a stack trace by default. None was reused. The demo alone cannot show whether the JIT compiler had compiled `count` before the overflow, but that would make no difference: neither of HotSpot's JIT compilers eliminates tail calls. The bytecode shows why `javac` cannot help either. At offset 16 there is an ordinary `invokestatic` of `count`, followed by `lreturn`. The JVM has no instruction that means "call and replace my frame", and `javac` does not rewrite self-calls into a `goto`. [Lambdas under the hood](/lambdas-under-the-hood#javap) explains how to read such a listing.

> [!DEEPER] Going deeper
> The Java Virtual Machine Specification does not require tail calls to be eliminated, and HotSpot does not eliminate them in the interpreter or in either JIT compiler. The reasons usually given are practical. Stack traces, debuggers and profilers show every active call. Some JDK code has inspected its callers' frames, for example to decide which permissions applied under the old Security Manager. And a program whose correctness depended on an optimization would behave differently on different JVMs. Other JVM languages cope in their compilers. Scala turns a method that cannot be overridden and calls itself in tail position into a loop, and its `@tailrec` annotation makes it a compile error when it cannot. Kotlin turns a function marked `tailrec` into a loop and warns when a recursive call is not in tail position. Calls between different functions, such as two mutually recursive ones, remain ordinary calls in both languages.

So in Java, accumulators alone do not help. The honest options for deep recursion are these:

- Write the loop by hand, as `sumLoop` does.
- Use a data structure that is not deep. A balanced tree of $n$ elements is only about $\log_2 n$ levels deep, so a million elements need about 20 levels.
- Run on a thread with a larger stack, which only moves the limit.
- Build the loop once, generically, and let recursive-looking code run on it. This last option is the subject of the next section.

<Quiz id="q2" />

## Trampolines {#trampolines}

A **trampoline** makes a tail-recursive function return a description of its next step instead of taking the step. A loop outside the function takes the steps one after another, so the stack never grows. The description is a small algebraic data type: a computation is either done, with a value, or has more to do, given as a `Supplier` of the next step. A supplier used this way is a *thunk*, a computation packaged to run later; [laziness and memoization](/laziness-and-memoization#thunks) returns to them.

```java id="tailcall"
/** A computation that is either finished or has one more step. */
public sealed interface TailCall<T> {

    record Done<T>(T value) implements TailCall<T> { }

    record More<T>(Supplier<TailCall<T>> next)
            implements TailCall<T> { }

    static <T> TailCall<T> done(T value) {
        return new Done<>(value);
    }

    static <T> TailCall<T> more(Supplier<TailCall<T>> next) {
        return new More<>(next);
    }

    /** The trampoline: bounce until done, in constant stack. */
    default T run() {
        TailCall<T> step = this;
        while (true) {
            switch (step) {
                case Done<T>(var value) -> {
                    return value;
                }
                case More<T>(var next) -> step = next.get();
            }
        }
    }
}
```

`run` is the trampoline itself. Each `More` bounces back to the loop, which calls its supplier to get the next step. That call returns before the next one begins, so at most one frame of the user's function is on the stack at any time. Converting a tail-recursive function is mechanical: return `done(x)` where it returned `x`, and wrap the recursive call in `more(() -> ...)`.

```java id="tramp"
    static TailCall<Long> sum(ConsList<Integer> list, long acc) {
        return switch (list) {
            case Nil<Integer>() -> done(acc);
            case Cons<Integer>(var head, var tail) ->
                    more(() -> sum(tail, acc + head));
        };
    }

    static TailCall<Boolean> isEven(long n) {
        return n == 0 ? done(true) : more(() -> isOdd(n - 1));
    }

    static TailCall<Boolean> isOdd(long n) {
        return n == 0 ? done(false) : more(() -> isEven(n - 1));
    }
```

Figure 3 traces `sum` on `[1, 2, 3]`. Calling `sum(list, 0)` does no adding at all: it returns a `More` at once. `run` calls the supplier, which calls `sum` on the tail with the accumulator 1, which again returns at once, and so on until `Done(6)`.

![Four rows. sum([1, 2, 3], 0) returns More; run calls get, which calls sum([2, 3], 1), which returns More; then sum([3], 3) returns More; finally sum([], 6) returns Done(6).](figures/trampoline.svg)

*Figure 3. Each call of sum returns a step before the loop in run() asks for the next one, so the calls never nest.*

Trampolines also handle something that even Scala's `@tailrec` cannot: tail calls between different functions. The classic, deliberately silly, example decides whether a number is even by mutual recursion. Zero is even, and any other number is even exactly when its predecessor is odd. Both functions run a million steps on the same 256 KiB stack that failed at 100,000 nested calls, and the stack never grows: the trampolined sum of 1 to 1,000,000 is 500000500000, and `isEven(1_000_001)` is false.

<details><summary>The demo and its output</summary>

```java id="tramp-demo"
        var million = ConsList.range(1_000_000);
        System.out.println("sum:  " + SmallStack.run(
                () -> sum(million, 0).run()));
        System.out.println("even: " + SmallStack.run(
                () -> isEven(1_000_001).run()));
```

```text id="tramp-out" output-of="trampolined"
sum:  500000500000
even: false
```

</details>

The price is an allocation per step, a `More` record and a lambda that captures the arguments, plus a call through an interface. A trampoline is therefore slower than a loop. It pays off when the recursive formulation is much clearer than the loop, typically for mutual recursion or for state machines that hand control from one function to another.

Recursion that is not in tail position, such as the plain `sum`, needs one more step. Either add an accumulator first, as the trampolined `sum` does, or give `TailCall` a third record that means "run this computation, then continue with its result" and let `run` keep the pending continuations on an explicit stack on the heap. The second way is how functional libraries make arbitrary recursion stack-safe, and the extra record is usually called `FlatMap`.

<Quiz id="q3" />

## Folds {#folds}

Look back at `sum`, `map` and `append`. They share one skeleton: a value for the empty list, and a way to combine the head with the result for the tail. Take those two parts as parameters, and the skeleton becomes a single reusable function, the **fold**. There are two folds, because a list can be combined from either end. In `ConsList` they are default methods:

```java id="folds"
    /** Combines from the left: f(f(f(zero, x1), x2), x3). */
    default <B> B foldLeft(B zero,
                           BiFunction<B, ? super T, B> f) {
        B acc = zero;
        ConsList<T> rest = this;
        while (rest instanceof Cons(var head, var tail)) {
            acc = f.apply(acc, head);
            rest = tail;
        }
        return acc;
    }

    /** Combines from the right: f(x1, f(x2, f(x3, zero))). */
    default <B> B foldRight(B zero,
                            BiFunction<? super T, B, B> f) {
        return switch (this) {
            case Nil() -> zero;
            case Cons(var head, var tail) ->
                    f.apply(head, tail.foldRight(zero, f));
        };
    }
```

`foldLeft` starts with `zero` and combines it with each element in turn, front to back. It is a loop with an accumulator, and its `while` condition uses a record pattern in `instanceof` to take each cell apart. `foldRight` is the structural recursion of the previous sections with the two parts filled in. With an operation that is not associative, the direction shows in the result. Subtraction starting from 0 on `[1, 2, 3]` groups like this:

$$
\begin{aligned}
\text{foldLeft:}\quad & ((0 - 1) - 2) - 3 = -6\\
\text{foldRight:}\quad & 1 - (2 - (3 - 0)) = 2
\end{aligned}
$$

![Two expression trees. foldLeft leans left: 0 minus 1 first, then minus 2, then minus 3, giving -6. foldRight leans right: 3 minus 0 first, then 2 minus that, then 1 minus that, giving 2.](figures/fold-direction.svg)

*Figure 4. The same list and operation, folded from the left and from the right.*

Almost every function over a list is a fold. The length is a left fold from 0 that ignores the elements, `(n, _) -> n + 1`, where `_` is an unnamed variable (Java 22). Reversing is a left fold that conses each element onto the front of the accumulator, starting from the empty list. `map` is a right fold that rebuilds the list with new heads. On `[1, 2, 3]` these give the length 3, the sum 6, the reversed list `[3, 2, 1]` and the squares `[1, 4, 9]`.

### Folds in the JDK {#jdk-folds}

Java's lists have no fold method, but both folds are short to write for any `Iterable` and `List`. A left fold is the enhanced `for` loop with an accumulator. A right fold over a `java.util.List` needs no recursion at all, because a `ListIterator` started at the end can walk the list backwards with `hasPrevious` and `previous`.

Streams have folds too, under other names. `Stream.reduce` with an identity and one operator (Java 8) is a fold whose operation must be associative and whose identity must really be an identity, because a parallel stream may split the work and combine the pieces in any grouping; [the reduction laws](/stream-terminal-operations#laws) spell this out, and [monoids](/monoids-functors-monads#monoids) give the pattern its name. The three-argument `reduce` lifts the restriction on types. Its accumulator has the shape of a left fold, from an accumulated `U` and an element to a new `U`, and the combiner joins partial results. The contract still asks for an associative accumulator, an identity for the combiner, and a combiner that agrees with the accumulator, because the stream may be parallel. The gatherer `Gatherers.fold` (Java 24) is a true left fold: sequential, with no combiner, and with the result as a one-element stream ([stream gatherers](/stream-gatherers#fold-scan) introduces it).

On the words `"fold"`, `"the"` and `"list"`, the demo counts the letters with the three-argument `reduce` ($4 + 3 + 4 = 11$), collects the initials with `Gatherers.fold` (`"ftl"`), and reverses the order of the words with the backwards right fold (`"list the fold"`).

The last two lines of its output are the catch. On the numbers 1 to 100,000 and the small stack, `foldLeft` returns the sum 5000050000 because it is a loop, while `ConsList.foldRight` is structural recursion and overflows. For a cons list, the stack-safe way to fold from the right is to reverse the list with `foldLeft` and then fold the reversed list from the left with the arguments of `f` swapped. That costs one copy of the list and gives the same result.

<details><summary>The JDK folds, the demo and its output</summary>

```java id="jdk-folds-src"
    public static <T, B> B foldLeft(Iterable<? extends T> items, B zero,
                                    BiFunction<B, ? super T, B> f) {
        B acc = zero;
        for (T item : items) {
            acc = f.apply(acc, item);
        }
        return acc;
    }

    /** Walks backwards, so it needs no stack at all. */
    public static <T, B> B foldRight(List<? extends T> items, B zero,
                                     BiFunction<? super T, B, B> f) {
        B acc = zero;
        ListIterator<? extends T> it = items.listIterator(items.size());
        while (it.hasPrevious()) {
            acc = f.apply(it.previous(), acc);
        }
        return acc;
    }
```

```java id="fold-demo"
        var xs = ConsList.of(1, 2, 3);
        System.out.println(xs.foldLeft("0",
                (acc, x) -> "(" + acc + " - " + x + ")"));
        System.out.println(xs.foldRight("0",
                (x, acc) -> "(" + x + " - " + acc + ")"));
        System.out.println(xs.foldLeft(0, (acc, x) -> acc - x) + " vs "
                + xs.foldRight(0, (x, acc) -> x - acc));

        int length = xs.foldLeft(0, (n, _) -> n + 1);
        int sum = xs.foldLeft(0, Integer::sum);
        ConsList<Integer> reversed = xs.foldLeft(ConsList.empty(),
                (acc, x) -> new Cons<>(x, acc));
        ConsList<Integer> squares = xs.foldRight(ConsList.empty(),
                (x, acc) -> new Cons<>(x * x, acc));
        System.out.println(length + " " + sum + " " + reversed + " "
                + squares);

        List<String> words = List.of("fold", "the", "list");
        int letters = words.stream()
                .reduce(0, (n, w) -> n + w.length(), Integer::sum);
        String initials = words.stream()
                .gather(Gatherers.fold(() -> "",
                        (acc, w) -> acc + w.charAt(0)))
                .findFirst().orElseThrow();
        String backwards = Folds.foldRight(words, "",
                (w, acc) -> acc.isEmpty() ? w : acc + " " + w);
        System.out.println(letters + " " + initials + " " + backwards);

        var large = ConsList.range(100_000);
        System.out.println("foldLeft:  " + SmallStack.run(
                () -> large.foldLeft(0L, (acc, x) -> acc + x)));
        System.out.println("foldRight: " + SmallStack.run(
                () -> large.foldRight(0L, (x, acc) -> x + acc)));
```

```text id="fold-out" output-of="folddemo"
(((0 - 1) - 2) - 3)
(1 - (2 - (3 - 0)))
-6 vs 2
3 6 [3, 2, 1] [1, 4, 9]
11 ftl list the fold
foldLeft:  5000050000
foldRight: StackOverflowError
```

</details>

<Quiz id="q4" />

## Unfolds {#unfolds}

A fold consumes a structure and produces a value. Its mirror image, the **unfold**, starts from a value, the **seed**, and produces a structure. At each step a function looks at the seed and either stops, or produces one element together with the seed for the rest.

```java id="unfold"
    /** One step of an unfold: an element, and the seed for the rest. */
    record Step<T, S>(T value, S next) { }

    static <T, S> ConsList<T> unfold(
            S seed, Function<S, Optional<Step<T, S>>> step) {
        List<T> out = new ArrayList<>();
        Optional<Step<T, S>> s = step.apply(seed);
        while (s.isPresent()) {
            out.add(s.get().value());
            s = step.apply(s.get().next());
        }
        return ConsList.fromList(out);
    }

    static ConsList<Integer> digits(int n) {
        return unfold(n, k -> k == 0
                ? Optional.empty()
                : Optional.of(new Step<>(k % 10, k / 10)));
    }
```

Splitting a number into its decimal digits is an unfold. The seed is the number, each step produces the last digit and the number without it, and the process stops at 0. The digits of 2026 come out least significant first, as `[6, 2, 0, 2]`, which is the order in which the arithmetic finds them. Folding them with `Integer::sum` gives the digit sum $6 + 2 + 0 + 2 = 10$.

Java has had an unfold since Java 8, without the name. `Stream.iterate(seed, next)` produces the seed, then `next` applied to it, and so on forever. The three-argument form added in Java 9, `Stream.iterate(seed, hasNext, next)`, stops as soon as the predicate fails, like a `for` loop. Starting from 27 and following the Collatz rule (halve an even number, replace an odd number $n$ by $3n + 1$), the stream reaches 1 after 111 steps. The predicate `n != 1` leaves out the final 1, so `count()` gives exactly the number of steps.

What `iterate` cannot do is separate the state from the element. For Fibonacci numbers the state must carry two numbers, so the demo iterates over a small local record `Fib(a, b)`, maps each state to its `a` afterwards, and prints the first 12 Fibonacci numbers, from 0 to 89.

<details><summary>The demo and its output</summary>

```java id="unfold-demo"
        System.out.println(digits(2026));
        System.out.println("digit sum: "
                + digits(2026).foldLeft(0, Integer::sum));

        // Stream.iterate(seed, hasNext, next) is an unfold, too
        System.out.println(Stream.iterate(27, n -> n != 1,
                        n -> n % 2 == 0 ? n / 2 : 3 * n + 1)
                .count() + " Collatz steps from 27");

        record Fib(long a, long b) { }
        System.out.println(Stream.iterate(new Fib(0, 1),
                        f -> new Fib(f.b(), f.a() + f.b()))
                .map(Fib::a)
                .limit(12)
                .toList());
```

```text id="unfold-out" output-of="unfolds"
[6, 2, 0, 2]
digit sum: 10
111 Collatz steps from 27
[0, 1, 1, 2, 3, 5, 8, 13, 21, 34, 55, 89]
```

</details>

<Quiz id="q5" />

## Memoized recursion {#memoized}

Some recursive definitions are clear and catastrophically slow. The Fibonacci numbers are the standard example, and [the call tree in C](/recursion-in-c#tree-recursion) draws why: each call makes two more, and the same small values are computed again and again. **Memoization** fixes this by remembering each result the first time it is computed, in a map from argument to result. The function stays pure from the outside, because the same argument still gives the same result, only faster the second time.

```java id="memo"
    static BigInteger fib(int n) {
        calls++;
        return n < 2 ? BigInteger.valueOf(n)
                     : fib(n - 1).add(fib(n - 2));
    }

    static BigInteger fibMemo(int n, Map<Integer, BigInteger> memo) {
        calls++;
        if (n < 2) {
            return BigInteger.valueOf(n);
        }
        BigInteger known = memo.get(n);
        if (known != null) {
            return known;
        }
        BigInteger result = fibMemo(n - 1, memo)
                .add(fibMemo(n - 2, memo));
        memo.put(n, result);
        return result;
    }
```

The static counter `calls` makes the difference concrete. The naive `fib(30)` returns 832040 after 2,692,537 calls, while `fibMemo(90)` with an empty map returns 2880067194370816120 after 179 calls.

Both counts follow from the shape of the call tree. Every call of the naive `fib` is either a leaf ($n < 2$) or makes exactly two calls, so its call tree is a full binary tree, and a full binary tree with $L$ leaves has $2L - 1$ nodes. The number of leaves satisfies $L(n) = L(n-1) + L(n-2)$ with $L(0) = L(1) = 1$, so $L(n) = F(n+1)$, and

$$
\begin{aligned}
\text{calls}(30) &= 2F(31) - 1\\
&= 2 \cdot 1346269 - 1 = 2692537.
\end{aligned}
$$

The memoized version goes straight down the chain `fibMemo(90)`, `fibMemo(89)` and so on to `fibMemo(1)`, which is 90 calls. On the way back up, each call from $n = 90$ down to $n = 2$ makes its second call, `fibMemo(n - 2)`, which finds its value in the map or is a base case: 89 more calls. That gives $90 + 89 = 179$ calls, or $2n - 1$ in general.

The shorter version with `Map.computeIfAbsent` looks designed for this, and it is broken. The mapping function given to `computeIfAbsent` must not modify the map, a recursive memoized function does exactly that, and since Java 9 `HashMap` detects it and throws `ConcurrentModificationException`, as the last line of the demo's output shows. [Composing functions](/composing-functions#memoization) explains this trap in detail. The fix is what `fibMemo` does: an explicit `get` before the recursion and a `put` after it.

<details><summary>The broken version, the demo and its output</summary>

```java id="memo-broken"
    static BigInteger fibBroken(int n, Map<Integer, BigInteger> memo) {
        if (n < 2) {
            return BigInteger.valueOf(n);
        }
        return memo.computeIfAbsent(n, k -> fibBroken(k - 1, memo)
                .add(fibBroken(k - 2, memo)));
    }
```

```java id="memo-demo"
        calls = 0;
        System.out.println("fib(30) = " + fib(30) + " in "
                + calls + " calls");
        calls = 0;
        System.out.println("fib(90) = " + fibMemo(90, new HashMap<>())
                + " in " + calls + " calls");
        try {
            fibBroken(30, new HashMap<>());
        } catch (RuntimeException e) {
            System.out.println("computeIfAbsent: " + e);
        }
```

```text id="memo-out" output-of="memofib"
fib(30) = 832040 in 2692537 calls
fib(90) = 2880067194370816120 in 179 calls
computeIfAbsent: java.util.ConcurrentModificationException
```

</details>

Memoization removes the repeated work but leaves the depth as it was. On its first call `fibMemo(n)` still recurses $n$ levels deep, so a large enough $n$ overflows the stack. For Fibonacci the real answer is a loop over two variables, or the `Stream.iterate` of the previous section. Memoization shines on problems whose subproblems overlap irregularly, such as counting paths through a grid (the exercise at the end of this chapter) or the edit distance between two strings. That is [dynamic programming](/backtracking-and-dynamic-programming) seen from the top down. Memoizing single values as well as functions, including safely across threads, is the subject of the next chapter, [laziness and memoization](/laziness-and-memoization).

<Quiz id="q6" />

<Quiz id="q7" />

## Catamorphisms and anamorphisms {#morphisms}

The fold of a list replaces its constructors. In `Cons(1, Cons(2, Nil()))`, replace every `Cons` with a function `f` and `Nil` with `zero`, and the result is `f(1, f(2, zero))`, which is exactly what `foldRight(zero, f)` computes (Figure 5). The same idea works for any algebraic data type. A tree fold, such as the generic `Tree.fold` of the [algebraic data types chapter](/algebraic-data-types), replaces every leaf with one function and every branch with another. Functional programmers call this generalized fold a **catamorphism**, from the Greek *kata*, "downwards": one function per constructor, with the recursion written once.

![Top row: Cons(1, …) points to Cons(2, …), which points to Nil(). Dashed arrows lead down to the bottom row: f(1, …) points to f(2, …), which points to zero. Below: foldRight(zero, f) = f(1, f(2, zero)).](figures/replace-constructors.svg)

*Figure 5. foldRight replaces each Cons with f and the final Nil with zero.*

The unfold is the dual, an **anamorphism**, from *ana*, "upwards". Instead of one function per constructor that consumes it, a single function of the seed chooses a constructor and supplies its fields. In `digits`, an empty `Optional` chooses `Nil`, and a `Step` chooses `Cons` with its head and the seed for its tail. An unfold followed by a fold, such as the digit sum above, is a **hylomorphism**. A good implementation can fuse the two so that the intermediate structure is never built, in the way a stream pipeline from `Stream.iterate` to `reduce` never stores its sequence. The [glossary of monoids, functors and monads](/monoids-functors-monads#glossary) lists these names next to their JDK methods.

The practical content of the names is a design rule. For each recursive type you own, write its fold once, and write the other operations in terms of it. Their recursion is then in one place, which is also the one place that has to be made stack-safe. `FileTree.size` is an example: it is the fold that replaces each `File` with its byte count and each `Dir` with the sum of its children's results.

## A ledger as a left fold {#ledger}

Folds are just as useful in ordinary programs as in list libraries. Consider a small ledger program that records financial entries: transactions that move money between accounts, balance assertions that state what an account should hold on a date, price directives and comments. The entries form a sealed interface, and each transaction carries a status that is pending, cleared, reconciled or voided. The question "what does the ledger know after reading its entries?" has the shape of a left fold.

The first step is to name the accumulator. A `LedgerState` record holds the balances, as a map from account and currency to an amount, and the list of assertion results so far. Its compact constructor copies both, so a state never changes, and the empty state is the `zero` of the fold. The second step is the combining function, from a state and one more entry to the next state:

```java id="apply"
    /** One step of the fold: the state after one more entry. */
    public LedgerState apply(Entry entry) {
        return switch (entry) {
            case Transaction t when !t.counts() -> this;
            case Transaction t -> post(t);
            case BalanceAssertion a -> record(check(a));
            case PriceDirective _, Comment _ -> this;
        };
    }

    public static LedgerState of(List<Entry> entries) {
        return Folds.foldLeft(entries, EMPTY, LedgerState::apply);
    }
```

All the rules live in this one `switch`. Voided transactions do not count and change nothing, other transactions post their amounts, assertions are checked against the balances so far and their outcome is recorded, and prices and comments are ignored. The helpers build new states rather than changing the current one: `post` copies the balances and merges each posting into the copy, `check` compares an asserted balance with the balance so far, and `record` appends the result to a copy of the list. The state of a whole ledger is then the left fold `of`, from the empty state.

The demo ledger for March has a comment, a salary of 2500.00 EUR paid into checking, a market purchase of 42.50 EUR that is still pending, and a duplicate import of the same purchase that has been voided. Three assertions follow: checking should hold 2457.50 EUR, food should hold 40.00 EUR, and savings should hold 100.00 EUR. The fold gives checking $2500.00 - 42.50 = 2457.50$, so the first assertion holds. Food holds 42.50, so the second fails, and savings never appeared in a transaction, so the third names an unknown account.

Because `apply` has the shape of an accumulator, the JDK's own folds accept it unchanged. The three-argument `reduce` needs a combiner, and a ledger cannot provide a meaningful one: two states computed from two halves of the entries cannot be merged, because an assertion in the second half must see the balances of the first. The demo's combiner therefore throws `UnsupportedOperationException`. On a sequential stream the JDK's implementation never calls the combiner, so the demo works, but it relies on that implementation detail: `apply` is not associative, so this use breaks the contract of `reduce`. `Gatherers.fold` needs no combiner, makes no such demand, and is the honest choice. All three folds give the same state.

Replacing `Gatherers.fold` with `Gatherers.scan` yields every intermediate state instead of only the last one, which gives the history of any balance for free. For the checking account, the seven entries give 0.00 after the comment, 2500.00 after the salary, and 2457.50 from the pending purchase on; the voided duplicate and the three assertions leave it unchanged.

<details><summary>The demo and its output</summary>

```java id="ledger-demo"
        LedgerState state = LedgerState.of(entries);
        state.balances().entrySet().stream()
                .sorted(Comparator.comparing(e -> e.getKey().account()))
                .forEach(e -> System.out.println(
                        e.getKey().account() + " " + e.getValue()));
        state.results().forEach(r -> System.out.println(render(r)));

        LedgerState viaReduce = entries.stream().reduce(
                LedgerState.EMPTY, LedgerState::apply,
                LedgerState::sequentialOnly);
        LedgerState viaGather = entries.stream()
                .gather(Gatherers.fold(() -> LedgerState.EMPTY,
                                       LedgerState::apply))
                .findFirst().orElseThrow();
        System.out.println("same state three ways: "
                + (state.equals(viaReduce) && state.equals(viaGather)));

        var checking = new Account("Assets:Checking");
        System.out.println(entries.stream()
                .gather(Gatherers.scan(() -> LedgerState.EMPTY,
                                       LedgerState::apply))
                .map(s -> s.balance(checking, EUR).amount())
                .toList());
```

```text id="ledger-out" output-of="ledgerfolddemo"
Assets:Checking 2457.50 EUR
Expenses:Food 42.50 EUR
Income:Salary -2500.00 EUR
ok    Assets:Checking
FAIL  Expenses:Food: 40.00 EUR expected, 42.50 EUR
???   Assets:Savings
same state three ways: true
[0.00, 2500.00, 2457.50, 2457.50, 2457.50, 2457.50, 2457.50]
```

</details>

This pattern, the state as a fold over what happened, is the core of **event sourcing**: store the events and compute what is true by folding over them. Any past state can be recomputed, the history is an audit trail, and a bug in `apply` can be fixed and the history replayed. [Functional architecture](/functional-architecture#event-sourcing) builds a whole application around it.

<Quiz id="q8" />

## Choosing a recursion strategy {#choosing}

Each technique of this chapter fits a different situation.

| Situation | Approach |
|---|---|
| shallow data: balanced trees, JSON documents, syntax trees | structural recursion with a pattern `switch` |
| long linear data | a loop, or `foldLeft` |
| deep or mutual recursion that reads best as recursion | a trampoline |
| overlapping subproblems | memoization with explicit `get` and `put` |
| generating a sequence from a seed | an unfold, such as `Stream.iterate` |
| state that evolves with each record | a left fold of an `apply` function |

The JDK's own folds and unfold, with the release that brought each:

| Method | Since | What it is |
|---|---|---|
| `Stream.reduce(identity, op)` | Java 8 | a fold with an associative operation and a true identity |
| `Stream.reduce(identity, acc, combiner)` | Java 8 | a left-fold accumulator plus a combiner for parallel runs |
| `Gatherers.fold(initial, f)` | Java 24 | a sequential left fold |
| `Stream.iterate(seed, hasNext, next)` | Java 9 | an unfold that stops when the predicate fails |

**Exercise.** A walker on a grid must make 12 moves to the right and 12 moves down, in any order. The number of paths satisfies $P(r, d) = P(r - 1, d) + P(r, d - 1)$, with exactly 1 path when either count is 0. How many paths are there? How many calls does the naive recursion make? How many calls does a version make that is memoized in a map keyed by a record `Cell(right, down)`, and that checks the map after the base case, as `fibMemo` does?

> [!SOLUTION] Show solution
>
> 1. A path is a sequence of 24 moves of which 12 go right, so the number of paths is a binomial coefficient:
>
>    $$
>    P(12, 12) = \binom{24}{12} = 2704156.
>    $$
>
> 2. Every naive call is either a base case, which returns 1, or makes exactly two calls and adds their results. The call tree is therefore a full binary tree whose leaves each contribute 1 to the result, so it has $L = 2704156$ leaves and
>
>    $$
>    2L - 1 = 5408311 \text{ calls.}
>    $$
>
> 3. With the map, each interior cell $(r, d)$ with $1 \le r \le 12$ and $1 \le d \le 12$ is computed once, and computing it makes two calls. Every call except the first is made by such a computation, so there are
>
>    $$
>    1 + 2 \cdot 12 \cdot 12 = 289 \text{ calls.}
>    $$
>
> 4. The counts differ by a factor of about 18700, while the depth of both versions is the same: at most $12 + 12$ nested calls, which is far from any stack limit.
>
> <details><summary>Full program</summary>
>
> ```java title="GridPaths.java"
> import java.util.HashMap;
> import java.util.Map;
>
> public class GridPaths {
>     record Cell(int right, int down) { }
>
>     static long calls;
>
>     static long naive(int right, int down) {
>         calls++;
>         if (right == 0 || down == 0) {
>             return 1;
>         }
>         return naive(right - 1, down) + naive(right, down - 1);
>     }
>
>     static long memo(int right, int down, Map<Cell, Long> known) {
>         calls++;
>         if (right == 0 || down == 0) {
>             return 1;
>         }
>         Cell key = new Cell(right, down);
>         Long cached = known.get(key);
>         if (cached != null) {
>             return cached;
>         }
>         long paths = memo(right - 1, down, known) + memo(right, down - 1, known);
>         known.put(key, paths);
>         return paths;
>     }
>
>     public static void main(String[] args) {
>         calls = 0;
>         long slow = naive(12, 12);
>         System.out.println("naive:    " + slow + " paths in " + calls + " calls");
>         calls = 0;
>         long fast = memo(12, 12, new HashMap<>());
>         System.out.println("memoized: " + fast + " paths in " + calls + " calls");
>     }
> }
> ```
>
> ```text output-of="GridPaths"
> naive:    2704156 paths in 5408311 calls
> memoized: 2704156 paths in 289 calls
> ```
>
> </details>
