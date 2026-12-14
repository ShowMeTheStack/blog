---
title: "Reference: The JDK Toolbox (jshell, java, javap, jcmd, jfr, JMH)"
slug: "java-toolbox"
date: "2026-12-14"
updated: "2026-12-14"
description: "A field guide to the JDK's command-line tools: jshell, the javac and java options worth knowing, javap, jcmd for a running JVM, flight recordings with jfr, and the setup of a JMH benchmark project."
tags: [java, jdk, jshell, javac, java-launcher, javap, jcmd, jfr, jmh, thread-dump]
series: "Java"
series_order: 85
teaches: [java-launcher-options, jcmd-diagnostics, jfr-recordings, jmh-project-setup]
mentions: [jshell-repl, javac-and-java-commands, javac-d-output-dir, classpath, single-file-source-launch, compact-source-files-jdk25, bytecode-and-class-files, javap-disassembly, constant-pool-and-attributes, final-constants, gc-algorithms-g1-zgc, gc-logging-and-tuning-basics, jfr-and-mission-control, jmh-benchmarking, benchmarking-pitfalls, virtual-thread-observability, how-java-evolves]
prerequisites: [javac-and-java-commands, classpath]
merged_from: []
---

The JDK ships more than a compiler and a launcher. Its `bin` directory holds nearly thirty programs, and a handful of them answer most of the questions a Java developer asks from day to day: what a snippet evaluates to, which Java release a class file will run on, what the compiler actually produced, what a running server is doing right now, where the time went, and whether one version of a method is really faster than another. This page is a reference for those tools. Each section lists the options worth knowing, shows one small example, and links to the chapter that teaches the idea behind the tool.

| Tool | Question it answers | Taught in |
|---|---|---|
| `jshell` | What does this snippet do? | [Your first Java program](/a-beginners-journey-into-java-writing-your-first-real-world-program#jshell) |
| `javac` | Which release, which warnings? | [Your first Java program](/a-beginners-journey-into-java-writing-your-first-real-world-program#javac-and-java) |
| `java` | How is the program started, and with which settings? | [Your first Java program](/a-beginners-journey-into-java-writing-your-first-real-world-program#javac-and-java) |
| `javap` | What did the compiler produce? | [Lambdas under the hood](/lambdas-under-the-hood#javap) |
| `jcmd` | What is a running JVM doing? | [Virtual threads](/java-virtual-threads#observe) |
| `jfr` | What happened inside the JVM over the last minute? | [Performance of modern Java](/performance-of-modern-java#jfr) |
| JMH | Is this code faster than that code? | [Performance of modern Java](/performance-of-modern-java#jmh) |

![A map of the tools. Shelf.java goes through javac to Shelf.class, and the java launcher turns Shelf.class into a running JVM. javap reads Shelf.class and prints what is inside. jshell stands on its own and tries snippets. Inside the running JVM are your threads, the heap and garbage collector, and the JFR recorder. jcmd sends commands into the running JVM and receives answers. The JFR recorder writes the file rec.jfr, which the jfr tool reads. At the bottom, JMH times benchmark methods in fresh JVMs.](figures/toolbox-map.svg)

*Figure 1. Where each tool works: on source files, on class files, on a running JVM, or on a recording that a JVM wrote.*

Every example was run with JDK 25. The commands are the same on Linux and macOS, and on Windows apart from the shell syntax.

## jshell {#jshell}

`jshell`, part of the JDK since Java 9 (JEP 222), evaluates Java one snippet at a time. The chapter [Your first Java program](/a-beginners-journey-into-java-writing-your-first-real-world-program#jshell) gives a guided tour; this section collects what the tour leaves out. A snippet may be an expression, a statement or a declaration, and the semicolon at the end of a line may be left out. The value of each expression is kept in a scratch variable (`$1`, `$2`, and so on) that later snippets can use. Declarations may come in any order: a method that calls a method not yet declared is accepted, but it cannot run until the missing method exists. Entering a declaration again with the same signature replaces it, and every snippet that calls it uses the new body from then on.

Commands start with a slash and control jshell itself:

| Command | Does |
|---|---|
| `/list` | shows the snippets entered so far, with their ids |
| `/vars`, `/methods`, `/types` | list the variables, methods and classes declared so far |
| `/imports` | lists the imports in effect |
| `/edit name` | opens a declaration in an external editor |
| `/drop name` | removes a declaration |
| `/save file`, `/open file` | writes the snippets to a file, or runs a file of snippets |
| `/env -class-path dir` | changes the class path without leaving jshell |
| `/set feedback concise` | prints less; the other modes are `normal`, `verbose` and `silent` |
| `/history` | shows everything typed, commands included |
| `/!`, `/<id>` | runs the last snippet, or the snippet with that id, again |
| `/reset`, `/exit` | starts again, or leaves |

`/help` lists every command, and `/help /set` explains one of them. Options on the command line prepare jshell before it starts:

| Start with | Effect |
|---|---|
| `jshell --class-path out` | your compiled classes in `out` can be used in snippets |
| `jshell --enable-preview` | preview features are allowed |
| `jshell script.jsh` | runs a file of snippets first; end the file with `/exit` to quit afterwards |
| `jshell --startup JAVASE` | imports every package of Java SE |
| `jshell --startup PRINTING` | defines `print`, `println` and `printf` as plain methods |

A `--startup` option replaces the default startup, which holds the default imports, so to keep them and add the printing methods you give both, `--startup DEFAULT` and then `--startup PRINTING`. Then `println(6 * 7)` prints 42.

The default imports explain why `List` or `Function` work in a snippet without an `import`. In Java 25, `/imports` prints a single line, `import java.base`. That is how jshell shows the module import declaration `import module java.base;` (final in Java 25, JEP 511), which imports every package that the module `java.base` exports, `java.time` and `java.nio.charset` included. JDK 21's jshell imported 10 packages instead: `java.util`, `java.util.function`, `java.util.stream`, `java.io` and six others. A snippet such as `LocalDate.now()` therefore needs `import java.time.*` in JDK 21's jshell and works as it stands in Java 25's.

The Tab key completes names, and pressed again it shows the overloads and documentation of a method. After an expression, Shift+Tab followed by `v` turns it into a variable declaration, and after a class name that has no import, Shift+Tab followed by `i` offers the import.

<details><summary>A jshell transcript from "Values and Functions"</summary>

```text id="jshell-session" output-of="jshell-session"
jshell> "functional".length()
$1 ==> 10

jshell> $1 * 2
$2 ==> 20

jshell> int twice(int x) { return times(x, 2); }
|  created method twice(int)

jshell> twice(21)
|  attempted to use int twice(int x) { return times(x, 2); }, which cannot be invoked until its dependencies are declared

jshell> int times(int x, int n) { return x * n; }
|  created method times(int,int)

jshell> twice(21)
$4 ==> 42

jshell> int times(int x, int n) { return x * n + 1; }
|  modified method times(int,int)

jshell> twice(21)
$5 ==> 43

jshell> Function<Integer, Integer> inc = x -> x + 1
inc ==> $Lambda/0x...@...

jshell> inc.andThen(inc).apply(40)
$6 ==> 42
```

</details>

<Quiz id="q1" />

## javac {#javac}

Three options from [Your first Java program](/a-beginners-journey-into-java-writing-your-first-real-world-program#packages-on-disk) are used in almost every build: `-d out` writes the class files into a package tree under `out`, `-cp` (or `--class-path`) says where already compiled classes and jars are, and `-sourcepath` says where javac may find the sources of other classes the files need. Two more decide whether your class files run where you send them and how much the compiler warns you.

### Compiling for an older release {#release}

`--release N` (Java 9, JEP 247) makes javac behave like the compiler of release N in three ways: the source must use only N's language features, the class files are marked with N's version number, and every call is checked against N's library. The older pair `-source N -target N` sets only the first two. The class `Shelf` below has a `main` method that calls `IO.println("Shelf ready")`, and the class `java.lang.IO` only exists since Java 25 (JEP 512). On JDK 25 it compiles and runs. Then it is compiled on JDK 25 for Java 21, both ways, and the second result is run on a Java 21 installation:

```console id="release-session"
$ javac -d out Shelf.java
$ java -cp out Shelf
Shelf ready
$ javac --release 21 -d out21 Shelf.java
Shelf.java:3: error: cannot find symbol
        IO.println("Shelf ready");
        ^
  symbol:   variable IO
  location: class Shelf
1 error
$ javac -source 21 -target 21 -d old Shelf.java
warning: [options] location of system modules is not set in conjunction with -source 21
  not setting the location of system modules may lead to class files that cannot run on JDK 21
    --release 21 is recommended instead of -source 21 -target 21 because it sets the location of system modules automatically
1 warning
$ javap -v old/Shelf.class | grep major
  major version: 65
$ $JDK21/bin/java -cp old Shelf 2>&1 | head -n 4
Exception in thread "main" java.lang.NoClassDefFoundError: java/lang/IO
	at Shelf.main(Shelf.java:3)
Caused by: java.lang.ClassNotFoundException: java.lang.IO
	at java.base/jdk.internal.loader.BuiltinClassLoader.loadClass(BuiltinClassLoader.java:641)
```

<details><summary>Shelf.java</summary>

```java title="Shelf.java"
public class Shelf {
    public static void main(String[] args) {
        IO.println("Shelf ready");
    }
}
```

</details>

With `--release 21`, javac knows that Java 21 has no class `IO` and refuses the program. With `-source 21 -target 21`, it compiles against JDK 25's own library, finds `IO` there, and writes a class file marked for Java 21 that calls a class Java 21 does not have. The warning says exactly this, and the Java 21 runtime fails only when `main` reaches the call. A failure that waits until run time can sit in a rarely used branch for months, so use `--release` whenever you build for a release older than your JDK. The [migration cheatsheet](/java-8-to-25-migration#build-first) shows the same trap with `String.isBlank`. Build tools set it from one property: `maven.compiler.release` in Maven and `options.release` on Gradle's compile tasks.

The version mark is the class file's [major version](/a-beginners-journey-into-java-writing-your-first-real-world-program#jdk-jvm), which follows a simple rule: the major version is 44 plus the release, so Java 21 writes 65 and Java 25 writes 69. A JVM refuses class files with a major version newer than its own, with an `UnsupportedClassVersionError`.

![Two rows. Top row, javac --release 21: Shelf.java, which calls IO, is checked against Java 21's API, and the result is an error because Java 21 has no IO. Bottom row, javac -source 21 -target 21: Shelf.java is checked against JDK 25's library, which has IO, and the result is a class file with version 65; run on Java 21, it fails with NoClassDefFoundError.](figures/release-vs-target.svg)

*Figure 2. `--release` checks your calls against the older release's API; `-source` and `-target` check them against the JDK you compile with.*

<Quiz id="q2" />

<Quiz id="q3" />

### Warnings with -Xlint {#xlint}

By default javac reports only a few kinds of warning, such as uses of APIs marked for removal. `-Xlint:all` turns on every kind, `-Xlint:-name` turns one kind off again, and `-Werror` makes any warning fail the compilation. In `Days.java` a `switch` statement forgets the `break` after `case 6`, so day 6 falls through into `case 7` and the method answers "Sunday" for a Saturday:

```console id="lint-session"
$ javac Days.java
$ java Days
Sunday
$ javac -Xlint:all Days.java
Days.java:7: warning: [fallthrough] possible fall-through into case
            case 7:
            ^
1 warning
$ javac -Xlint:all -Werror Days.java
Days.java:7: warning: [fallthrough] possible fall-through into case
            case 7:
            ^
error: warnings found and -Werror specified
1 error
1 warning
$ javac -Xlint:all,-fallthrough -Werror Days.java
```

<details><summary>Days.java</summary>

```java title="Days.java"
public class Days {
    static String label(int day) {
        String label = "weekday";
        switch (day) {
            case 6:
                label = "Saturday";
            case 7:
                label = "Sunday";
                break;
        }
        return label;
    }

    public static void main(String[] args) {
        System.out.println(label(6));
    }
}
```

</details>

Without `-Xlint` the bug compiles silently. With it, javac points at the case that the one before falls into. A team that keeps its build free of warnings compiles with `-Xlint:all -Werror` and switches off, one category at a time, the warnings it has decided to accept, as the last command does. A single declaration can be exempted with `@SuppressWarnings("fallthrough")`. The category names are the words in square brackets: `fallthrough`, `deprecation`, `removal`, `unchecked`, `rawtypes`, `serial`, `this-escape` and more, all listed by `javac --help-lint`. An arrow `switch` (Java 14) cannot fall through at all, which is one reason to prefer it.

A few other options are worth knowing:

| Option | Does |
|---|---|
| `-g` | keeps local variable names for debuggers; by default only line numbers and the source file name are kept |
| `-parameters` | keeps method parameter names, so that reflection can read them |
| `--enable-preview` | allows preview features; it needs `--release` set to the compiling JDK's own release ([why](/java-road-ahead#status)) |
| `-proc:full` | runs annotation processors found on the class path, which javac no longer does by default since JDK 23 |
| `-encoding` | the encoding of the source files; UTF-8 is the default since Java 18 (JEP 400) |
| `--help`, `-X` | lists the standard options, or the extra ones |

## The java launcher {#launcher}

The `java` command starts a program in one of four ways: a class on the class path (`java -cp out library.App`), an executable jar (`java -jar app.jar`), a main class in a module (`java -p mods -m app/app.Main`), or a source file (`java Report.java`). Source-file mode (Java 11, JEP 330) compiles the file in memory and runs it. Since Java 22 (JEP 458) it also compiles other source files from the same directory when the program uses them, and since Java 25 (JEP 512) the file may be a compact source file, with methods and no class declaration. Options for the launcher go before the file name, and everything after the file name is passed to the program. [Your first Java program](/a-beginners-journey-into-java-writing-your-first-real-world-program#compact-source) shows all three forms.

<details><summary>A compact source file that reports how it was launched</summary>

```java id="elaunch"
void main(String[] args) {
    IO.println("class:   " + getClass().getName());
    IO.println("args:    " + List.of(args));
    IO.println("release: " + Runtime.version().feature());
}
```

Run as `java ELaunch.java ledger.txt --verbose`, it prints the name of the class that the compiler declared for the file, the arguments and the release of the running JDK:

```text id="elaunch-out" output-of="elaunch"
class:   ELaunch
args:    [ledger.txt, --verbose]
release: 25
```

</details>

A source file can also be a script. On Linux and macOS, a file without the `.java` extension whose first line is a `#!` line naming the launcher with a `--source` option runs like any other executable script. The transcript below also shows two ways to hand the launcher options without typing them each time: an argument file, named after an `@`, and the environment variable `JDK_JAVA_OPTIONS`, which the launcher reads on every start:

```console id="launcher-session"
$ cat greet
#!/usr/bin/java --source 25
public class Greet {
    public static void main(String[] args) {
        String mark = System.getProperty("greet.mark", "!");
        System.out.println("Hello, " + String.join(" and ", args) + mark);
    }
}
$ chmod +x greet
$ ./greet Ada Grace
Hello, Ada and Grace!
$ cat opts.txt
-Dgreet.mark=?
$ java @opts.txt --source 25 greet Ada
Hello, Ada?
$ JDK_JAVA_OPTIONS=-Dgreet.mark=. ./greet Ada
NOTE: Picked up JDK_JAVA_OPTIONS: -Dgreet.mark=.
Hello, Ada.
```

The launcher skips the `#!` line when it compiles the file, so `java @opts.txt --source 25 greet Ada` runs the same script; `--source` is needed there because the file name does not end in `.java`. The option `-Dname=value` sets a system property, which the program reads with `System.getProperty`. Options taken from `JDK_JAVA_OPTIONS` are announced on standard error, so that a setting inherited from the environment does not change a program unnoticed.

The options you will reach for most often:

| Option | Does |
|---|---|
| `-cp`, `--class-path` | where classes and jars are found |
| `-Dname=value` | sets a system property |
| `-Xms`, `-Xmx` | initial and maximum heap size, as in `-Xmx2g` |
| `-Xss` | stack size of each platform thread |
| `--source N` | compiles a source file as Java N |
| `--enable-preview` | allows preview features; on JDK 21 and earlier a source file also needed `--source N` |
| `-Xlog:gc` | logs every garbage collection |
| `-verbose:class` | prints each class as it is loaded |
| `-XshowSettings:all` | prints the launcher's settings, system properties and locale |
| `-XX:+PrintFlagsFinal` | prints every JVM flag with its final value |
| `-XX:+HeapDumpOnOutOfMemoryError` | writes a heap dump when the heap runs out |
| `-XX:StartFlightRecording` | starts a flight recording with the JVM ([jfr](#jfr)) |
| `@file` | reads more options from a file |
| `--version`, `-version` | print the version, to standard output and to standard error respectively |

Options that start with `-X` are non-standard, and those that start with `-XX` belong to the HotSpot JVM; both may change from one release to the next, and `java -X` lists the former. The difference between `--version` and `-version` matters in scripts: `java -version > v.txt` leaves `v.txt` empty, because the old form writes its 3 lines to standard error.

Settings you do not give are chosen by the JVM from the machine it starts on, which is called ergonomics. On a server-class machine, one with at least 2 processors and 2 GB of memory, the JVM picks the G1 garbage collector, and on a smaller one the Serial collector. On all but very small machines, the default maximum heap is a quarter of the physical memory. In a container, the JVM takes the container's processor and memory limits as the machine's. `-XX:+PrintFlagsFinal` shows the outcome: each line gives a flag's type, name and value and, at the end, where the value came from, `{default}`, `{ergonomic}` or `{command line}`. [Inside the JVM](/inside-the-jvm-memory-class-loading-and-gc#collectors) explains the collectors themselves.

> [!REALRUN] On a real machine
> On a Linux machine with 32 cores, the first command shows the ergonomic choices, and the second makes the JVM believe it has a single processor:
>
> ```console id="flags-session"
> $ nproc
> 32
> $ java -XX:+PrintFlagsFinal -version 2>/dev/null | grep -wE 'MaxHeapSize|MaxRAMPercentage|UseG1GC|UseSerialGC' | tr -s ' '
>  size_t MaxHeapSize = 32178700288 {product} {ergonomic}
>  double MaxRAMPercentage = 25.000000 {product} {default}
>  bool UseG1GC = true {product} {ergonomic}
>  bool UseSerialGC = false {product} {default}
> $ java -XX:ActiveProcessorCount=1 -XX:+PrintFlagsFinal -version 2>/dev/null | grep -wE 'UseG1GC|UseSerialGC' | tr -s ' '
>  bool UseG1GC = false {product} {default}
>  bool UseSerialGC = true {product} {ergonomic}
> ```
>
> The maximum heap of 32178700288 bytes is about 30 GiB, which is 25 percent of the roughly 120 GiB of memory the JVM found. With one processor the machine no longer counts as server class, and ergonomics switches to the Serial collector.

<Quiz id="q4" />

## javap {#javap}

`javap` prints what a class file contains. [Lambdas under the hood](/lambdas-under-the-hood#javap) teaches how to read its output; here are its options and one small example. Without options it prints every member except the private ones. `-p` adds those, `-c` adds the bytecode of each method, `-s` the type descriptors, `-l`, together with `-c`, the line-number and local-variable tables, `-constants` the values of constant fields, and `-v` everything, from the class-file version and the constant pool to the stack size of each method. `javap` accepts a class file, a class name on the class path (`javap -cp out library.App`), or a class of the JDK (`javap java.lang.Record`).

```console id="javap-session"
$ cat Fee.java
public class Fee {
    private static final int PER_DAY = 5;

    public static int fine(int days) {
        return days * PER_DAY;
    }
}
$ javac Fee.java
$ javap -p -c Fee.class
Compiled from "Fee.java"
public class Fee {
  private static final int PER_DAY;

  public Fee();
    Code:
         0: aload_0
         1: invokespecial #1                  // Method java/lang/Object."<init>":()V
         4: return

  public static int fine(int);
    Code:
         0: iload_0
         1: iconst_5
         2: imul
         3: ireturn
}
```

Two details are worth noticing. The compiler added a constructor `Fee()` that nobody wrote: a class without a constructor gets a default one, with the class's access, that calls the constructor of `Object`. And `fine` does not read the field `PER_DAY` at all. The instruction `iconst_5` pushes the constant 5 straight onto the operand stack. A `static final` field of a primitive type or `String`, initialised with a constant expression, is a compile-time constant, and javac copies its value into every class that uses it. Suppose the field were public, a class `Library` printed `3 * Fee.PER_DAY`, and you changed the value to 6 and recompiled only `Fee`. `Library` would still print 15 until it was recompiled too, and then it would print 18. This is a classic interview question, and the reason a library should not publish a value that may change as a compile-time constant.

Several JDK tools, `javap` among them, can also run inside a Java program through `java.util.spi.ToolProvider` (Java 9), without starting a new process. Asked which tools it offers this way, the running JDK answers `jar`, `javac`, `javadoc`, `javap`, `jdeps`, `jlink`, `jmod`, `jnativescan` and `jpackage`. `jshell` is missing because its module registers it as a `javax.tools.Tool` instead, next to its own API in the module `jdk.jshell`, and the modules of `jcmd` and `jfr` register no in-process tool at all.

<details><summary>The program that lists the in-process tools</summary>

```java id="etools"
        String tools = ServiceLoader.load(ToolProvider.class,
                        ClassLoader.getSystemClassLoader())
                .stream()
                .map(p -> p.get().name())
                .sorted()
                .collect(Collectors.joining(", "));
        System.out.println(tools);
```

```text id="etools-out" output-of="etools"
jar, javac, javadoc, javap, jdeps, jlink, jmod, jnativescan, jpackage
```

</details>

<Quiz id="q5" />

## jcmd {#jcmd}

`jcmd` sends diagnostic commands to a JVM that is already running on the same machine, under the same user. Run without arguments, it lists the running JVMs with their process ids. Given a process id, or a part of the main class's name, followed by a command, it runs the command inside that JVM and prints the answer. Each command below follows `jcmd <pid>`:

| Command | Prints |
|---|---|
| `help` | the commands this JVM offers |
| `Thread.print` | a thread dump: every thread's state and stack, and any deadlock found |
| `Thread.dump_to_file -format=json f` | a thread dump into a file, grouped by thread container, virtual threads included |
| `GC.heap_info` | the size and use of the heap |
| `GC.class_histogram` | the number of instances and bytes per class |
| `GC.heap_dump file.hprof` | all live objects, for a heap analyser |
| `VM.flags` | the JVM flags that were set on the command line or by ergonomics |
| `VM.system_properties` | the system properties |
| `VM.version` | the JVM's version |
| `JFR.start`, `JFR.dump`, `JFR.stop` | start, save and stop a flight recording ([jfr](#jfr)) |

A thread dump is the first thing to take when a Java program hangs. The program `Bank` reproduces the classic [transfer deadlock](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#deadlock): thread `teller-1` locks the checking account and then wants the savings account, while `teller-2` locks savings and then wants checking. A latch makes sure each thread holds its first lock before it asks for the second. Instead of calling `jcmd` from outside, the program runs the same `Thread.print` command inside its own JVM, through the platform's `DiagnosticCommand` MBean, and prints the end of the dump with the JDK's internal frames removed:

```text id="bank-dump" output-of="Bank"
Found one Java-level deadlock:
=============================
"teller-1":
  waiting to lock monitor 0x0000784914001280 (object 0x00000000fd019980, a Account),
  which is held by "teller-2"

"teller-2":
  waiting to lock monitor 0x0000784908000f30 (object 0x00000000fd019970, a Account),
  which is held by "teller-1"

Java stack information for the threads listed above:
===================================================
"teller-1":
	at Bank.transfer(Bank.java:20)
	- waiting to lock <0x00000000fd019980> (a Account)
	- locked <0x00000000fd019970> (a Account)
	at Bank.lambda$main$0(Bank.java:28)
"teller-2":
	at Bank.transfer(Bank.java:20)
	- waiting to lock <0x00000000fd019970> (a Account)
	- locked <0x00000000fd019980> (a Account)
	at Bank.lambda$main$1(Bank.java:29)

Found 1 deadlock.
```

<details><summary>Full program</summary>

```java title="Bank.java"
import java.lang.management.ManagementFactory;
import java.util.concurrent.CountDownLatch;
import javax.management.ObjectName;

class Account {
}

public class Bank {
    static final CountDownLatch BOTH_HOLD_ONE = new CountDownLatch(2);

    static void transfer(Account from, Account to) {
        synchronized (from) {
            BOTH_HOLD_ONE.countDown();
            try {
                BOTH_HOLD_ONE.await();
            } catch (InterruptedException e) {
                return;
            }
            synchronized (to) {
                System.out.println("transfer done");
            }
        }
    }

    public static void main(String[] args) throws Exception {
        Account checking = new Account();
        Account savings = new Account();
        Thread t1 = new Thread(() -> transfer(checking, savings), "teller-1");
        Thread t2 = new Thread(() -> transfer(savings, checking), "teller-2");
        t1.setDaemon(true);
        t2.setDaemon(true);
        t1.start();
        t2.start();
        while (t1.getState() != Thread.State.BLOCKED || t2.getState() != Thread.State.BLOCKED) {
            Thread.sleep(10);
        }
        // The same command as "jcmd <pid> Thread.print", run inside this JVM.
        String dump = (String) ManagementFactory.getPlatformMBeanServer().invoke(
                new ObjectName("com.sun.management:type=DiagnosticCommand"),
                "threadPrint", new Object[] {null}, new String[] {String[].class.getName()});
        int start = dump.indexOf("Found one Java-level deadlock");
        dump.substring(start).lines()
                .filter(line -> !line.contains("java.base@") && !line.contains("$$Lambda"))
                .forEach(System.out::println);
    }
}
```

</details>

After the stacks of all threads, the JVM reports every cycle of threads waiting for each other's locks. Each entry names a thread, the lock it waits for, shown as the address of an object of class `Account`, and the thread that holds that lock. The stack information then shows where it happened: both threads are inside `transfer`, each holding one account and waiting for the other. The addresses differ from run to run; the structure does not. Taking two or three dumps a few seconds apart separates a deadlock, where the stacks stay the same, from a slow program, whose stacks move. The cure, taking locks in one global order, is worked out in [synchronization practice](/synchronization-practice#lock-ordering) and in [the concurrency chapter](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#deadlock).

The `DiagnosticCommand` MBean names each command in camel case (`threadPrint` for `Thread.print`, `gcHeapInfo` for `GC.heap_info`), and its descriptors carry the same descriptions that `jcmd <pid> help` prints.

<details><summary>The commands used on this page, as the JVM describes them</summary>

```java id="ejcmd"
        var server = ManagementFactory.getPlatformMBeanServer();
        var dcmd = new ObjectName(
                "com.sun.management:type=DiagnosticCommand");
        Map<String, String> commands = new TreeMap<>();
        for (MBeanOperationInfo op :
                server.getMBeanInfo(dcmd).getOperations()) {
            var d = op.getDescriptor();
            commands.put((String) d.getFieldValue("dcmd.name"),
                    (String) d.getFieldValue("dcmd.description"));
        }
```

The program then prints, for a fixed list of names, the first sentence of each description:

```text id="ejcmd-out" output-of="ejcmd"
GC.class_histogram   Provide statistics about the Java heap usage.
GC.heap_info         Provide generic Java heap information.
JFR.dump             Copies contents of a JFR recording to file.
JFR.start            Starts a new JFR recording
JFR.stop             Stops a JFR recording
Thread.dump_to_file  Dump threads, with stack traces, to a file in plain
                     text or JSON format.
Thread.print         Print all threads with stacktraces.
VM.flags             Print VM flag options and their current values.
VM.system_properties Print system properties.
```

</details>

> [!DEEPER] Going deeper
> `jcmd` reaches the JVM through the attach mechanism: on Linux and macOS it asks the JVM to open a local Unix domain socket in the temporary directory and sends the command over it, which is why it works only on the same machine and for the same user. A JVM started with `-XX:+DisableAttachMechanism` refuses it, and inside a container you run `jcmd` in the same container. Without any tool, `kill -3 <pid>` (the signal SIGQUIT) makes a HotSpot JVM print a thread dump to its own standard output and carry on running. The older single-purpose tools are still shipped: `jps` lists JVMs, `jstack` prints thread dumps, `jmap` dumps the heap, `jinfo` shows flags and properties and `jstat` samples garbage-collector statistics; `jcmd` covers almost all of what they do. For virtual threads, `Thread.print` lists only platform threads, and `Thread.dump_to_file` is the dump to use; [virtual threads](/java-virtual-threads#observe) shows one.

<Quiz id="q6" />

## jfr {#jfr}

JDK Flight Recorder (JFR) records events inside the JVM: garbage collections, lock contention, thread starts, samples of the methods that are running, file and socket reads, and events the application defines. It became part of OpenJDK in Java 11 (JEP 328), and its overhead is low enough to leave it running in production. A recording starts in one of three ways:

- with the JVM, using `-XX:StartFlightRecording` with options such as `duration=60s,filename=rec.jfr`;
- in a running JVM, with `jcmd <pid> JFR.start` and the same options, then `JFR.dump` or `JFR.stop` to write the file;
- from code, with the class `jdk.jfr.Recording`.

Each way takes a settings file. `default` records with the lowest overhead, and `profile` records more detail, such as more frequent method samples. The `jfr` tool then reads the recording:

| Command | Does |
|---|---|
| `jfr summary rec.jfr` | counts and sizes of the events, per event type |
| `jfr print rec.jfr` | prints every event; `--events` filters by name, `--json` or `--xml` changes the format, `--stack-depth` limits the frames |
| `jfr view gc rec.jfr` | a predefined report as a table (Java 21); other views include `hot-methods`, `allocation-by-class` and `contention-by-site` |
| `jfr metadata rec.jfr` | the event types and their fields |
| `jfr scrub` | copies a recording without some events, for example before sharing it |
| `jfr configure` | writes a custom settings file |
| `jfr assemble`, `jfr disassemble` | joins chunk files into a recording, or splits one |

An application defines an event as a class that extends `jdk.jfr.Event`, with annotations for its name and labels. Setting its fields and calling `commit()` records it. When no recording has the event enabled, `commit()` does almost nothing, so events can stay in production code. This program from "Values and Functions" records one `Checkout` event into a temporary file and then runs `jfr print` on it:

```java id="ejfr-main"
    @Name("vf.Checkout")
    @Label("Checkout")
    static class Checkout extends Event {
        @Label("Items") int items;
        @Label("Customer") String customer;
    }

    public static void main(String[] args) throws Exception {
        Path file = Files.createTempFile("checkout", ".jfr");
        try {
            try (var recording = new Recording()) {
                recording.enable(Checkout.class);
                recording.start();
                var event = new Checkout();
                event.items = 3;
                event.customer = "ada";
                event.commit();
                recording.stop();
                recording.dump(file);
            }
            jfr("print", "--stack-depth", "1",
                    "--events", "vf.Checkout", file.toString());
        } finally {
            Files.deleteIfExists(file);
        }
    }
```

`recording.enable(Checkout.class)` turns the event on for this recording, and `dump` writes the recording to the file. The helper `jfr` runs the `jfr` tool that sits next to the running `java` and prints its output, replacing the start time and the thread id, which change from run to run:

```text id="ejfr-out" output-of="ejfr"
vf.Checkout {
  startTime = <time>
  items = 3
  customer = "ada"
  eventThread = "main" (javaThreadId = <id>)
  stackTrace = [
    vf.appx.e.EJfr.main(String[]) line: 36
    ...
  ]
}
```

<details><summary>Full program</summary>

```java id="ejfr-full"
package vf.appx.e;

import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.List;
import jdk.jfr.Event;
import jdk.jfr.Label;
import jdk.jfr.Name;
import jdk.jfr.Recording;

/** Records three custom JFR events, then reads them with jfr print. */
public class EJfr {

    @Name("vf.Checkout")
    @Label("Checkout")
    static class Checkout extends Event {
        @Label("Items") int items;
        @Label("Customer") String customer;
    }

    public static void main(String[] args) throws Exception {
        Path file = Files.createTempFile("checkout", ".jfr");
        try {
            try (var recording = new Recording()) {
                recording.enable(Checkout.class);
                recording.start();
                var event = new Checkout();
                event.items = 3;
                event.customer = "ada";
                event.commit();
                recording.stop();
                recording.dump(file);
            }
            jfr("print", "--stack-depth", "1",
                    "--events", "vf.Checkout", file.toString());
        } finally {
            Files.deleteIfExists(file);
        }
    }

    /** Runs the jfr tool next to this JVM's java launcher. */
    static void jfr(String... args) throws IOException,
            InterruptedException {
        Path java = Path.of(ProcessHandle.current().info().command()
                .orElseThrow());
        var command = new java.util.ArrayList<String>();
        command.add(java.resolveSibling("jfr").toString());
        command.addAll(List.of(args));
        Process p = new ProcessBuilder(command)
                .redirectErrorStream(true).start();
        String out = new String(p.getInputStream().readAllBytes());
        p.waitFor();
        // Times and thread ids differ from run to run.
        out.lines()
                .map(l -> l.replaceAll("startTime = .*",
                        "startTime = <time>"))
                .map(l -> l.replaceAll("javaThreadId = \\d+",
                        "javaThreadId = <id>"))
                .forEach(System.out::println);
    }
}
```

</details>

The event carries its fields, the thread that committed it and a stack trace, cut here to the one frame of the `commit()` call by `--stack-depth 1`. JDK Mission Control, a separate download, shows recordings in a graphical viewer, and [Performance of modern Java](/performance-of-modern-java#jfr) uses it to find hot methods and allocations.

> [!DEEPER] Going deeper
> Since Java 14 (JEP 349) a program can also consume events while they are being recorded: a `jdk.jfr.consumer.RecordingStream` calls a handler for each event, for example `onEvent("jdk.GarbageCollection", ...)`, which turns JFR into a monitoring feed. An event that measures a duration calls `begin()` before the work and `commit()` after it; `shouldCommit()` tells whether the event would be recorded, so that an expensive field is computed only then, and the `@Threshold` annotation keeps only events longer than a given time.

<Quiz id="q7" />

## Setting up JMH {#jmh}

JMH, the Java Microbenchmark Harness, is the OpenJDK project's tool for timing small pieces of code. It handles what a hand-written timing loop gets wrong. It runs warm-up iterations before it measures, so that the JIT compiler has time to optimise the code, it consumes results so that the compiler cannot delete work whose result is unused, it reads inputs from `@State` fields that you declare, so that the compiler cannot fold them into constants as long as you keep your inputs there, and it runs each benchmark in fresh JVMs, called forks, so that one benchmark's profile does not distort the next. [Performance of modern Java](/performance-of-modern-java#jmh) shows these pitfalls with measurements. This section is about getting a project to run.

A JMH project needs two dependencies: `jmh-core`, the harness, and `jmh-generator-annprocess`, an annotation processor that turns each `@Benchmark` method into generated harness code at compile time. With Maven, the archetype `jmh-java-benchmark-archetype` of the group `org.openjdk.jmh` creates a ready project; `mvn package` builds `target/benchmarks.jar`, and `java -jar target/benchmarks.jar` runs every benchmark in it. With Gradle, the [companion code](/java-build-tools-maven-gradle#gradle) of "Values and Functions" uses no JMH plug-in. One module declares the two dependencies, with the processor in the `annotationProcessor` configuration, and registers a task `jmh` of type `JavaExec` that runs JMH's own main class, `org.openjdk.jmh.Main`. The task reads a name pattern from a property, as in `./gradlew :benchmarks:jmh` with `-Pjmh.include=SumBenchmark`. Because javac runs annotation processors from the plain class path only when asked [since JDK 23](/java-8-to-25-migration#step-21-25), a build must name the processor explicitly, as Gradle's `annotationProcessor` configuration and Maven's `annotationProcessorPaths` do, or pass `-proc:full`.

<details><summary>The Gradle module of the benchmarks</summary>

```kotlin id="jmh-task"
plugins {
    id("vf.java-conventions")
}

dependencies {
    implementation(project(":chapters:ch11-lazy-sequence"))
    implementation(project(":chapters:ch37-parser-combinators"))
    implementation(libs.jmh.core)
    annotationProcessor(libs.jmh.generator)
}

tasks.register<JavaExec>("jmh") {
    group = "benchmark"
    description = "Runs JMH benchmarks (see the comment in build.gradle.kts)."
    classpath = sourceSets.main.get().runtimeClasspath
    mainClass = "org.openjdk.jmh.Main"
    javaLauncher = javaToolchains.launcherFor(java.toolchain)
    outputs.upToDateWhen { false }
    // Locals, not script-level values: lambdas that capture the build
    // script cannot be stored in the configuration cache.
    val out = layout.buildDirectory.file("jmh/results.json")
    val include = providers.gradleProperty("jmh.include").orElse(".*")
    val extraArgs = providers.gradleProperty("jmh.args").orElse("")
    argumentProviders.add(CommandLineArgumentProvider {
        listOf(include.get()) +
            extraArgs.get().split(" ").filter { it.isNotBlank() } +
            listOf("-rf", "json", "-rff", out.get().asFile.absolutePath)
    })
    doFirst { out.get().asFile.parentFile.mkdirs() }
}
```

</details>

A benchmark is a class with annotated methods. This one from the book compares a loop, a stream and a parallel stream that sum an array of `int` values:

```java id="sum-bench"
@State(Scope.Benchmark)
@BenchmarkMode(Mode.AverageTime)
@OutputTimeUnit(TimeUnit.MICROSECONDS)
@Warmup(iterations = 3, time = 1)
@Measurement(iterations = 5, time = 1)
@Fork(1)
public class SumBenchmark {

    @Param({"1000", "100000", "10000000"})
    int size;

    int[] data;

    @Setup
    public void setup() {
        data = new Random(42).ints(size, 0, 100).toArray();
    }

    @Benchmark
    public long stream() {
        return IntStream.of(data).asLongStream().sum();
    }
}
```

<details><summary>Full program</summary>

```java id="sum-full"
package vf.bench.ch00;

import java.util.Random;
import java.util.concurrent.TimeUnit;
import java.util.stream.IntStream;
import org.openjdk.jmh.annotations.Benchmark;
import org.openjdk.jmh.annotations.BenchmarkMode;
import org.openjdk.jmh.annotations.Fork;
import org.openjdk.jmh.annotations.Measurement;
import org.openjdk.jmh.annotations.Mode;
import org.openjdk.jmh.annotations.OutputTimeUnit;
import org.openjdk.jmh.annotations.Param;
import org.openjdk.jmh.annotations.Scope;
import org.openjdk.jmh.annotations.Setup;
import org.openjdk.jmh.annotations.State;
import org.openjdk.jmh.annotations.Warmup;

@State(Scope.Benchmark)
@BenchmarkMode(Mode.AverageTime)
@OutputTimeUnit(TimeUnit.MICROSECONDS)
@Warmup(iterations = 3, time = 1)
@Measurement(iterations = 5, time = 1)
@Fork(1)
public class SumBenchmark {

    @Param({"1000", "100000", "10000000"})
    int size;

    int[] data;

    @Setup
    public void setup() {
        data = new Random(42).ints(size, 0, 100).toArray();
    }

    @Benchmark
    public long loop() {
        long sum = 0;
        for (int v : data) {
            sum += v;
        }
        return sum;
    }

    @Benchmark
    public long stream() {
        return IntStream.of(data).asLongStream().sum();
    }

    @Benchmark
    public long parallel() {
        return IntStream.of(data).parallel().asLongStream().sum();
    }
}
```

</details>

`@State(Scope.Benchmark)` makes the fields one state object that all calls share. `@Param` runs everything once for each listed value of `size`, and `@Setup` fills the array before the measurement starts, outside the timed code. `@BenchmarkMode(Mode.AverageTime)` with `@OutputTimeUnit` reports the average time per call in microseconds. `@Warmup` and `@Measurement` ask for 3 warm-up iterations and 5 measured iterations of 1 second each, and `@Fork(1)` runs them in one fresh JVM. Each method returns its sum, because JMH consumes return values, and so the summing cannot be removed as dead code. A benchmark that produces several values takes a `Blackhole` parameter and passes each value to its `consume` method.

![Three rows, labelled fork 1, fork 2 and fork 3, each a fresh JVM. Each row is a bar of 8 one-second iterations: 3 light warm-up iterations followed by 5 dark measured iterations. Below the rows: 3 forks times 5 gives 15 measured iterations, which JMH combines into one score with an error margin for each benchmark method and each value of size.](figures/jmh-forks.svg)

*Figure 3. How JMH spends its time with 3 forks, 3 warm-up and 5 measured iterations. Only the measured iterations enter the score.*

Options on the command line override the annotations; the book's runs of this class used 3 forks although the class says `@Fork(1)`:

| Option | Does |
|---|---|
| `-f 3` | number of forks |
| `-wi 3`, `-i 5` | warm-up and measured iterations |
| `-w 1s`, `-r 1s` | time of each warm-up and each measured iteration |
| `-p size=1000` | runs only these parameter values |
| `-prof gc` | adds allocation per operation and garbage-collection counts |
| `-l` | lists the benchmarks and stops |
| `-rf json -rff out.json` | writes the results to a JSON file |
| `-h` | lists every option |

For each benchmark and parameter value, JMH reports the mean of all measured iterations from all forks with an error margin, the half-width of a 99.9 percent confidence interval. When two results overlap within their margins, the measurement has not shown a difference. In the book's measurements, the parallel stream was about 40 times slower than the loop for 1000 elements and about 7 times faster for 10000000.

> [!REALRUN] On a real machine
> The book measured `SumBenchmark` with JMH 1.37 on JDK 25 on an Apple M3 Pro, with 3 forks, 3 warm-up and 5 measured iterations of 1 s. Average time per call in microseconds, with JMH's error margin:
>
> | size | loop | stream | parallel |
> |---|---|---|---|
> | 1000 | 0.465 ± 0.004 | 0.510 ± 0.011 | 18.44 ± 0.58 |
> | 100000 | 50.76 ± 0.48 | 50.91 ± 1.47 | 35.18 ± 0.33 |
> | 10000000 | 5030.6 ± 48.9 | 5158.4 ± 153.3 | 691.7 ± 11.3 |
>
> For 1000 elements the parallel stream spends far more time splitting the array and handing pieces to other threads than it saves. At 10000000 elements the loop takes about 5 ms and the parallel stream about 0.7 ms, a factor of about 7. The sequential stream is about 10 percent slower than the loop for 1000 elements and within 3 percent of it from 100000 elements up.

<Quiz id="q8" />

## Exercise: a benchmark budget {#exercise}

A full JMH run can take longer than people expect. With the book's settings (3 forks, each with 3 warm-up and 5 measured iterations of 1 s), how long does a run of all of `SumBenchmark` take, ignoring the start-up of each JVM? How long does it take with the class's own `@Fork(1)`?

> [!SOLUTION] Show solution
>
> 1. The class has 3 benchmark methods and 3 values of `size`, so JMH runs $3 \times 3 = 9$ combinations.
> 2. Each combination runs 3 forks of $3 + 5 = 8$ iterations of 1 s:
>
>    $$3 \times 8 \times 1\ \text{s} = 24\ \text{s}.$$
>
> 3. All combinations together take
>
>    $$9 \times 24\ \text{s} = 216\ \text{s} = 3.6\ \text{min}.$$
>
> 4. With one fork, each combination takes 8 s, and the whole run takes $9 \times 8\ \text{s} = 72\ \text{s}$.
>
> `-p size=1000` would cut the 9 combinations to 3, and `-l` checks which benchmarks a pattern selects before you commit to the wait.

The last reference page, the [reading guide and glossary](/java-series-guide-and-glossary), defines the terms used across the series and suggests routes through it.
