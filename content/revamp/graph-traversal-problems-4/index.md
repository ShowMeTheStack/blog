---
title: "Graph Traversal, Round 2, 4: Evaluating Ratios on a Graph"
slug: "graph-traversal-problems-4"
date: "2026-12-24"
updated: "2026-12-24"
description: "Answering ratio questions such as a / c from a set of known ratios. Every ratio becomes two weighted links, and a depth-first search multiplies the weights along a path. One question costs time proportional to the number of ratios."
tags: [data-structures, algorithms, interview-problems, graph-traversal, c]
series: "Data Structures and Algorithms"
series_order: 300
teaches: [lc399-evaluate-division]
mentions: [bfs, bfs-unweighted-shortest-paths, dfs-recursive, dfs-iterative]
prerequisites: [graph-traversal, graph-traversal-problems-3]
merged_from: []
---

The chapter on [graph traversal](/graph-traversal) showed how a depth-first search ([recursive](/graph-traversal#dfs) or [with an explicit stack](/graph-traversal#dfs-iterative)) and a [breadth-first search](/graph-traversal#bfs) visit every vertex of a graph once, using a mark on each visited vertex. The first round of problems used those walks to test whether two vertices are connected, to clone a graph, to count parts of a graph and to split a graph into two sides. This second round starts with a problem in which the links carry numbers. The walk is the same, but it now carries a value along the path and hands a value back to its caller.

This chapter has one problem. A few ratios between named quantities are known, and the task is to answer further ratio questions from them.

## How to recognise a graph traversal problem {#recognise}

Several signals in a problem statement point to a traversal.

- The statement talks about things and about facts that relate two things at a time, such as names and ratios, people and friendships, or rooms and keys. The things are vertices and the facts are links.
- The question asks whether one thing can be reached from another through a chain of facts. That is a path question, and a depth-first or breadth-first search from the first thing answers it.
- Along the chain a value is combined, for example multiplied, added or compared. The links then carry weights, and the search carries a running value or returns one.
- One fact may give information in both directions. If a / b = 3 then b / a = 1/3, so a link needs a partner link going back with the reverse value.
- The things are named by strings instead of numbers. The first step is then to give every name an index from 0, so that arrays can be used.

The pattern does not fit when the question asks for the cheapest of many different paths, because then the first path found is not enough. It also does not fit when the question asks for an order that respects arrows, or for a count of paths. In this chapter every path between two names gives the same answer, so the first path found is enough.

## Answering ratio questions from a chain of known ratios {#lc399}

Practise it on LeetCode: 399. Evaluate Division.

We are given a few known ratios. Each one has the form `num / den = val`, with two names and a positive value, and all of them agree with each other. After them come some questions of the form `num / den = ?`. For each question the answer is the value that follows from the known ratios. It is 1 when both names are the same known name, and it is -1 when the answer cannot be worked out. That happens when the two names are not tied together by any chain of ratios, or when a name never appeared in a ratio at all.

Our example has 4 known ratios: a / b = 3, b / c = 2, d / c = 5 and e / f = 7. There are 6 questions: a / c, a / d, d / b, b / b, a / e and a / x. By hand, a / c = (a / b)(b / c) = 3 x 2 = 6. For a / d the chain a, b, c, d needs c / d, which was never given. It is the given ratio d / c = 5 read backwards, so c / d = 1/5 and a / d = 3 x 2 x 1/5 = 1.2. For d / b we get (d / c)(c / b) = 5 x 1/2 = 2.5. The question b / b is 1. The names e and f are tied only to each other, so a / e is -1, and the name x never appeared, so a / x is -1.

### Brute force {#lc399-brute}

The direct method works out every ratio that can be known and then answers each question by a table lookup. A table `r[i][j]` holds i / j, with 0 meaning not known yet. The given ratios go in both ways, and the diagonal gets 1 for every name that appeared. Then the program repeats one rule: if i / k and k / j are both known and i / j is not, set i / j = (i / k)(k / j). It stops after a full pass that adds nothing.

One pass tries every triple i, k, j, which is $V^3$ triples for $V$ names. A chain of ratios of length $L$ needs about $L$ rounds of combining to be completed, so up to $V$ passes may be needed, and the total is $O(V^4)$ with $V^2$ memory. On our example $V = 6$, which gives 216 triples per pass. The work is done for all pairs of names even when only one question is asked. The table is the right idea when the number of questions is far larger than the number of names, but it is a heavy tool for a few questions.

<details><summary>Brute force program</summary>

```c title="ratios_brute.c"
/* Brute force for the ratio questions: first work
   out EVERY ratio that can be known. A table r[i][j]
   holds i / j (0 = not known yet). Start from the
   given ratios, then keep combining i / k and k / j
   into i / j until a full pass adds nothing. Then
   each question is a table lookup.
   Cost: V^3 per pass, up to V passes, V^2 memory. */
#include <stdio.h>
#include <string.h>

#define MAXV 20

#ifndef RATIO_STRUCT
#define RATIO_STRUCT
struct ratio {
    const char *num;
    const char *den;
    double val;
};
#endif

static const char *bnames[MAXV];
static int bnv;
static double r[MAXV][MAXV];

static int bid_of(const char *s, int add)
{
    int i;
    for (i = 0; i < bnv; i++)
        if (strcmp(bnames[i], s) == 0)
            return i;
    if (!add)
        return -1;
    bnames[bnv] = s;
    return bnv++;
}

void eval_ratios_brute(const struct ratio eq[],
                       int ne, struct ratio q[],
                       int nq)
{
    int i, j, k, u, v, changed = 1;
    bnv = 0;
    memset(r, 0, sizeof r);
    for (i = 0; i < ne; i++) {
        u = bid_of(eq[i].num, 1);
        v = bid_of(eq[i].den, 1);
        r[u][v] = eq[i].val;
        r[v][u] = 1.0 / eq[i].val;
        r[u][u] = 1.0;
        r[v][v] = 1.0;
    }
    while (changed) {
        changed = 0;
        for (i = 0; i < bnv; i++)
            for (k = 0; k < bnv; k++) {
                if (r[i][k] == 0)
                    continue;
                for (j = 0; j < bnv; j++)
                    if (!r[i][j] && r[k][j] > 0) {
                        r[i][j] = r[i][k] * r[k][j];
                        changed = 1;
                    }
            }
    }
    for (i = 0; i < nq; i++) {
        u = bid_of(q[i].num, 0);
        v = bid_of(q[i].den, 0);
        if (u < 0 || v < 0 || r[u][v] == 0)
            q[i].val = -1.0;
        else
            q[i].val = r[u][v];
    }
}

int main(void)
{
    struct ratio eq[4] = {{"a", "b", 3.0},
                          {"b", "c", 2.0},
                          {"d", "c", 5.0},
                          {"e", "f", 7.0}};
    struct ratio q[6] = {{"a", "c", 0}, {"a", "d", 0},
                         {"d", "b", 0}, {"b", "b", 0},
                         {"a", "e", 0}, {"a", "x", 0}};
    int i;
    eval_ratios_brute(eq, 4, q, 6);
    for (i = 0; i < 6; i++)
        printf("%s / %s = %g\n", q[i].num, q[i].den,
               q[i].val);
    return 0;
}
```

```text output-of="ratios_brute.c"
a / c = 6
a / d = 1.2
d / b = 2.5
b / b = 1
a / e = -1
a / x = -1
```

</details>

### The key observation {#lc399-idea}

Look at what a chain of ratios does when it is multiplied. In (a / b)(b / c) the name b appears once above and once below, so it cancels, and the product is a / c. Any chain from p to q multiplies to p / q in the same way. So every known ratio x / y = v becomes a link from x to y with weight v. Since y / x = 1/v, it also becomes a link from y to x with weight 1/v. A question p / q then asks for a path from p to q, and the answer is the product of the weights along that path.

The data is consistent, so every path between two names gives the same product. One path is therefore enough, and a depth-first search from p that stops the first time it reaches q finds it. If the search ends without reaching q, or if a name was never seen, the answer is -1.

The value -1 is a safe marker for "unknown" because every weight is positive, so every real answer is positive. The search tests `r > 0` on the value it gets back, and it never compares a floating-point number for equality. Names are strings, so a small table first maps each name to an index in order of first appearance. In our example a is 0, b is 1, c is 2, d is 3, e is 4 and f is 5.

### The solution in C {#lc399-code}

The program keeps the neighbour lists in arrays: `adj[u][i]` is the i-th neighbour of u, `wt[u][i]` is the weight of that link and `deg[u]` is how many neighbours u has. The helper `id_of` returns the index of a name. With `add` set to 1 a new name gets the next index, and with `add` set to 0 an unknown name gives -1. The helper `add_edge` appends one link to the list of u. Both helpers are in the Full program box below.

The search `dfs(u, t)` returns the product of the weights on a path from u to t, or -1, and it is also in the Full program box. Its lines do five things in order.

1. If `u == t`, the path is empty and the product of no weights is 1.0, so it returns 1.0. This test comes before the mark, so the target is never marked.
2. Otherwise it marks u in `seen`, so that the search cannot come back to u.
3. It loops over the neighbours of u and skips every marked one.
4. For an unmarked neighbour it calls `dfs` recursively and keeps the result `r`.
5. If `r > 0`, a path was found below that neighbour, and the function returns `wt[u][i] * r`. The weight of the first link is multiplied on the way back, so each call contributes one factor to the product. If no neighbour leads to t, the function returns -1.0.

The function `eval_ratios` is the part that connects the pieces, and it is shown here. The loop over the ratios adds two links for each ratio, the second one with weight `1.0 / eq[i].val`. The loop over the questions clears the `seen` array before every question, looks up both names, and calls `dfs` only when both names are known.

```c id="lc399-core"
/* answers q[i].val for every question */
void eval_ratios(const struct ratio eq[], int ne,
                 struct ratio q[], int nq)
{
    int i, u, v;
    nv = 0;
    memset(deg, 0, sizeof deg);
    for (i = 0; i < ne; i++) {
        u = id_of(eq[i].num, 1);
        v = id_of(eq[i].den, 1);
        add_edge(u, v, eq[i].val);
        add_edge(v, u, 1.0 / eq[i].val);
    }
    for (i = 0; i < nq; i++) {
        u = id_of(q[i].num, 0);
        v = id_of(q[i].den, 0);
        memset(seen, 0, sizeof seen);
        if (u < 0 || v < 0)
            q[i].val = -1.0;
        else
            q[i].val = dfs(u, v);
    }
}
```

<details><summary>Full program</summary>

```c title="ratios.c"
/* Ratio questions: every known ratio x / y = v is
   an edge x -> y of weight v and an edge y -> x of
   weight 1 / v. A question p / q is a DFS from p
   to q; the product of the weights on the path is
   the answer, -1 when q cannot be reached or a
   name is unknown. */
#include <stdio.h>
#include <string.h>

#define MAXV 20
#define MAXE 40

#ifndef RATIO_STRUCT
#define RATIO_STRUCT
struct ratio {
    const char *num;
    const char *den;
    double val;
};
#endif

static const char *names[MAXV];
static int nv;
static int adj[MAXV][MAXE], deg[MAXV];
static double wt[MAXV][MAXE];
static int seen[MAXV];

/* index of a name; a new name gets the next index */
static int id_of(const char *s, int add)
{
    int i;
    for (i = 0; i < nv; i++)
        if (strcmp(names[i], s) == 0)
            return i;
    if (!add)
        return -1;
    names[nv] = s;
    return nv++;
}

static void add_edge(int u, int v, double w)
{
    adj[u][deg[u]] = v;
    wt[u][deg[u]] = w;
    deg[u]++;
}

/* product of weights from u to t, -1 if no path */
static double dfs(int u, int t)
{
    int i;
    if (u == t)
        return 1.0;
    seen[u] = 1;
    for (i = 0; i < deg[u]; i++)
        if (!seen[adj[u][i]]) {
            double r = dfs(adj[u][i], t);
            if (r > 0)
                return wt[u][i] * r;
        }
    return -1.0;
}

/* answers q[i].val for every question */
void eval_ratios(const struct ratio eq[], int ne,
                 struct ratio q[], int nq)
{
    int i, u, v;
    nv = 0;
    memset(deg, 0, sizeof deg);
    for (i = 0; i < ne; i++) {
        u = id_of(eq[i].num, 1);
        v = id_of(eq[i].den, 1);
        add_edge(u, v, eq[i].val);
        add_edge(v, u, 1.0 / eq[i].val);
    }
    for (i = 0; i < nq; i++) {
        u = id_of(q[i].num, 0);
        v = id_of(q[i].den, 0);
        memset(seen, 0, sizeof seen);
        if (u < 0 || v < 0)
            q[i].val = -1.0;
        else
            q[i].val = dfs(u, v);
    }
}

int main(void)
{
    struct ratio eq[4] = {{"a", "b", 3.0},
                          {"b", "c", 2.0},
                          {"d", "c", 5.0},
                          {"e", "f", 7.0}};
    struct ratio q[6] = {{"a", "c", 0}, {"a", "d", 0},
                         {"d", "b", 0}, {"b", "b", 0},
                         {"a", "e", 0}, {"a", "x", 0}};
    int i;
    eval_ratios(eq, 4, q, 6);
    for (i = 0; i < 6; i++)
        printf("%s / %s = %g\n", q[i].num, q[i].den,
               q[i].val);
    return 0;
}
```

</details>

```text id="lc399-out" output-of="ratios.c"
a / c = 6
a / d = 1.2
d / b = 2.5
b / b = 1
a / e = -1
a / x = -1
```

<SeeLink src="verify/see/ratios.c" output="lc399-out" label="Step through this in See" />

<Quiz id="q1" />

### Trace on our example {#lc399-trace}

The first part of the trace shows how the graph is built. Each ratio produces two lines of links, for example a -> b with weight 3 and b -> a with weight 0.333333, which is 1/3 rounded for printing. After the 4 ratios the program has 6 names, and the lists show that a has the one neighbour b, b has the neighbours a and c, c has the neighbours b and d, d has the neighbour c, and e and f are neighbours of each other only. The names a, b, c and d form one chain, and e and f form a separate part.

Now take the question a / d. The call `dfs(a, d)` marks a. The first link of a goes to b with weight 3, so the search calls `dfs(b, d)`, which marks b. The first link of b goes back to a, which is already marked, so it is skipped. The second link of b goes to c with weight 2, so `dfs(c, d)` is called and marks c. The first link of c goes back to b and is skipped. The second link of c goes to d with weight 0.2, and `dfs(d, d)` finds that its two arguments are equal and returns 1. Now the products are collected on the way back. The call for c returns 0.2 x 1 = 0.2, the call for b returns 2 x 0.2 = 0.4, and the call for a returns 3 x 0.4 = 1.2. The stack of calls at the deepest moment holds the four calls for a, b, c and d, which is exactly the path found.

The question a / c follows the same first steps and stops one call earlier: `dfs(c, c)` returns 1, then b returns 2 x 1 = 2 and a returns 3 x 2 = 6. The question d / b starts at d, goes to c with weight 5, then to b with weight 0.5, so the answer is 5 x 0.5 = 2.5. For b / b the first test of `dfs` succeeds at once, so the answer 1 needs no search.

The question a / e shows a failure. The search visits a, b, c and d in the same order as before. The call for d finds only the link back to c, which is marked, so it returns -1. Each caller above gets -1, which is not greater than 0, so none of them multiplies and each returns -1 as well. The search never enters e or f, because no link joins the two parts. The last question a / x gets -1 without any search, because `id_of` does not know x.

<details><summary>Trace of the run</summary>

```text id="lc399-trace" output-of="ratios_trace.c"
a / b = 3: edges a -> b x 3, b -> a x 0.333333
b / c = 2: edges b -> c x 2, c -> b x 0.5
d / c = 5: edges d -> c x 5, c -> d x 0.2
e / f = 7: edges e -> f x 7, f -> e x 0.142857
6 names: a b c d e f
lists:
  a: b x 3
  b: a x 0.333333 c x 2
  c: b x 0.5 d x 0.2
  d: c x 5
  e: f x 7
  f: e x 0.142857
question a / c:
  dfs(a, c): mark a seen
  edge a -> b (x 3): go
    dfs(b, c): mark b seen
    edge b -> a (x 0.333333): a already seen, skip
    edge b -> c (x 2): go
      dfs(c, c): reached c, return 1
    return 2 x 1 = 2
  return 3 x 2 = 6
  answer 6
question a / d:
  dfs(a, d): mark a seen
  edge a -> b (x 3): go
    dfs(b, d): mark b seen
    edge b -> a (x 0.333333): a already seen, skip
    edge b -> c (x 2): go
      dfs(c, d): mark c seen
      edge c -> b (x 0.5): b already seen, skip
      edge c -> d (x 0.2): go
        dfs(d, d): reached d, return 1
      return 0.2 x 1 = 0.2
    return 2 x 0.2 = 0.4
  return 3 x 0.4 = 1.2
  answer 1.2
question d / b:
  dfs(d, b): mark d seen
  edge d -> c (x 5): go
    dfs(c, b): mark c seen
    edge c -> b (x 0.5): go
      dfs(b, b): reached b, return 1
    return 0.5 x 1 = 0.5
  return 5 x 0.5 = 2.5
  answer 2.5
question b / b:
  dfs(b, b): reached b, return 1
  answer 1
question a / e:
  dfs(a, e): mark a seen
  edge a -> b (x 3): go
    dfs(b, e): mark b seen
    edge b -> a (x 0.333333): a already seen, skip
    edge b -> c (x 2): go
      dfs(c, e): mark c seen
      edge c -> b (x 0.5): b already seen, skip
      edge c -> d (x 0.2): go
        dfs(d, e): mark d seen
        edge d -> c (x 5): c already seen, skip
        no edge of d leads to e, return -1
      no edge of c leads to e, return -1
    no edge of b leads to e, return -1
  no edge of a leads to e, return -1
  answer -1
question a / x:
  x is not a known name, answer -1
  answer -1
a / c = 6
a / d = 1.2
d / b = 2.5
b / b = 1
a / e = -1
a / x = -1
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc399-cost}

Building the lists takes one `id_of` call per name and one `add_edge` call per link. Let $n_e$ be the number of known ratios. There are at most $2 n_e$ names and exactly $2 n_e$ links. The lookup `id_of` scans the names found so far, so building costs $O(n_e \cdot V)$ with this small table, and a hash table would bring it down to $O(n_e)$.

One question is one depth-first search. It marks each name at most once, and it looks at each link of a marked name once, so it costs $O(V + E)$ where $E = 2 n_e$ is the number of links. Since $V \le 2 n_e$, this is $O(n_e)$. For $n_q$ questions the total is $O(n_q \cdot n_e)$, and the memory for the lists and the marks is $O(V + E)$. The recursion goes as deep as the longest path the search follows, which is at most $V$ calls.

Edge cases to check:

- A name that never appeared gives -1, including the case x / x. A name that did appear gives 1 for x / x. With no ratios at all, a / a is -1.
- A reversed question such as b / a uses the link with weight 1/v and gives 0.5 when a / b = 2.
- A long chain multiplies every weight: with a / b = 2, b / c = 2, c / d = 2 and d / e = 2 the answer for a / e is 16, and for e / a it is 0.0625.
- A cycle of ratios such as a / b = 2, b / c = 3 and c / a = 1/6 gives two paths from a to c, both with product 6. The marks stop the search from going around the cycle.
- Two separate parts, such as a / b = 2 and c / d = 3, give -1 for a / c, while d / c = 1/3 works inside its own part.
- A ratio given twice only adds parallel links, which does no harm.
- Values below 1 work in the same way, for example 0.5 x 0.25 = 0.125.

> [!NOTE] Interview corner
> **What to say aloud.** "I model it as a weighted directed graph. A ratio x / y = v gives a link from x to y with weight v and a link from y to x with weight 1/v. A question p / q is a depth-first search from p to q that multiplies the weights on the way back. The answer is -1 if q is unreachable or if a name is unknown. Each question costs $O(V + E)$."
>
> **Follow-ups.** With many questions on fixed ratios, the brute-force table pays off, or one search per connected part can give every name a value relative to a starting name of that part, so that p / q is the value of p divided by the value of q. If facts and questions arrive mixed, the structure has to accept new links between questions. If the data may contradict itself, compare the product of a second path with the first one using a small tolerance. A breadth-first search gives the same answers at the same cost. For names as strings, a hash table replaces the linear `id_of`. The recursion depth is at most the number of names, which is fine for small inputs, and an explicit stack avoids deep recursion on large ones.
>
> **Classic mistakes.** Forgetting the reverse link, or giving it the weight v instead of 1/v. Returning the result of the recursive call without multiplying by the weight of the link just followed. Answering 1 for x / x when x never appeared. Forgetting to clear `seen` between questions. Comparing a double with `==`, or using -1 as the marker when negative values are allowed.

<Quiz id="q3" />

## Ratios as a path product {#ratio-summary}

Every known ratio x / y = v is a link from x to y with weight v and a link from y to x with weight 1/v. A question p / q is a depth-first search from p to q, the weights multiply on the way back, and -1 marks a missing name or a missing path. A question costs time proportional to the number of ratios, because each name is marked once.

As an exercise, add the ratio b / e = 4 to our example and work out by hand the new answers for a / e and for d / f, then check which of the 6 questions change their answer.

<Quiz id="q4" />
