---
title: "Stacks and Queues, Round 2, 6: Function Run Times from Logs and Decoding Nested Repeats"
slug: "stacks-and-queues-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two stack problems where each cell remembers a little more than a value: finding how long each function ran by itself from a start and end log, and expanding a nested repeat pattern such as 2[a2[bc]]d."
tags: [data-structures, algorithms, interview-problems, stacks-and-queues, c]
series: "Data Structures and Algorithms"
series_order: 228
teaches: [lc636-exclusive-time-of-functions, lc394-decode-string]
mentions: [deque-adt, circular-array-deque, input-restricted-deque, output-restricted-deque]
prerequisites: [dsa-queues, stacks-and-queues-problems-5]
merged_from: []
---

A [stack](/introduction-to-stacks#stack-adt) keeps the newest unfinished thing on top, so the thing that began last is the first one to finish. The [previous chapter](/stacks-and-queues-problems-5) stored a number in each cell: a run length in [the problem about equal letters](/stacks-and-queues-problems-5#lc1209) and a rock in [the problem about colliding rocks](/stacks-and-queues-problems-5#lc735). Here each cell remembers something about the moment it was pushed. [Brackets](/introduction-to-stacks#balanced-brackets) and the [call stack](/introduction-to-stacks#more-uses) are the two usual pictures of this idea, and both problems below are variations of them.

The first problem reads a log of function starts and ends and asks how long each function ran on its own. The stack holds the functions that have started and not yet ended, and one extra number says since when the top function has been running. The second problem expands a code such as `2[a2[bc]]d` into text. The stack holds the open brackets, and each cell records where its text began in the output and how often the text must be repeated. In both problems the work happens when the matching end arrives: the top cell is popped and settled.

## Each function's own run time {#lc636}

Practise it on LeetCode: 636. Exclusive Time of Functions.

One processor runs `n` functions, numbered from 0 up, and only one of them runs at any moment. A log has one line per event, in time order, written `id:start:t` or `id:end:t`. A start happens at the beginning of time unit `t` and an end at the end of time unit `t`. A function that starts at 4 and ends at 6 therefore ran during the three units 4, 5 and 6. A running function may call another function, which starts later and ends earlier, so the calls nest like the frames of the call stack, and a function may even call itself. The task is to find, for every function, how many time units it ran by itself, which leaves out the time spent inside the functions it called. The processor may be idle between two top-level calls.

Our example has 3 functions and six log lines: `0:start:0`, `1:start:3`, `2:start:4`, `2:end:6`, `1:end:7`, `0:end:9`. Function 0 runs units 0, 1 and 2 and then calls function 1. Function 1 runs unit 3 and calls function 2. Function 2 runs units 4, 5 and 6 and ends. Function 1 runs unit 7 and ends, and function 0 runs units 8 and 9 and ends. The own times are 5 for function 0, 2 for function 1 and 3 for function 2. They add up to 10, which is the whole span from unit 0 to unit 9.

### Brute force {#lc636-brute}

The direct way goes through time one unit at a time. For each unit `u` from 0 to the last end, replay the whole log from its first line to find who is on the processor: a function that started at or before `u` is running, one that ended before `u` is finished, and the most recently started function that is still running owns the unit. That function gets 1 unit.

The answer is correct, and the cost is the last time `T` multiplied by the number of log lines `m`, which is $O(Tm)$. On our example it replays 6 lines for each of the 10 units, 60 line reads in all. The log has only a few thousand lines in the usual problem statements, while the times may reach a billion, so a loop over every time unit is far too slow. The cost depends on the size of the time values, although the answer depends only on the log lines.

<details><summary>Brute force program</summary>

```c title="exclusive_time_brute.c"
#include <stdio.h>

#define MAXF 100

static void read_log(const char *log, int *id, int *is_start, int *t)
{
    const char *p = log;

    *id = 0;
    while (*p != ':')
        *id = *id * 10 + (*p++ - '0');
    p++;
    *is_start = (*p == 's');
    while (*p != ':')
        p++;
    p++;
    *t = 0;
    while (*p != '\0')
        *t = *t * 10 + (*p++ - '0');
}

/* Brute force: for every time unit u from 0 to the last end, replay
   the whole log from the beginning to find out who is running at u
   (a start at or before u is running, an end before u is finished;
   the most recent one still running is on the processor) and give
   that function 1 unit. Cost: last time T times m log lines, O(T m). */
void exclusive_time_brute(int n, const char *logs[], int m, int time[])
{
    int st[MAXF];
    int top, u, last = 0, i, id, is_start, t;

    for (i = 0; i < n; i++)
        time[i] = 0;
    for (i = 0; i < m; i++) {
        read_log(logs[i], &id, &is_start, &t);
        if (t > last)
            last = t;
    }
    for (u = 0; u <= last; u++) {
        top = 0;
        for (i = 0; i < m; i++) {
            read_log(logs[i], &id, &is_start, &t);
            if (is_start && t <= u)
                st[top++] = id;
            else if (!is_start && t < u)
                top--;
        }
        if (top > 0)
            time[st[top - 1]]++;
    }
}

int main(void)
{
    const char *logs[] = {"0:start:0", "1:start:3", "2:start:4",
                          "2:end:6", "1:end:7", "0:end:9"};
    int time[3], i;

    exclusive_time_brute(3, logs, 6, time);
    for (i = 0; i < 3; i++)
        printf("function %d: %d\n", i, time[i]);
    return 0;
}
```

```text output-of="exclusive_time_brute.c"
function 0: 5
function 1: 2
function 2: 3
```

</details>

### The key observation {#lc636-idea}

The time values are large, but only the log lines matter, and each line changes who is running. Walk through the log once. Keep a stack of the functions that have started and not yet ended, and one clock `prev`, the unit from which the top function has been running without interruption.

At a start at time `t`, the top function ran from `prev` up to unit `t - 1`, so it is charged `t - prev` units. The new function is pushed, and `prev` becomes `t`. At an end at time `t`, the top function ran from `prev` up to and including unit `t`, so it is charged `t - prev + 1` units and popped. The function below it resumes at the next unit, so `prev` becomes `t + 1`.

The two formulas differ by one unit because a start is at the beginning of its time unit and an end is at the end of its time unit. Every line is handled with a few operations, so the work is proportional to the number of lines and does not depend on the time values.

### The solution in C {#lc636-code}

The function `exclusive_time` below does exactly this. The helper `parse`, which is in the full program, turns a line such as `1:start:3` into the three values `id`, `is_start` and `t`. Before the loop, every answer is set to zero. In the loop, a start line first charges the function on top of the stack, if there is one, for the units it ran before the newcomer arrived, then pushes the new id and sets the clock. An end line pops the top id and charges it in one statement, and moves the clock one unit past the end.

```c id="lc636-core"
/* n functions (ids 0..n-1) run on 1 processor; the m log lines are in
   time order and calls nest like a stack. Puts into time[id] the
   number of time units function id ran by itself (time spent inside
   the functions it called is not counted). */
void exclusive_time(int n, const char *logs[], int m, int time[])
{
    int st[MAXF];
    int top = 0, prev = 0, i, id, is_start, t;

    for (i = 0; i < n; i++)
        time[i] = 0;
    for (i = 0; i < m; i++) {
        parse(logs[i], &id, &is_start, &t);
        if (is_start) {
            if (top > 0)
                time[st[top - 1]] += t - prev;
            st[top++] = id;
            prev = t;
        } else {
            time[st[--top]] += t - prev + 1;
            prev = t + 1;
        }
    }
}
```

<details><summary>Full program</summary>

```c title="exclusive_time.c"
#include <stdio.h>

#define MAXF 100

/* One log line is "id:start:t" or "id:end:t". A start happens at the
   beginning of time unit t, an end at the end of time unit t. */
static void parse(const char *log, int *id, int *is_start, int *t)
{
    const char *p = log;

    *id = 0;
    while (*p != ':')
        *id = *id * 10 + (*p++ - '0');
    p++;
    *is_start = (*p == 's');
    while (*p != ':')
        p++;
    p++;
    *t = 0;
    while (*p != '\0')
        *t = *t * 10 + (*p++ - '0');
}

/* n functions (ids 0..n-1) run on 1 processor; the m log lines are in
   time order and calls nest like a stack. Puts into time[id] the
   number of time units function id ran by itself (time spent inside
   the functions it called is not counted). */
void exclusive_time(int n, const char *logs[], int m, int time[])
{
    int st[MAXF];
    int top = 0, prev = 0, i, id, is_start, t;

    for (i = 0; i < n; i++)
        time[i] = 0;
    for (i = 0; i < m; i++) {
        parse(logs[i], &id, &is_start, &t);
        if (is_start) {
            if (top > 0)
                time[st[top - 1]] += t - prev;
            st[top++] = id;
            prev = t;
        } else {
            time[st[--top]] += t - prev + 1;
            prev = t + 1;
        }
    }
}

int main(void)
{
    const char *logs[] = {"0:start:0", "1:start:3", "2:start:4",
                          "2:end:6", "1:end:7", "0:end:9"};
    int time[3], i;

    exclusive_time(3, logs, 6, time);
    for (i = 0; i < 3; i++)
        printf("function %d: %d\n", i, time[i]);
    return 0;
}
```

</details>

```text id="lc636-out" output-of="exclusive_time.c"
function 0: 5
function 1: 2
function 2: 3
```

<SeeLink src="verify/see/exclusive_time.c" output="lc636-out" label="Step through this in See" />

### Trace on our example {#lc636-trace}

The trace prints the stack, the answers and the clock after every log line. The stack is written bottom first.

Line 0, `0:start:0`: the stack is empty, so nobody is charged. Function 0 is pushed and the clock is at 0.

Line 1, `1:start:3`: the top is function 0, which has run since the clock value 0, so it ran units 0, 1 and 2. That is 3 - 0 = 3 units. Function 1 is pushed and the clock moves to 3.

Line 2, `2:start:4`: the top is function 1, running since 3, which covers only unit 3. It is charged 4 - 3 = 1 unit. Function 2 is pushed and the clock is 4. The answers are now 3, 1 and 0.

Line 3, `2:end:6`: the top is function 2, which ran units 4, 5 and 6. It is charged 6 - 4 + 1 = 3 units and popped, and the clock becomes 7.

Line 4, `1:end:7`: function 1 is on top again and resumed at unit 7. It ran just that unit, so it is charged 7 - 7 + 1 = 1 unit, which makes 2 for function 1 in all. The clock becomes 8.

Line 5, `0:end:9`: function 0 resumed at unit 8 and ran units 8 and 9. It is charged 9 - 8 + 1 = 2 units, which makes 5 in all. The stack is empty and the answers are 5, 2 and 3, as in the program output.

<details><summary>Trace of the run</summary>

```text id="lc636-trace" output-of="exclusive_time_trace.c"
i=0 "0:start:0": id=0 start t=0
    nothing was running, nobody is charged
    push 0, prev=0
    top=1 stack=[0] time=[0 0 0]
i=1 "1:start:3": id=1 start t=3
    the top, function 0, ran units 0..2: time[0] += 3 - 0 = 3
    push 1, prev=3
    top=2 stack=[0 1] time=[3 0 0]
i=2 "2:start:4": id=2 start t=4
    the top, function 1, ran units 3..3: time[1] += 4 - 3 = 1
    push 2, prev=4
    top=3 stack=[0 1 2] time=[3 1 0]
i=3 "2:end:6": id=2 end t=6
    the top, function 2, ran units 4..6: time[2] += 6 - 4 + 1 = 3, pop
    prev=7
    top=2 stack=[0 1] time=[3 1 3]
i=4 "1:end:7": id=1 end t=7
    the top, function 1, ran units 7..7: time[1] += 7 - 7 + 1 = 1, pop
    prev=8
    top=1 stack=[0] time=[3 2 3]
i=5 "0:end:9": id=0 end t=9
    the top, function 0, ran units 8..9: time[0] += 9 - 8 + 1 = 2, pop
    prev=10
    top=0 stack=[] time=[5 2 3]
result: time=[5 2 3]
```

</details>

### Cost and edge cases {#lc636-cost}

Each log line costs one parse of a few characters, at most one stack operation and one addition, so the whole run takes $O(m)$ time for $m$ lines, whatever the time values are. On our example that is 6 line visits where the brute force made 60. The stack holds the ids of the functions that have started and not ended. Every id on it needs a start line, and the functions below the top also need an end line later, so it never holds more than $m/2$ ids at once, and the extra space is $O(m)$ besides the `n` answers.

Edge cases:

- A single call that lasts one unit, `0:start:0` then `0:end:0`, gives 1. The `+ 1` at the end is what makes it 1 and not 0.
- A function that calls itself, `0:start:0`, `0:start:2`, `0:end:5`, `0:end:6`, charges both calls to the same cell. The inner call runs units 2 to 5 and the outer call runs units 0, 1 and 6, so the total is 7.
- An idle gap needs no special code. For `0:start:0`, `0:end:1`, `1:start:4`, `1:end:5` each function gets 2, and units 2 and 3 are charged to nobody, because the clock is simply reset at the next start with an empty stack.
- A child that starts and ends within one unit, as in `0:start:0`, `1:start:1`, `1:end:1`, `0:end:2`, takes 1 unit and leaves 2 for function 0.
- Ids and times with several digits, such as `12:start:100`, `3:start:120`, `3:end:129`, `12:end:130`, are handled by the digit loops in `parse`. Function 3 gets 10 units and function 12 gets 21.

The code assumes that the log is in time order and well formed, and that at most `MAXF` calls are open at the same time.

> [!NOTE] Interview corner
> **What to say aloud.** Replaying the log for every time unit costs time proportional to the largest time value times the log length, which is too slow when times are large. One pass is enough with a stack of the running ids and a clock `prev`. At a start at `t`, charge `t - prev` to the top, push the new id and set `prev = t`. At an end at `t`, charge `t - prev + 1` to the top, pop it and set `prev = t + 1`. The extra 1 comes from the end happening at the end of its time unit. The cost is linear in the number of log lines.
>
> **Follow-ups.** For the inclusive time of each function, which counts the callees too, keep the start time in each stack cell and add `end - start + 1` at every end. For the idle time of the processor, add `t - prev` at every start that finds the stack empty. Recursive calls need no change, because every call charges the same cell. For a log that may be corrupt, sort it by time first, and report an error when the popped id differs from the id on the end line or when the stack is empty at an end.
>
> **Classic mistakes.** Leaving out the `+ 1` at an end, or adding it at a start as well. Setting `prev = t` after an end, which charges the resumed function one unit too many. Charging the newly started function instead of the one that was running before it. Reading only a single digit for the id or the time. Using the time values as array indices, which fails when times are large; the stack holds ids only.

<Quiz id="q1" />
<Quiz id="q2" />

## Expand a repeat pattern {#lc394}

Practise it on LeetCode: 394. Decode String.

A code string consists of lowercase letters, digits and the brackets `[` and `]`. A group `k[text]` stands for the text repeated `k` times. The count `k` is a whole number of 1 or more with any number of digits, and groups may sit inside other groups. Digits appear only as counts in front of a `[`. The task is to write the fully expanded text into an output buffer and return its length.

Our example is `2[a2[bc]]d`. The inner group `2[bc]` gives `bcbc`, so the text of the outer group is `abcbc`. Repeated twice it gives `abcbcabcbc`, and the final letter `d` follows. The expansion is `abcbcabcbcd`, which has 11 characters.

### Brute force {#lc394-brute}

The direct solution follows the grammar with recursion. A function `expand` reads letters and groups up to the next `]` or the end of the string. When it meets a count, it reads the count, calls itself to expand the inside of the brackets into a fresh temporary string, and appends that string `k` times with `strcat`.

The answer is correct, and the text is copied again at every level of nesting. Every `strcat` also walks over the whole result built so far to find its end. The total work therefore grows like the output length multiplied by the nesting depth, and worse when counts are large, because the result is scanned again for each of the `k` appends.

<details><summary>Brute force program</summary>

```c title="decode_brute.c"
#include <stdio.h>
#include <string.h>

#define MAXOUT 5000

/* Brute force: recursive descent. expand() reads letters and groups up to the
   next ']' or the end, building the text in a fresh buffer; a group is expanded
   into its own buffer and appended k times with strcat. */
static void expand(const char *s, int *p, char res[])
{
    int len = 0;
    res[0] = '\0';
    while (s[*p] != '\0' && s[*p] != ']') {
        if (s[*p] >= '0' && s[*p] <= '9') {
            char inner[MAXOUT];
            int k = 0, r;
            while (s[*p] >= '0' && s[*p] <= '9')
                k = k * 10 + (s[(*p)++] - '0');
            (*p)++;
            expand(s, p, inner);
            (*p)++;
            for (r = 0; r < k; r++)
                strcat(res, inner);
            len = (int)strlen(res);
        } else {
            res[len++] = s[(*p)++];
            res[len] = '\0';
        }
    }
}

int decode_brute(const char *s, char out[])
{
    int p = 0;
    expand(s, &p, out);
    return (int)strlen(out);
}

int main(void)
{
    char out[200];
    decode_brute("2[a2[bc]]d", out);
    printf("%s\n", out);
    return 0;
}
```

```text output-of="decode_brute.c"
abcbcabcbcd
```

</details>

### The key observation {#lc394-idea}

A `]` always closes the most recent `[` that is still open, so the open brackets form a stack. The text of a group is the part of the output that was written after its `[`. When a `[` arrives, the output has some length at that moment, and that number is where the group's text begins. So the program pushes two numbers: the current output length and the repeat count read just before the bracket.

When the matching `]` arrives, the program pops both numbers. The group's text already stands once at the end of the output, from the saved position up to the current length. It is copied `k - 1` more times, one after the other. There is one output buffer, no recursion and no temporary string.

Counts with several digits are built as the digits come: `k = k * 10 + digit`. After the count has been pushed at the `[`, `k` is reset to 0 for the next group.

### The solution in C {#lc394-code}

The function `decode` keeps the stack in two parallel arrays, `start` and `rep`, with `top` as the number of open groups. The variable `len` is the length of the output so far, and `k` is the count being read. The first part of the loop handles a digit, which extends `k`, and an opening bracket, which pushes the position and the count and then resets `k`.

```c id="lc394-core"
/* s is a valid code: letters, and k[text] meaning the text repeated k times.
   k is 1 or more, may have several digits, and groups may nest.
   Writes the expanded text to out (big enough), returns its length. */
int decode(const char *s, char out[])
{
    int start[MAXD], rep[MAXD];
    int top = 0, len = 0, k = 0, i;
    for (i = 0; s[i] != '\0'; i++) {
        char c = s[i];
        if (c >= '0' && c <= '9') {
            k = k * 10 + (c - '0');
        } else if (c == '[') {
            start[top] = len;
            rep[top] = k;
            top++;
            k = 0;
```

The rest of the loop handles the closing bracket and the letters. At a `]` the program pops the saved position, measures the group's text as `len - from` characters, and appends copies of it with an inner double loop. The loop for `r` starts at 1, because one copy of the text is already in the buffer. A letter is appended to the output.

```c id="lc394-core-2"
        } else if (c == ']') {
            int from = start[--top];
            int seg = len - from;
            int r, j;
            for (r = 1; r < rep[top]; r++)
                for (j = 0; j < seg; j++)
                    out[len++] = out[from + j];
        } else {
            out[len++] = c;
        }
    }
    out[len] = '\0';
    return len;
}
```

<details><summary>Full program</summary>

```c title="decode.c"
#include <stdio.h>
#include <string.h>

#define MAXD 100

/* s is a valid code: letters, and k[text] meaning the text repeated k times.
   k is 1 or more, may have several digits, and groups may nest.
   Writes the expanded text to out (big enough), returns its length. */
int decode(const char *s, char out[])
{
    int start[MAXD], rep[MAXD];
    int top = 0, len = 0, k = 0, i;
    for (i = 0; s[i] != '\0'; i++) {
        char c = s[i];
        if (c >= '0' && c <= '9') {
            k = k * 10 + (c - '0');
        } else if (c == '[') {
            start[top] = len;
            rep[top] = k;
            top++;
            k = 0;
        } else if (c == ']') {
            int from = start[--top];
            int seg = len - from;
            int r, j;
            for (r = 1; r < rep[top]; r++)
                for (j = 0; j < seg; j++)
                    out[len++] = out[from + j];
        } else {
            out[len++] = c;
        }
    }
    out[len] = '\0';
    return len;
}

int main(void)
{
    char out[200];
    decode("2[a2[bc]]d", out);
    printf("%s\n", out);
    return 0;
}
```

</details>

```text id="lc394-out" output-of="decode.c"
abcbcabcbcd
```

<SeeLink src="verify/see/decode.c" output="lc394-out" label="Step through this in See" />

### Trace on our example {#lc394-trace}

The trace shows the state after each character of `2[a2[bc]]d`. The stack is written as pairs of the saved output position and the repeat count.

- Character 0 is the digit `2`, so `k` becomes 2. Nothing has been written.
- Character 1 is `[`. The pair (0, 2) is pushed, because the group's text starts at output position 0 and repeats 2 times, and `k` goes back to 0.
- Character 2 is the letter `a`, and the output is `a`.
- Character 3 is the digit `2`, so `k` is 2 again.
- Character 4 is `[`. The pair (1, 2) is pushed, since the inner group starts at output position 1. The stack now holds 2 pairs.
- Characters 5 and 6 are the letters `b` and `c`, and the output is `abc` with length 3.
- Character 7 is `]`. The pair (1, 2) is popped. The segment from position 1 to position 3 is `bc`, which has 2 characters, and it is copied 1 more time. The output is `abcbc`, with length 5.
- Character 8 is `]`. The pair (0, 2) is popped. The segment from position 0 to position 5 is `abcbc`, and one more copy makes the output `abcbcabcbc`, with length 10.
- Character 9 is the letter `d`, giving `abcbcabcbcd` and the length 11.

<details><summary>Trace of the run</summary>

```text id="lc394-trace" output-of="decode_trace.c"
i=0 c=2 digit: k=2
    len=0 k=2 top=0 stack=[] out=""
i=1 c=[ open: push start=0 rep=2, k=0
    len=0 k=0 top=1 stack=[(0,2)] out=""
i=2 c=a letter: append
    len=1 k=0 top=1 stack=[(0,2)] out="a"
i=3 c=2 digit: k=2
    len=1 k=2 top=1 stack=[(0,2)] out="a"
i=4 c=[ open: push start=1 rep=2, k=0
    len=1 k=0 top=2 stack=[(0,2) (1,2)] out="a"
i=5 c=b letter: append
    len=2 k=0 top=2 stack=[(0,2) (1,2)] out="ab"
i=6 c=c letter: append
    len=3 k=0 top=2 stack=[(0,2) (1,2)] out="abc"
i=7 c=] close: pop start=1 rep=2, segment out[1..3) of 2 chars, copy 1 more time(s)
    len=5 k=0 top=1 stack=[(0,2)] out="abcbc"
i=8 c=] close: pop start=0 rep=2, segment out[0..5) of 5 chars, copy 1 more time(s)
    len=10 k=0 top=0 stack=[] out="abcbcabcbc"
i=9 c=d letter: append
    len=11 k=0 top=0 stack=[] out="abcbcabcbcd"
result "abcbcabcbcd" length 11
```

</details>

### Cost and edge cases {#lc394-cost}

Every output character is written exactly once. A copy only appends new characters and nothing is rewritten, and every character of the code is read once. A `[` is pushed once and a `]` is popped once. The time is therefore $O(n + L)$ for a code of length $n$ and an output of length $L$. The extra space is the stack, which is as deep as the deepest nesting, besides the output buffer of $L + 1$ characters. The output can be much longer than the code. The 16-character code `100[100[100[a]]]` expands to 1000000 characters, so the caller has to provide a buffer large enough for the answer.

Edge cases:

- A code without brackets, such as `abc`, is copied unchanged.
- A count of 1, as in `1[x]`, gives `x`, because the loop `for r = 1` runs zero times.
- A count with several digits, as in `12[ab]`, needs the rule `k = k * 10 + digit`. A program that reads one digit gives the wrong answer.
- Deep nesting, such as `2[2[2[2[a]]]]`, gives 16 letters `a`.
- Letters before, between and after groups, as in `a2[b2[c2[d]]]e` or `2[ab]3[c]`, work because the position saved at each `[` marks only the start of that group.

The code assumes a valid input: the brackets match, every `[` has a count in front and the nesting is less than `MAXD`.

> [!NOTE] Interview corner
> **What to say aloud.** The simple version is a recursion that builds a temporary string at each level and copies it again. A `]` closes the most recent `[`, so a stack is natural. The text of a group is the tail of the output since its `[`, so each `[` pushes the current output length and the repeat count. At the `]`, pop both and copy the tail `k - 1` more times. Digits build the count with `k = k * 10 + digit`. The time is proportional to the output length.
>
> **Follow-ups.** If the output could be too large for memory, first compute its length with a stack of lengths, or generate the characters lazily. A count of 0 or digits inside the text change the grammar, so ask about them. The recursive solution is the brute force of this chapter, and the explicit stack replaces its recursion stack. The reverse task, which produces a code from a text, is run-length encoding and is a different problem. Evaluating an arithmetic expression with brackets uses the same idea of a stack that remembers what was waiting.
>
> **Classic mistakes.** Reading only a single-digit count, so that `12[ab]` breaks. Forgetting to reset `k` after the `[`. Copying `k` times instead of `k - 1`, which leaves one copy too many. Saving the position of the `[` in the input string instead of the output length. Building the answer with `strcat`, which scans the whole string again for every append, or letting the buffer overflow.

<Quiz id="q3" />
<Quiz id="q4" />

## What the stack remembered {#remembered}

In both problems the stack held things that were waiting, and each waiting thing carried a small memory. In the function log, each running function waited for its callee to finish, and the clock `prev` recorded when the top had last resumed. In the repeat pattern, each open bracket waited for its `]`, and its cell recorded where its text began and how many copies were needed. When the end arrived, the top cell was popped and its work was settled in one step: some time units were charged, or some text was copied.

As practice, extend the first function so that it also returns the inclusive time of every function, which includes the time spent inside its callees. Then change the second function so that it only computes the length of the expansion, using a stack of lengths and no output buffer.

<Quiz id="q5" />
