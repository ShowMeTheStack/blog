---
title: "When No Fast Algorithm Is Known: P, NP and NP-Completeness"
slug: "p-np-and-intractability"
date: "2026-12-14"
updated: "2026-12-14"
description: "Why some problems have no known fast algorithm, and how to recognise them: decision problems, the classes P and NP, polynomial-time reductions, NP-completeness, pseudo-polynomial knapsack, and what to do when a problem you must solve is NP-hard."
tags: [data-structures, algorithms, complexity, p-vs-np, np-complete, reductions, approximation]
series: "dsa"
series_order: 50
teaches: [decision-problems, class-p, class-np, polynomial-reduction, np-complete, np-hard, cook-levin-statement, classic-np-complete-problems, coping-with-np-hardness, p-vs-np]
mentions: [big-o, time-complexity, growth-rate-ordering, backtracking, pruning, branch-and-bound, state-space-tree, zero-one-knapsack, bitmask-dp, bipartite-check, bfs, minimum-spanning-tree, greedy-choice-property]
prerequisites: [performance-of-algorithms, introduction-to-graphs, graph-traversal, backtracking, dynamic-programming-patterns]
merged_from: []
---

Most algorithms in this series run in time bounded by a small power of the input size, such as sorting in $O(n \log n)$ and shortest paths in $O(V^2)$. The exceptions are the backtracking searches that try every subset or every arrangement. For a long list of practical problems, such as choosing which of 60 parcels to load, visiting 30 cities on the shortest round trip or assigning exams to time slots without clashes, nobody has found an algorithm of the first kind, and the best known exact methods still take exponential time in the worst case.

This chapter gives the vocabulary for talking about such problems precisely. It defines the classes P and NP, shows how a reduction proves that one problem is at least as hard as another, and explains what NP-complete means. It then turns to the question a working programmer faces: what to do when the problem in front of you turns out to be NP-hard.

**Prerequisites:** [Measuring algorithms](/performance-of-algorithms) for big-O and growth rates, [Graphs](/introduction-to-graphs) and [Graph traversal](/graph-traversal) for the graph vocabulary, [Backtracking](/backtracking) for search with pruning, and [Dynamic programming patterns](/dynamic-programming-patterns) for the knapsack table.

## Decision problems {#decision-problems}

Complexity theory compares problems, so it first puts them into one common shape. A **decision problem** is a question whose answer is yes or no for every input. Each particular input is called an **instance**, and the instances whose answer is yes are the **yes-instances**.

Most problems in this series ask for an optimum instead of a yes or a no. Each of them has a decision version, with a bound $k$ added to the input.

- Optimisation: find a smallest vertex cover of a graph, a set of vertices that touches every edge. Decision: does the graph have a vertex cover with at most $k$ vertices?
- Optimisation: find a shortest round trip through all the cities. Decision: is there a round trip of total length at most $L$?
- Optimisation: find the most valuable set of items that fits in the knapsack. Decision: is there a set of total weight at most $W$ and total value at least $V$?

The decision version is never harder than the optimisation version, because an optimal answer settles every bound at once. The converse also holds for these problems, up to a polynomial factor. With a fast decision algorithm, binary search over $k = 0, 1, \dots, n$ finds the size of the smallest vertex cover in about $\log_2 n$ calls. A cover itself follows from the same yes/no answers: delete a vertex $v$ and its edges, and ask whether the rest has a cover of at most $k - 1$ vertices. If it does, some smallest cover contains $v$; if not, $v$ can be put back and the next vertex tried. Hardness results proved for decision problems therefore carry over to the optimisation problems that programmers meet.

**Input size.** Running time is measured against the length of the input written in binary, the number of bits $\ell$ needed to write it down. A graph with $n$ vertices takes about $n^2$ bits as an adjacency matrix. A list of $n$ numbers, each below $2^b$, takes about $nb$ bits, and a single number $T$ takes only about $\log_2 T$ bits. The difference between the value of a number and its length in bits looks harmless here, and it becomes the whole story in the section on [knapsack](#pseudo-polynomial).

## The class P {#class-p}

> [!DEFINITION] The class P
>
> A decision problem is in **P** if some algorithm answers every instance of length $\ell$ bits correctly in $O(\ell^c)$ steps, for some constant $c$.

Almost every problem solved so far in this series is in P. Reachability in a graph is answered by [BFS](/graph-traversal#bfs) in $O(V + E)$ time. "Is there a path from $s$ to $t$ of weight at most $k$?" is answered by [Dijkstra's algorithm](/shortest-paths#dijkstra). "Can this graph be coloured with two colours?" is the [bipartite check](/graph-traversal#bipartite), and "does this array contain two equal elements?" needs one sort.

Why should "polynomial" be the dividing line? The table gives the time that $n^3$ steps and $2^n$ steps take on a machine that performs $10^9$ simple steps per second.

| $n$ | $n^3$ steps | $2^n$ steps |
|--:|--:|--:|
| 20 | 8 µs | about 1 ms |
| 40 | 64 µs | about 18 minutes |
| 60 | 216 µs | about 37 years |

Each extra item doubles the $2^n$ column, so a machine twice as fast handles only one more item in the same time. For $n^3$, the same speed-up multiplies the size that fits by $2^{1/3}$, about 1.26.

Two more properties make the definition useful.

1. **Polynomials compose.** An algorithm that makes a polynomial number of calls to a polynomial-time subroutine, on inputs of polynomial size, still runs in polynomial time, because $(\ell^{a})^{b} = \ell^{ab}$. This is what lets reductions, in a later section, be chained.
2. **The machine model does not matter.** A random-access machine, a Turing machine and a real computer simulate each other with at most a polynomial slowdown, so the class P is the same for all of them.

An algorithm that takes $\ell^{100}$ steps is polynomial and useless, so "in P" does not mean "fast in practice". It has turned out, though, that natural problems in P almost always have algorithms with small exponents, while for the hard problems of this chapter no polynomial algorithm of any exponent is known.

## The class NP: answers that are easy to check {#class-np}

Many problems that seem hard to solve have answers that are easy to check. The standard example is satisfiability.

A **Boolean formula in conjunctive normal form** (CNF) is an AND of **clauses**, each clause an OR of **literals**, and each literal a variable $x_i$ or its negation $\lnot x_i$. In **3-CNF** every clause has three literals. The running example has three variables and three clauses:

$$
\begin{aligned}
\varphi ={} &(x_1 \lor x_2 \lor x_3)\\
\land{} &(\lnot x_1 \lor x_2 \lor x_3)\\
\land{} &(x_1 \lor \lnot x_2 \lor x_3).
\end{aligned}
$$

**SAT** asks whether some assignment of true (1) and false (0) to the variables makes the formula true, and **3-SAT** asks the same question about 3-CNF formulas. If someone claims that $\varphi$ is satisfiable and hands over the assignment $x_1 = 1$, $x_2 = 1$, $x_3 = 0$, checking the claim is easy: the first clause is true because of $x_1$, the second because of $x_2$, and the third because of $x_1$. A program that does this check looks at every literal once, so it runs in time linear in the length of the formula.

```c title="sat_check.c"
#include <stdbool.h>
#include <stdio.h>

// literal v > 0 stands for x_v, and -v for NOT x_v
enum { M = 3 };
static const int phi[M][3] = {{1, 2, 3}, {-1, 2, 3}, {1, -2, 3}};

// the verifier: one pass over the formula
bool satisfies(const int f[][3], int m, const bool x[]) {
    for (int c = 0; c < m; c++) {
        bool clause_true = false;
        for (int j = 0; j < 3; j++) {
            int v = f[c][j];
            if (v > 0 ? x[v] : !x[-v])
                clause_true = true;
        }
        if (!clause_true)
            return false;
    }
    return true;
}

int main(void) {
    bool good[] = {false, true, true, false};  // x1 = 1, x2 = 1, x3 = 0
    bool bad[] = {false, true, false, false};  // x1 = 1, x2 = 0, x3 = 0
    printf("x1 x2 x3 = 1 1 0: %s\n", satisfies(phi, M, good) ? "accept" : "reject");
    printf("x1 x2 x3 = 1 0 0: %s\n", satisfies(phi, M, bad) ? "accept" : "reject");
}
```

```text output-of="sat_check"
x1 x2 x3 = 1 1 0: accept
x1 x2 x3 = 1 0 0: reject
```

The second assignment fails because it makes every literal of the second clause false. The program is a **verifier**: it receives the instance together with a proposed proof, called a **witness** (many textbooks call it a **certificate**), and accepts or rejects.

> [!DEFINITION] The class NP
>
> A decision problem is in **NP** if there are a polynomial-time algorithm $V$, the verifier, and a polynomial $p$ with the following property for every instance $x$. If $x$ is a yes-instance, some witness $c$ of at most $p(|x|)$ bits makes $V(x, c)$ accept. If $x$ is a no-instance, $V(x, c)$ rejects every $c$.

SAT is in NP with the assignment as the witness. So is "does this graph have a Hamiltonian cycle?", a cycle that visits every vertex exactly once, with the vertices listed in the order the cycle visits them as the witness: the verifier checks that every vertex appears once and that consecutive vertices, and the last and the first, are joined by edges.

**Finding versus checking.** Solving SAT by brute force means running the verifier on every assignment until one is accepted. With $n$ variables there are $2^n$ assignments. The search below numbers them by a bit mask, so that bit $v - 1$ of `mask` is the value of $x_v$.

```c id="brute-force"
// try all 2^n assignments; on success x holds a satisfying one
bool brute_force(const int f[][3], int m, int n, bool x[], long *tries) {
    *tries = 0;
    for (long mask = 0; mask < (1L << n); mask++) {
        for (int v = 1; v <= n; v++)
            x[v] = (mask >> (v - 1)) & 1;   // bit v-1 of mask is x_v
        ++*tries;
        if (satisfies(f, m, x))
            return true;
    }
    return false;
}
```

<details><summary>Full program</summary>

```c title="sat_brute.c"
#include <stdbool.h>
#include <stdio.h>

// literal v > 0 stands for x_v, and -v for NOT x_v
static const int phi[3][3] = {{1, 2, 3}, {-1, 2, 3}, {1, -2, 3}};
static const int psi[8][3] = {{1, 2, 3}, {1, 2, -3}, {1, -2, 3}, {1, -2, -3},
                              {-1, 2, 3}, {-1, 2, -3}, {-1, -2, 3}, {-1, -2, -3}};

bool satisfies(const int f[][3], int m, const bool x[]) {
    for (int c = 0; c < m; c++) {
        bool clause_true = false;
        for (int j = 0; j < 3; j++) {
            int v = f[c][j];
            if (v > 0 ? x[v] : !x[-v])
                clause_true = true;
        }
        if (!clause_true)
            return false;
    }
    return true;
}

// try all 2^n assignments; on success x holds a satisfying one
bool brute_force(const int f[][3], int m, int n, bool x[], long *tries) {
    *tries = 0;
    for (long mask = 0; mask < (1L << n); mask++) {
        for (int v = 1; v <= n; v++)
            x[v] = (mask >> (v - 1)) & 1;   // bit v-1 of mask is x_v
        ++*tries;
        if (satisfies(f, m, x))
            return true;
    }
    return false;
}

int main(void) {
    bool x[4];
    long tries;
    if (brute_force(phi, 3, 3, x, &tries))
        printf("phi: satisfiable by x1 x2 x3 = %d %d %d after %ld tries\n", x[1], x[2], x[3], tries);
    if (!brute_force(psi, 8, 3, x, &tries))
        printf("psi: unsatisfiable, %ld tries\n", tries);
}
```

```text output-of="sat_brute"
phi: satisfiable by x1 x2 x3 = 1 1 0 after 4 tries
psi: unsatisfiable, 8 tries
```

</details>

On $\varphi$ the search succeeds on its 4th try, at mask 3, which is the assignment checked above. The full program also runs it on a formula $\psi$ made of all eight 3-literal clauses over $x_1, x_2, x_3$. Each of those clauses is false for exactly one assignment, so every assignment fails one clause, and the search must try all 8 before it can answer no. Each try costs polynomial time, but there are $2^n$ of them, which is the right-hand column of the table above.

Three facts follow directly from the definition.

1. **P is contained in NP.** A verifier for a problem in P can ignore the witness and solve the instance itself.
2. **Every problem in NP can be solved in exponential time.** Try every witness of at most $p(\ell)$ bits, of which there are fewer than $2^{p(\ell)+1}$, exactly as the SAT search does.
3. **The name.** NP stands for *nondeterministic* polynomial time: an imaginary machine that guesses the witness bit by bit and then runs the verifier. It does not stand for "non-polynomial", and a problem in NP may well be in P.

> [!DEEPER] Going deeper: yes and no are not symmetric
>
> The definition asks for a short witness only for yes-instances. A no-instance of SAT such as $\psi$ has no assignment to hand over, and no short proof of unsatisfiability is known in general: the only general way to convince a sceptic is to let them repeat an exponential search. The problems whose no-instances have short witnesses form the class **co-NP**, which contains "is this formula unsatisfiable?" and "does this graph have no Hamiltonian cycle?". P lies inside both NP and co-NP. Whether NP equals co-NP is open as well; most researchers expect the two classes to differ. Integer factoring, in its decision form "does $N$ have a factor $d$ with $1 < d < k$?", lies in both, because a factor proves yes and the full prime factorisation proves no.

<Quiz id="q1" />

<Quiz id="q2" />

## Polynomial-time reductions {#reductions}

To compare the difficulty of two problems without knowing an algorithm for either, complexity theory uses reductions.

> [!DEFINITION] Polynomial-time reduction
>
> Problem $A$ **reduces** to problem $B$, written $A \le_p B$, if there is a polynomial-time algorithm $f$ that turns every instance $x$ of $A$ into an instance $f(x)$ of $B$ with the same answer: $x$ is a yes-instance of $A$ exactly when $f(x)$ is a yes-instance of $B$.

If $A \le_p B$ and $B$ has a polynomial-time algorithm, so does $A$: compute $f(x)$, whose size is polynomial in $|x|$, and run $B$'s algorithm on it. Read the other way, if $A$ has no polynomial-time algorithm, neither does $B$. A reduction from $A$ to $B$ therefore says that $B$ is **at least as hard as** $A$.

The direction is the most common source of mistakes. To show that a new problem is hard, reduce a problem already known to be hard **to** the new one. Reducing the new problem to SAT shows only that it is no harder than SAT.

### Independent set and vertex cover {#is-vc}

In a graph $G = (V, E)$ with $n$ vertices, a set $S$ of vertices is **independent** if no edge joins two vertices of $S$, and a set $C$ is a **vertex cover** if every edge has at least one endpoint in $C$. The decision problems ask whether an independent set of at least $k$ vertices exists, and whether a vertex cover of at most $k$ vertices exists.

The two are complements of each other. An edge with no endpoint in $V \setminus S$ has both endpoints in $S$, so

$$
\begin{aligned}
&S \text{ is independent}\\
&\iff V \setminus S \text{ is a vertex cover}.
\end{aligned}
$$

Hence $G$ has an independent set of size at least $k$ exactly when it has a vertex cover of size at most $n - k$, and the reduction maps $(G, k)$ to $(G, n - k)$. Figure 1 shows a graph with $n = 7$: the independent set $\{0, 4, 5, 6\}$ of size 4 and its complement, the vertex cover $\{1, 2, 3\}$ of size $7 - 4 = 3$.

![A graph with seven vertices: vertex 0 in the middle joined to vertices 1, 2 and 3, and each of those joined to one outer vertex, 1 to 4, 2 to 5 and 3 to 6. Vertices 0, 4, 5 and 6 are filled in blue and form an independent set. Vertices 1, 2 and 3 have a thick orange outline and form a vertex cover, and every one of the six edges touches one of them.](figures/is-vc.svg)

*Figure 1. An independent set (filled) and the vertex cover formed by the remaining vertices (outlined). Every edge touches the cover, and no edge joins two filled vertices.*

A **clique** is a set of vertices that are all joined to each other. $S$ is a clique in $G$ exactly when it is independent in the complement graph $\bar G$, which has an edge wherever $G$ has none. Building $\bar G$ takes $O(n^2)$ time, so Clique and Independent Set reduce to each other as well.

<Quiz id="q3" />

### From 3-SAT to independent set {#sat-to-is}

The reductions so far connect graph problems that are close relatives. The next one connects a logic problem with a graph problem, and it is the pattern of most NP-completeness proofs: each part of the source instance becomes a small gadget in the target.

Given a 3-CNF formula with $m$ clauses, build a graph with one vertex for each literal of each clause, $3m$ vertices in all, and two kinds of edges:

- **triangle edges** join the three literals of the same clause;
- **conflict edges** join every occurrence of $x_i$ to every occurrence of $\lnot x_i$.

Set $k = m$. Figure 2 shows the graph for $\varphi$: 9 vertices, 9 triangle edges and 4 conflict edges.

![Three triangles side by side, one per clause of the formula. The first triangle has vertices x1, x2, x3; the second has not-x1, x2, x3; the third has x1, not-x2, x3. Dashed red conflict edges join x1 in the first triangle to not-x1 in the second, x1 in the third to not-x1 in the second, x2 in the first to not-x2 in the third, and x2 in the second to not-x2 in the third. The vertices x1 in the first triangle, x2 in the second and x1 in the third are filled and form an independent set of size 3.](figures/sat-to-is.svg)

*Figure 2. The graph built from $\varphi$. One filled vertex per triangle, with no conflict edge between them, is an independent set of size 3, and it corresponds to the assignment $x_1 = x_2 = 1$.*

**Claim.** The formula is satisfiable exactly when the graph has an independent set of size $m$.

- **If the formula is satisfiable,** fix a satisfying assignment and choose one true literal in each clause. The $m$ chosen vertices lie in different triangles, and no conflict edge joins two of them, since $x_i$ and $\lnot x_i$ cannot both be true. So they form an independent set of size $m$.
- **If the graph has an independent set of size $m$,** it contains at most one vertex per triangle, hence exactly one. Make each chosen literal true. No variable is asked to be both true and false, because a conflict edge would join the two choices. Give any remaining variable either value. Every clause now contains a true literal.

The graph has $3m$ vertices and fewer than $(3m)^2$ edges, so $f$ runs in polynomial time, and $3\text{-SAT} \le_p \text{Independent Set}$. In Figure 2 the filled set picks $x_1$, $x_2$ and $x_1$; choosing the three copies of $x_3$ instead gives another independent set, matching the assignments that make $x_3$ true.

<Quiz id="q4" />

## NP-hard and NP-complete {#np-complete}

A reduction compares two problems. The next definitions compare one problem with the whole of NP.

> [!DEFINITION] NP-hard and NP-complete
>
> A problem $H$ is **NP-hard** if every problem in NP reduces to $H$ in polynomial time. It is **NP-complete** if, in addition, $H$ is itself in NP.

An NP-complete problem is among the hardest problems in NP: if any one of them has a polynomial-time algorithm, then every problem in NP does, and P = NP. That is why a proof of NP-completeness is taken as strong evidence that no efficient exact algorithm exists, even though nobody has proved it.

NP-hard problems need not be in NP. The halting problem is NP-hard (a program can search through all witnesses of an instance and stop only if one is accepted), yet it cannot be decided at all. The optimisation version of the travelling salesman problem, "output a shortest tour", is not a decision problem, so it is not in NP by definition. For problems that are not yes/no questions, NP-hard is used in a slightly wider sense: a polynomial-time algorithm for the problem, used as a subroutine, would give polynomial-time algorithms for every problem in NP. A shortest tour answers the decision question for every bound $L$ at once, so optimisation TSP is NP-hard in this sense. Figure 3 shows how the classes fit together on the assumption that P ≠ NP.

![Nested regions. A large oval labelled NP contains a smaller oval labelled P with examples reachability, 2-colouring and 2-SAT. At the right edge of NP sits a band labelled NP-complete with SAT, 3-SAT, clique, vertex cover and subset sum. Between P and the band are factoring and graph isomorphism, problems in NP not known to be in P or NP-complete. A larger region labelled NP-hard overlaps NP exactly in the NP-complete band and extends to the right, containing the halting problem and the optimisation version of TSP.](figures/class-map.svg)

*Figure 3. P, NP, NP-complete and NP-hard, drawn on the assumption that P ≠ NP. If P = NP, the regions P, NP and NP-complete would merge, apart from the two trivial problems whose answer is always yes or always no.*

Because reductions compose, one NP-complete problem is enough to find others. To prove that a new problem $X$ is NP-complete:

1. Show that $X$ is in NP by describing a witness and a polynomial-time verifier.
2. Choose a problem $Y$ already known to be NP-complete and give a polynomial-time reduction $Y \le_p X$.

Step 2 works because every problem in NP reduces to $Y$, and $Y$ reduces to $X$, so composing the two maps reduces every problem in NP to $X$. Step 1 is not optional: without it, $X$ is only known to be NP-hard.

### The Cook-Levin theorem {#cook-levin}

The recipe needs a first NP-complete problem, which must be proved hard directly from the definition. That is the content of the Cook-Levin theorem.

> [!THEOREM] Cook-Levin
>
> SAT is NP-complete.

Stephen Cook proved it in 1971, and Leonid Levin found it independently in the Soviet Union (published in 1973). A year after Cook's paper, Richard Karp used reductions to show that 21 well-known combinatorial problems are NP-complete, which turned a single theorem into a tool every algorithm designer uses.

> [!DEEPER] Going deeper: why every NP problem reduces to SAT, and SAT to 3-SAT
>
> **The idea of the proof.** Take any problem in NP, with a verifier that runs for at most $p(\ell)$ steps. Its whole computation on an instance and a witness fits in a table with $p(\ell)$ rows, one per step, and $p(\ell)$ columns, one per memory cell. Introduce a Boolean variable for every possible content of every cell. Clauses then say that the first row holds the instance followed by some witness bits (left free), that each row follows from the one above by the machine's rules, which only ever look at a few neighbouring cells, and that the last row says "accept". The formula has polynomially many clauses, and it is satisfiable exactly when some witness makes the verifier accept.
>
> **From SAT to 3-SAT.** A long clause is split with a fresh variable $y$, for example
>
> $$
> \begin{aligned}
> &(a \lor b \lor c \lor d)\\
> &\;\to (a \lor b \lor y) \land (\lnot y \lor c \lor d).
> \end{aligned}
> $$
>
> If $a$ or $b$ is true, set $y$ false; otherwise set $y$ true. In both cases both new clauses can be satisfied exactly when the old one can. Short clauses are padded by repeating a literal. So $\text{SAT} \le_p 3\text{-SAT}$, and 3-SAT is NP-complete too. Clauses of two literals are different: 2-SAT is solved in linear time by finding the [strongly connected components](/topological-sort-and-scc#scc) of a graph of implications.

## A gallery of NP-complete problems {#gallery}

Thousands of problems are now known to be NP-complete. A handful come up again and again, in exams, in interviews and as the source problems of new reductions. For each, the witness shows why the problem is in NP.

| Problem | Question | Witness |
|:--|:--|:--|
| SAT, 3-SAT | Is the formula satisfiable? | an assignment |
| Clique | Are there $k$ vertices all joined to each other? | the $k$ vertices |
| Independent set | Are there $k$ vertices with no edge between them? | the $k$ vertices |
| Vertex cover | Do $k$ vertices touch every edge? | the $k$ vertices |
| Hamiltonian cycle | Is there a cycle through every vertex exactly once? | the order of the vertices |
| TSP (decision) | Is there a tour of length at most $L$? | the tour |
| 3-colouring | Can the vertices get 3 colours with no edge inside one colour? | the colours |
| Subset sum | Do some of the numbers add up to exactly $T$? | the chosen numbers |
| 0/1 knapsack (decision) | Is there a set with weight at most $W$ and value at least $V$? | the chosen items |

Figure 4 shows one standard chain of reductions that proves them all NP-complete, starting from SAT. Two of the links are one line each. A graph with $n$ vertices has a Hamiltonian cycle exactly when the complete graph with distance 1 on its edges and 2 on its non-edges has a tour of length at most $n$, so Hamiltonian Cycle reduces to TSP. Subset sum is the knapsack instance in which every item's value equals its weight and $W = V = T$.

![A tree of reductions with arrows pointing from each problem to the problems it reduces to. SAT points to 3-SAT. 3-SAT points to independent set, to 3-colouring and to subset sum. Independent set points to clique and to vertex cover. Vertex cover points to Hamiltonian cycle, which points to TSP. Subset sum points to 0/1 knapsack.](figures/reduction-tree.svg)

*Figure 4. One chain of reductions. An arrow from A to B means that A reduces to B, so hardness flows along the arrows.*

**Near twins.** Small changes to a problem can move it across the line, and interviewers like to ask about such pairs.

| In P | NP-complete |
|:--|:--|
| 2-SAT | 3-SAT |
| Euler circuit: use every **edge** once | Hamiltonian cycle: visit every **vertex** once |
| 2-colouring (the bipartite check) | 3-colouring |
| Shortest path from $s$ to $t$, no negative cycles | Longest simple path from $s$ to $t$ |

An Euler circuit exists in a connected graph exactly when every vertex has even degree, a test that takes linear time. No test of that kind is known for Hamiltonian cycles. The longest simple path is also the counterexample to optimal substructure in [Dynamic programming](/dynamic-programming#two-properties).

<Quiz id="q5" />

### Knapsack and pseudo-polynomial time {#pseudo-polynomial}

[Dynamic programming patterns](/dynamic-programming-patterns#knapsack) solves the 0/1 knapsack problem with a table in $O(nW)$ time, and the same idea solves subset sum in $O(nT)$. Both problems are NP-complete, so either P = NP or this running time is not polynomial. It is not, and the program below shows why. It keeps one array `can`, where `can[s]` records whether some of the items seen so far add up to $s$, and it counts the steps of the inner loop.

```c id="subset-sum"
// can some of a[0..n-1] add up to exactly t? *steps counts inner-loop steps
bool subset_sum(const int a[], int n, int t, long *steps) {
    bool *can = calloc(t + 1, sizeof *can);  // can[s]: some subset so far sums to s
    if (can == NULL)
        exit(1);
    can[0] = true;
    *steps = 0;
    for (int i = 0; i < n; i++)
        for (int s = t; s >= a[i]; s--) {    // downwards, so a[i] is used at most once
            ++*steps;
            if (can[s - a[i]])
                can[s] = true;
        }
    bool found = can[t];
    free(can);
    return found;
}
```

<details><summary>Full program</summary>

```c title="subset_dp.c"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

// can some of a[0..n-1] add up to exactly t? *steps counts inner-loop steps
bool subset_sum(const int a[], int n, int t, long *steps) {
    bool *can = calloc(t + 1, sizeof *can);  // can[s]: some subset so far sums to s
    if (can == NULL)
        exit(1);
    can[0] = true;
    *steps = 0;
    for (int i = 0; i < n; i++)
        for (int s = t; s >= a[i]; s--) {    // downwards, so a[i] is used at most once
            ++*steps;
            if (can[s - a[i]])
                can[s] = true;
        }
    bool found = can[t];
    free(can);
    return found;
}

int main(void) {
    int small[] = {3, 5, 7, 11}, big[] = {3000, 5000, 7000, 11000};
    long steps;
    bool found = subset_sum(small, 4, 13, &steps);
    printf("T = 13: %s, %ld steps\n", found ? "yes" : "no", steps);
    found = subset_sum(small, 4, 15, &steps);
    printf("T = 15: %s, %ld steps\n", found ? "yes" : "no", steps);
    found = subset_sum(big, 4, 15000, &steps);
    printf("T = 15000: %s, %ld steps\n", found ? "yes" : "no", steps);
}
```

</details>

```text output-of="subset_dp"
T = 13: no, 30 steps
T = 15: yes, 38 steps
T = 15000: yes, 34004 steps
```

No subset of 3, 5, 7 and 11 adds up to 13, while $3 + 5 + 7 = 15$. The third call solves the same instance with every number multiplied by 1000. The answer cannot change, yet the work grows from 38 steps to 34,004, almost 900 times as much. The input, meanwhile, grew by only about 10 bits per number, since $\log_2 1000 \approx 9.97$: the target 15 takes 4 bits and 15,000 takes 14.

In general, a target written with $b$ bits can be as large as $2^b - 1$, so the table has up to $2^b$ entries, and $O(nT)$ is exponential in the length of the input. An algorithm whose running time is polynomial in the numeric values of its input, though not in their length, is called **pseudo-polynomial**. It would be polynomial if the numbers were written in unary, as $T$ tally marks. The term has come up twice before, for [coin change](/dynamic-programming#coin-min) and for the [knapsack table](/dynamic-programming-patterns#knapsack); the program above shows the reason behind it.

For practice this is good news. When the capacity or target is modest, say up to a few million, the table stays fast. The hardness of knapsack lives entirely in instances with huge numbers.

> [!DEEPER] Going deeper: weak and strong NP-completeness
>
> Problems such as subset sum and knapsack, which are NP-complete but have pseudo-polynomial algorithms, are called **weakly NP-complete**. A problem is **strongly NP-complete** if it stays NP-complete even when every number in the input is bounded by a polynomial in the input length. TSP with integer distances is an example, because Hamiltonian cycle reduces to it using only the distances 1 and 2. A strongly NP-complete problem has no pseudo-polynomial algorithm unless P = NP. Knapsack's pseudo-polynomial table also gives a fully polynomial approximation scheme: divide all values by a scale factor, round down, and solve exactly with a table indexed by value, which yields a $(1 - \varepsilon)$-optimal answer in time polynomial in $n$ and $1/\varepsilon$.

<Quiz id="q6" />

## Coping with NP-hard problems {#coping}

An NP-hardness proof says that no algorithm is known that is exact, fast and correct on every input. Practical methods give up one of the three, or use structure that the worst case lacks.

**Look at the instance first.** The instances that arise in practice are often far from the worst case. With $n \le 20$, the $2^{20} = 1{,}048{,}576$ subsets can all be listed, and a dynamic program over subsets solves the travelling salesman problem in $O(n^2 2^n)$ time, the [bitmask DP](/dynamic-programming-patterns#bitmask-dp). Small numbers allow a pseudo-polynomial table. Special graphs help too: vertex cover and independent set are solved by [dynamic programming on trees](/dynamic-programming-patterns#tree-dp), and colouring with 2 colours is the bipartite check.

### Exact search with a small parameter {#exact-search}

[Backtracking](/backtracking) with good pruning, and [branch and bound](/backtracking#branch-and-bound), solve many instances far faster than the worst case. A clean example is vertex cover with a small bound $k$. Any uncovered edge $(u, v)$ needs $u$ or $v$ in the cover, so the search branches on those two choices and lowers $k$ by one.

```c id="cover-within"
// exact: is there a cover with at most k more vertices? branch on an uncovered edge
bool cover_within(bool in[], int k, long *calls) {
    ++*calls;
    for (int e = 0; e < E; e++) {
        int u = edge[e][0], v = edge[e][1];
        if (in[u] || in[v])
            continue;
        if (k == 0)
            return false;                 // an edge is uncovered and no vertex is left
        for (int side = 0; side < 2; side++) {
            int w = edge[e][side];        // every cover contains u or v
            in[w] = true;
            if (cover_within(in, k - 1, calls))
                return true;              // keep w in the cover
            in[w] = false;
        }
        return false;
    }
    return true;                          // every edge is covered
}
```

The search tree has depth at most $k$ and two branches per node, so it makes at most $2^{k+1} - 1$ calls, each scanning the $m$ edges. The total is $O(2^k m)$: exponential in $k$ but linear in the size of the graph. Trying $k = 0, 1, 2, \dots$ on the graph of Figure 1, the program below answers no for $k = 0$, 1 and 2, with 1, 3 and 7 calls, and yes for $k = 3$ after 15 calls, the most a search with $k = 3$ can make. It finds the cover $\{1, 2, 3\}$, and by the complement rule, the largest independent set has $7 - 3 = 4$ vertices. Problems that become fast when some parameter is small are called fixed-parameter tractable.

### Approximation with a guarantee {#approximation}

An **approximation algorithm** runs in polynomial time and returns an answer within a proven factor of the optimum. For vertex cover, a simple rule gives a factor of 2: scan the edges, and whenever an edge has neither endpoint in the cover, add both endpoints.

```c id="approx-cover"
// 2-approximation: take both ends of every edge that is still uncovered
int approx_cover(bool in[]) {
    int size = 0;
    for (int v = 0; v < N; v++)
        in[v] = false;
    for (int e = 0; e < E; e++) {
        int u = edge[e][0], v = edge[e][1];
        if (!in[u] && !in[v]) {
            in[u] = in[v] = true;
            size += 2;
        }
    }
    return size;
}
```

<details><summary>Full program</summary>

```c title="vertex_cover.c"
#include <stdbool.h>
#include <stdio.h>

enum { N = 7, E = 6 };
static const int edge[E][2] = {{0, 1}, {0, 2}, {0, 3}, {1, 4}, {2, 5}, {3, 6}};

// 2-approximation: take both ends of every edge that is still uncovered
int approx_cover(bool in[]) {
    int size = 0;
    for (int v = 0; v < N; v++)
        in[v] = false;
    for (int e = 0; e < E; e++) {
        int u = edge[e][0], v = edge[e][1];
        if (!in[u] && !in[v]) {
            in[u] = in[v] = true;
            size += 2;
        }
    }
    return size;
}

// exact: is there a cover with at most k more vertices? branch on an uncovered edge
bool cover_within(bool in[], int k, long *calls) {
    ++*calls;
    for (int e = 0; e < E; e++) {
        int u = edge[e][0], v = edge[e][1];
        if (in[u] || in[v])
            continue;
        if (k == 0)
            return false;                 // an edge is uncovered and no vertex is left
        for (int side = 0; side < 2; side++) {
            int w = edge[e][side];        // every cover contains u or v
            in[w] = true;
            if (cover_within(in, k - 1, calls))
                return true;              // keep w in the cover
            in[w] = false;
        }
        return false;
    }
    return true;                          // every edge is covered
}

void print_set(const char *name, const bool in[]) {
    printf("%s:", name);
    for (int v = 0; v < N; v++)
        if (in[v])
            printf(" %d", v);
    printf("\n");
}

int main(void) {
    bool in[N];
    int size = approx_cover(in);
    printf("2-approximation, %d vertices\n", size);
    print_set("approximate cover", in);
    for (int k = 0; k <= N; k++) {
        long calls = 0;
        for (int v = 0; v < N; v++)
            in[v] = false;
        bool ok = cover_within(in, k, &calls);
        printf("k = %d: %s, %ld calls\n", k, ok ? "yes" : "no", calls);
        if (ok) {
            print_set("smallest cover", in);
            printf("largest independent set: %d vertices\n", N - k);
            break;
        }
    }
}
```

```text output-of="vertex_cover"
2-approximation, 6 vertices
approximate cover: 0 1 2 3 5 6
k = 0: no, 1 calls
k = 1: no, 3 calls
k = 2: no, 7 calls
k = 3: yes, 15 calls
smallest cover: 1 2 3
largest independent set: 4 vertices
```

</details>

> [!THEOREM] The matching rule is a 2-approximation
>
> The rule returns a vertex cover with at most twice as many vertices as a smallest vertex cover.

**Why.** The result is a cover, because an edge that was skipped already had an endpoint in it. The edges whose endpoints were added share no endpoints with each other, since an edge is taken only when both its ends are still unused; such a set of edges is a **matching**. Every vertex cover, including a smallest one, must contain at least one endpoint of each matched edge, and these endpoints are all different. So if $t$ edges were matched, the optimum has at least $t$ vertices, and the rule returns $2t$ of them.

On the graph of Figure 1 the edges $(0, 1)$, $(2, 5)$ and $(3, 6)$ are matched, so the rule returns the 6 vertices $\{0, 1, 2, 3, 5, 6\}$, while the optimum is $\{1, 2, 3\}$ with 3. Here the factor 2 is reached exactly, as Figure 5 shows.

![The seven-vertex graph of Figure 1 drawn twice. Left: the three matched edges, 0 to 1, 2 to 5 and 3 to 6, are drawn thick, and their six endpoints are shaded as the approximate cover. Right: the smallest cover, vertices 1, 2 and 3, shaded. Each matched edge on the left contains a different vertex of the cover on the right.](figures/vc-approx.svg)

*Figure 5. The 2-approximation (left) takes both ends of 3 matched edges. Any cover (right) needs a different vertex for each matched edge, so the optimum is at least 3.*

> [!DEEPER] Going deeper: how good can approximation get?
>
> The obvious greedy rule for vertex cover, "take a vertex of highest degree, delete it, repeat", has no constant guarantee: on suitably built graphs its answer is a factor of order $\log n$ away from the optimum. For the travelling salesman problem with distances that obey the triangle inequality, doubling a [minimum spanning tree](/minimum-spanning-trees#applications) gives a tour at most twice the optimum, and Christofides' algorithm improves the factor to 3/2. Without the triangle inequality, no polynomial algorithm can guarantee any constant factor unless P = NP, because such an algorithm, run on the distance-1-or-2 instances built from Hamiltonian cycle with the 2 replaced by a huge number, would detect Hamiltonian cycles.

<Quiz id="q7" />

### Heuristics and solvers {#heuristics}

When no guarantee is needed, heuristics often give excellent answers. Local search starts from any solution and keeps applying small improvements; for TSP the classic move, 2-opt, reverses a stretch of the tour whenever that shortens it. Simulated annealing and genetic algorithms add randomness to escape poor local optima. None of these comes with a bound, so they are judged on real data.

Much industrial work goes to general solvers instead. Modern SAT solvers and integer linear programming solvers handle many real instances with very large numbers of variables, because real instances have structure that random worst cases lack. Encoding a scheduling or routing problem for such a solver is often the fastest route to a working system. Changing the problem helps as well: relax a constraint, accept the best answer found within a time limit, or split the instance into independent parts.


## P versus NP {#p-vs-np}

Whether P equals NP, that is, whether every problem whose answers can be checked quickly can also be solved quickly, is the central open question of computer science. It has been open since Cook stated it in 1971, and in 2000 the Clay Mathematics Institute named it one of its seven Millennium Prize Problems, with a prize of one million US dollars for a solution.

If P = NP, search would be no harder than checking, up to a polynomial. Every NP-complete problem in this chapter would have a polynomial algorithm, and finding the secret key of a cipher from a known message and its encryption, which is an NP search because a proposed key is easy to test, would become feasible in principle. Most researchers expect P ≠ NP, which would mean that no NP-complete problem has a polynomial-time algorithm.

Quantum computers do not settle the question in practice. Shor's algorithm factors integers in polynomial time on a quantum computer, but factoring is not known to be NP-complete and is widely believed not to be. For unstructured search, such as trying all $2^n$ assignments, Grover's algorithm needs about $2^{n/2}$ steps, and that square-root speed-up is provably the best possible for a black-box search, so the time stays exponential. [Quantum computers from first principles](/quantum-computers-from-first-principles-what-they-are-and-what-they-provably-run-faster) explains both algorithms and what they do not do.

> [!DEEPER] Going deeper: problems between P and NP-complete
>
> If P ≠ NP, Ladner's theorem guarantees problems in NP that are neither in P nor NP-complete. No natural problem is known to be of this kind, but factoring and graph isomorphism are the usual candidates: both are in NP, neither has a known polynomial algorithm, and neither is believed to be NP-complete. In 2002 a different number problem, deciding whether $N$ is prime, was shown to be in P by the AKS algorithm, after decades in which only randomised polynomial tests were known.

<Quiz id="q8" />

## Interview questions {#interview}

**Problem 1.** "Is the 0/1 knapsack problem solvable in polynomial time? The DP runs in $O(nW)$."

> [!SOLUTION] Show solution
>
> 1. The input has $n$ items and a capacity $W$ written in about $\log_2 W$ bits, so the input length is about $n$ times the bit length of the numbers.
> 2. The table has $n \times (W + 1)$ entries. With $W$ written in $b$ bits, $W$ can be close to $2^b$, so the work is exponential in $b$:
>
>    $$
>    nW \approx n \cdot 2^{b}.
>    $$
>
> 3. So the DP is pseudo-polynomial. The decision version of knapsack is NP-complete, and a polynomial algorithm for it would prove P = NP. The DP is still the right tool whenever $W$ is small.

**Problem 2.** "What does NP-complete mean, and how would you prove that a new problem is NP-complete?"

> [!SOLUTION] Show solution
>
> 1. A decision problem is NP-complete if it is in NP, meaning yes-answers have witnesses checkable in polynomial time, and every problem in NP reduces to it in polynomial time.
> 2. To prove a new problem $X$ NP-complete, give a witness and a polynomial verifier for $X$, then reduce a known NP-complete problem $Y$ to $X$:
>
>    $$
>    Y \le_p X.
>    $$
>
> 3. The reduction must map yes-instances to yes-instances and no-instances to no-instances, and run in polynomial time. Reducing $X$ to SAT instead proves only that $X$ is in NP.

**Problem 3.** "You must solve an NP-hard problem in production. What do you do?"

> [!SOLUTION] Show solution
>
> 1. Check the real instances: their size, the size of the numbers, and any structure such as trees, bipartite graphs or a small parameter. A small $n$ allows exhaustive search or a bitmask DP; small numbers allow a pseudo-polynomial table.
> 2. If the instances are large, decide whether an exact answer is needed. If it is, use backtracking with pruning, branch and bound, or a SAT or integer programming solver with a time limit.
> 3. If a near-optimal answer is acceptable, use an approximation algorithm with a guarantee, such as the matching rule for vertex cover, or a heuristic such as local search, measured on real data.
> 4. Consider relaxing the problem itself, for example by dropping a constraint or returning the best answer found so far.

**Problem 4.** LeetCode 416, Partition Equal Subset Sum, which [Dynamic programming patterns](/dynamic-programming-patterns#interview) solves with a table, asks whether an array can be split into two parts with equal sums. This is subset sum with $T$ equal to half the total, an NP-complete problem. The constraints allow up to 200 numbers, each between 1 and 100. Why does a DP pass?

> [!SOLUTION] Show solution
>
> 1. The total is at most $200 \times 100 = 20{,}000$, so the target is at most 10,000.
> 2. The table of the [knapsack section](#pseudo-polynomial) then makes at most
>
>    $$
>    \begin{aligned}
>    n \cdot T &\le 200 \times 10{,}000\\
>    &= 2{,}000{,}000
>    \end{aligned}
>    $$
>
>    steps, which takes milliseconds.
> 3. The small values make the pseudo-polynomial algorithm fast. The constraints of a problem often say which escape route is intended: LeetCode 698, Partition to K Equal Sum Subsets, allows only 16 numbers, so a search over the $2^{16} = 65{,}536$ subsets works, and LeetCode 847, Shortest Path Visiting All Nodes, allows 12 nodes, so a BFS over $12 \times 2^{12} = 49{,}152$ states of the form (node, set visited) works.

The [practice roadmap](/125-essential-problems-from-leetcode) collects these and the other problems of the series by pattern.

## Sources {#sources}

- S. A. Cook, "The complexity of theorem-proving procedures", Proceedings of the Third Annual ACM Symposium on Theory of Computing, 1971, pp. 151–158.
- L. A. Levin, "Universal sequential search problems", Problems of Information Transmission 9(3), 1973.
- R. M. Karp, "Reducibility among combinatorial problems", in Complexity of Computer Computations, Plenum Press, 1972, pp. 85–103.
- M. R. Garey and D. S. Johnson, Computers and Intractability: A Guide to the Theory of NP-Completeness, W. H. Freeman, 1979.
- T. H. Cormen, C. E. Leiserson, R. L. Rivest and C. Stein, Introduction to Algorithms, chapter on NP-completeness, for the vertex cover approximation and the chain of reductions.
