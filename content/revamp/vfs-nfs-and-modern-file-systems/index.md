---
title: "VFS, NFS, ext4, btrfs and ZFS"
slug: "vfs-nfs-and-modern-file-systems"
date: "2026-12-13"
updated: "2026-12-13"
description: "How one read call works on every file system through the virtual file system, what users see when they share a file, how NFS serves files with stateless and idempotent requests, and how ext4, btrfs and ZFS place blocks, survive crashes and catch damaged data."
tags: [operating-systems, file-systems, vfs, nfs, ext4, btrfs, zfs, journaling, copy-on-write]
series: "Operating Systems"
series_order: 49
teaches: [vfs-layer, file-sharing-semantics, nfs, ext4-layout-journaling, btrfs, zfs]
mentions: [inode, dentry-cache, page-cache, file-descriptor, open-file-table, hard-vs-soft-links, unix-permission-bits, mounting, rpc, xdr, idempotence, stateless-server, distributed-information-systems, ldap, afs, block-groups, extents, delayed-allocation, journaling, copy-on-write, b-tree, checksums, raid-levels, snapshots]
prerequisites: [file-system-implementation-and-allocation, free-space-performance-and-recovery, files-and-access-methods, directories-links-and-file-protection]
merged_from: []
---

A Linux machine usually mounts several file systems at once: ext4 on the disk, FAT on a USB stick, tmpfs in memory, perhaps a directory from a server. Programs use the same `open`, `read`, `write` and `close` on all of them. This chapter shows the kernel layer behind that, what users see when they share a file, how NFS works, and how ext4, btrfs and ZFS place blocks, survive crashes and catch damaged data.

**Prerequisites:** [File-system implementation](/file-system-implementation-and-allocation) and [Free-space management, performance and recovery](/free-space-performance-and-recovery). Sizes use KiB, MiB and GiB for $2^{10}$, $2^{20}$ and $2^{30}$ bytes.

## Sharing files among users {#sharing-users}

Unix stores an **owner** ID and a **group** ID in every inode; the owner may change attributes and grant access, and a group is a set of users sharing some access. Each access compares the caller's user ID and groups with them and applies the matching [permission bits](/directories-links-and-file-protection#permission-bits). The IDs are plain numbers: on another machine user 1000 may be someone else, who then owns every file user 1000 created. So IDs must match across machines, or moved files must get new owners.

FAT, used on USB sticks and EFI partitions, stores no owner. Linux gives its files the owner, group and permissions from the mount options (`uid=`, `gid=`, `umask=`), and `chown` fails with "Operation not permitted". FAT has no inodes on disk either, so Linux builds inode objects in memory with invented numbers, because the virtual file system needs an inode for every file.

## The virtual file system {#vfs}

The **virtual file system** (VFS) is where a `read` call becomes "run the read code of this file's file system". The textbook draws three layers.

1. **The file-system interface**: `open`, `read`, `write`, `close` and descriptors, all that programs see.
2. **The VFS interface.** It separates generic operations from their implementations and gives each file a representation unique across all mounted file systems, Sun's **vnode**. Inode numbers are unique only within one file system (two disks can each have an inode 12); Linux uses the in-memory inode object, which points to its file system.
3. **The implementations**: ext4 and vfat for local disks, and an NFS client that turns operations into network requests.

### Four kinds of object in Linux {#vfs-objects}

- A **file object** is created by every `open`. It holds the offset, the access mode and a pointer to the file's operations. Processes share one only after `fork` or `dup`.
- A **dentry** is one name in a directory, linking the name to an inode. The **dentry cache** keeps them, so path walks need not reread directories.
- An **inode object** exists once per file, however many names or opens it has: size, owner, times, block map.
- A **superblock object** exists once per mounted file system: its type and sizes.

Each kind has a table of function pointers that each file system fills in: **file operations** (`read_iter`, `write_iter`, `mmap`, `fsync`), **inode operations** (`lookup`, `create`, `link`, `mkdir`), **dentry operations** that compare and hash names (vfat's ignores case, so `README` and `readme` are one name), and **super operations** (write an inode, sync, `statfs`).

`read` runs `vfs_read`, which calls `read_iter` from the file object's table: `ext4_file_read_iter` for ext4, `shmem_file_read_iter` for tmpfs, and the kernel's generic page-cache read `generic_file_read_iter` for vfat. The suffix `iter` means the data goes into a list of buffers. The VFS just follows the pointer. The program below copies the pattern with two toy file systems, one serving a string and one returning zeros.

```c id="minivfs-core"
struct file;
struct file_ops { long (*read)(struct file *f, char *buf, long n); };
struct file { const struct file_ops *f_op; const char *data; long pos; };

static long ram_read(struct file *f, char *buf, long n) {
    long left = (long)strlen(f->data) - f->pos;
    if (n > left) n = left;
    memcpy(buf, f->data + f->pos, (size_t)n);
    f->pos += n;
    return n;
}
static long zero_read(struct file *f, char *buf, long n) {
    memset(buf, '0', (size_t)n);
    f->pos += n;
    return n;
}
static const struct file_ops ram_ops = { ram_read }, zero_ops = { zero_read };

static long vfs_read(struct file *f, char *buf, long n) { return f->f_op->read(f, buf, n); }
```

<details><summary>Full program</summary>

```c title="minivfs.c"
#include <stdio.h>
#include <string.h>

struct file;
struct file_ops { long (*read)(struct file *f, char *buf, long n); };
struct file { const struct file_ops *f_op; const char *data; long pos; };

static long ram_read(struct file *f, char *buf, long n) {
    long left = (long)strlen(f->data) - f->pos;
    if (n > left) n = left;
    memcpy(buf, f->data + f->pos, (size_t)n);
    f->pos += n;
    return n;
}
static long zero_read(struct file *f, char *buf, long n) {
    memset(buf, '0', (size_t)n);
    f->pos += n;
    return n;
}
static const struct file_ops ram_ops = { ram_read }, zero_ops = { zero_read };

static long vfs_read(struct file *f, char *buf, long n) { return f->f_op->read(f, buf, n); }

int main(void) {
    struct file a = { &ram_ops, "hello, world", 0 }, b = { &zero_ops, NULL, 0 };
    char buf[8];
    for (int i = 0; i < 2; i++) {
        long n = vfs_read(&a, buf, 5);
        printf("a: \"%.*s\" pos %ld\n", (int)n, buf, a.pos);
        n = vfs_read(&b, buf, 5);
        printf("b: \"%.*s\" pos %ld\n", (int)n, buf, b.pos);
    }
    return 0;
}
```

</details>

```text output-of="minivfs.c"
a: "hello" pos 5
b: "00000" pos 5
a: ", wor" pos 10
b: "00000" pos 10
```

`main` reads 5 bytes twice from one file of each kind. Each `struct file` carries its own `pos`, so the second read of `a` continues at byte 5, as with the kernel's file object.

> [!DEEPER] Going deeper: dispatch in xv6
>
> xv6 has no VFS, but [fileread](xv6:kernel/file.c#fileread) is the same step in miniature. It looks at the file's type and calls the pipe code, a device's read function from the `devsw` table, or the read of an inode. Linux keeps the function table in every file object instead of branching on a type, so a new file system adds no case to the read path.

### Worked example: counting objects {#counting-objects}

**Problem.** `/m` is one mounted ext4 file system and `/m/y.txt` is a hard link to `/m/x.txt`. Process P opens `x.txt` twice (fd 3 and fd 4); process Q opens `x.txt` and `y.txt` once each. How many file objects, and how many dentries, inodes and superblocks for the file itself, do these opens use? If P reads 100 bytes on fd 3, where does its next read on fd 4 start?

> [!SOLUTION] Show solution
>
> 1. Each `open` makes a file object: **4**, two of them P's opens of one file.
> 2. One dentry per name: **2**.
> 3. A hard link is a second name for one inode: **1** inode.
> 4. One mounted file system: **1** superblock.
> 5. fd 3's file object moves to 100; fd 4's is still at 0, so the read starts at **byte 0**.
>
> The trap is "one inode, so one offset". Offsets live in file objects, which are shared only through `fork` or `dup`.

![Four layers from top to bottom. Process P has fd 3 and fd 4 and process Q has fd 3 and fd 4; each fd points to its own file object, the first at pos 100 and the other three at pos 0. Three file objects point to the dentry x.txt and the fourth to the dentry y.txt. Both dentries point to inode 12, and the inode points to the superblock of the ext4 file system on /m. The left margin reads: fds, 4 file objects, 2 dentries, 1 inode, 1 superblock.](figures/vfs-objects.svg)

*Figure 1. The VFS objects for the four opens. Only P's fd 3 has moved.*

<Quiz id="q1" />

### One program on four file systems {#same-call}

This program opens four files, asks `fstatfs` which file system each is on, and reads each with the same `read`. The `f_type` field is the file-system type's magic number; for ext4 it is also stored in the on-disk superblock.

```c title="samecall.c"
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <sys/vfs.h>
#include <unistd.h>

int main(void) {
    const char *path[] = { "note.txt", "/etc/hostname", "/proc/version",
                           "/sys/devices/system/cpu/online" };
    FILE *w = fopen("note.txt", "w");
    if (w) { fputs("hello\n", w); fclose(w); }
    for (int i = 0; i < 4; i++) {
        char buf[256];
        struct statfs sf;
        int fd = open(path[i], O_RDONLY);
        if (fd < 0 || fstatfs(fd, &sf) != 0) { perror(path[i]); continue; }
        ssize_t got = read(fd, buf, sizeof buf);
        printf("%-31s f_type 0x%-9lx read %zd bytes\n",
               path[i], (unsigned long)sf.f_type, got);
        close(fd);
    }
    return 0;
}
```

> [!REALRUN] On a real machine
>
> With the working directory on tmpfs and the root file system on ext4, the program printed:
>
> ```text
> note.txt                        f_type 0x1021994   read 6 bytes
> /etc/hostname                   f_type 0xef53      read 13 bytes
> /proc/version                   f_type 0x9fa0      read 211 bytes
> /sys/devices/system/cpu/online  f_type 0x62656572  read 5 bytes
> ```
>
> These are the magic numbers of tmpfs, ext4, proc and sysfs. `strace` shows the same calls for every file:
>
> ```text
> openat(AT_FDCWD, "note.txt", O_RDONLY)  = 3
> read(3, "hello\n", 256)                 = 6
> close(3)                                = 0
> openat(AT_FDCWD, "/sys/devices/system/cpu/online", O_RDONLY) = 3
> read(3, "0-31\n", 256)                  = 5
> close(3)                                = 0
> ```

> [!DEEPER] Going deeper: the path walk and the dentry cache
>
> A path walk looks each component up in the dentry cache by parent and name; only a miss calls the parent's `lookup`. **Negative dentries** remember missing names, so repeated searches for them cost no disk reads. At a mount point the walk moves to the mounted file system's root dentry, which is how a path crosses into tmpfs or NFS. xv6 has neither a dentry cache nor mounts: [namex](xv6:kernel/fs.c#namex) starts at the root or the current directory and calls [dirlookup](xv6:kernel/fs.c#dirlookup) for each component, which scans the directory's entries one by one; only inodes are cached, by [iget](xv6:kernel/fs.c#iget).

## Sharing files between machines {#remote-sharing}

Besides copying whole files with FTP or a browser, machines share files through a **distributed file system** (DFS), which makes remote directories appear in the local tree, used with the same `open` and `read`.

In the **client-server** model a server **exports** a directory to listed clients, identified by network name or IP address, both of which can be faked ([**spoofing**](/viruses-worms-and-network-threats#sniffing-spoofing)). Encrypted keys fix this but are harder to deploy. NFS's default `AUTH_SYS` trusts the client about the user: user 1001 on client U is user 1001 on server S1, so if 1001 is asha on U and ravi on S1, asha acts with ravi's rights, and IDs must agree everywhere. Linux servers map a client's root to `nobody` by default (**root squashing**); Kerberos (`sec=krb5`) gives real authentication.

### Distributed information systems {#dis}

Shared services keep names and IDs consistent: **DNS** turns host names into addresses, and Sun's **NIS** held user names, passwords and host names centrally but sent its maps, [password hashes](/authentication-and-security-defenses#storing-passwords) included, unencrypted to anyone who asked. **LDAP**, the open directory standard behind Windows's **Active Directory**, normally runs over [TLS](/cryptography-for-operating-systems#tls), and one directory lets a user log in everywhere with one identity, **secure single sign-on**.

### What can fail {#remote-failures}

Besides local failures, a remote file system can lose the network or its server mid-operation. The client then waits, a **hard mount** (the Linux default), or errors out after some retries, a **soft mount**, which avoids hangs but loses data if programs ignore errors. A server that keeps client state, such as open files and offsets, loses it in a crash. NFS version 3 keeps none, since every request carries all it needs; version 4 is stateful. This chapter follows version 3.

## Consistency semantics {#consistency-semantics}

The **consistency semantics** of a system say when one user's write becomes visible to others sharing the file. An `open`, the reads and writes after it, and the matching `close` form a **file session**. Common rules are Unix semantics, session semantics and immutable shared files; cached copies on several machines make the first hard.

### Unix semantics {#unix-semantics}

Under **Unix semantics** a write to an open file is visible at once to every user who has it open. In one mode users even share the offset, the shared entry after `fork` or `dup` from [the open-file tables](/files-and-access-methods#unix-tables). The file has a single image that all reads and writes act on in some order; across machines that image becomes an exclusive resource every access waits for.

The program below tests this on one machine. `shared.txt` holds `v0`. After `fork` the reader (child) and the writer (parent) open the file separately, so they share no offset, and the writer writes `v1` without `fsync` or `close`. Two pipes only fix the order. `pread` and `pwrite` work at a given offset without moving the file's offset.

```c id="unixsem-core"
    if (fork() == 0) {                         /* reader: its own open */
        int r = open("shared.txt", O_RDONLY);
        show("before the write", r);
        if (write(go[1], "x", 1) != 1) return 1;     /* let the writer go */
        if (read(done[0], &c, 1) != 1) return 1;     /* wait for its write */
        show("right after it", r);
        return 0;
    }
    int w = open("shared.txt", O_WRONLY);      /* writer: a separate open */
    if (read(go[0], &c, 1) != 1 || pwrite(w, "v1", 2, 0) != 2) return 1;
    printf("writer: wrote \"v1\", no fsync, file still open\n");
```

<details><summary>Full program</summary>

```c title="unixsem.c"
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static void show(const char *who, int fd) {
    char buf[3] = "";
    if (pread(fd, buf, 2, 0) != 2) return;
    printf("reader: %s, read \"%s\"\n", who, buf);
    fflush(stdout);
}

int main(void) {
    int fd = open("shared.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0 || write(fd, "v0", 2) != 2) return 1;
    close(fd);
    int go[2], done[2];
    char c;
    if (pipe(go) != 0 || pipe(done) != 0) return 1;
    if (fork() == 0) {                         /* reader: its own open */
        int r = open("shared.txt", O_RDONLY);
        show("before the write", r);
        if (write(go[1], "x", 1) != 1) return 1;     /* let the writer go */
        if (read(done[0], &c, 1) != 1) return 1;     /* wait for its write */
        show("right after it", r);
        return 0;
    }
    int w = open("shared.txt", O_WRONLY);      /* writer: a separate open */
    if (read(go[0], &c, 1) != 1 || pwrite(w, "v1", 2, 0) != 2) return 1;
    printf("writer: wrote \"v1\", no fsync, file still open\n");
    fflush(stdout);
    if (write(done[1], "x", 1) != 1) return 1;
    wait(NULL);
    close(w);
    return 0;
}
```

</details>

```text output-of="unixsem.c"
reader: before the write, read "v0"
writer: wrote "v1", no fsync, file still open
reader: right after it, read "v1"
```

Nothing was synced, yet the reader saw `v1` at once: both opens reach the same inode and the same page-cache pages, so there is one image.

### Session semantics and immutable files {#session-semantics}

The Andrew file system (AFS) uses **session semantics**. A write to an open file is invisible to users who already have it open, and on `close` the changes become visible only to sessions that start later. A file can thus have several images, one per open session, and when two writers overlap, [the last one to close wins](/file-recovery-sharing-practice#sharing): its whole image replaces the file. With **immutable shared files**, a shared file can be neither changed nor renamed, so every copy stays correct, and a new version is a new file.

### Worked example: three machines {#three-machines}

**Problem.** F holds `v0`. At t1 A opens F, at t2 B opens F, at t3 A writes `v1`, at t4 B reads, at t5 A closes, at t6 B reads, at t7 C opens F and at t8 C reads. What does each read return under Unix and under session semantics?

> [!SOLUTION] Show solution
>
> 1. **Unix.** One image, and A's write enters it at t3: B reads `v1` at t4 and t6, C reads `v1` at t8.
> 2. **Session, t4.** B reads its own image from t2, before the write: `v0`.
> 3. **Session, t6.** A has closed, but B's session began at t2, before the close: still `v0`.
> 4. **Session, t8.** C opened at t7, after the close: `v1`.
>
> The trap is t6. The close has happened, but B sees `v1` only after opening F again.

![Time runs down from t1 to t8, with one column each for machines A, B and C. Yellow bars mark open sessions: A from t1 to t5, B from t2 on, C from t7 on. A writes v1 at t3. Two result columns on the right: at t4 Unix gives v1 and session gives v0; at t6, outlined, Unix v1 and session v0; at t8 both v1.](figures/semantics-timeline.svg)

*Figure 2. The three-machine example; the outlined row is the read at t6.*

On Proses's AFS timeline a reader opens the file and another client changes it. The reader's next read, with the file still open, returns the old copy; only a new open shows the change.

<ProsesReplay input="verify/proses/session-open.json" label="Replay a change during an open session in Proses" />

<Quiz id="q2" />

## NFS {#nfs}

NFS, the network file system from Sun, is the classic DFS. Each machine keeps its own file systems and shares some; a client [mounts](/free-space-performance-and-recovery#mounting) a remote directory on a local one, and programs use it like a local directory, which is **transparency**.

### RPC and XDR {#rpc-xdr}

Client and server may be different machines, so NFS uses [**remote procedure calls**](/interprocess-communication#rpc) (RPC): a function call that travels as a message and runs on the other machine. A program on client U reads 4096 bytes; the NFS client turns this into a call of the server procedure READ with a file handle h7, offset 0 and count 4096. A **client stub** packs the procedure and its arguments into a message (**marshaling**).

The wire needs one byte order. 4096 is `0x00001000`; little-endian x86 stores it as `00 10 00 00`, other machines largest byte first. **XDR**, the external data representation, sends integers largest byte first in 4-byte units: a 32-bit integer such as the count 4096 takes 4 bytes (`00 00 10 00`), and a 64-bit **hyper** such as the version 3 offset takes 8. Each side converts. On server S1 a **server stub** unpacks the message and calls the local READ; the reply returns the same way. Without a timely reply, the client stub resends the request, which is safe for [idempotent requests](#idempotence).

### Mounting and name spaces {#nfs-mounts}

In the **mount protocol**, client U sends MOUNT with a directory name. S1 checks its export list, usually `/etc/exports`, and if U is allowed, returns a **file handle**, say h0, for the directory; U records the mount and h0 in its mount table. S1 also lists its mounted clients, only to notify them, for example before shutdown. The protocol can also unmount and list exports.

Each client builds its own **name space**. S1 exports `/export/data`, holding `proj`; S2 exports `/export/libs`, holding `net`; client U has its own `old.txt` in `/mnt/d`.

- U mounts S1's `/export/data` on `/mnt/d`: `/mnt/d/proj` appears, and `old.txt` is hidden until the unmount.
- U mounts S2's `/export/libs` on `/mnt/d/proj/lib`, a mount inside a mount (a **cascading mount**): `/mnt/d/proj/lib/net` appears.
- Client V mounts S1's `/export/data` on `/p`. V's `/p/proj/lib` is empty, since only U mounted S2 there. Mounts are not transitive.

One file can therefore have different names on different clients.

### The NFS protocol {#nfs-protocol}

There is one RPC per operation: LOOKUP finds a name in a directory, READDIR reads entries, CREATE, REMOVE, LINK, RENAME, MKDIR and RMDIR change the tree, GETATTR and SETATTR read and set attributes such as size, owner and times, and READ and WRITE move data. There is no OPEN or CLOSE. Each request carries everything: the file, the offset, the count. The file is named by a **file handle** made by the server from the file-system identifier and the inode number, plus a generation number described [below](#generation); clients treat it as opaque bytes.

A program in `/home/proj`, mounted with handle h0, works on the 8192-byte file `a.txt`:

| System call on U | RPC to S1 | Reply |
|:--|:--|:--|
| open a.txt | LOOKUP(h0, "a.txt") | handle h7, size 8192 |
| read 4096 | READ(h7, 0, 4096) | bytes 0 to 4095 |
| read 4096 | READ(h7, 4096, 4096) | bytes 4096 to 8191 |
| write 100 | WRITE(h7, 8192, 100) | ok, once on disk |
| close | none | |

U keeps the offsets 0, 4096 and 8192 in its own open-file table. S1 sees only handles and absolute offsets and never learns the file is open: it is **stateless**.

### Idempotent requests and retries {#idempotence}

**Problem.** `a.txt` holds 8192 bytes. U sends a WRITE of 4096 bytes at offset 8192. S1 writes the data, crashes before replying, and reboots. What does U do, and how large is the file?

> [!SOLUTION] Show solution
>
> 1. S1 wrote bytes 8192 to 12287: the file is 12288 bytes, and S1 kept no state about U to lose.
> 2. U times out and resends; S1 writes the same bytes in the same place: still **12288**.
> 3. The reply arrives; to U the crash was a slow reply.
>
> Doing the request twice equals doing it once: it is **idempotent**. "Add 4096 bytes at the end" would add them twice, giving 16384. That is why NFS sends offsets.

The same experiment on a local file uses `pwrite`, which takes an offset like NFS WRITE, and `O_APPEND`, which always writes at the end:

```c title="retry.c"
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static long size_of(int fd) { struct stat st; fstat(fd, &st); return (long)st.st_size; }

int main(void) {
    static char block[4096];
    memset(block, 'x', sizeof block);
    int a = open("abs.dat", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    int b = open("app.dat", O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0644);
    if (a < 0 || b < 0 || ftruncate(a, 8192) != 0 || ftruncate(b, 8192) != 0) return 1;
    for (int t = 1; t <= 2; t++) {             /* like an NFS WRITE: offset given */
        if (pwrite(a, block, 4096, 8192) != 4096) return 1;
        printf("write 4096 at offset 8192, try %d: size %ld\n", t, size_of(a));
    }
    for (int t = 1; t <= 2; t++) {             /* "add to the end": no offset */
        if (write(b, block, 4096) != 4096) return 1;
        printf("append 4096 at the end, try %d: size %ld\n", t, size_of(b));
    }
    close(a);
    close(b);
    return 0;
}
```

```text output-of="retry.c"
write 4096 at offset 8192, try 1: size 12288
write 4096 at offset 8192, try 2: size 12288
append 4096 at the end, try 1: size 12288
append 4096 at the end, try 2: size 16384
```

READ, WRITE, GETATTR and LOOKUP are idempotent. CREATE, REMOVE, RENAME and LINK are not: a retried REMOVE whose first attempt succeeded reports "no such file".

Proses can lose the reply to one WRITE. The client sends it again, the server receives it twice and writes the same bytes in the same place.

<ProsesReplay input="verify/proses/lost-write-reply.json" label="Replay a lost WRITE reply in Proses" />

> [!DEEPER] Going deeper: the duplicate request cache and NFS version 4
>
> Servers keep an in-memory **duplicate request cache** of recent replies, keyed by RPC transaction ID, so a retried non-idempotent request gets the saved reply. NFS version 4 is stateful: OPEN and CLOSE, locks with **leases** that clients renew, **delegations** that let a client keep working on a cached file until recalled, COMPOUND requests, one port (2049), and a **grace period** after a crash for clients to reclaim state.

<Quiz id="q3" />

### Generation numbers and stale handles {#generation}

Inode numbers are reused. If client U holds handle (file system 7, inode 12) for `report.txt`, and another client deletes it and creates `secret.txt` as inode 12, U's next READ would return `secret.txt`'s data. So each inode carries a **generation number** that changes on reuse; ext4 picks a random one for every new inode. U's handle is (7, 12, generation 41) and `secret.txt` is (7, 12, generation 42). The server sees the mismatch and returns **stale file handle** (`ESTALE`), an error instead of someone else's data.

### Writes, COMMIT and locking {#nfs-writes}

A stateless server writes the data, and any changed indirect blocks and inode, to disk before replying, so a crash is invisible to clients, but every WRITE waits for the disk, unless the server has **NVRAM** (battery-backed memory) to reply from. NFS version 3 adds **unstable writes**, acknowledged from memory; the client keeps copies and later sends **COMMIT**, which flushes them all, so it waits for the disk once per COMMIT. Each reply carries a **write verifier** that changes when the server reboots; a new one tells the client to resend its unstable WRITEs.

One WRITE RPC is atomic, but a large `write` becomes several RPCs, and the protocol has no locks, so two clients' writes can interleave. Version 3 locks through a separate lock manager; version 4 has locking built in.

### Path-name translation {#nfs-lookup}

The client sends one LOOKUP per path component: a directory handle and a name go out, the next handle comes back. It cannot send the whole path, because each client builds its own name space from its own mounts, and only it knows which server holds each component. A **directory name lookup cache** saves the RPC for components already looked up. If the server has mounted something on an exported directory, the client sees the directory underneath; to see the other file system it must mount it itself.

**Problem.** On U, S1's `/export/data` is mounted on `/mnt/d` and S2's `/export/libs` on `/mnt/d/proj/lib`, and the lookup cache is empty. U opens `/mnt/d/proj/src/main.c`, then `/mnt/d/proj/src/util.c`, then `/mnt/d/proj/lib/net/x.h`. How many LOOKUPs does each open send, and to which server?

> [!SOLUTION] Show solution
>
> 1. **`main.c`.** `mnt` is local; `d` is a mount point whose handle came with the mount. `proj`, `src` and `main.c` need one LOOKUP each: **3, to S1**.
> 2. **`util.c`.** `proj` and `src` are cached: **1, to S1**.
> 3. **`x.h`.** `proj` is cached. `lib` is S2's mount point, and U holds the handle of S2's exported root. `net` and `x.h`: **2, to S2**.
>
> The trap is to send S1 the whole path. S1 does not know that U mounted S2 on `lib`, so it would search its own `lib` and find the wrong file or nothing.

<Quiz id="q4" />

### NFS inside the kernel {#nfs-architecture}

The client's VFS hands calls on remote vnodes to the **NFS client**, which wraps them in RPC and XDR; on the server the **NFS server** passes them through its own VFS to the exported file system.

### Client caching and what users see {#nfs-caching}

Clients cache attributes and blocks. `open` asks the server whether cached attributes are current, and cached blocks are used only while they are. In the textbook model attribute entries expire after 60 seconds; Linux adapts between 3 and 60 seconds for files and 30 and 60 for directories. Clients also read ahead and delay writes, keeping each written block until the server confirms it. A new file may thus stay invisible elsewhere for 30 seconds or more (the directory's attribute lifetime), and a reader may or may not see another client's write: NFS gives neither Unix nor session semantics. Linux promises **close-to-open consistency**: `close` sends dirty data and `open` revalidates, so opening after another client's close shows the closed data.

**Problem.** Client B opens F at 0 s and caches size 4096. Client A's write reaches S1 at 12 s, making the size 8192. B calls `stat` at 30, 50 and 65 s. Attribute entries live 60 seconds. What does each `stat` return?

> [!SOLUTION] Show solution
>
> 1. At 0 s the open sends GETATTR; the cache holds 4096.
> 2. At 12 s S1's size becomes 8192, and nobody tells B.
> 3. At 30 s the entry is 30 s old, under 60: B answers **4096** from the cache.
> 4. At 50 s, still under 60: **4096**.
> 5. The entry expires at 60 s, so the `stat` at 65 s sends GETATTR: **8192**.
>
> B used a stale size, and trusted its cached blocks, for $65 - 12 = 53$ seconds. Reopening F at 30 s would have asked S1 and seen 8192 at once.

![Time runs down from 0 to 75 seconds. Left: the size on S1 is 4096 until 12 s and 8192 afterwards. Middle: B's cached size is 4096 from 0 to 60 s, expired from 60 to 65 s, and 8192 from 65 s. Notes on the right: open with GETATTR at 0 s; A's write reaches S1 at 12 s; stats answered from the cache with 4096 at 30 and 50 s, in red; the entry expires at 60 s; stat with GETATTR returns 8192 at 65 s.](figures/nfs-attr-cache.svg)

*Figure 3. The attribute-cache example; the red rows are stale answers.*

Proses counts in ticks instead of seconds. With a timeout of 6 ticks, a change by the other client at tick 1 and reads at ticks 5, 7 and 11, the first two reads come from the cache and are stale, and at tick 11 the entry has expired and the read asks the server.

<ProsesReplay input="verify/proses/attr-cache.json" label="Replay a stale read in Proses" />

<Quiz id="q5" />

> [!PROSES] Practice in Proses
> - [Requests that are not idempotent](proses:topic/dfs-dupcache) loses a REMOVE's reply, with and without a duplicate request cache.
> - [Twice the same as once](proses:exercise/dfs-x-idem) asks which requests are safe to repeat.
> - [NFS: the last close wins](proses:setup/fs/31) is a lab setup where the later close replaces the earlier.
> - [Close, then open](proses:exercise/dfs-x-c2o-table) asks what each open sees.

## ext4 {#ext4}

A local file system must decide where blocks go, survive a crash mid-write, and notice damaged data. ext4 updates blocks in place behind a journal and checksums only metadata; btrfs and ZFS copy on write, checksum every block and repair from a second copy where one exists. Building on [extents](/file-system-implementation-and-allocation#extents) and [journaling](/free-space-performance-and-recovery#journaling), this section adds ext4's layout, delayed allocation and journal modes.

### Block groups, flex_bg and sparse_super {#ext4-layout}

ext4 divides the disk into **block groups**, each as large as one bitmap block can track: a 4 KiB bitmap has $4096 \times 8 = 32768$ bits, so a group is 32768 blocks, 128 MiB. Originally each group began with its block bitmap, inode bitmap and inode table. With **sparse_super**, copies of the superblock and group descriptors sit only in group 0 (the primary), group 1 and groups numbered by powers of 3, 5 or 7. With **flex_bg**, the bitmaps and inode tables of 16 groups are packed at the start of the first, leaving the others almost all data, so large files get long extents.

> [!REALRUN] On a real machine
>
> `mkfs.ext4` with defaults on a 512 MiB image file, then `dumpe2fs`:
>
> ```text
> Block size:               4096
> Blocks per group:         32768
> Inodes per group:         8192
> Flex block group size:    16
> Inode size:               256
> Total journal size:       16M
> Group 1: (Blocks 32768-65535) csum 0x7418 [INODE_UNINIT, ITABLE_ZEROED]
>   Backup superblock at 32768, Group descriptors at 32769-32769
>   Reserved GDT blocks at 32770-32832
>   Block bitmap at 66 (bg #0 + 66), csum 0x05f4d7b5
>   Inode bitmap at 70 (bg #0 + 70), csum 0x00000000
>   Inode table at 585-1096 (bg #0 + 585)
> ```
>
> The image has 131072 blocks, 4 groups. An inode table is $8192 \times 256 / 4096 = 512$ blocks, and group 1's, blocks 585 to 1096, lies in group 0 with its bitmaps: flex_bg at work. A 4 GiB image has 32 groups, with copies in groups 0, 1, 3, 5, 7, 9, 25 and 27. A 300 MiB file copied in with `debugfs` got three extents inside the inode (depth 0):
>
> ```text
> Level Entries       Logical        Physical Length Flags
>  0/ 0   1/  3     0 - 30608   2159 -  32767  30609 
>  0/ 0   2/  3 30609 - 63311  32833 -  65535  32703 
>  0/ 0   3/  3 63312 - 76799  69632 -  83119  13488 
> ```
>
> Each extent stops at metadata: the end of group 0, group 1's backup blocks 32768 to 32832, and the 16 MiB journal that `mke2fs` put at blocks 65536 to 69631. The same file in an ext2 image, which uses a block map, took 76876 blocks.

### Extents for a 300 MiB file {#ext4-extents}

An extent maps a run of logical blocks to consecutive disk blocks. Its 16-bit length field marks an **unwritten** extent (space allocated but not yet written, read as zeros) with values above 32768, so a normal extent covers at most 32768 blocks, 128 MiB with 4 KiB blocks. The 48-bit start address reaches $2^{48}$ blocks of 4 KiB, 1 EiB. The inode's 60 bytes hold a 12-byte header and four 12-byte extents; beyond four, the slots point to blocks of extents, the extent tree.

**Problem.** A 300 MiB file uses 4 KiB blocks. What is the fewest extents it needs, and do they fit in the inode? With the classic block map (12 direct pointers, single, double and triple indirect blocks, 4-byte pointers), how many index blocks does it need?

> [!SOLUTION] Show solution
>
> 1. The file has
>
>    $$
>    \frac{300 \times 1024\ \text{KiB}}{4\ \text{KiB}} = 76800 \text{ blocks}.
>    $$
>
> 2. $76800 / 32768 \approx 2.34$, and two extents cover only 65536 blocks: **3 extents**, which fit in the inode's 4 slots with no extra block.
> 3. A block holds $4096 / 4 = 1024$ pointers. Direct pointers and the single indirect block cover $12 + 1024 = 1036$ blocks.
> 4. That leaves $76800 - 1036 = 75764$ blocks under the double indirect block. Each block of pointers below it covers 1024, and $75764 / 1024 \approx 73.99$, so it needs **74** of them, and no triple indirect block.
> 5. Index blocks:
>
>    $$
>    1 + 1 + 74 = 76 \text{ blocks} = 304\ \text{KiB}.
>    $$
>
> Extents need no extra block; the block map needs 76, as the ext2 image's 76876 blocks confirm. The traps: forgetting the double indirect block itself (75), and treating extents as unlimited.

### Delayed allocation {#delalloc}

An ext4 `write` copies data into the [page cache](/free-space-performance-and-recovery#unified-cache) and only reserves space. Blocks are chosen at writeback, by default within about 30 seconds, when the file's size is known and one long run can be given; a temporary file deleted before then never gets a block. Until then, extent listings show the flag `delalloc` and no physical location.

The cost: `write` returns before any block exists, so a crash before writeback loses the data unless the program called `fsync`. For the common pattern of writing a new version and renaming it over the old one without `fsync`, ext4 allocates early (`auto_da_alloc`), so a crash does not leave an empty file.

### Journal modes {#ext4-journal}

As in [journaling](/free-space-performance-and-recovery#journaling), a transaction is a **descriptor block** naming the home blocks, the new block versions, and a **commit block**, the commit record, written once they are all on disk; at the **checkpoint** the copies go home and the journal space is freed. A crash before the commit block leaves the old state; after it, recovery replays. ext4 has three modes, set with `data=`:

- **journal**: data and metadata enter the journal, then both go home; data is written twice.
- **ordered**, the default: data goes home first, then metadata is journaled, so metadata never points to blocks missing their new data.
- **writeback**: only metadata is journaled and data may land even after the commit, so after a crash a file can show old bytes of a deleted file.

**Problem.** An append writes 6 data blocks and changes 2 metadata blocks, with 1 descriptor and 1 commit block. How many block writes does each mode make through the checkpoint?

> [!SOLUTION] Show solution
>
> 1. **journal.** The journal gets $1 + 6 + 2 + 1 = 10$ blocks, and the checkpoint writes the 8 data and metadata blocks home: $10 + 8 = 18$.
> 2. **ordered.** 6 data blocks go home, the journal gets $1 + 2 + 1 = 4$, the checkpoint writes 2: $6 + 4 + 2 = 12$.
> 3. **writeback.** Also 12; only the ordering rule is gone.
>
> Journal mode writes data twice, so for large writes its cost approaches double. The trap is believing writeback is cheaper: it writes as many blocks.

Journal mode also turns off delayed allocation. Writing a 64 MiB file in journal mode costs about 128 MiB of device writes, against 64 MiB in the other modes. ext4 checksums its metadata (superblock, descriptors, bitmaps, inodes, extent blocks, directories, journal) but not file data, so silently corrupted data reaches the program unchanged.

> [!DEEPER] Going deeper: a journal in xv6
>
> The log in xv6's [commit](xv6:kernel/log.c#commit) is a small relative of `data=journal`. Every block an operation changes, file data included, is first copied into the log by [write_log](xv6:kernel/log.c#write_log). Writing the log header, which lists the home block numbers, is the commit point; only then are the blocks installed in their homes and the header cleared. After a crash, [recover_from_log](xv6:kernel/log.c#recover_from_log) replays a committed log at boot and ignores an uncommitted one.

<Quiz id="q6" />

> [!PROSES] Practice in Proses
> - [Journaling in three modes](proses:topic/fsi-journal) cuts the power at a write you choose and shows what recovery finds.
> - [Journal: writeback, stale data after replay](proses:setup/fs/11) is a lab setup where replay exposes old bytes.
> - [Cylinder groups](proses:topic/fsi-ffs) spreads files over groups, the idea behind ext4's block groups.

## btrfs {#btrfs}

btrfs stores everything in B-trees and never overwrites a tree node in place, the [copy-on-write](/free-space-performance-and-recovery#copy-on-write) design of the previous chapter.

### B-trees {#b-trees}

A **B-tree** keeps keys sorted, many per node. Leaves hold **items**, a key with its data; an inner node holds each child's address with the smallest key below it. To find key 300 in a root with keys 1, 120 and 510, the search takes the child of 120, since $120 \le 300 < 510$, and descends to a leaf, reading one node per level; the number of levels is the **height**. A 16 KiB btrfs inner node spends 101 bytes on its header and 33 per child, so it has up to $\lfloor (16384 - 101)/33 \rfloor = 493$ children, and trees with millions of items are 3 or 4 levels high. A btrfs key is (object ID, type, offset), and an item may be an inode, a directory entry or a file extent.

### The trees of btrfs {#btrfs-trees}

The superblock points to the **root tree**, which locates the other trees, and to the **chunk tree**, which maps btrfs's logical addresses to places on the devices, so one file system can span several disks. Each subvolume has an **FS tree** of inodes, directories and file extents. The **extent tree** records which blocks are used and how many trees refer to each. The **checksum tree** holds a 4-byte crc32c for every 4 KiB data block: in a fresh image, a 1 MiB file had one checksum item of 1024 bytes, 4 for each of its 256 blocks.

### A copy-on-write update {#btrfs-cow}

**Problem.** The superblock points to root R; R points to A and B; A to leaves L1 and L2; B to L3 and L4. An item in L3 changes. Which nodes are written, in which order, and how many bytes does a change cost in a tree of height 4 with 16 KiB nodes?

> [!SOLUTION] Show solution
>
> 1. A changed copy of L3, L3', goes to a new place.
> 2. B holds L3's old address and cannot be overwritten, so B' is written, pointing to L3' and L4.
> 3. Likewise R' points to A and B'. The change climbs from leaf to root; A, L1, L2 and L4 are shared.
> 4. Last, one superblock write switches from R to R'. A crash before it leaves the old tree complete, with no journal needed.
> 5. The old R, B and L3 are freed unless a snapshot uses them.
> 6. Height 4 means $4 \times 16 = 64$ KiB per changed item. **DUP**, the default for metadata on one disk, writes each node twice: 128 KiB. So btrfs batches many changes per commit.

![A tree with the superblock on top. The old root R, inner node B and leaf L3 are grey and dashed; new nodes R', B' and L3' are orange. The superblock points to R'; R' points to A and B'; A to L1 and L2; B' to L4 and L3'. The legend says the orange nodes are written in the order L3', B', R', then the superblock; blue nodes A, L1, L2 and L4 are shared by both trees; grey ones are freed unless a snapshot uses them.](figures/btrfs-cow.svg)

*Figure 4. Changing one item in L3 copies only the path from leaf to root.*

<Quiz id="q7" />

### Subvolumes and snapshots {#btrfs-snapshots}

A **subvolume** is a separate FS tree that looks like a directory. A **snapshot** is a new subvolume whose new root points to the original's children, whose reference counts rise, so it costs almost nothing. If the original then changes L3, it gets R', B' and L3' while the snapshot keeps the old nodes. For a 100 MiB file, both report 100 MiB shared after the snapshot; after 10 MiB are overwritten, the subvolume has 10 MiB exclusive in new blocks and the snapshot keeps the old 10 MiB. btrfs snapshots are writable unless made read-only.

### Checksums and scrub {#btrfs-checksums}

Each tree node has a checksum in its header and each data block has its crc32c in the checksum tree, compared on every read. On a mismatch with another copy available (DUP metadata, a RAID 1 profile), btrfs reads that copy, returns it and rewrites the bad one. With no other copy, the default for data on one disk, the read fails with `EIO`: the program gets an error instead of wrong bytes, which ext4 would have returned silently. A **scrub** reads and checks every block in the background and repairs what it can; without redundancy it can only report.

> [!DEEPER] Going deeper: fsync, the log tree and nodatacow
>
> `fsync` writes the changed items into a **log tree**, which is replayed at mount after a crash and dropped at the next commit, so `fsync` avoids copying a full path to the root. `nodatacow` files (VM images, databases) are overwritten in place without data checksums. Superblock copies sit at 64 KiB, 64 MiB and 256 GiB, with backup roots.

## ZFS {#zfs}

### Pools, vdevs and datasets {#zfs-pools}

ZFS has no partitions or fixed volume sizes. Disks form **vdevs**: a single disk, a **mirror**, or **raidz** with one, two or three parity blocks (raidz1 is like RAID 5). The vdevs form a **pool** striped across them, and **datasets**, the file systems, take blocks from it and give them back; a quota is just a setting. A dataset writes a file in **records** of up to `recordsize` (default 128 KiB), and overwriting part of a record copies the whole record. Copy-on-write works as in btrfs; checksums live elsewhere.

### Checksums in the parent {#zfs-checksums}

A ZFS **block pointer** holds a child's address and the child's checksum, fletcher4 by default; no block checks itself. The **uberblock**, ZFS's superblock, is rewritten at every commit and points to the tree's root. Each data block is checked against its indirect block, that block against its parent, and so on to the uberblock.

The checksum is kept outside the block because a misdirected or lost write leaves an old block that is consistent with itself; only the parent knows what belongs there. Since every change is copied up to the uberblock, tree and checksums always match.

![Top: the uberblock holds the address and checksum of the root; the root holds those of L1; the indirect block L1 holds two block pointers with the address and checksum of data blocks D0 and D1. Bottom: reading D1 from a two-way mirror. Step 1 reads side A, whose checksum does not match the one in L1. Step 2 reads side B, which matches. Step 3 gives the program D1. Step 4 rewrites side A with the good copy.](figures/zfs-checksums.svg)

*Figure 5. Checksums sit in the parent's block pointer, so a mirror can tell its good copy from its bad one.*

### Self-healing on a mirror {#zfs-self-heal}

In Figure 5, side A of a mirror holds a damaged D1. ZFS reads side A, sees the mismatch, reads side B, which matches, returns that data and rewrites side A; a scrub does this for every block. [RAID 1](/disk-management-swap-space-and-raid#striping) has two copies but no checksums: it notices sectors the disk reports unreadable, but when a disk silently returns wrong data it cannot tell which copy is right, and a read from the bad side returns wrong data.

> [!DEEPER] Going deeper: block pointers, ditto blocks and the RAID 5 write hole
>
> A 128-byte block pointer holds up to three addresses (DVAs: vdev, offset, size), a 256-bit checksum and the block's birth transaction. Metadata gets two or three copies even on one disk (**ditto blocks**). DVA offsets start after the device's first 4 MiB (labels and boot area), so offset `0x8000` is byte $32768 + 4194304 = 4227072$, 4 KiB block 1032. A [RAID 5](/disk-management-swap-space-and-raid#raid5) crash between a data write and its parity update leaves them inconsistent (the **write hole**); raidz writes every block as a new full stripe instead.

### Snapshot space {#zfs-snapshots}

**Problem.** A dataset holds an 800 MiB file. After a snapshot, 120 MiB of the file are overwritten. How much space does the snapshot use, how much do dataset and snapshot use together, and how much comes back if the file is then deleted?

> [!SOLUTION] Show solution
>
> 1. At creation the snapshot uses **0**: both see the same blocks.
> 2. The overwrite goes to 120 MiB of new blocks. The old 120 MiB stay, referenced only by the snapshot, which now uses **120 MiB**.
> 3. Together: $800 + 120 = 920$ MiB.
> 4. Deleting the file frees only the 120 MiB of new blocks. The snapshot still sees the other 680 MiB and now holds $680 + 120 = 800$ MiB.
>
> The traps: a snapshot starts at 0 bytes, and `rm` frees nothing that a snapshot still references.

ZFS snapshots are read-only; a writable copy is a **clone**.

<Quiz id="q8" />

> [!PROSES] Practice in Proses
> - [Copy-on-write trees and checksums](proses:topic/fsi-cow) writes a new tree and flips the root; you choose the power cut or flipped bit.
> - [COW: a flipped bit, caught](proses:setup/fs/23) is a lab setup where a checksum finds the damaged block.
> - [COW: a snapshot keeps the old tree](proses:setup/fs/24) is a lab setup where an overwrite leaves the snapshot's blocks alone.
> - [Before the flip](proses:exercise/fi-x-cow-crash) asks what a crash before the root write leaves.

## Choosing among ext4, btrfs and ZFS {#comparison}

| | ext4 | btrfs | ZFS |
|:--|:--|:--|:--|
| Layout | extent tree per file | B-trees for everything | block-pointer trees |
| Crash safety | journal | copy-on-write | copy-on-write |
| Data checksums | none | crc32c, checksum tree | fletcher4, in parent |
| Snapshots | none | writable | read-only, clones writable |
| Several disks | md RAID or LVM below | built in | built in |

ext4 is simple and fast on one disk. Copy-on-write buys snapshots, checksums and repair with extra writes (each change rewrites a path to the root) and fragmentation (rewritten parts of a file move). btrfs's RAID 5 and 6 are still marked unstable, so multi-disk btrfs usually means RAID 1 or 10.

A last exercise: a database file on ZFS is overwritten in random 8 KiB pieces while hourly snapshots are kept. Which cost above grows, and which dataset setting would you examine first?

> [!SOLUTION] Show solution
>
> 1. With the default `recordsize`, each 8 KiB overwrite copies a whole 128 KiB record to a new place.
> 2. The hourly snapshot keeps the old record, so snapshot space grows by about 128 KiB per write, $128 / 8 = 16$ times the data changed, and the file fragments as its records move.
> 3. Examine `recordsize` first and set it to the database page size, here 8 KiB; each write then copies only 8 KiB.

[File systems practice](/file-systems-practice) and [its second part](/file-recovery-sharing-practice#free-space-recovery), with copy-on-write snapshots, have more questions of this kind.

## Sources {#sources}

- Silberschatz, Galvin and Gagne, Operating System Concepts.
- Linux kernel VFS and ext4 documentation; nfs(5); RFC 1813, RFC 8881, RFC 4506.
- btrfs and OpenZFS documentation; Bonwick et al., "The Zettabyte File System".
