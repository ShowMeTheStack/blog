---
title: "Stacks and Queues 3: Stack with Constant-Time Minimum and Simplifying a File Path"
slug: "stacks-and-queues-problems-3"
date: "2026-12-24"
updated: "2026-12-24"
description: "A stack that returns its smallest value in constant time by storing a running minimum in every cell, and a one-pass stack method that reduces a Unix-style folder path to its shortest form."
tags: [data-structures, algorithms, interview-problems, stacks-and-queues, c]
series: "Data Structures and Algorithms"
series_order: 55
teaches: [lc155-min-stack, lc71-simplify-path]
mentions: [sliding-window-min-max-sum]
prerequisites: [dsa-queues, stacks-and-queues-problems-2]
merged_from: []
---

Two ideas from the stack chapters meet in this chapter. A [stack](/introduction-to-stacks#stack-adt) gives push, pop and top in constant time, and each cell can carry more than its value: a second array next to the values can hold extra information about everything below. The [bracket problems](/stacks-and-queues-problems-1) also showed that a stack suits any task where the newest unfinished item is the first one to deal with, and a step back is a pop. The [queue problems](/stacks-and-queues-problems-2) before this chapter used the same operations in other roles.

The first problem asks for a stack that reports its smallest value in constant time, which uses the extra information per cell. The second reduces a Unix-style folder path to its shortest form, which uses the stack as the record of where we are in the folder tree.

## A stack that knows its minimum {#lc155}

Practise it on LeetCode: 155. Min Stack.

Design a stack of whole numbers with four operations. `push` puts a value on top, `pop` removes the top value and returns it, `top` returns the top value without removing it, and `min` returns the smallest value currently on the stack. All four must take constant time. `pop`, `top` and `min` are called only on a non-empty stack. The program holds at most 100 values (the constant `CAP`), and the values can be any `int`.

Our example pushes 5, 3, 7 and 3, then asks `min`, pops, asks `min`, pops, asks `min`, pops, asks `min` and finally asks `top`. The expected answers are 3, then 3 popped, 3, then 7 popped, 3, then 3 popped, 5, and a top of 5. The value 3 appears twice on purpose, because repeated values are where the simplest ideas fail.

### Brute force {#lc155-brute}

The obvious design is an ordinary array stack in which `min` scans every value and keeps the smallest. `push`, `pop` and `top` take constant time, but `min` reads all $n$ values on the stack, so it costs $\Theta(n)$. A run that pushes $n$ values and asks for the minimum after every push reads $1 + 2 + \dots + n = n(n+1)/2$ values in total. For $n = 10000$ that is 50005000 reads, far more than the 10000 pushes themselves.

<details><summary>Brute force program</summary>

```c title="min_stack_brute.c"
#include <stdio.h>

#define CAP 100

/* Brute force: an ordinary stack; the minimum is found by scanning all values. */
typedef struct {
    int val[CAP];
    int n;
} BStack;

void bs_init(BStack *s)
{
    s->n = 0;
}

void bs_push(BStack *s, int x)
{
    s->val[s->n++] = x;
}

int bs_pop(BStack *s)
{
    return s->val[--s->n];
}

int bs_top(const BStack *s)
{
    return s->val[s->n - 1];
}

int bs_min(const BStack *s)
{
    int i, m = s->val[0];
    for (i = 1; i < s->n; i++)
        if (s->val[i] < m)
            m = s->val[i];
    return m;
}

int main(void)
{
    BStack s;
    bs_init(&s);
    bs_push(&s, 5);
    bs_push(&s, 3);
    bs_push(&s, 7);
    bs_push(&s, 3);
    printf("min %d\n", bs_min(&s));
    printf("pop %d\n", bs_pop(&s));
    printf("min %d\n", bs_min(&s));
    printf("pop %d\n", bs_pop(&s));
    printf("min %d\n", bs_min(&s));
    printf("pop %d\n", bs_pop(&s));
    printf("min %d\n", bs_min(&s));
    printf("top %d\n", bs_top(&s));
    return 0;
}
```

```text output-of="min_stack_brute.c"
min 3
pop 3
min 3
pop 7
min 3
pop 3
min 5
top 5
```

</details>

### The key observation {#lc155-idea}

Try the cheapest improvement first: keep one extra variable `smallest`, updated at every push. After pushing 5, 3, 7 and 3 it holds 3. The first pop removes a 3 and the variable is still right, because another 3 lies below. The second pop removes the 7. The third pop removes the other 3, and now the variable says 3 while the smallest value left is 5. The variable cannot recover the 5, because it forgot it when the 3 arrived, and finding it again needs a scan.

The way out comes from asking what the minimum of a stack depends on. It depends only on the cells from the bottom up to the top, and when the top cell is popped, the remaining cells are exactly the stack as it was one push earlier. So each cell can remember the smallest value from the bottom up to itself. Then `min` is the remembered value of the top cell, and `pop` needs no repair: it throws the cell away together with its remembered value, and the cell below still holds the correct answer for the shorter stack.

A push computes the remembered value from the cell below. If the stack is empty, or the new value is smaller than the remembered value of the cell below, the new value is the minimum. Otherwise the remembered minimum of the cell below carries over. Duplicates need no special case, because every cell stores its own copy.

<Quiz id="q1" />

### The solution in C {#lc155-code}

The program keeps two arrays of the same length. `val[i]` is the value in cell `i`, and `low[i]` is the smallest of `val[0]` to `val[i]`. Only `ms_push` contains any logic. It writes the value, then sets `low[n]` to the new value when the stack is empty or the value is smaller than `low[n - 1]`, and to `low[n - 1]` in every other case. `ms_pop` and `ms_top` are the usual one-line functions, and `ms_min` is the line shown here.

```c id="lc155-core"
int ms_min(const MinStack *s)
{
    return s->low[s->n - 1];
}
```

<details><summary>Full program</summary>

```c title="min_stack.c"
#include <stdio.h>

#define CAP 100

/* A stack that also tells its smallest value in O(1). Next to every value we
   keep low[i], the smallest value among val[0..i]. */
typedef struct {
    int val[CAP];
    int low[CAP];
    int n;
} MinStack;

void ms_init(MinStack *s)
{
    s->n = 0;
}

void ms_push(MinStack *s, int x)
{
    int n = s->n;
    s->val[n] = x;
    if (n == 0 || x < s->low[n - 1])
        s->low[n] = x;
    else
        s->low[n] = s->low[n - 1];
    s->n++;
}

/* ms_pop, ms_top and ms_min need a non-empty stack */
int ms_pop(MinStack *s)
{
    return s->val[--s->n];
}

int ms_top(const MinStack *s)
{
    return s->val[s->n - 1];
}

int ms_min(const MinStack *s)
{
    return s->low[s->n - 1];
}

int main(void)
{
    MinStack s;
    ms_init(&s);
    ms_push(&s, 5);
    ms_push(&s, 3);
    ms_push(&s, 7);
    ms_push(&s, 3);
    printf("min %d\n", ms_min(&s));
    printf("pop %d\n", ms_pop(&s));
    printf("min %d\n", ms_min(&s));
    printf("pop %d\n", ms_pop(&s));
    printf("min %d\n", ms_min(&s));
    printf("pop %d\n", ms_pop(&s));
    printf("min %d\n", ms_min(&s));
    printf("top %d\n", ms_top(&s));
    return 0;
}
```

</details>

```text id="lc155-out" output-of="min_stack.c"
min 3
pop 3
min 3
pop 7
min 3
pop 3
min 5
top 5
```

<SeeLink src="verify/see/min_stack.c" output="lc155-out" label="Step through this in See" />

### Trace on our example {#lc155-trace}

Here is how the two arrays change on our example. After `push 5` the stack has one cell, and `low` is [5]. After `push 3` the new value 3 is smaller than 5, so `low` becomes [5 3]. The push of 7 is larger than the 3 below it, so its cell copies that 3: `low` is [5 3 3]. The second 3 is not smaller than the 3 below, so it also copies it, and `low` is [5 3 3 3]. In all four steps `min` is the last entry of `low`, which is 5 after the first push and 3 after each of the others.

The pops go the other way. The first pop returns the 3 on top and leaves `val` as [5 3 7] and `low` as [5 3 3], so `min` still reads 3. The second pop returns 7 and the minimum is still 3. The third pop returns the second 3 and leaves a single cell, and `min` now reads `low[0]`, which is 5. The 5 was stored at the very first push and has been waiting there since, which is why the single variable could not do this job. The final `top` returns 5 as well.

<details><summary>Trace of the run</summary>

```text id="lc155-trace" output-of="min_stack_trace.c"
push 5   n=1 val=[5] low=[5] min=low[0]=5
push 3   n=2 val=[5 3] low=[5 3] min=low[1]=3
push 7   n=3 val=[5 3 7] low=[5 3 3] min=low[2]=3
push 3   n=4 val=[5 3 7 3] low=[5 3 3 3] min=low[3]=3
pop=3    n=3 val=[5 3 7] low=[5 3 3] min=low[2]=3
pop=7    n=2 val=[5 3] low=[5 3] min=low[1]=3
pop=3    n=1 val=[5] low=[5] min=low[0]=5
```

</details>

### Cost and edge cases {#lc155-cost}

Every operation touches a fixed number of array cells. `push` makes one comparison and two writes, `pop` decrements `n`, and `top` and `min` each read one cell, so all four take $\Theta(1)$ time. The price is memory: there is one extra `int` per cell, so a stack of $n$ values uses $2n$ ints, which is still $\Theta(n)$. The brute force version had the same space but a $\Theta(n)$ `min`.

Edge cases follow from the design. A stack with a single value has that value as its minimum, since `n == 0` takes the first branch of `ms_push`. Equal values are safe, as the repeated 3 shows: pushing 2 three times and popping twice still leaves a minimum of 2. Ascending pushes make `low` equal to the first value in every cell. The extreme values -2147483648 and 2147483647 work, because the program stores values and never computes a difference. An empty stack is excluded by the problem statement, so `ms_pop`, `ms_top` and `ms_min` read cell `n - 1` without checking. At 100 values the arrays are full, and a 101st push would write outside them.

> [!NOTE] Interview corner
> **What to say aloud.**
> - "A scan makes `min` cost $\Theta(n)$."
> - "Every cell stores the minimum of itself and everything below it. A push derives that from the cell below, a pop discards the cell, and `min` reads the top cell. All four operations are constant time and the extra space is one int per cell."
> - Walk the example with the repeated 3 to show that duplicates cause no trouble.
>
> **Follow-up questions.**
> - Can the extra space shrink? Yes: keep a second stack of minima and push a value on it when the value is less than or equal to the current minimum, and pop it when the value popped from the main stack equals its top. The test must be "less than or equal".
> - Can it be done with one stack and one extra variable? Yes, by storing the difference between each value and the minimum at the time and decoding on pop, but that difference can overflow an `int` for extreme values, so a wider type is needed.
> - What about the maximum? A third array with the same idea. The median cannot be done in constant time this way.
>
> **Classic mistakes.**
> - Using one variable `smallest`, which cannot recover the previous minimum after a pop.
> - Pushing on the second stack only when the value is strictly smaller. With two equal values, the second is not recorded, and popping the first one removes the minimum too early.
> - Forgetting that the first push has no cell below it.
> - Storing differences and overflowing.

<Quiz id="q2" />

## Shortest form of a folder path {#lc71}

Practise it on LeetCode: 71. Simplify Path.

A folder path is a text such as `/home//user/./docs/../pics/`. It starts with a slash, and folder names are separated by slashes. The name `.` means the current folder, and the name `..` means one folder up, which at the root stays at the root. Several slashes in a row count as one. Any other name, even `...` or `a.b`, is an ordinary folder name. The task is to write the shortest form of the path: one slash before every name, no `.` or `..` names, no slash at the end, and just `/` when nothing is left. The program supports paths of up to 3000 characters, which hold at most 1500 names, since every name takes at least a slash and one letter.

Our example is `/home//user/./docs/../pics/`. Read in order, the names are `home`, `user`, `.`, `docs`, `..` and `pics`. The `.` changes nothing, the `..` removes `docs`, and the slash at the end is dropped, so the shortest form is `/home/user/pics`.

### Brute force {#lc71-brute}

One way is to rewrite the text with rules until none applies. Two slashes become one slash, `/./` becomes `/`, a `/..` at the very start becomes the root, and `/name/../` becomes `/` for any ordinary name. The program adds a slash at the end first so that every name is followed by a slash, and removes it when it finishes. Each rewrite searches the text from the start and shifts the rest of it left, which costs $\Theta(n)$ for a path of $n$ characters. A path such as `/a/a/a/.../../../..` needs about one rewrite per name, so the whole run is of order $n^2$. The rules are also fiddly to get right at the root.

<details><summary>Brute force program</summary>

```c title="simplify_path_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXP 2000

/* Brute force: rewrite the text with 4 rules until none applies.
   "//" -> "/"; "/./" -> "/"; "/../" at the start -> "/";
   "/name/../" -> "/". A slash is added at the end first so that every
   name is followed by a slash, and taken away at the end. Every rewrite
   scans and shifts the whole text. */
static void cut(char *s, int from, int to)   /* deletes s[from..to) */
{
    memmove(s + from, s + to, strlen(s + to) + 1);
}

int simplify_path_brute(const char *path, char out[])
{
    char *p;
    int n;
    strcpy(out, path);
    strcat(out, "/");
    for (;;) {
        if ((p = strstr(out, "//")) != NULL) {
            cut(out, (int)(p - out), (int)(p - out) + 1);
        } else if ((p = strstr(out, "/./")) != NULL) {
            cut(out, (int)(p - out) + 1, (int)(p - out) + 3);
        } else if ((p = strstr(out, "/../")) != NULL) {
            int at = (int)(p - out), from = at;
            while (from > 0 && out[from - 1] != '/')
                from--;
            cut(out, from > 0 ? from : 1, at + 4);
        } else {
            break;
        }
    }
    n = (int)strlen(out);
    if (n > 1)
        out[--n] = '\0';
    return n;
}

int main(void)
{
    char out[MAXP];
    simplify_path_brute("/home//user/./docs/../pics/", out);
    printf("%s\n", out);
    return 0;
}
```

```text output-of="simplify_path_brute.c"
/home/user/pics
```

</details>

### The key observation {#lc71-idea}

Read the path one name at a time, splitting at the slashes. An ordinary name is kept. The name `.` is ignored. The name `..` throws away the most recently kept name, and "the most recently kept name" is the top of a stack. So the kept names form a stack: push an ordinary name, pop on `..`, and at the end the stack from bottom to top, with a slash before every name, is the answer.

Three details decide the correct answers. A `..` on an empty stack does nothing, because we are already at the root. A name such as `...` or `.hidden` is ordinary, since only the exact names `.` and `..` are special. If the stack ends empty, the answer is the single character `/`.

### The solution in C {#lc71-code}

The stack does not need a separate array of names. The kept names are written straight into the output text `out`, and `n` is its current length. A second array `st` records where each kept name starts in `out`: `st[k]` is the value `n` had just before the `k`-th kept name was written. Popping on `..` is then the single statement `n = st[--top]`, which makes the text after that position count as forgotten.

The helper `next_name` skips any slashes, then finds the end of the name and returns its length, or 0 at the end of the path. Because it skips whole runs of slashes, the main loop never sees an empty name. The loop skips `.`, pops on `..` and otherwise records the start position, writes a slash and copies the name. After the loop, an empty `out` becomes `/`, and the text is closed with a null character.

```c id="lc71-core"
int simplify_path(const char *path, char out[])
{
    int st[MAXD];
    int top = 0, i = 0, n = 0, j, start, l;
    while ((l = next_name(path, &i, &start)) > 0) {
        if (l == 1 && path[start] == '.')
            continue;
        if (l == 2 && path[start] == '.'
                   && path[start + 1] == '.') {
            if (top > 0)
                n = st[--top];
            continue;
        }
        st[top++] = n;
        out[n++] = '/';
        for (j = 0; j < l; j++)
            out[n++] = path[start + j];
    }
    if (n == 0)
        out[n++] = '/';
    out[n] = '\0';
    return n;
}
```

<details><summary>Full program</summary>

```c title="simplify_path.c"
#include <stdio.h>

#define MAXD 1500   /* a path of up to 3000 characters has at most 1500 names */

/* path is an absolute Unix style path: names separated by slashes, where
   "." means the current folder, ".." means one folder up (at the root it
   stays at the root) and several slashes in a row count as one. Writes
   the shortest form into out: one slash before every name, no . or ..,
   and no slash at the end unless the result is the root "/". Returns
   the length of out. The names kept so far live in out itself; st[k] is
   where the k-th kept name starts, so ".." cuts out back to there. */
static int next_name(const char *path, int *i, int *start)
{
    while (path[*i] == '/')
        (*i)++;
    *start = *i;
    while (path[*i] != '\0' && path[*i] != '/')
        (*i)++;
    return *i - *start;
}

int simplify_path(const char *path, char out[])
{
    int st[MAXD];
    int top = 0, i = 0, n = 0, j, start, l;
    while ((l = next_name(path, &i, &start)) > 0) {
        if (l == 1 && path[start] == '.')
            continue;
        if (l == 2 && path[start] == '.'
                   && path[start + 1] == '.') {
            if (top > 0)
                n = st[--top];
            continue;
        }
        st[top++] = n;
        out[n++] = '/';
        for (j = 0; j < l; j++)
            out[n++] = path[start + j];
    }
    if (n == 0)
        out[n++] = '/';
    out[n] = '\0';
    return n;
}

int main(void)
{
    char out[100];
    simplify_path("/home//user/./docs/../pics/", out);
    printf("%s\n", out);
    return 0;
}
```

</details>

```text id="lc71-out" output-of="simplify_path.c"
/home/user/pics
```

<SeeLink src="verify/see/simplify_path.c" output="lc71-out" label="Step through this in See" />

### Trace on our example {#lc71-trace}

The trace prints the position `i` after each name, the name with its length, and then the stack and the output text. The path has 27 characters.

- The first name is `home`, which ends at `i = 5`. It is pushed with `st[0] = 0`, and `out` becomes `/home` with `n = 5`.
- The double slash is skipped inside `next_name`, so the next name is `user`, which ends at `i = 11`. It is pushed with `st[1] = 5`, and `n` grows to 10.
- The name `.` ends at `i = 13`. It has length 1 and is skipped, so nothing changes.
- The name `docs` ends at `i = 18`. It is pushed with `st[2] = 10`, and `out` is `/home/user/docs` with `n = 15`.
- The name `..` ends at `i = 21`. It pops: `n` goes back to `st[2]`, which is 10, so `out` reads `/home/user` again and the stack holds `home` and `user`.
- The name `pics` ends at `i = 26`. It is pushed with `st[2] = 10` again, because the position is reused, and `out` becomes `/home/user/pics` with `n = 15`.
- At `i = 27` no name is left. The result has length 15.

<details><summary>Trace of the run</summary>

```text id="lc71-trace" output-of="simplify_path_trace.c"
path "/home//user/./docs/../pics/"
i=5 name "home" (length 4): a name, push: st[0]=0, then "/" and the name are written
    top=1 n=5 stack=[home] out="/home"
i=11 name "user" (length 4): a name, push: st[1]=5, then "/" and the name are written
    top=2 n=10 stack=[home user] out="/home/user"
i=13 name "." (length 1): current folder, skip
    top=2 n=10 stack=[home user] out="/home/user"
i=18 name "docs" (length 4): a name, push: st[2]=10, then "/" and the name are written
    top=3 n=15 stack=[home user docs] out="/home/user/docs"
i=21 name ".." (length 2): one folder up, pop: n goes back to st[2]=10
    top=2 n=10 stack=[home user] out="/home/user"
i=26 name "pics" (length 4): a name, push: st[2]=10, then "/" and the name are written
    top=3 n=15 stack=[home user pics] out="/home/user/pics"
end of path at i=27
result "/home/user/pics" length 15
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc71-cost}

The index `i` only moves forward, so over the whole run `next_name` reads each of the $n$ characters of the path once. Every name is pushed at most once and popped at most once, and a push copies the name's characters once. The total work is therefore $\Theta(n)$, compared with the order $n^2$ of the rewriting method. The space is $\Theta(n)$ for the output text plus one integer per kept name for `st`.

Edge cases to test are the following.
- `/` has no names and gives `/`.
- `/../` has a `..` at the root, which pops nothing, and gives `/`.
- `/home/` gives `/home`, because the slash at the end is dropped.
- `/x/y/z/../../../..` removes all three names and then the fourth `..` at the root does nothing, so the answer is `/`.
- `/a/./b/../../c/` gives `/c`, since the `.` is skipped before the two `..` pops.
- `/...` gives `/...`, and `/.hidden/..a/` gives `/.hidden/..a`, because those names are ordinary.
- Many slashes in a row, as in `/a//b////c/d//././/..`, give `/a/b/c`.

> [!NOTE] Interview corner
> **What to say aloud.**
> - "Rewriting the text with rules until nothing changes costs order $n^2$, and the rules are easy to get wrong."
> - "Split at the slashes. Push an ordinary name, skip `.`, pop on `..`, and read the stack from bottom to top for the answer."
> - "A `..` at the root pops nothing, `...` is an ordinary name, and an empty stack prints `/`. One pass, $\Theta(n)$." Then walk the example.
>
> **Follow-up questions.**
> - A relative path that does not start with a slash? A `..` on an empty stack must then be kept, so the answer can start with `../..`.
> - Paths with backslashes or drive letters? The same stack with a different separator and a prefix.
> - Symbolic links, or folders that do not exist? A text-only method cannot know. That needs the file system.
> - Without the `st` array? On `..`, scan `out` backwards to the previous slash. This is still linear, because each character is written once and erased once.
>
> **Classic mistakes.**
> - Treating `...` or `..a` as special because they start with dots.
> - Forgetting that `..` at the root does nothing.
> - Leaving a slash at the end, or printing an empty string instead of `/`.

<Quiz id="q4" />

## Two ideas to carry forward {#carry-forward}

Both problems turn a question about "everything so far" into a stack in which each cell or step looks back only one place. In the minimum stack, each cell remembers the answer for everything below it, so pop is free. In the path problem, the stack holds the folders we are inside, so `..` is a pop and an ordinary name is a push.

A habit worth keeping from the first problem is to test an idea on repeated values before trusting it. The one-variable minimum and the second stack with a strict comparison both look right until the same value arrives twice. For the second problem, write down the odd inputs before coding: `/`, a `..` at the root, `...`, and a path that ends in a slash.

<Quiz id="q5" />
