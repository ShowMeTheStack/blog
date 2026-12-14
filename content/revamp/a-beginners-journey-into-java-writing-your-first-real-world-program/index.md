---
title: "Your First Java Program: JDK, javac, java, jshell and Packages on Disk"
slug: "a-beginners-journey-into-java-writing-your-first-real-world-program"
date: "2024-12-06T04:56:37.570Z"
updated: "2026-12-14"
description: "How a Java program goes from a source file to running code: the JDK and the JVM, the main method and its arguments, javac and java, source-file launch and compact source files, packages on disk, the classpath, the launcher's error messages and a short jshell tour."
tags: [java, jdk, jvm, javac, bytecode, main-method, classpath, packages, jshell, compact-source-files]
series: "Java"
series_order: 1
teaches: [jdk-jre-jvm, bytecode-and-class-files, main-method-signature, command-line-args, javac-and-java-commands, single-file-source-launch, compact-source-files-jdk25, package-directory-layout, javac-d-output-dir, classpath, fully-qualified-class-names, launcher-errors, jshell-repl]
mentions: [separate-compilation, linking-object-files, jit-compilation-tiers, class-loading-linking-initialization, static-fields-and-methods, package-declaration, import-and-static-import, jpms-modules-overview, runnable-jar-manifest, javap-disassembly, java-launcher-options, how-java-evolves]
prerequisites: []
merged_from: [a-beginners-journey-into-java-writing-your-first-real-world-program]
---

A Java program starts as a text file and ends as instructions running on a processor. Two tools stand between those ends: the compiler `javac`, which turns source code into bytecode, and the launcher `java`, which starts a Java Virtual Machine to run that bytecode. This chapter follows one small program through both tools, then grows it into a project with packages and folders, and shows how to read what the launcher prints when it cannot find what you asked for. Most of the early trouble people have with Java comes from this step rather than from the language itself.

**Prerequisites:** none in Java. You should be able to open a terminal, change directories and run a command, which [the GNU/Linux command line](/introduction-to-the-gnulinux-command-line) covers. Readers who know C will find comparisons with C's compiler and linker along the way.

> [!NOTE]
> **How to read this series.** The first eight parts form a complete undergraduate course in Java: the tools and the basic types, then classes and objects, exceptions, collections, input and output, and threads. Each chapter uses only what earlier chapters have taught. When an idea has its home in a later chapter, you get a sentence of preview and a link, and you can keep reading without following it. Classic interview questions and traps appear in the quizzes and in the boxes marked "Going deeper", which you can skip on a first reading.
>
> The later parts cover modern Java in depth, from lambdas and streams to records, pattern matching and virtual threads, up to Java 25. When a feature arrived in a particular release, the text says so, and preview features are always labelled as previews. Every program in the series was compiled and run with JDK 25, and each output shown is the one it printed. The [reading guide and glossary](/java-series-guide-and-glossary) suggests routes through the series for different goals and defines the terms used throughout.

## The JDK, the JVM and bytecode {#jdk-jvm}

When you install Java to write programs, you install a JDK. It helps to know what is inside, because the same three letters, JDK, JRE and JVM, come up in documentation, error messages and interviews.

A C compiler translates source code into machine code for one processor and one operating system. The executable it produces runs only there, and a program for another system must be compiled again ([separate compilation in C](/my-c-file-is-too-big-multifile-source-compilation) shows the steps). Java splits the work in two. The compiler `javac` translates each class into **bytecode**, the instruction set of an imaginary machine, and stores it in a **class file** named after the class, such as `Hello.class`. A **Java Virtual Machine** (JVM) is a program that loads class files and executes their bytecode on the real machine. There is a JVM for every common platform, and all of them accept the same class files. This is the meaning of the old slogan "write once, run anywhere": you ship one set of class files, and each user's JVM runs them.

![A vertical diagram. Hello.java, the source code, passes through javac and becomes Hello.class, which holds bytecode and is the same file for every system. Arrows lead from Hello.class to three boxes: a JVM for Linux, a JVM for macOS and a JVM for Windows. Below, three nested boxes: the JDK, for developing, holds the tools javac, jar, jshell, javap and jlink and contains the Java runtime; the runtime holds the class library and contains the JVM, which executes bytecode.](figures/jdk-pipeline.svg)

*Figure 1. One class file runs on every JVM. The JDK contains the runtime, and the runtime contains the JVM.*

A JVM does not simply interpret bytecode one instruction at a time. It starts that way, measures which methods run often, and hands those to a just-in-time (JIT) compiler that translates them into machine code for the processor it is running on. A Java program is therefore compiled twice: once by `javac` into portable bytecode, and again, piece by piece, by the JVM while it runs. [Inside the JVM](/inside-the-jvm-memory-class-loading-and-gc#jit) describes the JIT and the rest of the machine.

The three names fit inside each other, as the lower half of Figure 1 shows.

- The **JVM** executes bytecode. On its own it can do little, because even printing a line needs library classes.
- The **Java Runtime Environment** (JRE) is a JVM plus the standard class library, the packages `java.lang`, `java.util`, `java.io` and the rest. It is what a user needs to run a Java program.
- The **Java Development Kit** (JDK) is a runtime plus the development tools: `javac`, `java`, `jshell`, `jar`, `javap`, `javadoc`, `jlink` and others. It is what a programmer installs.

Since Java 11, Oracle no longer offers a separate JRE download; you install a JDK, and the `jlink` tool can build a trimmed runtime that contains only the parts one application needs. Some other vendors still package a JRE, so the word is still in use.

There is one more difference from C that matters for the rest of this chapter. A C program is linked before it runs: the linker finds every function the program calls and stops with an error if one is missing ([what the C library is](/what-is-the-c-library) covers this). Java has no separate link step. The JVM loads each class the first time the program uses it ([class initialization](/introduction-to-classes-objects-in-java#class-init) says exactly which uses count), and it finds the class file by searching a list of folders and archives called the [classpath](#classpath). A class that cannot be found is therefore an error at run time, which is why the launcher's messages get a section of their own [below](#launcher-errors).

> [!DEEPER] Going deeper
> "Run anywhere" has a version condition. Every class file starts with the four bytes CA FE BA BE, followed by a version number that says which release produced it. JDK 25's `javac` writes major version 69, and `javac --release 21` writes 65, the version that Java 21 understands. A JVM runs class files of its own version and all older ones, and refuses newer ones with an `UnsupportedClassVersionError`. So a library compiled for Java 21 runs on Java 25, while a class compiled for Java 25 does not run on Java 21. This is also the answer to a common interview question: a class file does not depend on the platform, but it does depend on the Java version.

<Quiz id="q1" />

## The main method {#main-method}

Every program needs a place to start. In a classic Java program that place is a method named `main` inside a class, and the launcher calls it after loading the class. Here is a complete program that greets the user and lists its command-line arguments:

```java title="MainExample.java"
public class MainExample {
    public static void main(String[] args) {
        System.out.println("Welcome to Java!");
        System.out.println("Number of arguments: " + args.length);
        for (String arg : args) {
            System.out.println("  " + arg);
        }
    }
}
```

The line `public class MainExample` declares a class. A classic Java program keeps all of its code inside classes, and [classes and objects](/introduction-to-classes-objects-in-java#declaring) explains them properly. For now, a class is the unit that `javac` compiles into one class file.

The first line of the method is the classic `main` signature, and each word has a job.

- `public` lets code outside the class call the method. The launcher is such code.
- `static` makes the method belong to the class rather than to an object, so the launcher can call it without creating a `MainExample` first ([static members](/introduction-to-classes-objects-in-java#static) come back with classes).
- `void` says the method returns no value. When `main` returns, the program ends, provided it has not started other threads that are still running ([Java threads](/introduction-to-multithreading-in-java) explains this).
- `String[] args` receives the command-line arguments as an array of strings. `args.length` is the number of arguments, and `args[0]` is the first one.

The array holds only the arguments. In C, `argv[0]` is the program's name and the first real argument is `argv[1]`; Java does not pass the program name at all, so a program started without arguments gets an empty array, never `null`. The parameter's name is free (`args` is a convention), and the forms `String... args` and `String args[]` mean the same thing.

**File names.** A top-level class declared `public` must sit in a file with the class's name and the extension `.java`, so `MainExample` must live in `MainExample.java`. That is the whole rule. A file may contain at most one public top-level class and any number of classes that are not public, and `javac` writes one class file for each class, named after the class rather than the file. A non-public class can hold `main` and be launched like any other: a file `Notes.java` that contains only `class Hello` with a `main` method compiles to `Hello.class`, and `java Hello` runs it. If you put two public classes `Shelf` and `Rack` into `Shelf.java`, `javac` stops with the message "class Rack is public, should be declared in a file named Rack.java".

<Quiz id="q2" />

## Compiling with javac and running with java {#javac-and-java}

With the source file saved, two commands compile and run it. The terminal transcript below also shows how the shell turns the rest of the command line into arguments, and a shortcut that skips `javac`:

```console id="main-session"
$ javac MainExample.java
$ ls
MainExample.class
MainExample.java
$ java MainExample
Welcome to Java!
Number of arguments: 0
$ java MainExample Hello "big world"
Welcome to Java!
Number of arguments: 2
  Hello
  big world
$ rm MainExample.class
$ java MainExample.java Hello
Welcome to Java!
Number of arguments: 1
  Hello
$ ls
MainExample.java
```

`javac MainExample.java` reads the source, checks it and writes `MainExample.class` next to it. It prints nothing when it succeeds. Compile errors, such as the file-name error above, come from `javac`, before any program runs.

`java MainExample` takes a class name, not a file name, so there is no `.class` at the end. The launcher starts a JVM, loads the class, and calls `main` with the words that follow the class name. The shell splits those words at spaces before Java sees them, and quotes keep a phrase together, so `Hello "big world"` arrives as 2 arguments.

The end of the transcript uses **source-file mode**, added in Java 11 (JEP 330). When the first argument ends in `.java`, the launcher compiles the file in memory and runs it at once. Nothing is written to disk, which is why the final `ls` shows only the source file. Options for the launcher go before the file name and arguments for the program go after it. Source-file mode is convenient for small programs and scripts; for a program you distribute, you compile with `javac` once and ship the class files.

<Quiz id="q3" />

## Programs in several source files {#multi-file-launch}

Real programs are split over many files. Since Java 22 (JEP 458) source-file mode handles that too: when the program uses a class that is not in the launched file, the launcher looks for its source in the same directory and compiles it in memory as well. In this example `Main.java` calls a method of a class `Greeter` that lives in its own file:

```java id="multi-main"
public class Main {
    public static void main(String[] args) {
        System.out.println(Greeter.greet("multi-file programs"));
    }
}
```

<details><summary>Greeter.java</summary>

```java id="multi-greeter"
class Greeter {
    static String greet(String what) {
        return "Hello from " + what + "!";
    }
}
```

</details>

`Greeter.java` declares a class `Greeter` that is not public, with one static method `greet` that returns `"Hello from " + what + "!"`. Running `java Main.java` compiles both files and prints `Hello from multi-file programs!`. Only the classes the program actually uses are compiled, and again no class file appears on disk.

Source-file mode suits learning and small tools. As soon as a program has many files, uses libraries, or needs to be shipped, it is compiled with `javac` into class files, as in [packages and folders](#packages-on-disk) below, and later by a build tool ([Maven and Gradle](/java-build-tools-maven-gradle)).

## Compact source files and instance main methods {#compact-source}

For a first program, `public class` and `public static void main(String[] args)` are a lot of words to explain before anything happens. Java 25 removes them for small programs. A **compact source file** contains methods and fields but no class declaration, and its `main` may be an instance method without the `static` keyword and without parameters. This program from the book "Values and Functions" is a complete compact source file that reports how it was launched:

```java id="elaunch"
void main(String[] args) {
    IO.println("class:   " + getClass().getName());
    IO.println("args:    " + List.of(args));
    IO.println("release: " + Runtime.version().feature());
}
```

Run as `java ELaunch.java ledger.txt --verbose`, it prints three lines: the class name `ELaunch`, the argument list `[ledger.txt, --verbose]` and the feature release number, 25. Four things make this short file work.

- The compiler wraps the file's methods in an **implicitly declared class** named after the file, which is why `getClass().getName()` prints `ELaunch`. Other classes cannot refer to it by name, and it must contain a `main` method, so a compact file can only be the starting point of a program.
- `main` is an instance method. The launcher creates an object of the implicit class and calls `main` on it, so `main` can call `getClass()`, which belongs to an object.
- The new class `java.lang.IO` provides `IO.println` and `IO.readln` for simple console output and input.
- A compact source file imports the whole `java.base` module automatically, so `List` needs no `import` line.

The same program in both styles shows what disappears; both print `Java & ML`.

<details><summary>The same program, classic and compact</summary>

```java id="classic-main"
import java.util.Arrays;
import java.util.List;

public class DClassicMain {
    public static void main(
            String[] args) {
        List<String> langs =
            Arrays.asList("Java", "ML");
        System.out.println(
            String.join(" & ", langs));
    }
}
```

```java id="compact-main"
void main() {
    var langs = List.of("Java", "ML");
    IO.println(String.join(" & ",
                           langs));
}
```

```text id="compact-out" output-of="compact-main"
Java & ML
```

</details>

Compact source files and instance main methods became a standard feature in Java 25 (JEP 512). Java 21 to 24 had earlier versions of the feature as a preview, behind `--enable-preview`, and the design changed between those releases; `java.lang.IO` as used here exists only from Java 25, so these programs need JDK 25. They are meant for learning, scripts and experiments. When a program grows, you give it an ordinary class, a package and explicit imports, and nothing else has to change. This series uses ordinary classes with the classic `main` from the next chapter on, because that is the form you will meet in existing code and in interviews.

**Which main does the launcher pick?** Java 25 accepts more than the classic signature, and the rules below apply to every class as well as to compact files. The launcher first looks for a method `main` with one `String[]` parameter and, if there is none, for a `main` with no parameters. Either may be `static` or an instance method, and either may be `public`, `protected` or package-private, but a `private` main does not count. For an instance `main`, the launcher first creates an object with the class's constructor that takes no arguments. A class that declares both `static void main(String[] args)` and `void main()` runs the one with the array. A class with no usable `main` produces the "Main method not found" error shown [later](#launcher-errors).

<Quiz id="q4" />

## Packages and folders {#packages-on-disk}

A program with dozens of classes needs order, and two libraries may both want a class called `Book`. Java solves both problems with **packages**: every class belongs to a package, and its full name includes the package name. Packages also decide where files go on disk, and that is the part this chapter covers; what packages mean for access and imports is the subject of [packages and access control](/packages-nested-classes-and-access-control-in-java#packages).

The running example is a small library-lending program with three classes in two packages. `Book` and `Member` hold data and live in the package `library.model`; `App` holds `main` and lives in the package `library`. Here is `App`:

```java id="app-java"
package library;

import library.model.Book;
import library.model.Member;

public class App {
    public static void main(String[] args) {
        Book first = new Book(101, "Clean Code");
        Book second = new Book(102, "Effective Java");
        Member member = new Member(1, "Asha");

        System.out.println("Catalog:");
        System.out.println("  " + first.describe());
        System.out.println("  " + second.describe());
        System.out.println("Member: " + member.describe());
        System.out.println("Started " + App.class.getName());
    }
}
```

<details><summary>Book.java and Member.java</summary>

```java id="book-java"
package library.model;

public class Book {
    private final int catalogNumber;
    private final String title;

    public Book(int catalogNumber, String title) {
        this.catalogNumber = catalogNumber;
        this.title = title;
    }

    public String describe() {
        return catalogNumber + " " + title;
    }
}
```

```java id="member-java"
package library.model;

public class Member {
    private final int memberId;
    private final String name;

    public Member(int memberId, String name) {
        this.memberId = memberId;
        this.name = name;
    }

    public String describe() {
        return name + " (member " + memberId + ")";
    }
}
```

</details>

The first line, `package library;`, puts `App` into the package `library`. It must be the first statement in the file, with only comments before it. A class without a package declaration belongs to the unnamed package, which is fine for one-file programs like `MainExample` and unsuitable for anything larger.

**Fully qualified names.** The full name of a class is its package name, a dot, and its simple name: `library.App`, `library.model.Book`, and from the standard library `java.lang.String` and `java.util.List`. Two classes called `Book` in different packages are different classes with different full names. The lines `import library.model.Book;` only let `App` write `Book` instead of the full name; they load nothing and copy nothing. Classes in `java.lang`, such as `String` and `System`, need no import. The last line of `main` prints the full name of `App` itself, which `App.class.getName()` returns.

**Directories follow packages.** Each part of a package name is one directory level. By convention the sources are arranged that way (`src/library/model/Book.java`), and the class files must be (`library/model/Book.class` below some root folder), because that is where the JVM will look for them. The option `-d out` tells `javac` to use `out` as the root and to create the package directories under it, as Figure 2 shows.

![Top: the source tree, written by the programmer: src contains library, which contains App.java and the folder model with Book.java and Member.java. An arrow labelled javac -d out leads to the class tree, written by javac: out contains library with App.class and model with Book.class and Member.class. Labels beside App.class and Book.class name their classes, library.App and library.model.Book. A note at the bottom: run with java -cp out library.App.](figures/packages-on-disk.svg)

*Figure 2. The sources and the class files of the library project. The class tree mirrors the package names under the root `out`.*

The build, from the project folder that contains `src`:

```console id="build-session"
$ javac -d out src/library/*.java src/library/model/*.java
$ find out -type f | sort
out/library/App.class
out/library/model/Book.class
out/library/model/Member.class
$ java -cp out library.App
Catalog:
  101 Clean Code
  102 Effective Java
Member: Asha (member 1)
Started library.App
$ javap -v out/library/App.class | grep major
  major version: 69
```

`javac` compiled the three sources in one command, created `out/library` and `out/library/model`, and placed each class file where its package says. The command `java -cp out library.App` names the class by its fully qualified name and tells the launcher, with `-cp out`, to look for classes under `out`. The last command uses `javap`, the class-file disassembler covered in [lambdas under the hood](/lambdas-under-the-hood), to read the version number from the [deeper box above](#jdk-jvm): 69, a class file for Java 25.

Without `-d`, `javac` writes each class file next to its source file, so the sources above would give `src/library/App.class`, `src/library/model/Book.class` and `src/library/model/Member.class`. The program still runs with `-cp src`, because the class files still sit in package directories below `src`, but sources and compiled files are now mixed, and cleaning up means deleting class files one folder at a time. Keeping them apart with `-d` is the usual practice, and build tools do the same.

> [!DEEPER] Going deeper
> `javac` also needs to find classes, the ones the sources it compiles refer to. Compile `src/library/App.java` alone with `-d out` and it stops at the first import with "package library.model does not exist", because it searches for `library/model/Book.java` relative to the current directory. With `-sourcepath src` it finds the sources of `Book` and `Member` under `src`, compiles them too, and writes all three class files into `out`. For classes that are already compiled, such as a library you depend on, `javac` searches the classpath, exactly like the JVM in the next section.

## The classpath {#classpath}

The **classpath** is the list of places where the JVM looks for classes. Each entry is a directory that serves as a package root, such as `out`, or a jar file, which is a zip archive of such a directory. To load `library.model.Book`, the JVM turns the dots into slashes, adds `.class`, and tries the resulting path `library/model/Book.class` under each entry in order, as in Figure 3. The first entry that has the file wins.

![Four stacked boxes. The class name library.model.Book becomes the relative path library/model/Book.class, since dots become slashes and .class is added. With the classpath nowhere:out the JVM tries each root in order: nowhere/library/model/Book.class does not exist, so it tries the next root; out/library/model/Book.class exists, and the class is loaded from there. If no root has the file, the class cannot be loaded (ClassNotFoundException).](figures/classpath-lookup.svg)

*Figure 3. Looking up `library.model.Book` on the classpath `nowhere:out`.*

You set the classpath in one of three ways, and the first that applies wins.

1. The option `-cp` (also spelled `-classpath` or `--class-path`) on the command line.
2. The environment variable `CLASSPATH`, if it is set.
3. Otherwise the current directory, written `.`.

Entries are separated by `:` on Linux and macOS and by `;` on Windows, so `-cp nowhere:out` is a classpath with two entries. An explicit `-cp` replaces `CLASSPATH` completely; it does not add to it. The classes of the JDK itself, such as `String`, are found in the runtime and never need to be on the classpath.

The default explains a common surprise. From the project folder, `java library.App` fails, because the classpath is then `.` and there is no `./library/App.class`. The same command works after `cd out`, because then `.` is the root of the class tree, and it works from anywhere with `-cp` pointing to `out`.

A jar file works as a classpath entry in the same way. The command `jar --create --file library.jar -C out .` packs the class tree into one file, and `java -cp library.jar library.App` runs the program from it. A jar can also name its main class in a manifest so that `java -jar` starts it; [Maven and Gradle](/java-build-tools-maven-gradle) builds such jars. The **module path** (`-p`), the modern companion of the classpath for modular programs, is introduced in [packages and access control](/packages-nested-classes-and-access-control-in-java#modules).

<Quiz id="q5" />

## When the launcher cannot start your program {#launcher-errors}

The launcher's errors are short, and each one points at a specific mistake once you know how the lookup works. Here is the library project, compiled into `out` as before and started four wrong ways from the project folder:

```console id="launcher-errors"
$ java library.App
Error: Could not find or load main class library.App
Caused by: java.lang.ClassNotFoundException: library.App
$ java -cp out App
Error: Could not find or load main class App
Caused by: java.lang.ClassNotFoundException: App
$ java -cp out/library App
Error: Could not find or load main class App
Caused by: java.lang.NoClassDefFoundError: App (wrong name: library/App)
$ java -cp out library.model.Book
Error: Main method not found in class library.model.Book, please define the main method as:
   public static void main(String[] args)
or a JavaFX application class must extend javafx.application.Application
```

Each message has a first line that says the launcher gave up and, for the lookup errors, a "Caused by" line that says why. The second line is the informative one.

1. **Wrong classpath.** `java library.App` uses the default classpath `.`, where there is no `library/App.class`. The `ClassNotFoundException` means that no classpath entry had a file at the path the name leads to. The fix is `-cp out`.
2. **Simple name instead of the full name.** `java -cp out App` searches for `out/App.class`, which does not exist, because the class is called `library.App`. The launcher always needs the fully qualified name.
3. **Wrong package directory.** With `-cp out/library` the root is one level too deep. The JVM looks for `App.class` directly under `out/library`, finds the file, reads it, and discovers that it declares the class `library/App` (the class-file spelling of `library.App`). A class file whose location does not match its package produces this `NoClassDefFoundError` with "wrong name". The same happens when class files compiled without `-d` are copied into the wrong folder. The fix is to point the classpath at the root of the package tree.
4. **No main method.** `library.model.Book` is found and loaded, but it has no `main` the launcher can use. The message still suggests the classic signature. Its JavaFX line is there because the launcher can also start a JavaFX application class; that works when the separately distributed JavaFX libraries are added, since the JDK no longer includes them. A `main` declared `private` gives the same error.

A related mistake is `java MainExample.class`: the launcher reads `MainExample.class` as a class name, looks for a class called `class` in a package called `MainExample`, and fails with a `ClassNotFoundException`. The class name never includes the `.class` extension.

A class that the running program needs can also be missing. If `Book.class` is deleted after the build, `java -cp out library.App` still loads `App` and starts `main`, and fails only when `main` first uses `Book`, with `NoClassDefFoundError: library/model/Book`, caused by a `ClassNotFoundException` for `library.model.Book`. The rule of thumb: `ClassNotFoundException` comes from looking up a class by its name, as the launcher does with the class you name; `NoClassDefFoundError` means that code which compiled against a class cannot find it at run time.

<Quiz id="q6" />

## A short jshell tour {#jshell}

Sometimes you only want to try one expression. `jshell`, part of the JDK since Java 9 (JEP 222), is Java's interactive shell: you type a snippet, it runs at once, and jshell prints the result. A snippet may be an expression, a statement or a declaration, and a missing semicolon at the end of a line is forgiven. Here are the first two snippets of a jshell tour from "Values and Functions":

```text id="jshell-tour" output-of="jshell-tour"
jshell> "functional".length()
$1 ==> 10

jshell> $1 * 2
$2 ==> 20
```

Two features make jshell more than a calculator. First, the value of each expression is kept in a scratch variable, `$1`, `$2` and so on, that later snippets can use, as `$1 * 2` does. Second, declarations may come in any order and can be replaced. If you declare `int twice(int x) { return times(x, 2); }` before `times` exists, jshell answers "created method twice(int), however, it cannot be invoked until method times(int,int) is declared", and calling `twice(21)` then gives "attempted to call method twice(int) which cannot be invoked until method times(int,int) is declared". Once you declare `times`, `twice(21)` returns 42; redefine `times` and `twice` uses the new body without being entered again. jshell gives every snippet the next number, declarations and failed calls included, and names an expression's scratch variable after it. Typed right after the two snippets above, the two successful calls of `twice(21)` therefore appear as `$6` and `$8`.

Commands start with a slash and control jshell itself:

| Command | Does |
|---|---|
| `/vars`, `/methods`, `/types` | list what you have declared so far |
| `/imports` | list the imports in effect |
| `/edit name` | edit a declaration in an external editor |
| `/save file`, `/open file` | save your snippets to a file, or run a file of snippets |
| `/reset`, `/exit` | start again, or leave |

The Tab key completes names and shows the overloads of a method. Start jshell with `jshell --class-path out` and the library classes are available, so you can create a `library.model.Book` and call `describe()` interactively. [The JDK toolbox](/java-toolbox) lists the remaining options of jshell and the other tools.

<Quiz id="q7" />

## Exercise: the same project without -d {#exercise}

The deeper box in the packages section compiled `App.java` with `-sourcepath src`. Try a different change: from the project folder, compile the library project with the same `javac` command as before but without `-d out`. Where do the class files go, and which of `java -cp out library.App`, `java -cp src library.App` and `java -cp src/library App` starts the program?

> [!SOLUTION] Show solution
>
> 1. Without `-d`, each class file is written next to its source: `src/library/App.class`, `src/library/model/Book.class` and `src/library/model/Member.class`. Nothing is written to `out` (and if `out` holds class files from an earlier build, those old files are what `-cp out` would run).
> 2. The class files still sit in package directories below `src`, so `src` is the root of a correct class tree. `java -cp src library.App` finds `src/library/App.class` and runs the program.
> 3. `java -cp src/library App` makes the root one level too deep, as in the third launcher error. The JVM finds `src/library/App.class`, sees that it declares `library/App`, and stops with `NoClassDefFoundError` and "wrong name".
> 4. In a fresh project folder without an `out` directory, `java -cp out library.App` fails with `ClassNotFoundException`, as in the first launcher error.

The next chapter, [Java for C programmers](/basics-of-java-for-c-programmers), starts on the language itself: the eight primitive types and their fixed sizes, conversions between them, and how Java's references differ from C's pointers.
