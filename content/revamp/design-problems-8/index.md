---
title: "Design, Round 2, 8: Snake Game on a Grid and News Feed from Followed Users"
slug: "design-problems-8"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two design problems solved by naming the frequent operation: a snake game whose body is a queue with an occupancy array, and a news feed built by merging each user's time-sorted posts with a heap."
tags: [data-structures, algorithms, interview-problems, design, c]
series: "Data Structures and Algorithms"
series_order: 247
teaches: [lc353-design-snake-game, lc355-design-twitter]
mentions: [open-addressing, linear-probing, primary-clustering, quadratic-probing]
prerequisites: [open-addressing, design-problems-7]
merged_from: []
---

Every design problem asks for a few operations on a stored collection, and the routine is the same each time. List the operations, find the one that is called most often, choose the structure whose cheap operations match it, and state the cost of every operation. The earlier chapters used this routine on a [rate limiter and hash map](/design-problems-1), an [LRU cache](/design-problems-2), a [ring queue with browser history](/design-problems-4) and, most recently, a [leaderboard with a tic-tac-toe win check](/design-problems-7).

This chapter has two problems. The first is a snake game. A move adds a cell at the head and removes a cell at the tail, so the body is a queue, the structure of the circular queue from the ring-queue problem, and an array with one yes/no entry per cell answers "is this cell under the body" in a single read. The second is a news feed. Each user's posts are already sorted by time, and a feed is the newest few posts out of several such lists, which is the merge of sorted lists from [the heap chapter](/heaps-priority-queues-and-heapsort#k-way-merge).

## Snake on a grid {#lc353}

Practise it on LeetCode: 353. Design Snake Game.

A grid has $h$ rows and $w$ columns, and a cell is written as (row, column) with both counted from 0. A snake of length 1 starts at (0, 0). A list of food cells is given, and only the first food that is still uneaten lies on the grid at any time. The call `move(d)`, where `d` is one of the letters U, D, L and R, moves the head one cell up, down, left or right. If the head leaves the grid or lands on a cell of the snake's own body, the game is over and the call returns $-1$. If the head lands on the current food, the snake grows by one cell, because the tail stays where it is, and the next food appears. In every other case the snake keeps its length: the tail cell is freed and the head moves in. The call returns the score, which is the number of foods eaten so far, and every call after the game is over returns $-1$.

Our example uses a grid with 2 rows and 3 columns, the food cells (0,1), (0,2), (1,2) and (1,0) in this order, and the moves R, R, D, L, U, L, D, R. The first three moves eat the first three foods, so the scores are 1, 2 and 3. The moves L, U and L walk the snake around the grid without food, and the score stays at 3. The move D eats the last food and makes the score 4, and the snake now covers 5 of the 6 cells. The final move R steers the head into a body cell, so the answer is $-1$. The output of the program further down lists all eight answers.

One move deserves a careful look. At the move U the head goes to (0,1), the cell the tail is just leaving. The snake stays alive, because the tail leaves before the head arrives. The solution has to respect that order.

### Brute force {#lc353-brute}

The direct solution keeps the body as a plain array of cells with the head at index 0. For each move it computes the new head, tests the walls, drops the last cell of the array unless food is eaten, scans the whole body to see whether the new head is already in it, and then shifts every cell one place to the right so that the new head can be written at index 0. If the body has $L$ cells, one move costs about $2L$ steps, one scan and one shift. On a 100 by 100 grid with a snake of 5,000 cells, a move touches about 10,000 cells, and 10,000 moves cost about 100 million steps. The interviewer wants a constant cost per move.

<details><summary>Brute force program</summary>

```c title="snake_brute.c"
#include <stdio.h>
#include <stdlib.h>

/* Brute force: the body is a plain array of
   cells with the head at index 0. Every move
   shifts the whole body one place and scans
   it for a collision: cost the body length. */
typedef struct {
    int r, c;
} CellB;

typedef struct {
    int w, h;
    CellB *body;         /* body[0] = head */
    int len;
    const CellB *food;
    int nf, next;
    int dead;
} SnakeB;

void snakeb_init(SnakeB *s, int w, int h,
                 const CellB *food, int nf)
{
    s->w = w;
    s->h = h;
    s->body = (CellB *)malloc(
        (size_t)(w * h) * sizeof(CellB));
    if (s->body == NULL)
        exit(1);
    s->body[0].r = 0;
    s->body[0].c = 0;
    s->len = 1;
    s->food = food;
    s->nf = nf;
    s->next = 0;
    s->dead = 0;
}

int snakeb_move(SnakeB *s, char dir)
{
    int r = s->body[0].r, c = s->body[0].c;
    int i;
    if (s->dead)
        return -1;
    if (dir == 'U') r--;
    else if (dir == 'D') r++;
    else if (dir == 'L') c--;
    else c++;
    if (r < 0 || r >= s->h
        || c < 0 || c >= s->w) {
        s->dead = 1;
        return -1;
    }
    if (s->next < s->nf
        && s->food[s->next].r == r
        && s->food[s->next].c == c)
        s->next++;
    else
        s->len--;        /* drop the tail */
    for (i = 0; i < s->len; i++)
        if (s->body[i].r == r && s->body[i].c == c) {
            s->dead = 1;
            return -1;
        }
    for (i = s->len; i > 0; i--)
        s->body[i] = s->body[i - 1];
    s->body[0].r = r;
    s->body[0].c = c;
    s->len++;
    return s->next;
}

void snakeb_free(SnakeB *s)
{
    free(s->body);
}

int main(void)
{
    static const CellB food[] = {
        {0, 1}, {0, 2}, {1, 2}, {1, 0}
    };
    const char *moves = "RRDLULDR";
    SnakeB s;
    int i;
    snakeb_init(&s, 3, 2, food, 4);
    for (i = 0; moves[i] != '\0'; i++)
        printf("move %c -> %d\n", moves[i],
               snakeb_move(&s, moves[i]));
    snakeb_free(&s);
    return 0;
}
```

```text output-of="snake_brute.c"
move R -> 1
move R -> 2
move D -> 3
move L -> 3
move U -> 3
move L -> 3
move D -> 4
move R -> -1
```

</details>

### The key observation {#lc353-idea}

Look at what a move does to the body. It removes the oldest cell, which is the tail, and adds the newest cell, which is the head. Cells leave in the order in which they arrived, so the body is a queue. A ring buffer holds it: the array stores cell numbers $r \cdot w + c$, a variable `front` marks the tail, and `len` counts the cells, so the head sits at index $(\text{front} + \text{len} - 1) \bmod \text{cap}$. Adding a cell and removing a cell both take constant time.

The remaining cost is the collision test, which the brute force does by scanning. A second array `occ`, with one entry per cell number, holds 1 when the cell is under the body and 0 otherwise. This is a hash set whose hash function is the cell number itself, so there are no collisions and no probing, unlike the tables in [open addressing](/open-addressing). Every time a cell joins the queue its entry becomes 1, and every time a cell leaves, its entry becomes 0. The collision test is then one array read.

The order of the steps matters. When no food is eaten, the tail is released first and the new head is tested afterwards. That order lets the snake move into the cell its own tail is leaving, as the statement requires. When food is eaten, the tail stays and nothing is released.

The ring needs room for $w \cdot h$ cells. The cells of the body are all different, so the length never exceeds the number of cells, and a move onto a full grid finds the cell occupied and ends the game before anything is written.

### The solution in C {#lc353-code}

The structure `Snake` holds the grid size, the ring `body` with `front`, `len` and `cap`, the array `occ`, the food list with the index `next` of the first uneaten food, and a flag `dead`. The function `snake_init` allocates both arrays with `cap = w * h` entries and puts the head at cell 0, and `snake_free` releases them. Both are in the Full program box below. The work is in `snake_move`, which we read in two parts.

The first part finds the head and the target cell. The variable `back` is the ring index of the newest cell. Dividing its cell number by `w` gives the row and taking the remainder gives the column. After the check of the `dead` flag, one letter changes the row or the column by one. The wall test runs before anything is modified, so a move out of the grid leaves the body as it was.

```c id="lc353-core"
/* dir is 'U', 'D', 'L' or 'R'. Returns the
   score (food eaten so far), or -1 when the
   snake hits a wall or its own body. */
int snake_move(Snake *s, char dir)
{
    int back = (s->front + s->len - 1)
               % s->cap;
    int r = s->body[back] / s->w;
    int c = s->body[back] % s->w;
    int cell;
    if (s->dead)
        return -1;
    if (dir == 'U') r--;
    else if (dir == 'D') r++;
    else if (dir == 'L') c--;
    else c++;
    if (r < 0 || r >= s->h
        || c < 0 || c >= s->w) {
        s->dead = 1;
        return -1;
    }
    cell = r * s->w + c;
```

The second part decides between eating and moving. The food test compares the target with the first uneaten food only. If it matches, `next` advances and the tail stays. Otherwise the tail's `occ` entry is cleared, `front` advances by one place around the ring, and `len` shrinks. Only now does the collision test read `occ[cell]`, so a cell the tail has just left counts as free. A free cell then becomes the new head: it is written at index `(front + len) % cap`, its `occ` entry is set, and `len` grows by one. The function returns the number of foods eaten.

```c id="lc353-core2"
    if (s->next < s->nf
        && s->food[s->next].r == r
        && s->food[s->next].c == c) {
        s->next++;       /* eat: tail stays */
    } else {             /* tail moves away */
        s->occ[s->body[s->front]] = 0;
        s->front = (s->front + 1) % s->cap;
        s->len--;
    }
    if (s->occ[cell]) {  /* body still there */
        s->dead = 1;
        return -1;
    }
    back = (s->front + s->len) % s->cap;
    s->body[back] = cell;
    s->occ[cell] = 1;
    s->len++;
    return s->next;
}
```

<details><summary>Full program</summary>

```c title="snake.c"
#include <stdio.h>
#include <stdlib.h>

/* A cell of the grid: row r, column c. */
typedef struct {
    int r, c;
} Cell;

/* The body is a queue of cells: the head
   joins at the back, the tail leaves from
   the front. occ[cell] = 1 when the cell is
   under the body, so a collision test is
   one array read. */
typedef struct {
    int w, h;            /* grid size */
    int *body;           /* ring of r*w + c */
    int front, len, cap; /* tail .. head */
    int *occ;            /* 1 = under body */
    const Cell *food;    /* eaten in order */
    int nf, next;        /* count, next one */
    int dead;
} Snake;

void snake_init(Snake *s, int w, int h,
                const Cell *food, int nf)
{
    s->w = w;
    s->h = h;
    s->cap = w * h;
    s->body = (int *)malloc(
        (size_t)s->cap * sizeof(int));
    s->occ = (int *)calloc(
        (size_t)s->cap, sizeof(int));
    if (s->body == NULL || s->occ == NULL)
        exit(1);
    s->body[0] = 0;      /* head at (0, 0) */
    s->occ[0] = 1;
    s->front = 0;
    s->len = 1;
    s->food = food;
    s->nf = nf;
    s->next = 0;
    s->dead = 0;
}

/* dir is 'U', 'D', 'L' or 'R'. Returns the
   score (food eaten so far), or -1 when the
   snake hits a wall or its own body. */
int snake_move(Snake *s, char dir)
{
    int back = (s->front + s->len - 1)
               % s->cap;
    int r = s->body[back] / s->w;
    int c = s->body[back] % s->w;
    int cell;
    if (s->dead)
        return -1;
    if (dir == 'U') r--;
    else if (dir == 'D') r++;
    else if (dir == 'L') c--;
    else c++;
    if (r < 0 || r >= s->h
        || c < 0 || c >= s->w) {
        s->dead = 1;
        return -1;
    }
    cell = r * s->w + c;
    if (s->next < s->nf
        && s->food[s->next].r == r
        && s->food[s->next].c == c) {
        s->next++;       /* eat: tail stays */
    } else {             /* tail moves away */
        s->occ[s->body[s->front]] = 0;
        s->front = (s->front + 1) % s->cap;
        s->len--;
    }
    if (s->occ[cell]) {  /* body still there */
        s->dead = 1;
        return -1;
    }
    back = (s->front + s->len) % s->cap;
    s->body[back] = cell;
    s->occ[cell] = 1;
    s->len++;
    return s->next;
}

void snake_free(Snake *s)
{
    free(s->body);
    free(s->occ);
}

int main(void)
{
    static const Cell food[] = {
        {0, 1}, {0, 2}, {1, 2}, {1, 0}
    };
    const char *moves = "RRDLULDR";
    Snake s;
    int i;
    snake_init(&s, 3, 2, food, 4);
    for (i = 0; moves[i] != '\0'; i++)
        printf("move %c -> %d\n", moves[i],
               snake_move(&s, moves[i]));
    snake_free(&s);
    return 0;
}
```

</details>

```text id="lc353-out" output-of="snake.c"
move R -> 1
move R -> 2
move D -> 3
move L -> 3
move U -> 3
move L -> 3
move D -> 4
move R -> -1
```

<SeeLink src="verify/see/snake.c" output="lc353-out" label="Step through this in See" />

### Trace on our example {#lc353-trace}

The cell numbers on the 2 by 3 grid are $r \cdot 3 + c$, so (0,0) is cell 0, (0,2) is cell 2, (1,0) is cell 3 and (1,2) is cell 5. The trace below lists every move with the body from tail to head and a drawing of the grid, where H is the head, o is the body and * is the food.

The first move R takes the head to (0,1), where the food is. The snake eats, the tail at (0,0) stays, and the body becomes two cells. The second move R and the move D eat in the same way, and after them the body has four cells and the score is 3. The move L goes to (1,1), which holds no food, so the tail at (0,0) is released first: `occ[0]` becomes 0 and `front` moves to 1. The head cell 4 is free, so the head enters.

The move U is the interesting one. The target (0,1) is cell 1, and the tail is at that very cell. The tail is released first, so `occ[1]` reads 0 and the head enters. The next move L releases the tail at (0,2) and enters (0,0). The move D enters (1,0), which holds the last food, so the tail at (1,2) stays and the body grows to five cells. At this point `front` is 3 and the five cells occupy ring indices 3, 4, 5, 0 and 1, so the queue has wrapped around the end of the array, and the modulo in the code handles that.

The last move R targets (1,1), which is cell 4. The tail at (1,2) is released first, but cell 4 is the second cell of the body, so `occ[4]` is still 1. The game is over and the answer is $-1$.

<details><summary>Trace of the run</summary>

```text id="lc353-trace" output-of="snake_trace.c"
snake_init(w 3, h 2, food (0,1) (0,2) (1,2) (1,0)): head at (0,0)
  body tail->head: (0,0)  front=0 len=1 score=0
  H * . 
  . . . 
move R: head (0,0) -> (0,1), food 1 is there: eat, the tail (0,0) stays; occ[1] = 0: free, head enters, result 1
  body tail->head: (0,0) (0,1)  front=0 len=2 score=1
  o H * 
  . . . 
move R: head (0,1) -> (0,2), food 2 is there: eat, the tail (0,0) stays; occ[2] = 0: free, head enters, result 2
  body tail->head: (0,0) (0,1) (0,2)  front=0 len=3 score=2
  o o H 
  . . * 
move D: head (0,2) -> (1,2), food 3 is there: eat, the tail (0,0) stays; occ[5] = 0: free, head enters, result 3
  body tail->head: (0,0) (0,1) (0,2) (1,2)  front=0 len=4 score=3
  o o o 
  * . H 
move L: head (1,2) -> (1,1), no food: the tail leaves (0,0), occ[0] = 0; occ[4] = 0: free, head enters, result 3
  body tail->head: (0,1) (0,2) (1,2) (1,1)  front=1 len=4 score=3
  . o o 
  * H o 
move U: head (1,1) -> (0,1), no food: the tail leaves (0,1), occ[1] = 0; occ[1] = 0: free, head enters, result 3
  body tail->head: (0,2) (1,2) (1,1) (0,1)  front=2 len=4 score=3
  . H o 
  * o o 
move L: head (0,1) -> (0,0), no food: the tail leaves (0,2), occ[2] = 0; occ[0] = 0: free, head enters, result 3
  body tail->head: (1,2) (1,1) (0,1) (0,0)  front=3 len=4 score=3
  H o . 
  * o o 
move D: head (0,0) -> (1,0), food 4 is there: eat, the tail (1,2) stays; occ[3] = 0: free, head enters, result 4
  body tail->head: (1,2) (1,1) (0,1) (0,0) (1,0)  front=3 len=5 score=4
  o o . 
  H o o 
move R: head (1,0) -> (1,1), no food: the tail leaves (1,2), occ[5] = 0; occ[4] = 1: body is there, game over, result -1
  body tail->head: (1,1) (0,1) (0,0) (1,0)  front=4 len=4 score=4
  o o . 
  H o . 
```

</details>

<Quiz id="q1" />

### Cost and edge cases {#lc353-cost}

Every move does a fixed number of array reads and writes and a few additions and remainders, so a move costs $O(1)$, however long the snake is. The memory is two arrays of $w \cdot h$ entries, which is $O(w \cdot h)$. When the grid is huge and the snake is short, the `occ` array can be replaced by a hash set that stores only the cells under the body, and the ring by a ring of capacity equal to the longest length the snake can reach. The memory then follows the length $L$ of the snake and a move still costs $O(1)$ on average.

The edge cases to check are these.

- A move out of the grid ends the game. On a grid with one cell, every first move does.
- A move onto the tail's cell is legal when no food is eaten, because the tail is released first. It would end the game if the order of the two steps were swapped.
- Reversing direction at length 2 sends the head onto the cell right behind it, which is a body cell that is not the tail, so the game ends.
- After the last food is eaten, `next` equals the number of foods and the snake never grows again.
- After the game is over, the `dead` flag makes every later call return $-1$ without changing the state.
- The statement guarantees that a new food never appears under the body. The code treats a food cell like any other cell for the collision test, so it stays correct even without that guarantee.

> [!NOTE] Interview corner
> **Say aloud.** "A move removes the oldest cell and adds the newest, so the body is a queue. I store it in a ring buffer of cell numbers, row times width plus column, with a front index and a length. For the collision test I keep an occupancy array indexed by cell number, so asking whether a cell is under the body is one read. When no food is eaten I release the tail first and test the new head afterwards, so the snake may follow its own tail. Every move is constant time and the memory is the number of cells of the grid."
>
> **Usual follow-ups.** What if the grid is enormous: replace the occupancy array by a hash set of the cells under the body, which makes the memory proportional to the snake. What if the snake can wrap around the edges: take the row and column modulo the grid size instead of testing the walls. What if food appears at random cells: pick a free cell, for example by sampling until `occ` is 0, and note that this is slow when the grid is nearly full. What if two foods are on the grid at once: keep the food in a hash set of cell numbers and test membership.
>
> **Classic mistakes.** Testing the collision before releasing the tail, which kills a snake that follows its tail. Releasing the tail even when food is eaten. Forgetting to clear `occ` for the cell that leaves. Computing the head from the wrong end of the ring. Updating the body before the wall test, so a losing move leaves a half-changed state. Returning the length of the snake instead of the number of foods eaten.

<Quiz id="q2" />

## A news feed from followed users {#lc355}

Practise it on LeetCode: 355. Design Twitter.

A small social network has users numbered 1 to 500. The call `post(user, id)` makes a new post with the label `id`. The call `follow(a, b)` makes user `a` follow user `b`, and `unfollow(a, b)` undoes it. The call `feed(user)` returns the labels of the ten most recent posts written by the user and by the users the user follows, newest first, or fewer than ten when fewer exist. A user always sees their own posts. Following oneself changes nothing, following someone twice counts once, and unfollowing someone who is not followed changes nothing. The labels have nothing to do with the order of the posts, so the order in time has to be tracked separately.

Our example is a short script. User 1 posts 101 and user 2 posts 201, then user 1 follows user 2, and `feed(1)` returns 201 and 101. Next user 2 posts 202, user 3 posts 301, user 1 follows user 3 and user 1 posts 102. Now `feed(1)` returns 102, 301, 202, 201 and 101, the five posts of users 1, 3, 2, 2 and 1 in order of writing from the newest. After `unfollow(1, 2)` the call `feed(1)` returns 102, 301 and 101, and `feed(2)` returns 202 and 201.

### Brute force {#lc355-brute}

The direct solution keeps one global array with every post in the order it was made, together with a table of yes/no entries that tells whether user `a` follows user `b`. A new post is appended to the array, and following or unfollowing flips one entry of the table, so these three operations are cheap. For `feed`, the code walks the array from the newest post backwards, keeps a post when its author is the user or a followed user, and stops after ten posts. When the followed users write rarely, the walk passes over thousands of posts of strangers before it finds ten. In the worst case it reads the whole array, so a feed costs $O(P)$ where $P$ is the number of posts ever made. With a million posts, a user who follows only quiet accounts makes every feed read a million entries.

<details><summary>Brute force program</summary>

```c title="feed_brute.c"
#include <stdio.h>
#include <stdlib.h>

#define UB 501
#define FEEDB 10

/* Brute force: one global array of every
   post in time order, plus a yes/no matrix
   of who follows whom. A feed scans the
   array from the newest post backwards:
   cost the number of posts ever made. */
typedef struct {
    int user, id;
} PostB;

typedef struct {
    PostB *all;
    int n, cap;
    unsigned char fol[UB][UB];
} FeedB;

void feedb_init(FeedB *f)
{
    int a, b;
    f->all = NULL;
    f->n = 0;
    f->cap = 0;
    for (a = 0; a < UB; a++)
        for (b = 0; b < UB; b++)
            f->fol[a][b] = 0;
}

void feedb_post(FeedB *f, int user, int id)
{
    if (f->n == f->cap) {
        f->cap = f->cap ? 2 * f->cap : 16;
        f->all = (PostB *)realloc(f->all,
            (size_t)f->cap * sizeof(PostB));
        if (f->all == NULL)
            exit(1);
    }
    f->all[f->n].user = user;
    f->all[f->n].id = id;
    f->n++;
}

void feedb_follow(FeedB *f, int a, int b)
{
    if (a != b)
        f->fol[a][b] = 1;
}

void feedb_unfollow(FeedB *f, int a, int b)
{
    f->fol[a][b] = 0;
}

int feedb_get(const FeedB *f, int user, int out[])
{
    int i, k = 0, w;
    for (i = f->n - 1; i >= 0 && k < FEEDB; i--) {
        w = f->all[i].user;
        if (w == user || f->fol[user][w])
            out[k++] = f->all[i].id;
    }
    return k;
}

void feedb_free(FeedB *f)
{
    free(f->all);
}

static void showb(const FeedB *f, int user)
{
    int out[FEEDB], k, i;
    k = feedb_get(f, user, out);
    printf("feed(%d) ->", user);
    for (i = 0; i < k; i++)
        printf(" %d", out[i]);
    printf("\n");
}

int main(void)
{
    static FeedB f;
    feedb_init(&f);
    feedb_post(&f, 1, 101);
    feedb_post(&f, 2, 201);
    feedb_follow(&f, 1, 2);
    showb(&f, 1);
    feedb_post(&f, 2, 202);
    feedb_post(&f, 3, 301);
    feedb_follow(&f, 1, 3);
    feedb_post(&f, 1, 102);
    showb(&f, 1);
    feedb_unfollow(&f, 1, 2);
    showb(&f, 1);
    showb(&f, 2);
    feedb_free(&f);
    return 0;
}
```

```text output-of="feed_brute.c"
feed(1) -> 201 101
feed(1) -> 102 301 202 201 101
feed(1) -> 102 301 101
feed(2) -> 202 201
```

</details>

### The key observation {#lc355-idea}

Each user's own posts are already in time order. If a new post is put at the front of the author's list, then each list is sorted from the newest post to the oldest at no extra cost. A feed is the ten newest posts out of the lists of the user and of the followed users. That is the merge of $k$ sorted lists, where $k$ is the number of followed users plus one, and the merge does not need to be finished: it stops after ten posts.

The merge keeps a max-heap that holds the newest unused post of each list, ordered by time. The root of the heap is the newest post of all. Take it, write its label to the output, and put the next older post of the same author into the heap in its place. After ten rounds, or when the heap is empty, the feed is complete. The older posts of every author are never touched, so the cost depends on the number of followed users and on the ten posts that are returned, and it does not depend on how many posts exist.

Comparing "newer" needs a time for every post. A global counter `clock` goes up by one at every `post` call, so every post gets a different time stamp and ties cannot occur. The labels of the posts cannot serve for this, because the statement allows any label.

### The solution in C {#lc355-code}

A user record holds a pointer to the newest post and an array of the users followed. A post is a node with its label, its time stamp and a pointer to the older post of the same author. The operations `feed_init`, `sift_up`, `sift_down` and `feed_free`, and the two helpers for following, are in the Full program box. The two sift functions are those of the [heap chapter](/heaps-priority-queues-and-heapsort#sift-down), with the comparison made on the time stamp of the post that each heap entry points to.

The function `feed_post` allocates a node, takes the next clock value as its time, and links it in front of the user's list. This takes constant time, and the list stays sorted from the newest post to the oldest.

```c id="lc355-core"
/* a new post goes to the front: O(1) */
void feed_post(Feed *f, int user, int id)
{
    Post *p = (Post *)malloc(sizeof(Post));
    if (p == NULL)
        exit(1);
    p->id = id;
    p->time = ++f->clock;
    p->next = f->u[user].posts;
    f->u[user].posts = p;
}
```

The function `feed_get` works in two steps. The first step fills the heap array `hp` with the newest post of each list. The user's own list head goes to index 0, and the head of each followed user's list is added with `sift_up`. Users without posts are skipped, because there is no head to add.

```c id="lc355-core2"
/* the FEED newest posts of user and of the
   users followed, newest first; returns how
   many were written into out[] */
int feed_get(const Feed *f, int user, int out[])
{
    Post *hp[U];
    const User *u = &f->u[user];
    int n = 0, k = 0, i, w;
    if (u->posts != NULL)
        hp[n++] = u->posts;
    for (i = 0; i < u->nf; i++) {
        w = u->fol[i];
        if (f->u[w].posts != NULL) {
            hp[n] = f->u[w].posts;
            sift_up(hp, n++);
        }
    }
```

The second step is the loop that produces the feed. It runs while the heap has entries and fewer than ten labels are written. It writes the label at the root, then replaces the root by the next older post of the same list. If that list is finished, the last heap entry moves to the root and the heap shrinks by one. Then `sift_down` restores the heap order. The function returns the number of labels written.

```c id="lc355-core3"
    while (n > 0 && k < FEED) {
        out[k++] = hp[0]->id;
        if (hp[0]->next != NULL)
            hp[0] = hp[0]->next;
        else
            hp[0] = hp[--n];
        if (n > 0)
            sift_down(hp, n, 0);
    }
    return k;
}
```

The function `feed_follow` first looks for `b` in the follow list of `a` and returns without a change when `a` equals `b` or when `b` is already there. Otherwise it appends `b` and doubles the array when it is full. The function `feed_unfollow` finds `b` and overwrites it with the last entry. The order of the follow list does not matter, since the heap puts the posts in order by time anyway.

<details><summary>Full program</summary>

```c title="feed.c"
#include <stdio.h>
#include <stdlib.h>

#define U 501            /* user ids 1..500 */
#define FEED 10          /* posts per feed */

/* A post: its id, the clock tick when it
   was made, and the author's older post. */
typedef struct Post {
    int id, time;
    struct Post *next;
} Post;

/* A user: own posts newest first, and the
   list of users followed. */
typedef struct {
    Post *posts;
    int *fol;
    int nf, cap;
} User;

typedef struct {
    User u[U];
    int clock;           /* ticks per post */
} Feed;

void feed_init(Feed *f)
{
    int i;
    for (i = 0; i < U; i++) {
        f->u[i].posts = NULL;
        f->u[i].fol = NULL;
        f->u[i].nf = 0;
        f->u[i].cap = 0;
    }
    f->clock = 0;
}

/* a new post goes to the front: O(1) */
void feed_post(Feed *f, int user, int id)
{
    Post *p = (Post *)malloc(sizeof(Post));
    if (p == NULL)
        exit(1);
    p->id = id;
    p->time = ++f->clock;
    p->next = f->u[user].posts;
    f->u[user].posts = p;
}

static int fol_find(const User *u, int b)
{
    int i;
    for (i = 0; i < u->nf; i++)
        if (u->fol[i] == b)
            return i;
    return -1;
}

void feed_follow(Feed *f, int a, int b)
{
    User *u = &f->u[a];
    if (a == b || fol_find(u, b) >= 0)
        return;
    if (u->nf == u->cap) {
        u->cap = u->cap ? 2 * u->cap : 4;
        u->fol = (int *)realloc(u->fol,
            (size_t)u->cap * sizeof(int));
        if (u->fol == NULL)
            exit(1);
    }
    u->fol[u->nf++] = b;
}

void feed_unfollow(Feed *f, int a, int b)
{
    User *u = &f->u[a];
    int i = fol_find(u, b);
    if (i >= 0)
        u->fol[i] = u->fol[--u->nf];
}

/* max-heap of list heads, keyed by time */
static void sift_up(Post **hp, int i)
{
    Post *x = hp[i];
    int p;
    while (i > 0) {
        p = (i - 1) / 2;
        if (hp[p]->time >= x->time)
            break;
        hp[i] = hp[p];
        i = p;
    }
    hp[i] = x;
}

static void sift_down(Post **hp, int n, int i)
{
    Post *x = hp[i];
    int k;
    while ((k = 2 * i + 1) < n) {
        if (k + 1 < n
            && hp[k + 1]->time > hp[k]->time)
            k++;
        if (hp[k]->time <= x->time)
            break;
        hp[i] = hp[k];
        i = k;
    }
    hp[i] = x;
}

/* the FEED newest posts of user and of the
   users followed, newest first; returns how
   many were written into out[] */
int feed_get(const Feed *f, int user, int out[])
{
    Post *hp[U];
    const User *u = &f->u[user];
    int n = 0, k = 0, i, w;
    if (u->posts != NULL)
        hp[n++] = u->posts;
    for (i = 0; i < u->nf; i++) {
        w = u->fol[i];
        if (f->u[w].posts != NULL) {
            hp[n] = f->u[w].posts;
            sift_up(hp, n++);
        }
    }
    while (n > 0 && k < FEED) {
        out[k++] = hp[0]->id;
        if (hp[0]->next != NULL)
            hp[0] = hp[0]->next;
        else
            hp[0] = hp[--n];
        if (n > 0)
            sift_down(hp, n, 0);
    }
    return k;
}

void feed_free(Feed *f)
{
    Post *p, *nx;
    int i;
    for (i = 0; i < U; i++) {
        for (p = f->u[i].posts; p; p = nx) {
            nx = p->next;
            free(p);
        }
        free(f->u[i].fol);
    }
}

static void show(const Feed *f, int user)
{
    int out[FEED], k, i;
    k = feed_get(f, user, out);
    printf("feed(%d) ->", user);
    for (i = 0; i < k; i++)
        printf(" %d", out[i]);
    printf("\n");
}

int main(void)
{
    static Feed f;
    feed_init(&f);
    feed_post(&f, 1, 101);
    feed_post(&f, 2, 201);
    feed_follow(&f, 1, 2);
    show(&f, 1);
    feed_post(&f, 2, 202);
    feed_post(&f, 3, 301);
    feed_follow(&f, 1, 3);
    feed_post(&f, 1, 102);
    show(&f, 1);
    feed_unfollow(&f, 1, 2);
    show(&f, 1);
    show(&f, 2);
    feed_free(&f);
    return 0;
}
```

</details>

```text id="lc355-out" output-of="feed.c"
feed(1) -> 201 101
feed(1) -> 102 301 202 201 101
feed(1) -> 102 301 101
feed(2) -> 202 201
```

<SeeLink src="verify/see/feed.c" output="lc355-out" label="Step through this in See" />

### Trace on our example {#lc355-trace}

The trace lists every operation. A post line shows the clock value and the new node, and the entries of the form `101@1` are a label followed by its time stamp. The clock runs from 1 to 5 over the five posts of the script: 101 has time 1, 201 has time 2, 202 has time 3, 301 has time 4 and 102 has time 5.

The first `feed(1)` puts the heads of two lists into the heap, 101@1 from user 1 and 201@2 from user 2. The root is 201@2, so its label comes first. That list has no older post, so the heap shrinks to one entry and 101@1 comes next.

The second `feed(1)` is the one with three lists. The heads are 102@5, 202@3 and 301@4, and the root is 102@5. Its label is written, and the older post 101@1 of the same author takes its place. The heap now holds 301@4, 202@3 and 101@1, and the root is 301@4. After that post, user 3's list is finished and the heap shrinks to two entries. The root is then 202@3, and it is replaced by the older post 201@2 of user 2. The remaining pops give 201 and 101, and the output is 102, 301, 202, 201 and 101, in the order of decreasing time stamps 5, 4, 3, 2 and 1.

After `unfollow(1, 2)` the same call has only two lists, and the posts of user 2 no longer appear: the output is 102, 301 and 101. The call `feed(2)` has a single list with 202@3 and 201@2 and returns them in that order.

<details><summary>Trace of the run</summary>

```text id="lc355-trace" output-of="feed_trace.c"
feed_init: no users have posts, nobody follows anyone, clock 0
post(1, 101): clock = 1, new node at the front of user 1's list
  user 1: posts 101@1  follows (nobody)
post(2, 201): clock = 2, new node at the front of user 2's list
  user 2: posts 201@2  follows (nobody)
follow(1, 2): 2 added to user 1's follow list
  user 1: posts 101@1  follows 2
feed(1): heads into the heap: own 101@1 user 2's 201@2
    heap by time: 201@2 101@1
    pop 201@2 (the newest), that list is finished, heap shrinks to 1
    heap by time: 101@1
    pop 101@1 (the newest), that list is finished, heap shrinks to 0
    heap by time: (empty)
  feed(1) -> 201 101  (2 posts)
post(2, 202): clock = 3, new node at the front of user 2's list
  user 2: posts 202@3 201@2  follows (nobody)
post(3, 301): clock = 4, new node at the front of user 3's list
  user 3: posts 301@4  follows (nobody)
follow(1, 3): 3 added to user 1's follow list
  user 1: posts 101@1  follows 2 3
post(1, 102): clock = 5, new node at the front of user 1's list
  user 1: posts 102@5 101@1  follows 2 3
feed(1): heads into the heap: own 102@5 user 2's 202@3 user 3's 301@4
    heap by time: 102@5 202@3 301@4
    pop 102@5 (the newest), its older post 101@1 takes its place
    heap by time: 301@4 202@3 101@1
    pop 301@4 (the newest), that list is finished, heap shrinks to 2
    heap by time: 202@3 101@1
    pop 202@3 (the newest), its older post 201@2 takes its place
    heap by time: 201@2 101@1
    pop 201@2 (the newest), that list is finished, heap shrinks to 1
    heap by time: 101@1
    pop 101@1 (the newest), that list is finished, heap shrinks to 0
    heap by time: (empty)
  feed(1) -> 102 301 202 201 101  (5 posts)
unfollow(1, 2): 2 removed from user 1's follow list
  user 1: posts 102@5 101@1  follows 3
feed(1): heads into the heap: own 102@5 user 3's 301@4
    heap by time: 102@5 301@4
    pop 102@5 (the newest), its older post 101@1 takes its place
    heap by time: 301@4 101@1
    pop 301@4 (the newest), that list is finished, heap shrinks to 1
    heap by time: 101@1
    pop 101@1 (the newest), that list is finished, heap shrinks to 0
    heap by time: (empty)
  feed(1) -> 102 301 101  (3 posts)
feed(2): heads into the heap: own 202@3
    heap by time: 202@3
    pop 202@3 (the newest), its older post 201@2 takes its place
    heap by time: 201@2
    pop 201@2 (the newest), that list is finished, heap shrinks to 0
    heap by time: (empty)
  feed(2) -> 202 201  (2 posts)
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc355-cost}

Let $f$ be the number of users that the user follows. A call of `feed_post` takes $O(1)$ time. The calls `feed_follow` and `feed_unfollow` search the follow list, so they take $O(f)$ time. A call of `feed_get` pushes at most $f + 1$ heads into the heap, which takes $O(f \log f)$ time with one `sift_up` per head, since a `sift_up` climbs at most the height of the heap, which is about $\log_2 f$. Then it runs at most ten rounds, and each round does one `sift_down` that costs $O(\log f)$. The total is $O(f \log f)$ for the push phase plus a constant multiple of $\log f$ for the rounds, which is $O(f \log f)$. The number of posts in the system does not appear. The brute force pays $O(P)$ for the same call, where $P$ counts all posts.

The memory is one node per post and one entry per follow relation, so it is $O(P + F)$ where $F$ is the number of follow relations. The heap array uses space for one entry per user for the duration of the call.

The edge cases to check are these.

- A user with no posts who follows nobody gets an empty feed, and `feed_get` returns 0.
- Fewer than ten posts available: the loop ends when the heap is empty, and the returned count says how many labels were written.
- A followed user with no posts has no head, so that user is skipped when the heap is filled. Pushing a null pointer would make `sift_up` fail.
- Following oneself is ignored. Otherwise the user's own list would enter the heap twice and every own post would appear twice in the feed.
- Following the same user twice must add one entry. Two entries would give each post of that user twice.
- Unfollowing someone who is not followed changes nothing.
- After an unfollow, the posts of that user stay stored. If the user follows again, they return to the feed in their right place, because the time stamps are unchanged.
- Time stamps are unique, so the heap never has to break a tie.

> [!NOTE] Interview corner
> **Say aloud.** "Each user's posts form a list with the newest post first, because a new post goes in front, and every post carries a global time stamp. A feed is the ten newest posts among the lists of the user and of the followed users, so it is a merge of sorted lists. I put the head of each list into a max-heap ordered by time stamp, pop the root ten times, and after each pop I push the next older post of the same author. Posting takes constant time, and a feed takes time proportional to the number of followed users times the logarithm of that number, whatever the number of posts."
>
> **Usual follow-ups.** What if a user follows millions of accounts: store a ready feed for every user and add each new post to the feeds of the author's followers, which moves the cost from reading to writing. For accounts with a huge number of followers, mix the two: copy their posts into followers' feeds only for small accounts and merge the big accounts at read time. What if the client asks for the next page of ten: keep the heap state, or remember the time stamp of the last post shown and merge only the posts older than it. What if a post can be deleted: mark it and skip marked nodes in the loop. What if the feed has to hold the $m$ newest posts instead of ten: the same loop runs $m$ rounds, so the cost grows with $m \log f$.
>
> **Classic mistakes.** Using the post label as the sort key. Letting a user follow themselves, which duplicates their posts. Pushing a user without posts into the heap. Forgetting to replace the popped post by the older one from the same list. Using a min-heap, which returns the oldest posts first. Looping over all posts in the system for each feed.

<Quiz id="q4" />

## Matching the structure to the operation {#summary}

In both problems the frequent operation named the structure. The snake moves at every call, and a move adds a cell at one end and removes a cell at the other, so a ring buffer queue holds the body and an occupancy array makes the collision test a single read. The feed is read far more often than it is written, and each author's posts are already sorted by time, so a heap of the list heads merges the lists and stops after ten posts. The cost of each operation was stated for every structure, which is the last step of the routine.

A last exercise: change the statement of the snake so that two foods are on the grid at the same time. Find which test in `snake_move` stops working, and decide what to store instead of the index `next`.

<Quiz id="q5" />
