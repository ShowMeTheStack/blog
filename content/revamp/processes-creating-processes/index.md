---
title: "fork, exec, wait and Shell Plumbing"
slug: "processes-creating-processes"
date: "2024-01-31T10:37:25.766Z"
updated: "2026-12-13"
description: "How Unix creates processes with fork, runs new programs with exec and collects them with wait, and how a shell uses the same calls for exit status, redirection and pipes. Includes the classic fork puzzles, zombies and orphans."
tags: [operating-systems, processes, fork, exec, wait, zombie, orphan, pipes, redirection, shell]
series: "Operating Systems"
series_order: 8
teaches: [fork, fork-return-values, exec-family, wait-waitpid, exit-status-macros, zombie, orphan-reparenting, process-tree, pipes-dup2-redirection, fork-puzzles]
mentions: [copy-on-write, stdio-buffering, file-descriptors, errno, signals, exit-status, and-or-lists, shell-redirection, subreaper, pipefail, process-control-block, vfork, posix-spawn]
prerequisites: [processes, process-states-pcb-and-context-switch]
merged_from: [processes-creating-processes]
---

When you type `ls` in a terminal, the shell makes a copy of itself with `fork`, the copy replaces its program with `ls` using `exec`, and the shell waits for it with `wait`. These three system calls, plus a little work on file descriptors, are enough to build a shell with redirection and pipes.

**Prerequisites:** [What is a process](/processes) for the address space of a process, and [The life of a process](/process-states-pcb-and-context-switch) for process states and the process control block (PCB). The programs are C for Linux, and the shell examples assume [the Linux command line](/introduction-to-the-gnulinux-command-line).

## fork: one call, two returns {#fork}

Suppose a process with PID 500 is running. It has its code, data, heap and stack, its registers and its open files. It calls `fork()`. The kernel creates a new process, PID 501, that is a copy of PID 500: the same memory contents, register values and open files. The process that called `fork` is the **parent**, and the new one is the **child**.

Both processes now run, and both continue from the same place: the return from `fork`. The child does not start `main` from the top; it resumes inside `fork` as the parent does, so `fork` is called once and returns twice, once in each process.

![Top: a process card for PID 500 with code, data, heap, stack, registers and open files, calling fork(). An arrow splits into two cards. Left: the parent, PID 500, with the same memory, registers and files, where fork() returned 501 and execution resumes after fork(). Right: the child, PID 501, with copied memory, registers and files, where fork() returned 0 and execution also resumes after fork(). A line at the bottom says that only the PID and the return value differ.](figures/fork-copy.svg)

*Figure 1. After fork, two processes resume at the same point. Only the PID and the value returned by fork tell them apart.*

The return value is how a program tells the two apart:

- In the child, `fork` returns 0.
- In the parent, `fork` returns the PID of the new child, which is always greater than 0.
- If the kernel cannot create a process, for example because the per-user process limit has been reached, `fork` returns -1 in the parent, sets `errno`, the error code described [below](#exec-family), to `EAGAIN` or `ENOMEM`, and no child exists.

The child gets 0 because it can always find its parent with `getppid()`, while a parent may have many children and could not otherwise learn the new one's PID. Every `fork` is therefore followed by the same three-way test: 0 means "I am the child", a positive value means "I am the parent", and -1 means failure.

### Separate memory at the same addresses {#separate-memory}

The program below sets a global `x` to 10, forks, and lets the child change `x` to 99. The parent waits for the child to finish (`wait` is explained [later](#wait-waitpid)) and then prints its own `x`. The `fflush` before `fork` is explained in the section on [buffered output](#buffering).

```c title="fork1.c"
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

int x = 10;

int main(void) {
    printf("before fork: pid %d\n", (int)getpid());
    fflush(stdout);
    pid_t r = fork();
    if (r < 0) {
        perror("fork");
        return 1;
    }
    if (r == 0) {                             /* child */
        x = 99;
        printf("child:  pid %d, parent pid %d, fork returned %d\n",
               (int)getpid(), (int)getppid(), (int)r);
        printf("child:  x = %d at %p\n", x, (void *)&x);
        return 0;
    }
    wait(NULL);                               /* parent waits for the child */
    printf("parent: pid %d, fork returned %d\n", (int)getpid(), (int)r);
    printf("parent: x = %d at %p\n", x, (void *)&x);
    return 0;
}
```

> [!REALRUN] On a real machine
> Built with gcc on x86-64 Linux and run from a terminal. The PIDs and the address change from run to run.
>
> ```text
> before fork: pid 647848
> child:  pid 647849, parent pid 647848, fork returned 0
> child:  x = 99 at 0x57214f463010
> parent: pid 647848, fork returned 647849
> parent: x = 10 at 0x57214f463010
> ```

The child's `x` is 99 and the parent's is still 10, yet both print the same address. These are virtual addresses: each process has its own address space, so after the child's write the same virtual address maps to different physical memory in the two processes.

> [!DEEPER] Going deeper: fork does not copy the memory
>
> Copying a 2 GB process on every `fork` would be slow, so Linux copies only the parent's page table. Suppose the parent's three pages live in physical frames A, B and C. After `fork`, both page tables point to A, B and C, and every entry is marked read-only in both.
>
> When the child writes to `x`, in the page held by frame B, the CPU raises a page fault. The kernel knows the area is really writable, so it treats this as a **copy-on-write** fault: it copies B into a free frame D, points the child's entry at D with write permission, and restarts the write. If the parent writes later, B has one user left and simply becomes writable again.
>
> A page is copied only when someone writes to it, and pages nobody writes, such as the code, are never copied, so `fork` is far cheaper than a full copy, although copying the page tables still makes it take milliseconds for a process with many gigabytes mapped. Page tables and page faults are covered properly in [Demand paging and copy-on-write](/demand-paging-and-copy-on-write#copy-on-write), which also covers [`vfork`](/demand-paging-and-copy-on-write#vfork). On Linux both `fork` and thread creation are built on one system call, `clone`, whose flags choose what the new task shares with its creator.
>
> The small teaching kernel xv6 does the simple thing instead, because it has no copy-on-write: [kfork](xv6:kernel/proc.c#kfork) copies every page of the parent's memory into the child with `uvmcopy`, duplicates the open files, and copies the parent's saved registers. It then [sets the child's copy of the return-value register to zero](xv6:kernel/proc.c#L282), which is all that the child's different return value amounts to, while the parent's call returns the child's PID.

### Who runs first {#who-runs-first}

After `fork` both processes are ready, and the scheduler decides which runs first. The order can change between runs, and on several cores both run at once, so a program must never depend on it.

### What the child inherits {#inheritance}

The child receives a copy of almost everything the parent has:

- the memory: code, data, heap and stack, including any text still sitting in a `printf` buffer;
- the open file descriptors, which share the parent's open files (see below);
- the current directory, the environment variables (name-value strings such as `PATH`), the user and group IDs, and the scheduling priority.

A few things differ:

- the child has a new PID, and its parent PID is the PID of the process that called `fork`;
- `fork` returned 0 in the child;
- the child's CPU-time counters start at 0, and signals pending for the parent (sent but not yet delivered) are not pending for the child.

A file descriptor such as 3 is an index into the process's **file descriptor table**, whose entry points to a kernel record of the open file holding the **file offset**, the position where the next read or write starts. `fork` copies the table but not the records, so the parent's descriptor 3 and the child's descriptor 3 share one offset. If the child writes `abc` (bytes 0 to 2, offset now 3) and the parent then writes `xy`, the parent's bytes go to positions 3 and 4: the file holds `abcxy` and the offset is 5.

<Quiz id="q1" />

## Fork puzzles {#fork-puzzles}

Fork puzzles ask how many processes a short program creates or how many lines it prints. One method solves them all: every process that reaches a `fork` splits into two, and each copy continues from that `fork` with its own copy of every variable. Draw the processes as a tree and track where each one continues.

**Three forks in a row.** The program calls `fork(); fork(); fork();` and then prints `hi` once. The first `fork` turns P into P and C1. Nobody checks the return value, so both reach the second `fork`, and each splits again: P creates C2, C1 creates C3. All four reach the third `fork`, and P, C1, C2 and C3 create C4, C5, C6 and C7. Eight processes reach the `printf`, so `hi` appears 8 times. Each `fork` doubles the number of processes, so $n$ forks in a row give $2^n$ processes.

![Two process trees. Top, for fork(); fork(); fork();: P at the root has children C1 (first fork), C2 (second fork) and C4 (third fork); C1 has children C3 (second fork) and C5 (third fork); C2 has child C6 (third fork); C3 has child C7 (third fork). Eight processes, eight lines of hi. Bottom, for fork() && fork() || fork();: P0 has children C1 (f1) and C2 (f2); C1 has child C4 (f3); C2 has child C3 (f3). Each node shows its results of f1, f2 and f3 as T (returned a PID), F (returned 0) or a dash (not called): P0 T T dash, C1 F dash T, C4 F dash F, C2 T F T, C3 T F F. Five processes.](figures/fork-trees.svg)

*Figure 2. Process trees for two puzzles. Top: three forks in a row. Bottom: `fork() && fork() || fork()`, where T means fork returned a PID (true), F means it returned 0 (false), and a dash means the call never ran in that process.*

**A fork inside a loop.** Take a loop `for (int i = 0; i < 2; i++)` whose body is `fork(); printf("%d\n", i);`. The first iteration turns one process into two, and both print 0. Both then increment their own `i` to 1, fork again, and the four processes print 1. The output is 6 lines: 0 twice and 1 four times. The child created in the second iteration does not start the loop over; it continues with `i` equal to 1, exactly where its parent was.

**Short-circuit operators.** In `fork() && fork() || fork();` the rules of C decide which calls run: `&&` evaluates its right side only if the left side is true (non-zero), and `||` evaluates its right side only if the left side is false (zero). A process for which `fork` returned a PID sees true, and a child, which got 0, sees false. Call the three calls f1, f2 and f3:

- P0 runs f1 and creates C1. In P0, f1 is true, so `&&` runs f2, which creates C2; f2 is true in P0, so the `&&` is true and `||` skips f3. P0 creates nothing more.
- In C1, f1 is false, so `&&` skips f2 and is false, and `||` must run f3. C1 creates C4.
- In C2, f1 was true (copied from P0) and f2 is false, so the `&&` is false and C2 runs f3, creating C3.
- C3 and C4 return from f3 with 0, and nothing is left to call.

Five processes reach the next line, as the bottom half of Figure 2 shows.

<ProsesReplay input="verify/proses/andor.json" label="Replay fork() && fork() || fork() in Proses" />

**Three children, or seven?** A student wants three children and writes a loop `for (int i = 0; i < 3; i++)` whose body is `if (fork() == 0)` followed by `printf("child %d\n", i);`. Each child stays in the loop and forks too: at `i` = 0 one process forks, at `i` = 1 two do, and at `i` = 2 four do, so the program creates $1 + 2 + 4 = 7$ children. The fix is `exit(0)` after the child's `printf`, so that only the parent continues the loop.

<details><summary>Full program</summary>

```c title="kids_fixed.c"
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    for (int i = 0; i < 3; i++) {
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            return 1;
        }
        if (pid == 0) {
            printf("child %d\n", i);
            exit(0);              /* the child leaves the loop here */
        }
    }
    while (wait(NULL) > 0)        /* the parent reaps all three */
        ;
    return 0;
}
```

It prints `child 0`, `child 1` and `child 2` once each.

</details>

**Problem.** Each fragment below is the body of `main` (fragment 5 also defines a function). How many lines does each print when its output goes to a terminal?

```text
(1) fork(); printf("Hello\n");

(2) for (int i = 0; i < 2; i++) { fork(); printf("Hello\n"); }

(3) fork(); fork(); printf("Hello\n");

(4) if (fork() == 0) printf("Hello from Child\n");
    else printf("Hello from Parent\n");

(5) void do_fork(void) { fork(); printf("Hello\n"); }
    and in main: do_fork(); do_fork();
```

> [!SOLUTION] Show solution
>
> 1. One `fork` gives two processes, and each prints once: **2** lines.
> 2. This is the loop above with `Hello` in place of `i`: 2 processes print in the first iteration and 4 in the second, so $2 + 4 = 6$ lines.
> 3. Two forks in a row give $2^2 = 4$ processes, each printing once: **4** lines.
> 4. Two processes, and the return value sends them down different branches: **1** line from the child and **1** from the parent, in either order.
> 5. The first call leaves 2 processes, which print 2 lines. Both call `do_fork` again, giving 4 processes and 4 more lines: $2 + 4 = 6$, the same as fragment 2, since a function call does not change which processes reach which line.
>
> When the output goes to a file or a pipe, fragments 2 and 5 print 8 lines instead. The next section explains why.

<Quiz id="q2" />

### Buffered output is copied too {#buffering}

Here is the loop puzzle as a complete program.

```c title="forkloop.c"
#include <stdio.h>
#include <unistd.h>

int main(void) {
    for (int i = 0; i < 2; i++) {
        fork();
        printf("%d\n", i);
    }
    return 0;
}
```

On a terminal it prints the expected 6 lines. Sent into a pipe or a file, the same program prints 8:

```text
$ ./forkloop
0
0
1
1
1
1
$ ./forkloop | wc -l
8
$ ./forkloop > out.txt; sleep 0.5; wc -l < out.txt
8
$ sort out.txt | uniq -c
      4 0
      4 1
```

The interleaving changes from run to run, but the counts do not. (The `sleep` lets the children finish first.) The difference comes from the C library. `printf` does not hand each character to the kernel; it collects text in a buffer inside the process's own memory. When standard output is a terminal, the buffer is written out at every newline (line buffering). When it is a file or a pipe, the buffer is written out only when it fills up or the process exits (full buffering).

With full buffering, the line `0` is still sitting in the buffers of both processes when they fork in the second iteration. `fork` copies the memory, buffer included, so all four processes end up holding `0` and then add `1`. Each process writes its buffer when it exits, which makes $4 \times 2 = 8$ lines.

<ProsesReplay input="verify/proses/forkloop.json" label="Replay forkloop.c on a pipe in Proses" />

The same effect appears on a terminal when a line has no newline yet. In `printf("hello"); fork(); printf("\n");` the text `hello` is still in the buffer at the `fork`, both processes hold it, and `hello` appears twice. The cure is `fflush(stdout)` before every `fork`, and it is why `fork1.c` calls it. A child that has to end without running the parent's cleanup should call `_exit` instead of `exit`, because `exit` flushes the copied buffer. The buggy three-children loop above (without the `exit`), sent to a pipe, prints 12 lines for the same reason. Buffering modes are covered in [Basic input/output channels](/basic-inputoutput-channels#redirection-and-buffering).

> [!PROSES] Practice in Proses
> - [Count a fork tree](proses:topic/p02-forktree) for loops, fans and `&&`.
> - [printf before fork](proses:setup/process/3) shows the copied buffers.

<Quiz id="q3" />

## exec: a new program in the same process {#exec}

To run a different program, a process calls `exec`. Suppose process 600 runs a program called `myprog` and calls `exec` asking for `ls`. The kernel throws away the process's code, data, heap and stack, loads `ls` from the disk, and starts it at its entry point, so `ls` begins in its own `main` with fresh memory.

The process stays the same. It is still PID 600, it has the same parent, and its open file descriptors stay open (unless they were marked close-on-exec). `fork` creates a process and keeps the program; `exec` keeps the process and replaces the program. A shell uses both to run a new program in a new process.

A successful `exec` never returns, because the code that called it no longer exists. In the program below, `sh` prints the same PID (`$$`) as the program printed before the `exec`, and the `printf` after the `exec` never runs.

<details><summary>Full program</summary>

```c title="exec_sh.c"
#include <stdio.h>
#include <unistd.h>

int main(void) {
    printf("before exec: pid %d runs exec_sh\n", (int)getpid());
    fflush(stdout);              /* exec discards anything still buffered */
    execlp("sh", "sh", "-c", "echo after exec: pid $$ runs sh", (char *)NULL);
    printf("this line runs only if exec failed\n");
    return 1;
}
```

```text output-of="exec_sh.c"
before exec: pid 2 runs exec_sh
after exec: pid 2 runs sh
```

The small PID comes from a container, which numbers its processes from 1.

</details>

### Arguments, PATH and the exec family {#exec-family}

Every `exec` call names two things: which program file to load, and which arguments to give it. In `execlp("echo", "echo", "hello", NULL)` the first `"echo"` is the file. The remaining strings become the new program's argument vector `argv`: `argv[0]` is `"echo"` and `argv[1]` is `"hello"`. The final `NULL` is not an argument; it marks the end of the list. `echo` receives `argc` = 2. By convention `argv[0]` is the program's own name, which is why the name is written twice; `echo` prints from `argv[1]` on.

The `p` in `execlp` means that the file is searched for in `PATH`, an environment variable holding a colon-separated list of directories, for example `/usr/local/bin:/usr/bin:/bin`. For `ls`, `execlp` tries `/usr/local/bin/ls` (no such file), then `/usr/bin/ls`, which exists, and stops at the first match. If no directory has the file, the call fails.

`exec` is a family of library functions. The letters after `exec` say how the arguments are passed:

| Letter | Meaning | Example |
|:--|:--|:--|
| l | arguments as a list, ended by `NULL` | `execl`, `execlp` |
| v | arguments as an array (vector) | `execv`, `execvp` |
| p | search `PATH` for the file | `execlp`, `execvp` |
| e | pass a new environment | `execle`, `execve` |

A shell uses `execvp`, because it learns the number of arguments only at run time. Without `p` you give a full path such as `/bin/ls`. Without `e` the new program keeps the current environment. All of these functions end up in one system call, `execve`, which takes a path, an `argv` array and an environment array; the others are [C library wrappers](/system-calls#libc-wrappers) around it.

**When exec fails.** If the file does not exist or cannot be executed, `exec` returns -1 and sets `errno`, a per-thread integer that records why the last failing call failed. For a missing file it is 2, named `ENOENT`, and `perror("execlp")` prints `execlp: No such file or directory`. Because `exec` returns only on failure, the code after it is the error handler, and it must end the process, or the child goes on running the parent's code. Shells use exit status 127 for a command that cannot be found.

<Quiz id="q4" />

## How a shell runs a command {#fork-exec-wait}

When you type `ls` and press Enter, bash does four things:

1. It calls `fork`, and now there are two bash processes.
2. The child calls `exec` and becomes `ls`.
3. Meanwhile the parent calls `wait` and goes into the waiting state.
4. `ls` prints its listing and exits. Its exit status travels through the kernel to the parent, `wait` returns, and bash prints the next prompt.

The core of such a shell, below, runs four commands and reports how each ended.

```c title="run.c"
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static void run(char *argv[]) {
    pid_t pid = fork();
    if (pid < 0) { perror("fork"); return; }
    if (pid == 0) {                          /* child: become the command */
        execvp(argv[0], argv);
        perror(argv[0]);                     /* reached only if exec failed */
        _exit(127);
    }
    int status;                              /* parent: wait, then decode */
    waitpid(pid, &status, 0);
    if (WIFEXITED(status))
        printf("%-9s exited, status %d\n", argv[0], WEXITSTATUS(status));
    else if (WIFSIGNALED(status))
        printf("%-9s killed by signal %d\n", argv[0], WTERMSIG(status));
}

int main(void) {
    char *cmds[][3] = { {"true", NULL}, {"false", NULL},
                        {"ls", "/nonexistent", NULL}, {"nosuchcmd", NULL} };
    for (int i = 0; i < 4; i++)
        run(cmds[i]);
    return 0;
}
```

Its standard output is:

```text output-of="run.c"
true      exited, status 0
false     exited, status 1
ls        exited, status 2
nosuchcmd exited, status 127
```

The error messages from `ls` and from `perror` (`nosuchcmd: No such file or directory`) go to standard error and are not shown. `ls` reports status 2 because its argument does not exist, and `nosuchcmd` never became a program at all: its `execvp` failed, `perror` printed the reason, and the child left through `_exit` with 127.

### wait and waitpid {#wait-waitpid}

`wait` takes one argument, `int *status`, and `waitpid` takes three: a `pid_t pid`, the same `status` pointer and an `int options`. Both return a `pid_t`, an integer type for PIDs. `status` points to an `int` that the kernel fills with how the child ended; pass `NULL` if you do not care.

- `wait` blocks until any one child has ended. If a child has already ended, it returns at once.
- `waitpid` with `pid` > 0 waits for that particular child; with `pid` = -1 it waits for any child, like `wait`. (Values 0 and below -1 select children by process group, which shells use for job control.)
- With the option `WNOHANG`, `waitpid` does not block: if the child is still running it returns 0 at once.
- Both return the PID of the child that ended. When the caller has no children left, they return -1 with `errno` set to `ECHILD`, which is the usual way to end a loop that collects every child.

While the parent is blocked in `wait`, it collects each child as that child ends, which need not be the order of creation. When several children have already ended, which one `wait` returns is unspecified (Linux returns the oldest), so a program should not rely on the order. If child 1 sleeps 3 seconds, child 2 sleeps 2 and child 3 sleeps 1, a parent looping on `wait` collects child 3 first, then child 2, then child 1.

<details><summary>Full program</summary>

```c title="wait_order.c"
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    for (int i = 1; i <= 3; i++) {
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            return 1;
        }
        if (pid == 0) {
            sleep(4 - i);              /* child 1 sleeps 3 s, child 3 sleeps 1 s */
            exit(i);
        }
        printf("started child %d as pid %d\n", i, (int)pid);
        fflush(stdout);             /* or each later child copies this line */
    }
    int status;
    pid_t pid;
    while ((pid = wait(&status)) > 0)
        printf("reaped pid %d, exit status %d\n", (int)pid, WEXITSTATUS(status));
    printf("wait returned -1: no children left\n");
    return 0;
}
```

```text output-of="wait_order.c"
started child 1 as pid 3
started child 2 as pid 4
started child 3 as pid 5
reaped pid 5, exit status 3
reaped pid 4, exit status 2
reaped pid 3, exit status 1
wait returned -1: no children left
```

The PIDs differ from run to run, and Proses numbers processes from 100; the newest child is reaped first.

</details>

<ProsesReplay input="verify/proses/wait-order.json" label="Replay wait_order.c in Proses" />

`WNOHANG` lets a parent keep working while a child runs. In the program below the child sleeps 2.5 seconds and the parent checks once a second, so it reports three times that the child is still running before it collects exit status 7.

<details><summary>Full program</summary>

```c title="wnohang.c"
#define _POSIX_C_SOURCE 200809L   /* for nanosleep under -std=c17 */
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

int main(void) {
    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return 1;
    }
    if (pid == 0) {
        struct timespec t = {2, 500000000};   /* 2.5 s */
        nanosleep(&t, NULL);
        exit(7);
    }
    int status;
    while (waitpid(pid, &status, WNOHANG) == 0) {
        printf("child still running, parent does other work\n");
        fflush(stdout);
        sleep(1);
    }
    printf("child exited with %d\n", WEXITSTATUS(status));
    return 0;
}
```

```text output-of="wnohang.c"
child still running, parent does other work
child still running, parent does other work
child still running, parent does other work
child exited with 7
```

</details>

## Reading the exit status {#exit-status}

When a child calls `exit(3)`, the kernel frees its memory and closes its files at once, but it must keep the 3 until the parent asks for it. It keeps the child's entry in the process table, the kernel's list of [PCBs](/process-states-pcb-and-context-switch#pcb), and stores the status there. When the parent calls `wait`, the kernel copies the status into the parent's `int` and only then deletes the entry.

On Linux the low 16 bits of the `int` are used: bits 15 to 8 hold the exit code, bits 6 to 0 hold the number of the signal that killed the child (0 if none did), and bit 7 says whether a core dump, a file with the process's memory for debugging, was written. For `exit(3)` the status is $3 \times 256 = 768$, because the 3 sits 8 bits up. Never print the raw status. Read it with the macros from `<sys/wait.h>`:

- `WIFEXITED(status)` is true if the child ended by calling `exit` or returning from `main` (the low 7 bits are 0), and then `WEXITSTATUS(status)` gives the code, bits 15 to 8.
- `WIFSIGNALED(status)` is true if a signal killed the child, and then `WTERMSIG(status)` gives its number, the low 7 bits, computed as `status & 127`.

![The 16 low bits of the status word, bit 15 on the left and bit 0 on the right, grouped as exit code (bits 15 to 8), core flag (bit 7) and signal number (bits 6 to 0). Three example rows. exit(3): exit code bits 00000011, the rest 0, status 768, WIFEXITED true, WEXITSTATUS 3. exit(300): exit code bits 00101100, which is 44, status 11264, because only the low 8 bits of 300 are kept. Killed by SIGSEGV with a core dump: exit code bits 0, core bit 1, signal bits 0001011, which is 11, status 139, WIFSIGNALED true, WTERMSIG 11.](figures/status-bits.svg)

*Figure 3. The status word that wait fills in. The exit code occupies bits 15 to 8, so it is limited to 8 bits.*

**How large can an exit code be?** Only 8 bits survive, so the parent sees the code modulo 256. `exit(256)` has its only 1 bit at position 8, just outside the kept bits, so the parent sees 0, which means success. `exit(300)` keeps $300 - 256 = 44$. `exit(-1)` has every bit set, and the low 8 bits give 255. The program below forks five children that end with `exit(3)`, `exit(256)`, `exit(300)`, `exit(-1)` and a write through a null pointer, and prints what the parent receives.

```text output-of="exitcodes.c"
exit(3): status 768, WEXITSTATUS 3
exit(256): status 0, WEXITSTATUS 0
exit(300): status 11264, WEXITSTATUS 44
exit(-1): status 65280, WEXITSTATUS 255
null write: status 139, WTERMSIG 11, core yes
```

Each raw status is the kept exit code times 256: $44 \times 256 = 11264$ and $255 \times 256 = 65280$. The last child was killed by signal 11, and on this machine a core dump was written, so bit 7 is set as well and the raw status is $128 + 11 = 139$. `WCOREDUMP` reads that bit. It entered POSIX only recently, and under `-std=c17` the GNU C library shows it only when `_DEFAULT_SOURCE` is defined, which is why the program defines it.

`exit(256)` is the dangerous one: the program meant failure and the parent sees success. Keep exit codes between 0 and 255, with 0 for success.

<details><summary>Full program</summary>

```c title="exitcodes.c"
#define _DEFAULT_SOURCE            /* for WCOREDUMP under -std=c17 */
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    int codes[] = {3, 256, 300, -1};
    for (int i = 0; i < 5; i++) {
        fflush(stdout);                        /* nothing buffered is copied */
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            return 1;
        }
        if (pid == 0 && i < 4)
            exit(codes[i]);
        if (pid == 0) {
            volatile int *p = NULL;
            *p = 1;                            /* invalid write: SIGSEGV */
            exit(0);
        }
        int status;
        waitpid(pid, &status, 0);
        if (WIFEXITED(status))
            printf("exit(%d): status %d, WEXITSTATUS %d\n",
                   codes[i], status, WEXITSTATUS(status));
        else if (WIFSIGNALED(status))
            printf("null write: status %d, WTERMSIG %d, core %s\n", status,
                   WTERMSIG(status), WCOREDUMP(status) ? "yes" : "no");
    }
    return 0;
}
```

</details>

A signal is a small numbered notification that the kernel delivers to a process. Signal 11, `SIGSEGV`, is sent when a process touches memory it may not use, and by default it kills the process. The shell keeps the status of the last command in the variable `$?`, and for a command killed by signal $n$ it stores $128 + n$, so a segmentation fault shows up as $128 + 11 = 139$. This 139 is the shell's own encoding, $128 + n$ whether or not a core dump was written; it equals the raw status above only because that child also dumped core.

<Quiz id="q5" />

## Zombies and orphans {#zombies-orphans}

**Zombies.** Between a child's exit and the parent's `wait`, the child's process-table entry is all that is left of it. Such a process is a **zombie**: [it has finished](/process-states-pcb-and-context-switch#transitions), its memory is gone, and it shows the state `Z` in `ps`. The program below forks a child that exits at once, while the parent sleeps a second without calling `wait`, then runs `ps`.

> [!REALRUN] On a real machine
> The zombie program on x86-64 Linux, followed by the orphan program described below.
>
> ```text
>     PID    PPID STAT COMMAND
>  650209  650208 S    zombie
>  650212  650209 Z    zombie
> after waitpid:
>     PID    PPID STAT COMMAND
>  650209  650208 S    zombie
>
> child 650232: my parent is 650231
> parent 650231 exits
> child 650232: my parent is 1
> ```

One zombie is harmless, but each holds a PID and a process-table entry, and both are limited: a server that forks per request and never waits collects zombies until `fork` fails. `kill -9` cannot remove a zombie, because it is already dead. A zombie disappears only when its parent waits for it or when the parent itself ends.

> [!DEEPER] Going deeper: reaping children without blocking
>
> The kernel sends `SIGCHLD` to a parent whenever a child ends. A long-running parent can handle it by calling `waitpid(-1, &status, WNOHANG)` in a loop until it returns 0 or -1, since several endings can merge into one signal. Setting `SIGCHLD` to `SIG_IGN` makes the kernel discard children at once, with their exit statuses.

**Orphans.** When a parent ends before its child, the child is an **orphan**, and the kernel gives it a new parent: PID 1, the init process (systemd), or the nearest ancestor that has declared itself a **subreaper** with `prctl(PR_SET_CHILD_SUBREAPER)`. The new parent calls `wait` whenever it receives `SIGCHLD`, so an orphan never stays a zombie for long. In the run above, the orphan's parent changed from 650231 to 1 when its parent exited. Ending a parent does not end its children: they keep running until something signals them, for example the `SIGHUP` that a shell's jobs receive when its terminal closes, unless they were started with `nohup`.

<ProsesReplay input="verify/proses/orphan.json" label="Replay orphan.c in Proses" />

> [!DEEPER] Going deeper: zombies and orphans in xv6
>
> The same bookkeeping takes a few lines in xv6. [kexit](xv6:kernel/proc.c#kexit) closes the exiting process's files, gives its children to init with [reparent](xv6:kernel/proc.c#reparent), wakes the parent, stores the exit status in the process entry and sets the state to `ZOMBIE`. [kwait](xv6:kernel/proc.c#kwait) scans the process table for a child in that state, copies the stored status to the caller and frees the entry; if it finds children but none has ended, the caller sleeps until a child's `kexit` wakes it, and with no children it returns an error. xv6 keeps the exit code as given.

<details><summary>Full programs</summary>

```c title="zombie.c"
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return 1;
    }
    if (pid == 0)
        exit(0);                        /* the child ends at once */
    sleep(1);                           /* parent: no wait yet */
    char cmd[80];
    snprintf(cmd, sizeof cmd, "ps -o pid,ppid,stat,comm -p %d,%d",
             (int)getpid(), (int)pid);
    fflush(stdout);
    system(cmd);                        /* the child shows up as Z */
    waitpid(pid, NULL, 0);              /* reap it */
    printf("after waitpid:\n");
    fflush(stdout);
    system(cmd);                        /* now only the parent is left */
    return 0;
}
```

```c title="orphan.c"
#include <stdio.h>
#include <sys/types.h>
#include <unistd.h>

int main(void) {
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return 1;
    }
    if (pid == 0) {
        printf("child %d: my parent is %d\n", (int)getpid(), (int)getppid());
        fflush(stdout);
        sleep(2);                       /* the parent exits meanwhile */
        printf("child %d: my parent is %d\n", (int)getpid(), (int)getppid());
        return 0;
    }
    sleep(1);
    printf("parent %d exits\n", (int)getpid());
    return 0;
}
```

</details>

<Quiz id="q6" />

### The process tree {#process-tree}

Since every process except the first is created by `fork` from another, the processes form a tree. At boot the kernel starts PID 1, the init process, and every user process descends from it. A small system might look like this, with PIDs in parentheses:

- init (1)
  - bash (100), with children vim (200) and gcc (201)
  - httpd (101), with children httpd (102) and httpd (103)

`ps -ef` shows each process's parent in its PPID column, and `pstree -p` draws the tree. On Linux the kernel also starts PID 2, `kthreadd`, the parent of all kernel threads, so PID 1 is the root of the user processes only. PID 0 is the kernel's idle task, which is not a process you can see in `ps`.

> [!PROSES] Practice in Proses
> - [Zombies and orphans](proses:topic/p02-zombie) side by side.
> - [wait and waitpid](proses:topic/p02-wait) with exit codes and signals.

## Exit status in the shell: &&, || and ; {#shell-status}

After each command, `$?` holds its status: `true` gives 0, `false` gives 1, `ls /nonexistent` gives 2, and `grep -q root /etc/passwd` gives 0 because `/etc/passwd` contains `root` (`-q` makes `grep` report only through its status). In the shell 0 means success, unlike C, where 0 is false: there is one way to succeed and many ways to fail, so 1 to 255 are all failures, with meanings each program defines (for `ls`, 2 means serious trouble such as a missing file).

Three operators join commands by status:

- `A && B` runs B only if A succeeded (status 0). Example: `mkdir build && cd build`.
- `A || B` runs B only if A failed. Example: `make || echo "build failed"`.
- `A ; B` runs B in any case.

These behave like the short-circuit operators from the [fork puzzles](#fork-puzzles), with success as status 0. Does `true && false || echo runs too` print anything? Yes: `&&` runs `false`, whose failure makes `||` run `echo`. In general `A && B || C` runs C when A fails and also when A succeeds but B fails, so for if-then-else write the shell's [`if`](/introduction-to-shell-scripting). The details of shell status handling are in [Bash strings, arrays, functions and exit status](/bash-strings-arrays-and-functions).

## File descriptors and redirection {#redirection}

Each process has a file descriptor table, the list of open files kept in its [PCB](/process-states-pcb-and-context-switch#pcb). Every process starts with three entries already open: descriptor 0 is **standard input**, where the program reads; 1 is **standard output**, where normal output goes; and 2 is **standard error**, where error messages go. In a terminal all three point to the terminal.

`open` returns a new descriptor and `close` releases one, and redirection relies on one rule: `open` always returns **the lowest free number**. A program that opens two files gets 3 and 4; if it closes 3 and opens a third file, that file gets 3 again. `fork` copies the table and `exec` keeps it, so whatever the shell sets up in the child is what the new program inherits.

Standard error is kept separate on purpose. A program that writes one line with `printf` and one with `fprintf(stderr, ...)`, run as `./prog > out.txt`, still shows the error on the screen, and `out.txt` receives only the normal line.

The redirection forms say which descriptor goes where:

- `> file` points descriptor 1 at the file, emptied first; `>> file` appends instead.
- `< file` makes descriptor 0 read from the file.
- `2> file` sends only descriptor 2, the errors, to the file.
- `2>&1` makes descriptor 2 point **wherever descriptor 1 points at this moment**.

The shell applies redirections from left to right, and the words "at this moment" decide a classic question. Take `ls a.txt nope`, where `a.txt` exists and `nope` does not, so `ls` writes the name `a.txt` to descriptor 1 and an error to descriptor 2.

- In `ls a.txt nope > out.txt 2>&1`, first `> out.txt` points descriptor 1 at the file, then `2>&1` copies descriptor 1 as it is now, the file. Both lines land in `out.txt`.
- In `ls a.txt nope 2>&1 > out.txt`, first `2>&1` copies descriptor 1 while it still points at the terminal, then `> out.txt` moves only descriptor 1. The error appears on the terminal and only `a.txt` goes to the file.

To send both streams to one file, write the file redirection first. Everyday use of these operators is covered in [Pipes, redirection and text-processing tools](/linux-pipes-and-text-processing).

![Two tables, one per command. Each has rows for descriptor 1 and descriptor 2 and three columns: at the start, after the first redirection, after the second. For ls a.txt nope > out.txt 2>&1: at the start both rows say terminal; after > out.txt descriptor 1 says out.txt and descriptor 2 terminal; after 2>&1 both say out.txt, so the error goes to out.txt. For ls a.txt nope 2>&1 > out.txt: at the start both say terminal; after 2>&1 both still say terminal; after > out.txt descriptor 1 says out.txt and descriptor 2 terminal, so the error goes to the terminal.](figures/redirection-order.svg)

*Figure 4. The same two redirections in the two orders. Each column shows where descriptors 1 and 2 point after one more redirection has been applied.*

**Redirection in C.** For `ls -l / > listing.txt` the shell forks, and the child, before calling `exec`, does three things:

1. `open` on `listing.txt` with the flags `O_WRONLY | O_CREAT | O_TRUNC` and the mode `0644` returns 3, the lowest free descriptor.
2. `dup2(3, 1)` closes descriptor 1 if it is open and makes 1 point to the same open file as 3. Now two descriptors name the file.
3. `close(3)` drops the extra one, and then `execlp("ls", "ls", "-l", "/", NULL)` runs `ls`.

`ls` writes to descriptor 1 as it always does and never learns that its output goes to a file.

> [!DEEPER] Going deeper: the flags and the mode of open
>
> Each flag is one bit of an `int`. On Linux `O_WRONLY` (write only) is 1, `O_CREAT` (create if missing) is 64 and `O_TRUNC` (empty it first) is 512, and the bitwise OR gives $1 + 64 + 512 = 577$. The octal mode `0644` gives read (4), write (2) and execute (1) permission to the owner, the group and everyone else: 6 is read and write, 4 is read-only. It is used only when `O_CREAT` creates the file.

> [!DEEPER] Going deeper: redirection in xv6's shell
>
> xv6 has no `dup2`. Its shell, [runcmd](xv6:user/sh.c#runcmd), uses the lowest-free-descriptor rule alone. For `> file` the child calls `close(1)` and then `open`, which returns 1. For a pipe the child calls `close(1)` and `dup(p[1])`, and `dup` returns the lowest free descriptor, again 1. Each child then closes both pipe ends, the parent closes both too and calls `wait` twice, as `pipeline.c` does.

<details><summary>Full program</summary>

```c title="redirect.c"
#include <fcntl.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return 1;
    }
    if (pid == 0) {                                   /* ls -l / > listing.txt */
        int fd = open("listing.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd < 0) {
            perror("open");
            _exit(1);
        }
        dup2(fd, 1);                                  /* fd 1 now names the file */
        close(fd);                                    /* fd 3 is no longer needed */
        execlp("ls", "ls", "-l", "/", (char *)NULL);
        perror("execlp");
        _exit(127);
    }
    wait(NULL);
    printf("ls is done\n");
    return 0;
}
```

It prints only `ls is done`; the listing is in `listing.txt`.

</details>

<Quiz id="q7" />

## Pipes {#pipes}

In `ls / | wc -l`, which counts the entries in the root directory, the `|` connects descriptor 1 of `ls` and descriptor 0 of `wc` to one **pipe**. A pipe is a buffer inside the kernel, 64 KiB by default on Linux. Both programs run at the same time, `ls` writing and `wc` reading, and no file is created on the disk.

The pipe behaves as a first-in, first-out queue of bytes:

- A read from an empty pipe blocks (the reader enters the waiting state) until something is written.
- Bytes come out in the order they went in, and reading frees their space.
- A write to a full pipe blocks until the reader makes room.
- When the buffer is empty and **no write end is open anywhere**, `read` returns 0. That 0 is end of file, and it is how `wc` knows the count is complete.
- A write when **no read end is open anywhere** kills the writer with the signal `SIGPIPE` (or fails with the error `EPIPE` if the signal is ignored); this is how `yes | head -1` stops `yes`.

In C, `pipe(fds)` creates a pipe and returns two descriptors, again the lowest free ones: `fds[0]`, usually 3, is the read end and `fds[1]`, usually 4, the write end. After `fork` the child's table holds both ends too, so the pipe has two readers and two writers, and each process should close the end it does not use. If the parent writes `hello through the pipe` and closes its write end, the child reads those 22 bytes, and its next `read` returns 0 because no write end remains open.

<details><summary>Full program</summary>

```c title="pipe_msg.c"
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    int fds[2];
    if (pipe(fds) < 0) {
        perror("pipe");
        return 1;
    }
    printf("read end fd %d, write end fd %d\n", fds[0], fds[1]);
    fflush(stdout);
    if (fork() == 0) {                    /* child reads */
        close(fds[1]);
        char buf[64];
        ssize_t n = read(fds[0], buf, sizeof buf - 1);
        buf[n > 0 ? n : 0] = '\0';
        printf("child read %zd bytes: %s\n", n, buf);
        n = read(fds[0], buf, sizeof buf - 1);
        printf("next read returned %zd (end of file)\n", n);
        return 0;
    }
    close(fds[0]);                        /* parent writes */
    const char *msg = "hello through the pipe";
    write(fds[1], msg, strlen(msg));
    close(fds[1]);
    wait(NULL);
    return 0;
}
```

```text output-of="pipe_msg.c"
read end fd 3, write end fd 4
child read 22 bytes: hello through the pipe
next read returned 0 (end of file)
```

</details>

The whole pipeline `ls / | wc -l` takes one pipe and two children. The first child points its descriptor 1 at the write end and becomes `ls`; the second points its descriptor 0 at the read end and becomes `wc`.

```c title="pipeline.c"
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    int fds[2];
    if (pipe(fds) < 0) { perror("pipe"); return 1; }
    if (fork() == 0) {                 /* first child: ls / */
        dup2(fds[1], 1);               /* stdout -> write end */
        close(fds[0]); close(fds[1]);
        execlp("ls", "ls", "/", (char *)NULL);
        _exit(127);
    }
    if (fork() == 0) {                 /* second child: wc -l */
        dup2(fds[0], 0);               /* stdin <- read end */
        close(fds[0]); close(fds[1]);
        execlp("wc", "wc", "-l", (char *)NULL);
        _exit(127);
    }
    close(fds[0]);                     /* the parent closes both ends, */
    close(fds[1]);                     /* or wc never sees end of file */
    while (wait(NULL) > 0)
        ;
    return 0;
}
```

It prints 28, the same number that the shell's `ls / | wc -l` prints on the same machine.

![Three boxes in a row. Left: process ls, with descriptor 0 at the terminal and descriptor 1 at the pipe's write end. Middle: the pipe, a buffer in the kernel drawn as eight slots, the first three holding bytes a, b and c, labelled first in, first out. Right: process wc -l, with descriptor 0 at the pipe's read end and descriptor 1 at the terminal. Arrows run from ls into the pipe and from the pipe into wc. Below: the parent closed both pipe ends and waits for both children; wc's read returns 0 (end of file) only when no write end is open in any process.](figures/pipeline-fds.svg)

*Figure 5. The descriptors of `ls / | wc -l` built by the program above. The parent keeps no pipe end open.*

**The most common pipe bug.** Delete the parent's two `close` lines and the program never ends. Run under `timeout 3`, it is killed after 3 seconds with status 124, the code `timeout` uses for this. `ls` finished long ago, but the parent still holds a write end, so `wc` never sees end of file and waits forever, and the parent waits forever for `wc`. Close every pipe end you do not use.

**The status of a pipeline.** A pipeline reports the status of its last command: `false | true` gives 0 and `true | false` gives 1. A failure early in a pipeline is therefore hidden: if `grep` fails because its file is missing, `sort` still succeeds and a following `&&` sees success. Bash has an option for this: after `set -o pipefail`, a pipeline fails if any of its commands fails, and `false | true` gives 1. Scripts should turn it on, though a producer killed by `SIGPIPE` when `head` stops early then counts as a failure: `yes | head -1` gives 141, which is $128 + 13$ for signal 13.

<Quiz id="q8" />

Pipes between unrelated processes (named pipes), and the other ways processes exchange data, are covered in [Interprocess communication](/interprocess-communication#pipes-fifos). Until now the scheduler has decided which of several ready processes runs next; how it decides is the subject of [CPU scheduling basics](/process-scheduling#three-schedulers).
