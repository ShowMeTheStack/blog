---
title: "The Life of a Process: States, PCB and Context Switch"
slug: "process-states-pcb-and-context-switch"
date: "2026-12-13"
updated: "2026-12-13"
description: "A process moves between ready, running and waiting many times before it ends. This chapter follows those moves, shows what the kernel records about each process in its PCB, and takes a context switch apart step by step, with its cost."
tags: [operating-systems, process, process-states, pcb, context-switch, mode-switch, dispatcher, interrupts]
series: "Operating Systems"
series_order: 7
teaches: [five-state-model, state-transitions, pcb, context-switch-steps, dispatch-latency, mode-switch-vs-context-switch, seven-state-model, ready-and-device-queues, interrupt-entry, context-switch-cost, voluntary-vs-involuntary-switch]
mentions: [process, system-call, interrupt, exception, dual-mode, time-slicing, preemption, zombie, signal, swapping, page-table, tlb, cache, scheduler, kernel-stack, task-struct, idle-task]
prerequisites: [processes, why-os]
merged_from: []
---

A computer with one CPU can have a browser, an editor, a music player, a compiler and a backup job open at once, yet the CPU executes the instructions of only one of them at any moment. The operating system has to know at every instant what each process is doing, keep enough information to stop any of them and later continue it as if nothing had happened, and move the CPU from one process to another quickly. This chapter covers those three jobs: process states, the process control block, and the context switch.

**Prerequisites:** [What is a process](/processes) for the process and its memory, and [What an operating system does](/why-os) for user mode, kernel mode, system calls and time slicing.

## Five states {#five-states}

Take that machine with one CPU and five processes. The compiler is executing. The editor waits for a key press, the browser waits for data from the network, and the backup job waits for the disk. The music player has everything it needs except the CPU. The operating system records this situation as a **state** for each process.

The most common model has five states.

> [!DEFINITION] The five process states
>
> - **New.** The process is being created: the kernel is allocating its memory, building its record and loading the program. It cannot run yet.
> - **Ready.** The process has everything it needs except a CPU. Its code and data are in memory.
> - **Running.** Its instructions are executing on a CPU at this moment.
> - **Waiting** (also called **blocked**). The process cannot continue until some event happens, such as data arriving from the disk or the user pressing a key.
> - **Terminated.** The process has finished, and the kernel is cleaning up after it.

The difference between ready and waiting is the one students most often blur. A ready process given a CPU starts executing at once. A waiting process given a CPU could do nothing useful, because the thing it waits for has not happened yet. In the example, the music player is ready, while the editor, the browser and the backup job are waiting.

On one CPU at most one process is running at a time; with 4 CPUs at most 4 are. Any number of processes can be ready or waiting.

## The six transitions {#transitions}

Figure 1 joins the five states with the six moves that a process can make between them.

![Five boxes: new, ready, running, waiting and terminated. Arrows: new to ready (admitted), ready to running (dispatch), running to ready (preempted by the timer or a higher-priority process), running to waiting (waits for I/O or an event), waiting to ready (I/O or event done), and running to terminated (exit).](figures/five-state.svg)

*Figure 1. The five-state model. The only way into running is from ready.*

**New to ready (admitted).** The kernel has built the process's record, given it memory and loaded its code, so it admits the process. On a desktop this is almost instant; a batch system could keep a new job in new until memory was free.

**Ready to running (dispatch).** The scheduler picks one ready process, and a small piece of kernel code, the **dispatcher**, loads its saved registers into the CPU and jumps to its code. How the scheduler chooses is the subject of [CPU scheduling](/process-scheduling).

**Running to ready (preempted).** The process could continue, but it loses the CPU. There are three reasons.

1. **The timer.** Each process gets a time slice, say 10 ms. When it runs out, the timer interrupts and the kernel puts the process back among the ready ones.
2. **A more important process becomes ready**, for example because its disk read has just completed, and the scheduler gives it the CPU.
3. **The process gives up the CPU itself**, with the rarely used Linux system call `sched_yield`.

The first two reasons exist only in a **preemptive** system, where the kernel may take the CPU from a running process against its will. In a **non-preemptive** system only the third reason uses this arrow: a process keeps the CPU until it waits, exits or yields. The distinction matters in every scheduling numerical.

**Running to waiting.** The process asks for something that is not available yet: file data still on the disk, a key press, network data, the end of `sleep(2)`, or the end of a child process. This move is always caused by the process itself. Usually it makes a system call, the kernel sees that the answer is not ready, marks the process waiting and gives the CPU to another process; a page fault on a page that must first be read from the disk has the same effect without any system call.

**Waiting to ready.** The event happens. The disk, for example, finishes and sends an interrupt; the kernel finds the process that was waiting for this data and makes it ready. Another process may be using the CPU, so the scheduler decides when it runs; even when a preemptive scheduler switches to a more important process at once, the path passes through ready.

**Running to terminated.** The process either finishes normally, when `main` returns or it calls `exit`, or it is killed. It is killed when it divides by zero or touches memory that is not its own, or when it receives a **signal**, a small notice that the kernel delivers to a process; the `kill` command sends one that asks the process to end.

The kernel then takes back the memory and closes the files, but keeps a small record with the **exit status**, the number passed to `exit` (0 usually means success), until the parent reads it. A terminated process in this condition is a **zombie**, covered in [fork, exec and wait](/processes-creating-processes#zombies-orphans).

### Moves that never happen {#impossible-moves}

Four moves are missing from Figure 1 on purpose, and exams ask about them often.

- **Waiting to running.** Only the scheduler decides who runs, and it chooses among ready processes, so a process whose event has happened goes to ready first.
- **Ready to waiting.** To start I/O, which means input or output such as reading the disk or the keyboard, a process must execute an instruction. A ready process is not executing, so it cannot ask for anything.
- **New to running.** A new process joins the ready processes and waits for its turn like everyone else.
- **Terminated to anything.** A finished process never comes back. Running the same program again creates a new process with a new PID.

> [!DEEPER] Going deeper: can a waiting process be killed?
>
> Some textbooks draw arrows from ready and from waiting straight to terminated, because a parent may kill a child in any state. Inside Linux a process always dies while running: the fatal signal wakes the waiting process, which becomes ready, is dispatched, notices the signal in kernel mode and calls the exit code itself.
>
> The exception is the uninterruptible wait that the next sections show as state D. A process in that state does not wake for signals, so even `kill -9` takes effect only when the awaited event arrives. This is why a process stuck in D on a failing disk or device can survive `kill -9`. Newer kernels add a "killable" variant that wakes for fatal signals only.
>
> The small teaching kernel xv6 follows the same path. Its [kkill](xv6:kernel/proc.c#kkill) only sets the victim's `killed` flag and, if the victim is SLEEPING, makes it RUNNABLE; the process exits when it next returns toward user mode. Its [process states](xv6:kernel/proc.h#L79) are the textbook ones with UNUSED and USED added for table slots and creation, and with waiting called SLEEPING.

> [!PROSES] Practice in Proses
> - [The state diagram, live](proses:topic/p02-states) lets you drive a process through the states and watch which arrows it may take.
> - [The arrow that is missing](proses:exercise/proc-x-arrow) asks you to find the transition that cannot happen.
> - [Which calls block](proses:exercise/proc-x-blocked) asks which calls send a process from running to waiting.

<Quiz id="q1" />

## One process from start to finish {#life-of-a-process}

The program below reads part of a file, runs a long loop and prints a result. It reads the first 4096 bytes of its own source file, so it needs no other input when run in the directory that holds `life.c`.

```c title="life.c"
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

int main(void) {
    char buf[4096] = {0};
    int fd = open("life.c", O_RDONLY);       /* its own source file */
    if (fd < 0) {
        perror("open");
        return 1;
    }
    ssize_t n = read(fd, buf, sizeof buf);   /* may have to wait */
    close(fd);
    long long sum = 0;
    for (long long i = 0; i < 4000000000LL; i++)  /* longer than a slice */
        sum += buf[i % 4096];
    printf("read %zd bytes, sum %lld\n", n, sum);
    return 0;
}
```

`open` returns a small integer called a **file descriptor**, and `read` uses it to name the file; `O_RDONLY` opens the file for reading only. The loop runs $4 \times 10^9$ times and makes no request to the kernel. The program prints:

```text output-of="life.c"
read 549 bytes, sum 38394550908
```

The table follows the process through its life, assuming the file data is on the disk and another process wants the CPU.

| Event | Cause | State |
|:--|:--|:--|
| The shell runs the program; the kernel creates a PID, a record and memory | creation | new |
| Setup is complete, so the kernel admits it | admitted | ready |
| The scheduler picks it; `main` starts and `open` runs | dispatch | running |
| `read` needs data that is only on the disk | I/O wait | waiting |
| The disk interrupts; the kernel copies the data into `buf` | I/O done | ready |
| Its turn comes again; `read` returns and the loop starts | dispatch | running |
| The loop outlasts the time slice; the timer interrupts | preempted | ready |
| It is picked again, finishes the loop and prints | dispatch | running |
| `main` returns, which calls `exit` | exit | terminated |

A typical process circles through ready, running and waiting many times. Each return to running passes through ready and the scheduler.

This is one possible run. If the file's data is already in memory, `read` returns at once and the process never waits; if no other process wants this CPU, the end of a slice changes nothing, as [Switch or no switch?](#switch-or-not) explains.

## Process states on a real Linux system {#linux-states}

The `ps` command shows each process's state in its STAT column. The script below creates one process in each interesting state and then lists them. `$!` is the PID of the last process started with `&`. The `sh -c` line starts a short `sleep 1` in the background and then replaces itself with `sleep 100`, a program that never collects the exit status of its child.

> [!REALRUN] On a real machine
>
> ```sh title="states.sh"
> sleep 100 &                  # waits for a timer
> S=$!
> yes > /dev/null &            # never waits
> Y=$!
> sleep 100 &
> T=$!
> sleep 0.5                    # let it start sleeping
> kill -STOP $T                # stopped, as Ctrl-Z would do
> sh -c 'sleep 1 & exec sleep 100' &
> Z=$!                         # its child will exit unreaped
> sleep 2
> ps -o pid,stat,comm -p $S,$Y,$T,$Z --ppid $Z
> kill -9 $S $Y $T $Z
> ```
>
> On an x86-64 Linux machine it printed:
>
> ```text output-of="states.sh"
>     PID STAT COMMAND
>       3 S    sleep
>       4 R    yes
>       5 T    sleep
>       7 S    sleep
>       9 Z    sleep
> ```

The letters map onto the five-state model as follows.

- **R** means running *or* ready. Linux does not separate the two: a process is either on a CPU or in line for one. `yes` prints without pause and never waits, so it is always R.
- **S** is a waiting state that a signal can interrupt. Both `sleep 100` processes are in it. Most processes on a Linux system spend most of their time in S.
- **D** is also a waiting state, one that signals cannot interrupt; it usually appears in the middle of disk I/O.
- **T** means stopped. Pressing Ctrl-Z in a terminal sends a stop signal, which puts the process in T until it is continued. The script sent the same signal with `kill -STOP`.
- **Z** is a zombie: the process ended, and its parent, process 7, has not collected its exit status.

<Quiz id="q2" />

## Each state is a queue {#state-queues}

Inside the operating system, each state is a collection of processes, and most of them are queues. The **ready queue** is the line of processes waiting for a CPU. A new entry joins at the tail, and in this example the scheduler takes the process at the head.

Waiting processes sit in queues too, one per device or event. Processes waiting for the disk are in the disk queue, and those waiting for the keyboard are in the keyboard queue.

![Three queues of PCBs. The ready queue holds P4, P3 and P1, with P1 at the head next to the CPU, which runs P5. The disk queue holds P2 and P6, with P6 at the head, and the keyboard queue holds P7. Step 1: P5 asks for disk data and joins the tail of the disk queue. Step 2: the scheduler takes P1 from the head of the ready queue and runs it. Step 3: the disk finishes P6's read, and P6 joins the tail of the ready queue.](figures/queues.svg)

*Figure 2. State changes are moves between queues: (1) P5 joins the disk queue, (2) P1 goes from the head of the ready queue to the CPU, (3) P6 joins the tail of the ready queue.*

Figure 2 shows three state changes as queue operations: running P5 asks for disk data and its record joins the disk queue, P1 leaves the head of the ready queue for the CPU, and when the disk finishes P6's read, P6's record moves to the tail of the ready queue.

So when we say that a process moves from running to waiting, or from waiting to ready, the kernel is moving that process's record from one queue to another. That record is the process control block, the subject of a [later section](#pcb).

> [!DEEPER] Going deeper: what the queues look like in Linux
>
> Real kernels keep the idea and change the data structures. Linux has one run queue per CPU, so that CPUs do not fight over one shared lock, and its fair scheduler orders the runnable tasks in a balanced tree keyed by how much CPU time each deserves next, which makes picking the next task cheap. Waiting tasks sit on **wait queues**, one per event of interest: a pipe, a socket, a disk request, a child's exit. A disk interrupt wakes the tasks on the wait queue of the finished request, which puts them back on a run queue.
>
> The teaching kernel xv6 has no queues at all. Its PCBs sit in one fixed table, the state is a field in each, and a sleeping process records the event it waits for in a `chan` field. [wakeup](xv6:kernel/proc.c#wakeup) walks the whole table and makes every SLEEPING process with that `chan` RUNNABLE; the [scheduler](xv6:kernel/proc.c#scheduler) walks the table again looking for RUNNABLE.

## Suspended processes: the seven-state model {#seven-states}

Suppose RAM is full and holds five processes, and all five are waiting for I/O. No process is ready, so the CPU sits idle, and there is no room in memory for a new process that could use it.

One remedy is **swapping**: the operating system copies a whole process out to the disk, and the freed memory can hold a process that can actually run. A process moved out is called **suspended**. The seven-state model adds two states for it and renames two others: waiting becomes **blocked**, and terminated becomes **exit**.

- **Ready/suspend.** The process is on the disk, and it could run as soon as it is brought back into memory.
- **Blocked/suspend.** The process is on the disk and also waits for an event.

![Seven boxes. New at the top, ready and running in the middle row with exit above running, blocked below ready, ready/suspend left of ready and blocked/suspend left of blocked; the two suspended boxes are grey. New goes to ready or to ready/suspend (admit). Ready and running are joined by dispatch and timeout, running goes to exit (release) and to blocked (event wait), and blocked goes to ready (event occurs). Suspend arrows go from ready and blocked to their suspended twins, activate arrows go back, and blocked/suspend goes to ready/suspend when the event occurs. A dashed arrow goes from running to ready/suspend.](figures/seven-state.svg)

*Figure 3. The seven-state model. A suspended process is never dispatched directly; it must first be brought back into memory.*

Moving a process out to the disk is called **suspend**, and bringing it back is called **activate**. Each new arrow in Figure 3 has its own reason.

- **Blocked to blocked/suspend** is the most common: memory is needed, and a blocked process cannot run anyway.
- **Blocked/suspend to ready/suspend:** the event arrives while the process is on the disk.
- **Ready/suspend to ready:** memory is free again, and the process is brought back.
- **Ready to ready/suspend:** memory is needed and no blocked process is left to move out, or a low-priority ready process is preferred over a high-priority blocked one.
- **Blocked/suspend to blocked** is rare: a high-priority process whose event is expected soon is brought back early.
- **New to ready/suspend:** memory is full when the process is admitted.
- **Running to ready/suspend** is also rare: a higher-priority process needs memory at once.

A user or a parent can also suspend a process, for example to debug it. Today's systems move individual pages rather than whole processes, as [swapping](/segmentation-and-swapping#swapping-with-paging) and [demand paging](/demand-paging-and-copy-on-write#demand-paging) explain, but the model is a staple of exams and motivates the medium-term scheduler of [CPU scheduling](/process-scheduling#three-schedulers).

<Quiz id="q3" />

## The process control block {#pcb}

For every process the kernel keeps one record, the **process control block** (PCB), the operating system's record of [what a process owns](/processes#what-a-process-owns). It holds everything the operating system needs to stop the process in the middle of its work and later continue it exactly where it stopped. The process cannot tell that it was stopped; from its point of view, time simply moved forward a little.

The PCBs live in kernel memory, where no user program can read or change them. Otherwise any program could raise its own priority or look at another process's data.

A PCB is created with the process. It is removed only after the process has terminated and its parent has read the exit status. A zombie is therefore nothing more than a PCB whose process has ended.

The fields fall into a few groups.

| Group | Contents | Used for |
|:--|:--|:--|
| Identity | process ID, parent's ID, user ID | permission checks, the process tree |
| Scheduling | state, priority, links into a queue | choosing who runs, finding the queue |
| CPU context | program counter, stack pointer, flags, other registers | resuming the process exactly |
| Memory | page-table pointer, or base and limit registers | mapping the process's addresses to RAM |
| Files and I/O | open-file table, devices in use | `read`, `write`, cleanup at exit |
| Signals and IPC | pending signals, handlers, messages and semaphores | interprocess communication |
| Accounting | CPU time used, start time, limits | scheduling decisions, `top`, limits |

The queue links are how the [queues](#state-queues) of the previous section are built. The CPU context matters most: to resume the process, exactly the saved register values must go back into the CPU, and a single wrong register makes the program continue at the wrong place or with wrong data. The memory field points to the process's **page table**, the map from its addresses to RAM, covered in [paging](/paging-and-the-tlb#ptbr).

### The PCB in Linux: task_struct {#task-struct}

In Linux the PCB is `struct task_struct`, defined in the kernel header `include/linux/sched.h`. A few of its fields map directly onto the table.

| Field | Meaning |
|:--|:--|
| `__state` | running, sleeping, stopped, ... (called `state` before 2021) |
| `prio` | the priority the scheduler uses |
| `mm` | the memory map, which points to the page tables |
| `pid` | the process ID |
| `real_parent` | the process that created this one; these links form the process tree |
| `files` | the open-file table |
| `thread` | the CPU context saved at a context switch |

The structure has a few hundred members, and on a typical x86-64 build it takes almost 10 KB.

> [!PROSES] Practice in Proses
> - [The process control block](proses:topic/p02-pcb) shows the fields of a PCB changing as a process runs, waits and is switched out.
> - [What the kernel keeps: the PCB](proses:lesson/proc-pcb) is a short lesson on the same record, with questions along the way.
> - [What the PCB holds](proses:exercise/proc-x-pcb-fields) asks you to pick the fields that belong in the PCB.

<Quiz id="q4" />

## How the kernel gets the CPU back {#entering-the-kernel}

While a user program runs on the CPU, the kernel is not running at all. It needs a way back in, or it could never take the CPU away. The CPU enters the kernel in exactly four kinds of situation, [the three ways in](/why-os#dual-mode) with interrupts split by source.

1. **Timer interrupt.** A clock device next to the CPU interrupts it every few milliseconds, whatever the program is doing.
2. **[Device interrupt](/memory-and-io-around-the-processor#interrupts).** The disk finished a read, a key was pressed, a network packet arrived.
3. **System call.** The program calls the kernel on purpose with a special instruction, a **trap**, for example inside `read` or `write`.
4. **Exception.** The program did something the CPU cannot complete, such as dividing by zero or touching memory that is not its own, and the CPU calls the kernel by itself.

The kernel is therefore not a process running in the background. It is code that runs when one of these four things happens, on behalf of the process that was interrupted or that made the call. The rest of the time a user process occupies the CPU. Linux also has **kernel threads**, scheduled like processes but running only kernel code, and an **idle task** that runs when nothing else is ready and halts the CPU until the next interrupt.

### What the hardware does on an interrupt {#interrupt-entry}

When an interrupt arrives, the CPU performs four actions on its own, before any kernel code runs. The description is for x86-64; other processors do the same things in a different form.

1. It finishes the current instruction, or, for the few long instructions such as repeated string copies, stops at a point it can resume from exactly. Either way the program can continue as if nothing happened.
2. It switches to kernel mode and to a different stack. Each process has its own **kernel stack** in kernel memory, and the CPU starts using it.
3. It pushes the interrupted program's stack pointer, its flags register and its program counter onto that kernel stack, so that it can later return to exactly that point.
4. It looks up the code for this interrupt in the **interrupt table** and jumps there. That code is the **interrupt handler**.

The handler, which is kernel code, first pushes the remaining registers onto the same stack. At that point the whole user-level state of the process is safe, and the kernel can do its work.

![Top: P1's kernel stack. The CPU pushes, in order, SS, the user stack pointer RSP, RFLAGS, CS and the return address RIP; below them the handler pushes the remaining registers. Middle: the interrupt table, indexed by vector: 0 divide error, 14 page fault, 32 to 255 devices, and 236, the local timer, whose entry points to the timer handler. Bottom: RFLAGS bits 11 down to 0 with CF at bit 0, ZF at bit 6, SF at bit 7 and IF at bit 9 highlighted.](figures/interrupt-entry.svg)

*Figure 4. Entering the kernel on x86-64. Grey entries are segment registers, which the text skips.*

Figure 4 shows steps 3 and 4 for a timer interrupt that arrives while P1 runs. The CPU pushes P1's user stack pointer, then the flags register, then the program counter, the address where P1 must continue; each push moves the stack pointer down. The segment registers that x86-64 pushes along with them are drawn in grey.

Every bit of the **flags register** has its own meaning. Bit 0 is CF, the carry flag; bit 6 is ZF, set when the last result was zero; bit 7 is SF, set when it was negative. Arithmetic instructions update them, so they hold intermediate results of P1 and must be saved. Bit 9 is IF: the CPU accepts interrupts only while it is 1, and only the kernel may change it.

The **interrupt table** holds one handler address per interrupt number, or [**vector**](/memory-and-io-around-the-processor#vectored). Vector 0 is the divide error, 14 the page fault, and 32 to 255 are for devices. Linux on x86 gives the local timer vector 236, so the CPU reads entry 236 and jumps to the timer handler.

> [!DEEPER] Going deeper: system calls take a shortcut
>
> On x86-64 the [`syscall` instruction](/system-calls#entry) does not use the interrupt table. It jumps to one kernel entry address stored in a special CPU register, saves the return address and the flags in two general-purpose registers, and does not switch stacks; the kernel's entry code switches to the kernel stack with its first instructions. Interrupts and exceptions go through the table as in Figure 4. On the way out, `sysret` or `iret` reverses the steps and restores user mode. Some exceptions, the page fault among them, also push an error code. Finally, Linux on x86-64 enters from user mode on a small per-CPU stack and then copies the saved registers to the thread's own kernel stack, part of its defences against speculative-execution attacks.

## Mode switch and context switch {#mode-vs-context}

Two different events, met in [earlier chapters](/a-brief-on-kinds-of-os-kernels#crossing), are often confused.

- **Mode switch.** P1 runs in user mode and calls `getpid`, which returns the caller's PID. The CPU enters kernel mode, the kernel finds the PID, and the CPU returns to user mode and continues P1. Only the privilege mode changed, twice, and the same process continued.
- **Context switch.** P1 runs, enters the kernel, and on the way back out the CPU runs P2 instead. The process on the CPU changed.

A mode switch is cheap: it saves and restores a few registers, and the process and its memory map stay the same. Every context switch contains mode switches, because only the kernel can change which process runs; the converse fails, since most system calls and interrupts return to the same process.

Switching between two threads of one process is a context switch too, but a cheaper one, because the threads share their memory map and the page table stays the same. [Threads](/threads#thread-cost) covers this.

## The steps of a context switch {#context-switch-steps}

Here is a full context switch from P1 to P2, caused by the end of P1's time slice.

1. **Enter the kernel.** The timer interrupts, and the CPU enters the kernel on P1's kernel stack as in [the previous section](#interrupt-entry).
2. **Save P1's context.** The kernel saves all of P1's registers, program counter and stack pointer included, where P1's PCB can find them.
3. **Update P1's state.** P1 becomes ready, and its PCB goes to the tail of the ready queue.
4. **Choose the next process.** The scheduler picks a process from the ready queue, say P2.
5. **Switch the memory map.** The CPU must use P2's page table from now on. A register inside the CPU holds the address of the current page table; on x86 it is called CR3, and the kernel loads P2's page-table address into it. The same virtual address now leads to P2's memory.
6. **Restore P2's context.** The kernel loads P2's saved registers from P2's PCB into the CPU.
7. **Return to user mode.** P2's program counter holds the address where P2 last stopped, so P2 continues from there, unaware of the interruption.

If P1 had stopped to wait for the disk instead, step 3 would mark it waiting and put its PCB in the disk queue; every other step stays the same. If the scheduler picks P1 again in step 4, there is no switch: steps 5 and 6 are skipped, and the kernel returns to P1.

![Time runs downwards. P1 executes while P2 is idle. An interrupt or system call enters the kernel, which saves P1's state into PCB1 and reloads P2's state from PCB2. P2 executes while P1 is idle. Another interrupt or system call enters the kernel, which saves P2's state into PCB2 and reloads P1's state from PCB1, and P1 executes again.](figures/switch-timeline.svg)

*Figure 5. Two context switches. During each one, neither P1 nor P2 runs.*

Figure 5 shows the classic picture of two switches. While the kernel saves one context and loads the other, neither process runs. That time does no work for any user program, and it is the overhead of switching.

> [!DEEPER] Going deeper: how Linux actually switches
>
> The textbook steps hide an elegant trick. The user registers are already saved on P1's kernel stack when the kernel is entered, so step 2 copies nothing into the PCB. When the scheduler decides to switch, `context_switch` first calls `switch_mm`, which loads the new page-table address into CR3 (step 5). Then `switch_to` saves the few registers the kernel itself is using, stores P1's kernel stack pointer in P1's `task_struct`, loads P2's kernel stack pointer and continues on P2's kernel stack. From there the kernel simply returns along P2's own path, which pops the user registers that were pushed when P2 last entered the kernel (step 6) and goes back to user mode (step 7). P1 later resumes inside the same function, as if `switch_to` had been an ordinary call.
>
> Three more details. Floating-point and vector registers are part of the context; with wide vector units they take a few kilobytes, so they are saved with special instructions and sometimes only when needed. A switch between threads of one process skips the CR3 load. And modern x86 and ARM processors tag TLB entries with an address-space identifier, so loading CR3 does not have to empty the TLB, which [paging and the TLB](/paging-and-the-tlb#asid) explains.
>
> The small teaching kernel xv6 shows the same design in a few lines. Its PCB is [struct proc](xv6:kernel/proc.h#L82), which holds the state, the PID, the page table, the kernel stack and a saved context. The loop in [scheduler()](xv6:kernel/proc.c#scheduler) looks for a RUNNABLE process, marks it RUNNING and calls [swtch](xv6:kernel/swtch.S#swtch). That routine stores only the return address, the stack pointer and the callee-saved registers s0 to s11 of the old context and loads the same registers of the new one; the user registers were already saved when the process entered the kernel.

### The dispatcher and dispatch latency {#dispatch-latency}

The **dispatcher** is the part of the kernel that hands the CPU to the process the scheduler chose. It performs the switch itself, steps 2 and 5 to 7: it saves the outgoing context, switches the memory map, restores the incoming registers and returns to user mode, where the process continues at the right instruction. It runs at every switch, so it must be fast.

The time the dispatcher needs to stop one process and start another is called **dispatch latency**. Some authors also count the time the scheduler spends choosing; with either definition, it is time during which no user process runs.

Dispatch latency matters most in real-time systems, where a process must react to an event within a deadline. There the delay from the event to the reaction adds up the interrupt latency, the handler, any work needed to preempt what the kernel was doing, and the dispatch itself. [Real-time scheduling](/real-time-scheduling#dispatch-latency) works through these parts.

> [!PROSES] Practice in Proses
> - [The context switch](proses:topic/p02-switch) steps through a switch from one process to another and shows what is saved and loaded at each step.
> - [The context switch](proses:lesson/proc-switch) is a short lesson that walks through the same steps with questions along the way.

<Quiz id="q5" />

## What a context switch costs {#switch-cost}

A context switch has two costs.

**The direct cost** is saving and loading registers, running the scheduler and switching the memory map. On a current CPU it ranges from well under a microsecond to a few microseconds.

**The indirect cost** is hidden and often larger. The CPU has a small, fast memory called the **cache** that holds recently used data. At the moment of the switch the cache is full of P1's data. P2's data is not there, so at first P2 must fetch almost everything from the slower RAM. In the same way, the **TLB** (translation lookaside buffer) inside the CPU remembers recent address translations, and those belong to P1. P2's translations must be looked up again, so for a while after every switch P2 runs slower than it would on a warm CPU.

This is why operating systems do not switch every microsecond. Time slices are typically a few milliseconds long, so that the switching cost stays small next to the useful work.

### How much CPU time switching wastes {#overhead-numerical}

**Problem.** Every context switch takes 0.1 ms. Processes always use their full time slice and then a switch follows. What share of the CPU's time is lost to switching if the slice is 4 ms, 1 ms or 0.1 ms?

> [!SOLUTION] Show solution
>
> 1. One cycle is a slice of useful work followed by one switch, so a cycle lasts $q + s$, where $q$ is the slice and $s = 0.1$ ms is the switch. Only the slice is useful, so the lost share is
>
>    $$
>    \text{lost} = \frac{s}{q + s}.
>    $$
>
> 2. For $q = 4$ ms a cycle lasts $4 + 0.1 = 4.1$ ms, and
>
>    $$
>    \frac{0.1}{4.1} \approx 2.4\%.
>    $$
>
> 3. For $q = 1$ ms the switch still costs 0.1 ms, because it does not depend on the slice, and a cycle lasts 1.1 ms:
>
>    $$
>    \frac{0.1}{1.1} \approx 9.1\%.
>    $$
>
>    The slice became 4 times shorter, and the waste grew almost 4 times.
>
> 4. For $q = 0.1$ ms the slice equals the switch, a cycle lasts 0.2 ms, and
>
>    $$
>    \frac{0.1}{0.2} = 50\%.
>    $$
>
>    Half of the CPU goes to switching.

A short slice lets every process get its turn sooner, so the system feels more responsive, but more of the CPU is lost. [Round-robin scheduling](/priority-and-round-robin-scheduling#quantum) returns to this trade-off.

**Problem.** With the same 0.1 ms switch, what is the shortest slice that keeps the lost share at or below 1%?

> [!SOLUTION] Show solution
>
> 1. Require the lost share to be at most $p = 0.01$:
>
>    $$
>    \frac{s}{q + s} \le p.
>    $$
>
> 2. Multiply by $q + s$ and solve for $q$:
>
>    $$
>    \begin{aligned}
>    s &\le p\,(q + s),\\
>    q &\ge \frac{s\,(1 - p)}{p}.
>    \end{aligned}
>    $$
>
> 3. With $s = 0.1$ ms:
>
>    $$
>    q \ge \frac{0.1 \times 0.99}{0.01} = 9.9 \text{ ms}.
>    $$
>
> 4. Check: $0.1 / (9.9 + 0.1) = 0.1/10 = 1\%$.

> [!DEEPER] Going deeper: counting the hidden cost
>
> **Problem.** Keep a 4 ms slice and a 0.1 ms switch, and suppose that for the first 0.2 ms after every switch the incoming process runs at half speed while its cache and TLB entries are reloaded. What share of the CPU is lost now?
>
> > [!SOLUTION] Show solution
> >
> > 1. Running 0.2 ms at half speed does 0.1 ms of work, so the warm-up wastes 0.1 ms per cycle.
> > 2. The waste per cycle is the switch plus the warm-up loss, $0.1 + 0.1 = 0.2$ ms, in a cycle of 4.1 ms:
> >
> >    $$
> >    \frac{0.2}{4.1} \approx 4.9\%.
> >    $$
> >
> > 3. That is double the 2.4% that the direct cost alone suggests. Measurements of context-switch cost that keep the working set tiny, like the one in the next section, show only the direct cost.

<Quiz id="q6" />

## Counting and timing switches on Linux {#measuring-switches}

Linux counts each process's context switches in two groups: **voluntary** when the process blocks (running to waiting) and **nonvoluntary** when the kernel takes the CPU away (running to ready). The file `/proc/<pid>/status` shows both. `/proc` is not on any disk: the kernel produces its files when they are read, with one directory per PID.

The program below runs for 3 seconds in one of two ways. Without an argument it spins, never asking the kernel for anything (reading the clock does not enter the kernel on Linux). With the argument `sleep` it sleeps for 10 ms again and again. At the end it prints the lines of its own status file that contain `ctxt`.

```c title="ctx.c"
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <time.h>

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char *argv[]) {
    int sleeper = argc > 1 && strcmp(argv[1], "sleep") == 0;
    struct timespec nap = {0, 10000000};      /* 10 ms */
    double end = now() + 3.0;                  /* run for 3 s */
    while (now() < end)
        if (sleeper)
            nanosleep(&nap, NULL);             /* running -> waiting */
    char line[128];
    FILE *f = fopen("/proc/self/status", "r");
    while (f && fgets(line, sizeof line, f))
        if (strstr(line, "ctxt"))
            fputs(line, stdout);
    return 0;
}
```

To time the switches themselves, a second program pins itself to CPU 0 with `sched_setaffinity` and makes a million calls, either to `getpid`, a system call that is a pure mode switch, or to `sched_yield`. It reports the average time per call and its own switch counts from `getrusage`.

```c
    for (int i = 0; i < N; i++)
        if (yield) sched_yield(); else syscall(SYS_getpid);
```

<details><summary>Full program</summary>

```c title="yield.c"
#define _GNU_SOURCE
#include <sched.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#define N 1000000

int main(int argc, char *argv[]) {
    int yield = argc > 1 && strcmp(argv[1], "yield") == 0;
    cpu_set_t cpu0;
    CPU_ZERO(&cpu0);
    CPU_SET(0, &cpu0);
    sched_setaffinity(0, sizeof cpu0, &cpu0);  /* stay on CPU 0 */
    struct timespec a, b;
    clock_gettime(CLOCK_MONOTONIC, &a);
    for (int i = 0; i < N; i++)
        if (yield) sched_yield(); else syscall(SYS_getpid);
    clock_gettime(CLOCK_MONOTONIC, &b);
    double ns = (b.tv_sec - a.tv_sec) * 1e9 + (b.tv_nsec - a.tv_nsec);
    struct rusage u;
    getrusage(RUSAGE_SELF, &u);
    printf("%s: %.0f ns per call, voluntary %ld, nonvoluntary %ld\n",
           yield ? "yield " : "getpid", ns / N, u.ru_nvcsw, u.ru_nivcsw);
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
>
> On a nearly idle 32-CPU x86-64 Linux machine, the spinner and the sleeper printed:
>
> ```text
> $ ./ctx
> voluntary_ctxt_switches:	0
> nonvoluntary_ctxt_switches:	41
> $ ./ctx sleep
> voluntary_ctxt_switches:	298
> nonvoluntary_ctxt_switches:	0
> ```
>
> The timing program, run alone and then as two copies on the same CPU:
>
> ```text
> $ ./yield
> getpid: 56 ns per call, voluntary 0, nonvoluntary 2
> $ ./yield yield
> yield : 126 ns per call, voluntary 0, nonvoluntary 47
> $ ./yield yield & ./yield yield
> yield : 833 ns per call, voluntary 0, nonvoluntary 1000042
> yield : 833 ns per call, voluntary 0, nonvoluntary 1000036
> ```
>
> The sleeper slept about 300 times in 3 seconds, so it made about 300 voluntary switches. The spinner's switches are all nonvoluntary, and only 41: with 32 CPUs and little else to run, the end of a slice rarely found another process ready for that CPU.
>
> A `getpid` call, a pure mode switch, cost 56 ns. Alone on CPU 0, `sched_yield` found nobody else ready and returned at once, so it was a mode switch too. With two copies on CPU 0, every call switched to the other copy, which ran until its own `sched_yield` switched back. One call therefore spans two switches, and a switch, system call included, cost about $833/2 \approx 417$ ns: the direct cost at its best, since both programs touch almost no memory.
>
> Linux counted these switches as nonvoluntary although each process asked for them: it calls a switch voluntary only when the process blocks, and a yielding process stays runnable.

The two counters match two of the three arrows out of running in Figure 1: voluntary is running to waiting, and nonvoluntary is running to ready (including `sched_yield`, as the measurement showed). Even when almost no memory is touched, a context switch costs several times a mode switch, and real programs add the indirect cost.

<Quiz id="q7" />

## Switch or no switch? {#switch-or-not}

**Problem.** P1 is running. For each situation, decide whether a context switch happens.

1. P1 calls `getpid`.
2. P1 reads a file whose data is on the disk and not in memory.
3. A timer interrupt arrives, but P1's time slice is not over yet.
4. A timer interrupt arrives, P1's slice is over, and P2 is ready.
5. P1's slice is over, but the ready queue is empty.
6. P1 divides an integer by zero.

> [!SOLUTION] Show solution
>
> 1. **No.** The kernel returns the PID and P1 continues. This is only a mode switch.
> 2. **Yes.** The disk needs milliseconds, so P1 goes to waiting and another process gets the CPU. If the data were already in memory, the kernel would copy it at once and no switch would happen, so the same `read` call switches on some occasions and not on others.
> 3. **No.** The kernel updates its accounting and returns to P1.
> 4. **Yes.** This is time slicing.
> 5. **No.** There is nobody else to run, so P1 receives a new slice.
> 6. **Yes.** On Linux the kernel sends P1 a signal, and unless P1 has arranged to handle it, the process ends there. The CPU goes to another process, or to the idle task if no process is ready.

<Quiz id="q8" />

One thing this chapter took for granted is how the process in state new came to exist. On Unix systems a process is created by a system call that is called once and returns twice, and that is where [fork, exec and wait](/processes-creating-processes) begins.

## Sources {#sources}

- The five-state model, the PCB contents, the dispatcher and dispatch latency follow A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts, chapters on processes and CPU scheduling.
- The seven-state model with suspended processes and the reasons for each transition follow W. Stallings, Operating Systems: Internals and Design Principles, chapter on process description and control.
- The interrupt stack frame and the RFLAGS bit positions are from the Intel 64 and IA-32 Architectures Software Developer's Manual, Volume 3, chapter on interrupt and exception handling, and Volume 1, section on the EFLAGS register.
- Linux source: `struct task_struct` in `include/linux/sched.h`, `LOCAL_TIMER_VECTOR` (0xec) in `arch/x86/include/asm/irq_vectors.h`, and the switch counters in the `proc(5)` manual page.
