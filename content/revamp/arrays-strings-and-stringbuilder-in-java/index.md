---
title: "Arrays, Strings, Text Blocks, StringBuilder and Regex"
slug: "arrays-strings-and-stringbuilder-in-java"
date: "2024-12-18T08:09:14.517Z"
updated: "2026-12-14"
description: "How Java stores sequences of values and text: fixed-length arrays and the Arrays class, immutable strings and the string pool, equals and compareTo, StringBuilder and StringBuffer, text blocks, regular expressions and code points, with the interview questions each one attracts."
tags: [java, arrays, strings, stringbuilder, string-pool, text-blocks, regex, unicode]
series: "Java"
series_order: 14
teaches: [java-arrays, arrays-utility-class, string-immutability, string-pool-intern, stringbuilder, stringbuffer, string-equality, regex-basics, matches-replaceall-split, text-blocks]
mentions: [arrays-and-jagged-arrays, references-not-pointers, garbage-collection-intro, identity-vs-equality, string-concatenation-operator, printf-formatting, char-is-utf16-code-unit, chars-and-codepoints, deque-arraydeque, two-pointers, merge-sorted-arrays]
prerequisites: [basics-of-java-for-c-programmers, java-operators-and-expressions, java-control-flow-and-methods, java-object-methods, java-exception-handling]
merged_from: [arrays-strings-and-stringbuilder-in-java]
---

Most programs keep lists of values and work with text. Java gives you two built-in tools for this: the **array**, which holds a fixed number of values of one type, and the class **`String`**, which holds text that never changes. Around them sit the helpers this chapter covers: the class `java.util.Arrays` for sorting, searching and copying arrays, `StringBuilder` for building text piece by piece, text blocks for text that spans several lines, and regular expressions for finding patterns in text. Along the way come the interview questions these classes attract: why strings are immutable, when `==` on two strings gives `true`, and why `+=` in a loop is slow.

The [primitives chapter](/basics-of-java-for-c-programmers#arrays) showed that a Java array is an object with a `length` field, that its elements start at their default values, and that an index outside the array throws `ArrayIndexOutOfBoundsException`. This chapter builds on that. Readers who know C can compare with [strings in C](/strings-in-c-are-special), where a string is a `char` array that ends at the first `'\0'`; a Java string is an object that knows its own length.

## Arrays have a fixed length {#arrays}

An array is created with its length, and the length never changes. There are three ways to write one:

- `new int[5]` creates five elements, all set to the default value of the type: 0 for numbers, `false` for `boolean`, `'\u0000'` for `char` and `null` for references.
- `int[] fines = {40, 10, 30};` lists the elements. This short form is allowed only in a declaration.
- `new int[] {40, 10, 30}` does the same anywhere, for example as a method argument.

The default `null` catches beginners. `new String[3]` creates an array of three references and no strings at all, so `names[0].length()` throws a `NullPointerException`. The size is also spelled three different ways in Java, and interviewers like to ask about it: an array has the field `length`, a string has the method `length()`, and a collection has the method `size()`.

Because the length is fixed, an array cannot grow or shrink. A program that wants to insert and remove elements keeps a count of the slots in use, shifts elements to open or close a gap, and creates a longer array when the old one is full. The program below does this for a shelf of catalog numbers.

```java title="Shelf.java"
import java.util.Arrays;

public class Shelf {
    private static int[] books = new int[4];   // room for 4 catalog numbers
    private static int count = 0;               // how many slots are in use

    static void insert(int pos, int catalog) {
        if (count == books.length) {
            books = Arrays.copyOf(books, books.length * 2);   // a new, longer array
        }
        System.arraycopy(books, pos, books, pos + 1, count - pos);   // shift right
        books[pos] = catalog;
        count++;
    }

    static void remove(int pos) {
        System.arraycopy(books, pos + 1, books, pos, count - pos - 1);   // shift left
        count--;
        books[count] = 0;                       // clear the slot that was freed
    }

    public static void main(String[] args) {
        for (int catalog : new int[] {101, 102, 104, 105}) insert(count, catalog);
        insert(2, 103);                         // the shelf is full: it grows first
        System.out.println(Arrays.toString(books) + " count " + count);
        remove(0);
        System.out.println(Arrays.toString(Arrays.copyOf(books, count)) + " length " + books.length);
    }
}
```

```text output-of="Shelf"
[101, 102, 103, 104, 105, 0, 0, 0] count 5
[102, 103, 104, 105] length 8
```

Two library methods do the work. `System.arraycopy` takes a source array and a start position, a destination array and a start position, and a number of elements, and copies that range. It gives the right result even when the source and destination ranges overlap in the same array, as if it copied through a temporary array first. That is what lets `insert` shift elements one place to the right. `Arrays.copyOf(original, newLength)` returns a new array of the given length with the old elements copied in; a longer array is padded with default values and a shorter one is cut off. Figure 1 follows the insertion of 103.

![Four rows of array cells with indices 0 to 7. Row one: the full array of length 4 holding 101, 102, 104, 105. Row two: after Arrays.copyOf to length 8, the same four numbers followed by four zeros. Row three: after System.arraycopy shifts the elements at indices 2 and 3 one place right, the cells read 101, 102, 104, 104, 105 and three zeros, with the shifted cells highlighted. Row four: after storing 103 at index 2, the cells read 101, 102, 103, 104, 105 and three zeros, and count is 5.](figures/shelf.svg)

*Figure 1. Inserting into a full array: grow, shift, store. The variable books now refers to the new array; the old one becomes garbage.*

The variable `books` ends up referring to a different array object; nothing has changed the length of the first one. The slots past `count` hold leftovers, which is why `remove` clears the slot it frees. In an array of object references, clearing the slot also lets the garbage collector reclaim the object that was there. Shifting costs one copy per element moved, so inserting at the front of a shelf of $n$ books moves all $n$. Growing by doubling keeps the cost of the copies in `copyOf` small on average, a point that comes back with [StringBuilder](#stringbuilder). This bookkeeping is exactly what `ArrayList` does inside, and the [collections chapter](/collections-in-java#lists) uses it in place of hand-written shelves.

## The Arrays class {#arrays-class}

`java.util.Arrays` holds static methods for the jobs that come up with every array. The program at the end of this section runs each of them on the fines `{40, 10, 30, 10, 20}`.

- **`Arrays.toString(a)`** gives `[10, 10, 20, 30, 40]`. Printing the array itself prints its type code and hash code, such as `[I@` followed by hex digits, because arrays do not override `toString`. For arrays of arrays use `Arrays.deepToString`.
- **`Arrays.sort(a)`** sorts in place in ascending order. Arrays of primitives are sorted with a dual-pivot quicksort; arrays of objects with a merge sort called TimSort, which is **stable**, so equal elements keep their order. The objects must be `Comparable`, or you pass a `Comparator` (both explained in the [collections chapter](/collections-in-java#comparing)).
- **`Arrays.binarySearch(a, key)`** needs a sorted array; on an unsorted one the result is meaningless. If the key is present it returns its index, here 3 for the value 30. If not, it returns $-(\text{insertion point}) - 1$, where the insertion point is the index the key would take. The value 25 belongs at index 3, so the call returns $-3 - 1 = -4$. The extra $-1$ keeps every "not found" result negative, even for a key that belongs at index 0. With duplicates there is no promise about which of the equal elements is found.
- **`Arrays.copyOf(a, n)`** and **`Arrays.copyOfRange(a, from, to)`** return new arrays; `to` is exclusive, like the end index of `substring`.
- **`Arrays.fill(a, value)`** sets every element.
- **`Arrays.equals(a, b)`** compares two arrays element by element. On two-dimensional arrays it compares the rows with their own `equals`, which for arrays means identity, so two equal grids built separately are not `equals`; **`Arrays.deepEquals`** compares the rows' contents.
- **`Arrays.asList(a)`** returns a `List` view backed by the array. `set` writes through to the array, but `add` and `remove` throw `UnsupportedOperationException`, because the array underneath cannot change its length. `List.of(...)` is stricter: its lists refuse `set` too.

A two-dimensional array is an array of references to rows, which may differ in length (a **jagged** array), as the [primitives chapter](/basics-of-java-for-c-programmers#arrays) drew it. Its `clone()` copies only the outer array, so the copy and the original share the rows, and writing `copy[0][0] = 99` changes the original as well. A deep copy clones each row; the [Object chapter](/java-object-methods#copying) discusses shallow and deep copies in general.

`Arrays.parallelSort` sorts large arrays with several threads of the common fork/join pool. Below a threshold it sorts on the calling thread: in current JDKs, up to 4096 elements for `int`, `long`, `float` and `double` arrays and up to 8192 for object arrays, and `byte`, `char` and `short` arrays are always sorted on the calling thread. A call on five elements is therefore an ordinary sort, and the parallel version pays off only for large arrays on a machine with several cores.

<details><summary>Full program</summary>

```java title="ArraysTour.java"
import java.util.Arrays;
import java.util.List;

public class ArraysTour {
    public static void main(String[] args) {
        int[] fines = {40, 10, 30, 10, 20};
        Arrays.sort(fines);
        System.out.println(Arrays.toString(fines));
        System.out.println(Arrays.binarySearch(fines, 30) + " " + Arrays.binarySearch(fines, 25));
        int[] firstThree = Arrays.copyOfRange(fines, 0, 3);
        int[] padded = Arrays.copyOf(fines, 7);
        System.out.println(Arrays.toString(firstThree) + " " + Arrays.toString(padded));
        char[] rule = new char[5];
        Arrays.fill(rule, '-');
        System.out.println(new String(rule));

        int[][] first = {{1, 2}, {3}};
        int[][] second = {{1, 2}, {3}};
        System.out.println(Arrays.equals(first, second) + " " + Arrays.deepEquals(first, second));
        int[][] copy = first.clone();           // copies the outer array only
        copy[0][0] = 99;
        System.out.println(Arrays.deepToString(first));

        String[] titles = {"Dune", "Emma", "Ulysses"};
        List<String> view = Arrays.asList(titles);
        view.set(0, "Beloved");                 // writes through to the array
        System.out.println(titles[0] + " " + view.size());
        try {
            view.add("Ivanhoe");
        } catch (UnsupportedOperationException e) {
            System.out.println("add: UnsupportedOperationException");
        }
        List<String> fixed = List.of("Dune", "Emma");
        try {
            fixed.set(0, "Beloved");
        } catch (UnsupportedOperationException e) {
            System.out.println("set on List.of: UnsupportedOperationException");
        }
    }
}
```

```text output-of="ArraysTour"
[10, 10, 20, 30, 40]
3 -4
[10, 10, 20] [10, 10, 20, 30, 40, 0, 0]
-----
false true
[[99, 2], [3]]
Beloved 3
add: UnsupportedOperationException
set on List.of: UnsupportedOperationException
```

</details>

> [!DEEPER] Going deeper
>
> `Arrays.asList(new int[] {1, 2, 3})` does not give a list of three numbers. A generic `List` cannot hold `int`, so the whole array becomes the single element and the result is a `List<int[]>` of size 1. Write `Arrays.asList(1, 2, 3)` or `List.of(1, 2, 3)`, which box each value.
>
> Arrays are **covariant**: a `String[]` is also an `Object[]`. The compiler therefore accepts `Object[] items = new String[2];` followed by `items[0] = 42;`, and the JVM checks each store at run time and throws `ArrayStoreException`. Generic lists are not covariant, which the [generics chapter](/generics-in-java) explains.

<Quiz id="q1" />

## Strings are immutable {#immutability}

A `String` object holds a sequence of characters, and no method can change them. Methods that seem to modify a string, such as `toUpperCase`, `replace`, `concat`, `substring` and `strip`, return the result as a string and leave the original alone. When nothing needs to change, several of them return the original object itself (for example `"ABC".toUpperCase()` and `s.substring(0)`), so `==` on their results tells you nothing about their text. The classic bug is to call one and drop the result. After `String title = "The Hobbit";`, the statement `title.toUpperCase();` alone computes `"THE HOBBIT"` and throws it away, so `title` still prints as `The Hobbit`. The fix is to assign the result, `title = title.toUpperCase();`, which the [methods section](#methods) runs. That assignment changes the variable. It makes `title` refer to a new object, and the old string stays exactly as it was, garbage once nothing refers to it. A `final String` variable could not be reassigned, which is a different property: `final` fixes the reference, and immutability fixes the object.

The designers of Java made strings immutable for four reasons.

- **Sharing.** Any number of variables, objects and threads can refer to one string without copying it, since nobody can change it under them. The string pool in the next section depends on this.
- **Hashing.** A string computes its hash code on the first call to `hashCode()` and keeps it. Strings are the most common keys in hash maps, and a key whose contents could change after insertion would be lost in its table, as the [Object chapter](/java-object-methods#mutable-keys) shows.
- **Security.** Strings name files, hosts, and the classes a class loader loads. Code that checks a name before using it can rely on the name staying the same between the check and the use.
- **Thread safety.** An object that never changes needs no locks.

Passwords are the case where immutability hurts. A password in a `String` cannot be wiped: it stays in memory until the garbage collector happens to reuse that space, and a heap dump can reveal it. A `char[]` can be overwritten with `Arrays.fill(password, '\0')` as soon as it has been checked, which is why `Console.readPassword` returns a `char[]`.

> [!DEEPER] Going deeper
>
> Since Java 9 (compact strings), a `String` stores its text in a `byte[]` with a flag for the encoding: one byte per character when every character fits in Latin-1, and two bytes per `char` otherwise. The cached hash code sits in a field of the object. Since Java 7 the pooled strings live in the ordinary heap instead of the permanent generation, so a program that interns many strings no longer runs out of permanent-generation space, and pooled strings that nothing refers to any more are garbage collected like other objects. The [immutability chapter](/immutability-in-java) shows how to design your own immutable classes on the same pattern.

## The string pool and == {#pool}

Because strings cannot change, the JVM keeps one shared copy of each string literal in the **string pool**. Every occurrence of the literal `"lib"`, in any class, evaluates to the same object. The same holds for **compile-time constant expressions**, such as `"li" + "b"` or a `final` variable initialized with a constant: the compiler joins them into one literal. `new String("lib")` always creates a new object. The method `intern()` returns the pooled string equal to the one it is called on. If the pool already holds such a string, `intern()` returns it and the object it was called on stays outside the pool; if not, that object is added to the pool and returned.

```java title="Pool.java"
public class Pool {
    public static void main(String[] args) {
        String a = "lib";
        String b = "lib";
        String c = new String("lib");
        String d = c.intern();
        System.out.println((a == b) + " " + (a == c) + " " + (a == d) + " " + (c == d));
        System.out.println(a.equals(c) + " " + "LIB".equalsIgnoreCase(c));

        String li = "li";
        final String constLi = "li";
        String built = li + "b";                // computed at run time
        String folded = constLi + "b";          // a compile-time constant
        System.out.println((a == built) + " " + (a == folded) + " " + (a == "li" + "b"));
        System.out.println(a == built.intern());
    }
}
```

```text output-of="Pool"
true false true false
true true
false true true
true
```

![Left, the variables a, b, d, c and built. Right, the heap with a region labelled string pool. Inside the pool is one String object "lib"; outside it are two more String objects "lib", one made by new String("lib") and one built at run time by li + "b". Arrows from a, b and d lead to the pooled object, the arrow from c leads to the object made by new, and the arrow from built leads to the run-time object.](figures/pool.svg)

*Figure 2. Three String objects with the same text. Only the pooled one is reached through a, b and d.*

The first line shows identity, which is what `==` compares on references. `a` and `b` are the same pooled object. `c` is a separate object with the same text, and `c.intern()` returns the pooled one, so `d` is `a`. The second line compares contents: `a.equals(c)` is true because the text is the same, and `equalsIgnoreCase` ignores case. In the third line, `li + "b"` is computed when the program runs, because `li` is an ordinary variable, and so it creates a new string. `constLi` is a `final` variable initialized with a constant, so `constLi + "b"` is a constant, folded into the literal `"lib"` by the compiler, and so is `"li" + "b"`. The last line interns the run-time string and gets the pooled one back.

A favourite interview question asks how many objects `new String("lib")` creates. The answer is one or two. The literal `"lib"` is a pooled `String` that exists once, created the first time the literal is used unless an equal literal was pooled before; `new` then always creates one more `String` object. The new object shares the literal's internal array, so the text itself is not copied.

The practical rule is short. Compare the text of strings with `equals`. `==` answers whether two references lead to the same object, and with strings that is almost never the question. Code that compares with `==` often passes its tests, because test data are literals, and then fails on strings read from a file or a keyboard. The puzzle chapter [Java gotchas](/java-gotchas#string-puzzles) returns to this trap.

<Quiz id="q2" />

## Comparing strings {#comparing}

`a.equals(b)` is true when both strings have the same length and the same characters in the same order. `equalsIgnoreCase` ignores the difference between upper and lower case. Calling either method on a `null` reference throws a `NullPointerException`, so when one side may be `null`, put the literal first, as in `"Dune".equals(title)`, or use `Objects.equals(a, b)`, which accepts `null` on either side. A `switch` on a string also compares with `equals`.

`a.compareTo(b)` orders two strings the way a dictionary does, using the numeric values of their `char`s. It returns a negative number when `a` comes first, zero when they are equal and a positive number when `a` comes later. The exact value is defined too. At the first index where the strings differ it is the difference of the two characters; if one string is a prefix of the other, it is the difference of the lengths.

- `"Java".compareTo("java")` is $74 - 106 = -32$, the codes of `J` and `j`.
- `"app".compareTo("apple")` is $3 - 5 = -2$, since `"app"` is a prefix of `"apple"`.
- `"pear".compareTo("peach")` is $114 - 99 = 15$, the codes of `r` and `c`.

Upper-case letters have smaller codes than lower-case ones, so `"Zebra"` sorts before `"apple"`. `compareToIgnoreCase` ignores case; sorting words the way a given language expects needs `java.text.Collator`. Code that uses `compareTo` should test only the sign, `< 0` or `> 0`, because the general contract of `Comparable` promises nothing more.

<Quiz id="q3" />

## Everyday String methods {#methods}

Indices in a string start at 0, and an end index is exclusive, so `s.substring(b, e)` has length `e - b`. With `String title = "The Hobbit";` the common methods give:

| Call | Result |
|---|---|
| `title.length()` | 10 |
| `title.charAt(4)` | `'H'` |
| `title.indexOf('b')` | 6 |
| `title.lastIndexOf('b')` | 7 |
| `title.indexOf('z')` | -1, meaning not found |
| `title.substring(4)` | `"Hobbit"` |
| `title.substring(0, 3)` | `"The"` |
| `title.contains("obb")` | `true` |
| `"banana".replace('a', 'o')` | `"bonono"` |
| `"a.b.c".replace(".", "-")` | `"a-b-c"` |
| `"a.b.c".replaceAll(".", "-")` | `"-----"` |
| `"ab".repeat(3)` | `"ababab"` |
| `String.join("-", "2025", "09", "16")` | `"2025-09-16"` |

The two `replace` lines differ in an important way. `replace` treats its arguments as plain text and replaces every occurrence. `replaceAll` treats its first argument as a [regular expression](#regex), and in a regular expression `.` matches any character, so every character is replaced.

Java 11 added four methods for whitespace and repetition. `strip()` removes leading and trailing characters for which `Character.isWhitespace` is true, which include Unicode spaces such as the em space but not the no-break space U+00A0, while the older `trim()` removes only characters with codes up to 32 (the space and the ASCII control characters before it). On a string with an em space at each end, such as `"\u2003 Emma \u2003"` (an em space, a space, Emma, a space, an em space) of length 8, `trim()` removes nothing and `strip()` leaves the 4 letters of `Emma`. `isBlank()` is true for a string of only white space, where `isEmpty()` is true only for length 0. `repeat(n)` repeats the string, and `lines()` splits text at line breaks into a stream, a tool of [Streams everywhere](/streams-everywhere).

<details><summary>Full program</summary>

```java title="StringMethods.java"
public class StringMethods {
    public static void main(String[] args) {
        String title = "The Hobbit";
        System.out.println(title.length() + " " + title.charAt(4) + " "
                + title.indexOf('b') + " " + title.lastIndexOf('b') + " " + title.indexOf('z'));
        System.out.println(title.substring(4) + "|" + title.substring(0, 3) + "|" + title.contains("obb"));
        title.toUpperCase();                    // the result is thrown away
        System.out.println(title);
        title = title.toUpperCase();
        System.out.println(title);

        System.out.println("Java".compareTo("java") + " " + "app".compareTo("apple")
                + " " + "pear".compareTo("peach") + " " + "Java".compareToIgnoreCase("java"));

        String padded = "\u2003 Emma \u2003";   // em spaces at both ends
        System.out.println(padded.length() + " " + padded.trim().length() + " " + padded.strip().length());
        System.out.println("  ".isEmpty() + " " + "  ".isBlank() + " " + "ab".repeat(3));
        System.out.println("banana".replace('a', 'o') + " " + "a.b.c".replace(".", "-")
                + " " + "a.b.c".replaceAll(".", "-"));
        System.out.println(String.join("-", "2025", "09", "16"));
    }
}
```

```text output-of="StringMethods"
10 H 6 7 -1
Hobbit|The|true
The Hobbit
THE HOBBIT
-32 -2 15 0
8 8 4
false true ababab
bonono a-b-c -----
2025-09-16
```

</details>

### split and its edge cases {#split}

`split` cuts a string around matches of a regular expression and returns the pieces as an array. Three rules surprise people; the CSV-style row `"101,Dune,,Herbert,,"` shows the first.

1. **Trailing empty strings are removed.** `row.split(",")` gives `[101, Dune, , Herbert]`, 4 pieces: the empty field between the two commas in the middle is kept, and the two empty fields at the end are dropped. With a negative limit, `row.split(",", -1)`, all 6 fields are kept. A leading empty string is kept: `",a,b".split(",")` gives `[, a, b]`. So does whitespace at the start of `" a b".split("\\s+")`, which is why the input is usually stripped first.
2. **The delimiter is a regular expression.** `"a.b.c".split(".")` returns an empty array: `.` matches every character, so every piece is empty, and all of them are trailing. Escape the dot as `"\\."`, or quote the whole delimiter with `Pattern.quote`.
3. **An empty string gives one piece.** `"".split(",")` returns an array of length 1 holding the empty string.

<details><summary>Full program</summary>

```java title="Splits.java"
import java.util.Arrays;

public class Splits {
    public static void main(String[] args) {
        String row = "101,Dune,,Herbert,,";
        String[] fields = row.split(",");
        System.out.println(Arrays.toString(fields) + " " + fields.length);
        System.out.println(row.split(",", -1).length);
        System.out.println(Arrays.toString(",a,b".split(",")));
        System.out.println("a.b.c".split(".").length + " " + "a.b.c".split("\\.").length);
        System.out.println("".split(",").length);
        System.out.println(Arrays.toString("a  b\tc".split("\\s+")));
        System.out.println(Arrays.toString(" a b".split("\\s+")));
    }
}
```

```text output-of="Splits"
[101, Dune, , Herbert] 4
6
[, a, b]
0 3
1
[a, b, c]
[, a, b]
```

</details>

<Quiz id="q4" />

## StringBuilder {#stringbuilder}

Building a string with `+=` in a loop is slow, because every pass creates a new string and copies all the characters so far. Appending one character 1000 times writes $1 + 2 + \dots + 1000$ characters in total:

$$
\sum_{i=1}^{n} i = \frac{n(n+1)}{2} = \frac{1000 \cdot 1001}{2} = 500500.
$$

The work grows with the square of the length. A **`StringBuilder`** holds its characters in an internal array with room to spare, called its **capacity**, and `append` writes at the end of that array. When the array is full, the builder allocates a larger one, roughly twice the size, and copies the characters across, the same strategy as the shelf [at the start of the chapter](#arrays).

The main methods are `append` (with versions for every type), `insert(offset, x)`, `delete(start, end)`, `deleteCharAt(index)`, `replace(start, end, text)`, `reverse()`, `charAt`, `setCharAt`, `length`, `setLength` and `toString`. The methods that modify the builder return the builder itself, so calls can be chained, as in `sb.append(a).append(", ").append(b)`. Figure 3 follows one builder through a sequence of calls.

![Eight rows of character cells, one row per step, each labelled with its call. new StringBuilder("Hello") gives Hello. append(", World!") gives Hello, World!. insert(5, " Java") gives Hello Java, World! with the five inserted cells highlighted. delete(5, 10) gives Hello, World!. deleteCharAt(5) gives Hello World!. replace(6, 11, "Java") gives Hello Java! with Java highlighted. reverse() gives !avaJ olleH with the first cell highlighted. setCharAt(0, '?') gives ?avaJ olleH with the first cell highlighted.](figures/builder-chain.svg)

*Figure 3. One StringBuilder changed in place by seven calls. After reverse(), the character at index 0 is the exclamation mark.*

End indices are exclusive here as well: `delete(5, 10)` removes the characters at indices 5 to 9, the five characters of `" Java"`. After `reverse()`, `charAt(0)` is `'!'`.

`StringBuilder` does not override `equals`, so two builders with the same text are not equal. Compare their contents with `a.toString().equals(b.toString())`, or with `a.compareTo(b) == 0`, available since Java 11.

<details><summary>Full program</summary>

```java title="BuilderChain.java"
public class BuilderChain {
    public static void main(String[] args) {
        StringBuilder sb = new StringBuilder("Hello");
        sb.append(", World!");
        System.out.println(sb);
        sb.insert(5, " Java");
        System.out.println(sb);
        sb.delete(5, 10);
        System.out.println(sb);
        sb.deleteCharAt(5);
        System.out.println(sb);
        sb.replace(6, 11, "Java");
        System.out.println(sb);
        sb.reverse();
        System.out.println(sb);
        System.out.println(sb.charAt(0) + " " + sb.length());
        sb.setCharAt(0, '?');
        System.out.println(sb);

        StringBuilder same = new StringBuilder("?avaJ olleH");
        System.out.println(sb.equals(same) + " " + sb.toString().equals(same.toString())
                + " " + (sb.compareTo(same) == 0));
    }
}
```

```text output-of="BuilderChain"
Hello, World!
Hello Java, World!
Hello, World!
Hello World!
Hello Java!
!avaJ olleH
! 11
?avaJ olleH
false true true
```

</details>

A new, empty builder has a capacity of 16 characters, and `new StringBuilder("Hello")` has $16 + 5 = 21$. When an append does not fit, the JDK makes the new capacity twice the old one plus 2, enough for the append if that is more. Appending 1000 characters one by one to an empty builder therefore passes through capacities 16, 34, 70, 142, 286, 574 and 1150, and the six regrowths copy

$$
16 + 34 + 70 + 142 + 286 + 574 = 1122
$$

characters in total, close to the final length and tiny next to the 500500 of the `+=` loop. When you know the final length, `new StringBuilder(n)` allocates enough room at once.

One expression such as `name + ": " + count` needs no builder. The compiler turns the whole expression into a single concatenation step, so `+` is the clearest choice outside loops. The slow case is `+=` inside a loop, where every pass starts again from the full string.

<details><summary>Full program</summary>

```java title="Growth.java"
public class Growth {
    public static void main(String[] args) {
        System.out.println(new StringBuilder("Hello").capacity());
        StringBuilder sb = new StringBuilder();
        int capacity = sb.capacity();
        StringBuilder log = new StringBuilder("capacities " + capacity);
        for (int i = 1; i <= 1000; i++) {
            sb.append('x');
            if (sb.capacity() != capacity) {
                capacity = sb.capacity();
                log.append(' ').append(capacity);
            }
        }
        System.out.println(log);
        StringBuilder chain = new StringBuilder().append(1).append('+').append(2.5).append(true);
        System.out.println(chain + " " + chain.length());
    }
}
```

```text output-of="Growth"
21
capacities 16 34 70 142 286 574 1150
1+2.5true 9
```

</details>

> [!DEEPER] Going deeper
>
> Up to Java 8, `javac` compiled `a + b + c` into a new `StringBuilder`, one `append` call per operand and a final `toString()`. Since Java 9 (JEP 280) it emits one `invokedynamic` instruction, and the JVM picks a concatenation strategy at run time, sizing the result once. Either way, `s += x` in a loop still builds a new string on every pass. The [bytecode chapter](/lambdas-under-the-hood) explains `invokedynamic`. A builder can be reused with `setLength(0)`, which empties it and keeps its capacity.

<Quiz id="q5" />

## StringBuffer, and the three classes compared {#stringbuffer}

`StringBuffer` has been in Java since 1.0 and has the same methods as `StringBuilder`, with every method `synchronized`. `StringBuilder`, added in Java 5, is the same class without the locks, and it is the right default: a builder almost always lives inside one method and is used by one thread.

The locks in `StringBuffer` make each single call atomic, and nothing more. A sequence of calls is still not atomic. If two threads share a buffer, and each checks `buf.length() == 0` and then calls `buf.append("first")`, both can see length 0 before either appends, and the buffer ends as `firstfirst`. Two threads that each append `"a"` and then `"b"` can produce `aabb`. Such code needs one lock around the whole sequence, the subject of the [threads chapter](/introduction-to-multithreading-in-java#synchronized), and once that lock exists a plain `StringBuilder` inside it is enough.

| | `String` | `StringBuilder` | `StringBuffer` |
|---|---|---|---|
| Contents can change | no | yes | yes |
| Safe to share between threads | yes, it never changes | no | each call is atomic, sequences are not |
| Since | Java 1.0 | Java 5 | Java 1.0 |
| Use for | values, keys, constants | building text | old APIs that require it |

<Quiz id="q6" />

## Text blocks and formatted {#text-blocks}

A **text block**, final since Java 15, is a string literal that spans several lines. It opens with three double quotes followed by a line break, and it ends with three double quotes. The program below builds a loan slip with one and fills in the values with `formatted`, also added in Java 15, which works like `String.format` with the string as the format. The format specifiers are the ones of [printf](/java-control-flow-and-methods#printf).

```java title="TextBlock.java"
public class TextBlock {
    public static void main(String[] args) {
        String slip = """
            Loan slip
              Book:   %s (%d)
              Due in: %d days
            """.formatted("Dune", 101, 14);
        System.out.print(slip);

        String oneLine = """
            Fines are charged \
            per day.""";
        System.out.println(oneLine);

        String plain = """
            ab
            """;
        String kept = """
            ab\s
            """;
        System.out.println(plain.length() + " " + kept.length());
        System.out.println("""
            lib""" == "lib");
    }
}
```

```text output-of="TextBlock"
Loan slip
  Book:   Dune (101)
  Due in: 14 days
Fines are charged per day.
3 4
true
```

The compiler turns a text block into an ordinary string in four steps.

- **Incidental indentation is removed.** The compiler finds the smallest indentation among the non-blank lines and the line of the closing delimiter, and strips that much from every line. In the slip, the closing quotes line up with `Loan slip`, so that line starts at column 0 and the two lines under it keep their 2 extra spaces. Moving the closing delimiter to the left keeps more indentation.
- **Trailing spaces on each line are removed**, and every line break becomes `\n`, whatever the source file used.
- **Escapes are processed.** A backslash at the end of a line joins it to the next one without a line break, which is how `oneLine` stays on one line. `\s` stands for a space that survives the removal of trailing spaces: `plain` is `"ab\n"`, 3 characters, and `kept` is `"ab \n"`, 4 characters.
- **Double quotes need no escape**, except for three in a row.

The result is a string literal like any other. It is a compile-time constant and lives in the string pool, so the last line prints `true`.

> [!DEEPER] Going deeper
>
> The steps are also available as methods: `stripIndent()` removes incidental indentation and `translateEscapes()` interprets escape sequences, both added in Java 15, and `indent(n)` from Java 12 adds or removes `n` spaces at the start of each line. Text blocks fit SQL, JSON and HTML embedded in code. They are no protection against injection: building an SQL statement by pasting values into a text block is as dangerous as with `+`, and the [JDBC chapter](/introduction-to-jdbc#prepared) uses placeholders instead.

## Regular expressions {#regex}

A **regular expression**, or regex, is a pattern that describes a set of strings. Java's regex engine is in `java.util.regex`, and `String` offers shortcuts for the common cases. The building blocks:

| Pattern | Matches |
|---|---|
| `abc` | the characters a, b, c in that order |
| `.` | any character except a line break |
| `[abc]`, `[a-z]`, `[^0-9]` | one character from the set, the range, or not in the set |
| `\d`, `\w`, `\s` | a digit, a word character (an ASCII letter, digit or `_`), white space |
| `\D`, `\W`, `\S` | anything except those |
| `x*`, `x+`, `x?` | x zero or more times, one or more times, at most once |
| `x{3}`, `x{2,}`, `x{2,4}` | x exactly 3 times, at least 2 times, 2 to 4 times |
| `^`, `$` | the start and the end of the input (`$` also matches just before a line break at the very end) |
| `\b` | a word boundary, between a word character and a non-word character |
| `(x)`, `(?<name>x)` | a group that captures what x matched, by number or by name |
| `x\|y` | x or y |

A Java string literal processes backslashes before the regex engine sees them, so each backslash of the pattern is written twice: the regex `\d+` is the literal `"\\d+"`, a literal dot is `"\\."`, and a literal backslash is `"\\\\"`.

`String` has three regex methods. `s.matches(regex)` is true only if the **whole** string matches, so `"12a45".matches("\\d+")` is false. `s.replaceAll(regex, replacement)` replaces every match, and `$1`, `$2` in the replacement insert what the groups captured. With the pattern `"(\\d+)-(\\d+)-(\\d+)"` and the replacement `"$3/$2/$1"`, `replaceAll` turns `2025-09-16` into `16/09/2025`. The third is `split`, from the [previous section](#split). `matches` and `replaceAll` compile their pattern again on every call, and so does `split`, except for a delimiter of one character that has no special meaning in a regex. For a pattern used often, compile it once into a `Pattern` constant, then ask it for a `Matcher` on each input. A `Pattern` is immutable and can be shared between threads; a `Matcher` keeps the state of one search and should not be.

A `Matcher` searches in three ways. `matches()` requires the whole input to match, `lookingAt()` requires a match at the start, and `find()` looks for the next match anywhere in the input, so a loop of `find()` calls visits every match. After a successful match, `group(n)` and `group(name)` return the captured text, and `start()` and `end()` give its position. The log parser below uses both kinds of search.

```java title="LogParser.java"
import java.util.regex.Matcher;
import java.util.regex.Pattern;

public class LogParser {
    private static final Pattern ENTRY = Pattern.compile(
            "(\\d{4}-\\d{2}-\\d{2}) (\\d{2}:\\d{2}) (?<level>[A-Z]+): (.*)");
    private static final Pattern CATALOG = Pattern.compile("#(\\d{3})\\b");

    public static void main(String[] args) {
        String line = "2025-09-16 10:30 ERROR: book #104 lost, #1050 not found";
        Matcher entry = ENTRY.matcher(line);
        if (entry.matches()) {
            System.out.println("date " + entry.group(1) + ", time " + entry.group(2));
            System.out.println("level " + entry.group("level") + ", message " + entry.group(4));
        }
        Matcher ids = CATALOG.matcher(line);
        while (ids.find()) {
            System.out.println("catalog " + ids.group(1) + " at index " + ids.start());
        }
        System.out.println(CATALOG.matcher(line).matches() + " " + entry.groupCount());
    }
}
```

```text output-of="LogParser"
date 2025-09-16, time 10:30
level ERROR, message book #104 lost, #1050 not found
catalog 104 at index 29
false 4
```

`ENTRY` describes the whole line, so `matches()` succeeds and the groups split it into a date, a time, a level and the message. The `CATALOG` pattern asks for `#` and exactly three digits, and the final `\b` requires a word boundary after them. In `#104 lost` a space follows the digits, so `find()` reports a match at index 29. In `#1050` a fourth digit follows, there is no boundary, and that text is skipped. `matches()` with the same pattern fails, because the line as a whole is no catalog number. The named group counts as a group, so `groupCount()` is 4.

The word boundary is also the fix for a naive word filter. Replacing `"bad"` with `"***"` in `"bad badge, bad!"` damages the word badge as well, while the pattern `"\\bbad\\b"` replaces only the two whole words. A replacement string that should contain a literal `$` or backslash must be escaped with `Matcher.quoteReplacement`, because `$` refers to groups there.

<details><summary>Full program</summary>

```java title="RegexTour.java"
import java.util.regex.Pattern;

public class RegexTour {
    public static void main(String[] args) {
        String email = "asha.k@library.example.org";
        System.out.println(email.matches("[\\w.-]+@[a-zA-Z\\d.-]+\\.[a-zA-Z]{2,}"));
        System.out.println("12345".matches("\\d+") + " " + "12a45".matches("\\d+")
                + " " + Pattern.compile("\\d+").matcher("12a45").find());
        System.out.println("Shelf   3  is\tfull".replaceAll("\\s+", " "));
        System.out.println("bad badge, bad!".replaceAll("bad", "***"));
        System.out.println("bad badge, bad!".replaceAll("\\bbad\\b", "***"));
        System.out.println("Item123Price456".replaceAll("(\\D+)(\\d+)", "$1: $2 ") + "|");
        System.out.println("2025-09-16".replaceAll("(\\d+)-(\\d+)-(\\d+)", "$3/$2/$1"));
        System.out.println("a+b".split(Pattern.quote("+")).length + " " + "C++".replace("+", "p"));
    }
}
```

```text output-of="RegexTour"
true
true false true
Shelf 3 is full
*** ***ge, ***!
*** badge, ***!
Item: 123 Price: 456 |
16/09/2025
2 Cpp
```

The pattern in the first `println` is a rough check for an email address. It accepts the usual forms and rejects text without an `@`, but the rules for real addresses are far looser, and the only reliable test is to send a message to the address. The `$1: $2 ` replacement in the sixth `println` leaves a trailing space, which the `|` makes visible; `strip()` removes it.

</details>

> [!DEEPER] Going deeper
>
> Quantifiers are **greedy**: `<.+>` applied to `<b>bold</b>` matches the whole string, from the first `<` to the last `>`. Adding `?` makes a quantifier **reluctant**, so `<.+?>` matches `<b>` alone. The engine finds matches by backtracking, and nested quantifiers such as `(a+)+$` can take exponential time on an input that almost matches, so patterns and inputs that come from users need care. Flags such as `Pattern.CASE_INSENSITIVE`, passed to `Pattern.compile`, or the inline form `(?i)` change how matching works.

<Quiz id="q7" />

## chars and code points {#code-points}

A Java `char` is a 16-bit UTF-16 code unit, as the [primitives chapter](/basics-of-java-for-c-programmers#primitives) put it. Unicode has more characters than 16 bits can number. Each character has a number called its **code point**, written U+ followed by hex digits, and code points above `U+FFFF`, which include emoji and many rarer scripts, take two `char`s, called a **surrogate pair**. String methods count `char`s, so `length()` and `charAt` can disagree with what a reader sees as characters.

Take a string of three characters: `A`, a grinning-face emoji (code point `U+1F600`) and `b`. In Java source it can be written `"A😀b"`.

- `length()` is 4, and `codePointCount(0, length())` is 3.
- `charAt(1)` is the first half of the pair, `\uD83D`, which is not a character by itself. `codePointAt(1)` combines the pair into `U+1F600`.
- To visit the characters, advance by `Character.charCount(cp)`, which is 2 for a code point above `U+FFFF` and 1 otherwise.

![Top: the string A, grinning face, b as three boxes, one per code point, each labelled with its code point number. Middle: the same string as four char cells with indices 0 to 3; the second and third cells, the two halves of the emoji, are bracketed together as one surrogate pair. Bottom left: StringBuilder.reverse gives b, the two halves in their original order, then A, marked as pair kept. Bottom right: swapping chars one by one gives b, the two halves in the wrong order, then A, marked as pair broken.](figures/code-units.svg)

*Figure 4. One emoji, two chars. StringBuilder.reverse keeps the pair together; a char-by-char reversal breaks it.*

Reversal shows why this matters. `StringBuilder.reverse()` treats a surrogate pair as one unit and keeps its halves in order. A hand-written loop that swaps `char`s puts the low half before the high half, and the result is no longer valid text: `codePointAt(1)` then returns the lone half `\uDE00`. The `chars()` and `codePoints()` methods give the same two views as streams, covered in [primitive streams](/primitive-streams). Code points can still differ from what a reader sees as one character: an accented letter can be a base letter followed by a combining mark, and many emoji, such as flags and family emoji, are sequences of several code points.

<details><summary>Full program</summary>

```java title="CodePoints.java"
public class CodePoints {
    public static void main(String[] args) {
        String word = "A\uD83D\uDE00b";   // A, a grinning face (U+1F600), b
        System.out.println(word.length() + " " + word.codePointCount(0, word.length()));
        System.out.println(Integer.toHexString(word.charAt(1)) + " "
                + Integer.toHexString(word.codePointAt(1)) + " " + Character.charCount(word.codePointAt(1)));
        for (int i = 0; i < word.length(); ) {
            int cp = word.codePointAt(i);
            System.out.print((i == 0 ? "" : " ") + "U+%04X".formatted(cp));
            i += Character.charCount(cp);
        }
        System.out.println();

        String good = new StringBuilder(word).reverse().toString();
        char[] chars = word.toCharArray();
        for (int i = 0, j = chars.length - 1; i < j; i++, j--) {
            char tmp = chars[i];
            chars[i] = chars[j];
            chars[j] = tmp;
        }
        String broken = new String(chars);
        System.out.println(Integer.toHexString(good.codePointAt(1)) + " "
                + Integer.toHexString(broken.codePointAt(1)) + " " + Character.isSurrogate(broken.charAt(1)));
    }
}
```

```text output-of="CodePoints"
4 3
d83d 1f600 2
U+0041 U+1F600 U+0062
1f600 de00 true
```

</details>

<Quiz id="q8" />

## Practice: seven classic problems {#practice}

These problems come up in coding interviews and lab exams. Each uses only arrays, strings and `StringBuilder`; try it before opening the solution.

**Problem 1.** Write `areAnagrams(a, b)`, which says whether two phrases use the same letters the same number of times, ignoring case and spaces. "Listen" and "Silent" are anagrams, and so are "Dormitory" and "Dirty room".

> [!SOLUTION] Show solution
>
> 1. Normalize both phrases: `toLowerCase()`, then `replaceAll("\\s+", "")` to remove white space.
> 2. If the lengths differ, the answer is `false`.
> 3. Turn each phrase into a `char[]`, sort both arrays, and compare them with `Arrays.equals`. Two anagrams sort to the same array.
>
> Sorting takes time proportional to $n \log n$ for phrases of length $n$. For phrases known to contain only the letters a to z, an `int[26]` of counts, incremented for one phrase and decremented for the other, does it in linear time.
>
> <details><summary>Full program</summary>
>
> ```java title="Anagram.java"
> import java.util.Arrays;
>
> public class Anagram {
>     static boolean areAnagrams(String first, String second) {
>         char[] a = first.toLowerCase().replaceAll("\\s+", "").toCharArray();
>         char[] b = second.toLowerCase().replaceAll("\\s+", "").toCharArray();
>         if (a.length != b.length) {
>             return false;
>         }
>         Arrays.sort(a);
>         Arrays.sort(b);
>         return Arrays.equals(a, b);
>     }
>
>     public static void main(String[] args) {
>         System.out.println(areAnagrams("Listen", "Silent"));
>         System.out.println(areAnagrams("Dormitory", "Dirty room"));
>         System.out.println(areAnagrams("Dune", "Dunes"));
>     }
> }
> ```
>
> ```text output-of="Anagram"
> true
> true
> false
> ```
>
> </details>

**Problem 2.** Write `isPalindrome(text)`, which ignores everything except letters and digits, ignores case, and says whether the text reads the same in both directions. "A man, a plan, a canal: Panama" is a palindrome.

> [!SOLUTION] Show solution
>
> 1. Remove everything except letters and digits with `replaceAll("[^a-zA-Z0-9]", "")` and convert to lower case.
> 2. Put one index at each end. While `left < right`, compare `charAt(left)` with `charAt(right)`; a mismatch means no palindrome. Otherwise move both indices one step inwards.
> 3. If the indices meet, every pair matched.
>
> The two-index technique needs no reversed copy of the string.
>
> <details><summary>Full program</summary>
>
> ```java title="Palindrome.java"
> public class Palindrome {
>     static boolean isPalindrome(String text) {
>         String s = text.replaceAll("[^a-zA-Z0-9]", "").toLowerCase();
>         int left = 0;
>         int right = s.length() - 1;
>         while (left < right) {
>             if (s.charAt(left) != s.charAt(right)) {
>                 return false;
>             }
>             left++;
>             right--;
>         }
>         return true;
>     }
>
>     public static void main(String[] args) {
>         System.out.println(isPalindrome("A man, a plan, a canal: Panama"));
>         System.out.println(isPalindrome("Was it a car or a cat I saw?"));
>         System.out.println(isPalindrome("Java"));
>     }
> }
> ```
>
> ```text output-of="Palindrome"
> true
> true
> false
> ```
>
> </details>

**Problem 3.** Write `reverseWords(sentence)`, which reverses the order of the words, so "Java is fun to learn" becomes "learn to fun is Java". Extra spaces between, before or after the words must not leave extra spaces in the result.

> [!SOLUTION] Show solution
>
> 1. `strip()` the sentence first, so that `split("\\s+")` produces no leading empty string.
> 2. Walk the array of words from the last to the first and append each one to a `StringBuilder`.
> 3. Append a space after every word except the last one appended. The result then needs no trimming.
>
> <details><summary>Full program</summary>
>
> ```java title="ReverseWords.java"
> public class ReverseWords {
>     static String reverseWords(String sentence) {
>         String[] words = sentence.strip().split("\\s+");
>         StringBuilder reversed = new StringBuilder();
>         for (int i = words.length - 1; i >= 0; i--) {
>             reversed.append(words[i]);
>             if (i > 0) {
>                 reversed.append(' ');
>             }
>         }
>         return reversed.toString();
>     }
>
>     public static void main(String[] args) {
>         System.out.println("[" + reverseWords("Java is fun to learn") + "]");
>         System.out.println("[" + reverseWords("  two   spaces  ") + "]");
>     }
> }
> ```
>
> ```text output-of="ReverseWords"
> [learn to fun is Java]
> [spaces two]
> ```
>
> </details>

**Problem 4.** Write `compress(text)`, which replaces each run of repeated characters by the character and the length of the run, and leaves single characters alone: "aabbbcc" becomes "a2b3c2".

> [!SOLUTION] Show solution
>
> 1. Keep a counter `run`, starting at 1.
> 2. For each index `i`, if the next character is the same, increase `run`. Otherwise the run ends at `i`: append the character, append `run` if it is more than 1, and reset `run` to 1.
> 3. The test `i + 1 < text.length()` comes first, so the last character is never compared with a character past the end.
>
> A run of 11 becomes two digits, as the second test shows. If the input may contain digits, the output is ambiguous, and real formats store the counts differently.
>
> <details><summary>Full program</summary>
>
> ```java title="Compress.java"
> public class Compress {
>     static String compress(String text) {
>         StringBuilder out = new StringBuilder();
>         int run = 1;
>         for (int i = 0; i < text.length(); i++) {
>             if (i + 1 < text.length() && text.charAt(i) == text.charAt(i + 1)) {
>                 run++;
>             } else {
>                 out.append(text.charAt(i));
>                 if (run > 1) {
>                     out.append(run);
>                 }
>                 run = 1;
>             }
>         }
>         return out.toString();
>     }
>
>     public static void main(String[] args) {
>         System.out.println(compress("aabbbcc"));
>         System.out.println(compress("abcccccccccccd"));
>         System.out.println("[" + compress("") + "]");
>     }
> }
> ```
>
> ```text output-of="Compress"
> a2b3c2
> abc11d
> []
> ```
>
> </details>

**Problem 5.** Write `rotateRight(values, steps)`, which rotates an array in place by `steps` positions to the right, using no second array: `{1, 2, 3, 4, 5}` rotated by 2 becomes `{4, 5, 1, 2, 3}`. It must also handle steps larger than the length, negative steps (a rotation to the left) and an empty array.

> [!SOLUTION] Show solution
>
> 1. With $n$ elements, rotating by $n$ changes nothing, so only `steps` modulo $n$ matters. Java's `%` keeps the sign of the dividend ([the remainder](/java-operators-and-expressions#remainder)), so for a negative `steps` the remainder is negative; `((steps % n) + n) % n` gives a value $k$ from 0 to $n - 1$. Rotating left by 1 is rotating right by $n - 1$. `Math.floorMod(steps, n)` gives the same $k$ in one call, as the [next chapter](/dates-money-and-big-numbers#floor-arithmetic) shows.
> 2. An empty array must return at once, because `steps % 0` throws `ArithmeticException`.
> 3. Reverse the whole array, then reverse its first $k$ elements, then the remaining $n - k$. For the example with $k = 2$:
>
>    $$
>    \begin{aligned}
>    &[1, 2, 3, 4, 5]\\
>    &\to [5, 4, 3, 2, 1]\\
>    &\to [4, 5, 3, 2, 1]\\
>    &\to [4, 5, 1, 2, 3].
>    \end{aligned}
>    $$
>
> Each element is swapped at most twice, so the time is linear and no extra array is needed.
>
> <details><summary>Full program</summary>
>
> ```java title="Rotate.java"
> import java.util.Arrays;
>
> public class Rotate {
>     static void rotateRight(int[] values, int steps) {
>         int n = values.length;
>         if (n == 0) {
>             return;
>         }
>         int k = ((steps % n) + n) % n;          // also correct for steps < 0 or > n
>         reverse(values, 0, n - 1);
>         reverse(values, 0, k - 1);
>         reverse(values, k, n - 1);
>     }
>
>     static void reverse(int[] values, int from, int to) {
>         for (; from < to; from++, to--) {
>             int tmp = values[from];
>             values[from] = values[to];
>             values[to] = tmp;
>         }
>     }
>
>     public static void main(String[] args) {
>         for (int steps : new int[] {2, 7, -1}) {
>             int[] values = {1, 2, 3, 4, 5};
>             rotateRight(values, steps);
>             System.out.println(steps + ": " + Arrays.toString(values));
>         }
>         int[] empty = {};
>         rotateRight(empty, 3);
>         System.out.println(Arrays.toString(empty));
>     }
> }
> ```
>
> ```text output-of="Rotate"
> 2: [4, 5, 1, 2, 3]
> 7: [4, 5, 1, 2, 3]
> -1: [2, 3, 4, 5, 1]
> []
> ```
>
> </details>

**Problem 6.** Write `merge(a, b)`, which merges two sorted arrays into one new sorted array: `{1, 3, 5}` and `{2, 4, 6}` give `{1, 2, 3, 4, 5, 6}`.

> [!SOLUTION] Show solution
>
> 1. Create a result array of length `a.length + b.length`, and keep three indices: `i` into `a`, `j` into `b`, `k` into the result.
> 2. While both arrays have elements left, copy the smaller of `a[i]` and `b[j]` and advance its index. Taking `a[i]` when the two are equal keeps the merge stable.
> 3. One array runs out first; copy what remains of the other.
>
> The merge looks at each element once, so it takes time proportional to the total length. It is the step that merge sort repeats; the [sorting chapter](/introduction-to-sorting) builds the whole algorithm on it.
>
> <details><summary>Full program</summary>
>
> ```java title="Merge.java"
> import java.util.Arrays;
>
> public class Merge {
>     static int[] merge(int[] a, int[] b) {
>         int[] result = new int[a.length + b.length];
>         int i = 0, j = 0, k = 0;
>         while (i < a.length && j < b.length) {
>             result[k++] = (a[i] <= b[j]) ? a[i++] : b[j++];
>         }
>         while (i < a.length) {
>             result[k++] = a[i++];
>         }
>         while (j < b.length) {
>             result[k++] = b[j++];
>         }
>         return result;
>     }
>
>     public static void main(String[] args) {
>         System.out.println(Arrays.toString(merge(new int[] {1, 3, 5}, new int[] {2, 4, 6})));
>         System.out.println(Arrays.toString(merge(new int[] {1, 2, 9}, new int[] {3})));
>         System.out.println(Arrays.toString(merge(new int[] {}, new int[] {7, 8})));
>     }
> }
> ```
>
> ```text output-of="Merge"
> [1, 2, 3, 4, 5, 6]
> [1, 2, 3, 9]
> [7, 8]
> ```
>
> </details>

**Problem 7.** An array holds the numbers 1 to $n$ except one, in any order. Find the missing number. The usual answer subtracts the sum of the array from $n(n+1)/2$. Explain why that code, written with `int`, prints the wrong answer for $n = 65536$, and fix it.

> [!SOLUTION] Show solution
>
> 1. For $n = 65536$ the product $n(n+1)$ is
>
>    $$
>    65536 \cdot 65537 = 4295032832,
>    $$
>
>    larger than `Integer.MAX_VALUE`, which is 2147483647. In [`int` arithmetic](/java-operators-and-expressions#overflow) the product wraps around to 65536, and halving that gives 32768 where the true sum of 1 to $n$ is 2147516416.
> 2. Additions and subtractions that wrap still give the right result modulo $2^{32}$, so a wrapped sum alone would do no harm. The division by 2 does: it does not commute with the wrap-around, so the expected sum is wrong by $2^{31}$, and for an array that lacks 31415 the program prints -2147452233. The product already overflows for $n \ge 46341$, but the answer comes out wrong only for some of those $n$, which is how such a bug slips through tests.
> 3. Compute in `long`: `(long) n * (n + 1) / 2`, with a `long` total of the array. The cast must apply before the multiplication. Another fix is to XOR all of 1 to $n$ with all elements, which never overflows.
>
> <details><summary>Full program</summary>
>
> ```java title="MissingNumber.java"
> public class MissingNumber {
>     static int missingInt(int[] values, int n) {
>         int expected = n * (n + 1) / 2;         // n * (n + 1) overflows for n >= 46341
>         int actual = 0;
>         for (int v : values) {
>             actual += v;
>         }
>         return expected - actual;
>     }
>
>     static int missingLong(int[] values, int n) {
>         long expected = (long) n * (n + 1) / 2;
>         long actual = 0;
>         for (int v : values) {
>             actual += v;
>         }
>         return (int) (expected - actual);
>     }
>
>     public static void main(String[] args) {
>         System.out.println(missingInt(new int[] {1, 2, 4, 5}, 5));
>         int n = 65_536;
>         int missing = 31_415;
>         int[] values = new int[n - 1];
>         for (int v = 1, i = 0; v <= n; v++) {
>             if (v != missing) {
>                 values[i++] = v;
>             }
>         }
>         System.out.println(missingInt(values, n) + " " + missingLong(values, n));
>     }
> }
> ```
>
> ```text output-of="MissingNumber"
> 3
> -2147452233 31415
> ```
>
> </details>

Problems that need a set, a map or a stack, such as removing repeated characters, finding the first character that does not repeat, or checking that brackets are balanced, come back after the [collections chapter](/collections-in-java), which introduces `ArrayDeque` as the stack to use; the [stacks chapter](/introduction-to-stacks) of the data structures series explains the bracket algorithm. The next chapter, [dates, money and big numbers](/dates-money-and-big-numbers), turns to the values that strings most often have to format: dates, times and amounts of money.
