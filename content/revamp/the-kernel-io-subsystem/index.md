---
title: "Asynchronous I/O, Buffering and the Kernel I/O Subsystem"
slug: "the-kernel-io-subsystem"
date: "2026-12-13"
updated: "2026-12-13"
description: "How a program can wait for I/O (blocking, nonblocking or asynchronous, with io_uring and vectored calls), and what the kernel does between the program and the driver: scheduling, buffering, caching, spooling, error handling, protection and power management. The chapter follows one read() from the system call to the device and back and counts what it costs."
tags: [operating-systems, io, asynchronous-io, io-uring, buffering, page-cache, spooling, errno, interrupts, kernel]
series: "Operating Systems"
series_order: 43
teaches: [blocking-nonblocking-async-io, buffering-caching-spooling, io-scheduling, error-handling, io-request-lifecycle]
mentions: [io-uring, posix-aio, vectored-io, scatter-gather, double-buffering, copy-semantics, page-cache, read-ahead, write-back, device-reservation, errno, scsi-sense-data, io-protection, privileged-instructions, file-descriptors, open-file-table, streams, power-management, apst, acpi, wait-queue, dma, interrupts, context-switch, readiness-vs-completion]
prerequisites: [io-hardware-interrupts-and-dma, process-states-pcb-and-context-switch, memory-mapped-files-and-kernel-memory]
merged_from: []
---

A device driver knows how to start one transfer on one device. Everything around that transfer belongs to the kernel's I/O subsystem: whether the caller sleeps, keeps running or is told later, the order of competing requests, buffers and caches, error codes, and protection of the device registers. This chapter covers each of these jobs, then follows one `read()` to the device and back and counts what it costs.

**Prerequisites:** [I/O hardware](/io-hardware-interrupts-and-dma) for controllers, interrupts, DMA and the NVMe queues; [process states](/process-states-pcb-and-context-switch#state-queues) for wait queues and context switches; and [memory-mapped files](/memory-mapped-files-and-kernel-memory#read-vs-mmap) for the page cache.

## Three ways to wait for a device {#three-ways}

A disk read takes tens of microseconds to milliseconds, during which a CPU could execute hundreds of thousands of instructions or more. The system-call interface offers a program three ways to spend that time.

> [!DEFINITION] Blocking, nonblocking and asynchronous I/O
> - A **blocking** call suspends the calling process until the I/O is complete. The process moves from running to waiting and sits on the **wait queue** of the device, the list of processes waiting for that device. When the transfer is done it becomes ready again and the call returns with the data.
> - A **nonblocking** call returns at once with whatever is available now: all of the data, part of it, or nothing. The program asks again later.
> - An **asynchronous** call also returns at once, but it starts the whole transfer. The transfer completes later, and the kernel reports the completion by setting a variable, sending a signal or running a callback.

Blocking is the default because the code is simplest: the next line can use the data. A nonblocking read hands over what is ready *now*, so the program may receive 3 of the 5 bytes it asked for and must loop. An asynchronous read promises *all* of the data, *later*. A fourth option combines blocking calls with [threads](/threads): one thread blocks on the read while the others keep working.

![Three timelines, each with a process lane above a device lane. Blocking: the process calls read and sleeps on the wait queue while the device transfers all the data, then runs again when read returns. Nonblocking: read returns EAGAIN at once, the process does other work while data trickles in, and a later read returns some data. Asynchronous: the process submits the read and keeps running; the device transfers all the data and the process is notified when it is done.](figures/three-ways-to-wait.svg)

*Figure 1. Who waits in each model. Only the blocking caller sleeps; the nonblocking caller polls, and the asynchronous caller is told.*

### A nonblocking read on an empty pipe {#nonblocking-pipe}

In the program below a child process writes `hello` into a pipe after 500 ms. The parent first reads the still-empty pipe with the `O_NONBLOCK` flag set, then clears the flag and reads again.

```c id="nbread-main"
int main(void)
{
    int p[2];
    char buf[64];
    if (pipe(p) != 0)
        return 1;
    if (fork() == 0) {                      /* child: write "hello" after 500 ms */
        usleep(500000);
        _exit(write(p[1], "hello", 5) == 5 ? 0 : 1);
    }
    fcntl(p[0], F_SETFL, O_NONBLOCK);       /* nonblocking mode on */
    ssize_t n = read(p[0], buf, sizeof buf);
    printf("nonblocking read: %zd, errno %s\n", n, errno == EAGAIN ? "EAGAIN" : "other");

    fcntl(p[0], F_SETFL, 0);                /* off again: reads block */
    long t0 = now_ms();
    n = read(p[0], buf, sizeof buf);
    long waited = (now_ms() - t0 + 50) / 100 * 100;   /* rounded to 100 ms */
    printf("blocking read: %zd bytes \"%.*s\" after about %ld ms\n", n, (int)n, buf, waited);
    wait(NULL);
    return 0;
}
```

<details><summary>Full program</summary>

```c title="nbread.c"
/* nbread.c: the same empty pipe read twice. A child writes "hello" after 500 ms.
   With O_NONBLOCK the read returns at once with -1 and errno EAGAIN;
   without it the caller sleeps until the data arrives. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static long now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

int main(void)
{
    int p[2];
    char buf[64];
    if (pipe(p) != 0)
        return 1;
    if (fork() == 0) {                      /* child: write "hello" after 500 ms */
        usleep(500000);
        _exit(write(p[1], "hello", 5) == 5 ? 0 : 1);
    }
    fcntl(p[0], F_SETFL, O_NONBLOCK);       /* nonblocking mode on */
    ssize_t n = read(p[0], buf, sizeof buf);
    printf("nonblocking read: %zd, errno %s\n", n, errno == EAGAIN ? "EAGAIN" : "other");

    fcntl(p[0], F_SETFL, 0);                /* off again: reads block */
    long t0 = now_ms();
    n = read(p[0], buf, sizeof buf);
    long waited = (now_ms() - t0 + 50) / 100 * 100;   /* rounded to 100 ms */
    printf("blocking read: %zd bytes \"%.*s\" after about %ld ms\n", n, (int)n, buf, waited);
    wait(NULL);
    return 0;
}
```

</details>

```text output-of="nbread"
nonblocking read: -1, errno EAGAIN
blocking read: 5 bytes "hello" after about 500 ms
```

A failing system call returns -1 and leaves a code in `errno`, a per-thread variable. `EAGAIN` means "nothing now, try again later", a normal answer for a nonblocking call. The blocking read slept on the pipe's wait queue for about 500 ms, until the child's 5 bytes arrived.

> [!DEEPER] Going deeper: where nonblocking stops helping
> `O_NONBLOCK` matters for pipes, sockets and terminals, where data arrives when someone else sends it. On Linux it has no effect on regular files and block devices: a read that needs the disk blocks anyway, because the file is never "not ready" in the pipe sense. This is why disk I/O needs a truly asynchronous interface. On Linux `EWOULDBLOCK` has the same value as `EAGAIN`, and portable code tests both.
>
> Interviewers also like the difference between *readiness* and *completion*. `select`, `poll` and Linux's `epoll` report readiness ("a read would not block now"), and the program then makes the call itself. An asynchronous interface reports completion ("your read is done, the data is in your buffer"). Windows I/O completion ports and Linux io_uring follow the completion model.

> [!PROSES] Practice in Proses
> - [Blocking, non-blocking and asynchronous reads](proses:topic/io-modes) runs one read in each mode while another process wants the CPU, so you can see when each caller can work.
> - [Three reads side by side](proses:topic/io-modes-compare) compares when each process finishes, how many system calls the reader makes and how much CPU is wasted, for timings you choose.
> - [Three reads, timed](proses:exercise/ios-x-modes-table) asks you to fill in that comparison as a table and checks it.

<Quiz id="q1" />

## Overlapping computation with I/O {#overlap}

Asynchronous I/O pays off when a program has work to do while the device is busy. A program processes the 4 blocks of a file. The device reads one block at a time, in 3 ms, and the CPU then needs 2 ms of work per block.

- **Version 1 (blocking):** read block 1, compute on it, read block 2, compute, and so on.
- **Version 2 (asynchronous):** submit all four reads at time 0, keep running, and compute on each block as soon as it arrives.

How long does each version take, and for how long does the CPU sit idle?

![Two timelines from 0 to 20 ms with a device lane and a CPU lane. Blocking: R1 0 to 3, C1 3 to 5, R2 5 to 8, C2 8 to 10, R3 10 to 13, C3 13 to 15, R4 15 to 18, C4 18 to 20, so 20 ms with the CPU idle 12 ms. Asynchronous: R1 to R4 back to back from 0 to 12 ms, and C1 3 to 5, C2 6 to 8, C3 9 to 11, C4 12 to 14, so 14 ms with the CPU idle 6 ms.](figures/blocking-vs-async-timeline.svg)

*Figure 2. The same reads and computations, serialized (top) and overlapped (bottom).*

In the blocking version nothing overlaps, so the total is $4 \times (3 + 2) = 20$ ms. The CPU is busy for $4 \times 2 = 8$ ms and idle for 12 ms, and while it computes the device is idle too.

In the asynchronous version the device never stops: it reads block 1 from 0 to 3 ms, block 2 from 3 to 6, block 3 from 6 to 9 and block 4 from 9 to 12. Each computation starts when its block has arrived: 3 to 5, 6 to 8, 9 to 11 and 12 to 14. The total is 14 ms. The CPU is still busy for 8 ms, but it is idle only 6 ms: the first 3 ms, and 1 ms between consecutive computations.

Proses runs these blocks with a ring of four buffers and labels the times in microseconds, but the totals are the same 14 and 20; its "no buffer" choice gives the blocking run.

<ProsesReplay topic="io-buffering" input="verify/proses/overlap.json" label="Replay the overlapped reads in Proses" />

The overlap hides three of the four computations behind the next read; the last one can only start after the last read ends. A tempting wrong answer is $4 \times 3 = 12$ ms, as if all the computation disappeared. The general rule for $n$ blocks, a read time $r$ and a compute time $c$ per block, with the device serving one read at a time, is

$$
\begin{aligned}
T_\text{blocking} &= n(r + c),\\
T_\text{async} &= r + (n-1)\max(r, c) + c .
\end{aligned}
$$

The first read and the last computation are always exposed; between them, the slower of the two stages sets the pace. If the computation took 4 ms, longer than the read, the CPU would set the pace and the asynchronous version would take $3 + 3 \times 4 + 4 = 19$ ms.

**Problem.** A program processes 5 blocks. Each read takes 4 ms and each computation 3 ms. Find the total time and the CPU idle time for the blocking and the asynchronous versions.

> [!SOLUTION] Show solution
>
> 1. Blocking: every block costs a read plus a computation,
>
>    $$
>    T_\text{blocking} = 5 \times (4 + 3) = 35 \text{ ms}.
>    $$
>
> 2. The CPU computes for $5 \times 3 = 15$ ms, so in the blocking version it is idle for $35 - 15 = 20$ ms.
> 3. Asynchronous: the read (4 ms) is the slower stage, so
>
>    $$
>    T_\text{async} = 4 + 4 \times 4 + 3 = 23 \text{ ms}.
>    $$
>
> 4. The CPU is idle for $23 - 15 = 8$ ms: the first 4 ms, and 1 ms before each of the other four computations.

<Quiz id="q2" />

## Asynchronous I/O on Linux: io_uring {#io-uring}

Linux's main asynchronous interface is **io_uring**. The program and the kernel share two ring buffers, mapped into both address spaces. The program places requests in the **submission queue**; the kernel places results in the **completion queue**. This is the same design as the NVMe [submission and completion queues](/io-hardware-interrupts-and-dma#nvme), moved up one level to sit between a program and the kernel.

![A program box at the top and a kernel box at the bottom. Between them a shared-memory area holds a submission queue with four entries, read block 0 to read block 3, and a completion queue with four entries, tag 0 to tag 3 with 4096 bytes each. Arrow 1: the program stores the four entries. Arrow 2: one io_uring_enter system call tells the kernel to take them. Arrow 3: the kernel posts a completion for each read. Arrow 4: the program loads the completions without a system call.](figures/io-uring-rings.svg)

*Figure 3. The two io_uring rings. Only step 2 enters the kernel.*

A submission-queue entry describes one operation: the opcode (here a read), the file descriptor, the offset, the length, the buffer address, and a 64-bit tag that the kernel copies into the matching completion. Writing four entries is four ordinary stores into memory. One call to `io_uring_enter` then tells the kernel how many new entries to take and how many completions to wait for (here 4 and 0); the kernel starts the reads and returns the number it accepted. As each read finishes, the kernel writes a completion entry with the result (a byte count or a negative error code) and the tag, and the program reads it straight from memory. Completions can arrive in any order, which is why the tag exists.

The program below uses the liburing helper library. It queues four 4 KiB reads of a large file opened with [`O_DIRECT`](/io-hardware-interrupts-and-dma#block-char), a flag that makes every read bypass the page cache and go to the drive.

```c id="uring-main"
    t0 = now_us();
    for (int i = 0; i < 4; i++) {           /* fill 4 submission entries */
        struct io_uring_sqe *sqe = io_uring_get_sqe(&ring);
        io_uring_prep_read(sqe, fd, buf[i], 4096, 4096 * i);
        io_uring_sqe_set_data(sqe, (void *)(long)i);   /* tag = block number */
    }
    int n = io_uring_submit(&ring);         /* one system call for all 4 */
    printf("%7.1f us  submitted %d reads; completions ready: %u\n",
           now_us(), n, io_uring_cq_ready(&ring));

    long work = 0;
    for (int i = 0; i < 1000; i++)          /* other work while the drive reads */
        work += i;
    printf("%7.1f us  did other work (sum = %ld)\n", now_us(), work);

    for (int i = 0; i < 4; i++) {           /* collect the completion entries */
        struct io_uring_cqe *cqe;
        io_uring_wait_cqe(&ring, &cqe);
        long tag = (long)io_uring_cqe_get_data(cqe);
        printf("%7.1f us  completion: read %ld returned %d bytes\n", now_us(), tag, cqe->res);
        io_uring_cqe_seen(&ring, cqe);
    }
```

<details><summary>Full program</summary>

```c title="uring.c"
/* uring.c: asynchronous reads with io_uring (liburing).
   Queue 4 reads of 4 KiB, submit them with one system call, keep working,
   then collect the 4 completions. O_DIRECT sends every read to the drive
   instead of the page cache. The file is any large read-only file (argv[1]). */
#define _GNU_SOURCE
#include <fcntl.h>
#include <liburing.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static double t0;

static double now_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1e6 + ts.tv_nsec / 1e3 - t0;
}

int main(int argc, char **argv)
{
    static char buf[4][4096] __attribute__((aligned(4096)));
    const char *path = argc > 1 ? argv[1] : "/usr/bin/bash";
    int fd = open(path, O_RDONLY | O_DIRECT);
    if (fd < 0) {
        perror(path);
        return 1;
    }
    struct io_uring ring;
    int r = io_uring_queue_init(8, &ring, 0);
    if (r < 0) {
        printf("io_uring_queue_init: %s\n", strerror(-r));
        return 1;
    }

    t0 = now_us();
    for (int i = 0; i < 4; i++) {           /* fill 4 submission entries */
        struct io_uring_sqe *sqe = io_uring_get_sqe(&ring);
        io_uring_prep_read(sqe, fd, buf[i], 4096, 4096 * i);
        io_uring_sqe_set_data(sqe, (void *)(long)i);   /* tag = block number */
    }
    int n = io_uring_submit(&ring);         /* one system call for all 4 */
    printf("%7.1f us  submitted %d reads; completions ready: %u\n",
           now_us(), n, io_uring_cq_ready(&ring));

    long work = 0;
    for (int i = 0; i < 1000; i++)          /* other work while the drive reads */
        work += i;
    printf("%7.1f us  did other work (sum = %ld)\n", now_us(), work);

    for (int i = 0; i < 4; i++) {           /* collect the completion entries */
        struct io_uring_cqe *cqe;
        io_uring_wait_cqe(&ring, &cqe);
        long tag = (long)io_uring_cqe_get_data(cqe);
        printf("%7.1f us  completion: read %ld returned %d bytes\n", now_us(), tag, cqe->res);
        io_uring_cqe_seen(&ring, cqe);
    }
    io_uring_queue_exit(&ring);
    close(fd);
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
> On a Linux x86-64 desktop with NVMe SSDs, the program read four blocks of a 310 MiB library file:
>
> ```text output-of="uring.c"
>    25.5 us  submitted 4 reads; completions ready: 0
>    48.0 us  did other work (sum = 499500)
>   120.1 us  completion: read 0 returned 4096 bytes
>   121.1 us  completion: read 1 returned 4096 bytes
>   121.5 us  completion: read 2 returned 4096 bytes
>   121.8 us  completion: read 3 returned 4096 bytes
> ```
>
> The submit returned before any read had finished, and the completions arrived about 95 µs later (95 to 130 µs over three runs). A system-call trace shows the single submission as `io_uring_enter(4, 4, 0, 0, NULL, 8) = 4`: ring descriptor 4, four entries to submit, none to wait for, four accepted. When the program later waits, a second `io_uring_enter` asks for at least one completion and sleeps.

> [!DEEPER] Going deeper: POSIX aio and the older Linux interface
> POSIX defines a portable interface: `aio_read` starts a read described by a `struct aiocb`, `aio_error` reports `EINPROGRESS` until it is done, `aio_suspend` waits, and `aio_return` gives the byte count. The GNU C library implements it in user space with helper threads that make ordinary blocking calls. A test program that read block 2 of its own file this way had one thread before `aio_read` and two right after it, and a trace showed the `pread64` at offset 8192 coming from the second thread. The interface is asynchronous, but inside the process a thread still blocks; with io_uring the kernel does the asynchronous work itself.
>
> Linux's older native interface (`io_submit` and `io_getevents`) is asynchronous only with `O_DIRECT` and may block on buffered files; io_uring replaced it. io_uring also has a mode in which a kernel thread polls the submission queue, so that a busy program submits without any system call at all.

<details><summary>The POSIX aio program and its output</summary>

```c title="paio.c"
/* paio.c: one asynchronous read with POSIX aio. glibc implements aio_read with
   a helper thread that makes an ordinary blocking read, so the process gains a
   thread when the request starts. */
#define _GNU_SOURCE
#include <aio.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int threads(void)
{
    char line[256];
    int n = 0;
    FILE *f = fopen("/proc/self/status", "r");
    while (f && fgets(line, sizeof line, f))
        if (sscanf(line, "Threads: %d", &n) == 1)
            break;
    if (f)
        fclose(f);
    return n;
}

int main(void)
{
    static char data[16384], buf[4096];
    for (int i = 0; i < 4; i++)
        memset(data + 4096 * i, 'a' + i, 4096);
    int fd = open("blocks.bin", O_CREAT | O_TRUNC | O_RDWR, 0644);
    if (fd < 0 || write(fd, data, sizeof data) != (ssize_t)sizeof data)
        return 1;

    struct aiocb cb;
    memset(&cb, 0, sizeof cb);
    cb.aio_fildes = fd;
    cb.aio_buf = buf;
    cb.aio_nbytes = 4096;
    cb.aio_offset = 8192;                   /* block 2, the 'c' block */
    printf("threads before aio_read: %d\n", threads());
    int r = aio_read(&cb);
    printf("aio_read returned %d; threads now: %d\n", r, threads());
    const struct aiocb *list[1] = { &cb };
    aio_suspend(list, 1, NULL);             /* wait for this request */
    printf("aio_return: %zd bytes, first byte '%c'\n", aio_return(&cb), buf[0]);
    close(fd);
    unlink("blocks.bin");
    return 0;
}
```

```text output-of="paio.c"
threads before aio_read: 1
aio_read returned 0; threads now: 2
aio_return: 4096 bytes, first byte 'c'
```

</details>

<Quiz id="q3" />

## Vectored I/O: one call, many buffers {#vectored-io}

A record often lives in several pieces of memory, such as a header, a body and a trailer. Three `write` calls cost three system calls, and copying the pieces into one buffer costs a copy. **Vectored I/O** avoids both. The program passes an array of `struct iovec`, each holding a buffer address and a length. `writev` writes the buffers in array order as one contiguous run of bytes, which is called a **gather**. `readv` does the reverse: it fills the first buffer, then the second, and so on, which is called a **scatter**.

```c title="vec.c"
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <sys/uio.h>
#include <unistd.h>

int main(void)
{
    char hdr[] = "HDR", body[] = "body", tail[] = "END";
    struct iovec out[3] = { { hdr, 3 }, { body, 4 }, { tail, 3 } };
    int fd = open("rec.txt", O_CREAT | O_TRUNC | O_RDWR, 0644);
    if (fd < 0)
        return 1;
    ssize_t w = writev(fd, out, 3);         /* gather: 3 buffers, 1 call */

    char x[3], y[4], z[3];
    struct iovec in[3] = { { x, 3 }, { y, 4 }, { z, 3 } };
    lseek(fd, 0, SEEK_SET);
    ssize_t r = readv(fd, in, 3);           /* scatter: 1 call, 3 buffers */
    printf("writev wrote %zd bytes, readv read %zd bytes\n", w, r);
    printf("x = %.3s, y = %.4s, z = %.3s\n", x, y, z);
    close(fd);
    return 0;
}
```

```text output-of="vec.c"
writev wrote 10 bytes, readv read 10 bytes
x = HDR, y = body, z = END
```

A system-call trace of this program shows one `writev` line carrying all three buffers and returning 10, where three `write` calls would show three lines. Because `writev` is a single write operation, another writer appending to the same file cannot slip its bytes in between the pieces, which three separate `write` calls would allow.

> [!DEEPER] Going deeper: how atomic is writev?
> `writev` behaves like one `write` of the total length, so it inherits exactly the guarantees of `write`. On a pipe, a write of at most `PIPE_BUF` bytes (4096 on Linux) is never interleaved with other writers; a longer one may be. POSIX requires `read` and `write` calls on a regular file to be atomic with respect to each other, and Linux holds the file's lock for the whole call. On sockets and pipes, and on a nonblocking descriptor, the call may also transfer fewer bytes than requested, possibly stopping inside one of the buffers, so robust code checks the returned count and continues from there.

<Quiz id="q4" />

## Services of the kernel I/O subsystem {#kernel-io-subsystem}

Some work is needed for every device, and the kernel's **I/O subsystem** does it once for all of them:

- **I/O scheduling:** the order in which waiting requests are served;
- **buffering:** memory that holds data while it moves;
- **caching:** fast copies of data that lives elsewhere;
- **spooling and device reservation:** sharing devices that can serve only one job at a time;
- **error handling:** retrying or reporting failures;
- **I/O protection:** keeping user programs away from device registers;
- **kernel data structures** that track every open file and every request;
- **power management:** putting idle devices to sleep.

The sections below take these in order.

## I/O scheduling {#io-scheduling}

The kernel keeps a **device-status table** with one entry per device: its type, address and state (idle or busy). A busy device also has a wait queue of pending requests.

| device | status | waiting requests |
|---|---|---|
| keyboard | idle | none |
| printer | busy | none |
| disk 1 | idle | none |
| disk 2 | busy | read by process 41, write by process 17, read of block 8 |

A request for a busy device joins that device's queue, and **I/O scheduling** decides the order in which the queue is served. A good order reduces the average waiting time and keeps the device busy, while staying fair so that no request starves; some systems also favour requests a user is waiting for. With asynchronous I/O one process can have many requests outstanding, so the kernel tracks every queued request together with the process that will receive its completion.

For hard disks, where moving the head dominates, the classic orders are FCFS, SSTF, SCAN, C-SCAN, LOOK and C-LOOK, covered in [mass storage](/storage#disk-scheduling). An SSD has no head to move, and an NVMe drive accepts many commands at once and orders them itself. Linux therefore usually runs NVMe drives with the scheduler called `none`, which keeps the arrival order and only merges requests for adjacent blocks, as on the machine measured in this chapter.

## Buffering {#buffering}

A **buffer** is memory that holds data while it is transferred between two devices, or between a device and a program. The kernel buffers for three reasons:

1. **Speed mismatch.** The producer and the consumer of the data run at different speeds.
2. **Transfer-size mismatch.** The pieces one side delivers are not the pieces the other side can use.
3. **Copy semantics.** A program may reuse its buffer the moment a `write` returns, so the data must be safe elsewhere.

### Speed mismatch and double buffering {#double-buffering}

Suppose a file arrives from a slow network link and must be written to a disk. Data collects in buffer A, and when A is full the disk writes it. While the disk is writing A, newly arriving data has nowhere to go. A second buffer solves this. The device fills B while the disk writes A, then the two swap roles. This is **double buffering**. It works only if each write finishes before the other buffer is full, and numbers show when that holds.

**Example.** A device delivers 2 KB every millisecond, without pause. Data that arrives when no empty buffer is available is lost. Writing one buffer of $B$ KB to the disk takes 12 ms of positioning plus 1 ms for every 8 KB, so $12 + B/8$ ms.

1. With one 64 KB buffer, how much is lost?
2. With two 64 KB buffers?
3. What is the smallest buffer size for which two buffers lose nothing?

Filling 64 KB takes $64 / 2 = 32$ ms; writing it takes $12 + 64/8 = 20$ ms.

**One buffer.** The device fills A from 0 to 32 ms. The disk writes A from 32 to 52 ms. During those 20 ms the device keeps delivering, and with no free buffer it loses $20 \times 2 = 40$ KB. At 52 ms A is empty again, the device fills it until 84 ms, and the next write loses another 40 KB. In every 52 ms cycle, 64 KB are kept and 40 KB are lost: in 104 ms, 128 KB kept and 80 KB lost. A larger single buffer reduces the loss but cannot remove it, because during every write, at least 12 ms, nothing can be stored.

**Two buffers.** The device fills A from 0 to 32 ms. At 32 the disk starts writing A and the device moves to B, so nothing is lost. At 64 B is full; A has been empty since 52, 12 ms earlier, so the device moves straight back to A while the disk writes B. The pattern repeats: in 128 ms, 256 KB arrive and nothing is lost. The disk is busy 20 ms out of every 32.

![Three timelines, each with a device lane and a disk lane. One 64 KB buffer: fill A 0 to 32 ms, lost 32 to 52 while the disk writes A, fill A 52 to 84, lost 84 to 104, so 80 KB lost in 104 ms. Two 64 KB buffers: fill A, B, A, B back to back from 0 to 128 ms while the disk writes A from 32 to 52, B from 64 to 84 and A from 96 to 116, so nothing is lost. Two 16 KB buffers: each fill takes 8 ms and each write 14 ms; data is lost from 16 to 22, 30 to 36 and 44 to 50, so 36 KB lost in 50 ms.](figures/double-buffering.svg)

*Figure 4. Single and double buffering for the same device and disk. The bottom case shows two buffers that are too small.*

### When two buffers are not enough {#buffer-size}

Now take two buffers of 16 KB. Filling one takes $16 / 2 = 8$ ms, but writing it takes $12 + 16/8 = 14$ ms, so the write is slower than the fill. The device fills A from 0 to 8 and B from 8 to 16, while the disk writes A from 8 to 22. At 16 both buffers are taken, and data is lost until A becomes free at 22. The same happens from 30 to 36 and from 44 to 50: in 50 ms, 64 KB are kept and 36 KB lost. In the long run 6 of every 14 ms of data is lost, because the disk is the bottleneck.

Double buffering therefore needs the write of one buffer to take no longer than filling the other:

$$
\begin{aligned}
12 + \frac{B}{8} &\le \frac{B}{2} = \frac{4B}{8}\\
12 &\le \frac{3B}{8}\\
B &\ge 12 \times \frac{8}{3} = 32 \text{ KB}.
\end{aligned}
$$

At exactly 32 KB, a fill and a write both take 16 ms, so there is just enough time. The fixed 12 ms is the root of the problem: small transfers pay it often, and large buffers spread it over more data. This is one reason the kernel prefers large transfers.

More buffers do not change the condition. A ring of buffers (the [bounded buffer](/bounded-buffer-problem)) absorbs short bursts, but if the disk is slower on average than the device, every buffer eventually fills.

**Problem.** A device delivers 3 KB per millisecond, and writing a buffer of $B$ KB takes $10 + B/6$ ms. What is the smallest buffer size for which double buffering loses nothing?

> [!SOLUTION] Show solution
>
> 1. Filling a buffer takes $B/3$ ms. The write must not take longer than the fill:
>
>    $$
>    10 + \frac{B}{6} \le \frac{B}{3} = \frac{2B}{6}.
>    $$
>
> 2. Subtract $B/6$ from both sides: $10 \le B/6$.
> 3. Multiply by 6: $B \ge 60$ KB.
> 4. Check: filling 60 KB takes $60/3 = 20$ ms and writing it takes $10 + 60/6 = 20$ ms, so the two are equal.

<Quiz id="q5" />

### Size mismatch: packets and reassembly {#size-mismatch}

Networks move data in packets of limited size. Say a program sends a 6000-byte message over a network that carries at most 1500 bytes per packet, ignoring packet headers for now. The sender's kernel cuts the message into $6000 / 1500 = 4$ packets, numbers them 1 to 4 and sends them one by one. When packets 1 and 2 have arrived, the receiver's kernel holds them in a buffer; half a message is of no use to the program, so nothing is delivered yet. When packets 3 and 4 arrive, the kernel assembles the four pieces in order and hands the program one 6000-byte message. The buffer has hidden the mismatch between the size the program uses and the size the network carries.

### Copy semantics {#copy-semantics}

When `write` returns, the program may immediately reuse its buffer. The data that reaches the device must be the data as it was at the moment of the call. Before `write` returns, the kernel therefore copies the bytes into one of its own buffers, which for a file is part of the page cache, and writes that copy to the disk later. A test program wrote `version1` from its buffer and overwrote the buffer with `version2` as soon as `write` returned. It printed `buffer now: version2` and `file holds: version1`. This guarantee is called **copy semantics**. The copy costs CPU time; some systems avoid it by mapping the user's page copy-on-write, copying only if the program writes to the page (the [copy-on-write](/demand-paging-and-copy-on-write#copy-on-write) idea of `fork`).

<details><summary>The copy-semantics program and its output</summary>

```c title="copysem.c"
/* copysem.c: write() copies the caller's bytes into the kernel before it returns,
   so changing the buffer afterwards does not change what was written. */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    char buf[8];
    memcpy(buf, "version1", 8);
    int fd = open("copy.txt", O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd < 0 || write(fd, buf, 8) != 8)
        return 1;
    memcpy(buf, "version2", 8);             /* change the buffer right after write returns */
    char back[9] = { 0 };
    if (pread(fd, back, 8, 0) != 8)
        return 1;
    printf("buffer now:  %.8s\n", buf);
    printf("file holds:  %s\n", back);
    close(fd);
    unlink("copy.txt");
    return 0;
}
```

```text output-of="copysem.c"
buffer now:  version2
file holds:  version1
```

</details>

> [!PROSES] Practice in Proses
> - [Buffering: letting the device and the program overlap](proses:topic/io-buffering) times the same blocks with no buffer, one, two or a ring, and shows which side waits for the other.
> - [Buffering: a bursty device, a ring absorbs it](proses:setup/storage/19) is a lab setup in which a slow block in the stream stalls one or two buffers, while a ring of four rides it out.
> - [The steady state](proses:exercise/ios-x-buf-formula) asks what one block costs once the buffers are full, and checks your reasoning.

## Caching {#caching}

A **cache** is fast memory that holds a *copy* of data whose real home is somewhere else. The difference from a buffer is what a loss costs. A buffer may hold the only copy of some data, so losing it loses data; losing a cache loses only speed, because the original still exists.

One region of memory can serve as both. Linux's page cache holds file pages on their way to the disk (a buffer) and keeps them for the next read (a cache). Every file read checks it first and goes to the device only on a miss. Writes are gathered there as **dirty** pages and written back later in larger pieces; a program that needs its data on the disk now, such as a database committing a transaction, calls `fsync`. When the kernel sees a file being read sequentially it also **reads ahead**, fetching the next blocks before they are requested. A cache hit is not free either, because every byte is still copied from the page cache into the program's buffer. The [file-system chapters](/free-space-performance-and-recovery#unified-cache) return to the page cache as the unified buffer cache.

> [!DEEPER] Going deeper: a buffer cache in xv6
> The teaching kernel xv6 keeps its disk blocks in one small cache that is both a buffer and a cache in the sense above. [bread](xv6:kernel/bio.c#bread) calls [bget](xv6:kernel/bio.c#bget), which searches a list for the block and otherwise recycles the least recently used buffer that nobody holds; only if the buffer's data is not valid does `bread` go to the disk. [brelse](xv6:kernel/bio.c#brelse) moves a released buffer to the most recently used end of the list. xv6 has no read-ahead and no dirty-page write-back: [bwrite](xv6:kernel/bio.c#bwrite) sends the block to the disk at once. The whole path is in [the buffer-cache concept](xv6:concept/buffering-caching-spooling).

<Quiz id="q6" />

## Spooling and device reservation {#spooling}

A printer can print only one job at a time. Suppose three processes print at the same moment. With **spooling**, each job's output goes to a separate file in a spool directory on disk, and each process carries on as if its job were printed. A **spooler**, either a daemon (a background process) or a kernel thread, sends the spooled files to the printer one at a time. Users can list the queue and cancel jobs that have not printed yet. On Unix systems the `lp` command hands a file to the print spooler and returns at once with a job number, long before anything is printed.

The other way to share such a device is **device reservation**: the system lets one process open the device exclusively and makes the others wait until it is released. A process that reserves one device while waiting for another can then [deadlock](/deadlock#conditions), so the operating system or the programs must avoid that pattern.

## Error handling {#error-handling}

I/O fails more often than computation: a network may be congested, a sector unreadable, a device unplugged. The kernel often hides temporary failures by retrying, for example a read that fails once or a lost packet sent again. Permanent failures must be reported. On Unix a failing system call returns -1 and stores an error code in `errno`; Linux defines well over a hundred codes. Some devices report much more detail. A SCSI device answers a failed command with **sense data**: a sense key gives the kind of failure (for example 3h, medium error), and an additional sense code with its qualifier gives the exact cause (11h and 00h, an unrecovered read error). The kernel and the device keep logs with such details, but a program usually sees only one number.

The program below makes five calls that must fail, and prints what each one returned and why.

```c title="errs.c"
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void show(const char *call, long r)
{
    printf("%-21s = %ld  errno %2d %-7s %s\n", call, r, errno,
           strerrorname_np(errno), strerror(errno));
}

int main(void)
{
    char b[16];
    int w = open("out.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    int d = open(".", O_RDONLY);
    int f = open("/dev/full", O_WRONLY);
    show("open(\"no_such_file\")", open("no_such_file", O_RDONLY));
    show("read(write-only fd)", read(w, b, sizeof b));
    show("read(directory fd)", read(d, b, sizeof b));
    show("read(fd 99)", read(99, b, sizeof b));
    show("write(\"/dev/full\")", write(f, "x", 1));
    return 0;
}
```

```text output-of="errs.c"
open("no_such_file")  = -1  errno  2 ENOENT  No such file or directory
read(write-only fd)   = -1  errno  9 EBADF   Bad file descriptor
read(directory fd)    = -1  errno 21 EISDIR  Is a directory
read(fd 99)           = -1  errno  9 EBADF   Bad file descriptor
write("/dev/full")    = -1  errno 28 ENOSPC  No space left on device
```

Every call returned -1; only `errno` tells the causes apart. A descriptor opened only for writing cannot be read, so it counts as a bad descriptor, like descriptor 99, which was never opened. `/dev/full` is a device that always behaves like a full disk. A program that ignores the -1 goes on as if the I/O had happened. `errno` is meaningful only right after a call has failed, because successful calls may leave any value in it.

## I/O protection {#io-protection}

A user program must not be able to read another user's data straight from the disk or reprogram a controller. All I/O instructions are therefore [privileged](/why-os#dual-mode): they run only in kernel mode. A program asks for I/O with a system call, which traps into the kernel; the kernel checks that the request is legal, performs the I/O and returns. Device registers that are [memory-mapped](/io-hardware-interrupts-and-dma#registers) are protected by the page tables, because the kernel never maps them into user address spaces.

One deliberate exception is the **frame buffer**, the graphics memory whose bytes are the pixels on the screen: the kernel can reserve part of it for one process, such as a game, and map it directly into that process for speed.

What happens when a program tries anyway? A test program executed the x86-64 `in` instruction, which reads an I/O port, in user mode. The CPU refused to execute it and raised a fault, which the kernel turned into a `SIGSEGV` signal with code `SI_KERNEL`, meaning that the signal came from the kernel. The program's handler reported a segmentation fault with `si_code` 128, the value of `SI_KERNEL`, and no port was read. For a user program, the system call is the only path to a device.

<details><summary>The port-access program and its output</summary>

```c title="portio.c"
/* portio.c: try one privileged I/O instruction (in) from user mode on x86-64.
   The CPU refuses, the kernel turns the fault into SIGSEGV, and no port is read. */
#define _GNU_SOURCE
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void caught(int sig, siginfo_t *si, void *ctx)
{
    (void)ctx;
    printf("caught %s, si_code %d (SI_KERNEL is %d)\n", strsignal(sig), si->si_code, SI_KERNEL);
    fflush(stdout);
    _exit(1);
}

int main(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = caught;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, NULL);
    printf("executing: inb from port 0x80 in user mode\n");
    fflush(stdout);
    unsigned char v;
    __asm__ volatile("inb $0x80, %0" : "=a"(v));
    printf("read %u, this line is never printed\n", v);
    return 0;
}
```

```text output-of="portio.c"
executing: inb from port 0x80 in user mode
caught Segmentation fault, si_code 128 (SI_KERNEL is 128)
```

</details>

<Quiz id="q7" />

## Kernel data structures for I/O {#kernel-data-structures}

Each process has a **file-descriptor table**, and a file descriptor is simply an index into it; 0, 1 and 2 are standard input, output and error. Each used slot points to an entry in the system-wide [**open-file table**](/files-and-access-methods#unix-tables), which records the current offset and the access mode. If descriptor 3 has offset 16, its next `read` starts at byte 16. The open-file entry in turn points to a record for the object behind it: for a file, a file-system record with a pointer to the file's inode (the on-disk record of its size, owner and blocks, covered in the [file-system chapters](/file-system-implementation-and-allocation#on-disk)); for a socket, a network record. Each record carries pointers to the functions that implement `read`, `write`, `poll`, `ioctl` and `close` for that kind of object.

So `read(3, ...)` and `read(4, ...)` are the same system call, yet the kernel runs a different function for each, chosen through these pointers. Supporting a new kind of device means filling in a new table of functions; Linux calls this table `struct file_operations`. A program can see what its descriptors refer to through the links in the `/proc/self/fd` directory. A test program opened a file, `/dev/null`, a pipe and a UDP socket:

```text output-of="fdtable.c"
fd 3 -> /etc/passwd
fd 4 -> /dev/null
fd 5 -> pipe:[inode A]
fd 6 -> pipe:[inode A]
fd 7 -> socket:[inode B]
```

Five small integers in one table lead to four parts of the kernel: the ext4 file system, the character driver for `/dev/null`, the pipe code and the network stack. Descriptors 5 and 6 are the two ends of one pipe, so they name the same inode (the program prints letters for inode numbers, which change on every run).

<details><summary>The descriptor-table program</summary>

```c title="fdtable.c"
/* fdtable.c: open 4 kinds of object and ask the kernel what each fd refers to.
   Pipe and socket targets carry an inode number that changes on every run;
   the program replaces each number by a letter (A, B, ...) in order of appearance. */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int main(void)
{
    int p[2];
    char seen[8][32];
    int nseen = 0;
    if (open("/etc/passwd", O_RDONLY) < 0 || open("/dev/null", O_RDONLY) < 0 || pipe(p) != 0)
        return 1;
    if (socket(AF_INET, SOCK_DGRAM, 0) < 0)
        return 1;
    for (int fd = 3; fd <= 7; fd++) {
        char path[64], to[256];
        snprintf(path, sizeof path, "/proc/self/fd/%d", fd);
        ssize_t n = readlink(path, to, sizeof to - 1);
        if (n < 0)
            continue;
        to[n] = 0;
        char *br = strchr(to, '[');
        if (br == NULL) {
            printf("fd %d -> %s\n", fd, to);
            continue;
        }
        int k = 0;                          /* label for this inode number */
        while (k < nseen && strcmp(seen[k], br) != 0)
            k++;
        if (k == nseen && nseen < 8)
            snprintf(seen[nseen++], sizeof seen[0], "%s", br);
        printf("fd %d -> %.*s[inode %c]\n", fd, (int)(br - to), to, 'A' + k);
    }
    return 0;
}
```

</details>

> [!DEEPER] Going deeper: I/O request packets and STREAMS
> Windows takes a message-passing approach: each request becomes an **I/O request packet** (IRP) that is passed from the I/O manager to the driver and back, carrying the request's parameters and status.
>
> System V Unix offered a more structured design called **STREAMS**. A stream is a full-duplex path between a user process and a driver: a *stream head* at the top, a *driver end* at the bottom, and any number of *modules* in between, pushed onto the stream with `ioctl`. Every part has a read queue and a write queue, and the parts exchange messages. Protocol modules can thus be stacked and reused, and the queues give flow control: when the next part's queue is full, the previous part stops sending. Older Solaris releases built their sockets on STREAMS. Linux reserved system-call numbers for the two STREAMS calls but never implemented them: on x86-64, `getpmsg` (number 181) and `putpmsg` (182) both return -1 with `errno` set to `ENOSYS`, "function not implemented".

<details><summary>The STREAMS program and its output</summary>

```c title="nostreams.c"
/* nostreams.c: the STREAMS calls getpmsg and putpmsg have system-call numbers
   on x86-64 Linux, but the kernel does not implement them. */
#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/syscall.h>
#include <unistd.h>

int main(void)
{
    long r = syscall(SYS_getpmsg, 0, 0, 0, 0, 0);
    printf("getpmsg (syscall %d) = %ld, errno %s\n", SYS_getpmsg, r, strerrorname_np(errno));
    r = syscall(SYS_putpmsg, 0, 0, 0, 0, 0);
    printf("putpmsg (syscall %d) = %ld, errno %s\n", SYS_putpmsg, r, strerrorname_np(errno));
    return 0;
}
```

```text output-of="nostreams.c"
getpmsg (syscall 181) = -1, errno ENOSYS
putpmsg (syscall 182) = -1, errno ENOSYS
```

</details>

## Power management {#power-management}

Data centres pay for electricity twice, once to run the machines and once to cool them, and phones run on a battery. Both want idle devices to sleep, and the kernel decides when.

> [!DEEPER] Going deeper: Android and ACPI
> On Android the kernel knows from the **device tree**, a description of how the hardware components are connected, which parts it can switch off when nothing uses them. When the whole phone is idle it enters **power collapse**, its deepest sleep, and an app that must keep working holds a **wakelock** to prevent that. PCs and servers use **ACPI** (Advanced Configuration and Power Interface): firmware code that the kernel calls to discover devices, change their power states and handle events such as a laptop lid closing.

Every sleep state has a price: the time needed to wake up. An NVMe drive lists its power states with the maximum power of each, whether I/O is possible in it, and its entry and exit latencies. Suppose a drive lists these two states among others:

| state | max power | I/O possible | entry latency | exit latency |
|---|---|---|---|---|
| 0 | 8.8 W | yes | 0 µs | 0 µs |
| 3 | 0.062 W | no | 2500 µs | 7500 µs |

With **autonomous power state transitions** (APST) the drive drops into a low-power state by itself after an idle period. Linux by default allows only those states whose entry plus exit latency is at most 100,000 µs. For state 3 the sum is $2500 + 7500 = 10\,000$ µs, which is 10 ms, so it is allowed. The saving is large, but the first request after an idle stretch may wait milliseconds for the drive to wake, as the [measurements below](#io-performance) show.

## The life of a blocking read {#life-of-a-read}

All of these pieces meet in a single call. Follow one blocking `read()` whose data is not in the page cache.

![Five columns: user process, kernel I/O, device driver, interrupt handler and device controller. Ten numbered steps run down the page: 1 read traps into the kernel; 2 the kernel checks the cache and misses; 3 the process sleeps on the wait queue; 4 the driver writes the controller's registers; 5 the controller moves the data into memory by DMA; 6 the controller raises an interrupt; 7 the handler signals the driver; 8 the driver matches the finished request; 9 the kernel marks the request done and wakes the process; 10 the process, scheduled again, copies the data out and read returns. The process is waiting during steps 3 to 8 and ready at step 9.](figures/blocking-read-lifecycle.svg)

*Figure 5. One blocking read that misses the cache, from the system call to the return.*

1. The process calls `read()`, which traps into the kernel.
2. The kernel checks the arguments. If the data were in the page cache, it would copy it and return at once.
3. The process is moved to the device's wait queue and its state becomes waiting; the scheduler runs another process. The request goes to the driver.
4. The driver allocates a kernel buffer for the data and writes commands into the controller's registers.
5. The controller transfers the data into memory by [DMA](/io-hardware-interrupts-and-dma#dma), while the CPU runs other work.
6. When the transfer is complete, the controller raises an interrupt.
7. The CPU finds the handler through the interrupt vector table; the handler signals the driver and returns.
8. The driver works out which request has finished and with what status, and tells the kernel I/O subsystem.
9. The kernel marks the request complete and moves the process from the wait queue to the ready queue.
10. When the scheduler picks the process, it resumes inside the kernel, copies the data from the page cache into its buffer, and `read()` returns the byte count.

Counting the costs: our process changes mode twice (into the kernel at step 1, back at step 10) and is switched out at step 3 and in at step 10, two context switches. Add one interrupt, one DMA transfer and one CPU copy. A cache hit runs only steps 1 and 2 and returns: no wait, no context switch, no interrupt. A read with `O_DIRECT` skips the cache check, and the controller places the data straight into the program's buffer, so step 10 has nothing to copy.

> [!DEEPER] Going deeper: the same read in xv6
> In xv6, a read of a file block that is not cached follows the same ten steps in far less code. [bread](xv6:kernel/bio.c#bread) finds that its buffer holds no valid data and calls [virtio_disk_rw](xv6:kernel/virtio_disk.c#virtio_disk_rw). That function builds a chain of three descriptors, for the request header, the data buffer and a status byte, puts it on the virtual disk's ring in arrival order (there is no scheduler) and writes the device's notify register. The process then sleeps on the address of its own buffer, using [sleep_prepare](xv6:kernel/proc.c#sleep_prepare) and [sleep](xv6:kernel/proc.c#sleep), so the wait queue of this chapter is simply the set of processes sleeping on one address. When the device finishes, the interrupt reaches [virtio_disk_intr](xv6:kernel/virtio_disk.c#virtio_disk_intr), which finds the request, clears the buffer's flag and calls [wakeup](xv6:kernel/proc.c#wakeup) on it; the sleeper then returns from `bread`. The sequence is laid out in [a disk read end to end](xv6:concept/io-request-lifecycle).

> [!PROSES] Practice in Proses
> - [Device drivers: the top half and the bottom half](proses:topic/io-driver) splits one read into the driver starting the request, the interrupt handler and the deferred completion, and times each part.
> - [I/O: the life of a read](proses:setup/storage/17) is a lab setup that times a read missing the page cache and shows how much of it is spent waiting for the disk.
> - [The two halves of a driver](proses:exercise/ios-x-driver) asks which work belongs in each half and checks your answer.

<Quiz id="q8" />

## What I/O costs the CPU {#io-performance}

I/O consumes CPU time even when the CPU never touches the data. Besides running driver and kernel code, three costs dominate:

- **context switches**, as processes sleep on and wake from wait queues;
- **interrupts**, each of which saves the current state, runs a handler and restores the state;
- **copies** between kernel buffers and user buffers.

A classic example is one character typed during a remote login: on both machines it passes through interrupts, drivers, the network stack and a user process, and its echo travels the same way back, so a single byte costs several interrupts, context switches and copies.

> [!REALRUN] On a real machine
> On the same desktop, a test program read one 4 KiB block with `O_DIRECT`, which always goes to the drive, then twice through the page cache (the file was already cached):
>
> ```text output-of="readone.c"
> O_DIRECT read (drive):     4096 bytes in   87.4 us
> ordinary read, first time: 4096 bytes in    1.9 us
> ordinary read, again:      4096 bytes in    0.4 us
> ```
>
> Over five blocks the drive reads took 73 to 91 µs and the cache hits 0.4 to 0.5 µs, a factor of 150 to 230. The first drive read of the series took 6390 µs, and the first io_uring run after a few seconds without drive requests waited about 6.3 ms as well: the drive was most likely waking from a low-power state.
>
> A second program counted the drive's interrupts, all interrupts and all context switches on the machine during 2-second phases of reading a large file, one request at a time:
>
> ```text output-of="irqcs.c"
> 2 s phase                    I/Os   nvme irq   all irq    ctx sw
> idle (sleep 2 s)                0          8       923       906
> 4K random, direct           29954      29962     32803     61547
> 1M sequential, direct        3264       3272      4755      7112
> 4K random, page cache     5373270          8      2359       802
> ```
>
> With 4 KiB direct reads there were $29962 - 8 = 29954$ extra drive interrupts for 29954 reads, one per read, and $61547 - 906 = 60641$ extra context switches, about two per read: one as the program sleeps, one as the interrupt wakes it. With 1 MiB reads there is still one interrupt per read, but each brings $1\text{ MiB} / 4\text{ KiB} = 256$ times as much data. From the page cache, over five million reads caused no extra drive interrupts or context switches. In four more runs the drive interrupts stayed at one per read, and the context switches at about two per read, except in one run during which other activity on the machine added more.

<details><summary>The two measurement programs</summary>

```c title="readone.c"
/* readone.c: the same block read three ways from a large read-only file (argv[1]).
   1. O_DIRECT: the request skips the page cache and always waits for the drive.
   2. An ordinary read: served from the page cache if the block is there, or filled
      from the drive first if it is not.
   3. The same ordinary read again: now certainly a page-cache hit. */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

static double now_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e6 + t.tv_nsec / 1e3;
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "/usr/bin/bash";
    off_t off = argc > 2 ? atol(argv[2]) * 4096 : 0;   /* block number */
    char *buf = aligned_alloc(4096, 4096);
    int dfd = open(path, O_RDONLY | O_DIRECT), fd = open(path, O_RDONLY);
    if (buf == NULL || dfd < 0 || fd < 0)
        return 1;
    double t[4];
    ssize_t n[3];
    t[0] = now_us();
    n[0] = pread(dfd, buf, 4096, off);
    t[1] = now_us();
    n[1] = pread(fd, buf, 4096, off);
    t[2] = now_us();
    n[2] = pread(fd, buf, 4096, off);
    t[3] = now_us();
    printf("O_DIRECT read (drive):     %zd bytes in %6.1f us\n", n[0], t[1] - t[0]);
    printf("ordinary read, first time: %zd bytes in %6.1f us\n", n[1], t[2] - t[1]);
    printf("ordinary read, again:      %zd bytes in %6.1f us\n", n[2], t[3] - t[2]);
    return 0;
}
```

```c title="irqcs.c"
/* irqcs.c: count NVMe interrupts, all interrupts and context switches (system-wide
   kernel counters) during 2-second phases: idle, 4 KiB random reads with O_DIRECT,
   1 MiB sequential reads with O_DIRECT, and 4 KiB random reads from the page cache.
   Reads one large read-only file (argv[1]); one read at a time (queue depth 1). */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static void snap(long long c[3])           /* c[0] nvme irqs, c[1] all irqs, c[2] ctx sw */
{
    char line[8192];
    c[0] = c[1] = c[2] = 0;
    FILE *f = fopen("/proc/stat", "r");
    while (f && fgets(line, sizeof line, f)) {
        if (strncmp(line, "intr ", 5) == 0) c[1] = atoll(line + 5);
        if (strncmp(line, "ctxt ", 5) == 0) c[2] = atoll(line + 5);
    }
    if (f) fclose(f);
    f = fopen("/proc/interrupts", "r");
    while (f && fgets(line, sizeof line, f)) {
        if (strstr(line, "nvme") == NULL)
            continue;
        char *tok = strtok(line, " \t\n");  /* the IRQ number, e.g. "123:" */
        while ((tok = strtok(NULL, " \t\n")) != NULL) {
            char *end;
            long long x = strtoll(tok, &end, 10);
            if (*end != 0) break;           /* per-CPU counts end at the chip name */
            c[0] += x;
        }
    }
    if (f) fclose(f);
}

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static long phase(const char *path, int direct, long bs, int random, char *buf)
{
    int fd = open(path, O_RDONLY | (direct ? O_DIRECT : 0));
    struct stat st;
    if (fd < 0 || fstat(fd, &st) != 0) return -1;
    long blocks = st.st_size / bs, ios = 0, seq = 0;
    unsigned long long x = 12345;
    double end = now() + 2.0;
    while (now() < end) {
        long b;
        if (random) { x = x * 6364136223846793005ULL + 1442695040888963407ULL; b = (long)((x >> 33) % blocks); }
        else b = seq++ % blocks;
        if (pread(fd, buf, bs, (off_t)b * bs) != bs) break;
        ios++;
    }
    close(fd);
    return ios;
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "/usr/bin/bash";
    char *buf = aligned_alloc(4096, 1 << 20);
    if (buf == NULL) return 1;
    const char *name[4] = { "idle (sleep 2 s)", "4K random, direct", "1M sequential, direct", "4K random, page cache" };
    printf("%-24s%9s%11s%10s%10s\n", "2 s phase", "I/Os", "nvme irq", "all irq", "ctx sw");
    for (int ph = 0; ph < 4; ph++) {
        if (ph == 3) {                      /* bring the whole file into the page cache */
            int fd = open(path, O_RDONLY);
            while (fd >= 0 && read(fd, buf, 1 << 20) > 0) ;
            if (fd >= 0) close(fd);
        }
        long long a[3], b[3];
        long ios = 0;
        snap(a);
        if (ph == 0) sleep(2);
        else if (ph == 1) ios = phase(path, 1, 4096, 1, buf);
        else if (ph == 2) ios = phase(path, 1, 1 << 20, 0, buf);
        else ios = phase(path, 0, 4096, 1, buf);
        snap(b);
        printf("%-24s%9ld%11lld%10lld%10lld\n", name[ph], ios, b[0] - a[0], b[1] - a[1], b[2] - a[2]);
    }
    free(buf);
    return 0;
}
```

</details>

The table shows the kernel's two main tools: large transfers, which spread each interrupt and context switch over more data, and caching, which avoids the device altogether. The general principles are:

- reduce the number of context switches;
- reduce the number of times data is copied on its way between device and program;
- reduce the number of interrupts, by large transfers, smart controllers and polling where the wait is short;
- use DMA-capable controllers so that the CPU does not move the data;
- move simple, frequent operations into hardware;
- keep CPU, memory, bus and devices in balance, since an overload in one slows them all.

> [!DEEPER] Going deeper: where to put new I/O functionality
> New I/O code can live at five levels: the application, the kernel, a device driver, the controller's firmware, or the device hardware. Lower levels run faster but cost more to develop and change, and a bug there can crash the system. Higher levels are flexible and safer. A new algorithm is therefore usually written first in the application, moved into the kernel once it has proved itself, then perhaps into a driver, and finally, if it is used heavily enough, into controller firmware or hardware.

**Problem.** A program reads 256 MiB from an NVMe drive with direct 4 KiB reads, one at a time, and each read causes one interrupt and two context switches, as in the measurements above. How many interrupts and context switches does the job cause, and how many with 1 MiB reads?

> [!SOLUTION] Show solution
>
> 1. With 4 KiB reads the job makes $256 \times 1024 / 4 = 65\,536$ reads, so it causes 65,536 interrupts and $2 \times 65\,536 = 131\,072$ context switches.
> 2. With 1 MiB reads it makes 256 reads, so 256 interrupts and 512 context switches, 256 times fewer of each.
> 3. If the file were already in the page cache, ordinary reads would cause no drive interrupts and no context switches at all; only the copies would remain.

The [storage and I/O practice chapter](/storage-and-io-practice) collects numerical problems on disk timing, RAID and [these I/O mechanisms](/storage-and-io-practice#io).
