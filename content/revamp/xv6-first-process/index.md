---
title: "The First Process: userinit, forkret, /init and the Shell"
slug: "xv6-first-process"
date: "2026-12-22"
updated: "2026-12-22"
description: "How xv6 makes the one process that fork() cannot make: userinit() builds an empty process at boot, its first run in forkret() starts the file system and loads /init from inside the kernel, and /init opens the console and keeps a shell running. The chapter ends by following one process from allocproc() to freeproc()."
tags: [xv6, risc-v, first-process, userinit, forkret, fsinit, init, shell, process-lifecycle]
series: "xv6"
series_order: 16
teaches: [xv6-userinit, xv6-forkret-first-return, xv6-fsinit-in-process, xv6-init-program, xv6-process-lifecycle]
mentions: [process-tree, shell-prompt, zombie, orphan-reparenting]
prerequisites: [xv6-exec, xv6-main-and-the-other-harts]
merged_from: []
---

Every process in xv6 is made by `fork()`, which copies a running parent, with one exception. When `main()` has finished setting up the kernel there is no process at all, so the first one has to be built by hand. xv6 does this in two steps. During boot, `userinit()` creates an empty process. The first time a scheduler runs that process, `forkret()` starts the file system and loads the program `/init` into it from inside the kernel. `/init` then opens the console and starts the shell. This chapter reads these steps in order and then follows one ordinary process from the moment its slot is claimed to the moment the slot is free again.

**Prerequisites:** [exec](/xv6-exec) for what `kexec()` builds, [xv6 Boot II](/xv6-main-and-the-other-harts) for the order of the calls in `main()`, [allocproc()](/xv6-struct-proc#allocproc) for what a fresh slot holds, and [prepare_return() and userret](/xv6-usertrap-and-return#prepare-return) for the way back to user mode.

## userinit(): a process with nothing in it {#userinit}

Starting a program normally takes two system calls: `fork()` makes a process and `exec()` fills it with a program. Neither works at boot. `fork()` needs a parent to copy. `exec()` is a system call, so it needs a process that is already running in user mode, and it reads the program from a file system that nobody has started yet. The last initialization call that hart 0 makes in `main()` therefore builds the first process directly:

```c id="userinit-up"
void
userinit(void)
{
  struct proc *p;

  p = allocproc();
  initproc = p;

  p->cwd = namei("/");

  p->state = RUNNABLE;

  release(&p->lock);
}
```

Full function: [`userinit()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L218-L231).

[`allocproc()`](/xv6-struct-proc#allocproc) scans the process table for the first `UNUSED` slot. At boot every slot is unused, so the first process lands in slot 0, and its PID is 1 because the counter `nextpid` starts at 1. `allocproc()` also allocates a trapframe page and an empty user page table that maps exactly two pages: the trampoline at `TRAMPOLINE`, the highest page of the address space, and the trapframe at `TRAPFRAME`, the page just below it. Its last lines, read in [the allocproc() section](/xv6-struct-proc#allocproc), prepare the saved kernel registers of the new slot: they zero `p->context`, set `p->context.ra` to `forkret` and set `p->context.sp` to `p->kstack + PGSIZE`.

The saved return address is `forkret()` and the saved stack pointer is the top of the slot's kernel stack. For slot 0 the stack is [the page at `KSTACK(0)`](/xv6-struct-proc#table), two pages below `TRAMPOLINE` in the kernel's address space, so the saved `sp` is the top of that page, `TRAMPOLINE` minus one page. The value happens to equal `TRAPFRAME`, but it is an address in the kernel page table, where nothing is mapped at it; the stack grows downwards from it into the page at `KSTACK(0)`. When a scheduler later switches to this slot, `swtch()` loads these two registers and executes `ret`, which jumps to `forkret()` with an empty kernel stack under it.

`userinit()` then does three small things. It saves the pointer in `initproc`, which `kexit()` uses later as the new parent of orphaned processes. It sets the working directory to the root with `namei("/")`. For the path `/` this reads nothing from the disk: `namei()` asks `iget()` for the root inode, number 1, and `iget()` only takes a reference to a slot of the in-memory inode table, leaving the inode's contents to be read by the first code that locks it. Finally `userinit()` marks the process `RUNNABLE` and releases the lock that `allocproc()` returned with.

Notice what is missing. The process has no code, no data and no user stack, and its size `p->sz` is 0. Its trapframe holds no starting pc, and its name is empty. Figure 1 shows its address space beside the one it gets once `/init` is loaded.

![Two columns, each a user virtual address space with high addresses at the top. Left, after userinit(): the trampoline page at TRAMPOLINE, the highest page, and the trapframe page at TRAPFRAME just below it, and below them nothing mapped; p->sz = 0. Right, after kexec of /init: the same two top pages, then a gap, then the user stack page at 0x3000, a guard page at 0x2000 that user code cannot touch, the data page at 0x1000 and the code page at 0; p->sz = 0x4000, and the stack pointer starts at 0x4000, the top of the stack page.](figures/pid1-pages.svg)

*Figure 1. Process 1's user address space when userinit() returns and after kexec("/init").*

<Quiz id="q1" />

## From main() to forkret() {#first-switch}

`userinit()` is [the last call](/xv6-main-and-the-other-harts#hart0) before hart 0 sets [the `started` flag](/xv6-main-and-the-other-harts#started) that lets the other harts continue, and every hart then calls `scheduler()`, which never returns. When the schedulers begin scanning the process table, slot 0 holds the only `RUNNABLE` process. The first hart to reach it marks it `RUNNING`, records it as the hart's current process and calls `swtch()` with `p->lock` held. On a machine with one hart this is hart 0. On three harts it can be any of them.

`swtch()` restores the saved context, so `ra` becomes `forkret` and `sp` the top of process 1's kernel stack. Its final `ret` lands at the first line of `forkret()`, in supervisor mode, with the kernel page table still in `satp`. [The scheduler chapter](/xv6-scheduler-and-swtch#yield) explains `swtch()` and why the lock is held across it. Figure 2 shows the whole path from `main()` to the first shell prompt.

![Six boxes stacked from top to bottom and joined by arrows, coloured by mode. Supervisor mode on hart 0's boot stack with the kernel page table: main() calls userinit(), which makes process 1 RUNNABLE. Then scheduler() on the same stack finds process 1 and calls swtch(). Supervisor mode on process 1's kernel stack: forkret() runs fsinit(ROOTDEV) and kexec("/init"). Then prepare_return(), still on process 1's kernel stack, fills the trapframe, and userret in the trampoline page writes init's page table into satp and executes sret. User mode, process 1 with init's page table: /init opens the console as fds 0, 1 and 2 and calls fork(). User mode, process 2: exec("sh"), and the shell prints the prompt.](figures/first-process.svg)

*Figure 2. From main() to the first prompt. Process 1 reaches user mode for the first time without having trapped into the kernel.*

## forkret(): where every new process starts {#forkret}

`allocproc()` puts `forkret` in the saved `ra` of every slot it hands out, so every new process starts in this function, the first process and every child of `fork()` alike. The first part:

```c id="forkret-head-up"
void
forkret(void)
{
  extern char userret[];
  static int first = 1;
  struct proc *p = myproc();

  // Still holding p->lock from scheduler.
  release(&p->lock);

  if (first) {
    first = 0;

    // File system initialization must be run in the context of a
    // regular process (e.g., because it calls sleep), and thus cannot
    // be run from main().
    fsinit(ROOTDEV);
```

Source: [`kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L512-L528).

The scheduler acquired `p->lock` before it switched, and a process that has just started must release it itself, because no other code will. The static variable `first` starts at 1, and the first process to arrive here clears it, so the branch runs once in the life of the system. A child of `fork()` skips the whole branch and goes straight to the return to user mode at the end of the function.

### Why fsinit() needs a process {#fsinit}

The branch starts the file system:

```c id="fsinit-up"
void
fsinit(int dev)
{
  readsb(dev, &sb);
  if (sb.magic != FSMAGIC)
    panic("invalid file system");
  initlog(dev, &sb);
  ireclaim(dev);
}
```

Full function: [`fsinit()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L41-L49).

`readsb()` reads the superblock and `fsinit()` checks its magic number. `initlog()` then recovers the log, copying a transaction that was committed before a crash to its home blocks, and `ireclaim()` frees inodes that a crash left allocated with no directory entry pointing to them. All of this reads the disk. In xv6 a disk read starts the request and then [sleeps until the disk's completion interrupt](/xv6-disk-request-end-to-end#sleep) wakes the waiting process, so the code that calls `fsinit()` must be able to sleep.

Sleeping needs two things that `main()` cannot provide. It needs a current process, because `sleep_prepare()` and `sleep()` act on `myproc()`, and while `main()` runs there is none. It also needs somewhere for the hart to go while the request is in flight, a scheduler loop that enables interrupts so the completion interrupt can be taken. Inside `forkret()` the code runs as process 1. When it sleeps, the hart returns to its scheduler, which [turns interrupts on at the top of each pass](/xv6-scheduler-and-swtch#interrupt-window), takes the disk interrupt and finds process 1 runnable again. [The sleep and wakeup chapter](/xv6-sleep-and-wakeup#sleep-prepare) reads that path, and [the logging chapter](/xv6-logging) and [crash recovery](/xv6-crash-recovery#recovery) explain what `initlog()` and [`ireclaim()`](/xv6-crash-recovery#orphans) repair.

> [!REALRUN] On a real machine
> Moving `fsinit()` into `main()` shows what goes wrong there. With this patch:
>
> ```diff id="early-diff"
> --- a/kernel/main.c
> +++ b/kernel/main.c
> @@ -28,6 +28,7 @@
>      iinit();            // inode table
>      fileinit();         // file table
>      virtio_disk_init(); // emulated hard disk
> +    fsinit(ROOTDEV);
>      userinit();         // first user process
>  
>      __atomic_store_n(&started, 1, __ATOMIC_RELEASE);
> ```
>
> the kernel, booted under QEMU on one hart, stops right after its banner:
>
> ```text id="early-out"
> xv6 kernel is booting
>
> scause=0xd sepc=0x... stval=0x30
> panic: kerneltrap
> ```
>
> `scause` 13 is a load page fault, and `stval` is the address of the failed load, 0x30, which is 48. The kernel never reached the disk. `readsb()` calls `bread()`, which locks a buffer with `acquiresleep()`, and the sleep-lock records its owner with `lk->pid = myproc()->pid`. In `main()`, `myproc()` returns 0, and `pid` sits 48 bytes into `struct proc`, after the 24-byte spinlock, `state` and its padding, `chan`, `killed` and `xstate`. The load reads address 48, where nothing is mapped. `sepc` is the address of that load in the kernel's code, which depends on the compiler, so it is elided here.

<Quiz id="q8" />

### The flag first {#first-flag}

`first` is an ordinary `static int`, read and written with plain loads and stores, and it is cleared before `fsinit()` runs. Two questions follow. Could another hart see `first` as 1 at the same moment and run the branch a second time? And does it matter that the flag is cleared before the file system is ready?

While `first` is 1, process 1 is the only process in the system. Every other process descends from it through `fork()`, and process 1 can call `fork()` only from user mode, after this branch has finished. No other process can therefore be inside `forkret()` while the branch runs, and the order of `first = 0` and `fsinit()` makes no difference to anyone.

A later `forkret()` on another hart also reads 0 without any special instruction, because a new process becomes visible to another hart only through a lock. `kfork()` sets the child's state to `RUNNABLE` while holding the child's `p->lock`, and the scheduler on the other hart acquires the same lock before it runs the child. A [release followed by an acquire](/xv6-main-and-the-other-harts#release-acquire) of the same lock makes everything written before the release, `first = 0` included, visible after the acquire. The same holds if process 1 slept in `fsinit()` and woke up on a different hart, since every move of a process from one hart to another passes through its `p->lock`. [The spinlocks chapter](/xv6-spinlocks#ordering) shows the fences inside `acquire()` and `release()` that make this work.

> [!DEEPER] Going deeper
> **The older first process.** Earlier versions of xv6 had `userinit()` copy a tiny hand-assembled program, `initcode`, into the first page of the new process, point its saved pc at the start of that page and let it run. `initcode` then made the `exec("/init")` system call with `ecall` like any user program. The current code leaves the process empty and lets `forkret()` call `kexec()` from the kernel. Both designs end with process 1 running `/init` in an address space built by exec.
>
> **The older flag.** The tree that the book describes cleared `first` after `fsinit()` and then executed `__sync_synchronize()`, a full fence, and a slightly later version read and wrote `first` with `__atomic_load_n` (acquire) and `__atomic_store_n` (release). By the argument above, both were more than the code needs: no two `forkret()` calls can race on `first`, and the lock hand-offs already order the write before every later read.
>
> **Linux does the same thing.** Linux also builds its first user process from inside the kernel. A kernel thread with PID 1, `kernel_init`, finishes booting and then calls `kernel_execve()` on the init program: `/init` from an initial RAM disk if there is one, else the program named by `init=` on the kernel command line, else the first of `/sbin/init`, `/etc/init`, `/bin/init` and `/bin/sh` that can be executed. If none can, the kernel panics. The thread becomes the init process in place, much as process 1 becomes `/init` in `forkret()`.

<Quiz id="q2" />

## kexec("/init") from inside the kernel {#kexec-init}

The rest of the branch loads the program:

```c id="forkret-kexec-up"
    // We can invoke kexec() now that file system is initialized.
    // Put the return value (argc) of kexec into a0.
    p->trapframe->a0 = kexec("/init", (char *[]){"/init", 0});
    if (p->trapframe->a0 == -1) {
      panic("exec");
    }
  }
```

Source: [`kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L530-L536).

`kexec()` is the function behind the `exec` system call. When a user program calls `exec`, [`sys_exec()`](/xv6-exec#entry) first copies the path and the argument strings from user memory into kernel buffers and then calls `kexec()`. Here the path is a string constant and the argument list is an array literal holding one pointer and a terminating 0, all in kernel memory already, so `forkret()` calls `kexec()` directly.

[The exec chapter](/xv6-exec#entry) reads `kexec()` in full. For process 1 it does what it does for any process. It reads `/init` from the disk, sleeping again while the blocks arrive. It builds a new page table with the trampoline and trapframe mappings, loads the program's segments from address 0 upwards, and adds a guard page and one stack page above them. It copies the argument strings and the `argv` array onto the new stack, puts the address of that array in the saved `a1`, points the saved `epc` at the program's entry and the saved `sp` at the stack, and names the process `init` after the last element of the path. Only then does it free the old page table, which mapped nothing but the two top pages, and return the number of arguments.

Here is [the stack it builds](/xv6-exec#stack). init's code is under one page, and its data starts on the next page because the user linker script aligns `.data` to a page boundary. The new `p->sz` is therefore 0x4000, with the code page at 0, the data page at 0x1000, the guard page at 0x2000 and the stack page at 0x3000, and the stack pointer starts at 0x4000, the top of the stack page.

1. The string `"/init"` and its terminating zero take 6 bytes, so `sp` drops to 0x3ffa and is rounded down to a multiple of 16, which gives 0x3ff0, the address that becomes `argv[0]`.
2. The `argv` array has `argc + 1` = 2 entries of 8 bytes, the pointer and a terminating 0. `sp` drops by 16 to 0x3fe0, which is already a multiple of 16.
3. `kexec()` stores 0x3fe0 in the saved `a1` and in the saved `sp`, and returns `argc` = 1.

`forkret()` writes that 1 into the saved `a0`. When `/init` starts, its `main()` therefore receives `argc` = 1 in `a0` and `argv` = 0x3fe0 in `a1`, exactly as if it had been started by an `exec("/init", ...)` system call. If `kexec()` fails, because the disk has no `/init` or the file is not an ELF executable, it returns -1 and the kernel panics with `exec`: without a first program there is nothing else to run.

<Quiz id="q3" />

## The first return to user mode {#first-return}

Every new process, the first one included, leaves `forkret()` through its last four lines:

```c id="forkret-tail-up"
  // return to user space, mimicing usertrap()'s return.
  prepare_return();
  uint64 satp = MAKE_SATP(p->pagetable);
  uint64 trampoline_userret = TRAMPOLINE + (userret - trampoline);
  ((void (*)(uint64))trampoline_userret)(satp);
}
```

Source: [`kernel/proc.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L538-L543).

[`prepare_return()`](/xv6-usertrap-and-return#prepare-return) is the same function that ends `usertrap()`. It turns interrupts off, points `stvec` at `uservec` in the trampoline, writes the kernel's `satp`, the top of this process's kernel stack, the address of `usertrap()` and the hart number into the trapframe for the next trap, sets `sstatus` so that `sret` enters user mode with interrupts enabled, and loads `sepc` from the saved `epc`. `forkret()` then builds the user `satp` value from `p->pagetable` and calls `userret` as if it were a C function of one argument. The calling convention passes that argument in `a0`, which is exactly where `userret` expects the `satp` value. `userret` switches to the user page table, restores the user registers from the trapframe and executes `sret`, so the call never returns.

As [the return chapter](/xv6-usertrap-and-return#first-return) noted, the call goes to `userret`'s address inside the `TRAMPOLINE` page, computed as `TRAMPOLINE + (userret - trampoline)`. The plain symbol `userret` is an address in kernel text. Jumping there would execute `csrw satp, a0` correctly, but the next instruction would then be fetched through the user page table, which does not map kernel text. The trampoline page is mapped at the same address in both page tables, so execution continues across the switch.

This return to user mode has no trap before it. Every other time a process enters user mode, it is leaving the kernel at the end of a trap: a system call, an exception or an interrupt. A new process has never trapped, and the registers it returns with were placed in its trapframe by other code:

- **Process 1** gets its trapframe from `kexec()` (`epc`, `sp` and `a1`) and from `forkret()` (`a0`).
- **A child of `fork()`** gets a copy of its parent's trapframe with `a0` set to 0. The copied `epc` already points past the parent's `ecall`, so the child continues there and sees `fork()` return 0.

Here `prepare_return()` also writes the trapframe's kernel fields. In process 1 they hold only the junk that `kalloc()` left in the page. In a child of `fork()` they are a copy of the parent's, so `kernel_sp` still names the parent's kernel stack. The process's first trap needs the values written here. [Three stacks, two page tables](/xv6-stacks-page-tables-and-transitions#outside-moves) lists this move among all the other transitions. Figure 3 shows the two ways through `forkret()`.

![A flowchart. swtch() returns into forkret(), which releases p->lock and tests first. If first is 1, which happens only for process 1, the left branch sets first to 0, calls fsinit(ROOTDEV) and stores the result of kexec("/init") in trapframe->a0. If first is 0, which is the case for every child of fork(), the right branch skips all of that. Both branches join at prepare_return(), and then a call to userret at its trampoline address with the user satp ends in sret to user mode.](figures/forkret-paths.svg)

*Figure 3. The two ways through forkret(). Only process 1 takes the left branch.*

A patch that prints from `userinit()` and `forkret()` makes the order visible. It adds one line at the end of `userinit()` and three lines to `forkret()`:

```diff id="firstproc-diff-a"
--- a/kernel/proc.c
+++ b/kernel/proc.c
@@ -226,6 +226,7 @@
   p->cwd = namei("/");
 
   p->state = RUNNABLE;
+  printk("userinit: pid %d, sz %ld, name \"%s\"\n", p->pid, p->sz, p->name);
 
   release(&p->lock);
 }
@@ -521,6 +522,7 @@
 
   if (first) {
     first = 0;
+    printk("forkret: pid %d on hart %d, first run\n", p->pid, cpuid());
 
     // File system initialization must be run in the context of a
     // regular process (e.g., because it calls sleep), and thus cannot
```

```diff id="firstproc-diff-b"
@@ -530,11 +532,14 @@
     // We can invoke kexec() now that file system is initialized.
     // Put the return value (argc) of kexec into a0.
     p->trapframe->a0 = kexec("/init", (char *[]){"/init", 0});
+    printk("forkret: kexec returned %ld, sz %ld, name \"%s\"\n",
+           p->trapframe->a0, p->sz, p->name);
     if (p->trapframe->a0 == -1) {
       panic("exec");
     }
   }
 
+  printk("forkret: pid %d goes to user mode\n", p->pid);
   // return to user space, mimicing usertrap()'s return.
   prepare_return();
   uint64 satp = MAKE_SATP(p->pagetable);
```

Booted on one hart, with `echo hi` typed at the first prompt, the patched kernel prints after its banner:

```text id="firstproc-out"
userinit: pid 1, sz 0, name ""
forkret: pid 1 on hart 0, first run
forkret: kexec returned 1, sz 16384, name "init"
forkret: pid 1 goes to user mode
init: starting sh
forkret: pid 2 goes to user mode
$ echo hi
forkret: pid 3 goes to user mode
hi
$ 
```

Process 1 exists with size 0 and an empty name before any scheduler runs. The scheduler on hart 0 switches to it, `forkret()` takes the branch, and after `kexec()` the process is called `init`, holds `argc` = 1 in its saved `a0` and has size 16384, which is 0x4000, as worked out above. Then the first output from user mode appears. The shell, PID 2, and the `echo` command, PID 3, pass through `forkret()` too, but they skip the branch and only print the line about going to user mode.

<Quiz id="q4" />

<Quiz id="q5" />

## /init: the console and the shell {#init}

`/init` is a short program in [user/init.c](xv6:user/init.c). It first gives itself the three standard file descriptors:

```c id="init-fds-up"
int
main(void)
{
  int pid, wpid;

  if (open("console", O_RDWR) < 0) {
    mknod("console", CONSOLE, 0);
    open("console", O_RDWR);
  }
  dup(0); // stdout
  dup(0); // stderr
```

Source: [`user/init.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/init.c#L14-L24).

A freshly built file system holds `README` and the user programs and nothing else, so the first `open()` fails. [`mknod()`](/xv6-file-descriptors#devices) then creates a device file: an inode of type `T_DEVICE` with major number `CONSOLE`, which is 1. The second `open()` returns the lowest free file descriptor, 0, and the two calls to `dup(0)` return 1 and 2. Since the working directory is `/`, the name `console` means `/console`. All three descriptors refer to one `struct file`, opened for reading and writing, with a reference count of 3, as Figure 4 shows. Reads and writes on a device file go through `devsw[major]`, and `devsw[1]` holds `consoleread()` and `consolewrite()`, which `consoleinit()` installed at the very start of `main()`. On the next boot `/console` is still on the disk, so the first `open()` succeeds and `mknod()` is skipped.

![The file descriptor table of process 1: entries 0, 1 and 2 all point to one struct file of type FD_DEVICE, readable and writable, with reference count 3. The file points to the inode of /console, of type T_DEVICE with major number 1. The major number selects devsw[1], whose read and write entries are consoleread() and consolewrite(), installed by consoleinit() at boot. A note says that fork() copies the three pointers into each child.](figures/init-fds.svg)

*Figure 4. One open() and two dup() calls give init its standard input, output and error, all on the console.*

Every process that init forks inherits these descriptors, which is how the shell and every command it runs find the console on 0, 1 and 2. The shell does not rely on this blindly: [its `main()`](xv6:user/sh.c#main), which [the shell chapter](/xv6-shell-running-commands#main-loop) reads, opens `console` repeatedly until it gets a descriptor of 3 or more, which it closes again, so descriptors 0, 1 and 2 are open even if the shell was started some other way. Then init starts the shell and waits for ever:

```c id="init-loop-up"
  for (;;) {
    printf("init: starting sh\n");
    pid = fork();
  // ...
    if (pid == 0) {
      exec("sh", argv);
      printf("init: exec sh failed\n");
      exit(1);
    }

    for (;;) {
      // this call to wait() returns if the shell exits,
      // or if a parentless process exits.
      wpid = wait((int *)0);
      if (wpid == pid) {
        // the shell exited; restart it.
        break;
      } else if (wpid < 0) {
        printf("init: wait returned an error\n");
        exit(1);
      } else {
        // it was a parentless process; do nothing.
      }
    }
  }
```

Source: [`user/init.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/init.c#L26-L53), without the check for a failed `fork()`.

The child calls `exec("sh", argv)` and becomes the shell, `/sh`. The parent loops on `wait()`, which returns the PID of a child that has exited. If it is the shell, init leaves the inner loop, prints its message again and forks a new shell. If `wait()` returns -1, init has no children at all, which should not happen, and init calls `exit(1)`. The kernel refuses to let process 1 exit: the first test in `kexit()` is `if (p == initproc)`, and it panics with `init exiting`. The same panic ends the system if you [type `kill 1`](/xv6-fork-exit-wait-kill#kill-init) at the prompt. `kkill()` marks init as killed and wakes it from `wait()`, and when its system call returns, `usertrap()` sees the killed flag and calls `kexit()` before init's own code can run again.

### Orphans come to init {#orphans}

Any other PID returned by `wait()` belongs to an orphan, a process whose parent exited before it did. `kexit()` hands such children to init through [`reparent()`](/xv6-fork-exit-wait-kill#reparent), which scans the whole table, sets the `parent` field of each child to `initproc` and calls `wakeup(initproc)` for each one.

init sleeps in `kwait()` on its own `struct proc`, so `wakeup(initproc)` is what wakes it. When an orphan exits, it becomes a zombie whose parent is init, and init's `wait()` frees its slot. A zombie's slot is freed only by its parent's `wait()`, so without this loop every orphan would stay a zombie for ever and the 64 slots of the process table would slowly fill up. The `zombie` program that comes with xv6 shows the case, as [the fork chapter's lab](/xv6-fork-exit-wait-kill#lab) caught with Ctrl-P: its child exits at once and stays a zombie while the parent pauses, and when the parent exits, `reparent()` hands the zombie to init, whose `wait()` frees it immediately. This is the classic [fork, exec and wait](/processes-creating-processes#fork-exec-wait) pattern, and init is the root of the [process tree](/processes-creating-processes#process-tree). [fork, exit, wait and kill](/xv6-fork-exit-wait-kill#kexit) reads `kexit()` and [`kwait()`](/xv6-fork-exit-wait-kill#kwait) in full.

The respawn is easy to watch. At the first prompt, kill the shell, then press [Ctrl-P](/xv6-workbench#procdump), which makes the console print the process table:

```text id="respawn-out"
$ kill 2
init: starting sh
$ 
1 sleep  init
4 sleep  sh
```

The shell was PID 2, init's first child. The `kill` command ran as PID 3 and killed its own shell. The shell exited without printing a prompt, init's `wait()` returned 2, and init printed its message and forked a new shell, PID 4. Ctrl-P shows what is left: init asleep in `wait()` and the new shell asleep reading the console. PID 3 has exited and been reaped. Typing Ctrl-D at an empty prompt also ends the shell, because `consoleread()` then returns 0 bytes, the shell's [`getcmd()`](/xv6-shell-parsing#getcmd) finds its buffer empty and the shell exits, and init starts a new one in the same way. The site's tour [from the first process to the shell prompt](https://xv6.jyotiprakash.org/tours/04-first-process-to-shell-prompt.html) walks the same path step by step.

<Quiz id="q6" />

## A process from allocproc() to freeproc() {#lifecycle}

With init and the shell running, every other process follows one cycle. Take `echo hi` typed at the first prompt, the run shown above.

1. The shell, PID 2, reads the line and calls `fork()`. `allocproc()` takes the first `UNUSED` slot, slot 2, because slots 0 and 1 hold init and the shell, and gives it PID 3 in state `USED`. [`kfork()`](/xv6-fork-exit-wait-kill#kfork) copies the memory, the trapframe with `a0` set to 0, the open files and the working directory, records the shell as the parent and marks the child `RUNNABLE`. The shell calls `wait()`, and `kwait()` puts it to sleep on the address of its own `struct proc`, the channel that `kexit()` will wake.
2. A scheduler picks PID 3 and marks it `RUNNING`. `swtch()` lands in `forkret()`, which skips the first-process branch and returns to user mode, where `fork()` returns 0 in the child.
3. The child calls `exec("echo", ...)`, and `kexec()` replaces its memory and names it `echo`. While it writes `hi`, it may sleep waiting for the UART (`SLEEPING`, then `RUNNABLE` again after the wakeup), and a timer interrupt may make it give up the hart (`RUNNABLE` until it is picked again).
4. `echo` calls `exit(0)`. [`kexit()`](/xv6-fork-exit-wait-kill#kexit) closes its files, drops its working directory, hands its children (it has none) to init, wakes its parent, stores the status and marks itself `ZOMBIE`. Then it calls `sched()` and never runs again. Its trapframe, page table and memory stay allocated. `kexit()` leaves them to the parent, which can free the slot safely only after the dying process has stopped running on the slot's kernel stack and switched away for the last time.
5. The shell wakes in [`kwait()`](/xv6-fork-exit-wait-kill#kwait), finds PID 3 as a zombie, copies out its status and calls `freeproc()`, which frees the trapframe, the page table and the user memory, clears the PID, name and flags, and sets the slot back to `UNUSED`. The kernel stack is never freed; it belongs to the slot. `wait()` returns 3 and the shell prints the next prompt.

Figure 5 collects these steps into one picture of the states and the functions that move a process between them, the same six states as [the struct proc chapter's state diagram](/xv6-struct-proc#states). A slot can also go from `USED` straight back to `UNUSED`: when `allocproc()` or `kfork()` fails halfway, it calls `freeproc()` itself.

![A state diagram with six states. UNUSED goes to USED through allocproc(). USED goes to RUNNABLE through userinit() or kfork(). RUNNABLE goes to RUNNING through scheduler(), and RUNNING goes back to RUNNABLE through yield(). RUNNING goes to SLEEPING through sleep(), and SLEEPING goes to RUNNABLE through wakeup() or kkill(). RUNNING goes to ZOMBIE through kexit(), and ZOMBIE goes back to UNUSED through freeproc() in the parent's kwait().](figures/lifecycle.svg)

*Figure 5. The life of a process slot, labelled with the functions that change its state.*

The cycle of `fork()`, `exec()`, `exit()` and `wait()` is all the shell does for each command, and the kernel treats the shell like any other process. Only process 1 enters the cycle differently, through `userinit()` instead of `kfork()`, and it never reaches `kexit()`.

**Problem.** Right after boot you type `echo a` and then `echo b`. Which slot of the process table and which PID does each `echo` get?

> [!SOLUTION] Show solution
>
> 1. After boot, slot 0 holds init (PID 1) and slot 1 holds the shell (PID 2), and the next PID to hand out is 3.
> 2. For `echo a`, `allocproc()` scans from slot 0 and stops at the first `UNUSED` slot, slot 2. `allocpid()` gives it PID 3 and moves the counter to 4.
> 3. `echo a` exits and the shell's `wait()` calls `freeproc()`, which sets slot 2 back to `UNUSED`. The counter stays at 4.
> 4. For `echo b`, the scan again stops at slot 2, and the process gets PID 4.
>
> Slots are reused as soon as they are freed, but PIDs only grow: the counter `nextpid` is never decremented.

<Quiz id="q7" />

## Lab: init reports its descriptors {#lab}

This lab checks two claims of the chapter on the running system: that init's descriptors are 0, 1 and 2, and that `/console` is made only on the first boot of a fresh disk image.

1. **Read.** Read `main()` in [user/init.c](xv6:user/init.c) and predict, for the first boot and for a second boot on the same disk image, which descriptors `open()` and the two `dup()` calls return and whether `mknod()` runs.
2. **Change.** Apply this patch, which keeps the three results and prints them with the PID once descriptor 1 exists:

```diff id="initfds-diff"
--- a/user/init.c
+++ b/user/init.c
@@ -15,13 +15,17 @@
 main(void)
 {
   int pid, wpid;
+  int fd0, fd1, fd2, made = 0;
 
-  if (open("console", O_RDWR) < 0) {
+  if ((fd0 = open("console", O_RDWR)) < 0) {
     mknod("console", CONSOLE, 0);
-    open("console", O_RDWR);
+    fd0 = open("console", O_RDWR);
+    made = 1;
   }
-  dup(0); // stdout
-  dup(0); // stderr
+  fd1 = dup(0); // stdout
+  fd2 = dup(0); // stderr
+  printf("init: pid %d, fds %d %d %d, console %s\n", getpid(), fd0, fd1, fd2,
+         made ? "made now" : "already there");
 
   for (;;) {
     printf("init: starting sh\n");
```

3. **Run.** Build and boot with `make qemu CPUS=1`, quit, and boot again without `make clean`, so that the second boot uses the same `fs.img`.
4. **Observe.** The first boot prints:

```text id="initfds-out1"
init: pid 1, fds 0 1 2, console made now
init: starting sh
$ 
```

The second boot prints:

```text id="initfds-out2"
init: pid 1, fds 0 1 2, console already there
init: starting sh
$ 
```

5. **Check.** Explain both lines. Process 1 starts with an empty descriptor table, so the lowest free descriptor is 0 on both boots. On the first boot `mknod()` creates the inode for `/console`, and the log commits it to the disk before the system call returns, so on the second boot `open()` finds the file at once.

As a last exercise, change `exec("sh", argv)` in init to execute a program that does not exist and predict what the console prints before you boot. The next chapter, [the scheduler and swtch](/xv6-scheduler-and-swtch), reads the switch that delivered process 1 into `forkret()` in the first place.
