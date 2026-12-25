---
title: "Libraries, Linkers, Loaders, Interpreters and JIT"
slug: "linkers-loaders-and-interpreters"
date: "2026-12-24"
updated: "2026-12-24"
description: "Where the missing pieces of a program come from, how the linker joins them into one executable, how the loader puts it in memory and starts it, and how interpreters and just-in-time compilers run programs by a different route."
tags: [how-computers-work, libraries, linker, static-linking, dynamic-linking, loader, interpreter, jit, bytecode]
series: "how-computers-work"
series_order: 25
teaches: [hcw-libraries, hcw-linker, hcw-unresolved-reference, hcw-static-and-dynamic-linking, hcw-loader, hcw-program-memory-layout, hcw-interpreter, hcw-jit-compilation, hcw-bytecode, hcw-build-pipeline]
mentions: [linking-overview, loaders-linkers, linker-errors, dynamic-loader-ld-so, compilation-vs-interpretation, jit]
prerequisites: [from-source-code-to-machine-code, data-structures-bugs-and-kinds-of-languages, what-an-operating-system-does]
merged_from: []
---

The previous chapter, [from source code to machine code](/from-source-code-to-machine-code), ended with an object file: real machine code, nearly ready to run, with a few holes in it. A call to print sat in it as a placeholder, because the code that puts letters on the screen lived somewhere else. This chapter follows that file the rest of the way. It shows where the missing code comes from, how a tool called the linker fills the holes, and how the operating system copies the finished program into memory and starts it. It then looks at two other ways to run a program, interpreters and just-in-time compilers, and ends by taking one small program through every stage, from the keyboard to the screen.

## Libraries: code someone else already wrote {#libraries}

Think about everything that has to happen to show one number on the screen. Something must turn the number 30 into the two characters 3 and 0, look up the shape of each character in a font, work out which pixels should light up and where, and then ask the operating system, which is in charge of the screen, to change those pixels. That is a lot of careful work, and nearly every program needs it. If every programmer had to write it again from scratch, nobody would ever finish an app.

So programmers share. People who know screens and fonts well write the printing code once, it is translated into machine code once, and then everyone else reuses it.

> [!DEFINITION] Library
> A collection of code that someone has already written and already translated into machine code, ready for other programs to use. A program uses a library by calling its functions by name, for example print.

A library works like the ready-made parts a builder buys. Nobody building a house makes their own door hinges, light switches or taps. Those come from a shop, made and tested by someone else, and the builder fits them in. Your program supplies the part that is special to it, and libraries supply the common parts.

Each language ships with its own **standard library**, which covers everyday needs: reading and writing text and files, mathematics such as square roots, working with words and dates, and more. Beyond the standard library there are thousands of other libraries that people share freely or sell, for drawing graphics, sending data over a network, playing sound, reading photos and almost anything else you can name.

What is a library, physically? The previous chapter described an object file as machine code plus a list of the names it provides and the names it still needs. A library is simply one or more of these object files bundled together into a single file. An input-and-output library might hold one object file for print and another for read; a maths library might hold one for square roots and one for absolute values. Because each piece is an ordinary object file, each one still carries its own lists of names provided and names needed, the tabs and slots of the jigsaw picture from the previous chapter.

<Quiz id="q1" />

## The linker: joining the pieces {#linker}

After the compiler and the assembler have done their work, you have your own object file and, somewhere on the computer, libraries full of other object files. None of these can run by itself. Your file calls print but does not contain it. The library contains print but has no main, so it has no starting point. Something has to join them.

> [!DEFINITION] Linker
> The tool that takes object files and libraries, matches every name that one piece needs with the piece that provides it, fills in the real addresses, and writes out one complete program file, called the **executable**. The work it does is called **linking**.

The linker's central puzzle is a missing number. In your object file, the call to print reads CALL ????. The assembler knew that an address belonged there but could not know which one, because print's code was not in your file and nobody had yet decided where in memory it would sit. The linker is the tool that decides where every piece goes, so it is the first one able to work out the number and write it in.

### A linking example {#link-example}

Take a small game on a made-up machine where every address holds one byte, and where the linker places programs starting at address 1000. The game's own code is one object file, game.o.

- game.o is 60 bytes long. It provides main, which starts at byte 0 of the file, and compute, which starts at byte 40. It needs print.
- Inside main are two calls. One reads CALL 40, which means "go to byte 40 of this file", where compute begins. The other reads CALL ????, the placeholder for print.

Two libraries are on hand. The input-and-output library holds print.o (30 bytes, provides print) and read.o (25 bytes, provides read). The maths library holds sqrt.o (20 bytes, provides square root) and abs.o (15 bytes, provides absolute value).

The linker works in five steps.

1. **Collect.** It gathers everything it was given: game.o and the two libraries.
2. **Resolve.** For every name some piece needs, it finds a piece that provides it. game.o needs print, and print.o provides it, so print.o joins the program. Nothing needs read, square root or absolute value, so those three pieces stay in their libraries.
3. **Patch.** It writes the real address into every placeholder, and into every address that changes when a piece moves.
4. **Combine.** It joins the chosen pieces one after another into a single block of code, adjusting addresses so that no two pieces overlap.
5. **Output.** It writes the block to a file, the executable, together with a note of where the program starts.

Steps 3 and 4 depend on each other: the linker cannot write print's address until it has decided where print will sit. A real linker therefore plans the layout first and patches second, so the two steps are really two halves of one job. The layout for the game comes out as follows.

| Name | In piece | Final address |
|---|---|---|
| main | game.o, placed from 1000 | 1000 |
| compute | game.o | 1040 |
| print | print.o, placed from 1060 | 1060 |

With the layout fixed, the patching is plain arithmetic. game.o's call CALL 40 meant byte 40 of game.o, and that byte now sits at address $1000 + 40 = 1040$, so the call becomes CALL 1040. print.o starts right where game.o ends, at $1000 + 60 = 1060$, so the placeholder CALL ???? becomes CALL 1060. The executable is $60 + 30 = 90$ bytes long and fills addresses 1000 to 1089. Its starting point, called the **entry point**, is main at 1000.

![Three boxes on the left: game.o, which provides main and compute and needs print; the input-and-output library holding print.o and read.o; and the maths library holding sqrt.o and abs.o. Arrows from game.o and from the input-and-output library lead into a box labelled linker; the maths library is greyed out with no arrow because nothing from it is needed. Only print.o is chosen from the libraries. On the right, the executable is drawn as a column: game.o from address 1000, with main at 1000 and compute at 1040, then print.o from 1060, ending at 1089. Two patched calls are listed: CALL 40 became CALL 1040, and CALL ???? became CALL 1060.](figures/link-example.svg)

*Figure 1. Linking the game. The linker takes only the library piece the program needs, lays the pieces end to end from address 1000, and rewrites both calls with final addresses.*

In the jigsaw picture, every slot is now filled. One tab is left open on purpose: main. It is the place where the program begins, and the loader, which you will meet shortly, uses it to start the program.

### When a piece is missing {#unresolved}

Suppose you mistype print as prnt. A compiler often works on one file at a time, so when it meets a call to prnt it has no way to know whether some other file will provide a function by that name. It leaves a placeholder, as it would for print. The linker is the first tool that looks at all the pieces together. It searches every object file and every library for something that provides prnt, finds nothing, and stops with an error. On many systems the message reads something like "undefined reference to prnt".

> [!DEFINITION] Unresolved reference error
> A linker error that means a piece of the program needs a name that no piece provides. It is also called an undefined reference or, simply, a linker error.

This is one of the most common errors programmers meet. When it appears, check the spelling of the name first, and then check that the linker was told about the library that holds the function.

Libraries also explain how a program reaches the operating system. print does not touch the screen itself. It prepares the characters and then makes a **system call** (from [files and system calls](/files-system-calls-and-devices)), asking the operating system to do the part that only the operating system is allowed to do. Many library functions are thin wrappers of this kind. The chain runs from your code to the library, and from the library to the operating system.

> [!EXAMPLE] Link it by hand
> A shopping program has one object file, shop.o, that is 80 bytes long. It provides main at byte 0 and total at byte 50, and it needs tax. Inside main are the calls CALL 50 and CALL ????. A tax library holds tax.o (20 bytes, provides tax) and refund.o (35 bytes, provides refund). The linker places shop.o at address 2000. Which pieces go into the executable, what do the two calls become, and which addresses does the executable fill?

> [!SOLUTION] Show solution
> 1. Resolve: shop.o needs only tax, so tax.o joins; refund.o stays in the library.
> 2. Lay out: shop.o fills addresses from 2000, so main is at 2000 and total is at $2000 + 50 = 2050$.
> 3. tax.o starts where shop.o ends, at $2000 + 80 = 2080$.
> 4. Patch: CALL 50 becomes CALL 2050, and CALL ???? becomes CALL 2080.
> 5. The executable is $80 + 20 = 100$ bytes long, fills addresses 2000 to 2099, and starts at main, 2000.

<Quiz id="q2" />

## Static and dynamic linking {#static-dynamic}

In the game example the linker copied print.o into the executable. That is one of two ways to use a library.

> [!DEFINITION] Static linking
> The linker copies the library code a program uses into the executable itself. The finished file carries everything it needs.

> [!DEFINITION] Dynamic linking
> The linker leaves the library code out and writes a note in the executable instead, such as "this program needs print from the input-and-output library". When the program starts, the operating system locates that library (known as a **shared library**, or dynamic library) and hooks the program up to it.

A statically linked program is bigger, but it stands on its own. You can copy it to another computer with the same kind of processor and operating system, and it runs there even if the libraries it used are not installed.

A dynamically linked program is smaller, and dynamic linking saves space twice over. The library sits on disk once instead of inside every program, and when several programs that use it are running, the operating system keeps a single copy of it in RAM that all of them share. Suppose 10 apps each use 2 MB of the same text-drawing library. Linked statically, there are 10 copies, $10 \times 2 = 20$ MB on disk, and the same 20 MB in memory when all of them run. Linked dynamically, there is one 2 MB copy, a saving of $20 - 2 = 18$ MB. Ten programs that all call print share one print in memory. There is a further benefit: when the library's authors fix a bug, one update to the shared library fixes it for every program that uses it.

![Two panels side by side. On the left, labelled static linking, three tall executable boxes for App A, App B and App C each contain their own shaded copy of the library. On the right, labelled dynamic linking, three short executable boxes each contain only a small note saying needs library, and dashed arrows run from each note to a single shared library box on disk.](figures/static-dynamic.svg)

*Figure 2. Static linking puts a copy of the library inside every program. Dynamic linking leaves a note, and every program connects to one shared copy when it starts.*

The price of dynamic linking is that the program now depends on something outside itself. If the shared library is missing, or if a different version is installed than the one the program expects, the program cannot start, or misbehaves. On Windows, shared libraries are called DLLs (dynamic-link libraries), and the tangle of programs needing different, clashing versions of the same DLL became known as "DLL hell". The general name is a **dependency conflict**.

| | Static linking | Dynamic linking |
|---|---|---|
| Size of the executable | larger: library code inside | smaller: only a note |
| Copies in memory when many programs run | one per program | one shared copy |
| Runs on a computer without the library | yes | no |
| A library bug fix reaches the program | only after relinking | after one library update |
| Risk of a missing or wrong library version | none | yes |

Your phone relies heavily on dynamic linking. Hundreds of apps on it share the system's libraries for drawing text, showing images, playing audio and using the network. Each app's download stays smaller, and the phone keeps one copy of each library in memory.

<Quiz id="q3" />

## The loader: from file to running program {#loader}

An executable sitting in storage is not running. To the computer it is just data, no different from a photo or a song. The CPU fetches instructions only from RAM ([registers, addresses and RAM](/registers-addresses-and-ram)), so before anything can happen, someone has to copy the program into RAM, prepare the memory it will need, and point the CPU at its first instruction.

A play in a theatre makes a good picture. The script in a drawer is not a performance. Before the curtain rises, the stage crew sets up the stage, puts every prop where it belongs, and makes sure the actor knows the first line. The operating system has a stage crew of its own.

> [!DEFINITION] Loader
> The piece of the operating system that takes an executable file from storage, copies its instructions into RAM, sets up the memory the program needs while it runs, and sets the program counter to the program's first instruction.

In the picture, the space in RAM is the stage, the prepared memory areas are the props, and setting the program counter is the cue for line one. When you tap an app's icon, the steps run in this order.

1. The operating system notices the tap and works out which app it belongs to.
2. The loader finds that app's executable file in storage.
3. It copies the program's instructions, and the starting values of its data, into RAM.
4. It sets up the memory areas the program will use while it runs.
5. It sets the program counter (PC) to the entry point, the first instruction to run.
6. The CPU starts its fetch-decode-execute cycle from there.
7. The app appears on your screen.

For a dynamically linked program, step 3 includes one more task: the loader reads the program's notes, finds each shared library it asks for, and connects the calls to it.

The memory the loader sets up has four main areas.

- **Instructions**: the program's machine code.
- **Global variables**: values that the whole program uses for its whole run, such as a game's high score.
- **The stack**: room for function calls. Each call gets space for its own local values and the place to return to, as you saw in [stacks and function calls](/risc-cisc-stacks-and-io).
- **The heap**: memory the program asks for while it runs, when it cannot know in advance how much it will need, for example to hold a photo the user picks.

For the game from the linking example, the loader copies the 90 bytes of the executable into addresses 1000 to 1089 and sets the PC to 1000, where main begins. You might wonder what happens if another program also wants address 1000. Each program gets its own private set of addresses, the virtual memory you met in [what an operating system does](/what-an-operating-system-does), so the two never collide.

![On the left, a storage box holds a file named game. A thick arrow labelled loader leads to a tall RAM box on the right with four areas from top to bottom: instructions from address 1000 to 1089, global variables, the stack, and the heap. A box labelled PC holding 1000 has an arrow pointing at the first instruction.](figures/loader-memory.svg)

*Figure 3. The loader copies the game's instructions into RAM, prepares the areas for global variables, the stack and the heap, and points the PC at main.*

Once the PC is set, the CPU takes over and runs billions of instructions every second. The short pause while an app's icon bounces or its splash screen shows is mostly the loader at work: reading the file from storage, copying it, and connecting the shared libraries it needs.

> [!DEEPER] Going deeper
> Real loaders are lazier than the seven steps suggest. Instead of copying a whole executable at once, the operating system usually maps the file into the program's virtual addresses and copies each page from storage only when the program first touches it, so a large program starts quickly and parts it never uses are never read. Many systems also place the program and its libraries at a different, randomly chosen address on every run, which makes some attacks harder. For that to work, the code is built so that it runs correctly wherever it lands, and the dynamic linker fills in a small table of library addresses, at load time or the first time each function is called, instead of patching every call.

<Quiz id="q4" />

## Interpreters: running source code directly {#interpreters}

Everything so far follows the compiled route: translate the whole program into machine code first, then run it. In [the many kinds of languages](/data-structures-bugs-and-kinds-of-languages) you met the other main route.

> [!DEFINITION] Interpreter
> A program that reads source code and carries it out directly, in the simplest case one line at a time, without first translating the whole program into machine code.

An interpreter is itself an ordinary compiled program: machine code that the CPU runs, whose job is to read your program and do what it says. When you run a Python program, the Python interpreter reads the first line, carries it out, moves on to the second line, carries that out, and so on. In this simple picture there is no separate compile step, no object file and no linker.

The difference is like the one between a translated book and a live interpreter at a meeting. The book's translator does all the work once, before anyone reads it, and every reader afterwards reads quickly in their own language. The live interpreter translates each sentence as it is spoken, every time, which is slower but needs no preparation.

It helps to sort the work by when it happens. **Compile time** is when translation happens; **run time** is when the program actually runs. For a compiled program, the compiler, the assembler and the linker do their work once, at compile time, and every later run only loads and executes. For an interpreted program, all of the work happens at run time, and it happens again on every run.

![Three horizontal timelines. The compiled row shows one compile-once segment, marked compile time, followed by three segments that each load and run, marked run time, each run. The interpreted row alternates read and do segments, all at run time, on every run. The JIT row starts like the interpreted row and then, at a point marked hot code found, a JIT compile step produces native code, and the rest of the row runs native code.](figures/three-routes.svg)

*Figure 4. Three routes to a running program. A compiler translates everything before the first run, an interpreter translates as it goes on every run, and a JIT starts interpreting and compiles the busy parts while the program runs.*

Each route has its strengths.

| | Compiled | Interpreted |
|---|---|---|
| Speed when running | faster: the CPU runs the program's own machine code (called native code) with no middleman | slower: the interpreter works out each step as it goes |
| Speed of trying a change | slower: translate again, then run | faster: edit and run at once |
| Moving to a different kind of CPU | translate again for each CPU type | runs wherever the interpreter runs |

Machine code belongs to one family of processor. Most phones use ARM processors and many laptops use x86 processors, and a program compiled for one will not run on the other until it is compiled again. An interpreted program needs no change: it runs on any machine that has the interpreter.

Because of these strengths, programs where speed matters most, such as games, operating systems and web browsers, are usually compiled. Work where quick changes matter more, such as small scripts, data analysis and learning to program, is often done in interpreted languages. Neither route is better in general; each suits different jobs.

<Quiz id="q5" />

## Just-in-time compilation {#jit}

Programs spend their time very unevenly. Most of a program's code runs once or twice: the startup code, the part that reads your settings, the code that handles a rare error. A few small parts, usually loops and the functions they call, run thousands or millions of times. Translating the rarely used code into machine code gains almost nothing, but the busy parts are worth translating, because every repeat then runs at full speed.

> [!DEFINITION] Hot code
> The parts of a program that run very often, such as a loop that repeats millions of times and the functions it calls.

> [!DEFINITION] Just-in-time (JIT) compilation
> Running a program by interpreting it at first, while counting how often each part runs, and compiling the hot parts into native machine code while the program is running.

A JIT system goes through four stages.

1. **Interpret.** The program starts at once, running in the interpreter, slowly.
2. **Profile.** The system keeps a counter for every function and loop, adding one each time it runs.
3. **Compile the hot code.** Once a piece's counter passes a set limit, called the threshold, the JIT compiler translates that piece into native machine code for this particular CPU. This costs time, but only once.
4. **Run native.** From then on, that piece runs as machine code, and the interpreted version of it is no longer used.

The threshold depends on the system. As an example, take a threshold of 10,000 calls and a writing app that lays out a document of 50,000 letters by calling a function, formatLetter, once per letter. The first 10,000 calls run in the interpreter. Then the counter crosses the threshold, formatLetter is compiled, and the remaining $50{,}000 - 10{,}000 = 40{,}000$ calls run as native code.

To see why this pays, give the steps some made-up costs in units of time: an interpreted call costs 10 units, a native call costs 1 unit, and compiling the function once costs 5,000 units.

| Approach | Work | Total time |
|---|---|---|
| Interpret every call | $50{,}000 \times 10$ | 500,000 |
| JIT: interpret the first calls | $10{,}000 \times 10$ | 100,000 |
| JIT: compile once | | 5,000 |
| JIT: run the rest natively | $40{,}000 \times 1$ | 40,000 |
| JIT in all | | 145,000 |

With these numbers the JIT version finishes about 3.45 times sooner than pure interpretation. The same arithmetic explains why a JIT leaves most code alone. The startup function runs once: interpreting it costs 10 units, while compiling it first would cost 5,000 units plus 1 to run it. Compiling pays only for code that runs many times.

This is why some programs feel sluggish for their first few seconds and then speed up, an effect called **warm-up**. Java and JavaScript both use JIT compilation. The JavaScript engine in your web browser starts by interpreting a page's code, then compiles the functions that keep running, in the background, while the page is already working.

Many systems add one more idea in the middle.

> [!DEFINITION] Bytecode
> A compact set of instructions designed for a software machine (a program that acts like a CPU) instead of for real hardware.

Python first translates your source code into bytecode and then interprets the bytecode, which is quicker than interpreting the raw text, because the slow work of reading words and building trees happens only once. Java programs are translated into bytecode before they are shipped, and the Java virtual machine then interprets that bytecode and compiles the hot parts with its JIT.

Compiling and interpreting are best seen as the two ends of a scale. A pure compiler does all of its translating before the program first runs. A pure interpreter does none in advance and works everything out as it goes. A JIT sits in the middle, choosing what to translate while the program runs. Most real language systems land somewhere on this scale.

<Quiz id="q6" />

## One program, from keyboard to screen {#full-path}

Every stage of this chapter and the previous one can now be applied to one small program. It is written in a C-like language, where print stands for the standard library's printing function.

| Line | Statement |
|---|---|
| 1 | `int main() {` |
| 2 | `int a = 10;` |
| 3 | `int b = 20;` |
| 4 | `int c = a + b;` |
| 5 | `print(c);` |
| 6 | `}` |

The program has a main function whose statements make a equal 10, b equal 20 and c equal a + b, and then print c.

**Step 1: saving the file.** When you save, every character becomes one byte ([text as numbers](/bytes-hex-text-and-images)). The very first letter, i, is stored as 105, the bits 01101001. Counting the spaces and line breaks, the file is 80 bytes long.

**Step 2: lexing.** The lexer reads the bytes and groups them into tokens, throwing away the spaces, the line breaks and any comments. The program has 28 tokens, and the first nine are:

| Token | Kind |
|---|---|
| int | keyword |
| main | name |
| ( | left bracket |
| ) | right bracket |
| { | left brace |
| int | keyword |
| a | name |
| = | assignment sign |
| 10 | number |

**Step 3: parsing.** The parser builds a tree for each statement. For the line int c = a + b, the top of the tree is the assignment. Its left branch is the declaration of c as a whole number, and its right branch is a plus sign with a and b beneath it, so the addition is worked out first and then stored into c.

**Step 4: generating assembly.** The compiler walks the trees and writes SimplePC assembly. This version is the plain, unoptimised one.

| Address | Instruction | What it does |
|---|---|---|
| 0 | LOAD R0, #10 | put the number 10 in R0 |
| 1 | STORE R0, [a] | save it as a |
| 2 | LOAD R1, #20 | put the number 20 in R1 |
| 3 | STORE R1, [b] | save it as b |
| 4 | LOAD R0, [a] | read a into R0 |
| 5 | LOAD R1, [b] | read b into R1 |
| 6 | ADD R2, R0, R1 | R2 gets R0 + R1 |
| 7 | STORE R2, [c] | save the sum as c |
| 8 | LOAD R0, [c] | put c in R0, where print expects it |
| 9 | CALL print | run print, then come back |
| 10 | HALT | stop |

SimplePC has no CALL instruction, but every real instruction set has one, and this program needs it because print lives in another file. A **CALL** saves the place to come back to (on the stack) and jumps to the function. When the function finishes, its **RET** (return) instruction jumps back to that saved place.

**Step 5: assembling.** The assembler turns each SimplePC line into a 16-bit word made of fields. LOAD R0, #10 becomes the fields 0000, 000, 000 and 001010: the opcode for loading a number, the register R0, three bits this instruction does not use, and the number 10 written in six bits. ADD R2, R0, R1 becomes the fields 0011, 010, 000, 001 and 000: the opcode for adding, the destination R2, the two sources R0 and R1, and three unused bits. Joined up, that word is 0011010000001000, which is 3408 in hexadecimal. The CALL at address 9 is left as a placeholder, and the object file carries a note that this program calls print, whose code is somewhere else.

**Step 6: linking.** The linker finds print in the standard library's object file, places print's code right after main, at address 11, and rewrites the placeholder as CALL 11. Every reference is now resolved, and the executable is written to storage.

**Step 7: loading.** When you run the program, the loader copies the executable into RAM, sets up the stack, and sets the PC to 0, where the first instruction, LOAD R0, #10, sits.

**Step 8: running.** The CPU fetches, decodes and executes one instruction after another. It runs the 11 lines of main and the two instructions of print's code, 13 instructions in all, until it reaches HALT. The screen shows 30, which is $10 + 20$.

Every app on your phone, however large, reaches you through these same stages. Seen from the top, the stages stack into the layers this series has built, one chapter at a time.

![Seven stacked layers from top to bottom: programming language; compiler, assembler and linker; operating system and loader; instruction set and machine code; CPU fetch-decode-execute; circuits and memory; electricity and transistors. A downward arrow on the left is labelled each layer runs on the one below.](figures/layers.svg)

*Figure 5. The layers under every program, from the language you write in down to electricity.*

- The programming language, where you write the program ([programming languages](/programming-languages-the-basics)).
- The compiler, assembler and linker, which turn it into an executable (this chapter and the previous one).
- The operating system, whose loader puts the executable into memory ([what an operating system does](/what-an-operating-system-does)).
- The instruction set, the machine code the CPU understands ([instruction sets](/instruction-sets-and-machine-code)).
- The CPU's fetch-decode-execute cycle ([inside the CPU](/inside-the-cpu-simplepc)).
- Circuits and memory ([logic gates](/logic-gates-and-boolean-logic) and [RAM](/registers-addresses-and-ram)).
- Electricity flowing through transistors ([the transistor](/electricity-and-the-transistor)).

<Quiz id="q7" />

## Going further {#going-further}

So far every program in this series has run on one computer. The next chapter, [how networks connect computers](/how-networks-connect-computers), starts connecting computers to each other. If you want to see linking on a real system, with real libraries, the two kinds of library file and the commands that build them, the C series covers it in [libraries and linking](/what-is-the-c-library), and [compile time versus run time](/compile-time-versus-run-time) follows one C program from source file to running process.
