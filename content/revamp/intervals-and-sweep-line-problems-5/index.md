---
title: "Intervals and Sweep Line, Round 2, 5: Car Pool Capacity by Difference Array and Booking Without Double Booking"
slug: "intervals-and-sweep-line-problems-5"
date: "2026-12-24"
updated: "2026-12-24"
description: "A difference array decides whether a shuttle ever carries more passengers than it has seats, and a sorted booking sheet with binary search accepts a request only when it clashes with nothing."
tags: [data-structures, algorithms, interview-problems, intervals-and-sweep-line, c]
series: "Data Structures and Algorithms"
series_order: 317
teaches: [lc1094-car-pooling, lc729-my-calendar-i]
mentions: [sort-by-start-merge-pass, difference-array-overlap-count]
prerequisites: [intervals-and-sweep-line, intervals-and-sweep-line-problems-4]
merged_from: []
---

[Merging, event points and difference arrays](/intervals-and-sweep-line) all rest on two habits. The first is to treat every range as half-open, $[\text{start}, \text{end})$, so that the end position is not inside the range and two ranges that touch do not overlap (the [two conventions](/intervals-and-sweep-line#conventions)). The second is to turn ranges into something that can be scanned: either a [difference array](/intervals-and-sweep-line#difference-array), where a running sum gives the number of ranges alive at each position, or a list sorted by start, where only neighbours can interact. The [previous chapter](/intervals-and-sweep-line-problems-4) used these ideas to count rooms and groups.

This chapter applies the same two habits to ranges that carry a weight and to ranges that arrive one at a time. The first problem asks whether a shuttle ever carries more passengers than it has seats, and the difference array answers it with a weighted running sum. The second problem asks for a booking sheet that accepts a request only when it clashes with nothing, and a sorted sheet with [binary search](/binary-search#lower-upper) answers each request by looking at two neighbours.

## Does the shuttle ever overflow? {#lc1094}

Practise it on LeetCode: 1094. Car Pooling.

A shuttle with `cap` seats drives forward along a route whose stops are numbered 0 to 1000. Booking number $k$ says that `people[k]` passengers get on at stop `from[k]` and get off at stop `to[k]`, where `from < to`. Passengers get off before new ones board at the same stop, so a booking from stop 1 to stop 5 and another from stop 5 to stop 9 are never on board together. The question is whether the shuttle can carry every booking without ever holding more than `cap` people. The answer is 1 for yes and 0 for no, and with no bookings it is always yes.

Our example has three bookings: 2 people from stop 1 to stop 5, 3 people from stop 3 to stop 7, and 2 people from stop 5 to stop 9. With 5 seats the answer is yes, and with 4 seats it is no, because at stop 3 there are $2 + 3 = 5$ people on board. How many people are on board at stop 5? The 2 from the first booking have just left and the 2 from the third have just boarded, so the load is $3 + 2 = 5$ and not 7.

### Brute force {#lc1094-brute}

The direct method looks at every stop and adds up the people of every booking that covers it. A booking covers stop $t$ when `from <= t < to`. The program in the box below does this for the 1001 stops and returns 0 as soon as one stop is over capacity.

The cost is 1001 stops times $n$ bookings, so $1001n$ additions. With 1000 bookings that is about a million steps, which a computer handles easily. The method is wasteful all the same, because a booking is added again at every stop it covers: a booking for the whole route is added 1001 times to learn something that was already known at its first stop. If the stops were times in seconds, with values up to a billion, the loop over all stops would be impossible.

<details><summary>Brute force program</summary>

```c title="shuttle_brute.c"
#include <stdio.h>

#define LAST 1000   /* the stops are 0 to LAST */

/* Brute force: at every stop t add up the passengers of every booking that is
   on board there (from <= t < to). Cost O(LAST * n). */
int shuttle_fits_brute(int cap, const int people[], const int from[],
                       const int to[], int n)
{
    int t, k, load;
    for (t = 0; t <= LAST; t++) {
        load = 0;
        for (k = 0; k < n; k++)
            if (from[k] <= t && t < to[k])
                load += people[k];
        if (load > cap)
            return 0;
    }
    return 1;
}

int main(void)
{
    int people[] = {2, 3, 2};
    int from[] = {1, 3, 5};
    int to[] = {5, 7, 9};
    printf("capacity 5: %d\n", shuttle_fits_brute(5, people, from, to, 3));
    printf("capacity 4: %d\n", shuttle_fits_brute(4, people, from, to, 3));
    return 0;
}
```

```text output-of="shuttle_brute.c"
capacity 5: 1
capacity 4: 0
```

</details>

### The key observation {#lc1094-idea}

The load at a stop is the sum of the people of the bookings that cover it, and a booking changes that load in only two places. It adds its people at the stop `from` and takes them away again at the stop `to`. Between those two stops the load simply stays as it was. So it is enough to write down the two changes of every booking in an array `d`, which is exactly the difference array of the interval chapter, and then walk the stops from left to right keeping a running sum. The running sum at stop $t$ is the load there, because the $+p$ of a booking is inside every prefix that reaches `from`, and its $-p$ cancels it in every prefix that reaches `to`.

The half-open rule needs no extra code. At stop 5 the first booking writes $-2$ and the third writes $+2$ into the same cell, and the cell becomes 0, so the people leaving and the people boarding cancel before the load is read. If a stop is over capacity, the answer is no for good, so the function can return at once.

### The solution in C {#lc1094-code}

The function has two loops. The array `d` has 1001 cells because the stops run from 0 to 1000, and `= {0}` sets every cell to zero. The first loop writes the two changes of each booking. The second loop is the running sum: `load += d[t]` moves the load from the previous stop to this one, and the test `load > cap` fires only when there are strictly more people than seats. A full shuttle is allowed, which is why the test is `>` and not `>=`.

```c id="lc1094-core"
#define LAST 1000   /* the stops are 0 to LAST */

/* Booking k: people[k] passengers get on at stop from[k] and get off at stop
   to[k] (0 <= from < to <= LAST), so they are gone before the next ones get
   on at that stop. Returns 1 if a shuttle with cap seats is never over full. */
int shuttle_fits(int cap, const int people[],
                 const int from[], const int to[],
                 int n)
{
    int d[LAST + 1] = {0}, k, t, load = 0;
    for (k = 0; k < n; k++) {
        d[from[k]] += people[k];
        d[to[k]] -= people[k];
    }
    for (t = 0; t <= LAST; t++) {
        load += d[t];
        if (load > cap)
            return 0;
    }
    return 1;
}
```

<details><summary>Full program</summary>

```c title="shuttle.c"
#include <stdio.h>

#define LAST 1000   /* the stops are 0 to LAST */

/* Booking k: people[k] passengers get on at stop from[k] and get off at stop
   to[k] (0 <= from < to <= LAST), so they are gone before the next ones get
   on at that stop. Returns 1 if a shuttle with cap seats is never over full. */
int shuttle_fits(int cap, const int people[],
                 const int from[], const int to[],
                 int n)
{
    int d[LAST + 1] = {0}, k, t, load = 0;
    for (k = 0; k < n; k++) {
        d[from[k]] += people[k];
        d[to[k]] -= people[k];
    }
    for (t = 0; t <= LAST; t++) {
        load += d[t];
        if (load > cap)
            return 0;
    }
    return 1;
}

int main(void)
{
    int people[] = {2, 3, 2};
    int from[] = {1, 3, 5};
    int to[] = {5, 7, 9};
    printf("capacity 5: %d\n", shuttle_fits(5, people, from, to, 3));
    printf("capacity 4: %d\n", shuttle_fits(4, people, from, to, 3));
    return 0;
}
```

</details>

```text id="lc1094-out" output-of="shuttle.c"
capacity 5: 1
capacity 4: 0
```

<SeeLink src="verify/see/shuttle.c" output="lc1094-out" label="Step through this in See" />

### Trace on our example {#lc1094-trace}

The box below prints the array after each booking and then the running sum, for 5 seats and then for 4 seats. Only stops 0 to 9 are shown.

After the first booking, `d[1]` is 2 and `d[5]` is $-2$. The second booking adds 3 at stop 3 and subtracts 3 at stop 7. The third booking adds 2 at stop 5, which turns `d[5]` from $-2$ into 0, and subtracts 2 at stop 9. The array is then `0 2 0 3 0 0 0 -3 0 -2`.

The running sum gives the loads 0, 2, 2, 5, 5, 5, 5, 2, 2, 0 for the stops 0 to 9. The largest load is 5. With 5 seats no stop is over capacity and the answer is 1. With 4 seats the walk stops at stop 3, where the load of 5 is greater than 4, and the answer is 0 without looking at the later stops.

<details><summary>Trace of the run</summary>

```text id="lc1094-trace" output-of="shuttle_trace.c"
capacity 5, d starts all 0
booking 0: 2 people from stop 1 to stop 5: d[1] += 2, d[5] -= 2
d = 0 2 0 0 0 -2 0 0 0 0
booking 1: 3 people from stop 3 to stop 7: d[3] += 3, d[7] -= 3
d = 0 2 0 3 0 -2 0 -3 0 0
booking 2: 2 people from stop 5 to stop 9: d[5] += 2, d[9] -= 2
d = 0 2 0 3 0 0 0 -3 0 -2
stop 0: d[0] = 0, load = 0
stop 1: d[1] = 2, load = 2
stop 2: d[2] = 0, load = 2
stop 3: d[3] = 3, load = 5
stop 4: d[4] = 0, load = 5
stop 5: d[5] = 0, load = 5
stop 6: d[6] = 0, load = 5
stop 7: d[7] = -3, load = 2
stop 8: d[8] = 0, load = 2
stop 9: d[9] = -2, load = 0
answer 1
capacity 4, d starts all 0
booking 0: 2 people from stop 1 to stop 5: d[1] += 2, d[5] -= 2
d = 0 2 0 0 0 -2 0 0 0 0
booking 1: 3 people from stop 3 to stop 7: d[3] += 3, d[7] -= 3
d = 0 2 0 3 0 -2 0 -3 0 0
booking 2: 2 people from stop 5 to stop 9: d[5] += 2, d[9] -= 2
d = 0 2 0 3 0 0 0 -3 0 -2
stop 0: d[0] = 0, load = 0
stop 1: d[1] = 2, load = 2
stop 2: d[2] = 0, load = 2
stop 3: d[3] = 3, load = 5, over capacity, stop
answer 0
```

</details>

<Quiz id="q1" />

### Cost and edge cases {#lc1094-cost}

The first loop runs $n$ times with two updates each, so it costs $O(n)$. The second loop runs at most 1001 times, which is a constant for this route. The total is $n + 1001$ steps, compared with $1001n$ for the brute force, and the extra space is the array of 1001 integers. If the stops were large numbers, we would sort the $2n$ events (position and change) and apply the changes in order, putting the drop-offs before the pick-ups at the same position, the [tie rule](/intervals-and-sweep-line#tie-rule). That costs $O(n \log n)$.

Edge cases that apply here:

- With no bookings the load is 0 everywhere, so the answer is 1 even for 0 seats.
- With 0 seats, one booking of 4 people makes the answer 0.
- A capacity equal to the peak load is fine: 4 seats and one booking of 4 people give 1.
- Two bookings of 3 people from stop 0 to stop 5 and from stop 5 to stop 9 fit into 3 seats, because they touch and are never together.
- A booking from stop 0 to stop 1000 writes into `d[1000]`, which is why the array needs 1001 cells and not 1000.
- Three identical bookings of 2 people add up to a load of 6.

> [!NOTE] Interview corner
> **Say aloud:** "The people on board at a stop are the sum over the bookings that cover it. Instead of looping over the bookings for every stop, I add $p$ at the pick-up and subtract $p$ at the drop-off, then take a running sum. The drop-off stop is exclusive, so people leave before others board. That is $O(n)$ plus the number of stops."
>
> **Ask first:** is the drop-off stop exclusive, how large can the stop numbers be (this decides between an array and sorted events), and can the capacity be 0?
>
> **Follow-ups:** the smallest capacity that works is the largest running sum, so keep a maximum instead of comparing; the first stop where the shuttle overflows is the stop where the test fires; for stop numbers up to a billion, sort the events as described above.
>
> **Classic mistakes:** treating the drop-off as inclusive by writing at `to + 1`, which makes touching bookings overlap; testing `d[t] > cap` instead of the running sum; an array of 1000 cells that the stop 1000 overflows; using `>=` so that a full shuttle is refused; not clearing the array between calls.

<Quiz id="q2" />

## Booking without a clash {#lc729}

Practise it on LeetCode: 729. My Calendar I.

A hall has a booking sheet that starts empty. A request asks for the hall from time `start` up to but not including time `end`, with `start < end`. The request is accepted only if it overlaps no booking that was accepted earlier, and a request may begin at the very moment another one ends. After an accepted request the hall remembers it. Requests arrive one at a time and each must be answered at once with 1 (accepted) or 0 (refused). In C this is a struct `Calendar` and a function `book(Calendar *c, int start, int end)`.

Our example sends seven requests in this order: $[10,20)$, $[15,25)$, $[20,30)$, $[5,10)$, $[8,12)$, $[2,6)$ and $[30,35)$. The answers are yes, no, yes, yes, no, no, yes. Try the sheet that holds $[10,20)$ and $[30,40)$ yourself: the request $[20,30)$ fits exactly between the two, while $[19,21)$ and $[25,35)$ each overlap one of them.

### Brute force {#lc729-brute}

The direct method compares the new request with every accepted booking. Two half-open ranges $[a,b)$ and $[c,d)$ overlap exactly when $a < d$ and $c < b$. If they are apart, one ends before the other starts and one of the two tests fails. If they touch, as $[10,20)$ and $[20,30)$ do, one of the tests is an equality and also fails, so touching is allowed.

With $n$ accepted bookings every request costs $O(n)$, and $n$ requests cost $O(n^2)$ in total. For a few hundred requests that is fast enough, but an interviewer wants to hear what can be done better, because the loop looks at bookings that cannot possibly matter.

<details><summary>Brute force program</summary>

```c title="booking_brute.c"
#include <stdio.h>

#define MAXB 64   /* a calendar holds at most MAXB bookings */

typedef struct {
    int start[MAXB];   /* the accepted bookings, in the order they came */
    int end[MAXB];
    int n;
} CalendarBrute;

/* Brute force: compare the new booking with every accepted one. Two bookings
   [a, b) and [c, d) clash exactly when a < d and c < b. Cost O(n) per call. */
int book_brute(CalendarBrute *c, int start, int end)
{
    int k;
    for (k = 0; k < c->n; k++)
        if (start < c->end[k] && c->start[k] < end)
            return 0;
    c->start[c->n] = start;
    c->end[c->n] = end;
    c->n++;
    return 1;
}

int main(void)
{
    CalendarBrute cal;
    int s[] = {10, 15, 20, 5, 8, 2, 30};
    int e[] = {20, 25, 30, 10, 12, 6, 35};
    int k;
    cal.n = 0;
    for (k = 0; k < 7; k++)
        printf("book [%d,%d): %s\n", s[k], e[k], book_brute(&cal, s[k], e[k]) ? "yes" : "no");
    printf("accepted: %d\n", cal.n);
    return 0;
}
```

```text output-of="booking_brute.c"
book [10,20): yes
book [15,25): no
book [20,30): yes
book [5,10): yes
book [8,12): no
book [2,6): no
book [30,35): yes
accepted: 4
```

</details>

### The key observation {#lc729-idea}

Keep the accepted bookings sorted by start. They never overlap, so their ends are sorted as well. A new request $[s, e)$ can then clash only with the booking just before its slot or the booking just after it. The booking just before is the last one that starts before $s$, and it clashes when its end is greater than $s$. The booking just after is the first one that starts at or after $s$, and it clashes when its start is less than $e$.

Every other booking is farther away. Suppose an earlier booking ended after $s$. The bookings are disjoint and sorted, so the left neighbour starts at or after that end and ends even later, which means it would clash too and we would already have refused the request. The same argument works on the right. So the plan is to find the slot by binary search, check the two neighbours, and insert the request into the gap so that the sheet stays sorted.

<Quiz id="q3" />

### The solution in C {#lc729-code}

The visible function has three parts. The binary search finds the slot: the first position whose start is at least the new start, which is the lower bound of the [binary search chapter](/binary-search#lower-upper). It uses `hi = c->n` and the loop condition `lo < hi`. The remaining parts, two neighbour checks and the shift that makes room, follow the search.

```c id="lc729-core"
/* Tries to book [start, end), start < end. A booking may begin exactly when
   another ends. Returns 1 and stores it if it clashes with nothing, else 0. */
int book(Calendar *c, int start, int end)
{
    int lo = 0, hi = c->n, mid, k;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (c->start[mid] < start)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo > 0 && c->end[lo - 1] > start)
        return 0;
    if (lo < c->n && c->start[lo] < end)
        return 0;
    for (k = c->n; k > lo; k--) {
        c->start[k] = c->start[k - 1];
        c->end[k] = c->end[k - 1];
    }
    c->start[lo] = start;
    c->end[lo] = end;
    c->n++;
    return 1;
}
```

<details><summary>Full program</summary>

```c title="booking.c"
#include <stdio.h>

#define MAXB 64   /* a calendar holds at most MAXB bookings */

typedef struct {
    int start[MAXB];   /* sorted by start */
    int end[MAXB];     /* booking k: [start, end) */
    int n;             /* bookings stored */
} Calendar;

/* Tries to book [start, end), start < end. A booking may begin exactly when
   another ends. Returns 1 and stores it if it clashes with nothing, else 0. */
int book(Calendar *c, int start, int end)
{
    int lo = 0, hi = c->n, mid, k;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (c->start[mid] < start)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo > 0 && c->end[lo - 1] > start)
        return 0;
    if (lo < c->n && c->start[lo] < end)
        return 0;
    for (k = c->n; k > lo; k--) {
        c->start[k] = c->start[k - 1];
        c->end[k] = c->end[k - 1];
    }
    c->start[lo] = start;
    c->end[lo] = end;
    c->n++;
    return 1;
}

int main(void)
{
    Calendar cal;
    int s[] = {10, 15, 20, 5, 8, 2, 30};
    int e[] = {20, 25, 30, 10, 12, 6, 35};
    int k;
    cal.n = 0;
    for (k = 0; k < 7; k++)
        printf("book [%d,%d): %s\n", s[k], e[k], book(&cal, s[k], e[k]) ? "yes" : "no");
    printf("calendar:");
    for (k = 0; k < cal.n; k++)
        printf(" [%d,%d)", cal.start[k], cal.end[k]);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc729-out" output-of="booking.c"
book [10,20): yes
book [15,25): no
book [20,30): yes
book [5,10): yes
book [8,12): no
book [2,6): no
book [30,35): yes
calendar: [5,10) [10,20) [20,30) [30,35)
```

<SeeLink src="verify/see/booking.c" output="lc729-out" label="Step through this in See" />

### Trace on our example {#lc729-trace}

Booking 0 is $[10,20)$ and the sheet is empty, so the search ends at once with the slot 0, there are no neighbours and the request is accepted. For $[15,25)$ the search compares the start 10 with 15 and moves the slot to 1. The left neighbour is $[10,20)$, whose end 20 is greater than 15, so the request clashes and the answer is no.

The request $[20,30)$ also ends with the slot 1, but now the left neighbour's end 20 is not greater than the start 20, so there is no clash and the request is accepted. The sheet is $[10,20)$ $[20,30)$. The request $[5,10)$ is the interesting one: two search rounds move `hi` down to 0, the slot is 0, and there is no left neighbour. The right neighbour $[10,20)$ starts at 10, which is not less than the end 10, so it is accepted and the shift loop moves both existing bookings one place to the right.

For $[8,12)$ the search ends at the slot 1, and the left neighbour $[5,10)$ has end 10, which is greater than 8, so the request is refused. For $[2,6)$ the slot is 0 and the right neighbour $[5,10)$ starts at 5, which is less than 6, so it is refused as well. The last request $[30,35)$ gets the slot 3 after two rounds, its left neighbour $[20,30)$ ends at 30, which is not greater than 30, and the request is accepted. The final sheet is $[5,10)$ $[10,20)$ $[20,30)$ $[30,35)$, which has 4 bookings.

<details><summary>Trace of the run</summary>

```text id="lc729-trace" output-of="booking_trace.c"
calendar: (empty)
book [10,20): lo = 0, hi = 0
  slot lo = 0
  no left neighbour
  no right neighbour
  answer: yes, booked
calendar: [10,20)
book [15,25): lo = 0, hi = 1
  mid = 0, start[mid] = 10: 10 < 15, lo = 1
  slot lo = 1
  left neighbour [10,20): end 20 > start 15? yes, clash
  answer: no
calendar: [10,20)
book [20,30): lo = 0, hi = 1
  mid = 0, start[mid] = 10: 10 < 20, lo = 1
  slot lo = 1
  left neighbour [10,20): end 20 > start 20? no
  no right neighbour
  answer: yes, booked
calendar: [10,20) [20,30)
book [5,10): lo = 0, hi = 2
  mid = 1, start[mid] = 20: 20 >= 5, hi = 1
  mid = 0, start[mid] = 10: 10 >= 5, hi = 0
  slot lo = 0
  no left neighbour
  right neighbour [10,20): start 10 < end 10? no
  answer: yes, booked
calendar: [5,10) [10,20) [20,30)
book [8,12): lo = 0, hi = 3
  mid = 1, start[mid] = 10: 10 >= 8, hi = 1
  mid = 0, start[mid] = 5: 5 < 8, lo = 1
  slot lo = 1
  left neighbour [5,10): end 10 > start 8? yes, clash
  answer: no
calendar: [5,10) [10,20) [20,30)
book [2,6): lo = 0, hi = 3
  mid = 1, start[mid] = 10: 10 >= 2, hi = 1
  mid = 0, start[mid] = 5: 5 >= 2, hi = 0
  slot lo = 0
  no left neighbour
  right neighbour [5,10): start 5 < end 6? yes, clash
  answer: no
calendar: [5,10) [10,20) [20,30)
book [30,35): lo = 0, hi = 3
  mid = 1, start[mid] = 10: 10 < 30, lo = 2
  mid = 2, start[mid] = 20: 20 < 30, lo = 3
  slot lo = 3
  left neighbour [20,30): end 30 > start 30? no
  no right neighbour
  answer: yes, booked
calendar: [5,10) [10,20) [20,30) [30,35)
```

</details>

### Cost and edge cases {#lc729-cost}

The binary search halves the range `lo..hi` in every round, so it takes at most $\lfloor \log_2 n \rfloor + 1$ rounds for a sheet of $n$ bookings. The two neighbour checks take constant time. The shift moves up to $n$ pairs of integers, which happens when the request is inserted at the front. So deciding costs $O(\log n)$ and storing costs $O(n)$. The comparison count is small, and moving integers inside an array is cheap, which is why this is a sensible choice in C. A search tree that keeps its keys in order without shifting makes both parts $O(\log n)$.

Edge cases that apply here:

- The first request on an empty sheet is always accepted.
- The same request twice: the second one is refused, because its slot has the first one as its right neighbour.
- A request nested inside a booking, such as $[12,15)$ inside $[10,20)$, is refused by the left neighbour.
- A request that swallows a booking, such as $[8,25)$ around $[10,20)$, is refused by the right neighbour, which is why both neighbours are checked.
- Negative times work in the same way.
- The sheet has room for 64 bookings, and the caller must not accept more than that.

> [!NOTE] Interview corner
> **Say aloud:** "I treat each booking as half-open, so touching is allowed. I keep the accepted bookings sorted by start. For a new request I binary search for the first booking that starts at or after the new start. Only its left and right neighbours can clash: the left one if its end is after my start, the right one if its start is before my end. If both are fine I insert at that position. The search is $O(\log n)$ and the insertion is $O(n)$ in an array."
>
> **Ask first:** does touching count as a clash, can a request have `start == end`, and how many requests are there (a plain loop may already be enough)?
>
> **Follow-ups:** allow a double booking but refuse a triple booking, which needs the number of overlapping ranges at each time and leads back to events and a running count; cancel a booking by finding it with the same search and shifting left; return which booking blocks the request; use a search tree to make insertion $O(\log n)$.
>
> **Classic mistakes:** using `>=` or `<=` so that touching requests are refused; checking only the left neighbour, which accepts a request that swallows a booking; appending at the end and breaking the sorted order; shifting `start` but not `end`; not guarding the capacity of the sheet.

<Quiz id="q4" />

## Two ranges, two habits {#habits}

Both problems turn a collection of ranges into a structure that can be read in one pass or in one search. The shuttle problem writes the two changes of each booking into an array and reads the load with a running sum, which costs $O(n)$ plus the number of stops instead of $1001n$ additions. The calendar problem keeps the ranges sorted, so that a request meets only its two neighbours and the decision costs $O(\log n)$ instead of a loop over every booking. In both, the half-open convention decides whether a touching pair is allowed, and that is the first thing to ask in an interview. The next chapter takes up a different question about ranges, the fewest points that touch every range.

<Quiz id="q5" />
