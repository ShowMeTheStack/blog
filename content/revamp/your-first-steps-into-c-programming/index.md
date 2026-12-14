---
title: "Your First Steps: WSL, the Terminal, and Hello World"
slug: "your-first-steps-into-c-programming"
date: "2025-12-03T03:49:56.376Z"
updated: "2026-12-13"
description: "Set up Linux on Windows with WSL, install the C compiler, learn the few terminal commands you need, and write, compile and run your first C program."
tags: [c-programming, wsl, wsl2, ubuntu, gcc, terminal, hello-world, compile-run-cycle]
series: "c-programming"
series_order: 1
teaches: [wsl-install, wsl1-vs-wsl2, gcc-hello-world, compile-run-cycle]
mentions: [shell-prompt, cd-navigation, nano-editing, apt-build-essential, path-search, exit-status, compiler-diagnostics, headers-vs-libraries, implicit-function-declaration, xcode-command-line-tools]
prerequisites: []
merged_from: [your-first-steps-into-c-programming, how-do-i-install-wsl]
---

A C program starts life as a text file, which a compiler translates into machine code that you can run. This chapter sets up a compiler on a Windows computer, using the Windows Subsystem for Linux (WSL), and then takes you through writing, compiling and running a first program, reading the compiler's complaints, and the edit-compile-run cycle that every later chapter relies on. You need no earlier experience with Linux or the command line.

## Why C programmers work on Linux {#why-linux}

C was created at Bell Labs around 1972 as the language in which to rewrite the Unix operating system. Linux, a Unix-like system written from scratch, appeared in 1991, about twenty years later. The two grew up in the same family of systems: the C compiler, the C library, the build tools and the debugger are standard parts of every Linux distribution. Much of the world's C code, from servers to embedded devices, is built with these or closely related tools.

This series uses Ubuntu, a widely used Linux distribution, and the GNU Compiler Collection, `gcc`. On Windows, WSL gives you a real Ubuntu system without a second computer or a dual-boot setup. If you already use macOS or Linux, read the [section on other systems](#other-systems) and then continue from [the terminal](#terminal).

## Linux inside Windows: WSL {#wsl}

WSL is a Windows feature that runs unmodified Linux programs, such as the `bash` shell, `gcc` and the programs you compile, next to your Windows applications. There are two designs of WSL, and the difference explains things you will notice later, such as which files are fast to compile.

### WSL 1 and WSL 2 {#wsl1-vs-wsl2}

A Linux program talks to the operating system through system calls: requests such as "open this file", "write these bytes to the terminal" or "start a new process". Normally the Linux kernel answers them. WSL needs some way to answer them on a computer whose kernel is Windows.

![Two stacks: in WSL 1 a translation layer turns Linux calls into Windows kernel calls; in WSL 2 a real Linux kernel runs in a lightweight virtual machine](figures/wsl1-vs-wsl2.svg)

*Figure 1. WSL 1 translates Linux system calls for the Windows kernel; WSL 2 runs a real Linux kernel in a lightweight virtual machine.*

WSL 1, first released in 2016, contains no Linux kernel code at all. Microsoft wrote a compatibility layer inside the Windows kernel that receives each Linux system call and carries it out with Windows kernel services. The Linux programs themselves run directly on the processor; only their requests to the operating system are translated.

WSL 2, available to all Windows 10 users since 2020, takes the other approach. It runs a real Linux kernel, built by Microsoft from the standard kernel sources, inside a lightweight virtual machine managed by the Windows hypervisor. Every system call is handled by Linux itself, so programs behave exactly as they do on a Linux computer. The virtual machine starts within seconds, takes memory as it needs it, and requires no setup from you.

| | WSL 1 | WSL 2 |
|---|---|---|
| Who answers system calls | translation layer in Windows | real Linux kernel |
| Compatibility with Linux programs | most programs; some features missing | full |
| Linux files (your home directory) | slower | fast, on a Linux file system |
| Windows files under `/mnt/c` | fast | slower, reached over a file-sharing protocol |
| Needs hardware virtualisation | no | yes |

WSL 2 is the default and the right choice for this series. Its one cost is that Windows files, which Linux sees under `/mnt/c`, are reached across the boundary of the virtual machine and are noticeably slower to read and write. Keep your C projects inside your Linux home directory, as this chapter does. [Building Your C Workbench](/c-development-environment#two-file-systems) explains the two file systems and how to reach each from the other.

> [!DEEPER] Going deeper: how WSL 1 and WSL 2 really differ
> - WSL 1 runs each Linux process as a "pico process", a minimal Windows process whose system calls go to kernel drivers that emulate Linux. Calls that the emulation does not implement fail, which is why some programs, such as Docker's engine and tools that need kernel modules, could not run.
> - In WSL 2 each distribution's files live in a virtual disk formatted with ext4, the usual Linux file system. Windows reaches those files through a network-style share named `\\wsl.localhost\Ubuntu`, and Linux reaches Windows drives through a similar share mounted at `/mnt/c`. Every access that crosses the boundary pays for that protocol.
> - Inside WSL 2 the command `uname -r` prints a kernel version ending in `microsoft-standard-WSL2`. Inside WSL 1 it prints a version containing `Microsoft`, invented by the compatibility layer.
> - A distribution can be moved between the two designs at any time with `wsl --set-version Ubuntu 1` or `wsl --set-version Ubuntu 2` in PowerShell. Your files are converted along with it.

<Quiz id="q1" />

## Installing WSL and Ubuntu {#install-wsl}

WSL needs Windows 10 version 2004 (build 19041) or later, or any version of Windows 11. Typing `winver` in the Start menu shows your version. WSL 2 also needs hardware virtualisation, which almost every computer made in the last decade supports and most have switched on.

Open PowerShell as an administrator: click Start, type `PowerShell`, right-click "Windows PowerShell", choose "Run as administrator", and answer Yes when Windows asks whether the app may make changes. Then type one command at a time and press Enter after each.

```powershell
wsl --list --verbose
wsl --install
wsl --install -d Ubuntu
```

The first command shows what is already installed. It prints a table with the columns NAME, STATE and VERSION, with an asterisk next to the default distribution. If Ubuntu is listed with VERSION 2, WSL is ready and you can skip to [creating your Linux user](#linux-user) or, if you have already done that, to [installing the compiler](#build-essential). If Ubuntu is listed with VERSION 1, convert it with `wsl --set-version Ubuntu 2`.

If WSL is not installed at all, the first command prints a message that WSL is not installed, or an error. Run the second command. It switches on the Windows features that WSL needs, downloads the WSL kernel, and installs Ubuntu as a WSL 2 distribution. The download takes several minutes. When it finishes, restart the computer.

If WSL is installed but the list shows no Ubuntu, run the third command instead. The `-d` option names the distribution to install; `wsl --list --online` shows all the names that it accepts.

> [!TIP]
> If the installation stops with an error that mentions virtualisation, hardware virtualisation is switched off in your computer's firmware settings. It is called Intel VT-x or Intel Virtualization Technology on Intel processors and AMD-V or SVM on AMD processors. Switch it on, restart, and run `wsl --install` again. The command `wsl --update` updates WSL and its kernel later on.

### Creating your Linux user {#linux-user}

After the restart Ubuntu usually opens by itself; otherwise click Start, type `Ubuntu` and open the Ubuntu app. The first start unpacks the system and then asks you for a new user name and password. This account belongs to your Ubuntu system and is separate from your Windows account.

Choose a short user name in lowercase letters, such as `alex`, with no spaces; Ubuntu accepts letters, digits, hyphens and underscores, starting with a letter. Then type a password and press Enter, and type it again to confirm. While you type a password the terminal shows nothing at all, and no asterisks either. That is deliberate: the terminal switches off its usual echo so that someone watching the screen cannot count the characters.

Remember this password. Ubuntu asks for it whenever you run a command with `sudo` to change the system, such as installing software. If you forget it, open PowerShell, run `wsl -u root` to start a shell as the administrator account `root`, and set a new password with `passwd alex`, using your own user name.

## Installing the compiler with build-essential {#build-essential}

Ubuntu installs software through a package manager called `apt`, which downloads packages from Ubuntu's servers, together with any other packages they need. In the Ubuntu window, type these three commands, one at a time:

```bash
sudo apt update
sudo apt install build-essential
gcc --version
```

`sudo` runs the command that follows it with administrator rights, after asking for your password once (it then remembers it for a few minutes). `apt update` downloads the current list of available packages and their versions; it installs nothing, but without it `apt` may look for versions that no longer exist on the servers. `apt install build-essential` asks for confirmation (type `y` and Enter) and installs the package. A related command, `sudo apt upgrade`, updates the packages you already have.

`build-essential` is a package that exists only to pull in the tools for building C programs: the compiler `gcc`, the build tool `make`, and `libc6-dev`, the development files of the C library, including the header `stdio.h` that every program in this chapter uses. [Building Your C Workbench](/c-development-environment#build-essential) looks at each part.

The last command, `gcc --version`, prints the version of the compiler and a copyright notice. If it says `Command 'gcc' not found`, the installation did not finish; run the first two commands again and read the messages they print.

### On macOS or a native Linux system {#other-systems}

On a Mac, open the Terminal app and run `xcode-select --install`, which installs Apple's Command Line Tools: the clang compiler, `make` and the system headers. The command `gcc` exists afterwards, but it runs clang, and `gcc --version` says so. Everything in this chapter works the same way, except that your home directory is `/Users/alex` and the default shell, zsh, ends its prompt with `%` instead of `$`. On Ubuntu, Debian or Linux Mint, run the same `apt` commands as above. On Fedora run `sudo dnf install gcc make`, and on Arch Linux run `sudo pacman -S base-devel`.

## Just enough terminal {#terminal}

The Ubuntu window is a terminal, and the program running inside it is a shell, `bash`. The shell reads each line you type, runs the command it names, and then waits for the next one. Compiling and running C programs needs only a handful of commands; [Introduction to the GNU/Linux Command Line](/introduction-to-the-gnulinux-command-line) covers the shell properly.

### Reading the prompt {#prompt}

Before each command the shell prints a prompt such as `alex@LAPTOP-ABC123:~$`. It packs four facts into one line: your user name (`alex`), the computer's name after the `@`, your current directory after the colon (here `~`), and a final `$`, which means that you are an ordinary user. A prompt ending in `#` means you are working as `root`, the administrator, and every command can change the whole system. A blinking cursor after the prompt means the shell is ready for a command.

### Moving around the directory tree {#navigation}

Linux keeps every file in a single tree of directories (folders). The top of the tree is the root directory, written `/`. Each user has a home directory, `/home/alex` for the user `alex`, and the shell abbreviates it as `~`. A path that starts with `/`, such as `/home/alex/projects`, is absolute and means the same thing wherever you are. A path that does not, such as `projects/hello_world`, is relative and starts from the current directory. Two special names appear in every directory: `.` is the directory itself and `..` is its parent.

![A tree from / through home and alex to projects and hello_world, with cd hello_world going down and cd .. going up](figures/directory-tree.svg)

*Figure 2. Your home directory, ~, is /home/alex; cd moves you down the tree by name and up with cd ..*

The session below creates the folders used in the rest of this chapter. Type the commands after each `$`; the other lines are what the shell prints.

```console
$ pwd
/home/alex
$ mkdir projects
$ cd projects
$ mkdir hello_world
$ cd hello_world
$ pwd
/home/alex/projects/hello_world
$ cd ..
$ pwd
/home/alex/projects
$ cd -
/home/alex/projects/hello_world
$ cd ~
$ pwd
/home/alex
```

`pwd` (print working directory) shows where you are. `mkdir` makes a directory and, like most Unix commands, prints nothing when it succeeds. `cd` (change directory) moves you: `cd projects` moves into a directory inside the current one, `cd ..` moves up to the parent, and `cd ~`, or plain `cd`, takes you home from anywhere. `cd -` returns to the directory you were in before the last `cd` and prints its name; running it again returns you, so it toggles between two places. The prompt follows along, showing `~/projects/hello_world$` while you are there.

Two keys save a great deal of typing. Tab completes a file or directory name once you have typed enough of it to be unambiguous, and the Up arrow brings back earlier commands so that you can run them again.

**Question.** You are in `/home/alex`. You run `cd projects/hello_world`, then `cd ..`, then `cd -`, then `cd -` again. Where are you after each command, and what does each `cd -` print?

> [!SOLUTION] Show solution
> 1. `cd projects/hello_world` follows a relative path from `/home/alex`, so you are in `/home/alex/projects/hello_world`.
> 2. `cd ..` moves to the parent, `/home/alex/projects`. The shell remembers the directory you just left, `/home/alex/projects/hello_world`, as the previous one.
> 3. The first `cd -` goes to that previous directory and prints `/home/alex/projects/hello_world`. The previous directory is now `/home/alex/projects`.
> 4. The second `cd -` goes back and prints `/home/alex/projects`. Each `cd -` swaps the current and previous directories.

<Quiz id="q2" />

### Files: create, copy, move and delete {#file-commands}

You will need a few more commands to look after your files. Each one takes file names as arguments, either relative or absolute.

| Command | What it does |
|---|---|
| `ls` | lists the files in the current directory (`ls ~` lists your home) |
| `cat hello.c` | prints the contents of a file |
| `cp hello.c copy.c` | copies a file to a new name |
| `mv copy.c old.c` | renames a file; `mv old.c ~/` moves it into your home directory |
| `rm old.c` | deletes a file |
| `rmdir hello_world` | deletes a directory, only if it is empty |
| `rm -r hello_world` | deletes a directory and everything inside it |

> [!WARNING]
> `rm` deletes immediately. There is no recycle bin and no confirmation, so check the names before you press Enter, and take particular care with `rm -r`.

## Writing hello.c {#hello-c}

A C source file is plain text whose name ends in `.c`. Any text editor can write it; this chapter uses `nano`, which runs inside the terminal and is already installed. Go to your project folder with `cd ~/projects/hello_world` and open a new file with `nano hello.c`.

nano lists its commands at the bottom of the screen, where `^` means the Ctrl key. Type the program below exactly as shown, then press Ctrl+O to write the file, Enter to confirm its name, and Ctrl+X to leave nano. [Building Your C Workbench](/c-development-environment#nano) covers nano in more depth and shows how to use VS Code instead.

```c title="hello.c"
#include <stdio.h>

int main(void) {
    printf("Hello, World!\n");
    return 0;
}
```

<SeeLink src="verify/see/hello.c" label="Step through this in See" />

Here is what each line does. [A Gentle Tour of C](/a-very-gentle-introduction-to-c#hello-world) and [Anatomy of a C Program](/structure-of-a-c-program#program-structure) take them further; for now, this much is enough.

- `#include <stdio.h>` makes the declarations of the standard input/output functions visible to the compiler, `printf` among them. A declaration tells the compiler a function's name, the arguments it takes and the type of value it returns, so that the compiler can check each call.
- `int main(void)` begins the definition of the function `main`. Your program's own code starts running at `main`. The `int` says that `main` returns an integer to whoever started the program, and `void` says that this `main` takes no arguments.
- The braces `{` and `}` enclose the body of `main`, the statements it executes in order.
- `printf("Hello, World!\n");` calls `printf` with a string, text written between double quotes. Inside the string, `\n` stands for a single newline character, which ends the line. Without it, the shell's next prompt would appear on the same line, straight after the `!`. The semicolon ends the statement.
- `return 0;` ends `main` and hands back 0, which by convention tells the shell that the program succeeded. The section on [the exit status](#exit-status) shows how to see this number.

> [!DEEPER] Going deeper: a header is not a library
> The file `stdio.h` (on Ubuntu it is `/usr/include/stdio.h`, installed by `libc6-dev`) contains only declarations. It says that a function named `printf` exists; the instructions that actually format and print the text are in the C library, a separate file of compiled code that is part of every Linux system. When `gcc` builds `hello`, it links your code with the C library automatically, so `printf` works without any extra option. Some libraries, such as the maths library, need to be named when linking, and [Libraries and Linking](/what-is-the-c-library#headers-vs-libraries) explains the difference. [Compile Time vs Run Time](/compile-time-versus-run-time#pipeline) shows the separate steps, preprocessing, compiling, assembling and linking, that the single `gcc` command performs.

> [!SEE] Practice in See
> - [Hello, memory](see:lesson/hello) steps through a first program that adds two variables and shows where the variables of `main` live on the stack.
> - [Hello, world](see:example/basics/hello) prints a greeting and then builds a second line from two `printf` calls; its comments point you to the string-literal panel.

<Quiz id="q3" />

## Compiling and running {#compile-and-run}

The processor cannot execute `hello.c`; it executes machine code, sequences of instructions encoded as bytes. A compiler translates the source file into an executable file of machine code, and you then run that file. In the `hello_world` directory, type the commands below.

```console
$ gcc -Wall -Wextra hello.c -o hello
$ ls
hello  hello.c
$ ./hello
Hello, World!
```

The `gcc` command reads `hello.c` and writes the executable. `-o hello` chooses the output file name; without it, `gcc` names the executable `a.out`. The options `-Wall` and `-Wextra` ask for warnings about code that is legal but probably wrong. Despite its name, `-Wall` does not enable every warning, which is why `-Wextra` adds more; use both on every program you compile. When `gcc` prints nothing at all, the program compiled with no errors and no warnings.

`ls` now shows two files: `hello.c`, the text you wrote, and `hello`, the machine code. Typing `./hello` runs the program, and it prints its one line.

The `./` in front of the name is needed because of the way the shell finds programs. When you type a bare name such as `hello` or `ls`, the shell does not look in the current directory. It searches a fixed list of directories, held in a variable named `PATH`, which contains system directories such as `/usr/bin`, where `ls` and `gcc` live. Your project directory is not on that list, so typing `hello` fails. Plain bash answers `hello: command not found`; Ubuntu replaces that with "Command 'hello' not found, but can be installed with: sudo apt install hello". That package is an unrelated program, so do not install it: once it sits in `/usr/bin`, a bare `hello` would run it and seem to show that the shell searches the current directory. A name that contains a slash is different: the shell treats it as a path and runs that exact file. Since `.` means the current directory, `./hello` means "the file `hello` in the directory I am in now".

Leaving the current directory out of `PATH` is a safety measure. If it were included, anyone who could put a file named `ls` into a directory you visit could have you run their program the next time you typed `ls` there.

**Interview question.** In a new directory that contains only `hello.c`, you compile with `gcc hello.c`, without `-o`, and then type `./hello`. What happens, and how do you run the program?

> [!SOLUTION] Show solution
> 1. Without `-o`, `gcc` writes the executable to the default name `a.out`, so no file named `hello` is created.
> 2. `./hello` is a path to a file that does not exist in this directory, so the shell prints `./hello: No such file or directory` and runs nothing.
> 3. The program is in `a.out`, so `./a.out` prints `Hello, World!`. Compiling again with `-o hello` gives it a better name; each later compile without `-o` would overwrite the same `a.out`.

> [!DEEPER] Going deeper: why a program called test does nothing
> Before searching `PATH`, bash checks whether a bare name is one of its own built-in commands. `test` is one: it evaluates a condition and prints nothing. If you compile `hello.c` with `-o test` and type `test`, bash runs its built-in, which prints nothing and reports failure, and your program never starts. `./test` contains a slash, so it runs your file and prints `Hello, World!`. The command `type test` answers `test is a shell builtin`, and `type` is the quickest way to find out what a name will run. Naming programs after existing commands is an old source of confusion, and `./` avoids it.

<Quiz id="q4" />

### Reading compiler errors {#compiler-errors}

Sooner or later the compiler will refuse your program, usually because of a typing slip. Its messages have a fixed format: the file name, the line number and the column, the word `error` or `warning`, and a description. An error means that `gcc` could not translate the program, so it creates no executable. A warning means that it did create one, but something looks wrong.

To see an error on purpose, copy the program with `cp hello.c broken.c`, open `broken.c` in nano, delete the semicolon after `printf(...)`, save, and compile `broken.c`.

> [!REALRUN] On a real machine
> gcc, then clang, on x86-64 Linux, compiling `broken.c` with `-Wall -Wextra`:
>
> ```text
> broken.c: In function ‘main’:
> broken.c:4:30: error: expected ‘;’ before ‘return’
>     4 |     printf("Hello, World!\n")
>       |                              ^
>       |                              ;
>     5 |     return 0;
>       |     ~~~~~~
> ```
>
> ```text
> broken.c:4:30: error: expected ';' after expression
>     4 |     printf("Hello, World!\n")
>       |                              ^
>       |                              ;
> 1 error generated.
> ```
>
> Both compilers point at line 4, column 30, the position just after the closing parenthesis, and both print the `;` they expected under that position. gcc also underlines `return` on line 5, the word it found instead.

The compiler reads the program from top to bottom, and it notices a missing semicolon only when it meets the next word, which here is on the following line. So when a message names a line that looks correct, look at the end of the line before it. When a compile produces many errors, fix the first one and compile again: later messages are often consequences of the first mistake.

A failed compile has one more consequence. `gcc` stops before writing the output file, so if a `hello` from an earlier successful compile exists, it is still there, and `./hello` runs that old program as if nothing had happened. The [next section](#edit-compile-run) shows how to avoid that trap.

A second classic mistake is forgetting `#include <stdio.h>`. The compiler then meets a call to `printf` without having seen a declaration of it.

> [!REALRUN] On a real machine
> gcc 15 on x86-64 Linux, compiling the hello program with its first two lines, the `#include` line and the blank line after it, deleted (the first error and its note):
>
> ```text
> noinclude.c: In function ‘main’:
> noinclude.c:2:5: error: implicit declaration of function ‘printf’ [-Wimplicit-function-declaration]
>     2 |     printf("Hello, World!\n");
>       |     ^~~~~~
> noinclude.c:1:1: note: include ‘<stdio.h>’ or provide a declaration of ‘printf’
>   +++ |+#include <stdio.h>
>     1 | int main(void) {
> ```
>
> The note even shows the missing line, marked with `+`, at the top of the file. clang gives the same advice and adds that "ISO C99 and later do not support implicit function declarations".

Very old C allowed calling a function that had not been declared, and the compiler guessed its type. The C standard removed that rule in 1999, and since version 14 `gcc` treats such a call as an error, while older compilers only warn. [Compile Time vs Run Time](/compile-time-versus-run-time#warnings) shows more warnings and [the errors](/compile-time-versus-run-time#errors) that only appear when the program runs.

<Quiz id="q5" />

## The edit-compile-run cycle {#edit-compile-run}

Writing C is a loop: you edit the source, compile it, run the result, look at what it did, and edit again. The important point is which file each step uses. Running uses only the executable, so a change to `hello.c` has no effect until you compile again.

![hello.c is compiled by gcc into hello, which ./hello runs to print Hello, World!, and an edit-and-save arrow returns to hello.c](figures/edit-compile-run.svg)

*Figure 3. The edit-compile-run cycle: ./hello runs the executable, so every edit to hello.c needs a new compile.*

Open `hello.c` again and add two lines, so that it reads as follows.

```c title="hello.c" id="hello-v2"
#include <stdio.h>

int main(void) {
    printf("Hello, World!\n");
    printf("I am learning C.\n");
    printf("Edit, compile, run.\n");
    return 0;
}
```

Save it, leave nano, and run the program before compiling, then compile and run it again:

```console
$ ./hello
Hello, World!
$ gcc -Wall -Wextra hello.c -o hello && ./hello
Hello, World!
I am learning C.
Edit, compile, run.
$ echo $?
0
```

The first `./hello` still prints one line, because the executable on disk was built from the old source. After the compile the program prints all three lines. The `&&` between the two commands means "run the second command only if the first one succeeded". It saves typing, and it removes the trap from the [previous section](#compiler-errors): if the compile fails, the shell does not run the stale executable left behind by an earlier build. The last command, `echo $?`, is explained in [the next section](#exit-status).

When a program's behaviour does not match the code you are looking at, check first that you saved the file and compiled it again. [Multi-File Programs](/my-c-file-is-too-big-multifile-source-compilation) introduces `make`, which recompiles exactly the files that have changed, and [Building Your C Workbench](/c-development-environment) sets up an editor that can run the compile for you.

<Quiz id="q6" />

## The exit status {#exit-status}

When a program ends, it hands one small number back to the program that started it, here the shell. That number is the exit status, and it is what `main`'s `return` provides. By convention 0 means success and any other value means some kind of failure.

The shell keeps the exit status of the last command in a special variable, and `echo $?` prints it. After `./hello` it prints 0, the value of `return 0;`. A failed `gcc` exits with 1, and the shell uses 127 for "command not found". The `&&` operator tests exactly this number, and build tools such as `make` use it to decide whether to carry on.

If you change the last line of `hello.c` to `return 3;`, compile and run it, `echo $?` prints 3. The number can be any `int` that `main` returns, but the shell does not always see the same value, as the next question shows.

**Interview question.** A program ends with `return 300;`. What does `echo $?` print on Linux, and why?

> [!SOLUTION] Show solution
> 1. On Linux the operating system passes only the lowest 8 bits of the exit status to the parent process, so the shell sees a number from 0 to 255. Keeping the lowest 8 bits is the same as taking the remainder after dividing by 256.
> 2. Divide 300 by 256:
>
>    $$
>    300 = 1 \times 256 + 44
>    $$
>
> 3. The remainder is 44, so `echo $?` prints 44.

Which values are safe to return, the macros `EXIT_SUCCESS` and `EXIT_FAILURE`, and what happens when `main` has no `return` at all are rules of `main` itself, covered in [Anatomy of a C Program](/structure-of-a-c-program#exit-status).

<Quiz id="q7" />

## Exercise: predict a terminal session {#exercise}

You start in your home directory, `/home/alex`. The directory `~/projects/hello_world` contains the original one-line `hello.c` and a freshly compiled `hello`. You type the commands below. The fourth command opens `hello.c` in nano, where you change the message to `"Bye!\n"` and the last line to `return 2;`, save, and leave nano. Predict every line the shell prints.

```console
$ cd projects/hello_world
$ cd ..
$ cd -
$ nano hello.c
$ ./hello
$ echo $?
$ gcc -Wall -Wextra hello.c -o hello && ./hello
$ echo $?
```

> [!SOLUTION] Show solution
> 1. The first two `cd` commands print nothing; afterwards you are in `/home/alex/projects`, and the previous directory is `/home/alex/projects/hello_world`.
> 2. `cd -` returns to the previous directory and prints its name, `/home/alex/projects/hello_world`.
> 3. nano changes only the source file. `./hello` runs the executable compiled from the old source, so it prints `Hello, World!`, and `echo $?` prints 0.
> 4. The compile succeeds, so `&&` runs the new executable, which prints `Bye!`. The status of a command joined with `&&` is that of the last command that ran, here `./hello`, so `echo $?` prints 2.

<Quiz id="q8" />

Your Ubuntu system now has a compiler but only a bare terminal editor. [Building Your C Workbench](/c-development-environment) adds the debugger and the manual pages, connects VS Code to WSL, and explains where on the two file systems your projects should live.
