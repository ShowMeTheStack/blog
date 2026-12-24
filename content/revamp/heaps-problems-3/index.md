---
title: "Heaps 3: Most Frequent Words and Smallest Pair Sums"
slug: "heaps-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two heap problems where the heap stays small: the k most frequent words, with ties broken alphabetically, and the k smallest sums of one number from each of two sorted lists."
tags: [data-structures, algorithms, interview-problems, heaps, c]
series: "Data Structures and Algorithms"
series_order: 95
teaches: [lc692-top-k-frequent-words, lc373-find-k-pairs-with-smallest-sums]
mentions: [top-k-with-min-heap, k-way-merge, median-with-two-heaps]
prerequisites: [heaps-priority-queues-and-heapsort, heaps-problems-2]
merged_from: []
---

A heap keeps the smallest (or largest) key of a changing collection at its root, and inserting a key or removing the root costs $O(\log s)$ for a heap of $s$ keys. The chapter on [heaps and priority queues](/heaps-priority-queues-and-heapsort#patterns) showed how a heap of size $k$ keeps the $k$ largest keys of a stream, and the [previous problem chapter](/heaps-problems-2) used it for the $k$-th largest element and the points nearest the origin. In both problems the heap held plain numbers, and the comparison was the ordinary `<`.

This chapter changes two things. The heap now holds small records, and the comparison between two records is a rule we write ourselves. The first problem finds the $k$ most frequent words in a list, where the heap keeps a word together with its count and the rule decides which of two words is weaker. The second finds the $k$ smallest sums that take one number from each of two sorted lists, where the heap keeps a sum together with the row and the column it came from, and works like [merging sorted lists](/heaps-priority-queues-and-heapsort#k-way-merge).

## The k most common words {#lc692}

Practise it on LeetCode: 692. Top K Frequent Words.

A juice stall wrote down 12 orders: fig, kiwi, mango, apple, kiwi, mango, kiwi, apple, date, mango, apple, fig. Given the list of words and a number $k$, return the $k$ words that occur most often, the most frequent first. When two words occur equally often, the one that comes first in the dictionary comes first. When there are fewer than $k$ different words, return all of them.

Counting the orders gives fig 2, kiwi 3, mango 3, apple 3 and date 1, which is 5 different words. For $k = 2$ the answer is apple, kiwi. Three words occur 3 times, and the dictionary order lets apple and kiwi through and leaves mango out. For $k = 5$ the answer is apple, kiwi, mango, fig, date, where the count decides first, so fig with 2 comes before date with 1.

### Brute force {#lc692-brute}

Count every word by comparing it with all the words of the list. For the word at position `i`, a second loop runs over the whole list and adds 1 for every equal word, and a third loop marks the position as used when the same word appeared earlier, so that each different word is a candidate once. Then the program picks the best remaining candidate $k$ times, with a scan over the candidates each time, writing it to the answer and marking it used.

The counting alone compares every word with every other word, which is $n^2$ comparisons of strings for $n$ words, and the picking adds $k \cdot n$ more. With $n = 100{,}000$ words the counting is $10^{10}$ comparisons. A common improvement counts with a table and sorts all the different words by count and then by alphabet. That is better, but it sorts all $m$ different words in $O(m \log m)$ time to keep only $k$ of them.

<details><summary>Brute force program</summary>

```c title="top_words_brute.c"
/* brute force: count every word by scanning the whole list,
   then pick the best remaining word k times by another scan */
#include <stdio.h>
#include <string.h>

#define MAXN 64

/* 1 if w (count cw) ranks before v (count cv) */
static int better(const char *w, int cw,
                  const char *v, int cv)
{
    if (cw != cv)
        return cw > cv;
    return strcmp(w, v) < 0;
}

int top_words_brute(const char *words[], int n,
                    int k, const char *out[])
{
    int count[MAXN], used[MAXN];
    int i, j, got = 0, best;

    for (i = 0; i < n; i++) {
        count[i] = 0;
        used[i] = 0;
        for (j = 0; j < n; j++)
            if (strcmp(words[i], words[j]) == 0)
                count[i]++;
        for (j = 0; j < i; j++)  /* a repeat: skip */
            if (strcmp(words[i], words[j]) == 0)
                used[i] = 1;
    }
    while (got < k) {
        best = -1;
        for (i = 0; i < n; i++)
            if (!used[i] && (best < 0 ||
                better(words[i], count[i],
                       words[best], count[best])))
                best = i;
        if (best < 0)
            break;
        used[best] = 1;
        out[got++] = words[best];
    }
    return got;
}

int main(void)
{
    const char *words[] = {"fig", "kiwi", "mango", "apple",
                           "kiwi", "mango", "kiwi", "apple",
                           "date", "mango", "apple", "fig"};
    const char *out[MAXN];
    int n = 12, got, i, k;

    for (k = 2; k <= 5; k += 3) {
        got = top_words_brute(words, n, k, out);
        printf("k = %d:", k);
        for (i = 0; i < got; i++)
            printf(" %s", out[i]);
        printf("\n");
    }
    return 0;
}
```

```text output-of="top_words_brute.c"
k = 2: apple kiwi
k = 5: apple kiwi mango fig date
```

</details>

### The key observation {#lc692-idea}

Counting is unavoidable, but it can be done in one pass with a hash table: each word is looked up, and its counter grows by 1. After that there are $m$ different words with their counts, and only the $k$ best of them are needed. Sorting all $m$ of them does more work than the question asks for.

The tool for "the $k$ best of many" is the heap from the chapter on [heaps](/heaps-priority-queues-and-heapsort#top-k): a min-heap of at most $k$ records, whose root is the weakest record kept so far. A new record is compared with the root only. If the heap has a free place the record goes in. If the record is stronger than the root, it replaces the root and sinks to its place. Otherwise it is skipped. When all records have been seen, the heap holds exactly the $k$ winners.

The one subtle point is what "weaker" means. The answer lists the most frequent words first, with ties in alphabetical order. A word is therefore weaker when it has fewer uses, or when it has the same number of uses and comes later in the dictionary. The heap has to evict the word that does not belong in the answer, so the heap order is the reverse of the answer order. In our example kiwi 3 is weaker than apple 3, because "kiwi" comes after "apple" in the dictionary, and so kiwi would stand behind apple in the answer. The root of the heap is the word that would stand last in the answer built from the words kept so far, and that is the word to give up when a better one arrives.

Popping the root gives the weakest word first. The answer is written from the back: the first pop goes to the last place, and the last pop, which is the strongest word, goes to the first place.

### The solution in C {#lc692-code}

The solution has four helpers and the function that uses them, and the full program below shows all of them. The key part is `top_words`.

The record `struct entry` holds a word and its count. The function `weaker(a, b)` returns 1 when `a` should leave the heap before `b`: it has fewer uses, or the same number of uses and a word that `strcmp` places later. `sift_up` and `sift_down` are the usual routines of a min-heap, except that every `<` has become a call of `weaker`. The function `count_words` hashes each word into a table of slots, follows the probe sequence until it finds the word or an empty slot, and keeps one entry per different word in the order of first appearance. The table has more than twice as many slots as there can be different words, so a probe sequence is short.

In `top_words` the guard `k < 1` returns 0 at once, because the code below it reads `heap[0]`. After counting, the loop over the $m$ entries has three cases. When `size < k` the entry is appended and `sift_up` restores the heap. Otherwise, if the root is weaker than the new entry, the entry overwrites the root and `sift_down` moves it to its place. Otherwise nothing happens. The second loop pops the root `got` times. The root is copied to `out[i]` with `i` counting down from `got - 1` to 0, the last entry of the heap moves to the root, the size shrinks, and `sift_down` repairs the heap. The program prints the answers for $k = 2$ and $k = 5$ and the counts of the words.

```c id="lc692-keep"
/* the k most used words, most used first, ties
   in alphabetical order; returns how many */
int top_words(const char *words[], int n, int k,
              const char *out[])
{
    struct entry ent[MAXW], heap[MAXW];
    int m, i, size = 0, got;

    if (k < 1)
        return 0;
    m = count_words(words, n, ent);
    for (i = 0; i < m; i++) {
        if (size < k) {
            heap[size] = ent[i];
            sift_up(heap, size);
            size++;
        } else if (weaker(&heap[0], &ent[i])) {
            heap[0] = ent[i];
            sift_down(heap, size, 0);
        }
    }
```

The second part pops the root repeatedly and fills `out` from the back.

```c id="lc692-pop"
    got = size;
    for (i = got - 1; i >= 0; i--) {
        out[i] = heap[0].word;
        heap[0] = heap[size - 1];
        size--;
        sift_down(heap, size, 0);
    }
    return got;
}
```

<details><summary>Full program</summary>

```c title="top_words.c"
#include <stdio.h>
#include <string.h>

#define MAXW 64     /* distinct words at most */
#define TAB 128     /* hash slots, over 2 * MAXW */

struct entry {
    const char *word;
    int count;
};

/* 1 if a leaves the heap before b: fewer uses,
   or the same count and later in the alphabet */
static int weaker(const struct entry *a,
                  const struct entry *b)
{
    if (a->count != b->count)
        return a->count < b->count;
    return strcmp(a->word, b->word) > 0;
}

static void swap(struct entry *x, struct entry *y)
{
    struct entry t = *x;
    *x = *y;
    *y = t;
}

/* min-heap by weaker: the root is the weakest */
static void sift_up(struct entry h[], int i)
{
    int p;

    while (i > 0) {
        p = (i - 1) / 2;
        if (!weaker(&h[i], &h[p]))
            break;
        swap(&h[i], &h[p]);
        i = p;
    }
}

static void sift_down(struct entry h[], int n, int i)
{
    int c;

    while (2 * i + 1 < n) {
        c = 2 * i + 1;
        if (c + 1 < n && weaker(&h[c + 1], &h[c]))
            c++;
        if (!weaker(&h[c], &h[i]))
            break;
        swap(&h[i], &h[c]);
        i = c;
    }
}

static unsigned hash(const char *w)
{
    unsigned h = 5381;

    while (*w != '\0')
        h = h * 33 + (unsigned)*w++;
    return h % TAB;
}

/* count the words: ent[] gets one entry per
   distinct word, in order of first appearance;
   returns how many */
static int count_words(const char *words[], int n,
                       struct entry ent[])
{
    int slot[TAB];      /* index in ent, or -1 */
    int i, m = 0;
    unsigned s;

    for (s = 0; s < TAB; s++)
        slot[s] = -1;
    for (i = 0; i < n; i++) {
        s = hash(words[i]);
        while (slot[s] != -1 &&
               strcmp(words[i], ent[slot[s]].word))
            s = (s + 1) % TAB;
        if (slot[s] == -1) {
            slot[s] = m;
            ent[m].word = words[i];
            ent[m].count = 0;
            m++;
        }
        ent[slot[s]].count++;
    }
    return m;
}

/* the k most used words, most used first, ties
   in alphabetical order; returns how many */
int top_words(const char *words[], int n, int k,
              const char *out[])
{
    struct entry ent[MAXW], heap[MAXW];
    int m, i, size = 0, got;

    if (k < 1)
        return 0;
    m = count_words(words, n, ent);
    for (i = 0; i < m; i++) {
        if (size < k) {
            heap[size] = ent[i];
            sift_up(heap, size);
            size++;
        } else if (weaker(&heap[0], &ent[i])) {
            heap[0] = ent[i];
            sift_down(heap, size, 0);
        }
    }
    got = size;
    for (i = got - 1; i >= 0; i--) {
        out[i] = heap[0].word;
        heap[0] = heap[size - 1];
        size--;
        sift_down(heap, size, 0);
    }
    return got;
}

int main(void)
{
    const char *words[] = {"fig", "kiwi", "mango", "apple",
                           "kiwi", "mango", "kiwi", "apple",
                           "date", "mango", "apple", "fig"};
    const char *out[MAXW];
    struct entry ent[MAXW];
    int n = 12, m, got, i, k;

    for (k = 2; k <= 5; k += 3) {
        got = top_words(words, n, k, out);
        printf("k = %d:", k);
        for (i = 0; i < got; i++)
            printf(" %s", out[i]);
        printf("\n");
    }
    m = count_words(words, n, ent);
    printf("counts:");
    for (i = 0; i < m; i++)
        printf(" %s %d", ent[i].word, ent[i].count);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc692-out" output-of="top_words.c"
k = 2: apple kiwi
k = 5: apple kiwi mango fig date
counts: fig 2 kiwi 3 mango 3 apple 3 date 1
```

<SeeLink src="verify/see/top_words.c" output="lc692-out" label="Step through this in See" />

### Trace on our example {#lc692-trace}

The trace is for $k = 2$. The first part counts: the first four words and the ninth word are new and become five entries, and each of the other seven positions finds its word again and adds one to its entry. The counts are fig 2, kiwi 3, mango 3, apple 3 and date 1, in the order of first appearance.

Then the heap, with room for two entries, takes the entries in that order.

1. fig 2: the heap has room, so fig 2 is pushed. The heap is [fig 2].
2. kiwi 3: there is room again, so kiwi 3 is pushed. Fig 2 has fewer uses than kiwi 3, so it stays the root. The heap is [fig 2, kiwi 3].
3. mango 3: the heap is full. The root fig 2 is weaker than mango 3 because 2 is less than 3, so mango 3 replaces it. Sifting down compares the child kiwi 3 with mango 3. The counts are equal, and "kiwi" comes before "mango", so kiwi is not weaker and the sift stops. The heap is [mango 3, kiwi 3].
4. apple 3: the root mango 3 is weaker than apple 3, because the counts are equal and "mango" comes later. Apple 3 replaces it. Sifting down compares the child kiwi 3 with apple 3, and kiwi is weaker because "kiwi" comes later than "apple", so they swap. The heap is [kiwi 3, apple 3].
5. date 1: the root kiwi 3 is not weaker than date 1, so date is skipped.

The third and fourth entries show both halves of the rule: fig left because its count was smaller, and mango left because its word came later in the dictionary. The pops finish the job. The first pop returns kiwi 3 and writes it to `out[1]`, and the second pop returns apple 3 and writes it to `out[0]`, so the answer is apple, kiwi. The word date was never able to enter, and mango was in the heap for one step only.

<details><summary>Trace of the run</summary>

```text id="lc692-trace" output-of="top_words_trace.c"
count the 12 words:
  words[0] = fig: new word, entry 0
  words[1] = kiwi: new word, entry 1
  words[2] = mango: new word, entry 2
  words[3] = apple: new word, entry 3
  words[4] = kiwi: seen before, entry 1
  words[5] = mango: seen before, entry 2
  words[6] = kiwi: seen before, entry 1
  words[7] = apple: seen before, entry 3
  words[8] = date: new word, entry 4
  words[9] = mango: seen before, entry 2
  words[10] = apple: seen before, entry 3
  words[11] = fig: seen before, entry 0
5 distinct words: fig 2 kiwi 3 mango 3 apple 3 date 1
k = 2: a min-heap of at most 2 entries
  fig 2: the heap has room, push
    heap [fig 2]
  kiwi 3: the heap has room, push
    heap [fig 2 kiwi 3]
  mango 3: the root fig 2 is weaker, replace it
    sift down: child kiwi 3 is not weaker than mango 3, stop
    heap [mango 3 kiwi 3]
  apple 3: the root mango 3 is weaker, replace it
    sift down: child kiwi 3 is weaker than apple 3, swap
    heap [kiwi 3 apple 3]
  date 1: not stronger than the root kiwi 3, skip
    heap [kiwi 3 apple 3]
  pop kiwi 3 into out[1]
    heap [apple 3]
  pop apple 3 into out[0]
    heap []
answer k = 2: apple kiwi
```

</details>

### Cost and edge cases {#lc692-cost}

**Time.** Counting reads each of the $n$ words once, hashes it in time proportional to its length $L$, and makes a few expected probes, so it takes $O(nL)$ time. The heap loop looks at each of the $m$ different words once. Each of them costs one comparison with the root, and a replacement adds one sift of at most $\lfloor \log_2 k \rfloor$ levels, so the loop takes $O(m \log k)$ time. The pops take $O(k \log k)$, which is at most $O(m \log k)$ because $k$ is at most $m$ when anything is popped. The total is $O(nL + m \log k)$. Take 100,000 different words and $k = 10$: each sift moves down at most 3 levels, while sorting all the words needs about 1.7 million comparisons. **Space.** The table of entries takes $O(m)$ and the heap $O(k)$.

When $k$ is close to $m$ the heap saves little, and sorting the entries is just as good. The advantage of the heap is that it needs only $k$ places and can process the entries one at a time.

Edge cases, each checked against the brute force:

- All words equal: with the list pen, pen, pen and $k = 2$ there is one different word, and the answer is pen alone.
- All counts equal: with kiwi, apple, mango and $k = 2$ the dictionary order decides, and the answer is apple, kiwi.
- $k$ larger than the number of different words: with fig, kiwi, fig and $k = 5$ the answer is fig, kiwi, the two words that exist.
- Words that are prefixes of each other: a, ab, a, ab, abc with $k = 3$ gives a, ab, abc, because `strcmp` puts a before ab before abc.
- A word that comes later in the list but earlier in the dictionary: b, a, b, a with $k = 1$ gives a.
- An empty list, or $k = 0$: the answer is empty. The guard `k < 1` stops the second case, and with the empty list the count loop finds no entries.

> [!NOTE] Interview corner
> **What to say aloud.** "I count the words with a hash table in $O(n)$ expected time for short words. Then I keep a min-heap of size $k$ whose root is the weakest kept word: fewer uses, or equal uses and later in the dictionary. Each different word is pushed, or replaces the root, or is skipped. That is $O(m \log k)$. I pop $k$ times, weakest first, and fill the answer from the back." Say also that the tie rule is reversed inside the heap, because the heap has to evict the word that does not belong.
>
> **Usual follow-ups.** Why not a max-heap of all $m$ words? It works, with $O(m)$ memory and $k$ pops of $O(\log m)$ each, but it cannot run on a stream with only $k$ places. What to do without a hash table? Sort the words and count the runs of equal words. Can it be done in linear time? Put the words into buckets by count, from 1 to $n$, and walk the buckets from the top, sorting each bucket alphabetically. What about capital letters or non-English text? Normalise the words first, because `strcmp` compares bytes.
>
> **Classic mistakes.** Using the order of the answer as the heap order, so that the heap evicts the best word. Leaving out the alphabetical tie in the eviction test. Writing the popped words to `out[0]`, `out[1]` and so on, which reverses the answer. Reading `heap[0]` when $k$ is 0. Treating `strcmp(a, b) == 1` as "equal", while `strcmp` returns 0 for equal strings.

<Quiz id="q1" />
<Quiz id="q2" />

## The k smallest pair sums {#lc373}

Practise it on LeetCode: 373. Find K Pairs with Smallest Sums.

Two lists of integers `a` and `b` are each sorted in non-decreasing order, and $k$ is a number. A pair takes one number from each list, `a[i]` and `b[j]`, and its sum is `a[i] + b[j]`. Return the $k$ pairs with the smallest sums, the smallest sum first. When there are fewer than $k$ pairs, return all of them. Pairs with equal sums may come in any order.

Our example is `a` = 1, 4, 9 and `b` = 2, 3, 12 with $k = 5$. The nine sums form a grid with the numbers of `a` down the side and the numbers of `b` along the top:

| | 2 | 3 | 12 |
|---|---|---|---|
| **1** | 3 | 4 | 13 |
| **4** | 6 | 7 | 16 |
| **9** | 11 | 12 | 21 |

The five smallest sums are 3, 4, 6, 7 and 11, from the pairs (1, 2), (1, 3), (4, 2), (4, 3) and (9, 2).

### Brute force {#lc373-brute}

Build all the pairs with their sums, sort them by sum, and keep the first $k$. With `na` and `nb` numbers in the lists there are $na \cdot nb$ pairs, and sorting them takes $O(na \cdot nb \log (na \cdot nb))$ time and memory for every pair. Our example builds 9 pairs to return 5. With two lists of 10,000 numbers the program builds $10^8$ pairs, needs about 2.7 billion comparisons to sort them, and may be asked for only the first 1,000.

<details><summary>Brute force program</summary>

```c title="k_pairs_brute.c"
/* brute force: make every pair, sort all of them by sum,
   keep the first k */
#include <stdio.h>
#include <stdlib.h>

#define MAXN 64

struct pair {
    int sum;
    int i;
    int j;
};

static int by_sum(const void *x, const void *y)
{
    const struct pair *p = (const struct pair *)x;
    const struct pair *q = (const struct pair *)y;

    if (p->sum != q->sum)
        return (p->sum > q->sum) - (p->sum < q->sum);
    if (p->i != q->i)       /* ties: row, then col */
        return p->i - q->i;
    return p->j - q->j;
}

int k_pairs_brute(const int a[], int na,
                  const int b[], int nb, int k,
                  int out[][2])
{
    static struct pair all[MAXN * MAXN];
    int i, j, t, n = 0, got;

    for (i = 0; i < na; i++)
        for (j = 0; j < nb; j++) {
            all[n].sum = a[i] + b[j];
            all[n].i = i;
            all[n].j = j;
            n++;
        }
    qsort(all, (size_t)n, sizeof all[0], by_sum);
    got = k < n ? k : n;
    if (got < 0)
        got = 0;
    for (t = 0; t < got; t++) {
        out[t][0] = all[t].i;
        out[t][1] = all[t].j;
    }
    return got;
}

int main(void)
{
    int a[] = {1, 4, 9}, b[] = {2, 3, 12};
    int out[9][2], got, t;

    got = k_pairs_brute(a, 3, b, 3, 5, out);
    printf("%d pairs:\n", got);
    for (t = 0; t < got; t++)
        printf("(%d, %d) sum %d\n", a[out[t][0]], b[out[t][1]],
               a[out[t][0]] + b[out[t][1]]);
    return 0;
}
```

```text output-of="k_pairs_brute.c"
5 pairs:
(1, 2) sum 3
(1, 3) sum 4
(4, 2) sum 6
(4, 3) sum 7
(9, 2) sum 11
```

</details>

### The key observation {#lc373-idea}

Look at one row of the grid. In row `i` the sums `a[i] + b[0]`, `a[i] + b[1]`, `a[i] + b[2]` and so on never decrease, because `b` is sorted. Every row is therefore a sorted list, and the problem asks for the first $k$ numbers of the merge of all the rows. This is the same situation as [merging sorted lists with a heap](/heaps-priority-queues-and-heapsort#k-way-merge): the heap holds one candidate for every list, namely the smallest number of that list that has not been taken. The smallest candidate is the next answer. After it is taken, its row offers its next number, which is one column to the right.

The heap needs a record of three fields: the sum, the row `i` and the column `j`. The heap is ordered by the sum.

Only the first $\min(na, k)$ rows need to start. Row `i` begins with `a[i] + b[0]`, and these first sums do not decrease from row to row because `a` is sorted. If $k$ rows have been seeded, their first sums are $k$ sums that are at most the first sum of any later row. So no later row can hold a sum that is strictly among the $k$ smallest, and it can be left out. The program never even computes most of the grid: in our example the sum 21 is never formed.

The heap is correct for a short reason. At every moment it holds, for each row in play, the smallest sum of that row that has not been taken. The smallest sum that remains anywhere must be one of these, because inside a row the sums only grow to the right.

### The solution in C {#lc373-code}

The function first returns 0 when `nb` is 0, since then there are no pairs. The first loop seeds the heap with column 0 of the first `min(na, k)` rows. Because `a` is sorted, these sums arrive in non-decreasing order, so `sift_up` never has to swap: the seeds already form a heap.

The main loop runs while fewer than $k$ pairs have been written and the heap is not empty. It copies the root into `t`, writes its row and column to `out`, and counts the pair. If the row still has a next column (`t.j + 1 < nb`), the root is replaced by the same row one column to the right, with its new sum `a[t.i] + b[t.j]`. Otherwise the row is used up, the last record of the heap moves to the root and the size shrinks by 1. In both cases `sift_down(h, size, 0)` restores the heap. The function writes index pairs, not values, so that two pairs with the same values remain two different pairs. The program prints the values.

```c id="lc373-seed"
/* a and b sorted. The k pairs (a[i], b[j]) with the
   smallest sums, smallest first: out[t][0] = i,
   out[t][1] = j. Returns how many (fewer if there
   are fewer than k pairs) */
int k_smallest_pairs(const int a[], int na,
                     const int b[], int nb,
                     int k, int out[][2])
{
    struct cand h[CAP], t;
    int size = 0, got = 0, i;

    if (nb == 0)
        return 0;
    for (i = 0; i < na && i < k; i++) {
        h[size].sum = a[i] + b[0];
```

The second part is the main loop, which takes the smallest sum from the heap and moves that row one column to the right.

```c id="lc373-loop"
        h[size].i = i;
        h[size].j = 0;
        sift_up(h, size);
        size++;
    }
    while (got < k && size > 0) {
        t = h[0];
        out[got][0] = t.i;
        out[got][1] = t.j;
        got++;
        if (t.j + 1 < nb) {
            t.j++;
            t.sum = a[t.i] + b[t.j];
            h[0] = t;
        } else {
            h[0] = h[size - 1];
            size--;
        }
        sift_down(h, size, 0);
    }
    return got;
}
```

<details><summary>Full program</summary>

```c title="k_pairs.c"
#include <stdio.h>

#define CAP 64   /* heap slots: 1 per row in play */

struct cand {
    int sum;
    int i;         /* index in a */
    int j;         /* index in b */
};

static void swap(struct cand *x, struct cand *y)
{
    struct cand t = *x;
    *x = *y;
    *y = t;
}

/* min-heap by sum */
static void sift_up(struct cand h[], int i)
{
    while (i > 0 && h[i].sum < h[(i - 1) / 2].sum) {
        swap(&h[i], &h[(i - 1) / 2]);
        i = (i - 1) / 2;
    }
}

static void sift_down(struct cand h[], int n, int i)
{
    int c;

    while (2 * i + 1 < n) {
        c = 2 * i + 1;
        if (c + 1 < n && h[c + 1].sum < h[c].sum)
            c++;
        if (h[i].sum <= h[c].sum)
            break;
        swap(&h[i], &h[c]);
        i = c;
    }
}

/* a and b sorted. The k pairs (a[i], b[j]) with the
   smallest sums, smallest first: out[t][0] = i,
   out[t][1] = j. Returns how many (fewer if there
   are fewer than k pairs) */
int k_smallest_pairs(const int a[], int na,
                     const int b[], int nb,
                     int k, int out[][2])
{
    struct cand h[CAP], t;
    int size = 0, got = 0, i;

    if (nb == 0)
        return 0;
    for (i = 0; i < na && i < k; i++) {
        h[size].sum = a[i] + b[0];
        h[size].i = i;
        h[size].j = 0;
        sift_up(h, size);
        size++;
    }
    while (got < k && size > 0) {
        t = h[0];
        out[got][0] = t.i;
        out[got][1] = t.j;
        got++;
        if (t.j + 1 < nb) {
            t.j++;
            t.sum = a[t.i] + b[t.j];
            h[0] = t;
        } else {
            h[0] = h[size - 1];
            size--;
        }
        sift_down(h, size, 0);
    }
    return got;
}

int main(void)
{
    int a[] = {1, 4, 9}, b[] = {2, 3, 12};
    int out[9][2], got, t;

    got = k_smallest_pairs(a, 3, b, 3, 5, out);
    printf("%d pairs:\n", got);
    for (t = 0; t < got; t++)
        printf("(%d, %d) sum %d\n", a[out[t][0]], b[out[t][1]],
               a[out[t][0]] + b[out[t][1]]);
    return 0;
}
```

</details>

```text id="lc373-out" output-of="k_pairs.c"
5 pairs:
(1, 2) sum 3
(1, 3) sum 4
(4, 2) sum 6
(4, 3) sum 7
(9, 2) sum 11
```

<SeeLink src="verify/see/k_pairs.c" output="lc373-out" label="Step through this in See" />

### Trace on our example {#lc373-trace}

The trace seeds three rows, because there are three rows and five pairs are wanted. The seeds are the sums 3, 6 and 11 of column 0, and the heap holds them in the order [3, 6, 11]. Each step below takes the root, writes it as the next pair, moves its row one column to the right and lets the new sum sink to its place.

1. The root 3 is the pair (1, 2), from row 0 and column 0. Row 0 moves to column 1, where the sum is 1 + 3 = 4. The heap is now [4, 6, 11].
2. The root 4 is the pair (1, 3), from row 0 and column 1. Row 0 moves to column 2, where the sum is 1 + 12 = 13. This is larger than the child 6, so they swap. The heap is now [6, 13, 11].
3. The root 6 is the pair (4, 2), from row 1 and column 0. Row 1 moves to column 1, where the sum is 4 + 3 = 7. The child 11 is larger, so 7 stays. The heap is now [7, 13, 11].
4. The root 7 is the pair (4, 3), from row 1 and column 1. Row 1 moves to column 2, where the sum is 4 + 12 = 16. This is larger than the child 11, so they swap. The heap is now [11, 13, 16].
5. The root 11 is the pair (9, 2), from row 2 and column 0. Row 2 moves to column 1, where the sum is 9 + 3 = 12. This is the fifth pair, so the loop stops. The heap is now [12, 13, 16].

Altogether the program formed three seed sums and five more, which is 8 of the 9 sums of the grid. The sum 21 was never formed, and the sums 13, 16 and 12 were formed but never taken.

### Cost and edge cases {#lc373-cost}

**Time.** Seeding pushes at most $\min(na, k)$ records, and each push costs $O(1)$ here because the seeds arrive in order. The loop runs $k$ times at most. Each round does one `sift_down` in a heap of at most $\min(na, k)$ records, which costs $O(\log \min(na, k))$. The total is $O(k \log \min(na, k))$. **Space.** The heap holds at most $\min(na, k)$ records, plus the $k$ answers. For two lists of 10,000 numbers and $k = 1{,}000$ the heap has at most 1,000 records, each sift moves at most 9 levels, and the sifts take at most about 9,000 steps in all, against about 2.7 billion comparisons for the brute force.

Edge cases, each checked against the brute force:

- $k$ larger than the number of pairs: with `a` = 1, 2 and `b` = 3 and $k = 5$ only 2 pairs exist, (1, 3) and (2, 3), and the loop stops when the heap is empty.
- An empty list: with `a` empty nothing is seeded, and with `b` empty the guard returns 0. In both cases the answer has 0 pairs.
- One number in each list: 7 and 8 with $k = 1$ give the pair (7, 8) with sum 15.
- Negative numbers: with `a` = $-5, -1, 3$ and `b` = $-4, 1$ and $k = 3$ the pairs are $(-5, -4)$, $(-1, -4)$ and $(-5, 1)$ with sums $-9$, $-5$ and $-4$. The heap only compares sums, so signs do not matter.
- Equal numbers: with `a` = 1, 1, 2 and `b` = 1, 1 and $k = 4$ four different index pairs have the sum 2, and all four are returned once each. This is why the function returns indices.
- Overflow: for values up to $10^9$ the sum is at most $2 \cdot 10^9$, which is below the largest `int`, 2,147,483,647. For larger values the sum must be formed in a wider type.
- $k = 0$: the loop does not run and the answer is empty.

> [!NOTE] Interview corner
> **What to say aloud.** "Each row $a[i] + b[j]$ is sorted, so this is a merge of sorted rows. A min-heap holds one candidate per row. I take the smallest, then push the next column of that row. Only the first $\min(na, k)$ rows are seeded, because a later row starts with a sum that is at least the first sums of the rows before it. The time is $O(k \log \min(na, k))$ and most of the grid is never computed."
>
> **Usual follow-ups.** Why seed one column and advance along rows, instead of pushing both neighbours of the taken cell? Pushing both reaches some cells twice and needs a visited set, while the seeded column reaches each cell exactly once. Can it be done without a heap? Yes: binary search on the value of the sum, counting the pairs with a sum at most $x$ with two pointers in $O(na + nb)$, which is the harder follow-up. What if the lists are not sorted? Sort them first, because the rows must be sorted. What about the $k$ smallest products? The same merge works when each row stays sorted, which fails with negative numbers unless the lists are split by sign.
>
> **Classic mistakes.** Pushing all pairs into the heap, which is the brute force with extra steps. Forgetting to move the row to the next column after a pop, so that the same pair comes out again. Seeding all `na` rows when `na` is far larger than $k$. Pushing both neighbours without a visited set, which produces duplicate pairs. Overflowing the sum for values near the limit of `int`.

<Quiz id="q3" />
<Quiz id="q4" />

## Keeping the small part {#keep}

Both problems used a heap that stays much smaller than the data. In the word problem the heap holds at most $k$ words out of $m$, and its root is the weakest of the words kept, so a newcomer has to beat the root to enter. The comparison had to be written for a record, and writing it as the reverse of the answer order was the delicate step. In the sums problem the heap holds one candidate per row, and the grid is generated lazily: a cell is formed only when its left neighbour has been taken.

When a problem asks for "the $k$ best" or "the next smallest from several sorted sources", ask what the heap should hold and what its root has to mean. In the first problem the root was the next one to give up, and in the second it was the next one to hand out.

<Quiz id="q5" />
