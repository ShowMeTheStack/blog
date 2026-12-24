---
title: "Segment and Fenwick Trees 3: Placing Blocks with Range Queries"
slug: "segment-and-fenwick-trees-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Answers online queries on a road with posts: can a plank of a given length fit before position x? A Fenwick tree of counts finds the neighbouring posts and a maximum segment tree keeps the biggest gap, so each command costs O(log n)."
tags: [data-structures, algorithms, interview-problems, segment-and-fenwick-trees, c]
series: "Data Structures and Algorithms"
series_order: 113
teaches: [lc3161-block-placement-queries]
mentions: [range-query-problem]
prerequisites: [segment-trees-and-fenwick-trees, segment-and-fenwick-trees-problems-2]
merged_from: []
---

The previous chapter used a Fenwick tree as a counting device. This chapter uses two trees together, each doing the job it is best at. A Fenwick tree of counts, from the [Fenwick section](/segment-trees-and-fenwick-trees#fenwick-tree), tells us how many items lie at or before a position. A segment tree that stores maximums, from the [segment tree section](/segment-trees-and-fenwick-trees#segment-tree), changes one value and reports the maximum over a range, each in logarithmic time. The problem mixes updates and questions, so a plain array or a prefix array cannot serve it, and the two trees are what make it fast. The earlier problems of this series are in [the previous chapter](/segment-and-fenwick-trees-problems-2).

There is one problem, a hard one: a road that gets posts one at a time, and questions about whether a plank of a given length fits.

## Planks between posts on a road {#lc3161}

Practise it on LeetCode: 3161. Block Placement Queries.

A straight road has positions $0, 1, 2, \dots, m$. At the start it has no posts. Commands arrive one at a time, and there are two kinds.

- `post x` puts a post at position $x$, where $1 \le x \le m$ and no post stood there before.
- `ask x len` asks whether a plank of length `len` can lie on the road somewhere between position 0 and position $x$, with no post strictly inside the plank. The plank may touch a post at either end. It may not stick out beyond $x$ or before 0.

Every `ask` is answered with yes or no, and the answer reflects the posts placed so far. We assume $m \le 50000$ and at most 100000 commands.

Our example has $m = 15$ and these eight commands.

| command | what it is | answer |
|---|---|---|
| 1 | post 5 | |
| 2 | ask 12, plank 6 | yes |
| 3 | post 10 | |
| 4 | ask 12, plank 6 | no |
| 5 | post 8 | |
| 6 | ask 15, plank 5 | yes |
| 7 | ask 9, plank 6 | no |
| 8 | ask 7, plank 5 | yes |

Check command 2 by hand. Only one post stands, at 5, so the road up to 12 is cut into the stretch 0 to 5 of length 5 and the stretch 5 to 12 of length 7. The plank of length 6 fits into the second stretch, so the answer is yes. After the post at 10 is added, command 4 asks the same question. The stretches up to 12 are now 0 to 5 (length 5), 5 to 10 (length 5) and 10 to 12 (length 2), and none of them holds a plank of length 6, so the answer is no.

### Brute force {#lc3161-brute}

Keep one flag per position. A `post` sets a flag. An `ask` walks the positions $1, 2, \dots, x$, remembers the last post it has seen, and keeps the longest stretch between consecutive posts. At the end it also looks at the open stretch from the last post to $x$. The answer is yes when the longest stretch is at least `len`.

A `post` costs one step, but an `ask` costs up to $m$ steps. With 100000 commands that are asks and $m = 50000$, the total is $100000 \cdot 50000 = 5 \cdot 10^9$ steps, which is far too slow. The brute force is useful as a reference, and it is the program that checks the fast one on small cases.

<details><summary>Brute force program</summary>

```c title="place_blocks_brute.c"
#include <stdio.h>

#define BMAXP 50000

static int post[BMAXP + 1];

/* Same questions, the slow way: keep a flag per
   position and walk 0..x for every ask. */
int place_blocks_brute(int maxpos, int q, const int t[],
                       const int x[], const int len[],
                       int ans[])
{
    int i, pos, last, best, asks = 0;
    for (pos = 0; pos <= maxpos; pos++)
        post[pos] = 0;
    for (i = 0; i < q; i++) {
        if (t[i] == 1) {
            post[x[i]] = 1;
        } else {
            last = 0;
            best = 0;
            for (pos = 1; pos <= x[i]; pos++)
                if (post[pos]) {
                    if (pos - last > best)
                        best = pos - last;
                    last = pos;
                }
            if (x[i] - last > best)
                best = x[i] - last;
            ans[asks++] = best >= len[i];
        }
    }
    return asks;
}

int main(void)
{
    int t[] = {1, 2, 1, 2, 1, 2, 2, 2};
    int x[] = {5, 12, 10, 12, 8, 15, 9, 7};
    int len[] = {0, 6, 0, 6, 0, 5, 6, 5};
    int ans[8], k, i;
    k = place_blocks_brute(15, 8, t, x, len, ans);
    for (i = 0; i < k; i++)
        printf("%s\n", ans[i] ? "yes" : "no");
    return 0;
}
```

```text output-of="place_blocks_brute.c"
yes
no
yes
no
yes
```

</details>

### The key observation {#lc3161-idea}

The posts cut the road into stretches, which we call gaps. An `ask x len` is a question about the gaps between 0 and $x$, so the data structure should store the gaps and be able to give their maximum quickly.

**Store each gap at the post on its right.** Let $\text{gap}[p]$ be $p$ minus the previous post, where the previous post is 0 if there is none, and let $\text{gap}[i] = 0$ for positions without a post. Now take an `ask x len` and let $p$ be the last post at position $x$ or before it, with $p = 0$ if there is no such post. The gaps that lie completely inside $[0, x]$ are exactly the entries $\text{gap}[0..p]$. The only other stretch is the open end from $p$ to $x$, of length $x - p$. So

$$\text{answer is yes} \iff \max\bigl(\max \text{gap}[0..p],\; x - p\bigr) \ge \text{len}.$$

The range maximum is a query for a segment tree. What remains is to find $p$ and to keep the gap entries correct as posts arrive.

**A new post changes exactly two entries.** Suppose a post arrives at $x$. Let $p$ be the nearest post to its left (0 if none) and $\text{nxt}$ the nearest post to its right, if there is one. The stretch from $p$ to $\text{nxt}$ is split into two. The new post gets $\text{gap}[x] = x - p$. The right neighbour used to have $\text{gap}[\text{nxt}] = \text{nxt} - p$, and it becomes $\text{nxt} - x$. No other entry changes, so there are at most two point updates and nothing is rebuilt.

**Finding the neighbours with a Fenwick tree of counts.** Keep a Fenwick tree with a 1 at every position that holds a post. Two operations on it give what we need.

- $\text{prefix}(v)$ is the number of posts at positions $1..v$.
- $\text{kth}(k)$ is the position of the $k$-th post from the left. It uses the walk down the powers of two that the [last Fenwick section](/segment-trees-and-fenwick-trees#fenwick-build) mentions. Start at position 0 and try the steps 8, 4, 2, 1 (for a tree of 15 positions). At each step, if the tree entry at the new position is below $k$, move there and subtract that entry from $k$. After the last step, the answer is one position further. This takes $O(\log m)$ steps, like `prefix`.

For a new post at $x$, let $c = \text{prefix}(x - 1)$ be the number of posts to its left. Then $p = \text{kth}(c)$ when $c > 0$, and the right neighbour is $\text{kth}(c + 1)$ when $c$ is less than the number of posts so far. For an `ask`, let $c = \text{prefix}(x)$, and the last post at or before $x$ is $\text{kth}(c)$ when $c > 0$.

Each command therefore uses a few logarithmic operations on the two trees. For 100000 commands that is about $10^7$ steps instead of $5 \cdot 10^9$.

<Quiz id="q1" />

### The solution in C {#lc3161-code}

The program keeps two arrays. `cnt` is the Fenwick tree of post counts, with `add(p)` to record a post and `prefix(p)` and `kth(k)` as described above. `seg` is a maximum segment tree over the positions $0..m$, stored in an array with the leaf of position $i$ at `seg[n1 + i]`, where `n1` is $m + 1$. The call `seg_set(i, v)` writes `v` into the leaf of position $i$ and recomputes the maximum of every parent on the way up, and `seg_max(l, r)` combines the nodes that cover the positions $l..r$. These helpers are in the full program below, and the function that uses them is `place_blocks`. Its first half handles `post`.

```c id="lc3161-core"
/* Road positions 0..maxpos. Command i is
   t[i] = 1: put a post at x[i] (not used yet), or
   t[i] = 2: can a plank of length len[i] lie
   inside 0..x[i], touching posts allowed but
   no post strictly inside it?
   Writes 1 or 0 per ask into ans, returns the
   number of asks. maxpos <= 50000. */
int place_blocks(int maxpos, int q, const int t[],
                 const int x[], const int len[],
                 int ans[])
{
    int i, c, p, nxt, posts = 0, asks = 0;
    start(maxpos);
    for (i = 0; i < q; i++) {
        if (t[i] == 1) {
            c = prefix(x[i] - 1);
            p = c > 0 ? kth(c) : 0;
            if (c < posts) {
                nxt = kth(c + 1);
                seg_set(nxt, nxt - x[i]);
            }
            seg_set(x[i], x[i] - p);
            add(x[i]);
            posts++;
```

In a `post` command the variable `c` counts the posts to the left of $x$, and `p` is the left neighbour. When `c < posts`, some post lies to the right, and `nxt` is the nearest one. Its gap shrinks, so `seg_set(nxt, nxt - x[i])` is the first update. The second update, `seg_set(x[i], x[i] - p)`, gives the new post its gap. Only after that does `add(x[i])` record the post in the Fenwick tree, so that `prefix(x[i] - 1)` above never counts the new post itself.

The second half answers an `ask`.

```c id="lc3161-core-b"
        } else {
            c = prefix(x[i]);
            p = c > 0 ? kth(c) : 0;
            ans[asks++] = max2(seg_max(0, p),
                               x[i] - p) >= len[i];
        }
    }
    return asks;
}
```

<details><summary>Full program</summary>

```c title="place_blocks.c"
#include <stdio.h>

#define MAXP 50000

/* Fenwick: posts by position */
static int cnt[MAXP + 1];
/* max tree: gap before a post */
static int seg[2 * (MAXP + 1)];
/* leaves 0..maxpos, power of 2 */
static int n1, top;

static int max2(int a, int b)
{
    return a > b ? a : b;
}

static void start(int maxpos)
{
    int i;
    n1 = maxpos + 1;
    for (i = 0; i <= maxpos; i++)
        cnt[i] = 0;
    for (i = 0; i < 2 * n1; i++)
        seg[i] = 0;
    top = 1;
    while (top * 2 <= maxpos)
        top *= 2;
}

/* a post at position p */
static void add(int p)
{
    while (p <= n1 - 1) {
        cnt[p]++;
        p += p & -p;
    }
}

/* posts at positions 1..p */
static int prefix(int p)
{
    int c = 0;
    while (p > 0) {
        c += cnt[p];
        p -= p & -p;
    }
    return c;
}

/* position of the k-th post */
static int kth(int k)
{
    int pos = 0, step;
    for (step = top; step > 0; step /= 2)
        if (pos + step < n1 &&
            cnt[pos + step] < k) {
            pos += step;
            k -= cnt[pos];
        }
    return pos + 1;
}

static void seg_set(int i, int v)
{
    i += n1;
    seg[i] = v;
    for (i /= 2; i >= 1; i /= 2)
        seg[i] = max2(seg[2 * i], seg[2 * i + 1]);
}

/* positions l..r */
static int seg_max(int l, int r)
{
    int best = 0;
    l += n1;
    r += n1 + 1;
    for (; l < r; l /= 2, r /= 2) {
        if (l & 1)
            best = max2(best, seg[l++]);
        if (r & 1)
            best = max2(best, seg[--r]);
    }
    return best;
}

/* Road positions 0..maxpos. Command i is
   t[i] = 1: put a post at x[i] (not used yet), or
   t[i] = 2: can a plank of length len[i] lie
   inside 0..x[i], touching posts allowed but
   no post strictly inside it?
   Writes 1 or 0 per ask into ans, returns the
   number of asks. maxpos <= 50000. */
int place_blocks(int maxpos, int q, const int t[],
                 const int x[], const int len[],
                 int ans[])
{
    int i, c, p, nxt, posts = 0, asks = 0;
    start(maxpos);
    for (i = 0; i < q; i++) {
        if (t[i] == 1) {
            c = prefix(x[i] - 1);
            p = c > 0 ? kth(c) : 0;
            if (c < posts) {
                nxt = kth(c + 1);
                seg_set(nxt, nxt - x[i]);
            }
            seg_set(x[i], x[i] - p);
            add(x[i]);
            posts++;
        } else {
            c = prefix(x[i]);
            p = c > 0 ? kth(c) : 0;
            ans[asks++] = max2(seg_max(0, p),
                               x[i] - p) >= len[i];
        }
    }
    return asks;
}

int main(void)
{
    int t[] = {1, 2, 1, 2, 1, 2, 2, 2};
    int x[] = {5, 12, 10, 12, 8, 15, 9, 7};
    int len[] = {0, 6, 0, 6, 0, 5, 6, 5};
    int ans[8], k, i;
    k = place_blocks(15, 8, t, x, len, ans);
    for (i = 0; i < k; i++)
        printf("%s\n", ans[i] ? "yes" : "no");
    return 0;
}
```

</details>

```text id="lc3161-out" output-of="place_blocks.c"
yes
no
yes
no
yes
```

In an `ask`, `c = prefix(x[i])` counts the posts at or before $x$, and `p` is the last of them. The expression `seg_max(0, p)` is the biggest closed gap, `x[i] - p` is the open end, and comparing the larger of the two with `len[i]` gives the answer, 1 for yes and 0 for no. The comparison uses `>=`, because a plank may touch the posts at its ends. On our example the program prints yes, no, yes, no, yes for the five asks, which matches the table.

<SeeLink src="verify/see/place_blocks.c" output="lc3161-out" label="Step through this in See" />

<Quiz id="q2" />

### Trace on our example {#lc3161-trace}

The tree has $m + 1 = 16$ leaves, so it is a perfect binary tree. The root is `seg[1]`, its children are `seg[2]` and `seg[3]`, and the leaf of position $i$ is `seg[16 + i]`. The parent of node $j$ is $j / 2$.

**Command 1, post 5.** No post is to the left, so $c = 0$ and $p = 0$, and no post is to the right. The new gap is $5 - 0 = 5$. The leaf of position 5 is `seg[21]`, which becomes 5, and its parents `seg[10]`, `seg[5]`, `seg[2]` and `seg[1]` become 5 as well.

**Command 2, ask 12 with plank 6.** Here $c = 1$ and the last post is $p = 5$. The biggest gap in $0..5$ is 5, and the open end is $12 - 5 = 7$. The best is 7, which is at least 6, so the answer is yes.

**Command 3, post 10.** One post is to the left, at 5, so the new gap is $10 - 5 = 5$.

**Command 4, ask 12 with plank 6.** Now $c = 2$ and $p = 10$. The biggest gap in $0..10$ is 5, and the open end is $12 - 10 = 2$. The best is 5, below 6, so the answer is no.

**Command 5, post 8.** This is the command that changes two entries. The left neighbour is 5, because $c = 1$, and the right neighbour is the post at 10. The gap of 10 shrinks from 5 to $10 - 8 = 2$, and the new post gets $8 - 5 = 3$. The gap array is now $5, 3, 2$ at the positions 5, 8, 10. The maximum of the whole tree is still 5, since the gap at position 5 is untouched.

**Command 6, ask 15 with plank 5.** Three posts are at or before 15, so $c = 3$ and $p = 10$. The biggest gap in $0..10$ is 5, and the open end is $15 - 10 = 5$. The best is 5, which is at least 5, so the answer is yes. Here the plank touches the post at 10 and the road end at 15.

**Command 7, ask 9 with plank 6.** Two posts are at or before 9, at 5 and 8, so $p = 8$. The biggest gap in $0..8$ is 5, and the open end is $9 - 8 = 1$. The best is 5, below 6, so the answer is no. The gap of 2 at position 10 is not looked at, because the range stops at $p$.

**Command 8, ask 7 with plank 5.** One post is at or before 7, so $p = 5$. The biggest gap in $0..5$ is 5, which equals the plank length, so the answer is yes. The post at 8 lies beyond $x = 7$ and plays no part.

The run below prints every one of these values.

<details><summary>Trace of the run</summary>

```text id="lc3161-trace" output-of="place_blocks_trace.c"
n1 = 16 leaves, top = 8
command 1: post at 5
   posts below 5: c = 0, before = 0
   no post after 5
   gap at 5 = 5 - 0 = 5
   Fenwick cnt[1..15]: 0 0 0 0 1 1 0 1 0 0 0 0 0 0 0
   gap at each position 0..15: 0 0 0 0 0 5 0 0 0 0 0 0 0 0 0 0
   max tree seg[1..31]: 5 5 0 0 5 0 0 0 0 5 0 0 0 0 0 0 0 0 0 0 5 0 0 0 0 0 0 0 0 0 0
command 2: ask x = 12, length 6
   posts up to 12: c = 1, last post p = 5
   biggest gap in 0..5 = 5, open end 12 - 5 = 7, best = 7, answer yes
command 3: post at 10
   posts below 10: c = 1, before = 5
   no post after 10
   gap at 10 = 10 - 5 = 5
   Fenwick cnt[1..15]: 0 0 0 0 1 1 0 1 0 1 0 1 0 0 0
   gap at each position 0..15: 0 0 0 0 0 5 0 0 0 0 5 0 0 0 0 0
   max tree seg[1..31]: 5 5 5 0 5 5 0 0 0 5 0 0 5 0 0 0 0 0 0 0 5 0 0 0 0 5 0 0 0 0 0
command 4: ask x = 12, length 6
   posts up to 12: c = 2, last post p = 10
   biggest gap in 0..10 = 5, open end 12 - 10 = 2, best = 5, answer no
command 5: post at 8
   posts below 8: c = 1, before = 5
   next post = 10: its gap becomes 10 - 8 = 2
   gap at 8 = 8 - 5 = 3
   Fenwick cnt[1..15]: 0 0 0 0 1 1 0 2 0 1 0 1 0 0 0
   gap at each position 0..15: 0 0 0 0 0 5 0 0 3 0 2 0 0 0 0 0
   max tree seg[1..31]: 5 5 3 0 5 3 0 0 0 5 0 3 2 0 0 0 0 0 0 0 5 0 0 3 0 2 0 0 0 0 0
command 6: ask x = 15, length 5
   posts up to 15: c = 3, last post p = 10
   biggest gap in 0..10 = 5, open end 15 - 10 = 5, best = 5, answer yes
command 7: ask x = 9, length 6
   posts up to 9: c = 2, last post p = 8
   biggest gap in 0..8 = 5, open end 9 - 8 = 1, best = 5, answer no
command 8: ask x = 7, length 5
   posts up to 7: c = 1, last post p = 5
   biggest gap in 0..5 = 5, open end 7 - 5 = 2, best = 5, answer yes
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc3161-cost}

**Time.** Every Fenwick operation walks at most $\lceil \log_2 50000 \rceil = 16$ positions, because each step of `add`, `prefix` or `kth` moves by a power of two. The segment tree climbs at most 16 levels in `seg_set`, and `seg_max` visits at most two nodes per level, so at most 32 nodes. A `post` makes one `prefix`, up to two `kth` calls, up to two `seg_set` calls and one `add`, which is about $6 \cdot 16 = 96$, or roughly 100 steps. An `ask` makes one `prefix`, one `kth` and one `seg_max`, about 70 steps. For 100000 commands the total is about $10^7$ steps, compared with $5 \cdot 10^9$ for the brute force. In terms of $q$ commands on a road of length $m$ the cost is $O(q \log m)$.

**Space.** The Fenwick array has $m + 1$ entries and the segment tree has $2(m + 1)$, so the space is $O(m)$.

**Edge cases.** The table lists small commands whose answers follow from the rule.

| commands, with $m = 15$ | answers | why |
|---|---|---|
| ask 5 5 | yes | no posts yet, and the open end is $5 - 0 = 5$ |
| ask 5 6 | no | a plank longer than $x$ never fits |
| post 1, ask 1 1 | yes | the plank from 0 to 1 touches the post at 1 |
| post 4, ask 4 4, ask 5 2 | yes, yes | the plank may end exactly at a post |
| post 3, post 7, ask 7 4, ask 7 5 | yes, no | the gaps are 3 and 4, so a plank of 4 fits and one of 5 does not |
| post 2, post 4, post 6, ask 6 2, ask 6 3 | yes, no | three equal gaps of 2 |

Position 0 never holds a post, so $\text{gap}[0] = 0$, and `seg_max(0, p)` with $p = 0$ correctly returns 0. All arithmetic is on numbers up to 50000, so nothing comes near the limit of an `int`.

> [!NOTE] Interview corner
> **Say aloud.** "The posts cut the road into gaps. I store each gap at the post on its right. An ask is the biggest gap among the entries up to the last post at or before $x$, or the open end from that post to $x$. A new post changes two entries: its own and its right neighbour's. I find the neighbours with a Fenwick tree of counts and keep the biggest gap with a maximum segment tree, so each command takes $O(\log m)$."
>
> **Follow-ups.**
> 1. *Can it be done offline?* Yes. Read all commands first, start from the road with all its posts, and process the commands backwards. Removing a post merges two gaps, which a linked list does in $O(1)$, and the answers come out in reverse order. The questions still need a maximum gap over a range of positions, so the offline version needs a range structure as well, and it saves only the Fenwick tree.
> 2. *What if posts can also be removed?* Removing a post at $x$ sets $\text{gap}[x]$ to 0 and sets the gap of the right neighbour to its distance from the left neighbour. That is two point updates again.
> 3. *What if $m$ is $10^9$?* Collect all positions that appear in `post` commands, sort them and use ranks as indices, or use a segment tree that creates nodes only when they are touched.
> 4. *Can the Fenwick tree be dropped?* Yes. Let each segment tree node also store the largest position that holds a post in its range, and descend to find the last post at or before $x$. That is one tree instead of two, with a bit more code in each node.
>
> **Classic mistakes.**
> - Storing the gap at the left post, which makes the range of the query awkward.
> - Forgetting to shrink the gap of the right neighbour. The answers then stay too optimistic, and a random test finds it quickly.
> - Leaving out the open end $x - p$, so that a plank lying after the last post is never found.
> - Using `>` instead of `>=`. The plank may touch posts, so equal length counts.
> - Calling `prefix(x)` instead of `prefix(x - 1)` on a `post`, which counts the new post.

<Quiz id="q4" />

## Gaps in one tree, neighbours in another {#wrap}

The road is cut into gaps by the posts. Storing each gap at the post on its right turns an `ask` into one range maximum plus the open end, and turns a `post` into two point updates. A Fenwick tree of counts supplies the neighbouring posts through `prefix` and `kth`, and a maximum segment tree keeps the gaps. Each command takes $O(\log m)$ time, and the memory is $O(m)$.

The pattern to remember is the pairing. When a question needs both "who is next to this position" and "what is the extreme value over a range of positions", the first part is an order-statistics query on a counting tree, and the second is a range query on a value tree. Try the variation with removal of posts as practice.

<Quiz id="q5" />
