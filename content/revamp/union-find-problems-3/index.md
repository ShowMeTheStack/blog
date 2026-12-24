---
title: "Union-Find 3: Merging Accounts by Email and Swaps Within Connected Letters"
slug: "union-find-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two medium problems where the union-find elements are not the objects of the question: records merged by shared email addresses, and string positions linked by allowed swaps to give the smallest reachable string."
tags: [data-structures, algorithms, interview-problems, union-find, c]
series: "Data Structures and Algorithms"
series_order: 132
teaches: [lc721-accounts-merge, lc1202-smallest-string-with-swaps]
mentions: [union-by-rank]
prerequisites: [union-find, union-find-problems-2]
merged_from: []
---

[Union-find](/union-find) keeps a collection of separate groups and answers two questions in almost constant time: which group does an element belong to ([find, with path compression](/union-find#path-compression)), and what is the group after two groups are joined ([union by size or rank](/union-find#union-by-rank)). The earlier practice chapters, [redundant edges and trees](/union-find-problems-1) and [cables and stones](/union-find-problems-2), showed that the elements can be anything that can be given a number: the stones of the last chapter were handled through their rows and columns.

This chapter pushes that idea one step further, in two ways. In the first problem the elements are records, and strings serve only to find which records belong together. In the second the elements are positions in a string, and the letters ride along. Both problems also need a step that the earlier chapters did not: after the unions, list every member of each group in order. The roadmap is therefore the same twice: choose the elements, unite them, then collect the groups.

## Records of the same person {#lc721}

Practise it on LeetCode: 721. Accounts Merge.

A list holds `n` records. Each record is a name followed by one or more email addresses. Two records belong to the same person when they share at least one email address, and records of one person carry the same name. A shared name alone proves nothing, because two different people can be called Asha. The task is to print every person once: the name, then all that person's emails in sorted order, each email once. The persons may appear in any order.

Our example has four records, counted from 0:

| record | name | emails |
|---|---|---|
| 0 | Asha | asha@m.in, asha1@m.in |
| 1 | Ravi | ravi@m.in |
| 2 | Asha | asha2@m.in, asha@m.in |
| 3 | Asha | asha9@m.in |

Records 0 and 2 share asha@m.in, so they are one person with the three emails asha1@m.in, asha2@m.in and asha@m.in. Record 3 is a different Asha, who shares nothing with the others. The answer has 3 persons.

Sharing an email is a link between two records, and a person is everything reachable through such links. If record A shares an email with record B and record B shares one with record C, all three are one person even when A and C have no email in common. That is the connected-component structure that union-find maintains.

### Brute force {#lc721-brute}

The direct method starts with every record as its own person. It compares every pair of persons email by email, merges the first pair that shares an address, and starts again, until a full scan finds no pair to merge. Then it collects each person's emails without repeats and sorts them.

The cost adds up quickly. Take 1000 records with 4 emails each. There are 1000 * 999 / 2 = 499500 pairs of persons, and comparing the emails of two records takes up to 4 * 4 = 16 string comparisons, so one scan makes about 8 million comparisons. Every merge restarts the scan, and there can be 999 merges, which gives about 8 billion string comparisons. The program below returns the right answer on our example, and its cost grows with the cube of the number of records.

<details><summary>Brute force program</summary>

```c title="accounts_brute.c"
/* accounts_brute.c: keep merging. Every record starts as its own person; compare every pair of
   persons email by email, merge the first pair that shares one, and start over, until no pair
   shares an email. Then sort each person's emails by hand (insertion sort) and print them. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXR 1000
#define MAXW 6
#define MAXE (MAXR * (MAXW - 2))

static int who[MAXR];                   /* who[i] = the person record i belongs to */
static const char *list[MAXE];

static int share(const char *rec[][MAXW], int n, int p, int q)   /* persons p and q share an email? */
{
    int i, j, a, b;
    for (i = 0; i < n; i++) {
        if (who[i] != p) continue;
        for (j = 0; j < n; j++) {
            if (who[j] != q) continue;
            for (a = 1; rec[i][a] != 0; a++)
                for (b = 1; rec[j][b] != 0; b++)
                    if (strcmp(rec[i][a], rec[j][b]) == 0)
                        return 1;
        }
    }
    return 0;
}

int merge_accounts_brute(const char *rec[][MAXW], int n, char *out)
{
    int i, j, p, q, k, t, changed, persons = 0;
    const char *tmp;
    for (i = 0; i < n; i++)
        who[i] = i;
    do {
        changed = 0;
        for (p = 0; p < n && !changed; p++)
            for (q = p + 1; q < n && !changed; q++)
                if (who[p] == p && who[q] == q && share(rec, n, p, q)) {
                    for (i = 0; i < n; i++)
                        if (who[i] == q)
                            who[i] = p;
                    changed = 1;
                }
    } while (changed);
    for (p = 0; p < n; p++) {
        if (who[p] != p)
            continue;
        k = 0;
        for (i = 0; i < n; i++)         /* collect the emails of person p, each once */
            if (who[i] == p)
                for (j = 1; rec[i][j] != 0; j++) {
                    for (t = 0; t < k && strcmp(list[t], rec[i][j]) != 0; t++)
                        ;
                    if (t == k)
                        list[k++] = rec[i][j];
                }
        for (i = 1; i < k; i++) {       /* insertion sort by strcmp */
            tmp = list[i];
            for (j = i; j > 0 && strcmp(list[j - 1], tmp) > 0; j--)
                list[j] = list[j - 1];
            list[j] = tmp;
        }
        out += sprintf(out, "%s%s:", persons ? "\n" : "", rec[p][0]);
        for (t = 0; t < k; t++)
            out += sprintf(out, " %s", list[t]);
        persons++;
    }
    sprintf(out, "\n");
    return persons;
}

int main(void)
{
    const char *rec[4][MAXW] = {
        {"Asha", "asha@m.in", "asha1@m.in", 0},
        {"Ravi", "ravi@m.in", 0},
        {"Asha", "asha2@m.in", "asha@m.in", 0},
        {"Asha", "asha9@m.in", 0}
    };
    char out[400];
    int persons = merge_accounts_brute(rec, 4, out);
    printf("%s%d person(s)\n", out, persons);
    return 0;
}
```

```text output-of="accounts_brute.c"
Asha: asha1@m.in asha2@m.in asha@m.in
Ravi: ravi@m.in
Asha: asha9@m.in
3 person(s)
```

</details>

### The key observation {#lc721-idea}

Make the records the elements of union-find. Whenever two records share an email, unite them. A chain such as A to B to C needs no extra thought, because union-find keeps the group of A and the group of C joined through B.

The difficulty is finding the pairs of records that share an email without comparing every record with every other. Sort all the emails together with the number of the record each came from. Equal emails then stand next to each other, so one pass over neighbouring entries finds every equal pair, and each equal pair is one `unite` of two records. After that pass, replace each entry's record number by the leader of its group and sort again, by leader first and by email second. Every person's emails now sit together in sorted order, and printing them is one more pass that skips an email equal to the one before it.

### The solution in C {#lc721-code}

The program stores every email in an `item` together with the record it came from. `find` and `unite` are the usual ones: `find` halves the path as it climbs, and `unite` hangs the smaller group under the larger and returns 0 when the two records were already together. Two comparison functions serve `qsort`: `by_email` orders items by the text of the email, and `by_group` orders them by leader and then by email.

The first part of `merge_accounts` sets up the groups, fills the item array and unites the records of equal emails.

```c id="lc721-core"
/* rec[i][0] is the name on record i, rec[i][1], rec[i][2], ... its emails, then a null
   pointer. Two records belong to one person when they share an email. Writes one line per
   person into out: "name: email email ...", emails sorted, each once. Returns the number
   of persons. */
int merge_accounts(const char *rec[][MAXW], int n, char *out)
{
    int i, j, k = 0, persons = 0;
    for (i = 0; i < n; i++) {
        parent[i] = i;
        size[i] = 1;
    }
    for (i = 0; i < n; i++)
        for (j = 1; rec[i][j] != 0; j++) {
            items[k].email = rec[i][j];
            items[k].rec = i;
            k++;
        }
    qsort(items, (size_t)k, sizeof items[0], by_email);
    for (i = 1; i < k; i++)             /* equal emails are now neighbours */
        if (strcmp(items[i - 1].email, items[i].email) == 0)
            unite(items[i - 1].rec, items[i].rec);
```

The second part gives every item the leader of its record, sorts again and prints. A new line starts whenever the leader changes. The name printed is the name of the leader's record, which is correct because all records of a person carry the same name. When the leader is the same as the previous item's and the email is also the same, the email came from two records of that person and is skipped, so each address appears once.

```c id="lc721-core2"
    for (i = 0; i < k; i++)
        items[i].rec = find(items[i].rec);
    qsort(items, (size_t)k, sizeof items[0], by_group);
    for (i = 0; i < k; i++) {
        if (i == 0 || items[i].rec != items[i - 1].rec) {
            out += sprintf(out, "%s%s:", i ? "\n" : "", rec[items[i].rec][0]);
            persons++;
        } else if (strcmp(items[i].email, items[i - 1].email) == 0)
            continue;                   /* the same email from two records */
        out += sprintf(out, " %s", items[i].email);
    }
    sprintf(out, "\n");
    return persons;
}
```

<details><summary>Full program</summary>

```c title="accounts.c"
/* accounts.c: merge the records that share an email address. Union-find over the records,
   one sort to find equal emails, one sort to print each person's emails in order. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXR 1000                       /* records */
#define MAXW 6                          /* a record: name, up to 4 emails, then a null pointer */
#define MAXE (MAXR * (MAXW - 2))        /* emails in all */

struct item {
    const char *email;
    int rec;                            /* the record it came from; later its leader */
};

static int parent[MAXR];                /* parent[x] == x marks the leader of a group */
static int size[MAXR];                  /* group size, valid at the leader */
static struct item items[MAXE];

static int find(int x)                  /* the leader of x's group, halving the path on the way */
{
    while (parent[x] != x) {
        parent[x] = parent[parent[x]];
        x = parent[x];
    }
    return x;
}

static int unite(int a, int b)          /* 1 if two groups were joined, 0 if already together */
{
    int ra = find(a), rb = find(b), t;
    if (ra == rb)
        return 0;
    if (size[ra] < size[rb]) {
        t = ra;
        ra = rb;
        rb = t;
    }
    parent[rb] = ra;
    size[ra] += size[rb];
    return 1;
}

static int by_email(const void *p, const void *q)
{
    const struct item *a = p, *b = q;
    return strcmp(a->email, b->email);
}

static int by_group(const void *p, const void *q)   /* leader first, then the email */
{
    const struct item *a = p, *b = q;
    if (a->rec != b->rec)
        return a->rec - b->rec;
    return strcmp(a->email, b->email);
}

/* rec[i][0] is the name on record i, rec[i][1], rec[i][2], ... its emails, then a null
   pointer. Two records belong to one person when they share an email. Writes one line per
   person into out: "name: email email ...", emails sorted, each once. Returns the number
   of persons. */
int merge_accounts(const char *rec[][MAXW], int n, char *out)
{
    int i, j, k = 0, persons = 0;
    for (i = 0; i < n; i++) {
        parent[i] = i;
        size[i] = 1;
    }
    for (i = 0; i < n; i++)
        for (j = 1; rec[i][j] != 0; j++) {
            items[k].email = rec[i][j];
            items[k].rec = i;
            k++;
        }
    qsort(items, (size_t)k, sizeof items[0], by_email);
    for (i = 1; i < k; i++)             /* equal emails are now neighbours */
        if (strcmp(items[i - 1].email, items[i].email) == 0)
            unite(items[i - 1].rec, items[i].rec);
    for (i = 0; i < k; i++)
        items[i].rec = find(items[i].rec);
    qsort(items, (size_t)k, sizeof items[0], by_group);
    for (i = 0; i < k; i++) {
        if (i == 0 || items[i].rec != items[i - 1].rec) {
            out += sprintf(out, "%s%s:", i ? "\n" : "", rec[items[i].rec][0]);
            persons++;
        } else if (strcmp(items[i].email, items[i - 1].email) == 0)
            continue;                   /* the same email from two records */
        out += sprintf(out, " %s", items[i].email);
    }
    sprintf(out, "\n");
    return persons;
}

int main(void)
{
    const char *rec[4][MAXW] = {
        {"Asha", "asha@m.in", "asha1@m.in", 0},
        {"Ravi", "ravi@m.in", 0},
        {"Asha", "asha2@m.in", "asha@m.in", 0},
        {"Asha", "asha9@m.in", 0}
    };
    char out[400];
    int persons = merge_accounts(rec, 4, out);
    printf("%s%d person(s)\n", out, persons);
    return 0;
}
```

</details>

```text id="lc721-out" output-of="accounts.c"
Asha: asha1@m.in asha2@m.in asha@m.in
Ravi: ravi@m.in
Asha: asha9@m.in
3 person(s)
```

<SeeLink src="verify/see/accounts.c" output="lc721-out" label="Step through this in See" />

The output on our example lists the three persons. The emails of the first Asha appear as asha1, asha2 and then asha@, because the text is compared byte by byte and the digits 1 and 2 come before the character @ in that order.

### Trace on our example {#lc721-trace}

The four records hold 6 emails in all, and the entries are first listed in record order: asha@m.in(0), asha1@m.in(0), ravi@m.in(1), asha2@m.in(2), asha@m.in(2), asha9@m.in(3), where the number in brackets is the record. Every record is its own group at this point.

After sorting by email the order is asha1(0), asha2(2), asha9(3), asha@(0), asha@(2), ravi(1). The two copies of asha@m.in are now neighbours. The loop compares the 5 neighbouring pairs. The first three pairs differ, because asha1, asha2 and asha9 are different addresses. The fourth pair is asha@m.in against asha@m.in, which is equal, so `unite(0, 2)` joins the groups of records 0 and 2 with leader 0, and the size of that group becomes 2. The fifth pair, asha@ against ravi, differs.

Next each entry gets its leader: record 2 becomes 0, while records 1 and 3 are their own leaders. Sorting by leader and then by email gives asha1(0), asha2(0), asha@(0), asha@(0), ravi(1), asha9(3). The printing pass starts a line for leader 0 and writes asha1, asha2 and asha@. The second asha@ has the same leader and the same email as the entry before it, so it is skipped. Leader 1 gives the line for Ravi, and leader 3 gives the second Asha with only asha9. The count of persons ends at 3, as in the output.

<details><summary>Trace of the run</summary>

```text id="lc721-trace" output-of="accounts_trace.c"
start: 4 records, 6 emails
items in record order (email(record)): asha@m.in(0) asha1@m.in(0) ravi@m.in(1) asha2@m.in(2) asha@m.in(2) asha9@m.in(3)
       parent [0 1 2 3] size [1 1 1 1]
sorted by email: asha1@m.in(0) asha2@m.in(2) asha9@m.in(3) asha@m.in(0) asha@m.in(2) ravi@m.in(1)
items 0 and 1: asha1@m.in vs asha2@m.in -> different
items 1 and 2: asha2@m.in vs asha9@m.in -> different
items 2 and 3: asha9@m.in vs asha@m.in -> different
items 3 and 4: asha@m.in vs asha@m.in -> equal, unite(0, 2) joins, leader 0
       parent [0 1 0 3] size [2 1 1 1]
items 4 and 5: asha@m.in vs ravi@m.in -> different
each email with its leader (email(leader)): asha1@m.in(0) asha2@m.in(0) asha9@m.in(3) asha@m.in(0) asha@m.in(0) ravi@m.in(1)
sorted by leader, then email: asha1@m.in(0) asha2@m.in(0) asha@m.in(0) asha@m.in(0) ravi@m.in(1) asha9@m.in(3)
leader 0: Asha: asha1@m.in asha2@m.in asha@m.in [asha@m.in again, skipped]
leader 1: Ravi: ravi@m.in
leader 3: Asha: asha9@m.in
3 person(s)
```

</details>

### Cost and edge cases {#lc721-cost}

Let `E` be the number of emails in all and `L` the length of the longest one. Filling the items takes `E` steps. Each of the two sorts makes about $E \log_2 E$ comparisons, and each comparison is a `strcmp` of at most `L` bytes, so a sort costs $O(E L \log E)$. The neighbour pass makes `E - 1` comparisons and at most `E - 1` calls of `unite`, and the `E` calls of `find` that follow cost almost constant time each, because of path halving and union by size. Printing costs $O(E L)$. The two sorts dominate, so the total time is $O(E L \log E)$. The extra space holds the items and the two arrays of size `n`, which is $O(E + n)$. For 10000 emails of 20 characters, the sorts take about 10000 * 14 * 20 = 2.8 million byte comparisons, against billions for the brute force.

The output buffer needs room for every line. In the example it has 400 bytes, and in a real program it should be sized from `E` and `L`.

Edge cases that matter here: a single record gives one person. Two records with the same name and no common email stay two persons, as in our example. A chain of records in which the first and the last share nothing directly still ends as one person, because the middle records link them. Identical records collapse to one line with each email once. A record always has at least one email by the statement of the problem, so no group is empty.

> [!NOTE] Interview corner
> **What to say aloud.** A shared email is an edge between two records, and a person is a connected component, so I run union-find on the records. To find the records that share an email, I sort all emails with their record numbers, so equal emails become neighbours and each equal pair is one `unite`. Then I replace each record by its leader, sort by leader and email, and print each group, skipping repeated emails. The time is $O(E L \log E)$ for `E` emails of length `L`, and the space is $O(E + n)$.
>
> **Follow-ups.** A hash table from email to the first record that used it replaces the first sort and brings the time to $O(E)$ expected, as in [hashing](/hashing). A depth-first search over the records, with the same email-to-records table, gives the same components ([graph traversal](/graph-traversal)). Sorting the output lines by name is one more sort. Emails that differ only in capital letters are made equal by converting them before comparing. If records arrive one at a time, keep the table and the union-find structure and update both for each new record.
>
> **Classic mistakes.** Merging records by name puts two different people together. Uniting emails instead of records loses track of which name belongs to the group. Forgetting to call `find` before the second sort splits one person across several record numbers. Sorting by record before the leader has replaced it groups the wrong entries. Printing a shared email twice, and writing the lines into a buffer that is too small, are the other usual slips.

<Quiz id="q1" />

<Quiz id="q2" />

## The smallest string by swaps {#lc1202}

Practise it on LeetCode: 1202. Smallest String With Swaps.

A string `s` has `n` lowercase letters at positions 0 to `n - 1`, and a list of pairs of positions is given. For any pair, the letters at its two positions may be swapped, as often as we like and in any order. The task is to find the smallest string in dictionary order that can be reached.

Our example is `s = "ecfbda"` with the pairs (0, 3), (3, 5) and (1, 2). Positions 0, 3 and 5 are linked through position 3 and hold the letters e, b and a. Positions 1 and 2 are linked and hold c and f. Position 4 has no pair and keeps d. The smallest reachable string is acfbde. Position 0 and position 5 are never paired directly, yet their letters can still be exchanged: swap positions 0 and 3, swap 3 and 5, then undo the first swap, and the letters at 0 and 5 have changed places.

### Brute force {#lc1202-brute}

A direct search treats every string as a state and every swap in the list as a move. Starting from `s`, it tries each swap on each string it has found, remembers the strings already seen, and keeps the smallest string met. The program below does this for strings of at most 8 letters.

The number of states is the problem. Inside a group of linked positions every arrangement of its letters can be reached, so a group of `g` distinct letters gives `g!` strings, and independent groups multiply. A string of 6 letters linked into one group has up to $6! = 720$ arrangements, 10 letters have up to 3628800, and 20 letters are far out of reach. Our example has groups of sizes 3, 2 and 1, so it reaches 3! * 2! * 1! = 12 different strings, a small number only because the groups are small.

<details><summary>Brute force program</summary>

```c title="swaps_brute.c"
/* swaps_brute.c: breadth-first search over the strings that single swaps can reach, keeping
   the smallest one seen. Works for short strings only (at most 8 letters, up to 8! states). */
#include <stdio.h>
#include <string.h>

#define MAXB 8
#define MAXQ 40320                      /* 8! strings at most */
#define HASH 131072                     /* open addressing table of codes */

static char queue[MAXQ][MAXB + 1];
static unsigned long table[HASH];       /* code + 1, 0 = empty */

static unsigned long code_of(const char *s, int n)
{
    unsigned long v = 0;
    int i;
    for (i = 0; i < n; i++)
        v = v * 27 + (unsigned long)(s[i] - 'a' + 1);
    return v;
}

static int seen_before(unsigned long v)   /* 1 if v was already in the table; inserts it otherwise */
{
    unsigned long h = (v * 2654435761UL) % HASH;
    while (table[h] != 0) {
        if (table[h] == v + 1)
            return 1;
        h = (h + 1) % HASH;
    }
    table[h] = v + 1;
    return 0;
}

void smallest_string_brute(char s[], int n, int p[][2], int m)
{
    int qh = 0, qt = 0, i, a, b;
    char t[MAXB + 1], best[MAXB + 1], tmp;
    memset(table, 0, sizeof table);
    strcpy(best, s);
    strcpy(queue[qt++], s);
    seen_before(code_of(s, n));
    while (qh < qt) {
        strcpy(t, queue[qh++]);
        if (strcmp(t, best) < 0)
            strcpy(best, t);
        for (i = 0; i < m; i++) {       /* every single swap from t */
            a = p[i][0];
            b = p[i][1];
            tmp = t[a];
            t[a] = t[b];
            t[b] = tmp;
            if (!seen_before(code_of(t, n)) && qt < MAXQ)
                strcpy(queue[qt++], t);
            tmp = t[a];
            t[a] = t[b];
            t[b] = tmp;
        }
    }
    strcpy(s, best);
}

int main(void)
{
    char s[] = "ecfbda";
    int p[][2] = {{0, 3}, {3, 5}, {1, 2}};
    printf("before: %s\n", s);
    smallest_string_brute(s, 6, p, 3);
    printf("after:  %s\n", s);
    return 0;
}
```

```text output-of="swaps_brute.c"
before: ecfbda
after:  acfbde
```

</details>

### The key observation {#lc1202-idea}

Two positions that can be swapped, directly or through a chain of pairs, belong to one group, and the groups are the connected components of the pairs. The elements of union-find are the positions, and the letters are only the contents. Inside a group, any letter can be moved to any position of the group by swapping along the chain of pairs and then undoing the side effects on the positions that lie between. Therefore every arrangement of the group's letters over the group's positions is reachable.

Different groups share no position, so they do not influence each other, and making each group as small as possible makes the whole string as small as possible. The smallest arrangement of a group puts its smallest letter at its first position, the next smallest at its second position, and so on. So the algorithm is: unite the pairs, collect each group's positions in increasing order, sort each group's letters, and write them back in that order.

### The solution in C {#lc1202-code}

Besides `parent` and `size` the program keeps two arrays, `head` and `nxt`, that store each group's positions as a linked list inside arrays. `head[r]` is the first position of the group whose leader is `r`, or -1 when `r` is not a leader, and `nxt[i]` is the position after `i` in its list. The first part of `smallest_string` builds the groups and the lists. The positions are added from `n - 1` down to 0, each at the front of its leader's list, which leaves every list in increasing order of position.

```c id="lc1202-core"
/* s holds n lowercase letters; p[i] = {a, b} says the letters at positions a and b may be
   swapped, any number of times. Rewrites s into the smallest string that can be reached. */
void smallest_string(char s[], int n, int p[][2], int m)
{
    int i, r, c, cnt[26];
    for (i = 0; i < n; i++) {
        parent[i] = i;
        size[i] = 1;
        head[i] = -1;
    }
    for (i = 0; i < m; i++)
        unite(p[i][0], p[i][1]);
    for (i = n - 1; i >= 0; i--) {      /* onto the leader's list */
        r = find(i);
        nxt[i] = head[r];
        head[r] = i;
    }
```

The second part handles one group at a time. `cnt` counts how often each of the 26 letters occurs in the group. This is a counting sort: instead of comparing letters, the program tallies them and then reads the tallies from `a` to `z`. The refill walks the group's list once. The index `c` moves forward to the next letter that still has a count above 0, the letter is written at the current position, and its count goes down by one. Since `c` only moves forward, the refill of a group takes its size plus at most 26 steps. The string is rewritten in place.

```c id="lc1202-core2"
    for (r = 0; r < n; r++) {
        if (head[r] == -1)
            continue;                   /* r is not a leader */
        memset(cnt, 0, sizeof cnt);
        for (i = head[r]; i != -1; i = nxt[i])
            cnt[s[i] - 'a']++;          /* count the group's letters */
        c = 0;
        for (i = head[r]; i != -1; i = nxt[i]) {
            while (cnt[c] == 0)
                c++;                    /* the smallest letter still unused */
            s[i] = (char)('a' + c);
            cnt[c]--;
        }
    }
}
```

<details><summary>Full program</summary>

```c title="swaps.c"
/* swaps.c: the smallest string when the letters at paired positions may be swapped as often
   as we like. Union-find over the positions, then the letters of each group sorted. */
#include <stdio.h>
#include <string.h>

#define MAXN 100000

static int parent[MAXN];                /* parent[x] == x marks the leader of a group */
static int size[MAXN];                  /* group size, valid at the leader */
static int head[MAXN], nxt[MAXN];       /* the positions of each group as a list, increasing */

static int find(int x)                  /* the leader of x's group, halving the path on the way */
{
    while (parent[x] != x) {
        parent[x] = parent[parent[x]];
        x = parent[x];
    }
    return x;
}

static int unite(int a, int b)          /* 1 if two groups were joined, 0 if already together */
{
    int ra = find(a), rb = find(b), t;
    if (ra == rb)
        return 0;
    if (size[ra] < size[rb]) {
        t = ra;
        ra = rb;
        rb = t;
    }
    parent[rb] = ra;
    size[ra] += size[rb];
    return 1;
}

/* s holds n lowercase letters; p[i] = {a, b} says the letters at positions a and b may be
   swapped, any number of times. Rewrites s into the smallest string that can be reached. */
void smallest_string(char s[], int n, int p[][2], int m)
{
    int i, r, c, cnt[26];
    for (i = 0; i < n; i++) {
        parent[i] = i;
        size[i] = 1;
        head[i] = -1;
    }
    for (i = 0; i < m; i++)
        unite(p[i][0], p[i][1]);
    for (i = n - 1; i >= 0; i--) {      /* onto the leader's list */
        r = find(i);
        nxt[i] = head[r];
        head[r] = i;
    }
    for (r = 0; r < n; r++) {
        if (head[r] == -1)
            continue;                   /* r is not a leader */
        memset(cnt, 0, sizeof cnt);
        for (i = head[r]; i != -1; i = nxt[i])
            cnt[s[i] - 'a']++;          /* count the group's letters */
        c = 0;
        for (i = head[r]; i != -1; i = nxt[i]) {
            while (cnt[c] == 0)
                c++;                    /* the smallest letter still unused */
            s[i] = (char)('a' + c);
            cnt[c]--;
        }
    }
}

int main(void)
{
    char s[] = "ecfbda";
    int p[][2] = {{0, 3}, {3, 5}, {1, 2}};
    printf("before: %s\n", s);
    smallest_string(s, 6, p, 3);
    printf("after:  %s\n", s);
    return 0;
}
```

</details>

```text id="lc1202-out" output-of="swaps.c"
before: ecfbda
after:  acfbde
```

<SeeLink src="verify/see/swaps.c" output="lc1202-out" label="Step through this in See" />

### Trace on our example {#lc1202-trace}

The pairs are processed first, starting with six single-position groups. The pair (0, 3) joins two groups with leader 0. The pair (3, 5) calls `find(3)`, which returns 0, so position 5 joins the group of 0 although 0 and 5 were never paired. The pair (1, 2) joins position 2 under leader 1. The parent array is now [0 1 1 0 4 0] and the sizes at the leaders are 3, 2 and 1 for the leaders 0, 1 and 4.

The lists are built by going from position 5 down to position 0. Position 5 starts the list of leader 0, position 4 the list of leader 4, position 3 goes in front of 5, position 2 starts the list of leader 1, position 1 goes in front of 2 and position 0 goes in front of 3. The lists are 0 3 5, 1 2 and 4.

The refill starts with leader 0. Its positions 0, 3 and 5 hold e, b and a. The letters in order are a, b, e, so position 0 gets a, position 3 gets b, which is the letter already there, and position 5 gets e. The string changes from ecfbda to acfbda after the first write and to acfbde after the last one. Leader 1 owns positions 1 and 2 with letters c and f, which are already in order. Leaders 2, 3 and 5 are not leaders and are skipped. Leader 4 has position 4 with d, which stays. The answer is acfbde.

<details><summary>Trace of the run</summary>

```text id="lc1202-trace" output-of="swaps_trace.c"
s = ecfbda, pairs (0,3) (3,5) (1,2)
start:
       parent [0 1 2 3 4 5] size [1 1 1 1 1 1]
pair 0 (0,3): find=0 find=3 -> join, leader 0
       parent [0 1 2 0 4 5] size [2 1 1 1 1 1]
pair 1 (3,5): find=0 find=5 -> join, leader 0
       parent [0 1 2 0 4 0] size [3 1 1 1 1 1]
pair 2 (1,2): find=1 find=2 -> join, leader 1
       parent [0 1 1 0 4 0] size [3 2 1 1 1 1]
position 5: leader 0, list of 0 is now 5
position 4: leader 4, list of 4 is now 4
position 3: leader 0, list of 0 is now 3 5
position 2: leader 1, list of 1 is now 2
position 1: leader 1, list of 1 is now 1 2
position 0: leader 0, list of 0 is now 0 3 5
r = 0: positions 0 3 5, letters e b a, cnt { a:1 b:1 e:1 }
   s[0] = a, s = acfbda
   s[3] = b, s = acfbda
   s[5] = e, s = acfbde
r = 1: positions 1 2, letters c f, cnt { c:1 f:1 }
   s[1] = c, s = acfbde
   s[2] = f, s = acfbde
r = 2: not a leader, skip
r = 3: not a leader, skip
r = 4: positions 4, letters d, cnt { d:1 }
   s[4] = d, s = acfbde
r = 5: not a leader, skip
answer: acfbde
```

</details>

### Cost and edge cases {#lc1202-cost}

There are `m` calls of `unite` and `n` calls of `find`, each almost constant time, so the groups cost $O((n + m)\,\alpha(n))$, where $\alpha$ is the inverse Ackermann function from the [union-find analysis](/union-find#inverse-ackermann), which grows so slowly that it behaves like a constant. Building the lists is `n` steps. The refill touches every position once and moves `c` through at most 26 letters per group, so it costs $O(n + 26g)$ for `g` groups, and since `g` is at most `n` this is $O(n)$. The total is practically linear. The extra space is $O(n)$ for the four arrays plus the 26 counters. The brute force is about $n!$ strings times `m` swaps, so only tiny strings can be solved. Sorting each group's letters with `qsort` instead of counting would also be fine and costs $O(n \log n)$.

Edge cases: with no pairs, every position is its own group and the string is unchanged. A single letter stays as it is. A pair of a position with itself, such as (2, 2), and a repeated pair change nothing, because `unite` returns 0. Repeated letters are handled by the counts: `bbaa` with the pairs (0, 2) and (1, 3) becomes aabb. A chain of pairs (0, 1), (1, 2), (2, 3), (3, 4) makes one group, so edcba is sorted completely to abcde. Two separate pairs (0, 1) and (2, 3) turn dcba into cdab, because the two groups are sorted separately.

> [!NOTE] Interview corner
> **What to say aloud.** The pairs split the positions into connected groups, and inside a group every arrangement of its letters is reachable, so the smallest string sorts each group's letters and writes them into the group's positions in increasing order. I find the groups with union-find on the positions, build a list of positions per leader in increasing order, and sort the letters of each group with a count of 26 letters. The time is $O((n + m)\,\alpha(n))$, practically linear, and the space is $O(n)$.
>
> **Follow-ups.** To explain why every arrangement is reachable, show how a letter travels along a path of swaps and how the displaced letters are moved back. For the largest string, fill each group from `z` downwards. If pairs arrive online with queries between them, union-find supports that, and the refill is done per query. For letters beyond `a` to `z`, use 256 counters or sort each group with `qsort`. A depth-first search over the pairs finds the same groups.
>
> **Classic mistakes.** Applying each listed swap only once misses the transitive links, so e stays at position 0 in our example. Writing the sorted letters into the positions in the order the positions were found, instead of increasing order, gives a wrong string. Using the letters as union-find elements instead of the positions, sorting letters but writing them to positions in decreasing order, and copying the whole string for every group, which makes the work quadratic, are the other usual slips.

<Quiz id="q3" />

<Quiz id="q4" />

## Choosing the elements {#elements}

Both problems were solved by deciding what the elements of union-find are and then reading the groups off the leaders. In the first problem the elements are the records, a shared email is the reason to unite two of them, and sorting the emails makes equal ones neighbours so that one pass finds every reason. A second sort by leader and email then puts each person's addresses together. In the second problem the elements are the positions, each pair is a unite, and a group's letters are sorted by counting and written back in the order of the positions.

The same three steps apply to other questions about groups: give each thing a number, unite the numbers that the statement links, and collect the members of each group.

As an exercise, change the first program so that the persons are printed in the order of their names, and change the second so that it builds the largest reachable string instead of the smallest.
