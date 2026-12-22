---
title: "The xv6 Workbench: Changing, Tracing and Debugging the Kernel"
slug: "xv6-workbench"
date: "2026-12-22"
updated: "2026-12-22"
description: "How make turns the xv6 source into a kernel, user programs and a disk image, how to add a program of your own, and four ways to watch the kernel work: printk, Ctrl-P, QEMU's trap log and gdb over a socket file. It ends with the regression tests and a lab that finds a faulting instruction without a debugger."
tags: [xv6, risc-v, qemu, gdb, make, debugging, operating-systems]
series: "xv6"
series_order: 2
teaches: [xv6-makefile-uprogs, xv6-build-artefacts, xv6-adding-user-program, xv6-kernel-asm-and-sym, xv6-printk-tracing, xv6-procdump-ctrl-p, xv6-qemu-trap-log, xv6-gdb-unix-socket, xv6-usertests]
mentions: [gdb-with-qemu-riscv, riscv-linker-scripts, stvec-sepc-scause-stval, mcause-scause-codes]
prerequisites: [xv6-getting-the-source, riscv-assembly-to-executable, riscv-trap-causes]
merged_from: []
---

Every later chapter of this series asks you to change xv6 and watch what happens: add a print statement to a kernel function, run a small program, count the traps a command causes, or stop the machine at a breakpoint. This chapter sets up that loop: the Makefile rules that build the kernel, the user programs and the disk image, a first program of your own, four ways to watch the kernel from the cheapest to the most powerful, the test suites, and a lab that finds a crashing instruction with no debugger.

**Prerequisites:** a checkout of the pinned commit that boots with `make qemu`, from [Getting xv6](/xv6-getting-the-source); how an assembler and a linker turn source into an ELF file, and how gdb attaches to QEMU, from [From Assembly to Executable](/riscv-assembly-to-executable#gdb); and the trap cause codes from [Traps I](/riscv-trap-causes#cause-codes).

## What make qemu builds {#build}

`make qemu` does three jobs. It builds the kernel, one program called `kernel/kernel`; it builds the user programs and packs them into `fs.img`, a disk image; and it starts QEMU with both, as [the first chapter](/xv6-getting-the-source#make-qemu) showed. Figure 1 shows the files each step makes. Make rebuilds a file only when one of the files it depends on is newer, so a second `make qemu` after a small edit recompiles one file and relinks.

![Three columns. Kernel: the kernel sources are compiled by the cross gcc into kernel object files, which ld links with kernel.ld into kernel/kernel, with kernel.asm and kernel.sym beside it. User: user/hello.c is compiled into user/hello.o and linked with user.ld and the user library into user/_hello, with hello.asm and hello.sym beside it. Disk: mkfs/mkfs.c is compiled by the host gcc into mkfs/mkfs, which runs and writes fs.img from the README and the user programs, dropping the leading underscore of each name. QEMU's virt machine loads kernel/kernel into RAM and attaches fs.img as a virtio disk.](figures/build-graph.svg)

*Figure 1. What `make qemu` builds and from what. The cross compiler builds everything that runs inside the machine; your computer's own compiler builds only `mkfs`.*

**The kernel.** The variable `OBJS` lists the 27 object files of the kernel, one for each `.c` and `.S` file in `kernel/`. Make compiles each `.c` file with its built-in rule, using the cross compiler and the flags in `CFLAGS`, and a two-line rule of its own assembles the `.S` files. One rule links them:

```makefile id="kernel-rule"
$K/kernel: $(OBJS) $K/kernel.ld
	$(LD) $(LDFLAGS) -T $K/kernel.ld -o $K/kernel $(OBJS) 
	$(OBJDUMP) -S $K/kernel > $K/kernel.asm
	$(OBJDUMP) -t $K/kernel | sed '1,/SYMBOL TABLE/d; s/ .* / /; /^$$/d' > $K/kernel.sym
```

Full rule: [`Makefile` lines 93-96](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/Makefile#L93-L96).

`K` is `kernel`, so `$K/kernel` is the file `kernel/kernel`. The first command links the objects with `ld` and the linker script `kernel/kernel.ld`, which puts the entry point `_entry` at 0x80000000, where QEMU's `virt` board starts its RAM ([linker scripts](/riscv-assembly-to-executable#linker-script) explains the format). A kernel cannot call the C library, so every kernel file is compiled with `-ffreestanding` and `-nostdlib`, and the link adds no library. The other two commands write files you will use constantly: `kernel/kernel.asm`, the disassembly of the whole kernel with each C source line printed above its instructions, and `kernel/kernel.sym`, every symbol with its address. Inside a Makefile `$$` stands for one `$`, so `sed` sees `/^$/d`, which deletes empty lines.

**Flags you will notice.** A few flags in `CFLAGS` change what you see while you work.

- `-Werror` turns every warning into an error. An unused variable in code you add stops the build, so read the first message, fix it and run `make` again.
- `-O` asks for light optimisation, so gdb sometimes reports a variable as optimised out. `-ggdb` keeps the debugging information and `-fno-omit-frame-pointer` the frame pointer that backtraces follow.
- `-MD` makes the compiler write a `.d` file beside each object, listing every header the source included, and the line `-include kernel/*.d user/*.d` reads those lists. Editing a header such as `kernel/param.h` therefore rebuilds every file that includes it.
- `-ffile-prefix-map` records source paths relative to the top of the tree, so start gdb there and it finds `kernel/proc.c`.

**User programs.** Each user program is linked by one pattern rule:

```makefile id="user-rule"
ULIB = $U/ulib.o $U/usys.o $U/printf.o $U/umalloc.o

_%: %.o $(ULIB) $U/user.ld
	$(LD) $(LDFLAGS) -T $U/user.ld -o $@ $< $(ULIB)
	$(OBJDUMP) -S $@ > $*.asm
	$(OBJDUMP) -t $@ | sed '1,/SYMBOL TABLE/d; s/ .* / /; /^$$/d' > $*.sym
```

Full rule: [`Makefile` lines 104-109](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/Makefile#L104-L109).

`U` is `user`. The pattern `_%: %.o` says that a file whose name starts with an underscore, such as `user/_cat`, is made from the object file without it, `user/cat.o`, plus the four objects of the user library: string and memory functions in `ulib.c`, a `printf()` in `printf.c`, `malloc()` in `umalloc.c`, and `usys.S`, which a Perl script writes with one tiny assembly stub per system call. The linker script `user/user.ld` starts every program at virtual address 0. Every program also gets its own disassembly and symbol list, such as `user/cat.asm` and `user/cat.sym`. One program, `forktest`, has its own rule that leaves out `printf` and `malloc`, so that it stays small enough to fill the process table.

**The list of programs and the disk image.** Which programs end up on the disk is decided by one variable:

```makefile id="uprogs"
UPROGS=\
	$U/_cat\
	$U/_echo\
	# ...
	$U/_dorphan\
	$U/_sync\

fs.img: mkfs/mkfs README $(UPROGS)
	mkfs/mkfs fs.img README $(UPROGS)
```

Full list: [`Makefile` lines 132-155](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/Makefile#L132-L155).

`UPROGS` names 20 programs, one per line; the backslash at the end of a line continues the variable on the next, so the final `$U/_sync\` is followed by an empty line that ends the list. `fs.img` depends on `mkfs/mkfs`, on `README` and on every program, and the recipe passes them to `mkfs` in that order. `mkfs` is the one program in the tree compiled by your computer's own `gcc`, because it runs during the build. It formats an image of 2000 blocks of 1024 bytes in xv6's own file-system format, creates the root directory and copies each file into it. On the way it strips the `user/` prefix and the leading underscore, so `user/_cat` becomes `cat`; the comment in `mkfs.c` gives the reason for the underscore, which keeps your computer's shell from running the built `_rm` or `_cat` in place of its own `rm` and `cat`. A name may have at most 14 characters, the size of a directory entry's name field. [The disk layout chapter](/xv6-disk-layout-and-buffer-cache#mkfs) explains what `mkfs` writes where.

<Quiz id="q1" />

## Adding a user program {#hello}

The smallest useful change to xv6 is a new user program. Save this file as `user/hello.c`:

```c title="hello.c"
#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  printf("hello from pid %d\n", getpid());
  exit(0);
}
```

The two includes are xv6's user headers: `kernel/types.h` defines types such as `uint64`, and `user/user.h` declares the system calls and the library functions. There is no standard C library, so `printf()` is the small one in `user/printf.c`, which makes one `write()` system call per character. `getpid()` is the system call that returns the process id. Every program starts in the library's `start()`, which calls `main()` and passes its return value to `exit()`, so returning from `main()` also works; xv6's own programs call `exit()` themselves.

Now add the line `$U/_hello\` to `UPROGS`, for example after `$U/_sync\`, with a tab at the start like its neighbours, and run `make qemu`. Make compiles `hello.c`, links `user/_hello`, sees that `fs.img` is older than one of its inputs, runs `mkfs` again and boots. At the prompt:

```text id="hello-out"
$ hello
hello from pid 3
$ hello
hello from pid 4
```

The kernel numbers processes in the order it creates them, starting at 1. Process 1 runs `init`, which forks process 2 to run the shell, so the first command you type runs as process 3 and every later command gets a new number. Figure 2 shows the loop you will now repeat for every experiment, and which files each kind of edit rebuilds.

![A cycle of four boxes: edit a file, make qemu, watch the console, quit with Ctrl-A then x, and back to edit. Below, a table of what make rebuilds. Editing kernel/proc.c recompiles proc.o and relinks kernel/kernel. Editing kernel/param.h recompiles every kernel and user file whose .d file names it and rebuilds mkfs and fs.img, so files made inside xv6 are lost. Editing user/hello.c relinks user/_hello and rebuilds fs.img from scratch, so files made inside xv6 are lost.](figures/edit-loop.svg)

*Figure 2. The edit, build, boot and observe loop, and what each kind of edit rebuilds.*

The disk image behaves like a real disk: a file you create inside xv6 is still there after you quit and boot again. But when a user program changes, make rebuilds `fs.img` from nothing, and the files you created are gone. When an experiment leaves the disk in a strange state, `rm fs.img` and `make qemu` give you a fresh one.

> [!TIP]
> If make stops with `No rule to make target 'user/_hello'`, the name in `UPROGS` has no matching `.c` file; check the spelling. If the shell answers `exec hello failed`, the program is not in `fs.img`: check that the line is inside `UPROGS`, above the empty line that ends it.

<Quiz id="q2" />

## Reading kernel.asm and kernel.sym {#asm-sym}

When the kernel stops with a panic or reports an unexpected trap, it gives you an instruction address and nothing more. The two files the link rule wrote turn that address into a line of source.

`kernel/kernel.sym` has one line per symbol: the address in hexadecimal and the name. The lines come in symbol-table order, not address order; after `sort kernel/kernel.sym` they are sorted, and the function that contains an address is the last symbol at or below it. `kernel/kernel.asm` is longer and more useful. For each function it prints a header with the start address and the name in angle brackets, then each C source line followed by the instructions made from it, one per line, with address, encoding and instruction. Figure 3 shows the layout with friendly addresses.

![A fragment of kernel.asm with its parts labelled. A function header gives the start address 1000 and the name syscall in angle brackets. Below it, the C source line num = p->trapframe->a7. Under that, the instruction made from it in three columns labelled address, encoding and instruction: at address 1010, a load of a7 from offset 168 of the trapframe. A second box shows the matching line of kernel.sym: the same start address 1000 and the name syscall.](figures/kernel-asm.svg)

*Figure 3. The parts of `kernel/kernel.asm`, with friendly addresses. Real addresses depend on your compiler.*

To find an address, search `kernel/kernel.asm` for it without the `0x` and without leading zeros, and read upwards to the nearest source line and function header. The toolchain's `addr2line`, given `-e kernel/kernel` and the address, prints the file and line in one step. User programs work the same way with their own files: an address reported for `cat` is looked up in `user/cat.asm`, and since every program starts at address 0, the same small address means different code in different programs. The [lab](#lab) does this for a crashing program.

Addresses depend on your compiler, so yours will differ from anyone else's even at the same commit; this series names functions and source lines and shows real addresses only as examples.

<Quiz id="q3" />

## Tracing with printk {#printk}

There are four ways to watch xv6, and Figure 4 places them. Two are part of the kernel: `printk()` and the Ctrl-P process listing. Two are part of QEMU, outside the emulated machine, and work without the kernel's help: the trap log and the gdb stub.

![Nested boxes. The outer box is QEMU. Inside it the emulated RISC-V machine runs user programs such as sh and hello on top of the xv6 kernel. Inside the kernel are two tools: printk(), lines you add to kernel code, and Ctrl-P, which lists every process. Inside QEMU but outside the machine are two more: the trap log, which records every trap of every hart, and the gdb stub, which can stop the machine and read its registers. An arrow leads from the stub through a socket file to gdb running on your computer.](figures/four-tools.svg)

*Figure 4. Four ways to watch xv6. The two inside the kernel need a working kernel; the two in QEMU work even when it is stuck.*

The cheapest is a print statement. The kernel's print function is [`printk()`](xv6:kernel/printk.c#printk) in `kernel/printk.c`; user programs keep their own `printf()`. It understands `%d`, `%u` and `%x` for 32-bit values, the same with `l` or `ll` in front for 64-bit values, `%p` for a pointer, `%s`, `%c` and `%%`, and prints any other sequence as it stands. To see every program the kernel starts, add one line at the top of `kexec()`, the kernel side of the `exec()` system call:

```diff id="printk-diff"
--- a/kernel/exec.c
+++ b/kernel/exec.c
@@ -36,6 +36,7 @@
   pagetable_t pagetable = 0, oldpagetable;
   struct proc *p = myproc();
 
+  printk("kexec %s pid %d\n", path, p->pid);
   begin_op();
 
   // Open the executable file.
```

After `make CPUS=1 qemu` and one command, the console shows:

```text id="printk-out"
xv6 kernel is booting

kexec /init pid 1
init: starting sh
kexec sh pid 2
$ echo hi
kexec echo pid 3
hi
```

The kernel itself starts `/init` in process 1, `init` forks process 2, which executes `sh`, and the shell forks process 3 for `echo`. The lines confirm the numbering of the previous section and show something no user program can see: the exact path each `exec()` received.

**What a printk costs.** The first lines of the function show why a print is not free:

```c id="printk-head"
int
printk(char *fmt, ...)
{
  va_list ap;
  int i, cx, c0, c1, c2;
  char *s;

  if (panicking == 0)
    acquire(&pr.lock);
```

Start: [`printk()` lines 63-71](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/printk.c#L63-L71).

`printk()` holds the spinlock `pr.lock` for the whole call, so that two harts do not mix their characters, and acquiring a spinlock turns interrupts off on that hart. Each character then goes to [`uartputc_sync()`](xv6:kernel/uart.c#uartputc_sync), which spins until the UART can take it. A `printk()` therefore runs with interrupts off for as long as its characters take to send. Three rules follow.

1. Do not call `printk()` from a function on its own path: `consputc()`, `uartputc_sync()`, [`acquire()`](xv6:kernel/spinlock.c#acquire), `push_off()` or `pop_off()`. Each print there starts another print. For `consputc()` the inner `printk()` finds `pr.lock` held and `acquire()` calls `panic("acquire")`, because a hart may not take a lock it already holds. But `panic()` prints through the same `consputc()`, now without the lock, so the recursion goes on until the kernel stack overflows and the message never appears. `pr.lock` is the only lock on the path, and no code holding it waits for another lock, so a print made while you hold some other lock cannot deadlock.
2. Do not print on a path that runs constantly, such as every timer interrupt or every system call. The console floods, and the slowdown can hide the timing bug you are looking for. Print under a condition, for one process name or one system-call number.
3. Expect mixed lines. Kernel output goes straight to the UART, while user output goes through the console driver one byte at a time, so a kernel line can land in the middle of a line a program is printing. `pr.lock` keeps one call whole, but a line built from two calls can be split by another hart.

`panic()` must print even when the lock is held by the code that failed:

```c id="panic"
void
panic(char *s)
{
  panicking = 1;
  printk("panic: ");
  printk("%s\n", s);
  panicked = 1; // freeze uart output from other CPUs
  for (;;)
    ;
}
```

Full function: [`panic()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/printk.c#L137-L146).

With `panicking` set, `printk()` skips the lock. Once `panicked` is set, `uartputc_sync()` spins forever on any hart that calls it, so no later `printk()` or echoed key reaches the console. Output from `write()` goes through `uartwrite()`, which does not check the flag, so with several harts a running program can still print after the panic message. [The spinlock chapter](/xv6-spinlocks#why-interrupts-off) explains why holding a spinlock requires interrupts off.

## Ctrl-P: the process listing {#procdump}

A kernel that hangs prints nothing, so a print statement cannot help. For that case xv6 has one key. When the UART interrupt delivers a typed character, [`consoleintr()`](xv6:kernel/console.c#consoleintr) checks for control keys first, and [for Ctrl-P](xv6:kernel/console.c#L152) it calls `procdump()` instead of adding the character to the input line.

```c id="procdump"
void
procdump(void)
{
  static char *states[] = {
    // clang-format off
    [UNUSED]    = "unused",
    [USED]      = "used",
    [SLEEPING]  = "sleep ",
    [RUNNABLE]  = "runble",
    [RUNNING]   = "run   ",
    [ZOMBIE]    = "zombie"
    // clang-format on
  };
  // ...
  for (p = proc; p < &proc[NPROC]; p++) {
    if (p->state == UNUSED)
      continue;
    if (p->state >= 0 && p->state < NELEM(states) && states[p->state])
      state = states[p->state];
    else
      state = "???";
    printk("%d %s %s", p->pid, state, p->name);
    printk("\n");
  }
}
```

Full function: [`procdump()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L676-L703). The elided lines declare `p` and `state` and print an empty line first.

`procdump()` walks the process table in slot order and prints the id, the state and the name of every slot in use. The state names are padded with spaces to six characters (all but `used`), so that the process names line up in a column. To see more than two sleepers, add a second program, `nap`, whose parent forks a child that exits at once and then sleeps for 100 ticks, about 10 seconds, before it collects the child with `wait()`. Add `$U/_nap\` to `UPROGS` and boot. Run `hello` twice as before, so that your numbers match the listing below, then type `nap &`, which runs `nap` in the background, and press Ctrl-P at the prompt a moment later:

<details><summary>Full program</summary>

```c title="nap.c"
#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  if (fork() == 0)
    exit(0);   // the child ends at once
  pause(100);  // the parent sleeps 100 ticks and does not wait yet
  wait(0);
  exit(0);
}
```

</details>

```text id="ctrlp-out"
1 sleep  init
2 sleep  sh
7 zombie nap
6 sleep  nap
```

After two runs of `hello`, the shell forked process 5 to handle the `&`; process 5 forked process 6 to run `nap` and exited at once, and `nap` forked process 7. `init` sleeps in `wait()`, the shell sleeps in `read()` waiting for a line, `nap` sleeps in `pause()`, and its child is a zombie: it has exited, but its parent has not yet called `wait()`, so its slot keeps the exit status. No process is running, because the only hart was idle in the scheduler when the interrupt came. Process 6 is an orphan, since process 5 exited, and [`reparent()`](xv6:kernel/proc.c#reparent) gave it to `init`. The list follows the slots, so pids can appear out of order. In this run process 7 took the slot that process 5 left when the shell collected it, which comes before the slot of process 6; if `nap` forks before the shell has collected process 5, process 7 gets a later slot and is listed last. Pressed the instant the prompt appears, the key can catch an earlier moment, with the shell still `run` and process 6 `runble` and still named `sh`, because it has not reached its `exec()` yet.

The comment above the function says why it takes no lock: to avoid wedging a stuck machine further. If a hung kernel holds a process lock forever, a listing that waited for that lock would hang too. The price is that a process may change state while the list is printed. Ctrl-P needs the UART interrupt to be delivered, so it fails when every hart spins with interrupts off. A process stuck in `run` points at an infinite loop; processes that stay in `sleep` while nothing happens point at a deadlock or a [lost wakeup](/xv6-sleep-and-wakeup#naive-race).

<Quiz id="q4" />

## QEMU's trap log {#trap-log}

The kernel's tools see only what the kernel chooses to report. QEMU sees every trap a hart takes and writes one line per trap when it is started with `-d int -D qemu.log`: `-d int` asks for interrupts and exceptions, and `-D` sends the log to a file. `make CPUS=1 qemu` prints the QEMU command before it runs it. Quit, then run `rm fs.img` and `make fs.img`, because that boot created the console device and the count below assumes a fresh image. Now run the QEMU command yourself with these four words added at the end, type a command, and quit again. The log is in `qemu.log`.

Each line has the same fields, which Figure 5 takes apart. `async` is 1 for an interrupt and 0 for an exception or a system call. `cause` is the code in the low bits of `scause`. For an interrupt `scause` also has its top bit set, and the log prints that bit separately as `async`: a timer line shows cause 5, while the kernel reads `scause` with the top bit set, as the gdb session below shows. `epc` is the address of the interrupted or trapping instruction, which the kernel finds in `sepc`, and `tval` is the extra value it finds in `stval`, such as the address that caused a page fault. `desc` is QEMU's name for the cause. [Traps I](/riscv-trap-causes#cause-codes) has the full table of codes.

![One line of QEMU's interrupt log split into labelled fields: hart, async, cause, epc, tval and desc, here user_ecall. Arrows connect async, the top bit, and cause, the low bits, to the scause register, epc to sepc and tval to stval, the registers the kernel reads in usertrap. A table below lists the causes met most often: 8, an ecall from user mode; 5 with async 1, the supervisor timer; 9 with async 1, a supervisor external interrupt from the UART or the disk; 13 and 15, load and store page faults.](figures/trap-log-line.svg)

*Figure 5. One line of the trap log and the registers its fields correspond to.*

Two habits make the log useful. `grep -c desc=user_ecall qemu.log` counts the system calls of a run, and the `epc` of any line can be looked up in `kernel/kernel.asm` or in a program's `.asm` file, as in the section on reading those files.

**Problem.** On a fresh disk image, boot with one hart, type `echo hi`, and quit once the next prompt appears. How many lines say `desc=user_ecall`? Count from the source: `init` opens the console and, on a fresh image, first has to create it with `mknod()`; the user `printf()` makes one `write()` per character; the shell reads its input one character at a time; and the shell parses a command in the child it forks, where its first `malloc()` asks for memory with `sbrk()`.

> [!SOLUTION] Show solution
>
> 1. `init`: the first `open("console")` fails because the image has no console device yet, so `mknod()` and a second `open()` follow, then two `dup()` calls, 5 calls. `printf("init: starting sh\n")` writes 18 characters, one `write()` each. Then `fork()` and `wait()`:
>
>    $$
>    5 + 18 + 2 = 25.
>    $$
>
> 2. The child of `init` calls `exec("sh")`: 1 call, 26 so far.
> 3. The shell opens the console until it gets a descriptor of at least 3, which happens at once because it inherited 0, 1 and 2, and closes it: 2 calls, 28 so far.
> 4. The shell writes its prompt with one `write()`, reads the 8 characters of `echo hi` and the newline with one `read()` each, then calls `fork()` and `wait()`:
>
>    $$
>    28 + 1 + 8 + 2 = 39.
>    $$
>
> 5. The child parses the line, and its first `malloc()` calls `sbrk()`; then it calls `exec("echo")`. `echo` makes two `write()` calls, one for `hi` and one for the newline, and calls `exit()`:
>
>    $$
>    39 + 2 + 3 = 44.
>    $$
>
> 6. The shell writes the next prompt and starts the `read()` that waits for the next line:
>
>    $$
>    44 + 2 = 46.
>    $$
>
> The `read()` at the prompt counts once, however long it waits.

The real log has exactly 46 `user_ecall` lines. It also has a handful of timer interrupts, whose number depends on how long the run took, and dozens of external interrupts from the UART and the disk, whose number depends on how the typed characters arrive. On a disk image where the console already exists, `init` skips the failed `open()` and the `mknod()`.

> [!REALRUN] On a real machine
> The first three lines of the log for that run and the first two system calls, with xv6 built by riscv64-unknown-elf-gcc. The first interrupt is the timer, taken while the kernel waits in the scheduler; the external interrupts are the disk's, while the kernel reads `/init`. Then come `init`'s `open()` and `mknod()`, at two addresses inside `user/init.asm`.
>
> ```text id="trace-out"
> riscv_cpu_do_interrupt: hart:0, async:1, cause:0000000000000005, epc:0x0000000080001d9e, tval:0x0000000000000000, desc=s_timer
> riscv_cpu_do_interrupt: hart:0, async:1, cause:0000000000000009, epc:0x0000000080001d9e, tval:0x0000000000000000, desc=s_external
> riscv_cpu_do_interrupt: hart:0, async:1, cause:0000000000000009, epc:0x0000000080001d9e, tval:0x0000000000000000, desc=s_external
> riscv_cpu_do_interrupt: hart:0, async:0, cause:0000000000000008, epc:0x00000000000003c6, tval:0x0000000000000000, desc=user_ecall
> riscv_cpu_do_interrupt: hart:0, async:0, cause:0000000000000008, epc:0x00000000000003ce, tval:0x0000000000000000, desc=user_ecall
> ```

**Instructions, not only traps.** `-d in_asm` logs each block of guest instructions the first time QEMU translates it. QEMU keeps translated blocks and reuses them, so a loop appears once: the log tells you which code ran but says nothing about how often it ran. It grows quickly, so use it with `-D` and for short runs.

> [!DEEPER] Going deeper
> **Finding a faulting instruction without gdb.** For a fault in user code, `usertrap()` prints `scause`, `sepc` and `stval` before it kills the process, as the [lab](#lab) shows. For a fault in the kernel, [`kerneltrap()`](xv6:kernel/trap.c#kerneltrap) prints the same three values and panics. Either way `sepc` is the instruction, to be found in the right `.asm` file, and `stval` is the bad address. The trap log gives the same three values for every trap, including the ones the kernel handled without complaint, such as the page faults of lazily allocated memory.

<Quiz id="q5" />

## Debugging with gdb over a socket file {#gdb}

A debugger stops the machine at any instruction and reads every register and every byte of memory. QEMU contains a gdb stub, a small server that speaks gdb's remote protocol, which [the RISC-V course](/riscv-assembly-to-executable#gdb) used on a bare-metal program. xv6 needs the same two pieces, shown in Figure 6, plus a few things specific to the kernel.

![Two terminal windows. The upper one runs QEMU with the options -S and -gdb unix:gdb.sock,server,nowait: the hart waits before its first instruction and the stub waits on a socket file named gdb.sock in the xv6 tree. The lower one runs gdb-multiarch -nx kernel/kernel, which takes symbols and line numbers from kernel/kernel, and connects with target remote gdb.sock. Between them, the socket file gdb.sock, which only programs on your computer can open. A note says that no TCP port is opened, so nothing listens on the network.](figures/gdb-socket.svg)

*Figure 6. QEMU's gdb stub and gdb joined by a socket file in the tree. No network port is involved.*

**Why not the Makefile's target.** The Makefile has a `qemu-gdb` target, and these lines choose its stub:

```makefile id="qemugdb"
# try to generate a unique GDB port
GDBPORT = $(shell expr `id -u` % 5000 + 25000)
# QEMU's gdb stub command line changed in 0.11
QEMUGDB = $(shell if $(QEMU) -help | grep -q '^-gdb'; \
	then echo "-gdb tcp::$(GDBPORT)"; \
	else echo "-s -p $(GDBPORT)"; fi)
```

Full lines: [`Makefile` lines 167-172](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/Makefile#L167-L172).

The port is your user id modulo 5000 plus 25000, so that students on one shared machine get different ports; user id 1000 gets port 26000. The problem is the empty host in `tcp::PORT`: QEMU then listens on every network interface of your computer, and the stub has no password. While it runs, anyone who can reach that port can stop the machine and rewrite its memory. This series therefore puts the stub on a socket file, which only local programs allowed to open the file can reach.

**The two terminals.** Run `make CPUS=1 qemu` once and quit; make has printed the QEMU command it used. Then run `rm fs.img` and `make fs.img`, so that the session below starts from a fresh disk image, as the trap log did. Start that command yourself with two options added: `-S` halts the hart before its first instruction, and `-gdb unix:gdb.sock,server,nowait` puts the stub on a socket file named `gdb.sock` in the current directory. In a second terminal, in the same directory, start a RISC-V gdb on the kernel with `gdb-multiarch -nx kernel/kernel` and connect with `target remote gdb.sock`. The RISC-V gdb is `gdb-multiarch` on Debian and Ubuntu and `riscv64-elf-gdb` from Homebrew.

`-nx` tells gdb to skip its startup files, including a `.gdbinit` in the tree, which the `qemu-gdb` target writes from this template:

```text id="gdbinit"
set confirm off
set architecture riscv:rv64
target remote 127.0.0.1:1234
symbol-file kernel/kernel
set disassemble-next-line auto
set riscv use-compressed-breakpoints yes
```

Full template: [`.gdbinit.tmpl-riscv` lines 1-6](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/.gdbinit.tmpl-riscv#L1-L6).

Its third line connects to the TCP port, which is why the series skips the file; the other lines are worth typing by hand: `set disassemble-next-line auto` shows the next instruction at every stop, and `use-compressed-breakpoints` lets gdb plant 2-byte breakpoints in code made of compressed instructions. gdb reads the architecture and the symbols from `kernel/kernel` itself.

From here the commands are the ones the RISC-V course listed: `break`, `continue`, `bt`, `print`, `info registers`, `stepi` and `x/4i`. Ctrl-C in gdb halts the machine again. With several harts, gdb shows each hart as a thread (`info threads`, then `thread 2`), and a breakpoint stops whichever hart gets there first, which is why one hart keeps a first look simple.

> [!REALRUN] On a real machine
> A gdb session with one hart, xv6 built by riscv64-unknown-elf-gcc and `gdb-multiarch`, from the halted start through the first timer interrupt to the first two system calls. `info registers` prints a register in hexadecimal and then in its natural format: decimal for an ordinary register, an address for `pc`.
>
> ```text id="gdb-out"
> 0x0000000000001000 in ?? ()
> (gdb) info registers pc
> pc             0x1000	0x1000
> (gdb) break main
> Breakpoint 1 at 0x80000e0a: file kernel/main.c, line 13.
> (gdb) continue
>
> Breakpoint 1, main () at kernel/main.c:13
> 13	  if (cpuid() == 0) {
> (gdb) info registers satp
> satp           0x0	0
> (gdb) break clockintr
> Breakpoint 2 at 0x80002486: file kernel/trap.c, line 168.
> (gdb) continue
>
> Breakpoint 2, clockintr () at kernel/trap.c:168
> 168	{
> (gdb) bt 2
> #0  clockintr () at kernel/trap.c:168
> #1  0x000000008000254a in devintr () at kernel/trap.c:215
> (gdb) info registers scause
> scause         0x8000000000000005	-9223372036854775803
> (gdb) delete
> (gdb) break kernel/syscall.c:143
> Breakpoint 3 at 0x80002850: file kernel/syscall.c, line 143.
> (gdb) continue
>
> Breakpoint 3, syscall () at kernel/syscall.c:143
> 143	  if (num > 0 && num < NELEM(syscalls) && syscalls[num]) {
> (gdb) bt
> #0  syscall () at kernel/syscall.c:143
> #1  0x00000000800025f4 in usertrap () at kernel/trap.c:68
> #2  0x0000003ffffff09c in ?? ()
> (gdb) print p->name
> $1 = "init", '\000' <repeats 11 times>
> (gdb) print p->pid
> $2 = 1
> (gdb) print p->trapframe->a7
> $3 = 15
> (gdb) info registers scause
> scause         0x8	8
> (gdb) p/x p->trapframe->epc
> $4 = 0x3ca
> (gdb) continue
>
> Breakpoint 3, syscall () at kernel/syscall.c:143
> 143	  if (num > 0 && num < NELEM(syscalls) && syscalls[num]) {
> (gdb) print p->trapframe->a7
> $5 = 17
> ```

The hart starts at 0x1000, in QEMU's small boot ROM, before any kernel code. In `main()`, `satp` is still 0, because paging is not yet on. The first timer interrupt arrives through `devintr()`, and `scause` shows it: the top bit is set, which makes the register negative in decimal and marks an interrupt, and the low bits hold 5, the supervisor timer. At the first stop in `syscall()` the process is `init` with id 1, `a7` in its saved registers holds 15, the number of `open`, and `scause` is 8, a system call from user mode. The saved `epc` is already 4 past the `ecall`, because `usertrap()` advanced it so that the return skips the instruction. The backtrace shows `syscall()` called from `usertrap()`, and below that an address in the trampoline page, which has no symbols in `kernel/kernel`. The second stop is number 17, `mknod`: on a fresh disk image `init`'s first `open()` fails, so it creates the console device before it opens it again.

> [!DEEPER] Going deeper
> **The boot path in gdb.** `break _entry` and `continue` stop at the kernel's first instruction at 0x80000000, where every hart starts without a stack. `_entry` gives each hart a stack in `stack0` and calls `start()`, which runs in machine mode, sets the previous-privilege field of `mstatus` to supervisor mode, puts the address of `main()` in `mepc` and executes `mret`. A breakpoint in `main()` is therefore already in supervisor mode with paging off. [xv6 Boot I](/xv6-boot-entry-and-start#entry) reads that code line by line.
>
> **User code in gdb.** `kernel/kernel` holds only kernel symbols. `symbol-file user/_sh` swaps in the shell's symbols, but every program is linked at address 0, so a breakpoint at a user address stops whichever process executes that address, in any program.
>
> **Watchpoints.** `watch` on a variable stops when its value changes, which finds the code that overwrites it. QEMU implements watchpoints itself, so they work on any address, but they can slow the machine a great deal.

<Quiz id="q6" />

## Reading the source {#reading-source}

You will read xv6 more than you run it, and three tools cover most needs.

**xv6, line by line.** [xv6.jyotiprakash.org](https://xv6.jyotiprakash.org) shows the same commit as this series, one page per file, with notes beside the code. A link can name a file, such as [proc.c](xv6:kernel/proc.c); a function, such as [`procdump()`](xv6:kernel/proc.c#procdump), which opens the page at the line with the function's name; or a single line, such as [the line that skips unused slots](xv6:kernel/proc.c#L694). Every function name on a page links to its definition, so you can follow a call without searching. Concept pages connect ideas from the operating-systems course to the lines that implement them, for example [the system-call table](xv6:concept/syscall-table). Tours follow one path through the code step by step; [the first tour](https://xv6.jyotiprakash.org/tours/01-make-to-disk-image-and-kernel.html) follows `make`, like the first section of this chapter. Labs are larger exercises, such as a kernel function that prints the chain of calls by following the frame pointers that `-fno-omit-frame-pointer` keeps.

**grep and tags.** xv6 style puts a function's name at the start of a line, below its return type, so `grep -n '^kexec' kernel/*.c` finds the definition and skips every call. `make tags` runs the `etags` program over the kernel sources and writes a `TAGS` file that Emacs uses to jump to definitions.

**Permalinks.** Each excerpt in this series links to its lines on GitHub at the pinned commit, as [Getting xv6](/xv6-getting-the-source#permalinks) explains. Use the same form when you cite a line in your own notes, since a branch name moves and a commit does not.

## The regression tests {#tests}

xv6 has two layers of tests that tell you whether a change to the kernel broke something else.

**usertests** is a user program that exercises the system calls from the inside. It has 67 quick tests, such as `copyin` (system calls given bad pointers), `forkfork` and `sbrkbasic`, and 6 slow ones that fill the disk or create many files. Its `main()` reads the options:

```c id="usertests-main"
int
main(int argc, char *argv[])
{
  int continuous = 0;
  int quick = 0;
  char *justone = 0;

  if (argc == 2 && strcmp(argv[1], "-q") == 0) {
    quick = 1;
  } else if (argc == 2 && strcmp(argv[1], "-c") == 0) {
    continuous = 1;
  } else if (argc == 2 && strcmp(argv[1], "-C") == 0) {
    continuous = 2;
  } else if (argc == 2 && argv[1][0] != '-') {
    justone = argv[1];
  } else if (argc > 1) {
    printf("Usage: usertests [-c] [-C] [-q] [testname]\n");
    exit(1);
  }
  if (drivetests(quick, continuous, justone)) {
    exit(1);
  }
  printf("ALL TESTS PASSED\n");
  exit(0);
}
```

Full function: [`main()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/usertests.c#L3514-L3538).

`usertests` alone runs every test, `-q` only the quick ones, and a name runs that test alone:

```text id="usertests-out"
$ usertests sbrkbasic
usertests starting
test sbrkbasic: OK
ALL TESTS PASSED
```

`-c` repeats the whole run forever, and `-C` repeats it and carries on past failures, which helps with bugs that appear only now and then. A misspelled name prints `NO TESTS EXECUTED`. Each test runs in a child process and fails if the child exits with a non-zero status. Before and after the tests, [`countfree()`](xv6:user/usertests.c#countfree) counts the free physical pages by growing the program with `sbrk()` one page at a time until that fails; if fewer are free at the end, `usertests` reports `lost some free pages`, which catches memory leaks in the kernel. Run the full set with one hart and with three before you trust a change; the quick set is enough while you work.

**The test script** at the top of the tree boots xv6 itself and types for you:

```console id="test-script"
$ ./test-xv6.py usertests
$ ./test-xv6.py -q usertests
$ ./test-xv6.py crash
```

The first command builds the kernel, makes a fresh `fs.img`, runs `make qemu`, types `usertests` and waits for `ALL TESTS PASSED`; the second does the same for the quick set. The third runs the crash tests: each starts a program that writes files, kills QEMU in the middle, boots again and checks that the file system [recovers](/xv6-crash-recovery#recovery). The crash tests find the QEMU process with an option of `ps` that only Linux has, so they run on Linux.

<Quiz id="q7" />

## Lab: find the faulting instruction {#lab}

This lab answers a classic interview question: how do you find the instruction that crashed a program when you have no debugger?

1. **Read.** When a user program causes an exception, [`usertrap()`](xv6:kernel/trap.c#usertrap) tries, in order, a system call, a device interrupt, and a page fault on memory that may be allocated lazily. The last branch handles everything else:

   ```c id="usertrap-tail"
     } else if ((which_dev = devintr()) != 0) {
       // ok
     } else if ((r_scause() == 15 || r_scause() == 13) &&
                vmfault(p->pagetable, p->sz, r_stval(),
                        (r_scause() == 13) ? 1 : 0) != 0) {
       // page fault on lazily-allocated page
     } else {
       printk("usertrap(): unexpected scause 0x%lx pid=%d\n", r_scause(), p->pid);
       printk("            sepc=0x%lx stval=0x%lx\n", r_sepc(), r_stval());
       setkilled(p);
     }
   ```

   Lines [69-79 of `kernel/trap.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L69-L79). The kernel prints the cause, the instruction address and the bad address, and marks the process to be killed.

2. **Run.** Add a program `fault` that stores the number 42 at an address given on its command line, or at address 0 without one; its key line is `*(int *)va = 42;`. Add it to `UPROGS`, boot with one hart and run it twice:

   <details><summary>Full program</summary>

   ```c title="fault.c"
   #include "kernel/types.h"
   #include "user/user.h"

   int
   main(int argc, char *argv[])
   {
     uint64 va = argc > 1 ? atoi(argv[1]) : 0;
     *(int *)va = 42;
     printf("survived\n");
     exit(0);
   }
   ```

   </details>

   ```text id="fault-out"
   $ fault
   usertrap(): unexpected scause 0xf pid=3
               sepc=0x14 stval=0x0
   $ fault 1073741824
   usertrap(): unexpected scause 0xf pid=4
               sepc=0x14 stval=0x40000000
   ```

3. **Observe.** `survived` is never printed. The cause is 15 both times, a store page fault, `stval` is the address the program tried to write, and `sepc` is the same both times because the same instruction failed. Open `user/fault.asm`, find the `sepc` value in its first column and read upwards: you land on a store instruction, `sw`, under the source line `*(int *)va = 42;`. Your `sepc` may differ, since it depends on your compiler.

   <details><summary>The lines in fault.asm</summary>

   ```text id="fault-asm"
     *(int *)va = 42;
     10:	02a00713          	li	a4,42
     14:	c398                	sw	a4,0(a5)
   ```

   </details>

4. **Change.** Copy `fault.c` to `peek.c`, replace the store and the `printf()` after it with a load that prints what it read, `printf("read %d\n", *(int *)va);`, add `$U/_peek\` to `UPROGS`, and run `peek` and `peek 1073741824`. Predict both results before you open the box.

   <details><summary>peek.c and what it prints</summary>

   ```c title="peek.c"
   #include "kernel/types.h"
   #include "user/user.h"

   int
   main(int argc, char *argv[])
   {
     uint64 va = argc > 1 ? atoi(argv[1]) : 0;
     printf("read %d\n", *(int *)va);
     exit(0);
   }
   ```

   ```text id="peek-out"
   $ peek
   read -469364415
   $ peek 1073741824
   usertrap(): unexpected scause 0xd pid=6
               sepc=0x10 stval=0x40000000
   ```

   The load from address 0 works: it reads the first two instructions of `main()`, which this compiler made compressed, 2 bytes each, as one 4-byte number, so yours may differ. The load from 1 GiB fails with cause 13, a load page fault.

   </details>

5. **Check.** Address 0 is mapped in every user program, since the program's code starts there, readable and executable but not writable; 1 GiB lies far beyond the end of these small programs. Explain from the excerpt why the store to 0 and both accesses at 1 GiB reach the last branch, why the load from 0 needs no trap at all, and why the kernel did not treat the accesses at 1 GiB as lazily allocated pages.

<Quiz id="q8" />

The next chapter puts gdb to work on the first instructions of all: [xv6 Boot I](/xv6-boot-entry-and-start) stops at `_entry`, reads the machine-mode setup in `start()` and follows the `mret` into `main()`.
