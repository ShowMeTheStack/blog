---
title: "From Source Code to Machine Code: Compilers and Assemblers"
slug: "from-source-code-to-machine-code"
date: "2026-12-24"
updated: "2026-12-24"
description: "How one line a person writes becomes bits a CPU can run: the chain of tools from source code to a running program, the three phases inside a compiler, a few of the optimizations compilers make, how an assembler encodes an instruction, and why its output is not yet a program."
tags: [how-computers-work, compiler, lexer, parser, syntax-tree, code-generation, optimization, assembler, object-file]
series: "how-computers-work"
series_order: 24
teaches: [hcw-compilation-pipeline, hcw-compiler-phases, hcw-lexing-and-tokens, hcw-parsing-and-syntax-trees, hcw-code-generation, hcw-compiler-optimization, hcw-assembler-encoding, hcw-object-files]
mentions: [operator-precedence, constant-folding, dead-code-elimination, function-inlining, loop-unrolling, opcode, metadata]
prerequisites: [programming-languages-the-basics, data-structures-bugs-and-kinds-of-languages, assembly-language-first-programs, instruction-sets-and-machine-code]
merged_from: []
---

A programmer types `x = 5 + 3` and the computer stores 8 in `x`. Between those two moments the line passes through several programs, each of which rewrites it into a form a little closer to what the CPU understands. The CPU itself only ever sees bits: the 16-bit instruction words of SimplePC, or the longer ones of the chip in your phone. This chapter follows that single line all the way down to bits and shows what each tool on the way does to it.

## From source code to a running program {#big-picture}

In [the last chapter](/data-structures-bugs-and-kinds-of-languages) we met the difference between compiled and interpreted languages. A compiled language is turned into machine code before it runs, and that turning happens in stages. A few words first.

> [!DEFINITION] Source code
> The text of a program as a person writes it, in a high-level language such as Python or C. People can read it; a CPU cannot run it.

> [!DEFINITION] Executable
> A file of machine code that is complete and ready to run, such as the file behind an app icon on your phone.

Four tools stand between the two. Each takes one form of the program and produces the next.

- The **compiler** reads the source code and writes the same program in assembly language, the readable form of machine instructions you used in [the assembly chapter](/assembly-language-first-programs). Some compilers skip that step and write machine code directly.
- The **assembler** turns assembly into binary machine code. Its output is called **object code**.
- The **linker** joins several pieces of object code into one executable. Most of those pieces were written by other people and come from **libraries**, collections of ready-made code such as the code that prints text on a screen.
- The **loader** belongs to the operating system. Tapping an app icon sets it to work: it reads the executable from storage, places a copy in RAM and points the CPU at the program's first instruction.

![A vertical chain of stages. Source code, labelled human-readable, goes into the compiler, which produces assembly, labelled mnemonics. The assembler turns assembly into object code, labelled binary. The linker joins object code with library code that comes in from the side and produces an executable. The loader copies the executable into RAM, giving the running program.](figures/pipeline.svg)

*Figure 1. The tools a program passes through. Each tool's output is closer to what the CPU understands, and library code joins at the linker.*

Notice what happens to readability along the chain. Source code uses words and symbols a person can follow. Assembly uses short instruction names such as `ADD` and `STORE`, called **mnemonics** because they help you remember what each instruction does. Object code is plain binary. Each step gives up some readability for people and gains closeness to the hardware.

This chapter covers the first two tools, the compiler and the assembler, and ends by looking at what the assembler hands to the linker. [The next chapter](/linkers-loaders-and-interpreters) picks up the linker and loader.

<Quiz id="q1" />

## The compiler and its three phases {#compiler}

> [!DEFINITION] Compiler
> A program that reads the whole of a program written in a high-level language and translates it into assembly language or machine code.

The compiler is the hardest-working tool in the chain. Assembly is close to the machine, so the assembler's job is almost mechanical. The compiler has to understand the meaning of a line such as `x = 5 + 3` well enough to rewrite it in a very different language.

Real compilers are large programs, but their work can be split into three phases:

1. **Lexing** breaks the text into words.
2. **Parsing** works out how the words fit together, following the grammar of the language.
3. **Code generation** writes the program out in the target language, here SimplePC assembly.

A human translator works in a similar order. Faced with a sentence in a foreign language, you first pick out the separate words, then work out the grammar (which word is the subject, which is the verb, what describes what), and only then write the sentence again in your own language. Skipping the middle step gives the kind of word-for-word translation that comes out as nonsense.

### Lexing: characters into tokens {#lexing}

A source file is just a sequence of bytes, one character per byte for plain English text, stored with codes such as ASCII from [the chapter on text](/bytes-hex-text-and-images). The compiler's first job is to group those characters into meaningful pieces.

> [!DEFINITION] Token
> The smallest piece of a program that means something on its own: a name, a number, an operator such as `+`, or a keyword of the language such as `if`.

The **lexer** (also called a tokenizer) is the part of the compiler that reads the characters from left to right and cuts them into tokens. Our line `x = 5 + 3` is 9 characters long in memory, counting the spaces:

| Position | Character | ASCII code |
|---|---|---|
| 1 | x | 120 |
| 2 | space | 32 |
| 3 | = | 61 |
| 4 | space | 32 |
| 5 | 5 | 53 |
| 6 | space | 32 |
| 7 | + | 43 |
| 8 | space | 32 |
| 9 | 3 | 51 |

The lexer drops the spaces, which only help human readers, and labels every remaining piece with its kind:

| Token | Kind |
|---|---|
| x | NAME |
| = | ASSIGN |
| 5 | NUMBER |
| + | PLUS |
| 3 | NUMBER |

So 9 characters become 5 tokens, and the 4 spaces are gone. A token can be longer than one character: in `total = 25 + 100` the lexer keeps `total` together as one NAME and `100` together as one NUMBER, because it reads a run of letters or digits as a single piece. At this point the compiler knows *what* the pieces are, but not yet how they relate to each other.

<Quiz id="q2" />

### Parsing: tokens into a tree {#parsing}

Every language has a **grammar**, a set of rules that say which arrangements of words are allowed and what they mean. English grammar says that "the dog chased the cat" has a subject, a verb and an object. A programming language's grammar says, for example, that a name, then `=`, then an expression makes an assignment, and that `*` binds more tightly than `+`.

> [!DEFINITION] Parser and abstract syntax tree
> The **parser** is the part of the compiler that reads the tokens and checks them against the grammar. It builds an **abstract syntax tree** (AST): a diagram in which each operation is a node and the values it works on hang below it as its children. A node with nothing below it, such as a number or a name, is called a **leaf**.

A tree is the natural shape for this job because programs are nested, like sentences with clauses inside clauses. An addition can contain a multiplication, which can contain another addition, and a tree holds that nesting directly.

The tree also settles the order of the work. Take `5 + 3 * 2`. In arithmetic, multiplication has higher **precedence** than addition, which means it is done first. The parser therefore puts `*` lower in the tree, as a child of `+`:

![Two syntax trees. Left: the tree of 5 + 3 times 2, with plus at the top, 5 as its left child, and a times node as its right child whose children are 3 and 2; the times node is annotated with 6 and the plus node with 11. Right: the tree of x = 5 + 3, with the equals sign at the top, x as its left child and a plus node as its right child whose children are 5 and 3.](figures/trees.svg)

*Figure 2. Two syntax trees. Deeper nodes are worked out first, so the multiplication happens before the addition.*

The rule for reading a tree is that a node can only be worked out after everything below it. In the left tree of Figure 2, the `*` node goes first: $3 \times 2 = 6$. Only then can the `+` node use that result: $5 + 6 = 11$. Reading the line strictly from left to right would compute $5 + 3 = 8$ and then $8 \times 2 = 16$, which is wrong.

The right tree is our line `x = 5 + 3`. The assignment is at the top, the name `x` is on its left, and the addition is on its right. The addition is deeper, so it happens first, and its result is what gets stored in `x`.

Programming languages design their grammars so that there is no room for doubt: every valid program has exactly one parse tree. English is not so tidy. "I saw the man with the telescope" can mean that you used a telescope or that the man was holding one, and a listener has to guess. A compiler always has exactly one reading to follow, because the grammar allows only one.

<Quiz id="q3" />

### Parentheses change the tree {#parentheses}

The tree has no parentheses in it. It does not need any, because the shape of the tree already says what happens first. Parentheses in the source code are instructions to the parser about which shape to build.

Compare two lines that differ only in their parentheses:

- `x = (a + b) * c - d`
- `x = a + b * c - d`

In the first line the parentheses force the addition to happen first, so the `+` node sits deepest in the tree, under the `*`. In the second line the ordinary precedence rules apply: `b * c` is done first, so this time the `*` node sits deeper than the `+`.

![Two syntax trees side by side. Left, for x = (a + b) times c minus d: equals at the top with children x and minus; minus has children times and d; times has children plus and c; plus has children a and b. Right, for x = a + b times c minus d: equals at the top with children x and minus; minus has children plus and d; plus has children a and times; times has children b and c. With a = 2, b = 3, c = 4 and d = 1, the left tree gives 19 and the right tree gives 13.](figures/parens.svg)

*Figure 3. Removing the parentheses gives a different tree, and a different answer.*

Put friendly numbers in to see the difference: $a = 2$, $b = 3$, $c = 4$, $d = 1$. The left tree works from the bottom up: $2 + 3 = 5$, then $5 \times 4 = 20$, then $20 - 1 = 19$. The right tree computes $3 \times 4 = 12$ first, then $2 + 12 = 14$, then $14 - 1 = 13$. The letters and operators are the same, but the trees differ, so the two lines store different values in `x`.

The shape of the tree is the meaning of the program. If a compiler built the wrong tree, the program would compute the wrong thing without any warning, which is why parsing is done strictly by the grammar's rules.

### Code generation: the tree becomes assembly {#codegen}

The last phase walks the tree from the bottom up and writes one or more assembly instructions for each node. On the way it makes the choices a human assembly programmer would make: which register holds which value, which instructions to use, and in what order.

For the tree of `x = 5 + 3`, the code generator meets the two numbers first, then the addition, and finally the assignment. It loads each number into a free register, adds them into a third register, and stores the result in the memory location set aside for `x`:

```asm id="codegen-x"
LOAD R0, #5
LOAD R1, #3
ADD R2, R0, R1
STORE R2, [x]
```

As in [the instruction set chapter](/instruction-sets-and-machine-code), `#5` means the number 5 itself and `[x]` means the memory location named `x`. A complete program would end with `HALT`. Running these four instructions on SimplePC, one per cycle, gives the table below. Each row shows the values just after the line of the listing named in its first column, so row 3 is the moment just after the ADD:

| After line | R0, R1, R2 | x |
|---|---|---|
| 1 | 5, 0, 0 | 0 |
| 2 | 5, 3, 0 | 0 |
| 3 | 5, 3, 8 | 0 |
| 4 | 5, 3, 8 | 8 |

One line of source code has become 4 instructions, and `x` ends up holding 8, as the programmer intended. This is one reason high-level languages exist: the programmer writes one line, and the compiler takes care of registers and instruction order.

Bigger expressions work the same way. For `x = (a + b) * c - d`, the code generator follows the tree of Figure 3: add `a` and `b`, multiply the result by `c`, subtract `d`, and store the answer in `x`.

> [!DEEPER] Going deeper
> SimplePC has no multiply instruction, so a compiler for it cannot turn `*` into a single instruction. It has to write a short loop of repeated additions instead, or call a small piece of library code that does so. Real compilers for small chips without a hardware multiplier do exactly this. Real compilers also have more than three phases: after parsing they check that the program makes sense (for example, that every name used has been given a value), and they usually translate the tree into a simpler in-between language before choosing machine instructions. The three phases in this chapter are the core that all of them share.

Try one yourself. Write the SimplePC assembly that the code generator produces for `total = 9 - 4`, following the same pattern, and say what `total` holds afterwards.

> [!SOLUTION] Show solution
> 1. The tree has `=` at the top, `total` on its left, and a `-` node with children 9 and 4 on its right.
> 2. Bottom up, the two numbers come first. Each goes into the next free register: 9 into R0 and 4 into R1.
> 3. The subtraction comes next and goes into the next free register, R2. SUB takes its first source minus its second, so R2 gets $9 - 4 = 5$.
> 4. Last comes the assignment, which stores R2 in `total`.
>
> ```asm id="codegen-total"
> LOAD R0, #9
> LOAD R1, #4
> SUB R2, R0, R1
> STORE R2, [total]
> ```
>
> After these four instructions, `total` holds 5.

<Quiz id="q4" />

## A taste of optimization {#optimization}

A compiler that only translates line by line works, but its output is often slower and longer than it needs to be. Good compilers go further. Today they usually produce faster code than a skilled person writing assembly by hand, because they apply a long list of improvements tirelessly to every line.

> [!DEFINITION] Optimization
> Changing the generated code so that it runs faster, takes less space, or both, while doing exactly the same thing as before.

Many optimizations share one idea: if some work can be done once, while compiling, the program does not have to do it every time it runs. Four common ones show the flavour. Real compilers apply dozens of such improvements, and some apply thousands of small refinements.

### Constant folding {#folding}

Look again at `x = 5 + 3`. Both sides of the `+` are numbers that are written into the program and can never change. The compiler can work out $5 + 3 = 8$ itself, while compiling, and write code that simply stores 8:

```asm id="folded-x"
LOAD R0, #8
STORE R0, [x]
```

That is 2 instructions instead of 4, and SimplePC still ends with 8 in `x`. This is **constant folding**: an expression made only of fixed numbers is replaced by its value. In the tree, the `+` node and its two children fold into a single leaf holding 8.

### Removing dead code {#dead-code}

Some code can never run. The snippets in this chapter are written in Python. In this one, the function hands back its answer with `return`, which ends the function immediately, so the line after it is unreachable:

```python id="dead-code"
def example():
    return 42
    print("this line never runs")

print(example())
```

The program prints 42 and nothing else. Code that can never run is called **dead code**. Another common kind is the body of an `if` whose condition is always false. The compiler can prove that such code is unreachable and writes no machine code for it at all. The executable becomes smaller, and it also becomes a little faster because there is less to load. Nothing is lost, which makes dead code elimination a free improvement.

### Inlining small functions {#inlining}

Calling a function has a cost of its own. The CPU must remember where it was, jump to the function's first instruction, run the function, and then jump back to the place it remembered. For a large function that cost is tiny compared with the work inside. For a tiny function called millions of times, the calling can take longer than the work.

```python id="inline-before"
def double(n):
    return n * 2

result = double(5)
print(result)
```

With **inlining**, the compiler copies the function's body into the place where it is called, so the call disappears. Here `result = double(5)` becomes `result = 5 * 2`. Now both sides of the `*` are fixed numbers, so constant folding applies too, and the line becomes `result = 10`. The program prints 10 either way. One optimization opened the door for another, which is how compilers get much of their gain: small improvements applied one after another.

### Unrolling short loops {#unrolling}

A loop repeats some lines, and each time round it has to check whether to go again and jump back to the start. This loop adds the numbers 1, 2 and 3 to a running total:

```python id="loop-before"
total = 0
for i in [1, 2, 3]:
    total = total + i
print(total)
```

The loop body runs 3 times, and the loop also asks "is there another number?" 4 times: three times the answer is yes and once, at the end, it is no. **Loop unrolling** writes the body out once for each pass instead, with the numbers filled in:

```python id="loop-after"
total = 0
total = total + 1
total = total + 2
total = total + 3
print(total)
```

Both versions print 6. The unrolled one does the same three additions with no checks and no jumps back, so it runs faster. The price is size: the body now appears 3 times. For a loop that runs three times that is a good bargain. For a loop that runs a million times, writing the body out a million times would make the program enormous, so compilers unroll only short loops, or unroll a long loop partly (for example, four copies of the body per pass).

### Weighing the trade-offs {#trade-offs}

The four optimizations do not all pay off in the same way:

| Optimization | Faster? | Smaller? |
|---|---|---|
| Constant folding | yes | yes |
| Dead code elimination | yes | yes |
| Inlining | yes | no, the body is copied into every place it is called |
| Loop unrolling | yes | no, the body is copied once per pass |

The last two trade size for speed, and too much of either can backfire: a program that grows too large stops fitting in the fast caches from [the memory chapter](/the-memory-hierarchy-and-caches) and slows down again. Compilers weigh these trade-offs automatically, using rules about how big a function or loop may be before copying it stops paying.

<Quiz id="q5" />

## The assembler {#assembler}

The compiler's output is assembly, still text. The CPU needs numbers. The assembler makes that last translation.

> [!DEFINITION] Assembler
> A program that translates assembly language into binary machine code. Almost every line of assembly becomes exactly one machine instruction.

Because the translation is one-to-one, the assembler's job is much simpler than the compiler's. It reads the file line by line, from top to bottom, and for each line looks up the mnemonic in a table to find its **opcode**, the binary number that identifies the instruction to the CPU. SimplePC's table has 13 entries, each a 4-bit opcode:

| Instruction | What it does | Opcode |
|---|---|---|
| LOAD Rd, #n | put the number n into register Rd | 0000 |
| LOAD Rd, [a] | copy memory location a into Rd | 0001 |
| STORE Rs, [a] | copy register Rs into memory location a | 0010 |
| ADD Rd, Ra, Rb | Rd gets Ra + Rb | 0011 |
| SUB Rd, Ra, Rb | Rd gets Ra − Rb | 0100 |
| AND Rd, Ra, Rb | Rd gets Ra AND Rb | 0101 |
| OR Rd, Ra, Rb | Rd gets Ra OR Rb | 0110 |
| NOT Rd, Ra | Rd gets Ra with every bit flipped | 0111 |
| CMP Ra, Rb | compare, and set the zero and negative flags | 1000 |
| JMP a | jump to address a | 1001 |
| JZ a | jump if the zero flag is set | 1010 |
| JN a | jump if the negative flag is set | 1011 |
| HALT | stop | 1100 |

Register numbers are written in 3 bits: R0 is 000, R1 is 001, R2 is 010 and R3 is 011. The assembler also replaces each name such as `x` with the memory address that has been set aside for it.

### Encoding one instruction {#encoding}

Every SimplePC instruction is one 16-bit word. For the instructions that name three registers (ADD, SUB, AND and OR) the 16 bits are split into five fields: 4 bits of opcode, 3 bits for the destination register, 3 bits for each of the two source registers, and 3 bits that are not used. Other instructions use the same 16 bits differently, for example to hold a number or an address.

Encoding `ADD R2, R0, R1`, the third line of our program, takes five lookups:

1. The opcode of ADD is 0011.
2. The destination is R2, written 010.
3. Source 1 is R0, written 000.
4. Source 2 is R1, written 001.
5. The last 3 bits are filled with 000.

![A 16-bit instruction word drawn as five adjacent boxes. From left to right: opcode 0011 over 4 bits, destination 010 meaning R2, source 1 000 meaning R0, source 2 001 meaning R1, and unused 000. Below, the same 16 bits are regrouped into four groups of 4, 0011 0100 0000 1000, which read in hexadecimal as 3, 4, 0 and 8, giving the word 0x3408 in hexadecimal.](figures/fields.svg)

*Figure 4. The fields of `ADD R2, R0, R1`, and the same bits read as hexadecimal.*

Joined together, the fields make 0011010000001000. As [hexadecimal](/bytes-hex-text-and-images) taught, the easy way to read a long row of bits is in groups of 4: 0011, 0100, 0000 and 1000 are the hex digits 3, 4, 0 and 8. Programmers mark hexadecimal by writing `0x` in front, so the instruction is 0x3408 in hexadecimal. This number is what sits in memory for the CPU to fetch.

Notice that the last field is padding. The three zeros at the end do not name a register or anything else. They are there only because the word must be exactly 16 bits long, and a CPU decoding the instruction ignores them.

Try one on your own: encode `SUB R3, R1, R2` in binary and in hexadecimal.

> [!SOLUTION] Show solution
> 1. The opcode of SUB is 0100.
> 2. The destination R3 is 011, the first source R1 is 001 and the second source R2 is 010.
> 3. The unused field is 000.
> 4. Joined: 0100011001010000. In groups of 4 that is 0100, 0110, 0101 and 0000, the hex digits 4, 6, 5 and 0.
>
> The instruction is 0x4650 in hexadecimal.

<Quiz id="q6" />

### Why compilers and assemblers are separate tools {#why-separate}

If the compiler already knows which instruction it wants, why not let it write the bits directly? Some compilers do. Keeping the two tools apart has three advantages, though.

- **One compiler, many CPUs.** A phone chip and a laptop chip speak different machine languages. The difficult phases of the compiler (lexing, parsing and most optimizations) are the same for both; only the last step, which writes the assembly, has to change.
- **One assembler, many users.** People still write some assembly by hand, for example the first instructions that run when a computer switches on. The same assembler serves them and the compiler.
- **Layers.** Each tool does one job and passes a well-defined result to the next. The same idea runs through the whole of computing: transistors are combined into logic circuits, those circuits into adders and memory, and so on up to apps. Each layer can be built, tested and improved on its own.

## Object files: almost a program {#object-files}

Suppose your program prints the letter A. The code that draws an A on the screen was written by other people. Printing involves the operating system, the display hardware, a font that describes the shape of each letter, and code that turns that shape into lit pixels. You wrote one line that asks for something to be printed, and somebody else wrote everything behind it.

So the assembler's output is usually not a complete program. It is an **object file**.

> [!DEFINITION] Object file
> The output of the assembler: the machine code for one piece of a program, together with **metadata**, which is data about data. The metadata lists the functions and variables this piece provides, and the ones it uses but does not contain.

When your code calls `print`, the assembler has no idea where `print` will end up in memory, because the code for it is not in your file. It writes the call anyway and leaves a placeholder where the address should go. It also adds a note to the metadata: "this spot needs the address of `print`". The object file is like a letter with one blank left to fill in, plus a sticky note saying what goes in the blank.

A jigsaw puzzle is a good picture of this. Each object file is one piece. A tab sticking out is a function the piece offers to the outside, and a slot cut in is a function it needs from someone else.

![Top: two separate jigsaw pieces side by side. Your object file holds compute() inside, has a tab labelled main() sticking out of its left edge, and has a slot cut into its right edge because it needs print(). The library's object file has a tab labelled print() on its left edge, shaped to fit that slot. Arrows from both pieces lead into a box labelled linker. Bottom: the joined executable, holding compute() and print() with no open slots, and main() still sticking out of its left edge as a tab, marked entry point.](figures/objects.svg)

*Figure 5. The linker fits the pieces together until every slot is filled.*

In Figure 5, your object file holds `main()` and `compute()` and needs `print()`. Only `main()` is offered to the outside, so it is the piece's one tab; `compute()` is used only by `main()` inside the same file. The library's object file offers `print()` as a tab that fits your slot. The linker, in the next chapter, fits the two together, fills in the address of `print` at the placeholder, and produces an executable that contains `main()`, `compute()` and `print()`.

One tab stays visible in the finished picture: `main()` still sticks out of the executable. The executable marks `main()` as its **entry point**, so that when the loader starts the program it knows which instruction to run first. Every other connection has been made inside.

<Quiz id="q7" />

## Going further {#going-further}

Our line `x = 5 + 3` has now been lexed into 5 tokens, parsed into a tree, turned into 4 SimplePC instructions (or 2 after folding), and encoded as 16-bit words inside an object file that is not yet runnable. [The next chapter](/linkers-loaders-and-interpreters) follows it the rest of the way: libraries, the linker that fills in the placeholders, the loader that puts the program into RAM, and interpreters, which run a program without producing machine code first. If you want to watch the same steps with a real compiler, the C series shows each stage that gcc runs in [Compile Time vs Run Time](/compile-time-versus-run-time).
