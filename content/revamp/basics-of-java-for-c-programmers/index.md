---
title: "Java for C Programmers: Primitive Types, Conversions, References and Garbage Collection"
slug: "basics-of-java-for-c-programmers"
date: "2024-12-11T07:10:18.498Z"
updated: "2026-12-14"
description: "Java borrowed most of its expression syntax and primitive types from C, then fixed the sizes, defined the conversions, replaced pointers with references and took away free. This chapter covers the eight primitive types, literals, widening, narrowing and promotion, final and definite assignment, arrays, references, garbage collection, and the wrapper classes with the Integer cache trap."
tags: [java, c, primitive-types, type-conversion, references, garbage-collection, autoboxing]
series: "java"
series_order: 2
teaches: [primitive-types-fixed-sizes, char-is-utf16-code-unit, widening-and-narrowing-conversions, binary-numeric-promotion, final-constants, scope-and-lifetime, definite-assignment, arrays-and-jagged-arrays, references-not-pointers, garbage-collection-intro, wrapper-classes-and-autoboxing]
mentions: [explicit-cast, integer-promotion, usual-arithmetic-conversions, ieee754-layout, integer-overflow, compound-assignment-implicit-cast, var-local-inference, string-immutability, pass-by-value-semantics, memory-leak, malloc, null-pointer, compact-source-files-jdk25, helpful-null-pointer-messages]
prerequisites: [javac-and-java-commands, main-method-signature]
merged_from: [basics-of-java-for-c-programmers]
---

If you know C, most of Java's syntax will look familiar. Java took its operators, its statements and most of its primitive types from C. The differences sit where C leaves decisions to the compiler or to the programmer: how big an `int` is, what happens when a conversion loses information, what a variable holds before anything is assigned to it, and who releases memory. This chapter goes through those differences one at a time, each with a small program.

**Prerequisites:** [the first chapter](/a-beginners-journey-into-java-writing-your-first-real-world-program) for compiling and running a program with `javac` and `java`, and C's types and conversions from [A very gentle introduction to C](/a-very-gentle-introduction-to-c) and [type promotion in C](/type-promotion-in-c).

## Java and C side by side {#side-by-side}

The table collects the differences that the rest of the chapter explains. Read it now for orientation and come back to it at the end.

| Topic | C | Java |
|---|---|---|
| Size of `int` | at least 16 bits, usually 32; chosen by the compiler | always 32 bits |
| Unsigned integers | `unsigned int`, `unsigned char` and others | none, apart from `char` |
| `char` | one byte, signed or unsigned | an unsigned 16-bit UTF-16 code unit |
| Truth values | any scalar; `if (n)` tests `n != 0` | a separate `boolean` type |
| Signed overflow | undefined behaviour | wraps around in two's complement |
| Too large `double` to `int` | undefined behaviour | defined: stops at the limit |
| Reading an unassigned local | indeterminate value | compile-time error |
| Index out of range | undefined behaviour, often silent | an exception at run time |
| Pointers | addresses, `&`, `*`, arithmetic | references, without `&` or arithmetic |
| Releasing memory | `free` | the garbage collector |
| Strings | `char` arrays ending in `'\0'` | immutable `String` objects |
| Errors | return codes and `errno` | exceptions |
| Where code lives | functions at file level | methods inside classes |

The last row has one modern twist. Since Java 25 a compact source file may declare methods at the top level, but the compiler wraps them in an implicit class, so every method still belongs to a class. Strings and exceptions have their own chapters, [Arrays, strings and StringBuilder](/arrays-strings-and-stringbuilder-in-java) and [exception handling](/java-exception-handling).

Strings and errors look different from the first line of code. A C string is a `char` array that ends at the first `'\0'`, and `strcpy` or `strcat` write past its end if the array is too small. A Java `String` is an object that knows its length and cannot be changed; `+` builds a new string, and two strings are compared with `equals`. A C function reports failure through a return value that the caller may ignore. A Java method throws an exception, which travels up through the callers until some code catches it; if none does, the program stops and prints where it happened, as several programs in this chapter show.

The safety rows have a common cause that is easy to misstate. A Java program cannot write past the end of an array because the JVM checks every index, and it cannot use freed memory because there is no `free`. The absence of pointer arithmetic helps, but the bounds check is what stops a buffer overflow.

## The eight primitive types {#primitives}

Java has eight primitive types, and the language fixes the size of each one. An `int` is 32 bits on a phone, on a laptop and on a mainframe, so a program that stores 2,000,000,000 in an `int` behaves the same everywhere. In C that same program depends on the compiler, which only promises that `int` has at least 16 bits.

| Type | Bits | Range |
|---|---|---|
| `byte` | 8 | −128 to 127 |
| `short` | 16 | −32,768 to 32,767 |
| `int` | 32 | −2,147,483,648 to 2,147,483,647 |
| `long` | 64 | about $\pm 9.2 \times 10^{18}$ |
| `char` | 16 | 0 to 65,535 |
| `float` | 32 | about $\pm 3.4 \times 10^{38}$, about 7 digits |
| `double` | 64 | about $\pm 1.8 \times 10^{308}$, about 16 digits |
| `boolean` | JVM | `true` or `false` |

![Eight horizontal bars, one per primitive type, drawn to scale in bytes: byte 1 byte, short 2, char 2, int 4, long 8, float 4, double 8. The integer bars are blue, char is green, the floating-point bars are orange, and boolean is a grey dashed box labelled "size left to the JVM".](figures/primitive-sizes.svg)

*Figure 1. The primitive types drawn to scale. Every size is fixed by the language, except that of boolean.*

The four integer types are signed and use two's complement. There is no `unsigned` keyword. When a byte read from a file should count from 0 to 255, you widen it with `Byte.toUnsignedInt(b)`, and `Integer.toUnsignedString(n)` prints the bits of an `int` as an unsigned number.

The `char` type is the only unsigned type. It holds a 16-bit UTF-16 code unit, which is enough for every character of the common scripts. Characters outside that range, such as emoji, take two code units, called a surrogate pair, so one such character occupies two `char` values in a `String`. A `char` is also an integer type: you can do arithmetic with it, as the next section shows.

The `boolean` type holds only `true` and `false`, and no conversion exists between `boolean` and any number. For an `int count`, the C habit `if (count)` is a compile-time error, and you write `if (count != 0)`.

When an object is created, its fields and array elements start at zero of their type: `0` for the integer types, `0.0` for `float` and `double`, `'\u0000'` for `char` and `false` for `boolean`. A local variable gets no default at all, which is the subject of [definite assignment](#definite-assignment).

> [!DEEPER] Going deeper
> `float` and `double` are the IEEE 754 binary32 and binary64 formats, the same ones a C compiler uses on every common machine, with 24 and 53 bits of significand. The digit counts in the table come from those widths: $\log_{10} 2^{24} \approx 7.2$ and $\log_{10} 2^{53} \approx 16.0$. Since Java 17 every floating-point operation is strictly IEEE 754, on every processor, so the old `strictfp` keyword has no effect any more. The size of `boolean` is left to the JVM: its instruction set treats a `boolean` local as an `int`, and HotSpot stores each element of a `boolean[]` in one byte.

## Literals and char arithmetic {#literals}

A literal is a value written in the source code. Integer literals have type `int` unless they end in `L`, so `3_000_000_000` alone is a compile-time error because the value does not fit in an `int`, while `3_000_000_000L` is a `long`. Use a capital `L`, since a small `l` looks like the digit 1. Floating-point literals have type `double` unless they end in `f`, which is why `float price = 9.99;` does not compile.

Underscores may sit between digits to group them. A prefix selects the base: `0x` for hexadecimal, `0b` for binary and a lone leading `0` for octal. The octal rule comes from C and still catches people: `010` is eight.

Character literals use single quotes: `'A'`, the escapes `'\n'`, `'\t'`, `'\\'` and `'\''`, and Unicode escapes such as `'\u03A9'` for the Greek capital omega. A string literal in double quotes is an object of class `String`.

```java title="Literals.java"
public class Literals {
    public static void main(String[] args) {
        int million = 1_000_000;          // underscores group digits
        long tooBigForInt = 3_000_000_000L;
        int mask = 0xFF;                  // hexadecimal
        int flags = 0b1010;               // binary
        int octal = 010;                  // a leading 0 means octal
        float price = 9.99f;              // f makes a float literal
        char letter = 'A';
        char omega = '\u03A9';            // one UTF-16 code unit
        System.out.println(million + " " + tooBigForInt);
        System.out.println(mask + " " + flags + " " + octal);
        System.out.println(price + " " + (0.1 + 0.2));
        System.out.println(letter + 1);   // char + int is an int
        System.out.println((char) (letter + 1));
        System.out.println((int) omega + " " + Character.isLetter(omega));
    }
}
```

```text output-of="Literals.java"
1000000 3000000000
255 10 8
9.99 0.30000000000000004
66
B
937 true
```

The fourth line is the one C programmers expect: `'A' + 1` is the `int` 66, because `'A'` has the code 65 and arithmetic on a `char` produces an `int`. To get a character back you cast, and `(char) ('A' + 1)` is `B`. Assigning a character to an integer variable, as in `int code = 'A';`, is allowed in Java just as in C. The omega has the code 937 and is a letter for Java's character classes.

The third line shows that Java's `double` is the same IEEE 754 type as C's: 0.1 and 0.2 have no exact binary form, and their sum lands just above 0.3. C hides this when `printf("%f")` rounds to six decimals; Java's `println` prints the shortest decimal that identifies the stored value, so the error shows. The reasons are in [Know your floats better](/know-your-floats-better), and money in Java goes into `BigDecimal`, taught in [dates, money and big numbers](/dates-money-and-big-numbers).

<Quiz id="q1" />

## Conversions between primitive types {#conversions}

C converts between arithmetic types almost anywhere and leaves the consequences to you. Java sorts every conversion between numeric types into two kinds. A widening conversion goes to a type with a larger range and happens automatically. A narrowing conversion goes to a type with a smaller range, and it needs a cast.

### Widening {#widening}

The widening conversions follow the arrows of Figure 2: `byte` to `short` to `int` to `long`, `char` to `int`, every integer type to `float` and `double`, and `float` to `double`. You may assign an `int` to a `long` or a `long` to a `double` without writing anything.

![Two rows of boxes. The integer row reads byte, short, int, long with arrows between neighbours, and char has an arrow into int. Below, float has an arrow to double. Arrows from int to double and from the small types are solid and labelled exact. Dashed orange arrows go from int to float, from long to float and from long to double, labelled "may round": 16,777,217 becomes 16,777,216.](figures/widening.svg)

*Figure 2. Widening conversions. Solid arrows keep the value exactly; dashed arrows can round.*

Widening never loses the size of a value, but it can lose its last digits. A `float` keeps 24 bits of significand, so it holds every integer up to $2^{24} = 16{,}777{,}216$ exactly and the next one, 16,777,217, no longer fits. Converting that `int` to `float` rounds it to 16,777,216. A `double` keeps 53 bits, which is enough for every `int`, but some `long` values round when they become a `double`. The three dashed arrows, `int` to `float`, `long` to `float` and `long` to `double`, are the only widening conversions that can round.

<Quiz id="q2" />

### Narrowing and casts {#narrowing}

A narrowing conversion needs a cast, written as in C: `(int) price`. The cast is your statement that you accept the loss, and Java defines exactly what the loss is. There are two cases.

- **Floating-point to integer.** The fraction is cut off toward zero, so `(int) 3.99` is 3 and `(int) -3.99` is −3. A value beyond the range of `int` or `long` stops at that type's nearest limit, and NaN becomes 0 (casts to the smaller types go through `int` first, as the box below shows). In C, converting an out-of-range `double` to `int` is undefined behaviour.
- **Integer to a smaller integer.** Java keeps the low bits and drops the rest. The value 200 is `11001000` in binary, and as a `byte` those eight bits mean $200 - 256 = -56$. `Long.MAX_VALUE` ends in 32 one bits, so `(int) Long.MAX_VALUE` is −1.

Going from `double` to `float` rounds to the nearest `float`, and `char` is never a target of widening from `byte` or `short`, so those conversions need a cast too.

```java title="Conversions.java"
public class Conversions {
    public static void main(String[] args) {
        int big = 16_777_217;
        float f = big;                    // widening, yet it rounds
        System.out.println(big + " -> " + f);
        long id = 123_456_789_123_456_789L;
        double d = id;                    // widening, rounds again
        System.out.println(id + " -> " + (long) d);
        System.out.println((int) 3.99 + " " + (int) -3.99);
        System.out.println((byte) 200);
        System.out.println((int) Long.MAX_VALUE);
        System.out.println((int) 3e10 + " " + (int) Double.NaN);
        System.out.println((float) 12345.6789);
        System.out.println((char) 66);
        int perDay = 1_000_000;
        long wrong = perDay * perDay;
        long right = (long) perDay * perDay;
        System.out.println(wrong + " " + right);
    }
}
```

```text output-of="Conversions.java"
16777217 -> 1.6777216E7
123456789123456789 -> 123456789123456784
3 -3
-56
-1
2147483647 0
12345.679
B
-727379968 1000000000000
```

The first two lines are widening conversions that change the value. The `long` comes back as 123456789123456784 because doubles near $1.2 \times 10^{17}$ are 16 apart, and the nearest one is 5 below the original. Lines three to eight are the narrowing rules: truncation toward zero, the low eight bits of 200, the low 32 bits of `Long.MAX_VALUE`, $3 \times 10^{10}$ stopping at `Integer.MAX_VALUE`, and NaN becoming 0. The `float` keeps about seven significant digits, so 12345.6789 prints as 12345.679. The last line belongs to the next section.

A cast on a reference, such as `(Integer) amount`, means something else entirely. It never converts an object, and the [wrapper classes](#boxing) section shows what happens when you try.

> [!DEEPER] Going deeper
> A cast from `double` to `byte`, `short` or `char` happens in two steps: first to `int` with the floating-point rules, then to the small type by keeping the low bits. So `(byte) 300.7` becomes 300 and then 44, since $300 - 256 = 44$, and does not stop at 127. A cast to `char` reads the bits as unsigned: `(char) -1` is the code unit 65,535. The integer narrowing rule is the one C uses for unsigned targets; for signed targets C leaves the result to the implementation, while Java defines it.

<Quiz id="q3" />

## Promotion in expressions {#promotion}

Java never does arithmetic on `byte`, `short` or `char`. Before a binary operator such as `+`, `*` or `<` runs, both operands are converted to a common type by **binary numeric promotion**:

1. If either operand is a `double`, the other becomes a `double`.
2. Otherwise, if either is a `float`, the other becomes a `float`.
3. Otherwise, if either is a `long`, the other becomes a `long`.
4. Otherwise both become `int`.

The result has that common type. So adding two `byte` values gives an `int`, and assigning the result back to a `byte` is a narrowing conversion that needs a cast:

$$
\underbrace{b}_{\texttt{byte}} + \underbrace{1}_{\texttt{int}} \;\longrightarrow\; \underbrace{b + 1}_{\texttt{int}}
$$

That is why `byte b = 10; b = b + 1;` does not compile. The first line is allowed because 10 is a constant that fits in a `byte`: Java narrows a constant `int` expression to `byte`, `short` or `char` on assignment when its value fits. The second line has a variable in it, and javac reports "incompatible types: possible lossy conversion from int to byte". The program below collects three such errors; why `b += 1` does compile is part of [compound assignment](/java-operators-and-expressions#compound-assignment) in the next chapter.

<details><summary>Full program: Promotion.java and javac's errors</summary>

```java title="Promotion.java"
public class Promotion {
    public static void main(String[] args) {
        byte b = 10;                     // a constant that fits: allowed
        b = b + 1;                       // b + 1 is an int
        float price = 9.99;              // 9.99 is a double literal
        short s = 'A';                   // a char constant that fits: allowed
        char c = s;                      // short to char needs a cast
        System.out.println(b + price + c);
    }
}
```

```console output-of="promotion_errors"
$ javac Promotion.java
Promotion.java:4: error: incompatible types: possible lossy conversion from int to byte
        b = b + 1;                       // b + 1 is an int
              ^
Promotion.java:5: error: incompatible types: possible lossy conversion from double to float
        float price = 9.99;              // 9.99 is a double literal
                      ^
Promotion.java:7: error: incompatible types: possible lossy conversion from short to char
        char c = s;                      // short to char needs a cast
                 ^
3 errors
```

</details>

C has the same first step, the integer promotions that turn `char` and `short` into `int`, followed by the usual arithmetic conversions ([type promotion in C](/type-promotion-in-c)). The difference is the assignment back: C narrows `int` to `char` silently, and Java insists on a cast.

Promotion happens per operator, before the result is stored, and this causes the most common overflow bug in both languages. In the last line of `Conversions.java`, `perDay * perDay` multiplies two `int` values, so the product is computed in 32 bits and wraps to −727,379,968 before it is widened for the assignment to `long`. Casting one operand first, `(long) perDay * perDay`, makes the promotion pick `long` and gives the expected $10^{12}$. In Java the wrap-around is defined, where in C a signed overflow is undefined behaviour, but in both languages the result is wrong. Overflow and `Math.multiplyExact`, which detects it, are covered in [operators and expressions](/java-operators-and-expressions#overflow).

> [!DEEPER] Going deeper
> The constant rule needs a compile-time constant. With `final int ten = 10;` the line `byte b = ten;` compiles, because `ten` is a constant variable; drop the `final` and it fails. The unary operators `+`, `-` and `~` also promote: `-b` and `~b` for a `byte b` are `int` values, while `b++` keeps the type `byte`. An array index of type `char` is promoted to `int` as well. The ternary operator has promotion rules of its own, also in [operators and expressions](/java-operators-and-expressions#ternary).

<Quiz id="q4" />

## final, scope and definite assignment {#scope}

### Constants with final {#final}

A variable declared `final` can be assigned only once. For a local variable that is the main meaning of `final`: after `final double TAX_RATE = 0.18;`, the line `TAX_RATE = 0.20;` is a compile-time error. A `final` local with a constant initializer, such as `final int ten = 10;`, is also a constant variable, which the compiler treats like the literal itself, as the [promotion](#promotion) section shows. A constant shared by a whole class is a `static final` field, named in upper case with underscores, as in `static final int MAX_LOANS = 3;` (fields and `static` come with [classes and objects](/introduction-to-classes-objects-in-java#static)).

A `final` variable may also be declared without a value and assigned later, exactly once on every path, which is handy when the value depends on a condition. Java reserves `const` and `goto` as keywords and uses neither, so `final` is the only way to say "constant".

On a reference variable, `final` fixes the reference and leaves the object alone. After `final int[] limits = {3, 5};` you may still write `limits[0] = 4;`, but you may not make `limits` refer to another array. In C terms, a `final` reference behaves like `int *const p`, and Java has nothing like `const int *p`, which would protect the data itself.

### Block scope and lifetime {#block-scope}

Scope works as in C. A local variable is visible from its declaration to the closing brace of its block, and the variable of a `for` loop is visible only inside the loop. There are no global variables; `static` fields take that role.

Java adds one restriction: a local variable may not be redeclared in a nested block while the outer one is in scope. C allows an inner `int total` to hide an outer `total`; Java rejects it as "variable total is already defined", which removes a classic source of confusion.

Lifetime separates two things that C programmers tend to merge. A local variable lives while its block runs. An object created with `new` lives as long as some reference can reach it, independently of the scope of the variable that first referred to it. A method may therefore create an array and return it, which in C would be the bug of returning the address of a local array.

### Definite assignment {#definite-assignment}

In C, reading an uninitialized local `int` gives an indeterminate value. In Java the compiler proves, before the program runs, that every local variable is assigned on every path to each place where it is read. If it cannot prove that, the program does not compile. This rule is called **definite assignment**.

The proof follows the structure of the code and ignores values. In `Unassigned.java` below, `score` is 72, so the `if` always runs, yet javac reports "variable grade might not have been initialized" because the `if` has no `else`. Adding an `else` that assigns `grade`, or initializing it in its declaration, fixes the program. The same analysis checks that a blank `final` is assigned at most once.

<details><summary>Full programs: ScopeRules.java, Unassigned.java and javac's errors</summary>

```java title="ScopeRules.java"
public class ScopeRules {
    public static void main(String[] args) {
        final double TAX_RATE = 0.18;
        TAX_RATE = 0.20;                 // a final local is assigned once
        int total = 0;
        {
            int total = 5;               // C allows this; Java does not
        }
    }
}
```

```java title="Unassigned.java"
public class Unassigned {
    public static void main(String[] args) {
        int score = 72;
        int grade;
        if (score >= 50) {
            grade = 1;
        }
        System.out.println(grade);       // not assigned on every path
        final int maxLoans;
        maxLoans = 3;
        maxLoans = 5;                    // a final is assigned only once
    }
}
```

```console output-of="scope_errors"
$ javac ScopeRules.java
ScopeRules.java:4: error: cannot assign a value to final variable TAX_RATE
        TAX_RATE = 0.20;                 // a final local is assigned once
        ^
ScopeRules.java:7: error: variable total is already defined in method main(String[])
            int total = 5;               // C allows this; Java does not
                ^
2 errors
$ javac Unassigned.java
Unassigned.java:8: error: variable grade might not have been initialized
        System.out.println(grade);       // not assigned on every path
                           ^
Unassigned.java:11: error: variable maxLoans might already have been assigned
        maxLoans = 5;                    // a final is assigned only once
        ^
2 errors
```

</details>

Fields and array elements are different: they always start with the zero defaults from [the eight primitive types](#primitives), because the JVM clears the memory of every new object. Only locals need definite assignment.

Since Java 10 you can also declare a local with `var` and let the compiler take the type from the initializer, so `var count = 0;` declares an `int`. This series keeps explicit types until [var and type inference](/var-type-inference).

<Quiz id="q5" />

## Arrays are objects {#arrays}

A C array is a block of memory, and its name decays to a pointer that does not know the length. A Java array is an object. You create it with `new`, it lives on the heap, it carries its length in the field `length`, and every element starts with its default value. The variable only holds a reference to it.

```java title="Shelves.java"
import java.util.Arrays;

public class Shelves {
    public static void main(String[] args) {
        System.setErr(System.out);            // show the crash report as output
        int[] fines = new int[3];             // every element starts at 0
        int[] alias = fines;                  // copies the reference only
        alias[1] = 20;
        int[] copy = fines.clone();           // a second array object
        copy[2] = 50;
        System.out.println(Arrays.toString(fines) + " " + Arrays.toString(copy));
        System.out.println((fines == alias) + " " + (fines == copy));
        int[][] shelves = new int[3][];       // three rows, none created yet
        shelves[0] = new int[] {101, 102};
        shelves[1] = new int[] {103};
        shelves[2] = new int[0];
        System.out.println(Arrays.deepToString(shelves));
        System.out.println(fines.length + " " + shelves[0].length + " " + shelves[2].length);
        fines[3] = 70;                        // one past the end
        System.out.println("not reached");
    }
}
```

```text output-of="Shelves.java"
[0, 20, 0] [0, 20, 50]
true false
[[101, 102], [103], []]
3 2 0
Exception in thread "main" java.lang.ArrayIndexOutOfBoundsException: Index 3 out of bounds for length 3
	at Shelves.main(Shelves.java:19)
```

Four lessons are in this output.

- `int[] alias = fines;` copies a reference, so both names lead to one array and the change through `alias` shows in `fines`. To get a second array you ask for one, with `clone()` or `Arrays.copyOf`.
- `==` on arrays compares references, so it says whether two names lead to the same array. To compare contents, use `Arrays.equals`.
- A two-dimensional array is an array of references to row arrays, and the rows may have different lengths. Such an array is called **jagged**. `new int[3][]` creates only the outer array; `new int[2][3]` would create the outer array and two rows of three, three objects in all. In C, `int m[2][3]` is one block of six `int` values.
- Writing to `fines[3]` stops the program with an `ArrayIndexOutOfBoundsException` that names the index and the length. The same mistake in C writes into whatever memory follows the array.

`Arrays.toString` and `Arrays.deepToString` come from the class `java.util.Arrays`, which also sorts, fills and searches arrays. Both `int[] a` and the C-style `int a[]` are legal declarations; the first keeps the whole type in one place and is the usual style.

## References are not pointers {#references}

A variable of a class type or an array type holds a **reference**: a value that leads to an object, or the special value `null`, which leads nowhere. A reference does the job of a C pointer, and the JVM may well implement it as an address, but the language allows only a few operations on it:

- assign it, pass it to a method and return it,
- compare two references with `==` and `!=`,
- follow it with `.` to reach a field or method, or with `[]` to reach an array element,
- cast it and test it with `instanceof`.

There is no `&` to take the address of a variable, no `*` to dereference an arbitrary address, no arithmetic such as `p + 1` and no conversion between a reference and an integer. C's `int *p = &count;` has no Java counterpart at all: no reference can lead to a local `int`. When two parts of a program must share a changing number, the number lives in an object or an array and both hold a reference to that.

![Left, a box for the frame of main holding the variables fines, alias, copy, shelves and missing. Right, the heap. Arrows from fines and alias both reach one array [0, 20, 0]; copy reaches a separate array [0, 20, 50]. shelves reaches an array of three slots whose arrows lead to [101, 102], [103] and an empty array. An extra variable missing, not in the program, holds null and has no arrow.](figures/references.svg)

*Figure 3. The variables of Shelves.java just before the crash, plus one extra variable, missing, that holds null. Two names lead to one array; each row of shelves is a separate object.*

Following `null` throws a `NullPointerException` instead of reading address 0. Since Java 15 the message names the expression that was `null` (Java 14 added the feature behind a JVM option), as the [boxing section](#integer-cache) shows. Like the array bounds check, this turns a silent memory error into a report that names the place.

Methods receive copies of their arguments. For a reference, the copy is the reference, so a method can change the object you pass but cannot make your variable refer to another object. Java is therefore pass-by-value for every type, which [control flow and methods](/java-control-flow-and-methods#pass-by-value) works through with the classic swap that fails.

<Quiz id="q6" />

## Garbage collection {#gc}

C pairs every `malloc` with a `free`, and the two classic failures are freeing too early, which leaves dangling pointers, and never freeing, which leaks ([dynamic memory in C](/dynamic-memory-in-c)). Java has `new` and no `free`. The JVM's garbage collector reclaims an object once the program can no longer reach it.

**Reachability.** The collector starts from the **roots**: the local variables and parameters of every method that is running in any thread, and the `static` fields of loaded classes. An object is reachable if a chain of references leads to it from some root. Everything else is garbage, and the collector reclaims its memory at a time of its own choosing.

![Left, a column of roots: the frame of main and a static field history. Arrows lead from main to a Loan object and on to a Book object. The static field history leads to a list holding three old loans that the program never reads again, marked "reachable, never used: a leak". At the bottom, two objects that refer to each other but have no arrow from a root are greyed out and marked "unreachable: collected".](figures/reachability.svg)

*Figure 4. What the collector keeps. Objects reachable from a root stay, even the old loans nobody reads again; the unreachable pair at the bottom is reclaimed.*

Three consequences follow.

- **No dangling references and no double free.** An object cannot be reclaimed while any reference to it exists, so no reference can ever lead to freed memory.
- **Cycles are collected.** Two objects that refer to each other but are unreachable from every root are garbage, because the collector traces from the roots instead of counting references.
- **Leaks still happen.** The collector cannot know that you will never use an object again; it only knows whether you could. A `static` list that records every loan ever processed keeps every one of them reachable forever. Caches without a size limit and listeners that are never removed are the other usual causes. A leaking program grows until the JVM throws `OutOfMemoryError` ([memory leaks can leave you broke](/memory-leaks-can-leave-you-broke) describes the same failure in C).

The collector manages memory only. A file, a socket or a database connection holds an operating-system resource that must be closed explicitly, and Java's tool for that is try-with-resources, taught in [exception handling](/java-exception-handling). You also cannot say when an object is reclaimed: `System.gc()` is only a hint, and a program must not depend on it.

> [!DEEPER] Going deeper
> Reachability is about future use: once a running method will never read a local again, the JVM may reclaim its object before the method returns. Most of HotSpot's collectors are generational, because most objects die young: new objects go into a young generation that is collected often and cheaply, and survivors move to an old generation. G1 has been the default collector on server-class machines since Java 9 (with one CPU or little memory the JVM picks the Serial collector), and ZGC and Shenandoah keep pauses short for large heaps. The method `finalize()`, Java's early attempt at destructors, was deprecated for removal in Java 18; `java.lang.ref.Cleaner` and try-with-resources replace it. [Inside the JVM](/inside-the-jvm-memory-class-loading-and-gc#data-areas) covers the memory areas, [the collectors](/inside-the-jvm-memory-class-loading-and-gc#collectors) and [weak and soft references](/inside-the-jvm-memory-class-loading-and-gc#references).

<Quiz id="q7" />

## Wrapper classes and autoboxing {#boxing}

Primitive values are not objects, but much of the Java library works only with objects. A list from the collections framework holds references, so it cannot hold an `int` directly. For this, each primitive type has a **wrapper class** whose objects hold one value: `Byte`, `Short`, `Integer`, `Long`, `Float`, `Double`, `Character` and `Boolean`. The wrappers also carry useful static members, such as `Integer.MAX_VALUE`, `Integer.parseInt("42")` and `Character.isDigit(c)`.

Since Java 5 the compiler converts between the two forms for you. **Autoboxing** turns `Integer count = 5;` into `Integer count = Integer.valueOf(5);`, and **unboxing** turns `int n = count;` into `int n = count.intValue();`. This is what lets you write `List<Integer>` and add plain numbers to it ([collections in Java](/collections-in-java) teaches the lists, sets and maps themselves).

Boxing hides three traps.

- **Unboxing `null` throws.** A wrapper variable can hold `null`, and unboxing it calls `intValue()` on nothing, which throws a `NullPointerException`. The usual source is a map lookup that finds no entry.
- **`equals` checks the type.** `Long big = 127L;` is not equal to the `Integer` 127, so `big.equals(127)` is `false` although both hold 127.
- **A cast does not convert objects.** `Number` is the library class that all the numeric wrappers extend, so a `Number` variable can hold any of them. `Number amount = 10.0;` boxes a `Double`, and `(Integer) amount` throws `ClassCastException` at run time. The cast only checks the object's class; to convert the value, call `amount.intValue()`. Casts on references are taught with [inheritance](/introduction-to-inheritance-in-java-including-interfaces-and-abstract-classes).

<details><summary>Full program: CastNumber.java</summary>

```java title="CastNumber.java"
public class CastNumber {
    public static void main(String[] args) {
        System.setErr(System.out);            // show the crash report as output
        Number amount = 10.0;                 // autoboxed to a Double
        System.out.println(amount.intValue());
        Integer whole = (Integer) amount;     // a cast does not convert objects
        System.out.println(whole);
    }
}
```

```text output-of="CastNumber.java"
10
Exception in thread "main" java.lang.ClassCastException: class java.lang.Double cannot be cast to class java.lang.Integer (java.lang.Double and java.lang.Integer are in module java.base of loader 'bootstrap')
	at CastNumber.main(CastNumber.java:6)
```

</details>

Boxing also costs time and memory: each boxed value may be a separate object on the heap. Keep counters and sums in primitive variables and box only where an object is required.

## The Integer cache and == {#integer-cache}

The best-known boxing trap is a question about `==`. `Integer.valueOf` keeps a cache of `Integer` objects for the values −128 to 127 and returns the cached object for those values. Outside that range the language promises nothing, and a JVM with default settings creates a new object each time. Since `==` on references asks whether two references lead to the same object, it gives different answers for 127 and 128.

```java title="BoxingTrap.java"
import java.util.Map;

public class BoxingTrap {
    public static void main(String[] args) {
        System.setErr(System.out);            // show the crash report as output
        Integer a = 127, b = 127;
        Integer c = 128, d = 128;
        System.out.println((a == b) + " " + (c == d));
        System.out.println(c.equals(d) + " " + (c == 128));
        Long big = 127L;
        System.out.println(big.equals(127) + " " + big.equals(127L));
        Map<String, Integer> fines = Map.of("Asha", 20);
        int ashaFine = fines.get("Asha");     // unboxing: intValue()
        System.out.println(ashaFine);
        int raviFine = fines.get("Ravi");     // no entry, so get returns null
        System.out.println(raviFine);
    }
}
```

```text output-of="BoxingTrap.java"
true false
true true
false true
20
Exception in thread "main" java.lang.NullPointerException: Cannot invoke "java.lang.Integer.intValue()" because the return value of "java.util.Map.get(Object)" is null
	at BoxingTrap.main(BoxingTrap.java:15)
```

![Left, the Integer cache drawn as a row of shared objects from −128 to 127; the variables a and b both point to the cached object 127. Right, outside the cache, c points to one Integer object holding 128 and d to a second Integer object holding 128, so a == b is true and c == d is false.](figures/integer-cache.svg)

*Figure 5. Why 127 == 127 and 128 != 128 for Integer. Inside the cache both boxes are one object; outside it, each boxing creates a new object.*

The first line is the trap. The second shows the two safe ways to compare: `equals` compares values, and comparing with a primitive, as in `c == 128`, unboxes `c` and compares numbers. The third line is the `equals` type check from the previous section, and the last two show the map lookup that unboxes `null`. The `Map.of` call builds a small fixed map from a name to a fine.

The rule to remember is short: compare wrapper objects with `equals`, or unbox them first, and never with `==`. A program that compares boxed values with `==` can pass every test that uses small numbers and fail in production on the first value above 127. The puzzle chapter [Java gotchas](/java-gotchas#boxing-puzzles) comes back to the cache and to unboxing `null`.

> [!DEEPER] Going deeper
> The language requires the cache only for −128 to 127; a JVM may cache more, and HotSpot raises the upper limit with the option `-XX:AutoBoxCacheMax`. `Byte`, `Short` and `Long` cache the same range, `Character` caches the codes 0 to 127, and `Boolean.valueOf` returns one of two shared objects; `Float` and `Double` have no cache. The constructors such as `new Integer(5)`, which always made a new object, were deprecated in Java 9 and marked for removal in Java 16. Use `Integer.valueOf` or let autoboxing call it.

<Quiz id="q8" />

## A last problem: four conversions {#last-problem}

**Problem.** Without running anything, give the value of each expression: (a) `(short) 40000`, (b) `(int) -2.5e10`, (c) `'0' + 5` and `(char) ('0' + 5)`, (d) `(long) (float) 16_777_219`.

> [!SOLUTION] Show solution
>
> 1. (a) A `short` keeps the low 16 bits. 40,000 is above 32,767, so the bits read as a negative number:
>
>    $$
>    40000 - 65536 = -25536.
>    $$
>
> 2. (b) A `double` below the `int` range stops at the lower limit, $-2^{31} = -2{,}147{,}483{,}648$.
>
> 3. (c) `'0'` has the code 48, so `'0' + 5` is the `int` 53, and the cast turns 53 back into the character `5`.
>
> 4. (d) Between $2^{24}$ and $2^{25}$, floats are 2 apart, so 16,777,219 lies exactly halfway between 16,777,218 and 16,777,220. IEEE 754 rounds a tie to the neighbour whose last significand bit is 0, which is 16,777,220, and converting back to `long` keeps that value.

The next chapter, [operators and expressions](/java-operators-and-expressions), builds on promotion: integer division and `%` with negative numbers, compound assignment and its hidden cast, shifts, and the evaluation order that Java guarantees and C does not.
