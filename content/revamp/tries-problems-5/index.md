---
title: "Tries, Round 2, 5: In-Memory File System"
slug: "tries-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "Design a small in-memory file system with mkdir, write, read and ls by turning the folder tree into a trie whose edges are whole names."
tags: [data-structures, algorithms, interview-problems, tries, c]
series: "Data Structures and Algorithms"
series_order: 280
teaches: [lc588-design-in-memory-file-system]
mentions: [trie, trie-insert-search, end-of-word-flag, prefix-search-autocomplete]
prerequisites: [tries, tries-problems-4]
merged_from: []
---

A [trie](/tries#shape) stores keys piece by piece. Each node keeps a table of its children, one entry for every possible next piece, and a flag that marks where a stored key ends. Searching or inserting a key means walking from the root and consuming one piece per step, so the cost depends on the length of the key and not on how many keys are stored. In [the previous chapter](/tries-problems-4) the pieces were letters of words in a grid, and earlier we treated the slash of a folder path as one more letter.

This chapter lets the piece be a whole name such as `home` or `notes`. That choice gives the shape of every file system: a tree whose edges are names. The single problem is a design problem, a small file system that lives in memory and supports `mkdir`, `write`, `read` and `ls`.

## A folder tree in memory: mkdir, write, read and ls {#lc588}

Practise it on LeetCode: 588. Design In-Memory File System.

Build a tiny file system that lives in memory. A path looks like `/home/riya/notes`: a slash followed by names separated by slashes, and `/` alone is the root. Names are lowercase letters. There are four operations.

- `mkdir(path)` creates the directory at `path` and every missing directory on the way.
- `write(path, text)` appends `text` to the file at `path`. If the file is new it is created, together with the directories on the way.
- `read(path)` returns the whole content of a file.
- `ls(path)` returns the names inside a directory in alphabetical order. If `path` is a file, it returns just that file's name.

We run this sequence. After `mkdir /home/riya`, listing the root gives `home`. After writing `milk` to `/home/riya/notes`, listing `/home/riya` gives `notes`. Then `mkdir /home/arun` makes `ls /home` give `arun riya`, so `arun` has to appear before `riya` although it was created later. Appending ` eggs` to the same file makes `read` return `milk eggs`, and `ls` on the file itself gives `notes`. Finally a new file `/home/riya/bills` makes `ls /home/riya` give `bills notes`.

The finished tree has the root, one directory `home` below it with the children `arun` and `riya`, and two files, `bills` and `notes`, inside `riya`.

### Brute force {#lc588-brute}

The direct approach keeps no tree at all. It stores a flat list with one entry for every path ever created: `/home`, `/home/riya`, `/home/riya/notes` and so on, each with a flag for file or directory and the file content. `mkdir` and `write` add the path and every missing prefix, and for each prefix they scan the list to see whether it is already there. `read` scans for the path. `ls` scans the whole list for entries of the form `path/name` that contain no further slash, and then sorts the names it found.

The key function is `flat_ls`, which shows the waste. It looks at every entry in the list, and then it sorts the answer from scratch.

If the list holds N paths of length P characters, every operation costs about N times P character comparisons, because each of the N entries may be compared with a path of P characters. With ten thousand operations that is on the order of a hundred million comparisons or more. The common prefixes such as `/home/` are stored and compared again and again, and the children of a directory are collected and sorted for every single `ls`. The brute force below prints the same six lines as the final program.

<details><summary>Brute force program</summary>

```c title="mem_fs_brute.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXENT 256    /* paths at most */
#define MAXPATH 64
#define MAXTEXT 256
#define MAXOUT 64

/* Brute force: a flat list of every path, no tree.
   Every operation scans the whole list. */
struct entry {
    char path[MAXPATH];     /* "/a/b", root is "" */
    int is_file;
    char content[MAXTEXT];
};

struct flatfs {
    struct entry e[MAXENT];
    int n;
};

static int find_b(const struct flatfs *fs,
                  const char *p)
{
    int i;

    for (i = 0; i < fs->n; i++)
        if (strcmp(fs->e[i].path, p) == 0)
            return i;
    return -1;
}

/* path without a trailing slash; "/" becomes "" */
static void norm_b(const char *path, char *out)
{
    size_t len = strlen(path);

    strcpy(out, path);
    if (len > 0 && out[len - 1] == '/')
        out[len - 1] = '\0';
}

/* add p and every parent prefix that is missing */
static int add_b(struct flatfs *fs, const char *p,
                 int is_file)
{
    char pre[MAXPATH];
    int i, k;

    strcpy(pre, p);
    for (i = 1; pre[i] != '\0'; i++)
        if (pre[i] == '/') {
            pre[i] = '\0';
            if (find_b(fs, pre) < 0) {
                k = fs->n++;
                strcpy(fs->e[k].path, pre);
                fs->e[k].is_file = 0;
                fs->e[k].content[0] = '\0';
            }
            pre[i] = '/';
        }
    k = find_b(fs, p);
    if (k < 0) {
        k = fs->n++;
        strcpy(fs->e[k].path, p);
        fs->e[k].is_file = is_file;
        fs->e[k].content[0] = '\0';
    }
    return k;
}

void flat_mkdir(struct flatfs *fs, const char *path)
{
    char p[MAXPATH];

    norm_b(path, p);
    if (p[0] != '\0')
        add_b(fs, p, 0);
}

void flat_write(struct flatfs *fs, const char *path,
                const char *text)
{
    char p[MAXPATH];
    int k;

    norm_b(path, p);
    k = add_b(fs, p, 1);
    strcat(fs->e[k].content, text);
}

const char *flat_read(struct flatfs *fs,
                      const char *path)
{
    char p[MAXPATH];
    int k;

    norm_b(path, p);
    k = find_b(fs, p);
    return k < 0 ? "" : fs->e[k].content;
}

static int cmp_str(const void *x, const void *y)
{
    return strcmp(*(const char *const *)x,
                  *(const char *const *)y);
}

/* the direct children of path: every entry whose
   path is path/name with no further slash; sorted */
int flat_ls(struct flatfs *fs, const char *path,
            const char *out[])
{
    char p[MAXPATH];
    size_t len;
    int i, k, n = 0;

    norm_b(path, p);
    len = strlen(p);
    k = find_b(fs, p);
    if (p[0] != '\0' && k < 0)
        return 0;
    if (k >= 0 && fs->e[k].is_file) {
        out[0] = strrchr(fs->e[k].path, '/') + 1;
        return 1;
    }
    for (i = 0; i < fs->n; i++) {
        const char *q = fs->e[i].path;
        if (strncmp(q, p, len) == 0 && q[len] == '/'
            && strchr(q + len + 1, '/') == NULL)
            out[n++] = q + len + 1;
    }
    qsort(out, (size_t)n, sizeof out[0], cmp_str);
    return n;
}

static void show_ls_b(struct flatfs *fs,
                      const char *path)
{
    const char *names[MAXOUT];
    int n = flat_ls(fs, path, names), i;

    printf("ls %s:", path);
    for (i = 0; i < n; i++)
        printf(" %s", names[i]);
    printf("\n");
}

int main(void)
{
    static struct flatfs fs;

    fs.n = 0;
    flat_mkdir(&fs, "/home/riya");
    show_ls_b(&fs, "/");
    flat_write(&fs, "/home/riya/notes", "milk");
    show_ls_b(&fs, "/home/riya");
    flat_mkdir(&fs, "/home/arun");
    show_ls_b(&fs, "/home");
    flat_write(&fs, "/home/riya/notes", " eggs");
    printf("read /home/riya/notes: %s\n",
           flat_read(&fs, "/home/riya/notes"));
    show_ls_b(&fs, "/home/riya/notes");
    flat_write(&fs, "/home/riya/bills", "rent");
    show_ls_b(&fs, "/home/riya");
    return 0;
}
```

```text output-of="mem_fs_brute.c"
ls /: home
ls /home/riya: notes
ls /home: arun riya
read /home/riya/notes: milk eggs
ls /home/riya/notes: notes
ls /home/riya: bills notes
```

</details>

### The key observation {#lc588-idea}

A path is a key made of names, so the file system is a trie whose edges are names. The root is the empty node. Each directory node holds its children and each file node holds its content. Every operation walks the path one name at a time, which visits one node per name, and `mkdir` and `write` create whatever is missing during the same walk.

The second idea answers the sorting. Keep the children of every node in an array that is sorted by name at all times. Then finding a child is a binary search of that array (the [binary search](/binary-search) of the earlier chapter, with names compared by `strcmp`). Inserting a new child shifts the later slots one place to the right. Listing a directory is a plain copy of its array from left to right, and the copy is already in alphabetical order, so no sort is ever needed.

Said aloud: "the file system is a trie over names, every operation is one walk down the path, and each directory keeps its children sorted so that `ls` costs a copy."

<Quiz id="q1" />

### The solution in C {#lc588-code}

The program keeps a node for every directory and file. A node holds its name, a flag for file or directory, the file content (a pointer that stays null until something is written) and the sorted array of children with a count. The function that carries the idea is `get_kid`, shown here. It finds the child with a given name, or creates it in the right slot of the sorted array. `walk` cuts the path at the slashes and calls `get_kid` once per name. The other pieces, `find_kid` (the binary search), `fs_new`, `walk` and the four operations, are in the Full program box below.

First `get_kid`. It asks `find_kid` for the child. When the name is missing, `find_kid` also reports the slot where the name belongs, which is the value of `lo` when the binary search ends. The loop then moves every pointer from that slot onwards one place right, and the new node goes into the gap.

```c id="lc588-core"
/* the child called name, made if missing: the slots
   after pos move right so the order stays sorted */
static struct fsnode *get_kid(struct fsnode *d,
        const char *name, int is_file)
{
    struct fsnode *k;
    int pos, i;

    k = find_kid(d, name, &pos);
    if (k != NULL)
        return k;
    k = fs_new(name, is_file);
    for (i = d->nkids; i > pos; i--)
        d->kid[i] = d->kid[i - 1];
    d->kid[pos] = k;
    d->nkids++;
    return k;
}
```

Now `walk`, which is listed in the Full program box below. It starts at the root and returns the node of the last name, or a null pointer when a name is missing. It skips leading slashes, copies one name at a time into a small buffer, and skips the slashes after it. With `make` set it calls `get_kid` for each name, which creates missing nodes. Without `make` it calls `find_kid` and stops with a null pointer as soon as a name is missing. The last name of a path becomes a file when `last_file` is set and the path is finished after that name, and every earlier name becomes a directory.

<details><summary>Full program</summary>

```c title="mem_fs.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NAMELEN 16    /* names: at most 15 letters */
#define MAXKIDS 16    /* entries in one directory */

/* a trie over path names: each edge is a whole name,
   children are kept sorted so ls is just a copy */
struct fsnode {
    char name[NAMELEN];
    int is_file;        /* 1: a file, 0: a dir */
    char *content;      /* files only */
    struct fsnode *kid[MAXKIDS];
    int nkids;
};

struct fsnode *fs_new(const char *name, int is_file)
{
    struct fsnode *t = malloc(sizeof *t);

    if (t == NULL)
        exit(1);
    strcpy(t->name, name);
    t->is_file = is_file;
    t->content = NULL;
    t->nkids = 0;
    return t;
}

/* the child of d called name, or NULL. *pos = its
   slot, or where it would go (binary search) */
static struct fsnode *find_kid(struct fsnode *d,
        const char *name, int *pos)
{
    int lo = 0, hi = d->nkids - 1, mid, c;

    while (lo <= hi) {
        mid = (lo + hi) / 2;
        c = strcmp(name, d->kid[mid]->name);
        if (c == 0) {
            *pos = mid;
            return d->kid[mid];
        }
        if (c < 0)
            hi = mid - 1;
        else
            lo = mid + 1;
    }
    *pos = lo;
    return NULL;
}

/* the child called name, made if missing: the slots
   after pos move right so the order stays sorted */
static struct fsnode *get_kid(struct fsnode *d,
        const char *name, int is_file)
{
    struct fsnode *k;
    int pos, i;

    k = find_kid(d, name, &pos);
    if (k != NULL)
        return k;
    k = fs_new(name, is_file);
    for (i = d->nkids; i > pos; i--)
        d->kid[i] = d->kid[i - 1];
    d->kid[pos] = k;
    d->nkids++;
    return k;
}

/* follow path name by name from the root. make = 1:
   create what is missing (the last name as a file
   when last_file). Returns the node, or NULL. */
static struct fsnode *walk(struct fsnode *root,
        const char *path, int make, int last_file)
{
    struct fsnode *cur = root;
    char name[NAMELEN];
    int i = 0, j, pos;

    while (path[i] == '/')
        i++;
    while (path[i] != '\0' && cur != NULL) {
        j = 0;
        while (path[i] != '\0' && path[i] != '/')
            name[j++] = path[i++];
        name[j] = '\0';
        while (path[i] == '/')
            i++;
        if (make)
            cur = get_kid(cur, name,
                    last_file && path[i] == '\0');
        else
            cur = find_kid(cur, name, &pos);
    }
    return cur;
}

void fs_mkdir(struct fsnode *root, const char *path)
{
    walk(root, path, 1, 0);
}

/* append text to the file at path (made if new) */
void fs_write(struct fsnode *root, const char *path,
              const char *text)
{
    struct fsnode *f = walk(root, path, 1, 1);
    size_t old = f->content ? strlen(f->content) : 0;

    f->content = realloc(f->content,
                         old + strlen(text) + 1);
    if (f->content == NULL)
        exit(1);
    strcpy(f->content + old, text);
}

const char *fs_read(struct fsnode *root,
                    const char *path)
{
    struct fsnode *f = walk(root, path, 0, 0);

    return f != NULL && f->content != NULL
        ? f->content : "";
}

/* the names in the directory at path, in order; a
   file lists just its own name. Returns how many. */
int fs_ls(struct fsnode *root, const char *path,
          const char *out[])
{
    struct fsnode *d = walk(root, path, 0, 0);
    int i;

    if (d == NULL)
        return 0;
    if (d->is_file) {
        out[0] = d->name;
        return 1;
    }
    for (i = 0; i < d->nkids; i++)
        out[i] = d->kid[i]->name;
    return d->nkids;
}

void fs_free(struct fsnode *t)
{
    int i;

    for (i = 0; i < t->nkids; i++)
        fs_free(t->kid[i]);
    free(t->content);
    free(t);
}

static void show_ls(struct fsnode *root,
                    const char *path)
{
    const char *names[MAXKIDS];
    int n = fs_ls(root, path, names), i;

    printf("ls %s:", path);
    for (i = 0; i < n; i++)
        printf(" %s", names[i]);
    printf("\n");
}

int main(void)
{
    struct fsnode *root = fs_new("", 0);

    fs_mkdir(root, "/home/riya");
    show_ls(root, "/");
    fs_write(root, "/home/riya/notes", "milk");
    show_ls(root, "/home/riya");
    fs_mkdir(root, "/home/arun");
    show_ls(root, "/home");
    fs_write(root, "/home/riya/notes", " eggs");
    printf("read /home/riya/notes: %s\n",
           fs_read(root, "/home/riya/notes"));
    show_ls(root, "/home/riya/notes");
    fs_write(root, "/home/riya/bills", "rent");
    show_ls(root, "/home/riya");
    fs_free(root);
    return 0;
}
```

</details>

```text id="lc588-out" output-of="mem_fs.c"
ls /: home
ls /home/riya: notes
ls /home: arun riya
read /home/riya/notes: milk eggs
ls /home/riya/notes: notes
ls /home/riya: bills notes
```

<SeeLink src="verify/see/mem_fs.c" output="lc588-out" label="Step through this in See" />

### Trace on our example {#lc588-trace}

The trace follows the six operations that build the tree. Each line shows a name being looked for, the slot where it was found or created, and the contents of the child array after the step.

`mkdir /home/riya` starts with an empty root. The name `home` is missing, so a directory is created at slot 0 and the array of the root is now [home]. Then `riya` is missing in `home` and also goes to slot 0. The listing of the root finds one entry, so it prints `home`.

`write /home/riya/notes "milk"` finds `home` and `riya` at slot 0, creates the file `notes` at slot 0 of an empty array, and sets its content to `milk`, which is 0 + 4 letters.

`mkdir /home/arun` is the interesting step. `home` is found, and the binary search for `arun` in the array [riya] ends with `lo` equal to 0, because `arun` is smaller than `riya`. `get_kid` shifts `riya` from slot 0 to slot 1 and puts `arun` at slot 0, so the array is [arun riya]. The next `ls /home` copies it and prints `arun riya` without sorting anything.

The second `write` to `notes` walks `home` at slot 0, `riya` at slot 1 (it moved there a moment ago) and `notes` at slot 0, and appends ` eggs` to the content: 4 + 5 letters, 9 in all, so `read` returns `milk eggs`. `ls` on the file path ends at a file node and gives its own name, `notes`.

The last step writes `/home/riya/bills`. In the array [notes] the name `bills` sorts first, so it takes slot 0 and `notes` moves to slot 1. The listing is `bills notes`.

<details><summary>Trace of the run</summary>

```text id="lc588-trace" output-of="mem_fs_trace.c"
mkdir /home/riya
    home: missing, new dir at slot 0, now [home]
    riya: missing, new dir at slot 0, now [riya]
ls /
    a dir with 1 entries, already sorted
    -> home
write /home/riya/notes "milk"
    home: found at slot 0 of [home]
    riya: found at slot 0 of [riya]
    notes: missing, new file at slot 0, now [notes]
    content now "milk" (0 + 4 letters)
ls /home/riya
    home: found at slot 0
    riya: found at slot 0
    a dir with 1 entries, already sorted
    -> notes
mkdir /home/arun
    home: found at slot 0 of [home]
    arun: missing, new dir at slot 0, now [arun riya]
ls /home
    home: found at slot 0
    a dir with 2 entries, already sorted
    -> arun riya
write /home/riya/notes " eggs"
    home: found at slot 0 of [home]
    riya: found at slot 1 of [arun riya]
    notes: found at slot 0 of [notes]
    content now "milk eggs" (4 + 5 letters)
read /home/riya/notes
    home: found at slot 0
    riya: found at slot 1
    notes: found at slot 0
    -> "milk eggs"
ls /home/riya/notes
    home: found at slot 0
    riya: found at slot 1
    notes: found at slot 0
    a file: its own name
    -> notes
write /home/riya/bills "rent"
    home: found at slot 0 of [home]
    riya: found at slot 1 of [arun riya]
    bills: missing, new file at slot 0, now [bills notes]
    content now "rent" (0 + 4 letters)
ls /home/riya
    home: found at slot 0
    riya: found at slot 1
    a dir with 2 entries, already sorted
    -> bills notes
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc588-cost}

Let d be the number of names in a path and k the largest number of children of any directory on the way. One step of the walk is a binary search over at most k names. The search makes about $\log_2 k$ comparisons, and each comparison looks at no more than the 15 letters a name can have, so the cost of a step is about $\log_2 k$ comparisons. A walk takes d steps, so `read`, `ls` and the lookup part of every operation cost $O(d \log k)$.

Creating a missing child adds a shift of up to k pointers. A walk that creates nodes therefore costs $O(d \log k + k)$ per created name in the worst case. `ls` adds a copy of the k names of one directory and nothing else, so it costs $O(d \log k + k)$ and has no sorting term. `write` also appends to the content with `realloc`, which may copy the old text, so it costs $O(d \log k)$ plus the old and new text lengths.

Compare this with the flat list, where every operation costs about N times P and each `ls` also sorts its answer in $O(k \log k)$ comparisons. The tree never compares a long prefix again, because the walk has already moved past it. For memory the tree has one node for each directory and file that exists, and no name is stored twice.

Edge cases that the tests cover:

- A fresh system lists nothing at the root.
- `mkdir /a/b/c` on an empty system creates three directories at once, and the innermost one is an empty directory that lists nothing.
- `ls` on a file returns the file's own name, and `read` returns its content.
- Writing an empty text leaves the content unchanged, and writing again appends to the old text and never replaces it.
- `mkdir` of a directory that already exists changes nothing.
- A `write` creates the missing directories on the way, as `mkdir` does.
- Names that sort in the middle of an array (`aa` and `ab` before `b`) are inserted at the right slot, and the array stays sorted.
- A path that was never created gives an empty string or an empty list in this code. The problem never asks for that, but the code does not crash.

> [!NOTE] Interview corner
> **Say aloud.** "A trie whose edges are names, with one node for each directory or file. Every operation is one walk down the path, creating what is missing when asked to. The children are kept sorted by name, so I find a child by binary search, insert by shifting, and `ls` is a copy. `write` appends with `realloc`."
>
> **Usual follow-ups.**
> - Thousands of entries in one directory? Add a hash map from name to child for lookups, or use a balanced search tree that gives lookup and sorted listing in $O(\log k)$.
> - Delete a file or directory? Walk to the parent, remove the slot by shifting the later slots left, and free the subtree.
> - Rename or move? Detach the subtree from one parent and insert it into another. Nothing inside it is copied.
> - Paths with `.` and `..`? Process the names first with a stack, then walk.
> - Why not one hash map from full path to entry? Lookups are fast, but `ls` must then scan every key, which is the brute force again.
>
> **Classic mistakes.**
> - Sorting inside `ls` instead of keeping the children sorted.
> - Replacing the content in `write` instead of appending.
> - Forgetting that `ls` of a file returns the file's name.
> - Not creating the directories on the way in `mkdir` and `write`.
> - Splitting the path at slashes without handling the root `/`, whose name list is empty.
> - Keeping a copy of the content pointer across a later `realloc`, which may have moved the text.

<Quiz id="q3" />

## Names as the alphabet {#names-alphabet}

A trie does not need letters. Any key that splits into pieces can use the pieces as its edges, and a path splits into names. Walking one name per step makes every file system operation cost the depth of the path times a binary search, and keeping each directory's children sorted turns `ls` into a copy. The flat list of paths does the same work with a scan and a sort for every call.

<Quiz id="q4" />
