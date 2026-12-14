---
title: "Synchronization in Real Systems"
slug: "synchronization-in-real-systems"
date: "2026-12-13"
updated: "2026-12-13"
description: "What Linux, Windows and POSIX actually provide for synchronization: kernel atomics and spinlocks with preemption control, dispatcher objects, the pthread API with robust mutexes, read-copy-update, and lock-free structures. A measurement shows when a compare-and-swap loop beats a mutex."
tags: [operating-systems, synchronization, linux-kernel, spinlock, rcu, posix-threads, lock-free, windows]
series: "Operating Systems"
series_order: 23
teaches: [linux-spinlocks, rcu-intro, posix-sync-api, lock-free-intro]
mentions: [futex, priority-inversion-inheritance, fences-and-acquire-release, compare-and-swap, spinlock, test-and-test-and-set, preemption, lockdep, aba-problem, rwlock, condition-variable, counting-semaphore, seqlock, robust-mutex, false-sharing]
prerequisites: [synchronization, mutexes, semaphores, monitors, readers-writers-problem]
merged_from: []
---

The earlier chapters built locks, semaphores, condition variables and monitors from first principles. This chapter looks at what real systems provide: atomic integers, spinlocks and preemption control inside Linux, then Windows, the POSIX thread API, read-copy-update and lock-free data structures.

**Prerequisites:** [Race conditions](/synchronization), [hardware support for locks](/mutexes), [semaphores](/semaphores), [monitors and condition variables](/monitors) and [read-write locks](/readers-writers-problem#rwlock).

## The pid race, closed by a spinlock {#pid-race}

Two `fork()` calls running on different CPUs [race](/synchronization#kernel-races) for the next process ID: if both read the same "next free pid", both children receive the same number, such as 2615. Every kernel must close this race, and Linux closes it with a spinlock.

The function `alloc_pid()` in the file `kernel/pid.c` allocates the number, and the file declares a lock for it:

- `DEFINE_SPINLOCK(pidmap_lock)` declares a spinlock named `pidmap_lock`, initially free.
- The attribute `__cacheline_aligned_in_smp` places the lock at the start of a cache line on SMP (symmetric multiprocessing) kernels, where several CPUs share one memory. Alone in its line, the lock is not slowed by writes to a neighbouring variable, a slowdown called false sharing.

Inside `alloc_pid()`, the kernel takes `pidmap_lock`, calls `idr_alloc_cyclic()`, and releases the lock. The IDR is the kernel's integer-ID allocator: `idr_alloc_cyclic()` returns a free number between `pid_min` and `pid_max`, searching onward from the last number handed out and wrapping around at the top. Its last argument, `GFP_ATOMIC`, is a memory-allocation flag (GFP stands for "get free pages") saying that the allocation must not sleep, because the caller holds a spinlock.

With the lock held, two `fork()` calls on different CPUs take turns: one picks 2615 and records it before the other starts looking.

## atomic_t: one variable, one instruction {#atomic-t}

The cheapest tool in the kernel protects a single integer, such as a reference count or a statistic. The kernel's type for it is `atomic_t`, and on x86 its increment is a single instruction:

```c id="atomic-t"
/* include/linux/types.h */
typedef struct {
    int __aligned(sizeof(int)) counter;
} atomic_t;

/* arch/x86/include/asm/atomic.h */
static __always_inline void arch_atomic_inc(atomic_t *v)
{
    asm_inline volatile(LOCK_PREFIX "incl %0"
             : "+m" (v->counter) :: "memory");
}
```

**The type.** An `atomic_t` is an `int` wrapped in a struct. The wrapper is deliberate: `counter++` on an `atomic_t` does not compile, so nobody can update it by accident with an ordinary, splittable read-modify-write. The attribute `__aligned(sizeof(int))` puts the counter at an address that is a multiple of 4, so the CPU reads and writes it in one piece. Code uses it only through functions such as `atomic_set()`, `atomic_read()`, `atomic_add()`, `atomic_sub()`, `atomic_inc()` and `atomic_dec_and_test()`; on x86, `atomic_inc()` ends up in the function shown.

**The instruction.** `incl` adds 1 to a 32-bit value in memory. `LOCK_PREFIX` puts the `lock` prefix in front of it, which the [hardware chapter](/mutexes#atomic-instructions) introduced: the CPU holds the counter's cache line exclusively from the read to the write, so no other CPU can touch the value in between. The constraint `"+m"` says that the counter in memory is both read and written. The clobber `"memory"` tells the compiler that this instruction may touch any memory, so the compiler may not move other loads and stores across it.

The kernel code runs in a user program once a few kernel macros are replaced by stand-ins. Four threads each perform 1,000,000 increments on an `atomic_t` and on a plain `int`: the `atomic_t` ends at exactly 4,000,000 every time, while the plain `int` loses updates. Disassembling the program shows the single instruction `lock incl (%rax)` for the atomic increment.

In miniature, two threads that each run `count++` as load, add and store can be interleaved in 20 ways, and only 2 of them end at 2, the ones where one thread finishes before the other starts. With one indivisible step each, as `lock incl` makes it, both of the 2 orders end at 2.

<ProsesReplay input="verify/proses/race-tree.json" label="Replay the 20 schedules of two count++ threads in Proses" />

An atomic integer is enough when the shared state is one variable. When several variables must change together, such as a list head and a count, the kernel needs a lock.

## The kernel spinlock {#kernel-spinlock}

A Linux spinlock is the lock of choice for short critical sections on a multiprocessor. On an SMP kernel, `spin_lock()` ends up in the function below. Two annotation lines for the static analyser are left out.

```c id="raw-spin-lock"
/* include/linux/spinlock_api_smp.h */
static inline void __raw_spin_lock(raw_spinlock_t *lock)
{
    preempt_disable();
    spin_acquire(&lock->dep_map, 0, 0, _RET_IP_);
    LOCK_CONTENDED(lock, do_raw_spin_trylock, do_raw_spin_lock);
}

static inline void __raw_spin_unlock(raw_spinlock_t *lock)
{
    spin_release(&lock->dep_map, _RET_IP_);
    do_raw_spin_unlock(lock);
    preempt_enable();
}
```

The lock function does three things in order.

1. `preempt_disable()` comes first, before the lock is taken. From here until the matching `preempt_enable()`, the scheduler will not switch this CPU to another task.
2. `spin_acquire()` only informs lockdep, the kernel's lock-order validator, that this lock was taken; `dep_map` is lockdep's record of the lock and `_RET_IP_` is the caller's return address, so that a report can name the code. In kernels built without lock debugging the call compiles to nothing. Lockdep and the deadlocks it catches are covered in [deadlock detection](/deadlock-detection-and-recovery#lockdep).
3. `LOCK_CONTENDED()` normally just calls `do_raw_spin_lock(lock)`, which spins until the lock is free. When lock statistics are compiled in, it first tries `do_raw_spin_trylock()` once and, if that fails, records the wait before spinning.

Releasing reverses the order: free the lock, then re-enable preemption.

**Why preemption must be off.** Suppose a task holding a spinlock were preempted. Tasks on other CPUs that want the lock would spin for the whole slice of whatever runs instead, while the holder cannot run. Worse, a task on the same CPU that asks for the lock spins on a lock whose holder cannot run. If the spinner has preemption off, as `spin_lock()` arranges before spinning, it never gives up the CPU and the CPU hangs. Even with preemption on, it burns its whole slice, which the replay below measures. Keeping preemption off while the lock is held rules out both cases, and it is why spinlock critical sections must be short.

With preemption left on, the cost is easy to see. Three threads share one CPU in slices of 4 steps, each taking a test-and-set lock twice. Of 102 CPU steps, 48 (47 percent) test a lock that cannot be free, because its holder waits for the spinner's CPU.

<ProsesReplay input="verify/proses/spin-one-cpu.json" label="Replay three spinners on one CPU in Proses" />

<details><summary>Full program</summary>

The program below wraps the kernel lines of this section and the previous one in stand-ins and runs them in four threads. Its spinlock is a test-and-test-and-set loop as in the [hardware chapter](/mutexes#ttas), and `preempt_count` is a per-thread variable.

```c title="kshim.c"
/* A user-space model of two pieces of Linux kernel code: atomic_t with the
 * x86 arch_atomic_inc(), and the SMP spinlock __raw_spin_lock()/__raw_spin_unlock().
 * The kernel lines are copied unchanged (tabs turned into spaces, the static-analysis
 * annotation lines __acquires/__releases left out); everything around them is a
 * small stand-in so that they compile and run as an ordinary threaded program.
 * Four threads each add 1,000,000 to three counters: an atomic_t, a plain int
 * protected by the spinlock, and a plain int with no protection at all. */
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>

/* Stand-ins for kernel macros used by the copied lines. glibc's headers
 * already define __always_inline with the kernel's meaning. */
#ifndef __always_inline
#define __always_inline inline __attribute__((always_inline))
#endif
#define __aligned(x) __attribute__((aligned(x)))
#define asm_inline __asm__
#define LOCK_PREFIX "lock; "

/* include/linux/types.h */
typedef struct {
    int __aligned(sizeof(int)) counter;
} atomic_t;

/* arch/x86/include/asm/atomic.h */
static __always_inline void arch_atomic_inc(atomic_t *v)
{
    asm_inline volatile(LOCK_PREFIX "incl %0"
             : "+m" (v->counter) :: "memory");
}

/* Stand-ins for the spinlock's helpers. preempt_count is per thread here,
 * as it is per task in the kernel. lockdep is not modelled. */
static _Thread_local int preempt_count, max_preempt_count;
#define preempt_disable() do { if (++preempt_count > max_preempt_count) max_preempt_count = preempt_count; } while (0)
#define preempt_enable() do { --preempt_count; } while (0)
struct lockdep_map { int unused; };
typedef struct { atomic_int locked; struct lockdep_map dep_map; } raw_spinlock_t;
#define _RET_IP_ ((unsigned long)__builtin_return_address(0))
#define spin_acquire(map, sub, try, ip) ((void)(map), (void)(ip))
#define spin_release(map, ip) ((void)(map), (void)(ip))
#define LOCK_CONTENDED(_lock, try, lock) lock(_lock)
static void do_raw_spin_lock(raw_spinlock_t *lock)
{
    for (;;) {                       /* test-and-test-and-set */
        while (atomic_load_explicit(&lock->locked, memory_order_relaxed))
            ;
        if (!atomic_exchange_explicit(&lock->locked, 1, memory_order_acquire))
            return;
    }
}
static void do_raw_spin_unlock(raw_spinlock_t *lock)
{
    atomic_store_explicit(&lock->locked, 0, memory_order_release);
}

/* include/linux/spinlock_api_smp.h */
static inline void __raw_spin_lock(raw_spinlock_t *lock)
{
    preempt_disable();
    spin_acquire(&lock->dep_map, 0, 0, _RET_IP_);
    LOCK_CONTENDED(lock, do_raw_spin_trylock, do_raw_spin_lock);
}

static inline void __raw_spin_unlock(raw_spinlock_t *lock)
{
    spin_release(&lock->dep_map, _RET_IP_);
    do_raw_spin_unlock(lock);
    preempt_enable();
}

#define THREADS 4
#define EACH 1000000
static atomic_t hits;
static raw_spinlock_t lock;
static int locked_count, plain_count, max_seen;

static void *work(void *arg)
{
    for (int i = 0; i < EACH; i++) {
        arch_atomic_inc(&hits);
        __raw_spin_lock(&lock);
        locked_count++;
        if (preempt_count > max_seen)
            max_seen = preempt_count;
        __raw_spin_unlock(&lock);
        plain_count++;               /* a data race, on purpose */
    }
    return arg;
}

int main(void)
{
    pthread_t t[THREADS];
    for (int i = 0; i < THREADS; i++)
        pthread_create(&t[i], NULL, work, NULL);
    for (int i = 0; i < THREADS; i++)
        pthread_join(t[i], NULL);
    printf("expected            %d\n", THREADS * EACH);
    printf("atomic_t counter    %d\n", hits.counter);
    printf("spinlock counter    %d\n", locked_count);
    printf("plain int counter   %s\n", plain_count < THREADS * EACH ? "lost updates" : "no loss this time");
    printf("preempt_count while holding the lock: %d\n", max_seen);
    return 0;
}
```

```text output-of="kshim"
expected            4000000
atomic_t counter    4000000
spinlock counter    4000000
plain int counter   lost updates
preempt_count while holding the lock: 1
```

</details>

> [!DEEPER] Going deeper: what do_raw_spin_lock() is on x86
>
> On x86 the arch-level lock is a queued spinlock. Its fast path is a single compare-and-swap of the lock word from 0 to 1. Under contention each waiter appends a node to a queue and spins on a flag in its own node, so every waiter watches a different cache line, and the lock passes to waiters in arrival order. Older kernels used ticket locks, which were also first-come first-served but made every waiter spin on the same line. Plain test-and-set gives no fairness at all. On kernels built with the real-time patch set (PREEMPT_RT), `spinlock_t` becomes a sleeping lock with priority inheritance, and only `raw_spinlock_t` still spins; that is why the core code above takes a `raw_spinlock_t`.
>
> A teaching kernel shows the basic recipe in a few lines. In xv6, [acquire()](xv6:kernel/spinlock.c#acquire) first calls [push_off()](xv6:kernel/spinlock.c#push_off), which turns interrupts off on this CPU and counts nested calls, so that it takes two `pop_off()` calls to undo two. Then it spins on an atomic swap of the lock word, with acquire ordering, until the swap finds the word clear. [release()](xv6:kernel/spinlock.c#release) clears the word with release ordering and calls [pop_off()](xv6:kernel/spinlock.c#pop_off). With interrupts off, the timer cannot preempt the holder, which gives xv6 the effect of `preempt_disable()`. Its lock is a plain swap loop, with no queue and no fairness.

### preempt_count: when may the kernel switch tasks? {#preempt-count}

`preempt_disable()` does not touch the scheduler. Each task has a counter, `preempt_count`, and disabling preemption just adds 1 to it:

```c id="preempt-macros"
/* include/linux/preempt.h */
#define preempt_disable() \
do { \
    preempt_count_inc(); \
    barrier(); \
} while (0)

#define preemptible()   (preempt_count() == 0 && !irqs_disabled())

#define preempt_enable() \
do { \
    barrier(); \
    if (unlikely(preempt_count_dec_and_test())) \
        __preempt_schedule(); \
} while (0)
```

- `barrier()` is a compiler barrier: the compiler may not move memory reads and writes across this point, so the code of the critical section stays between the two macros.
- `preemptible()` says when the kernel may switch away from the current task: its count is 0 and interrupts are enabled on this CPU (`irqs_disabled()` is false). IRQ stands for interrupt request.
- `preempt_enable()` subtracts 1. If the count reaches 0 and the scheduler has asked for a switch in the meantime, it calls the scheduler right there.

Each spinlock taken adds 1 and each one released subtracts 1, so a count of 0 means that the task holds no spinlock. Figure 1 follows a task through two nested locks.

![Six rows, one per step. Kernel code with no lock held: count 0, preemptible yes. spin_lock(&a): count 1, no. spin_lock(&b): count 2, no. A timer interrupt asks for a task switch: count still 2, no, and the switch is marked pending. spin_unlock(&b): count 1, no, still pending. spin_unlock(&a): count 0, yes, and the pending switch happens at this point.](figures/preempt-count-trace.svg)

*Figure 1. preempt_count while a task takes two spinlocks and a timer interrupt asks for a switch.*

The timer interrupt in step 4 finds the count at 2, so the scheduler only marks the switch as pending. Releasing `b` brings the count to 1, which still forbids the switch. Releasing `a` brings it to 0, and `preempt_enable()` performs the pending switch inside `spin_unlock(&a)`.

> [!DEEPER] Going deeper: the other bits of preempt_count
>
> The counter in the trace is only the low 8 bits of `preempt_count`. The next 8 bits count disabled software interrupts (bottom halves), the next 4 count hardware-interrupt handlers running on this CPU, and the next 4 count non-maskable interrupts. Any non-zero field blocks preemption, which is how the kernel knows that it is in interrupt context and must not sleep there. On x86 the top bit, `0x80000000`, holds an inverted "need reschedule" flag. Because the flag is stored inverted, the whole word is 0 exactly when the count is 0 and a reschedule is wanted, so the check in `preempt_enable()` is one decrement-and-test-for-zero instruction.
>
> The `do { ... } while (0)` wrapper in the macros makes a multi-statement macro behave like one C statement, so it works after an `if` without braces.

<Quiz id="q1" />

### One CPU: a spinlock that never spins {#uniprocessor}

A kernel built for a single CPU uses a different header for its locks:

```c id="up-lock"
/* include/linux/spinlock_api_up.h */
#define ___LOCK_(lock) \
  do { __acquire(lock); (void)(lock); } while (0)

#define __LOCK(lock, ...) \
  do { preempt_disable(); ___LOCK_##__VA_ARGS__(lock); } while (0)

#define _raw_spin_lock(lock)            __LOCK(lock)
```

`_raw_spin_lock()` is `__LOCK()`, and `__LOCK()` is `preempt_disable()` followed by `___LOCK_`, because `##__VA_ARGS__` pastes nothing when no extra argument is given. `___LOCK_` produces no instruction at all: `__acquire()` is a note for the static analyser, and `(void)(lock)` only silences an unused-variable warning.

So on one CPU a spinlock only disables preemption: no other CPU could hold the lock, and no other task on this CPU can run before the release. Without kernel preemption, `preempt_disable()` itself becomes `barrier()`, and `spin_lock()` compiles to a compiler barrier alone, since a task in kernel code is then switched only when it blocks or returns to user mode.

<Quiz id="q2" />

### Interrupt handlers: spin_lock_irqsave() {#irq-variants}

Preemption is not the only thing that can interrupt a critical section. If an interrupt handler uses the same data, a plain `spin_lock()` is not enough. Suppose a driver's code holds the lock when its device raises an interrupt on the same CPU. The handler runs at once, on top of that code, and asks for the same lock. The lock holder cannot continue until the handler returns, and the handler spins until the holder releases: the CPU is stuck forever.

The fix is to disable interrupts on the local CPU while holding a lock that a handler also takes. Linux offers a family of variants:

| Call | Also disables | Use when the lock is also taken in |
|:--|:--|:--|
| `spin_lock()` | nothing more | process context only |
| `spin_lock_bh()` | software interrupts | a softirq or tasklet |
| `spin_lock_irq()` | hardware interrupts | an interrupt handler |
| `spin_lock_irqsave()` | hardware interrupts | an interrupt handler, when interrupts may already be off |

`spin_lock_irq()` re-enables interrupts unconditionally on release, which is wrong if the caller had them disabled already. `spin_lock_irqsave(lock, flags)` saves the previous interrupt state in `flags`, and `spin_unlock_irqrestore()` restores it, so it is safe in any context. Disabling interrupts affects only the local CPU; a handler on another CPU just spins until the lock is released. On a one-CPU kernel, `spin_lock_irqsave()` becomes `local_irq_save(flags)` followed by `__LOCK()`.

<Quiz id="q3" />

### Which kernel tool, when {#kernel-rules}

The kernel's rules follow from what each tool costs:

| Situation | Linux uses |
|:--|:--|
| one variable, such as a counter | `atomic_t` |
| one CPU, short critical section | disable preemption |
| several CPUs, short critical section | spinlock |
| critical section that is long or may sleep | `mutex_lock()`, or a semaphore with `down()` and `up()` |

A kernel mutex is a sleeping lock with an owner. It spins briefly while its owner is running on another CPU and puts the caller to sleep otherwise, so it may be used only in process context. The kernel semaphore's `down()` and `up()` are the wait and signal of the [semaphores chapter](/semaphores#definition).

> [!WARNING] Never sleep while holding a spinlock
>
> A task that sleeps with a spinlock held leaves every other CPU that wants the lock spinning until it wakes up, and on one CPU the sleeping task can never be woken by a task that needs the lock. Sleeping includes anything that may block: waiting for a disk, taking a mutex, copying from user memory, and allocating with `GFP_KERNEL`. That is why `alloc_pid()` allocates with `GFP_ATOMIC`. Kernels built with sleep-in-atomic debugging report the mistake as "BUG: sleeping function called from invalid context".

How eagerly the kernel preempts its own code is a build choice: no preemption, voluntary preemption points, full preemption, or the newer "lazy" mode, which preempts ordinary tasks at the next timer tick or return to user space. Dynamic preemption picks the mode at boot.

> [!DEEPER] Going deeper: a sleeping lock in xv6
>
> The kernel mutex's two behaviours, hold briefly and sleep when busy, appear in miniature in xv6's sleep lock. [acquiresleep()](xv6:kernel/sleeplock.c#acquiresleep) takes a short spinlock that guards the lock's `locked` flag. While the flag is set, it calls `sleep_prepare()`, releases the spinlock, calls `sleep()`, and takes the spinlock again to re-test the flag; otherwise it sets the flag and records the owner's process ID. The spinlock is held only for these few instructions, while the sleep lock itself may be held across a disk read. [releasesleep()](xv6:kernel/sleeplock.c#releasesleep) clears the flag and wakes the sleepers.

> [!PROSES] Practice in Proses
> - [Spinning on one CPU](proses:exercise/syn-x-spin-onecpu) asks what a spinner can achieve while the holder is off the CPU.
> - [Spinlocks and ticket locks](proses:topic/sync-spinlock) compares who gets in under each lock.
> - [A queue lock](proses:topic/sync-mcs) steps through the idea behind the kernel's queued spinlock.

## Windows: the same two ideas, and dispatcher objects {#windows}

**Inside the kernel.** On one CPU, the Windows kernel protects a global structure by masking the interrupts whose handlers could also touch it. It raises the CPU's interrupt request level, which holds back interrupts at or below it. On several CPUs it uses spinlocks, only for short code, and a thread holding one is never preempted.

**Dispatcher objects.** For threads outside the kernel, Windows offers dispatcher objects: mutexes, semaphores, events and timers. Threads and processes are dispatcher objects too, signalled when they finish, and a thread waits for any of them with `WaitForSingleObject()`. Every dispatcher object is in one of two states, as Figure 2 shows. A signalled object is available, and a thread that acquires it does not block. Acquiring a mutex makes it nonsignalled; releasing it makes it signalled again. A thread that waits on a nonsignalled object blocks, and the kernel puts it on the object's wait queue.

![Two rounded boxes, signalled on the left in green and nonsignalled on the right in red. An arrow over the top from signalled to nonsignalled is labelled "a thread acquires it", and an arrow underneath back to signalled is labelled "it is released or set". A panel below lists who wakes when the object becomes signalled: a mutex wakes one thread, which becomes the owner; an auto-reset event wakes one thread; a manual-reset event wakes every waiting thread.](figures/dispatcher-states.svg)

*Figure 2. The two states of a dispatcher object and the threads woken when it becomes signalled.*

When an object becomes signalled, the number of threads woken depends on its type. A mutex has a single owner, so it wakes one waiting thread, which becomes the owner. An event has no owner. A manual-reset (notification) event wakes every waiting thread and stays signalled until someone resets it, while an auto-reset (synchronization) event wakes one thread and resets itself. An event plays the role of a condition variable, and a timer becomes signalled when its time is up.

**The critical section object.** For locking inside one process, Windows programs usually use a critical section object, a mutex that often needs no help from the kernel. `EnterCriticalSection()` takes a free lock with an atomic instruction in user mode. If the lock is busy on a multiprocessor, it first spins for a while (the spin count is configurable), hoping that the holder releases soon. Only if the lock is still busy does it sleep on a kernel object, so the kernel is involved only under real contention, the idea of the Linux [futex](/mutexes#futex). Newer Win32 code also has slim reader-writer locks, condition variables, and `WaitOnAddress()`, the counterpart of the futex wait.

<Quiz id="q4" />

## The POSIX synchronization API {#posix}

User programs on Linux, the BSDs and macOS reach these mechanisms through POSIX threads, which earlier chapters used piece by piece. Collected in one place, the API has six families:

| Family | Main calls | Chapter |
|:--|:--|:--|
| mutex | `pthread_mutex_lock`, `_trylock`, `_timedlock` | [mutexes](/mutexes) |
| condition variable | `pthread_cond_wait`, `_signal`, `_broadcast` | [monitors](/monitors#condition-variables) |
| semaphore | `sem_wait`, `sem_post`, `sem_init`, `sem_open` | [semaphores](/semaphores#posix) |
| read-write lock | `pthread_rwlock_rdlock`, `_wrlock` | [readers-writers](/readers-writers-problem#rwlock) |
| spinlock | `pthread_spin_lock`, `pthread_spin_unlock` | this chapter |
| barrier, once | `pthread_barrier_wait`, `pthread_once` | this chapter |

Several of these are optional parts of POSIX: macOS omits spinlocks, barriers, `pthread_mutex_timedlock`, robust mutexes and unnamed semaphores (`sem_init` fails with `ENOSYS`; use `sem_open`), so the programs below need Linux or a BSD.

C11 adds a smaller portable set in `<threads.h>` (`mtx_t`, `cnd_t`) and the atomics of `<stdatomic.h>`. On Linux, glibc builds the mutex, condition variable, semaphore and read-write lock on futexes, so an uncontended operation never enters the kernel.

**Mutex attributes.** A mutex's behaviour on misuse is set by its [type](/mutexes#mutex-types). A normal mutex deadlocks if its owner locks it again, and releasing one the caller does not own is undefined behaviour. An error-checking mutex returns `EDEADLK` for the relock and `EPERM` for the release by a thread that does not own it. A recursive mutex counts nested locks by its owner. The default type leaves both mistakes undefined, and on Linux it behaves like the normal type. Three more attributes matter in real systems:

- **Robust** mutexes survive the death of their owner. If the owner thread or process ends while holding the lock, the next `pthread_mutex_lock()` succeeds but returns `EOWNERDEAD`. The new owner must repair the protected data and call `pthread_mutex_consistent()`. If it releases the mutex without doing that, the mutex is permanently unusable and later lock calls return `ENOTRECOVERABLE`.
- **Process-shared** mutexes (`PTHREAD_PROCESS_SHARED`) live in memory shared between processes, such as a [shared memory mapping](/memory-mapped-files-and-kernel-memory#shared-memory), and lock across them.
- **The protocol** `PTHREAD_PRIO_INHERIT` makes a low-priority owner inherit the priority of a high-priority waiter, the standard fix for priority inversion described in [real-time scheduling](/real-time-scheduling#priority-inversion).

The program below combines the first two lessons. Its mutex is both error-checking and robust, and a helper thread `dies_holding` locks it and returns while still holding it. The helper `name()` turns an error code into its name.

```c id="robust-main"
int main(void) {
    pthread_mutexattr_t a;
    pthread_mutexattr_init(&a);
    pthread_mutexattr_settype(&a, PTHREAD_MUTEX_ERRORCHECK);
    pthread_mutexattr_setrobust(&a, PTHREAD_MUTEX_ROBUST);
    pthread_mutex_init(&m, &a);

    pthread_mutex_lock(&m);
    printf("lock twice:     %s\n", name(pthread_mutex_lock(&m)));
    pthread_mutex_unlock(&m);
    printf("unlock twice:   %s\n", name(pthread_mutex_unlock(&m)));

    pthread_t t;
    pthread_create(&t, NULL, dies_holding, NULL);
    pthread_join(t, NULL);
    int rc = pthread_mutex_lock(&m);
    printf("owner died:     %s\n", name(rc));
    if (rc == EOWNERDEAD)
        pthread_mutex_consistent(&m);    /* repair the data, then mark it */
    pthread_mutex_unlock(&m);
    printf("lock afterwards: %s\n", name(pthread_mutex_lock(&m)));
    return 0;
}
```

<details><summary>Full program</summary>

```c title="robust.c"
#define _XOPEN_SOURCE 700
#include <errno.h>
#include <pthread.h>
#include <stdio.h>

pthread_mutex_t m;

const char *name(int rc) {
    return rc == 0 ? "0" : rc == EDEADLK ? "EDEADLK" : rc == EPERM ? "EPERM"
         : rc == EOWNERDEAD ? "EOWNERDEAD" : "other error";
}

void *dies_holding(void *arg) {
    pthread_mutex_lock(&m);
    return arg;                          /* exits without unlocking */
}

int main(void) {
    pthread_mutexattr_t a;
    pthread_mutexattr_init(&a);
    pthread_mutexattr_settype(&a, PTHREAD_MUTEX_ERRORCHECK);
    pthread_mutexattr_setrobust(&a, PTHREAD_MUTEX_ROBUST);
    pthread_mutex_init(&m, &a);

    pthread_mutex_lock(&m);
    printf("lock twice:     %s\n", name(pthread_mutex_lock(&m)));
    pthread_mutex_unlock(&m);
    printf("unlock twice:   %s\n", name(pthread_mutex_unlock(&m)));

    pthread_t t;
    pthread_create(&t, NULL, dies_holding, NULL);
    pthread_join(t, NULL);
    int rc = pthread_mutex_lock(&m);
    printf("owner died:     %s\n", name(rc));
    if (rc == EOWNERDEAD)
        pthread_mutex_consistent(&m);    /* repair the data, then mark it */
    pthread_mutex_unlock(&m);
    printf("lock afterwards: %s\n", name(pthread_mutex_lock(&m)));
    return 0;
}
```

</details>

On Linux it prints:

```text output-of="robust"
lock twice:     EDEADLK
unlock twice:   EPERM
owner died:     EOWNERDEAD
lock afterwards: 0
```

With a normal mutex, the second `pthread_mutex_lock()` and the lock after the thread's death would both hang forever. For robust mutexes, glibc keeps a per-thread list of those the thread holds, and [the kernel walks it](/deadlock-detection-and-recovery#robust-mutex) when the thread ends; this is how the next locker learns that the owner died.

> [!DEEPER] Going deeper: details of the other families
>
> A few details of the other families are classic interview material:
>
> - `pthread_cond_wait()` must be called in a `while` loop that re-tests the condition, because wakeups can be spurious and another thread may run first ([monitors](/monitors#while-not-if)). Its timed form takes an absolute time, and `pthread_condattr_setclock()` can select `CLOCK_MONOTONIC`, which does not jump when the wall clock is changed.
> - `sem_init()` creates an unnamed semaphore; its second argument says whether it is shared between processes. `sem_open()` creates a named one that unrelated processes can open by name.
> - glibc's read-write lock prefers readers by default, so a steady stream of readers can starve a writer, the problem of the [readers-writers chapter](/readers-writers-problem#rwlock). A non-portable attribute selects writer preference.
> - `pthread_spin_lock()` spins in user space. The kernel can preempt the holder at any time, so the waiters may spin through a whole time slice; it pays off only when threads are pinned to their own CPUs and critical sections are a few instructions long.
> - `pthread_barrier_wait()` blocks until a set number of threads have arrived, then releases them all, and returns `PTHREAD_BARRIER_SERIAL_THREAD` to exactly one of them so that one thread can do a step alone. `pthread_once()` runs an initialization function exactly once however many threads call it.

Java offers the same families in `java.util.concurrent`, described in the [Java concurrency chapter](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism).

<Quiz id="q5" />

## Read-copy-update {#rcu}

Some kernel data is read constantly and changed rarely: the routing table, the table of mounted file systems, the cache that maps path names to files. A read-write lock lets readers run together, but each reader still writes the lock word to enter and leave, so on many CPUs the lock's cache line moves from CPU to CPU on every read. Read-copy-update (RCU), which Linux uses widely, removes the readers' writes altogether.

**The idea.** Readers take no lock. They follow a pointer to the current version of the data and read it. A writer never changes a version that readers may be looking at. It works in four steps:

1. **Copy.** Allocate a new version and copy the old one into it.
2. **Update.** Change the new version privately.
3. **Publish.** Make the shared pointer point to the new version with one atomic store. A reader now sees either the whole old version or the whole new one, never a mixture.
4. **Wait, then reclaim.** Wait until every reader that might still hold a pointer to the old version has finished, then free it.

The waiting period in step 4 is the **grace period**. It has to cover only the read-side sections that began before the publish, since later readers find the new pointer. Figure 3 shows a grace period with three readers.

![Time runs left to right. The writer makes a copy, then publishes it at a dashed line; a shaded grace period follows until a second dashed line, after which the writer frees the old copy. Reader 1 began its read-side section before the publish and sees the old copy; it leaves just before the grace period ends. Reader 2 runs entirely inside the grace period, after the publish, and sees the new copy. Reader 3 has one section before the publish that sees the old copy and one after the grace period that sees the new copy.](figures/rcu-grace-period.svg)

*Figure 3. A grace period lasts until every read-side section that began before the publish has ended.*

**The kernel API.** A reader brackets its use of the data with `rcu_read_lock()` and `rcu_read_unlock()`, and loads the pointer with `rcu_dereference()`. A writer publishes with `rcu_assign_pointer()`, a store with release ordering, so the new version's contents are visible before the pointer is. It then calls `synchronize_rcu()`, which blocks until a grace period has passed, or `call_rcu()`, which registers a function to free the old version after the grace period without blocking. Writers still need an ordinary lock among themselves; RCU only removes the readers from the picture.

> [!DEEPER] Going deeper: how the kernel knows that a grace period is over
>
> In a kernel without preemption, `rcu_read_lock()` is just `preempt_disable()`, so a reader cannot be switched out inside its section. A CPU that has gone through a context switch must therefore have left every read-side section it was in; this is a quiescent state. Once every CPU has passed through a quiescent state after the publish, the grace period is over, and the readers paid nothing at all for it. Preemptible kernels, including those built with dynamic preemption, use preemptible RCU instead: `rcu_read_lock()` increments a per-task nesting counter, and the kernel tracks readers that were preempted inside a section.

**A user-space model.** In the program below, one writer updates a small configuration 20,000 times while three reader threads read it. The configuration holds two numbers with the invariant b = 2a. Each reader increments its own counter on entering and on leaving a read-side section, so the counter is odd while the reader is inside, and the grace period waits for every reader whose counter was odd at its start to move on. Instead of freeing an old copy, the writer overwrites it with poison values, so a reader that still uses it sees a broken invariant.

```c id="rcu-core"
static void read_lock(int i)   { atomic_fetch_add(&ctr[i], 1); }
static void read_unlock(int i) { atomic_fetch_add(&ctr[i], 1); }

static void synchronize(void)           /* wait for a grace period */
{
    for (int i = 0; i < READERS; i++) {
        unsigned c = atomic_load(&ctr[i]);
        if (c & 1)                      /* reader i is inside a section */
            while (atomic_load(&ctr[i]) == c)
                sched_yield();          /* wait until it leaves */
    }
}
```

A reader brackets its loads with `read_lock(i)` and `read_unlock(i)` and fetches the pointer with `atomic_load(&current)`, the counterpart of `rcu_dereference()`. The writer fills in the next copy, publishes it with `atomic_store(&current, copy)`, calls `synchronize()`, and only then poisons the old copy. All the atomics use the default sequentially consistent ordering, which keeps the argument simple: if reader i's counter is even when the writer checks it, the reader's next section starts later and loads the new pointer, and if it is odd, the writer waits for that section to end.

Run with grace periods, the program reports 0 broken reads in 20,000 updates. Run with the call to `synchronize()` skipped, it reports broken configurations, because readers were still inside their sections when their copy was poisoned.

<details><summary>Full program</summary>

Run as `./rcu on`, it prints:

```text output-of="rcu-on"
grace periods on:  20000 updates, broken reads 0
```

Run as `./rcu off`, it prints:

```text output-of="rcu-off"
grace periods off: 20000 updates, broken reads seen
```

```c title="rcu.c"
/* A tiny user-space read-copy-update. Readers look at the current
 * configuration without taking any lock; the writer copies, publishes and,
 * before it reuses an old copy, waits for a grace period. Run as
 * "./rcu on" (with grace periods) or "./rcu off" (old copies are destroyed
 * at once). Each destroyed copy is overwritten with a poison value instead
 * of being freed, so a reader that still uses it sees a broken invariant. */
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#define READERS 3
#define UPDATES 20000
struct config { int a, b; };            /* invariant: b == 2 * a */
static struct config pool[UPDATES + 1];
static _Atomic(struct config *) current = &pool[0];
static atomic_uint ctr[READERS];        /* odd while reader i is inside */
static atomic_int stop, started;
static atomic_long bad;
static int grace;

static void read_lock(int i)   { atomic_fetch_add(&ctr[i], 1); }
static void read_unlock(int i) { atomic_fetch_add(&ctr[i], 1); }

static void synchronize(void)           /* wait for a grace period */
{
    for (int i = 0; i < READERS; i++) {
        unsigned c = atomic_load(&ctr[i]);
        if (c & 1)                      /* reader i is inside a section */
            while (atomic_load(&ctr[i]) == c)
                sched_yield();          /* wait until it leaves */
    }
}

static void *reader(void *arg)
{
    int i = (int)(long)arg;
    atomic_fetch_add(&started, 1);
    while (!atomic_load(&stop)) {
        read_lock(i);
        struct config *c = atomic_load(&current);
        int a = c->a;
        for (volatile int k = 0; k < 100; k++)
            ;                           /* a reader that takes its time */
        int b = c->b;
        read_unlock(i);
        if (b != 2 * a)
            atomic_fetch_add(&bad, 1);
    }
    return NULL;
}

static void writer(void)
{
    while (atomic_load(&started) < READERS)
        sched_yield();                  /* let every reader start */
    for (int u = 1; u <= UPDATES; u++) {
        struct config *old = atomic_load(&current);
        struct config *copy = &pool[u];
        copy->a = u;                    /* copy and update */
        copy->b = 2 * u;
        atomic_store(&current, copy);   /* publish */
        if (grace)
            synchronize();
        old->a = -1;                    /* destroy the old copy */
        old->b = 7;
        for (volatile int k = 0; k < 500; k++)
            ;                           /* the writer's other work */
    }
}

int main(int argc, char *argv[])
{
    grace = argc > 1 && strcmp(argv[1], "on") == 0;
    pthread_t t[READERS];
    for (long i = 0; i < READERS; i++)
        pthread_create(&t[i], NULL, reader, (void *)i);
    writer();
    atomic_store(&stop, 1);
    for (int i = 0; i < READERS; i++)
        pthread_join(t[i], NULL);
    long n = atomic_load(&bad);
    if (grace)
        printf("grace periods on:  %d updates, broken reads %ld\n", UPDATES, n);
    else
        printf("grace periods off: %d updates, broken reads %s\n", UPDATES, n > 0 ? "seen" : "none this time");
    return 0;
}
```

</details>

**The costs.** Readers may see an out-of-date version, acceptable for a routing table and not for a bank balance. A writer pays for the copy and the wait, and old versions stay allocated until the grace period ends. RCU therefore suits data read far more often than written, whose readers tolerate a slightly stale view.

> [!DEEPER] Going deeper: seqlocks, the other reader-friendly kernel tool
>
> A seqlock protects small data such as the kernel's clock. A writer takes a spinlock and increments a sequence counter before and after the update, so the counter is odd while a write is in progress. A reader calls `read_seqbegin()`, copies the data, and calls `read_seqretry()`, which says whether the counter was odd at the start or has changed since. If it has, the reader retries. Readers write nothing, as in RCU, but they may read a half-written value and must throw it away, so a seqlock suits plain values that are copied out. RCU readers never see a half-written version, which is why they can follow pointers into the data.

<Quiz id="q6" />

## Lock-free data structures {#lock-free}

RCU removes locks from the readers. Lock-free data structures go further and remove them from every operation, building each update from atomic instructions such as compare-and-swap.

**Progress guarantees.** Locks are blocking: if the thread holding a lock is preempted or dies, every thread that needs the lock waits. Lock-free code is classified by what it guarantees instead:

- **Obstruction-free:** a thread that runs alone, with the others paused, finishes its operation in a bounded number of steps.
- **Lock-free:** among all running threads, some thread always finishes its operation in a bounded number of steps, so the system as a whole makes progress. One thread may still fail forever.
- **Wait-free:** every thread finishes its operation in a bounded number of its own steps.

A compare-and-swap retry loop is lock-free: a failed strong CAS means that another thread changed the value, so some thread made progress. The weak form's rare spurious failures do not change this in practice. It is not wait-free, since one unlucky thread can lose every race. An atomic fetch-and-add, a single `lock add` or `lock xadd` instruction on x86, always succeeds and is wait-free there.

**A lock-free stack.** The classic example is Treiber's stack, a linked list whose top pointer is changed only by CAS. To pop, a thread reads `top` and `top->next`, then tries `CAS(&top, old_top, next)`; to push, it sets the new node's `next` to the current top and tries `CAS(&top, next, new_node)`. Either operation retries if the CAS fails.

**ABA.** The [hardware chapter](/mutexes#aba) showed how this stack breaks. Thread 1 starts a pop of the stack X, Y, Z: it reads top X and next Y, then is preempted. Thread 2 pops X, pops Y and frees it, then pushes X back. When thread 1 resumes, `top` is X again, so its CAS succeeds and sets `top` to Y, which has been freed. The CAS compares a value; it cannot tell that the value went from X to something else and back. The usual repair is a version tag stored next to the pointer, so that the CAS compares both and every successful change increments the tag:

```c id="aba-tagged"
/* Tagged version: top holds (tag << 32) | index, and every change adds 1 to the tag. */
static _Atomic uint64_t ttop;
#define PACK(tag, i) ((uint64_t)(tag) << 32 | (uint32_t)(i))
#define IDX(v) ((int)(uint32_t)(v))
#define TAG(v) ((unsigned)((v) >> 32))

static int pop_tagged(void)
{
    uint64_t old = atomic_load(&ttop);
    while (IDX(old) != NIL &&
           !atomic_compare_exchange_weak(&ttop, &old, PACK(TAG(old) + 1, next[IDX(old)])))
        ;
    return IDX(old);
}
```

The nodes live in an array, so a 32-bit index and the tag fit together in one 64-bit word. A failed `atomic_compare_exchange_weak()` copies the current value into `old`, so each retry starts from fresh data. The weak form may fail spuriously, which a retry loop absorbs and which lets ARM and RISC-V use load-linked/store-conditional. The full program replays the interleaving above in one thread, first with a plain index and then with the tagged word. With the plain index, thread 1's CAS succeeds and leaves `top` at the freed node Y. With the tag, thread 2's three changes have moved the tag from 0 to 3, so thread 1's CAS fails, and its retry pops X and leaves Z on top. Figure 4 lines up the two runs.

![A table of five steps with two result columns. Step 1: thread T1 reads top X and its next Y; plain top is X, tagged top is X with tag 0. Step 2: T2 pops X; top is Y, tag 1. Step 3: T2 pops Y and frees it; top is Z, tag 2. Step 4: T2 pushes X back; top is X, tag 3. Step 5: T1 runs its compare-and-swap expecting what it read in step 1. With the plain top it succeeds and sets top to Y, which is freed. With the tagged top it fails, because the tag is 3 and not 0, and T1 retries.](figures/aba-tag.svg)

*Figure 4. The ABA interleaving. Thread 2's three changes leave the plain top unchanged and move the tag from 0 to 3.*

<details><summary>Full program</summary>

```c title="aba.c"
/* The ABA problem on a lock-free stack, replayed step by step in one thread so
 * that the interleaving is always the same: thread 1 starts a pop, thread 2
 * pops X, pops Y (and frees it), pushes X back, then thread 1 finishes its pop.
 * First with a plain top index, then with a top that carries a version tag. */
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>

enum { X, Y, Z, NIL };
static const char *nm[] = {"X", "Y", "Z", "empty"};
static int next[3], freed[3];

static void show(const char *who, int top)
{
    printf("%-34s top = %s%s\n", who, nm[top], top != NIL && freed[top] ? " (freed!)" : "");
}

/* Plain version: top is just an index. */
static atomic_int top;

static int pop(void)
{
    int old = atomic_load(&top);
    while (old != NIL && !atomic_compare_exchange_weak(&top, &old, next[old]))
        ;
    return old;
}

static void push(int n)
{
    int old = atomic_load(&top);
    do
        next[n] = old;
    while (!atomic_compare_exchange_weak(&top, &old, n));
}

/* Tagged version: top holds (tag << 32) | index, and every change adds 1 to the tag. */
static _Atomic uint64_t ttop;
#define PACK(tag, i) ((uint64_t)(tag) << 32 | (uint32_t)(i))
#define IDX(v) ((int)(uint32_t)(v))
#define TAG(v) ((unsigned)((v) >> 32))

static int pop_tagged(void)
{
    uint64_t old = atomic_load(&ttop);
    while (IDX(old) != NIL &&
           !atomic_compare_exchange_weak(&ttop, &old, PACK(TAG(old) + 1, next[IDX(old)])))
        ;
    return IDX(old);
}

static void push_tagged(int n)
{
    uint64_t old = atomic_load(&ttop);
    do
        next[n] = IDX(old);
    while (!atomic_compare_exchange_weak(&ttop, &old, PACK(TAG(old) + 1, n)));
}

static void build(void)            /* top -> X -> Y -> Z */
{
    next[X] = Y; next[Y] = Z; next[Z] = NIL;
    freed[X] = freed[Y] = freed[Z] = 0;
}

int main(void)
{
    puts("plain top:");
    build();
    atomic_store(&top, X);
    int old = atomic_load(&top), nxt = next[old];      /* thread 1 begins pop */
    show("  thread 1 reads top X, next Y", atomic_load(&top));
    pop(); pop(); freed[Y] = 1; push(X);               /* thread 2 */
    show("  thread 2: pop X, pop Y, push X", atomic_load(&top));
    int ok = atomic_compare_exchange_strong(&top, &old, nxt);
    printf("  thread 1 CAS(top, X, Y) %s\n", ok ? "succeeds" : "fails");
    show("  after thread 1's pop", atomic_load(&top));

    puts("tagged top:");
    build();
    atomic_store(&ttop, PACK(0, X));
    uint64_t told = atomic_load(&ttop);
    nxt = next[IDX(told)];                              /* thread 1 begins pop */
    printf("  thread 1 reads top X tag %u, next Y\n", TAG(told));
    pop_tagged(); pop_tagged(); freed[Y] = 1; push_tagged(X);   /* thread 2 */
    printf("%-34s top = X tag %u\n", "  thread 2: pop X, pop Y, push X", TAG(atomic_load(&ttop)));
    ok = atomic_compare_exchange_strong(&ttop, &told, PACK(TAG(told) + 1, nxt));
    printf("  thread 1 CAS(top, X tag 0, Y) %s\n", ok ? "succeeds" : "fails, so it retries");
    while (!atomic_compare_exchange_weak(&ttop, &told, PACK(TAG(told) + 1, next[IDX(told)])))
        ;
    show("  after thread 1's retried pop", IDX(atomic_load(&ttop)));
    return 0;
}
```

It prints:

```text output-of="aba"
plain top:
  thread 1 reads top X, next Y     top = X
  thread 2: pop X, pop Y, push X   top = X
  thread 1 CAS(top, X, Y) succeeds
  after thread 1's pop             top = Y (freed!)
tagged top:
  thread 1 reads top X tag 0, next Y
  thread 2: pop X, pop Y, push X   top = X tag 3
  thread 1 CAS(top, X tag 0, Y) fails, so it retries
  after thread 1's retried pop     top = Z
```

</details>

**Freeing nodes safely.** Tags stop the wrong CAS, but a thread that read `top->next` may still dereference a node that another thread has just freed, and a 32-bit tag repeats after 4,294,967,296 changes. Real lock-free code therefore needs a memory-reclamation scheme:

- **Hazard pointers:** before using a node, a thread publishes its address in a per-thread slot, then re-reads `top` to confirm the node is still there (retrying if not); a node is freed only when no slot holds it.
- **Epoch-based reclamation**, of which RCU is the kernel's form: removed nodes are freed only after every thread has passed a quiescent point.
- **Garbage collection**, in languages that have it such as Java, never frees a node while any thread still holds a reference to it. That rules out ABA from reused memory, provided each push allocates a new node. A program that pushes the same node object back, as thread 2 does here, still suffers ABA.

Correct lock-free code also needs the right memory ordering on every atomic operation, the subject of the [memory consistency chapter](/a-primer-on-cache-coherence-protocols#fences). The practical rule is to use well-tested lock-free structures from a library and to write new ones only when a measurement shows that the locks are the bottleneck.

> [!PROSES] Practice in Proses
> - [Test-and-set, compare-and-swap, fetch-and-add](proses:topic/sync-atomic-ops) checks every schedule, then splits the instruction.
> - [Compare-and-swap](proses:exercise/syn-x-cas) asks when a swap succeeds and when it fails.

<Quiz id="q7" />

## CAS or a mutex? Measuring contention {#cas-vs-mutex}

The textbook comparison runs as follows. With no contention both are fast, and the CAS loop is a little faster, since it is one instruction with no function call; it stays faster under moderate contention. Under heavy contention it fails again and again, each failure wastes work and drags the cache line to another CPU, and a mutex, which puts waiters to sleep while the owner works undisturbed, can end up faster.

The benchmark counts to 4,000,000 with one shared counter, split evenly over the threads, in three ways: a CAS retry loop that counts its failed attempts, a mutex around `counter++`, and one atomic fetch-and-add. Contention is set by the number of threads and by private work between two increments, a loop of that many additions. The CAS loop is the one from the stack: it calls `atomic_compare_exchange_weak()` with the old value plus 1 until it succeeds.

> [!REALRUN] On a real machine
>
> On a 32-thread Intel Core i9-13900K, compiled with `-O2`, median of three runs, in seconds:
>
> | Contention | Threads | Work | CAS | Mutex | Fetch-and-add | CAS retries |
> |:--|--:|--:|--:|--:|--:|--:|
> | none | 1 | 0 | 0.023 | 0.040 | 0.017 | 0 |
> | moderate | 32 | 5000 | 0.253 | 0.769 | 0.263 | 76464 |
> | high | 32 | 0 | 0.132 | 0.312 | 0.045 | 3560505 |
>
> A second version of the benchmark differs mainly in how its retry loop is written: before every attempt it re-reads one of its settings from a global variable and enters an inner loop that runs zero times. With 32 threads and no work it failed 21 to 24 million times in five runs and took about 0.7 s, against about 0.32 s for its mutex.

All counters ended at exactly 4,000,000. The second version, whose attempts take a few more instructions, lost to its mutex as the textbook predicts: the longer an attempt takes, the likelier another thread changes the counter in between. Fetch-and-add, which cannot fail, was fastest under high contention.

A single counter should use fetch-and-add, which needs no retry loop at all. A CAS loop is right when the new value needs a computation that no single instruction performs, and it should keep the work between the read and the CAS as small as possible. Under heavy contention on a larger update, a lock is often the better choice, and only a measurement on the target machine settles it.

<details><summary>Full program</summary>

Run it as `./contend cas 32 0`, `./contend mutex 32 5000`, and so on: the mode, the number of threads and the work between increments.

```c title="contend.c"
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* One shared counter, 4,000,000 increments split over T threads.
 * mode cas:   a compare-and-swap retry loop, counting failed attempts
 * mode mutex: pthread_mutex_lock, counter++, pthread_mutex_unlock
 * mode add:   one atomic fetch-and-add, which cannot fail
 * work: iterations of private busy work between two increments. */
#define TOTAL 4000000L
static atomic_long counter;
static long plain;
static atomic_long retries;
static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static int mode, work, T;

static void *worker(void *arg)
{
    volatile long junk = 0;
    for (long k = 0; k < TOTAL / T; k++) {
        if (mode == 0) {
            long old = atomic_load_explicit(&counter, memory_order_relaxed), tries = 0;
            while (!atomic_compare_exchange_weak(&counter, &old, old + 1))
                tries++;                 /* old now holds the fresh value */
            if (tries)
                atomic_fetch_add_explicit(&retries, tries, memory_order_relaxed);
        } else if (mode == 1) {
            pthread_mutex_lock(&m);
            plain++;
            pthread_mutex_unlock(&m);
        } else {
            atomic_fetch_add(&counter, 1);
        }
        for (int w = 0; w < work; w++)
            junk += w;                   /* work outside the critical section */
    }
    return arg;
}

int main(int argc, char *argv[])
{
    if (argc < 4) {
        fprintf(stderr, "usage: %s cas|mutex|add threads work\n", argv[0]);
        return 2;
    }
    mode = !strcmp(argv[1], "cas") ? 0 : !strcmp(argv[1], "mutex") ? 1 : 2;
    T = atoi(argv[2]);
    work = atoi(argv[3]);
    if (T < 1 || T > 64 || TOTAL % T) {
        fprintf(stderr, "threads must divide %ld and be at most 64\n", TOTAL);
        return 2;
    }
    pthread_t t[64];
    struct timespec a, b;
    clock_gettime(CLOCK_MONOTONIC, &a);
    for (int i = 0; i < T; i++)
        pthread_create(&t[i], NULL, worker, NULL);
    for (int i = 0; i < T; i++)
        pthread_join(t[i], NULL);
    clock_gettime(CLOCK_MONOTONIC, &b);
    double s = (b.tv_sec - a.tv_sec) + (b.tv_nsec - a.tv_nsec) / 1e9;
    printf("%-5s %2d threads, work %4d: %.3f s, counter %ld, retries %ld\n", argv[1], T, work, s,
           mode == 1 ? plain : atomic_load(&counter), atomic_load(&retries));
    return 0;
}
```

</details>

<Quiz id="q8" />

## Choosing a tool {#choosing}

Each line names the smallest tool that does the job.

| Situation | Tool |
|:--|:--|
| one variable, such as a counter or a sequence number | an atomic integer (fetch-and-add) |
| short critical sections on several CPUs, in a kernel | a spinlock, with interrupts off if a handler shares the data |
| longer critical sections, or code that may sleep | a mutex |
| counting resources, or ordering threads | a semaphore or a condition variable |
| many readers, few writers | a read-write lock |
| read-mostly data whose readers can see a slightly old version | RCU |
| a hot path where a measurement shows that the lock is the bottleneck | a tested lock-free structure |

**Exercise.** A kernel driver keeps a linked list of pending requests. Process-context code adds requests, the device's interrupt handler removes them, and a statistics counter records how many were ever added. Which tools should protect the list and the counter?

> [!SOLUTION] Show solution
>
> 1. The list is changed by several fields at once (head, next pointers), so one atomic integer cannot protect it; a lock is needed.
> 2. The interrupt handler cannot sleep, so the lock must be a spinlock, and the handler takes it with `spin_lock()`.
> 3. The process-context code must take the same lock with `spin_lock_irqsave()`. Otherwise the handler could interrupt it on the same CPU while it holds the lock and spin forever on a multiprocessor kernel.
> 4. The statistics counter is a single variable that is only ever incremented, so an `atomic_t` with `atomic_inc()` is enough and needs no lock.

The next chapter, [Synchronization practice](/synchronization-practice), turns all of these tools into exam-style problems: semaphore arithmetic, interleavings and classic design problems.

## Sources {#sources}

- The kernel code is quoted from the Linux source; each listing names its file.
- The CAS-versus-lock guidance and the Windows material follow A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts, and Microsoft's Win32 documentation on synchronization objects.
- Read-copy-update: P. E. McKenney and J. D. Slingwine, "Read-Copy Update: Using Execution History to Solve Concurrency Problems", Parallel and Distributed Computing and Systems, 1998.
- The lock-free stack: R. K. Treiber, "Systems Programming: Coping with Parallelism", IBM Research Report RJ 5118, 1986. Hazard pointers: M. M. Michael, "Hazard Pointers: Safe Memory Reclamation for Lock-Free Objects", IEEE Transactions on Parallel and Distributed Systems 15(6), 2004.
- Progress conditions: M. Herlihy and N. Shavit, The Art of Multiprocessor Programming.
