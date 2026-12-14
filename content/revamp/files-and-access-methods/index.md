---
title: "The File Concept, File Types and Access Methods"
slug: "files-and-access-methods"
date: "2026-12-13"
updated: "2026-12-13"
description: "What a file is to the operating system: its attributes, the operations on it, the open-file tables behind every descriptor and the locks processes take on it. Then how a file's type and structure are recognized, and how programs reach its data by sequential, direct and indexed access."
tags: [operating-systems, file-systems, files, file-attributes, open-file-table, file-locking, access-methods]
series: "Operating Systems"
series_order: 45
teaches: [file-attributes, file-operations, open-file-table, file-types-structure, sequential-access, direct-access, indexed-access]
mentions: [file-descriptor, open-file-description, fork, dup, inode, file-control-block, file-locking, shared-exclusive-locks, advisory-locking, mandatory-locking, flock, magic-number, elf, internal-fragmentation, logical-records, relative-block-number, lseek, isam, page-cache]
prerequisites: [processes-creating-processes, storage]
merged_from: []
---

Disks, SSDs and tapes store data in very different ways, as [mass storage](/storage) showed. The operating system hides the differences behind one logical unit of storage, the **file**. This chapter looks at the file from the program's side: what the system records about it, what happens in the kernel when a program opens it, and in what order a program can reach its data.

**Prerequisites:** [fork, exec and wait](/processes-creating-processes) for `fork` and file descriptors, and [Mass storage](/storage) for blocks and sectors.

## The file as the unit of storage {#file-concept}

A **file** is a named collection of related information recorded on secondary storage. For the user it is the smallest unit of secondary storage: data reaches a disk only inside some file. Its creator decides what the bytes mean, whether text, C source, a compiled program, a photograph or a database. Files are **nonvolatile**: once their data has reached the device, it survives a power cut or a reboot. The condition matters, because a successful `write` usually leaves the data in kernel memory for a while, as the section on [operations](#operations) explains.

## File attributes {#attributes}

Besides its contents, every file carries **attributes**, information about itself. The usual set is:

- **Name.** The symbolic name, such as `notes.txt`. It is the only attribute kept in a form meant for people.
- **Identifier.** A unique number by which the file system identifies the file. On Unix this is the inode number.
- **Type.** Recorded only on systems that distinguish kinds of files; [file types](#file-types) shows how Unix manages without it.
- **Location.** Which device the file is on, and where its data lies on that device.
- **Size.** The current length in bytes, and on some systems the space allocated.
- **Protection.** Who may read, write or execute the file.
- **Timestamps and user identification.** When the file was created, changed and used, and who owns it.

The attributes live on the device, in the directory entry and in a per-file record called the **file control block** (FCB). On Unix the FCB is the **inode**, and the directory entry holds little more than the name and the inode number; [File-system implementation](/file-system-implementation-and-allocation#on-disk) shows the inode's layout.

Many file systems add **extended attributes**, small name-value pairs such as a checksum. Windows keeps flags such as read-only, hidden, system, compressed, encrypted and **archive**. The file system sets the archive bit whenever the file is created or modified, and backup software clears it after copying the file, so a set bit means the file has changed since the last backup and still needs one.

### Reading the attributes of a real file {#stat}

On Unix the `stat` system call returns the inode's attributes in a `struct stat`. The program below writes 100 lines of 100 bytes into `notes.txt`, sets its protection to 0644 and prints the main fields.

```c title="attrs.c"
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
int main(void) {
    char line[100];
    memset(line, 'x', 99);
    line[99] = '\n';
    int fd = open("notes.txt", O_WRONLY | O_CREAT | O_TRUNC, 0600);
    for (int i = 0; fd >= 0 && i < 100; i++)   /* 100 lines of 100 bytes */
        if (write(fd, line, 100) != 100) return 1;
    struct stat st;
    if (fd < 0 || fchmod(fd, 0644) != 0 || fstat(fd, &st) != 0) return 1;
    printf("kind:   %s\n", S_ISREG(st.st_mode) ? "regular file" : "other");
    printf("size:   %lld bytes\n", (long long)st.st_size);
    printf("blocks: %lld (units of 512 bytes)\n", (long long)st.st_blocks);
    printf("IO blk: %ld bytes\n", (long)st.st_blksize);
    printf("links:  %lu\n", (unsigned long)st.st_nlink);
    printf("mode:   %o\n", (unsigned)(st.st_mode & 0777));
    printf("owner:  %s\n", st.st_uid == getuid() ? "me" : "someone else");
    close(fd);
    return 0;
}
```

```text output-of="attrs.c"
kind:   regular file
size:   10000 bytes
blocks: 24 (units of 512 bytes)
IO blk: 4096 bytes
links:  1
mode:   644
owner:  me
```

- **kind** comes from the type bits of `st_mode`: regular file, directory, device or symbolic link. Unix does not record whether a regular file holds text or a picture.
- **size** is the number of bytes the file holds.
- **blocks** is the space allocated, in units of 512 bytes whatever the real block size is: $24 \times 512 = 12288$ bytes, three blocks of 4096. The gap between size and blocks returns in [file structure](#packing).
- **IO blk** is the transfer size the file system prefers.
- **links** counts the names (directory entries) that lead to this inode; [Directories and links](/directories-links-and-file-protection#hard-and-symbolic-links) shows how a file gets more than one.
- **mode** is the [protection](/directories-links-and-file-protection#permission-bits) in octal. Each digit is three bits, read 4, write 2 and execute 1, so the owner's 6 means read and write, and the 4 of the group and of everyone else means read only.

The `stat` command also shows the inode number, the device and four times: **access** (last read of the data), **modify** (last change to the data), **change** (last change to the inode, including any data change and any change of owner or protection) and, on newer file systems, **birth**.

> [!DEEPER] Going deeper: two classic traps in stat
>
> **ctime is not creation time.** The "c" stands for change: a write updates mtime and ctime, and `chmod` updates only ctime. For most of its history Unix kept no creation time at all.
>
> **Size can exceed the allocated space.** A program that seeks 1 GB past the end of an empty file and writes one byte creates a [**sparse file**](/file-system-implementation-and-allocation#sparse-files): its size is about 1 GB, but only one block is allocated, because the file system does not store the hole. Reading the hole returns zeros.

> [!DEEPER] Going deeper: how little xv6 records
>
> The teaching kernel xv6 keeps the minimum. Its [filestat](xv6:kernel/file.c#filestat) calls [stati](xv6:kernel/fs.c#stati), which copies five fields of the inode into the program's `struct stat`: the device, the inode number, the type (file, directory or device), the link count and the size. There is no owner, no protection and no time, so xv6 has no `chmod` and no ctime to misread.

> [!PROSES] Practice in Proses
> - [A file: its name, its inode and its blocks](proses:topic/fs-file-ops) runs create, write, stat, truncate, chmod, rename and unlink, and shows which of the three places each one touches.
> - [Which calls change the inode?](proses:exercise/fa-x-touch-inode) asks you to pick them out of a list of operations.
> - [A file in three places](proses:lesson/fa-file) is a short lesson on the name, the inode and the data blocks.

## Operations on files {#operations}

A file is an abstract data type, defined by its operations. The system provides six basic ones.

- **Create** finds space for the file and makes an entry for it in a directory.
- **Open** looks the name up once, checks the access mode and returns a handle for the other calls.
- **Write** and **read** transfer data at the **current-file-position pointer** and advance it by the bytes transferred. Reads and writes share one pointer per open file.
- **Reposition** (seek) sets the pointer without any I/O.
- **Delete** removes the directory entry and releases the file's space.
- **Truncate** keeps the attributes but sets the length to zero and releases the space.

Other operations are built from these. Appending is a write at the end; copying is a create, then reads and writes; renaming changes a directory entry and leaves the data in place. A move within one file system is a rename, and a move to another device is a copy followed by a delete. Archiving, compressing and encrypting are programs that read some files and write others.

Two details are often stated wrongly.

- **Close does not put the data on the device.** It releases the descriptor. Written data usually sits in the kernel's in-memory copy of the file, the page cache of [the kernel I/O subsystem](/the-kernel-io-subsystem#caching), and reaches the disk later; a program that must [survive a crash](/free-space-performance-and-recovery#sync-writes) calls `fsync`.
- **Delete on Unix removes a name.** The call is `unlink`. The inode and blocks are released only when [the last name is gone](/directories-links-and-file-protection#deleting-shared-files) and no process has the file open, so a process can keep reading a file just deleted.

## Why open exists: the open-file tables {#open-file-table}

Without open, every read and write would name the file and the system would search the directory each time. Open searches once, checks the access mode against the protection, copies what later calls need into a table in memory and returns a small integer, the **file descriptor** (a handle on Windows). Descriptors 0, 1 and 2 are standard input, output and error, so a program's first file usually gets 3. Then `read(3, buf, n)` needs no name, and `close(3)` returns the table entry. The system must therefore track who has each file open.

### Two levels in the textbook model {#two-level}

The textbook model keeps two kinds of table.

- A **per-process table** holds what depends on the process: its current-file pointer and access mode.
- A **system-wide table** holds, once, what is the same for everyone: the file's location, its size and an **open count**.

Suppose P1 has `data` open for writing with its pointer at 0 and `log` for reading with its pointer at 100, and P2 has `log` open with its pointer at 7000. Each process has its own pointer, while the system-wide entry for `log` has open count 2. Every open increments the count and every close decrements it, and the entry goes only at 0; removing it earlier would break a process still using the file.

### Three levels in Unix {#unix-tables}

Unix splits the system-wide information in two, so a descriptor leads through three tables, the first two of which [the kernel I/O subsystem](/the-kernel-io-subsystem#kernel-data-structures) sketched.

1. Each process has a **descriptor table** that maps a descriptor number to an entry of the open-file table.
2. The **open-file table** has one entry per successful `open`, holding the **offset** (the current-file pointer), the access mode and the number of descriptors that refer to it. POSIX calls it an open file description.
3. The [**in-memory inode**](/file-system-implementation-and-allocation#in-memory) table has one entry per file, with its location, size and a count of the open-file entries using it.

So the offset lives in the middle table, outside the process. Two consequences follow, both common interview questions.

- `fork` copies the descriptor table but not the entries, so parent and child share one entry and one offset. `dup` and `dup2`, used for [redirection](/processes-creating-processes#redirection), also give a second descriptor for the same entry.
- A second `open` of the same file, by the same process or another, creates a new entry with its own offset, starting at 0.

![Three columns of tables. On the left, P1's descriptor table maps fd 3 to entry A; P2's descriptor table maps fd 3 to entry A and fd 4 to entry B. In the middle, the open-file table holds entry A with offset 150, mode read-only and 2 references, and entry B with offset 0, mode read-only and 1 reference. On the right, one in-memory inode for the file log with open count 2. Arrows go from each descriptor to its entry and from both entries to the inode.](figures/open-file-tables.svg)

*Figure 1. The three Unix tables after call 5 of the worked example below. Two descriptors share entry A and its offset; the second open made entry B.*

Linux's version of these layers appears in [VFS, NFS and modern file systems](/vfs-nfs-and-modern-file-systems#vfs-objects).

### Worked example: seven calls {#seven-calls}

**Problem.** The file `log` is not open anywhere, and these calls happen in order.

1. P1 opens `log` read-only and gets descriptor 3.
2. P1 reads 100 bytes through descriptor 3.
3. P1 calls `fork`, creating P2.
4. P2 reads 50 bytes through descriptor 3.
5. P2 opens `log` again and gets descriptor 4.
6. P1 closes descriptor 3.
7. P2 exits.

After call 4, where does P1's next read through descriptor 3 start? After call 5, what is the offset of descriptor 4? How many open-file entries exist after each call, and what is the open count of `log`?

> [!SOLUTION] Show solution
>
> 1. **Call 1.** Open creates entry A with offset 0 and 1 reference, and P1's descriptor 3 points to it. The open count of `log` is 1.
> 2. **Call 2.** The offset lives in A, so A's offset goes from 0 to 100.
> 3. **Call 3.** P2 gets a copy of P1's descriptor table, so its descriptor 3 also points to A, which now has 2 references. No entry was created, so the open count stays 1.
> 4. **Call 4.** P2's read advances the shared offset:
>
>    $$
>    100 + 50 = 150.
>    $$
>
>    P1's next read therefore starts at offset 150.
> 5. **Call 5.** A new open creates entry B with offset 0 and 1 reference for P2's descriptor 4. The file has two entries, so its open count is 2, and the offset of descriptor 4 is 0.
> 6. **Call 6.** A drops from 2 references to 1. It stays, because P2's descriptor 3 still uses it.
> 7. **Call 7.** Exit closes P2's descriptors 3 and 4. A and B reach 0 references and are removed, and the open count falls to 0, so the in-memory inode can go too.
>
> The usual mistake is to give the child its own offset at `fork`. Only a new open makes a separate offset.

### Shared offsets in a real program {#sharepos}

The program below writes the letters A to Z into `letters.txt`. In part 1 the parent opens it, reads 4 bytes and forks; the child reads 4 bytes, and then the parent reads 4 more. In part 2 the child opens the file itself before reading. The function `rd` reads 4 bytes and prints them with the offset reported by `lseek(fd, 0, SEEK_CUR)`.

```c id="sharepos-main"
    for (int part = 1; part <= 2; part++) {
        printf("part %d\n", part);
        fd = open("letters.txt", O_RDONLY);
        rd("parent", fd);
        if (fork() == 0) {
            if (part == 2) fd = open("letters.txt", O_RDONLY);  /* its own open */
            rd("child", fd);
            _exit(0);
        }
        wait(NULL);
        rd("parent", fd);
        close(fd);
    }
```

```text output-of="sharepos"
part 1
  parent read ABCD, offset now 4
  child  read EFGH, offset now 8
  parent read IJKL, offset now 12
part 2
  parent read ABCD, offset now 4
  child  read ABCD, offset now 4
  parent read EFGH, offset now 8
```

In part 1 each read continues where the other process stopped, as in the seven-call example, so the parent's second read gets IJKL. In part 2 the child's own open starts at A and leaves the parent's offset alone, so the parent gets EFGH. The `fflush` in `rd` matters. When stdout is a pipe, `printf` output waits in a user-space buffer, `fork` copies that buffer, and the child's `_exit` discards its copy unflushed. Without the `fflush`, the child's lines would never appear. With `exit` in place of `_exit` they would appear, but each child would also flush its copy of the parent's pending lines, so those lines would be printed more than once (`part 1` and the parent's first read three times), as in the [fork puzzles](/processes-creating-processes#buffering).

<ProsesReplay input="verify/proses/sharepos.json" label="Replay sharepos.c in Proses" />

<details><summary>Full program</summary>

```c title="sharepos.c"
#include <fcntl.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static void rd(const char *who, int fd) {
    char b[5] = {0};
    if (read(fd, b, 4) == 4)
        printf("  %-6s read %s, offset now %ld\n", who, b, (long)lseek(fd, 0, SEEK_CUR));
    fflush(stdout);                    /* nothing left in the buffer at fork */
}

int main(void) {
    int fd = open("letters.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0 || write(fd, "ABCDEFGHIJKLMNOPQRSTUVWXYZ", 26) != 26) return 1;
    close(fd);
    for (int part = 1; part <= 2; part++) {
        printf("part %d\n", part);
        fd = open("letters.txt", O_RDONLY);
        rd("parent", fd);
        if (fork() == 0) {
            if (part == 2) fd = open("letters.txt", O_RDONLY);  /* its own open */
            rd("child", fd);
            _exit(0);
        }
        wait(NULL);
        rd("parent", fd);
        close(fd);
    }
    return 0;
}
```

</details>

Linux shows an open-file entry from outside: `/proc/<pid>/fdinfo/<fd>` gives its offset (`pos`), its open flags in octal and the file's inode number.

> [!REALRUN] On a real machine
> On a Linux x86-64 desktop, a program opened `letters.txt` read-only as descriptor 3, read 10 bytes and forked. The child read 5 more bytes and printed its fdinfo. The parent then opened the file again, write-only in append mode, as descriptor 4, and printed both:
>
> ```text output-of="fdinfo.c"
> child  fd 3  pos:	15
> child  fd 3  flags:	0100000
> child  fd 3  ino:	171346
> parent fd 3  pos:	15
> parent fd 3  flags:	0100000
> parent fd 3  ino:	171346
> parent fd 4  pos:	0
> parent fd 4  flags:	0102001
> parent fd 4  ino:	171346
> stat: inode 171346
> ```
>
> Both processes see position 15 on descriptor 3, the parent's 10 bytes plus the child's 5, because they share one entry; descriptor 4 is a separate entry at 0. In the flags, `0100000` is `O_LARGEFILE`, set on every open by a 64-bit program, and read-only is 0; for descriptor 4, `02000` is `O_APPEND` and `1` is `O_WRONLY`. All lines name the inode that `stat` reports.

Proses draws the same sequence as the three tables: it reads 10 bytes of a 24-byte file, forks, lets the child read 5 and opens the file a second time. It numbers descriptors from 0 instead of 3, but the tables end in the same state: one entry at offset 15 with two references, and a new entry at offset 0.

<ProsesReplay input="verify/proses/open-tables.json" label="Replay the shared offset in Proses" />

<details><summary>The fdinfo program</summary>

```c title="fdinfo.c"
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

/* Print the pos, flags and ino lines the kernel shows for one descriptor. */
static void show(const char *who, int fd) {
    char path[64], line[256];
    snprintf(path, sizeof path, "/proc/self/fdinfo/%d", fd);
    FILE *f = fopen(path, "r");
    if (!f) return;
    while (fgets(line, sizeof line, f))
        if (line[0] == 'p' || line[0] == 'f' || line[0] == 'i')
            printf("%s fd %d  %s", who, fd, line);
    fclose(f);
    fflush(stdout);
}

int main(void) {
    char b[10];
    int fd = open("letters.txt", O_RDONLY);          /* fd 3 */
    if (fd < 0 || read(fd, b, 10) != 10) return 1;   /* parent reads 10 */
    if (fork() == 0) {
        if (read(fd, b, 5) != 5) _exit(1);           /* child reads 5 more */
        show("child ", fd);
        _exit(0);
    }
    wait(NULL);
    int fd2 = open("letters.txt", O_WRONLY | O_APPEND);   /* fd 4 */
    show("parent", fd);
    show("parent", fd2);
    struct stat st;
    if (fstat(fd, &st) == 0) printf("stat: inode %lu\n", (unsigned long)st.st_ino);
    return 0;
}
```

</details>

> [!DEEPER] Going deeper: the same three tables in xv6
>
> xv6 keeps the tables in a few lines. Each process has an array `ofile` of descriptors, and every slot points into one system-wide table of `struct file`, whose entries hold a reference count `ref`, the offset `off`, the access mode and a pointer to the in-memory inode (see [struct file and the global file table](xv6:concept/open-file-table)). [sys_open](xv6:kernel/sysfile.c#sys_open) takes a free entry with [filealloc](xv6:kernel/file.c#filealloc), puts it in the process's lowest free slot with [fdalloc](xv6:kernel/sysfile.c#fdalloc) and sets the offset to zero, so each open makes its own offset, as above. [sys_dup](xv6:kernel/sysfile.c#sys_dup) and [kfork](xv6:kernel/proc.c#kfork) copy no entry: they call [filedup](xv6:kernel/file.c#filedup), which only adds one to `ref`, and that is why parent and child share one offset. [fileread](xv6:kernel/file.c#fileread) moves `off` forward by the bytes it read, and [fileclose](xv6:kernel/file.c#fileclose) subtracts one from `ref` and releases the inode only when it reaches zero.

> [!PROSES] Practice in Proses
> - [Three tables: descriptors, open files and inodes](proses:topic/fs-open-tables) runs a script of calls; try the preset that compares `dup` with a second `open`.
> - [fork shares the offset](proses:topic/fs-fork-offset) switches between opening the file before the fork and after it.
> - [Follow the offsets](proses:exercise/fa-x-offsets-table) asks you to fill in the offset after each call.
> - [Unlinking a file that is still open](proses:topic/fs-unlink-open) shows the inode outliving its last name.

<Quiz id="q1" />

<Quiz id="q2" />

## File locking {#locking}

A shared log or database is used by many processes, and one of them sometimes needs to keep the others away for a while. A **file lock** does this for the whole file or for a byte range. Locks come in the two strengths of [the readers-writers problem](/readers-writers-problem).

- A **shared lock** is like a reader lock: several processes can hold it at once.
- An **exclusive lock** is like a writer lock: one holder, and no shared locks meanwhile.

Systems differ in what a lock prevents.

- Under **mandatory locking**, the system enforces a lock on every read and write of the locked range, even by processes that never asked for a lock. Windows works this way: a `ReadFile` or `WriteFile` that overlaps a byte range another handle has locked with `LockFileEx` fails at once with a lock-violation error.
- Under **advisory locking**, the system tracks locks and makes conflicting lock requests wait, but a process that never asks for a lock can still read and write. Following the protocol is the programmer's job. Unix and Linux work this way, with `flock` for whole files and `fcntl` for byte ranges.

Linux once offered mandatory locking for `fcntl` locks, on files with the set-group-ID bit on and group-execute off on a file system mounted with `-o mand`, but the kernel dropped it in 2021 (version 5.15), so every program sharing a file must lock it itself. Locks are resources like any other, and two processes that lock two files in opposite orders can [deadlock](/deadlock).

### Worked example: four lock requests {#lock-example}

**Problem.** Four processes lock one file. P1 asks for a shared lock at time 0 and holds it for 4 units, P2 for a shared lock at 1 for 4, P3 for an exclusive lock at 2 for 3, and P4 for a shared lock at 3 for 3. Requests are served first come, first served: a new request waits if an earlier one is still waiting. When does each process get and release the lock?

> [!SOLUTION] Show solution
>
> 1. **Time 0.** Nobody holds the lock, so P1 holds it from 0 to 4.
> 2. **Time 1.** The only holder is shared, and shared locks are compatible, so P2 holds it from 1 to 5.
> 3. **Time 2.** An exclusive lock is compatible with nothing, so P3 waits for the two readers.
> 4. **Time 3.** P4 is compatible with the readers, but P3 is already waiting, so P4 queues behind P3.
> 5. **Time 4.** P1 releases. P2 still holds the lock, so P3 keeps waiting.
> 6. **Time 5.** P2 releases, and P3 holds the exclusive lock from 5 to 8.
> 7. **Time 8.** P3 releases, and P4 holds its shared lock from 8 to 11.
>
> P1, P2, P3 and P4 get the lock at times 0, 1, 5 and 8.

The tempting shortcut grants P4 at time 3, since it is compatible with the holders. P4 then holds the lock from 3 to 6 and P3 gets it only at 6; if overlapping readers kept arriving, the writer would starve. First come, first served prevents that. Figure 2 shows both schedules.

![Two timelines from 0 to 11 with one row per process. Top, first come first served: P1 holds a shared lock from 0 to 4, P2 from 1 to 5, P3 waits from 2 to 5 and holds the exclusive lock from 5 to 8, P4 waits from 3 to 8 and holds a shared lock from 8 to 11. Bottom, readers jump ahead: P1 0 to 4, P2 1 to 5, P4 holds a shared lock from 3 to 6, and P3 waits from 2 to 6 and holds the exclusive lock from 6 to 9.](figures/lock-timeline.svg)

*Figure 2. The four lock requests under first come, first served (top) and when a compatible reader may jump the queue (bottom).*

### flock on Linux {#flock}

`flock(fd, op)` takes a shared (`LOCK_SH`) or exclusive (`LOCK_EX`) lock on a whole file or releases it (`LOCK_UN`); adding `LOCK_NB` makes it fail with `EWOULDBLOCK` instead of waiting. The program below forks six processes, A to F, each opening `data.db` itself at a planned time. A and B ask for shared locks at 0 and 0.2 seconds, C for an exclusive lock at 0.4, and D for a shared lock at 0.6 while C waits. E asks for a shared lock with `LOCK_NB` at 3.0, and F writes at 3.2 without any lock. Each line starts with the time in seconds.

```c id="locks-child"
static void child(const struct req *r) {
    wait_until(r->at);
    int fd = open("data.db", O_RDWR);
    if (fd < 0) return;
    if (r->op == 0) {                          /* never asks for a lock */
        if (write(fd, "F was here", 10) == 10) say(r->who, "writes 10 bytes, no flock");
        return;
    }
    say(r->who, r->op & LOCK_EX ? "asks exclusive" : "asks shared");
    if (flock(fd, r->op) != 0) {               /* LOCK_NB: fail instead of waiting */
        say(r->who, strerror(errno));
        return;
    }
    say(r->who, "gets the lock");
    wait_until(now() + r->hold);
    say(r->who, "releases");
    flock(fd, LOCK_UN);
}
```

```text output-of="locks"
0.0 A asks shared
0.0 A gets the lock
0.2 B asks shared
0.2 B gets the lock
0.4 C asks exclusive
0.6 D asks shared
0.6 D gets the lock
1.5 A releases
1.6 D releases
2.5 B releases
2.5 C gets the lock
3.0 E asks shared
3.0 E Resource temporarily unavailable
3.2 F writes 10 bytes, no flock
3.5 C releases
data.db now holds: F was here
```

The output shows four facts about real locks.

- **The writer waits for the last reader.** C asks at 0.4 and gets the lock at 2.5, when B, the last reader, releases it.
- **Linux lets readers jump ahead.** D asks at 0.6, while C waits, and gets the lock at once. `flock` compares a request only with the locks held, which is the bottom schedule of Figure 2, so a stream of readers could starve C.
- **LOCK_NB turns waiting into an error.** E conflicts with C's exclusive lock and gets `EWOULDBLOCK` at once, which `strerror` spells "Resource temporarily unavailable".
- **The lock is advisory.** F never called `flock`, and its write went through while C held the exclusive lock.

<details><summary>Full program</summary>

```c title="locks.c"
#define _DEFAULT_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

struct req { char who; double at; int op; double hold; };   /* op 0: no flock */
static const struct req plan[] = {
    {'A', 0.0, LOCK_SH, 1.5}, {'B', 0.2, LOCK_SH, 2.3}, {'C', 0.4, LOCK_EX, 1.0},
    {'D', 0.6, LOCK_SH, 1.0}, {'E', 3.0, LOCK_SH | LOCK_NB, 0}, {'F', 3.2, 0, 0},
};
static struct timespec t0;

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (t.tv_sec - t0.tv_sec) + (t.tv_nsec - t0.tv_nsec) / 1e9;
}
static void wait_until(double t) {
    double d = t - now();
    if (d > 0) usleep((useconds_t)(d * 1e6));
}
static void say(char who, const char *what) {
    printf("%.1f %c %s\n", now(), who, what);
    fflush(stdout);
}

static void child(const struct req *r) {
    wait_until(r->at);
    int fd = open("data.db", O_RDWR);
    if (fd < 0) return;
    if (r->op == 0) {                          /* never asks for a lock */
        if (write(fd, "F was here", 10) == 10) say(r->who, "writes 10 bytes, no flock");
        return;
    }
    say(r->who, r->op & LOCK_EX ? "asks exclusive" : "asks shared");
    if (flock(fd, r->op) != 0) {               /* LOCK_NB: fail instead of waiting */
        say(r->who, strerror(errno));
        return;
    }
    say(r->who, "gets the lock");
    wait_until(now() + r->hold);
    say(r->who, "releases");
    flock(fd, LOCK_UN);
}

int main(void) {
    int fd = open("data.db", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0 || write(fd, "..........", 10) != 10) return 1;
    close(fd);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    int n = sizeof plan / sizeof plan[0];
    for (int i = 0; i < n; i++)
        if (fork() == 0) {
            child(&plan[i]);
            _exit(0);
        }
    while (wait(NULL) > 0) {}
    char buf[11] = {0};
    fd = open("data.db", O_RDONLY);
    if (fd >= 0 && read(fd, buf, 10) == 10) printf("data.db now holds: %s\n", buf);
    return 0;
}
```

</details>

> [!DEEPER] Going deeper: flock and fcntl locks are attached to different things
>
> A `flock` lock belongs to the open-file entry, so descriptors that share the entry after `fork` or `dup` share the lock. That is why each process above opens the file itself: with one inherited entry, no request would ever conflict.
>
> A byte-range lock from `fcntl(F_SETLK)` belongs to the pair (process, file). A child does not inherit it, and closing any descriptor for the file releases all of the process's locks on that file, a notorious trap. Linux's open-file-description locks (`F_OFD_SETLK`) give byte ranges with the `flock` behaviour.

<Quiz id="q3" />

<Quiz id="q4" />

## File types {#file-types}

To treat a file sensibly, the system or the program opening it must know what kind of data it holds. The common technique puts the type in the name, as an **extension** after a dot.

| Type | Usual extensions | Contents |
|:--|:--|:--|
| executable | exe, com, bin or none | a program ready to run |
| object | o, obj | compiled but not linked |
| source code | c, cc, java, py | source in some language |
| library | so, dll, a, lib | routines for programs to call |
| archive | zip, tar | several files grouped, often compressed |
| multimedia | png, jpg, mp3, mp4 | images, sound or video |

The Windows shell acts on the extension: double-clicking runs a `.exe`, `.com` or `.bat` file and opens any other file with the program registered for its extension. On Unix the extension is a hint for people and for programs that look at it, such as `gcc`, which compiles a `.c` file as C; the kernel ignores it. Classic Mac OS stored with each file a type code and the code of its creating program, so double-clicking a document opened the program that made it.

### Magic numbers {#magic-numbers}

Unix recognizes formats by their contents instead. Most binary formats begin with fixed bytes, a **magic number**. The program below compares the first 4 bytes of each file named on its command line with three magic numbers. It ran on `hello.txt`, a compiled hello-world program under a misleading name, a PNG image `logo.png`, a PDF file `spec.pdf`, and `photo.png`, which holds one line of text.

```c title="magic.c"
#include <stdio.h>
#include <string.h>

static const struct { unsigned char m[4]; const char *what; } known[] = {
    {{0x7f, 'E', 'L', 'F'}, "ELF executable or object"},
    {{0x89, 'P', 'N', 'G'}, "PNG image"},
    {{'%', 'P', 'D', 'F'}, "PDF document"},
};

int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        unsigned char b[4] = {0};
        FILE *f = fopen(argv[i], "rb");
        if (!f) continue;
        size_t n = fread(b, 1, 4, f);              /* only the first 4 bytes */
        fclose(f);
        const char *what = "no known magic number";
        for (size_t k = 0; k < sizeof known / sizeof known[0]; k++)
            if (n == 4 && memcmp(b, known[k].m, 4) == 0) what = known[k].what;
        printf("%-10s %02x %02x %02x %02x  %s\n", argv[i], b[0], b[1], b[2], b[3], what);
    }
    return 0;
}
```

```text output-of="magic.c"
hello.txt  7f 45 4c 46  ELF executable or object
logo.png   89 50 4e 47  PNG image
spec.pdf   25 50 44 46  PDF document
photo.png  6a 75 73 74  no known magic number
```

`7f 45 4c 46` is the byte 0x7f followed by the ASCII codes of E, L and F, the start of every ELF (executable and linkable format) file, which Linux uses for programs, object files and shared libraries. PNG files start with 0x89 and P, N, G, and PDF files with `%PDF`. The bytes of `photo.png` spell `just`, the first word of its text, so despite its name it is a text file.

The standard `file` command does the same with thousands of signatures; on these files it reported an ELF 64-bit executable, PNG image data, a PDF document and ASCII text. Running `./hello.txt` printed `hello, world`: the kernel ran it because it starts with the ELF magic number and has the execute bit set, whatever its name.

<Quiz id="q5" />

## File structure {#file-structure}

A file's type can also imply its internal structure, at one of three levels.

- **None.** A sequence of bytes or words.
- **Simple records.** Lines, or fixed-length or variable-length records.
- **Complex.** A formatted document or a relocatable load file, with headers and sections.

A system that supports many structures needs code for each, and new formats fit none of them: an encrypted file is neither text nor an executable. Unix and Windows therefore impose almost none. A file is a sequence of 8-bit bytes, which each program interprets as it likes, and the system understands only one structure, its executable format, ELF on Linux. Classic Mac OS gave every file a **resource fork**, for menus, icons and dialog texts, and a **data fork** for everything else.

### Logical records and physical blocks {#packing}

A disk reads and writes whole blocks of one size, the **physical records**, while programs think in **logical records** of any size. **Packing** puts several logical records in one block; with 12-byte records and 30-byte blocks, two records fit with 6 bytes to spare, unless a record may straddle two blocks. On Unix every logical record is one byte, and the file system packs bytes into blocks without the program ever seeing a boundary.

Space is allocated in whole blocks, so a file's last block is usually partly empty. That waste is **internal fragmentation**, about half a block per file on average, so larger blocks waste more.

**Problem.** A file holds 1000 records of 300 bytes, and blocks are 4096 bytes. How many blocks does it need, and how many bytes are wasted, (a) when a record may not cross a block boundary, and (b) when the file is a byte stream, as on Unix?

> [!SOLUTION] Show solution
>
> 1. **(a) Records per block.** Half a record does not count, so round down:
>
>    $$
>    \left\lfloor \frac{4096}{300} \right\rfloor = \lfloor 13.65 \rfloor = 13.
>    $$
>
>    Thirteen records use $13 \times 300 = 3900$ bytes, and 196 bytes of every block stay empty.
> 2. **(a) Blocks.** Since $1000 / 13 \approx 76.9$, 76 full blocks hold $76 \times 13 = 988$ records, and the remaining 12 records need one more block:
>
>    $$
>    \left\lceil \frac{1000}{13} \right\rceil = 77 \text{ blocks}.
>    $$
>
> 3. **(a) Waste.** The file is given $77 \times 4096 = 315392$ bytes for $1000 \times 300 = 300000$ bytes of data, so 15392 bytes are wasted.
> 4. **(b) Byte stream.** Records may now cross block boundaries:
>
>    $$
>    \left\lceil \frac{300000}{4096} \right\rceil = \lceil 73.24 \rceil = 74 \text{ blocks},
>    $$
>
>    that is 303104 bytes, and only the last block has a gap, of 3104 bytes.
>
> The trap is to answer 74 for case (a) as well, by dividing the total data by the block size. That is right only when records may span blocks; when they may not, every block loses 196 bytes and the file needs 77.

The `stat` output showed the same waste: `notes.txt` holds 10000 bytes in 24 units of 512, which is 12288 bytes or three blocks of 4096. Its last block holds 1808 bytes of data, so 2288 bytes are internal fragmentation.

<Quiz id="q6" />

## Sequential access {#sequential}

The order in which a program reaches a file's data is its **access method**. The simplest and most common is **sequential access**, modelled on a tape: records are processed in order, and a **current position** marks the next one.

- **read next** reads the record at the current position and advances past it.
- **write next** appends a record and moves the position to the new end.
- **reset** (rewind) moves the position back to the beginning.
- Some systems can also **skip** $n$ records forward or backward, sometimes only for $n = 1$.

The position moves by itself, so the program need not remember where it is. Editors, compilers and log processors read files this way.

![Two panels. Top, sequential access: records R0 to R7 in a row like a tape, with the current position under R2; read next reads R2 and moves on to R3, write next appends R8 at the end, and reset moves back to R0. Bottom, direct access: blocks numbered 0 to 7; an arrow labelled read 6 goes straight to block 6, and a curved arrow labelled then write 2 goes back to block 2.](figures/access-methods.svg)

*Figure 3. Sequential access moves one record at a time from a current position; direct access goes straight to any numbered block.*

## Direct access {#direct}

**Direct access**, also called relative access, is modelled on a disk. The file is a numbered sequence of fixed-length logical records, or blocks, readable and writable in any order: a program can read block 6 without touching blocks 0 to 5, then write block 2. The operations are **read n** and **write n**, or **position file n** followed by read next or write next.

The number $n$ is a **relative block number**: 0 is the file's first block, wherever it lies on the device. The system translates it to a physical block, so it can place the file anywhere, and a user cannot reach other files' blocks.

Databases rely on direct access. An airline can keep flight 713 in block 713 and fetch it with one read. With records of length $L$ stored without gaps, record $N$ starts at byte $L \cdot N$.

Sequential access is easy to simulate on a direct-access file with a current-position variable `cp`:

| Sequential operation | Direct-access equivalent |
|:--|:--|
| reset | `cp = 0` |
| read next | read block `cp`, then `cp = cp + 1` |
| write next | write block `cp`, then `cp = cp + 1` |

The reverse is clumsy: on a tape, every request for block $n$ means rewinding and reading forward $n$ blocks.

### Locating a record in its block {#locating}

When records may not cross block boundaries, a record number splits into a block number and a slot in the block. Take 300-byte records in 1024-byte blocks. A block holds

$$
\left\lfloor \frac{1024}{300} \right\rfloor = 3
$$

records using 900 bytes, and the last 124 bytes of every block are wasted. Block $b$ holds records $3b$ to $3b + 2$. For record 10, whole-number division gives $10 \text{ div } 3 = 3$, so block 3, and the remainder $10 \bmod 3 = 1$ gives slot 1, which starts at byte $1 \times 300 = 300$ of the block. Every block takes a full 1024 bytes, so the record starts at file byte

$$
3 \times 1024 + 300 = 3372.
$$

![Four blocks of 1024 bytes drawn as rows. Each holds three 300-byte slots and a grey 124-byte gap at the end. Block 0 holds records 0, 1 and 2; block 1 holds 3, 4 and 5; block 2 holds 6, 7 and 8; block 3 holds 9, 10 and 11. Record 10, in slot 1 of block 3, is highlighted; it starts at byte 300 of the block and at byte 3 times 1024 plus 300, which is 3372, of the file.](figures/record-packing.svg)

*Figure 4. Fixed-length records that may not span blocks. Record 10 is block 10 div 3 = 3, slot 10 mod 3 = 1.*

In general, with records of $R$ bytes, blocks of $B$ bytes and $k = \lfloor B/R \rfloor$ records per block, record $N$ lies at

$$
\begin{aligned}
\text{block} &= \lfloor N / k \rfloor,\\
\text{slot} &= N \bmod k,\\
\text{byte} &= \text{block} \cdot B + \text{slot} \cdot R.
\end{aligned}
$$

**Problem.** Records are 120 bytes, blocks are 1024 bytes, a record never spans two blocks, and numbering starts at 0. In which block is record 100, and which bytes of the block does it occupy?

> [!SOLUTION] Show solution
>
> 1. **Records per block.** $\lfloor 1024 / 120 \rfloor = 8$. Eight records use $8 \times 120 = 960$ bytes, so the last 64 bytes of every block are wasted, because a ninth record does not fit.
> 2. **Block and slot.**
>
>    $$
>    \begin{aligned}
>    100 \text{ div } 8 &= 12,\\
>    100 \bmod 8 &= 4.
>    \end{aligned}
>    $$
>
>    Blocks 0 to 11 hold 96 records, so record 100 is in slot 4 of block 12.
> 3. **Bytes.** Slot 4 starts at byte $4 \times 120 = 480$ of the block, so the record occupies bytes 480 to 599 of block 12.
>
> The trap is to compute $100 \times 120 = 12000$ and divide by 1024, which gives block 11 and offset 736. That ignores the 64 bytes skipped at the end of each of the first 12 blocks. The correct file offset is
>
> $$
> \begin{aligned}
> 12000 + 12 \times 64 &= 12768\\
> &= 12 \times 1024 + 480.
> \end{aligned}
> $$
>
> Fetching the record sequentially takes 101 read next operations after a reset, passing through blocks 0 to 12. Direct access needs one read of block 12.

### Direct access on Unix: lseek and read {#lseek}

A Unix file is a byte stream, so records exist only in the program, and direct access is a multiplication and two system calls. Take a file of 64-byte records open as descriptor 3, at offset 0.

- `lseek(3, 700 * 64, SEEK_SET)` sets the offset in the open-file entry to 44800, counted from the start because of `SEEK_SET`, reads nothing and returns 44800. This is position file 700.
- `read(3, rec, 64)` copies bytes 44800 to 44863 into `rec`, moves the offset to 44864 and returns 64, the bytes read. This is read next; the following one would return record 701.

> [!REALRUN] On a real machine
> A program wrote 4194304 records of 64 bytes, 268435456 bytes or 256 MiB, where record $n$ reads `part n qty q`. Its two fetch functions:
>
> ```c id="parts-fetch"
> static int fetch_direct(int fd, long n, char *rec) {
>     if (lseek(fd, n * REC, SEEK_SET) < 0) return -1;   /* position file(n) */
>     calls++;
>     return read(fd, rec, REC) == REC ? 0 : -1;          /* read next */
> }
>
> static int fetch_seq(int fd, long n, char *rec) {
>     for (long i = 0; i <= n; i++) {                     /* read next, n + 1 times */
>         calls++;
>         if (read(fd, rec, REC) != REC) return -1;
>     }
>     return 0;
> }
> ```
>
> `strace` prints every system call a program makes. Restricted to calls on this file, a direct fetch of record 700 showed:
>
> ```text
> openat(AT_FDCWD, "parts.dat", O_RDONLY) = 3
> lseek(3, 44800, SEEK_SET)               = 44800
> read(3, "part 700 qty 400                "..., 64) = 64
> close(3)                                = 0
> ```
>
> Records 0 to 699 were never read. Fetching record 4000000 both ways on a Linux x86-64 desktop, with the file in memory:
>
> ```text
> seq    part 4000000 qty 0: 4000001 read calls, 518.048 ms
> direct part 4000000 qty 0: 1 read calls, 0.001 ms
> ```
>
> Over three runs the sequential fetch took 518 to 527 ms and the direct fetch 1 to 2 microseconds. No disk was involved, so the sequential time is 4000001 system calls at about 130 ns each, growing with the record number, while the direct fetch always makes one call.

<details><summary>Full program</summary>

```c title="parts.c"
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define REC 64                  /* every record is 64 bytes */
#define NREC 4194304L           /* 4194304 x 64 bytes = 256 MiB */

static long calls;              /* read() calls made by a fetch */

static int fetch_direct(int fd, long n, char *rec) {
    if (lseek(fd, n * REC, SEEK_SET) < 0) return -1;   /* position file(n) */
    calls++;
    return read(fd, rec, REC) == REC ? 0 : -1;          /* read next */
}

static int fetch_seq(int fd, long n, char *rec) {
    for (long i = 0; i <= n; i++) {                     /* read next, n + 1 times */
        calls++;
        if (read(fd, rec, REC) != REC) return -1;
    }
    return 0;
}

static int make(void) {
    FILE *f = fopen("parts.dat", "w");
    if (!f) return 1;
    char body[REC];
    for (long n = 0; n < NREC; n++) {
        snprintf(body, sizeof body, "part %ld qty %ld", n, n * 37 % 500);
        fprintf(f, "%-63s\n", body);                    /* 63 bytes + newline */
    }
    if (fclose(f) != 0) return 1;
    printf("wrote %ld records, %ld bytes\n", NREC, NREC * REC);
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "make") == 0) return make();
    if (argc != 3) return 2;
    long n = atol(argv[2]);
    char rec[REC + 1] = {0};
    int fd = open("parts.dat", O_RDONLY);
    if (fd < 0) return 1;
    struct timespec a, b;
    clock_gettime(CLOCK_MONOTONIC, &a);
    int direct = strcmp(argv[1], "direct") == 0;
    int rc = direct ? fetch_direct(fd, n, rec) : fetch_seq(fd, n, rec);
    clock_gettime(CLOCK_MONOTONIC, &b);
    if (rc != 0) return 1;
    int len = REC - 1;
    while (len > 0 && rec[len - 1] == ' ') len--;      /* drop the padding */
    double ms = (b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6;
    printf("%-6s %.*s: %ld read calls, %.3f ms\n", argv[1], len, rec, calls, ms);
    close(fd);
    return 0;
}
```

</details>

> [!DEEPER] Going deeper: an offset without lseek in xv6
>
> xv6 has no `lseek`: the only things that move a file's offset are `read` and `write`, so a program there reaches record 700 by reading past the 700 before it. The kernel itself still does direct access. [fileread](xv6:kernel/file.c#fileread) passes the entry's offset to [readi](xv6:kernel/fs.c#readi), and `readi` finds the block with `bmap(ip, off / BSIZE)` and copies from byte `off % BSIZE` of it, the same division and remainder as the record formula above with records of one byte.

> [!PROSES] Practice in Proses
> - [Sequential and direct access](proses:topic/fs-access-methods) reads a file in order and by record number, and shows what each costs under different ways of storing the blocks.
> - [Where direct access hurts](proses:exercise/fa-x-access-which) asks which of several programs suffers when only sequential reads are cheap.
> - [Sequential and direct access](proses:lesson/fa-access) is a six-minute lesson on the same two methods.

<Quiz id="q7" />

## Indexed access {#indexed}

Direct access needs a record number, but a program often knows only a **key**, the field by which records are identified and sorted, such as a name. An **index** bridges the gap.

Take a relative file (a direct-access file read by relative block number) sorted by name, with 64 records per block. Its index holds, for each block, the block's first key and a pointer to it. To find Nair, the system searches the index in memory: if block 2 begins with Mishra and block 3 with Rao, Nair must be in block 2. One direct read brings block 2 into memory, where it is searched.

For a large file the index itself is too large for memory, so it gets an index of its own. IBM's **ISAM** (indexed sequential access method) uses two levels over a file sorted by key: a small **master index** in memory points to blocks of a **secondary index** on the device, whose entries point to data blocks. A lookup searches the master index without I/O, then reads one secondary-index block and one data block, so any record takes at most two direct reads.

![Three rows. The master index, in a dashed box labelled in memory, has entries S0, S1 and S2, each pointing to the secondary index block below it. Each secondary index block has three entries pointing to data blocks: D0 to D2, D3 to D5 and D6 to D8. One lookup is highlighted: master entry S1 leads to secondary block 1, labelled read 1, whose entry D3 leads to data block 3, labelled read 2.](figures/isam.svg)

*Figure 5. A two-level index in the style of ISAM. The master index is searched in memory; the lookup then reads one secondary-index block and one data block.*

**Problem.** A file holds 2,000,000 records of 64 bytes, sorted by key, in 4096-byte blocks, and an index entry takes 16 bytes. How large is a one-level index with one entry per data block? With two levels and only the master index in memory, how many reads does a lookup take?

> [!SOLUTION] Show solution
>
> 1. **Data blocks.** A block holds $4096 / 64 = 64$ records, so the file has
>
>    $$
>    \frac{2000000}{64} = 31250 \text{ data blocks}.
>    $$
>
> 2. **One-level index.** One 16-byte entry per data block takes $31250 \times 16 = 500000$ bytes. Since $500000 / 4096 \approx 122.07$, that is 122 full blocks and part of another, so 123 blocks. Keeping all of that in memory for one file is expensive.
> 3. **Master index.** Those 123 blocks become the secondary index. The master index needs one entry per secondary-index block:
>
>    $$
>    123 \times 16 = 1968 \text{ bytes},
>    $$
>
>    which fits in a single block and stays in memory.
> 4. **Lookup.** The master index is searched in memory, then one secondary-index block and one data block are read, 2 reads in total.
>
> For comparison, without an index a binary search over the sorted data blocks halves 31250 blocks with each read. Since $2^{15} = 32768 > 31250$, it needs up to 15 reads. A sequential scan reads 15625 blocks on average.

> [!DEEPER] Going deeper: from ISAM to B+-trees
>
> ISAM builds its index once. Records inserted later go to overflow areas, and lookups slow down until the file is reorganized. A **B+-tree** is a multilevel index of one-block nodes that split and merge as keys come and go, so a lookup always costs the tree's height. With 4096-byte nodes and 16-byte entries a node has 256 children, and three levels reach $256^3 \approx 16.8$ million data blocks. Databases use B+-trees for their indexes, and XFS and Btrfs use them for metadata.

<Quiz id="q8" />

## A last exercise: ten lookups three ways {#last-exercise}

**Problem.** A program looks up 10 customers by key in the 2,000,000-record file of the previous problem. How many block reads does it need with the two-level index, with binary search over the sorted data blocks, and with sequential search?

> [!SOLUTION] Show solution
>
> 1. **Two-level index.** Each lookup reads one secondary-index block and one data block, so $10 \times 2 = 20$ reads.
> 2. **Binary search.** Each lookup takes up to 15 reads of the 31250 data blocks, so up to $10 \times 15 = 150$ reads.
> 3. **Sequential search.** Each lookup reads 15625 blocks on average, so about $10 \times 15625 = 156250$ reads.
>
> The index costs 123 blocks of storage plus one block of memory, and it turns a scan of a whole file into two reads.

The next chapter, [Directories, links and file protection](/directories-links-and-file-protection#what-a-directory-does), asks how the system finds a file by name in the first place, and how one file can have several names.

## Sources {#sources}

- The attributes, operations, two-level tables, lock model, structure levels, access methods and ISAM follow A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts, chapter on the file-system interface.
- `flock`, `fcntl` and open-file-description locks are described in the Linux manual pages flock(2) and fcntl(2), and fdinfo in proc(5).
