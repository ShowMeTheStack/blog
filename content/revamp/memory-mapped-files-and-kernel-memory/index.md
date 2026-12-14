---
title: "Memory-Mapped Files, Memory Compression and Kernel Memory Allocation"
slug: "memory-mapped-files-and-kernel-memory"
date: "2026-12-13"
updated: "2026-12-13"
description: "How a file becomes part of an address space with mmap, how processes share memory through it, how compression keeps evicted pages in RAM, and how the kernel allocates its own memory with the buddy system and slabs."
tags: [operating-systems, virtual-memory, mmap, shared-memory, memory-compression, buddy-system, slab-allocator, linux]
series: "Operating Systems"
series_order: 37
teaches: [mmap, shared-mmap-ipc, memory-compression, buddy-system, slab-allocator]
mentions: [demand-paging, copy-on-write, page-cache, msync, sigbus, fault-around, memory-mapped-io, zswap, zram, internal-fragmentation, coalescing, linux-zones, kmalloc, slub, task-struct, dentry, inode]
prerequisites: [demand-paging-and-copy-on-write, page-replacement, frame-allocation-and-thrashing]
merged_from: []
---

Three more pieces of memory management build on paging. A file can be mapped into an address space, so that file I/O becomes ordinary loads and stores and two processes that map the same file share memory. Pages can be compressed and kept in RAM instead of being written to disk. And the kernel allocates its own memory with two allocators of its own, the buddy system and the slab allocator.

**Prerequisites:** [demand paging and copy-on-write](/demand-paging-and-copy-on-write), the free-frame and modified-frame lists from [page replacement](/page-replacement#page-buffering), and fragmentation from [contiguous allocation](/understanding-memory-in-computing-from-physical-to-virtual#fragmentation).

## Mapping a file into memory {#mmap}

The familiar way to change a file is `read` into a buffer, change the buffer, `lseek` back and `write`. Every `read` and `write` enters the kernel, which copies the bytes each time. The second way is `mmap`: one system call makes, say, the first 4096 bytes of the file appear at a range of virtual addresses and returns a pointer `p` to it. To change byte 10 of the file, the program writes `p[10] = 'x'`, an ordinary store, as into an array.

> [!DEFINITION] Memory-mapped file
> A **memory mapping** associates a range of virtual pages with a range of a file. Page 0 of the range holds bytes 0 to 4095 of the file (with 4096-byte pages), page 1 holds bytes 4096 to 8191, and so on. Accesses to the range are served by demand paging, with the file in the role that swap space plays for other pages.

The call is `mmap(addr, len, prot, flags, fd, off)`. `addr` is usually `NULL`, letting the kernel choose; `prot` gives the rights (`PROT_READ`, `PROT_WRITE`); `flags` picks a shared or private mapping; `off` must be a multiple of the page size, and the length is rounded up to whole pages. `munmap` removes the mapping. The descriptor may be closed right after `mmap`, because the mapping keeps its own reference to the file.

**What the first access does.** Suppose a program has mapped `log.dat` and reads `p[5000]`:

$$
5000 = 1 \times 4096 + 904,
$$

so the byte is in page 1 of the mapping at offset 904. Page 0 already sits in frame 512, but page 1 has never been touched and its entry is invalid. What follows is an ordinary [page fault](/demand-paging-and-copy-on-write#page-fault-steps), except for where the data comes from:

1. The MMU finds entry 1 invalid and traps to the kernel.
2. The kernel finds that the address lies in the mapping of `log.dat`, where page 1 means bytes 4096 to 8191 of the file.
3. It takes free frame 730 and reads block 1 of the file into it. (Linux reads a window of neighbouring pages at the same time; see [read() or mmap()](#read-vs-mmap).)
4. It sets entry 1 to valid with frame 730 and restarts the load, which now reads offset 904 of frame 730.

![Three columns: five virtual pages of the mapping, their page-table entries, and RAM. Entry 0 is valid and points to frame 512. Entry 1, for page 1, is invalid and changes to frame 730. Below, log.dat on disk has blocks 0 to 4, and an arrow labelled "read block 1" goes from block 1 up to frame 730. Numbered steps: 1, load p[5000]: page 1, offset 904; 2, entry 1 is invalid, so the MMU traps; 3, kernel: page 1 is bytes 4096 to 8191 of log.dat; 4, read block 1 into free frame 730; 5, entry 1 = valid, 730; restart the load.](figures/mmap-first-touch.svg)

*Figure 1. The first load from page 1 of a mapping is a page fault that reads one block of the file.*

Later accesses to page 1 involve neither the kernel nor the disk; only the first access to each page is expensive.

> [!DEEPER] Going deeper: the same trap in xv6, without a file
> The teaching kernel xv6 has no `mmap`, but its page-fault path has the shape of the steps above. A load or store to an invalid page traps into [usertrap](xv6:kernel/trap.c#usertrap), which hands the faulting address to [vmfault](xv6:kernel/vm.c#vmfault). If the address lies inside the process's memory and has no mapping yet, `vmfault` takes a free page from [kalloc](xv6:kernel/kalloc.c#kalloc), fills it with zeros, enters it with [mappages](xv6:kernel/vm.c#mappages) and returns, and the instruction runs again. Only step 3 differs: the new page is zeros instead of a block read from a file, so the kernel never needs the lookup of step 2 to decide where the data comes from.

## Stores, msync, and shared versus private mappings {#shared-private}

A store into the mapping changes the page in memory and sets its dirty bit, with no system call and no disk write. The file on disk is updated later, when the kernel's background writeback writes the dirty page (on Linux typically within about 30 seconds) or when it reclaims the frame. `munmap` and `close` do not force a write. `msync(p, length, MS_SYNC)` writes the pages at once and waits. Who sees the change depends on one flag.

- With `MAP_SHARED`, stores go into the file's own pages in memory. The file changes, and every other process that maps the same file sees the change.
- With `MAP_PRIVATE`, the mapping is [copy-on-write](/demand-paging-and-copy-on-write#copy-on-write). The first store to a page makes a private copy of it, and the change goes into the copy. The file never learns about it, and the copy disappears with the process.

The program below writes `hello world` into two files, maps the first shared and the second private, and capitalizes the first five bytes with five plain stores. Then it unmaps and reads each file back with `read`.

```c title="mapw.c"
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>
static void demo(const char *name, int flags) {
    int fd = open(name, O_RDWR | O_CREAT | O_TRUNC, 0600);
    if (fd < 0 || write(fd, "hello world", 11) != 11) return;
    char *p = mmap(NULL, 11, PROT_READ | PROT_WRITE, flags, fd, 0);
    close(fd);                          /* the mapping stays */
    if (p == MAP_FAILED) return;
    for (int i = 0; i < 5; i++)
        p[i] -= 'a' - 'A';              /* five plain stores */
    printf("%-7s memory: %.11s", flags == MAP_SHARED ? "shared" : "private", p);
    munmap(p, 11);
    char buf[12] = {0};
    fd = open(name, O_RDONLY);          /* read the file back */
    if (read(fd, buf, 11) == 11) printf("   file: %s\n", buf);
    close(fd);
}
int main(void) {
    demo("a.txt", MAP_SHARED);
    demo("b.txt", MAP_PRIVATE);
}
```

```text output-of="mapw.c"
shared  memory: HELLO world   file: HELLO world
private memory: HELLO world   file: hello world
```

Five stores changed the shared file without any `write`. The `read` sees the change at once, before anything reaches the disk, because on Linux `read` and the mapping use the same in-memory copies of the file's pages, the **page cache** (met in [page replacement](/page-replacement#raw-io) and treated fully as the [unified buffer cache](/free-space-performance-and-recovery#unified-cache)). The private mapping shows the capitals in memory, but its file still says `hello world`. This is how a program's initialized data is loaded: the loader maps that part of the executable `MAP_PRIVATE` and writable, so the initial values come from the file and changes never go back.

<ProsesReplay input="verify/proses/map-private.json" label="Replay a shared and a private mapping in Proses" />

In Proses one process maps a small file shared and another maps it private; until its first store copies the page, the private mapping still shows what the shared one wrote.

> [!NOTE]
> Whether a private mapping sees later changes that *other* processes make to the file is unspecified for pages it has not yet copied. On Linux, an untouched private page shows the file's current contents.

<Quiz id="q1" />

## The last page and beyond {#last-page}

Files are rarely a whole number of pages long, and most mistakes with mappings happen at the end of a file.

**Problem.** A program maps all of an 18000-byte file. Pages are 4096 bytes and the system uses pure demand paging. The program reads the following offsets, in this order: 0, 5000, 4095, 12300, 17999, 6000 and 20000. How many pages does the mapping have, how many page faults occur, and what does the read at offset 20000 return?

> [!SOLUTION] Show solution
>
> 1. The mapping needs whole pages. Since $18000 / 4096 \approx 4.39$, it has 5 pages, numbered 0 to 4. Page 4 starts at $4 \times 4096 = 16384$, so it holds bytes 16384 to 17999 of the file followed by
>
>    $$
>    5 \times 4096 - 18000 = 2480
>    $$
>
>    bytes past the end of the file.
> 2. Offset 0 is in page 0, touched for the first time: fault 1.
> 3. Offset 5000 is in page 1, a new page: fault 2.
> 4. Offset 4095 is less than 4096, so it is still in page 0, which is present. No fault.
> 5. Offset 12300 is in page 3, because $3 \times 4096 = 12288 \le 12300$: fault 3.
> 6. Offset 17999 is in page 4, which starts at 16384: fault 4.
> 7. Offset 6000 is in page 1, which is present. No fault.
> 8. Offset 20000 lies between 16384 and 20479, so it is in page 4, which is present. No fault. It is past the end of the file, so the read returns 0.
> 9. The mapping has 5 pages and the reads cause 4 faults. Page 2 is never touched, so it is never read from the file.

Two mistakes are common. One is to put offset 4095 in page 1, which starts at 4096. The other is to treat offset 20000 as an error: it lies inside page 4, so it can be read (as 0) and written, but stores there never reach the file. A page *entirely* past the end of the file has no file data behind it, and touching it raises `SIGBUS`, the signal for a mapped address with no backing data. An address outside every mapping raises `SIGSEGV` as usual.

The next program checks these cases. It writes 18000 bytes of `'a'` (value 97), maps six pages, more than the file covers, and catches `SIGBUS` with a handler that jumps back to a safe point. The helper `load` prints the byte at an offset, or `SIGBUS`.

```c id="tail-main"
int main(void) {
    static char data[18000];
    for (int i = 0; i < 18000; i++) data[i] = 'a';    /* 'a' is 97 */
    int fd = open("t.dat", O_RDWR | O_CREAT | O_TRUNC, 0600);
    if (fd < 0 || write(fd, data, 18000) != 18000) return 1;
    char *p = mmap(NULL, 6 * 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    signal(SIGBUS, on_bus);
    load(p, 17999); load(p, 20000);
    p[20000] = 'x';               /* page 4, but past the end of the file */
    struct stat st;
    fstat(fd, &st);
    printf("file size: %lld\n", (long long)st.st_size);
    load(p, 20480);               /* page 5: no file data behind it */
}
```

<details><summary>Full program</summary>

```c title="tail.c"
#define _GNU_SOURCE
#include <fcntl.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

static sigjmp_buf env;
static void on_bus(int sig) { siglongjmp(env, sig); }

static void load(const char *p, long off) {
    if (sigsetjmp(env, 1) == 0) printf("p[%ld] = %d\n", off, p[off]);
    else printf("p[%ld]: SIGBUS\n", off);
}

int main(void) {
    static char data[18000];
    for (int i = 0; i < 18000; i++) data[i] = 'a';    /* 'a' is 97 */
    int fd = open("t.dat", O_RDWR | O_CREAT | O_TRUNC, 0600);
    if (fd < 0 || write(fd, data, 18000) != 18000) return 1;
    char *p = mmap(NULL, 6 * 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    signal(SIGBUS, on_bus);
    load(p, 17999); load(p, 20000);
    p[20000] = 'x';               /* page 4, but past the end of the file */
    struct stat st;
    fstat(fd, &st);
    printf("file size: %lld\n", (long long)st.st_size);
    load(p, 20480);               /* page 5: no file data behind it */
}
```

</details>

```text output-of="tail"
p[17999] = 97
p[20000] = 0
file size: 18000
p[20480]: SIGBUS
```

Offset 20000 reads as 0, the store of `'x'` there leaves the file at 18000 bytes, and offset 20480, the first byte of page 5, raises `SIGBUS`. A mapping never makes a file longer; to grow a mapped file, a program first extends it with `ftruncate`.

> [!DEEPER] Going deeper: Linux faults in neighbours too
> The count of 4 assumes pure demand paging. On a read fault in a file mapping, Linux also maps the neighbouring pages of the file that are already in the page cache, up to 16 by default. This **fault-around** is a form of the prepaging in [the next chapter](/virtual-memory-in-real-systems#prepaging). Touching the problem's offsets in a mapping of an 18000-byte file that was in the page cache, and counting faults with `getrusage`, the seven loads cost 1, 0, 0, 0, 0, 0 and 0 faults: the first fault mapped all five pages. Stores to a `MAP_PRIVATE` mapping cannot use fault-around, because each first store needs its own private copy, and there the same offsets cost 1, 1, 0, 1, 1, 0 and 0, the textbook count of 4.

<details><summary>The fault-counting program and its output</summary>

```c title="faults.c"
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <unistd.h>

static long faults(void) {
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);
    return ru.ru_minflt + ru.ru_majflt;
}

/* touch the worked example's offsets in order; print the faults each one cost */
static void trace(const char *label, int flags, int store) {
    static const long off[7] = {0, 5000, 4095, 12300, 17999, 6000, 20000};
    long d[7], total = 0;
    int fd = open("f.dat", O_RDWR);
    char *p = mmap(NULL, 18000, PROT_READ | PROT_WRITE, flags, fd, 0);
    close(fd);
    for (int i = 0; i < 7; i++) {
        long before = faults();
        if (store) p[off[i]] = 1;
        else (void)*(volatile char *)(p + off[i]);
        d[i] = faults() - before;
        total += d[i];
    }
    munmap(p, 18000);
    printf("%-14s", label);
    for (int i = 0; i < 7; i++) printf(" %ld", d[i]);
    printf("   total %ld\n", total);
}

int main(void) {
    static char data[18000];
    int fd = open("f.dat", O_RDWR | O_CREAT | O_TRUNC, 0600);
    if (fd < 0 || write(fd, data, sizeof data) != (long)sizeof data) return 1;
    close(fd);
    trace("shared loads", MAP_SHARED, 0);
    trace("private stores", MAP_PRIVATE, 1);
}
```

```text output-of="faults.c"
shared loads   1 0 0 0 0 0 0   total 1
private stores 1 1 0 1 1 0 0   total 4
```

</details>

<Quiz id="q2" />

## Sharing memory through a mapped file {#shared-memory}

A shared mapping is also the standard way for processes to share memory. Suppose process A maps `shared.dat`, with its page 0 in frame 301 and its page 2 in frame 655, both filled from the file. Process B maps the same file. B's mapping starts one page higher in its address space, so its page 1 holds block 0 and its page 3 holds block 2. When B touches its pages 1 and 3, the kernel finds the file's pages already in memory and points B's entries at frames 301 and 655. A store by A is then seen by B's next load with no copying, the [shared-page](/page-table-structures-and-sharing#shared-pages) idea applied to a file.

![Process A's page table on the left, process B's on the right and two frames of RAM in the middle. A's page 0 and B's page 1 point to frame 301; A's page 2 and B's page 3 point to frame 655. Below, the file shared.dat has blocks 0, 1 and 2; frames 301 and 655 hold blocks 0 and 2. A note says that A's page 0 and B's page 1 are the same frame.](figures/shared-mapping.svg)

*Figure 2. Two processes that map the same file share its frames, at different virtual pages.*

The processes need not be parent and child, and the frame may sit at different virtual addresses in each; they need only the file's name. In the next program A maps `box.dat` and writes a message. B, a child, ignores the inherited mapping and maps the file by name, as an unrelated program would; it reads the message and writes a reply 200 bytes further on. The helper `map_box` opens `box.dat`, sizes it to one page and maps it `MAP_SHARED`.

```c id="box-main"
int main(void) {
    char *a = map_box();                /* process A */
    strcpy(a, "hello from A");
    if (fork() == 0) {                  /* process B maps the file itself */
        char *b = map_box();
        printf("B reads \"%s\", other address: %s\n", b, b != a ? "yes" : "no");
        strcpy(b + 200, "hi from B");
        return 0;
    }
    wait(NULL);                         /* B has finished */
    printf("A reads \"%s\"\n", a + 200);
}
```

<details><summary>Full program</summary>

```c title="box.c"
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

static char *map_box(void) {            /* open box.dat and map its first page */
    int fd = open("box.dat", O_RDWR | O_CREAT, 0600);
    if (fd < 0 || ftruncate(fd, 4096) != 0) _exit(1);
    char *p = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (p == MAP_FAILED) _exit(1);
    close(fd);
    return p;
}

int main(void) {
    char *a = map_box();                /* process A */
    strcpy(a, "hello from A");
    if (fork() == 0) {                  /* process B maps the file itself */
        char *b = map_box();
        printf("B reads \"%s\", other address: %s\n", b, b != a ? "yes" : "no");
        strcpy(b + 200, "hi from B");
        return 0;
    }
    wait(NULL);                         /* B has finished */
    printf("A reads \"%s\"\n", a + 200);
}
```

</details>

```text output-of="box"
B reads "hello from A", other address: yes
A reads "hi from B"
```

Each process finds the other's text through its own mapping at its own address. Here A reads only after B has finished; processes that share memory while both run need the tools of the [synchronization chapters](/semaphores).

**The system interfaces.** Operating systems package this idea as named shared-memory objects.

- In **POSIX**, `shm_open("/box", O_CREAT | O_RDWR, 0600)` creates or opens a named object and returns a descriptor, `ftruncate` sets its size, and `mmap` with `MAP_SHARED` maps it. Another process opens the same name and maps it too. Finally each calls `munmap`, and one calls `shm_unlink` to remove the name. On Linux the object is a file in `/dev/shm`, a file system held entirely in memory.
- In **Windows**, `CreateFileMapping` creates a named mapping object, `MapViewOfFile` maps it, another process calls `OpenFileMapping` with the same name, and `UnmapViewOfFile` removes the view.

For related processes, a mapping made with `MAP_SHARED | MAP_ANONYMOUS` before `fork` has no file behind it, and the child inherits it as shared memory. The [interprocess communication chapter](/interprocess-communication#posix-shm) compares shared memory with message passing.

> [!DEEPER] Going deeper: seeing the mapping and the frame
> Linux lists a process's mappings in `/proc/<pid>/maps`, one line per range: virtual range, permissions (ending in `s` for shared, `p` for private), offset in the file, device, inode number (the file system's number for the file) and file name. On a page fault the kernel uses exactly this information to find the right block. The real-machine box in the next section shows two such lines.
>
> The frame behind a page is in `/proc/self/pagemap`, with one 8-byte entry per virtual page: the entry for address $v$ is at offset $8 \times \lfloor v / 4096 \rfloor$. Bit 63 says the page is in RAM, bit 62 says it is in swap, and bits 0 to 54 hold the physical frame number (PFN). Without administrator rights the kernel reports the PFN as 0. With them, two processes that map the same object report different virtual addresses and the same PFN.

> [!PROSES] Practice in Proses
> - [Memory-mapped files](proses:topic/vmem-mmap) takes a script of maps, loads, stores and unmaps for two processes and shows which stores reach the file.
> - [Copy-on-write, zero-fill and mapped files](proses:lesson/vm-cow) is a short lesson that ties private mappings to the copy-on-write of `fork`.
> - [What reaches the file?](proses:exercise/vm-x-mmap) gives a script for you to fill in, cell by cell, with the file's final contents.

<Quiz id="q3" />

## read() or mmap()? {#read-vs-mmap}

A mapping is often called the fast way to read a file. The truth depends on where the data is.

When the file is in the page cache, the paths differ by one copy. `read` makes the kernel copy the bytes from the page-cache frame into the process's buffer, so the data sits in two frames and the CPU pays for the copy. A mapping's page-table entries point straight at the page-cache frames. The mapping pays with page faults instead, each a trap into the kernel, so it wins when each fault maps many pages.

When the file is still on disk, the result can reverse. A `read` of 1 MiB tells the kernel exactly what comes next, so it reads ahead in large pieces. A mapping's faults show the kernel less: Linux reads a window of 32 pages around each faulting page, and `madvise(p, len, MADV_SEQUENTIAL)` asks for full read-ahead, but without that hint a mapping can wait longer for the disk. So a mapping wins when the data is in memory, when pages are reused, or when a program touches only a few pages of a large file, since untouched pages are never read.

> [!REALRUN] On a real machine
> On a Linux x86-64 desktop, a program mapped a three-page file `pages.dat`: pages 0 and 1 shared, page 2 private at offset 8192. Its two lines in `/proc/self/maps` (file name shortened):
>
> ```text output-of="mapsee.c"
> 7a4328a47000-7a4328a48000 r--p 00002000 00:30 122360 pages.dat
> 7a4328a48000-7a4328a4a000 rw-s 00000000 00:30 122360 pages.dat
> ```
>
> The shared range is two pages from offset 0 (`rw-s`); the private range is one page from offset `0x2000`, which is 8192 (`r--p`). Both name inode 122360.
>
> A second program (built with `-O2`) summed every 8-byte word of a 256 MiB file already in memory, alternately with `read` into a 1 MiB buffer and with one mapping of the whole file:
>
> ```text output-of="rvm.c"
> read()   25 ms  minor faults   259  major faults   0
> mmap()   18 ms  minor faults  4096  major faults   0
> read()   24 ms  minor faults     1  major faults   0
> mmap()   17 ms  minor faults  4096  major faults   0
> read()   24 ms  minor faults     0  major faults   0
> mmap()   17 ms  minor faults  4096  major faults   0
> ```
>
> The mapping won every time. Its 4096 faults for 65536 pages are fault-around at work, 16 pages per fault. The first `read`'s 259 faults come almost entirely from its fresh 1 MiB buffer (256 pages). Minor faults are served from memory and major faults need the disk; there were no major faults because the file stayed in memory.

<details><summary>The two programs</summary>

```c title="mapsee.c"
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

int main(void) {
    int fd = open("pages.dat", O_RDWR | O_CREAT | O_TRUNC, 0600);
    if (fd < 0 || ftruncate(fd, 3 * 4096) != 0) return 1;
    char *s = mmap(NULL, 2 * 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    char *p = mmap(NULL, 4096, PROT_READ, MAP_PRIVATE, fd, 2 * 4096);
    if (s == MAP_FAILED || p == MAP_FAILED) return 1;
    char line[512], range[64], perms[8], dev[16], path[400];
    unsigned long off, inode;
    FILE *f = fopen("/proc/self/maps", "r");
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "%63s %7s %lx %15s %lu %399s", range, perms, &off, dev, &inode, path) == 6
            && strstr(path, "pages.dat")) {
            char *base = strrchr(path, '/');    /* print the file name only */
            printf("%s %s %08lx %s %lu %s\n", range, perms, off, dev, inode, base ? base + 1 : path);
        }
    fclose(f);
}
```

```c title="rvm.c"
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>

#define SIZE (256L << 20)              /* 256 MiB file */
#define BUF  (1L << 20)                /* read() 1 MiB at a time */

static uint64_t by_read(int fd) {
    uint64_t *buf = malloc(BUF), s = 0;
    ssize_t n;
    lseek(fd, 0, SEEK_SET);
    while ((n = read(fd, buf, BUF)) > 0)
        for (ssize_t i = 0; i < n / 8; i++) s += buf[i];
    free(buf);
    return s;
}

static uint64_t by_mmap(int fd) {
    uint64_t *p = mmap(NULL, SIZE, PROT_READ, MAP_SHARED, fd, 0), s = 0;
    for (long i = 0; i < SIZE / 8; i++) s += p[i];
    munmap(p, SIZE);
    return s;
}

static void run(const char *name, int fd, uint64_t (*f)(int)) {
    struct rusage a, b;
    struct timespec t0, t1;
    getrusage(RUSAGE_SELF, &a);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    uint64_t s = f(fd);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    getrusage(RUSAGE_SELF, &b);
    double ms = (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
    uint64_t n = SIZE / 8;             /* the file holds 0, 1, ..., n-1 */
    printf("%-7s %3.0f ms  minor faults %5ld  major faults %3ld%s\n", name, ms,
           b.ru_minflt - a.ru_minflt, b.ru_majflt - a.ru_majflt, s == n * (n - 1) / 2 ? "" : "  WRONG SUM");
}

int main(void) {
    int fd = open("big.dat", O_RDWR | O_CREAT | O_TRUNC, 0600);
    uint64_t *chunk = malloc(BUF);
    for (long c = 0; c < SIZE / BUF; c++) {
        for (long i = 0; i < BUF / 8; i++) chunk[i] = c * (BUF / 8) + i;
        if (write(fd, chunk, BUF) != BUF) return 1;
    }
    free(chunk);
    for (int r = 0; r < 3; r++) {
        run("read()", fd, by_read);
        run("mmap()", fd, by_mmap);
    }
    close(fd);
    unlink("big.dat");
}
```

</details>

<Quiz id="q4" />

## Memory-mapped I/O {#mmio}

Devices can be mapped too. The CPU, RAM and device controllers share a bus, the wires that carry addresses and data, and some physical addresses belong to a controller's registers instead of RAM. Suppose a serial-port controller has its data register at physical address `0xF000` and its control register at `0xF004`. To send the byte `A`, the CPU executes an ordinary store to `0xF000`, and the byte lands in the device's data register. A second store sets bit 0 of the control register, here the "ready" bit. The device sends the byte and clears the bit. The CPU learns this either by reading the bit in a loop, **programmed I/O** (polling), or from an interrupt the device raises, **interrupt-driven I/O**.

This is **memory-mapped I/O**. It suits fast devices, such as a graphics controller whose screen memory the CPU writes directly, or an NVMe SSD controller, whose 16 KiB register range appears between ranges of RAM in the physical address map. PCs also have a separate I/O port space reached with the instructions `in` and `out`. The [I/O hardware chapter](/io-hardware-interrupts-and-dma#registers) covers device registers, interrupts and DMA.

## Memory compression {#compression}

When free frames run low, the usual answer is to write modified pages to swap and reuse their frames. Disk is slow, so many systems first compress several pages into one frame and keep them in RAM.

Suppose the free-frame list holds frames 4, 19 and 33, and the modified-frame list holds frames 8, 12 and 27, whose pages are dirty. Instead of writing those pages to swap, the kernel compresses all three into free frame 4 and puts frame 4 on a list of compressed frames. Frames 8, 12 and 27 join the free list: 3 free frames became 5, and nothing went to disk. A later fault on the page from frame 12 decompresses it from frame 4 into a free frame, a memory-to-memory copy instead of a disk read.

![Before: the free list holds frames 4, 19 and 33 and the modified list holds frames 8, 12 and 27. An arrow labelled "compress 8, 12, 27 into 4" leads to the after state: the free list holds 19, 33, 8, 12 and 27, and the compressed list holds frame 4, which holds the pages of 8, 12 and 27. A note says that 3 free frames become 5 and nothing goes to disk.](figures/compression.svg)

*Figure 3. Three dirty pages compressed into one free frame.*

Android and iOS avoid paging to flash. Android swaps to zram, a compressed swap device held in RAM (described below), and iOS compresses pages in memory; some phones add a small swap area on flash. When memory is still short, both terminate background apps. Windows has compressed memory since 2015, and macOS compresses rarely used pages first and pages out to disk only if memory is still short. Compression is faster than paging even to an SSD. The trade-off is speed against ratio: better compression is slower. The fast algorithms used for memory, such as Microsoft's Xpress and Apple's WKdm, shrink a page to about 30 to 50 percent of its size.

**Problem.** The free-frame list has 5 frames, and the operating system wants 20. Each page compresses to 40 percent of a frame, and compressed pages are packed tightly. How many pages must be compressed, and how many frames does the compressed data occupy?

> [!SOLUTION] Show solution
>
> 1. The system needs $20 - 5 = 15$ more free frames.
> 2. Compressing one page frees its frame, a gain of 1, but its compressed data takes 0.4 of a frame from the same free list. The net gain per page is
>
>    $$
>    1 - 0.4 = 0.6 \text{ frame.}
>    $$
>
> 3. The number of pages is
>
>    $$
>    \frac{15}{0.6} = 25.
>    $$
>
> 4. Their compressed data occupies $25 \times 0.4 = 10$ frames.
> 5. Check: $5 - 10 + 25 = 20$ free frames.

The common wrong answer is 15 pages, which forgets that the compressed data also needs frames. Compressing 15 pages puts $15 \times 0.4 = 6$ frames of data on the compressed list and leaves $5 - 6 + 15 = 14$ free frames.

<Quiz id="q5" />

### Compression in Linux: zswap and zram {#zswap-zram}

Linux offers two forms. **zswap** is a compressed cache in front of swap: a page about to be swapped out is compressed (with a fast compressor such as lzo or lz4) into a pool in RAM, by default at most 20 percent of memory, and pages go to the swap device only when the pool is full. **zram** is a RAM-based block device that compresses everything written to it; used as the swap device, it keeps swapped-out pages off the disk entirely. Both are optional, and a system with neither swaps uncompressed. Swap space itself is covered with [disk management](/disk-management-swap-space-and-raid#swap-space).


## Why the kernel allocates memory differently {#kernel-memory}

A user process gets any free frame for each page, and its pages need not be adjacent in RAM. The kernel's own needs differ in two ways.

- The kernel asks for many small data structures of different sizes, often much smaller than a page. Much of the kernel's code and data is never paged out, so memory wasted inside a kernel allocation stays wasted for as long as the allocation lives.
- Some devices read and write physical memory directly, without going through the MMU. Their buffers must be **physically contiguous**, that is, consecutive frames in RAM.

Some kernels keep a separate pool for this. Linux instead runs one buddy allocator over all of RAM, which hands user processes single pages and gives the kernel contiguous blocks and, through slabs, small objects. The two schemes are the buddy system and slab allocation.

> [!DEEPER] Going deeper: one allocator and no rounding in xv6
> The teaching kernel xv6 skips both schemes. [kinit](xv6:kernel/kalloc.c#kinit) calls [freerange](xv6:kernel/kalloc.c#freerange), which frees every page between the end of the kernel image and the top of RAM onto one linked list, threaded through the free pages themselves. [kalloc](xv6:kernel/kalloc.c#kalloc) pops one page and [kfree](xv6:kernel/kalloc.c#kfree) pushes one, under a single lock, so there is no way to ask for several contiguous pages. Small structures pay for that: [pipealloc](xv6:kernel/pipe.c#pipealloc) takes a whole page for each pipe's structure, which is well under a page, and that is the waste a slab cache exists to avoid, while the process table is simply a fixed array.

## The buddy system {#buddy}

The buddy system allocates from a segment of physically contiguous pages. Every block has a size that is a power of 2, so it is also called a **power-of-2 allocator**.

A free 64 KB segment can be split into two 32 KB halves, and the two halves of one block are called **buddies**. Splitting the left 32 KB block gives two 16 KB buddies. A request for 12 KB is rounded up to the next power of 2, 16 KB, and blocks are split until one of that size exists.

> [!DEFINITION] Buddy allocation
> A request is rounded up to the next power of 2. If no free block of that size exists, the smallest larger free block is split in half repeatedly, keeping one half each time, until a block of the right size exists. When a block is freed and its buddy is also free, the two are merged into the block they came from, and the test repeats one size up. This merging is called **coalescing**.

### A worked example {#buddy-example}

**Problem.** A 512 KB segment is entirely free. Four requests arrive in this order: A for 70 KB, B for 30 KB, C for 100 KB and D for 60 KB. Each request takes the smallest free block that fits, and between equal blocks the one at the lower address. Which block does each request get, and at what address (in KB from the start of the segment)?

> [!SOLUTION] Show solution
>
> 1. A asks for 70 KB. Since $64 < 70 \le 128$, it needs a 128 KB block. The only free block is the whole 512, so split it into 256 at 0 and 256 at 256, then split the 256 at 0 into 128 at 0 and 128 at 128. **A gets 128 KB at 0.**
> 2. B asks for 30 KB and needs 32 KB. The free blocks are 128 at 128 and 256 at 256; the smaller one that fits is 128 at 128. Split it into 64 at 128 and 64 at 192, then split the 64 at 128 into 32 at 128 and 32 at 160. **B gets 32 KB at 128.** So far there have been four splits, each halving a block.
> 3. C asks for 100 KB and needs 128 KB. No 128 KB block is free; the smallest larger block is 256 at 256. Split it into 128 at 256 and 128 at 384. **C gets 128 KB at 256.**
> 4. D asks for 60 KB and needs 64 KB. A free 64 KB block already sits at 192, so no split is needed. **D gets 64 KB at 192.**
> 5. What remains free is 32 KB at 160 and 128 KB at 384, a total of 160 KB.

![Rows of block sizes 512, 256, 128, 64 and 32 KB over addresses 0 to 512. The 512 block and both 256 blocks are split. In the 128 row, A 70 holds 0 to 128, the block at 128 is split, C 100 holds 256 to 384 and 384 to 512 is free. In the 64 row, the block at 128 is split and D 60 holds 192 to 256. In the 32 row, B holds 128 to 160 and 160 to 192 is free.](figures/buddy-blocks.svg)

*Figure 4. The segment after requests A, B, C and D.*

**The cost of rounding.** What a block holds beyond the request is wasted. A asked for 70 and got 128, wasting 58 KB; B wasted 2, C wasted 28 and D wasted 4. In total 260 KB were asked for and 352 KB handed out, so 92 KB, about 26 percent of what was handed out, is unusable. This is [internal fragmentation](/understanding-memory-in-computing-from-physical-to-virtual#fragmentation), because the waste lies inside allocated blocks.

<ProsesReplay input="verify/proses/buddy-grants.json" label="Replay the four requests in Proses" />

The worst case is a request just above a power of 2. A request for 129 KB is one more than 128, so it receives 256 KB and wastes 127 KB, almost half the block. A frequent exam mistake is to round 129 to 130, 160 or 192: buddy blocks are always powers of 2, and the size after 128 is 256.

### Finding a buddy with XOR {#buddy-xor}

To coalesce, the allocator must find a block's buddy quickly:

$$
\text{buddy}(a, s) = a \oplus s,
$$

where $a$ is the block's address, $s$ its size and $\oplus$ is bitwise exclusive or (XOR), which gives 1 in each bit position where the two numbers differ.

Take B's block, at 128 with size 32. In binary, 128 and 32 each have a single bit set, so the XOR sets the 32 bit of 128 and gives $128 + 32 = 160$. Why it works: a 32 KB block always starts at a multiple of 32, so its lower bits are 0. The block and its buddy are the two halves of one 64 KB block, which starts at a multiple of 64, so the two addresses differ only in the 32 bit. XOR flips exactly that bit, in either direction: $160 \oplus 32 = 128$. For size 64 it flips the 64 bit, so the buddy of 128 is $128 \oplus 64 = 192$. Finding a buddy is one instruction, with no search.

### Freeing and coalescing {#buddy-free}

**Problem.** Continue the example: B is freed, then D, then A. Which blocks merge, and what is free at the end?

> [!SOLUTION] Show solution
>
> 1. B is freed: the 32 KB block at 128 is free. Its buddy is $128 \oplus 32 = 160$, which is free, so the two merge into 64 at 128.
> 2. The buddy of 64 at 128 is $128 \oplus 64 = 192$, which holds D. Stop.
> 3. D is freed: $192 \oplus 64 = 128$, and the 64 at 128 is free, so they merge into 128 at 128. Its buddy is $128 \oplus 128 = 0$, which holds A. Stop.
> 4. A is freed: its buddy, 128 at 128, is free, so they merge into 256 at 0. Its buddy is $0 \oplus 256 = 256$, the half where C still sits. Stop.
> 5. Free at the end: 256 KB at 0 and 128 KB at 384. Only C is in use. At each level a free checked exactly one buddy, found with one XOR and no search.

The allocator below implements both operations on the same 512 KB segment. `is_free[k][a]` records a free block of $2^k$ KB at address $a$, and `lg` returns the base-2 logarithm of a size, rounded up.

```c id="buddy-core"
static int alloc(int kb) {
    int s = 1 << lg(kb), t = s;          /* round up to a power of 2 */
    for (; t <= TOTAL; t *= 2)           /* smallest free block that fits */
        for (int a = 0; a < TOTAL; a += t)
            if (is_free[lg(t)][a]) {
                is_free[lg(t)][a] = 0;
                while (t > s) {          /* split; keep the lower half */
                    t /= 2;
                    is_free[lg(t)][a + t] = 1;
                }
                return a;
            }
    return -1;
}

static void release(int a, int s) {
    while (s < TOTAL && is_free[lg(s)][a ^ s]) {   /* buddy is free */
        is_free[lg(s)][a ^ s] = 0;       /* coalesce the two halves */
        a &= ~s;                         /* the pair starts at the lower one */
        s *= 2;
    }
    is_free[lg(s)][a] = 1;
}
```

<details><summary>Full program</summary>

```c title="buddy.c"
#include <stdio.h>

#define TOTAL 512                        /* the segment, in KB */
static char is_free[10][TOTAL];          /* is_free[k][a]: block of 2^k KB at a */

static int lg(int s) { int k = 0; while ((1 << k) < s) k++; return k; }

static int alloc(int kb) {
    int s = 1 << lg(kb), t = s;          /* round up to a power of 2 */
    for (; t <= TOTAL; t *= 2)           /* smallest free block that fits */
        for (int a = 0; a < TOTAL; a += t)
            if (is_free[lg(t)][a]) {
                is_free[lg(t)][a] = 0;
                while (t > s) {          /* split; keep the lower half */
                    t /= 2;
                    is_free[lg(t)][a + t] = 1;
                }
                return a;
            }
    return -1;
}

static void release(int a, int s) {
    while (s < TOTAL && is_free[lg(s)][a ^ s]) {   /* buddy is free */
        is_free[lg(s)][a ^ s] = 0;       /* coalesce the two halves */
        a &= ~s;                         /* the pair starts at the lower one */
        s *= 2;
    }
    is_free[lg(s)][a] = 1;
}

static void show(const char *what) {
    printf("%-8s free:", what);
    for (int a = 0; a < TOTAL; a++)
        for (int k = 0; k < 10; k++)
            if (is_free[k][a]) printf(" %d@%d", 1 << k, a);
    printf("\n");
}

int main(void) {
    const char *name[4] = {"A", "B", "C", "D"};
    int req[4] = {70, 30, 100, 60}, at[4];
    is_free[lg(TOTAL)][0] = 1;
    for (int i = 0; i < 4; i++) {
        at[i] = alloc(req[i]);
        printf("%s %3d KB -> %3d KB at %3d\n", name[i], req[i], 1 << lg(req[i]), at[i]);
    }
    show("A-D");
    int order[4] = {1, 3, 0, 2};         /* free B, D, A, then C */
    for (int j = 0; j < 4; j++) {
        int i = order[j];
        char what[16];
        snprintf(what, sizeof what, "free %s", name[i]);
        release(at[i], 1 << lg(req[i]));
        show(what);
    }
}
```

</details>

It prints each grant and then the free blocks (size@address) after each step, and freeing C at the end rebuilds the whole segment:

```text output-of="buddy"
A  70 KB -> 128 KB at   0
B  30 KB ->  32 KB at 128
C 100 KB -> 128 KB at 256
D  60 KB ->  64 KB at 192
A-D      free: 32@160 128@384
free B   free: 64@128 128@384
free D   free: 128@128 128@384
free A   free: 256@0 128@384
free C   free: 512@0
```

<ProsesReplay input="verify/proses/buddy-all.json" label="Replay the grants and the frees in Proses" />

The line `a &= ~s` computes the lower of the two buddies: $a$ is a multiple of $s$, and clearing the $s$ bit gives whichever of $a$ and $a \oplus s$ is smaller.

**Strengths and weaknesses.** The buddy system is fast: a split halves a block, and coalescing needs one XOR and one lookup per level. Its first weakness is the internal fragmentation of rounding, up to almost half a block. Its second is that a free block merges only with its buddy. A free 64 KB block at 192 and a free 64 KB block at 256 touch each other, but the buddy of 192 is 128 and the buddy of 256 is 320, so they can never merge into one 128 KB block. Memory can therefore be free and still be split into small pieces.

> [!PROSES] Practice in Proses
> - [The buddy system](proses:topic/vmem-buddy) splits and joins blocks for requests you type, with presets for a cascade of joins and for buddies that cannot merge.
> - [Allocation: the buddy system](proses:setup/memory/12) is a ready-made lab run of ten requests and frees, with the free lists shown at each step.
> - [Blocks and buddies](proses:exercise/vm-x-buddy) asks for the block size and start of each request.
> - [Waste inside the blocks](proses:exercise/vm-x-buddy-waste) asks for the total lost to rounding.

<Quiz id="q6" />

## Slab allocation {#slab}

Most kernel requests are for objects of a few fixed types, created and destroyed all the time. Three examples from Linux:

- **task_struct** is Linux's [process control block](/process-states-pcb-and-context-switch#task-struct), one for each process and each thread, created at every `fork` and freed after every exit.
- **dentry** (directory entry) records one name in a path, with a pointer to its parent and a pointer to the file's inode. The kernel keeps dentries in RAM so that opening the same path again does not need the disk.
- **inode** holds a file's size, owner, permissions, times and the location of its data on disk. The name is in the dentry, and the [file-system chapters](/file-system-implementation-and-allocation#unix-inode) cover inodes in detail.

Each type has a fixed size, so rounding these requests up to a power of 2 would waste memory for nothing. Slab allocation is designed for this case.

> [!DEFINITION] Caches and slabs
> A **slab** is one or more physically contiguous pages. A **cache** holds the objects of one kernel data type and consists of one or more slabs: there is one cache for task_structs, one for dentries, one for inodes, and so on. A new slab is cut into objects of exactly the type's size, all marked free. Allocating means taking a free object from the cache and marking it used; freeing means marking it free again.

Every slab is in one of three states: **full** (all objects used), **partial** (some used, some free) or **empty** (all free). Take a cache with three slabs of 6 objects each: S1 is full, S2 has 4 used and 2 free, and S3 is empty.

1. The first request is served from a partial slab if there is one. S2 has a free object, which is marked used.
2. The second request also goes to S2. Now S2 has no free object left and is full.
3. For the third request no partial slab remains, so the second choice is an empty slab, S3. One object is handed out and S3 becomes partial.
4. Now an object in S1 is freed. It is only marked free, and S1 becomes partial; the next request will get exactly this object back.

If no partial or empty slab is left, the cache creates a new slab, and its pages come from the buddy allocator. The slab allocator sits on top of the buddy system: caches get slabs from it and can return empty slabs to it.

![Before: S1 has six used objects and is full, S2 has four used and two free and is partial, S3 has six free and is empty. After requests 1 to 3 and free 4: request 1 and 2 fill the last two objects of S2, which becomes full; request 3 takes the first object of S3, which becomes partial; free 4 releases the last object of S1, which becomes partial.](figures/slab-cache.svg)

*Figure 5. One cache serving three requests and one free. Partial slabs are preferred, then empty ones.*

Slab allocation has two benefits. There is no power-of-2 rounding: each object is the structure's size plus at most a little alignment padding. What can be lost is the leftover at the end of each slab, computed in the next section. And it is fast: objects are prepared in advance, and a freed object goes straight to the next request. Both matter most for structures created and destroyed constantly, such as task_structs.

### How many objects fit in a slab {#slab-layout}

Objects are laid out one after another in the slab. A dentry takes 192 bytes on a typical x86-64 Linux kernel, and its slab is 2 pages, 8192 bytes, which the buddy allocator supplies as one block of order 1 (two contiguous pages). Object 0 is at byte 0, object 1 at byte 192, and so on, so objects 0 to 20 fill page 0 up to byte $21 \times 192 = 4032$. Object 21 occupies bytes 4032 to 4223 and crosses the page boundary, which is fine because the pages are contiguous; no object ever crosses into another slab. Objects 22 to 41 lie in page 1. The 42 objects use $42 \times 192 = 8064$ bytes, and the last 128 bytes are too few for another object and stay unused. In general:

$$
\begin{aligned}
\text{objects} &= \left\lfloor \frac{\text{slab bytes}}{\text{object size}} \right\rfloor,\\
\text{left over} &= \text{slab bytes} - \text{objects} \times \text{size}.
\end{aligned}
$$

**Problem.** A cache holds 1200-byte objects. Its slab may be 1, 2, 4 or 8 pages of 4096 bytes. For each choice, how many objects fit and how many bytes are left over?

> [!SOLUTION] Show solution
>
> 1. One page has 4096 bytes. Since $4096 / 1200 \approx 3.4$ and part of an object is useless, 3 objects fit, using 3600 bytes. Left over: 496 bytes, 12.1 percent of the slab.
> 2. Two pages have 8192 bytes: 6 objects, 7200 bytes, 992 left, again 12.1 percent.
> 3. Four pages have 16384 bytes: 13 objects, 15600 bytes, 784 left, 4.8 percent.
> 4. Eight pages have 32768 bytes: 27 objects, 32400 bytes, 368 left, 1.1 percent.
> 5. Larger slabs usually waste a smaller share, but not always: 2 pages waste the same 12.1 percent as 1 page, because the object count and the leftover both double.

**Problem.** On one recent x86-64 Linux kernel, task_struct objects take 10944 bytes and its slabs are 8 pages. Since $8 \times 4096 / 10944 \approx 2.99$, why does each slab hold only 2 task_structs?

> [!SOLUTION] Show solution
>
> 1. The slab has $8 \times 4096 = 32768$ bytes.
> 2. Three objects would need $3 \times 10944 = 32832$ bytes, which is 64 bytes more than the slab.
> 3. So only 2 fit. They use 21888 bytes, and 10880 bytes, about a third of every task_struct slab, stay empty.
> 4. The 10944 itself is the structure's 10904 bytes rounded up to the next multiple of 64, the size of a cache line.

The mistake to avoid is rounding 2.99 to 3. An object cannot be split across two slabs, so the count always rounds down.

> [!PROSES] Practice in Proses
> - [Slab caches](proses:topic/vmem-slab) keeps full, partial and empty slabs for each cache and shows where each object goes.
> - [Allocation: slab caches](proses:setup/memory/13) is a lab run with three caches, in which a shrink hands empty slabs back.
> - [How many slabs?](proses:exercise/vm-x-slab) asks how many slabs two caches hold after a run of allocations and frees.
> - [The buddy system and slabs](proses:lesson/vm-kalloc) is a short lesson on how the two allocators fit together.

<Quiz id="q7" />

## Kernel memory in Linux {#linux-kernel-memory}

**The buddy allocator.** Linux runs a buddy allocator over all physical pages. A block of **order** $k$ is $2^k$ pages, and orders 0 to 10 run from 1 page (4 KiB) to 1024 pages (4 MiB). Memory is divided into [NUMA nodes](/frame-allocation-and-thrashing#free-frame-pool) (a desktop usually has one) and each node into **zones**, every zone with its own buddy allocator and one free list per order.

On x86-64 there are three zones.

- **DMA** is the first 16 MiB. In [DMA](/io-hardware-interrupts-and-dma#dma) (direct memory access) a device copies data to or from RAM by itself. Some old devices can produce only 24-bit addresses, and $2^{24}$ bytes is 16 MiB, so their buffers must come from here.
- **DMA32** runs from 16 MiB to 4 GiB, for the many devices that use 32-bit addresses.
- **Normal** is everything above 4 GiB. Ordinary kernel and user allocations prefer it and fall back to DMA32, then DMA, when it runs short (which is why DMA32 in the run below is mostly in use).

`/proc/buddyinfo` prints, for every zone, the number of free blocks of each order (blocks, not pages).

**The slab allocators.** Linux has had three: SLAB, the first; SLUB, with the same caches and slabs but less bookkeeping, which became the default; and SLOB, for very small memories. SLOB was removed in 2023 and SLAB in 2024, so current kernels have only SLUB.

`kmalloc`, the kernel's `malloc`, serves any size from ready-made caches of fixed sizes: 8, 16, 32, 64, 96, 128, 192 and 256 bytes, then powers of 2 up to 8 KiB. A 50-byte `kmalloc` receives a 64-byte object, so internal fragmentation returns in a small form; larger requests go to the buddy allocator. Kernels hardened with random kmalloc caches keep 16 copies of each size class and pick one by a hash of the caller's address, so objects of unrelated callers rarely share a slab, which hinders some memory-corruption attacks.

> [!REALRUN] On a real machine
> On the same desktop, a program read `/proc/buddyinfo` and added up each zone's free blocks, block count times $2^{\text{order}}$ pages, then compared the total with `MemFree` from `/proc/meminfo`:
>
> ```text output-of="kmem.c"
> zone DMA     order0       0  order9      1  order10      2  free    11.0 MiB
> zone DMA32   order0      12  order9     10  order10    103  free   449.9 MiB
> zone Normal  order0    6333  order9    491  order10   8688  free 37594.0 MiB
> buddy lists 9742065 pages = 38055 MiB, MemFree 38056 MiB
> ```
>
> The free memory Linux reports is the memory on the buddy lists; the two readings, taken a moment apart on a busy machine, differ by 1 MiB. Most free memory sits in large order-10 blocks of 4 MiB.
>
> A second program created 20000 empty files in a new directory and then deleted them, reading the number of dentries in the dentry cache before, between and after:
>
> ```text output-of="files.c"
> dentries before 401725, after creating 421719 (+19994), after deleting 401718 (-20001)
> ```
>
> The cache grew by about one dentry per file and shrank by the same amount once the files and their directory were removed (an unlinked file's dentry can linger as a negative dentry until `rmdir` clears the directory's children); other activity on the machine moves the count by a few dozen.

<details><summary>The two programs</summary>

```c title="kmem.c"
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    char line[512], zone[32];
    long pages = 0, memfree = 0;
    FILE *f = fopen("/proc/buddyinfo", "r");
    while (f && fgets(line, sizeof line, f)) {
        int node, used;
        if (sscanf(line, "Node %d, zone %31s%n", &node, zone, &used) != 2) continue;
        char *s = line + used, *end;
        long zp = 0, c[11] = {0};
        for (int k = 0; k < 11; k++, s = end) {
            c[k] = strtol(s, &end, 10);
            zp += c[k] << k;              /* a block of order k is 2^k pages */
        }
        printf("zone %-7s order0 %7ld  order9 %6ld  order10 %6ld  free %7.1f MiB\n",
               zone, c[0], c[9], c[10], zp * 4.0 / 1024);
        pages += zp;
    }
    if (f) fclose(f);
    f = fopen("/proc/meminfo", "r");
    while (f && fgets(line, sizeof line, f))
        if (sscanf(line, "MemFree: %ld kB", &memfree) == 1) break;
    if (f) fclose(f);
    printf("buddy lists %ld pages = %.0f MiB, MemFree %.0f MiB\n",
           pages, pages * 4.0 / 1024, memfree / 1024.0);
}
```

```c title="files.c"
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

#define N 20000

static long dentries(void) {              /* first field: dentries in the cache */
    long v = -1;
    FILE *f = fopen("/proc/sys/fs/dentry-state", "r");
    if (f) {
        if (fscanf(f, "%ld", &v) != 1) v = -1;
        fclose(f);
    }
    return v;
}

int main(void) {
    char name[64];
    long d0 = dentries();
    mkdir("many", 0700);
    for (int i = 0; i < N; i++) {
        snprintf(name, sizeof name, "many/f%05d", i);
        int fd = open(name, O_CREAT | O_WRONLY, 0600);
        if (fd >= 0) close(fd);
    }
    long d1 = dentries();
    for (int i = 0; i < N; i++) {
        snprintf(name, sizeof name, "many/f%05d", i);
        unlink(name);
    }
    rmdir("many");
    long d2 = dentries();
    printf("dentries before %ld, after creating %ld (%+ld), after deleting %ld (%+ld)\n",
           d0, d1, d1 - d0, d2, d2 - d1);
}
```

</details>

<Quiz id="q8" />

## Where each allocator fits {#exercise}

**Problem.** A driver needs a DMA buffer of 3 physically contiguous pages. At the same moment the file system needs a new dentry, and the dentry cache has no partial or empty slab. Which allocator serves each request, and what memory does each one take?

> [!SOLUTION] Show solution
>
> 1. The buffer must be physically contiguous and is a whole number of pages, so it comes from the buddy allocator. Three pages round up to an order-2 block of $2^2 = 4$ pages, and one page is wasted.
> 2. The dentry comes from the dentry cache. With no partial or empty slab, the cache first takes a new slab, an order-1 block of 2 pages, from the buddy allocator and cuts it into 42 dentries of 192 bytes.
> 3. One dentry is handed out, the new slab becomes partial, and the next 41 dentry requests need no help from the buddy allocator.

Page sizes, huge pages, prepaging and the way Linux and Windows combine all these pieces are the subject of [the next chapter](/virtual-memory-in-real-systems).
