---
title: "Lambdas Under the Hood: Bytecode, invokedynamic and Hidden Classes"
slug: "lambdas-under-the-hood"
date: "2026-12-14"
updated: "2026-12-14"
description: "How a Java lambda runs: reading javap output and the five invoke instructions, then synthetic methods, invokedynamic, method handles, LambdaMetafactory and hidden classes. It also covers lambda identity, serializable lambdas, stack traces and what lambdas cost."
tags: [java, lambdas, bytecode, javap, invokedynamic, method-handles, hidden-classes, jvm]
series: "Java"
series_order: 34
teaches: [javap-disassembly, jvm-operand-stack, invoke-instructions, invokedynamic-and-bootstrap-methods, lambda-metafactory, method-handles, hidden-classes, lambda-allocation-and-capture, serializable-lambdas, lambdas-in-stack-traces, constant-pool-and-attributes]
mentions: [anonymous-class-vs-lambda, bound-vs-unbound-receivers, intersection-types, java-serialization-basics, debugging-lambdas, lambda-cost-and-escape-analysis, jmh-benchmarking, objectmethods-bootstrap, typeswitch-bootstrap, currying-and-partial-application, string-concatenation-operator, inlining-and-megamorphic-call-sites]
prerequisites: [bytecode-and-class-files, lambda-expressions, effectively-final-capture, four-kinds-of-method-references, type-erasure]
merged_from: []
---

The earlier chapters treated lambdas as a language feature: [syntax](/introduction-to-functional-programming-in-java#lambda-syntax), [target types](/introduction-to-functional-programming-in-java#target-typing) and the rules for [capture](/packages-nested-classes-and-access-control-in-java#capture). This chapter opens the class file and follows a lambda from the compiler to a running object. None of it changes how you write code, but it explains things you can observe: why two lambdas are sometimes the same object, why stack traces contain methods named `lambda$main$0`, why a serialized lambda can come back as a different function, and what a lambda costs. It also shows a design worth knowing: the class file only says "make a function object out of this method", and the JDK decides at run time how to do that.

The tool throughout is `javap`, the disassembler that ships with every JDK. The programs in this chapter run it from inside Java, so each disassembly shown is the real output for a class compiled by JDK 25.

**Prerequisites:** [your first Java program](/a-beginners-journey-into-java-writing-your-first-real-world-program#javac-and-java) for `javac`, class files and bytecode, [lambda expressions](/introduction-to-functional-programming-in-java) for capture and target typing, [method references](/java-method-references#bound-unbound) for bound and unbound receivers, and [generics](/generics-in-java#erasure) for erasure.

## Reading a class file with javap {#javap}

A class file holds three things that matter here. The **constant pool** is a numbered table of names, types and literals; the rest of the file refers to its entries by number, written `#12`. Next come the class's fields and methods. Finally each method carries its **bytecode**, the instruction list for the JVM's stack machine. `javap` prints all of it. You give it a class path and a class name, as in `javap -c -p -cp out Main`, or the path of a class file, and choose how much to see:

| Option | Adds to the output |
|---|---|
| `-p` | private members, including the ones the compiler generates |
| `-c` | the bytecode of each method |
| `-v` | the constant pool, flags, descriptors and all attributes, including the bytecode; private members still need `-p` |

Without `-p`, `javap` hides exactly the private methods that lambdas compile to, so always pass it. The outputs below shorten package names (`java/lang/String` appears as `String`) and fold long lines before their comments; nothing else is changed.

The first half of the chapter disassembles one small class with one method per construct. Besides the methods shown, it has a constructor that stores `prefix`.

```java id="csample"
    private final char prefix;

    static long sum(int[] xs) {                    // loads, stores
        long total = 0;
        for (int x : xs) {
            total += x;
        }
        return total;
    }

    static List<String> single(String s) {         // new, invokespecial
        var list = new ArrayList<String>();
        list.add(Objects.requireNonNull(s));       // invokestatic
        return list;
    }

    static int apply(Function<String, Integer> f, String s) {
        return f.apply(s);                         // invokeinterface
    }

    Function<String, String> tag() {               // a capturing lambda
        return s -> prefix + s;
    }

    static Supplier<List<String>> fresh() {        // a constructor ref
        return ArrayList::new;
    }

    record Point(int x, int y) {}                  // a nested record
```

`javap -p` lists the members of `CSample` with their types written as in Java source. One member in that list is not in the source: `private String lambda$tag$0(String)`. It is the body of the lambda in `tag`, which the compiler turned into a private method of the class. It is an instance method because the lambda reads the field `prefix`, and reading a field needs `this`. The constructor reference `ArrayList::new` produced no extra method, because the constructor it refers to already exists. The record `Point` is missing from the list as well: every class, nested or not, gets a class file of its own, here `CSample$Point.class`.

<details><summary>The javap -p output, and the helper that runs javap</summary>

```text id="cmembers-out" output-of="cmembers"
public class CSample {
  private final char prefix;
  CSample(char);
  static long sum(int[]);
  static List<String> single(String);
  static int apply(Function<String, Integer>, String);
  Function<String, String> tag();
  static Supplier<List<String>> fresh();
  private String lambda$tag$0(String);
}
```

`javap` is one of the JDK tools that a program can run in-process through `java.util.spi.ToolProvider`, added in Java 9. This helper runs it on `CSample` and returns the lines of its output:

```java id="cjavap-run"
    static List<String> javap(String... options) {
        var out = new StringWriter();
        List<String> args = new ArrayList<>(List.of(options));
        args.addAll(List.of("-cp",
                System.getProperty("java.class.path"),
                "vf.appx.c.CSample"));
        ToolProvider.findFirst("javap").orElseThrow().run(
                new PrintWriter(out), new PrintWriter(out),
                args.toArray(String[]::new));
        return out.toString().lines().map(CJavap::shorten).toList();
    }
```

</details>

<Quiz id="q1" />

## A stack machine {#stack}

Reading bytecode means keeping track of a stack. The JVM runs each method with an **operand stack** and an array of **local variables**. Almost every instruction pops its operands from the stack and pushes its result. The local variables hold the parameters first, with `this` in slot 0 of an instance method, and then the method's own variables. Here is the bytecode of `static long sum(int[])`. The number before each instruction is its offset in bytes from the start of the method, which is what jumps refer to.

```text id="sum-out" output-of="cinstructions"
       0: lconst_0
       1: lstore_1
       2: aload_0
       3: astore_3
       4: aload_3
       5: arraylength
       6: istore        4
       8: iconst_0
       9: istore        5
      11: iload         5
      13: iload         4
      15: if_icmpge     36
      18: aload_3
      19: iload         5
      21: iaload
      22: istore        6
      24: lload_1
      25: iload         6
      27: i2l
      28: ladd
      29: lstore_1
      30: iinc          5, 1
      33: goto          11
      36: lload_1
      37: lreturn
```

`sum` is static, so the parameter `xs` is in slot 0. `lconst_0` pushes the `long` zero and `lstore_1` pops it into slot 1, which is `total`. A `long` or a `double` takes two slots, so `total` occupies slots 1 and 2, and the next free slot is 3. The enhanced `for` loop compiled to three hidden variables: a copy of the array reference in slot 3, its length in slot 4 and an index in slot 5. The loop variable `x` is slot 6.

- Offsets 11 to 15 push the index and the length and leave the loop, jumping to 36, when the index is not smaller than the length.
- Offsets 18 to 22 push the array and the index, load the element with `iaload` and store it in `x`.
- Offsets 24 to 29 are `total += x`: push `total`, push `x`, widen `x` to a `long` with `i2l`, add, and store the sum back into `total`.
- `iinc 5, 1` adds 1 to the index in place, without using the stack, and `goto 11` jumps back to the test.

Figure 1 freezes the second pass through the loop for `xs = {10, 20, 30}`, when `total` is 10 and `x` is 20.

![Two parts. Top: the local variable slots of sum. Slot 0 holds xs, slots 1 and 2 hold total equal to 10, slot 3 the copy of the array, slot 4 the length 3, slot 5 the index 1 and slot 6 x equal to 20. Bottom: the operand stack after each of the five instructions at offsets 24, 25, 27, 28 and 29. After lload_1 it holds 10; after iload 6 it holds 10 and 20; after i2l it holds 10 and 20 as a long; after ladd it holds 30; after lstore_1 it is empty and total is 30.](figures/stack-machine.svg)

*Figure 1. The statement `total += x` as five stack operations, with `total` = 10 and `x` = 20.*

The offsets grow by the length of each instruction. Most instructions are a single byte. `istore 4` takes two bytes, the opcode and the slot number, while `istore_0` to `istore_3` have the slot built into the opcode. `if_icmpge` and `goto` take three bytes, the opcode and a two-byte jump distance, and so does `iinc 5, 1`.

Most opcodes start with a letter that names the type they work on: `i` for `int`, `l` for `long`, `f` for `float`, `d` for `double` and `a` for a reference. The JVM computes `boolean`, `byte`, `char` and `short` values as `int`s, so those use the `i` instructions too. This is why bytecode that works on `Integer` objects is full of `a` instructions and calls to `valueOf` and `intValue`, while bytecode on plain `int`s is not. The families you will meet most often:

| Instructions | Meaning |
|---|---|
| `iload`, `lload`, `aload` | push a local variable; `aload_0` is `this` in an instance method |
| `istore`, `lstore`, `astore` | pop into a local variable |
| `iconst_1`, `bipush`, `ldc` | push a constant; `ldc` takes it from the constant pool |
| `iadd`, `ladd`, `i2l` | arithmetic and conversions |
| `iaload`, `aaload`, `arraylength` | read an array |
| `getfield`, `putfield`, `getstatic` | read or write a field |
| `new`, `dup`, `pop` | allocate an object; copy or drop the top of the stack |
| `checkcast`, `instanceof` | cast, type test |
| `if_icmpge`, `ifeq`, `goto` | conditional and unconditional jumps |
| `ireturn`, `lreturn`, `areturn`, `return` | return a value of that type, or nothing |
| `athrow` | throw the exception on top of the stack |

<Quiz id="q2" />

## Five ways to call a method {#invoke}

There are five call instructions, and functional code uses all of them. Here are the methods `single` and `apply`:

```text id="calls-out" output-of="cinstructions"
static List<String> single(String);
  Code:
       0: new           #13  // class ArrayList
       3: dup
       4: invokespecial #15  // Method ArrayList."<init>":()V
       7: astore_1
       8: aload_1
       9: aload_0
      10: invokestatic  #16
            // Method Objects.requireNonNull:(LObject;)LObject;
      13: checkcast     #22  // class String
      16: invokevirtual #24  // Method ArrayList.add:(LObject;)Z
      19: pop
      20: aload_1
      21: areturn

static int apply(Function<String, Integer>, String);
  Code:
       0: aload_0
       1: aload_1
       2: invokeinterface #28,  2
             // InterfaceMethod Function.apply:(LObject;)LObject;
       7: checkcast     #33  // class Integer
      10: invokevirtual #35  // Method Integer.intValue:()I
      13: ireturn
```

- **`invokestatic`** calls a static method, which has no receiver: `Objects.requireNonNull` at offset 10 of `single`.
- **`invokevirtual`** calls an instance method declared in a class and picks the implementation from the receiver's run-time class: `ArrayList.add` at offset 16, `Integer.intValue` in `apply`.
- **`invokeinterface`** does the same for a method declared in an interface. Every call of a lambda goes through it, because the caller only knows the interface: `f.apply(s)` is an `invokeinterface` of `Function.apply`. The 2 after the pool index counts the argument slots, receiver included.
- **`invokespecial`** calls a method with no dispatch at all: a constructor (named `<init>`), a `super.m()` call, and private methods in class files older than Java 11. In `single`, `new` allocates an uninitialized object, `dup` copies the reference, `invokespecial` runs the constructor on one copy, and `astore_1` keeps the other in `list`.
- **`invokedynamic`** calls whatever a bootstrap method chose the first time the instruction ran. It is the subject of the rest of the chapter.

The source of `apply` calls `f.apply(s)` on a `Function<String, Integer>`, but the bytecode calls `apply` with the type `(Object)Object`. After [erasure](/generics-in-java#erasure) every `Function` has the same `apply` method. The compiler therefore adds a `checkcast` to `Integer` and, because `apply` returns an `int`, an `invokevirtual` of `intValue`, which is the unboxing. `single` has a `checkcast` for the same reason: `requireNonNull` is generic and returns `Object` after erasure. Casts like these are where a wrong value hidden in a generic collection finally fails, often far from the line that put it there.

<Quiz id="q3" />

## The constant pool {#pool}

An instruction never contains a name. `invokevirtual #24` contains the index 24 of an entry in the constant pool, and entries refer to other entries until every chain ends in plain strings, the `Utf8` entries. Figure 2 follows the chain for the call to `ArrayList.add`.

![A tree of constant-pool entries. At the top, the instruction invokevirtual #24. Below it, entry #24, a Methodref made of #13 and #25. Entry #13 is a Class that points to #14, the Utf8 string ArrayList. Entry #25 is a NameAndType made of #26 and #27; #26 is the Utf8 string add and #27 is the Utf8 string (LObject;)Z.](figures/pool-chain.svg)

*Figure 2. Resolving `invokevirtual #24`: a method reference is a class plus a name and a type.*

A `Methodref` is a `Class` plus a `NameAndType`, and a `NameAndType` is a name plus a **descriptor**. Descriptors write each primitive type as one letter: `I` for `int`, `J` for `long`, `Z` for `boolean`, `B` for `byte`, `C` for `char`, `S` for `short`, `F` for `float`, `D` for `double` and `V` for `void`. An array is `[` followed by its element type, and a class is `L`, its name and a semicolon. So `(LObject;)Z` reads "takes an `Object`, returns a `boolean`", which is `ArrayList.add`. The pool also has an `InvokeDynamic` kind of entry, which holds an index into a table of bootstrap methods and a `NameAndType` for the call; the section on [invokedynamic](#invokedynamic) reads one.

`javap -v` also prints the class header. The **major version** of `CSample.class` is 69, which identifies a class file of Java 25. The number is the Java release plus 44, so Java 8 wrote 52, Java 17 wrote 61 and Java 21 wrote 65. A JVM refuses a class file newer than itself with an `UnsupportedClassVersionError` that names this number, which is the usual symptom of compiling with a newer JDK than the one that runs the program.

After the methods, `javap -v` prints the class's **attributes**. `BootstrapMethods` is the table that `invokedynamic` uses. `InnerClasses` records every nested class the file mentions, its own `Point` and other classes' nested classes such as `MethodHandles.Lookup`. `NestMembers` lists the classes of the **nest** whose host is `CSample`, here only `CSample$Point`. Since Java 11 (JEP 181) the members of a nest may use each other's private members directly. Before that, the compiler generated hidden accessor methods whenever a nested class touched a private member of its outer class.

<details><summary>The class header, two pool chains and the attributes of CSample</summary>

```text id="cpool-out" output-of="cpool"
-- header --
minor version: 0
major version: 69
flags: (0x0021) ACC_PUBLIC, ACC_SUPER
-- constant pool, from #24 --
   #13 = Class              #14  // ArrayList
   #14 = Utf8               ArrayList
   #24 = Methodref          #13.#25  // ArrayList.add:(LObject;)Z
   #25 = NameAndType        #26:#27  // add:(LObject;)Z
   #26 = Utf8               add
   #27 = Utf8               (LObject;)Z
-- constant pool, from #39 --
   #32 = Utf8               apply
   #39 = InvokeDynamic      #0:#40  // #0:apply:(LCSample;)LFunction;
   #40 = NameAndType        #32:#41  // apply:(LCSample;)LFunction;
   #41 = Utf8               (LCSample;)LFunction;
-- BootstrapMethods: --
  0: #107 REF_invokeStatic LambdaMetafactory.metafactory:(...)CallSite;
    Method arguments:
      #95 (LObject;)LObject;
      #96 REF_invokeVirtual CSample.lambda$tag$0:(LString;)LString;
      #99 (LString;)LString;
  1: #107 REF_invokeStatic LambdaMetafactory.metafactory:(...)CallSite;
    Method arguments:
      #100 ()LObject;
      #102 REF_newInvokeSpecial ArrayList."<init>":()V
      #103 ()LList;
  2: #114 REF_invokeStatic
        StringConcatFactory.makeConcatWithConstants:(...)CallSite;
    Method arguments:
      #105 \u0001\u0001
-- InnerClasses: --
  static final #121= #92 of #8;
        // Point=class CSample$Point of class CSample
  public static final #126= #122 of #124;
        // Lookup=class MethodHandles$Lookup of class MethodHandles
-- NestMembers: --
  CSample$Point
```

</details>

<Quiz id="q4" />

## Where lambda bodies go {#bodies}

With `javap` in hand, we can look at lambdas directly. This class returns three lambdas that capture different things, and one method reference:

```java id="sample"
    Supplier<String> noCapture() {
        return () -> "constant";                   // captures nothing
    }

    Function<String, String> capturesLocal(String suffix) {
        return s -> s + suffix;                    // captures a value
    }

    Supplier<String> capturesThis() {
        return () -> greeting;                     // captures this
    }

    Function<String, Integer> reference() {
        return String::length;                  // no synthetic method
    }
```

`greeting` is a private field of `Sample` that holds `"hello"`. A short program disassembles the class three times and prints three blocks: the methods from `javap -p`, every `invokedynamic` instruction from `javap -c`, and the start of the bootstrap table from `javap -v`.

```text id="disassemble-out" output-of="disassemble"
-- methods (javap -p) --
public vf.ch09.Sample();
Supplier<String> noCapture();
Function<String, String> capturesLocal(String);
Supplier<String> capturesThis();
Function<String, Integer> reference();
private String lambda$capturesThis$0();
private static String lambda$capturesLocal$0(String, String);
private static String lambda$noCapture$0();
-- call sites (javap -c) --
0: invokedynamic #15,  0  // InvokeDynamic #0:get:()LSupplier;
1: invokedynamic #19,  0  // InvokeDynamic #1:apply:(LString;)LFunction;
1: invokedynamic #23,  0  // InvokeDynamic #2:get:(Lvf/ch09/Sample;)LSupplier;
0: invokedynamic #26,  0  // InvokeDynamic #3:apply:()LFunction;
2: invokedynamic #29,  0  // InvokeDynamic #4:makeConcatWithConstants:(LString;LString;)LString;
-- bootstrap methods (javap -v) --
0: #86 REF_invokeStatic LambdaMetafactory.metafactory:(...)LCallSite;
Method arguments:
#59 ()LObject;
#61 REF_invokeStatic vf/ch09/Sample.lambda$noCapture$0:()LString;
#64 ()LString;
1: #86 REF_invokeStatic LambdaMetafactory.metafactory:(...)LCallSite;
Method arguments:
#65 (LObject;)LObject;
```

In the first block, for each lambda the compiler generated a **synthetic method**, a private method named `lambda$`, the enclosing method's name, `$` and a number, whose body is the lambda's body.

- The lambda that captures nothing became a `static` method with no parameters.
- The lambda that captures `suffix` became a `static` method with an extra parameter for the captured value, placed in front of the lambda's own parameter `s`. Captured variables are passed in as arguments, which means they are copied, and that is why they must be [effectively final](/packages-nested-classes-and-access-control-in-java#capture): a later change to the variable could never reach the copy.
- The lambda that reads the field `greeting` became an instance method, since it needs `this`. A lambda that uses a field captures `this` and reads the field through it.
- The method reference generated nothing, because its body, `String.length`, already exists.

The number at the end distinguishes lambdas in the same method; javac in JDK 25 counts from 0 within each method, so all three end in `$0` here. The javac of Java 21 counted through the whole class and would have named them `lambda$noCapture$0`, `lambda$capturesLocal$1` and `lambda$capturesThis$2`. A lambda nested inside another lambda gets a synthetic method of its own as well. The names are a compiler detail, and only serialization (later in this chapter) depends on them.

So far no class implements `Supplier` or `Function`. That class is not in any class file, because it is created while the program runs. Figure 3 shows the three pieces of the capturing lambda: the source, what javac writes into `Sample.class`, and the class that appears at run time.

![Three boxes from top to bottom. The source line return s -> s + suffix in Sample.capturesLocal. Then Sample.class, written by javac: capturesLocal pushes suffix with aload_1 and executes invokedynamic apply with type (String)Function, and a private static method lambda$capturesLocal$0 taking two Strings holds the body. Then, created at run time by LambdaMetafactory, a hidden class Sample$$Lambda that implements Function, keeps the captured suffix in a field, and whose apply method calls lambda$capturesLocal$0 with suffix and s.](figures/lambda-anatomy.svg)

*Figure 3. A capturing lambda in three pieces. The body is a private method, the class file holds one `invokedynamic`, and the class implementing `Function` exists only at run time.*

<Quiz id="q5" />

## invokedynamic and bootstrap methods {#invokedynamic}

The second block of the output shows that each method creates its function object with a single instruction, `invokedynamic`. Before Java 7, every JVM call instruction named its target method in the class file. An `invokedynamic` call site names a **bootstrap method** instead, which the JVM calls the first time the instruction executes. The bootstrap method decides what the call site should do and returns a `java.lang.invoke.CallSite` object that holds a method handle. Every later execution of the same instruction invokes the call site's target directly, with no more bootstrapping. For a lambda the call site is a `ConstantCallSite`, whose target never changes; a `MutableCallSite` lets a language runtime change the target later.

![Two stacked panels. First execution: the invokedynamic call site is not yet linked, so the JVM calls the bootstrap method LambdaMetafactory.metafactory with the lookup, the name get, the call site type and the three static arguments from the BootstrapMethods table; the metafactory defines a hidden class and returns a CallSite whose target creates or returns the function object. Every later execution: the call site invokes its target directly, and the bootstrap method is not called again.](figures/indy-linkage.svg)

*Figure 4. An `invokedynamic` call site is linked once, on its first execution. Later executions go straight to the linked target.*

The type in each call site's comment has the captured values as its parameters and the function object as its result: `()LSupplier;` for `noCapture`, which captures nothing; `(LString;)LFunction;` for `capturesLocal`, which captures `suffix`; `(Lvf/ch09/Sample;)LSupplier;` for `capturesThis`, which captures `this`; and `()LFunction;` for `String::length`. The offsets agree: `capturesLocal` and `capturesThis` first push the captured value with one instruction, so their `invokedynamic` sits at offset 1. The number after `#` in the comment, from `#0` to `#4`, is the call site's entry in the table of bootstrap methods.

That table is the third block, the `BootstrapMethods` attribute. For lambdas the bootstrap method is `LambdaMetafactory.metafactory`, and each entry passes it three constant arguments. For the first lambda they are the erased type of the interface method (`()Object`, since `Supplier.get` returns `Object` after erasure), a **method handle** constant that points to `lambda$noCapture$0`, and the specialized type `()String`. With these the metafactory knows which method to delegate to and how the types line up. The handle names the kind of access as well: `REF_invokeStatic` for a static synthetic method, `REF_invokeVirtual` for the instance method that `CSample.tag` uses, and `REF_newInvokeSpecial` for `ArrayList::new`, a handle to the constructor itself. Handles like these are why most method references need no synthetic method. A few still get one because a single handle cannot express them: an array constructor such as `int[]::new`, a varargs method referenced at a fixed arity, and `super::m`.

The last call site in the second block comes from the body of the capturing lambda. There, `s + suffix` compiled to another `invokedynamic` instead of a chain of `StringBuilder` calls, and its bootstrap method is `makeConcatWithConstants` in `StringConcatFactory`. String concatenation has worked this way since Java 9 (JEP 280). Its bootstrap arguments include a recipe in which each `\u0001` stands for one argument, and the strategy for building the string is chosen at run time, so it can improve without recompiling your code.

> [!DEEPER] Going deeper
> Why not compile each lambda to an anonymous inner class, as early prototypes of Java 8 did? An inner class would freeze the translation into every class file: one extra `.class` file per lambda, each read from the jar, loaded and verified on first use, with its implementation fixed forever. With `invokedynamic`, the class file only says "here is a method, make an instance of this interface from it", and the JDK is free to change how that happens. It has done so: lambda classes became hidden classes in Java 15, and the code that generates them has been rewritten several times, without any application being recompiled. The same idea carries [records' `toString`, `equals` and `hashCode`](/java-records#compiled) and the `typeSwitch` call site at the start of a [pattern-matching `switch`](/record-and-unnamed-patterns#compiled) (Java 21).

In one sentence for an interview: `invokedynamic` is a call instruction whose target is chosen by a bootstrap method the first time it runs and kept in a call site object that later executions call directly, and for a lambda that target, which never changes, produces the function object.

<details><summary>The invokedynamic call sites of CSample</summary>

```text id="cindy-out" output-of="cindy"
Function<String, String> tag();
  Code:
       0: aload_0
       1: invokedynamic #39,  0
             // InvokeDynamic #0:apply:(LCSample;)LFunction;
       6: areturn

private String lambda$tag$0(String);
  Code:
       0: aload_0
       1: getfield      #7  // Field prefix:C
       4: aload_1
       5: invokedynamic #46,  0
         // InvokeDynamic #2:makeConcatWithConstants:(CLString;)LString;
      10: areturn

static Supplier<List<String>> fresh();
  Code:
       0: invokedynamic #42,  0  // InvokeDynamic #1:get:()LSupplier;
       5: areturn
```

`tag` pushes `this`, the one value its lambda captures, and the call site type `(LCSample;)LFunction;` says exactly that. The lambda's body reads the `char` field and concatenates with a second `invokedynamic`. `fresh` captures nothing, so its call site type is `()LSupplier;`.

</details>

## Method handles {#handles}

The bootstrap arguments include a method handle, and the call site that the bootstrap method returns holds another. **Method handles**, added in Java 7 together with `invokedynamic`, are the JVM's own function values: typed, directly executable references to a method, a constructor or a field. Lambdas are built on them, and they are useful on their own as a faster and stricter alternative to reflection.

You get a handle from a `MethodHandles.Lookup`, which carries the access rights of the class that created it, by naming the method and giving its type as a `MethodType`, return type first:

```java id="handles-find"
        MethodHandles.Lookup lookup = MethodHandles.lookup();

        MethodHandle max = lookup.findStatic(Math.class, "max",
                MethodType.methodType(int.class, int.class, int.class));
        MethodHandle length = lookup.findVirtual(String.class, "length",
                MethodType.methodType(int.class));
        MethodHandle newList = lookup.findConstructor(ArrayList.class,
                MethodType.methodType(void.class));

        int m = (int) max.invokeExact(3, 7);          // exact types
        int n = (int) length.invokeExact("handles");  // receiver first
        Object list = newList.invoke();               // adapts types
```

`invokeExact` requires the call to match the handle's type exactly, including the cast on the result. `invoke` converts arguments and results as an ordinary method call would. `m` is 7, the larger of 3 and 7, and `n` is 7, the length of `"handles"`. A handle for an instance method takes the receiver as its first argument, which is the unbound receiver of a [method reference](/java-method-references#bound-unbound). Each handle has a type, printed compactly: `(int,int)int` for `max`, `(String)int` for `length` and `()ArrayList` for the constructor, which returns the new object.

Handles can be transformed. `bindTo` fixes the first argument, which is [partial application](/composing-functions#currying), and turns an unbound receiver into a bound one: `length.bindTo("hello")` is a handle that takes nothing and returns 5. Calling `max` through `invokeExact` with a `long` result fails at run time with a `WrongMethodTypeException`, even though Java would happily widen an `int` to a `long`. Handles are fast when the JIT compiler can treat them as constants, for example a handle in a `static final` field or the target of a call site: it then inlines the call as if it were a direct call, and with `invokeExact` no type adaptation is needed on the way. Reflection's `Method.invoke` takes its arguments as an `Object` array, so primitives are boxed on every call; since Java 18 it is itself built on method handles (JEP 416).

<details><summary>Types, bindTo and the wrong type, with the output</summary>

```java id="handles-rest"
        System.out.println(max.type());
        System.out.println(length.type());
        System.out.println(newList.type());

        MethodHandle helloLength = length.bindTo("hello");
        MethodHandle add = lookup.findVirtual(List.class, "add",
                MethodType.methodType(boolean.class, Object.class));
        @SuppressWarnings("unchecked")
        List<String> names = (List<String>) newList.invoke();
        MethodHandle addName = add.bindTo(names);
        addName.invoke("Ada");
        addName.invoke("Alan");
        System.out.println((int) helloLength.invokeExact() + " "
                + names);

        try {
            long wrong = (long) max.invokeExact(3, 7);  // not (II)J
            System.out.println(wrong);
        } catch (java.lang.invoke.WrongMethodTypeException e) {
            System.out.println("invokeExact: " + e.getClass()
                    .getSimpleName());
        }
```

The first line of output comes from printing `m`, `n` and the new list.

```text id="handles-out" output-of="handles"
7 7 []
(int,int)int
(String)int
()ArrayList
5 [Ada, Alan]
invokeExact: WrongMethodTypeException
```

</details>

<Quiz id="q6" />

## Building a lambda by hand {#by-hand}

With method handles you can do in plain Java what `invokedynamic` does for a lambda, by calling `LambdaMetafactory.metafactory` yourself. Here is the method reference `String::length`, as a `Function<String, Integer>`, built without the compiler's help:

```java id="byhand-function"
        // what javac would emit for:  Function<String, Integer> f =
        //                                 String::length;
        MethodHandle impl = lookup.findVirtual(String.class, "length",
                MethodType.methodType(int.class));
        CallSite site = LambdaMetafactory.metafactory(
                lookup,
                "apply",                                    // SAM name
                MethodType.methodType(Function.class),      // factory
                MethodType.methodType(Object.class,         // erased
                                      Object.class),        //   SAM
                impl,                                       // target
                MethodType.methodType(Integer.class,        // actual
                                      String.class));       //   SAM
        @SuppressWarnings("unchecked")
        Function<String, Integer> length =
                (Function<String, Integer>) site.getTarget()
                                                .invokeExact();
```

The six arguments are the three that the JVM passes to every bootstrap method, followed by the three constants from the `BootstrapMethods` table:

1. the lookup, whose access rights decide which methods the generated class may call;
2. the name of the interface's single abstract method (SAM), `apply`;
3. the **factory type**, the type of the call site: its parameters are the captured values and its result is the interface, here `()Function` because nothing is captured;
4. the erased type of the interface method, `(Object)Object`;
5. the handle of the implementation, `String.length`;
6. the instantiated type, `(String)Integer`, which the metafactory uses to insert the casts and the boxing.

The call site's target is a factory for function objects. Invoking it with no arguments returns a working `Function`, and the metafactory boxes the `int` from `length` into an `Integer`. Mapped over `"map"`, `"filter"` and `"gather"` it gives `[3, 6, 6]`, and the class of the result is a hidden class, like that of any lambda. A capturing lambda differs only in its factory type, which takes the captured values as parameters. With the factory type `(String)Supplier` and the handle of `toUpperCase`, invoking the factory with `"hello"` gives a `Supplier` that returns `HELLO`: the bound method reference `"hello"::toUpperCase`, built by hand.

Frameworks use this technique to turn methods found by reflection, such as getters or event handlers, into fast function objects once at startup, instead of calling `Method.invoke` on every use.

<details><summary>Using the function, and a capturing lambda by hand</summary>

```java id="byhand-rest"
        System.out.println(List.of("map", "filter", "gather").stream()
                .map(length).toList());
        System.out.println("hidden class: "
                + length.getClass().isHidden());

        // a capturing lambda: the factory takes the captured value
        CallSite upper = LambdaMetafactory.metafactory(
                lookup,
                "get",
                MethodType.methodType(Supplier.class, String.class),
                MethodType.methodType(Object.class),
                lookup.findVirtual(String.class, "toUpperCase",
                        MethodType.methodType(String.class)),
                MethodType.methodType(String.class));
        @SuppressWarnings("unchecked")
        Supplier<String> shout =
                (Supplier<String>) upper.getTarget()
                                        .invokeExact("hello");
        System.out.println(shout.get());
```

```text id="byhand-out" output-of="byhand"
[3, 6, 6]
hidden class: true
HELLO
```

</details>

## Hidden classes {#hidden}

When the metafactory links a call site, it generates a small class that implements the functional interface and whose method calls the synthetic method, or the referenced method for a method reference. A capturing lambda's class also has a field for each captured value. Since Java 15 (JEP 371) the metafactory defines this class as a **hidden class**. Asked about itself, the class of `Runnable r = () -> { }` in a class `HiddenLambda` reports that it is hidden and synthetic, that its name is `HiddenLambda$$Lambda/0x...` followed by a hexadecimal number, and that its nest host is `HiddenLambda`. `Class.forName` with that name throws `ClassNotFoundException`.

A hidden class has a name, but it cannot be found by that name. The slash makes the name invalid as a binary class name, no class loader records it, and so nothing can link against it or look it up. It is a **nestmate** of the class that contains the lambda, which is how it may call that class's private synthetic method. Hidden classes in general can be unloaded as soon as they are unreachable, even while the class loader that defined them is alive. The metafactory, however, defines lambda classes with the `STRONG` option, so a lambda's class stays loaded as long as the class loader of the class that contains the lambda. The hexadecimal part differs from run to run, so the program masks it.

<details><summary>The program, its output, and dumping the generated classes</summary>

```java id="hidden-src"
        Runnable r = () -> { };
        Class<?> c = r.getClass();

        System.out.println("hidden:     " + c.isHidden());
        System.out.println("synthetic:  " + c.isSynthetic());
        System.out.println("name:       "
                + c.getName().replaceAll("0x[0-9a-f]+", "0x..."));
        System.out.println("nest host:  " + c.getNestHost().getName());
        try {
            Class.forName(c.getName());
        } catch (ClassNotFoundException e) {
            System.out.println("forName:    ClassNotFoundException");
        }
```

```text id="hidden-out" output-of="hiddenlambda"
hidden:     true
synthetic:  true
name:       vf.ch09.HiddenLambda$$Lambda/0x...
nest host:  vf.ch09.HiddenLambda
forName:    ClassNotFoundException
```

To look at a generated class, ask the JDK to write the lambda classes to disk:

```console
java -Djdk.invoke.LambdaMetafactory.dumpProxyClassFiles=true Main
```

The class files appear in a directory named `DUMP_LAMBDA_PROXY_CLASS_FILES` in the current directory, one per linked lambda, and `javap -c -p` reads them like any other class file. Inside, `apply` or `get` loads the captured fields and calls the synthetic method.

</details>

## When lambdas allocate {#allocation}

A lambda expression evaluates to an object, but not always to a new object. A lambda that captures nothing has no state, so one instance is enough: the metafactory creates a single object when it links the call site, and the call site returns it every time. A capturing lambda must create a new object at each evaluation to hold the captured values. Method references follow the same rule: static and unbound references capture nothing, while a bound reference captures its receiver. Four small factory methods test this, each called twice and the results compared with `==`:

<details><summary>The four factories and the comparisons</summary>

```java id="identity-src"
    static Supplier<String> constant() {
        return () -> "same";
    }

    static Supplier<String> capturing(String value) {
        return () -> value;
    }

    static Function<String, Integer> unbound() {
        return String::length;
    }

    static Supplier<Integer> bound(String s) {
        return s::length;
    }

        System.out.println("non-capturing lambda:  "
                + (constant() == constant()));
        System.out.println("capturing lambda:      "
                + (capturing("x") == capturing("x")));
        System.out.println("unbound method ref:    "
                + (unbound() == unbound()));
        System.out.println("bound method ref:      "
                + (bound("x") == bound("x")));
```

</details>

```text id="identity-out" output-of="identity"
non-capturing lambda:  true
capturing lambda:      false
unbound method ref:    true
bound method ref:      false
```

The single instance belongs to one call site, that is, to one lambda expression in the source. Two textually identical lambdas on two lines are two call sites with two hidden classes and two objects, while the same non-capturing lambda evaluated three times in a loop returns one object. Lambdas do not override `equals`, so `equals` is the same identity test as `==`. That gives a classic bug with listeners. Each evaluation of `owner::onEvent` creates a new object, so a call like `listeners.remove(owner::onEvent)` finds nothing to remove. Keep the reference in a variable or field, and remove that same object.

<details><summary>Call sites, loops and the listener bug in one program</summary>

```java title="Sites.java"
import java.util.ArrayList;
import java.util.List;
import java.util.function.Supplier;

public class Sites {
    static Supplier<String> make() {
        return () -> "same";
    }

    void onEvent() {
    }

    public static void main(String[] args) {
        Supplier<String> first = () -> "same";
        Supplier<String> second = () -> "same";
        List<Runnable> made = new ArrayList<>();
        for (int i = 0; i < 3; i++) {
            made.add(() -> { });
        }
        System.out.println("make() == make():      " + (make() == make()));
        System.out.println("loop, first == third:  " + (made.get(0) == made.get(2)));
        System.out.println("first == second:       " + (first == second));
        System.out.println("first.equals(second):  " + first.equals(second));

        Sites owner = new Sites();
        Runnable added = owner::onEvent;
        Runnable again = owner::onEvent;
        List<Runnable> listeners = new ArrayList<>(List.of(added));
        System.out.println("remove(again):         " + listeners.remove(again));
        System.out.println("remove(added):         " + listeners.remove(added));
    }
}
```

```text output-of="Sites.java"
make() == make():      true
loop, first == third:  true
first == second:       false
first.equals(second):  false
remove(again):         false
remove(added):         true
```

</details>

> [!WARNING]
> The Java Language Specification deliberately leaves lambda identity open: evaluating a lambda expression may produce a new object or return an existing one. The results above describe the current JDK and are not a promise. Do not compare function objects with `==`, synchronize on them, or use them as keys whose identity matters. If you need to recognize a function later, give it a name: keep the object in a field, or wrap it in a record or an enum constant.

The allocation of a capturing lambda is often removed altogether. When the object does not outlive the method that creates it, the JIT compiler's escape analysis can keep the captured values in registers and skip the object; [performance of modern Java](/performance-of-modern-java#escape) shows how to check.

<Quiz id="q7" />

## Serializable lambdas {#serializable}

A lambda whose target type is serializable is compiled differently. You make the target serializable with an [intersection cast](/generics-in-depth#intersection), a cast to a type such as `Function<String, Integer> & Serializable`. The bootstrap method is then `LambdaMetafactory.altMetafactory`, and the generated class gets a `writeReplace` method. When the object is written, serialization calls `writeReplace` and writes what it returns, a `java.lang.invoke.SerializedLambda`, which describes the lambda by name: the capturing class (the class that contained the lambda), the functional interface and its method, the implementation class, method name and handle kind, and the captured values.

For the serializable `String::length` in a class `SerializedLambdaDemo`, the description names the capturing class `vf/ch09/SerializedLambdaDemo`, the interface method `java/util/function/Function.apply` and the implementation `java/lang/String.length` with kind `invokeVirtual`. On reading, `SerializedLambda` asks the capturing class to recreate the lambda through a synthetic method named `$deserializeLambda$`, which the compiler adds to every class with serializable lambdas. After a round trip through an `ObjectOutputStream` and an `ObjectInputStream`, the copy applied to `"four"` returns 4.

<details><summary>Inspecting the serialized form, and a round trip</summary>

```java id="serial-src"
        Function<String, Integer> length =
                (Function<String, Integer> & Serializable)
                        String::length;

        Method replace = length.getClass()
                .getDeclaredMethod("writeReplace");
        replace.setAccessible(true);
        var form = (SerializedLambda) replace.invoke(length);

        System.out.println("capturing class: "
                + form.getCapturingClass());
        System.out.println("interface:       "
                + form.getFunctionalInterfaceClass() + "."
                + form.getFunctionalInterfaceMethodName());
        System.out.println("implementation:  "
                + form.getImplClass() + "."
                + form.getImplMethodName() + " ("
                + MethodHandleInfo.referenceKindToString(
                        form.getImplMethodKind()) + ")");

        var bytes = new ByteArrayOutputStream();
        try (var out = new ObjectOutputStream(bytes)) {
            out.writeObject(length);
        }
        try (var in = new ObjectInputStream(
                new ByteArrayInputStream(bytes.toByteArray()))) {
            @SuppressWarnings("unchecked")
            var copy = (Function<String, Integer>) in.readObject();
            System.out.println("after round trip: "
                    + copy.apply("four"));
        }
```

```text id="serial-out" output-of="serial"
capturing class: vf/ch09/SerializedLambdaDemo
interface:       java/util/function/Function.apply
implementation:  java/lang/String.length (invokeVirtual)
after round trip: 4
```

</details>

> [!WARNING]
> A serialized lambda refers to its synthetic method by name. javac names serializable lambdas differently from the others: `lambda$`, the enclosing method, a hash of the lambda's shape (the enclosing method's signature, the functional interface, the variable it is assigned to and its captured variables) and a counter, as in `lambda$main$7796d039$1`. Lambdas of the same shape in the same method share the hash and are told apart only by their order. Adding such a lambda before another one, or reordering them, therefore makes a stored name point to a different body in the next version of the class. Other edits, such as changing what a lambda captures, make the name disappear, and deserialization fails. Another compiler may choose different names altogether. Serialized lambdas also expose private implementation details and have been a source of security problems. If a function must be stored or sent over a network, send data that identifies it, such as an enum constant or a value of a [sealed type](/sealed-types), and map the data back to a function on the other side.

<Quiz id="q8" />

## Lambdas in stack traces {#stack-traces}

The synthetic methods appear in stack traces under their generated names, as [debugging lambdas](/lambda-expressions-in-depth#debugging) showed from the outside. Take a lambda that parses a number and is applied to the text `"forty-two"`. Printing the class and method of each frame of the resulting `NumberFormatException` gives, from the top: `NumberFormatException.forInputString`, `Integer.parseInt` twice (the one-argument version calls the two-argument one), `LambdaTrace.lambda$main$0`, and `LambdaTrace.main`.

The frame of the hidden class is missing. `main` called `apply` on the hidden class, and `apply` called `lambda$main$0`, but the JVM leaves frames of hidden classes out of stack traces by default. To see them, run `java` with the options `-XX:+UnlockDiagnosticVMOptions` and `-XX:+ShowHiddenFrames`. In a trace, `lambda$main$0` points to the first lambda written in `main`, and the line number next to it in a full trace points to the lambda's body.

<details><summary>The program and its output</summary>

```java title="LambdaTrace.java"
import java.util.function.Function;

public class LambdaTrace {
    public static void main(String[] args) {
        Function<String, Integer> parse =
                text -> Integer.parseInt(text.strip());
        try {
            parse.apply("forty-two");
        } catch (NumberFormatException e) {
            for (StackTraceElement frame : e.getStackTrace()) {
                System.out.println(frame.getClassName() + "."
                        + frame.getMethodName());
            }
        }
    }
}
```

```text output-of="LambdaTrace.java"
java.lang.NumberFormatException.forInputString
java.lang.Integer.parseInt
java.lang.Integer.parseInt
LambdaTrace.lambda$main$0
LambdaTrace.main
```

</details>

> [!REALRUN] On a real machine
> The same program on an x86-64 machine with JDK 25, run with `-XX:+UnlockDiagnosticVMOptions` and `-XX:+ShowHiddenFrames`. The frame of the hidden class appears between the lambda's body and `main`:
>
> ```text id="trace-hidden"
> java.lang.NumberFormatException.forInputString
> java.lang.Integer.parseInt
> java.lang.Integer.parseInt
> LambdaTrace.lambda$main$0
> LambdaTrace$$Lambda/0x0000000011040210.apply
> LambdaTrace.main
> ```

## What lambdas cost {#cost}

A lambda has three costs. **Linkage** is paid once per call site, when the bootstrap method runs and the hidden class is generated. It is small, but it adds up at startup in programs with thousands of lambdas, and class-data sharing and the ahead-of-time cache of recent JDKs can store linked lambdas to reduce it. **Creation** is paid at each evaluation of a capturing lambda, which allocates an object. **Invocation** is paid on every call.

A JMH benchmark measured creation and invocation for a non-capturing lambda, a capturing lambda and an anonymous class that captures the same value. All the numbers are a few nanoseconds at most, and much of that is the cost of handing the result to JMH so that it cannot be optimized away. Creating a non-capturing lambda is the cheapest, since it returns the cached instance. The capturing lambda took about 17% longer and the anonymous class about 10% longer, because both allocate an object, and allocation in the JVM is little more than moving a pointer forward. Calling any of the three costs the same, about 1 ns: once the JIT compiler has inlined the call, a lambda is as fast as the code in its body.

> [!REALRUN] On a real machine
> JMH on an Apple M3 Pro with JDK 25, average time per operation in nanoseconds. The benchmark consumes each result in a `Blackhole`, which also stops the JIT compiler from removing the allocation:
>
> ```java id="bench-create"
>     @Benchmark
>     public void capturingLambda(Blackhole bh) {
>         if (operation.equals("create")) {
>             int v = value;
>             bh.consume((IntSupplier) () -> v);       // a new object
>         } else {
>             bh.consume(capturing.getAsInt());
>         }
>     }
> ```
>
> | Kind | create | call |
> |---|---|---|
> | Non-capturing lambda | 1.63 ± 0.18 | 0.92 ± 0.03 |
> | Capturing lambda | 1.91 ± 0.03 | 0.97 ± 0.04 |
> | Anonymous class | 1.79 ± 0.01 | 1.00 ± 0.13 |

So write lambdas for clarity. The places where their cost matters, such as an allocation in the innermost loop of a hot path, are rare, and a profiler finds them better than guessing does. The next chapter, [your first streams](/do-you-know-java-streams#anatomy), puts these function objects to work: every stage of a stream pipeline receives a lambda or a method reference, linked by exactly the call sites you have read here.
