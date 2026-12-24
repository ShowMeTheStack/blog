---
title: "Greedy, Round 2, 4: Scheduling Tasks with Cooldown and Cutting into Letter-Disjoint Parts"
slug: "greedy-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two greedy problems on a table of 26 letters: the fewest slots for tasks with a cool-down, and cutting a string into the most parts that share no letter."
tags: [data-structures, algorithms, interview-problems, greedy, c]
series: "Data Structures and Algorithms"
series_order: 309
teaches: [lc621-task-scheduler, lc763-partition-labels]
mentions: [task-scheduler-with-cooldown]
prerequisites: [greedy-algorithms, greedy-problems-3]
merged_from: []
---

A greedy algorithm builds its answer one step at a time, takes the choice that looks best by a fixed rule, and never takes a choice back. The chapter on [greedy algorithms](/greedy-algorithms#greedy-idea) explained when such a rule can be trusted: an [exchange argument](/greedy-algorithms#exchange-argument) shows that swapping the greedy choice into any best answer does not make it worse. The earlier practice chapters used that idea on sorted lists, running totals and furthest reach. This chapter starts the second round of greedy problems, and both problems here need only a table of 26 cells, one for each letter. The first problem needs the count of every letter. The second needs the last position of every letter.

## How to recognise this pattern {#recognise}

Four signs point to this kind of greedy problem.

- Tasks have a cool-down, or equal items must be spread apart. The most frequent item forms a skeleton and every other item fills a gap in it.
- A sequence is cut into as many parts as possible so that nothing crosses a boundary. Every allowed boundary can be taken, and the allowed ones are found from last occurrences.
- Only a number or the sizes of the parts are asked for, and the schedule or the parts themselves are not required. Counting then replaces any simulation.
- A one-line reason explains why the rule is safe, such as "the most frequent letter decides the length" or "a part must reach the last occurrence of every letter inside it".

A problem with tasks of different lengths or deadlines needs a heap or a sort by deadline. Parts that must satisfy a sum, or amounts that depend on earlier choices, call for dynamic programming. The first problem below asks for the shortest schedule with a cool-down, and the second cuts a string into the most parts that share no letter.

## Fewest slots with a cool-down {#lc621}

Practise it on LeetCode: 621. Task Scheduler.

A string of capital letters lists tasks, and each letter is one kind of task. Every task takes exactly one slot, and a slot can also stay idle. Two runs of the same letter must have at least `cool` slots between them, and different letters have no such rule. The task is to find the fewest slots that finish all tasks. The order of the tasks in the string does not matter, because we are free to run them in any order.

Our example is `AAAABBC` with `cool = 2`. The answer is 10, and one schedule that reaches it is `A B C A B _ A _ _ A`, where the underscore marks an idle slot. A second example, `ABCDEF` with `cool = 1`, needs 6 slots and no idle slot at all.

### Brute force {#lc621-brute}

One brute force simulates the schedule slot by slot. In every slot it runs the allowed letter with the most tasks left, or stays idle when no letter is allowed. Each slot looks at 26 letters, so the cost is the number of slots times 26. The program below also contains an exact search that tries every choice, which is the real brute force: it explores states made of the tasks left per letter and the letters run in the last few slots. Even for at most 8 tasks, at most 4 letters and a cool-down of at most 3, that is up to 820000 states. The search is only usable on tiny inputs, and it confirms the formula of the next section on them.

<details><summary>Brute force program</summary>

```c title="task_slots_brute.c"
#include <stdio.h>
#include <string.h>

/* Exact brute force for small inputs (at most 4 different letters, at most 8
   tasks, cool at most 3): breadth first search over states
   (tasks left per letter, the letters run in the last cool slots).
   Each step is one slot: run an allowed letter or idle. Returns -1 when the
   input is outside these limits. */
int task_slots_brute(const char t[], int len, int cool)
{
    static int seen[9 * 9 * 9 * 9 * 125];
    static int queue[9 * 9 * 9 * 9 * 125], dist[9 * 9 * 9 * 9 * 125];
    int cnt[4] = {0, 0, 0, 0}, letters[4], k = 0, i, j, head = 0, tail = 0;
    int hsize = 1, rem0 = 0, radix = 1;

    if (len > 8 || cool > 3)
        return -1;
    for (i = 0; i < len; i++) {
        for (j = 0; j < k; j++)
            if (letters[j] == t[i])
                break;
        if (j == k) {
            if (k == 4)
                return -1;
            letters[k++] = t[i];
        }
        cnt[j]++;
    }
    for (i = 0; i < cool; i++)
        hsize *= 5;                 /* history: cool digits, each 0 (idle) or 1..4 */
    for (i = 0; i < 4; i++) {
        rem0 += cnt[i] * radix;
        radix *= 9;
    }
    memset(seen, 0, sizeof seen);
    /* state = hist * 6561 + rem, rem = c0 + 9 c1 + 81 c2 + 729 c3 */
    queue[tail] = 0 * 6561 + rem0;
    dist[tail++] = 0;
    seen[rem0] = 1;
    while (head < tail) {
        int st = queue[head], d = dist[head++];
        int rem = st % 6561, hist = st / 6561, c, nrem, nh, r[4], allowed, h2;
        if (rem == 0)
            return d;
        for (i = 0, h2 = rem; i < 4; i++, h2 /= 9)
            r[i] = h2 % 9;
        for (c = 0; c <= 4; c++) {          /* 0 = idle, 1..4 = run letter c - 1 */
            nrem = rem;
            if (c > 0) {
                if (r[c - 1] == 0)
                    continue;
                allowed = 1;
                for (i = 0, h2 = hist; i < cool; i++, h2 /= 5)
                    if (h2 % 5 == c)
                        allowed = 0;
                if (!allowed)
                    continue;
                for (i = 0, j = 1; i < c - 1; i++)
                    j *= 9;
                nrem = rem - j;
            }
            nh = cool == 0 ? 0 : (hist * 5 + c) % hsize;
            if (!seen[nh * 6561 + nrem]) {
                seen[nh * 6561 + nrem] = 1;
                queue[tail] = nh * 6561 + nrem;
                dist[tail++] = d + 1;
            }
        }
    }
    return -1;
}

/* Second reference for larger inputs: simulate slot by slot, always running the
   allowed letter with the most tasks left (idle if none is allowed). */
int task_slots_sim(const char t[], int len, int cool)
{
    int left[26] = {0}, last[26], i;
    int slot = 0, done = 0, best;
    for (i = 0; i < len; i++)
        left[t[i] - 'A']++;
    for (i = 0; i < 26; i++)
        last[i] = -1000000;
    while (done < len) {
        best = -1;
        for (i = 0; i < 26; i++)
            if (left[i] > 0 && slot - last[i] > cool
                && (best < 0 || left[i] > left[best]))
                best = i;
        if (best >= 0) {
            left[best]--;
            last[best] = slot;
            done++;
        }
        slot++;
    }
    return slot;
}

int main(void)
{
    printf("slots: %d\n", task_slots_brute("AAAABBC", 7, 2));
    printf("slots: %d\n", task_slots_brute("AABB", 4, 1));
    return 0;
}
```

```text output-of="task_slots_brute.c"
slots: 10
slots: 4
```

</details>

### The key observation {#lc621-idea}

Let `most` be the highest count of any letter, and let `ties` be the number of letters that reach that count. The letter with the highest count needs the most spacing. Between two of its runs there must be `cool` other slots, so it builds `most - 1` frames of length `cool + 1`: the letter itself followed by `cool` slots. After the last frame only one more row is needed, and it contains one run of every letter that reaches the highest count. This gives $(most - 1) \cdot (cool + 1) + ties$ slots.

In our example the letter `A` has the highest count, 4, and it is alone, so `most` is 4 and `ties` is 1. There are 3 frames of length 3, and the final row holds only the last `A`, which gives $3 \cdot 3 + 1 = 10$ slots. The letters `B` and `C` are fillers for the empty places inside the frames. If there are more tasks than the frames have places, the fillers overflow the frames and no slot needs to stay idle. The answer is then simply the number of tasks. So the answer is the larger of the two values.

The formula is a lower bound for two reasons. The most frequent letter alone needs $(most - 1) \cdot (cool + 1) + 1$ slots, and every other letter with the same count needs one more slot in the last row. No schedule is shorter than the number of tasks either. It is also reachable: filling the frames round by round, always with the allowed letter that has the most tasks left, is what the simulation does. This is the same counting idea as in the [task scheduler section](/greedy-algorithms#task-scheduler) of the greedy chapter.

### The solution in C {#lc621-code}

The function makes one pass over the string to fill `count`, then one pass over the 26 counts to find `most` and `ties`. In the second loop the first branch fires when a letter beats the current highest count, and then `ties` restarts at 1. The `else if` branch fires when a letter equals the highest count, and `ties` grows. The test `most > 0` keeps letters that never occur, whose count is 0, from being counted while `most` is still 0. The last two lines apply the formula and return the larger of the formula and `len`.

```c id="lc621-core"
int task_slots(const char t[], int len, int cool)
{
    int count[26] = {0}, i, most = 0, ties = 0, slots;
    for (i = 0; i < len; i++)
        count[t[i] - 'A']++;
    for (i = 0; i < 26; i++) {
        if (count[i] > most) {
            most = count[i];
            ties = 1;
        } else if (count[i] == most && most > 0)
            ties++;
    }
    slots = (most - 1) * (cool + 1) + ties;
    return slots > len ? slots : len;
}
```

<details><summary>Full program</summary>

```c title="task_slots.c"
#include <stdio.h>

/* t is a string of task letters 'A'..'Z'. The same letter must have at least
   cool other slots between two runs. Every slot runs one task or stays idle.
   Returns the fewest slots needed for all tasks. */
int task_slots(const char t[], int len, int cool)
{
    int count[26] = {0}, i, most = 0, ties = 0, slots;
    for (i = 0; i < len; i++)
        count[t[i] - 'A']++;
    for (i = 0; i < 26; i++) {
        if (count[i] > most) {
            most = count[i];
            ties = 1;
        } else if (count[i] == most && most > 0)
            ties++;
    }
    slots = (most - 1) * (cool + 1) + ties;
    return slots > len ? slots : len;
}

int main(void)
{
    int r1, r2;
    r1 = task_slots("AAAABBC", 7, 2);
    r2 = task_slots("ABCDEF", 6, 1);
    printf("slots: %d\n", r1);
    printf("slots: %d\n", r2);
    return 0;
}
```

</details>

```text id="lc621-out" output-of="task_slots.c"
slots: 10
slots: 6
```

<SeeLink src="verify/see/task_slots.c" output="lc621-out" label="Step through this in See" />

### Trace on our example {#lc621-trace}

The trace below is the program's own account of the run. For the first batch it adds the letters one at a time, so `count` ends as 4 for `A`, 2 for `B` and 1 for `C`. Then it scans the 26 counts. The letter `A` has 4, which beats the starting `most` of 0, so `most` becomes 4 and `ties` becomes 1. The letters `B` and `C` have fewer tasks and are skipped. The formula gives $(4 - 1) \cdot (2 + 1) + 1 = 10$, and the number of tasks is 7, so the answer is 10.

In the second batch every one of the six letters has count 1. The first letter sets `most` to 1, and each later letter equals it, so `ties` grows to 6. The formula gives $(1 - 1) \cdot (1 + 1) + 6 = 6$, which equals the number of tasks, and the answer is 6. The third batch is `AABB` with `cool = 1`. Both letters have count 2, so `ties` is 2 and the formula gives $(2 - 1) \cdot (1 + 1) + 2 = 4$. The schedule `A B A B` has no idle slot.

<details><summary>Trace of the run</summary>

```text id="lc621-trace" output-of="task_slots_trace.c"
== first batch, cool = 2
task A: count of A is 1
task A: count of A is 2
task A: count of A is 3
task A: count of A is 4
task B: count of B is 1
task B: count of B is 2
task C: count of C is 1
letter A has 4: new most = 4, ties = 1
letter B has 2: less than most 4, skip
letter C has 1: less than most 4, skip
(most - 1) * (cool + 1) + ties = (4 - 1) * (2 + 1) + 1 = 10, len = 7, answer 10
== second batch, cool = 1
task A: count of A is 1
task B: count of B is 1
task C: count of C is 1
task D: count of D is 1
task E: count of E is 1
task F: count of F is 1
letter A has 1: new most = 1, ties = 1
letter B has 1: equal to most, ties = 2
letter C has 1: equal to most, ties = 3
letter D has 1: equal to most, ties = 4
letter E has 1: equal to most, ties = 5
letter F has 1: equal to most, ties = 6
(most - 1) * (cool + 1) + ties = (1 - 1) * (1 + 1) + 6 = 6, len = 6, answer 6
== third batch, cool = 1
task A: count of A is 1
task A: count of A is 2
task B: count of B is 1
task B: count of B is 2
letter A has 2: new most = 2, ties = 1
letter B has 2: equal to most, ties = 2
(most - 1) * (cool + 1) + ties = (2 - 1) * (1 + 1) + 2 = 4, len = 4, answer 4
```

</details>

### Cost and edge cases {#lc621-cost}

The first pass costs $O(n)$ for $n$ tasks, and the second pass always looks at 26 counts, which is a constant. The total time is $O(n)$. The count table has 26 cells, so the extra space is $O(1)$. The simulation of the brute force needs about $26$ steps for each of the answer's slots, which is more work than one pass over the string and still correct only because the formula agrees with it.

Edge cases:

- One task, such as `A` with a cool-down of 5: the formula gives $(1 - 1) \cdot 6 + 1 = 1$, so one slot.
- A cool-down of 0: the formula becomes `most - 1 + ties`, which never exceeds the number of tasks, so the answer is the number of tasks.
- All tasks equal, such as `AAA` with `cool = 2`: there are 2 frames of length 3 and a last row of 1, so 7 slots, and 4 of them idle.
- Many letters tied for the highest count, such as `AAABBB` with `cool = 2`: `ties` is 2 and the answer is $2 \cdot 3 + 2 = 8$.
- Many different letters with small counts: the formula falls below the number of tasks, so the maximum with `len` returns `len`.

> [!NOTE] Interview corner
> **What to say aloud.** "Only the counts matter. The most frequent letter makes `most - 1` frames of length `cool + 1`, and the last row holds one run for each letter that reaches that count. Everything else is filler. If there are more tasks than the frames can hold, no slot is idle, so the answer is the larger of the formula and the number of tasks. The time is $O(n)$ and the extra space is $O(1)$."
>
> **Usual follow-ups.** If you must print the schedule, repeat the simulation: in every slot run the allowed letter with the most tasks left, using a max-heap and a waiting queue. If each task takes a different time, the counting argument no longer applies and a heap is needed. If the cool-down is a different number for each letter, the frames have different lengths and the formula does not hold.
>
> **Classic mistakes.** Forgetting `ties`, which gives 9 instead of 10 whenever two letters share the highest count; forgetting the maximum with the number of tasks; using `cool` instead of `cool + 1` as the frame length; and counting the last frame with its idle slots, although the last row needs only the tied letters.

<Quiz id="q1" />

<Quiz id="q2" />

## Cut into parts that share no letter {#lc763}

Practise it on LeetCode: 763. Partition Labels.

A string of lower case letters must be cut from left to right into pieces so that no letter appears in two different pieces. Every occurrence of a letter has to land in the same piece. The task is to make as many pieces as possible and report the sizes of the pieces in order. A string whose first and last letters are equal is a single piece, and the empty string has 0 pieces.

Our example is `cabcadeffeghg`, which has 13 letters. The answer is 4 pieces of sizes 5, 1, 4 and 3, namely `cabca`, `d`, `effe` and `ghg`. A second string, `abab`, gives a single piece of size 4, because `a` and `b` each appear in both halves.

### Brute force {#lc763-brute}

A cut may follow each of the first $n - 1$ letters or may be left out, which gives $2^{n-1}$ ways to cut a string of $n$ letters. The brute force tries every way with a bit mask. For each way it reads the string once and checks that every letter stays in one piece, and it keeps the valid way with the most pieces. For our 13 letters that is 4096 ways with 13 steps each, a small job. For a string of 500 letters there are $2^{499}$ ways, which no computer finishes.

<details><summary>Brute force program</summary>

```c title="cut_parts_brute.c"
#include <stdio.h>

/* Brute force: a cut may or may not follow each of the first len - 1
   letters, so there are 2 to the power (len - 1) ways to cut. Try them all,
   keep a way only if no letter lands in 2 parts, and take the one with the
   most parts. For len up to about 20. Writes the sizes into out[]. */
static int valid(const char s[], int len, unsigned mask)
{
    int part[26], i, p = 0, seen[26] = {0};
    for (i = 0; i < len; i++) {
        int c = s[i] - 'a';
        if (seen[c] && part[c] != p)
            return 0;
        seen[c] = 1;
        part[c] = p;
        if (mask & (1u << i))
            p++;
    }
    return 1;
}

int cut_parts_brute(const char s[], int len, int out[])
{
    unsigned mask, best_mask = 0;
    int best = 0, i, k, size;
    if (len == 0)
        return 0;
    for (mask = 0; mask < (1u << (len - 1)); mask++) {
        int parts = 1;
        for (i = 0; i < len - 1; i++)
            if (mask & (1u << i))
                parts++;
        if (parts > best && valid(s, len, mask)) {
            best = parts;
            best_mask = mask;
        }
    }
    k = 0;
    size = 0;
    for (i = 0; i < len; i++) {
        size++;
        if (i == len - 1 || (best_mask & (1u << i))) {
            out[k++] = size;
            size = 0;
        }
    }
    return best;
}

static void show(const char s[], int len)
{
    int out[64], k, i;
    k = cut_parts_brute(s, len, out);
    printf("%s: %d parts, sizes", s, k);
    for (i = 0; i < k; i++)
        printf(" %d", out[i]);
    printf("\n");
}

int main(void)
{
    show("cabcadeffeghg", 13);
    show("abab", 4);
    return 0;
}
```

```text output-of="cut_parts_brute.c"
cabcadeffeghg: 4 parts, sizes 5 1 4 3
abab: 1 parts, sizes 4
```

</details>

### The key observation {#lc763-idea}

A cut after position $i$ is allowed exactly when no letter occurs both at or before $i$ and after $i$. Allowed cuts do not interfere with each other, so the best answer takes every allowed cut. To find them in one pass, store for every letter its last position. Walk through the string from left to right. The current piece must reach at least as far as the last position of every letter it has seen, so we keep that furthest reach in a variable `end`. When the position $i$ reaches `end`, no letter of the piece appears later, and we cut there.

The staying-ahead argument for correctness goes as follows. The first cut of the greedy method is the earliest allowed cut. The first cut of any valid answer is at the same place or later. Moving that cut to the earliest allowed place leaves the rest of the string as the same problem on a shorter string, so the greedy answer has at least as many pieces as any other.

In our example the letter `c` at position 0 reappears at position 3, and `a` at position 1 reappears at position 4. Nothing in positions 0 to 4 appears after position 4, so the first piece is `cabca`.

### The solution in C {#lc763-code}

The first loop fills the table `last` with the final index of each letter, because later writes overwrite earlier ones. The second loop keeps `end` as the furthest last position among the letters seen in the current piece, and `start` as the first index of the current piece. When `i == end`, the piece from `start` to `end` is complete, its size is `end - start + 1`, and the next piece starts at `i + 1`. The helper `show` prints the sizes. The complete program with `main` is in the Full program box.

```c id="lc763-core"
int cut_parts(const char s[], int len, int out[])
{
    int last[26] = {0}, i, end = 0, start = 0, parts = 0;
    for (i = 0; i < len; i++)
        last[s[i] - 'a'] = i;
    for (i = 0; i < len; i++) {
        if (last[s[i] - 'a'] > end)
            end = last[s[i] - 'a'];
        if (i == end) {
            out[parts++] = end - start + 1;
            start = i + 1;
        }
    }
    return parts;
}

static void show(const char s[], int len)
{
    int out[64], k, i;
    k = cut_parts(s, len, out);
    printf("%s: %d parts, sizes", s, k);
    for (i = 0; i < k; i++)
        printf(" %d", out[i]);
    printf("\n");
}
```

<details><summary>Full program</summary>

```c title="cut_parts.c"
#include <stdio.h>

/* s holds len lower case letters. Cut it into as many parts as possible so
   that no letter appears in 2 different parts. Writes the part lengths into
   out[], left to right, and returns how many parts there are. */
int cut_parts(const char s[], int len, int out[])
{
    int last[26] = {0}, i, end = 0, start = 0, parts = 0;
    for (i = 0; i < len; i++)
        last[s[i] - 'a'] = i;
    for (i = 0; i < len; i++) {
        if (last[s[i] - 'a'] > end)
            end = last[s[i] - 'a'];
        if (i == end) {
            out[parts++] = end - start + 1;
            start = i + 1;
        }
    }
    return parts;
}

static void show(const char s[], int len)
{
    int out[64], k, i;
    k = cut_parts(s, len, out);
    printf("%s: %d parts, sizes", s, k);
    for (i = 0; i < k; i++)
        printf(" %d", out[i]);
    printf("\n");
}

int main(void)
{
    show("cabcadeffeghg", 13);
    show("abab", 4);
    return 0;
}
```

</details>

```text id="lc763-out" output-of="cut_parts.c"
cabcadeffeghg: 4 parts, sizes 5 1 4 3
abab: 1 parts, sizes 4
```

<SeeLink src="verify/see/cut_parts.c" output="lc763-out" label="Step through this in See" />

### Trace on our example {#lc763-trace}

The trace starts from the table of last positions: `a` ends at 4, `b` at 2, `c` at 3, `d` at 5, `e` at 9, `f` at 8, `g` at 12 and `h` at 11. At $i = 0$ the letter `c` ends at 3, so `end` grows to 3. At $i = 1$ the letter `a` ends at 4, so `end` grows to 4. Positions 2, 3 and 4 hold letters that end at 2, 3 and 4, none beyond `end`, so `end` stays 4. At $i = 4$ we have `i == end`, and the first piece is positions 0 to 4, size 5.

Position 5 holds `d`, which ends at 5, and it is also the cut position, so the second piece has size 1. At position 6 the letter `e` ends at 9, so `end` grows to 9. The two `f` letters end at 8 and do not extend it. At $i = 9$ the third piece is positions 6 to 9, size 4. Finally `g` ends at 12, `h` at 11, and the last piece covers positions 10 to 12, size 3. The second string `abab` has `a` ending at 2 and `b` at 3, so `end` reaches 3 only at the last position and there is one piece of size 4.

<details><summary>Trace of the run</summary>

```text id="lc763-trace" output-of="cut_parts_trace.c"
== first string, len = 13
last: a 4 b 2 c 3 d 5 e 9 f 8 g 12 h 11
i = 0, s[i] = c, last 3: end grows to 3
i = 1, s[i] = a, last 4: end grows to 4
i = 2, s[i] = b, last 2: end stays 4
i = 3, s[i] = c, last 3: end stays 4
i = 4, s[i] = a, last 4: end stays 4
  i == end: cut, part 1 is s[0..4], size 5, start = 5
i = 5, s[i] = d, last 5: end grows to 5
  i == end: cut, part 2 is s[5..5], size 1, start = 6
i = 6, s[i] = e, last 9: end grows to 9
i = 7, s[i] = f, last 8: end stays 9
i = 8, s[i] = f, last 8: end stays 9
i = 9, s[i] = e, last 9: end stays 9
  i == end: cut, part 3 is s[6..9], size 4, start = 10
i = 10, s[i] = g, last 12: end grows to 12
i = 11, s[i] = h, last 11: end stays 12
i = 12, s[i] = g, last 12: end stays 12
  i == end: cut, part 4 is s[10..12], size 3, start = 13
answer: 4 parts
== second string, len = 4
last: a 2 b 3
i = 0, s[i] = a, last 2: end grows to 2
i = 1, s[i] = b, last 3: end grows to 3
i = 2, s[i] = a, last 2: end stays 3
i = 3, s[i] = b, last 3: end stays 3
  i == end: cut, part 1 is s[0..3], size 4, start = 4
answer: 1 parts
```

</details>

### Cost and edge cases {#lc763-cost}

Filling `last` takes $O(n)$ and the second loop takes $O(n)$, so the total is $O(n)$ time. The table has 26 cells and the output holds at most $n$ sizes, so the extra space apart from the output is $O(1)$. The brute force needs $2^{n-1}$ times $n$ steps, so the single pass is the difference between a few thousand steps and a task that cannot finish for long strings.

Edge cases:

- The empty string has no pieces, and the loops never run.
- A single letter is one piece of size 1.
- All letters different, such as `abcdef`: every position is a cut and the answer is 6 pieces of size 1.
- All letters equal, such as `aaaa`: the last position of `a` is 3, so there is one piece of size 4.
- The first and last letters equal: the piece reaches the end of the string, so the answer is one piece.

> [!NOTE] Interview corner
> **What to say aloud.** "I record the last index of every letter. Then I scan from the left and keep `end`, the furthest last index of any letter in the current piece. When my index reaches `end`, nothing in the piece appears later, so I close the piece and start the next one. Every allowed cut is taken, so the piece count is the largest possible. The time is $O(n)$ and the extra space is $O(1)$."
>
> **Usual follow-ups.** If the string may contain any character, replace the table of 26 cells with a table of 256 cells or a hash map. If you only need the number of pieces, drop `out` and `start` and count the cuts. If the pieces must have a minimum size, the problem changes and dynamic programming is the usual tool.
>
> **Classic mistakes.** Setting `end = i` instead of the last position of the letter; writing the size as `end - start` and missing the first element; forgetting to set `start = i + 1` after a cut; and comparing with the first occurrence instead of the last.

<Quiz id="q3" />

<Quiz id="q4" />

## What the two problems have in common {#common}

Neither problem builds a schedule or a list of parts to decide the answer. A table of 26 cells holds everything that matters. For the cool-down problem the table holds counts, and the answer comes from the highest count and the number of letters that share it. For the cutting problem the table holds last positions, and a cut is made whenever the running reach `end` meets the position `i`. Both run in $O(n)$ time with constant extra space.

As a last exercise, run the cutting method by hand on `mnmpqpqrr` and write the sizes of the pieces, then check your answer against the last quiz question. The next chapter continues the second round of greedy problems.

<Quiz id="q5" />
