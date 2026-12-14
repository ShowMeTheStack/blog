---
title: "Deadlock Avoidance: Safe States and the Banker's Algorithm"
slug: "bankers-algorithm"
date: "2024-03-09T04:24:36.555Z"
updated: "2026-12-13"
description: "Deadlock avoidance refuses a request when granting it could later trap the processes, even if the instances are free. This chapter defines safe states, explains why they cannot deadlock, and works through the Banker's algorithm and the claim-edge test step by step."
tags: [operating-systems, deadlock, deadlock-avoidance, bankers-algorithm, safe-state, resource-allocation, claim-edge]
series: "Operating Systems"
series_order: 27
teaches: [deadlock-avoidance, bankers-algorithm, safe-state, safe-sequence, bankers-data-structures, safety-algorithm, resource-request-algorithm, complexity-mn2, safe-sequence-enumeration, claim-edges, rag-avoidance]
mentions: [deadlock, necessary-conditions, deadlock-prevention, resource-allocation-graph, deadlock-detection, unsafe-state, starvation, lock-ordering]
prerequisites: [deadlock]
merged_from: [bankers-algorithm, deadlock-avoidance]
---

[Deadlock prevention](/deadlock-prevention) removes one of the [four necessary conditions](/deadlock#conditions) by limiting how processes may ask for resources. Under deadlock avoidance all four conditions can still hold. Instead, each process declares in advance the most it will ever need, and the operating system refuses any request that could lead to deadlock later, even when the requested instances are free.

The Banker's algorithm asks one question before every grant: if each process later asked for everything it declared, would there still be an order in which all of them could finish? A bank with fixed cash works the same way: it makes a loan only if it could still let every customer draw the rest of its credit limit and repay, one after another. The free instances play the role of the cash, and each declared maximum is a credit limit. Dijkstra described the algorithm for one resource type, and Habermann extended it to several.

**Prerequisites:** [Deadlocks](/deadlock) for the four necessary conditions and for how a [resource-allocation graph](/deadlock#rag) draws processes and resources.

## A banker with 12 units {#twelve-units}

The idea is easiest to see with one resource type, where every quantity is a single number. In this textbook example, three processes share 12 instances of one resource. Each has declared its maximum, holds some instances now, and may ask for the difference later.

- P0 has Max 10, holds 5, and can still ask for 5.
- P1 has Max 4, holds 2, and can still ask for 2.
- P2 has Max 9, holds 2, and can still ask for 7.

The processes hold $5 + 2 + 2 = 9$ instances, so 3 are free. The banker asks whether it could serve every process even if each asked for everything it may still ask for.

- With 3 free, only P1, which may ask for 2, can be served in full.
- P1 takes its 2, finishes and returns the 4 it then holds, so the free count becomes $3 - 2 + 4 = 5$.
- With 5 free, P0 can be served, since it may ask for exactly 5. When it finishes, 10 are free.
- With 10 free, P2 can be served. When it finishes, all 12 are free.

The order P1, P0, P2 therefore lets every process finish. Each finish raises the free count by what the process held before, since it takes its remaining amount and returns it with the rest.

Now suppose P2 is given one more instance, so it may still ask for 6 and 2 instances are free. P1 still fits and leaves 4 free, but then neither P0 (5) nor P2 (6) can be served, so no order lets everyone finish.

![Top: three bars, one per process, each as long as its Max. The filled part is what the process holds and the outlined part is what it may still ask for: P0 holds 5 of 10, P1 holds 2 of 4, P2 holds 2 of 9, and 3 units are free. Bottom left, the safe case: P1 takes 2 and returns 4, so 3 − 2 + 4 = 5 are free; P0 takes 5 and returns 10, so 5 − 5 + 10 = 10 are free; P2 takes 7 and returns 9, so 10 − 7 + 9 = 12 are free. Bottom right, the case where P2 holds one more unit: 2 are free, P1 takes 2 and returns 4, so 2 − 2 + 4 = 4 are free, and then P0 needs 5 and P2 needs 6, so the processes are stuck.](figures/twelve-units.svg)

*Figure 1. The 12-unit example. The free count at each step decides who can be served next. Right: the same state after P2 receives one more unit.*

**Safe sequences and safe states.** An order of all the processes is a **safe sequence** if each process in turn can be given everything it may still ask for, using the free instances plus those returned by the processes before it. A state is **safe** if at least one safe sequence exists, and **unsafe** otherwise. The 12-unit state is safe, with the single safe sequence $\langle P_1, P_0, P_2 \rangle$, and the state after P2's extra instance is unsafe.

A safe sequence does not say when the processes run. They keep running concurrently; the sequence only shows that the banker could serve them one after another if each demanded its full remaining amount.

The banker grants a request only if the state after the grant is still safe. In the 12-unit state, a request by P2 for one more instance is therefore refused, although 3 instances are free.

**Problem.** Three processes share one resource type. P0 has Max 9 and holds 3, P1 has Max 4 and holds 2, and P2 has Max 7 and holds 2. What is the smallest total number of units for which this state is safe?

> [!SOLUTION] Show solution
>
> 1. Add up what the processes hold and compute what each may still ask for:
>
>    $$
>    \begin{aligned}
>    \text{held} &= 3 + 2 + 2 = 7,\\
>    \text{P0: } 9 - 3 &= 6,\\
>    \text{P1: } 4 - 2 &= 2,\\
>    \text{P2: } 7 - 2 &= 5.
>    \end{aligned}
>    $$
>
>    With $T$ units in total, $T - 7$ are free.
>
> 2. Try $T = 9$, so 2 units are free. Only P1 fits, and when it finishes the free count becomes
>
>    $$
>    2 - 2 + 4 = 4,
>    $$
>
>    less than both remaining amounts, 6 and 5. So 9 units are not enough, and smaller totals fail too, because fewer free units can only make the scan stop sooner.
>
> 3. Try $T = 10$, so 3 units are free. P1 fits first and the count becomes 5. P2 fits next and the count becomes 7, and then P0 fits:
>
>    $$
>    \begin{aligned}
>    \text{P2: } 5 &\le 5,\\
>    \text{P0: } 6 &\le 7.
>    \end{aligned}
>    $$
>
> 4. The smallest total is 10.

The general version, the fewest units that rule out deadlock for $n$ processes that each need at most $k$, is derived in [Deadlock prevention](/deadlock-prevention#enough-units), and [the deadlock practice chapter](/deadlock-practice#resource-bounds) works more problems of this kind.

## Several resource types: four tables {#model}

With several resource types, the numbers of the 12-unit example become vectors with one entry per type. There are $n$ processes $P_0, \dots, P_{n-1}$ and $m$ resource types, called A, B and C in the examples. The banker keeps four tables, and each request brings one more vector.

- **Available** is a vector of length $m$. $\text{Available}[j]$ is the number of instances of type $j$ that are free.
- **Max** is an $n \times m$ matrix. $\text{Max}[i][j]$ is the most instances of type $j$ that $P_i$ may hold at once, declared before it starts.
- **Allocation** is an $n \times m$ matrix. $\text{Allocation}[i][j]$ is the number of instances of type $j$ that $P_i$ holds now.
- **Need** is an $n \times m$ matrix with $\text{Need}[i][j] = \text{Max}[i][j] - \text{Allocation}[i][j]$, the most that $P_i$ may still ask for.
- **Request** is what a process asks for right now, at most its Need and often much smaller.

A row is written with a subscript: $\text{Allocation}_i$ is everything $P_i$ holds, and $\text{Need}_i$ is what it may still ask for. The vector $\text{Total}$ gives the number of instances of each type.

**Comparing vectors.** For vectors $X$ and $Y$ of length $m$, $X \le Y$ means $X[j] \le Y[j]$ for every $j$. The order is partial: neither of $(1,0)$ and $(0,1)$ is $\le$ the other. So a process whose Need exceeds the free instances in a single column does not fit, however much room the other columns have.

**The T0 snapshot.** The running example is the standard one from the same textbook, with five processes and $\text{Total} = (10,5,7)$. At a moment called T0 the tables are:

```text
     Alloc   Max     Need
     A B C   A B C   A B C
P0   0 1 0   7 5 3   7 4 3
P1   2 0 0   3 2 2   1 2 2
P2   3 0 2   9 0 2   6 0 0
P3   2 1 1   2 2 2   0 1 1
P4   0 0 2   4 3 3   4 3 1
sum  7 2 5
```

For P1, $\text{Need}_1 = (3,2,2) - (2,0,0) = (1,2,2)$. Every instance is either held or free, so Available is Total minus the column sums of Allocation:

$$
\begin{aligned}
\text{Available} &= \text{Total}\\
&\quad - \textstyle\sum_{i} \text{Allocation}_i\\
&= (10,5,7) - (7,2,5)\\
&= (3,3,2).
\end{aligned}
$$

The Max rows add up to (25,12,12), far more than Total (10,5,7), because avoidance lets the declared maxima overcommit the system as a bank's credit limits exceed its cash.

Two invariants follow directly from the definitions and hold in every state, the first for every $i$:

$$
\begin{aligned}
\text{Max}_i &= \text{Allocation}_i + \text{Need}_i,\\
\text{Total} &= \text{Available}\\
&\quad + \textstyle\sum_{i} \text{Allocation}_i.
\end{aligned}
$$

The second gives a cheap check on any trace, because Work must equal Total once every process has finished; a table that breaks an invariant, for example with a negative Need, describes no reachable state and should be rejected.

<Quiz id="q1" />

### Safe states with several resource types {#safe-state}

The definitions from the 12-unit example carry over unchanged, with $\le$ read column by column. A sequence $\langle P_{s_1}, \dots, P_{s_n} \rangle$ that contains every process once is a safe sequence if, for every $k = 1, \dots, n$,

$$
\begin{aligned}
\text{Need}_{s_k} \le{} &\text{Available}\\
&+ \textstyle\sum_{\ell<k} \text{Allocation}_{s_\ell} .
\end{aligned}
$$

The right-hand side, the free instances plus everything returned so far, is called **Work**. Not every order has to work: at T0 the order P1, P0 fails at the second step, because P0 needs 7 instances of A and only 5 are free then, yet the state is safe.

![Three nested regions. All states split into a safe region and an unsafe region, and the deadlocked states form a smaller region inside the unsafe one. The T0 snapshot and the 12-unit state with 3 free lie in the safe region. The 12-unit state after P2's extra unit lies in the unsafe region, outside the deadlocked part.](figures/state-space.svg)

*Figure 2. Safe and unsafe states partition all states, and the deadlocked states lie inside the unsafe ones.*

## Why a safe state cannot deadlock {#safe-implies-no-deadlock}

The banker's rule, to grant a request only if the state stays safe, keeps deadlock out under four assumptions. The algorithm cannot check A2 and A3, so they are obligations on the processes and the hardware.

- **A1.** Each process declares $\text{Max}_i \le \text{Total}$ before it starts. A larger declaration is refused at admission, since that Need could never fit.
- **A2.** A process that is not blocked keeps running, and one that has received its full Need finishes in finite time and releases everything.
- **A3.** Resource instances do not disappear. Processes may arrive and leave, as the section on [limits](#limits) explains.
- **A4.** Every request satisfies $\text{Request}_i \le \text{Need}_i$. A request that breaks this rule is an error and is rejected.

> [!THEOREM] Safe states cannot deadlock
>
> Under A1 to A4, a system that starts in a safe state and grants only requests that leave it in a safe state never deadlocks.

The reason is the 12-unit order again. In a safe state the first process of a safe sequence fits in what is free, and when it finishes it returns enough for the next one, and so on, so no group of processes can wait on each other forever. A request from that first process always passes the banker's test, so the refusals cannot stall everyone either.

The guarantee covers the system as a whole. A process with a large Need can be refused again and again while others come and go; that is starvation, and it needs a separate fairness rule. The full proof uses the request algorithm and is given in the section [Proof that the banker never deadlocks](#safety-proof).

### Why an unsafe state is not yet a deadlock {#unsafe-not-deadlock}

Since a safe state has no deadlock, every deadlocked state is unsafe, as drawn in Figure 2. The converse does not hold, because the safety test uses Need, the most a process may still ask for, while a deadlock depends on its current Request, which can be much smaller.

In the unsafe 12-unit state, P0, P1 and P2 hold 5, 2 and 3 units, 2 are free, and the Needs are 5, 2 and 6. Figure 3 follows two possible futures.

- **Future 1: every process asks for its full Need.** P1 takes the 2 free units, finishes and releases 4. P0 asks for 5 and P2 asks for 6 while only 4 are free, so both block and stay blocked. This is a deadlock.
- **Future 2: P0 needs only one more unit after all.** P0 takes 1 unit, finishes and releases 6, which leaves 7 free. Then P1 and P2 can finish in turn, and every process completes.

![An unsafe state with 12 units, 2 free, holdings 5, 2, 3 and Needs 5, 2, 6 branches into two columns. In the left column P1 takes 2 and finishes, leaving 4 free, then P0 asks for 5 and P2 asks for 6, and both block: a deadlock. In the right column P0 takes 1 and finishes, leaving 7 free, then P1 and P2 take what they need and finish, so all processes complete.](figures/unsafe-two-futures.svg)

*Figure 3. One unsafe state has two possible futures, and the outcome depends on what the processes request.*

Since the same state allows both outcomes, "unsafe" means that the banker can no longer guarantee that everyone finishes.

The worst case can occur from every unsafe state: if each process asks for its whole remaining Need at once and releases nothing until it finishes, the processes left over when the safety scan gets stuck block forever. Refusing exactly the unsafe states is therefore the least restrictive policy that guarantees freedom from deadlock when the system knows only each process's Max.

<Quiz id="q2" />

## The safety algorithm {#safety-algorithm}

The safety algorithm decides whether a safe sequence exists by building one greedily, exactly as in the 12-unit example.

```text
1. Work := Available
   Finish[i] := false for every i
2. Find an i with Finish[i] = false
   and Need_i <= Work.
   If there is none, go to step 4.
3. Assume P_i gets its remaining Need,
   runs to completion and releases
   everything it holds:
   Work := Work + Allocation_i
   Finish[i] := true
   Go to step 2.
4. The state is safe if
   Finish[i] = true for every i.
```

Step 3 adds only $\text{Allocation}_i$ to Work, because the process first takes $\text{Need}_i$ out of Work and, when it finishes, returns $\text{Allocation}_i + \text{Need}_i = \text{Max}_i$.

### Trace on the T0 snapshot {#trace-t0}

The trace below runs the algorithm on T0, with Work starting at Available (3,3,2). In step 2 it takes the lowest-index process that fits and scans again from P0 after each finish. A "tie", where Need equals Work exactly, still fits because the test is $\le$. In the result column, +(x,y,z) is the Allocation added to Work when the process finishes.

| Work | Process, Need: result |
|:--|:--|
| (3,3,2) | P0 (7,4,3): no, A: 7 > 3 |
| (3,3,2) | P1 (1,2,2): fits, +(2,0,0) |
| (5,3,2) | P0 (7,4,3): no, A: 7 > 5 |
| (5,3,2) | P2 (6,0,0): no, A: 6 > 5 |
| (5,3,2) | P3 (0,1,1): fits, +(2,1,1) |
| (7,4,3) | P0 (7,4,3): tie, +(0,1,0) |
| (7,5,3) | P2 (6,0,0): fits, +(3,0,2) |
| (10,5,5) | P4 (4,3,1): fits, +(0,0,2) |
| (10,5,7) | all finished |

Every process finishes, so T0 is safe, with the safe sequence $\langle P_1, P_3, P_0, P_2, P_4 \rangle$. The final Work (10,5,7) equals Total, which confirms the additions.

![Six stacked rows, one per step of the safety check at T0. Each row shows Work as three horizontal bars for A, B and C and the Need of the next process as an outline inside them. Work grows from (3,3,2) through (5,3,2), (7,4,3), (7,5,3) and (10,5,5) to (10,5,7). The third row is highlighted: P0's Need (7,4,3) equals Work (7,4,3) exactly.](figures/work-trace-t0.svg)

*Figure 4. Work at each step of the T0 trace. The highlighted row is the tie that lets P0 finish.*

The textbook gives the sequence $\langle P_1, P_3, P_4, P_2, P_0 \rangle$, which is also safe: after P1 and P3, Work is (7,4,3), and P4, P2 and P0 fit in turn. A state can have many safe sequences, so check a sequence against the definition before calling it wrong.

<ProsesReplay input="verify/proses/t0-safety.json" label="Replay the T0 safety check in Proses" />

Proses scans the processes in passes and does not go back to P0 after each finish. After P1 it continues down the table: P2 does not fit, P3 and P4 do, and only then does the next pass reach P0. It therefore reports ⟨P1, P3, P4, P0, P2⟩, a third safe sequence of T0. The order differs from the trace above, but the verdict is the same and Work ends at (10,5,7).

The tie matters in code. An implementation that writes $<$ in place of $\le$ rejects every tie, and on T0 it gets stuck on P0 and reports this safe state as unsafe; tests without ties cannot catch that bug. [Deadlock practice](/deadlock-practice#strict-bug) traces it.

The program below runs the same scan, with the list `left` of unfinished processes in place of Finish. The `else` branch of the `for` loop runs only when no process fits.

```python
def leq(x, y):
    pairs = zip(x, y)
    return all(a <= b for a, b in pairs)

def is_safe(avail, need, alloc):
    work = list(avail)
    left = list(range(len(need)))
    order = []
    while left:
        for i in left:
            if leq(need[i], work):
                break
        else:  # no process fits
            return False, order
        work = [w + a for w, a
                in zip(work, alloc[i])]
        left.remove(i)
        order.append(i)
    return True, order

alloc = [[0, 1, 0], [2, 0, 0], [3, 0, 2],
         [2, 1, 1], [0, 0, 2]]
need = [[7, 4, 3], [1, 2, 2], [6, 0, 0],
        [0, 1, 1], [4, 3, 1]]
print(is_safe([3, 3, 2], need, alloc))
```

It prints `(True, [1, 3, 0, 2, 4])`, the sequence traced above. The section on requests adds more functions to this program.

### Why the choice of process does not matter {#greedy-is-enough}

The trace and the textbook found different safe sequences. Two facts show that no choice in step 2 can strand the other processes.

**(a) Work only grows.** Each finish adds $\text{Allocation}_i$, which has no negative entries, so a process that fits now still fits after any later finish.

**(b) Any eligible process can go first.** If a state is safe and a process $p$ fits now, then some safe sequence starts with $p$, because letting $p$ finish first only adds its Allocation to everyone else's Work. The box below proves this.

So whichever eligible process the algorithm picks, the rest can still be completed in some safe order, and a single greedy pass decides safety. T0 has 16 safe sequences, 8 starting with P1 and 8 with P3, the only processes that fit Available (3,3,2). Figure 5 draws them as a tree in which every branch reaches full depth, and [Deadlock practice](/deadlock-practice#one-type) counts them with a backtracking search.

![A tree drawn from left to right. The root T0 has two children, P1 and P3. Each branch continues through the processes that fit at that point, and every branch reaches the fifth level. The 16 leaves are numbered 1 to 16 on the right.](figures/safe-sequence-tree-t0.svg)

*Figure 5. All safe sequences of T0. Each path from the root to a numbered leaf is one safe sequence.*

> [!DEEPER] Going deeper: the exchange argument
>
> **Exchange.** Let $S$ be a safe sequence and let $p$ fit now, meaning $\text{Need}_p \le \text{Available}$. Build $S'$ by moving $p$ to the front and keeping the others in their old order. A process $q$ that came before $p$ in $S$ now also has $p$ ahead of it, so its Work is larger by $\text{Allocation}_p$ and $q$ still fits. A process that came after $p$ has the same set of processes ahead of it, so its Work is unchanged. Process $p$ fits at the front by assumption, so $S'$ is safe.
>
> **Induction.** Applied to the unfinished processes and the current Work, the exchange shows that they can still be completed starting with whichever eligible process the algorithm picks. So on a safe state the algorithm never gets stuck, and if it does get stuck, no safe sequence exists.
>
> A common interview trap is to conclude that every order of the processes works in a safe state. At T0 the order P1, P0 fails although the state is safe; what is guaranteed is that choosing any process that fits never leads to a dead end.

> [!PROSES] Practice in Proses
> - [Banker: safety, four types](proses:setup/deadlock/7) runs the safety check row by row on a state with four resource types, so the vectors have one more column than in T0.
> - [Safe or unsafe?](proses:exercise/dl-x-safe-small) gives a small state, and you decide whether a safe sequence exists.
> - [Three finish, then nobody](proses:exercise/dl-x-seq-none) is a state where the scan finishes three processes and then stops, so the answer to the question for a safe sequence is none.

<Quiz id="q3" />

## The resource-request algorithm {#resource-request}

When $P_i$ asks for a vector $\text{Request}_i$, the banker runs three checks in order, and the result is one of four outcomes.

1. If $\text{Request}_i \not\le \text{Need}_i$, the outcome is **ERROR**. The process asked for more than it declared, which breaks A4.
2. If $\text{Request}_i \not\le \text{Available}$, the outcome is **WAIT**. Some requested instances are held by other processes now.
3. Otherwise the banker pretends to grant the request. Writing $r$ for $\text{Request}_i$, it sets

   $$
   \begin{aligned}
   \text{Available} &:= \text{Available} - r,\\
   \text{Allocation}_i &:= \text{Allocation}_i + r,\\
   \text{Need}_i &:= \text{Need}_i - r,
   \end{aligned}
   $$

   and runs the safety algorithm on the result. If the pretended state is safe, the outcome is **GRANT** and the new state is kept. If it is unsafe, the outcome is **REFUSE**: the old state is restored, and $P_i$ waits until some release lets the request be tried again.

WAIT and REFUSE both make the process wait. Under WAIT the instances are missing; under REFUSE they are free, but handing them out would leave no safe sequence. A release is the reverse of a grant: when $P_i$ gives back $x$, Available and $\text{Need}_i$ grow by $x$, $\text{Allocation}_i$ shrinks by $x$, and the banker tries the waiting requests again.

![A flowchart. "Process i requests r" leads to "Is r at most Need[i]?"; no leads to ERROR. Yes leads to "Is r at most Available?"; no leads to WAIT. Yes leads to "Pretend to grant", then to "Safety check: safe?"; no leads to REFUSE with roll back, and yes leads to GRANT.](figures/request-flowchart.svg)

*Figure 6. The resource-request algorithm. The checks run top to bottom, and the first failing check decides the outcome.*

### Trace: P1 asks for (1,0,2) {#trace-p1-request}

At T0, P1 asks for one more A and two more C, so $\text{Request}_1 = (1,0,2)$.

- Need check: it passes, because $(1,0,2) \le \text{Need}_1 = (1,2,2)$.
- Available check: it passes, because $(1,0,2) \le (3,3,2)$.
- Pretend: Available becomes $(3,3,2) - (1,0,2) = (2,3,0)$, $\text{Allocation}_1$ becomes $(2,0,0) + (1,0,2) = (3,0,2)$, and $\text{Need}_1$ becomes $(1,2,2) - (1,0,2) = (0,2,0)$.

The safety algorithm on the pretended state starts like this:

| Work | Process, Need: result |
|:--|:--|
| (2,3,0) | P0 (7,4,3): no, A: 7 > 2 |
| (2,3,0) | P1 (0,2,0): fits, +(3,0,2) |

Only P1's Need fits in Work (2,3,0): C is used up, so P3's (0,1,1) does not fit, and P0, P2 and P4 need more than 2 instances of A. After P1 finishes, Work is (5,3,2) and the other rows are unchanged, so the rest of the scan is the T0 trace after P1. The pretended state is safe, and the request is granted. From now on this state is called "after P1's grant".

<ProsesReplay input="verify/proses/p1-request.json" label="Replay P1's request in Proses" />

Proses prints the safe sequence of the pretended state in its pass order, and shows the same verdict and the same free instances after the grant.

In this new state, P4 asks for (3,3,0). The Need check passes, since $(3,3,0) \le (4,3,1)$. The Available check fails, since P4 asks for 3 instances of A and only 2 are free. The outcome is WAIT, and the safety algorithm does not run.

### The same request at two moments: P0 asks for (0,2,0) {#same-request-two-states}

Whether a request is granted depends on the whole state, including processes that take no part in it.

**At T0.** P0 asks for (0,2,0). Both checks pass, the pretended Available is (3,1,2), and $\text{Need}_0 = (7,2,3)$. P3 and P1 fit in turn, Work grows to (7,2,3), and P0, P2 and P4 follow, so the request is **granted**.

**After P1's grant.** P0 makes the same request. Both checks pass again, but the pretended Available is $(2,3,0) - (0,2,0) = (2,1,0)$, and every process fails in some column, as the bottom panel of Figure 7 shows. The request is **refused**, and P0 waits although the two instances of B it asked for are free.

![Two stacked panels. In the top panel, at T0, P0 asks for (0,2,0) and the pretended Available is (3,1,2). Rows P0, P1, P2 and P4 fail in the outlined column, and P3 fits, so the request is granted with 3 safe sequences. In the bottom panel, after P1's grant, the same request leaves Available (2,1,0), and every row fails: P0 in A, P1 in B, P2 in A, P3 in C and P4 in A. The request is refused.](figures/same-request-two-states.svg)

*Figure 7. The same request in two states. Each failing cell is outlined and named in the right-hand column.*

<ProsesReplay input="verify/proses/p0-refused.json" label="Replay the refused request in Proses" />

The button opens the state after P1's grant, so the request can be changed there and tried again. The difference lies in the rest of the state. At T0, P3 can finish with what is left and start a chain of releases. After P1's grant, C is exhausted, so P3 cannot finish, and the second unit of B taken by P0 is the unit that P1 needs.

For the same reason, two requests that would each be granted alone may not both be granted, because the second is judged against the state the first one leaves. The banker must therefore handle one request at a time, with the check and the grant or rollback in one critical section.

> [!WARNING] Common mistakes
>
> - Testing Max instead of Need ignores what a process already holds.
> - Granting because the instances are free skips the safety check, which is what refused P0's (0,2,0) after P1's grant.
> - Mixing up ERROR (above Need) and WAIT (above Available): P4's (3,3,0) is a WAIT, since it is within P4's Need.

[Deadlock practice](/deadlock-practice#three-types) has more request problems on tables like T0.

<Quiz id="q4" />

<Quiz id="q5" />

### The request check in code {#request-code}

The three checks fit in one short function. Add these functions to the safety program from the section on [the safety algorithm](#safety-algorithm); `request` returns the outcome together with the state that the banker keeps.

```python
def add(x, y):
    return [a + b for a, b in zip(x, y)]

def sub(x, y):
    return [a - b for a, b in zip(x, y)]

def request(avail, maxm, alloc, i, req):
    need = [sub(m, a) for m, a
            in zip(maxm, alloc)]
    if not leq(req, need[i]):
        return "ERROR", avail, alloc
    if not leq(req, avail):
        return "WAIT", avail, alloc
    # pretend to grant
    avail2 = sub(avail, req)
    alloc2 = [row[:] for row in alloc]
    alloc2[i] = add(alloc[i], req)
    need2 = [sub(m, a) for m, a
             in zip(maxm, alloc2)]
    if is_safe(avail2, need2, alloc2)[0]:
        return "GRANT", avail2, alloc2
    # unsafe: restore, P_i waits
    return "REFUSE", avail, alloc
```

<details><summary>Full program</summary>

```python
def leq(x, y):
    pairs = zip(x, y)
    return all(a <= b for a, b in pairs)

def is_safe(avail, need, alloc):
    work = list(avail)
    left = list(range(len(need)))
    order = []
    while left:
        for i in left:
            if leq(need[i], work):
                break
        else:  # no process fits
            return False, order
        work = [w + a for w, a
                in zip(work, alloc[i])]
        left.remove(i)
        order.append(i)
    return True, order

def add(x, y):
    return [a + b for a, b in zip(x, y)]

def sub(x, y):
    return [a - b for a, b in zip(x, y)]

def request(avail, maxm, alloc, i, req):
    need = [sub(m, a) for m, a
            in zip(maxm, alloc)]
    if not leq(req, need[i]):
        return "ERROR", avail, alloc
    if not leq(req, avail):
        return "WAIT", avail, alloc
    # pretend to grant
    avail2 = sub(avail, req)
    alloc2 = [row[:] for row in alloc]
    alloc2[i] = add(alloc[i], req)
    need2 = [sub(m, a) for m, a
             in zip(maxm, alloc2)]
    if is_safe(avail2, need2, alloc2)[0]:
        return "GRANT", avail2, alloc2
    # unsafe: restore, P_i waits
    return "REFUSE", avail, alloc

alloc = [[0, 1, 0], [2, 0, 0], [3, 0, 2],
         [2, 1, 1], [0, 0, 2]]
need = [[7, 4, 3], [1, 2, 2], [6, 0, 0],
        [0, 1, 1], [4, 3, 1]]
maxm = [[7, 5, 3], [3, 2, 2], [9, 0, 2],
        [2, 2, 2], [4, 3, 3]]

print(is_safe([3, 3, 2], need, alloc))
kind, av, al = request(
    [3, 3, 2], maxm, alloc, 1, [1, 0, 2])
print("P1 asks (1,0,2):", kind, av)
kind = request(av, maxm, al, 4,
               [3, 3, 0])[0]
print("P4 asks (3,3,0):", kind)
kind = request(av, maxm, al, 0,
               [0, 2, 0])[0]
print("P0 asks (0,2,0):", kind)
```

It prints the safety result for T0, then the three request outcomes traced above:

```text output-of="bankers"
(True, [1, 3, 0, 2, 4])
P1 asks (1,0,2): GRANT [2, 3, 0]
P4 asks (3,3,0): WAIT
P0 asks (0,2,0): REFUSE
```

</details>

The pretend step keeps both invariants, since $\text{Allocation}_i$ gains exactly what $\text{Need}_i$ and Available lose. The two earlier checks keep Available and $\text{Need}_i$ non-negative, and the rollback applies the same vector with opposite signs, so it restores every value.

### Proof that the banker never deadlocks {#safety-proof}

> [!DEEPER] Going deeper: the full proof of the theorem
>
> The theorem [Safe states cannot deadlock](#safe-implies-no-deadlock) follows in three steps and a progress argument.
>
> **Step 1: the policy keeps the state safe.** Let the current state be safe with safe sequence $S$. Three kinds of event change the state.
>
> - **A grant.** The banker grants only when the pretended state is safe.
> - **A partial release.** $P_k$ gives back $x \le \text{Allocation}_k$ and keeps running, so Available and $\text{Need}_k$ grow by $x$. Processes before $P_k$ in $S$ see Work larger by $x$, $P_k$ sees Work and Need both larger by $x$, and for processes after $P_k$ the changes cancel. $S$ is still safe.
> - **A process finishes and leaves.** Remove $P_k$ from $S$. No process sees a smaller Work.
>
> By induction over events, every state that the policy reaches is safe, provided the starting state is safe.
>
> **Step 2: a safe state contains no deadlocked set.** Call a nonempty set $D$ of processes deadlocked if each of them is blocked on a request that could not be met even after every process outside $D$ had finished. In symbols, for every $d \in D$:
>
> $$
> \begin{aligned}
> \text{Request}_d \not\le{} &\text{Available}\\
> &+ \textstyle\sum_{q \notin D} \text{Allocation}_q .
> \end{aligned}
> $$
>
> Take a safe state with safe sequence $S$ and any nonempty set $D$. Let $d$ be the member of $D$ that comes first in $S$, and let $B_d$ be the set of processes ahead of $d$ in $S$. Every process in $B_d$ lies outside $D$, so
>
> $$
> \begin{aligned}
> \text{Request}_d &\le \text{Need}_d\\
> &\le \text{Available}\\
> &\quad + \textstyle\sum_{q \in B_d} \text{Allocation}_q\\
> &\le \text{Available}\\
> &\quad + \textstyle\sum_{q \notin D} \text{Allocation}_q .
> \end{aligned}
> $$
>
> The first inequality is A4, the second is the safe-sequence condition for $d$, and the third adds the non-negative holdings of the other processes outside $D$. This contradicts the definition, so a safe state has no deadlocked set. The [detection algorithm](/deadlock-detection-and-recovery#detection-algorithm) of the next chapter reports such sets.
>
> **Step 3: the first process always gets its request.** In a safe state with safe sequence $\langle s_1, \dots, s_n \rangle$, every request $r \le \text{Need}_{s_1}$ made by the first process passes all three checks. The safe-sequence condition for $k = 1$ reads $\text{Need}_{s_1} \le \text{Available}$, so $r \le \text{Need}_{s_1} \le \text{Available}$, and the first two checks pass. In the pretended state the first process still fits, because
>
> $$
> \begin{aligned}
> \text{Need}'_{s_1} &= \text{Need}_{s_1} - r\\
> &\le \text{Available} - r\\
> &= \text{Available}'.
> \end{aligned}
> $$
>
> When it finishes, Work becomes $\text{Available} + \text{Allocation}_{s_1}$ as in the old state, so the rest of the sequence works as before.
>
> **Progress.** By Step 1 every reachable state is safe, so some process is always first in a safe sequence. By Step 3 its requests are granted at once, and if it has none pending, it runs by A2, so some process can always make progress. Suppose in addition that processes release only when they finish and that no new processes arrive. Then every grant raises the total Allocation, which is bounded by the sum of the Max vectors, and every finish removes a process, so after finitely many events every process has completed.

> [!PROSES] Practice in Proses
> - [The banker grants or refuses a request](proses:topic/dl-banker-request) pretends to grant the request and then runs the safety check, so the three checks of this section can be watched on a state of your own.
> - [Banker: free, but unsafe](proses:setup/deadlock/6) is a lab setup with a request that is refused although the units are free.
> - [A request granted](proses:exercise/dl-x-req-granted) gives a state and a request, and you say whether the banker grants it, makes the process wait or refuses it.
> - [More than it declared](proses:exercise/dl-x-req-over) is a request above Need, which ends in ERROR before any safety run.

## Where m·n² comes from {#complexity}

The cost of the safety algorithm is usually quoted as $m \times n^2$. To derive it for the lowest-index-first scan, count single-number comparisons $\text{Need}[i][j] \le \text{Work}[j]$, with each row test stopping at its first failing column. The T0 trace, for example, makes 18 such comparisons: three rows fail at their first column, A, and five rows fit after 3 comparisons each, so $3 + 15 = 18$.

In round $k$, with $k$ processes already finished $(k = 0, 1, \dots, n-1)$, the scan tests at most the $n-k$ unfinished rows before it either finds one that fits or gives up. Each row test makes at most $m$ comparisons. The total is therefore at most

$$
\begin{aligned}
&m \sum_{k=0}^{n-1} (n-k)\\
&\quad= m\,\bigl(n + (n-1) + \dots + 1\bigr)\\
&\quad= m\,\frac{n(n+1)}{2}.
\end{aligned}
$$

An unsafe run stops early, so the same bound holds. The other operations cost less: each finish adds a vector, at most $mn$ additions in all. This gives the usual $O(mn^2)$ bound; for $n = 5$ and $m = 3$ it allows 45 comparisons, against the 18 of the T0 trace.

Checking a request adds about $5m$ operations before its single safety run, so a request also costs $O(mn^2)$, whether it ends in GRANT or REFUSE.

Figure 8 shows a state that forces the worst case: in every round only the last unfinished row fits.

![A five by five grid of rounds against processes P0 to P4 for the worst case with n = 5 and m = 3. Round 1 tests all five rows: P0 to P3 fail and P4 fits. Round 2 tests four rows and P3 fits, and so on until round 5 tests only P0. Finished processes are marked done. The tested cells form a staircase of 15 cells, and the text below the grid computes 3 times 15 = 45 comparisons.](figures/scan-triangle.svg)

*Figure 8. Where $n(n+1)/2$ comes from: finished rows drop out, so the tested cells form a staircase.*

> [!DEEPER] Going deeper: reaching the bound, and beating it
>
> The bound $m\,n(n+1)/2$ is reached exactly. Take Available $= (0,\dots,0)$, give every process Allocation $(0,\dots,0,1)$, and let $P_i$ need $n-1-i$ in the last column only. In round $k$, Work is $(0,\dots,0,k)$, so only the last unfinished row fits, and every row tested takes all $m$ comparisons. For Figure 8:
>
> $$
> \begin{aligned}
> &3 \times (5+4+3+2+1)\\
> &\quad= 3 \times 15 = 45.
> \end{aligned}
> $$
>
> A common follow-up question is whether the quadratic cost can be beaten. With a single resource type ($m = 1$) it can: whenever any process fits, the one with the smallest Need fits, and by facts (a) and (b) taking it first is always correct. Sorting by Need once therefore decides safety in $O(n \log n)$ time.

<Quiz id="q6" />

## One instance per type: claim edges {#claim-edges}

When every resource type has a single instance, a simpler test on the [resource-allocation graph](/deadlock#rag) can replace the Banker's algorithm.

**Claim edges.** The graph gets a third kind of edge. A **claim edge** $P_i \to R_j$, drawn dashed, records that $P_i$ may request $R_j$ in the future. It plays the role of Max: every process declares its claim edges before it starts, and may add one later only while it holds and requests nothing. A request turns the claim edge into a request edge, a grant reverses it into an assignment edge $R_j \to P_i$, and a release turns it back into a claim edge.

**The test.** A request by $P_i$ for $R_j$ is granted only if turning the request edge into the assignment edge $R_j \to P_i$ creates no cycle, counting claim edges as ordinary edges. Such a cycle shows that the state would become unsafe, so the requesting process waits even when $R_j$ is free.

In Figure 9, P1 holds R1, P2 has a claim edge to R1, and both processes have claim edges to R2. P2 asks for R2, which is free. Assigning it would create the cycle P1 → R2 → P2 → R1 → P1, so the request is refused. P2 would hold R2 and may ask for R1 while P1 holds R1 and may ask for R2, and if both asked, they would wait for each other forever. If P1 asks for R2 instead, the edge R2 → P1 closes no cycle, and the request is granted.

![Two panels with the same four nodes, resources R1 and R2 as squares and processes P1 and P2 as circles. In the top panel R1 is assigned to P1, P2 has a dashed claim edge to R1, and both processes have dashed claim edges to R2; there is no cycle. In the bottom panel R2 is assigned to P2, and the edges P1 to R2, R2 to P2, P2 to R1 and R1 to P1 form a cycle drawn in red, so the request is refused.](figures/claim-edge-graph.svg)

*Figure 9. Claim edges let the system refuse a free resource. Assigning R2 to P2 would close a cycle through the claim edges.*

The cycle test is correct only when every resource type has a single instance. [With several instances](/deadlock#multi-instance), a cycle through claim edges no longer means that the state is unsafe, and the Banker's algorithm is needed; the quiz below shows such a case.

> [!DEEPER] Going deeper: the cost, and why the cycle test and the Banker's test agree
>
> **Cost.** A depth-first search over the $n + m$ nodes and at most $nm$ edges costs $O(nm)$ per check, against $O(mn^2)$ for the safety algorithm.
>
> **Equivalence.** With one instance of every type, read claim and request edges as $\text{Need}[i][j] = 1$ and assignment edges as $\text{Allocation}[i][j] = 1$. Then a state is safe exactly when this graph has no cycle.
>
> **No cycle, so safe.** Take a topological order and the process $P$ that comes last among the processes. A process holding a resource $R$ that $P$ may ask for would come after $P$, which is impossible, so every such $R$ is free and $P$ can finish. Removing $P$ and repeating builds a safe sequence.
>
> **A cycle, so unsafe.** In a cycle, each process may still ask for a resource held by the next one. Whichever cycle member comes first in a proposed sequence may ask for a resource held by an unfinished member, so it does not fit.

> [!PROSES] Practice in Proses
> - [Avoidance with claim edges](proses:topic/dl-claim-graph) grants or refuses each request by looking for a cycle through the claim edges, starting with two processes and two resources as in Figure 9.
> - [Avoidance with claim edges, the lesson](proses:lesson/dl-claims) is a short lesson on the same rule, with exercises on the graph.

<Quiz id="q7" />

## Where the Banker's algorithm stops working {#limits}

Each of the assumptions A1 to A4 has a cost in practice.

**Max must be known in advance.** Few programs know their maximum demand before they start. A process that declares too little gets ERROR when it asks for more, and one that declares too much makes the banker needlessly cautious.

**Arriving processes and lost instances.** A newcomer with Allocation zero and $\text{Max} \le \text{Total}$ can be appended to any safe sequence, because it changes nobody's Work and all of Total is free when its turn comes. A lost instance breaks A3: if one free unit of the safe 12-unit state fails, P1 finishes and leaves 4 free, and then neither P0 (5) nor P2 (7) fits, so the state is unsafe.

**Processes must finish.** A process that holds resources and runs forever, or waits on something outside the banker's view such as user input, breaks A2.

**Use in real systems.** General-purpose kernels such as Linux do not run the Banker's algorithm on their locks. They rely on a fixed lock order, checked at run time by [lockdep](/deadlock-detection-and-recovery#lockdep) in debug builds, and [database systems](/deadlock-detection-and-recovery#database-deadlock) such as PostgreSQL detect deadlocks after they form and abort one transaction. Avoidance suits settings where maximum demands are known in advance and a safety run on every request is affordable. Lock ordering is covered in [Deadlock prevention](/deadlock-prevention#ordering-proof).

<Quiz id="q8" />

## The same loop in deadlock detection {#avoidance-vs-detection}

The next chapter, [Deadlock detection and recovery](/deadlock-detection-and-recovery), runs the same loop without advance declarations, lets the system enter unsafe states, and differs from the safety algorithm in [four places](/deadlock-detection-and-recovery#avoidance-vs-detection):

- **Vector tested.** The Banker's algorithm tests Need. Detection tests Request, what a process is waiting for now.
- **Initial Finish.** Detection marks a process that holds nothing as finished from the start.
- **When it runs.** The Banker's algorithm runs before every grant. Detection runs periodically, or when a request has to wait.
- **What it reports.** The Banker's algorithm decides one request. Detection names the deadlocked processes, which recovery must then handle.

## Sources {#sources}

- The T0 snapshot, the 12-unit example and the claim-edge scheme for single-instance resources are from A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts.
- The same textbook credits the Banker's algorithm for a single resource type to E. W. Dijkstra, "Cooperating Sequential Processes", technical report, Technological University Eindhoven (1965), and its extension to several resource types to A. N. Habermann, "Prevention of System Deadlocks", Communications of the ACM 12(7), 1969, pp. 373–377, 385.
- Dijkstra's Dutch manuscript EWD108, "Een algorithme ter voorkoming van de dodelijke omarming", is held in the E. W. Dijkstra Archive at the University of Texas at Austin.
