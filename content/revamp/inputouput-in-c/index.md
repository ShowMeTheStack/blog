---
title: "Standard Streams, Buffering, and File Descriptors"
slug: "inputouput-in-c"
date: "2024-03-31T04:47:41.215Z"
updated: "2026-12-13"
description: "Under every FILE stream sits a file descriptor, a small integer the operating system uses for an open file. This chapter shows how descriptors are numbered, how stdio buffers output on its way to them, and how close, open, dup and dup2 redirect a stream from inside a program."
tags: [c-programming, file-descriptors, buffering, fflush, setvbuf, dup2, open, posix]
series: "c-programming"
series_order: 33
teaches: [file-descriptors, stdio-buffering-modes, fflush, line-vs-full-buffering, close-and-reopen-fd, dup2, fopen-vs-open]
mentions: [stdin-stdout-stderr, file-streams-vs-descriptors, shell-redirection, scanf-return-value, errno, perror, feature-test-macros, short-writes, setvbuf, exit-vs-_exit, fsync, fork-buffer-duplication, open-file-description, o-append, freopen, fdopen-fileno, umask, function-pointer]
prerequisites: [basic-inputoutput-channels, structure-of-a-c-program, function-pointers-are-easy]
merged_from: [inputouput-in-c]
---

A program that prints a line and then crashes may leave that line on the screen when run in a terminal, and leave nothing at all when its output goes to a file. A program that sends its output to a file by closing descriptor 1 and opening the file may produce an empty file. Both puzzles have the same cause: between `printf` and the file there are two layers, a buffer inside the C library and a descriptor table inside the operating system, and each layer has its own rules.

[Talking to the Terminal](/basic-inputoutput-channels#standard-streams) introduced the three standard streams, the descriptors 0, 1 and 2 under them, and the three buffering modes. This chapter shows how descriptors are numbered, when a `FILE` buffer is emptied, and how a program can make descriptor 1 lead to a file and back again.

**Prerequisites:** [Talking to the Terminal](/basic-inputoutput-channels) for `stdin`, `stdout`, `stderr` and redirection with `>`; [Anatomy of a C Program](/structure-of-a-c-program) for `argc` and `argv`; [Function Pointers and Callbacks](/function-pointers-are-easy) for the final exercise.

## File descriptors: the kernel's numbers for open files {#file-descriptors}

Every file, terminal, pipe and network connection that a Linux or macOS program uses is reached through a file descriptor, and redirection works by changing what a descriptor refers to.

The kernel keeps one descriptor table for each process. A descriptor is an index into that table: a small non-negative `int`. Each used entry points to an open file description, a kernel record created by one successful `open`. The description holds the current offset in the file (where the next `read` or `write` happens) and the access mode and status flags, such as write-only or append. The description in turn refers to the file itself.

![A descriptor table with rows 0 to 4; rows 0, 1 and 2 lead to one description for the terminal, rows 3 and 4 to descriptions for a.txt and b.txt](figures/fd-table.svg)

*Figure 1. Three levels: descriptors, open file descriptions, and files.*

Descriptors 0, 1 and 2 are a convention. A process does not receive them from the kernel when it starts. It inherits them from the process that started it, usually the shell, which opened the terminal once and arranged for 0, 1 and 2 to refer to it. That is why the three share one description in Figure 1. The C library builds `stdin`, `stdout` and `stderr` on descriptors 0, 1 and 2, but nothing stops a program from closing them or from starting with one of them already closed.

> [!DEFINITION] open, close and the lowest-numbered rule
> `open(path, flags, ...)`, declared in `<fcntl.h>`, opens the file named by the string `path` and returns a new descriptor, or -1 on failure with the reason stored in `errno`. The flags combine an access mode (`O_RDONLY`, `O_WRONLY` or `O_RDWR`) with options such as `O_CREAT`, `O_TRUNC` and `O_APPEND`. With `O_CREAT`, a third argument gives the permission bits for a new file, such as `0644`. POSIX requires that `open` return the lowest-numbered descriptor not currently open in the process. `int close(int fd)`, declared in `<unistd.h>`, frees the descriptor so its number can be reused.

The program below opens two files, closes the first, and opens a third. Like every program in this chapter, it starts with `#define _POSIX_C_SOURCE 200809L`. With `gcc -std=c17`, the C library hides names that the C standard does not define, such as `fileno` and `pread`, unless the program asks for a version of POSIX with this macro, which must come before the first `#include`.

```c title="fdnum.c"
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

int main(void) {
    int a = open("a.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    int b = open("b.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (a < 0 || b < 0) {
        perror("open");
        return 1;
    }
    printf("a = %d, b = %d\n", a, b);

    close(a);                       /* descriptor 3 becomes free */
    int c = open("c.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    printf("c = %d\n", c);
    printf("fileno(stdout) = %d\n", fileno(stdout));

    close(b);
    close(c);
    return 0;
}
```

It prints `a = 3, b = 4`, then `c = 3`, then `fileno(stdout) = 1`. Descriptors 0, 1 and 2 are taken, so the first `open` receives 3 and the second 4. After `close(a)`, 3 is the lowest free number, so the third `open` receives 3 again even though 4 is still in use. The function `fileno` returns the descriptor under a stream, which for `stdout` is 1. When `open` fails, `perror` prints the given text followed by a description of `errno`, for example `open: Permission denied`.

**Question.** A process has descriptors 0 to 5 open. It calls `close(4)` and then `close(1)`, and then opens two files. Which descriptors do the two calls to `open` return?

> [!SOLUTION] Show solution
> 1. After the two calls to `close`, the open descriptors are 0, 2, 3 and 5, so the free numbers are 1, 4, 6, 7 and so on.
> 2. The order in which descriptors were closed does not matter. Each `open` takes the lowest free number:
>
>    $$
>    \begin{aligned}
>    \text{first open} &= \min\{1, 4, 6, \ldots\} = 1\\
>    \text{second open} &= \min\{4, 6, \ldots\} = 4
>    \end{aligned}
>    $$
>
> 3. The first file therefore becomes descriptor 1, which is where `stdout` writes. [Pointing descriptor 1 somewhere else](#close-and-reopen) uses exactly this effect.

> [!DEEPER] Going deeper: limits, leaks and close
> - A process may hold only a limited number of descriptors, often 1024 by default on Linux (`ulimit -n`). A long-running program that opens files in a loop without closing them eventually gets `EMFILE` from `open`.
> - Descriptors stay open across the start of a new program unless they were opened with `O_CLOEXEC` (close on exec), which servers use so that child programs do not inherit private files.
> - `close` can report an error from an earlier `write`, for example on a network file system. On Linux it frees the descriptor even then, so calling it again on the same number is a bug: another `open` may already have reused it.

<Quiz id="q1" />

### Reading and writing raw bytes {#read-write}

At the descriptor level there is no formatting and no buffer. `read(fd, buf, n)` asks the kernel for up to `n` bytes from descriptor `fd`, stores them in `buf`, and returns how many it delivered, 0 at the end of the input, or -1 on error. `write(fd, buf, n)` hands up to `n` bytes from `buf` to the kernel and returns how many it accepted, or -1. Both calls return an `ssize_t`, a signed version of `size_t`, wide enough to hold either a count or -1.

Both calls may do less than asked, and a correct program expects it. A `read` from a terminal usually returns one line at most, since the terminal hands over input a line at a time. A `read` from a pipe returns whatever is waiting at that moment. A `write` to a pipe or a socket can accept only part of the data when a signal arrives in the middle. A short count is not an error, so code that writes must loop until everything is out.

```c title="copyfd.c"
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <unistd.h>

static int write_all(int fd, const char *p, size_t n) {
    while (n > 0) {
        ssize_t w = write(fd, p, n);
        if (w < 0)
            return -1;
        p += w;                     /* skip what was written */
        n -= (size_t)w;
    }
    return 0;
}

int main(void) {
    char buf[4096];
    ssize_t got;
    while ((got = read(STDIN_FILENO, buf, sizeof buf)) > 0)
        if (write_all(STDOUT_FILENO, buf, (size_t)got) < 0) {
            perror("write");
            return 1;
        }
    if (got < 0)
        perror("read");
    return got < 0;
}
```

This is `cat` without any options: it copies standard input to standard output in blocks of up to 4096 bytes. Given `hello, descriptors` through a pipe, it prints that line back, and given a 100000-byte file with `<` and `>`, it produces an identical copy. The loop in `write_all` advances `p` past the bytes the kernel accepted and asks again for the rest.

A call interrupted by a signal before it transferred anything fails with `errno` set to `EINTR`; robust code retries it, while `copyfd.c` stays short and treats it as an error. [System calls](/system-calls#up-close) follows one system call into the kernel and back.

<Quiz id="q2" />

## What a FILE adds: the stdio buffer {#stdio-buffer}

Every `read` and `write` is a system call: the processor leaves the program, enters the kernel, does the work and returns. That round trip costs far more than copying one byte, so writing a text one character at a time with `write` would be slow. A `FILE` solves this by collecting characters in a buffer in the program's own memory and calling `write` once for many of them.

In a typical C library, a `FILE` object holds the descriptor it sits on, a pointer to its buffer, how much of the buffer is in use, the buffering mode, and the error and end-of-file flags. `putchar('x')` usually only copies one byte into the buffer and returns. The bytes reach the kernel later, when the library calls `write`.

![Four stacked boxes: printf, the FILE buffer, the kernel page cache, and the disk, with write() between the buffer and the kernel and fsync between the kernel and the disk](figures/buffer-path.svg)

*Figure 2. A byte written with printf passes through two caches before it reaches the disk.*

Figure 2 shows that "written" can mean three things. After `printf` returns, the bytes are in the `FILE` buffer and vanish if the process dies. After `write`, the kernel holds them, and they survive a crash of the program. Only once the kernel has written them to the device do they survive a power failure.

### Choosing a mode with setvbuf {#setvbuf}

The three modes from [Talking to the Terminal](/basic-inputoutput-channels#redirection-and-buffering) are named by macros in `<stdio.h>`: `_IOFBF` for fully buffered, `_IOLBF` for line buffered and `_IONBF` for unbuffered. A program can choose one itself with `setvbuf`.

> [!DEFINITION] setvbuf
> `setvbuf(stream, buf, mode, size)`, declared in `<stdio.h>`, sets the buffering mode of the `FILE` pointer `stream`. If `buf` is a null pointer, the library allocates a buffer of a size it chooses, guided by `size`; otherwise it uses the array `buf` of `size` bytes, which must stay alive as long as the stream uses it. It returns 0 on success. It may be called only after the stream is opened and before any other operation on it. `setbuf(stream, NULL)` is a shorter way to make a stream unbuffered.

A buffer passed to `setvbuf` must outlive the stream's use of it. A local array declared in `main` and given to `stdout` is a classic bug: `main` returns, the array's lifetime ends, and only then does `exit` flush `stdout` from that array.

The program below picks a mode from its command line, prints one full line and one partial line, and then ends with `_exit`, a POSIX function from `<unistd.h>` that ends the process immediately without flushing any stream.

```c title="lost.c"
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char *argv[]) {
    int mode = _IOFBF;                       /* fully buffered */
    if (argc > 1 && strcmp(argv[1], "line") == 0)
        mode = _IOLBF;                       /* line buffered */
    if (argc > 1 && strcmp(argv[1], "none") == 0)
        mode = _IONBF;                       /* unbuffered */
    if (setvbuf(stdout, NULL, mode, BUFSIZ) != 0)
        return 1;

    printf("one\n");
    printf("two, no newline");
    _exit(0);                  /* ends at once, without flushing */
}
```

The output reveals what each mode had already passed to the kernel when the process ended:

| Run | What appears |
|---|---|
| `./lost` | nothing |
| `./lost line` | `one` and its newline |
| `./lost none` | `one`, a newline, and `two, no newline` |

See has no `_exit`, so its version of the program ends with `abort()`, which also leaves the buffers unflushed. It has no command line either: the mode is a variable at the top, set to line buffering, which prints `one` and loses the partial line. Change it to `_IOFBF` or `_IONBF` and run again to see the other two rows of the table.

<SeeLink src="verify/see/lost.c" fault="abort() was called" label="Step through this in See" />

In full mode both strings were still in the buffer. In line mode the newline after `one` sent that line to `write`, and the partial second line was lost. Unbuffered, each `printf` called `write` before it returned. Replacing `_exit(0)` with `exit(0)` or `return 0` prints both strings in every mode, because `exit` flushes and closes every open stream before the process ends, and returning from `main` calls `exit`. A crash, such as a segmentation fault, also ends the process without flushing, and so does `abort` in the GNU C library, so whatever sits in a buffer is lost. The C standard's version of `_exit` is `_Exit` in `<stdlib.h>`; whether it flushes is left to the implementation, and on POSIX systems it does not.

<Quiz id="q3" />

### Line versus full buffering {#line-vs-full}

When a program does not call `setvbuf`, the library chooses. The C standard says that `stdin` and `stdout` are fully buffered exactly when they are not connected to an interactive device, and that `stderr` is never fully buffered. The GNU C library, used by most Linux systems, makes the decision for `stdout` at its first output by asking whether descriptor 1 is a terminal: if so, the stream is line buffered, and if it leads to a file or a pipe, fully buffered. `stderr` is unbuffered there. A stream opened with `fopen` on an ordinary file is fully buffered.

A line-buffered stream is flushed when a newline is written, when its buffer fills, and when the program reads from an unbuffered or line-buffered input stream, such as `stdin` on a terminal, and the library must fetch new characters. The C standard describes this last rule as the intended behaviour, and the GNU C library follows it, so a prompt such as `printf("Name: ")` normally appears before `scanf` waits. A fully buffered stream is flushed only when the buffer is full, by `fflush`, and by `exit`.

How big is "full"? The library picks a size, often the block size that the kernel reports for the file. `BUFSIZ` from `<stdio.h>` is only the size that `setbuf` assumes; it need not equal the size the library uses for its own buffers.

> [!REALRUN] On a real machine
> gcc and the GNU C library on x86-64 Linux. `bufsize` calls `putchar('x')` in a loop with `stdout` redirected to a file and, after each call, asks the kernel for the file's size with `fstat`; it stops when the size is no longer 0. `speed` writes 1,000,000 bytes, either with one `write` call per byte (`raw`) or with `putchar` (`stdio`).
>
> ```text
> $ ./bufsize > bs.txt
> first write after 4097 characters, file size 4096
> st_blksize = 4096, BUFSIZ = 8192
> $ time ./speed raw > sp.txt
> real	0m0.141s
> user	0m0.025s
> sys	0m0.116s
> $ time ./speed stdio > sp.txt
> real	0m0.005s
> user	0m0.005s
> sys	0m0.000s
> ```
>
> The tracing tool `strace` counted the `write` calls of each version. Its summary for `raw`, then for `stdio`:
>
> ```text
> % time     seconds  usecs/call     calls    errors syscall
> 100.00    1.085157           1   1000000           write
>
> % time     seconds  usecs/call     calls    errors syscall
>   0.00    0.000000           0       245           write
> ```
>
> The library used a 4096-byte buffer, equal to the block size of the file and half of `BUFSIZ`. The buffer filled at the 4096th character, and the 4097th call to `putchar` found no room, so it passed the full buffer to `write`. One million system calls took 0.141 seconds and 245 took 0.005 seconds, about 28 times faster. The times measured under `strace` are larger because tracing slows every call.

**Question.** `stdout` is fully buffered with a 4096-byte buffer, and a program writes 1,000,000 characters with `putchar` and returns from `main`. Explain why exactly 245 calls to `write` happen, and how many bytes the last one carries.

> [!SOLUTION] Show solution
> 1. Each time the buffer is full and another character arrives, the library writes 4096 bytes. The number of complete buffers is
>
>    $$
>    \left\lfloor \frac{1\,000\,000}{4096} \right\rfloor = 244
>    $$
>
>    Since 1,000,000 is not a multiple of 4096, another character always arrives after each of these full buffers, so all 244 writes happen inside the loop.
> 2. The bytes left in the buffer at the end are
>
>    $$
>    \begin{aligned}
>    244 \times 4096 &= 999\,424\\
>    1\,000\,000 - 999\,424 &= 576
>    \end{aligned}
>    $$
>
> 3. Returning from `main` calls `exit`, which flushes those 576 bytes with one more `write`, for a total of $244 + 1 = 245$ calls.

### fflush and what it promises {#fflush}

`int fflush(FILE *stream)` passes everything in an output stream's buffer to `write` at once. It returns 0 on success and `EOF` on a write error. `fflush(NULL)` flushes every output stream the program has open, which is useful just before a program does something that bypasses stdio.

Three facts about `fflush` come up often in interviews.

1. `fflush(stdin)` is undefined behaviour in the C standard, which defines `fflush` only for output streams. POSIX gives it a meaning only for input from a seekable file, so it cannot portably throw away what a user typed at a terminal. To discard the rest of an input line, read characters with `getchar` up to the newline, as [Talking to the Terminal](/basic-inputoutput-channels#bad-input) shows.
2. `fflush` moves bytes from the buffer into the kernel, the middle arrow of Figure 2. It does not force them onto the disk. The POSIX function `fsync(fd)` waits until the kernel has written a file's data to the device, so a program that must not lose a record after a power failure calls `fflush(f)` and then `fsync(fileno(f))`.
3. `fclose` flushes the stream, closes its descriptor and frees the buffer. Like `fflush`, it hands the data to the kernel and does not wait for the disk. A write error that happens during that final flush is reported only through the return value of `fclose`, so careful programs check it.

> [!DEEPER] Going deeper: fork copies the buffer
> The POSIX call `fork` creates a new process that is a copy of the caller, including every `FILE` buffer in its memory. Take a program that calls `printf("hello\n")`, then `fork()`, then `printf("world\n")`. On a terminal, `stdout` is line buffered, so `hello` has already gone to the kernel before `fork`, and the output is `hello`, `world`, `world`. Through a pipe, `stdout` is fully buffered and `hello` is still in the buffer when the process is copied, so each process flushes its own copy at exit and the output is `hello`, `world`, `hello`, `world`. Calling `fflush(stdout)` before `fork` removes the difference. [Creating processes](/processes-creating-processes#buffering) explains `fork` itself.

<Quiz id="q4" />

<Quiz id="q5" />

### The input side has a buffer too {#input-buffering}

`stdin` is buffered in the same way. When `scanf` needs a character and the buffer is empty, the library calls `read` for a whole buffer's worth, and the kernel returns as much as is available. Whatever `scanf` does not consume stays in the `FILE` buffer, where `read` cannot see it.

```c title="mixread.c"
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <unistd.h>

int main(void) {
    int n, m;
    char raw[64];

    if (scanf("%d", &n) != 1)
        return 1;
    ssize_t got = read(STDIN_FILENO, raw, sizeof raw);
    printf("scanf read %d\n", n);
    printf("read() got %zd bytes\n", got);
    if (scanf("%d", &m) == 1)
        printf("scanf still finds %d\n", m);
    return 0;
}
```

Run as `./mixread < nums.txt`, where the file holds the two lines `12` and `34`, it prints `scanf read 12`, then `read() got 0 bytes`, then `scanf still finds 34`. The first `scanf` caused one `read` that fetched all 6 bytes of the file into the `FILE` buffer, and it consumed only `12`. The raw `read` then started at the kernel's offset, which was already at the end of the file, so it reported end of input. The `34` was still in the `FILE` buffer, where the second `scanf` found it.

The rule for both directions is to use one layer per descriptor. A program that must mix them for output calls `fflush` before switching, and it avoids mixing them for input.

## Pointing descriptor 1 somewhere else {#close-and-reopen}

Sometimes a program wants every `printf` to go to a file without touching each call, for example to save a report produced by code it cannot change. The shell's `>` does this before the program starts. A program can do it for itself by combining `stdout`'s fixed descriptor with the lowest-numbered rule.

The `stdout` stream always writes to descriptor 1. If the program closes descriptor 1 and then opens a file while 0 and 2 are still open, the file receives descriptor 1, and from then on `stdout` writes into the file. The stream does not notice the change.

![Three descriptor tables: at the start 0, 1 and 2 lead to the terminal; after close(1) descriptor 1 is free; after open it leads to output.txt](figures/reopen-steps.svg)

*Figure 3. Closing descriptor 1 and reopening it on a file.*

The buffer is the difficult part, as the program below shows. It needs two calls to `fflush`.

```c title="redirect.c"
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

int main(void) {
    printf("before: to the original stdout\n");
    fflush(stdout);                 /* empty the buffer first */
    close(STDOUT_FILENO);           /* descriptor 1 is now free */
    int fd = open("output.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd != STDOUT_FILENO) {      /* lowest free number must be 1 */
        fprintf(stderr, "open gave %d\n", fd);
        return 1;
    }
    printf("after: into output.txt\n");
    fflush(stdout);                 /* write it while fd 1 is open */
    close(fd);
    return 0;
}
```

Run with its output going to a pipe, it shows `before: to the original stdout`, and `output.txt` contains `after: into output.txt`. Each `fflush` prevents a different failure:

1. Without the first one, the `before` line can still be in the buffer when descriptor 1 changes. Run through a pipe, where `stdout` is fully buffered, that version puts both lines into `output.txt`.
2. Without the second one, the `after` line waits in the buffer while `close(fd)` closes descriptor 1. When `main` returns, `exit` flushes `stdout`, its `write` to descriptor 1 fails, and the data is discarded. With neither call, `output.txt` ends up empty and the program still exits with status 0, so nothing reports the loss.

The second failure depends on where the output was going when the program started. On a terminal, `stdout` became line buffered at its first output and stays line buffered after descriptor 1 changes, so the newline sends the `after` line to the file before `close` and the bug stays hidden. Redirected to a file or a pipe, the same program loses the line.

> [!REALRUN] On a real machine
> The version of `redirect.c` without either `fflush`, run under `strace` with `stdout` redirected to `/dev/null`, on x86-64 Linux, with the trace limited to `openat`, `close` and `write`. Its last lines:
>
> ```text
> close(1)                                = 0
> openat(AT_FDCWD, "output.txt", O_WRONLY|O_CREAT|O_TRUNC, 0644) = 1
> close(1)                                = 0
> write(1, "before: to the original stdout\na"..., 54) = -1 EBADF (Bad file descriptor)
> +++ exited with 0 +++
> ```
>
> The C library implements `open` with the `openat` system call, and the kernel returned 1. Neither `printf` call caused a `write`. (Unfiltered, the trace also shows the first `printf` calling `fstat` and `ioctl` on descriptor 1, which is how the library decides whether it is a terminal.) The only `write` happens at exit and carries both lines, 31 and 23 bytes, which is 54. It fails with `EBADF`, "bad file descriptor", because descriptor 1 was already closed, and the exit status is still 0.

The same steps redirect input: `close(0)` followed by `open("input.txt", O_RDONLY)` gives the file descriptor 0, and `scanf` then reads from it, provided nothing is already waiting in the `stdin` buffer.

The method has two weaknesses. If descriptor 0 had been closed, `open` would return 0 and `stdout` would still lead nowhere, which is why `redirect.c` checks the result. And in a program with several threads, another thread may open a file between the `close` and the `open` and receive descriptor 1. The function in the next section avoids both problems.

<Quiz id="q6" />

## dup and dup2 {#dup2}

The POSIX functions `dup` and `dup2` create a second descriptor for an existing open file description. They let a program point a descriptor at a chosen file in one step and keep a spare handle to the old one so it can switch back.

> [!DEFINITION] dup and dup2
> `int dup(int oldfd)` returns the lowest-numbered free descriptor, made to refer to the same open file description as `oldfd`. `int dup2(int oldfd, int newfd)` makes `newfd` refer to the same description as `oldfd`. If `newfd` was open, `dup2` first closes it, and the close and the reuse happen as one step that no other thread can interrupt. If `oldfd` equals `newfd`, `dup2` does nothing and returns `newfd`. If `oldfd` is not a valid descriptor, `dup2` fails and leaves `newfd` open. Both return the new descriptor, or -1 on error. Both are declared in `<unistd.h>`.

The program below sends one line to `log.txt` and then restores `stdout`.

```c title="capture.c"
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

int main(void) {
    int fd = open("log.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    int saved = dup(STDOUT_FILENO);       /* a second door to stdout */
    if (fd < 0 || saved < 0) {
        perror("open or dup");
        return 1;
    }
    fprintf(stderr, "fd = %d, saved = %d\n", fd, saved);

    fflush(stdout);
    dup2(fd, STDOUT_FILENO);              /* 1 now leads to log.txt */
    close(fd);
    printf("this line goes to log.txt\n");

    fflush(stdout);
    dup2(saved, STDOUT_FILENO);           /* 1 leads back again */
    close(saved);
    printf("back on the original stdout\n");
    return 0;
}
```

It reports `fd = 3, saved = 4` on `stderr` and prints `back on the original stdout`, and `log.txt` contains `this line goes to log.txt`. A production version would also check the results of the two `dup2` calls.

![Three descriptor tables for descriptors 1, 3 and 4 after open and dup, after dup2(3, 1), and after dup2(4, 1)](figures/dup2-steps.svg)

*Figure 4. dup keeps a second handle on the terminal, and dup2 points descriptor 1 at one file and then back.*

In Figure 4, descriptor 4 is a copy of 1 that keeps the terminal reachable. After `dup2(3, 1)`, descriptor 3 is closed and the file stays open because 1 still refers to it. `dup2(4, 1)` points 1 back at the terminal, and closing 4 restores the starting table. Each `fflush` comes just before a `dup2` changes descriptor 1, for the reason the previous section showed.

Two descriptors made by `dup` share one open file description, and so they share its offset and its status flags. Two separate calls to `open` on the same file create two descriptions, each with its own offset. The next question uses the difference.

**Question.** A program creates the new file `f.txt` as `fd1`, with the flags `O_RDWR | O_CREAT | O_TRUNC` and mode `0644`. It opens the same file again as `fd2` with `O_RDWR`, makes `fd3 = dup(fd1)`, and then calls `write(fd1, "AAAA", 4)`, `write(fd2, "BB", 2)` and `write(fd3, "CC", 2)` in that order. What does `f.txt` contain?

> [!SOLUTION] Show solution
> 1. `fd1` and `fd2` come from two calls to `open`, so they have separate descriptions, each starting at offset 0. `fd3` shares the description of `fd1`, including its offset.
> 2. `write(fd1, "AAAA", 4)` writes at offset 0 and moves the shared offset of `fd1` and `fd3` to 4. The file is `AAAA`.
> 3. `write(fd2, "BB", 2)` writes at `fd2`'s own offset, 0, and overwrites the first two bytes. The file is `BBAA`, and `fd2`'s offset is 2.
> 4. `write(fd3, "CC", 2)` writes at the shared offset, 4, which is the end of the file. The file is `BBAACC`, 6 bytes:
>
>    $$
>    \begin{aligned}
>    \text{offset of fd3} &= 0 + 4 = 4\\
>    \text{length} &= 4 + 2 = 6
>    \end{aligned}
>    $$
>
> 5. Run as a program, these statements leave `BBAACC` in the file. If both `open` calls add `O_APPEND`, every `write` first moves to the current end of the file, and the result is `AAAABBCC`.

**Interview question.** Why does `./prog > out.txt 2>&1` send both output and errors to `out.txt`, while `./prog 2>&1 > out.txt` sends only the output there?

> [!SOLUTION] Show solution
> 1. The shell performs redirections from left to right, and each one is a `dup2` on the descriptor table that the program will inherit.
> 2. For `> out.txt 2>&1`: the shell opens `out.txt`, say as descriptor 3, calls `dup2(3, 1)` and closes 3, so 1 leads to the file. Then `2>&1` calls `dup2(1, 2)`, which makes 2 refer to whatever 1 refers to now, the file. Both lead to `out.txt`.
> 3. For `2>&1 > out.txt`: `dup2(1, 2)` runs first, while 1 still leads to the terminal, so 2 now leads to the terminal. Then the file replaces 1 only. Descriptor 2 keeps the terminal, because `dup2` copies a reference at the moment it runs and does not create a lasting link between the two numbers.
> 4. [Pipes and text processing](/linux-pipes-and-text-processing) covers the shell operators themselves.

> [!DEEPER] Going deeper: freopen, fdopen and fileno
> - The C standard has its own way to redirect a stream: `freopen("out.txt", "w", stdout)` flushes and closes the stream's file and opens a new one for the same `FILE` object. It works on systems without descriptors, but standard C offers no way to get the old destination back afterwards, which is why `capture.c` uses `dup`.
> - `fileno(f)` gives the descriptor under a stream, and `fdopen(fd, "w")` builds a new stream on an existing descriptor. After `fdopen`, the stream owns the descriptor: `fclose` closes it, and a later `write` on that number fails with -1.
> - Because `dup` shares the status flags, setting `O_APPEND` or non-blocking mode through one descriptor changes it for the other. The close-on-exec flag belongs to the descriptor itself, so `dup` and `dup2` give the new descriptor that flag cleared.

<Quiz id="q7" />

## fopen or open? {#fopen-vs-open}

| | `fopen` | `open` |
|---|---|---|
| Defined by | the C standard, `<stdio.h>` | POSIX, `<fcntl.h>` |
| Returns | `FILE *`, or `NULL` on failure | `int` descriptor, or -1 on failure |
| Used with | `fprintf`, `fgets`, `fread`, `fclose` | `read`, `write`, `lseek`, `dup2`, `close` |
| Buffering | a buffer in the process | none; each call is a system call |
| Formatting | `%d`, `%s` and the rest | bytes only |
| Opening | mode strings: `"r"`, `"w"`, `"a"`, ... | flags: `O_RDONLY`, `O_CREAT`, ... |
| Available | every hosted C implementation | POSIX systems; Windows has similar `_open` |

On a POSIX system `fopen` is built on `open`, and each mode string corresponds to a set of flags:

| `fopen` mode | `open` flags |
|---|---|
| `"r"` | `O_RDONLY` |
| `"w"` | `O_WRONLY \| O_CREAT \| O_TRUNC` |
| `"a"` | `O_WRONLY \| O_CREAT \| O_APPEND` |
| `"r+"` | `O_RDWR` |
| `"w+"` | `O_RDWR \| O_CREAT \| O_TRUNC` |
| `"a+"` | `O_RDWR \| O_CREAT \| O_APPEND` |

A file created by `fopen` gets the permission bits `0666`, reduced by the process's umask, a set of bits that new files must not have. With the common umask `022`, both `fopen(name, "w")` and `open(name, ..., 0644)` produce a file with mode `644`; with umask `0`, the file from `fopen` gets `666`. Since C11, adding `x` to a `"w"` mode, as in `"wx"`, makes `fopen` fail if the file already exists, which corresponds to `O_CREAT | O_EXCL`.

Choose `fopen` for ordinary reading and writing of text and records, and for code that must also build on systems without POSIX. Choose `open` when you need control that stdio does not offer: exclusive creation with `O_EXCL`, `O_CLOEXEC`, non-blocking input, or a descriptor to hand to `dup2`, `fork` or a pipe. The two can be bridged with `fileno` and `fdopen`, under the one-layer rule from [the input section](#input-buffering). [Working with Files](/files-as-databases-writing-and-reading-files#fopen) covers the stdio side in full: every mode, text versus binary files, `fread` and `fwrite`, and seeking.

<Quiz id="q8" />

## Exercise: capture a function's output {#exercise-capture}

Write a function `capture(path, fn)` that returns an `int`, where `path` is a `const char *` and `fn` is a [function pointer](/function-pointers-are-easy#callbacks) of type `void (*)(void)`. It calls `fn`, and everything `fn` prints with `printf` goes into the file `path` instead of standard output. Afterwards standard output must work as before, and `capture` returns 0 on success and -1 if it could not set up the redirection. Test it with a function `report` that prints `report: 3 items`, called between `printf("start\n")` and `printf("done\n")` in `main`.

> [!SOLUTION] Show solution
> 1. Open `path` with `O_WRONLY | O_CREAT | O_TRUNC` and keep a copy of descriptor 1 with `dup`, as `capture.c` did. If either fails, close what was opened and return -1.
> 2. Call `fflush(stdout)` so that output printed before the call, such as `start`, cannot end up in the file.
> 3. Call `dup2(fd, 1)` and close `fd`. Call `fn()` only if `dup2` succeeded.
> 4. Call `fflush(stdout)` again so that everything `fn` printed reaches the file while descriptor 1 still leads there. Then `dup2(saved, 1)` and close `saved`.
> 5. With the friendly numbers of Figure 4, `fd` is 3 and `saved` is 4, and the table returns to its starting state. The program prints `start` and `done`, and `report.txt` contains `report: 3 items`.
>
> <details><summary>Full program</summary>
>
> ```c title="capture_fn.c"
> #define _POSIX_C_SOURCE 200809L
> #include <fcntl.h>
> #include <stdio.h>
> #include <unistd.h>
>
> int capture(const char *path, void (*fn)(void)) {
>     int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
>     if (fd < 0)
>         return -1;
>     int saved = dup(STDOUT_FILENO);
>     if (saved < 0) {
>         close(fd);
>         return -1;
>     }
>     fflush(stdout);
>     int ok = dup2(fd, STDOUT_FILENO) >= 0;
>     close(fd);
>     if (ok)
>         fn();                          /* its printf output goes to path */
>     fflush(stdout);
>     dup2(saved, STDOUT_FILENO);
>     close(saved);
>     return ok ? 0 : -1;
> }
>
> static void report(void) { printf("report: 3 items\n"); }
>
> int main(void) {
>     printf("start\n");
>     if (capture("report.txt", report) != 0)
>         perror("capture");
>     printf("done\n");
>     return 0;
> }
> ```
>
> </details>

This `capture` redirects only descriptor 1: output to `stderr` still reaches the terminal, and if `fn` calls `_exit` or crashes, its buffered output never reaches the file. Capturing descriptor 2 as well needs a second `dup` and `dup2` pair. [Working with Files](/files-as-databases-writing-and-reading-files) then turns to the stream side: reading and writing whole files of text and records.
