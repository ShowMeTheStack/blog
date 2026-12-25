---
title: "Programming Languages: Variables, Decisions, Loops and Functions"
slug: "programming-languages-the-basics"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why people write programs in languages instead of assembly, how what code says can differ from what its writer meant, and the four building blocks of nearly every program: variables, decisions, loops and functions, each traced down to the SimplePC instructions it turns into."
tags: [how-computers-work, programming-languages, python, variables, conditions, loops, functions, beginners]
series: "how-computers-work"
series_order: 22
teaches: [hcw-limits-of-assembly, hcw-pseudocode, hcw-programming-language, hcw-translator, hcw-syntax-and-semantics, hcw-bug, hcw-variables-and-assignment, hcw-conditions, hcw-loops, hcw-functions-parameters-and-return]
mentions: [simplepc-machine, assembly-language, portability, operator-precedence, compare-and-jump, call-and-ret, ascii, infinite-loop]
prerequisites: [protection-deadlock-and-a-day-in-the-os, assembly-language-first-programs, risc-cisc-stacks-and-io]
merged_from: []
---

Every app on your phone, from the calculator to the camera, ends up as a long list of machine instructions like the SimplePC programs of the earlier chapters. Almost nobody writes those lists by hand any more. People write programs in a programming language, and another program turns their words into instructions. This chapter shows why that step was needed and what the common building blocks of a language look like: variables, decisions, loops and functions. For each block you will also see the SimplePC instructions it becomes, so you can check that it is made of instructions you already know.

## The trouble with assembly {#trouble-with-assembly}

A small shop counts its customers every day. After ten days the owner wants to know the count on the busiest day, which means finding the largest of ten numbers. A person does this by scanning the list. You remember the first number as the biggest so far. Then you look at each of the other numbers in turn, and whenever one is bigger than the one you are remembering, you remember it instead. When you reach the end of the list, the number in your head is the answer.

That plan fits in five short lines, shown at the top of Figure 1. They are written in **pseudocode**.

> [!DEFINITION] Pseudocode
> A way of writing down the steps of a program for people to read. It has the shape of real code, with steps, indentation and conditions, but it uses plain words, and no machine ever runs it.

Now the same plan in SimplePC assembly, from [the assembly language chapter](/assembly-language-first-programs). The ten counts sit in memory cells 40 to 49, and the answer should go into cell 50. Register R1 holds the biggest number so far. For each of the other nine numbers the program needs four instructions:

| Instruction | What it does |
|---|---|
| `LOAD R2, [41]` | Bring the next number into R2. |
| `CMP R2, R1` | Compare it with the biggest so far. The negative flag is set if it is smaller. |
| `JN skip1` | If it is smaller, jump over the next line. |
| `LOAD R1, [41]` | Otherwise it becomes the new biggest so far. |

The label `skip1` marks the instruction just after this group, the first line of the group for the next number. The program starts with one `LOAD R1, [40]` for the first number and ends with `STORE R1, [50]` and `HALT`. Nine groups of 4 plus those 3 instructions make 39 instructions to say what the pseudocode says in five lines.

![Two boxes, one above the other. The top box, labelled pseudocode, has five lines: set biggest to the first number; for each number in the list; if the number is bigger than biggest; set biggest to that number; show biggest. An arrow labelled "the same plan in SimplePC" points down to the bottom box, labelled SimplePC assembly, which lists LOAD R1, [40], then the four lines for the second number (LOAD R2, [41], CMP R2, R1, JN skip1, LOAD R1, [41]), then the four lines for the third number, then a gap marked "7 more groups of 4 lines", then STORE R1, [50] and HALT. A bracket at the side says 39 instructions in all.](figures/plan-vs-assembly.svg)

*Figure 1. The same plan, as five lines of pseudocode and as 39 SimplePC instructions.*

Writing 39 instructions is slow, but the bigger problem is that every one of them has to be exactly right. Suppose you type `LOAD R1, [42]` instead of `LOAD R1, [41]` in the first group, a single wrong digit. The program still runs to the end without any complaint. With the counts 7, 31, 12, 4, 26, 19, 3, 28, 15 and 10, the right answer is 31, but this program stores 28 in cell 50. A wrong jump target is just as quiet and can be worse: a jump back to the wrong line can send the program round in a circle that never ends. The CPU cannot tell you that you made a mistake, because it has no idea what you meant.

There is a second problem. An assembly program is written for one particular instruction set. The chip in most phones uses the ARM instruction set, while most Windows laptops and desktop PCs use the x86 instruction set. Their instructions have different names, different registers and different bit patterns, so an ARM program means nothing to an x86 processor, and the other way round. To move a program from one family of CPUs to the other, you have to write it again from the beginning.

So assembly has two drawbacks. It is slow and error-prone to write, and the result runs on only one family of CPUs.

<Quiz id="q1" />

## A language that says what you mean {#the-idea}

The way out is to write programs in a form close to how people think, and let a program do the translating. Think of sending a letter by telegraph. You could spell every word out yourself in Morse code, or you could write the letter in ordinary words and hand it to an operator who knows Morse. Assembly is the first way; a programming language is the second.

> [!DEFINITION] Programming language
> A precise written notation for telling a computer what to do. It is designed to be close to the way people describe a task, and it spares the writer from choosing registers, memory addresses and jump targets by hand.

The snippets in this chapter are in Python, a language often taught first because it reads almost like plain English. The shop's busiest-day program takes six lines in Python:

```python id="busiest-day"
numbers = [7, 31, 12, 4, 26, 19, 3, 28, 15, 10]
biggest = numbers[0]
for n in numbers:
    if n > biggest:
        biggest = n
print(biggest)
```

It prints 31. The first line puts the ten counts into a list called `numbers`. Python counts the positions in a list from 0, so `numbers[0]` is the first count. The line starting with `for` repeats the indented lines below it once for each number in the list, and `print` shows a value on the screen. Apart from the punctuation, the program is the pseudocode. You do not say which register holds the biggest number or which cell holds the answer.

A CPU still understands only machine code, the binary patterns of its own instruction set. So something must stand between the program and the CPU.

> [!DEFINITION] Translator
> A program that bridges the gap between code in a programming language and the machine code of a particular CPU. A **compiler** translates the whole program into machine code before it runs; an **interpreter** reads the program and carries it out step by step. The next chapters explain both.

You have met a small translator already: the assembler turns each line of assembly into one machine instruction. A language goes much further. One line of a language can become many instructions, and the translator chooses the registers, addresses and labels itself. The translator also takes care of the second problem. The same Python program can be translated for an ARM phone by one translator and for an x86 laptop by another, and you write it only once.

![A diagram read from top to bottom. A box labelled 'Your program (Python)' holds the busiest-day lines. Two arrows leave it. The left arrow goes to a box 'translator for ARM', then to a box 'ARM machine code, runs on ARM chips', and on to a phone. The right arrow goes to a box 'translator for x86', then to a box 'x86 machine code, runs on x86 chips', and on to a laptop.](figures/one-program-two-cpus.svg)

*Figure 2. One program, two translators, two kinds of machine code.*

## Syntax and semantics {#syntax-semantics}

Type 2 + 3 × 4 into a calculator app and it shows 14. If you worked from left to right you would get 20, because 2 + 3 is 5 and 5 × 4 is 20. The calculator follows the rule from school arithmetic that multiplication comes before addition, so it works out 3 × 4 = 12 first and then 2 + 12 = 14. You typed exactly what you typed; what it means is fixed by the rules. That gap between what you wrote and what you meant is where most programming mistakes live.

Every language has two sets of rules.

> [!DEFINITION] Syntax and semantics
> The **syntax** of a language is its grammar: the rules for arranging words, symbols and punctuation so that a translator can read the code at all. The **semantics** is the meaning of the code: the effect it has when the computer carries it out.

English has syntax and semantics too, but it allows a grammatical sentence to have more than one meaning. "I saw the man with the telescope" can mean that you used a telescope to see him, or that the man you saw was carrying a telescope. Programming languages are designed so that this cannot happen. Every program that follows the syntax has exactly one meaning, so the computer never has to guess.

That does not stop you from writing something with the wrong meaning. Suppose you want the average of three test marks, 6, 9 and 12. The average is their total divided by 3:

```python id="average"
a = 6
b = 9
c = 12
print(a + b + c / 3)
print((a + b + c) / 3)
```

The first `print` shows 19.0 and the second shows 9.0. In the first line only `c` is divided by 3, because division, like multiplication, comes before addition: the computer works out 12 / 3 = 4 and then 6 + 9 + 4 = 19. The brackets in the second line make the addition happen first, which gives the real average, 27 / 3 = 9. Python always shows the result of a division with a decimal point, so both answers come out as decimals. Both lines are perfectly good Python. Only one of them says what you meant.

> [!DEFINITION] Bug
> A mistake in a program that makes it crash, freeze or give a wrong answer. A bug is in the instructions; the hardware carried them out exactly as written.

The translator checks the syntax for you. If you leave out a bracket or write `print(a +)`, it refuses to run the program and points to the line. It cannot check the semantics, because it does not know what you intended. A program that runs without errors can still be wrong, and finding out whether it is right means testing it against answers you have worked out another way.

<Quiz id="q2" />

<Quiz id="q3" />

## Variables: names for data {#variables}

In the assembly version of the busiest-day program, you had to remember that R1 meant "biggest so far" and that cell 50 meant "the answer". In a program with hundreds of values, keeping track of what every register and address means is hopeless. A language lets you give each value a name.

> [!DEFINITION] Variable
> A named place that holds a value. The program refers to the value by its name; the translator decides where in the machine the value actually lives.

Think of jars on a kitchen shelf. The label on a jar is the variable's name, what is inside is its value, and the place on the shelf is the memory address. You choose the labels and the contents. The translator chooses the shelf space, and you do not need to know which space it picked. A program might set up four variables like this: `age = 25`, `score = 0`, `level = 3` and `name = "Asha"`. The quotation marks show that the value of `name` is a piece of text.

The value in a variable can change while the program runs, and the `=` sign is how you change it. In a program, `=` means "store this value under this name". It does not claim that two things are equal.

```python id="score"
score = 0
score = score + 10
score = score + 5
print(score)
```

The program prints 15. Read as algebra, the line `score = score + 10` would be nonsense, since no number equals itself plus 10. Read as an instruction it is simple: take the current value of `score`, add 10, and store the result back under the same name.

| Line | What happens | `score` afterwards |
|---|---|---|
| `score = 0` | store 0 | 0 |
| `score = score + 10` | read 0, add 10, store | 10 |
| `score = score + 5` | read 10, add 5, store | 15 |

To translate a variable, the translator keeps an address book: a list of every variable name and the memory cell it picked for it. Suppose it puts `age` in cell 40, `score` in cell 41 and `level` in cell 42. Then `age = 25` becomes two SimplePC instructions, `LOAD R1, #25` followed by `STORE R1, [40]`: put the number 25 into a register, then copy it into the cell the address book gives for `age`. As in [the instruction set chapter](/instruction-sets-and-machine-code), `#25` means the number 25 itself and `[40]` means memory cell 40.

For `score = score + 10`, the translator looks up `score`, finds cell 41, and writes four instructions:

| Instruction | What it does |
|---|---|
| `LOAD R1, [41]` | Read the current score. |
| `LOAD R2, #10` | Put the number 10 into R2. |
| `ADD R1, R1, R2` | Add them. |
| `STORE R1, [41]` | Store the new score back in its cell. |

SimplePC's `ADD` can only add two registers, which is why the 10 has to go into a register first. Starting from a score of 0, cell 41 holds 10 after these four instructions.

Text needs more room than a number. The name "Asha" has four letters, and each letter is stored as its character code, as in [the chapter on text and images](/bytes-hex-text-and-images): A is 65, s is 115, h is 104 and a is 97. Those four codes go into four cells next to each other, here cells 50 to 53. The cell for `name` itself, cell 43, does not hold the letters. It holds 50, the address where the text begins. A value that tells you where to find the real data is called a **reference**. The language also records how long the text is, so that the program knows where it ends.

![Two columns joined by arrows. The left column lists four lines of a program: age = 25, score = 0, level = 3 and name = "Asha". The right column is a strip of memory cells with their addresses. Cell 40 holds 25, cell 41 holds 0, cell 42 holds 3 and cell 43 holds 50. Further down, cells 50, 51, 52 and 53 hold 65, 115, 104 and 97, with the letters A, s, h and a written beside them. An arrow runs from each program line to its cell, and an arrow labelled "points to" runs from cell 43 down to cell 50.](figures/variables-in-memory.svg)

*Figure 3. Each variable gets a cell chosen by the translator. The cell for name holds the address where its letters begin.*

> [!DEEPER] Going deeper
> Using `=` for "store" confuses many beginners, and some languages chose other symbols to avoid it. Pascal writes assignment as `:=` and keeps `=` for comparing two values. R usually writes `<-`, an arrow that points from the value to the name. Python, C and Java use `=` for storing and a double `==` for asking whether two values are equal, so `score == 15` is a question that is either true or false, while `score = 15` changes the score.

<Quiz id="q4" />

## Conditions: making decisions {#conditions}

A program that always does the same thing is not much use. A thermostat switches the heating on only when the room is cold, a game ends only when you run out of lives, and a phone lets you in only when the code you type matches. Programs decide with **conditions**.

```python id="too-hot"
temperature = 105
if temperature > 100:
    print("Too hot! Switching on the fan.")
else:
    print("Temperature is fine.")
```

With a temperature of 105 the program prints "Too hot! Switching on the fan." Change the first line to 90 and it prints "Temperature is fine."

> [!DEFINITION] Condition
> A test that is either true or false, used to choose what a program does next. In an `if` statement, the indented lines under `if` run when the test is true, and the lines under `else` run when it is false.

Tests can compare values in several ways: `>` (greater than), `<` (less than), `>=` (greater than or equal), `<=` (less than or equal), `==` (equal) and `!=` (not equal).

At the level of the CPU, a decision is a comparison followed by conditional jumps, the `CMP`, `JZ` and `JN` instructions of SimplePC. The translator puts `temperature` in cell 40 and the limit 100 in cell 41. The 100 has to live in memory because a SimplePC instruction can only hold numbers up to 63. Printing a whole sentence would take many more instructions, so in this sketch the program sends the number 1 to the screen for "too hot" and 0 for "fine", through SimplePC's output address 63:

| Instruction | What it does |
|---|---|
| `LOAD R1, [40]` | Bring in the temperature. |
| `LOAD R2, [41]` | Bring in the limit, 100. |
| `CMP R1, R2` | Work out temperature − 100 and set the flags. |
| `JZ fine` | If they are equal, it is not too hot. |
| `JN fine` | If the temperature is smaller, it is not too hot. |
| `LOAD R3, #1` | Too hot: put 1 into R3, |
| `STORE R3, [63]` | and show it. |
| `JMP done` | Skip over the "fine" part. |
| `fine: LOAD R3, #0` | Fine: put 0 into R3, |
| `STORE R3, [63]` | and show it. |
| `done: HALT` | Stop. |

The five lines of Python have become 11 instructions. Look at the two jumps in the middle. `CMP` sets the zero flag when the two values are equal and the negative flag when the first is smaller. There is no flag for "greater", so the program tests the other two cases. A temperature is greater than 100 exactly when it is neither equal to 100 nor smaller than 100. `JZ` sends the equal case to `fine`, `JN` sends the smaller case there, and only a temperature that is really greater falls through to the "too hot" lines. The table runs the program for three temperatures: 100 is caught by `JZ`, 95 by `JN`, and 105 is caught by neither.

| Temperature | Minus 100 | Flag | Shown |
|---|---|---|---|
| 105 | 5 | none | 1 |
| 100 | 0 | zero | 0 |
| 95 | −5 | negative | 0 |

The equal case is the one people forget. Leave out the `JZ` line and a temperature of exactly 100 would be reported as too hot, although the condition says "greater than 100". A translator produces both jumps every time it translates a greater-than test, and it fills in the jump targets itself. Real processors usually have a single "jump if greater" instruction, so on them this test takes one jump instead of two.

Every `if` in every program you use ends up as a compare and a jump: checking a password, noticing that two characters in a game have collided, or asking "Are you sure you want to delete this?".

<Quiz id="q5" />

## Loops: doing it again {#loops}

Programs repeat things all the time: send each photo in an album, check each email for spam, redraw the screen again and again. In assembly you repeated work by jumping back to an earlier instruction. A language gives you **loops**.

```python id="count-while"
count = 1
while count <= 5:
    print(count)
    count = count + 1
```

This prints 1, 2, 3, 4 and 5, each on its own line. The word `while` means "keep repeating the indented lines as long as the test is true". After it prints 5, the last line raises `count` to 6. The test `count <= 5` is now false, so the loop stops.

> [!DEFINITION] Loop
> A part of a program that repeats a group of lines. A **while loop** repeats them for as long as a condition stays true; a **for loop** repeats them a set number of times, or once for each item in a list.

The line `count = count + 1` matters. Without it, `count` would stay 1 forever, the test would always be true, and the program would print 1 without end. Something inside a while loop must eventually make its condition false.

Counting is so common that languages have a shorter form for it:

```python id="count-for"
for count in range(1, 6):
    print(count)
```

It prints the same five numbers. In Python, `range(1, 6)` means the whole numbers from 1 up to 6, leaving out the 6 itself. The `for` line bundles three things that the while loop spread over three lines: where the count starts, when it stops, and how it moves on each time round.

A loop much like the counting program from [the assembly language chapter](/assembly-language-first-programs) is what the while loop turns into. R1 holds `count`, R2 holds the limit 5 and R3 holds the step 1:

| Instruction | What it does |
|---|---|
| `LOAD R1, #1` | `count = 1` |
| `LOAD R2, #5` | The limit. |
| `LOAD R3, #1` | The step. |
| `loop: CMP R2, R1` | Work out 5 − count. |
| `JN done` | If it is negative, count is past 5: leave the loop. |
| `STORE R1, [63]` | Show count. |
| `ADD R1, R1, R3` | `count = count + 1` |
| `JMP loop` | Go back to the test. |
| `done: HALT` | Stop. |

The test `count <= 5` needs only one jump here. "count is at most 5" is the same as "5 minus count is not negative", so the translator compares 5 with `count`, in that order, and leaves the loop when the negative flag is set. The `JMP loop` at the bottom is what makes the loop. When the program runs, the `CMP` line runs 6 times: five times it finds `count` at most 5, and the sixth time `count` is 6, so `JN` jumps to `done`. The `JMP loop` line runs 5 times.

While loops, for loops and loops over the items of a list all become the same thing for the CPU: a compare, a conditional jump out, and a jump back. The different kinds exist because each one is the clearest way for a person to write a particular kind of repetition.

Change two of the instructions so that the program shows 1, 3, 5, 7 and 9. How many times does `CMP` run now, and what is in R1 when the program stops?

> [!SOLUTION] Show solution
> 1. The numbers go up by 2, so the step changes: `LOAD R3, #2`.
> 2. The last number shown is 9, so the limit changes: `LOAD R2, #9`.
> 3. Trace R1: it is 1, 3, 5, 7 and 9 at the five tests that pass, and the program shows each of those values. After 9 it becomes 11.
> 4. At the sixth test, 9 − 11 is negative, so `JN done` jumps out. `CMP` has run 6 times, and R1 holds 11 when the program stops.

<Quiz id="q6" />

## Functions: recipes you can reuse {#functions}

A cookbook writes out the recipe for pizza dough once. The margherita, the mushroom pizza and the calzone pages each say "make one batch of dough" instead of copying out all the steps again. Programs use the same idea.

```python id="greet"
def greet(person):
    print("Hello, " + person + "!")

greet("Asha")
greet("Ben")
greet("Chen")
```

The lines starting with `def` **define** a function called `greet`: they write the recipe down, but nothing happens yet. Each of the last three lines **calls** the function, which means following the recipe. The program prints "Hello, Asha!", "Hello, Ben!" and "Hello, Chen!". Inside the function, `+` joins pieces of text together.

> [!DEFINITION] Function
> A named group of lines that does one job and can be used again and again. A function can take inputs, and it can hand back a result.

A function can also hand back an answer. This one works out the floor area of a rectangular room:

```python id="area"
def area(width, height):
    return width * height

print(area(4, 5))
print(area(6, 9))
```

It prints 20 and 54: a bedroom 4 metres by 5 metres has 20 square metres of floor, and a living room 6 metres by 9 metres has 54. In Python `*` means multiply. Three words describe how values go in and out.

> [!DEFINITION] Parameter, argument and return value
> A **parameter** is a name for an input, written in the function's definition: `width` and `height` here. An **argument** is the actual value passed in a particular call: 4 and 5 in the first call. The **return value** is the result the function hands back; the word `return` ends the function and sends that value to the place it was called from.

A memory aid: parameters are the blanks on a form, and arguments are what someone writes in the blanks.

Functions are how big programs stay manageable. A program of thousands of lines is split into many small functions, each with a clear name, clear inputs and a clear result. Each one can be understood and tested on its own, and fixing a mistake inside `area` fixes it for every place that uses it.

When a program calls a function, the CPU takes a detour. It remembers where it was, jumps to the first line of the function, runs the function's lines, and then jumps back to exactly the place it left, carrying the result with it. The program then carries on with the next line as if the call were a single step.

![Two columns, labelled main program and function area, with two rows. In the first row, the main-program line print(area(4, 5)) sends an arrow labelled call across to the function, where width is 4, height is 5 and the function works out return 4 × 5. An arrow labelled return 20 comes back to the same main-program line. A dashed arrow leads down to the second row, where print(area(6, 9)) calls the function with width 6 and height 9 and an arrow labelled return 54 comes back.](figures/function-call-detour.svg)

*Figure 4. Each call is a detour into the function and back to the same place, carrying the return value.*

Programs make calls like this constantly, so processor designers build the detour into the hardware. Most real instruction sets have a call instruction, which remembers the place to come back to and jumps into the function, and a return instruction, which jumps back to the remembered place. On x86 processors they are named `CALL` and `RET`. As [the chapter on stacks and function calls](/risc-cisc-stacks-and-io) showed, SimplePC has neither, and it can only imitate a call clumsily with ordinary jumps. A translator for a real processor usually turns each call in your program into a call instruction and each `return` into a return instruction, with a few more instructions around them to pass the arguments and the result.

<Quiz id="q7" />

<Quiz id="q8" />

## Going further {#going-further}

The next chapter, [Data Structures, Bugs and the Many Kinds of Languages](/data-structures-bugs-and-kinds-of-languages), puts these building blocks to work on lists and tables of data, shows how programmers track down bugs, and compares the many languages in use today. To learn a real language at a programmer's pace, [A Very Gentle Introduction to C](/a-very-gentle-introduction-to-c) covers variables, decisions, loops and functions in C, and [Control Flow and Methods in Java](/java-control-flow-and-methods) does the same for Java.
