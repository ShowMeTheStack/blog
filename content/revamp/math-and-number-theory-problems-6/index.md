---
title: "Math and Number Theory, Round 2, 6: Clock Hands Angle and Elimination Circle Game"
slug: "math-and-number-theory-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two problems where a story about hands on a clock or friends in a circle turns into a few lines of arithmetic: the smaller angle between the clock hands, and the last friend left when a circle is counted out."
tags: [data-structures, algorithms, interview-problems, math-and-number-theory, c]
series: "Data Structures and Algorithms"
series_order: 194
teaches: [lc1344-angle-between-hands-of-a-clock, lc1823-find-the-winner-of-the-circular-game]
mentions: [math-and-number-theory]
prerequisites: [math-and-number-theory, math-and-number-theory-problems-5]
merged_from: []
---

Many problems in this pattern ask for something that looks like a simulation, and the quick solution replaces the simulation with a formula or a short recurrence. The [theory chapter](/math-and-number-theory#modular) shows how remainders let a position wrap around a circle, and the [previous problem chapter](/math-and-number-theory-problems-5) used that idea on other questions. Here both problems are medium level and both rest on the same habit: work out how a position moves, then write that movement as arithmetic.

The first problem finds the smaller angle between the two hands of a clock. The second finds the last person left when the members of a circle are counted out one at a time.

## How far apart are the hands? {#lc1344}

Practise it on LeetCode: 1344. Angle Between Hands of a Clock.

A clock shows an hour $h$ from 1 to 12 and a minute $m$ from 0 to 59. Both hands move smoothly, so at 2:45 the hour hand has already crept most of the way from the 2 towards the 3. The task is to return the smaller of the two angles between the hands.

Our example is 2:45. The hands are 172.5 degrees apart. Angles can end in .5, so the function works in half degrees and returns 345 for this example. A half degree is the smallest step either hand ever makes, which keeps every quantity an integer and avoids floating point.

### Brute force {#lc1344-brute}

The brute force follows the clock itself. Number the spots around the dial from 0 to 719, one spot per half degree, and put both hands at spot 0 for 12:00. Each minute that passes moves the hour hand 1 spot and the minute hand 12 spots, both taken modulo 720. After $(h \bmod 12) \cdot 60 + m$ minutes the hands are where the clock shows them. Then the program walks from the hour hand to the minute hand clockwise and again the other way, and keeps the shorter walk.

This takes at most 719 ticks and two walks of at most 719 steps each. The cost does not grow with any input, but a few thousand steps for one subtraction is a lot of work, and the program is useful mainly as a reference to compare against.

<details><summary>Brute force program</summary>

```c title="clock_angle_brute.c"
#include <stdio.h>

/* Brute force: start at 12:00 with both hands at
   spot 0 of 720 and let the clock run minute by
   minute (hour hand 1 spot, minute hand 12 spots).
   Then walk from one hand to the other both ways. */
int clock_angle_brute(int h, int m)
{
    int t = (h % 12) * 60 + m, hour_hand = 0;
    int minute_hand = 0, k, walk_a = 0, walk_b = 0;
    for (k = 0; k < t; k++) {
        hour_hand = (hour_hand + 1) % 720;
        minute_hand = (minute_hand + 12) % 720;
    }
    for (k = hour_hand; k != minute_hand;
         k = (k + 1) % 720)
        walk_a++;      /* clockwise */
    for (k = hour_hand; k != minute_hand;
         k = (k + 719) % 720)
        walk_b++;      /* the other way */
    return walk_a < walk_b ? walk_a : walk_b;
}

int main(void)
{
    int t = clock_angle_brute(2, 45);
    printf("2:45 -> %d%s degrees\n", t / 2,
           t % 2 ? ".5" : "");
    return 0;
}
```

```text output-of="clock_angle_brute.c"
2:45 -> 172.5 degrees
```

</details>

### The key observation {#lc1344-idea}

Measure each hand as an angle from the 12 and subtract. The minute hand makes a full turn of 360 degrees in 60 minutes, which is 6 degrees per minute or 12 half degrees per minute. The hour hand makes a full turn in 12 hours, which is 720 minutes, so it moves half a degree per minute. At hour $h$ and minute $m$ it has covered $(h \bmod 12)$ whole hours of 30 degrees each, plus $m$ half degrees. In half degrees:

$$\text{hour hand} = (h \bmod 12) \cdot 60 + m, \qquad \text{minute hand} = 12m.$$

The remainder by 12 makes 12 o'clock count as 0, which is where the hand really is. The difference of the two angles is one of the two angles between the hands. The other one is what remains of the full turn of 720 half degrees. So if the absolute difference is above 360 half degrees (180 degrees), the answer is 720 minus the difference.

A frequent mistake is to put the hour hand at $30h$ degrees and forget that it creeps while the minutes pass.

### The solution in C {#lc1344-code}

The function follows the two formulas directly. The comparison uses `>` so that a difference of exactly 360 half degrees, a straight line at 6:00, is kept as it is.

```c title="clock_angle.c"
#include <stdio.h>

/* h is the hour 1..12, m the minute 0..59. Returns
   the smaller angle between the two hands, in half
   degrees (so 345 means 172.5 degrees). */
int clock_angle(int h, int m)
{
    int hour_hand = (h % 12) * 60 + m;  /* 720 per turn */
    int minute_hand = m * 12;
    int diff = hour_hand - minute_hand;
    if (diff < 0)
        diff = -diff;
    if (diff > 360)
        diff = 720 - diff;
    return diff;
}

int main(void)
{
    int t = clock_angle(2, 45);
    printf("2:45 -> %d%s degrees\n", t / 2,
           t % 2 ? ".5" : "");
    t = clock_angle(12, 0);
    printf("12:00 -> %d%s degrees\n", t / 2,
           t % 2 ? ".5" : "");
    return 0;
}
```

```text id="lc1344-out" output-of="clock_angle.c"
2:45 -> 172.5 degrees
12:00 -> 0 degrees
```

<SeeLink src="verify/see/clock_angle.c" output="lc1344-out" label="Step through this in See" />

### Trace on our example {#lc1344-trace}

Take 2:45, so $h = 2$ and $m = 45$.

1. The hour hand is at $2 \cdot 60 + 45 = 165$ half degrees, which is 82.5 degrees. The 2 on the dial sits at 60 degrees, so the hand has crept 22.5 degrees past it, and it is close to the 3 at 90 degrees.
2. The minute hand is at $45 \cdot 12 = 540$ half degrees, which is 270 degrees: it points at the 9.
3. The difference is $165 - 540 = -375$, and the absolute value is 375 half degrees, or 187.5 degrees. That is the long way round.
4. Since 375 is more than 360, the function returns $720 - 375 = 345$ half degrees.
5. The program prints half of 345, which is 172, followed by `.5` because 345 is odd: 172.5 degrees.

<details><summary>Trace of the run</summary>

```text id="lc1344-trace" output-of="clock_angle_trace.c"
h=2 m=45
hour_hand = (2 % 12) * 60 + 45 = 165 half degrees = 82.5 degrees
minute_hand = 45 * 12 = 540 half degrees = 270 degrees
diff = 165 - 540 = -375
abs diff = 375 half degrees = 187.5 degrees
375 > 360, so the other way round is shorter: 720 - 375 = 345
answer 345 half degrees = 172.5 degrees
```

</details>

### Cost and edge cases {#lc1344-cost}

The function does a handful of arithmetic operations whatever the time, so it takes $O(1)$ time and $O(1)$ space. The brute force takes thousands of steps per query.

Edge cases worth running by hand:

- 12:00 gives 0 degrees: the remainder makes both hands start at 0.
- 6:00 gives exactly 180 degrees. The difference is 360 half degrees and stays unfolded.
- 3:00 and 9:00 both give 90 degrees. At 9:00 the difference is 540 half degrees, the long way round, and the fold turns it into 180 half degrees.
- 12:59 gives 35.5 degrees. The hour 12 acts as 0 and the creeping hour hand is nearly at the 1.
- 11:59 gives 5.5 degrees, and 1:05 gives 2.5 degrees: results with a half degree are common.

> [!NOTE] Interview corner
> **Say aloud.** The minute hand moves 6 degrees per minute. The hour hand moves 30 degrees per hour plus half a degree per minute. Take the difference, make it positive, and if it is over 180 degrees use 360 minus it. Counting in half degrees avoids floating point, and the remainder by 12 makes 12 o'clock count as 0.
>
> **Follow-ups.** At what times do the hands overlap? In 12 hours that happens 11 times, once every 12/11 hours. How often do they form a right angle? 22 times in 12 hours, so 44 times in a day. To add a seconds hand, count in tenths of a degree, because the minute hand then creeps 0.1 degree per second.
>
> **Classic mistakes.** Placing the hour hand at $30h$ degrees. Forgetting the fold for angles over 180. Computing the creep as an integer division of the minutes by 2, which drops the half degree. Printing 172 for 172.5 by dividing the half degrees with integer division.

<Quiz id="q1" />

<Quiz id="q2" />

## The last friend left in a circle {#lc1823}

Practise it on LeetCode: 1823. Find the Winner of the Circular Game.

Now $n$ friends numbered 1 to $n$ stand in a circle, with friend $n$ next to friend 1. Counting starts at friend 1, who says "1", and goes on until $k$ friends have been counted. The $k$-th friend leaves the circle, and counting starts again at the next friend still in it. This repeats until one friend is left, and the function returns that friend's number. The count $k$ may be larger than the circle, in which case counting simply goes round again.

Our example is $n = 7$ and $k = 3$. The friend who is left is friend 4.

### Brute force {#lc1823-brute}

The brute force does exactly what the story says. A flag per friend records who has left. For each of the $n - 1$ removals the program walks round the circle, counts $k$ friends who are still in, and marks the last one counted as gone. Walking past friends who have left costs steps too.

Each removal takes at least $k$ steps and the program makes $n - 1$ removals, so the work is at least about $n \cdot k$ steps, and more when many friends have already left and the walk passes them.

<details><summary>Brute force program</summary>

```c title="last_friend_brute.c"
#include <stdio.h>

/* Brute force: really count round the circle and
   remove the k-th friend, n - 1 times. */
int last_friend_brute(int n, int k)
{
    char gone[501];
    int i, left = n, at = 0, c;
    for (i = 0; i < n; i++)
        gone[i] = 0;
    while (left > 1) {
        c = 0;
        for (;;) {
            if (!gone[at]) {
                c++;
                if (c == k)
                    break;
            }
            at = (at + 1) % n;
        }
        gone[at] = 1;
        left--;
        at = (at + 1) % n;
    }
    for (i = 0; i < n; i++)
        if (!gone[i])
            return i + 1;
    return -1;
}

int main(void)
{
    printf("n = 7, k = 3: friend %d is left\n",
           last_friend_brute(7, 3));
    return 0;
}
```

```text output-of="last_friend_brute.c"
n = 7, k = 3: friend 4 is left
```

</details>

### The key observation {#lc1823-idea}

Ask a smaller question. Let $f(i)$ be the position of the winner, counted from 0, in a circle of $i$ friends where counting starts at position 0. With one friend the winner is at position 0, so $f(1) = 0$.

In a circle of $i$ friends the friend at position $(k-1) \bmod i$ leaves first. Counting then restarts at the following friend, who sits at position $k \bmod i$ of the old circle. The remaining $i - 1$ friends form a circle of their own, and in it that friend is at position 0. So position $j$ of the new circle is position $(j + k) \bmod i$ of the old circle. The winner of the new circle is at position $f(i-1)$ there, which makes

$$f(i) = \bigl(f(i-1) + k\bigr) \bmod i.$$

For our example, friend 3 at position 2 leaves first from the circle of 7. Counting restarts at friend 4, which is position 3 of the old circle, and new position $j$ is old position $(j + 3) \bmod 7$. Starting from $f(1)$ and applying the rule up to $f(n)$ gives the winner's position, and adding 1 turns it into a friend number.

### The solution in C {#lc1823-code}

The solution is the recurrence as a loop. The variable `pos` holds $f(\text{size})$, and each pass of the loop moves from a circle of one smaller size to the next.

```c title="last_friend.c"
#include <stdio.h>

/* n friends 1..n stand in a circle. Starting at
   friend 1 you count k friends (1 is the first),
   the k-th leaves, counting restarts at the next
   friend. Returns the friend who is left.
   1 <= n <= 500, k >= 1. */
int last_friend(int n, int k)
{
    int pos = 0, size;
    for (size = 2; size <= n; size++)
        pos = (pos + k) % size;
    return pos + 1;
}

int main(void)
{
    printf("n = 7, k = 3: friend %d is left\n",
           last_friend(7, 3));
    printf("n = 1, k = 4: friend %d is left\n",
           last_friend(1, 4));
    return 0;
}
```

```text id="lc1823-out" output-of="last_friend.c"
n = 7, k = 3: friend 4 is left
n = 1, k = 4: friend 1 is left
```

<SeeLink src="verify/see/last_friend.c" output="lc1823-out" label="Step through this in See" />

### Trace on our example {#lc1823-trace}

The table below shows `pos` after each size for $n = 7$ and $k = 3$.

| size | `pos` |
|---|---|
| 1 | 0 |
| 2 | 1 |
| 3 | 1 |
| 4 | 0 |
| 5 | 3 |
| 6 | 0 |
| 7 | 3 |

The step at size 5 is $(0 + 3) \bmod 5 = 3$, and the step at size 6 is $(3 + 3) \bmod 6 = 0$. At size 7 the value is $(0 + 3) \bmod 7 = 3$, which is position 3 counted from 0, so the answer is friend 4.

The trace also agrees with the counting-out run. After friend 5 leaves, two friends remain, friend 1 and friend 4, and counting restarts at friend 1. Friend 1 is position 0 and friend 4 is position 1, which matches $f(2) = 1$.

<details><summary>Trace of the run</summary>

```text id="lc1823-trace" output-of="last_friend_trace.c"
== counting out (brute force), n=7 k=3
friend 3 leaves; circle now: 1 2 4 5 6 7
friend 6 leaves; circle now: 1 2 4 5 7
friend 2 leaves; circle now: 1 4 5 7
friend 7 leaves; circle now: 1 4 5
friend 5 leaves; circle now: 1 4
friend 1 leaves; circle now: 4
winner 4
== recurrence (last_friend), pos = position of the winner counted from 0, from the friend after the one who left
size=1 pos=0
size=2 pos=(0+3)%2=1
size=3 pos=(1+3)%3=1
size=4 pos=(1+3)%4=0
size=5 pos=(0+3)%5=3
size=6 pos=(3+3)%6=0
size=7 pos=(0+3)%7=3
answer pos+1 = 4
```

</details>

### Cost and edge cases {#lc1823-cost}

The loop runs from 2 to $n$ and does one addition and one remainder in each pass, so the time is $O(n)$ and the space is $O(1)$. The brute force needs about $n \cdot k$ steps or more, and an array of $n$ flags.

Edge cases:

- One friend: the loop does not run and the answer is friend 1 for any $k$. In the second example call, $n = 1$ and $k = 4$ gives friend 1.
- $k = 1$: friends leave in order 1, 2, 3 and so on, so the last friend $n$ wins. For $n = 7$ that is friend 7.
- $k$ equal to $n$ or larger: the remainder handles it. For $n = 5$ and $k = 5$ the winner is friend 2, and for $n = 120$ and $k = 1000$ it is friend 10.
- The sum `pos + k` fits in an `int` here. If $k$ could be close to the largest `int`, reduce $k$ first.

> [!NOTE] Interview corner
> **Say aloud.** Simulate a small case first, then notice that after one removal the circle of $i$ friends is a circle of $i - 1$ friends, only renumbered. Then state it: $f(1) = 0$ and $f(i) = (f(i-1) + k) \bmod i$, using positions from 0 and adding 1 at the end. It runs in $O(n)$ time and $O(1)$ space.
>
> **Follow-ups.** Solve it with a queue by moving $k - 1$ friends from the front to the back and removing the next one, which takes $O(n \cdot k)$ time. Solve it with a circular linked list. For $k = 2$ there is a closed form, $2\,(n - 2^{\lfloor \log_2 n \rfloor}) + 1$: for $n = 10$ it gives friend 5. To report the whole order of removal, use a structure that finds the $j$-th remaining element quickly.
>
> **Classic mistakes.** Mixing positions from 0 with friend numbers from 1, so the final `+ 1` is missing. Writing `pos + k - 1` in the recurrence. Treating friend 1 as "0" in the count, so the first friend to leave becomes $k + 1$ instead of $k$. Forgetting the case of one friend.

## Replacing the simulation {#formulas}

Both problems come with a story that invites a simulation, and in both the simulation is correct and slow or clumsy. The clock problem becomes two linear formulas once the speeds of the hands are written in one common unit. The circle problem becomes a recurrence once the circle of $i$ friends is related to the circle of $i - 1$ friends by a renumbering.

As a last exercise, run the recurrence by hand for $n = 10$ and $k = 2$, and compare the result with the closed form from the interview corner.

<Quiz id="q3" />

<Quiz id="q4" />

<Quiz id="q5" />
