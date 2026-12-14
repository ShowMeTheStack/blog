---
title: "Inside the JVM: Memory Areas, Class Loading and Garbage Collection"
slug: "inside-the-jvm-memory-class-loading-and-gc"
date: "2026-12-14"
updated: "2026-12-14"
description: "Where a running Java program keeps its frames, objects, classes and compiled code, how a class is loaded, linked and initialized, and how the garbage collector decides what to reclaim. The chapter also covers the JDK 25 collectors, reference types, Cleaner, OutOfMemoryError and memory leaks."
tags: [java, jvm, memory, class-loading, garbage-collection, g1, zgc, references, jit]
series: "Java"
series_order: 30
teaches: [jvm-runtime-data-areas, thread-stacks-and-frames, heap-and-object-layout, metaspace, class-loading-linking-initialization, gc-roots-and-reachability, generational-gc, gc-algorithms-g1-zgc, gc-logging-and-tuning-basics, reference-types-soft-weak-phantom, cleaner-vs-finalize, outofmemoryerror-kinds, jit-compilation-tiers]
mentions: [garbage-collection-intro, class-initialization-timing, classloader-delegation-model, classloader-leaks-and-unloading, process-memory-layout, virtual-memory-intuition, string-pool-intern, try-with-resources, direct-vs-heap-buffers, weakhashmap-identityhashmap, threadlocal-problems, inner-class-memory-leaks, bytecode-and-class-files, lambda-cost-and-escape-analysis, memory-leak, jit]
prerequisites: [garbage-collection-intro, class-initialization-timing, static-fields-and-methods, try-with-resources]
merged_from: []
---

A Java program never calls `free`, yet it can still run out of memory, leak, or pause for a long time while the collector works. Interviewers ask about these things often: the difference between the stack and the heap, what replaced PermGen, how the collector decides what is garbage, how G1 differs from ZGC. This chapter opens up the JVM far enough to answer such questions. It describes where a running program keeps its data, how a class gets from a class file into memory, how the collectors find and reclaim garbage, and which errors appear when one of the memory areas fills up.

**Prerequisites:** [garbage collection basics](/basics-of-java-for-c-programmers#gc) for roots and reachability, and [class initialization](/introduction-to-classes-objects-in-java#class-init) for when static initializers run. The examples use HotSpot, the JVM in the OpenJDK builds, on a 64-bit machine.

## The run-time data areas {#data-areas}

The Java Virtual Machine Specification describes the memory of a running program as a set of **run-time data areas**. Some belong to one thread and are created with it. The others are shared by all threads and live as long as the JVM.

- **Per thread:** a **PC register** that holds the address of the bytecode instruction the thread executes next, a **JVM stack** of frames, one frame per method call that has not returned, and a **native method stack** for methods written in C.
- **Shared:** the **heap**, where every object and every array lives, the **method area**, which holds the classes themselves, and in HotSpot a **code cache** for machine code produced by the just-in-time (JIT) compiler. HotSpot implements the method area as **metaspace**.

A small program shows what goes where. It computes a fine of 5 rupees a day for a book that is 3 days late, records the result in a static list, and then computes the fine again for the array's second slot.

```java title="WhereItLives.java"
import java.util.ArrayList;
import java.util.List;

public class WhereItLives {
    static List<String> history = new ArrayList<>();

    static int fine(int days) {
        int rate = 5;
        return days * rate;
    }

    public static void main(String[] args) {
        int days = 3;
        int[] fines = new int[2];
        fines[0] = fine(days);
        String title = "Dune";
        history.add(title + " fined " + fines[0]);
        fines[1] = fine(days);
        System.out.println(history + " " + fines[1]);
    }
}
```

<details><summary>Output</summary>

```text output-of="WhereItLives.java"
[Dune fined 15] 15
```

</details>

Figure 1 freezes the program during the second call, while `fine(3)` computes `fines[1]`. The thread `main` has two frames on its stack. The frame of `main` holds the `int` 3 and two references, `fines` and `title`. The frame of `fine` sits on top of it and holds `days` and `rate`. The array, the strings and the list are objects, so they are on the heap, and the frames hold only references to them. The bytecode of `fine` and `main`, the names and types of the fields, and the constant pool are class metadata in metaspace.

![Top left, the areas of the thread main: a PC register, a JVM stack with the frame of fine on top (days 3, rate 5) and the frame of main below (days 3 and the references fines and title), and a native stack. Top right, the shared heap: the Class object of WhereItLives holds the static field history, which leads to an ArrayList and on to the string "Dune fined 15"; fines leads to an int array holding 15 and 0, and title leads to the string "Dune". Bottom, the shared metaspace with class metadata and the shared code cache with JIT-compiled machine code.](figures/data-areas.svg)

*Figure 1. The run-time data areas during the second call of fine(3). Frames hold primitives and references; every object is on the heap.*

Where does the static field `history` live? The specification places static fields in the method area. HotSpot stores them in the class's `Class` object, which is an ordinary heap object, so the reference `history` is on the heap and so is the list it leads to. Pooled string literals such as `"Dune"` are heap objects as well; the [strings chapter](/arrays-strings-and-stringbuilder-in-java#pool) explains the pool.

**Stack versus heap**, the classic interview question, comes down to three differences. A frame's memory is reserved when the method is called and released when it returns, with no collector involved, while heap objects live until the collector finds them unreachable. Each thread's stack is private to that thread, while every thread can reach the same heap object, which is why [shared objects need synchronization](/introduction-to-multithreading-in-java#race). A local variable is never an object: a local of a class type is a reference on the stack, and the object it names is on the heap. The C picture of a [process's memory](/you-cannot-get-it-everywhere-scopes#memory-layout) has the same stack and heap; the JVM's areas are all carved out of its process's [virtual address space](/understanding-memory-in-computing-from-physical-to-virtual).

> [!DEEPER] Going deeper
> The JIT compiler can sometimes prove that an object never escapes the method that creates it. It may then replace the object by its fields in registers or in the frame, so no heap allocation happens at all. This optimization, escape analysis with scalar replacement, changes performance only; the program behaves exactly as if the object were on the heap. The [performance chapter](/performance-of-modern-java#escape) measures it. HotSpot also does not keep separate native stacks: a thread runs its Java frames and its C frames on the same operating-system thread stack, which the specification allows.

<Quiz id="q1" />

## Frames and the operand stack {#frames}

A frame has three parts: an array of **local variables**, an **operand stack** where the bytecode does its arithmetic, and a reference to the constant pool of the method's class. The compiler works out how many local variable slots and how deep an operand stack every method needs, so the size of a frame is known before the method runs. Parameters take the first slots and the other locals follow: in `fine`, slot 0 holds the parameter `days` and slot 1 the local `rate`.

The bytecode is a stack machine. `return days * rate;` compiles to four instructions: `iload_0` pushes slot 0, `iload_1` pushes slot 1, `imul` pops two values and pushes their product, and `ireturn` pops the result and hands it to the caller's operand stack. Figure 2 follows the values 3 and 5 through these steps. Reading bytecode with `javap` is taught in [lambdas under the hood](/lambdas-under-the-hood#javap).

![Top, the local variables of fine: slot 0 holds days = 3 and slot 1 holds rate = 5. Below, the operand stack after each instruction: after iload_0 it holds 3; after iload_1 it holds 3 with 5 on top; after imul it holds 15; after ireturn it is empty and 15 goes to the caller.](figures/frame.svg)

*Figure 2. The frame of fine(3). The top of the operand stack is drawn highest.*

Each thread's stack has a fixed maximum size, set with `-Xss`; the default is 1 MB on x64 Linux and macOS and 2 MB on 64-bit ARM such as Apple silicon. A call that needs a new frame when the stack is full throws `StackOverflowError`, usually because a recursion has no working base case. How deep a recursion can go depends on the frame sizes and on whether the method has been compiled, so the depth is not a number a program can rely on.

## Objects on the heap {#heap}

Every object starts with a **header**, followed by its fields, and the whole object is padded to a multiple of 8 bytes. On 64-bit HotSpot the header usually takes 12 bytes:

- an 8-byte **mark word**, which holds the identity hash code once it has been computed, the age the collector uses (next sections), and lock information;
- a 4-byte **class pointer** that leads to the class metadata in metaspace.

References are 4 bytes as long as the maximum heap is smaller than 32 GB, a technique called **compressed oops** (ordinary object pointers). Take `class Book { int number; String title; }`. Its header takes 12 bytes, the `int` and the reference 4 each, which makes 20 bytes, and padding rounds that up to 24 (Figure 3). An array has one more header field, its length, so an `int[3]` takes 12 + 4 bytes of header and 12 bytes of elements, 28 bytes padded to 32.

![Top row: a Book object with the usual 12-byte header. Bytes 0 to 8 are the mark word, 8 to 12 the class pointer, 12 to 16 the int number, 16 to 20 the reference title, and 20 to 24 padding, 24 bytes in all. Bottom row: with compact object headers an 8-byte header is followed by number at 8 to 12 and title at 12 to 16, 16 bytes in all, with no padding.](figures/object-layout.svg)

*Figure 3. A Book object in 64-bit HotSpot, with the usual header and with compact object headers.*

Java 25 made **compact object headers** (JEP 519) a product feature, still off by default and switched on with `-XX:+UseCompactObjectHeaders`. They fold the class pointer into an 8-byte header, which shrinks the `Book` to 16 bytes. Small objects are common, so the saving across a whole heap is noticeable. None of these sizes is part of the Java language; they describe HotSpot, and a program cannot see them.

## Metaspace and the code cache {#metaspace}

When a class is loaded, HotSpot stores its metadata in **metaspace**: the field and method descriptions, the bytecode, the constant pool and the method tables used for dynamic dispatch. Metaspace is native memory outside the Java heap, and by default it grows as long as the operating system provides memory. `-XX:MaxMetaspaceSize` caps it. The metadata of a class is freed only when its class loader becomes unreachable, which the [plugin chapter](/dynamic-plugin-loading-in-java-from-configuration-to-annotation-based-dependency-injection#unloading) uses to unload plugins.

Up to Java 7, class metadata lived in the **permanent generation** (PermGen), a fixed-size part of the heap. Applications that generated many classes or redeployed often hit `OutOfMemoryError: PermGen space`, and the right `-XX:MaxPermSize` was hard to guess. Java 8 removed PermGen (JEP 122) and moved class metadata to metaspace. Interned strings and static fields had already moved to the heap in Java 7.

The **code cache** holds the machine code that the JIT compiler produces, together with small pieces of code the JVM itself generates. When it fills up, the JVM prints a warning and stops compiling. Code that is already compiled keeps running, but methods that become hot later stay in the interpreter, so the program slows down.

## Loading, linking and initialization {#class-loading}

A class becomes usable in three steps, shown in Figure 4.

1. **Loading.** A class loader finds the bytes of the class, usually a `.class` file on the class path or inside a jar or module, and the JVM creates the class: its metadata in metaspace and a `java.lang.Class` object on the heap.
2. **Linking**, in three parts. **Verification** checks that the bytecode is well formed and type-safe, for example that no instruction pops a value of the wrong type or jumps outside the method; a class that fails throws `VerifyError`. **Preparation** creates the static fields and sets them to their default values (0, `false`, `null`); no code of the class runs yet. **Resolution** turns the symbolic names in the constant pool, such as `java/util/List.add`, into direct references. HotSpot resolves lazily, the first time an instruction uses a name.
3. **Initialization** runs the class initializer: the static field initializers and `static` blocks, in source order. It happens just before the first active use of the class, as the [classes chapter](/introduction-to-classes-objects-in-java#class-init) showed. The JVM locks the class during initialization, so it runs exactly once even when several threads use the class at the same moment; the lazy holder idiom in the [volatile section](/introduction-to-multithreading-in-java#volatile) relies on this.

![Four steps from top to bottom. Loading: a class loader finds the bytes of Tariff. Linking, in a dashed box: verification checks the bytecode; preparation gives the statics their defaults, start = 0 and limit = 0; resolution turns names into direct references. Initialization: start = firstDay() reads limit while it is 0, then limit becomes 14.](figures/class-loading.svg)

*Figure 4. The life of the class Tariff from bytes to an initialized class.*

The gap between preparation and initialization is visible from Java code. In the next program, the initializer of `start` calls a method that reads `limit` before `limit = 14` has run. The program also loads `Tariff` without initializing it, using the three-argument `Class.forName`, and prints the class loaders involved.

```java title="LoadSteps.java"
class Tariff {
    static int start = firstDay();   // runs before limit = 14 below
    static int limit = 14;

    static {
        System.out.println("Tariff initialized");
    }

    static int firstDay() {
        return limit;
    }
}

public class LoadSteps {
    public static void main(String[] args) throws ClassNotFoundException {
        ClassLoader app = LoadSteps.class.getClassLoader();
        Class<?> tariff = Class.forName("Tariff", false, app);
        System.out.println("loaded " + tariff.getName());
        System.out.println("start = " + Tariff.start);
        System.out.println("limit = " + Tariff.limit);
        System.out.println("String's loader: " + String.class.getClassLoader());
        System.out.println("our loader: " + app.getName());
        System.out.println("its parent: " + app.getParent().getName());
    }
}
```

<details><summary>Output</summary>

```text output-of="LoadSteps.java"
loaded Tariff
Tariff initialized
start = 0
limit = 14
String's loader: null
our loader: app
its parent: platform
```

</details>

`Class.forName` with `false` loads the class but leaves it uninitialized, so `loaded Tariff` appears before `Tariff initialized`. HotSpot also puts off linking: it verifies and prepares `Tariff` only just before it initializes the class. Reading `Tariff.start` is an active use and triggers initialization. The first initializer calls `firstDay()`, which reads `limit` while it still holds the 0 from preparation, so `start` becomes 0. Only then is `limit` set to 14. Writing `static int start = limit;` directly would not compile, because the compiler rejects such forward references; a method call hides the forward reference from it.

The last three lines show the three built-in class loaders. `String` comes from the **bootstrap** loader, which is part of the JVM and appears as `null`. The **platform** loader loads some JDK modules, and the **application** loader, named `app`, loads the classes on the class path. A loader asks its parent first and loads a class itself only if the parent cannot; the [plugin chapter](/dynamic-plugin-loading-in-java-from-configuration-to-annotation-based-dependency-injection#class-loaders) builds on this delegation model.

Two errors with similar names come from these steps. `ClassNotFoundException` is a checked exception thrown when code asks for a class by name, as `Class.forName` does, and no loader finds it. `NoClassDefFoundError` is thrown when the JVM needs a class that the code was compiled against and it is missing at run time, or when an earlier attempt to initialize the class failed.

> [!DEEPER] Going deeper
> Class loading is a large part of start-up time. Java 24 added an ahead-of-time cache (JEP 483): a training run records which classes the application loads and links, and later runs map them in already loaded and linked. Class data sharing, which this cache extends, has long done the same for the JDK's own classes.

<Quiz id="q2" />

## GC roots and reachability {#roots}

The collector reclaims objects that the program can no longer reach. It starts from the **GC roots**, follows every reference, and marks what it finds; anything left unmarked is garbage. The roots are:

- the local variables and operand-stack entries of every frame of every live thread;
- the static fields of loaded classes;
- references held by native code through JNI, and objects that a thread has locked with [`synchronized`](/introduction-to-multithreading-in-java#synchronized);
- the live `Thread` objects themselves, along with a few internal JVM structures.

Because the collector traces from the roots, two objects that refer to each other but are unreachable are both garbage. Reference counting would never free such a cycle, and no JVM uses it for this reason. The collector also never asks whether an object will be used again. A reachable object stays, even if the program has forgotten it, which is how [leaks](#leaks) happen.

**Problem.** `Book` has a field `Book next`. After these statements in `main`, which `Book` objects can the collector reclaim?

```java title="Chain.java"
public class Chain {
    static class Book {
        int number;
        Book next;
        Book(int number) { this.number = number; }
    }

    public static void main(String[] args) {
        Book a = new Book(101);
        Book b = new Book(102);
        Book c = new Book(103);
        a.next = b;
        b.next = c;
        c.next = a;
        b = new Book(104);
        a = null;
        c = null;
        System.out.println("b holds " + b.number);
    }
}
```

<details><summary>Output</summary>

```text output-of="Chain.java"
b holds 104
```

</details>

> [!SOLUTION] Show solution
>
> 1. After the three `next` assignments, books 101, 102 and 103 form a cycle: 101 leads to 102, 102 to 103, and 103 back to 101.
> 2. `b = new Book(104)` points `b` at a new book. Book 102 is still reachable through `a` and `c`.
> 3. `a = null` and `c = null` remove the last references from the frame into the cycle. The only root that still leads to a `Book` is `b`, which holds book 104.
> 4. Books 101, 102 and 103 refer to each other but no root reaches them, so all three can be reclaimed. One book, 104, stays reachable.

<Quiz id="q3" />

## Generational collection {#generations}

Tracing the whole heap at every collection would cost time in proportion to everything that is live. HotSpot's collectors avoid that by exploiting an observation about real programs, the **weak generational hypothesis**: most objects die young. Iterators, temporary strings, boxed numbers and the objects of a single request are garbage within milliseconds, while caches and configuration survive for the whole run.

So the heap is split into two **generations**. New objects are allocated in the **young generation**, which is collected often. The young generation consists of **eden**, where new objects are allocated, and two **survivor spaces**, S0 and S1, which take turns. A **minor collection** (young collection) copies the live objects out of eden and the occupied survivor space into the empty survivor space, and then treats eden and the old survivor space as empty. Each copy raises an object's **age** by one, and an object that reaches the age threshold, at most 15, is **promoted** to the **old generation**. The old generation is collected less often, by a **major collection**; a **full collection** covers the whole heap.

![Top: eden holds 8 new objects, 2 of them live. An arrow labelled minor GC shows the live objects copied with their age raised by one. Middle: the survivor space, S0 and S1 taking turns, holds objects of age 1, 1 and 4. An arrow shows an object promoted at the age threshold. Bottom: the old generation with three old objects and the newly promoted object of age 15. A note says a full GC collects young and old together.](figures/generations.svg)

*Figure 5. A minor collection. Only the live objects are touched; the dead ones in eden cost nothing.*

The key property is in the caption of Figure 5: a copying collection does work only for live objects. If eden holds 8 objects and 2 survive, the collector copies 2 and frees the other 6 by resetting a pointer. Allocation is cheap too, since eden fills from one end like a stack: a new object costs a pointer increment. Most collectors stop all application threads during a minor collection, a **stop-the-world pause**, but the pause is short because few objects are live.

**Problem.** A service allocates 200 MB per second, and its eden holds 400 MB. About 5% of the objects in eden are still live at each minor collection. How often do minor collections happen, and how much does each one copy?

> [!SOLUTION] Show solution
>
> 1. Eden fills in
>
>    $$
>    \frac{400\ \text{MB}}{200\ \text{MB/s}} = 2\ \text{s},
>    $$
>
>    so there is one minor collection every 2 seconds, 30 per minute.
>
> 2. Each collection copies the live part of eden:
>
>    $$
>    0.05 \times 400\ \text{MB} = 20\ \text{MB}.
>    $$
>
> 3. The other 380 MB are freed without being touched. Doubling eden to 800 MB halves the number of collections, and if the extra time lets more short-lived objects die, each collection copies little more than before.

> [!DEEPER] Going deeper
> A minor collection must find every young object that an old object refers to, without scanning the old generation. HotSpot keeps a **card table**: the heap is divided into small cards, and a **write barrier**, a few instructions the JIT adds to every reference store, marks a card dirty when a reference is written into it. A minor collection scans only the dirty cards of the old generation as extra roots. G1 refines this with a **remembered set** per region. Pauses also need all threads to stop at a **safepoint**, a point in the code where the JVM knows which slots hold references.

<Quiz id="q4" />

## The collectors in JDK 25 {#collectors}

HotSpot ships several collectors, chosen with one flag. Each makes a different trade between **pause time**, how long the application stops, and **throughput**, the fraction of CPU time left for the application.

| Collector | Pauses | Good for |
|---|---|---|
| Serial | stop-the-world, one thread | small heaps, one CPU |
| Parallel | stop-the-world, many threads | batch jobs, best throughput |
| G1 (default) | short young and mixed pauses, target 200 ms | general purpose |
| ZGC | under a millisecond, independent of heap size | large heaps, low latency |
| Shenandoah | a few milliseconds, concurrent | low latency |

Each is selected with a flag of the same pattern: `-XX:+UseSerialGC`, `-XX:+UseParallelGC`, `-XX:+UseG1GC`, `-XX:+UseZGC` or `-XX:+UseShenandoahGC`.

**G1** (Garbage-First) has been the default since Java 9. It divides the heap into equal-sized **regions**, and eden, survivor and old are sets of regions. Young pauses evacuate the young regions. A concurrent marking phase, running alongside the application, finds out how much garbage each old region holds, and later **mixed collections** evacuate the young regions together with the old regions that hold the most garbage, which gives G1 its name. G1 sizes the young generation to meet a pause-time goal, 200 ms by default and set with `-XX:MaxGCPauseMillis`. A full collection is G1's fallback when concurrent work cannot keep up.

**ZGC** moves objects while the application runs. Every reference the program loads goes through a **load barrier**, a short check that fixes the reference if its object has moved, so the remaining pauses do not grow with the heap. ZGC became a production collector in Java 15, gained a generational mode in Java 21, made that mode its default in Java 23, and has been generational only since Java 24. **Shenandoah** also compacts concurrently, with a different barrier design, and has been a production collector since Java 15. The price of both is CPU time for the barriers and the concurrent threads, so their throughput is somewhat lower than G1's.

**G1 or ZGC?** G1 suits most services: good throughput with pauses of a few to a few hundred milliseconds. ZGC suits large heaps and services where a 50 ms pause already breaks a latency target. Parallel wins for batch jobs where only the total running time counts, and Serial for tiny heaps. The JVM chooses Serial by default on a machine or container with fewer than 2 CPUs or less than 2 GB of memory.

<Quiz id="q5" />

## Heap size and GC logs {#tuning}

A few options cover most tuning:

- `-Xms` and `-Xmx` set the initial and the maximum heap size, for example `-Xms2g -Xmx2g`. Servers often set both to the same value so that the heap never resizes.
- Without them, the JVM takes a quarter of the physical memory as the maximum heap and a sixty-fourth as the initial size. On a 16 GB machine the default maximum is 4 GB and the initial heap 256 MB. In a container, the container's memory limit counts as the physical memory, and `-XX:MaxRAMPercentage` changes the quarter.
- `-Xss` sets the thread stack size, and `-XX:MaxMetaspaceSize` caps metaspace.
- `-Xlog:gc` prints one line per collection, and `-Xlog:gc*` prints details of every phase. `-XX:+HeapDumpOnOutOfMemoryError` writes a heap dump when the heap runs out.

The tools `jcmd` (for example `jcmd <pid> GC.heap_info`) and `jstat -gc <pid>` show the same information for a running JVM. Change one option at a time, and measure with the GC log rather than by intuition.

> [!REALRUN] On a real machine
> The program in this run, `Hoard`, keeps one block of 100 KB out of every ten it allocates in a static list, a deliberate leak. It ran with JDK 25 on an Apple M3 Pro, with a 16 MB heap and GC logging on. The middle of the log is left out, and at the end only the full collections are shown:
>
> ```console
> $ java -Xmx16m -Xlog:gc Hoard
> [0.002s][info][gc] Using G1
> [0.012s][info][gc] GC(0) Pause Young (Normal) (G1 Evacuation Pause) 9M->2M(16M) 0.258ms
> [0.012s][info][gc] GC(1) Pause Young (Normal) (G1 Evacuation Pause) 7M->2M(16M) 0.147ms
> ...
> [0.039s][info][gc] GC(79) Pause Full (G1 Compaction Pause) 15M->14M(16M) 1.105ms
> ...
> [0.041s][info][gc] GC(81) Pause Full (G1 Compaction Pause) 14M->14M(16M) 1.277ms
> ...
> [0.042s][info][gc] GC(83) Pause Full (G1 Compaction Pause) 14M->14M(16M) 1.187ms
> Exception in thread "main" java.lang.OutOfMemoryError: Java heap space
> 	at Hoard.main(Hoard.java:9)
> ```
>
> Each line gives the collection number, its kind, the heap in use before and after, the heap size in parentheses, and the pause. The first young pause shrinks 9 MB of use to 2 MB, because most blocks are garbage. Later, the heap left after each collection keeps rising, the classic sign of a leak, until full collections free almost nothing and the JVM throws `OutOfMemoryError`.

## Soft, weak and phantom references {#references}

An ordinary reference is a **strong** reference: as long as one leads to an object from a root, the object stays. The package `java.lang.ref` adds three weaker kinds. Each is an object that holds a reference to another object, its **referent**, which the collector may clear.

- A **soft reference** (`SoftReference`) is cleared when memory runs short. The collector decides when, but it guarantees to clear all softly reachable objects before it throws `OutOfMemoryError`. Soft references were meant for memory-sensitive caches; a cache with a size limit usually behaves more predictably.
- A **weak reference** (`WeakReference`) is cleared at the first collection that finds its referent reachable only through weak references. `WeakHashMap` holds its keys this way, so an entry disappears once its key is no longer used elsewhere.
- A **phantom reference** (`PhantomReference`) never returns its referent: `get()` always returns `null`. It exists only to be told that the referent has become unreachable, which makes it the tool for cleanup after an object is gone.

A reference can be registered with a `ReferenceQueue`. After the collector clears it, it puts the reference object on the queue, where the program can find it with `poll()` or `remove()`. The next program watches a weak and a phantom reference to the same `Book`.

```java title="WeakRefs.java"
import java.lang.ref.*;

public class WeakRefs {
    record Book(int number, String title) {}

    public static void main(String[] args) throws InterruptedException {
        ReferenceQueue<Book> queue = new ReferenceQueue<>();
        Book book = new Book(101, "Dune");
        WeakReference<Book> weak = new WeakReference<>(book, queue);
        PhantomReference<Book> phantom = new PhantomReference<>(book, queue);

        System.gc();
        System.out.println("kept while strong: " + (weak.get() == book));
        System.out.println("phantom get: " + phantom.get());
        book = null;                          // now only weakly reachable

        int enqueued = 0;
        for (int round = 0; enqueued < 2 && round < 1000; round++) {
            byte[] pressure = new byte[1_000_000];
            System.gc();
            while (queue.remove(10) != null) {
                enqueued++;
            }
        }
        System.out.println("both cleared: " + (weak.refersTo(null) && phantom.refersTo(null)));
        System.out.println("references enqueued: " + enqueued);
    }
}
```

<details><summary>Output</summary>

```text output-of="WeakRefs.java"
kept while strong: true
phantom get: null
both cleared: true
references enqueued: 2
```

</details>

While `book` still refers to the record, the weak reference must keep it, whatever `System.gc()` does; that line is guaranteed. Once `book` is `null`, the record is only weakly reachable. A single `System.gc()` is only a request, and no rule says when the collector clears the reference, so the program keeps allocating and asking until both references arrive on the queue. With HotSpot's default collector the first round is usually enough.

The order of the levels matters: an object is **strongly**, **softly**, **weakly** or **phantom reachable** according to the strongest kind of path that leads to it, and the collector clears soft references first, weak ones next, and enqueues phantom ones last.

> [!WARNING]
> `WeakHashMap` uses `equals` on its keys but holds them weakly, so it only works with keys that the rest of the program keeps alive and that are not shared constants. A string-literal key, which the string pool keeps strongly reachable, and a value that refers to its own key both keep their entry forever; the [collections chapter](/collections-in-java#special-maps) shows the literal case in a program.

<Quiz id="q6" />

## Cleaner instead of finalize {#cleaner}

`Object.finalize()` was Java's first attempt at cleanup when an object dies. It has deep problems: the collector gives no guarantee when a finalizer runs or whether it runs at all; objects with finalizers survive at least one extra collection; a finalizer can store `this` somewhere and bring the object back to life; and exceptions thrown in a finalizer are silently ignored. `finalize` was deprecated in Java 9 and deprecated for removal in Java 18 (JEP 421), which also added the option `--finalization=disabled` to test a program without finalizers.

Resources such as files and sockets are released with `close()` and [try-with-resources](/java-exception-handling#try-with-resources). For the cases where an object owns a native resource and a forgotten `close()` should not leak it forever, Java 9 added `java.lang.ref.Cleaner`, which is built on phantom references. You register an object together with a cleanup action, and the cleaner runs the action once, either when `clean()` is called or after the object becomes phantom reachable.

```java title="Cleanup.java" id="cleanup-key"
import java.lang.ref.Cleaner;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;

public class Cleanup {
    static final Cleaner CLEANER = Cleaner.create();

    static class CardReader implements AutoCloseable {
        private final Cleaner.Cleanable cleanable;

        CardReader(int handle, CountDownLatch done) {
            // the action captures handle and done, never this CardReader
            cleanable = CLEANER.register(this, () -> {
                System.out.println("released handle " + handle);
                done.countDown();
            });
        }

        @Override
        public void close() {
            cleanable.clean();               // runs the action at most once
        }
    }
```

<details><summary>Full program</summary>

```java title="Cleanup.java" id="cleanup-full"
import java.lang.ref.Cleaner;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;

public class Cleanup {
    static final Cleaner CLEANER = Cleaner.create();

    static class CardReader implements AutoCloseable {
        private final Cleaner.Cleanable cleanable;

        CardReader(int handle, CountDownLatch done) {
            // the action captures handle and done, never this CardReader
            cleanable = CLEANER.register(this, () -> {
                System.out.println("released handle " + handle);
                done.countDown();
            });
        }

        @Override
        public void close() {
            cleanable.clean();               // runs the action at most once
        }
    }

    public static void main(String[] args) throws InterruptedException {
        try (CardReader reader = new CardReader(7, new CountDownLatch(1))) {
            System.out.println("reading with handle 7");
        }

        CountDownLatch forgotten = new CountDownLatch(1);
        new CardReader(8, forgotten);        // never closed
        boolean cleaned = false;
        for (int round = 0; !cleaned && round < 1000; round++) {
            byte[] pressure = new byte[1_000_000];
            System.gc();
            cleaned = forgotten.await(10, TimeUnit.MILLISECONDS);
        }
        System.out.println("forgotten reader cleaned: " + cleaned);
    }
}
```

</details>

<details><summary>Output</summary>

```text output-of="Cleanup.java"
reading with handle 7
released handle 7
released handle 8
forgotten reader cleaned: true
```

</details>

Reader 7 is closed by try-with-resources, so its handle is released at once, on the main thread. Reader 8 is never closed. Once it is unreachable, the cleaner's own thread runs the action, and the [latch](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#latch-barrier) tells `main` that it happened. The one rule that matters is in the comment: the action must not refer to the object it cleans up. A lambda that used a field of the `CardReader`, or an inner class instead of a static nested one, would capture `this`, the cleaner would hold the object strongly, and it would never become phantom reachable.

## OutOfMemoryError and StackOverflowError {#errors}

When one of the memory areas cannot satisfy a request, the JVM throws an `OutOfMemoryError` whose message names the area. The message is the first clue when diagnosing one.

| Message | Cause |
|---|---|
| `Java heap space` | live objects fill the heap after a full collection: a leak, or `-Xmx` too small |
| `GC overhead limit exceeded` | over 98% of the time spent in GC while under 2% of the heap is recovered or free; thrown by Parallel, and by G1 in JDK 26 and recent JDK 25 updates |
| `Metaspace` | too many classes, often a class-loader leak, with metaspace capped |
| `Requested array size exceeds VM limit` | an array longer than the JVM supports |
| `unable to create native thread` | the operating system refused a new thread: process limits or no memory for its stack |
| `Direct buffer memory` | direct `ByteBuffer`s exceed `-XX:MaxDirectMemorySize` |

Direct buffers are explained in the [NIO chapter](/java-nio-building-scalable-and-high-performance-applications#heap-and-direct), and the [executors section](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#executors) shows why an unbounded cached pool can create thread after thread. Both `OutOfMemoryError` and `StackOverflowError` extend `VirtualMachineError`, a subclass of `Error`, because they signal that the JVM itself cannot go on as asked. The next program provokes two of them on purpose and catches them, which real code rarely should.

```java title="Limits.java"
public class Limits {
    static int depth = 0;

    static void dive() {
        depth++;
        dive();
    }

    public static void main(String[] args) {
        try {
            dive();
        } catch (StackOverflowError e) {
            System.out.println("overflowed: " + (depth > 0));
        }
        try {
            int[] huge = new int[Integer.MAX_VALUE];
            System.out.println(huge.length);
        } catch (OutOfMemoryError e) {
            System.out.println(e.getMessage());
        }
        System.out.println("still running");
    }
}
```

<details><summary>Output</summary>

```text output-of="Limits.java"
overflowed: true
Requested array size exceeds VM limit
still running
```

</details>

The recursion has no base case, so it fills the stack, and the error unwinds every frame of `dive` back to `main`. The array request fails before any memory is touched, because HotSpot cannot allocate an array with `Integer.MAX_VALUE` elements whatever the heap size. After a `StackOverflowError` the program can continue, since the frames are gone. After a `Java heap space` error that is often not true: the error can strike any thread in the middle of an update and leave shared data half changed, so the safe reaction is to log, write a heap dump and restart.

<Quiz id="q7" />

## Memory leaks in Java {#leaks}

**Can Java leak memory?** Yes. A leak in Java is an object the program will never use again but still keeps reachable, so the collector must keep it. The usual causes are:

- **static collections** that only grow, such as a registry, a history list or a cache without a size limit;
- **listeners and callbacks** that are registered and never removed;
- **`ThreadLocal` values** in [thread pools](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#executors), which live as long as the pool thread unless the code calls `remove()`;
- **inner class instances** that are kept somewhere and silently hold a [reference to their outer object](/packages-nested-classes-and-access-control-in-java#hidden-reference);
- **class-loader leaks**, where one reference from a long-lived class to a class of an unloaded application keeps its loader, all its classes and all their metaspace alive, as the [plugin chapter](/dynamic-plugin-loading-in-java-from-configuration-to-annotation-based-dependency-injection#unloading) shows.

The next program registers a `Screen`, an object holding a megabyte of pixels, as a listener in a static list, and then drops its own reference to it. The full program also declares the listener interface and the `Screen` class.

```java title="Registry.java" id="registry-key"
    static final List<LoanListener> LISTENERS = new ArrayList<>();

    public static void main(String[] args) {
        Screen screen = new Screen();
        LISTENERS.add(screen);
        WeakReference<Screen> ref = new WeakReference<>(screen);
        screen = null;                       // the program is done with the screen

        System.gc();
        System.out.println("after gc, reachable: " + (ref.get() != null));

        LISTENERS.clear();                   // unregister
        for (int round = 0; ref.get() != null && round < 1000; round++) {
            byte[] pressure = new byte[1_000_000];
            System.gc();
        }
        System.out.println("after clear, collected: " + (ref.get() == null));
    }
}
```

<details><summary>Full program</summary>

```java title="Registry.java" id="registry-full"
import java.lang.ref.WeakReference;
import java.util.ArrayList;
import java.util.List;

public class Registry {
    interface LoanListener {
        void loanReturned(int number);
    }

    static class Screen implements LoanListener {
        private final byte[] pixels = new byte[1_000_000];

        public void loanReturned(int number) {
            System.out.println("screen shows " + number + " " + pixels.length);
        }
    }

    static final List<LoanListener> LISTENERS = new ArrayList<>();

    public static void main(String[] args) {
        Screen screen = new Screen();
        LISTENERS.add(screen);
        WeakReference<Screen> ref = new WeakReference<>(screen);
        screen = null;                       // the program is done with the screen

        System.gc();
        System.out.println("after gc, reachable: " + (ref.get() != null));

        LISTENERS.clear();                   // unregister
        for (int round = 0; ref.get() != null && round < 1000; round++) {
            byte[] pressure = new byte[1_000_000];
            System.gc();
        }
        System.out.println("after clear, collected: " + (ref.get() == null));
    }
}
```

</details>

<details><summary>Output</summary>

```text output-of="Registry.java"
after gc, reachable: true
after clear, collected: true
```

</details>

The weak reference serves as a probe: it does not keep the screen alive, but it reports whether the screen still exists. After `screen = null` and a collection, the screen and its megabyte of pixels are still there, held by the static list, and that line is guaranteed. Only after the listener is removed can the collector reclaim it. A program that opens a new screen for every loan without unregistering the old ones grows until it fails with `Java heap space`, exactly like the program in the GC log above.

To find a real leak, take a heap dump (`jcmd <pid> GC.heap_dump file.hprof`, or the `HeapDumpOnOutOfMemoryError` option) and open it in a heap analyser such as Eclipse MAT or VisualVM. Look for the objects that retain the most memory and follow the path from a GC root to them; the static field or listener list at the start of that path is the bug. Files, sockets and connections that are never closed leak something else, operating-system handles and native memory, which the collector does not manage at all.

<Quiz id="q8" />

## The JIT compiler and its tiers {#jit}

The JVM starts by **interpreting** bytecode, one instruction at a time. It counts how often each method is called and how often each loop jumps back, and compiles the hot methods to machine code, which goes into the code cache. HotSpot has two JIT compilers and uses both, an arrangement called **tiered compilation**:

- **C1**, the client compiler, compiles quickly with simple optimizations and inserts profiling code that records which branches are taken and which classes appear at each call;
- **C2**, the server compiler, compiles slowly but uses that profile for aggressive optimization: inlining, escape analysis, loop unrolling, and calls turned into direct calls when only one class has been seen.

HotSpot numbers the tiers from 0 to 4: 0 is the interpreter, 1 to 3 are C1 code with no, some or full profiling, and 4 is C2 code. A typical hot method goes from tier 0 to tier 3 and then to tier 4. If an assumption of the C2 code later fails, for example because a second class shows up at a call that had only seen one, the JVM **deoptimizes**: it discards the compiled code and continues in the interpreter until the method is compiled again. This is why a Java program gets faster after its first seconds, the **warm-up**, and why timing a loop once tells you little; the [performance chapter](/performance-of-modern-java#jmh) uses JMH for that.

> [!REALRUN] On a real machine
> A loop that calls a tiny method `fine(days)`, which returns `days * 5`, fifty million times, run with `-XX:+PrintCompilation` on JDK 25 on an Apple M3 Pro (lines for `Hot` only):
>
> ```console
> $ java -XX:+PrintCompilation Hot | grep Hot::
> 15    8       3       Hot::fine (6 bytes)
> 15    9       4       Hot::fine (6 bytes)
> 15    8       3       Hot::fine (6 bytes)   made not entrant: not used
> 16   10 %     3       Hot::main @ 4 (34 bytes)
> 16   11       3       Hot::main (34 bytes)
> 16   12 %     4       Hot::main @ 4 (34 bytes)
> 17   10 %     3       Hot::main @ 4 (34 bytes)   made not entrant: OSR invalidation of lower level
> 34   12 %     4       Hot::main @ 4 (34 bytes)   made not entrant: uncommon trap
> ```
>
> The columns are the time in milliseconds, a compilation number, flags and the tier. `fine` reaches tier 3 and then tier 4 within 15 ms of the start, and the tier 3 version is then retired. The `%` marks **on-stack replacement**: `main` is still inside its loop, so the JVM compiles the loop and switches the running frame over to the compiled code at bytecode 4. The last line is a deoptimization: when the loop finally ends, the tier 4 code reaches an exit its profile had never seen, an uncommon trap, and the JVM discards that code.

The next chapter, [Java interview and viva questions](/java-interview-and-viva-questions), closes the core course with a review whose [JVM questions](/java-interview-and-viva-questions#jvm) include stack and heap, GC roots and the collectors. As a last exercise, take the `Registry` program and decide which single change to the `LISTENERS` field would make the leak impossible without any call to `clear()`, and what that change would cost a program that relies on the listeners staying registered.

> [!SOLUTION] Show solution
>
> 1. The leak exists because `LISTENERS` holds each listener strongly, and a static field is a GC root.
> 2. Holding the listeners weakly removes that root path. One way is a set backed by a `WeakHashMap`, which `Collections.newSetFromMap` creates; another is a list of `WeakReference<LoanListener>` that skips and removes cleared entries when it notifies.
> 3. A screen that nobody else references then disappears at the next collection without any call to `clear()`.
> 4. The cost: a listener that only the registry referenced, such as a lambda or an anonymous object passed straight to the registration method, is collected too and silently stops receiving events. With weak listeners, whoever registers a listener must also keep a strong reference to it for as long as it should stay registered.
