---
title: "Topological Sort 1: Can All Courses Be Finished and A Valid Course Order"
slug: "topological-sort-problems-1"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two problems on tasks with prerequisites: decide whether every task can be finished, and produce one valid order. Both use the topological order of a directed graph, once with Kahn's queue and once with the reverse finish order of a depth-first search."
tags: [data-structures, algorithms, interview-problems, topological-sort, c]
series: "Data Structures and Algorithms"
series_order: 126
teaches: [lc207-course-schedule, lc210-course-schedule-ii]
mentions: [course-schedule-application]
prerequisites: [topological-sort-and-scc]
merged_from: []
---

A rule such as "task a needs task b first" is an arrow from b to a in a directed graph. The [topological sort chapter](/topological-sort-and-scc#dag) showed that the tasks can be written in an order where every arrow points forward exactly when the graph has no directed cycle. It gave two ways to find such an order: [Kahn's algorithm](/topological-sort-and-scc#kahn), which repeatedly removes a vertex with in-degree 0, and the [depth-first search](/topological-sort-and-scc#dfs-order) that places a vertex after everything it points to. The same chapter also showed how [a course schedule](/topological-sort-and-scc#course-schedule) turns into this graph. Courses with prerequisites and tasks with rules are the same thing, and this chapter says "task" throughout.

The first problem asks whether all the tasks can be finished. The second asks for one order in which they can be done.

## How to recognise this pattern {#recognise}

Four signals point to a topological sort.

1. The statement says that one thing must happen before another: prerequisites, dependencies, "a needs b".
2. The question is whether everything can be done at all, which is the same as asking whether there is a circular dependency.
3. The answer is an order: a build order, a schedule, a sequence of steps.
4. The rules only talk about before and after. They carry no times or costs.

The pattern does not fit when the links have no direction (that is a question about connected groups), when the goal is the smallest total time (that is a shortest path question), or when the task is to choose a subset (that calls for dynamic programming or backtracking).

Both problems below use the same input. The array `pre` holds pairs `{a, b}`, which mean that task `a` needs task `b` done first. The tasks are numbered from 0.

## Can all tasks be finished? {#lc207}

Practise it on LeetCode: 207. Course Schedule.

There are $n$ tasks, numbered from 0 to $n - 1$, and $m$ rules. A rule `{a, b}` says that task `a` can only be done after task `b`. Tasks are done one at a time. The function returns 1 if all $n$ tasks can be done without breaking a rule and 0 otherwise.

Our example has 6 tasks and 6 rules: 2 needs 5, 0 needs 5, 4 needs 2, 4 needs 0, 1 needs 4 and 3 needs 4. Task 5 needs nothing, so it can go first. After it, 0 and 2 become possible, then 4, and then 1 and 3. All 6 tasks can be finished, so the answer is 1.

Now add one more rule, "4 needs 1". Task 1 already needs 4, so each of the two waits for the other and neither can ever start. Tasks 5, 0 and 2 can still be done, but the other three are stuck. The answer is 0.

### Brute force {#lc207-brute}

The direct method tries every order of the tasks and checks the rules for each one. An order is acceptable when, for every rule, the needed task stands at an earlier place than the task that needs it. The brute force program below places a task at each position in turn, with a recursive function that tries every unused task, and it stops at the first order that passes.

With 6 tasks there are $6! = 720$ orders, and each is checked against 6 rules. In general the cost is $\Theta(n! \cdot m)$. For 10 tasks there are 3,628,800 orders to try, and 20 tasks already have more than $2 \times 10^{18}$ orders, so this approach stops being usable almost at once. It does confirm our two answers, 1 and 0, and the random tests use it as the reference for small inputs.

<details><summary>Brute force program</summary>

```c title="can_finish_brute.c"
#include <stdio.h>

#define MAXN 12
#define MAXM 40

static int b_n, b_m, b_pre[MAXM][2];
static int b_place[MAXN], b_used[MAXN];

/* Puts the tasks at places k, k + 1 ... in every possible
   way (n! orders) and checks every rule for each order. */
static int try_orders(int k)
{
    int t, i;
    if (k == b_n) {
        for (i = 0; i < b_m; i++)
            if (b_place[b_pre[i][1]] >= b_place[b_pre[i][0]])
                return 0;
        return 1;
    }
    for (t = 0; t < b_n; t++)
        if (!b_used[t]) {
            b_used[t] = 1;
            b_place[t] = k;
            if (try_orders(k + 1)) {
                b_used[t] = 0;
                return 1;
            }
            b_used[t] = 0;
        }
    return 0;
}

/* Brute force: try all n! orders of the tasks. */
int can_finish_brute(int n, int m, int pre[][2])
{
    int i;
    b_n = n;
    b_m = m;
    for (i = 0; i < m; i++) {
        b_pre[i][0] = pre[i][0];
        b_pre[i][1] = pre[i][1];
    }
    for (i = 0; i < n; i++)
        b_used[i] = 0;
    return try_orders(0);
}

int main(void)
{
    int pre[MAXM][2] = {
        {2, 5}, {0, 5}, {4, 2}, {4, 0}, {1, 4}, {3, 4}
    };
    printf("first rules: %d\n", can_finish_brute(6, 6, pre));
    pre[6][0] = 4;
    pre[6][1] = 1;
    printf("with one more rule: %d\n", can_finish_brute(6, 7, pre));
    return 0;
}
```

```text output-of="can_finish_brute.c"
first rules: 1
with one more rule: 0
```

</details>

<Quiz id="q3" />

### The key observation {#lc207-idea}

A task that waits for nothing can be done right now, and doing it cannot hurt any other task, because it only removes a requirement from the tasks that needed it. So the plan is to keep, for every task, the number of its needs that are not done yet, called its wait. A queue holds the tasks whose wait is 0. Take the task at the front, do it, and lower the wait of every task that needed it by one. Any task whose wait reaches 0 joins the queue.

There are two ways the process can end. If all $n$ tasks were done, the order in which they left the queue is a valid order, so the answer is yes. If the queue becomes empty while some tasks are left, then every remaining task still needs another remaining task. Following those needs from one remaining task to the next must eventually return to a task already visited, so the rules go around in a circle and the answer is no. This is Kahn's algorithm, and counting the finished tasks is all that is needed to decide between the two outcomes.

### The solution in C {#lc207-code}

The function stores the arrows without pointers, in three arrays. Arrow number `k` goes from the needed task to the task that needs it. The code is shown in two parts, first the setup and then the queue loop.

```c id="lc207-core"
/* pre[k] = {a, b} means: task b must be done before
   task a. Returns 1 if some order does all n tasks
   without breaking a rule, 0 if the rules go in a
   circle. (Kahn: keep doing a task that waits for
   nothing.) */
int can_finish(int n, int m, int pre[][2])
{
    int head[MAXN], next[MAXM], to[MAXM];
    int wait[MAXN], queue[MAXN];
    int qh = 0, qt = 0, done = 0, i, k, u;
    for (i = 0; i < n; i++) {
        head[i] = -1;
        wait[i] = 0;
    }
    for (k = 0; k < m; k++) {
        u = pre[k][1];
        to[k] = pre[k][0];
        next[k] = head[u];
        head[u] = k;
        wait[pre[k][0]]++;
    }
```

The first loop sets every `head` to -1, which marks an empty list of arrows, and every wait to 0. In the second loop, rule `k` gives the needed task `u = pre[k][1]`. The arrow is stored in `to[k]` as the task that needs it, `next[k]` links it to the previous first arrow of `u`, and `head[u]` now points to it. The wait of the task that needs `u` goes up by one. After the loop, `wait[t]` is the number of arrows that enter `t`, which is the number of its needs.

The queue loop comes next. It first queues all tasks with wait 0.

```c id="lc207-core2"
    for (i = 0; i < n; i++)
        if (wait[i] == 0)
            queue[qt++] = i;
    while (qh < qt) {
        u = queue[qh++];
        done++;
        for (k = head[u]; k != -1; k = next[k])
            if (--wait[to[k]] == 0)
                queue[qt++] = to[k];
    }
    return done == n;
}
```

The `while` loop takes the task at the front, counts it in `done`, and walks its list of arrows. The test `--wait[to[k]] == 0` lowers the wait of the dependant and queues it exactly when the last need is met. The function returns whether `done` equals `n`. The array `queue` has room for all $n$ tasks, because each task is queued at most once.

<details><summary>Full program</summary>

```c title="can_finish.c"
#include <stdio.h>

#define MAXN 12   /* tasks 0..n-1 */
#define MAXM 40   /* pairs */

/* pre[k] = {a, b} means: task b must be done before
   task a. Returns 1 if some order does all n tasks
   without breaking a rule, 0 if the rules go in a
   circle. (Kahn: keep doing a task that waits for
   nothing.) */
int can_finish(int n, int m, int pre[][2])
{
    int head[MAXN], next[MAXM], to[MAXM];
    int wait[MAXN], queue[MAXN];
    int qh = 0, qt = 0, done = 0, i, k, u;
    for (i = 0; i < n; i++) {
        head[i] = -1;
        wait[i] = 0;
    }
    for (k = 0; k < m; k++) {
        u = pre[k][1];
        to[k] = pre[k][0];
        next[k] = head[u];
        head[u] = k;
        wait[pre[k][0]]++;
    }
    for (i = 0; i < n; i++)
        if (wait[i] == 0)
            queue[qt++] = i;
    while (qh < qt) {
        u = queue[qh++];
        done++;
        for (k = head[u]; k != -1; k = next[k])
            if (--wait[to[k]] == 0)
                queue[qt++] = to[k];
    }
    return done == n;
}

int main(void)
{
    int pre[MAXM][2] = {
        {2, 5}, {0, 5}, {4, 2}, {4, 0}, {1, 4}, {3, 4}
    };
    printf("first rules: %d\n", can_finish(6, 6, pre));
    pre[6][0] = 4;
    pre[6][1] = 1;
    printf("with one more rule: %d\n", can_finish(6, 7, pre));
    return 0;
}
```

</details>

```text id="lc207-out" output-of="can_finish.c"
first rules: 1
with one more rule: 0
```

<SeeLink src="verify/see/can_finish.c" output="lc207-out" label="Step through this in See" />

### Trace on our example {#lc207-trace}

The trace starts from the waits after reading the six rules: task 4 needs both 2 and 0, so its wait is 2, and tasks 0, 1, 2 and 3 each have wait 1. Task 5 has wait 0 and is the only one in the queue.

1. Do task 5. Tasks 0 and 2 were waiting for it. Their waits drop to 0 and both join the queue, 0 first because a new arrow is put at the front of its list.
2. Do task 0. Task 4 was waiting for it, so its wait goes from 2 to 1. It is not free yet.
3. Do task 2. The wait of task 4 goes from 1 to 0 and task 4 joins the queue.
4. Do task 4. Tasks 3 and 1 both waited only for it, so both join the queue.
5. Do task 3 and then task 1. Nothing waits for them. The counter `done` reaches 6, which equals $n$, so the answer is 1.

The tasks were done in the order 5, 0, 2, 4, 3, 1. Every rule holds in it: 5 comes before 0 and 2, 4 comes after 2 and 0, and 3 and 1 come after 4.

With the extra rule "4 needs 1" the wait of task 4 starts at 3. Doing 5, 0 and 2 lowers it only to 1, because the third need is task 1, and task 1 is waiting for task 4. The queue is empty with `done` equal to 3, which is less than 6, so the answer is 0.

<details><summary>Trace of the run</summary>

```text id="lc207-trace" output-of="can_finish_trace.c"
rules: 2 needs 5, 0 needs 5, 4 needs 2, 4 needs 0, 1 needs 4, 3 needs 4
after reading the rules: wait [1 1 1 1 2 0]
tasks that wait for nothing: queue [5]
do task 5, done = 1
  task 0 was waiting for it: wait 1 -> 0, free now, queue it
  task 2 was waiting for it: wait 1 -> 0, free now, queue it
  wait [0 1 0 1 2 0], queue [0 2]
do task 0, done = 2
  task 4 was waiting for it: wait 2 -> 1
  wait [0 1 0 1 1 0], queue [2]
do task 2, done = 3
  task 4 was waiting for it: wait 1 -> 0, free now, queue it
  wait [0 1 0 1 0 0], queue [4]
do task 4, done = 4
  task 3 was waiting for it: wait 1 -> 0, free now, queue it
  task 1 was waiting for it: wait 1 -> 0, free now, queue it
  wait [0 0 0 0 0 0], queue [3 1]
do task 3, done = 5
  wait [0 0 0 0 0 0], queue [1]
do task 1, done = 6
  wait [0 0 0 0 0 0], queue []
done = 6 of 6 tasks, answer 1
--- one more rule: 4 needs 1
after reading the rules: wait [1 1 1 1 3 0]
tasks that wait for nothing: queue [5]
do task 5, done = 1
  task 0 was waiting for it: wait 1 -> 0, free now, queue it
  task 2 was waiting for it: wait 1 -> 0, free now, queue it
  wait [0 1 0 1 3 0], queue [0 2]
do task 0, done = 2
  task 4 was waiting for it: wait 3 -> 2
  wait [0 1 0 1 2 0], queue [2]
do task 2, done = 3
  task 4 was waiting for it: wait 2 -> 1
  wait [0 1 0 1 1 0], queue []
done = 3 of 6 tasks, answer 0
```

</details>

<Quiz id="q1" />

### Cost and edge cases {#lc207-cost}

**Time.** Reading the rules takes $m$ steps, and finding the tasks with wait 0 takes $n$ steps. In the loop every task leaves the queue at most once, because a task is queued only when its wait reaches 0, and that happens once. Each arrow is looked at once, when its source task is done. The total is $\Theta(n + m)$. For our example that is about $6 + 6 = 12$ steps of work, compared with 4,320 rule checks in the worst case for the brute force ($720 \times 6$).

**Space.** The arrays `head`, `wait` and `queue` have $n$ entries and `next` and `to` have $m$, so the space is $\Theta(n + m)$. The queue needs only $n$ places because no task enters it twice.

**Edge cases.**

- No tasks: `done` is 0 and $n$ is 0, so the answer is 1. There is nothing to do and nothing can go wrong.
- A task that needs itself, such as the rule "0 needs 0": its wait can never reach 0, so the answer is 0.
- Two tasks that need each other: neither starts, and the answer is 0.
- The same rule given three times: the wait of the task is counted three times, and the three arrows are each followed once, so the wait comes back down to 0. The answer is 1. Counting arrows and not distinct needs is what makes duplicates harmless.
- A circle of three tasks, such as 1 needs 0, 2 needs 1 and 0 needs 2: every wait is 1 and the queue starts empty, so the answer is 0.

The program fixes the sizes at 12 tasks and 40 rules to keep the arrays simple. A real submission would size the arrays from $n$ and $m$.

> [!NOTE] Interview corner
> **What to say aloud.** "A rule a needs b is an arrow from b to a. All tasks can be finished exactly when the graph has no directed cycle. I keep the number of unfinished needs for each task and a queue of tasks with none. I do the front task, lower the counts of its dependants, and queue those that reach 0. If I process all $n$ tasks the answer is yes. The time and space are both $O(n + m)$."
>
> **Usual follow-ups.** Which tasks are stuck? Those whose wait is still above 0 at the end. What if the smallest-numbered free task must always go first? Replace the queue by a min-heap, which adds a logarithmic factor. How many rounds are needed if all free tasks can run at the same time? Process the queue one level at a time and count the levels.
>
> **Classic mistakes.** Drawing the arrow from a to b instead of from b to a. Treating the rules as undirected links. Returning 1 without comparing `done` with $n$.

<Quiz id="q2" />

## An order for the tasks {#lc210}

Practise it on LeetCode: 210. Course Schedule II.

The tasks and rules are the same as before, but now the function must produce one order in which all $n$ tasks can be done, each after the tasks it needs, or report that no order exists. Any correct order is accepted.

On our example, with 6 tasks and the rules 2 needs 5, 0 needs 5, 4 needs 2, 4 needs 0, 1 needs 4 and 3 needs 4, there are several correct orders. The queue method of the previous problem found 5, 0, 2, 4, 3, 1, the depth-first program below finds 5, 2, 0, 4, 1, 3, and the brute force finds 5, 0, 2, 4, 1, 3. All three satisfy every rule. With the extra rule "4 needs 1" there is no order, and the function returns 0.

### Brute force {#lc210-brute}

The brute force again tries all $n!$ orders, in increasing order of task number, and keeps the first one that satisfies every rule. It costs $\Theta(n! \cdot m)$, and the random tests use it only for up to 7 tasks, where there are at most 5,040 orders. Because it tries small task numbers first, it prints 5, 0, 2, 4, 1, 3 for our example, which is the first valid order in dictionary order.

<details><summary>Brute force program</summary>

```c title="find_order_brute.c"
#include <stdio.h>

#define MAXN 12
#define MAXM 40

static int b_n, b_m, b_pre[MAXM][2];
static int b_place[MAXN], b_used[MAXN], b_ord[MAXN];

/* Puts the tasks at places k, k + 1 ... in every possible
   way, smallest task number first (n! orders), and
   checks every rule for each order. */
static int try_orders(int k)
{
    int t, i;
    if (k == b_n) {
        for (i = 0; i < b_m; i++)
            if (b_place[b_pre[i][1]] >= b_place[b_pre[i][0]])
                return 0;
        return 1;
    }
    for (t = 0; t < b_n; t++)
        if (!b_used[t]) {
            b_used[t] = 1;
            b_place[t] = k;
            b_ord[k] = t;
            if (try_orders(k + 1)) {
                b_used[t] = 0;
                return 1;
            }
            b_used[t] = 0;
        }
    return 0;
}

/* Brute force: try all n! orders of the tasks; stores the
   first one that keeps every rule. */
int find_order_brute(int n, int m, int pre[][2], int order[])
{
    int i;
    b_n = n;
    b_m = m;
    for (i = 0; i < m; i++) {
        b_pre[i][0] = pre[i][0];
        b_pre[i][1] = pre[i][1];
    }
    for (i = 0; i < n; i++)
        b_used[i] = 0;
    if (!try_orders(0))
        return 0;
    for (i = 0; i < n; i++)
        order[i] = b_ord[i];
    return 1;
}

int main(void)
{
    int pre[MAXM][2] = {
        {2, 5}, {0, 5}, {4, 2}, {4, 0}, {1, 4}, {3, 4}
    };
    int order[MAXN], i;
    if (find_order_brute(6, 6, pre, order)) {
        for (i = 0; i < 6; i++)
            printf("%d ", order[i]);
        printf("\n");
    } else
        printf("no order\n");
    pre[6][0] = 4;
    pre[6][1] = 1;
    if (find_order_brute(6, 7, pre, order)) {
        for (i = 0; i < 6; i++)
            printf("%d ", order[i]);
        printf("\n");
    } else
        printf("no order\n");
    return 0;
}
```

```text output-of="find_order_brute.c"
5 0 2 4 1 3 
no order
```

</details>

### The key observation {#lc210-idea}

Kahn's queue from the previous problem already produces an order, so one answer is to record the tasks as they leave the queue. The depth-first search gives a second answer that is worth knowing, and interviewers often ask for it.

Walk along the arrows from a task. When the walk of a task finishes, every task that depends on it has already finished. If each finished task is put into the answer from the back, a task always lands to the left of everything that depends on it. The reverse of the finishing order is therefore a topological order.

The search needs three states for each task: 0 for a task not yet visited, 1 for a task on the current path, and 2 for a finished task. An arrow that leads to a task in state 1 closes a circle, so there is no order. An arrow that leads to a task in state 2 is harmless: the task is already placed, as in a diamond where two paths meet. Two states would not be enough, because they cannot tell a finished task from one on the current path.

<Quiz id="q4" />

### The solution in C {#lc210-code}

The function `find_order` builds the same three arrays as before and then starts a search from every task that is still new. The helper `dfs`, which is part of the full program, does the real work. It sets the state of `u` to 1 and walks its arrows. For each arrow it returns 0 at once if the target is in state 1, and it recurses if the target is in state 0. When all arrows are done it sets the state to 2 and writes `u` into `ord` from the back, using the counter `pos`, which starts at `n`.

```c id="lc210-core"
/* pre[k] = {a, b} means: task b must be done before
   task a. If the rules can be kept, stores an order
   of all n tasks in order[] and returns 1, else
   returns 0. */
int find_order(int n, int m, int pre[][2],
               int order[])
{
    int i, k;
    for (i = 0; i < n; i++) {
        head[i] = -1;
        state[i] = 0;
    }
    for (k = 0; k < m; k++) {
        to[k] = pre[k][0];
        next[k] = head[pre[k][1]];
        head[pre[k][1]] = k;
    }
    pos = n;
    for (i = 0; i < n; i++)
        if (state[i] == 0 && !dfs(i))
            return 0;
    for (i = 0; i < n; i++)
        order[i] = ord[i];
    return 1;
}
```

<details><summary>Full program</summary>

```c title="find_order.c"
#include <stdio.h>

#define MAXN 12   /* tasks 0..n-1 */
#define MAXM 40   /* pairs */

static int head[MAXN], next[MAXM], to[MAXM];
static int state[MAXN];   /* 0 new, 1 on the path now, 2 finished */
static int ord[MAXN], pos;

/* Visits everything that depends on u, then puts u
   into ord from the back. Returns 0 if it finds a
   task that is on the path now (a circle). */
static int dfs(int u)
{
    int k;
    state[u] = 1;
    for (k = head[u]; k != -1; k = next[k]) {
        if (state[to[k]] == 1)
            return 0;
        if (state[to[k]] == 0 && !dfs(to[k]))
            return 0;
    }
    state[u] = 2;
    ord[--pos] = u;
    return 1;
}

/* pre[k] = {a, b} means: task b must be done before
   task a. If the rules can be kept, stores an order
   of all n tasks in order[] and returns 1, else
   returns 0. */
int find_order(int n, int m, int pre[][2],
               int order[])
{
    int i, k;
    for (i = 0; i < n; i++) {
        head[i] = -1;
        state[i] = 0;
    }
    for (k = 0; k < m; k++) {
        to[k] = pre[k][0];
        next[k] = head[pre[k][1]];
        head[pre[k][1]] = k;
    }
    pos = n;
    for (i = 0; i < n; i++)
        if (state[i] == 0 && !dfs(i))
            return 0;
    for (i = 0; i < n; i++)
        order[i] = ord[i];
    return 1;
}

int main(void)
{
    int pre[MAXM][2] = {
        {2, 5}, {0, 5}, {4, 2}, {4, 0}, {1, 4}, {3, 4}
    };
    int order[MAXN], i;
    if (find_order(6, 6, pre, order)) {
        for (i = 0; i < 6; i++)
            printf("%d ", order[i]);
        printf("\n");
    } else
        printf("no order\n");
    pre[6][0] = 4;
    pre[6][1] = 1;
    if (find_order(6, 7, pre, order)) {
        for (i = 0; i < 6; i++)
            printf("%d ", order[i]);
        printf("\n");
    } else
        printf("no order\n");
    return 0;
}
```

</details>

```text id="lc210-out" output-of="find_order.c"
5 2 0 4 1 3 
no order
```

<SeeLink src="verify/see/find_order.c" output="lc210-out" label="Step through this in See" />

### Trace on our example {#lc210-trace}

The outer loop starts at task 0, not at task 5, and the finish order still sorts everything out. The positions are filled from the right, so the counter `pos` starts at 6 and goes down.

1. Start at 0 and follow the arrow 0 to 4, then 4 to 3. Task 3 has no arrows, so it finishes first and takes the last place, position 5.
2. Back in 4, the arrow to 1 leads to a new task. Task 1 finishes and takes position 4. Now 4 has no more arrows, finishes and takes position 3. Task 0 finishes at position 2.
3. The outer loop skips 1, because it is finished, and starts a search at 2. Its arrow to 4 leads to a finished task and is skipped. Task 2 finishes at position 1.
4. Tasks 3 and 4 are skipped. The search from 5 finds that both its arrows lead to finished tasks, and 5 finishes at position 0.

The array `ord` is 5, 2, 0, 4, 1, 3, and every rule holds in it.

With the extra rule, the search goes from 0 to 4 to 3 (finished) and then to 1. From 1 the new arrow leads back to task 4, which is in state 1 because it is still on the current path. That closes a circle, so the function returns 0 and reports that no order exists.

<details><summary>Trace of the run</summary>

```text id="lc210-trace" output-of="find_order_trace.c"
rules: 2 needs 5, 0 needs 5, 4 needs 2, 4 needs 0, 1 needs 4, 3 needs 4
outer loop i = 0, state[0] = 0, start a search
enter 0, state[0] = 1 (on the path)
  edge 0 -> 4, state[4] = 0: new, go
  enter 4, state[4] = 1 (on the path)
    edge 4 -> 3, state[3] = 0: new, go
    enter 3, state[3] = 1 (on the path)
    finish 3, state[3] = 2, pos = 5, ord [. . . . . 3]
    edge 4 -> 1, state[1] = 0: new, go
    enter 1, state[1] = 1 (on the path)
    finish 1, state[1] = 2, pos = 4, ord [. . . . 1 3]
  finish 4, state[4] = 2, pos = 3, ord [. . . 4 1 3]
finish 0, state[0] = 2, pos = 2, ord [. . 0 4 1 3]
outer loop i = 1, state[1] = 2, skip
outer loop i = 2, state[2] = 0, start a search
enter 2, state[2] = 1 (on the path)
  edge 2 -> 4, state[4] = 2: finished already, skip
finish 2, state[2] = 2, pos = 1, ord [. 2 0 4 1 3]
outer loop i = 3, state[3] = 2, skip
outer loop i = 4, state[4] = 2, skip
outer loop i = 5, state[5] = 0, start a search
enter 5, state[5] = 1 (on the path)
  edge 5 -> 0, state[0] = 2: finished already, skip
  edge 5 -> 2, state[2] = 2: finished already, skip
finish 5, state[5] = 2, pos = 0, ord [5 2 0 4 1 3]
answer: order ord [5 2 0 4 1 3]
--- one more rule: 4 needs 1
outer loop i = 0, state[0] = 0, start a search
enter 0, state[0] = 1 (on the path)
  edge 0 -> 4, state[4] = 0: new, go
  enter 4, state[4] = 1 (on the path)
    edge 4 -> 3, state[3] = 0: new, go
    enter 3, state[3] = 1 (on the path)
    finish 3, state[3] = 2, pos = 5, ord [. . . . . 3]
    edge 4 -> 1, state[1] = 0: new, go
    enter 1, state[1] = 1 (on the path)
      edge 1 -> 4, state[4] = 1: on the path now, a circle
answer: no order
```

</details>

### Cost and edge cases {#lc210-cost}

**Time.** Each task is entered once and each arrow is followed once, so the time is $\Theta(n + m)$. The space is also $\Theta(n + m)$ for the arrays, and the recursion can go as deep as $n$ calls. A chain of 100,000 tasks could overflow the call stack, and in that case Kahn's queue or a search with an explicit stack is the safer choice. The brute force costs $\Theta(n! \cdot m)$.

**Edge cases.**

- No tasks: the answer is the empty order.
- One task and no rules: the order is 0.
- A chain written backwards, with the rules 0 needs 1, 1 needs 2 and 2 needs 3 on 4 tasks: the only valid order is 3, 2, 1, 0, and the search finds it.
- Two separate pairs on 4 tasks, with 1 needs 0 and 3 needs 2: the search returns 2, 3, 0, 1 and the brute force returns 0, 1, 2, 3. Both are correct, so a test should check the rules directly instead of comparing with one fixed answer.
- A search that starts at task 0 only would miss tasks that are not reachable from it. The outer loop over all tasks takes care of this.

> [!NOTE] Interview corner
> **What to say aloud.** "I run a depth-first search along the arrows from every unvisited task. A task is written into the answer, from the back, when it finishes, so the reverse finish order is a topological order. I use three states, and an arrow to a task on the current path means a cycle, so I return no order. Alternatively I use Kahn's queue. Both take $O(n + m)$."
>
> **Usual follow-ups.** Is the depth-first order the same as the Kahn order? No, both are correct and they can differ. How do you get the smallest order? Kahn with a min-heap. What should the function return when there is a cycle? An empty array in some statements, 0 in ours, so ask.
>
> **Classic mistakes.** Writing a task into the answer when it is entered and not when it finishes. Using two states and so reporting a cycle at every diamond. Starting the search only at task 0.

<Quiz id="q5" />

## Two ways to order the same rules {#two-ways}

Both problems read the rules as arrows from the needed task to the task that needs it. When no directed cycle exists, an order exists, and two algorithms find it in $\Theta(n + m)$ time: Kahn's queue and the reverse finish order of a depth-first search. Kahn's method also answers the yes or no question directly, since the count of finished tasks differs from $n$ exactly when the rules form a circle.

As an exercise, add the rule "5 needs 3" to our example of 6 tasks and predict the answer before running anything. Task 3 needs 4, task 4 needs 2, and task 2 needs 5, so task 5 would wait for a chain that ends at task 5 itself. The rules form a circle, and the answer is 0.
