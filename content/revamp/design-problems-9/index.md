---
title: "Design, Round 2, 9: Path-Keyed File System and Short URL Encoder"
slug: "design-problems-9"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two design problems that look something up by a key. A file system stores values by full path in a hash table with linear probing, and a link shortener writes a counter in base 62 and decodes it by indexing an array."
tags: [data-structures, algorithms, interview-problems, design, c]
series: "Data Structures and Algorithms"
series_order: 248
teaches: [lc1166-design-file-system, lc535-encode-and-decode-tinyurl]
mentions: [open-addressing, linear-probing, primary-clustering, quadratic-probing]
prerequisites: [open-addressing, design-problems-8]
merged_from: []
---

A design problem asks for a small data structure with a few operations, and the work consists of choosing storage so that the operations used most often are cheap. The routine from the earlier design chapters has four steps: list the operations, find the one that is called most often, pick the structure whose cheap operations match it, and state the cost of every operation. Earlier chapters applied it to rate limiters, caches and queues, and the [Round 2 chapter before this one](/design-problems-8) applied it to a snake game, where the body is a queue, and to a news feed, where a heap merges the lists of the followed users.

Both problems here are lookups by a key. In the first, the key is a string, the full path of a file, and the structure is the [open addressing table with linear probing](/open-addressing#linear-probing) that was developed for exactly this kind of lookup. In the second, the key is a number that the program invents itself, and no table is needed at all.

The chapter has two problems. The first is a file system in which a path can be created only when its parent exists. The second is a service that turns long URLs into short codes and back.

## A file system keyed by paths {#lc1166}

Practise it on LeetCode: 1166. Design File System.

A file system stores values under paths such as `/dsa/arrays/sort`, which is a slash followed by names separated by slashes. The task is to build a structure with two operations. The call `create(path, value)` stores a positive value under `path` and returns 1, but only if the path does not exist yet and its parent exists. The parent of `/dsa/arrays` is `/dsa`. A path with a single name, such as `/dsa`, has the root as its parent, and the root always exists. In every other case `create` stores nothing and returns 0. The call `get(path)` returns the stored value, or -1 if the path was never created. A path has at most 100 characters, and there are at most $10^4$ calls.

Our example runs these calls on an empty file system, and each call is followed by its result.

- `create("/dsa", 1)` gives `1`, since the parent is the root.
- `create("/dsa/arrays", 2)` gives `1`, since `/dsa` exists.
- `create("/os/proc", 3)` gives `0`, since `/os` does not exist.
- `create("/dsa", 5)` gives `0`, since the path exists already, and the value stays `1`.
- `get("/dsa/arrays")` gives `2`, and `get("/os")` gives `-1`.
- `create("/dsa/arrays/sort", 4)` gives `1`, and `create("/os", 6)` gives `1`.
- `create("/os/proc", 3)` now gives `1`, because `/os` was created in between.
- `get("/dsa/arrays/sort")` gives `4`, and `get("/os/proc")` gives `3`.

The call `create("/os/proc", 3)` fails the first time and succeeds the second time. The only change is that the string `/os` became a stored path, and `/os` is the string `/os/proc` cut at its last slash.

### Brute force {#lc1166-brute}

The direct design keeps an array of (path, value) pairs. The call `create` scans the array to see whether the path exists, scans it a second time for the parent, and appends a pair if both tests pass. The call `get` scans once. A scan compares the path with up to $N$ stored paths, and each comparison looks at up to $L$ characters, so one call costs $O(NL)$. With $N = 10^4$ stored paths of $L = 100$ characters, a single call can make $10^6$ character comparisons, and $10^4$ calls make $10^{10}$, which takes many seconds.

<details><summary>Brute force program</summary>

```c title="fs_brute.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXP 4096

/* Brute force: an array of (path, value)
   pairs. create and get scan the whole
   array comparing strings: cost the number
   of paths times their length. */
typedef struct {
    char *path[MAXP];
    int val[MAXP];
    int n;
} FSB;

void fsb_init(FSB *f)
{
    f->n = 0;
}

static int fsb_find(const FSB *f, const char *p,
                    int len)
{
    int i;
    for (i = 0; i < f->n; i++)
        if (strncmp(f->path[i], p, len) == 0
            && f->path[i][len] == '\0')
            return i;
    return -1;
}

int fsb_create(FSB *f, const char *path,
               int value)
{
    int len = (int)strlen(path), plen;
    if (fsb_find(f, path, len) >= 0)
        return 0;
    plen = (int)(strrchr(path, '/') - path);
    if (plen > 0 && fsb_find(f, path, plen) < 0)
        return 0;
    if (f->n == MAXP)
        exit(1);
    f->path[f->n] = (char *)malloc((size_t)len + 1);
    if (f->path[f->n] == NULL)
        exit(1);
    strcpy(f->path[f->n], path);
    f->val[f->n] = value;
    f->n++;
    return 1;
}

int fsb_get(const FSB *f, const char *path)
{
    int i = fsb_find(f, path, (int)strlen(path));
    return i >= 0 ? f->val[i] : -1;
}

void fsb_free(FSB *f)
{
    int i;
    for (i = 0; i < f->n; i++)
        free(f->path[i]);
    f->n = 0;
}

int main(void)
{
    static FSB f;
    fsb_init(&f);
    printf("create /dsa 1 -> %d\n",
           fsb_create(&f, "/dsa", 1));
    printf("create /dsa/arrays 2 -> %d\n",
           fsb_create(&f, "/dsa/arrays", 2));
    printf("create /os/proc 3 -> %d\n",
           fsb_create(&f, "/os/proc", 3));
    printf("create /dsa 5 -> %d\n",
           fsb_create(&f, "/dsa", 5));
    printf("get /dsa/arrays -> %d\n",
           fsb_get(&f, "/dsa/arrays"));
    printf("get /os -> %d\n", fsb_get(&f, "/os"));
    printf("create /dsa/arrays/sort 4 -> %d\n",
           fsb_create(&f, "/dsa/arrays/sort", 4));
    printf("create /os 6 -> %d\n",
           fsb_create(&f, "/os", 6));
    printf("create /os/proc 3 -> %d\n",
           fsb_create(&f, "/os/proc", 3));
    printf("get /dsa/arrays/sort -> %d\n",
           fsb_get(&f, "/dsa/arrays/sort"));
    printf("get /os/proc -> %d\n",
           fsb_get(&f, "/os/proc"));
    fsb_free(&f);
    return 0;
}
```

```text output-of="fs_brute.c"
create /dsa 1 -> 1
create /dsa/arrays 2 -> 1
create /os/proc 3 -> 0
create /dsa 5 -> 0
get /dsa/arrays -> 2
get /os -> -1
create /dsa/arrays/sort 4 -> 1
create /os 6 -> 1
create /os/proc 3 -> 1
get /dsa/arrays/sort -> 4
get /os/proc -> 3
```

</details>

### The key observation {#lc1166-idea}

The two questions that `create` asks, whether the path exists and whether its parent exists, are both lookups of a string in a set of strings. The parent needs no tree and no list of components, because it is the same string cut at its last slash. One hash table from the full path to its value therefore answers both questions, and `get` is a single lookup in the same table.

The table uses open addressing with linear probing, because nothing in this problem is ever deleted. The [chapter on open addressing](/open-addressing#deletion) shows that deletion is the difficult part of probing, since a removed key leaves a gap that must be marked with a tombstone so that later searches do not stop too early. Without deletions every probe run ends at the first empty slot, and the lookup code stays short. The table doubles when it would become more than half full, so that the runs of occupied slots stay short, as the [section on expected probes](/open-addressing#expected-probes) explains.

One more detail keeps the parent lookup cheap. The probe function receives a pointer to the path and a length, and it looks up the first `len` characters. The parent lookup passes the position of the last slash as the length, so no copy of the prefix is made and nothing needs to be freed.

### The solution in C {#lc1166-code}

The program has five functions: `fs_init`, `hash`, `probe`, `grow` and `fs_create`, plus the short `fs_get`. The two functions below carry the idea, and the remaining ones are in the Full program box. The table has `m` slots in the array `key`, where a null pointer marks an empty slot, and the array `val` holds the values. The field `n` counts the stored keys. The function `hash` computes $h \leftarrow 31h + c$ over the first `len` characters, with unsigned arithmetic, so the value wraps around silently when it gets large.

The function `probe` returns the slot where the first `len` characters of `path` are stored, or the empty slot where they would be stored.

```c id="lc1166-core"
/* the slot holding the first len chars of
   path as a key, or the empty slot where
   that key would go */
static int probe(const FS *f, const char *path,
                 int len)
{
    int i = (int)(hash(path, len)
                  % (unsigned)f->m);
    while (f->key[i] != NULL
           && (strncmp(f->key[i], path, len)
               || f->key[i][len] != '\0'))
        i = (i + 1) % f->m;
    return i;
}
```

In `probe`, the home slot is the hash taken modulo `m`. The loop walks to the next slot, wrapping from the last slot to slot 0, while the slot is occupied by a different key. Two keys are the same only if the stored string agrees with the first `len` characters and also ends right there, which is the meaning of the test `key[i][len] != '\0'`. Without the second test, the stored path `/ab` would be accepted as the parent `/a`, because both start with the same two characters. The loop ends because the table is never more than half full, so an empty slot always exists.

The function `fs_create` uses `probe` for its questions.

```c id="lc1166-core2"
/* "/a/b" can be made only if "/a" exists
   and "/a/b" does not; returns 1 or 0 */
int fs_create(FS *f, const char *path,
              int value)
{
    int len = (int)strlen(path), i, plen;
    i = probe(f, path, len);
    if (f->key[i] != NULL)
        return 0;        /* already there */
    plen = (int)(strrchr(path, '/') - path);
    if (plen > 0                /* not root */
        && f->key[probe(f, path, plen)] == NULL)
        return 0;        /* parent missing */
    if (2 * (f->n + 1) > f->m) {
        grow(f);
        i = probe(f, path, len);
    }
    f->key[i] = (char *)malloc((size_t)len + 1);
    if (f->key[i] == NULL)
        exit(1);
    strcpy(f->key[i], path);
    f->val[i] = value;
    f->n++;
    return 1;
}
```

The function `fs_create` implements the three questions in order. It first probes for the path itself. If the slot is occupied, the path exists and the answer is 0. Next it finds the parent length `plen`, the position of the last slash. When `plen` is 0 the parent is the root and no lookup is needed. Otherwise the parent is probed with the same function, and an empty slot means that the parent is missing. Only after both tests does it check the load: if inserting one more key would push `n` above half of `m`, then `grow` allocates a table of twice the size and re-inserts every key. The slot of the new key depends on `m`, so `i` is computed again after the growth. The path is copied into memory of its own, because the caller's string may change after the call.

<details><summary>Full program</summary>

```c title="fs.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* A table from path to value with open
   addressing and linear probing (d27).
   Nothing is ever deleted, so there are no
   tombstones; the table doubles when it is
   half full, so probe runs stay short. */
typedef struct {
    char **key;          /* NULL = empty */
    int *val;
    int m, n;            /* slots, keys */
} FS;

void fs_init(FS *f)
{
    f->m = 8;
    f->n = 0;
    f->key = (char **)calloc((size_t)f->m,
                             sizeof(char *));
    f->val = (int *)malloc((size_t)f->m
                           * sizeof(int));
    if (f->key == NULL || f->val == NULL)
        exit(1);
}

/* hash of the first len chars of s */
static unsigned hash(const char *s, int len)
{
    unsigned h = 0;
    int i;
    for (i = 0; i < len; i++)
        h = h * 31 + (unsigned char)s[i];
    return h;
}

/* the slot holding the first len chars of
   path as a key, or the empty slot where
   that key would go */
static int probe(const FS *f, const char *path,
                 int len)
{
    int i = (int)(hash(path, len)
                  % (unsigned)f->m);
    while (f->key[i] != NULL
           && (strncmp(f->key[i], path, len)
               || f->key[i][len] != '\0'))
        i = (i + 1) % f->m;
    return i;
}

static void grow(FS *f)
{
    char **ok = f->key;
    int *ov = f->val, om = f->m, i, j;
    f->m = 2 * om;
    f->key = (char **)calloc((size_t)f->m,
                             sizeof(char *));
    f->val = (int *)malloc((size_t)f->m
                           * sizeof(int));
    if (f->key == NULL || f->val == NULL)
        exit(1);
    for (i = 0; i < om; i++)
        if (ok[i] != NULL) {
            j = probe(f, ok[i],
                      (int)strlen(ok[i]));
            f->key[j] = ok[i];
            f->val[j] = ov[i];
        }
    free(ok);
    free(ov);
}

/* "/a/b" can be made only if "/a" exists
   and "/a/b" does not; returns 1 or 0 */
int fs_create(FS *f, const char *path,
              int value)
{
    int len = (int)strlen(path), i, plen;
    i = probe(f, path, len);
    if (f->key[i] != NULL)
        return 0;        /* already there */
    plen = (int)(strrchr(path, '/') - path);
    if (plen > 0                /* not root */
        && f->key[probe(f, path, plen)] == NULL)
        return 0;        /* parent missing */
    if (2 * (f->n + 1) > f->m) {
        grow(f);
        i = probe(f, path, len);
    }
    f->key[i] = (char *)malloc((size_t)len + 1);
    if (f->key[i] == NULL)
        exit(1);
    strcpy(f->key[i], path);
    f->val[i] = value;
    f->n++;
    return 1;
}

/* the value of path, or -1 */
int fs_get(const FS *f, const char *path)
{
    int i = probe(f, path, (int)strlen(path));
    return f->key[i] != NULL ? f->val[i] : -1;
}

void fs_free(FS *f)
{
    int i;
    for (i = 0; i < f->m; i++)
        free(f->key[i]);
    free(f->key);
    free(f->val);
}

int main(void)
{
    FS f;
    fs_init(&f);
    printf("create /dsa 1 -> %d\n",
           fs_create(&f, "/dsa", 1));
    printf("create /dsa/arrays 2 -> %d\n",
           fs_create(&f, "/dsa/arrays", 2));
    printf("create /os/proc 3 -> %d\n",
           fs_create(&f, "/os/proc", 3));
    printf("create /dsa 5 -> %d\n",
           fs_create(&f, "/dsa", 5));
    printf("get /dsa/arrays -> %d\n",
           fs_get(&f, "/dsa/arrays"));
    printf("get /os -> %d\n", fs_get(&f, "/os"));
    printf("create /dsa/arrays/sort 4 -> %d\n",
           fs_create(&f, "/dsa/arrays/sort", 4));
    printf("create /os 6 -> %d\n",
           fs_create(&f, "/os", 6));
    printf("create /os/proc 3 -> %d\n",
           fs_create(&f, "/os/proc", 3));
    printf("get /dsa/arrays/sort -> %d\n",
           fs_get(&f, "/dsa/arrays/sort"));
    printf("get /os/proc -> %d\n",
           fs_get(&f, "/os/proc"));
    fs_free(&f);
    return 0;
}
```

</details>

```text id="lc1166-out" output-of="fs.c"
create /dsa 1 -> 1
create /dsa/arrays 2 -> 1
create /os/proc 3 -> 0
create /dsa 5 -> 0
get /dsa/arrays -> 2
get /os -> -1
create /dsa/arrays/sort 4 -> 1
create /os 6 -> 1
create /os/proc 3 -> 1
get /dsa/arrays/sort -> 4
get /os/proc -> 3
```

<SeeLink src="verify/see/fs.c" output="lc1166-out" label="Step through this in See" />

### Trace on our example {#lc1166-trace}

The table starts with 8 slots. The hash of `/dsa` is 1499939, which leaves remainder 3 when divided by 8, so its home slot is slot 3. Slot 3 is empty, and the parent is the root, so `/dsa` is stored there. The hash of `/dsa/arrays` is 469997990, whose home slot is 6. That slot is empty, and the parent lookup finds `/dsa` in slot 3 at the first probe, so the path is stored in slot 6.

The call `create("/os/proc", 3)` has home slot 2, and slot 2 is empty. The parent `/os` has hash 48723 and home slot 3, but slot 3 holds `/dsa`, which is a different string. The probe moves on to slot 4, which is empty, so `/os` is missing and the result is 0 after two probes. The repeated `create("/dsa", 5)` finds `/dsa` in its home slot and answers 0 without touching the value. The call `get("/os")` follows the same two probes as the parent lookup and returns -1.

Next, `/dsa/arrays/sort` has home slot 7, and its parent `/dsa/arrays` is found in slot 6, so the path is stored in slot 7. The path `/os` has home slot 3, which holds `/dsa`, so it is stored in slot 4. This is a real collision, and the table now holds four keys. When `/os/proc` is created again, the parent lookup walks from slot 3 to slot 4 and finds `/os`. Inserting a fifth key would give $2 \times 5 = 10 > 8$, so the table grows to 16 slots and all keys are inserted again. In this example every key keeps its slot, because hash values leave the same remainder modulo 8 and modulo 16 for all five of them. In general many keys move. The new path then goes to slot 2, and the last two `get` calls find 4 and 3 at their home slots in a single probe each.

The full trace is in the box below.

<details><summary>Trace of the run</summary>

```text id="lc1166-trace" output-of="fs_trace.c"
fs_init: 8 empty slots
create(/dsa, 1): hash(/dsa) = 1499939, home slot 3, slot 3 empty (1 probes); parent is the root; store, result 1
  table m=8 n=1: [3]/dsa=1
create(/dsa/arrays, 2): hash(/dsa/arrays) = 469997990, home slot 6, slot 6 empty (1 probes); parent: hash(/dsa) = 1499939, home slot 3, slot 3 has it (1 probes); store, result 1
  table m=8 n=2: [3]/dsa=1 [6]/dsa/arrays=2
create(/os/proc, 3): hash(/os/proc) = 3375575442, home slot 2, slot 2 empty (1 probes); parent: hash(/os) = 48723, home slot 3, slot 3 holds /dsa, slot 4 empty (2 probes): missing, result 0
  table m=8 n=2: [3]/dsa=1 [6]/dsa/arrays=2
create(/dsa, 5): hash(/dsa) = 1499939, home slot 3, slot 3 has it (1 probes): exists, result 0
  table m=8 n=2: [3]/dsa=1 [6]/dsa/arrays=2
get(/dsa/arrays): hash(/dsa/arrays) = 469997990, home slot 6, slot 6 has it (1 probes): result 2
get(/os): hash(/os) = 48723, home slot 3, slot 3 holds /dsa, slot 4 empty (2 probes): result -1
create(/dsa/arrays/sort, 4): hash(/dsa/arrays/sort) = 560252007, home slot 7, slot 7 empty (1 probes); parent: hash(/dsa/arrays) = 469997990, home slot 6, slot 6 has it (1 probes); store, result 1
  table m=8 n=3: [3]/dsa=1 [6]/dsa/arrays=2 [7]/dsa/arrays/sort=4
create(/os, 6): hash(/os) = 48723, home slot 3, slot 3 holds /dsa, slot 4 empty (2 probes); parent is the root; store, result 1
  table m=8 n=4: [3]/dsa=1 [4]/os=6 [6]/dsa/arrays=2 [7]/dsa/arrays/sort=4
create(/os/proc, 3): hash(/os/proc) = 3375575442, home slot 2, slot 2 empty (1 probes); parent: hash(/os) = 48723, home slot 3, slot 3 holds /dsa, slot 4 has it (2 probes); 2 x 5 > 8: grow to 16 slots and rehash; store, result 1
  table m=16 n=5: [2]/os/proc=3 [3]/dsa=1 [4]/os=6 [6]/dsa/arrays=2 [7]/dsa/arrays/sort=4
get(/dsa/arrays/sort): hash(/dsa/arrays/sort) = 560252007, home slot 7, slot 7 has it (1 probes): result 4
get(/os/proc): hash(/os/proc) = 3375575442, home slot 2, slot 2 has it (1 probes): result 3
```

</details>

### Cost and edge cases {#lc1166-cost}

Hashing a path of $L$ characters costs $O(L)$, and each probe compares at most $L$ characters. Because the load factor is at most $\tfrac12$, the expected number of probes stays small. For linear probing the standard estimate is $\tfrac12\left(1 + \frac{1}{(1-\alpha)^2}\right)$ probes for a search that fails, which gives 2.5 at $\alpha = \tfrac12$, and $\tfrac12\left(1 + \frac{1}{1-\alpha}\right) = 1.5$ probes for a search that succeeds. A call to `create` probes twice, once for the path and once for the parent, and so every call costs $O(L)$ in expectation, against $O(NL)$ for the brute force.

The growth step copies every stored key again and costs $O(NL)$ when $N$ keys are stored, but it happens only when the table reaches half full at sizes 8, 16, 32 and so on. The numbers of keys moved form the sum $4 + 8 + 16 + \dots$, which is less than twice the final number of keys, so the growth adds only $O(L)$ per insertion on average, by the same argument as for [dynamic arrays](/dynamic-arrays-and-amortized-analysis#aggregate). The memory is $O(NL)$ for the stored strings plus two arrays with at most $4N$ slots.

Edge cases:

- A `get` before any `create` returns -1, because the probe stops at an empty slot at once.
- A child created before its parent is refused. After the parent is created, the same call succeeds, as in our example.
- Creating a path twice keeps the first value: after `create("/a", 1)` the calls `create("/a", 2)` and `create("/a", 3)` both give 0, and `get("/a")` is still 1.
- The paths `/ab`, `/a` and `/a/b` can all exist together. The path `/ab` is not the parent of `/a/b`, and the length test in `probe` is what keeps the lookups apart.
- A chain of equal names such as `/a/a/a/a` works, since each lookup uses the exact length of its prefix.
- Nine one-letter paths make the table grow twice, from 8 to 16 slots when the fifth key arrives and from 16 to 32 slots when the ninth arrives.
- A path with a trailing slash or the bare root `/` is outside the statement and never becomes a key, so `get` returns -1 for both.

> [!NOTE] Interview corner
> **What to say aloud.** Both questions are lookups of a string. The parent is the path cut at its last slash, so one hash table from the full path to the value is enough. The call `create` looks up the path and then the parent, and I pass a pointer and a length so that the prefix is not copied. I use open addressing with linear probing because nothing is deleted, and I double the table when it would be more than half full. Each operation costs $O(L)$ in expectation, where $L$ is the length of the path.
>
> **Usual follow-ups.**
> - A trie of path components: each node holds the children by name, `create` walks the components, and the worst case is $O(L)$ without hashing. A trie also lists the contents of a directory, which a flat table cannot do. The [trie chapter](/tries) develops it.
> - Chaining instead of probing, with the same costs and more pointers.
> - Deleting a path: with probing it needs tombstones, and a path that still has children must be refused, for example with a child counter in each entry.
> - Very long paths: store the hash in each slot and compare strings only when the hashes agree.
> - Input such as `/a//b` or a trailing slash: validate before the lookup.
>
> **Classic mistakes.**
> - Comparing only the first `len` characters, so that `/ab` passes as the parent `/a`.
> - Leaving out the parent check, or building the parent as a copied substring that is never freed.
> - Treating the root as a stored key, when it is implicit.
> - Using the old slot after the table has grown.
> - Never growing the table, so that the probe loop runs forever once the table is full.

<Quiz id="q1" />

<Quiz id="q2" />

## Short links for long URLs {#lc535}

Practise it on LeetCode: 535. Encode and Decode TinyURL.

A link service stores long URLs and hands out short ones. The call `encode(longUrl)` returns a short URL of the form `http://s.ly/<code>`, and the call `decode(shortUrl)` returns the long URL that was given to `encode`. The codes must be short and every call to `encode` must produce a code that was not used before. The statement allows the same long URL to receive different codes, and `decode` is called only with codes that were produced. There are at most $10^4$ calls, and a URL has at most $10^4$ characters.

Our example encodes three addresses, the blog address `https://blog.jyotiprakash.org/hashing`, a Strux address and `https://see.jyotiprakash.org/`. The three short URLs are `http://s.ly/4c92`, `http://s.ly/4c93` and `http://s.ly/4c94`. Decoding these codes returns the three original addresses, and decoding a code that was never produced, such as `zzzz`, returns an empty string.

### Brute force {#lc535-brute}

The direct design draws a random six-letter code for every URL and keeps an array of (code, URL) pairs. Because two draws could be equal, `encode` scans the array to make sure that the code is new and draws again after a clash. The call `decode` scans the array for the code. Each call costs $O(N)$ when $N$ URLs are stored. This is acceptable for $10^4$ calls, but a real service with a billion links would scan a billion pairs for each click. The program below runs this version on the same three addresses, and its codes, such as `eC8N1g`, are random.

<details><summary>Brute force program</summary>

```c title="shorturl_brute.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PREFIXB "http://s.ly/"
#define CODEB 6
#define MAXU 4096

/* Brute force: a random 6-letter code for
   every URL, kept in an array of (code, url)
   pairs. encode scans the array to make sure
   the code is new, decode scans it to find
   the code: cost the number of URLs stored. */
static const char DIGB[] =
    "0123456789abcdefghijklmnopqrstuvwxyz"
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

typedef struct {
    char code[MAXU][CODEB + 1];
    char *url[MAXU];
    int n;
    unsigned long rs;    /* random state */
} ShortB;

void shb_init(ShortB *s)
{
    s->n = 0;
    s->rs = 2024;
}

static int shb_find(const ShortB *s,
                    const char *code)
{
    int i;
    for (i = 0; i < s->n; i++)
        if (strcmp(s->code[i], code) == 0)
            return i;
    return -1;
}

void shb_encode(ShortB *s, const char *url,
                char *out)
{
    char code[CODEB + 1];
    int i;
    if (s->n == MAXU)
        exit(1);
    do {
        for (i = 0; i < CODEB; i++) {
            s->rs = s->rs * 1103515245UL
                    + 12345UL;
            code[i] = DIGB[(s->rs >> 16) % 62];
        }
        code[CODEB] = '\0';
    } while (shb_find(s, code) >= 0);
    strcpy(s->code[s->n], code);
    s->url[s->n] = (char *)malloc(strlen(url) + 1);
    if (s->url[s->n] == NULL)
        exit(1);
    strcpy(s->url[s->n], url);
    s->n++;
    strcpy(out, PREFIXB);
    strcat(out, code);
}

const char *shb_decode(const ShortB *s,
                       const char *shorturl)
{
    const char *code = strrchr(shorturl, '/');
    int i;
    if (code == NULL)
        return "";
    i = shb_find(s, code + 1);
    return i >= 0 ? s->url[i] : "";
}

void shb_free(ShortB *s)
{
    int i;
    for (i = 0; i < s->n; i++)
        free(s->url[i]);
    s->n = 0;
}

int main(void)
{
    static ShortB s;
    char a[32], b[32], c[32];
    shb_init(&s);
    shb_encode(&s,
        "https://blog.jyotiprakash.org/hashing", a);
    printf("encode blog -> %s\n", a);
    shb_encode(&s,
        "https://strux.jyotiprakash.org/#topic=oa-linear-insert", b);
    printf("encode strux -> %s\n", b);
    shb_encode(&s, "https://see.jyotiprakash.org/", c);
    printf("encode see -> %s\n", c);
    printf("decode %s -> %s\n", b, shb_decode(&s, b));
    printf("decode %s -> %s\n", a, shb_decode(&s, a));
    printf("decode %s -> %s\n", c, shb_decode(&s, c));
    printf("decode http://s.ly/zzzzzz -> \"%s\"\n",
           shb_decode(&s, "http://s.ly/zzzzzz"));
    shb_free(&s);
    return 0;
}
```

```text output-of="shorturl_brute.c"
encode blog -> http://s.ly/eC8N1g
encode strux -> http://s.ly/tZPp2X
encode see -> http://s.ly/VbaThj
decode http://s.ly/tZPp2X -> https://strux.jyotiprakash.org/#topic=oa-linear-insert
decode http://s.ly/eC8N1g -> https://blog.jyotiprakash.org/hashing
decode http://s.ly/VbaThj -> https://see.jyotiprakash.org/
decode http://s.ly/zzzzzz -> ""
```

</details>

### The key observation {#lc535-idea}

Random codes need a search because nothing connects a code with the place where the URL is kept. The search disappears when the code itself is an address. The $n$-th URL receives the number $n$, and the code is that number written in base 62, with the digits 0 to 9 for the values 0 to 9, the letters a to z for 10 to 35, and the letters A to Z for 36 to 61. The URLs are kept in an array, and the number gives the index. A counter never repeats, so no two URLs share a code, and no table of used codes is needed.

The short length comes from the base. Four base-62 digits already cover $62^4 = 14776336$ numbers, and six digits cover more than $5 \times 10^{10}$. The counter starts at 1000000 instead of 0, so that every code has at least four characters and a code of length one does not reveal that the service holds only a few links. The number 1000000 is $4 \cdot 62^3 + 12 \cdot 62^2 + 9 \cdot 62 + 2$, so its digits are 4, 12, 9 and 2, and the code is `4c92`, because the digit 12 is the letter c.

The conversion into base 62 is the repeated division from [number bases](/math-and-number-theory): the remainder of the division by 62 is the last digit, the quotient is divided again, and the digits come out from the least significant end. Decoding goes the other way. Reading the digits from the left, the running number is multiplied by 62 and the next digit is added.

### The solution in C {#lc535-code}

The first function turns a number into its code, and the second turns a code back into a number. The functions `sh_encode` and `sh_decode` and the cleanup are in the Full program box.

```c id="lc535-core"
/* id in base 62, most significant first */
static void to62(unsigned id, char *out)
{
    char tmp[CODE];
    int k = 0, i;
    do {
        tmp[k++] = DIG[id % 62];
        id /= 62;
    } while (id > 0);
    for (i = 0; i < k; i++)
        out[i] = tmp[k - 1 - i];
    out[k] = '\0';
}
```

In `to62` the loop `do ... while` runs at least once, so that the number 0 would still produce the digit `0`. Each round stores `id % 62` as a character taken from the table `DIG`, divides `id` by 62 and continues until nothing is left. The digits arrive with the least significant first, and the second loop copies them in reverse order into `out`. The buffer `tmp` has room for 12 characters, and an `unsigned` value of 32 bits has at most 6 base-62 digits, since $62^5 = 916132832$ is below $2^{32}$ and $62^6$ is above it.

```c id="lc535-core2"
/* the number a base 62 code stands for */
static unsigned from62(const char *code)
{
    unsigned id = 0;
    const char *d;
    while (*code != '\0') {
        d = strchr(DIG, *code++);
        if (d == NULL)
            return 0;    /* not a code */
        id = id * 62 + (unsigned)(d - DIG);
    }
    return id;
}
```

In `from62`, the call `strchr(DIG, c)` returns a pointer into `DIG`, and the difference between that pointer and `DIG` is the digit value of the character. The line `id = id * 62 + digit` is Horner's rule. A character that is not a digit gives a null pointer, and the function returns 0, which is smaller than the first valid number and is therefore refused by `sh_decode`.

The function `sh_encode` grows the pointer array by doubling when it is full, copies the long URL into new memory, writes the prefix and then the code of the number `FIRST + n`, where `n` is the count of stored URLs, and increases `n`. The function `sh_decode` finds the last slash, converts the code that follows it, and checks that the number lies between `FIRST` and `FIRST + n - 1`. If it does, the answer is `url[id - FIRST]` and no copy is made. Otherwise the answer is an empty string, which covers codes that were never produced.

<details><summary>Full program</summary>

```c title="shorturl.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PREFIX "http://s.ly/"
#define FIRST 1000000u   /* first id: 4 digits */
#define CODE 12          /* room for a code */

/* Every long URL gets the next number; the
   number written in base 62 is the code.
   decode reads the number back and indexes
   the array: no search anywhere. */
static const char DIG[] =
    "0123456789abcdefghijklmnopqrstuvwxyz"
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

typedef struct {
    char **url;          /* url[id - FIRST] */
    int n, cap;
} Shortener;

void sh_init(Shortener *s)
{
    s->url = NULL;
    s->n = 0;
    s->cap = 0;
}

/* id in base 62, most significant first */
static void to62(unsigned id, char *out)
{
    char tmp[CODE];
    int k = 0, i;
    do {
        tmp[k++] = DIG[id % 62];
        id /= 62;
    } while (id > 0);
    for (i = 0; i < k; i++)
        out[i] = tmp[k - 1 - i];
    out[k] = '\0';
}

/* the number a base 62 code stands for */
static unsigned from62(const char *code)
{
    unsigned id = 0;
    const char *d;
    while (*code != '\0') {
        d = strchr(DIG, *code++);
        if (d == NULL)
            return 0;    /* not a code */
        id = id * 62 + (unsigned)(d - DIG);
    }
    return id;
}

/* returns the short URL in out[] */
void sh_encode(Shortener *s, const char *url,
               char *out)
{
    if (s->n == s->cap) {
        s->cap = s->cap ? 2 * s->cap : 16;
        s->url = (char **)realloc(s->url,
            (size_t)s->cap * sizeof(char *));
        if (s->url == NULL)
            exit(1);
    }
    s->url[s->n] = (char *)malloc(
        strlen(url) + 1);
    if (s->url[s->n] == NULL)
        exit(1);
    strcpy(s->url[s->n], url);
    strcpy(out, PREFIX);
    to62(FIRST + (unsigned)s->n,
         out + strlen(PREFIX));
    s->n++;
}

/* the long URL behind a short one, or "" */
const char *sh_decode(const Shortener *s,
                      const char *shorturl)
{
    const char *code = strrchr(shorturl, '/');
    unsigned id;
    if (code == NULL)
        return "";
    id = from62(code + 1);
    if (id < FIRST
        || id - FIRST >= (unsigned)s->n)
        return "";
    return s->url[id - FIRST];
}

void sh_free(Shortener *s)
{
    int i;
    for (i = 0; i < s->n; i++)
        free(s->url[i]);
    free(s->url);
}

int main(void)
{
    Shortener s;
    char a[32], b[32], c[32];
    sh_init(&s);
    sh_encode(&s,
        "https://blog.jyotiprakash.org/hashing", a);
    printf("encode blog -> %s\n", a);
    sh_encode(&s,
        "https://strux.jyotiprakash.org/#topic=oa-linear-insert", b);
    printf("encode strux -> %s\n", b);
    sh_encode(&s, "https://see.jyotiprakash.org/", c);
    printf("encode see -> %s\n", c);
    printf("decode %s -> %s\n", b, sh_decode(&s, b));
    printf("decode %s -> %s\n", a, sh_decode(&s, a));
    printf("decode %s -> %s\n", c, sh_decode(&s, c));
    printf("decode http://s.ly/zzzz -> \"%s\"\n",
           sh_decode(&s, "http://s.ly/zzzz"));
    sh_free(&s);
    return 0;
}
```

</details>

```text id="lc535-out" output-of="shorturl.c"
encode blog -> http://s.ly/4c92
encode strux -> http://s.ly/4c93
encode see -> http://s.ly/4c94
decode http://s.ly/4c93 -> https://strux.jyotiprakash.org/#topic=oa-linear-insert
decode http://s.ly/4c92 -> https://blog.jyotiprakash.org/hashing
decode http://s.ly/4c94 -> https://see.jyotiprakash.org/
decode http://s.ly/zzzz -> ""
```

<SeeLink src="verify/see/shorturl.c" output="lc535-out" label="Step through this in See" />

### Trace on our example {#lc535-trace}

The first URL gets the number $1000000 + 0$. Repeated division by 62 gives the quotient 16129 and the remainder 2, then the quotient 260 and the remainder 9, then the quotient 4 and the remainder 12, and finally the quotient 0 and the remainder 4. The digits 2, 9, 12 and 4 are written in this order, and read from the back they are 4, 12, 9 and 2, which is the code `4c92`. The second URL has the number 1000001. Only the first remainder changes, to 3, and the code is `4c93`. The third URL has the number 1000002 and the code `4c94`.

Decoding `4c93` goes the other way. The digit 4 gives 4, the digit c is 12 and gives $4 \cdot 62 + 12 = 260$, the digit 9 gives $260 \cdot 62 + 9 = 16129$, and the digit 3 gives $16129 \cdot 62 + 3 = 1000001$. Subtracting 1000000 leaves the index 1, which is the Strux address. The codes `4c92` and `4c94` lead to the indexes 0 and 2 in the same way.

The code `zzzz` has four digits that each equal 35, and the running numbers are 35, 2205, 136745 and 8478225. The last number lies far above the range 1000000 to 1000002 of the stored URLs, so `sh_decode` returns an empty string.

<details><summary>Trace of the run</summary>

```text id="lc535-trace" output-of="shorturl_trace.c"
sh_init: empty array, the first id will be 1000000
encode(https://blog.jyotiprakash.org/hashing): id = 1000000 + 0 = 1000000; 1000000 / 62 = 16129 r 2 -> '2', 16129 / 62 = 260 r 9 -> '9', 260 / 62 = 4 r 12 -> 'c', 4 / 62 = 0 r 4 -> '4'; digits read back to front: 4c92 -> http://s.ly/4c92
  url[]: [0]https://blog.jyotiprakash.org/hashing  n=1
encode(https://strux.jyotiprakash.org/#topic=oa-linear-insert): id = 1000000 + 1 = 1000001; 1000001 / 62 = 16129 r 3 -> '3', 16129 / 62 = 260 r 9 -> '9', 260 / 62 = 4 r 12 -> 'c', 4 / 62 = 0 r 4 -> '4'; digits read back to front: 4c93 -> http://s.ly/4c93
  url[]: [0]https://blog.jyotiprakash.org/hashing [1]https://strux.jyotiprakash.org/#topic=oa-linear-insert  n=2
encode(https://see.jyotiprakash.org/): id = 1000000 + 2 = 1000002; 1000002 / 62 = 16129 r 4 -> '4', 16129 / 62 = 260 r 9 -> '9', 260 / 62 = 4 r 12 -> 'c', 4 / 62 = 0 r 4 -> '4'; digits read back to front: 4c94 -> http://s.ly/4c94
  url[]: [0]https://blog.jyotiprakash.org/hashing [1]https://strux.jyotiprakash.org/#topic=oa-linear-insert [2]https://see.jyotiprakash.org/  n=3
decode(http://s.ly/4c93): code 4c93: '4' = 4 -> 4, 'c' = 12 -> 260, '9' = 9 -> 16129, '3' = 3 -> 1000001; index 1000001 - 1000000 = 1 -> https://strux.jyotiprakash.org/#topic=oa-linear-insert
decode(http://s.ly/4c92): code 4c92: '4' = 4 -> 4, 'c' = 12 -> 260, '9' = 9 -> 16129, '2' = 2 -> 1000000; index 1000000 - 1000000 = 0 -> https://blog.jyotiprakash.org/hashing
decode(http://s.ly/4c94): code 4c94: '4' = 4 -> 4, 'c' = 12 -> 260, '9' = 9 -> 16129, '4' = 4 -> 1000002; index 1000002 - 1000000 = 2 -> https://see.jyotiprakash.org/
decode(http://s.ly/zzzz): code zzzz: 'z' = 35 -> 35, 'z' = 35 -> 2205, 'z' = 35 -> 136745, 'z' = 35 -> 8478225; 8478225 is outside 0..2: no such code -> ""
```

</details>

### Cost and edge cases {#lc535-cost}

The call `sh_encode` copies the URL, which costs $O(L)$ for a URL of length $L$ and cannot be avoided because the URL must be stored, and then it does at most six divisions. The doubling of the pointer array adds $O(1)$ per call on average. The call `sh_decode` converts at most six digits and indexes the array, so it takes constant time and returns a pointer without copying. The memory is the total length of the stored URLs plus the pointer array. The brute force needs $O(N)$ per call for its scans, and it draws again whenever a random code is already in use.

Edge cases:

- A URL of one character, such as `x`, gets the first code `4c92`, and decoding returns `x`.
- The same URL encoded three times gets three different codes. The statement allows this, and a table from URL to number would return the old code instead.
- Two URLs that differ only in the last character get neighbouring codes.
- A URL that looks like a short URL, such as `http://s.ly/4c92`, is stored like any other address and has its own code.
- The code `4c91` is one below the first number, the empty code gives the number 0, and `4c9!` contains a character that is no digit. All three, like `zzzz`, decode to an empty string.

> [!NOTE] Interview corner
> **What to say aloud.** A counter is the key. The $n$-th URL gets the number $n$, written in base 62 so that the code has four to six characters. Decoding turns the code back into the number and indexes an array. After the URL is copied, both operations take constant time, and no two codes can collide because the counter never repeats.
>
> **Usual follow-ups.**
> - The same long URL twice: add a hash table from URL to number and return the old code. The [hashing chapter](/hashing) shows the table.
> - Random codes instead of a counter: a counter reveals how many links exist and lets people enumerate them. Random codes need a hash set of used codes and a retry loop, which is the idea of the brute force with an $O(1)$ expected lookup. There are $62^6$, about $5.7 \times 10^{10}$, six-character codes, so clashes are rare.
> - Custom aliases: a table from alias to number.
> - Expiry of links: keep the numbers in a list ordered by expiry time.
> - Many machines: give each machine its own range of numbers.
> - Why 62 and not 64: the digits 0 to 9, a to z and A to Z are safe in a URL, and the extra two digits of base 64 are not.
>
> **Classic mistakes.**
> - Writing the digits least significant first and forgetting to reverse them, so that `4c92` comes out as `29c4` and the decoder reads a different number.
> - Mixing up a digit's value with its character. The value is its position in the digit table.
> - Using 61 or 63 as the base in one of the two functions.
> - Decoding without a range test, so that a made-up code indexes outside the array.
> - Storing only the code and searching for it, which is the $O(N)$ brute force.
> - A buffer too small for the prefix plus six digits.

<Quiz id="q3" />

<Quiz id="q4" />

## One key, two kinds {#keys}

Both designs answer the question "where is the thing with this key" and both avoid scanning. The file system has keys that arrive from outside, the paths, so it needs a hash table to turn a string into a place. The link service chooses its keys, so it can choose them to be array indexes, and then the table is unnecessary. A designer who is free to choose the key should ask whether it can be a position, and a designer who is not should ask what the cheapest table for the operations is.

As a last exercise, make `sh_encode` return the old code when the same URL is encoded twice. The table from the first problem is almost what is needed: use the long URL as the key and store the number as the value. Decide what happens to `decode`, which still needs the array, and how the extra table changes the memory.

<Quiz id="q5" />
