---
title: "Shortest Steps by BFS, Round 2, 4: Knight Moves to a Square and Combination Lock Turns"
slug: "shortest-steps-by-bfs-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two breadth-first searches on graphs that nobody draws: the fewest moves of a knight on an endless chessboard, where the vertices are squares, and the fewest turns of a four-wheel combination lock with forbidden codes, where the vertices are the 10000 codes. Both run in time proportional to the number of states they can reach."
tags: [data-structures, algorithms, interview-problems, shortest-steps-by-bfs, c]
series: "Data Structures and Algorithms"
series_order: 294
teaches: [lc1197-minimum-knight-moves, lc752-open-the-lock]
mentions: [bfs, bfs-unweighted-shortest-paths, dfs-recursive, dfs-iterative]
prerequisites: [graph-traversal, shortest-steps-by-bfs-problems-3]
merged_from: []
---

Breadth-first search takes vertices out of a queue in rings: first the start, then everything one step away, then everything two steps away, and so on. When every step costs the same, the ring in which a vertex is taken out is its fewest-steps distance. The [breadth-first search section](/graph-traversal#bfs) of the graph traversal chapter explains [why this gives shortest paths](/graph-traversal#bfs-shortest), and the same chapter shows how a [grid becomes a graph](/graph-traversal#grids) and how [many sources](/graph-traversal#multi-source) can start in the queue together. The first three chapters of this pattern ([the first](/shortest-steps-by-bfs-problems-1), [the second](/shortest-steps-by-bfs-problems-2) and [the third](/shortest-steps-by-bfs-problems-3)) used these ideas on rotting fruit, distances to the nearest zero or gate, paths with diagonal moves, the nearest exit of a maze and a board game with jumps.

The problems of this chapter start a second round. Nobody hands us a grid or a graph now. In the first problem a knight walks on a chessboard that has no edge, and in the second a four-wheel combination lock moves between 10000 codes. In both we have to say what a vertex is, what the edges are and how to mark a vertex as reached. After that the same queue gives the answer.

## How to recognise the fewest-steps pattern {#recognise}

Four signals point to a breadth-first search for the fewest steps.

1. The question asks for the fewest moves, turns or steps, and every step costs the same. We count steps and do not add up weights.
2. A state describes the situation completely (a square, a code, a word, a bus stop), and one move changes the state into a neighbouring state.
3. The states can be numbered or indexed, so that an array can store a distance for each of them. A board with known bounds, 10000 codes or a list of words all qualify.
4. Forbidden states act as walls. Blocked squares and dead codes are marked before the search starts, and the search never enters them.

Other questions need other tools. When steps have different costs, a plain queue stops giving the shortest path. When the question asks for the longest route, or for the number of routes, a different technique is needed. When it asks only whether a route exists, any traversal answers it and the distances are not needed.

In this chapter the knight problem treats a square as the state and the 8 knight moves as the edges. The lock problem treats a 4-digit code as the state and the 8 one-notch turns as the edges.

## Fewest knight moves to a square {#lc1197}

Practise it on LeetCode: 1197. Minimum Knight Moves.

A knight stands on square $(0,0)$ of a chessboard that extends without end in every direction. A move changes one coordinate by 2 and the other by 1, in either direction, so every square has 8 possible moves. Given a target square $(x,y)$ with $|x|$ and $|y|$ at most 300, report the fewest moves from $(0,0)$ to the target.

Our first target is $(4,-3)$. Three moves reach it: $(0,0) \to (1,-2) \to (2,-4) \to (4,-3)$. No single move lands there, and the trace below shows that no route of 2 moves exists either. A second target is $(1,1)$, which touches the start diagonally. It needs 2 moves, for example $(0,0) \to (2,-1) \to (1,1)$. The knight has to leave the quadrant of the target, going below the row $y = 0$, to get to a square that looks close.

### Brute force {#lc1197-brute}

The most direct idea tries every sequence of moves. With 8 moves available at each step, $k$ moves give $8^k$ sequences, and $8^{10}$ is already more than a billion. A route of 200 moves, which the farthest targets need, is far out of reach.

A more honest baseline is a breadth-first search over a big board. Let $m$ be the larger of $|x|$ and $|y|$. Search every square from $-(m+8)$ to $m+8$ in both directions, ring by ring, until the queue is empty, and then read the distance of the target. The board has $(2m+17)^2$ squares, which is 380689 squares for $m = 300$. Every one of them is visited, and the search keeps going after the target has its distance. It gives correct answers, and the next sections show how a smaller region and an early stop cut the work to about a quarter.

<details><summary>Brute force program</summary>

```c title="knight_moves_brute.c"
#include <stdio.h>
#include <stdlib.h>

#define LIM 300          /* |x|, |y| at most LIM */
#define MARGIN 8         /* room on every side */
#define BSIDE (2 * (LIM + MARGIN) + 1)

static const int bdx[8] = {1, 2, 2, 1, -1, -2, -2, -1};
static const int bdy[8] = {2, 1, -1, -2, -2, -1, 1, 2};

static int bdist[BSIDE][BSIDE];
static int bqx[BSIDE * BSIDE], bqy[BSIDE * BSIDE];

/* Brute force: no mirroring and no small region. Search the
   whole square board from -(m + 8) to m + 8 in both
   directions, m = max(|x|, |y|), ring by ring, and read the
   target's distance when the queue is empty. (2m + 17)^2
   squares are visited, 4 times more than the region the
   solution uses, and the search never stops early. */
int knight_moves_brute(int x, int y)
{
    int m = abs(x) > abs(y) ? abs(x) : abs(y), b = m + MARGIN;
    int head = 0, tail = 0, i, j, d, cx, cy, nx, ny;
    for (i = 0; i <= 2 * b; i++)
        for (j = 0; j <= 2 * b; j++)
            bdist[i][j] = -1;
    bdist[b][b] = 0;
    bqx[tail] = 0;
    bqy[tail++] = 0;
    while (head < tail) {
        cx = bqx[head];
        cy = bqy[head++];
        for (d = 0; d < 8; d++) {
            nx = cx + bdx[d];
            ny = cy + bdy[d];
            if (nx >= -b && nx <= b && ny >= -b && ny <= b
                && bdist[nx + b][ny + b] < 0) {
                bdist[nx + b][ny + b] = bdist[cx + b][cy + b] + 1;
                bqx[tail] = nx;
                bqy[tail++] = ny;
            }
        }
    }
    return bdist[x + b][y + b];
}

int main(void)
{
    printf("to (4, -3): %d moves\n", knight_moves_brute(4, -3));
    printf("to (1, 1): %d moves\n", knight_moves_brute(1, 1));
    return 0;
}
```

```text output-of="knight_moves_brute.c"
to (4, -3): 3 moves
to (1, 1): 2 moves
```

</details>

### The key observation {#lc1197-idea}

Every move costs 1, so the ring number of a square in a breadth-first search from $(0,0)$ is the number of knight moves to it. Two observations make the search finite and small.

First, the board is symmetric. The set of 8 moves does not change when $x$ is replaced by $-x$ or $y$ by $-y$, so the target $(4,-3)$ has the same distance as $(4,3)$. We replace $x$ and $y$ by their absolute values and search only for targets with $x \ge 0$ and $y \ge 0$.

Second, a shortest route stays close to the rectangle between the start and the target. We search only the squares $(a,b)$ with $-2 \le a \le x+2$ and $-2 \le b \le y+2$, which is room of 2 squares on every side. Two squares of room are needed: the target $(1,0)$ is reached in 3 moves by $(0,0) \to (1,2) \to (3,1) \to (1,0)$, and this route goes 2 columns beyond the target. One square of room would give a wrong answer for this target. We do not prove that 2 is always enough. Comparing the small region with the big board search for every target up to 20 away in each direction gives the same answers, and so do random targets up to 300 away. The search can also stop the moment the target receives its distance, because ring order guarantees that this distance is final.

### The solution in C {#lc1197-code}

The distance table `dist` holds -1 for a square the search has not reached and the number of moves otherwise, so it doubles as the visited mark. Array indices cannot be negative, so the square $(a,b)$ is stored at `dist[a + OFF][b + OFF]` with `OFF` equal to 2. The square $(-2,-2)$ is then `dist[0][0]`. The queue is a pair of arrays holding the two coordinates of every waiting square, and `dx` and `dy` list the 8 moves. The first block takes the absolute values, answers the case of the start square at once and prepares the table and the queue. The tables themselves, with 305 entries in each direction (enough for $|x|,|y| \le 300$), are declared in the full program below.

The early answer 0 for the start square is needed, because the start already has distance 0 and the loop could never give it a distance again.

```c id="lc1197-core"
/* Fewest knight moves from (0, 0) to (x, y) on an
   endless board. The board is symmetric, so the
   target is mirrored into x >= 0, y >= 0, and the
   search stays inside -2 .. x + 2 by -2 .. y + 2:
   a shortest route never needs more room. dist is
   indexed with OFF added: square (-2, -2) is
   dist[0][0]. */
int knight_moves(int x, int y)
{
    int head = 0, tail = 0, i, j, d, cx, cy, nx, ny;
    x = abs(x);
    y = abs(y);
    if (x == 0 && y == 0)
        return 0;
    for (i = 0; i <= x + 2 * OFF; i++)
        for (j = 0; j <= y + 2 * OFF; j++)
            dist[i][j] = -1;
    dist[OFF][OFF] = 0;
    qx[tail] = 0;
    qy[tail++] = 0;
```
The loop takes a square from the front of the queue and tries the 8 moves. A move is used only when the new square lies inside the region and has no distance yet. Its distance is set at the moment it is queued, which keeps every square in the queue at most once. The check for the target follows directly, so the answer is returned as soon as the target gets its distance. The final `return -1` is only a safeguard, because the region always contains a route.

```c id="lc1197-loop"
    while (head < tail) {
        cx = qx[head];
        cy = qy[head++];
        for (d = 0; d < 8; d++) {
            nx = cx + dx[d];
            ny = cy + dy[d];
            if (nx >= -OFF && nx <= x + OFF
                && ny >= -OFF && ny <= y + OFF
                && dist[nx + OFF][ny + OFF] < 0) {
                dist[nx + OFF][ny + OFF] =
                    dist[cx + OFF][cy + OFF] + 1;
                if (nx == x && ny == y)
                    return dist[nx + OFF][ny + OFF];
                qx[tail] = nx;
                qy[tail++] = ny;
            }
        }
    }
    return -1;
}
```

<details><summary>Full program</summary>

```c title="knight_moves.c"
#include <stdio.h>
#include <stdlib.h>

#define LIM 300          /* |x|, |y| at most LIM */
#define OFF 2            /* room below 0 */
#define SIDE (LIM + 2 * OFF + 1)

static const int dx[8] = {1,2,2,1,-1,-2,-2,-1};
static const int dy[8] = {2,1,-1,-2,-2,-1,1,2};

static int dist[SIDE][SIDE];
static int qx[SIDE * SIDE], qy[SIDE * SIDE];

/* Fewest knight moves from (0, 0) to (x, y) on an
   endless board. The board is symmetric, so the
   target is mirrored into x >= 0, y >= 0, and the
   search stays inside -2 .. x + 2 by -2 .. y + 2:
   a shortest route never needs more room. dist is
   indexed with OFF added: square (-2, -2) is
   dist[0][0]. */
int knight_moves(int x, int y)
{
    int head = 0, tail = 0, i, j, d, cx, cy, nx, ny;
    x = abs(x);
    y = abs(y);
    if (x == 0 && y == 0)
        return 0;
    for (i = 0; i <= x + 2 * OFF; i++)
        for (j = 0; j <= y + 2 * OFF; j++)
            dist[i][j] = -1;
    dist[OFF][OFF] = 0;
    qx[tail] = 0;
    qy[tail++] = 0;
    while (head < tail) {
        cx = qx[head];
        cy = qy[head++];
        for (d = 0; d < 8; d++) {
            nx = cx + dx[d];
            ny = cy + dy[d];
            if (nx >= -OFF && nx <= x + OFF
                && ny >= -OFF && ny <= y + OFF
                && dist[nx + OFF][ny + OFF] < 0) {
                dist[nx + OFF][ny + OFF] =
                    dist[cx + OFF][cy + OFF] + 1;
                if (nx == x && ny == y)
                    return dist[nx + OFF][ny + OFF];
                qx[tail] = nx;
                qy[tail++] = ny;
            }
        }
    }
    return -1;
}

int main(void)
{
    printf("to (4, -3): %d moves\n", knight_moves(4, -3));
    printf("to (1, 1): %d moves\n", knight_moves(1, 1));
    return 0;
}
```

</details>

```text id="lc1197-out" output-of="knight_moves.c"
to (4, -3): 3 moves
to (1, 1): 2 moves
```

<SeeLink src="verify/see/knight_moves.c" output="lc1197-out" label="Step through this in See" />

### Trace on our example {#lc1197-trace}

Here is the search for the target $(4,-3)$, using the trace in the box below. The target is mirrored to $(4,3)$, and the region has columns $-2$ to 6 and rows $-2$ to 5, which is $9 \cdot 8 = 72$ squares.

Pop 1 takes the start $(0,0)$ and gives distance 1 to its 8 neighbours, so ring 1 has 8 squares. Pops 2 to 9 take these 8 squares one by one. Each of them gives distance 2 to its new neighbours, and the trace marks the other neighbours as `seen`, when they already have a distance, or `out`, when they lie outside the region. For example, pop 4 takes $(2,-1)$, whose move to $(3,-3)$ goes below the row $-2$ and is marked `out`. After pop 9 the queue holds the 19 squares of ring 2. Pop 10 takes $(2,4)$, the first square of ring 2, which came from $(1,2)$. Its move $(2,-1)$ leads to $(4,3)$, the target. The target receives distance 3 and the function returns 3.

In total 10 squares were taken out of the queue and 30 squares received a distance, so 42 of the 72 squares of the region were never touched. Following the squares back gives the route $(0,0) \to (1,2) \to (2,4) \to (4,3)$. Mirroring the second coordinate returns the route of the problem statement. The picture at the end of the trace shows the distances on the board: the start has 0, the squares of ring 1 have 1, and the square marked `T` is the target with 3.

For the target $(1,1)$ the function returns 2 in the same way, through the square $(2,-1)$ below the row 0, which is why the region extends below zero.

<details><summary>Trace of the run</summary>

```text id="lc1197-trace" output-of="knight_moves_trace.c"
target (4, -3), mirrored to (4, 3); region x in -2 .. 6, y in -2 .. 5: 72 squares
queue [(0,0)] with dist 0
-- ring 0 begins, queue length 1
pop 1: (0,0) dist 0: (1,2)=1 (2,1)=1 (2,-1)=1 (1,-2)=1 (-1,-2)=1 (-2,-1)=1 (-2,1)=1 (-1,2)=1
-- ring 1 begins, queue length 8
pop 2: (1,2) dist 1: (2,4)=2 (3,3)=2 (3,1)=2 (2,0)=2 (0,0) seen (-1,1)=2 (-1,3)=2 (0,4)=2
pop 3: (2,1) dist 1: (3,3) seen (4,2)=2 (4,0)=2 (3,-1)=2 (1,-1)=2 (0,0) seen (0,2)=2 (1,3)=2
pop 4: (2,-1) dist 1: (3,1) seen (4,0) seen (4,-2)=2 (3,-3) out (1,-3) out (0,-2)=2 (0,0) seen (1,1)=2
pop 5: (1,-2) dist 1: (2,0) seen (3,-1) seen (3,-3) out (2,-4) out (0,-4) out (-1,-3) out (-1,-1)=2 (0,0) seen
pop 6: (-1,-2) dist 1: (0,0) seen (1,-1) seen (1,-3) out (0,-4) out (-2,-4) out (-3,-3) out (-3,-1) out (-2,0)=2
pop 7: (-2,-1) dist 1: (-1,1) seen (0,0) seen (0,-2) seen (-1,-3) out (-3,-3) out (-4,-2) out (-4,0) out (-3,1) out
pop 8: (-2,1) dist 1: (-1,3) seen (0,2) seen (0,0) seen (-1,-1) seen (-3,-1) out (-4,0) out (-4,2) out (-3,3) out
pop 9: (-1,2) dist 1: (0,4) seen (1,3) seen (1,1) seen (0,0) seen (-2,0) seen (-3,1) out (-3,3) out (-2,4)=2
-- ring 2 begins, queue length 19
pop 10: (2,4) dist 2: (3,6) out (4,5)=3 (4,3)=3  <- TARGET
target reached while expanding ring 2: answer 3; 10 pops, 30 squares given a distance
dist board, rows y = 5 down to -2, columns x = -2 .. 6 (. = no distance yet, T = target):
y=  5 |  .   .   .   .   .   .   3   .   . 
y=  4 |  2   .   2   .   2   .   .   .   . 
y=  3 |  .   2   .   2   .   2   3T  .   . 
y=  2 |  .   1   2   1   .   .   2   .   . 
y=  1 |  1   2   .   2   1   2   .   .   . 
y=  0 |  2   .   0   .   2   .   2   .   . 
y= -1 |  1   2   .   2   1   2   .   .   . 
y= -2 |  .   1   2   1   .   .   2   .   . 
        -2  -1   0   1   2   3   4   5   6   <- x
answer 3 moves
```

</details>

<Quiz id="q1" />

### Cost and edge cases {#lc1197-cost}

**Time.** After mirroring, the region has $(x+5)(y+5)$ squares, because the columns from $-2$ to $x+2$ number $x+5$ and the rows from $-2$ to $y+2$ number $y+5$. Clearing the table costs that many steps. Every square is queued at most once, because its distance is set when it is queued, and each queued square is taken out once and checks 8 moves. The search does at most $8(x+5)(y+5)$ checks, so the time is $O((x+5)(y+5))$, which is $O(m^2)$ for $m = \max(|x|,|y|)$. For the largest targets, 300 by 300, the region has $305 \cdot 305 = 93025$ squares and the search makes at most 744200 checks. The big board of the brute force holds 380689 squares, about 4 times more, and it never stops early. **Space.** The table and the two queue arrays each hold one entry per square of the region, so the space is also $O(m^2)$.

Edge cases that the tests covered:

- The target $(0,0)$ needs 0 moves, and the early return handles it.
- The targets $(1,0)$ and $(3,0)$ each need 3 moves, which is more than the 2 moves of $(3,3)$, a square farther from the start. A target next to the start can be harder to reach than one beyond it.
- The target $(2,1)$ is one move away, and $(-1,-2)$ is one move away after mirroring.
- The target $(2,2)$ needs 4 moves, and $(1,1)$ needs 2.
- The target $(-300,0)$ needs 150 moves, and $(300,300)$ needs 200. The mirror step makes the negative case the same as $(300,0)$.
- A negative coordinate must never be used as an array index. The program takes `abs` first and adds `OFF` to every coordinate.

> [!NOTE] Interview corner
> **What to say aloud.** "A square is a vertex and the 8 knight moves are the edges. Every move costs 1, so BFS from the start gives the fewest moves. The board is endless, so I use symmetry to reduce the target to $x \ge 0$, $y \ge 0$ and I search only a rectangle around the start and the target with 2 squares of room on every side. A distance array shifted by 2 marks the visited squares, and I stop when the target gets its distance. The time is quadratic in the larger coordinate."
>
> **Usual follow-ups.**
> - Why does the region need 2 squares of room? The target $(1,1)$ needs the square $(2,-1)$ below the row 0, and the target $(1,0)$ needs squares 2 columns beyond it.
> - Is there a formula? Yes, a closed form with a few cases exists. BFS is the version that is easy to get right and to explain, and it can serve as a check on the formula.
> - Could the search start from both ends? A two-sided search meets in the middle and visits fewer squares. It is a refinement for a large board and gives the same answers.
> - Why not DFS? DFS finds some route, with no guarantee that it is the shortest.
>
> **Classic mistakes.** Forgetting the absolute value and indexing an array with a negative number. Searching only the quadrant $x,y \ge 0$ with no room below zero, which gives wrong answers for $(1,1)$ and $(1,0)$. Returning -1 or looping for the target $(0,0)$. Marking a square as visited when it is taken out of the queue, which queues it many times. Searching an endless board without a region, so that the queue never empties.

<Quiz id="q2" />

## Fewest turns to open a combination lock {#lc752}

Practise it on LeetCode: 752. Open the Lock.

A combination lock has 4 wheels, and each wheel shows a digit from 0 to 9. One turn moves one wheel by one notch up or down, and the digits wrap around: after 9 comes 0, and before 0 comes 9. The wheels start at 0000. Some codes are dead: if the wheels ever show a dead code, the lock jams for good, so a route must avoid them. Given the dead codes and a target code, report the fewest turns that open the lock, or -1 if it cannot be opened.

Our lock has the target 0202 and the dead codes 0100, 0001 and 1200. Without dead codes, 0202 needs 4 turns, two on the second wheel and two on the last. Every such route starts with 0100 or 0001, and both are dead, so the lock needs a detour. The answer is 6: $0000 \to 9000 \to 9100 \to 9200 \to 0200 \to 0201 \to 0202$. The first wheel goes down from 0 to 9 and later up from 9 to 0, which costs 2 extra turns. In a second example the 8 codes one turn away from 0000 are all dead. The wheels cannot move at all, and the answer is -1.

### Brute force {#lc752-brute}

The idea of trying every sequence of turns costs $8^t$ for $t$ turns, since each state has 8 neighbours, and no program of that kind is written here. A simpler baseline is relaxation. Every code starts at an infinite distance, dead codes are excluded and 0000 gets 0. One sweep looks at all 10000 codes and, for each reachable code, lowers every live neighbour to its own distance plus 1 when that is smaller. The sweeps repeat until one of them changes nothing.

A sweep costs $10000 \cdot 8 = 80000$ checks, even when only 6 codes are new. The farthest codes need 20 turns, 5 notches on each of the 4 wheels, so up to about 21 sweeps can be needed, which is more than a million checks for a single lock. The breadth-first search below makes at most 80000 checks in all.

<details><summary>Brute force program</summary>

```c title="lock_turns_brute.c"
#include <stdio.h>

#define STATES 10000
#define INF 1000000

static const int bpw[4] = {1000, 100, 10, 1};
static int bdist[STATES];

static int bcode(const char *s)
{
    return (s[0] - '0') * 1000 + (s[1] - '0') * 100
         + (s[2] - '0') * 10 + (s[3] - '0');
}

static int bturn(int s, int k, int dir)
{
    int digit = (s / bpw[k]) % 10;
    int nd = (digit + dir + 10) % 10;
    return s + (nd - digit) * bpw[k];
}

/* Brute force: relaxation sweeps. Every code starts at
   INF turns (dead codes at -2, 0000 at 0). One sweep looks
   at ALL 10000 codes and lowers each live neighbour to
   turns + 1 when that is smaller. Repeat until a sweep
   changes nothing. One sweep per ring, 10000 x 8 work each,
   even when the ring holds a handful of codes. */
int lock_turns_brute(const int dead[], int n, int target)
{
    int i, k, s, t, changed;
    for (s = 0; s < STATES; s++)
        bdist[s] = INF;
    for (i = 0; i < n; i++)
        bdist[dead[i]] = -2;
    if (bdist[0] == -2)
        return -1;
    bdist[0] = 0;
    do {
        changed = 0;
        for (s = 0; s < STATES; s++) {
            if (bdist[s] < 0 || bdist[s] == INF)
                continue;
            for (k = 0; k < 4; k++)
                for (i = -1; i <= 1; i += 2) {
                    t = bturn(s, k, i);
                    if (bdist[t] >= 0 && bdist[s] + 1 < bdist[t]) {
                        bdist[t] = bdist[s] + 1;
                        changed = 1;
                    }
                }
        }
    } while (changed);
    return bdist[target] < 0 || bdist[target] == INF ? -1 : bdist[target];
}

int main(void)
{
    int dead[8], i, target;
    static const char *d1[3] = {"0100", "0001", "1200"};
    static const char *d2[8] = {"1000", "9000", "0100", "0900",
                                "0010", "0090", "0001", "0009"};
    for (i = 0; i < 3; i++)
        dead[i] = bcode(d1[i]);
    target = bcode("0202");
    printf("target 0202, dead 0100 0001 1200: %d turns\n",
           lock_turns_brute(dead, 3, target));
    for (i = 0; i < 8; i++)
        dead[i] = bcode(d2[i]);
    printf("target 0202, start boxed in: %d turns\n",
           lock_turns_brute(dead, 8, target));
    return 0;
}
```

```text output-of="lock_turns_brute.c"
target 0202, dead 0100 0001 1200: 6 turns
target 0202, start boxed in: -1 turns
```

</details>

### The key observation {#lc752-idea}

Think of the lock as a graph. A code is a vertex, and the 8 one-notch turns of a code are its edges. Dead codes are walls. There are only 10000 vertices, so we store a code as an integer from 0 to 9999, for example 0202 as 202, and keep an array `dist` of 10000 entries. The entry is -1 for a code the search has not reached, -2 for a dead code and otherwise the number of turns.

Marking the dead codes with -2 before the search is enough to keep the search out of them. The queue admits a code only when its entry is -1, so a dead code is never queued. The search starts at 0000 and returns the moment the target gets its distance. Two special cases come first. If 0000 itself is dead, the lock is jammed from the start and the answer is -1. If the target is 0000, the answer is 0. The first check must come before the second: a dead 0000 gives -1 even when the target is 0000. A dead target needs no special code, because its entry is -2 and it is never reached, so the queue empties and the answer is -1.

<Quiz id="q3" />

### The solution in C {#lc752-code}

The first block prepares `dist` and the queue. It assumes the table `queue`, the constant `STATES` (10000) and the helper `turn`, which are in the full program below. The helper works with the place values 1000, 100, 10 and 1 of the four wheels. Digit $k$ of a code $s$ is `(s / pw[k]) % 10`. To turn the wheel to a new digit `nd`, the code changes by `(nd - digit) * pw[k]`. The new digit is `(digit + dir + 10) % 10`, where `dir` is +1 or -1. The added 10 keeps the value positive, because the remainder of a negative number is negative in C. For example, turning the first wheel of 0200 down has digit 0, new digit 9 and gives 0200 + 9 * 1000 = 9200, and turning it up from 9200 gives new digit 0 and 9200 - 9000 = 200.

```c id="lc752-core"
/* Fewest single notch turns from 0000 to target
   without ever showing one of the n dead codes;
   -1 if impossible. dist: -1 not reached, -2 dead,
   else the turns needed. */
int lock_turns(const int dead[], int n, int target)
{
    int head = 0, tail = 0, i, k, s, t;
    for (s = 0; s < STATES; s++)
        dist[s] = -1;
    for (i = 0; i < n; i++)
        dist[dead[i]] = -2;
    if (dist[0] == -2)
        return -1;
    dist[0] = 0;
    if (target == 0)
        return 0;
    queue[tail++] = 0;
```
The loop takes a code from the front of the queue and tries the 4 wheels, each in the two directions, which are the 8 neighbours. A neighbour is used only when its entry is -1, so a dead code and an already reached code are both skipped. Its distance is set at once, the check for the target follows, and then it joins the queue. The final `return -1` runs when the queue empties without reaching the target.

```c id="lc752-loop"
    while (head < tail) {
        s = queue[head++];
        for (k = 0; k < 4; k++)
            for (i = -1; i <= 1; i += 2) {
                t = turn(s, k, i);
                if (dist[t] == -1) {
                    dist[t] = dist[s] + 1;
                    if (t == target)
                        return dist[t];
                    queue[tail++] = t;
                }
            }
    }
    return -1;
}
```

<details><summary>Full program</summary>

```c title="lock_turns.c"
#include <stdio.h>

#define STATES 10000     /* 4 wheels of 10 digits */

static const int pw[4] = {1000, 100, 10, 1};
static int dist[STATES], queue[STATES];

/* a 4 digit code such as "0201" as the number 201 */
static int code(const char *s)
{
    return (s[0] - '0') * 1000 + (s[1] - '0') * 100
         + (s[2] - '0') * 10 + (s[3] - '0');
}

/* wheel k (0 = leftmost) turned one notch, dir +1
   or -1: 9 wraps to 0 and 0 wraps to 9 */
static int turn(int s, int k, int dir)
{
    int digit = (s / pw[k]) % 10;
    int nd = (digit + dir + 10) % 10;
    return s + (nd - digit) * pw[k];
}

/* Fewest single notch turns from 0000 to target
   without ever showing one of the n dead codes;
   -1 if impossible. dist: -1 not reached, -2 dead,
   else the turns needed. */
int lock_turns(const int dead[], int n, int target)
{
    int head = 0, tail = 0, i, k, s, t;
    for (s = 0; s < STATES; s++)
        dist[s] = -1;
    for (i = 0; i < n; i++)
        dist[dead[i]] = -2;
    if (dist[0] == -2)
        return -1;
    dist[0] = 0;
    if (target == 0)
        return 0;
    queue[tail++] = 0;
    while (head < tail) {
        s = queue[head++];
        for (k = 0; k < 4; k++)
            for (i = -1; i <= 1; i += 2) {
                t = turn(s, k, i);
                if (dist[t] == -1) {
                    dist[t] = dist[s] + 1;
                    if (t == target)
                        return dist[t];
                    queue[tail++] = t;
                }
            }
    }
    return -1;
}

int main(void)
{
    int dead[8], i, target;
    static const char *d1[3] = {"0100", "0001", "1200"};
    static const char *d2[8] = {"1000", "9000", "0100", "0900",
                                "0010", "0090", "0001", "0009"};
    for (i = 0; i < 3; i++)
        dead[i] = code(d1[i]);
    target = code("0202");
    printf("target 0202, dead 0100 0001 1200: %d turns\n",
           lock_turns(dead, 3, target));
    for (i = 0; i < 8; i++)
        dead[i] = code(d2[i]);
    printf("target 0202, start boxed in: %d turns\n",
           lock_turns(dead, 8, target));
    return 0;
}
```

</details>

```text id="lc752-out" output-of="lock_turns.c"
target 0202, dead 0100 0001 1200: 6 turns
target 0202, start boxed in: -1 turns
```

<SeeLink src="verify/see/lock_turns.c" output="lc752-out" label="Step through this in See" />

### Trace on our example {#lc752-trace}

Here is the first example, using the trace in the box below. The search starts with 0000 at distance 0. The trace shows the codes of the first rings in full and then only their sizes.

In the first pop, 0000 has 8 neighbours. The neighbours 0100 and 0001 are dead, and the six others (9000, 1000, 0900, 0090, 0010 and 0009) receive distance 1. These are the 6 codes of ring 1. The next 6 pops take them and give distance 2 to 29 codes in total. The trace lists the bumps into dead codes, for example from 9100 to 0100 and from 9001 to 0001. A bump skips the code and costs only the check.

Rings 3, 4 and 5 have 83, 189 and 355 codes, so the search spreads out quickly. The ring sizes are 1, 6, 29, 83, 189 and 355 for distances 0 to 5. The code 0202 receives distance 6 while the search takes ring 5 out of the queue. By then 398 codes were taken out, 836 codes had a distance and 23 checks had hit a dead code. The route recovered in the trace is 0000, 9000, 9100, 9200, 0200, 0201, 0202. The code 0200 lies in ring 4. Its neighbours 1200 and 0100 are dead and are skipped, its neighbour 0201 receives distance 5, and when 0201 is taken out, 0202 receives distance 6.

The second example is short. The pop of 0000 meets 8 dead neighbours, so ring 1 has no codes, the queue is empty after a single pop and the answer is -1.

<details><summary>Trace of the run</summary>

```text id="lc752-trace" output-of="lock_turns_trace.c"
dead: 0100 0001 1200; target 0202
ring 0: 0000
pop 0000 (dist 0): 9000=1 1000=1 0900=1 0100 DEAD 0090=1 0010=1 0009=1 0001 DEAD
ring 1 has 6 codes
pop 9000 (dist 1): 8000=2 0000 seen 9900=2 9100=2 9090=2 9010=2 9009=2 9001=2
pop 1000 (dist 1): 0000 seen 2000=2 1900=2 1100=2 1090=2 1010=2 1009=2 1001=2
pop 0900 (dist 1): 9900 seen 1900 seen 0800=2 0000 seen 0990=2 0910=2 0909=2 0901=2
pop 0090 (dist 1): 9090 seen 1090 seen 0990 seen 0190=2 0080=2 0000 seen 0099=2 0091=2
pop 0010 (dist 1): 9010 seen 1010 seen 0910 seen 0110=2 0000 seen 0020=2 0019=2 0011=2
pop 0009 (dist 1): 9009 seen 1009 seen 0909 seen 0109=2 0099 seen 0019 seen 0008=2 0000 seen
ring 2 has 29 codes
  from 9100: 0100 is dead, skipped
  from 9001: 0001 is dead, skipped
  from 1100: 0100 is dead, skipped
  from 1100: 1200 is dead, skipped
  from 1001: 0001 is dead, skipped
  from 0901: 0001 is dead, skipped
  from 0190: 0100 is dead, skipped
  from 0091: 0001 is dead, skipped
  from 0110: 0100 is dead, skipped
  from 0011: 0001 is dead, skipped
  from 0109: 0100 is dead, skipped
ring 3 has 83 codes
ring 4 has 189 codes
  from 0200: 1200 is dead, skipped
  from 0200: 0100 is dead, skipped
  from 0101: 0001 is dead, skipped
  from 0101: 0100 is dead, skipped
  from 0002: 0001 is dead, skipped
  from 2200: 1200 is dead, skipped
  from 1290: 1200 is dead, skipped
  from 1210: 1200 is dead, skipped
  from 1209: 1200 is dead, skipped
  from 1201: 1200 is dead, skipped
ring 5 has 355 codes
0202 reached with dist 6 while expanding ring 5: answer 6
route: 0000 -> 9000 -> 9100 -> 9200 -> 0200 -> 0201 -> 0202
398 pops, 836 codes given a distance, 23 bumps into dead codes
answer 6 turns
--- second example, the start boxed in
dead: 1000 9000 0100 0900 0010 0090 0001 0009; target 0202
ring 0: 0000
pop 0000 (dist 0): 9000 DEAD 1000 DEAD 0900 DEAD 0100 DEAD 0090 DEAD 0010 DEAD 0009 DEAD 0001 DEAD
ring 1 has 0 codes
queue empty, codes reached: 1, answer -1
answer -1 turns
```

</details>

<Quiz id="q4" />

### Cost and edge cases {#lc752-cost}

**Time.** The setup clears 10000 entries. Every code is queued at most once, because its entry changes from -1 when it is queued, and each queued code is taken out once and checks 8 neighbours. The search does at most $8 \cdot 10000 = 80000$ checks, and the time is $O(V)$ for $V = 10000$ states, with 8 checks per state. In our example 398 pops make $8 \cdot 398 = 3184$ checks, and the early return avoids the rest. The dead list adds $n$ steps for marking. **Space.** The arrays `dist` and `queue` hold 10000 entries each, so the space is $O(V)$ and is the same for every lock.

Edge cases that the tests covered:

- The target 0000 needs 0 turns.
- The code 0000 is dead: the answer is -1, whatever the target is.
- The target is dead: the answer is -1.
- No dead codes: 0202 needs 4 turns, and 9999 also needs 4, because each wheel goes down one notch past 0. The farthest target 5555 needs 20 turns.
- All 8 neighbours of the target are dead while the start is free: the target cannot be entered and the answer is -1. With only 7 of them dead, the answer is back to 4.
- A dead list that repeats a code does no harm, because marking twice gives the same entry.

> [!NOTE] Interview corner
> **What to say aloud.** "A code is a vertex, the 8 one-notch turns are its edges and dead codes are walls. There are only 10000 vertices, so I store a code as an integer and keep one array: -1 for not reached, -2 for dead, otherwise the turns. I run BFS from 0000, set the distance when a code is queued, and return when the target gets its distance. If 0000 is dead the answer is -1, and if the target is 0000 it is 0. The time is linear in the number of codes."
>
> **Usual follow-ups.**
> - Can the search start from both ends? Yes. Two searches that meet in the middle visit fewer codes, and the dead codes work the same way in both.
> - What if the lock has more wheels or other digit ranges? The state count grows to the product of the sizes, and the same code works as long as that product fits in memory.
> - Print the turns: keep a parent array and walk it back from the target, which is how the trace recovers its route.
> - Does the same idea apply to words that change one letter at a time? Yes. The state is a word, a neighbour is a word that differs in one letter, and the visited table is a set of words.
>
> **Classic mistakes.** Forgetting the wrap from 9 to 0 and from 0 to 9. Using `%` on a negative number. Forgetting that 0000 may be dead, so the start is not a valid state. Marking dead codes as visited after the search starts. Marking a code when it is taken out of the queue, which queues it many times. Treating the string "0202" as the number 202 in one place and as text in another.

<Quiz id="q5" />

## Choosing the state is most of the work {#states}

In both problems the search itself is the familiar queue with a distance table. The new work was to decide what a vertex is. For the knight the state is a square, with 8 edges, and the endless board was made finite by symmetry and a rectangle with a little room. For the lock the state is a 4-digit code, with 8 edges, and the 10000 codes fit in an array indexed by the code. In both problems the distance array is the visited mark, the distance is set when a state is queued, and the search returns as soon as the target has its distance.

As a last exercise, add a parent array to the lock program. Store the code from which each code was reached, and when the target is found, walk back to 0000 and print the codes in order. The route has one more code than the answer has turns, and every code on it must be missing from the dead list.
