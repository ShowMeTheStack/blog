---
title: "Scheduling with I/O Bursts and More Than One CPU"
slug: "scheduling-with-io-and-multiple-cpus"
date: "2024-01-30T06:31:18.009Z"
updated: "2026-12-13"
description: "Real processes alternate between CPU bursts and I/O bursts, and real machines have several CPUs. This chapter schedules multi-burst processes by hand under FCFS, SJF, SRTF and round robin, then adds a second CPU and a single I/O device, and explains how multiprocessor schedulers use shared or per-CPU ready queues."
tags: [operating-systems, cpu-scheduling, io-bursts, multiprocessor-scheduling, srtf, gantt-chart, processor-affinity, load-balancing]
series: "Operating Systems"
series_order: 12
teaches: [cpu-io-burst-cycle, scheduling-with-io, multiprocessor-scheduling, per-cpu-queues, srtf-multi-burst]
mentions: [fcfs, sjf, srtf, round-robin, gantt-chart, cpu-utilization, cpu-bound, io-bound, processor-affinity, load-balancing, push-pull-migration, symmetric-multiprocessing, numa, hardware-threads, exponential-averaging, bottleneck, starvation]
prerequisites: [process-scheduling, priority-and-round-robin-scheduling]
merged_from: [advanced-process-scheduling-exercises]
---

Until now every process in our examples used the CPU once and left. Real processes compute, wait for a disk or the network, and compute again. While one waits for I/O another can use the CPU, and this overlap is the point of [multiprogramming](/process-scheduling#three-schedulers). This chapter schedules such processes by hand, adds a second CPU, makes the processes share one I/O device, and then looks at how real multiprocessor schedulers organise their ready queues. One set of four processes runs through most of the chapter, so each change in the numbers comes from a change in the rules.

**Prerequisites:** [CPU scheduling basics](/process-scheduling) for Gantt charts, the metrics, FCFS, SJF and SRTF, and [priority and round-robin scheduling](/priority-and-round-robin-scheduling) for round robin and its queue tie rule.

## Reading a problem with I/O bursts {#reading-io-problems}

A process alternates between **CPU bursts**, stretches of computation, and **I/O bursts**, in which it is blocked waiting for a device. This is the **CPU–I/O burst cycle**. It starts and ends with a CPU burst, because a process must run to issue a request and to exit. As [CPU scheduling basics](/process-scheduling#when-scheduler-runs) noted, real systems show many short CPU bursts and few long ones: an I/O-bound process such as an editor has many short bursts, a CPU-bound one such as a compiler a few long ones.

A problem lists the bursts in order. "P1 arrives at 0 with bursts 5, 4, 2" means CPU for 5 units, then I/O for 4, then CPU for 2, after which P1 ends. A process with $k$ CPU bursts has $k - 1$ I/O bursts between them, and a single burst such as "P3: 4" means no I/O.

**Rules.** Exam problems differ in details, so the rules come first.

1. **Unlimited I/O.** Until the section on [a single I/O device](#io-device), every process can do I/O at the same time without waiting for a device. I/O does not need the CPU, which is then free for someone else.
2. **Returning from I/O.** When an I/O burst ends, the process joins the ready queue like a new arrival.
3. **Simultaneous events.** Processes joining the ready queue at the same instant go in three groups: new arrivals, then returns from I/O, then [a process whose quantum just ended](/priority-and-round-robin-scheduling#rr-tie-rule). Inside a group, table order decides.
4. **Ties.** SJF and SRTF prefer [the process that joined the ready queue first](/priority-and-round-robin-scheduling#priority-ties), and SRTF preempts only for a strictly shorter newcomer.

**Metrics.** Waiting time is time spent in the ready queue. A process doing I/O is working, so waiting subtracts both its CPU time and its I/O time, each totalled over all bursts:

$$
\begin{aligned}
\text{turnaround} &= \text{finish} - \text{arrival}\\
\text{waiting} &= \text{turnaround} - \text{CPU} - \text{I/O}\\
\text{response} &= \text{first run} - \text{arrival}
\end{aligned}
$$

Every unit of turnaround is spent running, doing I/O or waiting, so **turnaround = CPU + I/O + waiting** for every process. This identity catches most mistakes in a hand-drawn schedule. **CPU utilization** is busy CPU time divided by available CPU time, counted from 0 until the last process finishes and multiplied by the number of CPUs.

## A first example {#first-example}

P1 arrives at 0 with bursts 2, 3, 2, and P2 arrives at 1 with bursts 3, 2, 1. The algorithm is FCFS.

- P1 runs from 0 to 2, then does I/O from 2 to 5.
- P2 gets the CPU at 2, runs from 2 to 5, then does I/O from 5 to 7.
- At 5, P1 is back and runs from 5 to 7, finishing. At 7, P2 is back and runs from 7 to 8.

![Top: the bursts each process asks for. P1 arrives at 0 and needs CPU 2, I/O 3, CPU 2. P2 arrives at 1 and needs CPU 3, I/O 2, CPU 1. Bottom: the FCFS schedule on one CPU with unlimited I/O. CPU row: P1 0 to 2, P2 2 to 5, P1 5 to 7, P2 7 to 8. I/O row: P1 2 to 5, P2 5 to 7.](figures/first-example.svg)

*Figure 1. Reading the bursts, and the FCFS chart with a row for the CPU and a row for I/O.*

The I/O row is new. From 2 to 5, P1 does I/O while P2 computes, so the CPU is never idle and utilization is $8/8 = 100\%$. Running every burst one after another would take $7 + 6 = 13$ units.

| | arrival | CPU | I/O | finish | turnaround | waiting | response |
|:--|--:|--:|--:|--:|--:|--:|--:|
| P1 | 0 | 4 | 3 | 7 | 7 | 0 | 0 |
| P2 | 1 | 4 | 2 | 8 | 7 | 1 | 1 |

For P2, $7 - 4 - 2 = 1$: it waited from 1 to 2. The averages are 7 for turnaround, 0.5 for waiting and 0.5 for response.

<ProsesReplay input="verify/proses/first-example.json" label="Replay this FCFS schedule in Proses" />

<Quiz id="q1" />

## Four schedulers on one workload {#four-schedulers}

The running example has four processes. P1 and P2 have two CPU bursts each, P3 has one burst and no I/O, and P4 is short and I/O-heavy.

| | arrival | bursts | total CPU | total I/O |
|:--|--:|:--|--:|--:|
| P1 | 0 | 5, 4, 2 | 7 | 4 |
| P2 | 1 | 2, 3, 3 | 5 | 3 |
| P3 | 2 | 4 | 4 | 0 |
| P4 | 3 | 1, 2, 1 | 2 | 2 |

The CPU work adds up to $7 + 5 + 4 + 2 = 18$ units. Figure 2 shows all four schedules.

![Four Gantt charts on one time axis from 0 to 20, each with a CPU row and I/O rows. FCFS: CPU P1 0 to 5, P2 5 to 7, P3 7 to 11, P4 11 to 12, P1 12 to 14, P2 14 to 17, P4 17 to 18; I/O P1 5 to 9, P2 7 to 10, P4 12 to 14. SJF: CPU P1 0 to 5, P4 5 to 6, P2 6 to 8, P4 8 to 9, P1 9 to 11, P2 11 to 14, P3 14 to 18; I/O P1 5 to 9, P4 6 to 8, P2 8 to 11. SRTF: CPU P1 0 to 1, P2 1 to 3, P4 3 to 4, P1 4 to 6, P4 6 to 7, P1 7 to 9, P2 9 to 12, P3 12 to 13, P1 13 to 15, P3 15 to 18; I/O P2 3 to 6, P4 4 to 6, P1 9 to 13. Round robin with q = 2: CPU P1 0 to 2, P2 2 to 4, P3 4 to 6, P1 6 to 8, P4 8 to 9, P3 9 to 11, P2 11 to 13, P1 13 to 14, P4 14 to 15, P2 15 to 16, idle 16 to 18, P1 18 to 20; I/O P2 4 to 7, P4 9 to 11, P1 14 to 18.](figures/four-algorithms.svg)

*Figure 2. The running example under four schedulers. When two processes do I/O at once, the I/O row splits into lanes.*

### FCFS {#fcfs-io}

FCFS is non-preemptive, and the queue order comes from arrivals and returns from I/O.

- P1 runs from 0 to 5 while the others arrive, then does I/O from 5 to 9.
- P2 runs from 5 to 7 and does I/O from 7 to 10, overlapping P1's I/O.
- P3 runs from 7 to 11. P1 returned at 9 and P2 at 10, so the queue is now P4, P1, P2.
- P4 runs from 11 to 12 (I/O until 14), P1 from 12 to 14, P2 from 14 to 17 and P4 from 17 to 18.

| | finish | turnaround | waiting | response |
|:--|--:|--:|--:|--:|
| P1 | 14 | 14 | 3 | 0 |
| P2 | 17 | 16 | 8 | 4 |
| P3 | 11 | 9 | 5 | 5 |
| P4 | 18 | 15 | 11 | 8 |

For P4, $15 - 2 - 2 = 11$. The averages are 13.5, 6.75 and 4.25.

### SJF looks only at the next burst {#sjf-io}

Non-preemptive SJF picks the ready process with the shortest **next CPU burst** and ignores the rest of the job; a scheduler that predicts bursts can at best predict the next one.

**Problem.** Schedule the running example with non-preemptive SJF.

> [!SOLUTION] Show solution
>
> 1. P1 is alone at 0 and runs from 0 to 5.
> 2. At 5 the next bursts are P2: 2, P3: 4, P4: 1. P4 runs from 5 to 6 (I/O 6 to 8).
> 3. At 6, P2 (2) beats P3 (4) and runs from 6 to 8 (I/O 8 to 11).
> 4. P4 is back at 8 with 1 and runs from 8 to 9. P1 is back at 9 with 2 and runs from 9 to 11.
> 5. P2 is back at 11 with 3, still shorter than P3, and runs from 11 to 14. P3 runs from 14 to 18.
> 6. The results:
>
>     | | finish | turnaround | waiting | response |
>     |:--|--:|--:|--:|--:|
>     | P1 | 11 | 11 | 0 | 0 |
>     | P2 | 14 | 13 | 5 | 5 |
>     | P3 | 18 | 16 | 12 | 12 |
>     | P4 | 9 | 6 | 2 | 2 |
>
>     The averages are 11.5, 4.75 and 4.75.

P3 needed only 4 units in all, less than P1 or P2, yet it ran last and waited 12: whenever the CPU came free, someone had a shorter next burst. That is how [starvation](/priority-and-round-robin-scheduling#starvation-aging) begins.

### SRTF: returns from I/O can preempt {#srtf-io}

SRTF compares the time left in each **current** CPU burst, and it reconsiders at every arrival and every return from I/O.

- P1 runs from 0 to 1. P2 arrives needing 2 against P1's 4, preempts, runs from 1 to 3 and does I/O from 3 to 6.
- At 3, P4 (1) beats P1 (4) and P3 (4), runs from 3 to 4 and does I/O from 4 to 6.
- At 4, P1 and P3 tie at 4. P1 joined the queue first, at 1, so it runs.
- At 6, P2 and P4 return. P4 needs 1 against P1's 2, preempts, and runs from 6 to 7.
- P1 runs from 7 to 9 (I/O 9 to 13), and P2 from 9 to 12. P3 starts at 12.
- At 13, P1 returns needing 2 against P3's 3, preempts and runs from 13 to 15. P3 finishes from 15 to 18.

| | finish | turnaround | waiting | response |
|:--|--:|--:|--:|--:|
| P1 | 15 | 15 | 4 | 0 |
| P2 | 12 | 11 | 3 | 0 |
| P3 | 18 | 16 | 12 | 10 |
| P4 | 7 | 4 | 0 | 0 |

Twice a return from I/O preempted the running process, P4 at 6 and P1 at 13. The averages are 11.5 and 4.75, the same as SJF here, while the average response falls to 2.5 because P2 ran the moment it arrived.

<ProsesReplay input="verify/proses/srtf-io.json" label="Replay the SRTF schedule in Proses" />

### Round robin with q = 2 {#rr-io}

Each turn lasts at most 2 units, and a process back from I/O starts a fresh quantum. The queue needs careful bookkeeping.

**Problem.** Schedule the running example with round robin and $q = 2$.

> [!SOLUTION] Show solution
>
> 1. P1 runs from 0 to 2. Its quantum ends as P3 arrives; arrivals go first, so the queue is P2, P3, P1.
> 2. P2 runs from 2 to 4, completing its first burst (I/O 4 to 7). With P4 (arrived at 3) the queue is P3, P1, P4.
> 3. P3 runs from 4 to 6, and the queue becomes P1, P4, P3.
> 4. P1 runs from 6 to 8 and has 1 unit left. P2 returned at 7, so the queue is P4, P3, P2, P1.
> 5. P4 runs from 8 to 9 (I/O 9 to 11), and P3 from 9 to 11, finishing.
> 6. P2 runs from 11 to 13 and has 1 left. P1 runs from 13 to 14 and starts I/O (14 to 18).
> 7. P4 runs from 14 to 15 and P2 from 15 to 16, both finishing.
> 8. The CPU is idle from 16 to 18 with P1 in I/O and nobody else left. P1 runs from 18 to 20.
> 9. The results:
>
>     | | finish | turnaround | waiting | response |
>     |:--|--:|--:|--:|--:|
>     | P1 | 20 | 20 | 9 | 0 |
>     | P2 | 16 | 15 | 7 | 1 |
>     | P3 | 11 | 9 | 5 | 2 |
>     | P4 | 15 | 12 | 8 | 5 |
>
>     The averages are 14, 7.25 and 2.

Round robin cut P1's first burst into pieces, so its I/O started last and P1 finished alone, with nothing to overlap it.

<ProsesReplay input="verify/proses/rr-io.json" label="Replay round robin with q = 2 in Proses" />

### Comparing the four {#compare-four}

| algorithm | avg turnaround | avg waiting | avg response | CPU utilization |
|:--|--:|--:|--:|--:|
| FCFS | 13.5 | 6.75 | 4.25 | 100% |
| SJF | 11.5 | 4.75 | 4.75 | 100% |
| SRTF | 11.5 | 4.75 | 2.5 | 100% |
| RR, q = 2 | 14 | 7.25 | 2 | 90% |

Round robin keeps the CPU busy for 18 of 20 units, $18/20 = 90\%$, so the batch ends 2 units later. It wins on response and loses on turnaround and utilization. With I/O, the order of the CPU bursts decides when the I/O bursts start, and so how much computation and I/O overlap.

> [!PROSES] Practice in Proses
> - [CPU bursts and I/O bursts](proses:topic/sch-bursts) lets you type a workload with I/O bursts and switch between FCFS, SJF, SRTF and round robin.
> - [Computing, then waiting](proses:lesson/cpu-bursts) explains the burst cycle with short checks on the way.
> - [FCFS with I/O](proses:exercise/cpu-x-fcfs-io) has you paint an FCFS chart tick by tick and checks every square.

<Quiz id="q2" />

## When every process is doing I/O {#idle-cpu}

The CPU can be idle while work remains. P1 and P2 arrive at 0; P1 has bursts 2, 5, 1 and P2 has bursts 1, 4, 2. Under FCFS, P1 runs from 0 to 2 (I/O 2 to 7) and P2 from 2 to 3 (I/O 3 to 7). From 3 to 7 both are in I/O and the CPU has nothing to run; the chart must show this idle stretch. At 7 both return together, in the same group, so table order decides: P1 runs from 7 to 8 and P2 from 8 to 10.

The CPU is busy 6 of 10 units, a utilization of $6/10 = 60\%$. P2 waited from 0 to 2 and from 7 to 8, 3 units, and the identity holds:

$$
\begin{aligned}
\text{turnaround}_{P2} &= 10 - 0 = 10\\
&= 3 + 4 + 3 .
\end{aligned}
$$

State the rule for simultaneous returns in an answer, because here it decides who finishes first.

<ProsesReplay input="verify/proses/idle-cpu.json" label="Replay the idle stretch in Proses" />

<Quiz id="q3" />

## Two CPUs sharing one ready queue {#two-cpus}

Give the same four processes two CPUs, with I/O still unlimited. Three new rules are needed.

- **One shared ready queue.** A process may run on either CPU and may switch CPUs between bursts.
- **Both CPUs free at once.** CPU 1 takes the process the algorithm picks first, CPU 2 the next.
- **Preemption.** A newcomer takes a free CPU if there is one. Otherwise it replaces the worst running process by the algorithm's measure (for SRTF, the one with the most time left), and only if it is strictly better.

The chart now has one row per CPU.

### FCFS on two CPUs {#fcfs-two}

**Problem.** Schedule the running example with FCFS on two CPUs.

> [!SOLUTION] Show solution
>
> 1. P1 runs on CPU 1 from 0 to 5. CPU 2 is idle until P2 arrives at 1 and runs from 1 to 3 (I/O 3 to 6).
> 2. At 3, CPU 2 takes P3, which arrived before P4, and runs it from 3 to 7.
> 3. At 5, CPU 1 runs P4 from 5 to 6 (I/O 6 to 8). P1 does I/O from 5 to 9.
> 4. At 6, P2 returns and runs on CPU 1 from 6 to 9.
> 5. CPU 2 is idle from 7 to 8, then runs P4, back from I/O, from 8 to 9.
> 6. At 9, P1 returns and runs on CPU 1 from 9 to 11. CPU 2 is idle from 9 to 11.
> 7. The results:
>
>     | | finish | turnaround | waiting | response |
>     |:--|--:|--:|--:|--:|
>     | P1 | 11 | 11 | 0 | 0 |
>     | P2 | 9 | 8 | 0 | 0 |
>     | P3 | 7 | 5 | 1 | 1 |
>     | P4 | 9 | 6 | 2 | 2 |
>
>     The averages are 7.5, 0.75 and 0.75.

The average waiting time falls from 6.75 on one CPU to 0.75. The CPUs are busy for only 18 of $2 \times 11 = 22$ available units, about 82%, because there is not enough work to keep two CPUs busy.

### SRTF on two CPUs {#srtf-two}

- P1 runs on CPU 1 from 0 to 5, and P2 on CPU 2 from 1 to 3.
- At 2, P3 arrives needing 4. P1 has 3 left and P2 has 1, so P3 waits.
- At 3, P2 starts I/O (3 to 6) and P4 arrives needing 1. CPU 2 is free, so P4 runs there from 3 to 4 (I/O 4 to 6). P3 follows on CPU 2 from 4 to 8.
- At 5, P1 starts I/O (5 to 9). The queue is empty, so CPU 1 is idle from 5 to 6.
- At 6, P2 (3) and P4 (1) return. P4 takes CPU 1 from 6 to 7. P2 cannot preempt P3, which has only 2 left, so P2 runs on CPU 1 from 7 to 10.
- P1 returns at 9 and runs on CPU 2, idle since 8, from 9 to 11.

| | finish | turnaround | waiting | response |
|:--|--:|--:|--:|--:|
| P1 | 11 | 11 | 0 | 0 |
| P2 | 10 | 9 | 1 | 0 |
| P3 | 8 | 6 | 2 | 2 |
| P4 | 7 | 4 | 0 | 0 |

The averages are 7.5, 0.75 and 0.5. On one CPU, SRTF preempted three times, at 1, 6 and 13. On two CPUs it never preempts: each newcomer either finds a free CPU, as P4 did at 3 and at 6, or is not shorter than the processes running.

> [!PROSES] Practice in Proses
> - [One queue or one per core](proses:topic/mc-queues) runs a workload with I/O on two to four cores; choose the "A shared queue, two cores" preset (it opens on per-core queues) and watch the queue. Each core runs round robin, so only the queue idea carries over from SRTF.
> - [Two cores, one shared queue](proses:exercise/mrt-x-shared-chart) has you chart a small workload on two cores with one ready queue; it uses round robin, not SRTF, so only the queue idea carries over.

<Quiz id="q4" />

## A single I/O device with its own queue {#io-device}

Now one I/O device serves one process at a time. A process that finds it busy joins an **I/O queue**, served first come, first served, where it uses neither the CPU nor the device. A device freed at time $t$ serves the next request at $t$. Turnaround now splits four ways:

$$
\begin{aligned}
\text{turnaround} = {}&\text{CPU} + \text{I/O}\\
&+ \text{ready wait}\\
&+ \text{I/O-queue wait}
\end{aligned}
$$

### FCFS, one CPU, one device {#fcfs-device}

The CPU schedule is the same as with unlimited I/O. P1 holds the device from 5 to 9, so P2, which wants it at 7, waits in the I/O queue until 9 and uses it from 9 to 12. P4 asks at 12, exactly when the device comes free, and does not wait.

The finish times stay 14, 17, 11 and 18, so the average turnaround stays 13.5 and the response times do not change. P2's turnaround of 16 now reads $5 + 3 + 6 + 2$: 2 of its 8 waiting units moved to the I/O queue. The average ready wait falls from 6.75 to 6.25, and the average I/O-queue wait is 0.5.

### SRTF, two CPUs, one device {#srtf-device}

This is the hardest case. It starts like SRTF on two CPUs.

- P1 runs on CPU 1 from 0 to 5. P2 runs on CPU 2 from 1 to 3 and holds the device from 3 to 6.
- P4 runs on CPU 2 from 3 to 4, then P3 from 4 to 8.
- At 4, P4 wants the device and joins the I/O queue. At 5, P1 joins behind it, and CPU 1 is idle from 5 to 6.
- At 6, P2 returns and runs on CPU 1 from 6 to 9. P4 gets the device from 6 to 8.
- At 8, P4 returns and runs on CPU 2 from 8 to 9. P1 gets the device from 8 to 12, after waiting 3 units.
- CPU 1 is idle from 9 to 12 and CPU 2 from 9 to 14. P1 returns at 12 and runs on CPU 1 from 12 to 14.

![Two Gantt charts on a time axis from 0 to 14. Top, SRTF on two CPUs with unlimited I/O: CPU 1 runs P1 0 to 5, is idle 5 to 6, runs P4 6 to 7 and P2 7 to 10; CPU 2 is idle 0 to 1, runs P2 1 to 3, P4 3 to 4, P3 4 to 8, is idle 8 to 9 and runs P1 9 to 11; I/O lanes show P2 3 to 6, P4 4 to 6 and P1 5 to 9. Bottom, one device: CPU 1 runs P1 0 to 5, is idle 5 to 6, runs P2 6 to 9, is idle 9 to 12 and runs P1 12 to 14; CPU 2 is idle 0 to 1, runs P2 1 to 3, P4 3 to 4, P3 4 to 8, P4 8 to 9 and is idle 9 to 14; the device serves P2 3 to 6, P4 6 to 8 and P1 8 to 12; the I/O queue holds P4 from 4 to 6 and P1 from 5 to 8.](figures/two-cpus-device.svg)

*Figure 3. SRTF on two CPUs. Top: unlimited I/O. Bottom: one device, with the I/O queue drawn as dashed bars.*

| | finish | turnaround | ready wait | I/O-queue wait | response |
|:--|--:|--:|--:|--:|--:|
| P1 | 14 | 14 | 0 | 3 | 0 |
| P2 | 9 | 8 | 0 | 0 | 0 |
| P3 | 8 | 6 | 2 | 0 | 2 |
| P4 | 9 | 6 | 0 | 2 | 0 |

For P1, $14 = 7 + 4 + 0 + 3$. The average turnaround is 8.5, the average ready wait only 0.5 and the average I/O-queue wait 1.25. From 9 to 12 both CPUs idle while the last process waits for the device.

### Five setups compared {#bottleneck}

| setup | avg turnaround | avg ready wait | avg I/O-queue wait |
|:--|--:|--:|--:|
| FCFS, 1 CPU, unlimited I/O | 13.5 | 6.75 | 0 |
| FCFS, 1 CPU, one device | 13.5 | 6.25 | 0.5 |
| FCFS, 2 CPUs, unlimited I/O | 7.5 | 0.75 | 0 |
| SRTF, 2 CPUs, unlimited I/O | 7.5 | 0.75 | 0 |
| SRTF, 2 CPUs, one device | 8.5 | 0.5 | 1.25 |

The second CPU nearly halved the average turnaround, and the single device took part of that gain back. With two CPUs the waiting moved from the ready queue to the I/O queue: the device became the **bottleneck**, the most contended shared resource, and a system runs only as fast as its bottleneck allows. Adding more of any other resource helps little.

<Quiz id="q5" />

<Quiz id="q6" />

## The first example on a real machine {#on-linux}

The program below plays the [first example](#first-example) on Linux, with one time unit equal to 100 ms. A process spins until it has used the CPU time of a burst and sleeps through an I/O burst; a sleeping process is blocked just as it would be on a slow device. `sched_setaffinity` pins each process to one CPU: first both to CPU 0, then each to a CPU of its own. This is the part each process runs:

```c id="bursts-process"
/* One process: wait until its arrival, then CPU, I/O, CPU, ... on one CPU. */
static void process(int cpu, int arrival, const int *burst, int n)
{
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(cpu, &set);
    sched_setaffinity(0, sizeof set, &set);
    io_burst(arrival);                   /* not in the system yet */
    for (int i = 0; i < n; i++) {
        if (i % 2 == 0)
            cpu_burst(burst[i]);
        else
            io_burst(burst[i]);
    }
    _exit(0);                            /* skip the parent's stdio buffers */
}
```

<details><summary>Full program</summary>

```c title="bursts.c"
#define _GNU_SOURCE
#include <sched.h>
#include <stdio.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define UNIT 0.1                         /* one time unit is 100 ms */

static double clock_of(clockid_t id)
{
    struct timespec ts;
    clock_gettime(id, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void cpu_burst(int units)         /* spin until this much CPU time is used */
{
    double end = clock_of(CLOCK_PROCESS_CPUTIME_ID) + units * UNIT;
    while (clock_of(CLOCK_PROCESS_CPUTIME_ID) < end)
        ;
}

static void io_burst(int units)          /* block; the CPU is free meanwhile */
{
    double s = units * UNIT;
    struct timespec ts = {(time_t)s, (long)((s - (time_t)s) * 1e9)};
    nanosleep(&ts, NULL);
}

/* One process: wait until its arrival, then CPU, I/O, CPU, ... on one CPU. */
static void process(int cpu, int arrival, const int *burst, int n)
{
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(cpu, &set);
    sched_setaffinity(0, sizeof set, &set);
    io_burst(arrival);                   /* not in the system yet */
    for (int i = 0; i < n; i++) {
        if (i % 2 == 0)
            cpu_burst(burst[i]);
        else
            io_burst(burst[i]);
    }
    _exit(0);                            /* skip the parent's stdio buffers */
}

/* Run P1 (bursts 2, 3, 2) and P2 (arrives at 1, bursts 3, 2, 1) on 1 or 2 CPUs. */
static void run(int cpus)
{
    static const int b1[] = {2, 3, 2}, b2[] = {3, 2, 1};
    double start = clock_of(CLOCK_MONOTONIC), done[2];
    pid_t pid[2];
    if ((pid[0] = fork()) == 0)
        process(0, 0, b1, 3);
    if ((pid[1] = fork()) == 0)
        process(cpus == 2 ? 1 : 0, 1, b2, 3);
    for (int k = 0; k < 2; k++) {
        pid_t p = wait(NULL);
        done[p == pid[0] ? 0 : 1] = clock_of(CLOCK_MONOTONIC) - start;
    }
    printf("%d CPU%s: P1 done at %.2f s, P2 done at %.2f s\n",
           cpus, cpus == 2 ? "s" : "", done[0], done[1]);
}

int main(void)
{
    run(1);
    run(2);
    return 0;
}
```

</details>

The children end with `_exit`, which skips the stdio buffers inherited from the parent; with `exit`, text the parent had buffered could be printed twice.

> [!REALRUN] On a real machine
> Three runs of each build on an Intel Core i9-13900K under Linux printed the same lines:
>
> ```text output-of="bursts.c"
> 1 CPU: P1 done at 0.90 s, P2 done at 0.90 s
> 2 CPUs: P1 done at 0.70 s, P2 done at 0.70 s
> ```
>
> On two CPUs both finish at 7 units, as a two-CPU FCFS chart predicts. On one CPU the FCFS chart predicts 7 and 8, but both finish at 9, because Linux shares the CPU evenly between runnable processes instead of running each burst to completion. From 1 to 3 the two split the CPU, so P1 ends its first burst at 3 and P2 at 5; from 5 to 6 both are in I/O, and that idle unit turns 8 into 9. The overlap still saves 4 of the 13 units that running every burst in turn would take.

## How multiprocessor schedulers organise their queues {#multiprocessor}

The hand-worked examples used one shared ready queue and moved processes freely between CPUs. Real kernels choose differently, for two reasons the Gantt charts cannot show: locks and caches.

### Asymmetric and symmetric multiprocessing {#smp}

In **asymmetric multiprocessing**, one master CPU makes all scheduling decisions and runs the kernel, and the others run only user code. Only one CPU touches the scheduler's data, which is simple, but the master becomes a bottleneck as CPUs are added. In **symmetric multiprocessing** (SMP), each CPU schedules itself. Linux, Windows and macOS use SMP, which leaves the question of where ready processes are kept.

### One shared queue or one queue per CPU {#per-cpu-queues}

![Top: one shared ready queue holding P3, P5 and P2, protected by a single lock, feeds both CPU 1 and CPU 2. Bottom: CPU 1 has its own queue holding P3, P5 and P2, and CPU 2 has its own queue, which is empty. Two arrows carry processes from CPU 1's busy queue down to CPU 2's queue: push migration, started by a periodic balancer, and pull migration, started by idle CPU 2.](figures/queues.svg)

*Figure 4. One shared ready queue against one ready queue per CPU. Push and pull migration both move work from a busy queue to a less busy CPU; they differ in who starts the move.*

**A shared queue** needs a lock, or two CPUs could take the same process at the same moment, a [race condition](/synchronization#bank-race). With many CPUs every scheduling decision waits for [that one lock](/mutexes#spinlocks). A shared queue also scatters processes across CPUs, as P1 moves from CPU 2 to CPU 1 in the [worked problem](#worked-problem).

**Per-CPU queues** give each CPU its own ready queue, usually called a run queue, with its own lock. A CPU schedules without contention, and a process tends to stay where its data is still in the cache. Linux and most modern kernels work this way. The price is **load imbalance**: one CPU can idle while another has processes waiting.

### Load balancing {#load-balancing}

**Load balancing** moves processes between per-CPU queues to even out the work. Linux uses both common mechanisms.

- **Push migration.** A periodic task checks every CPU's load and pushes processes from overloaded queues to less busy ones.
- **Pull migration.** An idle CPU pulls a waiting process from a busy CPU's queue, also called work stealing.

What counts as balanced is a design choice. Equal numbers of processes is the simplest measure, but one queue may hold long CPU-bound jobs and another short I/O-bound ones, so Linux weights each process by its priority and recent CPU use. Processes blocked in I/O are in no CPU's run queue (they wait on the device), so the counts can look balanced just before several of them return to the same CPU, as the [worked problem](#worked-per-cpu) shows. Linux softens this by keeping a decaying share of load for recently blocked tasks.

### Processor affinity {#affinity}

A running process fills its CPU's cache with its data. If it moves to another CPU, that cache is wasted and the new one must be refilled from memory. Keeping a process on the CPU it last used is **processor affinity**.

- **Soft affinity**: the scheduler tries to keep the process on the same CPU but may migrate it, for example to balance load. Linux does this by default.
- **Hard affinity**: the process restricts itself to a set of CPUs, as the program above did with `sched_setaffinity`.

Balancing and affinity pull in opposite directions, since every migration that evens out the load discards a warm cache, so schedulers migrate only when the imbalance is worth that cost.

> [!DEEPER] Going deeper: NUMA, hardware threads and mixed cores
>
> **NUMA.** With non-uniform memory access, each socket has its own memory, and another socket's memory is slower to reach. Moving a process across sockets loses its cache and leaves its memory far away, so schedulers balance within a socket first.
>
> **Hardware threads.** A core with simultaneous multithreading (Intel's Hyper-Threading) shows two logical CPUs that share its execution units and caches; the core issues instructions from both in the same cycles, so when one stalls on memory the other keeps the units busy. The operating system picks a process for each logical CPU and the core interleaves them, so two busy processes on one core run slower than on two cores, and a topology-aware scheduler fills idle cores first.
>
> **Mixed cores.** Many phone and laptop chips mix fast cores with slow, efficient ones, and the scheduler sends background work to the efficient cores.
>
> **In xv6.** The teaching kernel xv6 has no ready queue at all. Every CPU runs [scheduler()](xv6:kernel/proc.c#scheduler), which walks the one table of processes, takes each process's lock and runs every entry it finds runnable, in table order; a CPU that finds nothing waits for an interrupt. A process blocked on a device is marked sleeping, so the scan skips it until [wakeup()](xv6:kernel/proc.c#wakeup) makes it runnable again. The order is the order of the table, not of arrival, and the per-process locks are what keep two CPUs from taking the same process, the cost of a shared structure described above.
>
> Threads, which this chapter treats as processes, are the subject of the [threads chapter](/threads#kernel-level-threads).

> [!PROSES] Practice in Proses
> - [Load balancing: push and pull](proses:topic/mc-balance) lets you turn pull on and off, or push every few ticks, and watch an idle core.
> - [Where does a newcomer go?](proses:exercise/mrt-x-place) asks which queue an arriving job joins when each core has its own.
> - [An idle core pulls](proses:exercise/mrt-x-pull) asks when four jobs finish once an idle core may pull work.
> - [Soft and hard affinity](proses:exercise/mrt-x-affinity) separates a preference from a restriction.

<Quiz id="q7" />

## Solving these problems by hand {#method}

Most mistakes in these problems are bookkeeping mistakes. Five habits prevent them.

1. **Write the rules first:** tie breaks, the order of simultaneous events, which CPU takes work first, whether processes migrate, and what "remaining time" means.
2. **Keep one row per resource:** each CPU, the device or I/O lanes, the ready queue and any I/O queue.
3. **Advance from event to event:** an arrival, the end of a burst, of a quantum or of an I/O. Nothing changes in between.
4. **At every event, ask who is ready and who preempts whom.**
5. **Check every process:** turnaround must equal CPU plus I/O plus both kinds of waiting.

## Worked problem: SRTF on two CPUs {#worked-problem}

**Problem.** A system has two CPUs and unlimited I/O. Each of five processes runs a CPU burst, does one I/O burst and runs a second CPU burst:

| | arrival | first CPU burst | I/O | second CPU burst |
|:--|--:|--:|--:|--:|
| P1 | 2 | 8 | 10 | 5 |
| P2 | 1 | 4 | 9 | 2 |
| P3 | 9 | 9 | 5 | 9 |
| P4 | 4 | 1 | 4 | 2 |
| P5 | 7 | 4 | 11 | 10 |

The scheduler is SRTF, and remaining time means **all the CPU time a process still needs**, its current burst plus later bursts. The CPUs share one ready queue, processes may migrate, and the chapter's tie rules apply. Find the Gantt chart, the completion order, and each process's response, waiting and turnaround times.

At arrival the remaining times are P1: $8 + 5 = 13$, P2: $4 + 2 = 6$, P3: $9 + 9 = 18$, P4: $1 + 2 = 3$ and P5: $4 + 10 = 14$.

> [!SOLUTION] Show solution
>
> 1. **t = 1, 2.** P2 (6) takes CPU 1, and P1 (13) takes CPU 2.
> 2. **t = 4.** P4 arrives with 3. P2 has $1 + 2 = 3$ left and P1 $6 + 5 = 11$. P4 beats the worst, P1, and runs on CPU 2 from 4 to 5; it does not beat P2, since 3 is not less than 3.
> 3. **t = 5.** P2 and P4 start I/O, P2 until 14 and P4 until 9. P1 takes CPU 1 and runs from 5 to 11, having moved from CPU 2. CPU 2 is idle until 7.
> 4. **t = 7.** P5 arrives with 14 and takes CPU 2.
> 5. **t = 9.** P3 arrives with 18 and P4 returns with 2. P1 has $2 + 5 = 7$ left and P5 $2 + 10 = 12$. P4 preempts P5, the worst, and runs from 9 to 11. P5 (12) and P3 (18) wait, since neither beats P1's 7.
> 6. **t = 11.** P1 starts I/O until 21, and P4 finishes. CPU 1 takes P5 (12) and CPU 2 takes P3 (18). P5 runs from 11 to 13 (I/O 13 to 24), and P3 from 11 to 20 (I/O 20 to 25).
> 7. **t = 14 to 24.** P2 returns at 14 and runs on CPU 1 from 14 to 16. P1 returns at 21 and runs on CPU 1 from 21 to 26. P5 returns at 24 and runs on CPU 2 from 24 to 34.
> 8. **t = 25.** P3 returns with 9. P1 has 1 left and P5 has 9, and 9 is not less than 9, so P3 waits. P1 finishes at 26, and P3 runs on CPU 1 from 26 to 35.
> 9. The results, with waiting as turnaround minus CPU minus I/O:
>
>     | | finish | turnaround | waiting | response |
>     |:--|--:|--:|--:|--:|
>     | P1 | 26 | 24 | 1 | 0 |
>     | P2 | 16 | 15 | 0 | 0 |
>     | P3 | 35 | 26 | 3 | 2 |
>     | P4 | 11 | 7 | 0 | 0 |
>     | P5 | 34 | 27 | 2 | 0 |
>
> 10. The completion order is P4, P2, P1, P5, P3, and the averages are
>
>     $$
>     \begin{aligned}
>     \text{turnaround} &= 99/5 = 19.8,\\
>     \text{waiting} &= 6/5 = 1.2,\\
>     \text{response} &= 2/5 = 0.4.
>     \end{aligned}
>     $$
>
>     The CPUs are busy 54 of $2 \times 35 = 70$ units, about 77%.

![Gantt chart for the worked problem on a time axis from 0 to 35, ticks every unit and labels every 5 units. CPU 1: idle 0 to 1, P2 1 to 5, P1 5 to 11, P5 11 to 13, idle 13 to 14, P2 14 to 16, idle 16 to 21, P1 21 to 26, P3 26 to 35. CPU 2: idle 0 to 2, P1 2 to 4, P4 4 to 5, idle 5 to 7, P5 7 to 9, P4 9 to 11, P3 11 to 20, idle 20 to 24, P5 24 to 34, idle 34 to 35. I/O: P2 5 to 14, P4 5 to 9, P1 11 to 21, P5 13 to 24, P3 20 to 25. P4's one-unit run on CPU 2 from 4 to 5 is labelled above its bar.](figures/worked-shared.svg)

*Figure 5. The worked problem with one shared ready queue. P1 starts on CPU 2 and continues on CPU 1 after P4 preempts it.*

### The same problem with one queue per CPU {#worked-per-cpu}

**Problem.** Solve it again with one ready queue per CPU and no migration. An arriving process joins the CPU with fewer processes running or waiting there (CPU 1 on a tie) and stays there, returning to the same queue after I/O. SRTF runs separately on each CPU.

> [!SOLUTION] Show solution
>
> 1. **t = 1, 2.** P2 joins CPU 1 and runs from 1 to 5. P1 finds one process on CPU 1 and none on CPU 2, joins CPU 2 and runs from 2 to 10.
> 2. **t = 4.** P4 finds one process on each CPU and joins CPU 1, where its 3 does not beat P2's 3. It runs from 5 to 6 (I/O 6 to 10).
> 3. **t = 7.** P2 and P4 are in I/O, so CPU 1 counts zero processes against one on CPU 2. P5 joins CPU 1 and runs from 7.
> 4. **t = 9.** P3 finds one process on each CPU and joins CPU 1, behind P5.
> 5. **t = 10.** P4 returns, preempts P5 (11 left) and finishes at 12. P1 starts I/O, and CPU 2, with an empty queue, idles from 10 to 20 while P5 and P3 wait on CPU 1.
> 6. **Then.** P5 ends its first burst from 12 to 13. P3 runs from 13 to 14, yields to P2 (2 against 17) from 14 to 16, and ends its first burst from 16 to 24. P1 runs on CPU 2 from 20 to 25. P5 runs from 24 to 34, and P3, back at 29 with 9 against P5's 5, runs from 34 to 43.
> 7. The finish times are P1 25, P2 16, P3 43, P4 12 and P5 34. The averages are 21.4, 2.8 and 1, against 19.8, 1.2 and 0.4 with the shared queue. CPU 2 is busy only 13 of the 43 units.

The per-CPU version loses because the assignment counts only running and waiting processes, and P2 and P4 were in I/O when P5 and P3 arrived. Pull migration repairs this. If an idle CPU with an empty queue may take the best waiting process from the other queue, CPU 2 pulls P5 at 10 and P3 at 11, the average turnaround becomes 19.2 and the last process finishes at 34. That beats the shared queue on this input, because P1 is never preempted and starts its I/O a unit earlier. Greedy rules on several CPUs are not optimal, and a choice that looks best at one instant can delay a long job's I/O.

### Which remaining time? {#which-remaining}

This problem counted remaining time over the whole job. The usual SRTF, used for the four-process workload, counts only the **current** burst; real schedulers can only estimate that burst from the past, by the [burst prediction](/mlfq-hrrn-and-proportional-share#exponential-averaging) of the previous chapter, and the whole job's future demand is even less knowable.

The definitions disagree at $t = 9$ in the shared-queue problem. P4 returns with a burst of 2, and P1 and P5 each have 2 left in their current bursts. Counting current bursts, P4 is not strictly shorter and waits until 11; counting whole jobs, P5 has 12 and is preempted. With current bursts, P4 finishes at 13 instead of 11 and P5 at 32 instead of 34. The averages happen to match, 19.8 and 1.2, but individual results differ, so a problem must say which definition it means.

<Quiz id="q8" />

## Where the model breaks {#model-limits}

The hand-worked model ignores costs that real systems pay: a context switch takes time, and a migration also costs a cache refill. Burst lengths are not known in advance, so SJF and SRTF really act on predictions. A real disk reorders its queue instead of serving it first come, first served, which is the subject of [disk scheduling](/storage#disk-scheduling). And no system has unlimited I/O; some device is always the bottleneck.

The [all-in-one scheduler simulator](/all-in-one-scheduler) builds a simulator in C that reproduces schedules like these, and [CPU scheduling practice](/cpu-scheduling-practice#io) has many more problems of every kind in this chapter.

## Sources {#sources}

- The burst cycle, asymmetric and symmetric multiprocessing, push and pull migration, soft and hard affinity, NUMA and hardware threads follow A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts, chapter on CPU scheduling.
- Linux's per-CPU run queues and load balancing are described in the kernel documentation on scheduler domains (https://docs.kernel.org/scheduler/sched-domains.html); `sched_setaffinity` is documented in the sched_setaffinity(2) manual page.
