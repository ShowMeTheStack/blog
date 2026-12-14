---
title: "Watching an OS Work: Using the Proses Workbench"
slug: "proses-the-os-workbench"
date: "2026-12-13"
updated: "2026-12-13"
description: "Proses is an operating-systems workbench in the browser that runs schedulers, page tables, file systems and C programs on a simulated kernel, using your own inputs. This chapter shows how to use its topic players, labs, lessons, exercises and challenges alongside the series, where a simulation differs from a real kernel, and how xv6, line by line, shows the same mechanisms in real kernel code."
tags: [operating-systems, proses, simulation, time-sharing, fork, xv6, learning-tools]
series: "Operating Systems"
series_order: 3
teaches: [proses-workbench, topic-player, proses-labs, proses-exercises-and-challenges, os-simulation-vs-real-kernel]
mentions: [time-slicing-intuition, timer-interrupt, round-robin, fcfs, fork, stdio-buffering, scheduler, context-switch, xv6, zombie]
prerequisites: [why-os]
merged_from: []
---

[What an Operating System Does](/why-os#time-slicing) described how one CPU is shared among many programs: each program runs for a short slice, a timer interrupt takes the CPU back, and the kernel hands it to the next program. A description like that is easy to repeat and hard to picture, and the questions that test it ("and with a slice of 3?", "in what order can this program print?") change the whole picture each time they are asked.

Proses is a workbench in the web browser, written by the author of this series, in which every mechanism of an operating-systems course is a small machine that runs on your input one step at a time, with a sentence under every step saying what happened. This chapter shows how to use its topic players, labs, lessons, exercises and challenges, what a simulation cannot tell you, and xv6, line by line, the companion that shows the same mechanisms in a real kernel's source code.

**Prerequisites:** [What an Operating System Does](/why-os) for time slicing, the timer interrupt and user and kernel mode.

## Proses in one page {#what-proses-is}

Open https://proses.jyotiprakash.org on a desktop, a tablet or a phone. There is nothing to install and no account. Proses is a single web page, and your programs, workloads, answers and progress are kept in the browser's own storage; nothing you type is sent anywhere.

Under the page are engines written for teaching: the CPU schedulers of a standard course, page tables of every shape, the page-replacement policies, disk-arm policies, RAID, a file system with a journal, the banker's algorithm, and a C interpreter that runs your programs on a simulated kernel with `fork`, `wait`, pipes, signals and threads. Every operation returns a trace of its steps, and every picture on the screen is drawn from that trace. Runs that involve chance, such as a random schedule, take a visible seed, and the same seed always replays the same run.

The material is organised in the usual order of an operating-systems course, in 18 parts from "What an operating system does" to "Virtual machines and containers". It comes in five kinds:

- **Topics**: 255 topic players, each one mechanism with inputs you can change, a few presets, and a stage that animates it.
- **Labs**: 10 labs, each a machine you configure yourself, starting from one of 155 ready-made setups.
- **Lessons**: 202 short readings with live topic players inside them.
- **Exercises**: 578 exercises that the page checks for you, from multiple choice to drawing a schedule or writing C code.
- **Challenges**: 25 tasks with a story, a target score and hidden test cases.

**Courses** tie these together: one per part, 18 in all, each an ordered path through the part's topics, lessons and exercises with a short note on what to look for at every step.

Figure 1 shows how the chapters of this series connect to Proses and to xv6.

![A box labelled "A chapter of this series" at the top connects to three kinds of link. A Replay button under an example leads to Proses opening the topic or lab with the example's own input. A Practice box after a section leads to lessons, exercises, lab setups and challenges. A Going deeper box leads to xv6, line by line, the mechanism in a real kernel's source. Below, four boxes list what Proses holds: 255 topic players in 18 parts, 10 labs with 155 ready setups, 202 lessons with 578 exercises and 18 courses, and 25 challenges scored on hidden cases.](figures/chapter-links.svg)

*Figure 1. How a chapter links to Proses and to xv6, and what Proses holds.*

## A topic player: three programs share one CPU {#topic-player}

The first topic of part 1, "One CPU, and every program thinks it has its own", is the time-sharing picture from [the last chapter](/why-os#time-slicing). Its input is a list of programs with the number of ticks of CPU time each one needs, and a time slice. A **tick** is the simulation's unit of time; only the relative lengths matter.

Take three programs that are all ready at time 0: A needs 4 ticks, B needs 3 and C needs 5, and the timer interrupts every 2 ticks. The kernel keeps the ready programs in a line, runs the first one, and when the timer goes off moves it to the back of the line if another program is waiting. The player shows the run one step at a time:

1. A runs from 0 to 2, the timer goes off, and A goes to the back of the line.
2. B runs from 2 to 4, and C runs from 4 to 6.
3. A runs from 6 to 8 and finishes its 4 ticks.
4. B runs from 8 to 9 and finishes its 3 ticks, before the next timer interrupt.
5. C runs from 9 to 10, when the timer goes off. No other program is waiting, so the kernel gives the CPU straight back to C, which finishes at 12.

![Top: a timeline from 0 to 12 for a timer every 2 ticks, with timer interrupts marked at 2, 4, 6, 8, 10 and 12. A runs 0 to 2, B 2 to 4, C 4 to 6, A 6 to 8, B 8 to 9, C 9 to 10 and again 10 to 12. A finishes at 8, B at 9, C at 12. Bottom: the same programs with no timer. A runs 0 to 4, B 4 to 7, C 7 to 12.](figures/time-slices.svg)

*Figure 2. The three programs with a timer every 2 ticks (top) and with no timer at all (bottom).*

The last step of the player says what the example is for: "Every program has finished by t = 12. Each one did exactly its own work (A 4, B 3 and C 5 ticks), but on the wall clock A took 8, B took 9 and C took 12: the price of sharing, which no program can see from inside."

<ProsesReplay input="verify/proses/cpu-share.json" label="Replay the three programs in Proses" />

Step 5 deserves a second look. In this topic the timer is a clock that interrupts every 2 ticks of real time, whatever is running. After B finishes at 9, C starts in the middle of a period, so the timer still interrupts it at 10; the kernel finds nothing else ready and resumes C. Nothing in the finishing times shows this interrupt, but the narration and the picture do.

**Using the player.** A topic has inputs, a few presets ("Slices of 1: fine-grained sharing", "One program alone: no illusion needed", "Five programs"). The controls play and pause, step forwards or backwards, scrub through the run with a slider, and change the speed. Beside the stage, the definition panel shows the rule in force with the line in use highlighted, and a list of every step lets you jump straight to one. Before key moments the player can stop and ask you what comes next, and every topic ends with a short quiz. **Share** copies a link that opens the topic with your input, which is what the Replay buttons in this series are.

The keyboard makes stepping fast:

| Key | What it does |
| --- | --- |
| Space | play or pause |
| → and ← | next step, step back |
| Home, End | first step, last step |
| R | play again from the start |
| [ and ] | slower, faster |
| D | show the definition or the list of steps |
| P, Q | predictions on or off, open the quiz |
| ? | list every key |

On a phone the stage comes first, with the sentence under it. Projector mode (Shift+P) enlarges the type for a classroom.

**Problem.** Change the slice in the replayed topic from 2 to 3, but first predict when A, B and C finish.

> [!SOLUTION] Show solution
>
> 1. The timer now goes off at 3, 6, 9 and 12. A runs from 0 to 3 and has 1 tick left.
> 2. B runs from 3 to 6 and finishes exactly when the timer goes off, since it needs 3 ticks.
> 3. C runs from 6 to 9 and has 2 ticks left. A runs from 9 to 10 and finishes.
> 4. C runs from 10 to 12 and finishes; the timer interrupt at 12 finds it already done.
> 5. So A finishes at 10, B at 6 and C at 12. The average finishing time is
>
>    $$
>    \frac{10 + 6 + 12}{3} = \frac{28}{3} \approx 9.3,
>    $$
>
>    against $\frac{8 + 9 + 12}{3} = \frac{29}{3} \approx 9.7$ with a slice of 2.

The last program finishes at 12 for every slice, because the CPU is never idle and, in this topic, switching costs nothing: 4 + 3 + 5 = 12 ticks of work fill the time from 0 to 12 exactly. What the slice changes is who finishes when. [Priority and Round-Robin Scheduling](/priority-and-round-robin-scheduling#quantum) studies that trade-off once switching has a cost.

<Quiz id="q1" />

<Quiz id="q2" />

> [!PROSES] Practice in Proses
> - [One CPU, and every program thinks it has its own](proses:lesson/os-share) is the lesson around this topic, with predictions to answer.
> - [Draw the time-sharing](proses:exercise/os-x-share-chart) asks you to paint such a timeline tick by tick, and the page marks any wrong cell.
> - [Short slices, long slices](proses:exercise/os-x-slices) fills in a table of finishing times for several slices.
> - [Limited direct execution and the timer](proses:topic/p01-lde) shows the mode switches hidden inside each slice.

## Labs: a machine you set up yourself {#labs}

A topic answers one question with a few inputs. A **lab** is a whole machine: you set every parameter, the picture follows, and the lab can be played, paused, stepped either way and scrubbed like a topic, with a sentence for each step and tables and metrics under the stage. Each lab opens with a list of ready-made setups to start from, and a setup you change can be shared as a link or exported, and is kept in the browser.

| Lab | You set up | You watch |
| --- | --- | --- |
| Process | a C program that forks, execs, waits, pipes or signals | its process tree, a timeline per process, the terminal, buffers, descriptors |
| Shell | a small shell in C, finished from a skeleton | every child, pipe and process group as you type lines and press ^C and ^Z |
| Scheduler | jobs with arrival times and bursts, up to four policies | Gantt charts side by side, the queues at every tick, the metrics with their sums |
| Sync | threads in C with locks, condition variables and semaphores | each thread's line, lock owners and queues; a model checker searching every schedule |
| Deadlock | processes, resources, requests and releases | allocation and wait-for graphs, the banker's algorithm row by row |
| Memory | address bits, page size, levels, TLB, table design | each address split, looked up and walked table by table |
| Virtual memory | a reference string, frames, up to three policies | the frames at every reference, each fault and why its victim was chosen |
| Storage | a disk queue, an SSD, a RAID array, an I/O path | the arm moving, pages going stale, a lost disk rebuilt byte by byte |
| File system | block size, inodes, allocation method, journal | which blocks each command changes, and what survives a power cut |
| VM | a guest page table on a host page table, containers | a two-level page walk read by read, namespaces and control groups |

The Scheduler lab shows how a lab differs from a topic. Give it the same three programs as jobs that all arrive at time 0, and ask for two policies side by side: [first come, first served](/process-scheduling#fcfs) (FCFS), in which each job keeps the CPU until it finishes, and round robin with a slice of 2, the time sharing of the previous section. The lab draws both Gantt charts on one time axis and lists, for each job, when it finishes and when it first gets the CPU:

| Job | FCFS: first on CPU | FCFS: finishes | Round robin: first on CPU | Round robin: finishes |
| --- | --- | --- | --- | --- |
| A | 0 | 4 | 0 | 8 |
| B | 4 | 7 | 2 | 9 |
| C | 7 | 12 | 4 | 12 |

<ProsesReplay input="verify/proses/fcfs-vs-rr.json" label="Compare FCFS and round robin in the Scheduler lab" />

Round robin starts every job within 4 ticks, where FCFS makes C wait until 7, but under round robin the jobs finish later on average: $\frac{29}{3} \approx 9.7$ ticks against $\frac{23}{3} \approx 7.7$. This tension between a quick first response and an early finish is the subject of [CPU Scheduling Basics](/process-scheduling), which [defines these measures properly](/process-scheduling#metrics) as response time and turnaround time.

The lab and the topic agree on every finishing time, although they model the timer differently. In the lab a job's slice starts when it is dispatched, so C's slice, begun at 9, runs out at 11, and the lab renews it because nothing else is ready. In the topic the timer is a periodic clock and interrupts C at 10. Neither interruption changes a finishing time. Each tool states its own rules, such as how ties are broken and when a slice starts, in its definition panel. When a later chapter uses a different convention from Proses, it says so and compares only the numbers on which both agree.

The Memory lab and the File-system lab work in the same way on other parts of the course. In the Memory lab you choose the address size, the page size and the number of levels, type an address and watch it split into fields and walk the page table one level at a time, with every memory access counted. In the File-system lab you type commands such as `create`, `write` and `unlink` and watch exactly which disk blocks each one changes; you can then cut the power between two writes and see what the journal recovers.

<Quiz id="q3" />

## The Process lab: a C program on a simulated kernel {#process-lab}

The Process lab runs C programs that you write. The C is interpreted inside the page on byte-addressed memory, one memory per process, so pointers, arrays and structs behave as in compiled C, and a mistake such as reading past the end of an array or using freed memory stops the program at the line that did it, with an explanation. Calls such as `fork`, `wait`, `pipe` and `printf` go to a simulated kernel that draws everything it does.

The program below uses `fork`, which [fork, exec, wait and Shell Plumbing](/processes-creating-processes#fork) teaches in full. For now, three facts are enough. `fork` makes a copy of the running process, and both copies continue from the point where `fork` returns. In the new copy, the **child**, it returns 0, and in the original, the **parent**, it returns the child's process number, so the `if` sends the two copies down different paths. `wait` makes the parent block until its child has exited.

```c title="order.c"
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void)
{
    if (fork() == 0) {
        printf("child\n");
        return 0;
    }
    printf("parent\n");
    wait(NULL);
    printf("done\n");
    return 0;
}
```

After the `fork`, two processes are ready to run, and the kernel decides which runs first. If the parent goes first, it prints `parent` and blocks in `wait`; then the child prints `child` and exits, and the parent wakes up and prints `done`. If the child goes first, `child` comes before `parent`. The `wait` guarantees only that `done` comes last.

The lab lets you choose who runs next: you click a ready process yourself, or a policy decides (run each process until it blocks, round robin, or random choices from a seed). For a small program like this one, it also lists **every output the program can print**, each with the schedule that produces it. For `order.c` with its output going to a terminal, the list has two entries:

```text
parent        child
child         parent
done          done
```

<ProsesReplay input="verify/proses/fork-order-tty.json" label="Open order.c in the Process lab" />

![The Process lab at step 5 of 11 for order.c: the process tree with init (pid 1), pid 100 blocked in wait and pid 101 running at line 8; a process table with the same states; a timeline with one lane per process; the terminal showing "parent" printed by 100 and "child" printed by 101; and the sentence "Process 101 calls printf at line 8: the newline flushes its line-buffered stdout, so child reaches the terminal."](figures/proses-fork-order.png)

*Figure 3. The Process lab running order.c, at the step where the child prints. The parent, pid 100, is blocked in wait.*

**Where the output goes changes the answer.** The C library does not hand every `printf` to the kernel at once. It collects output in a buffer inside the process and writes the buffer out with one system call. When the output goes to a terminal, the buffer is written at every newline. When it goes to a pipe or a file, it is written only when the buffer fills, when the program calls `fflush`, or when the process exits normally, by returning from `main` or calling `exit`; a process that ends with `_exit` or is killed by a signal loses whatever is still in its buffer.

Redirect the output of `order.c` into a file, and the parent's `parent` line waits in its buffer until the parent exits, which happens after the child has exited, because of the `wait`. Whichever process runs first, the file therefore holds `child`, `parent`, `done`, and only one output is possible. The lab has a switch for this, "stdout is a terminal", and with it turned off its list of outputs shrinks to that single entry. Figure 4 sets out all four combinations.

<ProsesReplay input="verify/proses/fork-order-pipe.json" label="Open order.c with its output going to a pipe" />

![A grid with two rows and two columns. Rows: the parent's printf runs first, or the child's printf runs first. Columns: stdout is a terminal, or a pipe or file. On a terminal the rows print parent, child, done and child, parent, done: two outputs. Into a pipe both rows print child, parent, done: one output, because each line waits in its process's buffer until that process exits.](figures/fork-outputs.svg)

*Figure 4. The two possible schedules of order.c, with its output going to a terminal and to a pipe.*

A program that prints in a different order when its output is redirected to a file is a classic interview question, and the answer is this buffer, which the Process lab draws under the terminal. [Buffered output is copied too](/processes-creating-processes#buffering) takes it further with `fork`.

> [!REALRUN] On a real machine
> `order.c` was compiled with gcc and run 1000 times on an Intel i9-13900K (32 hardware threads) under Linux, first with its output going to a terminal and then into a pipe:
>
> ```text
> stdout a terminal:  999  parent child done
>                       1  child parent done
> stdout a pipe:     1000  child parent done
> ```
>
> On the terminal, the parent printed first in 999 of the 1000 runs. When `fork` returns, the parent is already running, while the child must first be placed on a CPU and started, so the parent usually reaches its `printf` first. The single run in which the child won shows that the other order is possible, as the Process lab says. Into a pipe, all 1000 runs gave the single output that buffering allows.

Real runs and the lab answer different questions. A thousand real runs show which outputs are likely on one machine under its current load; the lab's list shows which outputs are possible at all. A program whose correctness depends on the parent printing first would pass almost every test on this machine and still be wrong.

<Quiz id="q4" />

<Quiz id="q5" />

> [!PROSES] Practice in Proses
> - [Every order a program can print in](proses:topic/p02-orders) enumerates the outputs of small fork programs, including one with no `wait` at all.
> - [Why a printf can print twice](proses:topic/p02-stdio) switches the output between a terminal and a pipe and watches the buffers.
> - [printf before fork](proses:setup/process/3) is a Process lab setup with a line that is still in the buffer when `fork` copies the process.
> - [Two copies of beans](proses:exercise/proc-x-beans) asks you to list every output of a fork program, and checks your list.

## Lessons, exercises and courses {#learn}

The **Learn** page gathers the reading and the practice, organised by part and chapter.

**Lessons.** A lesson is a short reading, from about 5 to 10 minutes, with a live topic player inside it, a few predictions to answer before the player shows the result, and links to the exercises that follow. There are 202 lessons, a few for each chapter of each part.

**Exercises.** The 578 exercises are checked by the page, and come in eighteen kinds. Most ask for a choice (149) or a number (148), or ask you to fill in a table (89). Others ask for the work an operating-systems course expects you to do by hand: list every output of a fork program (39), write C code (39), paint a Gantt chart and give its metrics (20), trace semaphore values, find a cycle in a graph, find a safe sequence for the banker's algorithm, order disk requests, draw a process tree, walk an inode to byte N, fill in a page-replacement table, compute a RAID parity block, split an address or walk a page table. A C exercise runs your code on the simulated kernel against tests with several seeds, and a concurrent one is also searched by the model checker for a schedule that breaks it. Every exercise has three hints, and the third is a worked answer, so a wrong answer always ends in an explanation.

**Courses.** A course is the guided path through one part: an ordered list of its topics, lessons and exercises, each step with a short note on what to look for. The course for part 1, for example, has 28 steps, starting with the lesson on sharing one CPU, the topic from the previous section and the exercise in which you draw the time-sharing yourself. Learn keeps your progress through every lesson, exercise and course in the browser.

A good routine with this series: read a section, work its examples by hand, check them step by step with the Replay buttons, then do the Practice in Proses picks.

## Challenges {#challenges}

A challenge is a small design problem with a story, a score to beat and limits on what you may use. There are 25 of six kinds:

- tune a scheduler (5),
- finish a shell that passes the job-control tests (5),
- write a synchronisation solution that the model checker cannot break (8),
- write a C program that passes hidden tests (2),
- design a page table within a memory budget (2),
- schedule a disk within a budget of arm movement (3).

A submission is scored on hidden test cases that you never see, so tuning your answer to the sample workload is not enough. Challenges that run C are checked in the background, with a Cancel button, so the page stays responsive during a long check. Your attempts and best scores stay in the browser.

The challenge of part 1, "Set the timer", continues this chapter. A school's old server runs students' editors, which need the CPU for a moment after each key press, next to long compile jobs. You are writing the kernel's boot code and decide whether to program the timer at all, and if so, how often it interrupts. The score is the mean response time plus a quarter of the mean turnaround time over six hidden workloads of six jobs each, every context switch costing 1 tick, and the target is 22 ticks. With no timer, an editor that arrives behind a compile job waits for all of it; with a timer every tick, half the machine's time goes into switching. The best period lies in between, and you find it by experiment.

<Quiz id="q6" />

> [!PROSES] Practice in Proses
> - [Set the timer](proses:challenge/os-ch-timer) is the challenge above: choose no timer or a period, and beat 22 ticks on the hidden workloads.
> - [The help desk](proses:challenge/cpu-ch-desk) tunes a scheduler for a help desk, after the scheduling chapters.
> - [What an operating system does](proses:course/os-course) walks through all of part 1 in 28 steps.

## A simulation and a real kernel {#simulation-vs-real-kernel}

Proses is a model, and a model leaves things out on purpose. What it leaves out decides which questions it can answer.

**What Proses keeps.** The rules of each mechanism are implemented exactly: the order in which a scheduler picks jobs, the fields of a page-table entry, the steps of a page walk, the blocks a file-system command writes, the buffering rules of `stdout`, and the semantics of `fork`, `wait`, pipes and signals that C programs rely on. For these, a step-by-step run in Proses is the same computation you would do by hand, and its answers are exact.

**What Proses simplifies.**

- Time comes in whole ticks, and a context switch costs whatever the setup says, often nothing. A real switch takes a few microseconds and has hidden costs, such as caches and the TLB filling again with the new process's data.
- The simulated kernel implements the calls a student program makes. It has no device drivers, no real memory sizes and no other programs competing for the machine.
- Who runs next is chosen by you, by a stated policy or by a seed. A real kernel decides with its own policy, its own timing and the state of every core, and you cannot choose.
- The common kinds of undefined behaviour in C, such as an out-of-bounds access, use after free or an uninitialised read, stop the program in Proses with an explanation, and signed overflow is flagged with a warning. Natively, the same program may run to the end with plausible output and still be wrong.

**How the simulation is checked.** The engines are tested against reality. More than a hundred C programs with fork trees, zombies, buffering, pipes, redirection, signals and threads are compiled and run natively many times, and every output a real run prints must be one of the outputs Proses lists for that program, while a program with only one possible output must print exactly what the native run prints. The schedulers, the page-replacement policies, the banker's algorithm and the disk-arm policies are each checked against a second implementation written separately.

**Possible against likely.** These two kinds of answer fit together, as the real runs of order.c in the Process lab section showed. Proses enumerates what can happen under every schedule; a real machine samples what does happen, mostly the same thing many times over. Use Proses to find every case and see why it happens, and real runs to learn which case is common and how long things take; the later chapters measure speeds on real machines.

<Quiz id="q7" />

## xv6, line by line {#xv6}

Proses shows mechanisms; it does not show how a real kernel's code implements them. For that, the series uses **xv6**, a small Unix-like teaching kernel from MIT, a re-implementation of Sixth Edition Unix that now runs on the RISC-V processor in the QEMU emulator. It has a real boot sequence, processes with `fork`, `exec`, `wait` and `exit`, a round-robin scheduler, page tables, locks, a file system with a log for crash recovery, pipes and a shell, in code small enough to read completely.

**xv6, line by line** (https://xv6.jyotiprakash.org) is the companion website to xv6, by the author of this series. It presents all 83 source files of xv6 with an annotation on every non-blank line. Every name is cross-referenced: point at a function to see what it is, click to jump to its definition, or list every use. Its 52 guided tours each follow one path through the kernel in the order the CPU executes it, such as a system call from the trap instruction to the return, the timer tick that ends a time slice, `fork`, or crash recovery from the log, and they show the machine's state at every step as recorded from xv6 running under a debugger. It also has 500 self-checking questions and 25 labs that extend the kernel, for example with copy-on-write `fork` or a stride scheduler.

The site follows the current xv6 for RISC-V, which differs in a few names from older textbooks and courses. The kernel functions behind the system calls are called `kfork`, `kexec`, `kexit` and `kwait`; sleeping is split into `sleep_prepare` and `sleep`; and `fork` copies the parent's memory at once, because stock xv6 has no copy-on-write.

In this series, xv6 appears only inside Going deeper boxes, as small links to the exact function or line, where a mechanism has a clear implementation in xv6; the first two chapters already used a few. The box below is one example: the time slice of the topic player, in real code, along the path that [the timer section](/why-os#timer-interrupt) of the last chapter sketched.

> [!DEEPER] Going deeper: the time slice in xv6
>
> The xv6 timer is periodic, like the clock in the topic player. The handler [clockintr](xv6:kernel/trap.c#clockintr) counts the tick and programs the next interrupt; the comment in the source puts the interval at about a tenth of a second on QEMU. When the interrupt arrives while a user program is running, the CPU traps into the kernel at [usertrap](xv6:kernel/trap.c#usertrap), which recognises the timer (`which_dev == 2`) and calls [yield](xv6:kernel/proc.c#yield). `yield` marks the process runnable and switches to the per-CPU scheduler thread.
>
> The loop in [scheduler()](xv6:kernel/proc.c#scheduler) walks the process table in order and runs every process it finds runnable, so the processes take turns in table order: [round robin](/priority-and-round-robin-scheduling#round-robin) with the timer period as the slice. When only one process is runnable, the loop picks the same process again, which is step 5 of the topic, C resumed at 10. The site's [timer tick](xv6:concept/timer-interrupt) page is the place to start reading this path.

<Quiz id="q8" />

## A last exercise: no wait at all {#last-exercise}

**Problem.** Remove the `wait` from `order.c`:

```c title="nowait.c"
#include <stdio.h>
#include <unistd.h>

int main(void)
{
    if (fork() == 0) {
        printf("child\n");
        return 0;
    }
    printf("parent\n");
    printf("done\n");
    return 0;
}
```

How many different outputs can it print to a terminal, and how many into a pipe? Work it out, then check your answer with the Process lab's list of outputs.

> [!SOLUTION] Show solution
>
> 1. On a terminal every line appears when its `printf` runs. The parent prints `parent` before `done`, and the child's single line can fall before, between or after them:
>
>    $$
>    \begin{aligned}
>    &\texttt{child parent done},\\
>    &\texttt{parent child done},\\
>    &\texttt{parent done child}.
>    \end{aligned}
>    $$
>
>    That makes 3 outputs.
> 2. Into a pipe, each process's lines leave its buffer only when it exits. The parent's two lines come out together, so the only question is which process exits first: `child parent done` or `parent done child`. That makes 2 outputs.
> 3. Without the `wait`, the parent may exit before the child, so `done` no longer marks the end of the program.

> [!REALRUN] On a real machine
>
> Run 1000 times into a pipe on the same machine, `nowait.c` printed `parent done child` every time. The other output never appeared, although the Process lab shows that it can.

The next chapter, [Kinds of Operating Systems](/the-mandatory-multis), follows how operating systems grew from batch systems to time-sharing, the step that made the timer interrupt of this chapter necessary.
