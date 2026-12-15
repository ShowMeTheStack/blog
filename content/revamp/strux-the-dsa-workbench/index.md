---
title: "Watching Algorithms Run: Using the Strux Workbench"
slug: "strux-the-dsa-workbench"
date: "2026-12-14"
updated: "2026-12-14"
description: "Strux is a browser workbench that animates data structures and algorithms by running real C programs one line at a time. This chapter shows how to choose the data, read the stage, the counters and the pictures of memory and calls, and use predictions, Compare, Courses, the graph editor and Open in See next to the chapters."
tags: [data-structures, algorithms, strux, visualization, c, bubble-sort, linked-list, merge-sort, breadth-first-search]
series: "dsa"
series_order: 2
teaches: [strux-workbench, strux-stage-and-narration, strux-counters, strux-memory-and-calls-tabs, strux-predictions-and-quiz, strux-compare-and-courses, strux-graph-editor, strux-open-in-see]
mentions: [bubble-sort, early-exit-flag, inversions, swaps-equal-inversions, insertion-sort, reverse-iterative-and-recursive, merge-sort, bfs, adjacency-matrix, see-workbench]
prerequisites: [why-and-what-of-dsa, see-the-c-workbench]
merged_from: []
---

[The first chapter](/why-and-what-of-dsa) compared two ways of searching a sorted array by counting the work each one does. For the rest of the series you will want to watch an algorithm run on numbers you choose, stop it at any line, and see what every array cell and every pointer holds at that moment.

Strux is a workbench in the web browser, written by the author of this series, that does exactly that. This chapter walks through its parts with four small examples that later chapters treat properly: a bubble sort, the reversal of a linked list, a merge sort and a breadth-first search of a graph. You do not need to understand these algorithms yet. The aim here is to learn where to look.

**Prerequisites:** [Why Learn Data Structures and Algorithms?](/why-and-what-of-dsa), and [See, the C workbench](/see-the-c-workbench) for the memory picture that Strux reuses.

## Strux in one page {#what-strux-is}

Open https://strux.jyotiprakash.org in a desktop browser, a tablet or a phone. Strux is one web page, with nothing to install and no account. Nothing you type is sent anywhere: your data, settings and progress stay in the browser's own storage.

Every animation in Strux is a real C program. A topic is one operation, such as a bubble sort, the deletion of a key from a binary search tree or Dijkstra's algorithm, written as a C89 function. Strux compiles the program with the compiler of [See](/see-the-c-workbench#what-see-is) and runs it on See's simulated 32-bit machine. After every line of the topic's function it takes a snapshot: the line that ran, the variables, the call stack and the heap. Each topic has its own scene, which turns a snapshot into a picture and a sentence. So a node on the screen is a block that `malloc` returned, an arrow is the address stored in a `next` field, and a value that moves on the screen moved in the program's memory.

Strux is read-only on purpose: you choose the data and watch. To change a program, the **Open in See** button carries it to See, as the section [Open in See](#open-in-see) explains.

There are 175 topics in 35 families, and the families form 10 groups: arrays, linked lists, stacks and queues, searching, sorting, hashing, trees, balanced trees, heaps and tries, and graphs. The bar along the top leads to **Topics**, the catalogue, with a search box and a check mark beside every topic you have played to the end, to **Courses**, guided paths through the topics, and to **Compare**, two topics side by side. At its right end are a projector button, which enlarges the type for a classroom, the light or dark theme, and a help menu with the keyboard shortcuts and the Settings.

Inputs are kept small so that every label stays readable: at most 12 numbers to sort, 15 keys in a tree, 10 vertices in a graph and 8 nodes in a list, each value a whole number from -999 to 999, and from 1 to 99 in most sorts, so that the bars fit. Every topic page has the layout of Figure 1. On a phone the code and memory panels move under the stage.

![A topic page drawn as a diagram. At the top, the input box holding 5 3 8 4 2, the Run button and a row of preset buttons. Below it the stage card: five bars for 3, 5, 8, 4, 2 with the pair 8 and 4 highlighted, the narration "Line 17: Is 8 > 4? Yes: the bigger one is on the left, so they swap.", and the controls with the step number 11 / 54. Below the stage the side card: the tabs Code, Memory, Calls and Output, a few lines of code with the comparison line lit, and the counters 3 comparisons and 1 swaps.](figures/topic-page.svg)

*Figure 1. The parts of a topic page, at step 11 of the bubble sort used in the next sections.*

## Choosing the data {#data-and-presets}

The row above the stage holds the topic's inputs. A sorting topic has one box, The numbers, where you type values separated by spaces or commas. A tree topic takes the keys to insert, in order, and a graph topic takes the number of vertices, the edges and usually a start vertex. Press **Run**, or Enter in a box, and Strux runs the program on the new data and starts again at the first step.

Under the boxes is a row of presets, one button for each case that matters for the topic. Bubble sort has Mixed, Already sorted, Reverse sorted, Small value last and Two; a list topic has an empty list and a single node; a search has a key that is not there. Presets are the quickest way to try edge cases: run one operation on an empty list, on a list of one node and on a list of four, and compare what the pointers do.

Strux checks every input before it runs and refuses a bad one with a plain message under the boxes, for example "The numbers: at most 12 values, so the picture stays readable" for 13 numbers, or "Start at: a vertex from 0 to 5" for a start vertex 6 in a graph of 6 vertices. The last data you ran in a topic is kept in the browser, and the topic opens with it next time.

## The stage, the narration and the timeline {#stage}

The stage in the middle draws the data the way the topic needs it: bars for an array being sorted, boxes and arrows for a list, a tree, a graph with its queue beside it. Under the stage, one sentence says what the current step did, with the actual values, for example "Is 8 > 4? Yes: the bigger one is on the left, so they swap." In front of the sentence is the line of the program that just ran, such as Line 17; the first step is labelled Start and the last one Finished.

One step is one line of the topic's function. Between two steps the stage moves every item from where it was to where it is now, so two values that swap cross over, a pointer that changes swings round, and a freed node falls away.

The controls under the narration are, from left to right: back to the first step, one step back, play or pause, one step forward, the timeline, the step number, the speed, and a button that gives the stage more room. Drag the timeline to jump to any step; small ticks on it mark the key moments of the run, among them the steps where Strux will stop to ask you a question. The stage zooms with its own + and − buttons, with a pinch, or with Ctrl and the mouse wheel, and you can drag it to look around. The keyboard does the same work:

| Key | Does |
|---|---|
| Space or K | play or pause |
| → or L | one step forward |
| ← or J | one step back |
| Home, End | the first or the last step |
| R | back to the first step, and play |
| Enter in an input box | run with that data |

![Strux's stage card for the reversal of the list 10, 20, 30, 40. The nodes 10 and 20 have their arrows turned back, 10 to NULL and 20 to 10, with the note "already reversed: 2 nodes". The labels prev, curr and next sit under 20, 30 and 40. The narration under the stage reads "LINE 42. Before turning curr's arrow, remember where it went: next = 40. Without this, the rest of the list would be lost." The controls below show step 15 / 26.](figures/strux-reverse.png)

*Figure 2. A stage card stopped in the middle of a list reversal, the example of the section on the Memory tab. Screenshot from Strux, strux.jyotiprakash.org.*

### Worked example: bubble sort on five numbers {#bubble-example}

Bubble sort walks along the array, compares each pair of neighbours and swaps them when the left one is bigger. In each pass the largest value not yet in place is carried to the right end, and a pass with no swap means the array is sorted. [Sorting Basics](/introduction-to-sorting#bubble-sort) teaches it properly. Run it on 5 3 8 4 2:

<StruxReplay input="verify/strux/tour-bubble.json" label="Watch this sort in Strux" />

Step through the first pass. The narration names each pair as it is examined. After 5 and 3 swap, 5 and 8 stay, and then 8 meets 4 and 2 and travels to the right end. A small log beside the bars keeps the number of swaps in each pass, and a wall marks the values that are settled. Figure 3 shows the array at the end of each pass.

![Five rows of five cells. Start: 5 3 8 4 2. After pass 1: 3 5 4 2 8, with 4 comparisons and 3 swaps. After pass 2: 3 4 2 5 8, with 3 comparisons and 2 swaps. After pass 3: 3 2 4 5 8, with 2 comparisons and 1 swap. After pass 4: 2 3 4 5 8, with 1 comparison and 1 swap. The settled cells at the right end are shaded, one more in each row. The totals are 10 comparisons and 7 swaps.](figures/bubble-passes.svg)

*Figure 3. Bubble sort on 5 3 8 4 2, pass by pass. The shaded cells are settled.*

The whole run takes 54 steps. Pass 1 compares 4 pairs, and each later pass compares one pair fewer, because one more value at the right end is settled. Every pass makes at least one swap, so all four passes run, and the totals are

$$
\begin{aligned}
4 + 3 + 2 + 1 &= 10 \text{ comparisons},\\
3 + 2 + 1 + 1 &= 7 \text{ swaps}.
\end{aligned}
$$

The last sentence of the run says the same: "Sorted: 2 3 4 5 8. 10 comparisons, 7 swaps, every swap between two neighbours." The number of swaps is a property of the input. The array 5 3 8 4 2 has exactly 7 pairs that are out of order, (5, 3), (5, 4), (5, 2), (3, 2), (8, 4), (8, 2) and (4, 2), and each swap of two neighbours puts exactly one such pair in order. [Sorting Basics](/introduction-to-sorting#bubble-counts) proves this. On the preset Already sorted, the first pass makes no swap and the sort stops after it.

<Quiz id="q1" />

<Quiz id="q2" />

## The code panel and the counters {#code-and-counters}

The panel beside the stage has four tabs, **Code**, **Memory**, **Calls** and **Output**, and Strux remembers the one you used last. Output shows what the program printed, if anything.

The Code tab shows the whole program that runs, with the line that just ran lit. The topic's own functions are drawn in full and the rest of the program, the helpers and the `main` that sets up your data, is dimmed. For bubble sort the lit part is this function, exactly as Strux runs it:

```c id="bubble-marks"
void bubble_sort(int a[], int n)
{
    int pass, j, swapped;
    for (pass = 0; pass < n - 1; pass++) {      /*@ pass */
        swapped = 0;                            /*@ reset */
        for (j = 0; j < n - 1 - pass; j++) {    /*@ inner */
            if (a[j] > a[j + 1]) {              /*@ compare */
                swap(&a[j], &a[j + 1]);         /*@ swap */
                swapped = 1;                    /*@ mark */
            }
        }
        if (!swapped)                           /*@ check */
            break;                              /*@ early */
    }
}
```

Line numbers count from the top of the whole program, which begins with a small `swap` function, so the comparison is line 17. Click a line in the Code tab and Strux jumps to the next step at which that line runs; click it again for the time after that. Clicking the `swap` line again and again is a quick way to visit every swap of a run.

The comments of the form `/*@ compare */` at the right-hand ends of the lines (on a narrow screen, scroll the code sideways to see them) are marks. They are ordinary C comments, so the program compiles anywhere, but Strux reads them to know what each line does, and the counters under the tabs are built from them.

### What a counter counts {#what-counters-count}

A counter is a running total of how many times lines with a certain mark have run:

| Counter | Counts each run of a line marked |
|---|---|
| comparisons | compare, cmp, test-key or probe |
| swaps | swap |
| moves | move, shift, copy or place |
| pointer steps | follow, walk, advance or step |

Three more counters are kept by the machine itself: mallocs, frees and writes to memory, which counts every store, including those to loop variables. Each topic shows the counters that matter for it. Bubble sort shows comparisons and swaps, and merge sort comparisons and moves. A counter flashes when it changes.

Because a counter counts runs of a marked line, it can differ from the number a textbook would quote. [Insertion sort](/insertion-sort#n-plus-inversions) is the standard example. Its inner loop is `while (j >= 0 && a[j] > key)`, and that whole line carries the compare mark. For each new key the test runs once more than the loop body, and when it stops because `j` has fallen off the left end, no two values were compared at all. The program below counts both quantities on 5 3 8 4 2.

```c title="insertion_count.c"
#include <stdio.h>

int main(void)
{
    int a[] = {5, 3, 8, 4, 2};
    int n = 5, tests = 0, compares = 0, slides = 0;

    for (int i = 1; i < n; i++) {
        int key = a[i];
        int j = i - 1;
        /* count every test of the loop condition, and
           separately every comparison of two values */
        while (tests++, j >= 0 && (compares++, a[j] > key)) {
            a[j + 1] = a[j];
            slides++;
            j--;
        }
        a[j + 1] = key;
    }
    printf("sorted:");
    for (int i = 0; i < n; i++)
        printf(" %d", a[i]);
    printf("\nloop tests: %d\n", tests);
    printf("comparisons of two values: %d\n", compares);
    printf("slides: %d\n", slides);
    return 0;
}
```

```text output-of="insertion_count.c"
sorted: 2 3 4 5 8
loop tests: 11
comparisons of two values: 9
slides: 7
```

Strux's comparisons counter for insertion sort on these numbers ends at 11, the number of loop tests, while its last sentence reports 9 comparisons of two values and 7 slides. The 2 extra tests are the left-end stops of 3 and 2, the two values that travel all the way to the front. Binary search shows the same effect in another form: each probe of the middle element can run two marked tests, `a[mid] == key` and then `a[mid] < key`, so a search that finds its key on the 4th probe shows 7 on the counter, where a textbook counts 4 probes.

The chapters of this series say what they count (key comparisons, probes, element moves or swaps), quote the textbook quantity, and point out where a Strux counter counts something else.

> [!STRUX] Practice in Strux
> - [Bubble sort against insertion sort](strux:compare/bubble-sort,insertion-sort) runs both on the same numbers; type 5 3 8 4 2 and compare the swaps of one with the slides of the other.
> - [Arrays, cell by cell](strux:course/arrays) starts with a walk over an array and then counts the shifts of an insertion; keep the Code tab open.
> - [Selection sort](strux:topic/selection-sort) makes at most one swap per pass, often a long jump; click the swap line in the Code tab to jump from one swap to the next.

<Quiz id="q3" />

## The Memory tab {#memory-tab}

The Memory tab draws the program's memory the way [See draws it](/see-the-c-workbench#memory-picture). On one side are the stack frames of every function that is running, newest on top, each with its variables, their types and their values; a variable that has not been set yet shows a question mark. On the other side are the heap blocks, live and freed, each with a number, its type and its address. A pointer shows the number of the block it points to, such as → #2, and holding the mouse over it lights that block. Whatever changed in the last step is lit for a moment.

Reversing a singly linked list is the classic test of pointer handling. Each node is a struct with a value and the address of the next node. The reversal walks the list with three pointers and turns every arrow round:

```c id="reverse-core"
struct node *reverse(struct node *head)
{
    struct node *prev = NULL;
    struct node *curr = head;
    while (curr != NULL) {
        struct node *next = curr->next;  /* save the rest */
        curr->next = prev;               /* turn one arrow */
        prev = curr;
        curr = next;
    }
    return prev;
}
```

<details><summary>Full program</summary>

```c title="reverse.c"
#include <stdio.h>
#include <stdlib.h>

struct node {
    int data;
    struct node *next;
};

struct node *reverse(struct node *head)
{
    struct node *prev = NULL;
    struct node *curr = head;
    while (curr != NULL) {
        struct node *next = curr->next;  /* save the rest */
        curr->next = prev;               /* turn one arrow */
        prev = curr;
        curr = next;
    }
    return prev;
}

void print(const char *label, const struct node *p)
{
    printf("%s", label);
    for (; p != NULL; p = p->next)
        printf(" %d", p->data);
    printf("\n");
}

int main(void)
{
    int values[] = {10, 20, 30, 40};
    struct node *head = NULL;

    for (int i = 3; i >= 0; i--) {       /* build 10 20 30 40 */
        struct node *n = malloc(sizeof *n);
        if (n == NULL)
            return 1;
        n->data = values[i];
        n->next = head;
        head = n;
    }
    print("before:", head);
    head = reverse(head);
    print("after: ", head);
    while (head != NULL) {               /* free every node */
        struct node *next = head->next;
        free(head);
        head = next;
    }
    return 0;
}
```

</details>

```text output-of="reverse.c"
before: 10 20 30 40
after:  40 30 20 10
```

Open the same reversal in Strux and switch to the Memory tab:

<StruxReplay input="verify/strux/tour-reverse.json" label="Watch the reversal in Strux" />

The frame of `main` holds `head`, and the heap holds the four nodes that `main` made with `malloc` before the animation started. The frame of `reverse` sits on top with `prev`, `curr` and `next`; in Strux's C89 version `next` is declared at the top of the function, so it shows a question mark until the loop first saves it. Step through and watch the heap. Each turn of the loop changes one `next` field, and no block changes its address. The loop test runs 5 times, once for each of the 4 nodes and once more to find NULL, and 4 arrows are turned. The last sentence of the run says it plainly: "No node moved; only the arrows did."

The line `next = curr->next` must run before `curr->next = prev`, because in the other order the only pointer to the rest of the list is overwritten. The topic's quiz asks exactly this, and [Linked List Techniques](/dsa-linked-lists#reverse) derives the loop and its recursive twin.

> [!REALRUN] On a real machine
> The same reversal, with a few lines added that print every node's address and the address in its `next` field (gcc on 64-bit Linux):
>
> ```text output-of="reverse_addr.c"
> sizeof(struct node) = 16
> nodes apart: 32 bytes
> before:
>   10 at 0x64eb9bc0a010, next 0x64eb9bc0a030
>   20 at 0x64eb9bc0a030, next 0x64eb9bc0a050
>   30 at 0x64eb9bc0a050, next 0x64eb9bc0a070
>   40 at 0x64eb9bc0a070, next (nil)
> after:
>   10 at 0x64eb9bc0a010, next (nil)
>   20 at 0x64eb9bc0a030, next 0x64eb9bc0a010
>   30 at 0x64eb9bc0a050, next 0x64eb9bc0a030
>   40 at 0x64eb9bc0a070, next 0x64eb9bc0a050
> ```
>
> The addresses of the nodes are the same before and after; only the `next` column changes. Here a node takes 16 bytes, a 4-byte `int`, 4 bytes of padding and an 8-byte pointer, and `malloc` placed the nodes 32 bytes apart because it keeps some bookkeeping of its own beside each block. On See's 32-bit machine, which Strux runs on, a pointer takes 4 bytes and a node 8.

## The Calls tab {#calls-tab}

The Calls tab shows the call stack, newest call on top, with the arguments of each call. For a function that calls itself it also draws the tree of every call to the topic's functions made so far, with the path to the current call lit and, for a function that returns a value, what each finished call returned. Pointer arguments, which are the same in every call, are left out of the labels. [Recursion in C](/recursion-in-c#frames) explains why each call gets a frame of its own.

Merge sort splits the array in half, sorts each half the same way and then merges the two sorted halves through a temporary array `tmp`. Run it on eight numbers with the Calls tab open:

<StruxReplay input="verify/strux/tour-merge-calls.json" label="Watch the calls of merge sort in Strux" />

Each call `merge_sort(a, tmp, lo, hi)` sorts the part `a[lo..hi]`. A call with more than one value splits it at `mid = (lo + hi) / 2` and makes two calls, and a call with a single value returns at once. Figure 4 shows the `merge_sort` calls in the tree the Calls tab ends with. Strux also draws a box for each `merge(lo, mid, hi)` under the call that makes it, 7 more boxes, 22 in all, and it labels every call by its lo and hi. The 8 values give 8 calls on single values and 7 calls that split, 15 calls of `merge_sort` in all. In general an array of $n$ values leads to $2n - 1$ calls: each split turns one part into two, so $n - 1$ splits are needed to reach $n$ single values, and each split makes 2 calls on top of the first one.

![A tree of 15 boxes in four rows. The top box is the call with lo = 0 and hi = 7. Its two children are the calls on 0, 3 and on 4, 7, and below them come the calls on 0, 1, on 2, 3, on 4, 5 and on 6, 7. The bottom row holds the eight calls on single values, labelled with the values 38, 27, 43, 3, 9, 82, 10 and 55. Inside each splitting call is the number of comparisons its merge makes: 1 for each of the four pairs, 3 for each of the two calls on four values and 6 for the top call.](figures/merge-calls.svg)

*Figure 4. The 15 calls of merge sort on eight values, with the comparisons made by each merge.*

The counters agree with a count by hand. The merges of the three levels make 4, 6 and 6 comparisons, 16 in all, and on each level all 8 values are copied into `tmp` and back, so the moves counter ends at

$$
3 \times 8 \times 2 = 48 .
$$

[Merge Sort](/merge-sort#recurrence) turns these counts into a bound for every $n$.

> [!STRUX] Practice in Strux
> - [Reverse (iterative)](strux:topic/sll-reverse): run the presets Empty list and One node and see which lines are skipped.
> - [Reverse (recursive)](strux:topic/sll-reverse-rec) does the same job by recursion; keep the Calls tab open and watch the arrows turn on the way back up.
> - [Recursion everywhere](strux:course/recursion) is a course of recursive topics, from the call stack itself to depth-first search.

<Quiz id="q4" />

## Predictions and the topic quiz {#predictions-and-quiz}

Predicting the next step before you see it is the quickest way to find out whether you understand an algorithm, and every topic has a few prediction points. When a run reaches one, playing stops and a box under the narration asks about the next step. You answer by pressing one of the offered buttons or, for a question such as which node an arrow will point to, by clicking the item on the stage. Strux says Right or Not quite and explains why, and the button See it happen plays the step. Show me skips the question.

The bubble sort run on 5 3 8 4 2 stops four times:

- At the start of pass 1: where will the largest value, 8, be when the pass ends?
- Before the first comparison: will 5 and 3 swap?
- After pass 1: how many comparisons will pass 2 make?
- At the end of pass 2: will there be another pass?

Each question is asked once per run, and running again asks again. Predictions can be turned off in Settings, under the help menu at the top right, and a run then plays through without stopping. The same dialog turns on soft sounds for comparisons and swaps and switches on projector mode.

Every topic also has a **Quiz** button, which opens 3 to 6 multiple-choice questions on the idea behind the topic, such as why a pass with no swaps lets bubble sort stop early. Each answer is marked at once with its explanation, and a line under the questions keeps the score. A good routine for any topic is to predict, watch, and then take the quiz.

<Quiz id="q5" />

## Compare and Courses {#compare-and-courses}

**Compare** runs two topics side by side on the same data, step for step. Each side has its own stage, narration and counters, and one set of controls steps both. The Compare page lists the pairs worth comparing, such as bubble sort against insertion sort, BFS against DFS, or Lomuto against Hoare partitioning, and has two menus for picking any two topics. A topic with a natural partner also has a Compare button at its top.

The two sides share every input that both topics have, so one box, The numbers, drives both sorts. It starts with the data you last ran in the first topic, kept in your browser, or with that topic's default. A compare link in a chapter therefore carries no data, and the chapter tells you what to type. If the data a compare opens with suits only the first topic, the second quietly keeps its own; data you type that one of the two cannot take is refused with a message under the box.

On 5 3 8 4 2, bubble sort ends with 10 comparisons and 7 swaps, and insertion sort with 9 comparisons of two values and 7 slides. Both 7s equal the number of out-of-order pairs, because a swap of neighbours and a slide each put exactly one pair in order. The slide is cheaper, though: it is a single write, where a swap takes three assignments. [Insertion Sort](/insertion-sort#shifting) makes this precise.

**Courses** put topics in an order that builds up, with a line on what to watch in each step. There are 13: Arrays, cell by cell; Linked lists from scratch; Pointer puzzles; Stacks and queues; Searching; Sorting, from simple to clever; Hashing; Binary trees; Binary search trees; Keeping trees balanced; Heaps and tries; Graphs; and Recursion everywhere. A course step opens its topic with a strip above it that names the step, says what to look for, and has Back and Next buttons. In Arrays, cell by cell, step 2 of 10 reads "Count the shifts. Inserting near the front moves almost everything." A topic counts as done once you have played it to its last step, and the Courses page shows each course's progress as a bar.

<Quiz id="q6" />

## Drawing your own graph {#graph-editor}

Graph topics take the number of vertices (at most 10), the edges, and usually a start vertex. Edges are typed as pairs: `0-1` is an undirected edge, `2>3` an edge from 2 to 3 only, and `1-4:7` an edge of weight 7. A new graph typed in the box is laid out afresh, on a circle.

The **Draw the graph** button opens an editor instead. Click empty space to add a vertex, drag a vertex to move it, and click one vertex and then another to add or remove the edge between them. A tick box makes new edges directed, the editor asks for a weight when the topic needs one, and two buttons remove the last vertex or every edge. **Use this graph** runs the topic on what you drew.

The traversal topics open on a graph shaped like a house: a roof vertex 0, the vertices 1 and 2 below it, 3 and 4 below those, and a floor vertex 5, joined by 7 edges. Breadth-first search (BFS) from vertex 0 visits the vertices in order of their distance from 0, counted in edges, by keeping the vertices it has found but not yet visited in a queue. Here is Strux's BFS written in C17, with the graph stored as an adjacency matrix in which `adj[u][v]` is 1 when there is an edge between `u` and `v`:

```c id="bfs-core"
void bfs(int n, int s)
{
    int visited[MAXV] = {0};
    int dist[MAXV];
    int queue[MAXV];
    int front = 0, rear = 0;

    visited[s] = 1;
    dist[s] = 0;
    queue[rear++] = s;
    while (front < rear) {
        int u = queue[front++];
        printf("visit %d (distance %d)\n", u, dist[u]);
        for (int v = 0; v < n; v++) {
            if (adj[u][v] && !visited[v]) {
                visited[v] = 1;
                dist[v] = dist[u] + 1;
                queue[rear++] = v;
            }
        }
    }
}
```

<details><summary>Full program</summary>

```c title="bfs.c"
#include <stdio.h>

#define MAXV 10

int adj[MAXV][MAXV];

void bfs(int n, int s)
{
    int visited[MAXV] = {0};
    int dist[MAXV];
    int queue[MAXV];
    int front = 0, rear = 0;

    visited[s] = 1;
    dist[s] = 0;
    queue[rear++] = s;
    while (front < rear) {
        int u = queue[front++];
        printf("visit %d (distance %d)\n", u, dist[u]);
        for (int v = 0; v < n; v++) {
            if (adj[u][v] && !visited[v]) {
                visited[v] = 1;
                dist[v] = dist[u] + 1;
                queue[rear++] = v;
            }
        }
    }
}

int main(void)
{
    /* the house: 0-1 0-2 1-3 2-3 2-4 3-5 4-5 */
    int edges[][2] = {{0, 1}, {0, 2}, {1, 3}, {2, 3},
                      {2, 4}, {3, 5}, {4, 5}};
    int m = sizeof edges / sizeof edges[0];

    for (int k = 0; k < m; k++) {
        adj[edges[k][0]][edges[k][1]] = 1;
        adj[edges[k][1]][edges[k][0]] = 1;
    }
    bfs(6, 0);
    return 0;
}
```

</details>

```text output-of="bfs.c"
visit 0 (distance 0)
visit 1 (distance 1)
visit 2 (distance 1)
visit 3 (distance 2)
visit 4 (distance 2)
visit 5 (distance 3)
```

<StruxReplay input="verify/strux/tour-bfs-house.json" label="Watch this search in Strux" />

Strux prints exactly these six lines in its Output tab. On the stage a vertex is marked as soon as it is put in the queue, the queue is drawn beside the graph, and each edge that discovered a vertex is drawn in green. Those edges form the BFS tree of Figure 5, and following them back from any vertex gives a shortest path to 0.

![The house graph: vertex 0 at the top, 1 and 2 below it, 3 and 4 below those, 5 at the bottom. The edges 0-1, 0-2, 1-3, 2-4 and 3-5 are drawn thick: they form the BFS tree. The edges 2-3 and 4-5 are drawn dashed. Each vertex carries its distance from 0: 0 has distance 0, 1 and 2 distance 1, 3 and 4 distance 2, and 5 distance 3.](figures/bfs-house.svg)

*Figure 5. BFS from 0 on the house graph. Thick edges discovered a vertex and form the BFS tree; each label is the distance from 0.*

Each of the 6 vertices leaves the queue once, and its whole row of the matrix is scanned, so the test `adj[u][v] && !visited[v]` runs $6 \times 6 = 36$ times and finds a new vertex 5 times. On an adjacency matrix, a BFS that reaches every vertex therefore takes time proportional to $n^2$ for $n$ vertices, however few edges there are; it scans one row of $n$ entries for each vertex it reaches. [Graph Traversal](/graph-traversal#bfs) shows how [adjacency lists](/introduction-to-graphs#tradeoffs) bring this down.

Now press Draw the graph, add an edge between 1 and 2, and run again. The order of the visits does not change, because 1 and 2 are both at distance 1 already. Remove that edge and add one between 0 and 5 instead: vertex 5 now has distance 1 and is visited 4th, right after 1 and 2.

> [!STRUX] Practice in Strux
> - [Breadth-first search](strux:topic/bfs): try the presets Tree, Ring and Two parts, and in Two parts predict which vertices are never visited.
> - [BFS against DFS](strux:compare/bfs,dfs) runs both searches on the same graph; type the house's edges, 0-1 0-2 1-3 2-3 2-4 3-5 4-5, and watch where the two orders part ways.
> - [Graphs](strux:course/graphs) goes from storing a graph to the classic algorithms on top of it.

<Quiz id="q7" />

## Open in See {#open-in-see}

Strux shows a program, and See lets you change it. The **Open in See** button at the top of every topic packs the whole program that Strux runs, meaning the topic's functions, their helpers and a `main` that builds the data you chose, into a See project and opens it in a new tab. For bubble sort on 5 3 8 4 2, See receives the `swap` and `bubble_sort` functions shown earlier and this `main`:

```c id="see-main"
int main(void)
{
    int a[] = { 5, 3, 8, 4, 2 };
    int n = 5;
    bubble_sort(a, n);
    return 0;
}
```

The marks are comments, so See compiles the program as it is. There you can edit it, add a `printf` that prints the array after each pass, run it, and step through it in See's debugger, whose memory picture is the one that Strux's Memory tab reuses. Both run on the same 32-bit machine, so an `int` and a pointer take 4 bytes in both and the sizes agree between them; on a 64-bit laptop they differ, as [See's chapter explains](/see-the-c-workbench#ilp32-vs-lp64). Nothing you change in See reaches Strux, which always runs its own code.

<Quiz id="q8" />

## How the chapters use Strux {#in-the-chapters}

The chapters of this series link to Strux in three ways.

1. A **Watch this in Strux** button under a worked example, like the four in this chapter, opens the topic with exactly the chapter's data, and the numbers the chapter prints for it are the numbers Strux computes.
2. A **Practice in Strux** box at the end of a major section lists two to four topics, courses or comparisons, each with what to do there.
3. At most one **screenshot** per chapter, like Figure 2, credited to Strux. The chapter's own figures do the teaching.

The chapters' programs are written in C17 and use the same variant of each algorithm as Strux (bubble sort with the early-exit flag, merge sort with one shared `tmp`, BFS on an adjacency matrix with the neighbours in increasing order), so the counts in the text and in Strux agree. Strux's own code is C89, with the declarations at the top of each block, because See's compiler is a C89 compiler.

| Part of the series | Strux groups | Strux courses |
|---|---|---|
| Arrays, searching, sorting | Arrays, Searching, Sorting | Arrays, cell by cell; Searching; Sorting, from simple to clever |
| Linked lists | Linked lists | Linked lists from scratch; Pointer puzzles |
| Stacks and queues | Stacks and queues | Stacks and queues |
| Hashing | Hashing | Hashing |
| Trees and heaps | Trees, Balanced trees, Heaps and tries | Binary trees; Binary search trees; Keeping trees balanced; Heaps and tries |
| Graphs | Graphs | Graphs |

Strux has no topics for dynamic programming, backtracking, string matching or prefix sums, and of the greedy algorithms only the graph ones (Prim, Kruskal and Dijkstra) are there. Those chapters rely on their own figures and programs.

### Where Strux differs from a real program {#limits}

- **Inputs are small.** Every step is drawn, so the limits above keep the pictures readable. Behaviour that shows only on large inputs, such as how running time grows, is better measured with a program and a timer, and [Measuring Algorithms](/performance-of-algorithms#growth) shows how to reason about it.
- **Steps and counters do not measure time.** One step is one line of the topic's function, helpers such as `swap` run without steps of their own, and the counters count marked lines. Neither says how long the program would take on a real processor, where caches and the compiler's optimisations decide.
- **The machine is 32-bit.** Sizes and addresses differ from those on a 64-bit laptop, as the box in the section on the Memory tab showed.

One exercise to finish. Before you open Strux, work out what bubble sort does on the preset Reverse sorted, 80 70 60 50 40 30 20 10: how many passes run, and how many comparisons and swaps are made? Then run it and compare your answer with the last sentence of the run.

> [!SOLUTION] Show solution
> 1. Every pair of the 8 values is out of order, so there are
>
>    $$
>    \frac{8 \times 7}{2} = 28
>    $$
>
>    out-of-order pairs, and bubble sort makes 28 swaps, one per pair.
> 2. Each pass carries the largest remaining value to the end and swaps at every comparison, so no pass ends without a swap and all $8 - 1 = 7$ passes run.
> 3. The passes compare 7, 6, 5, 4, 3, 2 and 1 pairs:
>
>    $$
>    7 + 6 + \dots + 1 = 28 \text{ comparisons}.
>    $$
>
> 4. Strux's last sentence reads "Sorted: 10 20 30 40 50 60 70 80. 28 comparisons, 28 swaps, every swap between two neighbours." Reverse sorted input is the worst case: every comparison leads to a swap.

[The next chapter](/performance-of-algorithms) turns counts like these into growth rates, and every later chapter comes with its own buttons into Strux.
