---
title: "The File System V: Directories, Path Lookup, link and unlink"
slug: "xv6-directories-and-paths"
date: "2026-12-22"
updated: "2026-12-22"
description: "How xv6 turns names into inodes: directory entries, dirlookup() and dirlink(), skipelem() and the path walk in namex() with its one-lock-at-a-time rule, create(), and the link and unlink system calls with their link counts, read line by line."
tags: [xv6, risc-v, file-system, directories, path-lookup, hard-links, unlink, kernel]
series: "xv6"
series_order: 27
teaches: [xv6-dirent, xv6-dirlookup-dirlink, xv6-skipelem, xv6-namex-locking, xv6-create, xv6-sys-link-unlink, xv6-isdirempty]
mentions: [directory-operations, hard-vs-soft-links, acyclic-graph-dirs]
prerequisites: [xv6-inodes, directories-links-and-file-protection]
merged_from: []
---

The inode layer of [the previous chapter](/xv6-inodes) knows a file only by its i-number. People and programs use names such as `/a/b/c`. This chapter reads the code in `kernel/fs.c` and `kernel/sysfile.c` that connects the two: the format of a directory, the functions that search it and add to it, the walk that turns a path into an inode one component at a time, and the system calls that create a name, give a file a second name and remove a name.

The ideas come from [the chapter on directories and links](/directories-links-and-file-protection): a directory is a table that maps names to files, `.` and `..` make the tree navigable, and a [hard link](/directories-links-and-file-protection#hard-and-symbolic-links) is a second name for the same inode. xv6 implements exactly this in a few hundred lines of C.

**Prerequisites:** [inodes](/xv6-inodes) for [`iget()`, `ilock()`](/xv6-inodes#iget-ilock), [`iput()`](/xv6-inodes#iput), [`readi()`, `writei()`](/xv6-inodes#readi-writei) and [the difference between `ref` and `nlink`](/xv6-inodes#ref-nlink), and [the log](/xv6-logging#begin-op) for `begin_op()` and `end_op()`.

## A directory is a file of entries {#dirent}

A directory in xv6 is an inode whose type is `T_DIR`. Its contents are an array of fixed-size records, read and written with the same `readi()` and `writei()` as the bytes of an ordinary file. Each record is a `struct dirent`:

```c id="dirent-up"
// Directory is a file containing a sequence of dirent structures.
#define DIRSIZ 14

// The name field may have DIRSIZ characters and not end in a NUL
// character.
struct dirent {
  ushort inum;
  char name[DIRSIZ] __attribute__((nonstring));
};
```

From [kernel/fs.h](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.h#L53-L61).

An entry is a 2-byte i-number followed by 14 bytes of name, 16 bytes in all, so a 1024-byte block holds 64 entries. Three details of the format matter for everything below.

- **An i-number of 0 marks a free slot.** Inode 0 is never allocated, so 0 can mean "no file here". Removing a name writes zeros over its entry, and the slot can be used again.
- **A name has at most 14 bytes, and a 14-byte name has no terminating NUL.** Shorter names are padded with NUL bytes. Names are therefore compared with [`namecmp()`](xv6:kernel/fs.c#namecmp), which is `strncmp(s, t, DIRSIZ)` and stops after 14 bytes.
- **Every directory starts with `.` and `..`.** The entry `.` names the directory itself and `..` names its parent. The tool that builds the disk image, [`mkfs`](/xv6-disk-layout-and-buffer-cache#mkfs), makes the root directory, inode 1, with both entries pointing at inode 1, so `/..` is `/`.

Figure 1 shows a small directory `/a` with inode 25 and four slots, the third of which is free.

![A directory drawn as a column of four 16-byte slots at byte offsets 0, 16, 32 and 48, so its size is 64. Slot 0 holds inum 25 and the name dot, the directory itself. Slot 16 holds inum 1 and the name dot dot, the root. Slot 32 is all zeros: inum 0 means the slot is free. Slot 48 holds inum 27 and the name notes. A magnified entry underneath shows the layout: 2 bytes of inum, then 14 bytes of name, with the name notes followed by nine NUL bytes.](figures/dir-entries.svg)

*Figure 1. The directory /a as an array of 16-byte entries. A slot with inum 0 is free and can be reused.*

Since a directory is an ordinary inode underneath, everything from the inode layer applies to it: its blocks are found with `bmap()`, its size grows when `writei()` writes past the end, and every change to it goes through the log.

<Quiz id="q1" />

## Looking up a name: dirlookup() {#dirlookup}

`dirlookup()` searches one directory for one name:

```c id="dirlookup-up"
struct inode *
dirlookup(struct inode *dp, char *name, uint *poff)
{
  uint off, inum;
  struct dirent de;

  if (dp->type != T_DIR)
    panic("dirlookup not DIR");

  for (off = 0; off < dp->size; off += sizeof(de)) {
    if (readi(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
      panic("dirlookup read");
    if (de.inum == 0)
      continue;
    if (namecmp(name, de.name) == 0) {
      // entry matches path element
      if (poff)
        *poff = off;
      inum = de.inum;
      return iget(dp->dev, inum);
    }
  }

  return 0;
}
```

Full function: [`dirlookup()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L591-L615).

The caller must hold the lock of `dp`, because the loop reads `dp->size` and the directory's contents. The loop reads one entry at a time with `readi()`; the 0 in its second argument says that the destination `&de` is a kernel address. Free slots are skipped. On a match, the function stores the entry's byte offset in `*poff` if the caller asked for it (unlink needs the offset to erase the entry) and returns `iget(dp->dev, inum)`.

The returned inode carries a new reference and is not locked; its contents may not even have been read from disk yet. That is deliberate. For the name `.`, the inode found is `dp` itself, which the caller already holds locked, and if `dirlookup()` tried to lock it the process would wait for itself forever. Locking is left to the caller, which knows what else it holds.

The search is a linear scan, as in the [linear-list directory](/file-system-implementation-and-allocation#linear-list). Each `readi()` call copies 16 bytes out of a block in the buffer cache, so scanning a directory of one block takes 64 small copies of the same cached block and at most one disk read.

## Adding a name: dirlink() {#dirlink}

`dirlink()` writes a new entry into a directory:

```c id="dirlink-up"
int
dirlink(struct inode *dp, char *name, uint inum)
{
  // ...
  // Check that name is not present.
  if ((ip = dirlookup(dp, name, 0)) != 0) {
    iput(ip);
    return -1;
  }

  // Look for an empty dirent.
  for (off = 0; off < dp->size; off += sizeof(de)) {
    if (readi(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
      panic("dirlink read");
    if (de.inum == 0)
      break;
  }

  strncpy(de.name, name, DIRSIZ);
  de.inum = inum;
  if (writei(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
    return -1;

  return 0;
}
```

Full function: [`dirlink()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L619-L646).

It works in three steps.

1. If the name is already present, it drops the reference that `dirlookup()` returned and fails. A directory never holds the same name twice.
2. It looks for the first free slot. If there is none, the loop ends with `off` equal to `dp->size`, the offset just past the last entry.
3. It fills in the entry and writes it at `off`. `strncpy()` copies at most 14 bytes and pads a shorter name with NULs, which gives exactly the format of the previous section. If `off` was the end of the directory, `writei()` extends the file and raises `dp->size` by 16.

In Figure 1, `dirlink(dp, "x", 30)` reuses the free slot at offset 32, and the size stays 64. A second call, `dirlink(dp, "y", 31)`, finds no free slot and appends at offset 64, so the size becomes 80. A directory in xv6 does not shrink: removing a name zeroes its slot and leaves the size alone.

`dirlink()` changes only the directory. It does not touch the link count of the inode it names; every caller adjusts `nlink` itself, as the sections on [create](#create) and [link](#link) show. It returns -1 if `writei()` cannot write the whole entry, for example when the disk has no free block left. Like every function that writes, it must run inside a transaction, and the caller holds the lock of `dp`.

## Splitting a path: skipelem() {#skipelem}

A path such as `/a/b/c` is walked one component at a time, and `skipelem()` cuts off the next component:

```c id="skipelem-up"
static char *
skipelem(char *path, char *name)
{
  char *s;
  int len;

  while (*path == '/')
    path++;
  if (*path == 0)
    return 0;
  s = path;
  while (*path != '/' && *path != 0)
    path++;
  len = path - s;
  if (len >= DIRSIZ)
    memmove(name, s, DIRSIZ);
  else {
    memmove(name, s, len);
    name[len] = 0;
  }
  while (*path == '/')
    path++;
  return path;
}
```

Full function: [`skipelem()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L662-L685).

The first loop skips leading slashes. If nothing is left, there is no component and the function returns 0. Otherwise the second loop finds the end of the component, the component is copied into `name`, and the last loop skips the slashes after it. The return value points into the caller's string at the start of the next component, so the rest of the path is never copied. Because the slashes after the component have already been skipped, the caller can test `*path == '\0'` to learn whether the component just copied was the last one.

A component of 14 bytes or more is cut to its first 14 bytes, with no NUL. xv6 does not report a name that is too long. A file created as `abcdefghijklmnopq` is stored as `abcdefghijklmn`, and a later lookup of `abcdefghijklmnXYZ` finds it, because both names agree in the 14 bytes that are compared.

The comment above the function lists examples. The program below copies `skipelem()` unchanged into an ordinary C program and calls it on each of them and on two more paths:

<details><summary>Full program</summary>

```c title="skipelem.c"
#include <stdio.h>
#include <string.h>

#define DIRSIZ 14

// skipelem() from xv6's kernel/fs.c, unchanged.
static char *
skipelem(char *path, char *name)
{
  char *s;
  int len;

  while (*path == '/')
    path++;
  if (*path == 0)
    return 0;
  s = path;
  while (*path != '/' && *path != 0)
    path++;
  len = path - s;
  if (len >= DIRSIZ)
    memmove(name, s, DIRSIZ);
  else {
    memmove(name, s, len);
    name[len] = 0;
  }
  while (*path == '/')
    path++;
  return path;
}

int
main(void)
{
  char *paths[] = {"a/bb/c", "///a//bb", "a", "", "////",
                   "bb/c", "abcdefghijklmnopq/x"};
  char name[DIRSIZ];

  for (int i = 0; i < 7; i++) {
    char *rest = skipelem(paths[i], name);
    if (rest == 0)
      printf("\"%s\": 0\n", paths[i]);
    else
      printf("\"%s\": rest \"%s\", name \"%.*s\"\n", paths[i], rest,
             DIRSIZ, name);
  }
  return 0;
}
```

</details>

```text id="skipelem-out"
"a/bb/c": rest "bb/c", name "a"
"///a//bb": rest "bb", name "a"
"a": rest "", name "a"
"": 0
"////": 0
"bb/c": rest "c", name "bb"
"abcdefghijklmnopq/x": rest "x", name "abcdefghijklmn"
```

The program prints the name with `%.*s` and a limit of 14, since a 14-byte name has no NUL to stop at. Calling `skipelem()` again on the rest `"bb/c"` gives `"bb"`, and once more on `"c"` gives `"c"` with an empty rest, which marks `c` as the last component.

<Quiz id="q2" />

## Walking a path: namex() {#namex}

[`namex()`](xv6:kernel/fs.c#namex) turns a whole path into an inode. Here is the first part:

```c id="namex-a-up"
static struct inode *
namex(char *path, int nameiparent, char *name)
{
  struct inode *ip, *next;

  if (*path == '/')
    ip = iget(ROOTDEV, ROOTINO);
  else
    ip = idup(myproc()->cwd);

  while ((path = skipelem(path, name)) != 0) {
    ilock(ip);
    if (ip->type != T_DIR) {
      iunlockput(ip);
      return 0;
    }
    if (ip->nlink == 0) {
      iunlockput(ip);
      return 0;
    }
    if (nameiparent && *path == '\0') {
      // Stop one level early.
      iunlock(ip);
      return ip;
    }
```

Lines 691-715 of [kernel/fs.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L691-L715).

An absolute path starts at the root, inode 1 on the root device; a relative path starts at the process's current directory, `p->cwd`, to which every process holds a reference. Either way `namex()` takes a new reference and no lock. Then, for each component:

1. Lock the current directory, `ip`. `ilock()` also reads the inode from disk if this is its first use.
2. Fail if `ip` is not a directory: in `/a/b/c`, the components `a` and `b` must be directories.
3. Fail if `ip` has a link count of 0. Such a directory has been removed, and [the section on a removed current directory](#removed-cwd) shows how a walk can still reach one.
4. When the caller wants the parent and this is the last component, stop here: release the lock of `ip` and return it with its reference.

The rest of the loop does the lookup:

```c id="namex-b-up"
    if ((next = dirlookup(ip, name, 0)) == 0) {
      iunlockput(ip);
      return 0;
    }
    iunlockput(ip);
    ip = next;
  }
  if (nameiparent) {
    iput(ip);
    return 0;
  }
  return ip;
}
```

Lines 716-728 of [kernel/fs.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L716-L728); the whole function is [`namex()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/fs.c#L691-L728).

5. Look the component up in `ip`. If it is missing, drop both the lock and the reference of `ip` with `iunlockput()` and fail.
6. Drop the lock and the reference of `ip`, and continue with `next`, which holds the reference `dirlookup()` took.

When the components run out, `namex()` returns the last inode with one reference and no lock, and the caller locks it when it needs to. If the caller wanted a parent and the loop ended without stopping early, the path had no components at all (it was `/` or empty), and there is no parent to return.

Two short wrappers, [`namei()`](xv6:kernel/fs.c#namei) and [`nameiparent()`](xv6:kernel/fs.c#nameiparent), are what the rest of the kernel calls. `namei("/a/b/c")` returns the inode of `c`. `nameiparent("/a/b/c", name)` returns the inode of `b` and copies `"c"` into `name`, which is what a system call that adds or removes the name `c` needs. A comment above `namex()` says it must run inside a transaction: the `iput()` hidden in `iunlockput()` may drop the last reference to an inode that was removed meanwhile, and then it frees the inode on disk.

To watch the walk, the patch below makes `namex()` print a line for every directory it locks, but only in a process named `walk`, so that the shell's own lookups stay quiet.

```diff id="walk-diff"
--- a/kernel/fs.c
+++ b/kernel/fs.c
@@ -710,6 +710,9 @@
     }
     if (nameiparent && *path == '\0') {
       // Stop one level early.
+      if (strncmp(myproc()->name, "walk", 16) == 0)
+        printk("namex: lock %d, stop at \"%s\", unlock %d\n", ip->inum, name,
+               ip->inum);
       iunlock(ip);
       return ip;
     }
@@ -717,6 +720,9 @@
       iunlockput(ip);
       return 0;
     }
+    if (strncmp(myproc()->name, "walk", 16) == 0)
+      printk("namex: lock %d, \"%s\" is %d, unlock %d\n", ip->inum, name,
+             next->inum, ip->inum);
     iunlockput(ip);
     ip = next;
   }
```

The user program `walk` changes to `/a`, opens each path it is given and finally creates the directory `b/d`:

<details><summary>Full program</summary>

```c title="walk.c"
#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  printf("-- chdir /a\n");
  chdir("/a");
  for (int i = 1; i < argc; i++) {
    printf("-- open %s\n", argv[i]);
    close(open(argv[i], O_RDONLY));
  }
  printf("-- mkdir b/d\n");
  mkdir("b/d");
  exit(0);
}
```

</details>

The disk image holds `README` and 21 programs (the 20 standard ones and `walk`) in inodes 2 to 23, and `init` creates the console device as inode 24 at the first boot, so the next directory made gets inode 25. After `mkdir /a`, `mkdir /a/b` and `echo hi > /a/b/c` in the shell, the patched kernel on one hart prints:

```text id="walk-out"
$ walk /a/b/c b/./c b/../b/c
-- chdir /a
namex: lock 1, "a" is 25, unlock 1
-- open /a/b/c
namex: lock 1, "a" is 25, unlock 1
namex: lock 25, "b" is 26, unlock 25
namex: lock 26, "c" is 27, unlock 26
-- open b/./c
namex: lock 25, "b" is 26, unlock 25
namex: lock 26, "." is 26, unlock 26
namex: lock 26, "c" is 27, unlock 26
-- open b/../b/c
namex: lock 25, "b" is 26, unlock 25
namex: lock 26, ".." is 25, unlock 26
namex: lock 25, "b" is 26, unlock 25
namex: lock 26, "c" is 27, unlock 26
-- mkdir b/d
namex: lock 25, "b" is 26, unlock 25
namex: lock 26, stop at "d", unlock 26
```

The absolute path starts at inode 1; the relative ones start at `/a`, inode 25, the current directory after `chdir`. Every line locks one directory and releases that same lock, and no step holds two. The component `.` finds the directory it is searched in, `..` finds the parent, and both are plain entries to `dirlookup()`. The last walk is the one inside `mkdir`: `nameiparent()` stops in `b` with the name `d`. The site's [tour of path lookup](https://xv6.jyotiprakash.org/tours/34-path-lookup.html) follows the same loop step by step.

## One directory lock at a time {#namex-locks}

`namex()` releases the lock of the current directory before it locks the next one. The sleep-lock chapter met this rule from the side of the lock order, in [deadlock in the file system](/xv6-sleeplocks-and-lock-ordering#fs-deadlock); here it is read as part of the walk. Figure 2 draws the walk of `/a/b/c` over time. The references overlap, so the next inode cannot be freed in between, while the locks do not overlap at all.

![Four lanes, one per inode: root (1), a (25), b (26) and c (27), with time running to the right in three steps, one per component. In each step the lock bar of one directory is drawn: root locked while looking up a, then a locked while looking up b, then b locked while looking up c. Each lock bar ends before the next begins. Below each lock bar, a longer reference bar shows that the reference to the next inode is taken by dirlookup inside the locked step and the reference to the current one is dropped at the end of it, so the reference bars overlap by a little while the lock bars do not. At the end, c is held by one reference and no lock.](figures/namex-walk.svg)

*Figure 2. namex() on /a/b/c. Each directory is locked only while it is searched; the reference to the next inode is taken before the lock on the current one is dropped.*

Holding the parent while locking the child would look natural, the way one walks down a linked list hand over hand. It would also deadlock in two ways.

- **The component `.`.** `dirlookup(ip, ".")` returns `ip` itself. If `namex()` locked `next` before releasing `ip`, it would wait for a sleep-lock it already holds. xv6's [sleep-locks cannot be taken twice](/xv6-sleeplocks-and-lock-ordering#spin-vs-sleep) by the same process, so the process would sleep forever.
- **The component `..`.** Code that changes a directory, such as `create()` and `sys_unlink()` below, locks the parent first and then the child. A walk through `..` that held the child while locking the parent would take the same two locks in the opposite order. Figure 3 shows how two processes then wait for each other.

![Two processes and two directory locks, a (25) and its subdirectory b (26). Process A is walking the path b/.. relative to a and, in the hypothetical design, still holds the lock of b while it asks for the lock of a. Process B is running unlink of a/b and holds the lock of a, the parent, while it asks for the lock of b, the child. Arrows show each process holding one lock and waiting for the other, a cycle. A note says that xv6's namex releases b before locking a, which removes A's holding arrow and breaks the cycle.](figures/dotdot-deadlock.svg)

*Figure 3. The deadlock that would follow if a walk through .. kept the child locked. Locks taken by create() and sys_unlink() always go from parent to child.*

The rule also keeps lookups concurrent. A walk holds a directory's lock only while it scans that directory, so many processes can walk through `/` and `/a` at the same time, each holding a lock for a short moment, and a slow disk read inside one directory delays only the processes that need that directory. The general argument for taking locks in one global order is in [the deadlock prevention chapter](/deadlock-prevention#ordering-proof), and [the sleep-lock chapter](/xv6-sleeplocks-and-lock-ordering#lock-order) collects xv6's lock order.

What makes the gap between the two locks safe is the reference. `dirlookup()` takes the reference to `next` while `ip` is still locked. Between `iunlockput(ip)` and the next `ilock()`, another process may remove the name under which `next` was found, but it cannot free the inode, because `iput()` frees an inode only when the last reference goes away. The walk may therefore arrive at a directory that was removed while it was on its way. Such a directory has `nlink` 0, and step 3 refuses to search it.

<Quiz id="q3" />

## Creating a name: create() {#create}

Three system calls make new names: [`open()` with `O_CREATE`](/xv6-file-descriptors#sys-open) makes a file (`T_FILE`), `mkdir()` a directory (`T_DIR`) and `mknod()` a device (`T_DEVICE`). All three call [`create()`](xv6:kernel/sysfile.c#create) inside a transaction. It returns the new inode locked, ready for the caller to use, or 0 on failure. The first part finds and checks the parent:

```c id="create-a-up"
static struct inode *
create(char *path, short type, short major, short minor)
{
  struct inode *ip, *dp;
  char name[DIRSIZ];

  if ((dp = nameiparent(path, name)) == 0)
    return 0;

  ilock(dp);

  if (dp->nlink == 0) {
    iunlockput(dp);
    return 0;
  }

  // a new directory's ".." would push dp->nlink past its maximum
  if (type == T_DIR && dp->nlink >= NLINK_MAX) {
    iunlockput(dp);
    return 0;
  }
```

Lines 258-278 of [kernel/sysfile.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L258-L278).

`nameiparent()` returns the parent without its lock, so another process may remove the parent before `ilock(dp)` succeeds. The first check catches that: a file created in a removed directory could not be reached by any path. When the directory is freed, its entries go with its blocks, but the new inode keeps `nlink` 1 and is never freed, and a new subdirectory would even raise the removed parent's count from 0 to 1, so the parent could never be freed either. The second check concerns the link count, a `short` whose largest value is `NLINK_MAX`, 32767. A new subdirectory's `..` entry adds 1 to the parent's count, so a parent already at the maximum refuses new subdirectories.

Next, `create()` looks for the name:

```c id="create-b-up"
  if ((ip = dirlookup(dp, name, 0)) != 0) {
    iunlockput(dp);
    ilock(ip);
    if (type == T_FILE && (ip->type == T_FILE || ip->type == T_DEVICE))
      return ip;
    iunlockput(ip);
    return 0;
  }

  if ((ip = ialloc(dp->dev, type)) == 0) {
    iunlockput(dp);
    return 0;
  }

  ilock(ip);
  ip->major = major;
  ip->minor = minor;
  ip->nlink = 1;
  iupdate(ip);
```

Lines 280-298 of [kernel/sysfile.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L280-L298).

If the name already exists, `create()` releases the parent before it locks the existing inode. That inode might be the parent itself (for a path ending in `.`) or the parent's parent (for one ending in `..`), and locking either while holding `dp` would self-deadlock or invert the lock order. Then it decides. If the caller asked for a file and found a file or a device, `create()` returns it: this is how `open()` with `O_CREATE` opens a file that already exists. Every other combination fails, so `mkdir()` on an existing name returns -1, and so does `open()` with `O_CREATE` on an existing directory.

For a new name, [`ialloc()`](xv6:kernel/fs.c#ialloc) ([the inode chapter](/xv6-inodes#ialloc)) finds a free inode on disk and returns it referenced but not locked. `create()` locks it while still holding `dp`: parent first, then child, the order every directory operation follows. The new inode starts with `nlink` 1, for the entry about to be added to the parent. The last part writes the entries:

```c id="create-c-up"
  if (type == T_DIR) { // Create . and .. entries.
    // No ip->nlink++ for ".": avoid cyclic ref count.
    if (dirlink(ip, ".", ip->inum) < 0 || dirlink(ip, "..", dp->inum) < 0)
      goto fail;
  }

  if (dirlink(dp, name, ip->inum) < 0)
    goto fail;

  if (type == T_DIR) {
    // now that success is guaranteed:
    dp->nlink++; // for ".."
    iupdate(dp);
  }

  iunlockput(dp);

  return ip;
```

Lines 300-317 of [kernel/sysfile.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L300-L317).

A new directory gets its two entries, `.` at offset 0 and `..` at offset 16, and only then is the name added to the parent. The parent's count goes up for the child's `..` entry once nothing can fail any more.

A directory's own `.` entry is not counted. If it were, a directory would always hold a link to itself, and its count could never reach 0. So in xv6 a directory's `nlink` is 1 for its name in the parent plus 1 for each subdirectory's `..`. A new directory has `nlink` 1, where ext4 on Linux reports 2 because it counts `.` as well ([link counts of directories](/directories-links-and-file-protection#directory-link-counts) explains the Unix convention).

If a `dirlink()` fails, the code at [`fail:`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L319-L325) sets the new inode's `nlink` back to 0 and calls `iunlockput()`, whose `iput()` sees the last reference and a count of 0 and frees the inode again. Everything happens inside one transaction, so a crash at any point leaves either the complete new name or no trace of it.

![The steps of mkdir /a/b, top to bottom, with the locks held after each step. nameiparent returns a (25) and the name b, holding no lock. create locks a. ialloc returns the free inode 26, and create locks it while still holding a: first a, then 26. It sets the nlink of 26 to 1, adds the entries dot (26) and dot dot (25) to 26, adds the entry b (26) to a, and raises the nlink of a from 1 to 2 for the new dot dot. Then iunlockput releases a, and 26 is returned still locked. A last line says: parent before child; a ends with nlink 2 and 26 with 1.](figures/create-order.svg)

*Figure 4. mkdir /a/b. The parent is locked before the child, and the parent's count rises by 1 for the child's .. entry.*

The site's [tour of creating and naming files](https://xv6.jyotiprakash.org/tours/35-creating-and-naming-files.html) follows `create()` from `sys_open()` and `sys_mkdir()`.

<Quiz id="q4" />

## A second name: sys_link() {#link}

`link(old, new)` gives the inode named `old` a second name `new`. Both names are equally real: neither is the original, and the file survives as long as one of them remains. After copying both paths in with `argstr()`, `sys_link()` raises the count of the target:

```c id="link-a-up"
  begin_op();
  if ((ip = namei(old)) == 0) {
    end_op();
    return -1;
  }

  ilock(ip);
  if (ip->type == T_DIR) {
    iunlockput(ip);
    end_op();
    return -1;
  }

  if (ip->nlink >= NLINK_MAX) {
    iunlockput(ip);
    end_op();
    return -1;
  }

  ip->nlink++;
  iupdate(ip);
  iunlock(ip);
```

Lines 132-153 of [kernel/sysfile.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L132-L153).

The target must exist and must not be a directory. A directory with two names would have two parents but only one `..` entry, and links to directories can make cycles, in which a directory becomes its own ancestor. A program that walks the tree could then go round forever, and counting links cannot free a cycle that has been cut off from the root, because every member keeps a count above 0. The [acyclic-graph directories](/directories-links-and-file-protection#acyclic-graph) section discusses why systems forbid this, and the lab at the end of this chapter shows what goes wrong in xv6 when the test is removed.

The check against `NLINK_MAX` stops the count at 32767. Without it, repeated links would push the `short` past its largest value, it would wrap to a negative number, and the next `unlink()` of the file would hit the kernel's `panic("unlink: nlink < 1")`.

Then the count goes up and the lock is released, while the reference is kept. The new name is added next:

```c id="link-b-up"
  if ((dp = nameiparent(new, name)) == 0)
    goto bad;
  ilock(dp);
  // dp may have been unlinked while we resolved it; linking into an
  // orphaned directory leaks ip (itrunc discards the record without
  // dropping ip->nlink).  create() has the same guard.
  if (dp->nlink == 0) {
    iunlockput(dp);
    goto bad;
  }
  if (dp->dev != ip->dev || dirlink(dp, name, ip->inum) < 0) {
    iunlockput(dp);
    goto bad;
  }
  iunlockput(dp);
  iput(ip);

  end_op();

  return 0;
```

Lines 155-174 of [kernel/sysfile.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L155-L174).

The new parent must still exist, as in `create()`. The comment says what goes wrong otherwise: the name added to a removed directory is thrown away when the directory's blocks are freed, and nothing lowers the target's count for it, so the count stays one too high and the file can never be freed. The parent must also be on the same device as the target, because an i-number means something only on its own disk, and `dirlink()` refuses a name that already exists. If anything fails, the code at [`bad:`](xv6:kernel/sysfile.c#L176) locks the target again and takes its count back down.

The order, count first and entry second, keeps the count at least as large as the number of entries that name the inode at every moment when another process can look. In the other order there would be a moment with two names and a count of 1. Two other processes could remove both names in that moment: the first would take the count from 1 to 0, and the second would find it below 1 and stop the kernel with `unlink: nlink < 1`. Counting first also puts the test against `NLINK_MAX` and the increment under one lock, so two concurrent links cannot both pass the test at the last free value. A count that is briefly one too high is harmless, and the reference `sys_link()` holds throughout keeps the inode allocated in any case. `sys_link()` never holds the locks of the target and the new parent at the same time, so it adds nothing to the lock order, and the whole call is one transaction, so after a crash either both the count and the entry are on disk or neither is.

<Quiz id="q5" />

<Quiz id="q6" />

## Removing a name: sys_unlink() {#unlink}

`unlink(path)` removes one name. The file itself is freed only when its count reaches 0 and no process holds it open. The first part of [`sys_unlink()`](xv6:kernel/sysfile.c#sys_unlink) finds the entry and checks it:

```c id="unlink-a-up"
  begin_op();
  if ((dp = nameiparent(path, name)) == 0) {
    end_op();
    return -1;
  }

  ilock(dp);

  // Cannot unlink "." or "..".
  if (namecmp(name, ".") == 0 || namecmp(name, "..") == 0)
    goto bad;

  if ((ip = dirlookup(dp, name, &off)) == 0)
    goto bad;
  ilock(ip);

  if (ip->nlink < 1)
    panic("unlink: nlink < 1");
  if (ip->type == T_DIR && !isdirempty(ip)) {
    iunlockput(ip);
    goto bad;
  }
```

Lines 212-233 of [kernel/sysfile.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L212-L233).

The names `.` and `..` are refused. Removing them would break the directory, and the code could not even try: `ip` would be `dp` itself, or the parent of `dp`, and `ilock(ip)` would then self-deadlock or lock a parent after its child. For any other name, `dirlookup()` also returns the entry's offset, and the child is locked after the parent. A directory may be removed only when it is empty, which `isdirempty()` decides:

```c id="isdirempty-up"
static int
isdirempty(struct inode *dp)
{
  int off;
  struct dirent de;

  for (off = 2 * sizeof(de); off < dp->size; off += sizeof(de)) {
    if (readi(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
      panic("isdirempty: readi");
    if (de.inum != 0)
      return 0;
  }
  return 1;
}
```

Full function: [`isdirempty()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L186-L199).

The scan starts at offset 32, skipping the first two entries, because `create()` always writes `.` and `..` at offsets 0 and 16. Any other entry with a non-zero i-number makes the directory non-empty. Free slots left by earlier removals do not count, so a directory that once held files is empty again once they are all gone, although its size never went down.

The second part erases the entry and lowers the counts:

```c id="unlink-b-up"
  memset(&de, 0, sizeof(de));
  if (writei(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
    panic("unlink: writei");
  if (ip->type == T_DIR) {
    dp->nlink--;
    iupdate(dp);
  }
  iunlockput(dp);

  ip->nlink--;
  iupdate(ip);
  iunlockput(ip);

  end_op();

  return 0;

bad:
  iunlockput(dp);
  end_op();
  return -1;
}
```

Lines 235-256 of [kernel/sysfile.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/kernel/sysfile.c#L235-L256).

The entry is overwritten with 16 zero bytes, which frees the slot. If the removed inode is a directory, its `..` entry no longer counts toward the parent, so the parent's count drops by 1. Then the inode's own count drops by 1, and `iunlockput()` releases the reference that `dirlookup()` took. If that was the last reference and the count is now 0, `iput()` [truncates and frees the inode](/xv6-inodes#iput) inside the same transaction. If some process still has the file open, or has a directory as its current directory, the inode lives on with `nlink` 0 until the last reference is dropped, as in [the inode chapter](/xv6-inodes#ref-nlink). If the system crashes first, [crash recovery](/xv6-crash-recovery#orphans) frees such orphans at the next boot.

The program below checks the rules for directories. Its helper `nlink()` reads a link count with `stat()` and returns -1 for a path that does not exist.

<details><summary>Full program</summary>

```c title="nlinks.c"
#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"

int
nlink(char *path)
{
  struct stat st;
  return stat(path, &st) < 0 ? -1 : st.nlink;
}

int
main(void)
{
  printf("/: %d\n", nlink("/"));
  mkdir("/d");
  close(open("/d/f", O_CREATE | O_WRONLY));
  printf("/: %d, /d: %d\n", nlink("/"), nlink("/d"));
  printf("ln /d /e: %d\n", link("/d", "/e"));
  printf("rm /d/.: %d\n", unlink("/d/."));
  printf("rm /d: %d\n", unlink("/d"));
  unlink("/d/f");
  printf("rm /d: %d\n", unlink("/d"));
  printf("/: %d, /d: %d\n", nlink("/"), nlink("/d"));
  exit(0);
}
```

</details>

Run on a freshly made file system, it prints:

```text id="nlinks-out"
$ nlinks
/: 1
/: 2, /d: 1
ln /d /e: -1
rm /d/.: -1
rm /d: -1
rm /d: 0
/: 1, /d: -1
```

The root starts with a count of 1, since the image has no subdirectories. Making `/d` raises it to 2, and `/d` itself starts at 1. A link to a directory, the removal of `.`, and the removal of a non-empty directory all fail. Once `/d/f` is gone, `/d` can be removed, and the root's count returns to 1.

<Quiz id="q7" />

### A current directory that was removed {#removed-cwd}

A process's current directory is held by a reference, and a reference does not stop `unlink()` from removing the name, so a directory can be removed while a process is still inside it. The inode then has `nlink` 0 and lives on until the process leaves. The shell session below makes `/x`, enters it, and removes it:

```text id="orphan-out"
$ mkdir /x
$ cd /x
$ /rm /x
$ ls
exec ls failed
$ /ls .
ls: cannot open .
$ /mkdir y
mkdir: y failed to create
$ cd /
$ /ls x
ls: cannot open x
```

xv6's shell has no search path: `ls` means the file `ls` in the current directory, so the plain `ls` fails here as it would in any directory other than `/`, and the other commands are written `/rm`, `/ls` and `/mkdir`. Those show the removed directory. Every relative path now starts in it, and step 3 of `namex()` stops the walk there: `ls` cannot open `.`, and `mkdir` cannot find a parent for `y`. When `cd /` drops the shell's last reference, `iput()` frees the directory's inode, and `/x` is gone for good.

Without the check, the walk would search the removed directory as if nothing had happened. Its blocks still hold `.` and `..`, and `..` may name a parent that has itself been removed and freed meanwhile. Following it, `ilock()` would read an inode whose type is 0 and stop the kernel with `panic("ilock: no type")`, and `create()` would make new files inside the removed directory, where no path could reach them.

<Quiz id="q8" />

> [!DEEPER] Going deeper
> **Symbolic links and rename.** xv6 has neither. A symbolic link is an inode of its own type whose contents are a path. `namex()` would read it when it meets one in the middle of a walk, splice its contents in front of the rest of the path and continue, with a limit on the number of links followed so that a loop of links ends with an error. `rename()` is harder than it looks: moving a directory must refuse to move it into its own subtree, which needs a check up the `..` chain, and it locks two parents, so it needs an order for those as well. Linux serialises cross-directory renames with one lock per file system for this reason. The site has a lab for each, linked from its concept pages on [hard and symbolic links](xv6:concept/hard-vs-soft-links) and on [directory operations](xv6:concept/directory-operations).
>
> **Faster lookups.** Linux does not scan directories on every lookup. It keeps a cache of directory entries (the dcache) that maps a parent and a name to an inode, so most walks never reach a file system's own lookup code. ext4 stores large directories as a hashed tree (htree), so finding a name in a directory of a million entries reads a few blocks instead of all of them.
>
> **The guards on removed directories and link counts.** The `nlink == 0` tests in `namex()`, `create()` and `sys_link()`, and `NLINK_MAX`, are recent additions to xv6. Earlier versions of xv6-riscv, such as commit 5474d4b, have none of them: their `namex()` walks into a removed directory, and their link counts can wrap around.

## Lab: a directory with two names {#lab}

This lab checks the link rules on your own checkout, then removes one of them and watches the file system break.

**Read.** [`sys_link()`](xv6:kernel/sysfile.c#sys_link), [`sys_unlink()`](xv6:kernel/sysfile.c#sys_unlink) and `isdirempty()` as above. Before you run anything, predict the link count of every inode in Figure 5.

**Run.** Put `nlinks.c` from the previous section in `user/`, add `$U/_nlinks\` to `UPROGS` in the Makefile, run `make clean` and `make qemu`, and type `nlinks` and then these commands:

```text id="shell-out"
$ mkdir a
$ echo x > a/b
$ ln a/b c
$ rm a/b
$ cat c
x
$ ls a
.              1 25 48
..             1 1 1024
```

**Observe.** `ls` prints the name, the type (1 is `T_DIR`), the i-number and the size. Directory `a` got inode 25 again because `/d` from `nlinks` was freed and `ialloc()` takes the lowest free inode. `a` has only `.` and `..` left, but its size is still 48 bytes: three slots, one of them free. The root's size, 1024, is one whole block, because [the image builder](/xv6-disk-layout-and-buffer-cache#mkfs) rounds the root directory up to a block. The file keeps its data under its second name, as Figure 5 shows.

![A table with one row per command of the shell commands mkdir a; echo x > a/b; ln a/b c; rm a/b, and columns for the link counts of the root, of the directory a (inode 25) and of the file inode 26, and for the names of inode 26. After mkdir a the root has 2 and a has 1. After echo x > a/b inode 26 has 1, with the name a/b. After ln a/b c it has 2, with the names a/b and c. After rm a/b it has 1 again, with the name c. A note says that the slot of b in a is zeroed and a keeps its size of 48.](figures/link-counts.svg)

*Figure 5. Link counts during the shell commands. After a/b is removed, the file keeps its inode and its data under the name c.*

**Change.** Delete the test that refuses links to directories from `sys_link()`:

```diff id="lab-diff"
--- a/kernel/sysfile.c
+++ b/kernel/sysfile.c
@@ -136,12 +136,6 @@
   }
 
   ilock(ip);
-  if (ip->type == T_DIR) {
-    iunlockput(ip);
-    end_op();
-    return -1;
-  }
-
   if (ip->nlink >= NLINK_MAX) {
     iunlockput(ip);
     end_op();
```

**Check.** Run `make clean` so that the next boot starts from a fresh disk image, then `make qemu`, and give a new directory a second name:

```text id="lab-out"
$ mkdir d
$ ln d e
$ rm d
$ rm e
$ ls
exec ls failed
$ /ls /
exec /ls failed
```

Every command after the second `rm` fails, absolute paths included. Figure 6 follows the counts. `mkdir d` raised the root's count by 1 for the `..` of `d`. Each `rm` of a directory lowers its parent's count by 1, and `d` was removed twice, once under each name, so the root fell from 2 to 0. The root still exists and still holds every program, but `namex()` now refuses to search it, exactly as it refuses a removed directory.

![A table for the lab kernel, which lets link() name a directory. After mkdir d the root has 2 and d has 1. After ln d e the root has 2 and d has 2. After rm d the root has 1 and d has 1. After rm e the root has 0 and d is freed. A note says that each rm of a directory lowers its parent by 1 although the root gained only 1 for d, and that with a count of 0 the root is refused by every path lookup.](figures/two-names.svg)

*Figure 6. A directory with two names on the lab kernel. The parent's count assumes that each directory has exactly one name.*

To finish, undo the change and think about a second failure that the same test prevents. With directory links allowed, `mkdir d`, `mkdir d/s` and `ln d d/s/up` make `d` its own ancestor. How many different paths now name `s`, and which directory does `..` name inside `d/s/up`?

The next chapter, [files and file descriptors](/xv6-file-descriptors), builds on `namei()` and `create()`: `open()` turns the inode a path names into a numbered descriptor with an offset, and `read()` and `write()` go through it.
