---
title: "Data Structures, Bugs and the Many Kinds of Languages"
slug: "data-structures-bugs-and-kinds-of-languages"
date: "2026-12-24"
updated: "2026-12-24"
description: "How programs keep many values together in lists and dictionaries, how the basic ideas of programming fit into one small function, the three kinds of errors and a method for hunting them down, and why people use so many different programming languages."
tags: [how-computers-work, data-structures, lists, dictionaries, tracing, debugging, programming-languages, compilers, interpreters]
series: "how-computers-work"
series_order: 23
teaches: [hcw-lists-and-indexing, hcw-dictionaries, hcw-tracing-code, hcw-kinds-of-errors, hcw-debugging, hcw-language-spectrum, hcw-compiled-vs-interpreted, hcw-choosing-a-language, hcw-layered-abstraction]
mentions: [pointer, garbage-collection, version-control, pseudocode, machine-code, rust, sql]
prerequisites: [programming-languages-the-basics, registers-addresses-and-ram, assembly-language-first-programs]
merged_from: []
---

[The last chapter](/programming-languages-the-basics) gave names to the things a program works with. Variables hold values, conditions choose between paths, loops repeat, and functions package a job under a name. A program that handles a class register, a shopping list or a photo album needs one more thing: a way to keep many values together and find any one of them again. This chapter adds lists and dictionaries, puts all of these ideas into one short function, and then turns to two practical questions. What happens when code goes wrong, and why have people invented so many different programming languages?

The small programs in this chapter are written in Python, a language whose lines read almost like plain English. Every line is explained, so you do not need to know Python already.

## Lists: many values under one name {#lists}

Suppose a teacher wants a program to work with the marks of ten students. With only the tools of the last chapter, the program would need ten variables, `mark1`, `mark2` and so on up to `mark10`. That is clumsy for ten marks and hopeless for a thousand. It also defeats loops, because a loop cannot step from one separately named variable to the next.

Think instead of the mailboxes in the entrance hall of a block of flats. They hang in one row, each box has a number painted on it, and the whole row has one name. To find a letter you need only the box number. A list works the same way.

> [!DEFINITION] List (array)
> A list is a sequence of values kept in numbered positions under a single name. The number of a position is its **index**, and the first position has index 0. Many languages call a list an **array**.

The snippet below makes a list of ten numbers called `numbers` and prints two of its values. Square brackets after the name pick out one position.

```python id="numbers-list"
numbers = [4, 17, 8, 25, 3, 11, 9, 22, 6, 14]
print(numbers[0])
print(numbers[2])
```

The first line prints 4 and the second prints 8. The value 8 is the third number in the list, yet its index is 2, because counting starts at 0. A list of ten values therefore has the indexes 0 to 9, and the last index is always one less than the number of values.

Starting at 0 looks odd at first, but it has a simple meaning: the index says how many steps a value sits from the start of the list. The first value is zero steps from the start, the second is one step away, and so on. The next section shows why that is exactly what the computer needs.

> [!WARNING]
> The most common beginner's slip with lists is counting positions from 1. Asking for `numbers[10]` in a list of ten values does not give the last value. There is no position 10, and the program stops with an error.

### Where a list lives in memory {#list-memory}

Memory, as [the chapter on RAM](/registers-addresses-and-ram) showed, is a long row of numbered cells. A list is stored in cells that sit next to each other, one value per cell, in index order. Suppose the translator decides to put `numbers` at address 40, a spot that fits even in SimplePC's small memory. Then `numbers[0]` is in cell 40, `numbers[1]` in cell 41, and so on up to `numbers[9]` in cell 49.

![A row of ten memory cells for the list numbers. Above each cell is its index, from 0 to 9; inside are the values 4, 17, 8, 25, 3, 11, 9, 22, 6 and 14; below each cell is its address, from 40 to 49. The cell with index 3 is highlighted, and a line from it leads to the sentence: numbers[3] is at 40 + 3 = 43, which holds 25.](figures/list-in-memory.svg)

*Figure 1. The list in memory. Each index is the distance from the start of the list, so the address of a value is the start address plus its index.*

So the address of any value in the list is

$$\text{address} = \text{start address} + \text{index}.$$

When the program asks for `numbers[3]`, the translator works out $40 + 3 = 43$ and writes the SimplePC instruction `LOAD R1, [43]`, which copies the value in cell 43, here 25, into register R1. The programmer writes `numbers[3]` and never has to know that the value lives at address 43. That is the same service variables gave in the last chapter, extended to a whole row of values.

> [!DEEPER] Going deeper
> In a real computer a number usually takes more than one byte. A typical whole number takes 4 bytes, so the values of a list sit 4 addresses apart and the rule becomes start address plus index times size. For a list starting at address 1000, the value with index 3 starts at $1000 + 3 \times 4 = 1012$.
>
> SimplePC has a second limit. Each of its memory instructions names one fixed address, such as `[43]`. A loop that walks through a list with a changing index cannot be written directly, so a SimplePC program that visits all ten values has to spell out ten separate addresses. Real processors have a load instruction that takes the address from a register, so a loop can add the size of one value to that register each time round.

<Quiz id="q1" />

## Dictionaries: looking things up by name {#dictionaries}

Sometimes the position of a value means nothing. On a café menu nobody asks for "the second drink"; they ask how much the coffee costs. A dictionary stores values so that you can find them by name.

> [!DEFINITION] Dictionary (map)
> A dictionary is a collection of pairs. Each pair has a **key**, the name you look up, and a **value**, the thing stored under that name. Keys in one dictionary are all different.

```python id="prices-dict"
prices = {"tea": 15, "coffee": 30}
print(prices["coffee"])
prices["tea"] = 20
print(prices["tea"])
```

The first line builds a dictionary with two pairs. Asking for `prices["coffee"]` prints 30. The third line stores a new value under the key `"tea"`, so the last line prints 20. The question you put to a list is "what is at position 2?"; the question you put to a dictionary is "what goes with coffee?". Contacts on a phone work like this, with a name as the key and a phone number as the value. Databases, later in this series, use the same key-to-value idea for billions of records.

Lists and dictionaries are two examples of a **data structure**, a way of arranging values so that a program can find and change them easily. Whatever the name, every data structure comes down to values in numbered memory cells plus a rule for finding the right cell. The rule for a list is start address plus index. The rule for a dictionary is more involved, and the language hides it completely.

> [!DEEPER] Going deeper
> Most languages build a dictionary as a **hash table**. The language turns each key into a number with a fixed recipe called a hash function and uses that number to choose a cell. Looking up `"coffee"` repeats the recipe and goes straight to the right cell, so the lookup does not have to check every pair, even in a dictionary with millions of keys.

## Five ideas in one small function {#find-largest}

A classic small task is to find the largest number in a list. The plan a person would follow is to look at the numbers one by one and remember the biggest seen so far. Written as a function, it takes six lines.

```python id="find-largest"
def find_largest(numbers):
    biggest = numbers[0]
    for n in numbers:
        if n > biggest:
            biggest = n
    return biggest
```

The first line defines a function called `find_largest` with one parameter, `numbers`. The function starts by assuming the first value is the biggest. The line `for n in numbers:` is a loop that visits each value of the list in turn and calls it `n` while it is being looked at. Whenever `n` is larger than `biggest`, the function remembers `n` instead. When the loop has visited every value, `return biggest` sends the answer back. Called with the ten numbers of the last section, it returns 25.

These six lines use every idea met so far.

| Idea | Where it appears in `find_largest` |
|---|---|
| Function | `def find_largest(numbers):` defines it; `numbers` is its parameter and `return biggest` gives back its result |
| Variable | `biggest` holds the largest value seen so far |
| Loop | `for n in numbers:` repeats the test once for each value |
| Condition | `if n > biggest:` decides whether to update `biggest` |
| List | `numbers` holds all the values under one name |

Almost every programming language is built from these same five ideas. What changes from language to language is the spelling. C and Java mark the lines that belong to a loop with curly braces `{` and `}`, Python uses indentation (the spaces at the start of the line), and some languages close a block with the word `end`. Once you can read the five ideas in one language, most other languages become readable too.

### Tracing the function by hand {#tracing}

Reading a function is different from running it. To check what code really does, programmers often run it by hand.

> [!DEFINITION] Tracing
> Tracing a program means carrying out its steps yourself, on paper, and writing down the value of every variable after each step.

The table below traces `find_largest([4, 17, 8, 25])`, a shorter list so the table stays small. Each row is one visit of the loop.

| Visit | n | Test | biggest |
|---|---|---|---|
| start | | | 4 |
| 1 | 4 | 4 > 4: no | 4 |
| 2 | 17 | 17 > 4: yes | 17 |
| 3 | 8 | 8 > 17: no | 17 |
| 4 | 25 | 25 > 17: yes | 25 |

The function returns 25. Two things stand out. After every row, `biggest` holds the largest value seen so far, which is exactly the plan the code was meant to carry out. And the first visit compares 4 with itself, which can never change anything. That wasted comparison is deliberate: it costs almost nothing, and it saves the programmer from writing a special case to skip the first value. Tables like this one are how experienced programmers read code they have never seen before.

A trace also shows what the code does on inputs nobody planned for. If the list is empty, the line `biggest = numbers[0]` asks for a position that does not exist, and the program stops with an error before the loop starts. The next section is about errors like that one.

Try a trace of your own before reading on.

**Problem.** Trace `find_largest([9, 3, 14, 6])`. What is `biggest` after each visit, and what does the function return?

> [!SOLUTION] Show solution
> 1. Before the loop, `biggest` is the first value, 9.
> 2. Visit 1: `n` is 9, and 9 > 9 is false, so `biggest` stays 9.
> 3. Visit 2: `n` is 3, and 3 > 9 is false, so `biggest` stays 9.
> 4. Visit 3: `n` is 14, and 14 > 9 is true, so `biggest` becomes 14.
> 5. Visit 4: `n` is 6, and 6 > 14 is false, so `biggest` stays 14.
> 6. The function returns 14.

<Quiz id="q2" />

## Three kinds of errors {#errors}

Every programmer writes code that does not work, every day. The useful question is what kind of error it is, because that tells you where to look. Errors come in three kinds, and they are listed here from the easiest to find to the hardest. What separates them is the moment at which they show themselves.

![Three error kinds stacked from top to bottom along a downward line. At the top, a syntax error is found before the program runs, and the translator points at the line. In the middle, a runtime error is found while the program runs, and the program stops with a message. At the bottom, a logic error appears only after the program finishes: there is no message and the answer is wrong. An arrow down the left side is labelled harder to find.](figures/errors-timeline.svg)

*Figure 2. The three kinds of errors, in the order in which they can show up.*

### Syntax errors {#syntax-errors}

> [!DEFINITION] Syntax error
> A syntax error breaks the grammar rules of the language. The translator finds it while reading the program and refuses to run any of it.

In Python, the line that starts an `if` must end with a colon. This snippet forgets it.

```python id="missing-colon"
temperature = 105
if temperature > 100
    print("Too hot!")
```

Python does not run even the first line. It reports a `SyntaxError`, names line 2, and explains that it `expected ':'`. Syntax errors are the easiest kind to fix, because the computer points straight at the problem and usually says what it expected to see.

### Runtime errors {#runtime-errors}

> [!DEFINITION] Runtime error
> A runtime error happens in a program whose grammar is correct. Partway through the run, the program is asked to do something impossible, and it stops with an error message. Programmers say the program **crashes**.

```python id="divide-by-zero"
distance = 120
time = 0
speed = distance / time
print(speed)
```

Every line here is good Python. The trouble starts on line 3, which asks for 120 divided by 0. No number is the answer to that, so Python stops with the message `ZeroDivisionError: division by zero`, and line 4 never runs. Other common runtime errors are asking for `numbers[10]` in a list whose indexes stop at 9, looking up a key that a dictionary does not have, and opening a file that has been deleted.

Runtime errors are harder to find than syntax errors because they show up only for some inputs. The speed program works for every time except 0, and it might run happily for months before somebody types a 0.

### Logic errors {#logic-errors}

> [!DEFINITION] Logic error (bug)
> A logic error is a mistake in what the program is told to do. The program runs to the end without any message, but its answer is wrong. Logic errors are what programmers usually mean by a **bug**.

Three numbers 6, 9 and 12 have the average $(6 + 9 + 12) / 3 = 9$. This program is meant to print that average.

```python id="average-bug"
a = 6
b = 9
c = 12
average = a + b + c / 3
print(average)
```

It prints 19.0. Python writes the result of a division with a decimal point, so 19.0 simply means 19. The program does what it was told: division goes before addition, as on a calculator, so the line computes $6 + 9 + (12 / 3) = 19$. Nothing warns that this differs from what the programmer meant. Logic errors are the hardest kind, because the computer has no way of knowing what you intended. Only someone who checks the answer can notice.

The word "bug" is older than electronic computers, and engineers already used it for a fault in a machine. Its most famous example dates from 1947. People running an early relay computer at Harvard University traced a failure to a moth caught in one of its relays. They taped the moth into the logbook with a note calling it the first actual case of a bug being found. The joke worked because everyone already knew the word.

<Quiz id="q3" />

## Debugging a broken average {#debugging}

> [!DEFINITION] Debugging
> Debugging is the work of finding the cause of an error and fixing it.

Debugging follows the same three moves whatever the language, and the broken average shows all three.

**Move 1: read the error message.** For syntax and runtime errors, the message usually names the line and the problem, and it is the fastest clue there is. Skipping it is the most common way to waste an hour. When there is no message at all and the answer is wrong, that silence is a clue too: the error is a logic error. The average program printed no message, so the cause is in what the code says.

**Move 2: print the values in between.** Add temporary lines that show the pieces of the calculation. Here `print(a + b + c)` shows 27, which is the correct total, and `print(c / 3)` shows 4.0. The printed 19.0 is $6 + 9 + 4$, so only `c` was divided by 3.

**Move 3: shrink the failing case.** Try tiny inputs whose correct answer you know without thinking.

| Inputs a, b, c | Correct | Printed |
|---|---|---|
| 0, 0, 12 | 4 | 4.0 |
| 12, 0, 0 | 4 | 12.0 |

The first case passes, but only by luck: with `a` and `b` both 0, dividing only `c` happens to give the right answer. A program that passes one test is not therefore correct. The second case fails, and the size of the error, 12.0 instead of 4, shows that `a` was never divided at all. Together, the two cases point straight at the line that computes `average`.

The fix is a pair of parentheses, which make the addition happen first.

```python id="average-fixed"
a = 6
b = 9
c = 12
average = (a + b + c) / 3
print(average)
```

Now the program prints 9.0. Before removing the temporary prints, run the small cases again: both now give 4.0. Only then delete the extra lines. Taking them out before checking throws away the tools you would need if the fix were wrong.

This kind of work fills most of a programmer's day. A change that takes ten minutes to type can take an afternoon of reading, testing and chasing a bug before it is right, which is why learning to debug matters as much as learning to write code.

<Quiz id="q4" />

## A spectrum of languages {#spectrum}

There is no single best programming language. Languages sit along a line, from those that stay close to the hardware to those that hide it almost completely. Near the hardware you control every detail but have to do more of the work yourself. Far from it, the language does more of the work and gives you less control.

> [!DEFINITION] Low-level and high-level languages
> A **low-level language** stays close to the hardware and lets the programmer control memory and the processor's operations directly. Assembly and C are low-level. A **high-level language** hides the hardware so the programmer can think about the problem instead. Python, JavaScript, Java and Ruby are high-level. The words describe the distance from the hardware. A low-level language is not worse, and a high-level one is not better.

Many languages ask the programmer to declare a **type** for each variable. The type is the kind of value the variable holds, such as a whole number or a piece of text, and declaring it means writing that kind down when the variable is created.

![A grid with four rows, one per group of languages: Assembly, C, Java and C#, and Python and JavaScript. Three columns name jobs: choosing registers and addresses, asking for and freeing memory, and declaring types. Assembly has you in all three cells. C has the language in the first cell and you in the other two. Java and C# have the language in the first two cells and you in the third. Python and JavaScript have the language in all three. A note at the bottom says the language does more of the work in the lower rows.](figures/who-does-the-work.svg)

*Figure 3. Who does three bookkeeping jobs, you or the language, as you move away from the hardware. In assembly there are no type declarations, so the programmer keeps track of what each cell means.*

**Assembly** is the lowest level you met in [the assembly chapter](/assembly-language-first-programs). Each line is one machine instruction, and you choose every register and address yourself. You have complete control, and the program runs only on the family of processors it was written for.

**C** was created in the early 1970s at Bell Labs. It has the `if`, `while` and functions of the last chapter, so you no longer pick registers. It still lets you work with memory addresses directly, through pointers.

> [!DEFINITION] Pointer
> A pointer is a variable whose value is a memory address. It tells the program where to find some other value.

In C the programmer also asks for memory when a program needs more of it and must hand that memory back when finished. Forgetting to hand it back wastes memory; handing it back too early, while some part of the program still uses it, can crash the program or quietly corrupt its data. C is fast and powerful and easy to get wrong. Operating systems are usually written in C or C++, a larger language built on C.

**Java** (from the mid-1990s) and **C#** (from the early 2000s) look much like C, with curly braces and semicolons, but they take memory management away from the programmer.

> [!DEFINITION] Garbage collector
> A garbage collector is a helper that runs alongside a program written in a language such as Java. It spots memory that no part of the program can use any more and releases it without being asked.

With a garbage collector, programs crash far less often because of memory mistakes. The price is some speed, since the collector needs time of its own to do its work.

**Python** and **JavaScript** go further still. You do not declare what type of value a variable holds, you never ask for or free memory, and there are no pointers. Python's creator, Guido van Rossum, designed it to look like the pseudocode people write on paper to plan a program. JavaScript is the language of web pages, and nearly every website uses it to respond to clicks and typing.

The same small job, adding 5 and 3, shows the difference.

| SimplePC assembly | C | Python |
|---|---|---|
| `LOAD R1, [60]` | `int a = 5;` | `a = 5` |
| `LOAD R2, [61]` | `int b = 3;` | `b = 3` |
| `ADD R3, R1, R2` | `int result = a + b;` | `result = a + b` |
| `STORE R3, [62]` | | |
| `HALT` | | |

All three end with 8 stored somewhere. The assembly version expects 5 to be waiting in address 60 and 3 in address 61, and it leaves the 8 in address 62; you chose all three addresses and all three registers. In C, the word `int` is the type: it says that the variable holds an integer, a whole number. C insists on that declaration, while Python works out the type from the value itself. Python's version is the shortest because the language does more of the bookkeeping for you.

<Quiz id="q5" />

## Compiled and interpreted languages {#compiled-interpreted}

Whatever language you write in, the processor still runs only machine code. Something must translate, and languages differ in when that translation happens.

> [!DEFINITION] Compiled language
> In a compiled language, a program called a compiler translates the whole program into machine code once, before it runs. The result is a file of machine code that the processor runs directly.

> [!DEFINITION] Interpreted language
> In an interpreted language, a helper program called an interpreter reads the program while it runs and carries out each piece as it reaches it.

The difference is like the one between a translated book and a live interpreter at a meeting. The translated book took work up front, but afterwards anyone can read it at full speed. The live interpreter needs no preparation, and you can change what you say at any moment, but every sentence waits for its translation.

C is the standard example of a compiled language. Because all the translating is done in advance, C programs run fast, but every change means compiling again before you can try it. Python is the standard example of an interpreted language. You can change a line and run the program again at once, which makes experimenting quick, but the program runs more slowly because translation is still going on while it runs. Each approach trades some speed for some flexibility.

The split is less sharp than these two examples suggest. Many modern languages mix the two approaches. Java, for instance, is compiled ahead of time into an in-between form, and a program on the user's machine translates that form into machine code while it runs. [The next chapter](/from-source-code-to-machine-code) opens up the compiler, and the chapter after it looks at interpreters and these mixed approaches.

<Quiz id="q6" />

## Why there are so many languages {#why-many}

People have created hundreds of programming languages, and thousands of programmers use dozens of them every day. A kitchen drawer explains why. A bread knife, a vegetable peeler and a ladle are each excellent at one job and poor at the others, and nobody asks which one is the best tool. Languages are the same: each was designed with some jobs in mind.

- **C and C++** are chosen when speed matters most: operating systems, the engines inside video games, and the small computers built into washing machines and cars. A game that draws 60 pictures (frames) every second has only about 16.7 thousandths of a second to compute each one.
- **Python** is chosen for readability and quick writing: analysing data, machine learning, and small programs that automate everyday chores.
- **JavaScript** runs the web. Every modern browser has a JavaScript interpreter built in.
- **Java** is common in large companies, in banking and airline booking systems, and in Android apps. Its motto was "write once, run anywhere": a Java program is compiled for the Java Virtual Machine, an imaginary computer for which a real program exists on almost every kind of machine.
- **Rust** aims for the speed of C++ together with safety. Its compiler refuses programs that contain whole families of memory mistakes, so those mistakes are caught before the program ever runs.
- **SQL** is a specialist language for asking questions of databases. Nobody writes a whole app in it.

Big programs bring a problem of their own. The software on a phone runs to tens of millions of lines, written by thousands of programmers over decades. No team could manage that without a tool to keep track of the changes.

> [!DEFINITION] Version control
> A version control system records every change made to a program's code: which lines changed, who changed them, when, and why. The best known is called git.

Version control lets many people edit the same program at the same time and then merges their changes. It lets a team go back to an older state of the code when a change turns out to be a mistake, and its history explains why any line looks the way it does.

### Choosing a language {#choosing}

For a new project, a few questions, asked in order, narrow the choice.

1. Does the program need the greatest possible speed, or direct control of hardware? Then C, C++ or Rust.
2. Is it a website? Then JavaScript, together with HTML for the structure of the pages and CSS for their look.
3. Is it about analysing data or machine learning? Then Python.
4. Is it a phone app? Then usually Swift for an iPhone, and Kotlin or Java for Android.
5. Otherwise, many languages would do the job well.

Other things weigh in too: whether good libraries (ready-made code) exist for the task, what the team already knows, and what the company has standardised on. Real projects often mix several languages. A shopping app might use JavaScript in the browser, Python on the company's computers to study what sells, and a C++ library to shrink product photos, with the pieces talking to each other through agreed interfaces. Mixing languages in this way is normal practice.

Behind all these choices sits a trade-off between three goals: speed, safety and ease of use. A language usually delivers two of them at the cost of the third. C is fast, but its memory mistakes are easy to make. Python is easy and fairly safe, but slower. Rust is fast and safe, but harder to learn. This is why experienced programmers know several languages and pick the one that fits the job.

<Quiz id="q7" />

## One line, many layers {#layers}

This series has built a computer from the bottom up. It started with [electricity and transistors](/electricity-and-the-transistor), combined transistors into [logic gates](/logic-gates-and-boolean-logic), and built memory and a processor from logic gates. The processor fetches, decodes and executes instructions billions of times per second, those instructions are machine code that assembly makes readable, and [the operating system](/what-an-operating-system-does) shares the processor, the memory and the files among programs. Programming languages are the newest layer, sitting on top of all of these.

> [!DEFINITION] Layered abstraction
> A layered design builds each level on the one below and hides that level's details from the one above. Someone working at one layer can think in its terms alone.

![Six stacked bands, top to bottom: programming language, operating system, instruction set, processor, logic gates and memory, electricity. Beside each band is what the line if temperature > 100 means at that level: the line itself; the program running as a process; the instructions CMP R1, R2 followed by JZ and JN; fetch, decode and execute; flip-flops holding the flags; and transistors switching voltages. A note at the bottom says each layer hides the one below it.](figures/layers.svg)

*Figure 4. What one line of a program becomes at each layer of the machine.*

When you write `if temperature > 100:`, you do not think about the CMP instruction, about the flip-flops that store its flags, or about the voltages on the transistors inside them. All of that still happens, every single time the line runs. The layers hide the details below them without removing them, and that is worth remembering. A program that is mysteriously slow, or a C program that crashes because of a bad pointer, often makes sense only once you look one layer down.

<Quiz id="q8" />

## Going further {#going-further}

The translator has appeared in almost every section of this chapter without being opened. [The next chapter](/from-source-code-to-machine-code) follows one line of code through a compiler and an assembler until it becomes the bits a processor runs. For the same ideas at full depth, the C series starts with [a very gentle introduction to C](/a-very-gentle-introduction-to-c), lays out arrays in memory byte by byte in [Introduction to Arrays](/introduction-to-arrays), and shows a real debugger at work in [Simple Debugging with gdb](/simple-debugging-with-gdb).
