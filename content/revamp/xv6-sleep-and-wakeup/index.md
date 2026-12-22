---
title: "sleep and wakeup: the Lost-Wakeup Problem Solved in Code"
slug: "xv6-sleep-and-wakeup"
date: "2026-12-22"
updated: "2026-12-22"
description: "How xv6 lets a process wait for an event without losing the wakeup: sleep channels, sleep_prepare(), sleep() and wakeup() read line by line, a proof that no wakeup is lost, and the pause system call built on the tick counter."
tags: [xv6, risc-v, sleep, wakeup, lost-wakeup, condition-variable, synchronization, kernel]
series: "xv6"
series_order: 18
teaches: [xv6-sleep-channels, xv6-sleep-prepare-and-sleep, xv6-wakeup, xv6-lost-wakeup-argument, xv6-condition-lock-loop, xv6-sys-pause-ticks]
mentions: [lost-wakeup, condition-variable, while-not-if, wait-signal-broadcast, producer-consumer, blocking-mutex]
prerequisites: [xv6-scheduler-and-swtch, monitors, bounded-buffer-problem, mutexes]
merged_from: []
---

A process inside the kernel often has to wait: for bytes to arrive in a pipe, for a child to exit, for a disk block to be read, or for the clock to move on. Spinning in a loop would waste the CPU, so the process gives the CPU away and asks to be woken when the event has happened. xv6 builds every such wait from three functions in [kernel/proc.c](xv6:kernel/proc.c): `sleep_prepare()`, `sleep()` and `wakeup()`. This chapter reads them line by line, proves that they never lose a wakeup, and follows them into pipes, `wait` and the `pause` system call.

The danger these functions avoid is the [lost wakeup](/mutexes#lost-wakeup): a waker signals before the sleeper is asleep, and the signal is gone. Callers use them in the condition-variable pattern of [monitors](/monitors#condition-variables), where a thread waits in a loop while holding the lock that protects the condition. In a kernel the sleeper is a process, the waker may be an interrupt handler on another hart, and the switch away goes through `sched()`.

**Prerequisites:** [the scheduler and swtch](/xv6-scheduler-and-swtch) for `sched()`, the process states and how `p->lock` is handed across a context switch; [monitors](/monitors#while-not-if) for condition variables and the `while` loop around a wait; [the bounded buffer](/bounded-buffer-problem#ring) for the producer and consumer that a pipe implements.

## Sleep channels {#channels}

Code that makes an event happen must be able to find the processes waiting for it. xv6 does this with a **sleep channel**, the field `void *chan` in `struct proc`. A channel is an address chosen by convention, usually the address of the thing being waited for. The kernel never dereferences it. Both sides only need to agree on the same number.

Suppose a pipe's read counter `nread` sits at address 6000. Then its write counter `nwrite`, the next 4-byte field, sits at 6004. A process that reads from the empty pipe registers `chan = 6000`, and a process that writes to a full pipe registers `chan = 6004`. When a writer adds bytes, it calls `wakeup(6000)`, which wakes every process whose `chan` is 6000 and leaves the waiting writers on 6004 alone. One object can therefore carry several channels, one per condition.

Two fields of the process describe a wait, and both are protected by `p->lock`:

- `p->chan` is the channel the process has registered for, or 0 when it has none.
- `p->state` is `SLEEPING` while the process is off the CPU waiting. The scheduler only runs `RUNNABLE` processes, so a sleeping process uses no CPU time.

`wakeup(chan)` wakes *every* process registered on `chan`. In the language of condition variables it is a [broadcast](/bounded-buffer-problem#signal-or-broadcast), and xv6 has no call that wakes just one. A woken process learns only that something happened on its channel, so it must look at the condition again itself. That one rule shapes all the code below.

## The race a naive sleep loses {#naive-race}

Take a reader that finds a pipe empty. It holds the pipe's lock `pi->lock`, because the counters it just compared are shared with writers on other harts. It cannot sleep while holding that lock: a writer needs the same lock to add data, so the reader would wait for a writer that is waiting for the reader. The reader must release the lock first.

A naive sleep releases the lock and then records that it is asleep. Figure 1 shows what goes wrong in between. The writer takes the lock, adds a byte and calls `wakeup(&pi->nread)`. The reader has not yet set its `chan`, so `wakeup()` finds no process on that channel and does nothing. Then the reader sets its channel, marks itself `SLEEPING` and calls `sched()`. A byte is waiting in the pipe, and the only wakeup that was meant for this reader has already come and gone.

![Two lanes, the reader on the left and the writer on the right, with time running down. The reader takes the lock, finds the pipe empty and releases the lock. In the gap that follows, the writer takes the lock, adds a byte, calls wakeup on the read channel, finds no process registered there, and releases the lock. Only then does the reader set chan, mark itself SLEEPING and call sched. It is now asleep and nobody will wake it.](figures/naive-race.svg)

*Figure 1. The lost wakeup. The wakeup runs in the gap between the reader's release of the lock and its registration, so it finds nobody to wake.*

The gap is short, a few instructions on one hart. On a multicore machine another hart can run the whole writer path inside it, and on one hart a device interrupt can arrive there. A bug of this kind may show up once in a million runs, which makes it very hard to find by testing.

The root cause is that "test the condition, release the lock, go to sleep" are three steps, and a waker can run between any two of them. The cure is to make the sleeper visible to `wakeup()` before it lets go of the lock. xv6 does exactly that: it splits sleeping into two calls, one that registers the channel while the caller still holds its lock, and one that actually sleeps.

## sleep_prepare() and sleep() {#sleep-prepare}

[`sleep_prepare()`](xv6:kernel/proc.c#sleep_prepare) records the channel in the calling process:

```c id="sleep-prepare-up"
void
sleep_prepare(void *chan)
{
  struct proc *p = myproc();

  acquire(&p->lock);
  if (chan == 0)
    panic("sleep_prepare: zero chan");
  p->chan = chan;
  release(&p->lock);
}
```

Full function: [`sleep_prepare()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L546-L556).

It takes `p->lock`, stores the channel and releases the lock. From this moment a `wakeup()` on the same channel will find the process. The channel may not be 0, because 0 is the value that means "no channel", and as the next section shows, `wakeup()` signals a wakeup by setting `p->chan` back to 0. A caller that passed 0 would look as if it had already been woken.

[`sleep()`](xv6:kernel/proc.c#sleep) then goes to sleep, but only if no wakeup has arrived since the registration:

```c id="sleep-up"
void
sleep(void)
{
  struct proc *p = myproc();

  acquire(&p->lock);
  if (p->chan != 0) {
    p->state = SLEEPING;
    sched();
  }
  release(&p->lock);
}
```

Full function: [`sleep()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L561-L572).

Under `p->lock` it looks at `p->chan`. If the channel is still set, no `wakeup()` has happened yet: the process marks itself `SLEEPING` and calls `sched()` to switch to the scheduler. If the channel is already 0, a wakeup came in between, and `sleep()` returns at once without giving up the CPU.

When `sched()` is called here, the process holds exactly one spinlock, its own `p->lock`. That is what [`sched()` insists on](/xv6-scheduler-and-swtch#sched): it panics with `sched locks` if any other spinlock is held, because a lock held by a sleeping process would block everybody else. It also panics if interrupts are on, and they are off here, because holding any spinlock turns them off. The scheduler releases `p->lock` after the switch. When a later wakeup makes the process runnable again, the scheduler takes the lock once more before switching back, so `sched()` returns into `sleep()` with `p->lock` held and the final `release()` matches it. This is the lock hand-off described in [the scheduler chapter](/xv6-scheduler-and-swtch#yield).

Every caller combines the two functions with its own lock, the **condition lock** that protects whatever it is waiting for, in the same order:

1. Acquire the condition lock and test the condition.
2. If the condition does not hold, call `sleep_prepare(chan)` while still holding the condition lock.
3. Release the condition lock.
4. Call `sleep()`.
5. Acquire the condition lock again and go back to step 1.

Steps 2 and 3 are the lesson of Figure 1 written as code. Registration happens before the release, so no wakeup can slip into the gap unnoticed.

<Quiz id="q1" />

## wakeup() {#wakeup}

[`wakeup()`](xv6:kernel/proc.c#wakeup) visits every slot of the process table:

```c id="wakeup-up"
void
wakeup(void *chan)
{
  struct proc *p;

  for (p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);
    if (p->chan == chan) {
      // If the process is waiting for wakeups on this channel,
      // signal that the wakeup happened by clearing p->chan.
      p->chan = 0;

      // If this waiting process has gotten so far as to actually
      // go to sleep, also set it back to RUNNING.
      if (p->state == SLEEPING) {
        p->state = RUNNABLE;
      }
    }
    release(&p->lock);
  }
}
```

Full function: [`wakeup()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L575-L595).

For each process it takes `p->lock` and compares `p->chan` with the channel. On a match it does two things:

- It sets `p->chan` to 0. This records the wakeup in the process itself, even if the process has not reached `sleep()` yet. The later `sleep()` will see the 0 and return immediately.
- If the process has actually gone to sleep, it changes `SLEEPING` to `RUNNABLE`. The comment in the source says "RUNNING", but the code sets `RUNNABLE`: the process runs when a scheduler on some hart picks it.

Interrupt handlers call `wakeup()` all the time (`clockintr()`, `uartintr()`, `virtio_disk_intr()`), but they never sleep. A handler may interrupt the scheduler itself, where there is no current process to put to sleep, and it runs with interrupts off and must finish quickly.

A process that registered and was then preempted by a timer interrupt is `RUNNABLE` with its channel set. `wakeup()` clears its channel and leaves its state alone, and when the process runs again, its `sleep()` returns at once.

`wakeup()` must take each `p->lock` because `sleep()` tests `p->chan` and sets `SLEEPING` under that lock. Suppose `wakeup()` read the fields without it. On one hart, `sleep()` has seen `p->chan` still set and is about to write `SLEEPING`. On another hart, `wakeup()` clears `p->chan`, sees that the state is not yet `SLEEPING` and moves on. Then `sleep()` writes `SLEEPING` and switches away. The process sleeps with `p->chan` equal to 0, and no later wakeup on any channel can match it. The lock makes the test and the state change in `sleep()` one step from the point of view of `wakeup()`.

`wakeup()` does not skip the calling process, because the caller may itself be registered on the channel it wakes. The timer interrupt is the common case. A process in `pause` on hart 0, where the ticks are counted, has registered on the tick counter, and before it reaches `sleep()`, the clock interrupt arrives on that hart and the handler calls `wakeup()` on that counter. The interrupted process is still `myproc()`, and its wakeup must be recorded like any other. Taking its own `p->lock` inside the handler is safe, because a hart holds a spinlock only with interrupts off, so an interrupt handler never runs on top of code that holds a spinlock on that hart.

Scanning the whole table costs time proportional to `NPROC`, which is 64. A wakeup therefore takes and releases 64 spinlocks, which is on the order of microseconds. Wakeups happen at the rate of real events (clock ticks, finished disk requests, keystrokes, pipe transfers), so the scan is a small cost for very simple code. A kernel with thousands of processes keeps a wait queue per object or per channel instead, so that a wakeup visits only the processes waiting on that channel.

<Quiz id="q2" />

## Why no wakeup is lost {#proof}

Two locks order everything that matters. The condition lock orders the sleeper's test and registration against the waker's change of the condition. `p->lock` orders the sleeper's `sleep()` against the waker's `wakeup()`. Figure 2 places the waker's `wakeup()` at each point where it can fall relative to the sleeper.

![The sleeper's path drawn down the left: A, with the condition lock held, test the condition and call sleep_prepare; then release the condition lock; then C, sleep, which under p->lock tests chan and, if set, marks SLEEPING and calls sched. On the right, three positions for the waker. Order 1, the waker's whole critical section comes before A: the sleeper's test sees the new condition and it does not sleep. Order 2, wakeup runs between the release and C, possibly while the sleeper is preempted: wakeup clears chan, and sleep returns at once. Order 3, wakeup runs after C: it finds chan set and the state SLEEPING, clears chan and makes the process RUNNABLE. A note says the waker's critical section cannot overlap A, because both hold the condition lock, and wakeup cannot run inside C, which is blocked by p->lock.](figures/three-orders.svg)

*Figure 2. The three places where the waker's wakeup can fall. The two locks rule out the places in between, and none of the three leaves the sleeper asleep.*

The table records what `wakeup()` finds in each order and what the sleeper does next.

| Order | `p->chan` when `wakeup()` runs | `p->state` when `wakeup()` runs | `wakeup()` does | The sleeper then |
|---|---|---|---|---|
| 1 | 0, or whatever an earlier wait left there | any | nothing that matters to this wait | sees the new condition in its test and never sleeps |
| 2 | the channel | `RUNNING` or `RUNNABLE` | sets `p->chan = 0` | finds 0 in `sleep()` and returns at once |
| 3 | the channel | `SLEEPING` | sets `p->chan = 0` and `RUNNABLE` | returns from `sched()` when scheduled |

> [!THEOREM] No lost wakeup
> Suppose the sleeper follows the five steps of the caller pattern, and the waker changes the condition while holding the same condition lock and calls `wakeup(chan)` inside that critical section or after it. Then that wakeup never leaves the sleeper `SLEEPING`: the sleeper always gets to run its loop again and test the condition.

> [!PROOF]
> 1. The sleeper's test and `sleep_prepare()` happen while it holds the condition lock, and so does the waker's change of the condition. These two critical sections cannot overlap, so one of them comes first.
> 2. If the waker's critical section comes first, the sleeper's test sees the changed condition and the loop exits without sleeping. This is order 1.
> 3. Otherwise `sleep_prepare()` set `p->chan = chan` before the waker's critical section began, and so before its `wakeup()`. Only `wakeup()` or a new `sleep_prepare()` changes `p->chan`, and the sleeper does not call `sleep_prepare()` again before its `sleep()`. So `wakeup()` either finds `p->chan == chan` or finds it already cleared by an earlier wakeup, which wakes the sleeper just as well.
> 4. `wakeup()` and the test in `sleep()` both run under `p->lock`, so one of them comes first. If `wakeup()` comes first, it clears `p->chan`, and `sleep()` sees 0 and returns. This is order 2.
> 5. If `sleep()` comes first, it marks the process `SLEEPING` and calls `sched()`, and `p->lock` stays held until the scheduler has switched away. `wakeup()` then gets the lock, finds the process `SLEEPING` on its channel, and makes it `RUNNABLE`. This is order 3.
> 6. In every case the sleeper ends up running its loop again and tests the condition under the condition lock.

The proof needs the waker to change the condition under the condition lock, and it needs `wakeup()` to run no earlier than that critical section. It does not need `wakeup()` to be called with the lock still held, but xv6 always calls it there, which keeps each waker's code in one critical section. The concept page on [the lost wakeup](xv6:concept/lost-wakeup) and the site's [tour of sleep and wakeup](https://xv6.jyotiprakash.org/tours/16-sleep-and-wakeup.html) walk the same three functions with the source beside them.

### Watching order 2 happen {#watch-order-2}

Order 2 normally lasts a few instructions and is hard to catch. The patch below widens it in `sys_pause()`, which sleeps on the tick counter (the section [on pause](#pause) reads it in full). After `sleep_prepare(&ticks)` and the release of `tickslock`, the patched code spins until the counter changes, so the next timer interrupt always lands in the gap. It then prints the channel just before calling `sleep()`.

```diff id="window-diff"
--- a/kernel/sysproc.c
+++ b/kernel/sysproc.c
@@ -81,7 +81,13 @@
       return -1;
     }
     sleep_prepare(&ticks);
+    uint seen = ticks;
     release(&tickslock);
+    while (__atomic_load_n(&ticks, __ATOMIC_RELAXED) == seen)
+      ;
+    acquire(&myproc()->lock);
+    printk("pause: chan %s\n", myproc()->chan ? "still set" : "already 0");
+    release(&myproc()->lock);
     sleep();
     acquire(&tickslock);
   }
```

Booted on one hart with the small program `pausetime` from the [pause section](#pause), asking for a pause of 2 ticks, the patched kernel prints this before the program's own line:

```text id="window-out"
$ pausetime 2
pause: chan already 0
pause: chan already 0
```

Each tick's `wakeup(&ticks)` ran while the process was spinning in the gap, found it registered and cleared its channel. Each `sleep()` then returned at once, the loop tested the counter again, and after two ticks the system call returned. The process never slept, and no tick was missed.

<Quiz id="q3" />

## The caller's loop in piperead {#piperead}

`piperead()` is the plainest user of the pattern:

```c id="piperead-up"
int
piperead(struct pipe *pi, uint64 addr, int n)
{
  int i;
  struct proc *pr = myproc();
  char ch;

  acquire(&pi->lock);
  while (pi->nread == pi->nwrite && pi->writeopen) { //DOC: pipe-empty
    if (killed(pr)) {
      release(&pi->lock);
      return -1;
    }
    sleep_prepare(&pi->nread); //DOC: piperead-sleep
    release(&pi->lock);
    sleep();
    acquire(&pi->lock);
  }
  // ...
  wakeup(&pi->nwrite); //DOC: piperead-wakeup
  release(&pi->lock);
  return i;
}
```

Full function: [`piperead()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/pipe.c#L111-L143).

The condition is "the pipe has data, or no writer is left". While the pipe is empty and a writer still has it open, the reader registers on `&pi->nread`, releases `pi->lock`, sleeps, and takes the lock again. When the loop ends, it copies what is there and calls `wakeup(&pi->nwrite)`, because it has just made room for writers. The [full-buffer branch of pipewrite](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/pipe.c#L88-L93) is the mirror image: when the buffer is full, it wakes the readers on `&pi->nread`, registers on `&pi->nwrite` and sleeps. Both wakeups are called with `pi->lock` held, right after the counters changed. The full story of pipes, `piperead()` included, is in [the pipes chapter](/xv6-pipes#piperead); here the pipe is the classic [bounded buffer](/bounded-buffer-problem) of a producer and a consumer, with one lock and two channels.

The test is a `while` loop, as in [Mesa-style monitors](/monitors#while-not-if), and xv6 has four separate reasons to need one.

- **Several sleepers share a channel.** Two readers wait on the same empty pipe and one writer adds a single byte. `wakeup()` wakes both. The first to get `pi->lock` takes the byte; the second must find the pipe empty again and go back to sleep.
- **`kkill()` wakes sleepers without a wakeup.** To kill a process, `kkill()` [sets](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L610-L615) `p->killed` and changes `SLEEPING` to `RUNNABLE`, without touching `p->chan` ([kill() only sets a flag](/xv6-fork-exit-wait-kill#kkill)). The process returns from `sleep()` although nothing on its channel happened, and the loop's `killed()` test lets it leave.
- **A channel can stand for more than one condition.** `begin_op()` in the file-system log waits on `&log` both for a commit to finish and for log space to free up, and `sys_sync()` waits on the same channel for the commit count to advance. A wakeup for one reason may come while another reason to wait still holds.
- **The condition can change again.** Between the wakeup and the moment the woken process runs, another process may have used up what the waker provided.

A return from `sleep()` with the condition still false is often called a spurious wakeup. With an `if`, any of these cases would let `piperead()` return 0 from an empty pipe whose writer is still open, which the user program takes for end of file, or let `pause` return before the time is up.

<Quiz id="q4" />

## Channels across the kernel {#kernel-channels}

Every sleeper in xv6 follows the same pattern with its own channel and its own condition lock. Figure 3 shows the channels as addresses, with friendly numbers.

![Kernel memory drawn as a column of objects at made-up addresses: the tick counter at 2000, a pipe whose nread is at 6000 and nwrite at 6004, and the parent's struct proc at 9000. On the left, waiting processes point at the address in their chan: a process in pause at 2000, a reader of the pipe at 6000, a writer of the full pipe at 6004, and a shell in wait at 9000, its own struct proc. On the right, the code that wakes each one: clockintr calls wakeup(2000), pipewrite calls wakeup(6000), piperead calls wakeup(6004), and the exiting child calls wakeup(9000) on its parent.](figures/channel-map.svg)

*Figure 3. A channel is an address that sleeper and waker agree on. The kernel never reads the memory it points to.*

| Who sleeps | Channel | Condition lock | Who wakes it |
|---|---|---|---|
| `kwait()` | the parent's own `struct proc` | `wait_lock` | `kexit()` of a child; `reparent()` for `init` |
| `piperead()` / `pipewrite()` | `&pi->nread` / `&pi->nwrite` | `pi->lock` | the other end, and `pipeclose()` |
| `sys_pause()` | `&ticks` | `tickslock` | `clockintr()` |
| `consoleread()` | `&cons.r` | `cons.lock` | `consoleintr()` |
| `begin_op()`, `sys_sync()` | `&log` | `log.lock` | `end_op()` |
| `acquiresleep()` | the sleep-lock | its spinlock `lk->lk` | `releasesleep()` |
| `virtio_disk_rw()` | the buffer, or `&disk.free[0]` | `disk.vdisk_lock` | `virtio_disk_intr()`, `free_desc()` |
| `uartwrite()` | `&tx_chan` | none: the UART's status register | `uartintr()` |

`kwait()` shows a channel that is not a field of the object being waited for. A parent waits for any of its children, so it sleeps on its own `struct proc`:

```c id="kwait-sleep-up"
    // No point waiting if we don't have any children.
    if (!havekids || killed(p)) {
      release(&wait_lock);
      return -1;
    }

    // Wait for a child to exit.
    sleep_prepare(p); //DOC: wait-sleep
    release(&wait_lock);
    sleep();
    acquire(&wait_lock);
  }
```

The end of the loop in `kwait()`, in [kernel/proc.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/proc.c#L407-L418).

A child in `kexit()` takes `wait_lock`, gives its own children to `init` (waking `init` on its `struct proc` in the same way), calls `wakeup(p->parent)`, and only then becomes a `ZOMBIE` before releasing `wait_lock`. The wakeup comes before the change here, but both happen inside one critical section of `wait_lock`, and the parent tests "is any child a zombie" under the same lock, so it can never see the moment in between. That is all the proof needs. How `kexit()` and `kwait()` handle the rest is in [the fork, exit and wait chapter](/xv6-fork-exit-wait-kill#kwait).

The sleep-lock row is how xv6 builds a [blocking mutex](/mutexes#blocking-mutex) out of a spinlock and a channel; [the sleep-locks chapter](/xv6-sleeplocks-and-lock-ordering#acquiresleep) reads it.

`uartwrite()` is the unusual one. Its condition is the UART's transmit-idle bit, which the hardware changes, so there is no condition lock at all. It calls `sleep_prepare(&tx_chan)` first and only then reads the status register; if the UART is busy, it calls `sleep()`. If the transmit interrupt arrives after the register read and before `sleep()`, `uartintr()`'s wakeup clears the channel, and `sleep()` returns at once. Registering before the last look at the condition is the whole trick, and here it works without a lock. When the UART is idle, `uartwrite()` sends the byte and never calls `sleep()`, so its channel stays set until the next `sleep_prepare()` overwrites it or a wakeup on `&tx_chan` clears it. A stale channel does no harm, because only `sleep()` acts on it. `uartwrite()` does hold the sleep-lock `tx_lock` while it sleeps, and that is allowed: `sched()` counts only spinlocks.

<Quiz id="q5" />

## pause() and the tick counter {#pause}

`pause(n)` lets a user program wait for `n` clock ticks. The ticks come from the timer interrupt on hart 0, in [`clockintr()`](/xv6-device-interrupts-and-kerneltrap#clockintr), which the interrupts chapter reads in full.

Each interrupt increments the global `ticks` under `tickslock` and calls `wakeup(&ticks)` with the lock held. The next interrupt is requested 1000000 units of `time` later. QEMU's virt machine counts time at 10 MHz, so that is a tenth of a second, and `ticks` grows by about 10 per second. A `pause(5)` therefore lasts about half a second.

The system call [`sys_pause()`](xv6:kernel/sysproc.c#sys_pause) waits on that counter:

```c id="sys-pause-up"
uint64
sys_pause(void)
{
  int n;
  uint ticks0;

  argint(0, &n);
  if (n < 0)
    n = 0;
  acquire(&tickslock);
  ticks0 = ticks;
  while (ticks - ticks0 < n) {
    if (killed(myproc())) {
      release(&tickslock);
      return -1;
    }
    sleep_prepare(&ticks);
    release(&tickslock);
    sleep();
    acquire(&tickslock);
  }
  release(&tickslock);
  return 0;
}
```

Full function: [`sys_pause()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysproc.c#L67-L90).

It records `ticks0`, the counter at the start, and loops until `ticks - ticks0` reaches `n`. Inside the loop it follows the pattern exactly: test under `tickslock`, register on `&ticks`, release, sleep, take the lock again. Every tick wakes every process in `pause`, and each one tests its own deadline and goes back to sleep if it is not there yet.

Figure 4 follows `pause(3)` called when `ticks` is 100.

![A vertical timeline of ticks 100 to 103. At tick 100 the process calls pause(3), records ticks0 = 100, finds 100 − 100 = 0 less than 3, registers on ticks and sleeps. At each of ticks 101 and 102, clockintr increments the counter and calls wakeup on ticks; the process wakes, computes 1 and then 2, both less than 3, and sleeps again. At tick 103 it computes 3, which is not less than 3, and returns 0.](figures/pause-ticks.svg)

*Figure 4. pause(3) from tick 100. Every tick wakes the process, and the loop decides whether to sleep again.*

The process is woken three times and calls `sleep_prepare()` three times. A wakeup does not mean "your deadline has come", only "the counter changed", and the loop turns one into the other.

Two details of the arithmetic are worth reading closely. `ticks` and `ticks0` are `uint`, so `ticks - ticks0` is computed modulo $2^{32}$ and stays correct when the counter wraps around, which at 10 ticks per second happens after about 13.6 years. And `n` is an `int` compared with that unsigned difference, so C converts `n` to unsigned before comparing. A negative `n` would become a huge number and the process would wait for years. The line `if (n < 0) n = 0;` prevents that.

The test program used in the [order 2 experiment](#watch-order-2) reads `uptime()`, which returns `ticks`, before and after a pause:

```c title="pausetime.c"
#include "kernel/types.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  int n = argc > 1 ? atoi(argv[1]) : 5;
  int before = uptime();
  pause(n);
  int after = uptime();
  printf("pause(%d): uptime %d -> %d, %d ticks\n", n, before, after, after - before);
  exit(0);
}
```

The difference is at least `n`, because `pause` only returns once the counter has advanced by `n` since its own reading, and that reading comes after `before`. It is one more when a tick falls between the first `uptime()` and the system call's reading of `ticks`, or between the return and the second `uptime()`, and two more when both happen. The site's [tour of pause and the tick counter](https://xv6.jyotiprakash.org/tours/14-pause-and-the-tick-counter.html) follows the same path from the timer interrupt to the woken process.

> [!REALRUN] On a real machine
> The unpatched kernel, booted under QEMU with one hart, with `pausetime` added to the file system:
>
> ```text id="pausetime-out"
> $ pausetime 5
> pause(5): uptime 1 -> 6, 5 ticks
> ```
>
> The starting value depends on how long the boot took. The difference can be 5, 6 or 7 ticks, for the reasons given above.

<Quiz id="q6" />

> [!DEEPER] Going deeper
> **The older single-call design.** Before the split, xv6 had one function, `sleep(chan, lk)`, that received the condition lock. It acquired `p->lock`, then released `lk`, set `p->chan` and `SLEEPING`, and called `sched()`; after waking it cleared `p->chan` itself, released `p->lock` and acquired `lk` again. Callers wrote `while (!cond) sleep(chan, &lock);`. The safety argument was a lock hand-over: `p->lock` was taken before `lk` was let go, so a waker, which needs `lk` to change the condition and `p->lock` to inspect the process, could not get in between. That `wakeup()` looked only at `SLEEPING` processes, and it skipped the caller with `if(p != myproc())`: in that design a process was registered only inside `sleep()`, with `p->lock` held and interrupts off, so the caller of `wakeup()` could never be one of the sleepers.
>
> The split design records the wakeup in `p->chan` instead. Registration and sleeping become separate steps, so `sleep()` no longer needs the condition lock as an argument, and a caller with no lock at all, such as `uartwrite()`, can use it. The price is that `wakeup()` must handle processes that registered but are still running, which is why it clears `p->chan` for any state and visits the caller's own slot. Linux uses the same register-first idea: `prepare_to_wait()` puts the task on a wait queue and sets its state, the caller tests the condition, then calls `schedule()`, and a wake-up in between sets the task running again, so `schedule()` does not block.

## Lab: deleting one wakeup {#lab}

This lab removes a single `wakeup()` from the pipe code and watches two processes wait for each other forever.

**Read.** Open [`piperead()`](xv6:kernel/pipe.c#piperead) and [`pipewrite()`](xv6:kernel/pipe.c#pipewrite) in your checkout. Find the line in `piperead()` that wakes the writers, and the branch of `pipewrite()` that sleeps when the buffer is full. The buffer holds 512 bytes.

**Run.** Add the program below to `user/` as `stuck.c`, add `$U/_stuck\` to `UPROGS` in the `Makefile` as in [the workbench chapter](/xv6-workbench#hello), and boot with `make qemu`. The program forks a reader, which counts bytes until end of file, and a writer, which writes 2048 bytes in one call, four times what the pipe holds. The parent then waits about a second, kills the writer, collects both children and prints how they ended:

```c id="stuck-key"
  close(p[0]);
  close(p[1]);
  pause(10); // about a second, far longer than 2048 bytes need
  kill(w);
  for (int i = 0; i < 2; i++)
    if (wait(&st) == w) wst = st; else rst = st;
  printf("writer exit %d, reader read %d bytes\n", wst, rst);
```

<details><summary>Full program</summary>

```c title="stuck.c"
#include "kernel/types.h"
#include "user/user.h"

static char buf[2048];

int
main(void)
{
  int p[2], st, r, w, n, total = 0, wst = 0, rst = 0;
  pipe(p);
  if ((r = fork()) == 0) { // reader: count bytes until end of file
    close(p[1]);
    while ((n = read(p[0], buf, sizeof buf)) > 0)
      total += n;
    exit(total);
  }
  if ((w = fork()) == 0) { // writer: four pipefuls in one write
    write(p[1], buf, sizeof buf);
    exit(0);
  }
  close(p[0]);
  close(p[1]);
  pause(10); // about a second, far longer than 2048 bytes need
  kill(w);
  for (int i = 0; i < 2; i++)
    if (wait(&st) == w) wst = st; else rst = st;
  printf("writer exit %d, reader read %d bytes\n", wst, rst);
  exit(0);
}
```

</details>

**Observe.** On the unchanged kernel, both children are finished long before the second is up:

```text id="stuck-ok-out"
$ stuck
writer exit 0, reader read 2048 bytes
```

The writer filled the pipe four times. After each of the first 3 it slept on `&pi->nwrite`, and each time the reader's `wakeup(&pi->nwrite)` let it go on; after the fourth its write was complete. The `kill` reached a process that had already exited, so it changed nothing.

**Change.** Delete the reader's wakeup of the writers in `piperead()`:

```diff id="nowake-diff"
--- a/kernel/pipe.c
+++ b/kernel/pipe.c
@@ -137,7 +137,6 @@
     }
     pi->nread++;
   }
-  wakeup(&pi->nwrite); //DOC: piperead-wakeup
   release(&pi->lock);
   return i;
 }
```

**Check.** Rebuild, boot and run the program again:

```text id="stuck-bad-out"
$ stuck
writer exit -1, reader read 512 bytes
```

![Two processes, both asleep. The writer is SLEEPING with chan equal to the address of nwrite, because the 512-byte pipe was full. The reader has drained the pipe and is SLEEPING with chan equal to the address of nread, waiting for more bytes. Between them the pipe is empty. The arrow that should have gone from piperead to the writer's channel is crossed out: the deleted wakeup.](figures/lab-stuck.svg)

*Figure 5. After the change, the reader drains the pipe but never wakes the writer, and then waits for bytes that the sleeping writer will never send.*

The reader ran first, found the pipe empty and slept on `&pi->nread`. The writer filled the pipe with 512 bytes, woke the reader and slept on `&pi->nwrite`. The reader drained those 512 bytes, but without the deleted line nobody called `wakeup(&pi->nwrite)`, so the writer slept on. The reader then found the pipe empty with the write end still open and slept on `&pi->nread`. Each process waited for the other, as Figure 5 shows, and neither used any CPU time.

The `kill` broke the cycle. `kkill()` made the sleeping writer `RUNNABLE`, its loop in `pipewrite()` saw `killed()` and returned -1, and the writer exited with status -1. Exiting closed the write end, and `pipeclose()` called `wakeup(&pi->nread)`, so the reader found the pipe empty with no writer left, took that as end of file and exited with the 512 bytes it had. Put the line back when you are done.

Strictly, this is a *missing* wakeup: the code that changes the condition never signals it. The lost wakeup of Figure 1 is a race in which the signal is sent at the wrong moment. The symptom is the same in both cases, a process asleep on a condition that has become true, and the cures differ: a missing wakeup is fixed by adding the call, and a lost one by registering before releasing the condition lock.

One last exercise turns the missing wakeup into a lost one. Put the line back, and in `piperead()` move `sleep_prepare(&pi->nread)` from before `release(&pi->lock)` to after it. Explain why `stuck` almost always still prints the good line, and what you would add to make the reader hang on one hart.

> [!SOLUTION] Show solution
> 1. With the call moved, the reader releases `pi->lock` before it registers. A writer that adds bytes and calls `wakeup(&pi->nread)` in that gap finds no process on the channel, and the reader then registers and sleeps on a pipe that holds data. This is Figure 1 exactly.
> 2. On one hart the gap is a few instructions long. The writer can only run inside it if a timer interrupt arrives there and the scheduler picks the writer, and the gap is tiny compared with the time between ticks, so a run of `stuck` almost always prints the same line as the unchanged kernel.
> 3. On one hart the race can be made certain, as the order 2 experiment did for `pause`. Boot with `make qemu CPUS=1` and make the reader spin in the gap until the writer has added bytes. Against the original `piperead()`, the change, including the move, is:
>
> ```diff id="lostwake-diff"
> --- a/kernel/pipe.c
> +++ b/kernel/pipe.c
> @@ -121,8 +121,11 @@
>        release(&pi->lock);
>        return -1;
>      }
> -    sleep_prepare(&pi->nread); //DOC: piperead-sleep
> +    uint seen = pi->nwrite;
>      release(&pi->lock);
> +    while (__atomic_load_n(&pi->nwrite, __ATOMIC_RELAXED) == seen)
> +      ;
> +    sleep_prepare(&pi->nread);
>      sleep();
>      acquire(&pi->lock);
>    }
> ```
>
> The atomic load matters: the kernel is compiled with optimisation, and a plain `while (pi->nwrite == seen)` lets the compiler read the field once and spin forever for a reason that has nothing to do with wakeups. While the reader spins, a timer interrupt lets the writer run. It fills the pipe with the lock held, calls `wakeup(&pi->nread)`, finds nobody registered and sleeps on `&pi->nwrite`. Only then does the reader register and sleep, although the pipe holds 512 bytes. The two wait for each other as in Figure 5 until the `kill` ends it. The writer exits with status -1 and the reader ends with 512 bytes, so `stuck` prints the same line as in the lab, this time because of a lost wakeup.
>
> 4. With several harts the gap would close again. The reader would register right after the writer's first byte, well before the writer's wakeup at the full mark, so that wakeup would find it and `stuck` would print the good line.

The next chapter, [three stacks, two page tables and every transition](/xv6-stacks-page-tables-and-transitions), steps back from single mechanisms such as this one and maps every way a hart moves between user code, the kernel and the scheduler.

<Quiz id="q7" />
