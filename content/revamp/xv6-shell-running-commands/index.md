---
title: "The xv6 Shell II: Running Commands, Redirection and Pipelines"
slug: "xv6-shell-running-commands"
date: "2026-12-22"
updated: "2026-12-22"
description: "How the xv6 shell runs the tree its parser builds: one fork per line, runcmd() with one case per node, redirection by closing and reopening a descriptor, pipelines made from pipe, fork and dup, why cd must run in the shell itself, and why Unix keeps fork and exec apart."
tags: [xv6, risc-v, shell, fork, exec, pipes, redirection, file-descriptor]
series: "xv6"
series_order: 34
teaches: [xv6-sh-main-loop, xv6-runcmd, xv6-redirection-close-open, xv6-pipeline-fork-dup, xv6-cd-builtin, xv6-fork-exec-design]
mentions: [pipes-dup2-redirection, fork, exec-family, vfork]
prerequisites: [xv6-shell-parsing, processes-creating-processes, linux-pipes-and-text-processing]
merged_from: []
---

[The previous chapter](/xv6-shell-parsing) turned a line such as `cat README | grep xv6 > out` into a tree of [five kinds of nodes](/xv6-shell-parsing#nodes). This chapter runs that tree. Two functions of `user/sh.c` do the work: the main loop, which reads a line and forks, and `runcmd()`, a recursive function with one case for each kind of node. They use only system calls whose kernel side earlier chapters have shown: `fork()`, `exec()`, `wait()`, `open()`, `close()`, `dup()`, `pipe()` and `chdir()`.

Every redirection and every pipe is set up by a child process after `fork()` and before `exec()`, with ordinary calls on its own descriptor table, and the program that runs afterwards never finds out. The last sections ask why `cd`, the one command that cannot work this way, is built into the shell, and why Unix splits starting a program into two calls at all.

**Prerequisites:** [the parser](/xv6-shell-parsing#nodes) for the five node types, [pipes](/xv6-pipes#close) for when a read returns 0, [the descriptor table](/xv6-file-descriptors#fd-table) for the lowest-free-slot rule, [sharing across fork](/xv6-file-descriptors#sharing), [fork, exit and wait](/xv6-fork-exit-wait-kill) and [exec](/xv6-exec). The programmer's view of [redirection](/processes-creating-processes#redirection) and [pipes](/processes-creating-processes#pipes) is in the operating systems series.

## The main loop: one fork per line {#main-loop}

The shell begins by making sure that descriptors 0, 1 and 2 are open:

```c id="main-fds-up"
int
main(void)
{
  static char buf[100];
  int fd;

  // Ensure that three file descriptors are open.
  while ((fd = open("console", O_RDWR)) >= 0) {
    if (fd >= 3) {
      close(fd);
      break;
    }
  }
```

Source: [`user/sh.c:145-157`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L145-L157).

`open()` always returns the lowest free descriptor, so the loop stops at the first descriptor of 3 or more, and at that moment 0, 1 and 2 must all be in use. Normally init has already opened all three, the first `open()` returns 3 and the shell closes it again. A shell started with descriptor 2 closed would get 2 from the first call and 3 from the second. We will see in the section on redirection why this guarantee matters.

Each line is read by `getcmd()`, which [the previous chapter read line by line](/xv6-shell-parsing#getcmd): it prints the prompt and reads the line into `buf` with `gets()`. The prompt goes to descriptor 2, standard error, so a shell whose output is redirected to a file still shows its prompt on the console. `gets()` reads up to a newline or the end of the input and stores at most 99 characters in the 100-byte buffer. A typed line always holds at least one character, its newline or the text before a Ctrl-D, so an empty buffer can only mean the end of input, and `getcmd()` returns -1. At the console that happens when you type Ctrl-D at an empty prompt: the shell exits, and init starts a new one, as [the chapter on the first process](/xv6-first-process#init) showed.

The loop itself:

```c id="main-loop-up"
  // Read and run input commands.
  while (getcmd(buf, sizeof(buf)) >= 0) {
    char *cmd = buf;
    while (*cmd == ' ' || *cmd == '\t')
      cmd++;
    if (*cmd == '\n') // is a blank command
      continue;
    if (cmd[0] == 'c' && cmd[1] == 'd' && cmd[2] == ' ') {
      // Chdir must be called by the parent, not the child.
      cmd[strlen(cmd) - 1] = 0; // chop \n
      if (chdir(cmd + 3) < 0)
        fprintf(2, "cannot cd %s\n", cmd + 3);
    } else {
      if (fork1() == 0)
        runcmd(parsecmd(cmd));
      wait(0);
    }
  }
  exit(0);
}
```

Source: [`user/sh.c:159-178`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L159-L178). The site shows [`main()`](xv6:user/sh.c#main) with annotations.

Leading blanks are skipped and blank lines ignored. A line that starts with `cd` and a space is handled at once, in the shell itself; [a later section](#cd) explains why. Every other line costs one `fork()`. The child parses the line and runs the tree with `runcmd()`, which never returns. The parent waits for that child and then prints the next prompt.

Parsing in the child is a deliberate choice, as [the previous chapter](/xv6-shell-parsing#getcmd) noted. The parser allocates its nodes with `malloc()` and never frees them, and it reports a syntax error by calling the shell's own `panic()`:

```c id="fork1-up"
void
panic(char *s)
{
  fprintf(2, "%s\n", s);
  exit(1);
}

int
fork1(void)
{
  int pid;

  pid = fork();
  if (pid == -1)
    panic("fork");
  return pid;
}
```

Source: [`user/sh.c:180-196`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L180-L196).

This `panic()` is an ordinary user function that prints a message and exits with status 1; it has nothing to do with the kernel's `panic()`. Leaking memory and exiting are both harmless in a child that is about to become another program or die, because its memory disappears with it and the shell that waits for it is untouched. `fork1()` is `fork()` with the same `panic()` on failure. When the main loop's own `fork1()` fails, for example because the process table is full, the interactive shell itself exits, and init starts a new one.

> [!DEEPER] Going deeper
> **Lines longer than the buffer.** The rest of a line longer than 99 characters stays in the console's input buffer, and the next `getcmd()` reads it as a separate command ([reading a line](/xv6-shell-parsing#getcmd)). A line cut off this way has no newline at its end, so the `cd` branch, which assumes one, removes the last character of the directory name instead. Shells on Linux grow their line buffer as needed.

![Two columns, with time running downward. The left column is the shell, PID 2: it prints the prompt and reads a line, calls fork, sleeps in wait while the child runs, and then prints the next prompt. The right column is the child, PID 3, which starts at the fork: it parses the line and sets up its descriptors with close, open and dup, inside a shaded band labelled between fork and exec. Then it calls exec, the program runs, and its exit wakes the shell's wait.](figures/main-loop.svg)

*Figure 1. One command line, two processes. Everything that makes redirection and pipes work happens in the shaded interval, in the child, after `fork()` and before `exec()`.*

<Quiz id="q1" />

## runcmd() and running a program {#runcmd}

[`runcmd()`](xv6:user/sh.c#runcmd) takes a node and switches on its type. Its prototype marks it `__attribute__((noreturn))`, and every path through it ends in `exec()` or `exit()`:

```c id="runcmd-exec-up"
void
runcmd(struct cmd *cmd)
{
  int p[2];
  struct backcmd *bcmd;
  struct execcmd *ecmd;
  struct listcmd *lcmd;
  struct pipecmd *pcmd;
  struct redircmd *rcmd;

  if (cmd == 0)
    exit(1);

  switch (cmd->type) {
  default:
    panic("runcmd");

  case EXEC:
    ecmd = (struct execcmd *)cmd;
    if (ecmd->argv[0] == 0)
      exit(1);
    exec(ecmd->argv[0], ecmd->argv);
    fprintf(2, "exec %s failed\n", ecmd->argv[0]);
    break;
```

Source: [`user/sh.c:58-81`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L58-L81).

An `EXEC` node holds a program name and its arguments, already terminated with NUL bytes by the parser's [`nulterminate()`](/xv6-shell-parsing#nulterminate). A node with no words at all, as in the line `> x`, exits with status 1. Otherwise the process calls `exec()`. If the call succeeds, nothing after it runs: the process now executes the new program's `main()`, with the same PID and the same descriptor table, as [the exec chapter](/xv6-exec) showed.

If `exec()` returns, it failed, and the shell prints `exec nosuch failed` for a name that does not exist. Two details here come up in interviews.

- The `break` leaves the switch and reaches the `exit(0)` at the end of `runcmd()`, so a command that could not even be started exits with status 0. Nobody notices, because the main loop calls `wait(0)` and discards every status. The xv6 shell has no `$?`, and no `&&` or `||` that could depend on it.
- `exec()` does no search along a `PATH`. The kernel looks the name up with `namei()`, relative to the process's current directory, and the programs live in `/`. A plain `ls` works only while the current directory is `/`. [The section on cd](#cd) shows the consequence.

## Redirection: close, then open {#redirection}

A `REDIR` node holds a file name, a descriptor number and the flags for `open()`, and it wraps the command it applies to:

```c id="runcmd-redir-up"
  case REDIR:
    rcmd = (struct redircmd *)cmd;
    close(rcmd->fd);
    if (open(rcmd->file, rcmd->mode) < 0) {
      fprintf(2, "open %s failed\n", rcmd->file);
      exit(1);
    }
    runcmd(rcmd->cmd);
    break;
```

Source: [`user/sh.c:83-91`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L83-L91).

No call here names the target descriptor. The shell closes the descriptor it wants to replace and opens the file, and `open()` returns the lowest free descriptor, which is the one just closed. Three facts make this enough:

1. `fork()` copies the descriptor table, so the child starts with the shell's 0, 1 and 2, all on the console.
2. `open()` returns the lowest free slot, because [`fdalloc()`](/xv6-file-descriptors#fd-table) scans the table from slot 0 upwards.
3. `exec()` replaces the memory of the process and keeps its descriptor table, so the program inherits whatever the child arranged.

Take `echo hi > f` (Figure 2). In the child, descriptors 0, 1 and 2 refer to the console. `close(1)` empties slot 1. `open("f", ...)` finds slot 0 in use and slot 1 free, so it returns 1. The node's command is an `EXEC` node, so `runcmd()` calls `exec()`, and `echo` writes `hi` to descriptor 1 as it always does, which now means into `f`.

![The child's descriptor table in three states. Before: slots 0, 1 and 2 all refer to the console. After close(1): slot 1 is free. After open("f"): slot 1 refers to the file f, and slots 0 and 2 still refer to the console. A note under the tables says that exec keeps this table, so echo writes to slot 1, into f.](figures/redirect.svg)

*Figure 2. `echo hi > f` in the child. `open()` takes slot 1 because it is the lowest free slot.*

The rule also explains why `main()` insists on descriptors 0, 1 and 2. Without that loop, a shell started with descriptor 0 closed would pass the gap on to its children. In `echo hi > f`, `close(1)` would then leave two free slots, `open()` would return 0, and `f` would become the standard input of `echo`, whose writes to the empty slot 1 would fail.

The parser chose the descriptor and the flags when it built the node, in [`parseredirs()`](/xv6-shell-parsing#parseexec). `<` reopens descriptor 0 for reading. `>` reopens descriptor 1 for writing, creating the file or emptying it. `>>` is recognised as well, but xv6 has no append flag, so this case only leaves out `O_TRUNC`. The new open file starts at offset 0, and the output overwrites the beginning of the file: writing `ab` and a newline over `hello` and a newline leaves `ab`, a newline, `lo` and a newline. [The lab of the file descriptor chapter](/xv6-file-descriptors#lab) adds `O_APPEND` to fix that. The grammar has no form such as `2>`, so only descriptors 0 and 1 can be redirected, and error messages always reach the console.

A line with two output redirections shows the order in which the nodes run. The parser [wraps each redirection around everything to its left](/xv6-shell-parsing#parseexec), so `echo hi > a > b` becomes a node for `b` around a node for `a` around the `EXEC` node. `runcmd()` handles the outer node first and opens `b` as descriptor 1. The inner node then closes descriptor 1, which is `b`, and opens `a` in its place. `echo` writes into `a`, and `b` is created and stays empty. A POSIX shell applies redirections from left to right, so there the last one wins; in xv6 the first one does.

A classic interview trap behaves the same in both kinds of shell: `cat < h > h` empties `h`. The node for `> h` is outside, so it runs first and opens `h` with `O_TRUNC`, before `cat` exists. The inner node then opens the already empty file for reading, and `cat` copies nothing into nothing. The run below shows these cases, a failed redirection and a failed `exec()`:

```text id="redir-out"
$ echo hi > f
$ cat f
hi
$ echo hello > g
$ echo ab >> g
$ cat g
ab
lo
$ echo hi > a > b
$ cat a
hi
$ cat b
$ echo hi > h
$ cat < h > h
$ cat h
$ cat < nosuch
open nosuch failed
$ nosuch
exec nosuch failed
```

<Quiz id="q2" />

## Lists and background jobs {#list-back}

A list `a ; b` runs its left side in a new child and waits for it. The right side runs in the current process, without a fork:

```c id="runcmd-list-up"
  case LIST:
    lcmd = (struct listcmd *)cmd;
    if (fork1() == 0)
      runcmd(lcmd->left);
    wait(0);
    runcmd(lcmd->right);
    break;
```

Source: [`user/sh.c:93-99`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L93-L99).

The process running `runcmd()` is already a disposable child of the shell, so it can become the last command itself. The parser [nests lists to the right](/xv6-shell-parsing#grammar), so `a ; b ; c` is a list of `a` and the list `b ; c`. The shell's child forks a child for `a`, waits, forks a child for `b`, waits, and then executes `c` itself. Three commands cost three forks: one in the main loop and two in `runcmd()`.

Parentheses let a redirection apply to a whole list. In `(echo a ; echo b) > f2` the `REDIR` node is outside the `LIST` node, so the shell's child opens `f2` as descriptor 1 before it forks the child for `echo a`. Both `echo` processes then write through one open file, and they share its offset: the first writes two bytes at offset 0 and moves the shared offset to 2, so the second write lands after it.

```text id="list-out"
$ (echo a ; echo b) > f2
$ cat f2
a
b
```

A background job `a &` forks and does not wait:

```c id="runcmd-back-up"
  case BACK:
    bcmd = (struct backcmd *)cmd;
    if (fork1() == 0)
      runcmd(bcmd->cmd);
    break;
  }
  exit(0);
}
```

Source: [`user/sh.c:125-132`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L125-L132).

The shell's child forks a grandchild to run `a` and exits at once with status 0. The main loop's `wait(0)` returns for that child, and the prompt appears while `a` is still running. When its parent exits, the grandchild is handed to init by [`reparent()`](/xv6-fork-exit-wait-kill#reparent), and init's `wait()` loop collects it when it finishes. The xv6 shell therefore keeps no list of jobs and never has to reap them, but it also cannot wait for a job or report its status. Because the job and the shell run at the same time, the job's output can appear before, after or in the middle of the next prompt.

## Pipelines: pipe, fork twice, dup {#pipeline}

A `PIPE` node connects the standard output of its left side to the standard input of its right side:

```c id="runcmd-pipe-up"
  case PIPE:
    pcmd = (struct pipecmd *)cmd;
    if (pipe(p) < 0)
      panic("pipe");
    if (fork1() == 0) {
      close(1);
      dup(p[1]);
      close(p[0]);
      close(p[1]);
      runcmd(pcmd->left);
    }
    if (fork1() == 0) {
      close(0);
      dup(p[0]);
      close(p[0]);
      close(p[1]);
      runcmd(pcmd->right);
    }
    close(p[0]);
    close(p[1]);
    wait(0);
    wait(0);
    break;
```

Source: [`user/sh.c:101-123`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L101-L123).

Follow it for `ls | grep README`. Call the shell's child X; it has descriptors 0, 1 and 2 on the console and no others.

1. `pipe(p)` creates a pipe and two open files for it, a read end and a write end, and gives them the two lowest free descriptors: `p[0]` is 3 and `p[1]` is 4 (Figure 3).
2. X forks the left child L and then the right child R. Each copy of the table holds descriptors 3 and 4, so each end of the pipe is now referenced by three descriptors (Figure 4).
3. L calls `close(1)` and `dup(4)`. `dup()` also returns the lowest free descriptor, 1, so descriptor 1 now refers to the write end. L closes 3 and 4 and runs `ls`.
4. R calls `close(0)` and `dup(3)`, which returns 0, so descriptor 0 refers to the read end. R closes 3 and 4 and runs `grep README`.
5. X closes 3 and 4 and waits twice, once for each child (Figure 5).

![The descriptor table of the shell's child X right after pipe(p). Slots 0, 1 and 2 refer to the console, slot 3 to the read end and slot 4 to the write end of a new pipe. To the right, the read end and the write end are drawn as two open files, each with a reference count of 1, and both lead to one pipe.](figures/pipe-made.svg)

*Figure 3. After `pipe(p)`, X holds one descriptor for each end.*

![Three descriptor tables side by side, for the shell's child X and its children L and R, right after the second fork. Each table has slots 0, 1 and 2 on the console, slot 3 on the pipe's read end and slot 4 on its write end. Below, the read end and the write end are drawn as two open files, each with a reference count of 3, and both lead to one pipe.](figures/pipe-forked.svg)

*Figure 4. After two forks, all three processes hold both ends.*

![The same three processes after their closes and dups. X has slots 0, 1 and 2 on the console and slots 3 and 4 free. L has slot 1 on the write end and slots 0 and 2 on the console. R has slot 0 on the read end and slots 1 and 2 on the console. Below, arrows run from L through the write end, now with a reference count of 1, through the pipe and the read end, also with a reference count of 1, to R.](figures/pipe-wired.svg)

*Figure 5. After the closes and dups, the write end belongs to L alone and the read end to R alone.*

The three processes run concurrently, so these steps interleave in any order; only the final state matters. If the right side carries a redirection, as in `ls | grep README > out`, R's `runcmd()` meets the `REDIR` node after the dup: it closes 1 and opens `out`, so `grep` reads from the pipe and writes to the file.

A small program can make the same moves and report what `dup()` returned. The left child's report travels through the pipe, and the right child prints its own report before it becomes `cat`, which copies the pipe to the console:

```c title="plumb.c"
#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  int p[2], fd;
  pipe(p);
  printf("pipe: p[0]=%d p[1]=%d\n", p[0], p[1]);
  if (fork() == 0) { // left: stdout becomes the write end
    close(1); fd = dup(p[1]); close(p[0]); close(p[1]);
    printf("left: dup returned %d\n", fd); // this line goes into the pipe
    exit(0);
  }
  if (fork() == 0) { // right: stdin becomes the read end
    close(0); fd = dup(p[0]); close(p[0]); close(p[1]);
    printf("right: dup returned %d\n", fd);
    exec("cat", (char *[]){"cat", 0}); // copies the pipe to the console
    exit(1);
  }
  close(p[0]); close(p[1]);
  wait(0); wait(0);
  printf("parent: both children done\n");
  exit(0);
}
```

```text id="plumb-out"
$ plumb
pipe: p[0]=3 p[1]=4
right: dup returned 0
left: dup returned 1
parent: both children done
```

The order of the lines is fixed even though the processes race: the left child's line can reach the console only through `cat`, which starts after the right child has printed, and the parent prints only after both children have exited.

**Problem.** Trace `ls | grep README > out` from the prompt to the next prompt. For each process, list the calls it makes on descriptors and processes, and give R's descriptor table at the moment it calls `exec()`.

> [!SOLUTION] Show solution
>
> 1. The shell, PID 2, forks X and calls `wait(0)`. It holds no pipe descriptor at any time.
> 2. X calls `pipe(p)` and gets 3 and 4, forks L, forks R, closes 3 and 4, and calls `wait(0)` twice. When both return it reaches the `exit(0)` at the end of `runcmd()`, and the shell's `wait()` returns.
> 3. L calls `close(1)` and `dup(4)`, which returns 1, closes 3 and 4, and calls `exec("ls", ...)`. `ls` writes its listing to descriptor 1, into the pipe, and exits.
> 4. R calls `close(0)` and `dup(3)`, which returns 0, and closes 3 and 4. Then `runcmd()` meets the `REDIR` node: `close(1)` and an `open()` of `out` with `O_CREATE` and `O_TRUNC`, which returns 1. R calls `exec("grep", ...)`.
> 5. R's table at that moment: 0 on the pipe's read end, 1 on the file `out`, 2 on the console, 3 and 4 free. `grep` reads until `read()` returns 0, which happens once `ls` has exited and the pipe is empty, writes the matching line into `out`, and exits.

> [!REALRUN] On a real machine
> The pinned xv6 under QEMU with one hart. In the second command `wc` prints the lines, words and bytes of the README. In the third, `echo` never reads its standard input and exits, and `cat` finds out on its next write:
>
> ```text id="pipeline-out"
> $ ls | grep README
> README         2 2 2441
> $ cat README | wc
> 48 336 2441 
> $ cat README | echo hi
> hi
> cat: write error
> $ grep -c xv6 README
> grep: cannot open xv6
> ```
>
> xv6's `grep` takes no options, so `-c` is the pattern and `xv6` the first file name.

<Quiz id="q3" />

## Closing the ends nobody uses {#closing}

A reader of a pipe sees end of file only when the pipe is empty and no write end is open anywhere ([closing an end](/xv6-pipes#close)). [`piperead()`](xv6:kernel/pipe.c#piperead) returns 0 once `writeopen` is 0, and `writeopen` becomes 0 only when the last descriptor that refers to the write end is closed. A writer, in turn, fails only when no read end is open anywhere. That is why every process in the `PIPE` case closes the descriptors it does not use:

- If X forgot `close(p[1])`, R would wait for ever for more input after `ls` exited, X would wait for ever for R, and the interactive shell would wait for ever for X. Nothing would print the next prompt.
- If R kept its own copy of descriptor 4, R would be a writer of its own pipe and could never see end of file.
- If L kept descriptor 3, the read end would stay open after R exited, and L would block on a full pipe instead of failing.

The third command of the run above shows the correct version of that last case, with every close in place. `echo` exits without reading, the read end loses its last reference, and [`pipewrite()`](xv6:kernel/pipe.c#pipewrite) returns -1 to any writer once `readopen` is 0, a test it makes before every byte ([pipewrite()](/xv6-pipes#pipewrite)).

The README is longer than the pipe's 512 bytes, so `cat` must write again after `echo` is gone, and it reports the failure. xv6 has no signals; a Unix kernel would also send the writer `SIGPIPE`, which by default ends it silently. [The lab](#lab) removes one close and shows the writer sleeping for ever instead.

<Quiz id="q4" />

<Quiz id="q5" />

## How many processes a pipeline needs {#process-count}

The parser [nests pipes to the right](/xv6-shell-parsing#grammar), so `a | b | c` is a pipe of `a` and the pipe `b | c`. The right child of the outer node does not run a program. It runs `runcmd()` on the inner `PIPE` node, which makes a second pipe, forks two more children and waits for them (Figure 6).

![A process tree. At the top, sh, the interactive shell. Below it X, the shell's child, which runs the outer PIPE node. X has two children: one runs a, and Y runs the inner PIPE node. Y has two children, which run b and c. The three processes that run programs are drawn solid, and X and Y, which only make pipes and wait, are drawn dashed. Pipe 1 carries the output of a to b, and pipe 2 carries the output of b to c. A note says: 5 forks, 3 programs.](figures/pipeline-tree.svg)

*Figure 6. `a | b | c` takes five forks. X and Y are copies of the shell that only make pipes and wait.*

For a pipeline with $k$ pipe symbols, the main loop makes one fork and each `PIPE` node makes two:

$$
\begin{aligned}
\text{forks} &= 1 + 2k,\\
\text{programs} &= k + 1,\\
\text{waiting shells} &= k.
\end{aligned}
$$

For `a | b | c`, $k = 2$, which gives $1 + 2 \cdot 2 = 5$ forks, of which 3 run programs. A shell that first flattens the pipeline into a list of stages and forks each stage from one loop needs only $k + 1$ forks, all of them children of that loop's process. Shells such as Bash work that way, which also lets them wait for every stage and report each one's status.

**Problem.** How many pipes does the xv6 shell create for `cat README | grep a | grep b | wc`, how many processes does it fork, and how many of them run a program?

> [!SOLUTION] Show solution
>
> 1. The line has three `|` symbols, so $k = 3$ and the shell creates 3 pipes, one per `PIPE` node.
> 2. The main loop forks once, and each of the three `PIPE` nodes forks twice:
>
>    $$
>    1 + 2 \cdot 3 = 7.
>    $$
>
> 3. The programs are `cat`, `grep`, `grep` and `wc`, that is $k + 1 = 4$. The other 3 processes are the shell's child and the right children of the two outer `PIPE` nodes, which make pipes and wait.

<Quiz id="q6" />

## cd runs in the shell itself {#cd}

A process's current directory is a field of its `struct proc`, `cwd`, a reference to an inode. `fork()` copies it, and `chdir()` changes only the caller's. If `cd` were an ordinary program, the shell's child would change its own directory and exit, and the shell would stay exactly where it was. That is why `main()` checks for `cd` before it forks: it cuts off the newline and calls `chdir()` itself.

The check is textual and runs before parsing, which has visible consequences:

```text id="cd-out"
$ mkdir d
$ cd d
$ ls
exec ls failed
$ /ls
.              1 24 32
..             1 1 1024
$ cd /
$ echo x ; cd d
x
exec cd failed
$ cd
exec cd failed
$ cd nosuch
cannot cd nosuch
$ exit
exec exit failed
```

- After `cd d`, the shell's directory is `/d`, and `ls` fails, because `exec()` looks for `ls` in the current directory. The full name `/ls` works and lists `d`.
- In `echo x ; cd d` the line does not start with `cd`, so it is parsed and run in a child, where `exec("cd")` fails. Inside a list, a pipeline or a background job, `cd` can never work.
- A bare `cd` has no space after it, so it is not recognised either, and xv6 has no home directory to go to.
- `cd nosuch` reaches `chdir()`, which fails, and the shell prints its own message.

Real shells build in every command that must change the shell's own state, for the same reason: `cd`, `exit`, `export`, `umask`. The xv6 shell builds in only `cd`, so an `exit` typed at its prompt is looked up as a program and fails. The shell exits only at the end of its input, when its own `fork1()` fails, or when it is killed.

<Quiz id="q7" />

## Why fork and exec are separate {#fork-exec}

Everything in this chapter that makes the shell useful happens in the child between `fork()` and `exec()`: closing and opening for redirection, `dup()` for pipes, and in larger systems changing the directory, dropping privileges or lowering the priority. Each is an ordinary system call that the child makes on itself, and the program started by `exec()` inherits the result. Adding a new kind of setup needs no change to `fork()` or `exec()`.

The alternative is a single call that creates a process and starts a program in it. Windows works this way: its CreateProcess call takes 10 parameters, and the child's standard handles, its directory and its environment are all fields of those parameters or of structures they point to. Every kind of setup must be foreseen by the designers of the call. POSIX offers the same style as `posix_spawn`, whose "file actions" are a list of `close`, `open` and `dup2` requests for the child: a small language for exactly the steps the xv6 shell writes as code.

The cost of the split is the copy. `fork()` duplicates the parent's memory, and `exec()` throws the copy away a moment later. In this xv6, [`kfork()`](/xv6-fork-exit-wait-kill#kfork) calls `uvmcopy()`, which allocates a new page for every page the parent has in memory and copies it. For a shell of a few pages that is cheap. Large processes on Linux rely on [copy-on-write](/demand-paging-and-copy-on-write#copy-on-write), which shares the pages until one side writes, and on [vfork](/demand-paging-and-copy-on-write#vfork), which lets the child borrow the parent's memory until it calls `exec()`. Copy-on-write for xv6 is a [later lab](/xv6-labs-virtual-memory).

> [!DEEPER] Going deeper
> **The case against fork.** A 2019 HotOS paper by Baumann, Appavoo, Krieger and Roscoe, "A fork() in the road", argues that `fork()` no longer suits modern systems: it copies state the child does not want, interacts badly with threads (only the calling thread is copied, possibly while another thread holds a lock), and pushes the kernel to over-commit memory. The authors recommend `posix_spawn()` for starting programs. The counter-argument is the one this chapter illustrates: the split gives a small, open-ended interface for setting up a child.
>
> **posix_spawn in practice.** The program below asks for `echo hi > out.txt` on Linux. The one file action, an open of descriptor 1, is the same close-then-open that the xv6 `REDIR` case performs, written as data for the library instead of as code in the child:
>
> ```c title="spawn.c"
> #define _POSIX_C_SOURCE 200809L
> #include <fcntl.h>
> #include <spawn.h>
> #include <stdio.h>
> #include <sys/wait.h>
> extern char **environ;
>
> int main(void)
> {
>     posix_spawn_file_actions_t fa;
>     posix_spawn_file_actions_init(&fa);
>     posix_spawn_file_actions_addopen(&fa, 1, "out.txt",
>                                      O_WRONLY | O_CREAT | O_TRUNC, 0644);
>     char *argv[] = {"echo", "hi", NULL};
>     pid_t pid;
>     if (posix_spawnp(&pid, "echo", &fa, NULL, argv, environ) != 0)
>         return 1;
>     int status;
>     waitpid(pid, &status, 0);
>     char buf[16] = {0};
>     FILE *f = fopen("out.txt", "r");
>     if (f == NULL || fgets(buf, sizeof buf, f) == NULL)
>         return 1;
>     printf("exit status %d, out.txt holds: %s", WEXITSTATUS(status), buf);
>     return 0;
> }
> ```
>
> ```text output-of="spawn"
> exit status 0, out.txt holds: hi
> ```
>
>
> **dup2 and close-on-exec.** POSIX shells redirect with `dup2(fd, 1)`, which closes 1 and makes it a copy of `fd` in one step, so the result does not depend on which slots happen to be free. They also mark their own private descriptors close-on-exec (`O_CLOEXEC`), so that `exec()` closes them and the program never inherits a stray pipe end. xv6 has neither, which is why its shell closes every pipe descriptor by hand.
>
> **Reading the code online.** The site has a concept page on [pipes and redirection in the shell](xv6:concept/pipes-dup2-redirection), and its tour of [`ls | wc` from the keyboard to the screen](https://xv6.jyotiprakash.org/tours/40-capstone-ls-pipe-wc.html) follows one pipeline through the shell, the kernel and both programs.

<Quiz id="q8" />

## Lab: a writer that keeps its read end {#lab}

**Read.** In [`runcmd()`](xv6:user/sh.c#runcmd), find the four `close()` calls of the `PIPE` case that drop a pipe end, and in [`pipewrite()`](xv6:kernel/pipe.c#pipewrite) the test of `readopen` at the top of its loop. Predict what happens to `cat README | echo hi` if the left child keeps descriptor 3, its copy of the read end.

**Run.** On an unmodified tree, boot with `make qemu CPUS=1` and type `cat README | echo hi`. As in the run above, `echo` prints `hi`, and `cat` prints `cat: write error` once its next write finds no reader.

**Change.** Delete the left child's `close(p[0])`:

```diff id="lab-diff"
--- a/user/sh.c
+++ b/user/sh.c
@@ -105,7 +105,6 @@
     if (fork1() == 0) {
       close(1);
       dup(p[1]);
-      close(p[0]);
       close(p[1]);
       runcmd(pcmd->left);
     }
```

**Observe.** Rebuild and boot again. Typed as it stands, `cat README | echo hi` now prints `hi` and never returns, and the prompt does not come back. To watch it without losing the shell, run the pipeline in the background with the output of `echo` sent to a file, wait a moment, and press Ctrl-P:

> [!REALRUN] On a real machine
> The patched shell under QEMU, one hart, half a second after the command:
>
> ```text id="lab-out"
> $ cat README | echo hi > out &
> $ 
> 1 sleep  init
> 2 sleep  sh
> 4 sleep  sh
> 5 sleep  cat
> ```
>
> PID 3 was the shell's child for the `&` node; it forked PID 4 and exited. PID 4 runs the `PIPE` node. It forked `cat` as PID 5 and `echo` as PID 6, collected `echo`, and now sleeps in its second `wait()`. The order of the lines can differ from run to run. Typing `kill 5` and pressing Ctrl-P again gives the second list. The command appears under the first list, because the prompt was printed before it:
>
> ```text id="lab-kill-out"
> kill 5
> $ 
> 1 sleep  init
> 2 sleep  sh
> ```

**Check.** `cat` is asleep in `pipewrite()` and will stay there. `echo` has exited, but `cat` itself still holds a descriptor on the read end, so `readopen` is still 1. The pipe filled up after 512 bytes, and nothing will ever read it: the writer keeps its own pipe alive. Only a kill ends it, as the second list above shows: `kkill()` marks `cat` as killed and wakes it. Back in `pipewrite()`, the loop's first test now sees `killed(pr)` and returns -1, and `cat` exits on its way back to user mode, before it can print an error. PID 4 collects it and exits, and init collects PID 4. Put the line back before you go on.

The next chapter, [multicore xv6](/xv6-multicore), leaves user space and looks at what each hart owns and why so little of it needs a lock.
