---
title: "Storage and I/O Practice"
slug: "storage-and-io-practice"
date: "2026-12-13"
updated: "2026-12-13"
description: "Graded problems with worked solutions on disk scheduling, disk timing, SSD wear, RAID layout and reliability, and the CPU cost of I/O, ending with the storage design for a small database server."
tags: [operating-systems, disk-scheduling, disk-timing, ssd, raid, io, practice-problems]
series: "Operating Systems"
series_order: 44
teaches: [disk-scheduling-numericals, disk-timing, ssd-questions, raid-questions, io-questions]
mentions: [fcfs-disk, sstf, scan, c-scan, look, c-look, satf, mq-deadline, rotational-latency, zoned-recording, chs-to-lba, extents, write-amplification, over-provisioning, littles-law, queue-depth, raid-levels, left-symmetric-layout, read-modify-write, parity-reconstruction, mttdl, unrecoverable-read-error, interrupt-coalescing, interrupt-livelock, dma-cycle-stealing, double-buffering, blocking-nonblocking-async-io, timer-queue, page-cache, o-direct, spooling, group-commit, fsync, swap-sizing, backup-retention]
prerequisites: [storage, disk-management-swap-space-and-raid, io-hardware-interrupts-and-dma, the-kernel-io-subsystem]
merged_from: []
---

This chapter is a problem set for the four chapters before it: [Mass Storage Structure and Disk Scheduling](/storage), [Disk Management, Swap Space, Storage Attachment and RAID](/disk-management-swap-space-and-raid), [I/O Hardware](/io-hardware-interrupts-and-dma) and [the kernel I/O subsystem](/the-kernel-io-subsystem). Each problem has a twist that a quick reading misses, and each solution names the trap. The last section is one design, the storage for a shop's order database.

Work each problem on paper before its solution.

## The rules every disk-scheduling problem uses {#conventions}

A disk-scheduling answer depends on its conventions as much as on the algorithm. Every problem uses these rules unless it says otherwise.

- Cylinders run from 0 to a maximum that the problem gives. Moving from cylinder $a$ to cylinder $b$ costs $|a - b|$ cylinders, and the total head movement is counted from the head's starting position, which is not itself a request.
- Only the requests in the queue at the start are scheduled, unless arrival times are given.
- [**SSTF**](/storage#sstf) (shortest seek time first) breaks a tie in the direction the head is moving, and takes the lower cylinder if the direction is unknown. A request on the head's own cylinder is served at once, costs 0 and leaves the direction unchanged.
- [**SCAN**](/storage#scan) and [**C-SCAN**](/storage#c-scan) travel to the end of the disk (0 or the maximum) before turning or jumping, whenever requests remain on the other side, even if nothing lies ahead. [**LOOK**](/storage#look) and **C-LOOK** turn at the last request in the current direction, at once if none lies ahead.
- **C-SCAN** jumps from one end of the disk to the other and keeps its direction. **C-LOOK** jumps from its last request to the farthest pending request on the other side and also keeps its direction.
- The return jump counts towards the total, because the arm really travels it, unless the problem says to leave it out.
- The average seek distance is the total divided by the number of requests.

Figure 1 applies the four sweep algorithms to one small queue on cylinders 0 to 199: the head is at 50 and moving up, and requests wait at 35, 90, 130, 15 and 145, in that order of arrival. For the same queue FCFS moves the head 355 cylinders, and SSTF, serving 35, 15, 90, 130 and 145, moves it 165.

![Four panels share one cylinder axis from 0 to 199 with requests at 15, 35, 90, 130 and 145 and the head at 50 moving up. Time runs down each panel. SCAN serves 90, 130 and 145, goes on to 199, then comes back to 35 and 15. LOOK turns at 145 and comes back to 35 and 15. C-SCAN goes to 199, jumps to 0 along a dashed line, and serves 15 and 35 moving up. C-LOOK jumps from 145 straight to 15 and then serves 35.](figures/sweeps.svg)

*Figure 1. The four sweep algorithms on one queue. The dashed segments are the return jumps of the circular variants.*

<Quiz id="q1" />

<Quiz id="q2" />

## Disk scheduling, forward {#forward}

Here the queue and algorithm are given; find the service order and head movement.

**Problem 1.** Cylinders run from 0 to 4999 and the head is at 2150. Eight requests arrived in the order 3480, 960, 4410, 2705, 1320, 4890, 245 and 3040. Under FCFS, what is the total head movement, and what is the average seek distance per request?

> [!SOLUTION] Show solution
>
> 1. FCFS serves the queue in arrival order, so only the distances need adding. From 2150 the steps are 1330, 2520, 3450, 1705, 1385, 3570, 4645 and 2795 cylinders.
> 2. Their sum is the total:
>
>    $$
>    1330 + 2520 + \dots + 2795 = 21400.
>    $$
>
> 3. There are 8 requests and 8 seeks, so the average is $21400 / 8 = 2675$ cylinders, more than half the disk per seek.
>
> Two traps: dividing by 9, as if the head's starting position were a request, gives 2377.8, and starting the count at the first request drops the first seek of 1330 and gives 20070.

**Problem 2.** Cylinders 0 to 199. The head is at 112, moving towards 199, and one request is for cylinder 112 itself. The queue is 98, 150, 112, 41, 126, 187, 72 and 135. Give the SSTF order and the total.

> [!SOLUTION] Show solution
>
> 1. The request at 112 is at distance 0, so it is served first at no cost, and the head keeps moving up.
> 2. From 112, both 98 and 126 are 14 cylinders away. The tie goes in the direction of travel, so 126 comes next.
> 3. From 126 the nearest requests are 135 (9), then 150 (15), then 187 (37), each closer than 98.
> 4. Nothing remains above 187, so the head goes down to 98 (89), 72 (26) and 41 (31).
> 5. The order is 112, 126, 135, 150, 187, 98, 72, 41, and the total is
>
>    $$
>    \begin{aligned}
>    &0 + 14 + 9 + 15 + 37\\
>    &\quad {}+ 89 + 26 + 31 = 221.
>    \end{aligned}
>    $$
>
> Breaking the tie towards the lower cylinder gives 217, a smaller total, but that is not SSTF under the stated rule. Counting the request at 112 as a seek, or letting it change the direction, are the other two traps.

**Problem 3.** Cylinders 0 to 199. The head is at 38, moving towards 0. The queue is 65, 120, 93, 177, 150 and 104, so nothing lies below the head. Give the order and total for SCAN and for LOOK.

> [!SOLUTION] Show solution
>
> 1. SCAN goes to the end in its direction of travel even though no request lies there: 38 to 0 is 38 cylinders.
> 2. It then turns and serves 65, 93, 104, 120, 150 and 177, a further 177 cylinders. The total is $38 + 177 = 215$.
> 3. LOOK sees that nothing lies below 38 and turns at once. It serves the same six requests in the same order and moves $177 - 38 = 139$ cylinders.
>
> The difference, 76 cylinders, is the trip down to 0 and back. Turning SCAN round at once is the first trap, and starting SCAN upwards (to 199 and back down to 65, 295 cylinders) ignores the given direction.

**Problem 4.** Cylinders 0 to 999. The head is at 615, moving towards 0. The queue is 842, 233, 701, 58, 540, 967, 390 and 655. Run C-SCAN, and this time do not count the return jump.

> [!SOLUTION] Show solution
>
> 1. Moving down, the head serves 540, 390, 233 and 58, then continues to the end at 0: $615 - 0 = 615$ cylinders.
> 2. It jumps from 0 to 999, which the problem excludes.
> 3. C-SCAN keeps its direction, so from 999 it moves down again, serving 967, 842, 701 and 655: $999 - 655 = 344$ cylinders.
> 4. The order is 540, 390, 233, 58, (0, jump to 999), 967, 842, 701, 655, and the total is $615 + 344 = 959$. With the jump counted it would be 1958.
>
> Two traps: moving up after the jump and serving 655 first, and serving 655 to 967 on the way up from 0, which is SCAN (1582 cylinders).

**Problem 5.** Cylinders 0 to 199. The head is at 66, moving towards 199. The queue is 104, 23, 181, 90, 52, 140, 12, 163 and 75. Run C-LOOK and give the total with and without the jump, and the average per request with the jump counted.

> [!SOLUTION] Show solution
>
> 1. Moving up, the head serves 75, 90, 104, 140, 163 and 181, which is $181 - 66 = 115$ cylinders. C-LOOK does not continue to 199.
> 2. It jumps to the lowest pending request, 12: $181 - 12 = 169$ cylinders.
> 3. Moving up again, it serves 23 and 52: $52 - 12 = 40$ cylinders.
> 4. With the jump the total is $115 + 169 + 40 = 324$, and without it 155. The average is $324 / 9 = 36$ cylinders per request.
>
> Jumping to 0 and climbing to 12 is the C-SCAN habit and gives 348.

**Problem 6.** Cylinders 0 to 499. The head is at 230, moving up. The queue is 310, 0, 145, 499, 402, 77, 268 and 190, so a request sits at each end of the disk. Run SCAN, LOOK, C-SCAN and C-LOOK. How many different totals appear?

> [!SOLUTION] Show solution
>
> 1. SCAN serves 268, 310, 402 and 499 (269 cylinders), and 499 is both a request and the end. It then serves 190, 145, 77 and 0 on the way down (499 cylinders): 768 in total.
> 2. LOOK turns at its last request, which is 499, so it takes exactly the same path: 768.
> 3. C-SCAN reaches 499, jumps 499 cylinders to 0, where a request is waiting, then serves 77, 145 and 190: $269 + 499 + 190 = 958$, or 459 without the jump.
> 4. C-LOOK jumps from its highest request, 499, to its lowest, 0, which is the same path again: 958.
>
> There are only two distinct totals. LOOK saves only the empty travel beyond the last request, and here there is none. Without the two end requests, SCAN would still travel to 499 before turning, while LOOK would turn at 402, and the totals would be 691 and 497.

**Problem 7.** Cylinders 0 to 199. The head is at 128, moving up. The queue is 192, 165, 115, 144, 99, 122 and 172. Which moves the head less, SSTF or LOOK, and by how much? Then change the request at 99 to 59 and answer again.

> [!SOLUTION] Show solution
>
> 1. **With 99.** SSTF takes 122 (6), 115 (7) and 99 (16), then sweeps up through 144, 165, 172 and 192: $29 + 93 = 122$ cylinders. LOOK goes up to 192 first (64), then down to 99 (93): 157. SSTF wins by 35.
> 2. **With 59.** SSTF takes 122 and 115 as before, but from 115 the request at 144 (29 away) is nearer than 59 (56 away), so it turns up to 192 and finally travels all the way back to 59: $13 + 77 + 133 = 223$. LOOK moves $64 + 133 = 197$ and wins by 26.
>
> Brute force over all orders shows that each winner is optimal for its queue. Moving one request reversed the result, so neither algorithm is better in general; each queue has to be traced. A related trap is to expect LOOK to move less because it avoids starvation; starvation concerns fairness, and total movement is a separate question.

**Problem 8.** Cylinders 0 to 199. The head is at 47, moving up, and the queue is 88, 160, 21, 125, 9 and 182. A seek of $d \ge 1$ cylinders takes $1.5 + 0.05d$ ms, and no time if the head does not move. Under SCAN, find the total seek time and the average per request. How much time would LOOK save?

> [!SOLUTION] Show solution
>
> 1. SCAN visits 88, 125, 160, 182, the end 199, then 21 and 9. The seven seeks are 41, 37, 35, 22, 17, 178 and 12 cylinders, 342 in all.
> 2. Summing $1.5 + 0.05d$ over the seeks collects the constants and the distances separately:
>
>    $$
>    \begin{aligned}
>    T &= 7 \times 1.5 + 0.05 \times 342\\
>      &= 10.5 + 17.1 = 27.6 \text{ ms}.
>    \end{aligned}
>    $$
>
> 3. The average per request is $27.6 / 6 = 4.6$ ms. The single 178-cylinder seek costs 10.4 ms, about 38% of the total.
> 4. LOOK turns at 182: six seeks and 308 cylinders, so $9 + 15.4 = 24.4$ ms. It saves 3.2 ms, one fixed cost of 1.5 ms plus 34 cylinders (17 up to 199 and 17 back) at 0.05 ms each.
>
> In cylinders LOOK saves about 10%, in time about 12%, because the trip to the end is a seek of its own and carries the fixed cost. The traps: adding 1.5 only once (18.6 ms), adding it per request rather than per seek (26.1 ms), and dividing by the 7 seeks when the question asks per request.

<Quiz id="q3" />

## Disk scheduling in reverse {#reverse}

Now the question is turned round: from an order or a total, find the algorithm, the direction, a missing request or the start.

**Problem 9.** Cylinders 0 to 199, head at 70, queue 143, 23, 101, 176, 40, 82, 9, 120. Three runs gave: (a) 82, 101, 120, 143, 176, 40, 23, 9, total 319; (b) the same order, total 273; (c) 82, 101, 120, 143, 176, 9, 23, 40, total 169. The direction is unknown, and the jump may or may not be counted. Which algorithm produced each run?

> [!SOLUTION] Show solution
>
> 1. Compute every algorithm with the head moving up. FCFS gives the arrival order, which matches nothing. SSTF gives the order of runs a and b (82 is 12 away against 40 at 30, and the upper requests stay nearer) with total 273. SCAN gives the same order with 319, because it continues to 199. LOOK gives the same order with 273.
> 2. C-SCAN gives the order of run c with 368 including the jump, or 169 without it. C-LOOK gives the same order with 304, or 137.
> 3. With the head moving down, every sweep would serve 40 first, so the downward versions are ruled out.
> 4. Run a is SCAN moving up. Run b is SSTF or LOOK, and these data cannot tell them apart. Run c is C-SCAN with the jump left out.
>
> The order alone fails here, because SSTF, SCAN and LOOK produce the same order. Only the totals separate them, and 169 looks too small for a jumping algorithm until the 199-cylinder jump is subtracted from 368.

**Problem 10.** Head at 100, queue 60, 150, 30, 112 and 88, direction unknown. Run a is SSTF: 112, 88, 60, 30, 150. Run b is C-LOOK: 88, 60, 30, 150, 112. Run c is FCFS: 60, 150, 30, 112, 88. For each run, was the head moving towards 0, towards 199, or can that not be determined?

> [!SOLUTION] Show solution
>
> 1. **Run a.** From 100, both 88 and 112 are 12 away. SSTF chose 112, and the tie rule picks the upper cylinder only when the head is moving up, so the head was moving towards 199. Later steps (88, 60, 30, then 150) follow from distance alone and say nothing about direction.
> 2. **Run b.** A C-LOOK moving up would serve 112 and 150 first. Moving down, it serves 88, 60 and 30, jumps to the highest request, 150, and continues down to 112, which is the run. The head was moving towards 0.
> 3. **Run c.** FCFS ignores the head, so the direction cannot be determined.

**Problem 11.** Cylinders 0 to 199. Under LOOK, the head at 50 moves up. The queue had five requests: 62, 95, 140, one smudged value, and 20. The head moved 220 cylinders in total. Where was the smudged request?

> [!SOLUTION] Show solution
>
> 1. LOOK turns at the highest request and ends at the lowest, so try each place the unknown $x$ can sit.
> 2. **Between 20 and 140:** the turn is at 140 and the end at 20, so the total is $90 + 120 = 210$ for every such $x$. This case is impossible.
> 3. **Above 140:** the turn is at $x$: $(x - 50) + (x - 20) = 2x - 70 = 220$, so $x = 145$, which is indeed above 140.
> 4. **Below 20:** the turn is at 140 and the end at $x$: $90 + (140 - x) = 220$, so $x = 10$, which is indeed below 20.
>
> Both 145 and 10 fit. Solving one equation and stopping finds only one of them; each case has to be tried and its answer checked against the case's own range.

**Problem 12.** Under C-LOOK with the jump counted, the head moves towards 199 and the queue is 140, 20, 190 and 60. The total is 280. Where did the head start, and is the answer unique?

> [!SOLUTION] Show solution
>
> 1. Call the start $h$. The head climbs to 190, jumps to 20 (170 cylinders) and climbs to $b$, the highest request below $h$. The total is $(190 - h) + 170 + (b - 20) = 340 + b - h$.
> 2. $b$ depends on the gap that contains $h$. For $21 \le h \le 60$, $b = 20$ and the total is $360 - h$, so $h = 80$, which is outside the gap. For $61 \le h \le 140$, $b = 60$ and $400 - h = 280$ gives $h = 120$, inside the gap. For $141 \le h \le 190$, $b = 140$ gives $h = 200$, outside.
> 3. The edges also fail: below 20 there is no jump and $190 - h$ never reaches 280, and above 190 the total is $h + 150$, so 280 would need $h = 130$, which is not above 190.
> 4. The unique answer is 120. Check: $70 + 170 + 40 = 280$.
>
> Guessing $b = 20$ and solving gives 80, but below 80 the highest request is 60, so that solution contradicts its own assumption.

**Problem 13.** The head is at 111, moving up, and the queue is 62, 42, 95, 182, 175, 117 and 131. What is the smallest possible total over all orders? Which of the six algorithms reaches it?

> [!SOLUTION] Show solution
>
> 1. Every order must visit the lowest request, 42, and the highest, 182. Whichever end it reaches first, it must then cross the whole 140-cylinder span to the other.
> 2. Going down first costs $69 + 140 = 209$, and up first $71 + 140 = 211$. The other requests lie on these two legs. No order can do better, so 209 is the minimum, and brute force over all 5040 orders agrees.
> 3. With the head moving up, the algorithms give FCFS 288, SSTF 249, SCAN 245, LOOK 211, C-SCAN 382 (183 without the jump) and C-LOOK 264 (124 without the jump).
> 4. None of them reaches 209; LOOK comes closest. SSTF loses even to SCAN, because its first short step to 117 takes it the wrong way, and it then crosses the 111 to 131 stretch three times.
>
> The 124 of C-LOOK without the jump is not better than the optimum. The jump is real arm travel, and leaving it out is only a counting convention.
>
> <ProsesReplay input="verify/proses/p13.json" label="Replay Problem 13 under all six algorithms in Proses" />

### Checking traces with a program {#sched-program}

A short program removes arithmetic slips from such traces. This function builds a sweep's path under the rules of this chapter: it sorts the queue into travel order, splits it at the head, adds the disk's end for SCAN and C-SCAN, then reverses or jumps.

```c id="sweep-core"
static int sweep(int h, int up, int max, const int *q, int n,
                 int kind, int *nojump)
{
    int s[64], path[66], len = 0, a = 0, jump = -1;
    for (int i = 0; i < n; i++) s[i] = q[i];
    qsort(s, n, sizeof s[0], cmp);
    if (!up) for (int i = 0; i < n / 2; i++) {      /* travel order */
        int t = s[i]; s[i] = s[n - 1 - i]; s[n - 1 - i] = t; }
    while (a < n && (up ? s[a] < h : s[a] > h)) a++;  /* behind: s[0..a) */
    for (int i = a; i < n; i++) path[len++] = s[i];
    if (a > 0) {                                      /* turn or jump */
        int end = up ? max : 0;
        int at_end = len > 0 && path[len - 1] == end;
        if ((kind == SCAN || kind == CSCAN) && !at_end)
            path[len++] = end;
        if (kind == SCAN || kind == LOOK)
            for (int i = a - 1; i >= 0; i--) path[len++] = s[i];
        else {
            jump = len;
            if (kind == CSCAN && s[0] != max - end) path[len++] = max - end;
            for (int i = 0; i < a; i++) path[len++] = s[i];
        }
    }
```

The rest of the function sums the distances, with and without the jump. On Problem 13 the full program prints the six totals of step 3:

```text output-of="disksched"
FCFS     288
SSTF     249
SCAN     245
LOOK     211
C-SCAN   382  (183 without the jump)
C-LOOK   264  (124 without the jump)
```

<details><summary>Full program</summary>

```c title="disksched.c"
#include <stdio.h>
#include <stdlib.h>

enum { SCAN, LOOK, CSCAN, CLOOK };

static int cmp(const void *a, const void *b)
{
    return *(const int *)a - *(const int *)b;
}

/* Head movement of SCAN, LOOK, C-SCAN or C-LOOK. *nojump gets the
   total without the return jump of the circular kinds. */
static int sweep(int h, int up, int max, const int *q, int n,
                 int kind, int *nojump)
{
    int s[64], path[66], len = 0, a = 0, jump = -1;
    for (int i = 0; i < n; i++) s[i] = q[i];
    qsort(s, n, sizeof s[0], cmp);
    if (!up) for (int i = 0; i < n / 2; i++) {      /* travel order */
        int t = s[i]; s[i] = s[n - 1 - i]; s[n - 1 - i] = t; }
    while (a < n && (up ? s[a] < h : s[a] > h)) a++;  /* behind: s[0..a) */
    for (int i = a; i < n; i++) path[len++] = s[i];
    if (a > 0) {                                      /* turn or jump */
        int end = up ? max : 0;
        int at_end = len > 0 && path[len - 1] == end;
        if ((kind == SCAN || kind == CSCAN) && !at_end)
            path[len++] = end;
        if (kind == SCAN || kind == LOOK)
            for (int i = a - 1; i >= 0; i--) path[len++] = s[i];
        else {
            jump = len;
            if (kind == CSCAN && s[0] != max - end) path[len++] = max - end;
            for (int i = 0; i < a; i++) path[len++] = s[i];
        }
    }
    int tot = 0, pos = h;
    *nojump = 0;
    for (int i = 0; i < len; i++) {
        int d = abs(path[i] - pos);
        tot += d;
        if (i != jump) *nojump += d;
        pos = path[i];
    }
    return tot;
}

static int fcfs(int h, const int *q, int n)
{
    int tot = 0;
    for (int i = 0; i < n; i++) { tot += abs(q[i] - h); h = q[i]; }
    return tot;
}

/* SSTF: ties go the way the head is moving. */
static int sstf(int h, int up, const int *q, int n)
{
    int left[64], m = n, tot = 0;
    for (int i = 0; i < n; i++) left[i] = q[i];
    while (m > 0) {
        int best = 0;
        for (int i = 1; i < m; i++) {
            int d = abs(left[i] - h), e = abs(left[best] - h);
            if (d < e || (d == e && (up ? left[i] > left[best]
                                        : left[i] < left[best])))
                best = i;
        }
        if (left[best] != h) up = left[best] > h;
        tot += abs(left[best] - h);
        h = left[best];
        left[best] = left[--m];
    }
    return tot;
}

int main(void)
{
    const int q[] = {62, 42, 95, 182, 175, 117, 131};
    const int n = sizeof q / sizeof q[0], h = 111, up = 1, max = 199;
    const char *name[] = {"SCAN", "LOOK", "C-SCAN", "C-LOOK"};
    int nj;
    printf("FCFS    %4d\n", fcfs(h, q, n));
    printf("SSTF    %4d\n", sstf(h, up, q, n));
    for (int k = SCAN; k <= CLOOK; k++) {
        int t = sweep(h, up, max, q, n, k, &nj);
        if (k == CSCAN || k == CLOOK)
            printf("%-7s %4d  (%d without the jump)\n", name[k], t, nj);
        else
            printf("%-7s %4d\n", name[k], t);
    }
    return 0;
}
```

</details>

## Arrivals, fairness, rotation and deadlines {#timing-order}

Real queues change while the head moves and the platter turns, and Linux also schedules by deadline.

**Problem 14.** Cylinders 0 to 199; the head is at 60 moving up, travels one cylinder per millisecond, and serving takes no time. At time 0 the queue holds 50, 75 and 190; later 78 arrives at 10 ms, 92 at 25, 70 at 45, 105 at 70, 88 at 100 and 64 at 125. Under SSTF, LOOK and SCAN, when are 190 and 50 served, and what is the longest wait?

> [!SOLUTION] Show solution
>
> 1. **SSTF.** At time 0, 50 is nearest (10 ms). After that some request is always nearer than 190: 75 at 35, 78 at 38, 92 at 52, 70 at 74, 105 at 109, 88 at 126 and 64 at 150. Only then does it travel to 190, at 276. The longest wait is 190's, 276 ms.
> 2. **LOOK.** 50 is behind the head, so LOOK serves 75 (15), 78 (18), 92 (32) and 190 (130). Every later arrival appeared behind the head, so on the way down it serves 105 (215), 88 (232), 70 (250), 64 (256) and 50 (270). The longest wait is 50's, 270 ms.
> 3. **SCAN** adds the 18 ms round trip from 190 to 199 and back, so everything on the way down is 18 ms later and 50 is served at 288.
> 4. The mean waits are about 55 ms for SSTF, 116 for LOOK and 126 for SCAN.
>
> On this run the maxima are close, and SSTF wins on average. The difference is the bound. If requests kept arriving between 60 and 110, SSTF would never reach 190, while LOOK and SCAN pass 190 at 130 ms whatever arrives. That is the starvation of SSTF: no bound on the wait, which a single short run does not show.
>
> <ProsesReplay input="verify/proses/p14-sstf.json" label="Replay the SSTF run with its arrivals in Proses" />
>
> <ProsesReplay input="verify/proses/p14-look.json" label="Replay the LOOK run with its arrivals in Proses" />

**Problem 15.** Cylinders 0 to 199, one cylinder per millisecond, and requests are always pending, so the head never stops. A new request arrives at the worst possible moment. How long can it wait at cylinders 10, 100 and 190 under SCAN? Under C-SCAN sweeping up, with a return from 199 to 0 that takes 199 ms? With a return that takes 20 ms?

> [!SOLUTION] Show solution
>
> 1. **SCAN** sweeps 0 to 199 and back, a 398 ms cycle that passes each cylinder twice. At cylinder 10 the two passes are 20 ms apart (down to 0 and back), and then 378 ms pass before the next. A request that arrives just after the upward pass waits 378 ms. At 100 the gaps are 200 and 198, so the worst is 200. At 190 they are 380 and 18, so the worst is 380.
> 2. **C-SCAN** serves only on the upward sweep, so each cylinder is passed once per cycle of $199 + r$ ms, where $r$ is the return time. With $r = 199$ the worst wait is 398 ms at every cylinder; with $r = 20$ it is 219 ms everywhere.
>
> C-SCAN does not shorten the wait in general. It makes the worst case the same for every cylinder, whereas under SCAN a request near an end can wait almost twice as long as one in the middle. With a slow return its worst case is as long as SCAN's worst at the very ends of the disk, and longer than SCAN's at every cylinder in between. With a fast return it is much better near the ends, but at 100 SCAN's 200 still beats 219.

**Problem 16.** A disk turns at 7500 rpm, so one revolution takes $60000 / 7500 = 8$ ms. Each track holds 16 sectors, so a sector passes under the head in 0.5 ms, and reading a sector also takes 0.5 ms. At time 0 the head is on cylinder 40 at the start of sector 5, and sectors arrive in the order 5, 6, 7 and so on, wrapping after 15.
(a) Cylinder 40 has requests for sectors 2, 9 and 13. When does the last read finish in sector-number order, and in the best order?
(b) Add sector 12 on cylinder 41. Moving one cylinder takes 1 ms while the disk keeps turning. SATF (shortest access time first) always takes the request that can start soonest. What order and finish time does it give, and is it optimal?

> [!SOLUTION] Show solution
>
> 1. **(a) Sector order.** Sector 2 has just passed: 13 sectors (6.5 ms) until it returns, plus 0.5 ms to read, so it finishes at 7 ms. Then 9 finishes at 10.5 and 13 at 12.5 ms.
> 2. **(a) Rotational order.** Sector 9 is 4 sectors ahead and finishes at 2.5 ms, 13 at 4.5, and 2 on the next turn at 7 ms. Serving whatever comes under the head next nearly halves the time. Only the drive knows which sector is under the head right now, which is why drives reorder requests themselves.
> 3. **(b) SATF.** At time 0, sector 9 can start in 2 ms and the cylinder-41 request in 3.5 ms, so 9 goes first and ends at 2.5. The head is now at sector 10: 13 can start in 1.5 ms, while a 1 ms seek to cylinder 41 arrives exactly at sector 12. SATF takes 12, finishing at 4. Back on cylinder 40 at 5 ms the head is at sector 15, so 2 (finishing at 7) beats 13, and 13 then needs almost a full turn, finishing at 12.5 ms.
> 4. **Best order.** Finishing cylinder 40 in rotational order (9, 13, 2, done at 7) and then seeking to 41 (head at sector 5 at 8 ms, 7 sectors to wait) finishes at 12 ms, the best of all 24 orders.
>
> Sorting by sector or block number ignores where the platter is. SATF counts both seek and rotation but is still greedy: the 1 ms it saved on sector 12 cost almost a full revolution for sector 13.

**Problem 17.** Linux's mq-deadline scheduler, by default, dispatches reads in increasing sector order in batches of up to 16, and gives each read a deadline 500 ms after it arrives. It checks the oldest read's deadline only when a batch is full or nothing remains above the last sector; an expired read then goes next and starts a new batch. Assume reads only, one request at a time on the device, 30 ms each. At time 0 a batch has dispatched 13 requests, the last at sector 5000. Waiting are A (sector 1200, arrived at −480 ms), B (5400), C (6100) and D (7000); G (1500) arrives at 40 ms and E (8000) at 50 ms. Give the dispatch order. When does A go?

> [!SOLUTION] Show solution
>
> 1. **Time 0.** The batch count is 13, below 16, so the next sector above 5000 goes: B (5400), count 14. A's deadline is $-480 + 500 = 20$ ms.
> 2. **Time 30.** A's deadline has passed, but the batch is not full, so C (6100) goes; count 15.
> 3. **Time 60.** G and E have arrived. The next sector above 6100 is D (7000), and the count reaches 16.
> 4. **Time 90.** The batch is full, so the deadline is checked. A has expired and goes, out of sector order, although 8000 was next.
> 5. **Time 120.** A new batch continues upward from A's sector, 1200, so G (1500) goes, then E (8000) at 150.
>
> The order is B, C, D, A, G, E, and A is dispatched at 90 ms, 70 ms after its deadline. The deadline is checked only between batches, because breaking a sweep costs a long seek; a larger batch makes the deadline looser. Two traps: sending A at 20 ms, and returning to 8000 right after A.

> [!PROSES] Practice in Proses
> - [Every policy on one queue](proses:topic/disk-arm-compare) runs all six on your queue.
> - [C-SCAN, with the return](proses:exercise/ms-x-cscan) counts the jump back.

## Disk timing and geometry {#disk-timing}

These problems use the access-time model of [the storage chapter](/storage#access-time): seek plus rotational latency plus transfer. A revolution takes $60000 / \text{rpm}$ ms, average latency is half a revolution, and reading $n$ of a track's $S$ sectors takes $n/S$ of a revolution. Sectors are 512 bytes; MB, GB and TB are powers of ten, and KiB, MiB and GiB powers of two.

**Problem 18.** A 7500 rpm disk has a 5 ms average seek and 1000 sectors per track. How long does reading 2000 blocks of 4 KiB (8 sectors each) take (a) scattered at random, and (b) contiguous from the start of a track, if a track switch takes 1 ms and lands on the next track's first sector?

> [!SOLUTION] Show solution
>
> 1. A revolution takes $60000/7500 = 8$ ms, so the average latency is 4 ms. One block is $8/1000$ of a revolution, 0.064 ms.
> 2. **(a)** Every block pays its own seek and latency:
>
>    $$
>    \begin{aligned}
>    t_1 &= 5 + 4 + 0.064 = 9.064 \text{ ms},\\
>    T &= 2000 \times 9.064 = 18128 \text{ ms}.
>    \end{aligned}
>    $$
>
>    That is about 18.1 s for 8,192,000 bytes, or 0.45 MB/s; 99.3% of the time is positioning.
> 3. **(b)** 16,000 sectors fill exactly 16 tracks. One seek and one latency (9 ms), 16 revolutions of reading (128 ms) and 15 track switches (15 ms) give 152 ms, or 53.9 MB/s.
>
> The same data on the same disk is about 119 times faster when contiguous. Repeating $2000 \times 9.064$ for (b) charges 2000 seeks instead of one, and writing only $2000 \times 0.064 = 128$ ms forgets the first positioning and the track switches.

**Problem 19.** A 7200 rpm disk has two [zones](/storage#zones): outer tracks hold 1500 sectors and inner tracks 900. What is each zone's transfer rate, how long does a 1 GB file take to read in each zone once the head is in place, and what rpm would give the inner zone the outer zone's rate?

> [!SOLUTION] Show solution
>
> 1. A revolution takes $60000/7200 = 8.333$ ms, and the head reads one whole track per revolution.
> 2. Outer: $1500 \times 512 = 768000$ bytes per revolution, 92.16 MB/s. Inner: 460,800 bytes, 55.30 MB/s.
> 3. 1 GB takes $10^9 / 92.16 \times 10^6 = 10.85$ s outside and 18.08 s inside.
> 4. The rate is sectors per track × 512 × revolutions per second. Keeping 900 sectors, the inner zone needs $1500/900 = 5/3$ times the revolutions: $7200 \times 5/3 = 12000$ rpm.
>
> Seek and latency do not enter a transfer rate. This disk loses 40% of its rate from outside to inside. Computing $7200 \times 900/1500 = 4320$ rpm inverts the ratio: a track with fewer sectors must spin faster.

**Problem 20.** A disk has 3 platters, both surfaces used, and 50,000 cylinders. Cylinders 0 to 19,999 hold 1200 sectors per track, and the rest hold 800. What is the capacity in GB, and what size does a tool that prints GiB with a G suffix (as `lsblk` does) show?

> [!SOLUTION] Show solution
>
> 1. Six surfaces give six heads and six tracks per cylinder.
> 2. Outer zone: $20000 \times 6 \times 1200 = 144{,}000{,}000$ sectors. Inner zone: $30000 \times 6 \times 800$, also 144,000,000.
> 3. In total 288,000,000 sectors × 512 = 147,456,000,000 bytes = 147.46 GB.
> 4. Divided by $2^{30}$ this is 137.33, so the tool prints 137.3G.
>
> Averaging 1200 and 800 over all 50,000 cylinders gives 153.6 GB, which is wrong because the zones have different numbers of cylinders. No bytes vanish between 147.46 GB and 137.3G; only the unit changes. A 1 TB NVMe drive of 1,024,209,543,168 bytes shows as 953.9G for the same reason.

**Problem 21.** An old disk has 63 sectors per track; cylinders and heads count from 0, sectors from 1, and [LBA](/storage#lba) (logical block address, from 0) advances by sector, then head, then cylinder. Cylinder 2, head 5, sector 10 is LBA 2340. How many heads are there? Which CHS address is LBA 100000? How large could a disk be under the old PC BIOS limits of 1024 cylinders, 16 heads and 63 sectors?

> [!SOLUTION] Show solution
>
> 1. With $H$ heads, $c \cdot H + h$ whole tracks precede the track, and $s - 1$ sectors precede the sector on it:
>
>    $$
>    \text{LBA} = (cH + h) \times 63 + (s - 1).
>    $$
>
> 2. Substituting: $2340 = (2H + 5) \times 63 + 9$, so $2H + 5 = 2331/63 = 37$ and $H = 16$.
> 3. A cylinder holds $16 \times 63 = 1008$ blocks. $100000 = 99 \times 1008 + 208$, and $208 = 3 \times 63 + 19$, so the address is cylinder 99, head 3, sector 20. Forward check: $(99 \times 16 + 3) \times 63 + 19 = 100000$.
> 4. The limit is $1024 \times 16 \times 63 = 1{,}032{,}192$ blocks, 528,482,304 bytes: the well-known 528 MB, or 504 MiB, barrier.
>
> Forgetting the $-1$ gives $(2H + 5) \times 63 = 2330$, which has no whole-number solution. A fractional head count means the formula is wrong.

**Problem 22.** A 10,000 rpm disk has a 4 ms average seek and 1200 sectors per track. A file of 36,000 sectors (about 18.4 MB) is read; ignore track-switch time. How long does it take in one extent, in 12 equal extents at random places, and what is the largest number of extents that keeps the time below twice the one-extent time?

> [!SOLUTION] Show solution
>
> 1. A revolution is 6 ms, so reaching an extent costs $4 + 3 = 7$ ms. Transfer is $36000/1200 = 30$ revolutions, 180 ms, however the file is split.
> 2. One extent: $7 + 180 = 187$ ms. Twelve: $12 \times 7 + 180 = 264$ ms.
> 3. $N$ extents take $7N + 180 \le 374$, so $N \le 27.7$ and at most 27 extents (28 take 376 ms).
>
> Fragmentation adds only positioning, 7 ms per extent, which is the time to read 1400 sectors. Charging every extent 187 ms (2244 ms in total) reads the file twelve times, and rounding 27.7 up to 28 breaks the bound.

<Quiz id="q4" />

## SSD questions {#ssd}

An SSD has no seek and no rotation, so its questions are about wear and about how many requests are in flight. The drive numbers in Problems 23, 25 and 26 were measured on a 1 TB consumer NVMe SSD.

**Problem 23.** The drive's health log reports 9% of its rated life used, 183,756,776 data units written (each of 512,000 bytes) and 24,087 power-on hours. It is rated for 800 TBW (terabytes of host writes). (a) How much was written per power-on day? (b) At that rate, when is 800 TBW reached? (c) If wear grows in proportion to host writes, when does it reach 100%? (d) What happens to (b) and (c) if the write amplification (WA, flash bytes written per host byte) doubles?

> [!SOLUTION] Show solution
>
> 1. Host writes: $183756776 \times 512000 = 94.08$ TB. Power-on days: $24087/24 = 1003.6$. **(a)** $94.08 \text{ TB} / 1003.6 = 93.74$ GB per day.
> 2. **(b)** $(800 - 94.08) \text{ TB} / 93.74 \text{ GB}$ is about 7530 days, 20.6 years.
> 3. **(c)** If 9% took 94.08 TB, the remaining 91% takes $94.08 \times 91/9 = 951.3$ TB, about 27.8 years. But "9%" is a whole number, and the NVMe specification leaves its rounding to the vendor. If it is truncated, the true value is anywhere from 9 to 9.99; taking 10% gives $94.08 \times 90/10 = 846.8$ TB and 24.7 years, so the honest answer is the range 24.7 to 27.8 years. Under round-to-nearest it could be as low as 8.5, which gives about 29.6 years.
> 4. **(d)** Wear follows flash writes, $\text{WA} \times$ host writes, so doubling WA halves (c) to 12.4 to 13.9 years. TBW counts only host bytes, so (b) stays 20.6 years.
>
> The rating and the wear indicator measure different things, which is why a drive can wear out long before its TBW: a drive on the same machine showed 100% used after only 39.48 TB of host writes. Using $94.08 \times 100/9 = 1045$ TB as the remaining life forgets the 94 TB already written. The days are power-on days, so calendar years will be longer.

**Problem 24.** An SSD has 1000 GB of raw flash, always full of live data, under random writes. Its garbage collector picks victim blocks at random, so a victim's valid fraction is $u = \text{live}/\text{raw}$ and $\text{WA} = 1/(1-u)$. What is WA if the drive exposes 960 GB? If it exposes 800 GB, and how much over-provisioning (hidden spare flash) is that? What is the most it can expose with WA at most 3?

> [!SOLUTION] Show solution
>
> 1. To free $1-u$ of a victim for new data, the collector must copy the $u$ that is still valid, so the flash writes a whole block for every $1-u$ of host data. At 960 GB, $u = 0.96$ and $\text{WA} = 1/0.04 = 25$.
> 2. At 800 GB, $u = 0.8$ and $\text{WA} = 5$. The spare 200 GB is 20% of the raw flash, or 25% on top of the 800 GB.
> 3. $1/(1-u) \le 3$ needs $u \le 2/3$: at most 666.7 GB exposed, with 333.3 GB spare, 50% on top of the user capacity.
>
> $1/(1-u)$ rises steeply as $u$ approaches 1 (see [write amplification](/storage#write-amplification)), so the last few percent of capacity cause most of the wear. [TRIM](/free-space-performance-and-recovery#trim) helps the same way: deleted blocks that the OS reports to the drive are no longer live, so $u$ falls. WA does not fall in proportion to the spare: going from 4% to 20% spare cut it from 25 to 5, but the next 13 points only take it from 5 to 3.

**Problem 25.** Reads of 4 KiB that bypass the page cache measured: sequential at queue depth 1, 26,633 IOPS at 37.3 µs each; at depth 32, 80,008 IOPS at 399.7 µs; random at depth 1, 14,805 at 67.1 µs; at depth 32, 220,912 at 144.4 µs. Little's law states $L = X \cdot W$: requests in the system equal throughput times time spent inside. (a) Check it on all four runs. (b) Why is the depth-32 random rate not $32 \times 14805$? (c) How many reads must be in flight for 150,000 random reads per second at 144.4 µs each?

> [!SOLUTION] Show solution
>
> 1. **(a)** $26633 \times 37.3\,\mu\text{s} = 0.99$, $80008 \times 399.7\,\mu\text{s} = 31.98$, $14805 \times 67.1\,\mu\text{s} = 0.99$ and $220912 \times 144.4\,\mu\text{s} = 31.90$. Each $L$ equals the depth. It falls slightly short of 1 because for a moment between two reads the benchmark has none outstanding.
> 2. **(b)** $32 \times 14805 = 473760$ would hold only if $W$ stayed at 67.1 µs. At depth 32 requests queue inside the drive and $W$ rises to 144.4 µs, so $X = 32/144.4\,\mu\text{s} = 221607$, which matches the measurement.
> 3. **(c)** $L = 150000 \times 144.4\,\mu\text{s} = 21.66$, so at least 22 reads in flight. The 144.4 µs is the latency at depth 32; a shorter queue waits less, so 22 is on the safe side.
>
> Little's law needs no model of the drive, only a stable system. Thirty-two times the depth gave about 15 times the IOPS. Using the depth-1 latency in (c) suggests about 10 in flight, but that latency does not hold at depth 10.

**Problem 26.** A 20 TB hard disk turns at 7200 rpm, with an 8.5 ms average seek and 120 to 250 MB/s sequentially from inner to outer tracks. A 2 TB SSD does 14,805 random 4 KiB reads per second at depth 1. Workload A is 3000 random 4 KiB reads per second, one at a time per drive, over 1.5 TB. Workload B is a 60 TB video archive, read in full at 300 MB/s or more. How many drives of each type does each workload need, and which would you buy?

> [!SOLUTION] Show solution
>
> 1. **A on disks.** One read costs a seek, half a revolution and the transfer, which for 4 KiB at 120 to 250 MB/s is 0.016 to 0.034 ms. At the slow end, $8.5 + 4.17 + 0.03 = 12.70$ ms, so a disk does 78.7 reads per second. $3000/78.7 = 38.1$, so 39 disks, for 1.5 TB of data.
> 2. **A on SSDs.** One SSD does 14,805 reads per second and holds the 1.5 TB: one drive.
> 3. **B on disks.** $60/20 = 3$ drives. Read together, even their inner tracks give $3 \times 120 = 360$ MB/s, enough.
> 4. **B on SSDs.** Speed is no problem; capacity needs $60/2 = 30$ drives.
>
> Buy an SSD for A (1 against 39) and disks for B (3 against 30). Small random reads are bound by positioning, large sequential data by capacity; count both limits and take the larger. Reading three disks together is striping.

<Quiz id="q5" />

## RAID questions {#raid}

These problems use the RAID levels, parity and reliability model of [the RAID chapter](/disk-management-swap-space-and-raid#raid), including its [small-write cost](/disk-management-swap-space-and-raid#small-write). RAID 10 means stripes across mirrored pairs; RAID 0+1 means a mirror of two stripe sets.

**Problem 27.** An old server has six disks of 2, 4, 4, 4, 6 and 8 TB. How much data fits under classic RAID 0, RAID 1 with all six as copies, RAID 10 as three mirrored pairs, RAID 5 and RAID 6? If you could replace one disk with a new 4 TB disk, which one would you replace, and what would RAID 5 then hold?

> [!SOLUTION] Show solution
>
> 1. Every stripe needs a chunk on every disk, so once the 2 TB disk is full no stripe can be formed, and each disk contributes only 2 TB.
> 2. RAID 0: $6 \times 2 = 12$ TB. RAID 1: 2 TB. RAID 10: $3 \times 2 = 6$ TB. RAID 5: $5 \times 2 = 10$ TB. RAID 6: $4 \times 2 = 8$ TB. Of the 28 TB raw, 16 TB lie unused above the line.
> 3. Replace the smallest disk. The line rises to 4 TB and RAID 5 holds $5 \times 4 = 20$ TB, double. Upgrading the largest disk changes nothing.
>
> Computing RAID 5 as raw minus one disk, $28 - 8 = 20$, is the trap. Linux's md driver is an exception for RAID 0 only: once the small disks fill, it keeps striping across the disks that still have room, so md RAID 0 uses all 28 TB. The redundant levels do not do this.

**Problem 28.** A Linux md RAID 5 array has five disks, 64 KiB chunks and the left-symmetric layout of Figure 2: P starts on the last disk and moves one disk left per stripe, and data starts on the disk after P and wraps. A program reads the byte at 1868 KiB from the start of the array. Which disk holds it, how far into that disk's data area, and which disk holds the stripe's parity?

![A grid of eight stripes by five disks. In stripe 0 the parity chunk P is on disk 5 and D0 to D3 fill disks 1 to 4. In each later stripe P moves one disk to the left, and the data chunks start on the disk after P and wrap around. In stripe 7, P is on disk 3, D28 is on disk 4 and the highlighted D29 is on disk 5, followed by D30 and D31 on disks 1 and 2.](figures/raid5-left-symmetric.svg)

*Figure 2. The left-symmetric RAID 5 layout. Chunk $D_i$ always lands on disk $(i \bmod 5) + 1$.*

> [!SOLUTION] Show solution
>
> 1. Chunk: $1868 = 29 \times 64 + 12$, so the byte is 12 KiB into data chunk D29.
> 2. Stripe: each stripe holds 4 data chunks, and $29 = 7 \times 4 + 1$, so stripe 7, data slot 1 (slots count from 0).
> 3. Parity: P sits on disk $5 - (7 \bmod 5) = 3$. Data starts on the disk after P, so slot 0 is on disk 4 and slot 1, D29, on disk 5.
> 4. Offset: md keeps its metadata near the start of each disk, and offsets count inside the data area after it. Seven stripes of 64 KiB come before stripe 7, so the byte is $7 \times 64 + 12 = 460$ KiB into disk 5's data area.
>
> In this layout consecutive chunks rotate over all disks, which is why sequential reads use every spindle. Placing data in disk order and skipping P is the left-asymmetric layout, which would put slot 1 on disk 2.

Updating a stripe's parity after a partial write can be done in two ways. **Read-modify-write** reads the old data chunks being changed and the old P, and computes $P_\text{new} = P_\text{old} \oplus D_\text{old} \oplus D_\text{new}$ for each changed chunk. **Reconstruct-write** reads the chunks that are not changing and computes P from scratch.

**Problem 29.** A RAID 5 array has six disks (five data chunks and P per stripe) and a 64 KiB chunk, and no old data is in memory. Count disk I/Os for (a) a 4 KiB write inside one chunk, (b) a 320 KiB write starting at a stripe boundary, and (c) a 192 KiB write starting at a stripe boundary, by both methods.

> [!SOLUTION] Show solution
>
> 1. **(a)** Read-modify-write reads the old chunk and old P and writes both: 4 I/Os for 4 KiB. Reconstruct-write would read the other four chunks: 6.
> 2. **(b)** 320 KiB is exactly the five data chunks of a stripe. P is the XOR of the new chunks, so nothing is read: 6 writes.
> 3. **(c)** 192 KiB covers D0, D1 and D2. Read-modify-write reads three chunks and P and writes four: 8. Reconstruct-write reads only D3 and D4 and writes four: 6.
>
> For $k$ changed chunks out of five, read-modify-write costs $2(k + 1)$ and reconstruct-write always 6, so read-modify-write is cheaper for one chunk and reconstruct-write for three or more. Treating (c) as three separate small writes (12 I/Os) forgets that the three chunks share one P.

**Problem 30.** Eight disks each do 180 random 4 KiB I/Os per second and 200 MB/s sequentially. For RAID 0 over 8 disks, RAID 1 over 2, RAID 10 as 4 pairs, and RAID 5 and RAID 6 over 8, give random read IOPS, random write IOPS and sequential read and write MB/s. Random writes are small, and sequential writes cover whole stripes.

> [!SOLUTION] Show solution
>
> 1. Random reads can go to any disk at every 8-disk level: $8 \times 180 = 1440$. RAID 1 serves two reads at once: 360.
> 2. A random write costs 1 disk I/O under RAID 0, 2 under mirroring, 4 under RAID 5 and 6 under RAID 6, shared by all disks: RAID 0 1440, RAID 10 720, RAID 5 360, RAID 6 240. The RAID 1 pair does 180.
> 3. Sequentially, RAID 0 gives $8 \times 200 = 1600$ MB/s, RAID 10 gives 800 (each pair acts as one disk), RAID 5 gives 1400 (7 of 8 chunks are data) and RAID 6 gives 1200. A single stream on RAID 1 gets 200.
>
> Reads are equal across the 8-disk levels, and writes separate them. Calling RAID 5's random writes $7 \times 180 = 1260$ ignores the 4 disk I/Os per small write; the right figure is $8 \times 180/4 = 360$. Full-stripe sequential writes avoid that cost, so $7 \times 200$ is right for them.

**Problem 31.** A five-disk RAID 5 stripe holds four data chunks, shown as 16-bit hex words: D0 = 3A7C, D1 = 91E5, D2 = 4F08 and D3 = C6B3. (a) Compute P. (b) The disk holding D2 dies; rebuild D2. (c) Later, with all disks healthy, a scrub (md reads every stripe and XORs all its chunks) reads D3 as C6B7. What does md see, and can it tell which chunk is wrong?

> [!SOLUTION] Show solution
>
> 1. **(a)** XOR works bit by bit, so take each hex digit as 4 bits and count the ones in each column: odd gives 1, even gives 0. The first digits 3, 9, 4, C are 0011, 1001, 0100, 1100, whose XOR is 0010, which is 2. The other three digit columns also give 2, so P = 2222.
> 2. **(b)** D2 is the XOR of the four survivors: $D_0 \oplus D_1 \oplus D_3 \oplus P = \text{4F08}$. The rebuild works because the position of the missing chunk is known.
> 3. **(c)** The XOR of all five is 0004 instead of 0000, so md reports a mismatch. But D3 = C6B3, D0 = 3A78 or P = 2226 would each make it zero again, so a single parity detects the error without locating it. md's repair for RAID 5 rewrites P, here as 2226, which makes the wrong D3 look correct.
>
> Parity can fill a hole whose position is known, but it cannot locate a silent error.

The program below performs the mapping of Problem 28 and the XORs of Problem 31.

```c title="raid5.c"
#include <stdio.h>

int main(void)
{
    const long n = 5, chunk = 64;      /* disks, KiB per chunk */
    const long off = 1868;             /* KiB from the start of the array */
    long c = off / chunk, in = off % chunk;
    long s = c / (n - 1), k = c % (n - 1);
    long p = n - 1 - s % n;            /* parity disk, counted from 0 */
    long d = (p + 1 + k) % n;          /* data starts after P and wraps */
    printf("chunk D%ld, stripe %ld, slot %ld\n", c, s, k);
    printf("data: disk %ld, %ld KiB into its data area\n", d + 1, s * chunk + in);
    printf("parity: disk %ld\n", p + 1);

    unsigned D[4] = {0x3A7C, 0x91E5, 0x4F08, 0xC6B3};
    unsigned P = D[0] ^ D[1] ^ D[2] ^ D[3];
    printf("P = %04X\n", P);
    printf("D2 rebuilt = %04X\n", D[0] ^ D[1] ^ D[3] ^ P);
    printf("scrub, D3 read as C6B7: %04X\n", D[0] ^ D[1] ^ D[2] ^ 0xC6B7u ^ P);
    return 0;
}
```

```text output-of="raid5.c"
chunk D29, stripe 7, slot 1
data: disk 5, 460 KiB into its data area
parity: disk 3
P = 2222
D2 rebuilt = 4F08
scrub, D3 read as C6B7: 0004
```

**Problem 32.** Six disks numbered 1 to 6 are arranged as RAID 5, RAID 6, RAID 10 with mirrored pairs {1,2}, {3,4}, {5,6}, and RAID 0+1 with stripe sets {1,2,3} and {4,5,6}, one mirroring the other. Of the 15 possible pairs of failed disks, how many does each survive without data loss? Of the 20 possible triples?

> [!SOLUTION] Show solution
>
> 1. There are $\binom{6}{2} = 15$ pairs and $\binom{6}{3} = 20$ triples.
> 2. **RAID 5** loses two chunks of every stripe with any two failures: 0 and 0. **RAID 6** survives any two (P and Q solve two unknowns) but no three: 15 and 0.
> 3. **RAID 10** dies only when both disks of one pair fail, which is 3 of the 15 pairs, so it survives 12. A triple survives only if it takes one disk from each pair: $2 \times 2 \times 2 = 8$.
> 4. **RAID 0+1** loses a whole stripe set with any one failure, so it survives only when all failures fall in the same set: 3 pairs per set, 6 in all, and 2 triples.
>
> As fractions of two-disk failures: RAID 6 100%, RAID 10 80%, RAID 0+1 40%, RAID 5 0%. That RAID 10 survives some triples does not make it safer than RAID 6: "any two" is a guarantee, "some three" is luck. RAID 0+1 uses the same disks and capacity as RAID 10 and survives only half as many pairs.

**Problem 33.** Eight disks each have an MTTF (mean time to failure) of 500,000 hours and an MTTR (mean time to repair) of 50 hours, with independent failures. Find the [mean time to data loss](/disk-management-swap-space-and-raid#mirroring) (MTTDL) for RAID 5 over all eight, RAID 10 as four pairs, and RAID 6 over all eight, and the data capacity of each in disks.

> [!SOLUTION] Show solution
>
> 1. A first failure occurs every $500000/8 = 62500$ hours on average.
> 2. **RAID 5.** Data is lost if any of the other 7 fails within the 50-hour repair, probability about $7 \times 50/500000 = 0.0007$:
>
>    $$
>    \frac{62500}{0.0007} \approx 8.93 \times 10^{7} \text{ h},
>    $$
>
>    about 10,200 years, with 7 disks of data.
> 3. **RAID 10.** Only the failed disk's partner is fatal, probability 0.0001, so MTTDL is $6.25 \times 10^8$ h, about 71,300 years, 7 times longer, with 4 disks of data.
> 4. **RAID 6** needs a second failure (0.0007) and then a third among the remaining 6 within the repair (0.0006):
>
>    $$
>    \frac{62500}{0.0007 \times 0.0006} \approx 1.49 \times 10^{11} \text{ h},
>    $$
>
>    about 17 million years, with 6 disks of data.
>
> The mirror beats RAID 5, but RAID 6 lasts about 238 times longer than RAID 10 and holds two more disks of data. In closed form, $\text{MTTF}^2 / (n(n-1)\,\text{MTTR})$ for RAID 5 and $\text{MTTF}^3 / (n(n-1)(n-2)\,\text{MTTR}^2)$ for RAID 6. All of these assume independent failures and count only whole-disk failures.

**Problem 34.** A RAID 5 array of six 12 TB disks loses one disk. The replacement accepts 150 MB/s, and each disk has one unrecoverable read error (URE, a sector that cannot be read) per $10^{14}$ bits. (a) What is the shortest rebuild time? (b) What is the chance of at least one URE during the rebuild? (c) Repeat for one URE per $10^{15}$ bits. What does RAID 6 change?

> [!SOLUTION] Show solution
>
> 1. **(a)** $12 \times 10^{12} / 150 \times 10^6 = 80000$ s, about 22 hours with no other load.
> 2. **(b)** The rebuild reads all five survivors, 60 TB, which is $4.8 \times 10^{14}$ bits, so 4.8 UREs are expected. For a tiny $p$, $(1-p)^N \approx e^{-Np}$:
>
>    $$
>    P(\text{no URE}) \approx e^{-4.8} = 0.0082,
>    $$
>
>    so 99.2% of such rebuilds hit a URE. With one disk already gone, the URE is a second missing chunk in its stripe, and that data is lost. The data-sheet figure is an upper bound, and real drives usually do far better, so 99.2% is the pessimistic case; even so, RAID 6 or a smaller array is the safe answer.
> 3. **(c)** At $10^{-15}$, 0.48 UREs are expected and $e^{-0.48} = 0.62$, still a 38% chance. Under RAID 6, every stripe keeps one redundant chunk during a single-disk rebuild, so Q repairs the URE and the rebuild continues.
>
> The rate is per bit. Forgetting the factor of 8 gives 0.6 expected errors and a reassuring 45%. Problem 33's 10,200 years do not protect against this, because MTTDL counts only whole-disk failures.

**Problem 35.** A database server needs at least 20 TB, at least 1000 random 4 KiB IOPS with 70% reads and 30% writes, and must survive any single disk failure. You have eight 6 TB disks of 180 IOPS each. Which of RAID 0, 10, 5 and 6 do you choose? What changes if writes fall to 10%?

> [!SOLUTION] Show solution
>
> 1. The array does $8 \times 180 = 1440$ disk I/Os per second. Divide by the average cost per request: a read costs 1, a write $w$.
> 2. **RAID 0** survives no failure. **RAID 10:** 24 TB, cost $0.7 + 0.3 \times 2 = 1.3$, about 1108 IOPS, so all three needs are met. **RAID 5:** 42 TB, cost 1.9, 758 IOPS. **RAID 6:** cost 2.5, 576 IOPS.
> 3. Choose RAID 10. RAID 5 offers the most space, but the 30% writes at 4 I/Os each put it a quarter short.
> 4. At 10% writes RAID 5 costs 1.3, gives about 1108 IOPS and 42 TB, and now qualifies; RAID 6 reaches 960, still short.
>
> Space was never the constraint here. Dividing all 1440 by 4 forgets that reads still cost one I/O; weight the two costs by the mix.

> [!PROSES] Practice in Proses
> - [The small write](proses:topic/raid-write) counts the reads both ways.
> - [Where each chunk goes](proses:topic/raid-layout) draws the layout.

<Quiz id="q6" />

## I/O questions {#io}

These problems count what I/O really costs the CPU: interrupts, copies, bus cycles and waiting. They use [the I/O hardware chapter](/io-hardware-interrupts-and-dma) and [the kernel I/O subsystem chapter](/the-kernel-io-subsystem).

**Problem 36.** One CPU ran 4 KiB random reads that bypass the page cache on an NVMe SSD for 5 s. At queue depth 1 there were 113,365 reads and exactly 113,365 interrupts. At depth 32 there were 1,594,288 reads but only 531,038 interrupts: completions that finish close together are collected by one run of the handler, about 3 per interrupt. Charge 2 µs of CPU per interrupt. With polling, the CPU instead checks the completion queue continuously. What share of the CPU do interrupts take in each run, and at what read rate would polling cost the same?

> [!SOLUTION] Show solution
>
> 1. Depth 1: $113365/5 = 22673$ interrupts per second, times 2 µs, is 4.5% of the CPU.
> 2. Depth 32: $531038/5 = 106208$ interrupts per second (while reading 318,858 per second) cost 21.2%. Assuming one interrupt per read would give 63.8%.
> 3. Polling costs 100% of a CPU at any rate. Interrupts cost the same at $1 \text{ s} / 2\,\mu\text{s} = 500000$ interrupts per second, which at 3 reads per interrupt is 1,500,000 reads per second.
>
> The cost follows interrupts rather than reads, and collecting several completions per interrupt pushed the break-even point three times further out. Device-side [interrupt coalescing](/io-hardware-interrupts-and-dma#interrupt-priority), a count or time threshold set through an NVMe Set Features command, would cut interrupts further, but Linux leaves it off by default. The trap is to assume one interrupt per I/O instead of reading the counter.

**Problem 37.** A device streams 40 MB/s ($10^6$ bytes per MB) in 4-byte words to a 1 GHz CPU. Programmed I/O costs 40 cycles per word. DMA moves 4000-byte blocks, each costing 2500 cycles to set up and 1500 for its completion interrupt. The memory bus carries $10^8$ words per second and DMA moves each word across it once. The CPU needs the bus 40% of its time, for cache misses, and stalls if DMA holds it then. What fraction of the CPU does each method cost?

> [!SOLUTION] Show solution
>
> 1. There are $40 \times 10^6 / 4 = 10^7$ words per second.
> 2. **PIO:** $10^7 \times 40 = 4 \times 10^8$ cycles, 40% of the CPU.
> 3. **DMA, CPU work:** $10^4$ blocks per second at 4000 cycles each is $4 \times 10^7$ cycles, 4%.
> 4. **DMA, bus contention:** the controller holds the bus for $10^7$ of its $10^8$ transfers, 10% of the time ([cycle stealing](/io-hardware-interrupts-and-dma#dma-steps)). The CPU needs the bus only 40% of the time, so it stalls $0.4 \times 0.1 = 4\%$.
> 5. DMA costs 8% in total, 5 times cheaper than PIO.
>
> Counting only the 4% of setups ignores the stolen cycles, and charging the whole 10% as stall (14% in total) forgets that the CPU runs from its cache 60% of the time.

**Problem 38.** An interrupt costs 2 µs of CPU. (a) How many interrupts per second can one CPU take, and what is left for programs? (b) What is the limit if programs need 60% of the CPU? (c) Can one CPU within that limit serve a 10 Gbit/s card receiving back-to-back 1500-byte packets, one interrupt each? If not, how many packets must one interrupt cover?

> [!SOLUTION] Show solution
>
> 1. **(a)** $1/2\,\mu\text{s} = 500000$ per second, leaving nothing for programs. This is interrupt livelock.
> 2. **(b)** Handlers may use 40%: $0.4 \text{ s}/2\,\mu\text{s} = 200000$ per second.
> 3. **(c)** A packet is $1500 \times 8 = 12000$ bits, so $10^{10}/12000 = 833333$ packets per second, needing 1.67 CPU-seconds per second (167%). One CPU cannot do it.
> 4. With $k$ packets per interrupt, $833333/k \le 200000$ requires $k \ge 4.17$, so $k = 5$: 166,667 interrupts per second, 33.3% of the CPU. At $k = 4$, 208,333 interrupts use 41.7%, over budget.
>
> Alternatively, a multi-queue card can spread the interrupts over $\lceil 1.67/0.4 \rceil = 5$ CPUs. Network rates are in bits, and the factor must be rounded up.

**Problem 39.** A camera sends unstoppable bursts at 5 MB/s into 1 MB buffers; data that finds no free buffer is lost. The disk writes full buffers one at a time, in order, each taking 10 ms of positioning and 250 ms of transfer, and a buffer is free once written. How many buffers does a 10 MB burst need? How long a burst do 3 buffers survive? Is double buffering enough?

> [!SOLUTION] Show solution
>
> 1. A buffer fills in 200 ms and takes $10 + 250 = 260$ ms to write, so the disk falls 60 ms further behind with every MB (Figure 3).
> 2. MB 1 fills buffer A from 0 to 200, and A is written until 460. MB 2 fills B from 200 to 400. At 400 MB 3 arrives while A is still being written and B waits, so a third buffer is needed: double buffering has already failed.
> 3. MBs 4 to 6 each find three buffers in use. At 1200, MB 7 arrives while MB 4's write runs until 1240 and MBs 5 and 6 wait, so a fourth buffer is needed, and four suffice to the end of the burst, which the disk finishes writing at 2800 ms.
> 4. A 10 MB burst needs 4 buffers. Three buffers survive bursts of up to 6 MB, two only 2 MB, and a stream that never stops overflows any number.
>
> [Double buffering](/the-kernel-io-subsystem#double-buffering) works only when a write finishes before the next buffer fills. Compare write time with fill time before trusting two buffers.

![Two time rows from 0 to 2800 ms. The top row shows ten 1 MB fills of 200 ms each, with the number of buffers in use when each fill starts: 1, 2, 3, 3, 3, 3, 4, 4, 4, 4. The bottom row shows ten disk writes of 260 ms each, the first from 200 to 460 ms and the last ending at 2800 ms, each starting when the previous write ends.](figures/buffers.svg)

*Figure 3. Fill and write timelines for the camera burst. The red counts are the buffers in use when each MB starts to arrive.*

**Problem 40.** One thread on one CPU has two jobs; system calls take no time. Messages arrive on a [socket](/io-hardware-interrupts-and-dma#sockets-poll) at 3, 7 and 11 ms, each needing 2 ms of handling (M1 to M3). Job B is 8 ms of CPU work, run in 2 ms pieces. The blocking version calls `recv` and handles M1, M2 and M3 in turn, then runs B. The nonblocking version loops: try `recv`, handle a message if there is one, otherwise run a piece of B. In the asynchronous version B runs and each message's handler runs as soon as it arrives. Find each version's total time and how long each message waits.

> [!SOLUTION] Show solution
>
> 1. **Blocking.** `recv` sleeps until 3, M1 runs 3 to 5, sleep to 7, M2 runs 7 to 9, sleep to 11, M3 runs 11 to 13. B can only start after the third message: done at 21 ms. The CPU sat idle for $3 + 2 + 2 = 7$ ms, and no message waited.
> 2. **Nonblocking.** At 0 `recv` fails with EAGAIN (no data yet, try again), so B runs 0 to 2, and again 2 to 4. At 4 M1 is found and runs 4 to 6, after waiting 1 ms. B 6 to 8, M2 8 to 10, B 10 to 12 finishes B, M3 12 to 14. Done at 14 ms; each message waited 1 ms.
> 3. **Asynchronous.** B 0 to 3, M1 3 to 5, B 5 to 7, M2 7 to 9, B 9 to 11, M3 11 to 13, the last millisecond of B 13 to 14. Done at 14 ms; no message waited.
>
> When the CPU is never idle, the total equals the CPU work, $6 + 8 = 14$ ms, for both nonblocking and asynchronous I/O (Figure 4). Asynchronous I/O wins on response time; with pieces longer than 2 ms the nonblocking messages would wait longer.

![Three timelines from 0 to 21 ms with messages arriving at 3, 7 and 11 ms, marked by red triangles. Blocking: the CPU is idle until 3, runs M1 from 3 to 5, idles, runs M2 from 7 to 9, idles, runs M3 from 11 to 13, then runs the 8 ms job B from 13 to 21. Nonblocking: pieces of B run 0 to 4, M1 runs 4 to 6, B 6 to 8, M2 8 to 10, B 10 to 12, M3 12 to 14. Asynchronous: B runs 0 to 3, M1 3 to 5, B 5 to 7, M2 7 to 9, B 9 to 11, M3 11 to 13 and the last millisecond of B 13 to 14.](figures/io-models.svg)

*Figure 4. The three I/O models on the same workload. The red triangles mark message arrivals.*

**Problem 41.** A hardware timer counts down and interrupts at 0. The OS keeps alarms in a [time-sorted list](/io-hardware-interrupts-and-dma#clocks-timers) and loads the timer for the earliest. At time 0, P1 wants an alarm in 25 ms, P2 one every 20 ms three times, and P3 one in 52 ms. At 33 ms P4 asks for one in 7 ms; at 44 ms P3 cancels. Count the interrupts, the signals and the timer loads.

> [!SOLUTION] Show solution
>
> 1. **Time 0.** Absolute times are P2 20, P1 25, P3 52. Load 20 (load 1).
> 2. **20.** Interrupt; signal P2, which is re-queued for 40. The head is now 25: load 5 (load 2).
> 3. **25.** Interrupt; signal P1. The head is 40: load 15 (load 3).
> 4. **33.** P4 is due at $33 + 7 = 40$, equal to P2's time. The head is still 40 and the timer is already set for it, so no reload.
> 5. **40.** One interrupt, two signals, P2 and P4. P2 is re-queued for 60. The head is 52: load 12 (load 4).
> 6. **44.** P3 cancels, so nobody needs 52 any more. Reload for 60: countdown 16 (load 5).
> 7. **60.** Interrupt; signal P2 for the third and last time. The list is empty and the timer stops.
>
> There are 4 interrupts (20, 25, 40, 60), 5 signals and 5 loads (20, 5, 15, 12, 16), and P3 never fires. Reload only when the head of the list changes. Counting two interrupts at 40 or a reload at 33 are the usual traps; skipping the reload at 44 leaves a useless interrupt at 52.

**Problem 42.** Traced with a system-call tracer, a 16-byte file read took 180 µs when the file was not cached and 6 µs when it was (over six runs, 131 to 537 µs cold and 6 to 15 µs warm). (a) What is the average at a 90% hit ratio? (b) What hit ratio keeps the average at most 12 µs? (c) And if every miss costs 537 µs?

> [!SOLUTION] Show solution
>
> 1. With hit ratio $h$, the average is $6h + 180(1 - h) = 180 - 174h$. The 180 µs is the whole cold read, cache lookup included.
> 2. **(a)** $0.9 \times 6 + 0.1 \times 180 = 5.4 + 18 = 23.4$ µs; the 10% of misses contribute 18 of it.
> 3. **(b)** $180 - 174h \le 12$ gives $h \ge 168/174 = 0.966$, a 96.6% hit ratio.
> 4. **(c)** $537 - 531h \le 12$ gives $h \ge 525/531$, 98.9%.
>
> From 90% to 99% hits the average falls from 23.4 to 7.74 µs, three times faster: a few slow misses dominate the average. Charging a miss $6 + 180 = 186$ µs counts the lookup twice and gives 24 µs at 90%.

**Problem 43.** A program reads the first 64 KiB of an uncached file in four 16 KiB `read` calls, then reads it again; read-ahead is off. Version 1 reads through the page cache. Version 2 opens the file with `O_DIRECT`, so data moves straight between device and user buffer and nothing is cached. Count DMA transfers, CPU copies, context switches (a sleep counts two) and interrupts in each version.

> [!SOLUTION] Show solution
>
> 1. In version 1, data comes from the SSD into the page cache by DMA, and the CPU copies it from the page cache into the user buffer. In version 2 the DMA goes straight into the user buffer.
> 2. **Buffered, first pass:** 4 misses, each one request: 4 DMA transfers, 4 sleeps (8 context switches), 4 interrupts and 4 CPU copies of 16 KiB.
> 3. **Buffered, second pass:** everything is cached, so no DMA, no sleep and no interrupt, but still 4 CPU copies.
> 4. **O_DIRECT, both passes:** 4 DMA transfers, 0 copies, 8 context switches and 4 interrupts each, because nothing was kept.
> 5. Totals: buffered 4 DMA, 8 copies (128 KiB), 8 context switches, 4 interrupts; O_DIRECT 8 DMA, 0 copies, 16 context switches, 8 interrupts.
>
> A DMA transfer is not a CPU copy: the controller moves those bytes. And O_DIRECT does not save context switches; here it sleeps on every read, twice as often as the buffered version.

The program below runs both versions on a real file, counting sleeps as voluntary context switches with `getrusage`.

```c id="copies-core"
static int pass(const char *path, int flags, const char *name, int k)
{
    int fd = open(path, O_RDONLY | flags);
    void *buf;
    if (fd < 0 || posix_memalign(&buf, 4096, CHUNK) != 0) return 1;
    posix_fadvise(fd, 0, TOTAL, POSIX_FADV_RANDOM);   /* no read-ahead */
    long s0 = sleeps();
    double t0 = now_us();
    for (off_t off = 0; off < TOTAL; off += CHUNK)
        if (pread(fd, buf, CHUNK, off) != CHUNK) return 1;
    double us = (now_us() - t0) / (TOTAL / CHUNK);
    printf("%-8s pass %d: 4 reads of 16 KiB, slept %ld times, "
           "%4.0f us per read\n", name, k, sleeps() - s0, us);
    close(fd);
    free(buf);
    return 0;
}
```

> [!REALRUN] On a real machine
>
> On a Linux desktop with a consumer NVMe SSD, reading a 705 KiB compressed document file:
>
> ```text
> buffered pass 1: 4 reads of 16 KiB, slept 4 times,   96 us per read
> buffered pass 2: 4 reads of 16 KiB, slept 0 times,    2 us per read
> O_DIRECT pass 1: 4 reads of 16 KiB, slept 4 times,  128 us per read
> O_DIRECT pass 2: 4 reads of 16 KiB, slept 4 times,   83 us per read
> ```
>
> The sleep counts are exactly those of Problem 43. A cached read costs about 2 µs, the CPU copy of 16 KiB, against roughly 100 µs for a trip to the drive. The very first run after the file was evicted took 1694 µs per read in its first pass, because the file system's own metadata had to come from the drive too.

<details><summary>Full program</summary>

```c title="copies.c"
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>

enum { CHUNK = 16 * 1024, TOTAL = 64 * 1024 };

static long sleeps(void)            /* voluntary context switches so far */
{
    struct rusage u;
    getrusage(RUSAGE_SELF, &u);
    return u.ru_nvcsw;
}

static double now_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e6 + t.tv_nsec / 1e3;
}

static int pass(const char *path, int flags, const char *name, int k)
{
    int fd = open(path, O_RDONLY | flags);
    void *buf;
    if (fd < 0 || posix_memalign(&buf, 4096, CHUNK) != 0) return 1;
    posix_fadvise(fd, 0, TOTAL, POSIX_FADV_RANDOM);   /* no read-ahead */
    long s0 = sleeps();
    double t0 = now_us();
    for (off_t off = 0; off < TOTAL; off += CHUNK)
        if (pread(fd, buf, CHUNK, off) != CHUNK) return 1;
    double us = (now_us() - t0) / (TOTAL / CHUNK);
    printf("%-8s pass %d: 4 reads of 16 KiB, slept %ld times, "
           "%4.0f us per read\n", name, k, sleeps() - s0, us);
    close(fd);
    free(buf);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s file-of-at-least-64-KiB\n", argv[0]);
        return 2;
    }
    int fd = open(argv[1], O_RDONLY);          /* start with a cold cache */
    if (fd < 0) return 1;
    posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED);
    close(fd);
    if (pass(argv[1], 0, "buffered", 1) || pass(argv[1], 0, "buffered", 2))
        return 1;
    if (pass(argv[1], O_DIRECT, "O_DIRECT", 1) ||
        pass(argv[1], O_DIRECT, "O_DIRECT", 2))
        return 1;
    return 0;
}
```

</details>

> [!DEEPER] Going deeper: a disk read in a small kernel
>
> The teaching kernel xv6 follows the buffered path of Problem 43. [bread()](xv6:kernel/bio.c#bread) looks for the block in the buffer cache and, when the cache holds no valid copy, calls [virtio_disk_rw()](xv6:kernel/virtio_disk.c#virtio_disk_rw). That function chains descriptors for a request header, the data buffer and a status byte, tells the device by writing a register, and puts the caller to sleep. The device moves the block into the buffer by DMA, so the CPU never copies it. When the device finishes it interrupts, [devintr()](xv6:kernel/trap.c#devintr) passes the interrupt on to [virtio_disk_intr()](xv6:kernel/virtio_disk.c#virtio_disk_intr), and that handler wakes the sleeper. The handler loops over every completion the device has posted since its last look, so one interrupt can finish several requests, which is the saving measured in Problem 36. xv6 has no elevator: each request goes to the device in the order it was issued.

**Problem 44.** A printer prints 2 s per page, first come first served; a spooled page takes 50 KB, and a job's spool file is deleted when it has printed. P1 submits 6 pages at 0 s, P2 2 pages at 3 s, P3 4 pages at 5 s and P4 1 page at 9 s. (a) Without spooling each process is blocked until its job has printed. How long is each blocked? (b) With spooling, what is the peak spool space? (c) When does the last page come out?

> [!SOLUTION] Show solution
>
> 1. In arrival order, P1 prints from 0 to 12, P2 12 to 16, P3 16 to 24 and P4 24 to 26.
> 2. **(a)** P1 is blocked 12 s, P2 from 3 to 16 (13 s), P3 from 5 to 24 (19 s) and P4 from 9 to 26 (17 s), 61 s in total.
> 3. **(b)** With [spooling](/the-kernel-io-subsystem#spooling) each print command returns at once. Between 9 and 12 s, P1 is printing and P2, P3 and P4 wait, so all $6 + 2 + 4 + 1 = 13$ pages are spooled: 650 KB.
> 4. **(c)** The last page comes out at 26 s either way.
>
> Spooling frees the processes; it does not speed up the printer. Counting only the waiting jobs (7 pages, 350 KB) forgets that the printing job keeps its file until it is done.

> [!PROSES] Practice in Proses
> - [Polling, interrupts and DMA compared](proses:topic/io-xfer-compare) charges one transfer all three ways.
> - [The CPU's share with interrupts](proses:exercise/ios-x-irq-busy) asks for that share.
> - [Three reads side by side](proses:topic/io-modes-compare) plays the three read modes.

<Quiz id="q7" />

## Design: storage for an order database {#design}

A shop's order system runs on one server. Six decisions follow, each starting with the obvious answer, showing where its numbers fail, and giving a design that works.

**The workload.** The tables hold 3 TB. At peak the database serves 40,000 random reads and 8,000 random writes of 4 KiB per second over 64 connections, and 3,000 commits per second, each appending 8 KiB to a log; an order counts as placed only when its commit is on stable storage, and a commit may wait at most 5 ms. Writes average 15 MB/s over a day. RAM is 128 GiB, 96 GiB of it the database's own cache. Backups keep 30 days; about 2% of the data changes daily, the window is 6 hours a night (12 on Sunday), and the backup link is 1 Gbit/s.

**The targets.** The shop survives any single drive failure, a committed order survives a power cut, and any of the last 30 days can be restored. Fast storage needs 4 TB usable, so 3 TB fills it to 75% (Decision 5 explains why). A 2 TB NVMe SSD costs 14,000 rupees, an 8 TB hard disk 16,000, and the drive budget is 150,000.

**Measured givens.** The example hard disk of [the storage chapter](/storage#access-time), which spins at 12,000 rpm with a 6 ms average seek and 2048 sectors per track, does 117 random 4 KiB reads per second. The SSDs are assumed to perform like the drive of Problem 25, which also does 168,081 random 4 KiB writes per second at queue depth 32 and 103,024 at depth 1.

### Decision 1: drive type {#d-drives}

**Problem 45.** Hard disks or SSDs? How many drives do random I/O and capacity each require?

> [!SOLUTION] Show solution
>
> 1. **The obvious answer** is hard disks: 2000 rupees per TB against 7000 for SSDs, and one 8 TB disk holds everything.
> 2. **Where it fails:** peak random I/O is $40000 + 8000 = 48000$ per second. At 117 per disk that needs $48000/117 = 410.26$, so 411 disks before any RAID, costing 6,576,000 rupees, 43.8 times the budget. Each random read waits for the arm and the platter.
> 3. **SSDs:** the reads use $40000/220912 = 18.1\%$ of one SSD and the writes $8000/168081 = 4.8\%$. One SSD does the random reads of about 1888 hard disks. The whole peak load is about 23% of one SSD, so capacity decides the count: $4/2 = 2$ SSDs before redundancy.
>
> Buy random I/O per rupee, and capacity per rupee only for capacity-bound data. Count the requests actually in flight: the 64 connections keep many outstanding, so depth-32 figures apply. The depth-1 figure, $40000/14805 = 2.7$ SSDs for reads alone, holds only if a single program waits for every read. The depth-1 writes look fast (at 103,024 per second) because they stop in the drive's cache; Decision 4 returns to that cache.

### Decision 2: RAID level {#d-raid}

**Problem 46.** Choose among RAID 0, 5, 6 and 10 for 2 TB SSDs, 4 TB usable and survival of any single drive failure. Each SSD has an MTTF of 200,000 hours; a small write costs 4 I/Os under RAID 5, 6 under RAID 6 and 2 under mirroring.

> [!SOLUTION] Show solution
>
> 1. **The obvious answer** is RAID 0, since SSDs rarely fail: two drives, 28,000 rupees, both working on every request. But any single failure loses everything. The MTTDL is $200000/2 = 100000$ h, about 11.4 years, and since failures arrive at random the chance of a loss within $t$ hours is $1 - e^{-t/\text{MTTDL}}$. Over three years, which is 26,280 h, that is $1 - e^{-0.2628} = 23.1\%$: about one shop in four loses its orders.
> 2. **Repair time.** Linux's md driver rebuilds at up to 200,000 KiB/s per device and throttles towards 1,000 KiB/s while other I/O runs. At the top rate a 2 TB rebuild takes $2 \times 10^{12} / (200000 \times 1024) = 9766$ s, about 2.7 hours. At the bottom rate it takes 22.6 days, so a busy server should raise the minimum.
> 3. **The candidates.** RAID 5 on 3 SSDs (costing 42,000 rupees) turns peak load into $40000 + 8000 \times 4 = 72000$ device I/Os and rebuilds by reading 4 TB. RAID 6 on 4 SSDs (costing 56,000) gives $40000 + 8000 \times 6 = 88000$ and reads 6 TB. RAID 10 on 4 SSDs (costing 56,000) gives only 56,000 and rebuilds by copying one 2 TB drive.
> 4. **Durability on paper** with a 2.7-hour repair: RAID 5 of 3 gives $\text{MTTF}^2 / (3 \times 2 \times 2.7) \approx 2.5 \times 10^9$ h, and RAID 10 with two pairs about $3.7 \times 10^9$ h. Both far exceed any server's life, so small writes and rebuild cost decide.
> 5. **Design:** RAID 10 over 4 SSDs plus a fifth as a hot spare, 70,000 rupees. Each drive sees $56000/4 = 14000$ I/Os per second at peak, 10,000 reads and 4,000 writes, about 7% of its capability, and the spare lets the rebuild start at once.
>
> MTTDL assumes independent failures, but both halves of a mirror receive identical writes and wear together, and Problem 23 showed a consumer drive at 100% used after 39.48 TB of host writes. Buy the two halves of each pair from different batches and watch the wear. RAID 5 gives the most space per rupee but reads twice before every small write and reads every surviving drive to rebuild. And RAID is not a backup: a mistaken delete is mirrored instantly.

### Decision 3: I/O scheduler {#d-scheduler}

**Problem 47.** The array has no arm, and each NVMe drive has 32 hardware queues. At night a backup reads the whole database sequentially, 1 MiB at a time with 32 reads in flight, while orders keep arriving as 4 KiB random reads, one at a time per connection. Should the scheduler be none, mq-deadline or BFQ, and how do orders stay fast during the backup?

> [!SOLUTION] Show solution
>
> 1. **The obvious answer** is a sorting or fair scheduler: mq-deadline sorts in one direction by sector, much like C-LOOK, and gives reads deadlines, and BFQ gives each process a fair share.
> 2. **Throughput.** Measured through a loop device backed by a file on one SSD, 4 KiB random reads at depth 32 gave 220,747 per second under none, 215,147 under mq-deadline and 186,920 under BFQ: mq-deadline costs 2.5% and BFQ 15.3%. Sorting saves seeks, and an SSD has none, so sorting is only overhead.
> 3. **Isolation.** With the backup running, an order read took 5965.6 µs under none, 5725.7 under mq-deadline and 5564.7 under BFQ, against about 72 µs alone: every scheduler makes it about 80 times slower. Repeated runs varied between 3.2 and 7.3 ms with no consistent winner. A likely cause is that each order read queues inside the drive behind up to 32 MiB of backup reads already dispatched, where kernel reordering cannot reach.
> 4. **Cap the backup.** It can never send more than the 1 Gbit/s link carries, 125 MB/s, so limiting it there costs nothing. Measured with the scheduler at none, an order read took 74.9 µs alone, 3420.0 µs beside the uncapped backup and 76.0 µs beside a backup capped at 125 MiB/s, which still moved 131 MB/s, about what the link carries. On Linux, put the backup in a control group with an I/O bandwidth limit on the device, or use the backup tool's own rate limit.
>
> Use none on the SSDs, which is Linux's default for NVMe, and mq-deadline on the backup box's hard disks, where seeks are real. A noisy neighbour, a job that keeps a shared drive so busy that everyone else slows down, is fixed by limiting what it sends rather than by reordering.

### Decision 4: caching and fsync {#d-fsync}

**Problem 48.** Can the log stay in the page cache? Should every commit call `fsync`? How many commits per second does each allow? (`fsync` returns once a file's data and metadata are on stable storage; `fdatasync` skips metadata not needed to read the data back. Both also make the drive flush its write cache.)

> [!SOLUTION] Show solution
>
> 1. **Page cache only.** `write` copies into the page cache and returns. By default Linux writes a dirty page back once it has been dirty for about 30 s, with flusher threads waking every 5 s, and consumer drives then hold writes in a volatile write-back cache. A power cut can lose up to about 35 s of commits, more than $30 \times 3000 = 90000$ orders that were reported as placed.
> 2. **fsync per commit.** On the SSD, appending 8 KiB with an `fdatasync` after each managed 497 writes per second, 64 KiB per `fdatasync` managed 508, and 8 KiB without syncing 91,714. One flush therefore takes $1/497 = 2.01$ ms, so at most 497 commits per second against 3,000 arriving: the queue grows by 2,503 per second and waits grow without limit.
> 3. **[Group commit](/free-space-performance-and-recovery#journaling).** About $3000 \times 2.01 \text{ ms} \approx 6$ commits arrive during one flush. When it ends, one `fdatasync` covers all of them, about 48 KiB, and a 64 KiB flush, which covers up to 8 commits, costs about the same 2 ms. Capacity becomes $508 \times 8 = 4064$ commits per second.
> 4. **Worst wait.** A commit arriving just after a flush starts waits for that flush and then its own: $2 \times 1/508 = 3.94$ ms, within 5 ms.
>
> Every order is still on flash before it is confirmed; the flush is shared. The data files themselves use the database's own 96 GiB cache and `O_DIRECT`, so the page cache does not hold a second copy. Expecting a fast SSD to make fsync cheap is the trap: its 168,081 random writes per second stop in the drive's cache, and a flush empties that cache to flash in about 2 ms. Datacenter SSDs with power-loss protection can acknowledge a flush from their cache; this consumer drive cannot.

### Decision 5: swap and how full to fill the SSDs {#d-swap-wear}

**Problem 49.** Of 128 GiB of RAM, 8 GiB is kernel and locked pages, 96 GiB database cache and 10 GiB other programs at peak. Writes average 15 MB/s; each 2 TB SSD has 2.2 TB of raw flash rated for 3000 erase cycles, and should last 5 years. How much swap is needed, and how full may the SSDs get? Use $\text{WA} = 1/(1-u)$ with $u$ = live data / raw flash.

> [!SOLUTION] Show solution
>
> 1. **Swap.** The old rule of twice the RAM gives 256 GiB, 275 GB of the array. By the method of [swap sizing](/disk-management-swap-space-and-raid#swap-size), memory that could need swap is $96 + 10 = 106$ GiB and pageable RAM is $128 - 8 = 120$ GiB, so the minimum is $106 - 120 < 0$, that is 0. A database cache that is swapped out turns every cache hit into an SSD read. Use a small 8 GiB swap for idle pages of other programs, and keep the database cache in locked memory or huge pages so it is never swapped.
> 2. **Wear.** Host writes are $15 \text{ MB/s} \times 86400 = 1.296$ TB per day. RAID 10 writes each byte twice over 4 drives, so each drive gets 0.648 TB per day. Its flash budget is $2.2 \times 3000 = 6600$ TB.
> 3. **Filled to 95%:** $u = 1.9/2.2 = 0.864$, WA 7.33, 4.75 TB of flash writes per day, a life of $6600/4.75 = 1389$ days, 3.8 years, short of 5.
> 4. **Filled to 75%:** $u = 1.5/2.2 = 0.682$, WA 3.14, 2.04 TB per day, about 3241 days or 8.9 years.
>
> Rule: when the array reaches 75%, add a pair; enable [TRIM](/free-space-performance-and-recovery#trim) (discard) so deleted blocks stop counting as live; and check the drives' percentage-used figure monthly. The model is pessimistic, but its direction is right: a fuller drive wears faster, because garbage collection works in the free space.

### Decision 6: backups {#d-backups}

**Problem 50.** What should be copied each night, where to, and how much disk and which RAID level does the backup box need? Its 8 TB hard disks rebuild at 110 MB/s, about 20 hours.

> [!SOLUTION] Show solution
>
> 1. **RAID as backup** fails first: a `DELETE` without a `WHERE` clause at 10 a.m. removes every row, and the mirror applies it to both drives at once. RAID holds no history.
> 2. **A full copy every night** takes $3 \text{ TB} / 125 \text{ MB/s} = 24000$ s = 6.67 h, more than the 6-hour window, and 30 full copies would need 90 TB, 12 disks for space alone.
> 3. **Design:** a full copy on Sunday (6.67 h fits in 12), and on other nights only what changed, 2% or 60 GB, which takes 480 s = 8 minutes. Thirty days need about 5 fulls and 30 increments: $15 + 1.8 = 16.8$ TB.
> 4. **The box:** five 8 TB disks in RAID 6 give 24 TB for 80,000 rupees. RAID 5 on four disks would also give 24 TB for 64,000, but a 20-hour rebuild leaves a long window in which one more failure destroys every backup; RAID 6 survives it.
> 5. Keep one copy off site as well (backup strategies are treated in [Free-Space Management, Performance, Recovery and Backup](/free-space-performance-and-recovery#backup)): 3 copies, on 2 kinds of media, 1 elsewhere. Test a restore every month; a full copy plus 6 increments, 3.36 TB, takes about 7.5 hours.
>
> The whole design costs 70,000 rupees for the SSD array and 80,000 for the backup box, exactly the budget of 150,000. RAID protects against a dead drive. A delete, a bug or ransomware reaches every drive of the array at once, so only a separate copy protects against them, and only a successful restore shows that the copy works.

<Quiz id="q8" />

## Where this design stops {#limits}

The models here are simple: MTTDL assumes independent exponential failures, the WA formula random victims, and Little's law a stable system. The next chapter, [The File Concept, File Types and Access Methods](/files-and-access-methods), moves up to the files that applications see.
