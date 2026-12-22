---
title: "Spinlocks in xv6: acquire, release, push_off and pop_off"
slug: "xv6-spinlocks"
date: "2026-12-22"
updated: "2026-12-22"
description: "How xv6's spinlock works line by line: the lock word and its debugging fields, the atomic swap in acquire(), the ordered store in release(), and why a hart keeps its interrupts off through push_off() and pop_off() for as long as it holds any spinlock."
tags: [xv6, risc-v, spinlock, locking, interrupts, atomics, memory-ordering, kernel]
series: "xv6"
series_order: 21
teaches: [xv6-struct-spinlock, xv6-acquire, xv6-release, xv6-push-off-pop-off, xv6-interrupts-off-in-locks, xv6-lock-debugging, xv6-acquire-release-ordering]
mentions: [race-condition, test-and-set, spinlock, amo-instructions, aq-rl-bits, riscv-spinlock-and-cas, c11-atomics-to-riscv, fences-and-acquire-release]
prerequisites: [xv6-one-time-slice, mutexes, riscv-atomics-lr-sc-and-amos, synchronization]
merged_from: []
---

The chapters so far have called `acquire()` and `release()` around almost every shared structure in the kernel: the free-page list, the process table, the tick counter, and the code of sleep and wakeup. [The previous chapter](/xv6-one-time-slice) added a rule without explaining it: a thread that switches away must hold its own `p->lock` and nothing else, with interrupts off. This chapter opens the lock functions up, together with the helpers `push_off()` and `pop_off()`. All of them fit in `kernel/spinlock.c`, and nearly every line answers a question that interviewers like to ask: why the test and the set must be one instruction, why the release needs a fence, why interrupts go off before the lock is touched, and why turning them back on needs a counter.

**Prerequisites:** [test-and-set and spinlocks](/mutexes#test-and-set) from the OS series; [atomic memory operations](/riscv-atomics-lr-sc-and-amos#amo) and [the aq and rl bits](/riscv-atomics-lr-sc-and-amos#aq-rl) from the RISC-V course; [the CSR instructions](/riscv-csrs-fence-i-and-the-extension-landscape#csr-instructions) for `csrrc`; and [struct proc](/xv6-struct-proc#mycpu) for `struct cpu` and `mycpu()`.

## Three attempts at a lock {#first-principles}

A race needs two threads of execution and one piece of shared data that at least one of them writes. In a kernel the two threads can be two harts running the same code at the same moment, or one hart and an interrupt handler that runs between two of its instructions. [The kalloc chapter](/xv6-kalloc#kmem-lock) showed the first kind: two harts read the same head of the free list and both hand out the same page, which then has two owners. [Races inside the kernel](/synchronization#kernel-races) gives more examples. A lock has to stop both kinds, and the quickest way to see what that takes is to try to build one.

**A flag.** Let a word `locked` be 0 when the lock is free and 1 when it is held. To acquire, wait while it reads 1, then write 1: `while (locked) ;` followed by `locked = 1;`. Figure 1 shows how this fails. Hart 0 reads 0 and leaves the loop. Before it writes 1, hart 1 also reads 0 and leaves the loop. Both write 1, and both enter the critical section. The check and the action are two separate memory operations, and another hart can act between them. This pattern is called time of check to time of use, or TOCTOU.

![Two lanes, hart 0 on the left and hart 1 on the right, time running down, and a narrow column between them showing the lock word. Hart 0 reads locked and gets 0; the word is 0. Hart 1 reads locked and also gets 0. Hart 0 writes locked = 1, then hart 1 writes locked = 1, so the word is 1. Both lanes end in a red box: critical section. A note at the bottom says that both harts read 0 before either wrote 1.](figures/flag-race.svg)

*Figure 1. A lock built from a plain flag. Each hart checks the flag and then sets it, and the two checks fall between the two sets.*

**A flag with interrupts off.** On a machine with one hart, the only code that can run between the read and the write is an interrupt handler, so turning interrupts off before the loop closes the gap. Early Unix kernels on single processors protected their data this way. With two harts it does nothing: clearing the interrupt-enable bit on hart 0 has no effect on hart 1, which keeps running the same two steps.

**An atomic swap.** What closes the gap between harts is one instruction that reads the old value and writes the new one as a single indivisible memory operation. RISC-V has `amoswap.w`: swap 1 into the word and look at what comes back. When two harts swap at the same moment, the hardware puts the two swaps in some order. The first gets 0 and owns the lock, and the second gets the 1 that the first one wrote.

xv6 uses the second and the third idea together, for different reasons. The swap gives mutual exclusion between harts. Turning interrupts off is still needed, although the swap does not depend on it: it stops a handler on the same hart from waiting for a lock that the code it interrupted holds, a deadlock that [a later section](#why-interrupts-off) takes apart.

## The lock and its debugging fields {#struct-spinlock}

A spinlock is a small structure, defined in a header of its own:

```c id="spinlock-h-up"
// Mutual exclusion lock.
struct spinlock {
  uint locked; // Is the lock held?

  // For debugging:
  char *name;      // Name of lock.
  struct cpu *cpu; // The cpu holding the lock.
};
```

Source: [`kernel/spinlock.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/spinlock.h#L1-L8).

Only `locked` is the lock. It is 0 while the lock is free and 1 while some hart holds it, and it is the word that the atomic instructions work on. The other two fields help with debugging, and one of them also drives a safety check:

- `name` is a short string given when the lock is set up, so that a developer can tell which lock is involved.
- `cpu` points to the [`struct cpu`](/xv6-struct-proc#mycpu) of the hart that holds the lock, or is 0 while nobody does.

[`initlock()`](xv6:kernel/spinlock.c#initlock) fills in all three: the name, `locked = 0` and `cpu = 0`. Every spinlock in xv6 is set up this way before its first use, most of them at boot (a pipe's lock when `pipealloc()` creates the pipe). `kinit()` calls `initlock(&kmem.lock, "kmem")` for the free-page list, the tick counter's lock `tickslock` is named `time`, and each of the 64 process slots gets a lock named `proc`.

Figure 2 places one lock at the made-up address 1000. On RV64 a pointer takes 8 bytes and must sit at an address divisible by 8, so `locked` fills bytes 1000 to 1003, four bytes of padding follow, `name` starts at 1008 and `cpu` at 1016. The whole structure takes 24 bytes.

![A struct spinlock drawn as a row of memory from address 1000 to 1023. Bytes 1000 to 1003 hold locked, 1004 to 1007 are padding, 1008 to 1015 hold the pointer name, and 1016 to 1023 hold the pointer cpu. Below, two states of the same lock. Free: locked is 0, name points to the string kmem, and cpu is 0. Held by hart 1: locked is 1 and cpu points to cpus[1], the entry of hart 1 in the array of struct cpu.](figures/struct-spinlock.svg)

*Figure 2. The 24 bytes of a spinlock at address 1000, free and held by hart 1.*

A hart that finds the lock held keeps trying, which is where the name "spinlock" comes from. While it spins it does no useful work, so xv6 holds spinlocks only for short stretches of code: a few list operations, a counter update, a state change. For a short wait, spinning costs less than putting the thread to sleep and waking it again. Anything that may wait for a long time, such as a disk read, uses a [sleep-lock](/xv6-sleeplocks-and-lock-ordering#why-sleep) instead.

The `cpu` field makes one question cheap to answer: does this hart hold the lock?

```c id="holding-up"
int
holding(struct spinlock *lk)
{
  int r;
  r = (lk->locked && lk->cpu == mycpu());
  return r;
}
```

Full function: [`holding()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/spinlock.c#L80-L86).

`holding()` is true only when the lock is held and the holder is the calling hart. A lock that another hart holds does not count. The comment above the function asks for interrupts to be off, because `mycpu()` reads the hart number from `tp`. With interrupts on, a timer interrupt could move the running thread to another hart between that read and the comparison, and the answer would describe the wrong hart.

<Quiz id="q1" />

## acquire() {#acquire}

`acquire()` is four steps:

```c id="acquire-up"
void
acquire(struct spinlock *lk)
{
  push_off(); // disable interrupts to avoid deadlock.
  if (holding(lk))
    panic("acquire");

  // On RISC-V, __atomic_exchange_n turns into an atomic swap:
  //   a5 = 1
  //   s1 = &lk->locked
  //   amoswap.w.aq a5, a5, (s1)
  //
  // Passing __ATOMIC_ACQUIRE to __atomic_exchange_n tells
  // the C compiler and the processor to not move loads or stores
  // past this point, to ensure that the critical section's memory
  // references happen strictly after the lock is acquired.
  while (__atomic_exchange_n(&lk->locked, 1, __ATOMIC_ACQUIRE) != 0)
    ;

  // Record info about lock acquisition for holding() and debugging.
  lk->cpu = mycpu();
}
```

Full function: [`acquire()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/spinlock.c#L21-L42).

1. **Interrupts off.** `push_off()` turns off interrupts on this hart and counts how deeply such calls are nested. It comes first, before the lock word is touched, for reasons the section on [interrupts](#why-interrupts-off) explains.
2. **The holding check.** If this hart already holds the lock, the swap below would spin forever, because the only hart that could release the lock is the one spinning. xv6 turns that silent hang into `panic("acquire")`.
3. **The swap loop.** `__atomic_exchange_n()` with `__ATOMIC_ACQUIRE` writes 1 into the lock word and returns the value that was there before, as one indivisible step. If the old value is 0, the lock was free and this hart has just taken it, so the loop ends. If the old value is 1, another hart holds the lock; writing 1 over 1 changes nothing, and the loop tries again.
4. **Recording the holder.** `lk->cpu = mycpu()` stores this hart's `struct cpu`. A plain store is enough here, because only the holder ever writes `cpu`.

The `__ATOMIC_ACQUIRE` argument adds ordering: no load or store that comes after the swap in the program may be performed before it, by the compiler or by the hardware. That keeps the critical section below the point where the lock is taken. The compiler meets this request by setting the aq bit of the swap, so one `amoswap.w.aq` instruction does both jobs and no separate fence is needed.

Figure 3 follows a contended acquisition. Hart 0 holds `kmem.lock`, and hart 1 calls `acquire()` on it.

![Two lanes, hart 0 on the left and hart 1 on the right, with time running down, and a narrow column in the middle showing the lock word. At the start the word is 1 and hart 0 is inside its critical section. Hart 1 calls push_off, finds that holding is false, and swaps: the swap returns 1 and the word stays 1. It swaps again and gets 1 again. Hart 0 then releases: it clears cpu, executes fence rw,w and stores 0, and the word becomes 0. Hart 1's next swap returns 0 and leaves 1 in the word. Hart 1 leaves the loop, stores its own struct cpu in lk->cpu and enters the critical section.](figures/contended.svg)

*Figure 3. A contended acquire(). Hart 1 swaps until a swap returns 0, which can only happen after hart 0's release has stored 0.*

Each failed swap in hart 1's loop still writes the word, so the waiting hart must hold the word's cache line in the exclusive state. With one waiter the line stays in that hart's cache until hart 0's release pulls it back. With several waiters, every swap takes the line away from the others, and it moves between them on every iteration. That traffic is the reason production locks spin on plain loads first, as the box at the end of the debugging section describes. The site's tour [spinlocks from the hardware up](https://xv6.jyotiprakash.org/tours/15-spinlocks-from-the-hardware-up.html) follows the same loop from the C source down to the instruction.

<Quiz id="q2" />

## release() {#release}

`release()` undoes the four steps in reverse order:

```c id="release-up"
void
release(struct spinlock *lk)
{
  if (!holding(lk))
    panic("release");

  lk->cpu = 0;

  // Release the lock, equivalent to lk->locked = 0.
  //
  // This code doesn't use a C assignment, since the C standard
  // implies that an assignment might be implemented with
  // multiple store instructions.
  //
  // ...
  // On RISC-V, this generates a fence instruction before the store:
  //   fence rw,w
  __atomic_store_n(&lk->locked, 0, __ATOMIC_RELEASE);

  pop_off();
}
```

Full function: [`release()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/spinlock.c#L45-L76).

1. **The holding check.** Releasing a lock that this hart does not hold is always a bug: the lock was never taken, or it was released twice, or another hart holds it. `panic("release")` stops the kernel at the faulty call.
2. **Clearing the holder.** `lk->cpu = 0` happens while the lock is still held. As soon as the lock word becomes 0, another hart can take the lock and write its own `struct cpu` into `cpu`. If `release()` cleared the field after the store, it could wipe out the new holder's record, and the new holder's own `release()` would then find `holding()` false and panic.
3. **The store of 0.** `__atomic_store_n()` with `__ATOMIC_RELEASE` becomes `fence rw,w` followed by `sw zero`. An aligned 4-byte store is already indivisible on RISC-V. What the release ordering adds is the fence, which makes every load and store of the critical section complete before the 0 becomes visible to other harts.
4. **Interrupts back.** `pop_off()` undoes the `push_off()` of `acquire()`, and turns interrupts on if this was the last lock the hart held and they were on before the first.

The comment explains why the code does not simply write `lk->locked = 0`: the C standard does not promise that an assignment is one store. The stronger reason is ordering. A plain assignment carries none, so the compiler may move stores of the critical section after it, and the hardware may make them visible after it. Either would let the next holder see the protected data half updated.

`pop_off()` comes last for a reason too. If it ran before the store, an interrupt could arrive on this hart while the lock word still says "held", and the handler might want the same lock. That is the deadlock of [the interrupts section](#why-interrupts-off).

<Quiz id="q3" />

## How acquire and release order memory {#ordering}

A lock must do more than keep two harts out of the critical section at the same time. The next holder must also see everything the previous holder wrote. [RISC-V's memory model](/riscv-loads-stores-and-memory-ordering#rvwmo) lets a hart's stores reach other harts in a different order from the one in its program, so this does not happen by itself.

Figure 4 shows a counter `n` protected by a lock. Hart 0 takes the lock, reads 7, writes 8 and releases. Then hart 1 takes the lock and reads `n`. The chain of guarantees that makes hart 1 read 8 has three links:

1. Hart 0's `fence rw,w` makes its store of 8 visible before its store of 0 to the lock word.
2. Hart 1's swap returns 0 only after it reads that store of 0, so the swap comes after hart 0's release.
3. The aq bit on hart 1's swap keeps its load of `n` after the swap.

![Two lanes, hart 0 on the left and hart 1 on the right, time running down. Hart 0: amoswap.w.aq gets 0, load n gives 7, store n = 8, fence rw,w, sw zero to the lock word. Hart 1: amoswap.w.aq returns 1 twice, then returns 0, then load n gives 8. Three numbered arrows: from the store of 8 down to the sw zero through the fence, labelled 1; from hart 0's sw zero across to the swap of hart 1 that returns 0, labelled 2; from that swap down to hart 1's load of n, labelled 3. A note at the bottom: without the fence, hart 1 can read 7.](figures/ordering.svg)

*Figure 4. Release and acquire pass the critical section's writes from one holder to the next. Each numbered arrow is one guarantee.*

Break the first link and the result goes wrong. Without the fence, hart 0's store of 8 can still be waiting in its store buffer when the 0 reaches the lock word. Hart 1 then takes the lock, reads 7, and writes 8 itself. Both harts held the lock in turn, both added 1, and `n` grew by only 1. Break the third link instead, and hart 1 can read `n` early, before its swap succeeds, and see the 7 that was there while hart 0 still held the lock.

The two builtins also restrain the compiler. Without them it may keep `n` in a register across the release, or load it before the acquire, because in single-threaded C nothing would tell the difference. [From C11 atomics to instructions](/riscv-atomics-lr-sc-and-amos#c11) lists what each memory order becomes on RISC-V.

> [!REALRUN] On a real machine
> The pinned kernel, built with the RISC-V GCC cross compiler, contains these instructions for the two functions in `kernel/kernel.asm` (selected lines; objdump interleaves the C source):
>
> ```text id="acquire-asm"
>   while (__atomic_exchange_n(&lk->locked, 1, __ATOMIC_ACQUIRE) != 0)
>     80000ba6:	87ba                	mv	a5,a4
>     80000ba8:	0cf4a7af          	amoswap.w.aq	a5,a5,(s1)
>     80000bac:	2781                	sext.w	a5,a5
>     80000bae:	ffe5                	bnez	a5,80000ba6 <acquire+0x1a>
>   lk->cpu = mycpu();
>     80000bb0:	4cb000ef          	jal	8000187a <mycpu>
>     80000bb4:	e888                	sd	a0,16(s1)
> ```
>
> ```text id="release-asm"
>   lk->cpu = 0;
>     80000c26:	0004b823          	sd	zero,16(s1)
>   __atomic_store_n(&lk->locked, 0, __ATOMIC_RELEASE);
>     80000c2a:	0310000f          	fence	rw,w
>     80000c2e:	0004a023          	sw	zero,0(s1)
> ```
>
> In both functions `s1` holds `lk`. In `acquire()`, `a4` holds the constant 1; each pass of the loop copies it into `a5`, swaps it with the lock word, and branches back while the old value is not 0. There is no fence after the loop: the aq bit carries the acquire ordering. The `sd ...,16(s1)` stores are `lk->cpu`, at offset 16 as in Figure 2, and in `release()` the fence comes after that store and before the `sw zero` that frees the lock. The addresses depend on the compiler version.

The whole protocol, with what fails if a step is taken out:

1. `push_off()`, a `csrrc` that clears `sstatus.SIE`. Without it, a handler on the same hart can wait for a lock its own hart holds.
2. The swap with acquire ordering, `amoswap.w.aq`. Without the swap, two harts can enter together; without the aq bit, the critical section can start before the lock is held.
3. `lk->cpu = mycpu()`, a plain store. Without it, `holding()` is never true, so the first `release()` panics with `release`; a second `acquire()` on the same hart would also spin instead of panicking.
4. The critical section.
5. `lk->cpu = 0`, a plain store. Without it, a free lock still names its old holder; done after step 6, it can erase the next holder's record.
6. The store of 0 with release ordering, `fence rw,w` then `sw zero`. Without the store the lock is never freed; without the fence the next holder can read stale data.
7. `pop_off()`, which sets `SIE` again if it was set before the first `push_off()`. Without it, `noff` never falls back to 0, so `release()` never turns interrupts back on, and the first `sched()` panics with `sched locks`.

<Quiz id="q4" />

## Why interrupts stay off while a lock is held {#why-interrupts-off}

A lock that only used the atomic swap would still deadlock a single hart. Take `sys_pause()`, the system call behind `pause()`, from [the sleep chapter](/xv6-sleep-and-wakeup#pause). It holds `tickslock` while it compares the tick counter. Suppose interrupts were on, and the timer interrupt arrived on hart 0 in the middle of that comparison. The trap goes to `kerneltrap()`, which calls `devintr()`, which calls [`clockintr()`](/xv6-device-interrupts-and-kerneltrap#clockintr), which on hart 0 starts with `acquire(&tickslock)`:

```c id="clockintr-up"
void
clockintr()
{
  if (cpuid() == 0) {
    acquire(&tickslock);
    ticks++;
    wakeup(&ticks);
    release(&tickslock);
  }
  // ...
}
```

Full function: [`clockintr()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/trap.c#L166-L180).

The lock word is 1, and its holder is the code the interrupt stopped, lower down on the same kernel stack of the same hart. That code can continue only after the handler returns, and the handler can return only after it gets the lock. Figure 5 draws the circle. In xv6 the handler would usually not spin: `holding()` would see that `lk->cpu` already names this hart and panic with `acquire`. Only an interrupt that arrived between the swap and the store of `lk->cpu` would leave the hart spinning for good. Either way the kernel stops. [The lab of the previous chapter](/xv6-one-time-slice#lab) produced this panic on purpose, with `p->lock` in the role of `tickslock`.

![One hart drawn as a stack of frames, the newest on top. At the bottom, sys_pause holds tickslock. A timer interrupt has pushed kernelvec, kerneltrap, devintr and clockintr on the same stack. clockintr calls acquire(&tickslock), whose swap returns 1 again and again. An arrow from the spinning acquire down to sys_pause says that it waits for the code below, and an arrow back up says that this code resumes only after the handler. Below, five steps show what xv6 does instead: acquire's push_off clears SIE, the timer interrupt stays pending, release's pop_off sets SIE again, the hart now takes the interrupt, and clockintr finds tickslock free.](figures/irq-deadlock.svg)

*Figure 5. A handler that wants a lock held by the code it interrupted can never get it. With interrupts off while any lock is held, the interrupt waits until the release instead.*

xv6's rule is simple: a hart that holds any spinlock has its interrupts off. The interrupt is not lost. It stays pending in the hardware, and the hart takes it as soon as `release()` turns interrupts on again.

xv6 applies the rule to every lock, including locks that no handler takes. Tracking which locks a handler can reach is error-prone, because the paths are indirect: `clockintr()` calls `wakeup()`, which takes the lock of every process in the table; the UART's handler passes each typed character to `consoleintr()`, which takes `cons.lock`; and the disk's handler takes `disk.vdisk_lock`. One rule for all locks is easy to check.

Holding interrupts off also has two other effects that the kernel relies on:

- **No preemption inside a critical section.** A timer interrupt in kernel code makes `kerneltrap()` [call `yield()`](xv6:kernel/trap.c#L158). A thread switched away while holding a spinlock would leave every other thread that needs the lock spinning on a holder that is not running. With interrupts off, this cannot happen.
- **A stable `mycpu()`.** The comment in `push_off()` gives this reason: with interrupts off, the thread cannot be moved to another hart, so `holding()` and the store of `lk->cpu` describe the hart the code is really on.

Interrupts off and the swap solve different problems, and a lock needs both. Turning interrupts off stops the code on this hart from being interleaved with its own handlers; the swap stops other harts. A handler on hart 1 that wants `tickslock` while hart 0 holds it simply spins until hart 0 releases. That wait ends, because hart 0 keeps running.

The price is latency. While a hart holds a spinlock, a device interrupt directed at it has to wait, which is one more reason to keep critical sections short.

<Quiz id="q5" />

## push_off() and pop_off() {#push-off}

Plain `intr_off()` in `acquire()` and `intr_on()` in `release()` would break as soon as a hart holds two locks. Suppose it acquires lock A, then lock B, then releases B. A naive `release()` would turn interrupts on while A is still held, and the deadlock of the previous section would be back. It would also go wrong when a lock is taken with interrupts already off, for example inside `clockintr()`, which runs in a trap handler: the release would turn on interrupts that the handler expects to stay off.

The two plain helpers are one CSR instruction each:

```c id="intr-on-off-up"
// enable device interrupts
static inline void
intr_on()
{
  s_sstatus(SSTATUS_SIE);
}

// disable device interrupts
static inline void
intr_off()
{
  c_sstatus(SSTATUS_SIE);
}
```

Source: [`kernel/riscv.h`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/riscv.h#L308-L320).

[`s_sstatus()`](xv6:kernel/riscv.h#s_sstatus) is a single `csrs` and [`c_sstatus()`](xv6:kernel/riscv.h#c_sstatus) a single `csrc`, which set or clear the given bits of `sstatus` in one step. `push_off()` and `pop_off()` behave like these two, but they count:

```c id="push-off-up"
void
push_off(void)
{
  // disable interrupts to prevent an involuntary context
  // switch while using mycpu().
  uint64 flags = rc_sstatus(SSTATUS_SIE);
  int old = !!(flags & SSTATUS_SIE);

  if (mycpu()->noff == 0)
    mycpu()->intena = old;
  mycpu()->noff += 1;
}
```

Full function: [`push_off()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/spinlock.c#L92-L103).

[`rc_sstatus()`](xv6:kernel/riscv.h#rc_sstatus) is one `csrrc` instruction: it reads `sstatus` and clears the `SIE` bit in the same step, so the old value and the change belong to the same instant. `SIE` is bit 1, worth 2, so `flags & SSTATUS_SIE` is 0 or 2, and `!!` turns that into 0 or 1. Only after interrupts are off does `push_off()` call `mycpu()`.

Two fields of the hart's `struct cpu` keep the state:

- `noff` is the nesting depth: how many `push_off()` calls have not yet been matched by a `pop_off()`.
- `intena` records whether interrupts were on before the outermost `push_off()`. It is written only when `noff` goes from 0 to 1, so an inner call cannot overwrite it with the 0 it finds.

```c id="pop-off-up"
void
pop_off(void)
{
  struct cpu *c = mycpu();
  if (intr_get())
    panic("pop_off - interruptible");
  if (c->noff < 1)
    panic("pop_off");
  c->noff -= 1;
  if (c->noff == 0 && c->intena)
    intr_on();
}
```

Full function: [`pop_off()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/spinlock.c#L105-L116).

`pop_off()` first checks two things. Interrupts must be off, since they have been off since the matching `push_off()`; if they are on, some code turned them on while a lock was held. And `noff` must be at least 1, or there is no `push_off()` to match. Then it lowers `noff`, and turns interrupts on only when the count reaches 0 and `intena` says they were on at the start.

Figure 6 traces two locks taken one inside the other, once from code with interrupts on, such as a system call, and once from code with interrupts already off, such as an interrupt handler.

![Two tables side by side, one row per step: start, acquire A, acquire B, release B, release A, with columns noff, intena and SIE. Left, starting with interrupts on: noff goes 0, 1, 2, 1, 0; intena is unset at the start and then 1 in every row; SIE goes 1, 0, 0, 0, 1. Right, starting with interrupts off: noff goes 0, 1, 2, 1, 0; intena is 0 from the first acquire on; SIE is 0 in every row. The release B row is highlighted on the left: SIE stays 0 because noff is still 1.](figures/nesting.svg)

*Figure 6. noff and intena through two nested locks. Interrupts come back only at the release that brings noff to 0, and only if they were on before the first acquire.*

The left side can be watched in the real kernel. The patch below adds the same nesting at the start of `sys_pause()`, which takes `p->lock` inside `tickslock` anyway when it calls `sleep_prepare()`, and prints the two fields of `struct cpu` and the `SIE` bit after each step:

```diff id="nest-diff"
--- a/kernel/sysproc.c
+++ b/kernel/sysproc.c
@@ -73,7 +73,17 @@
   argint(0, &n);
   if (n < 0)
     n = 0;
+#define PROBE(s) printk("%s: noff %d intena %d SIE %d\n", (s), \
+                        mycpu()->noff, mycpu()->intena, intr_get())
   acquire(&tickslock);
+  PROBE("acquire tickslock");
+  acquire(&myproc()->lock);
+  PROBE("acquire p->lock");
+  release(&myproc()->lock);
+  PROBE("release p->lock");
+  release(&tickslock);
+  printk("release tickslock: noff %d SIE %d\n", mycpu()->noff, intr_get());
+  acquire(&tickslock);
   ticks0 = ticks;
   while (ticks - ticks0 < n) {
     if (killed(myproc())) {
```

The user program `zombie` forks a child and then calls `pause(5)`. Booted on one hart, the patched kernel prints:

```text id="nest-out"
$ zombie
acquire tickslock: noff 1 intena 1 SIE 0
acquire p->lock: noff 2 intena 1 SIE 0
release p->lock: noff 1 intena 1 SIE 0
release tickslock: noff 0 SIE 1
$ 
```

The system call runs with interrupts on, because `usertrap()` turns them on before it calls `syscall()`, so the first `push_off()` records `intena` 1. Releasing `p->lock` brings `noff` down to 1 and leaves `SIE` at 0. Only the release of `tickslock` turns interrupts back on. The last line does not print `intena`: once `noff` is 0 the field means nothing, and any interrupt taken at that moment may already have overwritten it with the 0 that its handler's first `push_off()` found. The last line also calls `mycpu()` with interrupts on, which is safe here only because a kernel with one hart has nowhere to move the thread to.

`noff` and `intena` describe what a thread is doing, but they live in the hart's `struct cpu`, because the kernel also takes locks where there is no process, at boot and in the scheduler. `sched()` therefore carries `intena` across a context switch by hand, as [the scheduler chapter](/xv6-scheduler-and-swtch#sched) explains, and the scheduler [clears it](/xv6-scheduler-and-swtch#intena-reset) after `swtch` returns.

**Problem.** A timer interrupt reaches hart 0 while a process runs in user mode. `usertrap()` calls `devintr()`, which calls `clockintr()`. That function acquires `tickslock`, and inside it [`wakeup()`](xv6:kernel/proc.c#wakeup) acquires and releases the lock of each of the 64 process slots in turn. How many `push_off()` calls does `clockintr()` make, what is the largest value `noff` reaches, and what are `intena` and `SIE` when `clockintr()` returns?

> [!SOLUTION] Show solution
>
> 1. The trap itself turned interrupts off: on entry the hart copies `SIE` into `SPIE` and clears `SIE`, and `usertrap()` turns them on again only for system calls. So `clockintr()` starts with `SIE` 0 and `noff` 0, since a process running in user mode holds no spinlock.
> 2. Every `acquire()` calls `push_off()` once. There is one for `tickslock` and one for each process lock:
>
>    $$
>    1 + 64 = 65.
>    $$
>
> 3. `acquire(&tickslock)` raises `noff` from 0 to 1 and, as the outermost call, records `intena` 0, because it found `SIE` already clear. Each process lock raises `noff` to 2, and its `release()` brings it back to 1 before the next one is taken, so the largest value is 2.
> 4. `release(&tickslock)` brings `noff` to 0, but `intena` is 0, so `pop_off()` does not call `intr_on()`. `clockintr()` returns with `intena` 0 and `SIE` 0, the state it started in. Interrupts come back later. For a timer interrupt `usertrap()` calls `yield()`, and the scheduler turns them on; otherwise the `sret` back to user mode does.

<Quiz id="q6" />

<Quiz id="q7" />

## Debugging lock problems {#debugging}

Lock bugs show up in three ways: a panic, a hang, or wrong data.

**Panics.** The checks in `spinlock.c` and [`sched()`](xv6:kernel/proc.c#sched) turn the most common mistakes into an immediate stop at the faulty call:

| Message | Meaning |
|---|---|
| `panic: acquire` | this hart already holds the lock it is acquiring |
| `panic: release` | this hart releases a lock it does not hold |
| `panic: pop_off` | more `pop_off()` calls than `push_off()` calls |
| `panic: pop_off - interruptible` | interrupts were turned on while a lock was held |
| `panic: sched locks` | a thread gave up the CPU while holding a spinlock other than its `p->lock` |

The fix for `panic: acquire` is to change the code path and keep the check. The usual cause is a function that takes a lock and then calls another function that takes the same lock. xv6's answer is a convention: a helper that needs a lock says so in a comment and expects its caller to hold it, as [`freeproc()`](xv6:kernel/proc.c#freeproc) does with "p->lock must be held". Give every new lock a descriptive name in `initlock()` too, since the name costs nothing at run time.

None of these messages names the lock. `panic()` prints only its string, so the `name` field helps only once you look at the lock: in gdb, with a breakpoint on `panic`, by moving `up` to the frame of `acquire()` and printing `lk->name`, or with a `printk()` added before the panic, which is what [the lab](#lab) does.

The last row catches a thread that sleeps while holding a spinlock. A thread that calls `sched()` must hold its own `p->lock` and nothing else, so [`sched()` panics](/xv6-scheduler-and-swtch#sched) unless `noff` is exactly 1. Deleting the `release(&tickslock)` before `sleep()` in `sys_pause()` breaks that rule. The process would go to sleep still holding `tickslock`, and the timer handler would need that lock to wake it.

```diff id="schedlocks-diff"
--- a/kernel/sysproc.c
+++ b/kernel/sysproc.c
@@ -81,7 +81,6 @@
       return -1;
     }
     sleep_prepare(&ticks);
-    release(&tickslock);
     sleep();
     acquire(&tickslock);
   }
```

```text id="schedlocks-out"
$ zombie
panic: sched locks
```

`sleep()` takes `p->lock`, which makes `noff` 2, and `sched()` refuses to switch.

**Hangs.** A deadlock gives no message at all. The console stops, and the QEMU process keeps a host core busy for every hart that spins in `acquire()`, since spinning is a busy loop with interrupts off. Attach gdb, interrupt, and look at each hart: a hart stopped in `acquire()` shows the lock it wants in `lk`, its name in `lk->name`, and the holder in `lk->cpu`, which points into the array `cpus`. If hart 0 waits for a lock that hart 1 holds while hart 1 waits for a lock that hart 0 holds, two code paths take the same two locks in opposite orders. [The next chapter](/xv6-sleeplocks-and-lock-ordering#lock-order) lists xv6's lock order, which exists to prevent exactly that.

**Wrong data.** A missing lock produces neither a panic nor a hang. A page handed out twice, a lost increment or a corrupted list shows up later, somewhere else, and only on some runs; adding a `printk()` to hunt it down changes the timing and can make it disappear. The checks above cannot see a lock that was never taken, so the defence is a clear statement, for each shared field, of which lock protects it, as [struct proc](/xv6-struct-proc#locking) gives for the process table.

<Quiz id="q8" />

> [!DEEPER] Going deeper
> **The older spinlock.** The RISC-V xv6 book describes an older version of this file, in which `acquire()` swaps with `__sync_lock_test_and_set(&lk->locked, 1)` and then calls `__sync_synchronize()`, and `release()` calls `__sync_synchronize()` and then `__sync_lock_release(&lk->locked)`. Each `__sync_synchronize()` is a full `fence rw,rw`, stronger than a lock needs, and the book shows the release compiled to an `amoswap.w` that stores zero. The book's `push_off()` reads `SIE` with `intr_get()` and then calls `intr_off()`, two steps where the pinned code uses one `csrrc`, and its `intr_on()` and `intr_off()` read `sstatus`, change one bit and write it back.
>
> **LR/SC instead of a swap.** The same lock can be written with `lr.w` and `sc.w`: load-reserve the word, branch back if it is 1, store-conditional a 1, and branch back if the store failed because another hart wrote the word in between. The compiler chose `amoswap.w.aq` because a swap does the job in one instruction; [the atomics chapter](/riscv-atomics-lr-sc-and-amos#spinlock) writes both forms.
>
> **Spinning more politely.** xv6 spins on the swap itself, so every waiting hart writes the lock's cache line on every iteration. Test-and-test-and-set spins on plain loads and swaps only when the word reads 0, so waiters spin in their own caches ([the coherence chapter](/a-primer-on-cache-coherence-protocols#atomics-spinlocks) measures the difference). Neither is fair: a hart can lose the race over and over. A ticket lock hands the lock out in arrival order: each waiter takes a number with an atomic add and waits until a second counter reaches it. Linux uses queued spinlocks on most architectures, in which each waiter spins on a flag of its own.
>
> **Reading the code online.** xv6, line by line, shows [acquire()](xv6:kernel/spinlock.c#acquire), [release()](xv6:kernel/spinlock.c#release), [push_off()](xv6:kernel/spinlock.c#push_off) and [pop_off()](xv6:kernel/spinlock.c#pop_off), with concept pages on [spinlocks](xv6:concept/spinlock) and on [locks that turn interrupts off](xv6:concept/interrupt-disabling-locks).

## Lab: a panic that names the lock {#lab}

The first row of the debugging table is easy to provoke, and a small change makes its message say which lock was taken twice.

**Read.** Read [acquire()](xv6:kernel/spinlock.c#acquire), [holding()](xv6:kernel/spinlock.c#holding) and [panic()](xv6:kernel/printk.c#panic). Note what `panic()` prints: `panic: `, its string and a newline.

**Run.** Boot the unchanged kernel on one hart with `make CPUS=1 qemu` and run `zombie`. It forks a child, sleeps for a few ticks in `pause()`, and the prompt comes back.

**Change.** Make `sys_pause()` take `tickslock` twice:

```diff id="twice-diff"
--- a/kernel/sysproc.c
+++ b/kernel/sysproc.c
@@ -74,6 +74,7 @@
   if (n < 0)
     n = 0;
   acquire(&tickslock);
+  acquire(&tickslock);
   ticks0 = ticks;
   while (ticks - ticks0 < n) {
     if (killed(myproc())) {
```

**Observe.** Rebuild, boot on one hart and run `zombie` again. The kernel stops as soon as the program sleeps:

```text id="twice-out"
$ zombie
panic: acquire
```

The first `acquire()` took the lock and recorded this hart in `cpu`. The second found the lock held by the same hart, and `holding()` stopped it before the swap. Without that check the hart would spin with interrupts off, and the only symptom would be a frozen console.

**Change again.** Keep the double acquire and make `acquire()` print the lock's name before it panics:

```diff id="named-diff"
--- a/kernel/spinlock.c
+++ b/kernel/spinlock.c
@@ -22,8 +22,10 @@
 acquire(struct spinlock *lk)
 {
   push_off(); // disable interrupts to avoid deadlock.
-  if (holding(lk))
+  if (holding(lk)) {
+    printk("acquire: %s is already held by this hart\n", lk->name);
     panic("acquire");
+  }
 
   // On RISC-V, __atomic_exchange_n turns into an atomic swap:
   //   a5 = 1
```

**Check.** The same run now names the lock:

```text id="named-out"
$ zombie
acquire: time is already held by this hart
panic: acquire
```

The name `time` comes from the `initlock()` call for `tickslock` in `trapinit()`. The `printk()` is safe at that point because it takes a different lock, the printer's `pr.lock`. Press `Ctrl-a x` to leave QEMU, and restore the kernel sources with `git checkout kernel`.

A lock that is never released twice and never taken twice can still deadlock when two harts take two locks in opposite orders. [Sleep-locks, lock ordering and the races xv6 avoids](/xv6-sleeplocks-and-lock-ordering) takes up that problem, together with the lock that may be held across a disk read.
