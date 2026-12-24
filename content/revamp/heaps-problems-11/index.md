---
title: "Heaps, Round 2, 11: Assigning Meetings to Rooms"
slug: "heaps-problems-11"
date: "2026-12-24"
updated: "2026-12-24"
description: "Place meetings into numbered rooms in order of start time, delaying a meeting when every room is busy, and find the room that holds the most meetings. A free heap and a busy heap solve it in O(m log m)."
tags: [data-structures, algorithms, interview-problems, heaps, c]
series: "Data Structures and Algorithms"
series_order: 278
teaches: [lc2402-meeting-rooms-iii]
mentions: [binary-heap, shape-property, heap-order-property, array-index-math]
prerequisites: [heaps-priority-queues-and-heapsort, intervals-and-sweep-line, heaps-problems-10]
merged_from: []
---

A [min-heap](/heaps-priority-queues-and-heapsort#binary-heap) keeps the smallest key at index 0. A push puts the new key in the next leaf and [sifts it up](/heaps-priority-queues-and-heapsort#sift-up), and a pop moves the last key to the root and [sifts it down](/heaps-priority-queues-and-heapsort#sift-down). Both cost $O(\log n)$, and the whole structure is one array. The previous chapter, [Picking Projects for Capital](/heaps-problems-10), kept one heap of the choices that were affordable at the moment. This last heap chapter uses two heaps at once: one holds the rooms that are free and the other holds the rooms that are busy. A meeting moves a room from the first heap to the second, and the passing of time moves rooms back. Sorting by start time and sweeping through the meetings is the technique of [intervals and sweep line](/intervals-and-sweep-line), and here the sweep decides what each heap contains.

The chapter has one problem, a hard one: finding the room that holds the most meetings.

## Which room holds the most meetings {#lc2402}

Practise it on LeetCode: 2402. Meeting Rooms III.

An office has $n$ meeting rooms numbered $0$ to $n - 1$. Each meeting is a pair (start, end), and its room is busy from the start up to but not including the end, so a meeting that ends at 5 and a meeting that starts at 5 can use the same room. All start times are different. The meetings are handled in order of their start time, with three rules.

1. A meeting goes into the free room with the lowest number.
2. If every room is busy, the meeting waits until the first room becomes free. That is the room whose current meeting ends earliest, and when two rooms end at the same moment, the one with the lower number. The meeting then runs there for its original length, so it starts later and ends later.
3. A delayed meeting does not change the order. The next meeting to handle is still the next one by its original start time.

The answer is the room that holds the most meetings, and the lowest room number if several rooms tie.

Our example has $n = 3$ rooms and seven meetings, given in no particular order: (3,4) (0,10) (12,13) (6,8) (1,5) (4,9) (2,7). Sorted by start they are (0,10) (1,5) (2,7) (3,4) (4,9) (6,8) (12,13). The three rooms end with 2, 3 and 2 meetings, so the answer is room 1.

Before reading on, find the first meeting that has to wait. The first three meetings take rooms 0, 1 and 2 and keep them busy until 10, 5 and 7. The meeting (3,4) arrives at time 3, when all rooms are busy. Room 1 becomes free first, at 5, so the meeting runs in room 1 from 5 to 6.

### Brute force {#lc2402-brute}

The direct method follows the rules literally. Sort the meetings by start. Keep an array `until` with the time at which each room becomes free. For each meeting scan the rooms from 0 upward and take the first room with `until[r] <= start`. If there is none, scan again for the room with the smallest `until` value, the lowest number on a tie, and start the meeting there at that time. At the end scan the counts for the largest one.

Sorting costs $O(m \log m)$ for $m$ meetings. Each meeting then scans the $n$ rooms once or twice, so the scans cost $O(mn)$. With the usual limits of 100 rooms and 100000 meetings that is about 10000000 steps, which is fast enough, so this version is a correct answer to the problem as stated. An interviewer will still ask what happens with 100000 rooms, where the scans cost ten billion steps. The program in the box prints the same counts as the heap version on our example.

<details><summary>Brute force program</summary>

```c title="meeting_rooms_brute.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXR_B 128

static int by_start_b(const void *x, const void *y)
{
    const int *p = (const int *)x;
    const int *q = (const int *)y;
    return (p[0] > q[0]) - (p[0] < q[0]);
}

/* Brute force: for every meeting scan all n rooms.
   until[r] = the time room r becomes free. */
int busiest_room_brute(int m[][2], int nm, int n,
                       int cnt[])
{
    long until[MAXR_B];
    int i, r, pick, best = 0;

    qsort(m, (size_t)nm, sizeof m[0], by_start_b);
    for (r = 0; r < n; r++) {
        until[r] = 0;
        cnt[r] = 0;
    }
    for (i = 0; i < nm; i++) {
        long s = m[i][0], e = m[i][1];
        pick = -1;
        for (r = 0; r < n; r++)   /* lowest free */
            if (until[r] <= s) {
                pick = r;
                break;
            }
        if (pick < 0) {       /* none: wait for */
            pick = 0;         /* the earliest end */
            for (r = 1; r < n; r++)
                if (until[r] < until[pick])
                    pick = r;
            e = until[pick] + (e - s);
        }
        until[pick] = e;
        cnt[pick]++;
    }
    for (r = 1; r < n; r++)
        if (cnt[r] > cnt[best])
            best = r;
    return best;
}

int main(void)
{
    int m[7][2] = {{3, 4}, {0, 10}, {12, 13}, {6, 8},
                   {1, 5}, {4, 9}, {2, 7}};
    int cnt[3], r, best;

    best = busiest_room_brute(m, 7, 3, cnt);
    printf("meetings per room:");
    for (r = 0; r < 3; r++)
        printf(" %d", cnt[r]);
    printf("\nbusiest room: %d\n", best);
    return 0;
}
```

```text output-of="meeting_rooms_brute.c"
meetings per room: 2 3 2
busiest room: 1
```

</details>

### The key observation {#lc2402-idea}

Every meeting asks two questions. Which free room has the lowest number? If there is no free room, which busy room frees first? Both ask for a minimum of a set that changes all the time, and a min-heap answers that kind of question in $O(\log n)$. So we keep two heaps.

- The free heap holds the rooms that are free, ordered by room number.
- The busy heap holds the rooms that are in use, ordered by the time their meeting ends, and by room number when two ends are equal.

The equal-end rule in the busy heap is exactly the tie rule of the problem, so one comparison function serves both heaps: smaller key first, and on equal keys the smaller room number. In the free heap the key is the room number itself.

Before placing a meeting that starts at time $s$, move every busy room whose end is at most $s$ into the free heap. The comparison must be "at most", because a room whose meeting ends exactly at $s$ is free at $s$. Then there are two cases. If the free heap is not empty, pop it and use that room, and push it into the busy heap with the meeting's end as the key. If it is empty, pop the busy heap, which gives the room that frees first, and push it back with its end moved later by the length of the meeting. The meeting keeps its length, so a delayed meeting ends later than it was planned to. Each meeting enters the busy heap once and leaves it at most once, which gives the running time derived below.

<Quiz id="q1" />

### The solution in C {#lc2402-code}

The program uses a small `struct item` with a `long key` and an `int id`, and a `struct heap` that holds an array of items and a count. The function `before` returns 1 when its first item has the smaller key, or an equal key and the smaller id. The functions `push` and `pop` are the sift up and sift down of the [heaps chapter](/heaps-priority-queues-and-heapsort#sift-up), with `before` in place of `<`. They are in the Full program box. The first part of `busiest_room` sorts the meetings and fills the free heap.

```c id="lc2402-core"
/* m[i][0] = start, m[i][1] = end of meeting i;
   the array is sorted by start in place. Rooms
   0..n-1. cnt[r] = meetings held in room r.
   Returns the room with most meetings, the
   lowest number on a tie. */
int busiest_room(int m[][2], int nm, int n,
                 int cnt[])
{
    struct heap fr, bz;   /* free, busy rooms */
    struct item it;
    int i, best = 0;
    long s, e;

    qsort(m, (size_t)nm, sizeof m[0], by_start);
    fr.n = bz.n = 0;
    for (i = 0; i < n; i++) {
        it.key = i;
        it.id = i;
        push(&fr, it);    /* free: key = room */
        cnt[i] = 0;
    }
```

The qsort call orders the meetings by start time. Both heaps start empty. The loop pushes every room into the free heap with its number as key and id, and sets its count to 0. The second part is the loop over the meetings, followed by the search for the busiest room.

```c id="lc2402-core2"
    for (i = 0; i < nm; i++) {
        s = m[i][0];
        e = m[i][1];
        while (bz.n > 0 && bz.a[0].key <= s) {
            it = pop(&bz);    /* ended, free again */
            it.key = it.id;
            push(&fr, it);
        }
        if (fr.n > 0) {
            it = pop(&fr);    /* lowest free room */
            it.key = e;
        } else {
            it = pop(&bz);    /* the first to end */
            it.key += e - s;  /* same length */
        }
        push(&bz, it);    /* busy: key = end */
        cnt[it.id]++;
    }
    for (i = 1; i < n; i++)
        if (cnt[i] > cnt[best])
            best = i;
    return best;
}
```

The while loop looks at the root of the busy heap. As long as that room's end is at most the current start `s`, the room is popped, its key is set back to its room number and it is pushed into the free heap. After the loop, every room whose meeting is over is in the free heap. If the free heap has a room, the pop gives the lowest number, and the key becomes the meeting's end `e`. Otherwise the busy root is the room that frees first, and `it.key += e - s` moves its end by the length of the meeting, which is the same as starting the meeting at the old end. Either way the room goes into the busy heap and its count grows by one. The final loop takes the first room with the largest count, which is the lowest number on a tie because it uses `>` and not `>=`. The key is a `long`, because delays add up, as the section on cost explains.

<details><summary>Full program</summary>

```c title="meeting_rooms.c"
#include <stdio.h>
#include <stdlib.h>

#define MAXR 128   /* rooms at most */

struct item {
    long key;      /* what the heap orders by */
    int id;        /* room; smaller id wins a tie */
};

struct heap {
    struct item a[MAXR];
    int n;
};

/* 1 if x must come out before y: smaller key,
   and on an equal key the smaller id */
static int before(struct item x, struct item y)
{
    return x.key < y.key
        || (x.key == y.key && x.id < y.id);
}

static void swap(struct item *x, struct item *y)
{
    struct item t = *x;
    *x = *y;
    *y = t;
}

/* min-heap push: the new item sits in the next
   leaf and rises while it beats its parent */
static void push(struct heap *h, struct item v)
{
    struct item *a = h->a;
    int i = h->n++;
    a[i] = v;
    while (i > 0) {
        int p = (i - 1) / 2;
        if (!before(a[i], a[p]))
            break;
        swap(&a[i], &a[p]);
        i = p;
    }
}

/* min-heap pop: the last item moves to the root
   and sinks below its smaller child */
static struct item pop(struct heap *h)
{
    struct item *a = h->a;
    struct item top = a[0];
    int i = 0, c, n = --h->n;
    a[0] = a[n];
    while (2 * i + 1 < n) {
        c = 2 * i + 1;
        if (c + 1 < n && before(a[c + 1], a[c]))
            c++;
        if (!before(a[c], a[i]))
            break;
        swap(&a[i], &a[c]);
        i = c;
    }
    return top;
}

static int by_start(const void *x, const void *y)
{
    const int *p = (const int *)x;
    const int *q = (const int *)y;
    return (p[0] > q[0]) - (p[0] < q[0]);
}

/* m[i][0] = start, m[i][1] = end of meeting i;
   the array is sorted by start in place. Rooms
   0..n-1. cnt[r] = meetings held in room r.
   Returns the room with most meetings, the
   lowest number on a tie. */
int busiest_room(int m[][2], int nm, int n,
                 int cnt[])
{
    struct heap fr, bz;   /* free, busy rooms */
    struct item it;
    int i, best = 0;
    long s, e;

    qsort(m, (size_t)nm, sizeof m[0], by_start);
    fr.n = bz.n = 0;
    for (i = 0; i < n; i++) {
        it.key = i;
        it.id = i;
        push(&fr, it);    /* free: key = room */
        cnt[i] = 0;
    }
    for (i = 0; i < nm; i++) {
        s = m[i][0];
        e = m[i][1];
        while (bz.n > 0 && bz.a[0].key <= s) {
            it = pop(&bz);    /* ended, free again */
            it.key = it.id;
            push(&fr, it);
        }
        if (fr.n > 0) {
            it = pop(&fr);    /* lowest free room */
            it.key = e;
        } else {
            it = pop(&bz);    /* the first to end */
            it.key += e - s;  /* same length */
        }
        push(&bz, it);    /* busy: key = end */
        cnt[it.id]++;
    }
    for (i = 1; i < n; i++)
        if (cnt[i] > cnt[best])
            best = i;
    return best;
}

int main(void)
{
    int m[7][2] = {{3, 4}, {0, 10}, {12, 13}, {6, 8},
                   {1, 5}, {4, 9}, {2, 7}};
    int cnt[3], r, best;

    best = busiest_room(m, 7, 3, cnt);
    printf("meetings per room:");
    for (r = 0; r < 3; r++)
        printf(" %d", cnt[r]);
    printf("\nbusiest room: %d\n", best);
    return 0;
}
```

</details>

```text id="lc2402-out" output-of="meeting_rooms.c"
meetings per room: 2 3 2
busiest room: 1
```

<SeeLink src="verify/see/meeting_rooms.c" output="lc2402-out" label="Step through this in See" />

### Trace on our example {#lc2402-trace}

The trace prints each heap in array order, and a busy entry is written as end:room. Because the busy heap is stored as an array, the order of the entries is the order of the array and not sorted order, but the smallest entry is always first.

At the start all three rooms are free, so the free heap is [0 1 2] and all counts are 0.

1. The meeting (0,10) finds no busy room. The free heap gives room 0, which is busy until 10. The counts are 1 0 0.
2. The meeting (1,5) takes room 1, busy until 5.
3. The meeting (2,7) takes room 2, busy until 7. The free heap is now empty and the busy heap is [5:1 10:0 7:2]. Room 1 is at the root because 5 is the smallest end.
4. The meeting (3,4) starts at 3. No busy room has ended, because the root ends at 5, and the free heap is empty. The root, room 1, ends first at 5. The meeting lasts 4 - 3 = 1, so it runs from 5 to 6 in room 1. The root of the busy heap becomes 6:1 and room 1 holds 2 meetings.
5. The meeting (4,9) starts at 4, and the earliest end is still room 1 at 6. It lasts 5, so it runs from 6 to 11 in room 1, which now holds 3 meetings. The busy heap is [7:2 10:0 11:1].
6. The meeting (6,8) starts at 6. The root has end 7, which is later than 6, so nothing is freed. Room 2 ends first. The meeting lasts 2 and runs from 7 to 9 in room 2, which now holds 2 meetings.
7. The meeting (12,13) starts at 12. The root of the busy heap ends at 9, which is at most 12, so room 2 becomes free. Then room 0 (end 10) and room 1 (end 11) become free in turn. The free heap now holds all three rooms and a pop gives the lowest, room 0. The meeting runs from 12 to 13 in room 0, which holds 2 meetings.

The final counts are 2 3 2. Room 1 has the most, with 3 meetings. The trace shows that a delayed meeting keeps its length, and that room 1 collects the delays because it is the first to free every time.

<details><summary>Trace of the run</summary>

```text id="lc2402-trace" output-of="meeting_rooms_trace.c"
sorted by start: (0,10) (1,5) (2,7) (3,4) (4,9) (6,8) (12,13)
all 3 rooms free
    free [0 1 2] busy [] cnt [0 0 0]
meeting (0,10)
  lowest free room 0 takes it, busy till 10
    free [1 2] busy [10:0] cnt [1 0 0]
meeting (1,5)
  lowest free room 1 takes it, busy till 5
    free [2] busy [5:1 10:0] cnt [1 1 0]
meeting (2,7)
  lowest free room 2 takes it, busy till 7
    free [] busy [5:1 10:0 7:2] cnt [1 1 1]
meeting (3,4)
  no room free: room 1 ends first at 5, meeting waits
  starts at 5, lasts 1, busy till 6
    free [] busy [6:1 10:0 7:2] cnt [1 2 1]
meeting (4,9)
  no room free: room 1 ends first at 6, meeting waits
  starts at 6, lasts 5, busy till 11
    free [] busy [7:2 10:0 11:1] cnt [1 3 1]
meeting (6,8)
  no room free: room 2 ends first at 7, meeting waits
  starts at 7, lasts 2, busy till 9
    free [] busy [9:2 11:1 10:0] cnt [1 3 2]
meeting (12,13)
  room 2 ended at 9 <= 12: free again
  room 0 ended at 10 <= 12: free again
  room 1 ended at 11 <= 12: free again
  lowest free room 0 takes it, busy till 13
    free [1 2] busy [13:0] cnt [2 3 2]
most meetings: room 1 with 3
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc2402-cost}

Sorting costs $O(m \log m)$. At the start, $n$ pushes put every room in the free heap. After that each meeting does one push into the busy heap and one pop from either heap. The while loop moves rooms from the busy heap to the free heap, and a room can leave the busy heap only after a meeting has pushed it there. Over the whole run the while loop therefore does at most $m$ pops and $m$ pushes in total, even though one meeting may free many rooms. No heap holds more than $n$ entries, so every heap operation costs $O(\log n)$, and the total is $O(m \log m + m \log n)$. When there are more rooms than meetings, the extra rooms are never needed, so $n$ can be taken as at most $m$ and the total is $O(m \log m)$. The memory is $O(n)$ for the two heaps and the counts, because the sort works in place.

For 100000 meetings and 100 rooms, each heap operation touches at most 7 levels, since $2^7 = 128$ is above 100. Even a few heap operations per meeting then cost well under 5000000 steps, against 10000000 for the scans. For 100000 rooms the scans cost ten billion steps, and each heap operation touches about 17 levels, so the heaps still need only a few million.

Overflow is a real concern. A delayed meeting starts at the end of a room, and delays pile up. If 100000 meetings, each 500000 long, all wait in one room, the last one ends near 50000000000, which is far more than an `int` holds. This is why the keys, `s` and `e` are `long`. On a platform where `long` has 32 bits, use `long long`.

Edge cases:

- One room: every meeting waits its turn. With one room and the meetings (0,10) (1,3) (2,3), the second meeting runs from 10 to 12 and the third from 12 to 13, so room 0 holds all 3.
- One meeting: with 3 rooms and the single meeting (5,6), room 0 holds it and the counts are 1 0 0.
- Back-to-back meetings: with 2 rooms and (0,5) (5,8), the end 5 is at most the start 5, so room 0 is reused and the counts are 2 0.
- Two rooms free at the same moment: with 2 rooms and (0,4) (1,4) (2,6), rooms 0 and 1 both end at 4 and the meeting (2,6) waits for the lower one, room 0. The counts are 2 1.
- Equal counts: with 2 rooms and (0,3) (1,4) each room holds one meeting, and the answer is room 0.
- More rooms than needed: with 4 rooms and (7,9) (2,3) (5,6), the meetings never overlap, so room 0 holds all 3.
- No meetings: all counts are 0 and the answer is room 0.

> [!NOTE] Interview corner
> **What to say aloud.** "I sort the meetings by start and handle them in that order. I keep two min-heaps: the free rooms ordered by number, and the busy rooms ordered by end time and then by room number. Before each meeting I move every busy room whose end is at most the start into the free heap. If a room is free I take the lowest one. Otherwise I pop the busy room that ends first and delay the meeting there, keeping its length. Each meeting enters and leaves the busy heap once, so the time is $O(m \log m + m \log n)$ and the memory is $O(n)$." Then mention the scan version first as the baseline and say why the heaps are better when $n$ is large.
>
> **Usual follow-ups.** With 100000 rooms the scan version is too slow and the heaps are not. To return the count of every room, the array `cnt` already holds it. To report the total waiting time, add the difference between the delayed start and the original start whenever a meeting is delayed. If equal start times are allowed, sort by start and then by input index. Why does the busy heap compare the room number as well as the end? Two rooms that free at the same moment must give the lower number, as the problem states. Why `long`? Delays accumulate beyond the range of an `int`.
>
> **Classic mistakes.** Using `<` and not `<=` when freeing rooms, which keeps a room busy at the exact moment its meeting ends. Giving the delayed meeting the original end and not the old end plus its length. Freeing only one room before placing a meeting and leaving the other finished rooms in the busy heap. Comparing only the end times in the busy heap, so that ties go to the wrong room. Forgetting to sort by start. Using `int` for end times.

<Quiz id="q3" />

<Quiz id="q4" />

## Two heaps and one timetable {#two-heaps}

The problem has a set of rooms that changes with time and two questions about the minimum of it. A free heap and a busy heap answer them, a sort by start time fixes the order of the events, and a room moves from one heap to the other when time passes its end. Because every move costs $O(\log n)$ and each meeting causes a bounded number of moves, the whole run is $O(m \log m)$.

As a last exercise, change the program so that it also prints the total waiting time of all meetings, then run it by hand on one room with the meetings (0,10) (1,3) (2,3) and check the answer against the trace of the one-room edge case above. After that, allow equal start times, which needs one more key in the sort, and count how many meetings had to wait. This is the last chapter on heaps.
