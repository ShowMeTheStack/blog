---
title: "Build Tools: Maven, Gradle, Dependencies and a First JUnit Test"
slug: "java-build-tools-maven-gradle"
date: "2026-12-14"
updated: "2026-12-14"
description: "How a real Java project is built: the standard directory layout, the Maven POM and its lifecycle, dependencies with their scopes and conflicts, a first JUnit test, a runnable jar, and the same ideas in a Gradle build with its wrapper."
tags: [java, maven, gradle, build-tools, dependencies, junit, jar]
series: "Java"
series_order: 13
teaches: [maven-project-layout, maven-pom-and-coordinates, maven-build-lifecycle, gradle-build-basics, dependency-management-and-scopes, build-wrappers, junit-first-test, runnable-jar-manifest]
mentions: [classpath, jpms-modules-overview, stack-traces, throwable-error-exception-hierarchy, lambda-expressions]
prerequisites: [a-beginners-journey-into-java-writing-your-first-real-world-program, packages-nested-classes-and-access-control-in-java, java-exception-handling]
merged_from: []
---

In the [first chapter](/a-beginners-journey-into-java-writing-your-first-real-world-program#classpath) you compiled a small project with `javac -d out` and started it with `java -cp out`. That works for three source files. A real project soon needs more: libraries written by other people (a test framework, a database driver), the right version of each, the libraries those libraries need, tests that run before anything is shipped, and a jar file that someone else can start. Doing all of this by hand means long `javac` command lines, jar files copied into a `lib` folder, and a build that works on one laptop and nowhere else.

A **build tool** takes a description of the project and does these steps the same way on every machine. You state what the project is and which libraries it uses; the tool downloads them, compiles the code, runs the tests and packages the result. Two build tools dominate Java. **Maven** describes a project in an XML file and follows fixed conventions. **Gradle** describes it in a script written in Kotlin (or Groovy) and lets you program the build. This chapter builds one small project with Maven, runs its tests, makes a runnable jar, and then reads a real Gradle build.

**Prerequisites:** packages and folders from the [first chapter](/a-beginners-journey-into-java-writing-your-first-real-world-program#packages-on-disk), and stack traces from the [exceptions chapter](/java-exception-handling#stack-traces).

## The standard directory layout {#layout}

The example is a lending library that charges fines for late books: 5 rupees for each day late, capped at 100 rupees. The project is called `fines`, and it has one class with the rule, one class with a `main` method that prints a small report, and one test class.

Maven does not ask where your sources are. It assumes a fixed layout, and nearly every Maven project follows it. This idea is called **convention over configuration**: if you follow the convention, the build file needs no settings for it.

![Top box, the files you write: the folder fines holds pom.xml, src/main/java/library with Fines.java and FineReport.java, and src/test/java/library with FinesTest.java. An arrow labelled mvn package leads to the bottom box, the files Maven writes under fines/target: classes/library with the two main class files, test-classes/library with FinesTest.class, surefire-reports with the test results, and fines-1.0.jar, which holds the main classes only.](figures/layout.svg)

*Figure 1. The Fines project before and after a build. You write everything above the arrow; Maven creates the target folder.*

- `pom.xml` at the top describes the project.
- `src/main/java` holds the code that will ship. Below it, folders follow packages exactly as `javac` expects, so the class `library.Fines` lives in `src/main/java/library/Fines.java`.
- `src/test/java` holds the tests, in the same packages as the code they test. Test code is compiled and run during the build but never goes into the jar.
- `src/main/resources` and `src/test/resources` (optional) hold non-code files such as configuration, which are copied next to the class files so the program can load them from the classpath.
- `target` is the build output: class files, test reports and the jar. It is generated, so it is never committed to version control, and `mvn clean` deletes it.

Gradle uses the same `src/main/java` and `src/test/java` layout and writes its output to a folder called `build` instead of `target`. A developer who knows one tool can therefore find their way around a project built with the other.

## The POM: coordinates and properties {#pom}

The build file is called the **POM**, for Project Object Model. Here is the first part of the one for Fines.

```xml id="pom-core"
<project xmlns="http://maven.apache.org/POM/4.0.0"
         xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance"
         xsi:schemaLocation="http://maven.apache.org/POM/4.0.0 https://maven.apache.org/xsd/maven-4.0.0.xsd">
    <modelVersion>4.0.0</modelVersion>

    <groupId>org.example.library</groupId>
    <artifactId>fines</artifactId>
    <version>1.0</version>
    <packaging>jar</packaging>

    <properties>
        <maven.compiler.release>25</maven.compiler.release>
        <project.build.sourceEncoding>UTF-8</project.build.sourceEncoding>
    </properties>

    <dependencies>
        <dependency>
            <groupId>org.junit.jupiter</groupId>
            <artifactId>junit-jupiter</artifactId>
            <version>5.11.4</version>
            <scope>test</scope>
        </dependency>
    </dependencies>
```

**Coordinates.** Three elements name the project, and together they name it uniquely among all published Java libraries.

- `groupId` is the organisation or project family, written like a package name, usually a reversed domain.
- `artifactId` is the name of this one module.
- `version` is its version.

Every library is found by the same three values. The dependency in the POM names JUnit by its coordinates, and Maven turns them into a path in a **repository**: the dots of the group become folders, followed by the artifact and the version. The Fines jar, once published, would sit in the folder `org/example/library/fines/1.0/` as `fines-1.0.jar`. The public repository that almost every library is published to is **Maven Central**. Maven copies what it downloads into a **local repository** in your home folder, `~/.m2/repository`, so each version is downloaded once and shared by all your projects.

`packaging` says what the build produces, here a jar, which is also the default. `modelVersion` is the version of the POM format itself; every POM for Maven 3 carries the value shown.

**Release and snapshot versions.** A version such as `1.0` is a release. Once it is published to Maven Central it never changes, so a build that uses it gets the same bytes forever. A version that ends in `-SNAPSHOT`, such as `1.1-SNAPSHOT`, means "work in progress towards 1.1". A snapshot can be republished many times under the same version, and Maven checks the remote repository for a newer copy (once a day by default). Projects use snapshot versions while they develop and switch to a release version when they publish.

**Properties.** `maven.compiler.release` is read by the compiler plugin and passed to `javac` as `--release 25`. The code is then compiled against the Java 25 API and produces class files that need Java 25 or newer to run. `project.build.sourceEncoding` tells the plugins to read sources and resources as UTF-8, so that the build does not depend on the settings of the machine it runs on.

**Pinned plugins.** Maven itself does almost nothing: compiling, testing and packaging are done by plugins, each a library with its own version. If the POM does not name a plugin version, Maven uses a default that depends on the Maven release installed, so two developers with different Maven installations could build with different plugins. The full POM therefore pins the version of every plugin the build uses. The same reasoning applies to libraries: a dependency is always written with an exact version, never a range, so that the build gives the same result next month.

<details><summary>Full program</summary>

```xml id="pom-full"
<?xml version="1.0" encoding="UTF-8"?>
<project xmlns="http://maven.apache.org/POM/4.0.0"
         xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance"
         xsi:schemaLocation="http://maven.apache.org/POM/4.0.0 https://maven.apache.org/xsd/maven-4.0.0.xsd">
    <modelVersion>4.0.0</modelVersion>

    <groupId>org.example.library</groupId>
    <artifactId>fines</artifactId>
    <version>1.0</version>
    <packaging>jar</packaging>

    <properties>
        <maven.compiler.release>25</maven.compiler.release>
        <project.build.sourceEncoding>UTF-8</project.build.sourceEncoding>
    </properties>

    <dependencies>
        <dependency>
            <groupId>org.junit.jupiter</groupId>
            <artifactId>junit-jupiter</artifactId>
            <version>5.11.4</version>
            <scope>test</scope>
        </dependency>
    </dependencies>

    <build>
        <plugins>
            <plugin>
                <artifactId>maven-resources-plugin</artifactId>
                <version>3.3.1</version>
            </plugin>
            <plugin>
                <artifactId>maven-compiler-plugin</artifactId>
                <version>3.13.0</version>
            </plugin>
            <plugin>
                <artifactId>maven-surefire-plugin</artifactId>
                <version>3.5.2</version>
            </plugin>
            <plugin>
                <artifactId>maven-jar-plugin</artifactId>
                <version>3.4.1</version>
                <configuration>
                    <archive>
                        <manifest>
                            <mainClass>library.FineReport</mainClass>
                        </manifest>
                    </archive>
                </configuration>
            </plugin>
        </plugins>
    </build>
</project>
```

</details>

The plugins have no `groupId` because Maven assumes `org.apache.maven.plugins` when it is left out.

<Quiz id="q1" />

## A first JUnit test {#first-test}

The fine rule is one static method. A negative number of days is a programming error, so it throws an `IllegalArgumentException`, as the [exceptions chapter](/java-exception-handling#custom) recommends for bad arguments.

```java title="Fines.java"
package library;

public class Fines {
    public static final int RUPEES_PER_DAY = 5;
    public static final int MAX_FINE = 100;

    public static int fineFor(int daysLate) {
        if (daysLate < 0) {
            throw new IllegalArgumentException("daysLate < 0: " + daysLate);
        }
        return Math.min(daysLate * RUPEES_PER_DAY, MAX_FINE);
    }
}
```

A book returned on time costs nothing, a book 6 days late costs $6 \times 5 = 30$ rupees, and a book 30 days late would cost $30 \times 5 = 150$ rupees without the cap, so it costs 100. A small `FineReport` class with a `main` method prints these three cases; it appears in full below.

<details><summary>Full program</summary>

```java title="FineReport.java"
package library;

public class FineReport {
    public static void main(String[] args) {
        int[] catalogNumbers = {101, 102, 103};
        int[] daysLate = {0, 6, 30};
        for (int i = 0; i < catalogNumbers.length; i++) {
            System.out.printf("Book %d: %d days late, fine %d rupees%n",
                    catalogNumbers[i], daysLate[i], Fines.fineFor(daysLate[i]));
        }
    }
}
```

</details>

A **unit test** is a small method that calls the code with known inputs and checks the result. Instead of printing values and reading them by eye, the test states the expected value, and the test framework reports every mismatch. **JUnit** is the standard test framework for Java. Its programming model since JUnit 5 is called **JUnit Jupiter**, and the test below uses it.

```java title="FinesTest.java"
package library;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertThrows;

import org.junit.jupiter.api.Test;

class FinesTest {
    @Test
    void noFineWhenReturnedOnTime() {
        assertEquals(0, Fines.fineFor(0));
    }

    @Test
    void fivePerDayLate() {
        assertEquals(30, Fines.fineFor(6));
    }

    @Test
    void fineIsCapped() {
        assertEquals(100, Fines.fineFor(30));
    }

    @Test
    void negativeDaysAreRejected() {
        assertThrows(IllegalArgumentException.class, () -> Fines.fineFor(-1));
    }
}
```

- `@Test` marks a method as a test. JUnit finds these methods, creates a new `FinesTest` object for each one and calls the method. Because every test gets a fresh object, one test cannot leave state behind for another.
- The class and its methods do not need to be `public`. Package access is enough, because JUnit reaches them by [reflection](/dynamic-plugin-loading-in-java-from-configuration-to-annotation-based-dependency-injection#reflection). The test is in the package `library`, so it could also call package-private methods of `Fines`.
- `assertEquals(expected, actual)` compares two values and fails the test when they differ. The order of the arguments matters only for the message: the first argument is reported as "expected". Writing them the wrong way round gives a confusing report.
- `assertThrows` passes when the code throws the named exception type and fails otherwise. Its second argument, `() -> Fines.fineFor(-1)`, is a **lambda**: a piece of code passed to the method so that `assertThrows` can run it inside its own `try` block. The [chapter on functional programming](/introduction-to-functional-programming-in-java#lambda-syntax) explains lambdas; here it is enough to read it as "the code to run".
- The static imports let the test write `assertEquals` instead of `Assertions.assertEquals`.

The build runs this test class automatically. Maven's test plugin, **Surefire**, picks up classes in `src/test/java` whose names end in `Test`, `Tests` or `TestCase` or start with `Test`. A test class called `FineChecks` would be compiled and then silently skipped, which is a classic reason for "my tests never run".

The build here uses JUnit 5. JUnit 6 keeps the same Jupiter API (`@Test`, `assertEquals`, `assertThrows`), so this test compiles unchanged against it; the later chapter on [testing functional Java](/testing-functional-java#junit) uses JUnit 6 with AssertJ and property-based tests.

## The build lifecycle {#lifecycle}

Maven organises a build into a **lifecycle**: a fixed, ordered list of **phases**. The default lifecycle has 23 phases, from `validate` to `deploy`; the ones that matter for a jar project are in Figure 2. A phase does nothing by itself. Work is done by **plugin goals** that are **bound** to phases: the goal `compile` of the compiler plugin, written `compiler:compile`, is bound to the `compile` phase, and `surefire:test` is bound to the `test` phase.

![Ten phases from top to bottom, each with its goal: validate (no goal), process-resources runs resources:resources, compile runs compiler:compile, process-test-resources runs resources:testResources, test-compile runs compiler:testCompile, test runs surefire:test, package runs jar:jar, verify (no goal), install runs install:install, deploy runs deploy:deploy. The first seven phases are shaded: mvn package runs them in order and stops.](figures/lifecycle.svg)

*Figure 2. The main phases of the default lifecycle and the goals a jar project binds to them.*

The rule that makes Maven simple to use is this: **asking for a phase runs every phase before it**, in order. So `mvn package` validates the project, copies resources, compiles the main code, compiles the tests, runs the tests and, only if they all pass, builds the jar. You never ask for "compile, then test, then package"; you ask for the last step you want.

- `mvn compile` compiles the main code only.
- `mvn test` compiles both trees and runs the unit tests.
- `mvn package` adds the jar.
- `mvn verify` runs any checks bound after packaging, such as integration tests that need the finished jar.
- `mvn install` copies the jar and its POM into your local repository, so that other projects on the same machine can depend on `org.example.library:fines:1.0`.
- `mvn deploy` uploads them to a remote repository for other people.

Two other lifecycles exist: `clean`, which deletes `target`, and `site`, which builds a documentation web site. Phases from different lifecycles can be combined, so `mvn clean package` starts from an empty `target`. A goal can also be run on its own by naming it as `plugin:goal`, for example `mvn dependency:tree`, which runs only that goal and no lifecycle phases.

Two switches skip the tests, and interviewers like to ask how they differ. `-DskipTests` still compiles the test classes but does not run them. `-Dmaven.test.skip=true` does not even compile them, so `target/test-classes` is never created.

> [!REALRUN] On a real machine
> Maven 3.9 on JDK 25 prints one block per goal as it walks the lifecycle. These are the lines of `mvn package` for Fines that name each step:
>
> ```console id="mvn-log"
> $ mvn package
> [INFO] Building fines 1.0
> [INFO] --- resources:3.3.1:resources (default-resources) @ fines ---
> [INFO] --- compiler:3.13.0:compile (default-compile) @ fines ---
> [INFO] Compiling 2 source files with javac [debug release 25] to target/classes
> [INFO] --- resources:3.3.1:testResources (default-testResources) @ fines ---
> [INFO] --- compiler:3.13.0:testCompile (default-testCompile) @ fines ---
> [INFO] Compiling 1 source file with javac [debug release 25] to target/test-classes
> [INFO] --- surefire:3.5.2:test (default-test) @ fines ---
> [INFO] Using auto detected provider org.apache.maven.surefire.junitplatform.JUnitPlatformProvider
> [INFO] Running library.FinesTest
> [INFO] Tests run: 4, Failures: 0, Errors: 0, Skipped: 0, Time elapsed: 0.017 s -- in library.FinesTest
> [INFO] --- jar:3.4.1:jar (default-jar) @ fines ---
> [INFO] BUILD SUCCESS
> [INFO] Total time:  0.764 s
> ```
>
> Each `---` line names the plugin, its pinned version, the goal and the execution id that the jar packaging binds by default. The whole build took under a second because every plugin and library was already in the local repository; the first build on a new machine spends most of its time downloading.

<Quiz id="q2" />

## When a test fails {#failing-test}

A test shows its value when the code breaks. Suppose someone "simplifies" `fineFor` and drops the cap, so the last line becomes `return daysLate * RUPEES_PER_DAY;`. The program still compiles. The flag `-q` (quiet) makes Maven print only errors, which keeps the report short:

```console id="fail-log"
$ mvn -q package
[ERROR] Tests run: 4, Failures: 1, Errors: 0, Skipped: 0, Time elapsed: 0.028 s <<< FAILURE! -- in library.FinesTest
[ERROR] library.FinesTest.fineIsCapped -- Time elapsed: 0.009 s <<< FAILURE!
org.opentest4j.AssertionFailedError: expected: <100> but was: <150>
	at org.junit.jupiter.api.AssertionFailureBuilder.build(AssertionFailureBuilder.java:151)
	at org.junit.jupiter.api.AssertionFailureBuilder.buildAndThrow(AssertionFailureBuilder.java:132)
	at org.junit.jupiter.api.AssertEquals.failNotEqual(AssertEquals.java:197)
	at org.junit.jupiter.api.AssertEquals.assertEquals(AssertEquals.java:150)
	at org.junit.jupiter.api.AssertEquals.assertEquals(AssertEquals.java:145)
	at org.junit.jupiter.api.Assertions.assertEquals(Assertions.java:531)
	at library.FinesTest.fineIsCapped(FinesTest.java:21)
[ERROR] Failures: 
[ERROR]   FinesTest.fineIsCapped:21 expected: <100> but was: <150>
[ERROR] Tests run: 4, Failures: 1, Errors: 0, Skipped: 0
[ERROR] Failed to execute goal org.apache.maven.plugins:maven-surefire-plugin:3.5.2:test (default-test) on project fines: There are test failures.
```

Read it from the top, as you would any [stack trace](/java-exception-handling#stack-traces).

- Four tests ran and one failed: `fineIsCapped`. The other three still pass, which narrows the bug to the cap.
- `assertEquals` reported the failure by throwing `AssertionFailedError` with the message `expected: <100> but was: <150>`. This is why the argument order matters: 100 is what the test expects and 150 is what the code returned, which is $30 \times 5$ with no cap.
- The frames inside `org.junit` are JUnit building the error. The first frame in your own code, `FinesTest.java:21`, is the line with the failing `assertEquals`.
- The last line says the `test` phase failed. Maven stops there: the `package` phase never runs, no jar is built, and `mvn` exits with status 1. A continuous-integration server relies on that exit status to reject the change.

`AssertionFailedError` extends `java.lang.AssertionError`, which is a subclass of `Error` rather than `Exception` (see the [exception hierarchy](/java-exception-handling#hierarchy)). A `catch (Exception e)` inside a test therefore does not swallow a failed assertion.

Surefire counts two kinds of bad outcome. A **failure** is an assertion that did not hold, as here. An **error** is a test that ended with some other exception, for example a `NullPointerException` thrown by the code under test. Both fail the build, but they point at different problems: a failure says the code computed the wrong value, an error says it crashed.

<Quiz id="q3" />

## Dependency scopes {#scopes}

Every dependency has a **scope**, which decides on which classpaths the library appears. Maven keeps separate classpaths for compiling the main code, compiling and running the tests, and running the finished program.

| Scope | Main code | Run time |
|---|---|---|
| `compile` | yes | yes |
| `provided` | yes | supplied |
| `runtime` | no | yes |
| `test` | no | no |

All four scopes are on the test classpath.

- **compile** is the default when no scope is written. The code calls the library directly, so it is needed everywhere.
- **provided** means "I compile against it, but whoever runs me already has it". A web application compiles against the Servlet API, and the web server it is deployed into supplies the implementation. Packaging tools leave provided libraries out.
- **runtime** means the code never names the library's classes, but they must be present when it runs. A JDBC driver is the standard case: the code talks to the `java.sql` interfaces, and the driver is found at run time. The [JDBC chapter](/introduction-to-jdbc#finding-a-driver) adds H2 this way.
- **test** is for libraries only the tests use. JUnit has test scope, so the main code cannot even see it. If `Fines.java` imported `org.junit.jupiter.api.Test`, `mvn compile` would stop with "package org.junit.jupiter.api does not exist". This is what keeps test libraries out of the shipped program.

> [!DEEPER] Going deeper
> Two more scopes exist. `system` points at a jar by a file path on the build machine; it is deprecated, because a build that depends on a path on one laptop is not repeatable. `import` is allowed only inside `<dependencyManagement>` for a POM of type `pom`, called a **bill of materials** (BOM): it copies a list of agreed versions into your project, so that `junit-jupiter`, `junit-jupiter-params` and the JUnit Platform modules can be written without versions and still match each other. JUnit, Jackson and Spring publish BOMs, and the Gradle build later in this chapter uses JUnit's BOM.
>
> A dependency marked `<optional>true</optional>` is used by its library but not passed on to projects that depend on that library. A library uses it for a feature most users do not need, for example support for one particular database.

<Quiz id="q4" />

## Transitive dependencies and version conflicts {#transitive}

The Fines POM declares one dependency, but JUnit itself depends on other libraries, and those depend on more. Maven reads the POM of each library it downloads and follows these **transitive dependencies** until it has the whole tree. Figure 3 shows what one line in the Fines POM pulls in.

![A tree. The project fines declares junit-jupiter with scope test. junit-jupiter brings junit-jupiter-api and junit-jupiter-params in compile scope and junit-jupiter-engine in runtime scope, which all become test scope. junit-jupiter-api brings opentest4j, junit-platform-commons and apiguardian-api; junit-jupiter-engine brings junit-platform-engine. Each library is labelled with the exact version its parent asks for. Eight jars in all.](figures/junit-tree.svg)

*Figure 3. The dependency tree of Fines. Libraries reached twice are drawn once.*

The test classpath Surefire used for the build held exactly these 8 jars plus the two class folders `target/classes` and `target/test-classes`. Each library's own POM gives the scope of its dependencies, and Maven combines it with the scope of the path that leads there: a `compile` or `runtime` dependency of a test-scoped library becomes test scope too. Test-scoped and provided dependencies of a library are never passed on at all, because they were only needed to build and test that library.

`mvn dependency:tree` prints this tree for your own project, one line per library with its scope. It is the first command to run when a class or a method is missing at run time.

**Conflicts.** Two paths in the tree can lead to different versions of the same library, but a classpath can hold only one of them. Figure 4 shows a made-up project `report` in which two libraries need two versions of `text-utils`.

![The project report depends on pdf-writer 3.0 and csv-reader 2.0. pdf-writer depends on text-utils 1.2, two steps from report. csv-reader depends on parser-core 1.5, which depends on text-utils 1.4, three steps from report. Maven keeps the nearest, 1.2; Gradle keeps the highest, 1.4. If parser-core calls a method added in 1.4, the Maven build fails at run time with NoSuchMethodError.](figures/conflict.svg)

*Figure 4. A version conflict. The two build tools resolve it differently.*

- **Maven picks the nearest definition**: the version on the shortest path from the project. `text-utils 1.2` is 2 steps away and `text-utils 1.4` is 3 steps away, so Maven uses 1.2. When two paths have the same length, the dependency declared first in the POM wins.
- **Gradle picks the highest version** that any path asks for, here 1.4.

Neither rule is always right. In the example, `parser-core` was compiled against 1.4. If it calls a method that 1.4 added, the Maven build compiles without complaint (Maven does not recompile `parser-core`) and then fails at run time with a `NoSuchMethodError`. The fix is to take the decision yourself: declare `text-utils 1.4` directly in the POM, which makes it the nearest of all, or fix the version in a `<dependencyManagement>` section, which sets the version of a library wherever it appears in the tree. An `<exclusion>` inside a dependency removes one transitive library from that path entirely.

<Quiz id="q5" />

## A runnable jar {#runnable-jar}

A jar file is a zip archive of class files plus a folder `META-INF` with a text file `MANIFEST.MF`. As shown in the [first chapter](/a-beginners-journey-into-java-writing-your-first-real-world-program#classpath), a jar can be used as a classpath entry, so `java -cp` with the jar file followed by the class name `library.FineReport` runs the report. To start it with just `java -jar fines-1.0.jar`, the manifest must name the class with the `main` method in a `Main-Class` entry. The jar plugin writes it when the POM configures it:

```xml id="pom-jar-plugin"
            <plugin>
                <artifactId>maven-jar-plugin</artifactId>
                <version>3.4.1</version>
                <configuration>
                    <archive>
                        <manifest>
                            <mainClass>library.FineReport</mainClass>
                        </manifest>
                    </archive>
                </configuration>
            </plugin>
```

With that in place, the build produces a jar that starts by itself, and the manifest inside it shows the entry:

```console id="jar-session"
$ mvn -q package
$ java -jar target/fines-1.0.jar
Book 101: 0 days late, fine 0 rupees
Book 102: 6 days late, fine 30 rupees
Book 103: 30 days late, fine 100 rupees
$ jar --extract --file target/fines-1.0.jar META-INF/MANIFEST.MF
$ cat META-INF/MANIFEST.MF
Manifest-Version: 1.0
Created-By: Maven JAR Plugin 3.4.1
Build-Jdk-Spec: 25
Main-Class: library.FineReport
```

The tests passed, so `mvn -q package` printed nothing and left the jar in `target`.

Two rules about `java -jar` cause trouble in practice.

- **The jar is the whole classpath.** With `-jar`, the launcher ignores both the `-cp` option and the `CLASSPATH` environment variable. `java -cp lib/csv.jar -jar app.jar` does not put the CSV library on the classpath, and the program fails with `NoClassDefFoundError` the first time it uses one of that library's classes.
- **Maven's jar holds only your classes.** Fines runs because it needs nothing at run time beyond the JDK; JUnit has test scope. A program with compile or runtime dependencies needs them supplied another way: a `Class-Path` entry in the manifest that lists the other jars by relative path, or a single **fat jar** (also called an uber jar) that contains the program and all its dependencies, built by the Shade or Assembly plugin. [Spring Boot](/the-ultimate-spring-boot-guide-from-fundamentals-to-production-ready-rest-apis) builds its own variant, a jar that carries the dependency jars inside it and a launcher that loads them.

<Quiz id="q6" />

## The same ideas in Gradle {#gradle}

Gradle builds the same kind of project from the same `src` layout, but its build files are programs. A Gradle build is a graph of **tasks** (`compileJava`, `test`, `jar`, and so on), each with declared inputs and outputs. Gradle runs only the tasks needed for the one you ask for, skips a task whose inputs have not changed since the last run, and keeps a background process, the Gradle daemon, alive between builds so that later builds start faster.

The book "Values and Functions", whose code later chapters of this series use, is built with Gradle and the **Kotlin DSL**: build files ending in `.gradle.kts`, written in Kotlin. Its build has four kinds of file.

**The settings file** (`settings.gradle.kts`, at the top) names the build and lists its modules, which Gradle calls subprojects. The book's settings file finds every chapter folder that has a build file and includes it, and declares Maven Central as the one repository. It appears in full below.

<details><summary>Full program</summary>

```kotlin title="settings.gradle.kts"
// Companion code for "Values and Functions: Modern Java from 8 to 25".
//
// Every listing in the book comes from this build. Chapter modules live
// under chapters/ and are discovered automatically: add a directory with
// a build.gradle.kts and it becomes part of the build.

pluginManagement {
    includeBuild("build-logic")
}

plugins {
    id("org.gradle.toolchains.foojay-resolver-convention") version "1.0.0"
}

dependencyResolutionManagement {
    repositories {
        mavenCentral()
    }
}

rootProject.name = "values-and-functions"

fun includeAll(parent: String) {
    file(parent).listFiles()
        ?.filter { File(it, "build.gradle.kts").isFile }
        ?.sortedBy { it.name }
        ?.forEach { include("$parent:${it.name}") }
}

includeAll("chapters")
includeAll("solutions")
includeAll("tools")
include("tally", "benchmarks")
```

</details>

**The version catalog** (`gradle/libs.versions.toml`) keeps every library version in one place, so all modules agree on them. Libraries get short names (aliases) that build files refer to.

```toml title="libs.versions.toml"
[versions]
junit = "6.1.3"
assertj = "3.27.7"
jqwik = "1.10.1"
jmh = "1.37"

[libraries]
junit-bom = { module = "org.junit:junit-bom", version.ref = "junit" }
junit-jupiter = { module = "org.junit.jupiter:junit-jupiter" }
junit-platform-launcher = { module = "org.junit.platform:junit-platform-launcher" }
assertj-core = { module = "org.assertj:assertj-core", version.ref = "assertj" }
jqwik = { module = "net.jqwik:jqwik", version.ref = "jqwik" }
jmh-core = { module = "org.openjdk.jmh:jmh-core", version.ref = "jmh" }
jmh-generator = { module = "org.openjdk.jmh:jmh-generator-annprocess", version.ref = "jmh" }
```

A `module` is the `groupId:artifactId` pair you already know from Maven. `junit-bom` is a **bill of materials** (BOM): a small published POM that lists versions of the JUnit modules that work together. Only the BOM carries a version; the JUnit libraries take theirs from it.

**A convention plugin** in the folder `build-logic` holds the settings that every chapter module shares, so they are written once. This is the one each chapter applies:

```kotlin title="vf.chapter.gradle.kts"
// Conventions for a chapter module (and for Tally): Java conventions plus
// the test stack used throughout the book.

plugins {
    id("vf.java-conventions")
}

val catalog = extensions.getByType<VersionCatalogsExtension>().named("libs")
fun lib(alias: String) = catalog.findLibrary(alias).get()

dependencies {
    testImplementation(platform(lib("junit-bom")))
    testImplementation(lib("junit-jupiter"))
    testImplementation(lib("assertj-core"))
    testImplementation(lib("jqwik"))
    testRuntimeOnly(lib("junit-platform-launcher"))
}

tasks.withType<Test>().configureEach {
    useJUnitPlatform {
        includeEngines("junit-jupiter", "jqwik")
    }
}
```

The `dependencies` block is the counterpart of Maven's `<dependencies>`. `testImplementation` plays the role of test scope, and `platform(...)` imports the BOM's versions, which Maven does with a BOM dependency in `import` scope. The last block tells the `test` task to run tests on the JUnit Platform; Maven's Surefire detects this by itself, while Gradle has to be told, and it also expects the build to declare the platform launcher, which the `testRuntimeOnly` line does. The plugin it builds on, `vf.java-conventions`, sets the Java toolchain to 25, the source encoding and the compiler warnings, the same things the Fines POM sets in its properties.

**Module build files** are then tiny. Most chapter modules contain nothing but `plugins { id("vf.chapter") }` in their `build.gradle.kts`.

| Maven | Gradle |
|---|---|
| `compile` scope | `implementation` (or `api` in a library that exposes the types) |
| `provided` | `compileOnly` |
| `runtime` | `runtimeOnly` |
| `test` | `testImplementation`, `testRuntimeOnly` |
| BOM with `import` scope | `platform(...)` |
| `mvn test`, `mvn package` | `./gradlew test`, `./gradlew build` |
| output in `target` | output in `build` (jars in `build/libs`) |
| conflicts: nearest wins | conflicts: highest wins |

`implementation` differs from Maven's compile scope in one useful way: a library added with `implementation` is on the module's own compile classpath, but projects that depend on the module do not see it when they compile, only when they run. This keeps a module's internal libraries from leaking into everyone else's code.

The book's build is driven from a shell with `./gradlew build`, which compiles every module and runs all the tests, and with a task path such as `./gradlew :chapters:ch16-gatherers:test`, which runs the tests of one module. The path names the folders, separated by colons. To make a runnable program in Gradle, a build applies the `application` plugin and sets its `mainClass`. That plugin adds a `run` task and start scripts (`installDist`, `distZip`) that put the jar and its dependencies on the classpath. It does not write a `Main-Class` entry, so a build that wants `java -jar` sets it in the `manifest` block of the `jar` task.

> [!DEEPER] Going deeper
> Which tool to choose is a common interview question. Maven's strength is that every Maven project looks the same: the lifecycle is fixed, the POM is declarative, and a new team member knows where everything is. Its weakness follows from the same design: anything outside the conventions needs a plugin and verbose XML. Gradle's strength is flexibility and speed: build logic is real code that can be shared as convention plugins, up-to-date checks and the build cache skip work that has already been done, and very large multi-module builds stay fast. Its weakness is that a build script can grow into a program of its own that only its author understands. Android projects use Gradle; many server-side and enterprise projects use Maven. Both read the same Maven repositories and the same coordinates, so a library published by one is used by the other without any change.

<Quiz id="q7" />

## Wrappers: mvnw and gradlew {#wrappers}

A project pins the versions of its libraries and plugins, but the build tool itself also has a version. A build that works with one Gradle release can fail with the next, and a new developer may not have Maven installed at all. A **wrapper** solves this. It is a small script committed with the project that downloads one exact version of the build tool the first time it runs, keeps it in the user's home folder, and runs the build with it.

- **Gradle**: the scripts `gradlew` (Unix) and `gradlew.bat` (Windows), plus the folder `gradle/wrapper` with `gradle-wrapper.jar` and `gradle-wrapper.properties`. The properties file names the distribution to download; the book's build pins Gradle 9.5 this way. Running `gradle wrapper` once creates these files.
- **Maven**: the scripts `mvnw` and `mvnw.cmd`, plus `.mvn/wrapper/maven-wrapper.properties`. Running `mvn wrapper:wrapper` once creates them.

All of these files are committed to version control. From then on everyone, including the continuous-integration server, types `./gradlew build` or `./mvnw package` and gets the same tool version, with nothing to install except a JDK. The properties file can also carry a SHA-256 checksum of the distribution (`distributionSha256Sum`), so that the wrapper refuses a download that has been tampered with. Upgrading the build tool then becomes a one-line change that goes through code review like any other.

<Quiz id="q8" />

## Exercise: a lower cap {#exercise}

A colleague changes `MAX_FINE` in `Fines` from 100 to 80 and runs `mvn clean package` without touching the tests. Which of the four tests fail, what does the failure line in the summary say, and does `target` contain a jar afterwards?

> [!SOLUTION] Show solution
>
> 1. Work out what each test now gets. `fineFor(0)` returns $\min(0, 80) = 0$ and `fineFor(6)` returns $\min(30, 80) = 30$, so the first two tests still pass. `fineFor(-1)` still throws, so the fourth passes.
> 2. `fineIsCapped` expects 100, but `fineFor(30)` now returns
>
>    $$\min(30 \times 5,\ 80) = \min(150,\ 80) = 80.$$
>
> 3. One test of four fails. The summary line names `FinesTest.fineIsCapped:21` and reads `expected: <100> but was: <80>`.
> 4. The `test` phase fails, so the `package` phase never runs and no new jar is built. Because `clean` emptied `target` first, `target` holds no jar at all. Without `clean`, the `fines-1.0.jar` from the last successful build would still be there, and an old jar like that is easy to mistake for a fresh one. The test was right about the old rule; if the library really changed its cap, the test must change with it, which is the point of writing the expected value down.

The [next chapter](/arrays-strings-and-stringbuilder-in-java) returns to the language itself with arrays, strings and `StringBuilder`. From here on, a real project that needs a library or a test gets a POM like this one, while the examples in the series stay small enough to compile with `javac` and run with `java`.
