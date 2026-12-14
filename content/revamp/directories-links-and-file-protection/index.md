---
title: "Directories, Links and File Protection"
slug: "directories-links-and-file-protection"
date: "2026-12-13"
updated: "2026-12-13"
description: "How a directory turns names into files, from one flat list to trees and shared graphs; what hard and symbolic links are and when a file with several names is really deleted; and how Unix decides who may read, write or search a file."
tags: [operating-systems, file-systems, directories, hard-links, symbolic-links, permissions, acl, umask]
series: "Operating Systems"
series_order: 46
teaches: [directory-operations, single-two-level-tree-dirs, acyclic-graph-dirs, hard-vs-soft-links, access-control-lists, unix-permission-bits]
mentions: [file-control-block, inode, path-names, current-directory, link-count, unlink, dangling-link, garbage-collection, eloop, umask, setuid, setgid, sticky-bit, posix-acl, effective-uid, open-file-table]
prerequisites: [files-and-access-methods]
merged_from: []
---

The previous chapter treated a file as a named sequence of bytes that a process opens, reads and writes. This chapter answers three questions around that: how the system finds a file by its name, how one file can have several names and when it is really gone, and who may read, change or remove it. Short C programs check each answer on a real Linux system.

**Prerequisites:** [The file concept and access methods](/files-and-access-methods) for file attributes, the file control block and the open-file table, and [fork, exec and wait](/processes-creating-processes) for processes that inherit settings from their parent.

## What a directory does {#what-a-directory-does}

Before a file can be opened, the system must find it from a name such as `fs.txt`, and a **directory** does this. It is a symbol table that maps each name to the file's **file control block** (FCB), the record that holds the file's size, owner, permissions and the location of its blocks. The directory itself is kept on disk, much like a file, so it survives a reboot and can grow large.

A directory supports six operations:

- **search** for the entry with a given name, or for all names that match a pattern;
- **create** an entry when a new file is made;
- **delete** an entry when a file is removed;
- **list** the entries, often with their attributes;
- **rename** an entry, which may also move it to another directory;
- **traverse** the whole file system, for example to make a backup.

The organisation of the entries decides how fast a search is, whether two files may share a name, and whether users can share files. Five organisations are classic.

## Single-level and two-level directories {#single-and-two-level}

A **single-level directory** keeps every file of every user in one directory (Figure 1, top). Creating and searching are simple, but every name must be unique across the whole system. If Ravi and Mona both want a file called `test`, only one of them can have it. A user with 1000 files needs 1000 different names and has no way to group them.

A **two-level directory** gives each user a separate **user file directory** (UFD). A **master file directory** (MFD) at the top holds one entry per user, which points to that user's UFD. When Mona asks for `test`, only her own UFD is searched, so Ravi, Mona and Amit can each have a file called `test`. A file is now named by the user and the file name together, written `/mona/test`, and this is the first **path name**.

The isolation makes sharing awkward. System programs, which every user needs, are not copied into every UFD. They live in one special directory, and a **search path**, a list of directories to try in order, tells the system where to look for a command. Unix shells still do this through the `PATH` variable.

![Top: a single-level directory is one row of entries, test, data, mail, hex and a.out, each pointing to one file, so only one user can have a file called test. Bottom: a two-level directory has a master file directory with one entry per user, ravi, mona and amit, each pointing to that user's own file directory. All three user directories contain a file called test, and Mona's is reached by the path /mona/test.](figures/single-and-two-level.svg)

*Figure 1. A single-level directory forces unique names; a two-level directory gives each user a private set of names.*

## Tree-structured directories {#tree}

A tree extends the two levels to any depth. There is one **root** directory, and every directory may contain files and further directories. Every file has exactly one path from the root, which is its unique name.

Each process has a **current directory**, also called the working directory, which the OS keeps for the process and which a child inherits after `fork`. A path can be written in two ways.

- An **absolute path** starts at the root, for example `/home/ravi/notes/fs.txt`.
- A **relative path** starts at the current directory. From `/home/ravi/os` the same file is `../notes/fs.txt`, where `..` means the parent directory.

A directory is itself a file whose content is the list of entries. One bit in its FCB marks it as a directory, so ordinary writes cannot scramble the list; only the directory operations change it.

Deleting a directory that still contains files needs a policy, and Unix offers two. `rmdir` refuses with "Directory not empty", so the user must empty the directory first and nothing disappears by accident. `rm -r` deletes everything below: it calls `unlink` on every file, which removes one name of the file, and `rmdir` on each directory once it is empty. That is convenient and dangerous, since one command can erase a whole subtree.

<Quiz id="q1" />

### Inside a directory file: `.` and `..` {#inside-a-directory}

In Unix each directory entry holds only two things, a name and an **inode number**. The **inode** is the Unix FCB, holding every attribute of the file except its name; its layout on disk is covered in [the next chapter](/file-system-implementation-and-allocation#on-disk). Figure 2 shows the directory files of a small tree, with inode numbers chosen for the example.

When `mkdir` creates a directory, it puts two entries into it: `.`, which names the directory itself, and `..`, which names its parent. In the figure, ravi is inode 20, and the directory os (inode 31) contains `.` = 31 and `..` = 20. The file system creates and maintains these two entries; a user cannot make or remove them.

In the classic design, and in xv6, looking up `..` in os is an ordinary search of the entries of os, and it yields inode 20, which is ravi. So ravi can be reached through its entry in home, through its own `.`, and through the `..` of each of its subdirectories.

![Top: a tree with root /, then home, then ravi, which contains the directories os and notes; notes contains the file fs.txt. The current directory is os. The absolute path /home/ravi/notes/fs.txt searches four directories, /, home, ravi and notes, numbered 1 to 4. The relative path ../notes/fs.txt from os searches three: os (for ..), ravi and notes. Bottom: the directory file of ravi (inode 20) holds . = 20, .. = 12, os = 31 and notes = 32; the directory file of os (inode 31) holds . = 31 and .. = 20, so the .. entry inside os leads back to ravi.](figures/tree-and-dot-entries.svg)

*Figure 2. A path is resolved one directory at a time, and `..` is a stored entry like any other.*

**Problem.** The current directory is `/home/ravi/os`. How many directories are searched to reach fs.txt through the absolute path `/home/ravi/notes/fs.txt`, and how many through the relative path `../notes/fs.txt`?

> [!SOLUTION] Show solution
>
> 1. The absolute path starts at the root. The lookup searches `/` for home (1), home for ravi (2), ravi for notes (3) and notes for fs.txt (4), so four directories are searched.
> 2. The relative path starts at os. The lookup searches os for `..` (1), which yields ravi, then ravi for notes (2) and notes for fs.txt (3), so three directories are searched.
> 3. The trap is to treat `..` as free. In the textbook model it is a real entry stored in os, found by a search like any other name, so a relative path saves work only when the file is near the current directory.

Every component of a path costs one directory search; the Linux command `namei` prints the components as it follows a path.

<ProsesReplay input="verify/proses/lookup-four.json" label="Replay a four-directory lookup in Proses" />

Proses uses its own sample tree (ana and `todo`), so the names differ, but the lookup searches the same four directories.

> [!DEEPER] Going deeper: why deep paths are still fast
>
> A search inside one directory may scan the entries or use a [hashed tree](/file-system-implementation-and-allocation#hash-table), as ext4 does for large directories. Linux also caches recent lookups in the directory-entry cache (dcache), so a repeated path is resolved in memory; the [VFS chapter](/vfs-nfs-and-modern-file-systems#vfs-objects) describes this layer.
>
> Linux does not search a directory for `..`: the VFS follows the parent of the cached directory entry, which is how `..` at the root of a mounted file system leads to the directory it is mounted on and how `..` at / or a chroot root stays put. Btrfs does not store `.` and `..` on disk at all.
>
> The teaching kernel xv6 shows the plain version with no such help. [dirlookup](xv6:kernel/fs.c#dirlookup) reads the entries of one directory in order and compares each name with the one wanted, and [namex](xv6:kernel/fs.c#namex) calls it once per component of the path, starting from the root for an absolute path and from the process's current directory for a relative one.

> [!PROSES] Practice in Proses
> - [Single-level, two-level, tree and acyclic graph](proses:topic/fs-dir-structures) makes the same users create the same files in each of the four structures and shows which names the file system refuses.
> - [Path lookup, inode by inode](proses:topic/fsi-lookup) walks a path one directory at a time, including a path through `..` and one that fails for lack of permission.
> - [Which structure?](proses:exercise/fa-x-dir-kind) asks which is the simplest structure that allows shared names, groups and a shared file.

## Acyclic-graph directories {#acyclic-graph}

In a tree every file and directory has one parent. Suppose Ravi and Mona share a project whose directory sits inside Ravi's directory, and Mona wants it in her own directory too. An **acyclic-graph directory** lets the same file or subdirectory appear in several directories, provided no cycle forms. There is still one copy of the file, so Ravi's changes are visible at once through Mona's name.

A shared entry can be made in two ways.

- A **symbolic link**, or soft link, is a special entry whose content is the path name of the target.
- A **hard link** is a second directory entry that refers to the same FCB.

Copying the entry, with its record of the file's blocks, into both directories fails: after one append the two copies disagree about the file's size and blocks.

Sharing brings two problems.

- **Aliasing.** A shared file has several absolute paths, so a traversal that searches, totals disk usage or makes a backup must not count or copy it twice.
- **Deletion.** When one user deletes a shared file, the other names must be dealt with. Deleting a symbolic link removes only the link. Deleting the file itself leaves every symbolic link to it **dangling**, holding a path that leads nowhere. For hard links the file keeps a **reference count** of the entries that point to it. Removing an entry lowers the count by one, and the file is freed only when the count reaches 0. Unix keeps this count in the inode and calls it the **link count**.

**Problem.** A file F is created as `/a/f`, and four steps follow: `ln /a/f /b/g` (a hard link), `ln -s /a/f /c/s` (a symbolic link), `rm /a/f` and `rm /b/g`. After creating F and after each step, give F's link count, whether F still exists, and where `/c/s` leads.

> [!SOLUTION] Show solution
>
> 1. Creating `/a/f` makes one entry, so the count is 1.
> 2. `ln /a/f /b/g` adds a second entry for the same file, so the count is 2.
> 3. `ln -s /a/f /c/s` creates a new small file holding the path `/a/f`. It points to a name and adds no entry for F, so the count stays 2, and `/c/s` leads to F.
> 4. `rm /a/f` removes one entry, so the count is 1. F is alive through `/b/g`, but `/c/s` is now dangling, because the name it stores no longer exists.
> 5. `rm /b/g` removes the last entry. The count is 0 and F is freed.
>
> The trap is step 4. F's data is still reachable through `/b/g`, yet `/c/s` is dead, because it stores the name `/a/f` and has no connection to the file.

<ProsesReplay input="verify/proses/shared-file.json" label="Replay the shared file and its two links in Proses" />

## General-graph directories {#general-graph}

If links to directories may be made anywhere, cycles become possible. Suppose `g/sub` contains a link called `up` that points back to `g`. A walk then visits g, sub, up, g, sub, up and so on without end. A **general-graph directory** allows this and must cope with two problems.

1. **A search can loop forever.** The remedies are to limit the number of directories one search may visit, or to skip links during a traversal.
2. **Reference counts in a cycle never reach zero.** A cycle keeps its own counts above zero even when no path from the root reaches it any more, and its space becomes **garbage**.

Garbage can be reclaimed by **garbage collection** in two passes. The **mark** pass starts at the root and marks everything reachable. The **sweep** pass frees everything that was not marked.

**Problem.** Figure 3 shows a directory graph: root points to A and B, A points to x1 and C, C points to x2 and back to A, and B points to x3. The entry from root to A is deleted. What does reference counting free, and what does garbage collection free?

![A directory graph: root points to A and B, A points to x1 and C, C points to x2 and back to A, and B points to x3. The entry from root to A has been deleted and is drawn dashed in red. A and C still point to each other, so each has a count of 1 and reference counting frees nothing. A mark pass from root reaches only B and x3, drawn filled; the sweep frees A, C, x1 and x2, drawn grey.](figures/cycle-and-garbage.svg)

*Figure 3. After the entry root→A is deleted, A and C keep each other's counts at 1 although nothing can reach them.*

> [!SOLUTION] Show solution
>
> 1. After the deletion, C still points to A, so A's count is 1. A points to C, so C's count is 1. No count is 0, and reference counting frees nothing, although no path from root reaches A or C.
> 2. The mark pass starts at root and marks it. From root it marks B, and from B it marks x3. Nothing else is reachable.
> 3. The sweep frees everything unmarked: A, C, x1 and x2.
>
> Both passes visit the whole disk, which is very slow, so real systems prevent cycles instead of collecting them.

### How Linux keeps directories acyclic {#linux-cycles}

Linux combines the textbook remedies.

- **No hard links to directories.** The `link` system call refuses a directory with the error EPERM. The only extra names a directory has are its own `.` and the `..` of its children, which the file system makes itself, so directories with their hard links form a tree.
- **A limit on symbolic links.** Symbolic links can still form cycles, but one lookup follows at most 40 of them. After that the system call returns −1 with `errno` set to ELOOP, "Too many levels of symbolic links". The kernel does not look for a cycle; it counts, so a straight chain of 41 links fails just as a loop does.
- **Traversals skip links.** The `find` command does not follow symbolic links unless asked. With `find -L` it follows them and remembers the directories on its current path; when one appears a second time, it reports "File system loop detected" and does not descend.

The program below tries each limit: a hard link to a directory, two symbolic links that point at each other, and a chain `l1 → l0`, `l2 → l1`, up to `l41 → l40`, where l0 is an ordinary file.

<details><summary>Full program</summary>

```c title="loops.c"
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

static void try_open(const char *label, const char *path)
{
    int fd = open(path, O_RDONLY);
    printf("%s: %s\n", label, fd >= 0 ? "ok" : strerror(errno));
    if (fd >= 0) close(fd);
}

int main(void)
{
    char a[16], b[16];
    mkdir("g", 0755);
    printf("link g g2 (hard link to a directory): %s\n",
           link("g", "g2") == 0 ? "ok" : strerror(errno));
    rmdir("g");

    if (symlink("loop_b", "loop_a") != 0 ||      /* loop_a -> loop_b -> loop_a */
        symlink("loop_a", "loop_b") != 0) return 1;
    try_open("open loop_a", "loop_a");

    close(open("l0", O_WRONLY | O_CREAT, 0644)); /* l0 is a file */
    for (int i = 1; i <= 41; i++) {              /* l1 -> l0, ..., l41 -> l40 */
        snprintf(a, sizeof a, "l%d", i - 1);
        snprintf(b, sizeof b, "l%d", i);
        if (symlink(a, b) != 0) return 1;
    }
    try_open("open l40 (40 links)", "l40");
    try_open("open l41 (41 links)", "l41");

    for (int i = 0; i <= 41; i++) { snprintf(a, sizeof a, "l%d", i); unlink(a); }
    unlink("loop_a"); unlink("loop_b");
    return 0;
}
```

</details>

```text output-of="loops"
link g g2 (hard link to a directory): Operation not permitted
open loop_a: Too many levels of symbolic links
open l40 (40 links): ok
open l41 (41 links): Too many levels of symbolic links
```

<Quiz id="q2" />

## Hard links and symbolic links in Unix {#hard-and-symbolic-links}

Figure 4 shows both kinds of link in one directory. A **hard link** is one more directory entry with the same inode number. After `ln a b`, the names a and b are equal, neither is the original, and the link count says how many names the inode has. An inode number means something only inside one file system, so `link` across file systems fails with EXDEV.

A **symbolic link** has an inode of its own, of type `l`, and its content is a path. `ln -s a s` creates an inode whose content is the one-byte path `a`. When a process opens s, the kernel reads the path `a` and looks that name up again, on every open. A relative path stored in a link is resolved from the directory that contains the link.

![A directory holds three entries: a with inode 7, b with inode 7, and s with inode 8. Inode 7 is a regular file with link count 2, size 6 and mode rw-r--r--, and its data block holds hello followed by a newline. Inode 8 has type l (a symbolic link), link count 1 and size 1, and its content is the one-character path a. A dashed arrow from inode 8 back to the entry a shows that opening s looks up the name a again on every open.](figures/hard-and-symbolic-links.svg)

*Figure 4. A hard link shares the inode; a symbolic link has its own inode that stores a path.*

| Property | Hard link | Symbolic link |
|:--|:--|:--|
| Own inode | no, shares the target's | yes, of type `l` |
| Crosses file systems | no | yes |
| May name a directory | no | yes |
| Target name removed | data stays reachable | link dangles |
| Counted in link count | yes | no |

> [!REALRUN] On a real machine
>
> After `echo hello > a`, `ln a b` and `ln -s a s`, the command `ls -li` lists the inode number first, then the type and permission letters, the link count, owner, group, size, time and name:
>
> ```text
> 173394 -rw-r--r-- 2 mdev mdev 6 Dec 13 16:56 a
> 173394 -rw-r--r-- 2 mdev mdev 6 Dec 13 16:56 b
> 173395 lrwxrwxrwx 1 mdev mdev 1 Dec 13 16:56 s -> a
> ```
>
> a and b share inode 173394 with count 2. s has its own inode, type `l`, count 1 and size 1 byte, the byte being the path `a`. A symbolic link's own permission bits are ignored; the target's bits decide.

### When a file with several names is deleted {#deleting-shared-files}

The textbook gives three ways to delete a file that has several names.

1. Search for every link and remove them all. That means searching the whole disk, which is far too slow.
2. Leave the links in place and let the next use of one report an error. Symbolic links work this way.
3. Keep a count of the links in the file's inode. Each removal lowers the count, and the file goes when the count reaches 0. Hard links work this way.

Unix frees the inode and the data blocks when the link count is 0 **and** no process still has the file open. Removing a file therefore removes only one name, and the system call is named `unlink` for that reason.

**Problem.** In an empty directory, six commands run in order: `echo hello > a`, `ln a b`, `ln -s a s`, `ln b c`, `rm a`, `mv c a`. After each command, give the names of the inode holding `hello`, its link count, and what `cat s` prints.

The program below makes the same six changes with the system calls `open`, `link`, `symlink`, `unlink` and `rename`, and prints the table after each one. Its helper `show` finds which of a, b and c name the hello inode and prints that inode's link count; `cat_s` opens s, which follows the link, and prints what it reads, or a dash while s does not exist.

```c id="links-main"
int main(void)
{
    struct stat st;
    unlink("a"); unlink("b"); unlink("c"); unlink("s");
    int fd = open("a", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0 || write(fd, "hello\n", 6) != 6) return 1;
    close(fd);
    stat("a", &st);
    hello = st.st_ino;
    printf("%-15s %-7s %-6s %s\n", "step", "names", "count", "cat s");
    show("echo hello > a");
    if (link("a", "b") == 0)    show("ln a b");
    if (symlink("a", "s") == 0) show("ln -s a s");
    if (link("b", "c") == 0)    show("ln b c");
    if (unlink("a") == 0)       show("rm a");
    if (rename("c", "a") == 0)  show("mv c a");
    lstat("s", &st);    /* lstat looks at the link itself */
    printf("s: own inode %s, link count %lu, size %lld bytes\n",
           st.st_ino != hello ? "yes" : "no",
           (unsigned long)st.st_nlink, (long long)st.st_size);
    unlink("a"); unlink("b"); unlink("s");
    return 0;
}
```

<details><summary>Full program</summary>

```c title="links.c"
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

static ino_t hello;   /* inode number of the file that holds "hello" */

static void cat_s(void)   /* what "cat s" would print */
{
    char buf[16] = "";
    struct stat st;
    if (lstat("s", &st) != 0) { printf("-\n"); return; }
    int fd = open("s", O_RDONLY);          /* follows the link */
    if (fd < 0) { printf("%s\n", strerror(errno)); return; }
    if (read(fd, buf, sizeof buf - 1) < 0) return;
    close(fd);
    buf[strcspn(buf, "\n")] = '\0';
    printf("%s\n", buf);
}

static void show(const char *step)
{
    const char *name[] = {"a", "b", "c"};
    char names[8] = "";
    unsigned long count = 0;
    struct stat st;
    for (int i = 0; i < 3; i++)
        if (lstat(name[i], &st) == 0 && st.st_ino == hello) {
            strcat(names, name[i]);
            strcat(names, " ");
            count = (unsigned long)st.st_nlink;
        }
    printf("%-15s %-7s %-6lu ", step, names, count);
    fflush(stdout);
    cat_s();
}

int main(void)
{
    struct stat st;
    unlink("a"); unlink("b"); unlink("c"); unlink("s");
    int fd = open("a", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0 || write(fd, "hello\n", 6) != 6) return 1;
    close(fd);
    stat("a", &st);
    hello = st.st_ino;
    printf("%-15s %-7s %-6s %s\n", "step", "names", "count", "cat s");
    show("echo hello > a");
    if (link("a", "b") == 0)    show("ln a b");
    if (symlink("a", "s") == 0) show("ln -s a s");
    if (link("b", "c") == 0)    show("ln b c");
    if (unlink("a") == 0)       show("rm a");
    if (rename("c", "a") == 0)  show("mv c a");
    lstat("s", &st);    /* lstat looks at the link itself */
    printf("s: own inode %s, link count %lu, size %lld bytes\n",
           st.st_ino != hello ? "yes" : "no",
           (unsigned long)st.st_nlink, (long long)st.st_size);
    unlink("a"); unlink("b"); unlink("s");
    return 0;
}
```

</details>

```text output-of="links"
step            names   count  cat s
echo hello > a  a       1      -
ln a b          a b     2      -
ln -s a s       a b     2      hello
ln b c          a b c   3      hello
rm a            b c     2      No such file or directory
mv c a          a b     2      hello
s: own inode yes, link count 1, size 1 bytes
```

Three rows are traps. `ln -s a s` leaves the count alone, because s is a separate inode. `rm a` frees nothing, since b and c still name the file, yet `cat s` fails, because s holds the vanished name `a`. `mv c a` changes only a name, so the count stays 2, and `cat s` works again: s finds whatever file is called `a` now.

<ProsesReplay input="verify/proses/six-commands.json" label="Replay the six commands in Proses" />

> [!DEEPER] Going deeper: link and unlink in a small kernel
>
> xv6 has hard links but no symbolic links. [sys_link](xv6:kernel/sysfile.c#sys_link) looks up the old path, refuses a directory, raises the inode's link count, and then adds a new entry for the same inode number to the directory of the new path with [dirlink](xv6:kernel/fs.c#dirlink). It also refuses a new name on a different device, as the table above says, and it lowers the count again if the new entry cannot be added. [sys_unlink](xv6:kernel/sysfile.c#sys_unlink) clears the entry and lowers the count, and [iput](xv6:kernel/fs.c#iput) frees the inode and its blocks only when no name is left and the last in-memory reference to the inode is gone, which is the rule of this section.

<Quiz id="q3" />

### Deleted but still open {#open-but-unlinked}

The second condition, that no process has the file open, matters in practice. The program below opens a file, removes its only name, and keeps reading through the open file descriptor. On Linux, `/proc/self/fd` holds one symbolic link per open descriptor of the process.

```c title="held.c"
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
int main(void)
{
    struct stat st;
    char buf[32] = "", fdpath[32], target[256] = "";
    int fd = open("log.txt", O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd < 0 || write(fd, "still here\n", 11) != 11) return 1;
    fstat(fd, &st);
    printf("before unlink: link count %lu\n", (unsigned long)st.st_nlink);
    unlink("log.txt");                    /* remove the only name */
    fstat(fd, &st);
    printf("after unlink:  link count %lu, name exists: %s\n",
           (unsigned long)st.st_nlink, access("log.txt", F_OK) == 0 ? "yes" : "no");
    if (pread(fd, buf, sizeof buf - 1, 0) > 0) printf("read through fd: %s", buf);
    snprintf(fdpath, sizeof fdpath, "/proc/self/fd/%d", fd);
    if (readlink(fdpath, target, sizeof target - 1) > 0)
        printf("fd %d -> %s\n", fd, strrchr(target, '/') + 1);
    close(fd);                            /* only now is the inode freed */
    return 0;
}
```

```text output-of="held.c"
before unlink: link count 1
after unlink:  link count 0, name exists: no
read through fd: still here
fd 3 -> log.txt (deleted)
```

The link count is 0 and the name is gone, yet the data can still be read, because the [open-file table](/files-and-access-methods#unix-tables) still refers to the inode. The kernel frees the inode and its blocks at `close`. This is why deleting a large log file that a server is still writing frees no disk space until the server closes it or restarts; `lsof +L1` lists such open files whose link count is below 1.

### Link counts of directories {#directory-link-counts}

A directory has several names of its own: its entry in the parent, its own `.`, and the `..` inside each of its subdirectories. Files inside it add nothing, because files have no `..`.

**Problem.** After `mkdir top`, three subdirectories x, y and z are made inside top, and then ten files. What are the link counts of top and x? What changes after `mkdir top/x/deep`?

> [!SOLUTION] Show solution
>
> 1. The names of top are its entry in the parent, its own `.`, and the `..` inside x, y and z, so its count is $2 + 3 = 5$.
> 2. x has no subdirectory, so its count is 2: its entry in top and its own `.`.
> 3. The ten files change nothing, because files have no `..` entry.
> 4. After `mkdir top/x/deep`, the `..` of deep names x, so x has count 3, and top stays at 5.
>
> The rule is that a directory's link count is 2 plus its number of subdirectories.

<details><summary>Full program</summary>

```c title="dircount.c"
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

static unsigned long nlink(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 ? (unsigned long)st.st_nlink : 0;
}

int main(void)
{
    char name[16];
    mkdir("top", 0755);
    printf("empty top:             top %lu\n", nlink("top"));
    mkdir("top/x", 0755); mkdir("top/y", 0755); mkdir("top/z", 0755);
    for (int i = 0; i < 10; i++) {               /* ten ordinary files */
        snprintf(name, sizeof name, "top/f%d", i);
        close(open(name, O_WRONLY | O_CREAT, 0644));
    }
    printf("x, y, z and 10 files:  top %lu, x %lu\n", nlink("top"), nlink("top/x"));
    mkdir("top/x/deep", 0755);
    printf("after mkdir top/x/deep: top %lu, x %lu\n", nlink("top"), nlink("top/x"));

    for (int i = 0; i < 10; i++) { snprintf(name, sizeof name, "top/f%d", i); unlink(name); }
    rmdir("top/x/deep"); rmdir("top/x"); rmdir("top/y"); rmdir("top/z"); rmdir("top");
    return 0;
}
```

It prints:

```text output-of="dircount"
empty top:             top 2
x, y, z and 10 files:  top 5, x 2
after mkdir top/x/deep: top 5, x 3
```

</details>

> [!REALRUN] On a real machine
>
> `stat -c "%i %h %n"` prints the inode number, the link count and the name. In a directory top with subdirectories x, y and z:
>
> ```text
> 173396 5 top
> 173396 5 top/.
> 173396 5 top/x/..
> 173397 2 top/x
> ```
>
> The three names top, top/. and top/x/.. lead to the same inode, which has five names in all. Some file systems do not keep this count for directories; Btrfs, for example, reports 1 for every directory.

<Quiz id="q4" />

> [!PROSES] Practice in Proses
> - [Hard links and the link count](proses:topic/fs-hard-links) runs commands that create, link and unlink names, and shows the count and the inode after each, including `rename` as a link followed by an unlink.
> - [Symbolic links against hard links](proses:topic/fs-symlinks) has a preset in which the target goes and one in which two links point at each other, so you can watch ELOOP appear.
> - [Which names still reach it?](proses:exercise/fa-x-sym-which) asks which of several hard and symbolic names still read the old contents after a file is replaced.
> - [Across the mount](proses:exercise/fa-x-exdev) asks which of `link`, `rename`, `symlink` and `cp` fail with EXDEV.

## Protection: who may do what {#protection}

**Reliability** protects a file from physical damage through copies and backups, covered in [the chapter on recovery](/free-space-performance-and-recovery#backup). **Protection** guards it against improper access: who may read, change or delete it.

On a single-user laptop a locked room may be enough. With many users, the OS must check every request: who is asking, for which file, and for which operation. No sharing is safe and of little use, and full openness is useful and dangerous. The middle course is **controlled access**, where each file states who may do what.

The textbook counts seven types of access that can be controlled:

- **read**, **write** and **execute** the file;
- **append**, which writes only at the end of the file;
- **delete** the file;
- **list** its name and attributes;
- **attribute change**, such as changing its owner or permissions.

Rename, copy and edit are not separate rights, because they are built from these. Copying means reading the file and writing a new one, so anyone who may read a file may also copy it. Checks are therefore needed only on the low-level operations.

## Access-control lists {#access-control-lists}

The most direct scheme attaches an **access-control list** (ACL) to each file, naming each user together with the operations that user may perform. For `report.txt` the list could say that alice may read and write, bob may only read, and carol may read and execute. If bob asks to write, the list grants him only read, so the request is denied. If dave asks for anything, he is not in the list, so he is denied too.

An ACL is the most general scheme, because access depends on each user's identity. But the list may need an entry for every user, including users unknown when the file was created, and a directory entry holding it no longer has a fixed size.

An older idea attached a password to each file. Users then had to remember many passwords, and a password gave either full access or none. The [access-matrix chapter](/protection-and-the-access-matrix#storing) compares ACLs with capability lists, the other way to store the same rights.

## Unix permission bits {#permission-bits}

Unix condenses the ACL into three classes of user: the file's **owner**, the file's **group**, and **other**, meaning everyone else (the textbook calls this class "universe"). Each class gets three bits, read, write and execute, giving nine bits of fixed size that fit in the inode. The owner or root changes them with `chmod`. Linux combines both schemes: the nine bits are used normally, and a full ACL is added when a file needs it, shown by a `+` after the bits in `ls -l`.

A line of `ls -l` such as `-rw-r--r-- 2 mdev mdev 6 Dec 13 16:56 a` starts with one type character, `-` for an ordinary file, `d` for a directory and `l` for a symbolic link. Nine characters follow, three each for owner, group and other, where a letter means the right is granted and `-` means it is not. Then come the link count, the owner, the group, the size in bytes, the time of the last modification (mtime) and the name. The option `-i` adds the inode number in front, and `-d` lists a directory itself instead of its contents.

The nine bits are usually written as three octal digits, one per class, because each octal digit holds exactly three bits: r counts 4, w counts 2 and x counts 1. For `-rw-r-----`, the owner has $4 + 2 = 6$, the group has 4 and other has 0, so the mode is 640 (Figure 5). For `drwxr-x--x`, the owner has $4 + 2 + 1 = 7$, the group $4 + 1 = 5$ and other 1, so the mode is 751.

![Top: the mode field -rw-r----- split into the type character (a dash for an ordinary file) and three groups of three letters: owner rw- is 4 + 2 = 6, group r-- is 4, other --- is 0, so the mode is 640. Bottom: a flowchart. The check asks whether the user is the file's owner; if yes only the owner bits are used. Otherwise it asks whether the user is in the file's group; if yes only the group bits are used. Otherwise the other bits are used. Only the first class that matches is checked.](figures/mode-bits-and-class.svg)

*Figure 5. Reading a mode as octal digits, and the rule that picks one class.*

### The first matching class decides {#first-matching-class}

For each request the OS picks exactly one class. If the process's user is the owner, only the owner bits are checked. Otherwise, if the user belongs to the file's group, only the group bits are checked. Otherwise the other bits are checked. Once a class matches, the remaining bits are not consulted, so if the owner bits refuse, the answer is no even when the group or other bits would allow it. The function below is this rule in C, from a small model program that answers the worked examples of this chapter.

```c id="access-core"
enum { R = 4, W = 2, X = 1 };

struct user { const char *name; const char *groups[3]; };

static int in_group(const struct user *u, const char *g)
{
    for (int i = 0; i < 3 && u->groups[i]; i++)
        if (strcmp(u->groups[i], g) == 0) return 1;
    return 0;
}

/* The classic Unix check: pick ONE class, then test only its 3 bits. */
static int allowed(const struct user *u, const char *owner, const char *group,
                   unsigned mode, unsigned want)
{
    unsigned bits;
    if (strcmp(u->name, owner) == 0) bits = (mode >> 6) & 7;   /* owner */
    else if (in_group(u, group))     bits = (mode >> 3) & 7;   /* group */
    else                             bits = mode & 7;          /* other */
    return (bits & want) == want;
}
```

The superuser, root, skips the read and write checks altogether. To execute a file, root still needs at least one of its x bits to be set.

**Problem.** `report.txt` has owner alice, group dev and mode 046. Alice and bob are in dev, carol is not. Who may read the file, and who may write it?

> [!SOLUTION] Show solution
>
> 1. Alice is the owner, so the owner class applies and its digit is 0. She may neither read nor write.
> 2. Bob is not the owner but is in dev, so the group class applies. Its digit is 4, read only, so he may read and may not write.
> 3. Carol is neither the owner nor in dev, so the other class applies. Its digit is 6, read and write, so she may do both.
>
> The trap is that alice, the owner and a member of dev, gets nothing, while carol, a stranger, gets the most. The owner class matches first and the other bits are never looked at. Alice may still run `chmod` to change the mode, because the owner may always change the permissions, but until she does, her requests are refused.

<ProsesReplay input="verify/proses/owner-shut-out.json" label="Replay the owner who is shut out in Proses" />

<details><summary>Full program</summary>

```c title="access.c"
#include <stdio.h>
#include <string.h>

enum { R = 4, W = 2, X = 1 };

struct user { const char *name; const char *groups[3]; };

static int in_group(const struct user *u, const char *g)
{
    for (int i = 0; i < 3 && u->groups[i]; i++)
        if (strcmp(u->groups[i], g) == 0) return 1;
    return 0;
}

/* The classic Unix check: pick ONE class, then test only its 3 bits. */
static int allowed(const struct user *u, const char *owner, const char *group,
                   unsigned mode, unsigned want)
{
    unsigned bits;
    if (strcmp(u->name, owner) == 0) bits = (mode >> 6) & 7;   /* owner */
    else if (in_group(u, group))     bits = (mode >> 3) & 7;   /* group */
    else                             bits = mode & 7;          /* other */
    return (bits & want) == want;
}

/* A POSIX ACL in the order the kernel checks it. */
struct acl { unsigned user_obj, group_obj, other, mask;
             const char *named_user; unsigned named_user_perm;
             const char *named_group; unsigned named_group_perm; };

static int acl_allowed(const struct user *u, const char *owner, const char *group,
                       const struct acl *a, unsigned want)
{
    if (strcmp(u->name, owner) == 0) return (a->user_obj & want) == want;
    if (a->named_user && strcmp(u->name, a->named_user) == 0)
        return (a->named_user_perm & a->mask & want) == want;
    int matched = 0;                       /* every matching group entry */
    if (in_group(u, group)) {
        matched = 1;
        if ((a->group_obj & a->mask & want) == want) return 1;
    }
    if (a->named_group && in_group(u, a->named_group)) {
        matched = 1;
        if ((a->named_group_perm & a->mask & want) == want) return 1;
    }
    if (matched) return 0;
    return (a->other & want) == want;
}

static const char *yn(int b) { return b ? "yes" : "no"; }

int main(void)
{
    const struct user alice = {"alice", {"dev"}}, bob = {"bob", {"dev"}},
                      carol = {"carol", {"qa"}}, dave = {"dave", {"sales"}};
    const struct user *who[] = {&alice, &bob, &carol, &dave};

    printf("report.txt: owner alice, group dev, mode 046\n");
    for (int i = 0; i < 3; i++)
        printf("  %-5s read %-3s write %s\n", who[i]->name,
               yn(allowed(who[i], "alice", "dev", 046, R)),
               yn(allowed(who[i], "alice", "dev", 046, W)));

    printf("umask  file  dir\n");
    unsigned masks[] = {022, 027, 033, 077};
    for (int i = 0; i < 4; i++)
        printf("  %03o   %03o   %03o\n", masks[i], 0666 & ~masks[i], 0777 & ~masks[i]);

    struct acl design = {6, 4, 0, 4, "bob", 6, "qa", 6};
    printf("design.txt: owner alice, group dev, ACL with mask r--\n");
    for (int i = 0; i < 4; i++)
        printf("  %-5s read %-3s write %s\n", who[i]->name,
               yn(acl_allowed(who[i], "alice", "dev", &design, R)),
               yn(acl_allowed(who[i], "alice", "dev", &design, W)));
    return 0;
}
```

It prints the answers to this problem, the umask table and the ACL problem later in the chapter:

```text output-of="access"
report.txt: owner alice, group dev, mode 046
  alice read no  write no
  bob   read yes write no
  carol read yes write yes
umask  file  dir
  022   644   755
  027   640   750
  033   644   744
  077   600   700
design.txt: owner alice, group dev, ACL with mask r--
  alice read yes write yes
  bob   read yes write no
  carol read yes write no
  dave  read no  write no
```

</details>

<Quiz id="q5" />

### Permissions on directories {#directory-permissions}

For a directory, a list of names with inode numbers, the three bits mean:

- **r** lets a process read the list of names, as `ls` does, and nothing more.
- **x** lets a process **search** the directory, that is, go from a name to its inode. Opening, reading, `cd` and `stat` all need it.
- **w** lets a process change the list: create, remove or rename names. It works only together with x.

To open `/a/b/c.txt`, a process needs x on `/`, on a and on b, and then the right permission on c.txt itself. If one x is missing anywhere on the way, everything below it is closed. With r and no x, the names are visible but their inodes are not. With x and no r, a file can be reached only by someone who already knows its name.

**Problem.** Bob is in the other class everywhere. The directory `/proj` gives other only x, `/proj/doc` gives other only r, and `/proj/doc/a.txt` is readable and writable by everyone. Which of `ls /proj`, `ls /proj/doc`, `cat /proj/doc/a.txt` and `rm /proj/doc/a.txt` succeed for bob?

> [!SOLUTION] Show solution
>
> 1. `ls /proj` needs r on proj, and other has only x there, so it is refused.
> 2. `ls /proj/doc` needs x on proj to reach doc and r on doc to read its names. Both are present, so the names are listed.
> 3. `cat /proj/doc/a.txt` needs x on doc to go from the name a.txt to its inode, and doc gives other no x, so it is refused.
> 4. `rm /proj/doc/a.txt` needs w and x on doc, and other has neither, so it is refused.
>
> The trap is that a.txt is open to everyone and bob still cannot read it. He can see its name but cannot get past doc, so the whole path matters along with the file's own bits.

Removing a file changes the directory and leaves the file untouched, so `rm` needs w and x on the directory, whatever the file's own bits. The program below tests these rules as the owner of every file, so the owner bits always apply.

<details><summary>Full program</summary>

```c title="dirperm.c"
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>

static const char *res(int ok) { return ok ? "ok" : strerror(errno); }

static void make(const char *path, const char *text, mode_t mode)
{
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd >= 0) { if (write(fd, text, strlen(text)) < 0) perror("write"); close(fd); }
    chmod(path, mode);
}

static void list(const char *dir)        /* like ls: needs r on dir */
{
    DIR *d = opendir(dir);
    printf("  list %s:", dir);
    if (!d) { printf(" %s\n", strerror(errno)); return; }
    struct dirent *e;
    while ((e = readdir(d)))
        if (e->d_name[0] != '.') printf(" %s", e->d_name);
    printf("\n");
    closedir(d);
}

static void cat(const char *path)        /* needs x on every directory */
{
    char buf[32] = "";
    int fd = open(path, O_RDONLY);
    if (fd < 0) { printf("  cat %s: %s\n", path, strerror(errno)); return; }
    if (read(fd, buf, sizeof buf - 1) < 0) buf[0] = '\0';
    buf[strcspn(buf, "\n")] = '\0';
    printf("  cat %s: %s\n", path, buf);
    close(fd);
}

int main(void)
{
    struct stat st;
    make("mine.txt", "top secret\n", 0077);   /* ----rwxrwx */
    printf("mine.txt ----rwxrwx, read by its owner: %s\n",
           res(open("mine.txt", O_RDONLY) >= 0));
    unlink("mine.txt");

    mkdir("box", 0755);
    make("box/f.txt", "hello\n", 0644);

    chmod("box", 0444);                  /* r only */
    printf("box r--r--r--\n");
    list("box");
    printf("  stat box/f.txt: %s\n", res(stat("box/f.txt", &st) == 0));
    cat("box/f.txt");

    chmod("box", 0111);                  /* x only */
    printf("box --x--x--x\n");
    list("box");
    cat("box/f.txt");
    chmod("box", 0755);

    make("ro.txt", "read only\n", 0444);  /* the cwd is writable */
    printf("rm ro.txt (file r--r--r--, directory writable): %s\n", res(unlink("ro.txt") == 0));

    mkdir("lk", 0755);
    make("lk/f", "x\n", 0777);
    chmod("lk", 0555);                   /* no w on the directory */
    printf("rm lk/f (file rwxrwxrwx, directory r-xr-xr-x): %s\n", res(unlink("lk/f") == 0));
    int fd = open("lk/f", O_WRONLY | O_TRUNC);
    printf("write lk/f: %s\n", res(fd >= 0 && write(fd, "changed\n", 8) == 8));
    if (fd >= 0) close(fd);

    chmod("lk", 0755); unlink("lk/f"); rmdir("lk");
    unlink("box/f.txt"); rmdir("box");
    return 0;
}
```

</details>

```text output-of="dirperm"
mine.txt ----rwxrwx, read by its owner: Permission denied
box r--r--r--
  list box: f.txt
  stat box/f.txt: Permission denied
  cat box/f.txt: Permission denied
box --x--x--x
  list box: Permission denied
  cat box/f.txt: hello
rm ro.txt (file r--r--r--, directory writable): ok
rm lk/f (file rwxrwxrwx, directory r-xr-xr-x): Permission denied
write lk/f: ok
```

Two results deserve attention. The owner of a 077 file is refused although group and other have every right, and lk/f, writable by everyone, cannot be removed from a directory without w.

<Quiz id="q6" />

> [!PROSES] Practice in Proses
> - [Permission bits: who may do what](proses:topic/fs-permissions) lets you set the file mode, the directory mode and the process's user and group, then shows which class is picked and which check fails.
> - [Shut out by its own bits](proses:exercise/fa-x-owner-bits) asks what happens when the owner opens a file whose owner bits are empty.
> - [Who may open it?](proses:exercise/fa-x-perm-table) fills a table of who may read and write a file inside a directory with search permission for only some users.
> - [Read but not search](proses:exercise/fa-x-dir-bits) asks what a user can do in a directory that grants r but not x.

## Default permissions: the umask {#umask}

When a program creates a file, it asks for a mode, usually 666 (rw for everyone) for a file and 777 for a directory. Every process has a **umask**, a set of bits to switch off, which a child inherits from its parent. The mode the file actually gets is

$$
\text{mode} = \text{requested} \mathbin{\&} {\sim}\,\text{umask},
$$

where $\sim$ flips every bit and $\&$ keeps a bit only when both sides have it. With the common umask 022, the bits are as follows:

$$
\begin{aligned}
666 &= 110\;110\;110\\
022 &= 000\;010\;010\\
{\sim}022 &= 111\;101\;101\\
666 \mathbin{\&} {\sim}022 &= 110\;100\;100
\end{aligned}
$$

The result $110\;100\;100$ is 644. A 1 in the umask switches that bit off, here the group's and others' write, and every other requested bit is kept as it is.

**Problem.** The umask is 027. What modes do a new file and a new directory get? What about umask 033?

> [!SOLUTION] Show solution
>
> 1. For the file, $666 = 110\;110\;110$ and ${\sim}027 = 111\;101\;000$. Their AND is $110\;100\;000$, which is 640.
> 2. For the directory, $777 \mathbin{\&} {\sim}027 = 111\;101\;000$, which is 750.
> 3. With umask 033 a common mistake is to subtract, $666 - 033 = 633$. That is wrong: 633 is `rw--wx-wx`, which hands group and other write and execute bits that nobody asked for.
> 4. Each digit is handled bit by bit. For the group and other digits, $6 \mathbin{\&} {\sim}3$ is $110 \mathbin{\&} 100 = 100$, which is 4, so the file gets 644 and the directory gets 744.
>
> A umask only removes bits and never adds any.

The program below sets three umasks, creates a file asking for 666 and a directory asking for 777 under each, and prints the modes they receive. Its last two lines show two special bits, explained in the next section.

<details><summary>Full program</summary>

```c title="modes.c"
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

static void ls_mode(unsigned m, char type, char *s)   /* 07777 -> "drwxr-xr-x" */
{
    const char *rwx = "rwxrwxrwx";
    s[0] = type;
    for (int i = 0; i < 9; i++) s[i + 1] = (m & (0400 >> i)) ? rwx[i] : '-';
    if (m & 04000) s[3] = (m & 0100) ? 's' : 'S';     /* setuid on owner x */
    if (m & 02000) s[6] = (m & 0010) ? 's' : 'S';     /* setgid on group x */
    if (m & 01000) s[9] = (m & 0001) ? 't' : 'T';     /* sticky on other x */
    s[10] = '\0';
}

static void show(const char *path)
{
    struct stat st;
    char s[11];
    if (stat(path, &st) != 0) { perror(path); return; }
    unsigned m = st.st_mode & 07777;
    ls_mode(m, S_ISDIR(st.st_mode) ? 'd' : '-', s);
    printf("%-16s %04o  %s\n", path, m, s);
}

int main(void)
{
    unsigned masks[] = {022, 027, 033};
    for (int i = 0; i < 3; i++) {
        umask(masks[i]);
        close(open("new.txt", O_WRONLY | O_CREAT, 0666));  /* asks for 666 */
        mkdir("newdir", 0777);                              /* asks for 777 */
        printf("umask %03o\n", masks[i]);
        show("new.txt");
        show("newdir");
        unlink("new.txt");
        rmdir("newdir");
    }
    printf("special bits\n");
    show("/tmp");
    show("/usr/bin/passwd");
    return 0;
}
```

</details>

```text output-of="modes"
umask 022
new.txt          0644  -rw-r--r--
newdir           0755  drwxr-xr-x
umask 027
new.txt          0640  -rw-r-----
newdir           0750  drwxr-x---
umask 033
new.txt          0644  -rw-r--r--
newdir           0744  drwxr--r--
special bits
/tmp             1777  drwxrwxrwt
/usr/bin/passwd  4755  -rwsr-xr-x
```

The umask applies when a file is created; a later `chmod` with an octal mode, such as `chmod 640`, sets exactly those bits (only a symbolic mode without u, g, o or a, such as `chmod +w`, still skips the bits set in the umask).

<Quiz id="q7" />

## setuid, setgid and the sticky bit {#special-bits}

[Passwords](/authentication-and-security-defenses#storing-passwords) live in `/etc/shadow`, which only root may write, yet every user may change their password with `passwd`. The **setuid** bit makes this possible. Every process carries a **real user ID** (uid), the user who started it, and an **effective user ID**, which permission checks use; root's uid is 0. When a program file with the setuid bit set is executed, the new process's effective uid becomes the file's owner. `/usr/bin/passwd` is owned by root and has setuid set, which `ls -l` shows as `s` in place of the owner's x, so it runs with root's rights while the real uid still says who ran it.

The **setgid** bit does the same for the group. On a directory it has a different meaning: files created inside the directory take the directory's group instead of the creator's, which suits a shared project directory.

`/tmp` must be writable by everyone so that anyone can create files there, but w on a directory lets a user remove any name in it. The **sticky bit** fixes this: in a directory with the sticky bit, a name can be removed or renamed only by the file's owner, the directory's owner or root. `ls -l` shows it as `t` in place of the other class's x.

The three special bits form a fourth octal digit in front of the other three: 4 is setuid, 2 is setgid and 1 is sticky. The last two lines of the output above show `/tmp` with mode 1777 and `passwd` with mode 4755.

In a shared directory with mode 1777, a user who owns neither a file nor the directory gets "Operation not permitted" from `rm`; after `chmod -t` the mode is 0777, w and x on the directory are enough again, and the same `rm` succeeds.

<Quiz id="q8" />

> [!WARNING] setuid programs are dangerous
>
> A setuid-root program runs with full rights for any user who starts it, so one bug in it, such as a buffer overflow, hands those rights to an attacker. The security chapters show [how such bugs are exploited](/the-security-problem-and-program-threats#buffer-overflow).

## POSIX ACLs on Linux {#posix-acls}

When three classes are not enough, a Linux file can carry a POSIX ACL, set with `setfacl` and read with `getfacl`. Each entry has a type, an optional name (empty for the owner or owning group) and three permission letters. Take `design.txt`, owned by alice with group dev:

| Entry | Meaning | Rights |
|:--|:--|:--|
| `user::` | the owner, alice | `rw-` |
| `user:bob:` | the named user bob | `rw-` |
| `group::` | the owning group, dev | `r--` |
| `group:qa:` | the named group qa | `rw-` |
| `mask::` | upper limit for named users and all groups | `r--` |
| `other::` | everyone else | `---` |

The **mask** is an upper limit. It is ANDed with the entries for named users, for the owning group and for named groups, and never with the owner's or other's entry. When an ACL has a mask, the group bits shown by `ls -l` are the mask.

The first category that matches decides: the owner, then a named-user entry, then every group entry matching one of the user's groups (any of them, after the mask, may grant the access), and finally other. A named user therefore wins over the user's group membership.

**Problem.** Bob is in dev, carol is in qa and dave is in sales. Who may read `design.txt` and who may write it?

> [!SOLUTION] Show solution
>
> 1. Alice is the owner. Her entry is `rw-`, and the mask does not apply to the owner, so she may read and write.
> 2. Bob has a named entry `rw-`. The mask is `r--`, and `rw-` AND `r--` is `r--`, so he may only read.
> 3. Carol matches the group entry for qa, `rw-`, which the mask also cuts to `r--`, so she may only read.
> 4. Dave has no named entry and is in no listed group, so the other entry applies and he gets nothing.
>
> The trap is bob: his line says `rw-`, but the mask trims it to read. He is also in dev, but his named entry matched first, so the group entry was never consulted. Only alice may write.

`getfacl` prints the result of the mask next to any entry it trims, as `#effective:r--`. Clearing the mask with `setfacl -m m::- design.txt` would leave bob's line reading `rw-` while his effective rights became none. More link, umask and ACL problems are in [file systems practice](/file-systems-practice#links-permissions).

## A last exercise: a shared project directory {#last-exercise}

Ravi and Mona are both members of the group proj. They want a directory `/srv/proj` where both may create files, every new file belongs to the group proj and can be edited by both, neither can delete the other's files, and users outside proj have no access at all. Which owner, group, mode and umask achieve this?

> [!SOLUTION] Show solution
>
> 1. Let root (or an administrator account that is neither Ravi nor Mona) own the directory. The owner of a sticky directory may remove any name in it, so if Ravi owned it he could still delete Mona's files.
> 2. Give the directory the group proj, so that the group class applies to both users.
> 3. The group needs rwx on the directory to list it, search it and create names in it, and other needs nothing, so the base mode is 770.
> 4. Setgid on the directory makes new files take the group proj whichever of them creates the file. That adds 2000.
> 5. The sticky bit stops each of them from removing the other's files, since a name can then be removed only by its owner, the directory's owner or root. That adds 1000.
> 6. The directory's mode is therefore $2000 + 1000 + 770 = 3770$, shown by `ls -l` as `drwxrws--T` (a capital T, because other has no x).
> 7. With umask 007, a new file asking for 666 gets 660, so the group can edit it and other gets nothing. A new subdirectory asking for 777 gets 2770 (`drwxrws---`): Linux passes setgid on to subdirectories but not the sticky bit, so inside a subdirectory either member can remove the other's files. The deletion guarantee therefore covers only names directly in `/srv/proj`, unless root creates each shared subdirectory and gives it mode 3770 too.
>
> As root: `chown root:proj /srv/proj` and `chmod 3770 /srv/proj`.

The next chapter, [File-system structure, allocation methods and the Unix inode](/file-system-implementation-and-allocation), opens up the inode that every name in this chapter points to and shows how its [block pointers](/file-system-implementation-and-allocation#unix-inode) find a file's data on disk.
