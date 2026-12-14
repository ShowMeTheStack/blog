---
title: "Building Your C Workbench: Packages, Editors, IDEs, and the Two File Systems"
slug: "c-development-environment"
date: "2026-12-13"
updated: "2026-12-13"
description: "Install the C toolchain and debugger with apt, edit in nano or in VS Code connected to WSL, and keep your projects on the file system that suits your tools. The chapter also compares CLion, Cygwin, MinGW-w64 and macOS as alternatives."
tags: [c-programming, apt, build-essential, gdb, nano, vscode, wsl, file-systems, clion, cygwin, mingw]
series: "c-programming"
series_order: 2
teaches: [apt-build-essential, gdb-install, nano-editing, vscode-remote-wsl, wsl-filesystem-interop, clion-setup, cygwin-vs-wsl-vs-mingw]
mentions: [apt, sudo, package-index, metapackage, man-pages, libc6-dev, compiler-diagnostics, nanorc, vim, vscode-server, cpptools, build-task, line-endings-crlf, case-sensitivity, ntfs, ext4, 9p-protocol, wslpath, cmake, msys2, cygwin1-dll, lp64-vs-llp64, xcode-command-line-tools, lldb]
prerequisites: [your-first-steps-into-c-programming]
merged_from: [how-to-install-c-development-packages-in-ubuntu, dont-like-vim-start-with-nano, how-do-i-connect-vscode-to-wsl-for-development, the-windows-file-system-and-the-wsl-file-systems-are-different, clion-a-professional-ide-for-c, how-do-i-install-cygwin-for-software-development]
---

[Your First Steps](/your-first-steps-into-c-programming) ended with Ubuntu running under WSL 2 and a hello-world program built by gcc. Writing many programs comfortably also needs the full build tools and a debugger, an editor you can drive without thinking, and a clear picture of where your files live, because Windows with WSL has two file systems that behave differently.

This chapter builds that workbench in the order you will use it and ends with the alternatives found in labs and on other machines: CLion, Cygwin, MinGW-w64 and macOS.

**Prerequisites:** [Your First Steps](/your-first-steps-into-c-programming): WSL 2 with Ubuntu, a terminal, and the edit, compile and run cycle.

## Installing the toolchain with apt {#apt-packages}

A C program needs more than a compiler: `#include <stdio.h>` needs a header file on disk, the program must be linked with the C library, and soon you will want a build tool and a debugger. Ubuntu delivers all of these as packages, archives of files together with a list of the other packages they need. The tool that installs them is `apt`. It changes system files, so you run it through `sudo`, which asks for your Linux password and runs that one command with administrator rights. The other shell commands here are those of [Just enough terminal](/your-first-steps-into-c-programming#terminal); [Introduction to the GNU/Linux Command Line](/introduction-to-the-gnulinux-command-line) covers the rest.

`apt` works from a local copy of the package index, the list of every package and version that Ubuntu's servers offer. Three commands cover almost everything you need:

```bash
sudo apt update
sudo apt upgrade
sudo apt install build-essential gdb manpages-dev
```

- `apt update` downloads a fresh copy of the index. It installs nothing.
- `apt upgrade` compares the installed packages with the index and installs newer versions of them.
- `apt install` downloads the named packages, plus every package they depend on, and installs them.

Run `update` before `install`. A stale index can name package files that the server has since replaced, and the download then fails with a "404 Not Found" error. If you followed the first chapter, `build-essential` is already installed and `apt` simply says so.

### What build-essential contains {#build-essential}

`build-essential` is a metapackage: it holds almost no files of its own and exists to pull in other packages. Its description calls it a list of the packages needed to build Debian packages, which is also the toolchain a C programmer needs; `apt-cache depends build-essential` prints it.

![The metapackage build-essential with five dependencies, gcc, g++, make, libc6-dev and dpkg-dev, and the separately named packages gdb and manpages-dev](figures/build-essential.svg)

*Figure 1. One install command brings in the compiler, the C library headers, make, the debugger and the manual pages. The green boxes are the parts you use for C.*

The parts in Figure 1 have distinct jobs:

- `gcc` is the compiler driver. It runs the preprocessor, the compiler proper, the assembler and the linker in turn; [Compile Time vs Run Time](/compile-time-versus-run-time#pipeline) takes that pipeline apart.
- `libc6-dev` supplies the C library's headers, such as `/usr/include/stdio.h`, and the files the linker needs to connect your program to the library. Without it, gcc can translate C but stops at `#include <stdio.h>` with "No such file or directory".
- `make` rebuilds a program from rules in a file called `Makefile`. [Multi-File Programs](/my-c-file-is-too-big-multifile-source-compilation#make) writes one.
- `g++` and `dpkg-dev` (tools for building Ubuntu packages) come along for free; C programming does not need them.

`gdb`, the GNU debugger, lets you stop a running program at a chosen line, execute it one line at a time and print its variables. It can show source lines and variable names only for a program compiled with `-g`, which stores that information in the executable ([Debugging with gdb](/simple-debugging-with-gdb#compile-with-debug-info) shows what it adds). The graphical debuggers of VS Code and CLion drive gdb underneath on Linux.

To confirm the installation, run `gcc --version`, `make --version` and `gdb --version`; each prints a version banner, and "command not found" means the package did not install. Later chapters add `valgrind` for [finding memory bugs](/memory-leaks-can-leave-you-broke), and the [CLion section](#clion) adds `cmake`.

> [!DEEPER] Going deeper: apt, dpkg and housekeeping
> - `apt` is a front end to `dpkg`, the program that unpacks package archives and records what is installed. `dpkg -L gdb` lists every file the gdb package installed, and `apt show gdb` describes a package before you install it. Scripts usually call `apt-get`, which has the same core operations and a stable output format.
> - An Ubuntu release freezes the version of most packages, so `apt upgrade` gives you the newest version within your release (plus security fixes), which may be older than the newest version upstream.
> - `sudo apt autoremove` removes packages that were installed only as dependencies and are no longer needed. `sudo apt autoclean` deletes downloaded package archives that the servers no longer offer. Neither is required for C work.
> - Minimal Ubuntu images, such as those built for containers, omit manual pages; the command `unminimize` restores them. The Ubuntu image for WSL normally includes them.

<Quiz id="q1" />

### Reading the manual for C functions {#man-pages}

The most reliable reference for a C library function is already on your machine: `manpages-dev` adds manual pages for the C library and the Linux system calls, and `man` displays them.

Manual pages are grouped into numbered sections. Section 1 holds user commands, section 2 system calls (requests to the kernel, such as `write`), and section 3 library functions (such as `printf` and `strlen`). When two pages share a name, plain `man printf` searches the sections in order and shows the first match, which is the page for the shell command `printf` in section 1. To get the C function, name the section:

- `man 3 printf` shows the C function: which header to include, the exact prototype, every conversion and the return value.
- `whatis printf` lists every page with that name, such as `printf (1)` and `printf (3)`.
- `man -k keyword` searches the one-line descriptions of all pages.

Inside `man`, Space moves forward a page, `b` moves back, `/word` searches and `q` quits.

<Quiz id="q2" />

## Editing in the terminal with nano {#nano}

A terminal editor is worth learning before a graphical one, because it works in every Linux terminal, including a remote server reached over `ssh`. Ubuntu installs nano by default. nano is modeless: anything you type goes straight into the file, and the most used commands are listed at the bottom of the screen.

`nano hello.c` opens the file `hello.c` in the current directory. If the file does not exist yet, nano starts with an empty buffer of that name and creates the file the first time you save.

![A nano window showing hello.c, with markers for the title bar, edit area, status line and the two help lines](figures/nano-screen.svg)

*Figure 2. The nano screen: title bar, edit area, status line and help lines.*

The help lines use a compact notation. `^X` means hold Ctrl and press X. `M-U` means hold Alt and press U; if your terminal keeps Alt for itself, press and release Esc and then press U. The commands you will use daily are these:

| Task | Keys | What happens |
|---|---|---|
| Save | `^O`, then Enter | nano shows the file name; Enter accepts it and the status line reports, for example, "Wrote 6 lines" |
| Exit | `^X` | if there are unsaved changes, nano asks "Save modified buffer?": `Y` then Enter saves and exits, `N` exits at once without saving |
| Cancel a question | `^C` | abandons the current prompt |
| Cut the current line | `^K` | pressing it again on the next lines collects them together |
| Copy the current line | `M-6` | |
| Paste | `^U` | inserts what was cut or copied at the cursor |
| Search | `^W` | type the text and press Enter; newer versions list `^F` on the help line, and there both keys search |
| Search and replace | `^\` | asks for the text, the replacement, then `Y`, `N` or `A` (all) for each match |
| Undo, redo | `M-U`, `M-E` | |
| Go to a line | `^_` | shown as `^/` in newer versions; type a line number, or line and column such as `4,32` |
| Help | `^G` | lists every command |
| Line numbers on or off | `M-N` | |
| Soft wrap long lines | `M-S` | displays a long line over several screen rows without changing the file |

Now write the first program of the workbench. Run `nano hello.c`, type the program below, save with `^O` and Enter, and leave with `^X`.

```c title="hello.c"
#include <stdio.h>

int main(void) {
    printf("Hello from my C workbench!\n");
    return 0;
}
```

Back at the prompt, `gcc -Wall -Wextra hello.c -o hello` builds it and `./hello` prints `Hello from my C workbench!`.

### From a compiler error to the right line {#error-to-line}

Every gcc diagnostic starts with a position written as `file:line:column`, and nano can open a file at such a position: `nano +LINE,COLUMN file`. Together they give a fast repair loop. Here is the program with the missing semicolon from [Your First Steps](/your-first-steps-into-c-programming#compiler-errors):

```c title="broken.c"
#include <stdio.h>

int main(void) {
    printf("Hello from nano\n")
    return 0;
}
```

> [!REALRUN] On a real machine
> gcc on Ubuntu rejects the program; its error position goes straight to nano, where typing `;` and saving with `^O` repairs line 4:
>
> ```text
> $ gcc broken.c -o broken
> broken.c: In function ‘main’:
> broken.c:4:32: error: expected ‘;’ before ‘return’
>     4 |     printf("Hello from nano\n")
>       |                                ^
>       |                                ;
>     5 |     return 0;
>       |     ~~~~~~
> $ nano +4,32 broken.c
> $ gcc broken.c -o broken
> $ ./broken
> Hello from nano
> ```
>
> gcc reports where the semicolon belongs, line 4, column 32, so `nano +4,32` puts the cursor there and the repair is one keystroke.

**Question.** Line 4 of `broken.c` is four spaces followed by `printf("Hello from nano\n")`. Why does gcc report column 32?

> [!SOLUTION] Show solution
> 1. gcc numbers columns from 1, so column $c$ is the position after the first $c - 1$ characters of the line.
> 2. Count the characters: 4 spaces, `printf` (6), `(` (1), the string with its two quote marks (`Hello from nano` is 15 characters and `\n` is written with 2, so 19), and `)` (1):
>
>    $$
>    4 + 6 + 1 + 19 + 1 = 31
>    $$
>
> 3. The semicolon belongs right after the 31st character, so gcc reports column $31 + 1 = 32$, which is also where `nano +4,32` places the cursor.

### Making nano comfortable {#nanorc}

nano reads settings from `~/.nanorc` in your home directory when it starts. Five settings make it much better for C:

```text title="~/.nanorc"
set linenumbers
set autoindent
set tabsize 4
set tabstospaces
set constantshow
```

`linenumbers` shows a line number in front of every line, which matches what gcc reports. `autoindent` starts each new line with the indentation of the previous one. `tabsize 4` displays a tab as four columns, and `tabstospaces` makes the Tab key insert spaces, so the file looks the same in every editor. `constantshow` keeps the cursor's line and column on the status line. Colours need no `include` line: Ubuntu's system-wide `/etc/nanorc` already loads the syntax definitions in `/usr/share/nano`, which colour C keywords, strings and comments as in Figure 2.

> [!WARNING]
> A `Makefile` needs a real tab at the start of each recipe line. nano's Makefile syntax, which Ubuntu's `/etc/nanorc` loads, makes Tab insert a real tab in files named `Makefile` even with `tabstospaces` set; `cat -A Makefile` shows it as `^I`. [Multi-File Programs](/my-c-file-is-too-big-multifile-source-compilation#make-rules) explains the rule.

> [!DEEPER] Going deeper: nano, vim and emacs
> nano began in 1999 as a free replacement for Pico, the editor of the Pine e-mail program from the University of Washington, and it still copies Pico's layout. Many experienced programmers use vim or emacs, which take longer to learn and edit faster. vim is modal: in normal mode keys are commands, so you press `i` to insert text, Esc to return to normal mode, and type `:wq` and Enter to save and quit. Ubuntu includes `vimtutor`, a half-hour interactive lesson.

<Quiz id="q3" />

## VS Code connected to WSL {#vscode-wsl}

As programs grow, a graphical editor pays off: a file tree, completion of names, errors underlined as you type, and a debugger you can click. Visual Studio Code is a Windows program, while your compiler, headers and files are in Ubuntu. The WSL extension connects the two by splitting VS Code in half.

![The VS Code window on Windows connected through the WSL extension to the VS Code Server in Ubuntu, which hosts the C/C++ extension and terminal, runs gcc and gdb, and reads ~/projects](figures/vscode-wsl.svg)

*Figure 3. The VS Code window on Windows and the server in Ubuntu that does the work.*

The window, with its editor, menus and keyboard handling, runs on Windows. When you open a folder in WSL, VS Code installs a small server in `~/.vscode-server` and starts it inside Ubuntu. The server reads and writes your files, runs the integrated terminal and hosts the extensions that work on code, such as the C/C++ extension. Commands therefore run in Linux, with Linux paths and headers.

### Setting up VS Code with WSL {#vscode-setup}

1. Install VS Code on Windows from code.visualstudio.com; VS Code itself is not installed inside Ubuntu. The installer adds the `code` command to the Windows PATH, which WSL also searches, so `code` works in Ubuntu too.
2. In VS Code, open the Extensions view (`Ctrl+Shift+X`) and install the extension named **WSL**, published by Microsoft (identifier `ms-vscode-remote.remote-wsl`). Older tutorials call it "Remote - WSL".
3. In the Ubuntu terminal, create a project folder in your Linux home directory and open it:

```bash
mkdir -p ~/projects/workbench
cd ~/projects/workbench
code .
```

The first time, `code .` downloads and installs the server, which needs an internet connection. The window shows **WSL: Ubuntu** in the remote indicator at the far left of the status bar, and File > Open Folder browses the Linux file system. You can also start from VS Code: press `Ctrl+Shift+P` for the Command Palette and run **WSL: Connect to WSL**, or **WSL: Connect to WSL using Distro...** if you have several distributions.

4. Install the C/C++ extension (`ms-vscode.cpptools`) while connected. Extensions that work on code must run where the code is, so the Extensions view offers a button labelled **Install in WSL: Ubuntu**. An extension installed only on the Windows side cannot see your Linux headers.
5. Open a terminal with Terminal > New Terminal (`` Ctrl+` ``). It is a bash shell in Ubuntu, already in the project folder.

### Your first project in VS Code {#vscode-project}

Create `workbench.c` in the project with File > New File, type the program, and save it.

```c title="workbench.c"
#include <stdio.h>

int main(void) {
    printf("Workbench check\n");
    printf("  editor:   nano or VS Code\n");
    printf("  compiler: gcc\n");
    printf("  debugger: gdb\n");
    return 0;
}
```

In the integrated terminal, `gcc -g workbench.c -o workbench`, with `-Wall -Wextra` as always, builds it with debugging information, and `./workbench` prints:

```text output-of="workbench.c"
Workbench check
  editor:   nano or VS Code
  compiler: gcc
  debugger: gdb
```

VS Code can also run the build. Terminal > Configure Default Build Task offers **C/C++: gcc build active file**; choosing it writes `.vscode/tasks.json`, and from then on `Ctrl+Shift+B` compiles the active file with `-g` into an executable of the same name, which the Run and Debug view can start under gdb.

Two checks confirm that the window works in Linux: the remote indicator says **WSL: Ubuntu**, and `pwd` in the terminal prints a path under `/home/`. A folder opened from Windows Explorer can fail both; **WSL: Reopen Folder in WSL** in the Command Palette fixes that.

**Question.** A student's VS Code window underlines `#include <stdio.h>` with "cannot open source file", yet `gcc -Wall -Wextra hello.c -o hello` in an Ubuntu terminal works. The status bar shows no WSL indicator. What is wrong, and how is it fixed?

> [!SOLUTION] Show solution
> 1. The compiler works, so the Linux side is fine: `libc6-dev` is installed and `/usr/include/stdio.h` exists.
> 2. The missing indicator means the window is not connected to WSL. The C/C++ extension is therefore running on Windows, where there is no `/usr/include`, and it reports the header as missing.
> 3. Fix the connection: open the folder from Ubuntu with `code .`, or run **WSL: Connect to WSL** and reopen the folder. Then make sure the C/C++ extension is installed in WSL: Ubuntu. The underline disappears once the extension runs where the headers are.

<Quiz id="q4" />

## The two file systems {#two-file-systems}

Where you save a project decides how fast your builds run and which surprises you meet, because the same laptop now holds two separate file systems.

Windows keeps its files on an NTFS drive such as `C:`. WSL 2 runs Ubuntu in a lightweight virtual machine, as [the first chapter](/your-first-steps-into-c-programming#wsl1-vs-wsl2) explained, and Ubuntu's files live in a Linux ext4 file system stored inside a virtual disk file on the Windows drive. Each system reaches the other's files through a bridge that WSL provides.

![The Windows NTFS drive at the top and the WSL 2 ext4 file system at the bottom, with arrows showing that Linux sees C:\Users\asha\Documents as /mnt/c/Users/asha/Documents and Windows sees /home/asha/projects as \\wsl.localhost\Ubuntu\home\asha\projects](figures/two-filesystems.svg)

*Figure 4. One folder on each side and the name by which the other side reaches it.*

### Crossing between them {#crossing-over}

From Linux, the Windows drives appear under `/mnt`. Drive `C:` is `/mnt/c`, so `C:\Users\asha\Documents` is `/mnt/c/Users/asha/Documents`: drop the colon, write the drive letter in lower case after `/mnt/`, and turn each backslash into a slash.

From Windows, the Linux files appear as a network location. Typing `\\wsl.localhost\Ubuntu` into the address bar of File Explorer shows the files of the Ubuntu distribution, and `\\wsl.localhost\Ubuntu\home` continues into the home folders, so Asha's project folder is `home\asha\projects` below that. The older form `\\wsl$\Ubuntu` still works. The name after the host is the distribution name that `wsl -l -v` prints in PowerShell, for example `Ubuntu` or `Ubuntu-24.04`.

Inside Ubuntu, `explorer.exe .` opens the current Linux folder in File Explorer (WSL runs Windows programs by file name), and `wslpath` converts paths: `wslpath -w ~/projects` prints the Windows form of a Linux path, and `wslpath 'C:\Users\asha'` the Linux form of a Windows one.

Each bridge has a cost. Under WSL 2, Linux reaches `/mnt/c` through a Windows file server that speaks the 9P file-sharing protocol across the virtual machine boundary, so every file open, read and status check becomes a message and a reply. One small compile hardly notices, but tools that touch thousands of files, such as `make` checking timestamps or `git status`, run many times slower. Windows programs working on `\\wsl.localhost` pay the same cost in the other direction.

So keep each project on the file system of the tools that do the heavy work. For this series those are gcc, make, gdb and the VS Code Server, all in Ubuntu, so projects belong under `~/projects`. Use `/mnt/c` to copy files in or out, for example to hand in an assignment.

> [!DEEPER] Going deeper: WSL 1, editing from Windows, and permissions
> - WSL 1 has no virtual machine. It translates Linux system calls into Windows ones and stores the Linux files as NTFS files in the distribution's folder under AppData, with Linux permissions kept in extra metadata. Windows programs that edited those files directly did not maintain the metadata and could leave files Linux no longer handled correctly. Under WSL 2 the files sit inside the ext4 virtual disk. In both versions, `\\wsl.localhost` is the supported way in from Windows. Access to `/mnt/c` is faster under WSL 1, since no virtual machine boundary is crossed.
> - File Explorer also lists the distributions under a Linux entry in its navigation pane. In Command Prompt, `cd` cannot change to a network path; `pushd \\wsl.localhost\Ubuntu\home\asha` works by mapping a temporary drive letter, and PowerShell accepts the path with plain `cd`.
> - Linux permissions do not map cleanly onto Windows ones. By default every file under `/mnt/c` is listed with the permissions `rwxrwxrwx`, and `chmod` has no lasting effect. Adding the `metadata` option to the automount section of `/etc/wsl.conf` makes WSL store Linux permissions alongside the Windows files. A tool such as `ssh`, which refuses to use a private key that others can read, therefore rejects keys kept on `/mnt/c` unless that option is on.

<Quiz id="q5" />

### Case sensitivity {#case-sensitivity}

Linux file systems treat names that differ only in case as different names. In an Ubuntu folder, `touch notes.txt NOTES.txt` creates two files, and `ls` lists both. NTFS is case-preserving: it keeps the capitalisation you used when you created a file. By default, though, Windows looks names up without regard to case, so opening `NOTES.TXT` finds `notes.txt`, and a second file differing only in case cannot be created. `fsutil.exe file setCaseSensitiveInfo` followed by a folder and `enable` makes that one Windows folder case-sensitive; `queryCaseSensitiveInfo` reports the setting.

For a C programmer this matters because `#include` is a file lookup. A program written on Windows with a wrongly capitalised header name compiles there, because Windows finds `stdio.h` when asked for `Stdio.h`. Moved to Linux, it stops at the first line:

> [!REALRUN] On a real machine
> gcc on Ubuntu, compiling a hello-world program whose first line is `#include <Stdio.h>`:
>
> ```text
> $ gcc shout.c -o shout
> shout.c:1:10: fatal error: Stdio.h: No such file or directory
>     1 | #include <Stdio.h>
>       |          ^~~~~~~~~
> compilation terminated.
> ```
>
> The header exists as `/usr/include/stdio.h`, all lower case, and the lookup in ext4 matches names exactly. A missing header is a fatal error, so gcc stops at once instead of reporting further problems.

The same applies to your own headers when you split programs into several files in [Multi-File Programs](/my-c-file-is-too-big-multifile-source-compilation): write every file name in `#include` exactly as it is spelled on disk.

<Quiz id="q6" />

### Line endings {#line-endings}

A text file marks the end of each line with control characters, and the two systems disagree about which. Linux ends a line with one byte, line feed (LF, value 10, written `\n` in C). Windows tradition uses two bytes, carriage return (CR, value 13, written `\r`) followed by line feed. The line `hello` is therefore 6 bytes in a Linux file and 7 bytes in a Windows one. The command `cat -A file` makes the difference visible by showing each CR as `^M` and each line end as `$`.

**Question.** The `hello.c` above has 6 lines and is 97 bytes long with Linux line endings. How long is it after a Windows editor saves it with CRLF line endings?

> [!SOLUTION] Show solution
> 1. Each line, including the last one, ends with LF. Converting to CRLF inserts one CR byte before every LF and changes nothing else.
> 2. With 6 lines, 6 bytes are added:
>
>    $$
>    97 + 6 \times 1 = 103
>    $$
>
> 3. So the file grows to 103 bytes, and `cat -A` shows its first line as `#include <stdio.h>^M$`.

gcc accepts CRLF source files, so a C program saved by a Windows editor still compiles and runs. Other tools are less forgiving. In a bash script with CRLF endings, the CR becomes part of the last word on each line, so the line `cd /tmp` fails with `cd: $'/tmp\r': No such file or directory`, where bash writes the invisible CR as `\r`. A C program that reads text lines sees an extra `'\r'` before each `'\n'`, a detail that [Working with Files](/files-as-databases-writing-and-reading-files#text-vs-binary) returns to.

VS Code shows `LF` or `CRLF` in the status bar; clicking it converts the current file. In Ubuntu, `sed -i 's/\r$//' file.c` removes the CR bytes, and `git config --global core.autocrlf input` makes git convert CRLF to LF when you commit. Files you create inside Ubuntu, with nano or with VS Code connected to WSL, get LF endings from the start, which is one more reason to work on the Linux side.

<Quiz id="q7" />

## Other workbenches: CLion, Cygwin, MinGW-w64 and macOS {#alternatives}

This series assumes WSL with nano or VS Code, but labs often install CLion or Cygwin, a course may ask for a native Windows program, and many students use Macs. The setups differ most in the kind of program they produce.

| Workbench | What it is | Programs it builds | Debugger |
|---|---|---|---|
| WSL 2 | a real Linux kernel in a lightweight virtual machine | Linux programs, the same as on any Ubuntu machine | gdb |
| Cygwin | GNU tools on Windows plus `cygwin1.dll`, which provides the POSIX API | Windows `.exe` files that need `cygwin1.dll` to run | gdb |
| MinGW-w64 | gcc ported to Windows, using Microsoft's C runtime | native Windows `.exe` files with no POSIX layer | gdb |
| macOS | Apple's command line tools | macOS programs, built by clang | lldb |

### CLion {#clion}

CLion is an integrated development environment (IDE) from JetBrains for Windows, macOS and Linux. Since 2025 it has been free for non-commercial use, which includes learning; students can also apply for an educational licence, and paid work needs a commercial one.

CLion organises every project around CMake, a build-system generator: a file called `CMakeLists.txt` names the program and its source files, and CLion runs CMake to build it, by default in a folder named `cmake-build-debug`. Choose New Project, then C Executable, set the language standard (C17 matches this series) and pick a location. CLion creates `main.c` with a hello-world program and the matching `CMakeLists.txt`. The green Run triangle builds and runs it, and the output appears in the Run tool window.

The toolchain (compiler, CMake, make and debugger) is chosen under Settings > Build, Execution, Deployment > Toolchains. On Windows, CLion bundles MinGW-w64 and selects it by default, so a new project builds a native Windows program. To use the same Linux tools as this series, add a toolchain of type WSL and move it to the top of the list; CLion then runs CMake, gcc and gdb inside Ubuntu, which needs `sudo apt install cmake` as well. On macOS and Linux CLion bundles no compiler and uses the ones installed on the system.

### Cygwin {#cygwin}

Cygwin is a collection of GNU and other open-source tools for Windows, built on one library, `cygwin1.dll`, that implements the POSIX programming interface (the standard Unix system calls such as `fork` and `open`) on top of Windows. Programs are recompiled from source with Cygwin's gcc. The result is a Windows `.exe` that calls `cygwin1.dll`, so it cannot run on a machine without that DLL, and Cygwin cannot run Linux executables at all.

To install it, download `setup-x86_64.exe` from cygwin.com; since version 3.4 in 2022, Cygwin supports only 64-bit Windows. Choose Install from Internet, keep the root directory `C:\cygwin64` and the other defaults, and pick a nearby mirror. On the package screen, set the view to Full and search for `gcc-core` (the C compiler), `make` and `gdb`; each shows Skip in the New column until you choose a version. The Cygwin64 Terminal then gives you bash, with drive `C:` at `/cygdrive/c`. Running the installer again adds or updates packages.

### MinGW-w64 and MSYS2 {#mingw}

MinGW-w64 is gcc ported to Windows. It produces ordinary Windows programs that call Microsoft's C runtime directly, with no compatibility DLL, which suits a course that wants a standalone `.exe`. Without a POSIX layer, Unix-only functions such as `fork` do not exist. The convenient installer is MSYS2 from msys2.org: in its UCRT64 shell, `pacman -S mingw-w64-ucrt-x86_64-gcc` installs the compiler. MinGW-w64 is the maintained successor of the original MinGW project.

### macOS {#macos}

On a Mac, the Command Line Tools from [Your First Steps](/your-first-steps-into-c-programming#other-systems) provide clang, make and the system headers, and the command `gcc` runs clang. The debugger is lldb, because gdb does not support Apple silicon Macs. Recent macOS versions start pico when you type `nano`; Homebrew's `nano` package installs the real one. VS Code runs natively on macOS and needs no WSL extension.

**Question.** A Linux executable built on Ubuntu is copied to four machines: Windows with WSL 2, Windows with only Cygwin, Windows with only MinGW-w64, and a Mac. On which can it run unchanged, and why not on the others?

> [!SOLUTION] Show solution
> 1. A Linux executable is a file in the ELF format that makes Linux system calls. It runs only where a Linux kernel, or a faithful translation of one, loads it.
> 2. WSL 2 runs a real Linux kernel, so the program runs there unchanged.
> 3. Cygwin and MinGW-w64 both produce and run Windows programs in the PE format. Cygwin offers Linux-like system calls only to programs recompiled against `cygwin1.dll`, and MinGW-w64 offers none, so on both machines you must recompile from source.
> 4. macOS uses its own Mach-O executable format and its own kernel interface, so the Mac also needs a recompilation from source, with clang.

> [!DEEPER] Going deeper: the same source, different answers
> Portable C code compiles everywhere, but some answers depend on the platform. 64-bit Linux, macOS and 64-bit Cygwin use the LP64 data model, in which `long` and pointers are 8 bytes. 64-bit Windows, and therefore MinGW-w64, uses LLP64, in which `long` stays at 4 bytes while pointers are 8. A program that stores a pointer in a `long`, or prints a `long` assuming it holds 64 bits, works on one and breaks on the other. [Seeing C Run](/see-the-c-workbench#ilp32-vs-lp64) compares the data models, and [Data Types](/types-in-c#stdint) shows the fixed-width types that make code independent of them. Text files differ too: on Windows, a C program that writes `"\n"` to a file opened in text mode gets CR LF on disk, as [Working with Files](/files-as-databases-writing-and-reading-files#text-vs-binary) explains.

<Quiz id="q8" />

## Exercise: rescue a project from the Windows drive {#exercise-rescue}

A classmate wrote `hello.c` in Notepad and saved it in `C:\Users\asha\cprog`. In WSL, gcc builds it from `/mnt/c/Users/asha/cprog`, but `git status` there is slow and a shell script in the same folder fails with a `$'\r'` error. Move the project to the right place, fix its line endings, open it in VS Code connected to WSL, and build it. Use the size of `hello.c` to check that the line endings really changed.

> [!SOLUTION] Show solution
> 1. Copy the folder from the Windows drive into the Linux file system, where the Linux tools work fastest:
>
>    `cp -r /mnt/c/Users/asha/cprog ~/projects` and then `cd ~/projects/cprog`.
> 2. Check the line endings. `cat -A hello.c` shows `^M$` at the end of each line, so the file has CRLF endings. If it is the 6-line `hello.c` of this chapter, `wc -c hello.c` reports 103 bytes.
> 3. Remove the CR bytes from the source and the script with `sed -i 's/\r$//' hello.c *.sh`. Each line loses one byte, so the size returns to
>
>    $$
>    103 - 6 = 97 \text{ bytes}
>    $$
>
>    and `cat -A` now shows a plain `$` at each line end.
> 4. Run `code .`. Check that the remote indicator says **WSL: Ubuntu** and the status bar says `LF`.
> 5. In the integrated terminal, `gcc -Wall -Wextra -g hello.c -o hello` builds the program and `./hello` runs it. Commands such as `git status` are now fast, because every file access stays inside the ext4 file system.

With the workbench in place, [Seeing C Run](/see-the-c-workbench) adds a second one in the browser that draws a program's memory as it runs, and [A Gentle Tour of C](/a-very-gentle-introduction-to-c) then tours the language: variables, input and output, decisions, loops, arrays, strings and functions.
