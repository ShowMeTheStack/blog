---
title: "Deadlock Practice: Safety, Detection and Resource Bounds"
slug: "deadlock-practice"
date: "2024-03-12T03:26:45.148Z"
updated: "2026-12-13"
description: "Worked deadlock problems at exam and interview level: Banker's safety and request questions, detection and recovery, the fewest units that rule out deadlock, priority inversion, code that may or may not hang, and three systems designed to be deadlock-free."
tags: [operating-systems, deadlock, bankers-algorithm, deadlock-detection, lock-ordering, practice, interview]
series: "Operating Systems"
series_order: 29
teaches: [bankers-practice, detection-practice, min-resources-formula, priority-inversion-vs-deadlock]
mentions: [safe-state, safe-sequence, resource-request-algorithm, wait-for-graph, resource-allocation-graph, process-termination, lock-ordering, livelock, trylock, recursive-mutex, priority-inheritance, dining-philosophers, lockdep, inode]
prerequisites: [bankers-algorithm, deadlock-detection-and-recovery, deadlock-prevention]
merged_from: [problems-on-deadlocks]
---

This chapter is a problem set for the four deadlock chapters. Each problem is stated in plain text and its solution is folded below it, so try each one before you open the answer. The problems are chosen for the trap each one hides, and the trap is named at the end of every solution.

The chapter moves from tables to code. It starts with Banker's and detection tables, continues with counting arguments and a priority question, then turns to short code fragments that may or may not deadlock, and ends with three systems designed to be deadlock-free.

**Prerequisites:** [the Banker's algorithm](/bankers-algorithm), [deadlock detection](/deadlock-detection-and-recovery) and [deadlock prevention](/deadlock-prevention), and the four conditions and resource-allocation graphs from [Deadlocks](/deadlock).

## The method on one page {#method}

Almost every table question is solved by the same loop, so it pays to fix the steps once.

1. **Compute Need.** $\text{Need}_i = \text{Max}_i - \text{Allocation}_i$, column by column. Most wrong answers start here, when a student compares Max instead of Need with what is free.
2. **Compute Available** if it is not given: Total minus the column sums of Allocation.
3. **Scan.** Start with Work = Available. Find an unfinished process whose Need fits in Work, which means every entry is at most the matching entry of Work. Pretend it finishes, add its Allocation to Work, and scan again from P0. The state is safe if every process finishes.
4. **Check the arithmetic.** When every process has finished, Work must equal Total.

A request by $P_i$ has one of four outcomes, decided by the first check that fails: **ERROR** if it exceeds $\text{Need}_i$, **WAIT** if it exceeds Available, **REFUSE** if the state after pretending to grant it is unsafe, and **GRANT** otherwise. REFUSE restores the old state and $P_i$ waits, although the instances it asked for are free.

[Detection](/deadlock-detection-and-recovery#detection-algorithm) runs the same scan with two changes. It tests each process's current **Request**, what it is blocked on now, because no Max is declared. And a process that holds nothing starts as finished, because it cannot be in anyone's way. The processes left unfinished at the end are deadlocked.

The program below is the scan in Python. The argument `want` is Need for a safety check and Request for detection, and `done` lists the processes that count as finished from the start.

```python id="scan"
def fits(x, y):
    return all(a <= b for a, b in zip(x, y))

def scan(avail, want, alloc, done=()):
    work, done, order = list(avail), set(done), []
    i = 0
    while i < len(want):
        if i not in done and fits(want[i], work):
            work = [w + a for w, a in zip(work, alloc[i])]
            done.add(i)
            order.append(i)
            i = 0                  # scan again from P0
        else:
            i += 1
    stuck = [p for p in range(len(want)) if p not in done]
    return order, stuck, work

alloc, need = [[2], [3], [2], [1]], [[4], [5], [3], [3]]
print(scan([3], need, alloc))
```

The last two lines run the first problem below. The program prints `([2, 0, 1, 3], [], [11])`: the order in which the processes finished, the processes that could not finish (none), and the final Work, which equals Total. The full program, with every table of this chapter, is in the section on [detection problems](#detection).

## Banker's problems with one resource type {#one-type}

With a single resource type every vector is one number, which makes these problems quick to trace and easy to get subtly wrong.

**Problem 1.** One resource type has 11 units, shared by four processes. P0 has Max 6 and holds 2, P1 has Max 8 and holds 3, P2 has Max 5 and holds 2, and P3 has Max 4 and holds 1. Is the state safe, and how many safe sequences does it have?

> [!SOLUTION] Show solution
>
> 1. Need is $6-2=4$, $8-3=5$, $5-2=3$ and $4-1=3$. The processes hold $2+3+2+1 = 8$ units, so Available is $11 - 8 = 3$. Available is not given in the question, and the trap is to take 11 as Available.
> 2. Scan with Work 3. P0 (4) and P1 (5) do not fit. P2 (3) fits, a tie, and returns 2: Work 5. Scanning again from P0, P0 fits and Work becomes 7, P1 fits and Work becomes 10, and P3 fits and Work becomes 11, equal to Total. The state is safe with safe sequence $\langle P_2, P_0, P_1, P_3 \rangle$.
> 3. To count, branch on every process that fits. Only P2 and P3 fit first. After P2, Work is 5 and P0, P1 and P3 all fit. After P3, Work is only 4, because P3 returns just 1 unit, so P1 does not fit and only P0 and P2 do. Every branch reaches the end, as Figure 1 shows.
> 4. Counting leaves: 6 sequences start with P2 and 4 with P3, so there are **10** safe sequences. Taking 11 as Available would let every process fit at every step and give all $4! = 24$ orders.

![A tree drawn from left to right. The root is Work 3. Only P2 and P3 fit first. After P2, Work is 5, and P0, P1 and P3 all fit; after P3, Work is only 4, and P0 and P2 fit but P1 does not. Every branch reaches the fourth level, giving 10 leaves, 6 below P2 and 4 below P3. Each box shows the process that finishes and Work after it returns its units.](figures/safe-tree-11.svg)

*Figure 1. Every safe sequence of Problem 1. Each path from the root to a numbered leaf is one sequence.*

**Problem 2.** For the same state, which of these are safe sequences? (A) P0, P1, P2, P3; (B) P2, P0, P1, P3; (C) P3, P1, P0, P2; (D) P2, P3, P0, P1.

> [!SOLUTION] Show solution
>
> Here the order is given, so follow it exactly with Work starting at 3.
>
> 1. **A.** P0 needs 4 and Work is 3. It fails at the first step.
> 2. **B.** P2 fits (3 of 3) and Work becomes 5; P0 fits and Work becomes 7; P1 fits and Work becomes 10; P3 fits. Safe.
> 3. **C.** P3 fits (3 of 3), but it returns only 1, so Work is 4. P1 needs 5 and fails.
> 4. **D.** P2 fits and Work is 5; P3 fits and Work is 6; P0 fits and Work is 8; P1 needs 5 of 8 and fits. Safe.
> 5. The answer is **B and D**. Option C is the trap: its first step is fine, and a student who checks only the first step ticks it. Option D is the other trap, since it differs from the sequence found by the scan and is still correct.

> [!DEEPER] Going deeper: counting safe sequences
>
> Problem 1 counted by hand, which works when few processes fit at each level. A backtracking search does it mechanically: from the current Work, try each unfinished process that fits, continue with Work plus its Allocation, and count one when no process is left. A state has at most $n!$ safe sequences, a bound reached when Available alone covers every Need; with eight such processes there are $8! = 40320$. The function below counts them, using `fits` from the program above.
>
> ```python id="count"
> def count(work, want, alloc, left):
>     if not left:
>         return 1
>     return sum(count([w + a for w, a in zip(work, alloc[i])],
>                      want, alloc, left - {i})
>                for i in left if fits(want[i], work))
>
> print(count([3], need, alloc, {0, 1, 2, 3}))
> ```
>
> It prints 10 for Problem 1, and 16 for the T0 snapshot of the [Banker's chapter](/bankers-algorithm#greedy-is-enough). A count can also be computed without listing. Work depends only on which processes have finished, whatever order they finished in, so the number of ways to complete from each finished set can be stored in a table indexed by the $2^n$ subsets. That takes about $2^n \cdot n$ row tests in place of up to $n!$ leaves.

The third classic one-type question asks for the smallest total that makes a state safe. It is worked in the [Banker's chapter](/bankers-algorithm#twelve-units); its trap is that one process fitting at the start does not mean every process can finish. Quiz question 1 is a fresh case.

<Quiz id="q1" />

## Banker's problems with three resource types {#three-types}

The next problems share one state. Four processes use types A, B and C with Total (6,4,5).

| Process | Allocation | Max | Need |
|:--|:--|:--|:--|
| P0 | (1,1,0) | (4,3,2) | (3,2,2) |
| P1 | (2,0,1) | (3,2,2) | (1,2,1) |
| P2 | (0,1,1) | (2,2,2) | (2,1,1) |
| P3 | (1,0,0) | (2,1,3) | (1,1,3) |

Allocation sums to (4,2,2), so Available is $(6,4,5) - (4,2,2) = (2,2,3)$.

**Problem 3.** Is the state safe? Which process cannot come first in any safe sequence?

> [!SOLUTION] Show solution
>
> 1. Work (2,2,3). P0 needs 3 of A and fails. P1 (1,2,1) fits, with B a tie, and returns (2,0,1): Work (4,2,4).
> 2. From P0 again: P0 (3,2,2) now fits and returns (1,1,0): Work (5,3,4). P2 (2,1,1) fits: Work (5,4,5). P3 (1,1,3) fits: Work (6,4,5), equal to Total.
> 3. The state is safe with sequence $\langle P_1, P_0, P_2, P_3 \rangle$.
> 4. The first process of any safe sequence must fit in Available (2,2,3). P1, P2 and P3 do, and by the [greedy argument](/bankers-algorithm#greedy-is-enough) each of them starts some safe sequence. P0 needs 3 of A, so **P0 can never be first**, although it fits in B and C. One failing column is enough to exclude a process. The state has 16 safe sequences in all.

**Problem 4.** In this state P0 asks for (2,1,1). Every requested instance is free. Is the request granted?

> [!SOLUTION] Show solution
>
> 1. Need check: $(2,1,1) \le (3,2,2)$. Available check: $(2,1,1) \le (2,2,3)$. Both pass.
> 2. Pretend to grant: Available becomes $(0,1,2)$, P0's Allocation becomes $(3,2,1)$ and its Need becomes $(1,1,1)$.
> 3. Scan with Work (0,1,2). Every Need has at least 1 in column A: P0 (1,1,1), P1 (1,2,1), P2 (2,1,1) and P3 (1,1,3). No process fits, so the pretended state is unsafe.
> 4. The outcome is **REFUSE**: the old state is restored and P0 waits. P0 would take both remaining units of A while every process, P0 included, still needs at least one more. Being free is not enough; the banker grants only what keeps a safe sequence.

Proses runs this request through the three checks and shows the pretended state fail its scan.

<ProsesReplay input="verify/proses/refuse-p0.json" label="Replay the refused request in Proses" />

**Problem 5.** In the same state, give the outcome of each request on its own: (a) P2 asks for (3,0,0); (b) P0 asks for (3,0,0); (c) P1 asks for (1,2,1).

> [!SOLUTION] Show solution
>
> 1. **(a) ERROR.** P2's Need is (2,1,1), and 3 units of A exceed it. The banker stops at the first check and never looks at Available.
> 2. **(b) WAIT.** For P0 the same vector is within Need (3,2,2), but only 2 units of A are free. The safety scan does not run.
> 3. **(c) GRANT.** The request equals P1's whole Need. Pretending gives Available (1,0,2) and Need (0,0,0) for P1, which fits any Work. P1 finishes and returns (3,2,2), Work becomes (4,2,4), and P0, P2 and P3 follow as in Problem 3.
> 4. The same vector (3,0,0) gives ERROR for one process and WAIT for another. A process that is granted its full Max can always finish at once, which is why (c) is safe. With Problem 4, these are the four outcomes of Figure 2.

![Four cards for one state with Available (2,2,3) and Needs P0 (3,2,2), P1 (1,2,1), P2 (2,1,1), P3 (1,1,3). Each card shows the three checks in order. P2 asks (3,0,0): the Need check fails, ERROR. P0 asks (3,0,0): the Need check passes and the Available check fails, WAIT. P0 asks (2,1,1): both checks pass and the pretended state is unsafe, REFUSE. P1 asks (1,2,1): all three pass, GRANT.](figures/four-outcomes.svg)

*Figure 2. The first failing check decides the outcome. Checks after it are skipped.*

**Problem 6.** P0 and P2 each ask for (1,0,0) at about the same time. Each request on its own would be granted. Can both be granted?

> [!SOLUTION] Show solution
>
> 1. The banker handles one request at a time. Take P0's first. Pretending gives Available (1,2,3) and Need (2,2,2) for P0. The scan finds P1 (1,2,1) fits, Work (3,2,4); then P0, P2 and P3 follow. Granted.
> 2. Now P2 asks in the new state. Need (2,1,1) and Available (1,2,3) both pass. Pretending gives Available (0,2,3), and P2's Need becomes (1,1,1).
> 3. With no A left, every Need fails in column A: P0 (2,2,2), P1 (1,2,1), P2 (1,1,1), P3 (1,1,3). The state is unsafe and P2's request is **refused**.
> 4. Two requests that are each safe alone need not be safe together. If P2 had asked first, P2 would have been granted and P0 refused. Exam answers must apply requests one at a time, each to the state the previous one left.

Quiz question 2 asks about a request that takes every free unit of A and is still granted.

<Quiz id="q2" />

> [!PROSES] Practice in Proses
> - [Free, but refused](proses:exercise/dl-x-req-unsafe) gives a request that fits Available and fails the safety check.
> - [More than it declared](proses:exercise/dl-x-req-over) is an ERROR case to classify.
> - [Not enough free](proses:exercise/dl-x-req-wait) is a WAIT case to classify.

### Check the table before you run it {#check-the-table}

A table in an exam or an interview can be inconsistent, and the right answer then is to say so. Two checks catch most errors: no Need entry may be negative, and no request may exceed the requester's Need.

**Problem 7.** Five processes use A, B and C with Total (10,12,15).

| Process | Allocation | Max |
|:--|:--|:--|
| P0 | (2,1,2) | (7,5,3) |
| P1 | (1,2,3) | (3,2,4) |
| P2 | (3,2,1) | (9,0,2) |
| P3 | (2,1,1) | (2,2,2) |
| P4 | (0,3,3) | (4,3,3) |

P1 asks for (1,0,2). (a) What is wrong with this data? (b) Correct P2's Max to (9,2,2) and P1's Max to (3,2,5). Is the state safe, and is the request granted?

> [!SOLUTION] Show solution
>
> 1. **(a)** Allocation sums to (8,9,10), so Available is (2,3,5). P2's Need in B is $0 - 2 = -2$: P2 holds more than it declared, which no reachable state allows. P1's Need is $(3,2,4)-(1,2,3) = (2,0,1)$, and the request asks for 2 units of C against a Need of 1, so the Banker's algorithm answers ERROR before it looks at anything else.
> 2. **(b)** With the corrections, the Needs are P0 (5,4,1), P1 (2,0,2), P2 (6,0,1), P3 (0,1,1) and P4 (4,0,0).
> 3. Scan with Work (2,3,5): P1 fits, Work (3,5,8); P3 fits, Work (5,6,9); P0 fits, Work (7,7,11); P2 fits, Work (10,9,12); P4 fits, Work (10,12,15). Safe, with sequence $\langle P_1, P_3, P_0, P_2, P_4 \rangle$.
> 4. The request (1,0,2) is now within Need (2,0,2) and within Available. Pretending gives Available (1,3,3), and P1's Need becomes (1,0,0), which fits. After P1 returns its new Allocation (2,2,5), Work is (3,5,8), the same as in step 3, so the rest of the scan is unchanged. The request is **granted**, and Available afterwards is (1,3,3). The order P1, P3, P4, P0, P2 is also safe, both before and after.

Proses checks P1's request in the corrected table. It scans the rows in passes without going back to P0, so the safe sequence it lists is the order just named; the verdict and the Available after the grant are the same.

<ProsesReplay input="verify/proses/grant-p1.json" label="Replay the granted request in Proses" />

### When < replaces ≤ {#strict-bug}

**Problem 8.** An implementation of the safety algorithm writes the test as $\text{Need}[i][j] < \text{Work}[j]$ in place of $\le$. Run it on the T0 snapshot of the [Banker's chapter](/bankers-algorithm#trace-t0): Available (3,3,2), Needs P0 (7,4,3), P1 (1,2,2), P2 (6,0,0), P3 (0,1,1), P4 (4,3,1), and Allocations P0 (0,1,0), P1 (2,0,0), P2 (3,0,2), P3 (2,1,1), P4 (0,0,2). What does it report?

> [!SOLUTION] Show solution
>
> 1. With $<$, a row fits only if every Need entry is strictly below Work. At Work (3,3,2), P1 with Need (1,2,2) now fails in C, because $2 < 2$ is false. P3 fits, and
>
>    $$
>    \begin{aligned}
>    \text{Work} &= (3,3,2) + (2,1,1)\\
>    &= (5,4,3).
>    \end{aligned}
>    $$
>
> 2. P1 then fits, and Work becomes (7,4,3). P0 fails in A ($7 < 7$ is false), P2 fits, and Work becomes (10,4,5).
> 3. P0 fails in B ($4 < 4$ is false), P4 fits, and Work becomes
>
>    $$
>    \begin{aligned}
>    (10,4,5) &+ (0,0,2)\\
>    &= (10,4,7).
>    \end{aligned}
>    $$
>
> 4. Only P0 is left, and its B test $4 < 4$ fails again, so the buggy version reports T0 as unsafe, although it is safe. The two operators differ only on ties, so tests that never produce a tie cannot catch this bug. The strict test also fails a Need of 0 when Work is 0 in that column, which is the same mistake in its plainest form.

> [!DEEPER] Going deeper: what avoidance costs
>
> At T0, P0 could make 47 different nonzero requests that fit in Available (3,3,2), since $4 \times 4 \times 3 - 1 = 47$. The banker refuses 24 of them, and those instances sit idle until another process releases something. That idle capacity is the price of a guarantee computed from declared maxima, which is one reason general-purpose kernels prefer lock ordering.

## Detection problems {#detection}

Detection questions look like Banker's questions, and the usual mistake is to solve them as Banker's questions. Detection uses the Request matrix, what each process is blocked on now, and it reports which processes are deadlocked.

**Problem 9.** Five processes use A, B and C. Nothing is free: Available is (0,0,0). Is any process deadlocked?

| Process | Allocation | Request |
|:--|:--|:--|
| P0 | (1,0,1) | (0,1,0) |
| P1 | (0,1,0) | (1,0,0) |
| P2 | (1,1,0) | (0,0,1) |
| P3 | (0,0,1) | (1,1,1) |
| P4 | (0,0,1) | (0,0,0) |

> [!SOLUTION] Show solution
>
> 1. Every process holds something, so all start unfinished. Work (0,0,0).
> 2. P0, P1, P2 and P3 each request at least one unit, and none fit. P4 requests (0,0,0), which fits any Work: P4 is running, and when it finishes it returns one C. Work (0,0,1).
> 3. From P0 again: P0 still needs B. P1 still needs A. P2 needs one C and gets it, returning (1,1,0): Work (1,1,1).
> 4. P0 fits, Work (2,1,2). P1 fits, Work (2,2,2). P3 (1,1,1) fits, Work (2,2,3), equal to Total.
> 5. **No process is deadlocked.** "Nothing is free" is the trap: always look for a process that requests nothing, since its eventual release can start a chain.

Proses runs the detection scan on this table. Change P4's request to (0,1,0) there to check your answer to Problem 10.

<ProsesReplay input="verify/proses/chain-p4.json" label="Replay the detection scan in Proses" />

**Problem 10.** Change only P4's Request to (0,1,0). Who is deadlocked now?

> [!SOLUTION] Show solution
>
> 1. With Work (0,0,0), P0 needs B, P1 needs A, P2 needs C, P3 needs all three and P4 needs B. Nothing fits in the first pass, and Work can never grow.
> 2. **All five are deadlocked.** In Problem 9 the chain started with P4's C, which let P2 finish and release the A and B that P0, P1 and P3 wait for. Now P4 waits too, so nothing is ever released. One small request removed the first link of the chain.

The program from [the method section](#method) runs both problems. `idle` lists the processes that hold nothing; here there are none.

```python id="detect"
alloc = [[1, 0, 1], [0, 1, 0], [1, 1, 0], [0, 0, 1], [0, 0, 1]]
req = [[0, 1, 0], [1, 0, 0], [0, 0, 1], [1, 1, 1], [0, 0, 0]]
idle = [i for i, row in enumerate(alloc) if not any(row)]
print(scan([0, 0, 0], req, alloc, idle))
req[4] = [0, 1, 0]
print(scan([0, 0, 0], req, alloc, idle))
```

It prints `([4, 2, 0, 1, 3], [], [2, 2, 3])` for Problem 9 and `([], [0, 1, 2, 3, 4], [0, 0, 0])` for Problem 10, whose second list names all five processes as deadlocked.

<details><summary>Full program</summary>

```python title="deadlock_tool.py"
def fits(x, y):
    return all(a <= b for a, b in zip(x, y))

def scan(avail, want, alloc, done=()):
    work, done, order = list(avail), set(done), []
    i = 0
    while i < len(want):
        if i not in done and fits(want[i], work):
            work = [w + a for w, a in zip(work, alloc[i])]
            done.add(i)
            order.append(i)
            i = 0                  # scan again from P0
        else:
            i += 1
    stuck = [p for p in range(len(want)) if p not in done]
    return order, stuck, work

alloc, need = [[2], [3], [2], [1]], [[4], [5], [3], [3]]
print(scan([3], need, alloc))

def count(work, want, alloc, left):
    if not left:
        return 1
    return sum(count([w + a for w, a in zip(work, alloc[i])],
                     want, alloc, left - {i})
               for i in left if fits(want[i], work))

print(count([3], need, alloc, {0, 1, 2, 3}))

alloc = [[1, 0, 1], [0, 1, 0], [1, 1, 0], [0, 0, 1], [0, 0, 1]]
req = [[0, 1, 0], [1, 0, 0], [0, 0, 1], [1, 1, 1], [0, 0, 0]]
idle = [i for i, row in enumerate(alloc) if not any(row)]
print(scan([0, 0, 0], req, alloc, idle))
req[4] = [0, 1, 0]
print(scan([0, 0, 0], req, alloc, idle))

# the three-type state: Available (2,2,3)
alloc = [[1, 1, 0], [2, 0, 1], [0, 1, 1], [1, 0, 0]]
need = [[3, 2, 2], [1, 2, 1], [2, 1, 1], [1, 1, 3]]
print(scan([2, 2, 3], need, alloc))
print(count([2, 2, 3], need, alloc, {0, 1, 2, 3}))
# after pretending to grant P0's (2,1,1)
alloc[0], need[0] = [3, 2, 1], [1, 1, 1]
print(scan([0, 1, 2], need, alloc))

# the corrected table with Total (10,12,15)
alloc = [[2, 1, 2], [1, 2, 3], [3, 2, 1], [2, 1, 1], [0, 3, 3]]
need = [[5, 4, 1], [2, 0, 2], [6, 0, 1], [0, 1, 1], [4, 0, 0]]
print(scan([2, 3, 5], need, alloc))
alloc[1], need[1] = [2, 2, 5], [1, 0, 0]     # P1's (1,0,2) pretended
print(scan([1, 3, 3], need, alloc))

# detection with Total (8,10,9)
alloc = [[0, 1, 0], [2, 0, 1], [1, 2, 1], [1, 0, 2], [0, 1, 2]]
req = [[2, 1, 1], [1, 2, 0], [1, 0, 1], [1, 2, 0], [0, 0, 1]]
print(scan([4, 6, 3], req, alloc))
```

It prints one line per question: Problems 1, 1 (the count), 9, 10, 3, 3 (the count), 4, 7 before the request, 7 after it, and 15.

```text output-of="deadlock_tool"
([2, 0, 1, 3], [], [11])
10
([4, 2, 0, 1, 3], [], [2, 2, 3])
([], [0, 1, 2, 3, 4], [0, 0, 0])
([1, 0, 2, 3], [], [6, 4, 5])
16
([], [0, 1, 2, 3], [0, 1, 2])
([1, 3, 0, 2, 4], [], [10, 12, 15])
([1, 3, 0, 2, 4], [], [10, 12, 15])
([0, 1, 2, 3, 4], [], [8, 10, 9])
```

</details>

**Problem 11.** Four processes are all deadlocked with Available (0,0,0). You may [abort](/deadlock-detection-and-recovery#process-termination) exactly one, which releases everything it holds. Which abort ends the deadlock?

| Process | Allocation | Request |
|:--|:--|:--|
| P0 | (1,0,0) | (0,1,0) |
| P1 | (0,0,1) | (1,0,0) |
| P2 | (1,0,0) | (1,1,0) |
| P3 | (0,1,1) | (1,1,1) |

> [!SOLUTION] Show solution
>
> 1. P0 looks cheapest, since it holds one unit. Aborting it gives Work (1,0,0). P1 gets its A and finishes, Work (1,0,1). P2 and P3 both need B, and none is free. P2 and P3 stay deadlocked, and P0's work was lost for nothing. Aborting P1 or P2 fails the same way, because neither frees a B.
> 2. Aborting P3 gives Work (0,1,1). P0 gets its B, Work (1,1,1); P1 fits, Work (1,1,2); P2 (1,1,0) fits, Work (2,1,2). Everyone finishes.
> 3. **Only aborting P3 works.** The system has a single unit of B, P3 holds it, and P0, P2 and P3 all wait for B. Before choosing the cheapest victim, find the resource everyone is short of and who holds it.

Proses lets you set a cost for each process and aborts the cheapest one, then detects again, and repeats. With each cost set to the units the process holds, it aborts P0, P2 and P3 one after another and loses 4 units of work, where aborting P3 alone loses 2.

<ProsesReplay input="verify/proses/abort-p3.json" label="Replay the cheapest-first aborts in Proses" />

**Problem 12.** R1 and R2 have one instance each. P0 holds R1 and waits for R2. P1 holds R2 and waits for R1. P2 holds nothing and waits for R1. Which processes does the detection algorithm report?

> [!SOLUTION] Show solution
>
> 1. P2 holds nothing, so it starts as finished. Work (0,0).
> 2. P0 needs R2 and P1 needs R1; neither fits.
> 3. The algorithm reports **P0 and P1**. P2 also waits until the cycle is broken, but it blocks nobody, and aborting it would free nothing. Once recovery breaks the cycle, P2 gets R1. Counting P2 as deadlocked is the trap.

**Problem 13.** R1 has two instances and R2 one. P0 holds one instance of R1 and requests R2. P1 holds R2 and requests R1. P2 holds the other instance of R1 and requests nothing. The graph has the cycle P0, R2, P1, R1, P0. Is there a deadlock? What if P2 also requests R2?

![Two panels with the same graph. R1 is a box with two instances and R2 a box with one. One instance of R1 is assigned to P0 and the other to P2; R2 is assigned to P1. P0 requests R2 and P1 requests R1, so the graph has the cycle P0, R2, P1, R1, P0. Top panel: P2 requests nothing, so it can finish and release its instance of R1, and there is no deadlock. Bottom panel: P2 also requests R2, drawn in red, and now P0, P1 and P2 are all deadlocked.](figures/rag-two-instances.svg)

*Figure 3. One more request edge turns a harmless cycle into a deadlock.*

> [!SOLUTION] Show solution
>
> 1. Turn the graph into matrices, one column per resource. Allocation: P0 (1,0), P1 (0,1), P2 (1,0). Request: P0 (0,1), P1 (1,0), P2 (0,0). Every instance is assigned, so Available is (0,0).
> 2. P0 and P1 do not fit. P2 requests nothing; it finishes and returns its R1: Work (1,0). P1 now gets R1 and finishes, Work (1,1), and then P0 gets R2. **No deadlock**, despite the cycle.
> 3. With P2's Request (0,1), nobody fits in the first pass: **P0, P1 and P2 are all deadlocked.**
> 4. With several instances per type, a cycle is necessary for deadlock but does not prove it, as in [Deadlocks](/deadlock#multi-instance). Convert the graph to matrices and run the algorithm.

**Problem 14.** Every resource has one instance. P0 holds R1 and requests R2; P1 holds R2 and requests R1; P2 holds R3 and requests R1; P3 holds R4 and requests R3. How many processes are deadlocked?

> [!SOLUTION] Show solution
>
> 1. With single instances, draw the [wait-for graph](/deadlock-detection-and-recovery#wait-for-graph): an arrow X → Y when X waits for something Y holds. P0 → P1 and P1 → P0 form the cycle. P2 → P0, since P0 holds R1, and P3 → P2, since P2 holds R3.
> 2. Every process holds something, so all start unfinished, and Work (0,0,0,0) fits no Request.
> 3. **All four are deadlocked**, although only two are on the cycle. P2 waits for R1, which will never be released, so P2 never finishes and never releases R3, which P3 needs. Compare Problem 12: a waiter that holds nothing is left out, and a waiter that holds something is counted.

**Problem 15.** Five processes use A, B and C with Total (8,10,9). Is any process deadlocked?

| Process | Allocation | Request |
|:--|:--|:--|
| P0 | (0,1,0) | (2,1,1) |
| P1 | (2,0,1) | (1,2,0) |
| P2 | (1,2,1) | (1,0,1) |
| P3 | (1,0,2) | (1,2,0) |
| P4 | (0,1,2) | (0,0,1) |

> [!SOLUTION] Show solution
>
> 1. Allocation sums to (4,4,6), so Available is $(8,10,9) - (4,4,6) = (4,6,3)$.
> 2. P0's Request (2,1,1) fits. It returns (0,1,0):
>
>    $$
>    \begin{aligned}
>    \text{Work} &= (4,6,3) + (0,1,0)\\
>    &= (4,7,3).
>    \end{aligned}
>    $$
>
> 3. P1 fits, Work (6,7,4). P2 fits, Work (7,9,5). P3 fits, Work (8,9,7). P4 fits, Work (8,10,9), equal to Total.
> 4. **No deadlock.** The Finish flags record whether each process's current Request can be met; Max plays no part in detection.

Quiz questions 3 and 4 test the two rules about who gets counted.

<Quiz id="q3" />

<Quiz id="q4" />

> [!PROSES] Practice in Proses
> - [Detecting a deadlock with many units](proses:topic/dl-detect) runs the detection scan on your own matrices.
> - [Recovery by aborting processes](proses:topic/dl-recover-abort) shows which victims actually free the others.
> - [Recovery: abort or roll back](proses:lesson/dl-recovery) compares the two recovery methods.
> - [Abort the cheapest](proses:exercise/dl-x-abort-cost) asks you for the cost of the cheapest way out, as in Problem 11.

## How many units rule out deadlock {#resource-bounds}

A favourite question gives $n$ processes that share one resource type, each needing at most $k_i$ units, and asks for the fewest units that make deadlock impossible. [Deadlock prevention](/deadlock-prevention#enough-units) derives the answer:

$$
N_{\min} = \sum_{i=1}^{n} (k_i - 1) + 1 .
$$

The reasoning is the worst moment. A blocked process holds at most $k_i - 1$ units, so if every process is blocked, together they hold at most $\sum (k_i - 1)$ units. With one unit more, some unit is free, and a process waiting for one unit can take it, so they cannot all be blocked. With exactly $\sum (k_i - 1)$ units, every process can be stuck one short of its maximum, so the bound cannot be lowered. With identical maxima it is $n(k-1)+1$.

**Problem 16.** Three processes each need at most 3 units and take them one at a time. What is the fewest number of units that rules out deadlock?

> [!SOLUTION] Show solution
>
> 1. With 6 units, each process can hold 2: $3 \times 2 = 6$ units, none free, and each waits for its third. That is a deadlock.
> 2. With 7, that worst state leaves one unit free. Whoever takes it, say P1, reaches 3, finishes and returns 3, and the other two can then take their last unit.
> 3. The answer is $3 \times (3-1) + 1 = 7$.

**Problem 17.** Three processes each need 2 units of R. What is the fewest number of units that rules out deadlock?

> [!SOLUTION] Show solution
>
> 1. With 3 units, each process can hold 1 and wait for a second: deadlock.
> 2. With 4, one unit is free in that state, so some process reaches 2, finishes and frees both.
> 3. The answer is $3 \times (2-1) + 1 = 4$. A tempting formula, $(n-1)k + 1$, gives $2 \times 2 + 1 = 5$. Five units are enough, but four already are, so 5 is not the fewest. That formula describes $n-1$ processes holding their whole maximum, a state from which they can all finish; the dangerous state has every process one unit short.

**Problem 18.** Ten processes each need 3 units. What is the fewest number of units that rules out deadlock?

> [!SOLUTION] Show solution
>
> $$
> 10 \times (3-1) + 1 = 21 .
> $$
>
> With 20 units, all ten processes can hold 2 and wait.

**Problem 19.** Three processes need at most 2, 3 and 4 units. What is the fewest number of units that rules out deadlock?

> [!SOLUTION] Show solution
>
> $$
> \begin{aligned}
> N_{\min} &= (2-1) + (3-1)\\
> &\quad + (4-1) + 1\\
> &= 7 .
> \end{aligned}
> $$
>
> With 6 units the holdings 1, 2 and 3 use everything and every process waits for one more.

**Problem 20.** Each process needs 2 units, and there are 6 units. How many processes can share them without any risk of deadlock?

> [!SOLUTION] Show solution
>
> 1. The condition is $n(2-1) + 1 \le 6$, so $n \le 5$.
> 2. With 5 processes, the worst state has each holding 1, which leaves one unit free. With 6 processes, each can hold 1 and all wait.
> 3. **At most 5 processes.**

**Problem 21.** Four processes share 10 units, and every process has the same maximum $k$. What is the largest $k$ for which deadlock is impossible?

> [!SOLUTION] Show solution
>
> 1. The condition is $4(k-1) + 1 \le 10$, so $k - 1 \le 2$ and $k \le 3$.
> 2. Check $k = 3$: the worst state has each process holding 2, which is 8 units, so 2 are free and someone can finish.
> 3. Check $k = 4$: the 10 units can be split 3, 3, 3 and 1. All are taken and every process still wants more: deadlock.
> 4. The answer is $k = 3$. Dividing 10 by 4, or comparing $4k$ with 10, gives a wrong answer; draw the worst split for the next value of $k$ to confirm.

> [!DEEPER] Going deeper: requests of several units at once
>
> The bound assumes nothing about how many units a process asks for at a time. Suppose every unfinished process is blocked, process $i$ holds $h_i$ and waits for $r_i \ge 1$ more, and $F$ units are free. Each $r_i$ exceeds $F$, and $h_i + r_i \le k_i$. Writing $r_{\min}$ for the smallest request,
>
> $$
> \begin{aligned}
> N &= F + \textstyle\sum_i h_i\\
> &\le (r_{\min} - 1) + \textstyle\sum_i (k_i - r_i)\\
> &\le \textstyle\sum_i (k_i - 1),
> \end{aligned}
> $$
>
> because the sum of the $r_i$ is at least $r_{\min} + (n - 1)$. So $N = \sum(k_i - 1) + 1$ units rule out deadlock for requests of any size, as long as a process that has its maximum finishes and releases everything. An exhaustive search over all holdings for maxima (3,3,3), (2,3,4) and (4,4,4,4) agrees: a deadlock exists with one unit fewer and never with the bound.

<Quiz id="q5" />

## Priority inversion or deadlock? {#priority-inversion}

Priority inversion and deadlock both leave a high-priority task waiting, so exam questions often mix them. [Priority inversion](/priority-and-round-robin-scheduling#priority-inversion) means a high-priority task waits for a lower-priority one. It ends by itself once the low task leaves its critical section, unless medium-priority tasks keep preempting the low one, and [priority inheritance](/mutexes#priority-inversion) bounds that wait. A deadlock is a cycle of waits, and it never ends by itself.

**Problem 22.** Tasks T1 (priority 3, lowest), T2 (priority 1, highest) and T3 (priority 2) share resources R1 and R2, one task at a time on each. T1 uses R1 and later R2; T2 uses R2 and later R1; T3 uses R1 and later R2. A task holds a resource until it finishes. T1 acquires R1 and T2 acquires R2 at the start, and later T1 requests R2 and T2 requests R1. T3 then starts. Their run times are 5, 3 and 4 units. What happens, is it deadlock or priority inversion, and what fixes it?

> [!SOLUTION] Show solution
>
> 1. T1 holds R1 and waits for R2; T2 holds R2 and waits for R1. That is a cycle in the wait-for graph, T1 → T2 → T1, and all four conditions hold. **T1 and T2 are deadlocked.** Priorities and run times play no part, because neither task can run whatever the scheduler does.
> 2. T3 requests R1, held by T1, and blocks forever too. It holds nothing, so, as in Problem 12, detection would not list it, yet it never runs.
> 3. Priority inheritance does not help. T1 would inherit T2's priority, but T1 is blocked, and a higher priority does not unblock it.
> 4. The fix is a [lock order](/deadlock-prevention#circular-wait): every task takes R1 before R2. T2 then requests R1 first and cannot hold R2 while waiting for R1, so no cycle can form.
> 5. With the order in place, priority inversion can still occur. If T1 holds R1 when T2 asks for it, T2 waits for T1, a lower-priority task. That wait is bounded by T1's critical section, unless a medium-priority task that needs neither resource preempts T1; priority inheritance closes that gap. The [real-time scheduling](/real-time-scheduling#priority-inversion) chapter treats it in depth.

<Quiz id="q6" />

## Can this code deadlock? {#code-puzzles}

Code questions need two tools, one for each answer.

- **A timeline proves yes.** Pick an interleaving and step through it. If it ends with every thread blocked, the code can deadlock.
- **A lock-order graph proves no.** Draw one node per lock and an arrow X → Y whenever a thread acquires Y while it holds X, from every lock it holds at that moment. If the graph has no cycle, [no interleaving can deadlock](/deadlock-prevention#ordering-proof), which a timeline can never show because there are too many interleavings.

In the puzzles every lock starts free, and `lock` waits until the lock is free. Each thread runs its line once and then releases what it holds.

**Problem 23.** For each puzzle, can the threads deadlock?

1. T1: `lock(A); lock(B)`. T2: `lock(B); lock(A)`.
2. T1: `lock(A); lock(B)`. T2: `lock(B); lock(C)`. T3: `lock(C); lock(A)`.
3. As puzzle 2, but T3: `lock(A); lock(C)`.
4. T1: `lock(A); lock(B); unlock(B); lock(C)`. T2: `lock(C); lock(A)`.
5. T1: `lock(A); lock(B)`. T2: `lock(B); unlock(B); lock(A)`.

![Three panels, each with locks A, B and C as circles. An arrow X to Y means some thread acquires Y while holding X. Puzzle 2: A to B (T1), B to C (T2), C to A (T3), a cycle. Puzzle 3: A to B, B to C and A to C, every arrow following the order A, B, C, so no cycle. Puzzle 4: A to B and A to C from T1, and C to A from T2, so A and C form a cycle of two arrows.](figures/lock-order-graphs.svg)

*Figure 4. Lock-order graphs for puzzles 2, 3 and 4. A red cycle means some interleaving can deadlock.*

> [!SOLUTION] Show solution
>
> 1. **Yes**, the ABBA pattern. T1 takes A, T2 takes B, then each waits for the lock the other holds. It needs bad timing, both first locks before either second lock, so the code can pass many test runs and still hang.
> 2. **Yes.** No two threads take a pair in opposite orders, yet the arrows A → B, B → C and C → A form a cycle of three. The timeline: T1 takes A, T2 takes B, T3 takes C, and each then waits for the next. Checking pairs is the trap; look for cycles of any length.
> 3. **No.** The arrows A → B, B → C and A → C all follow one global order, so no cycle can form.
> 4. **Yes.** Releasing B leaves T1 holding A, so taking C adds the arrow A → C, and T2 adds C → A. Timeline: T1 takes A and B, releases B, T2 takes C, T1 waits for C while holding A, and T2 waits for A. Count what is held at each step.
> 5. **No.** T2 holds nothing when it asks for A, so it adds no arrow and hold and wait never occurs for it. The locks are those of puzzle 1 in the same opposite order, and what decides the answer is what a thread holds while it waits.

**Problem 24.** T1 runs the back-off loop below. Decide whether deadlock or livelock is possible (a) when T2 is the plain `lock(B); lock(A)`, and (b) when T2 runs the same loop with A and B swapped. `trylock` takes the lock if it is free and otherwise returns failure at once.

```text
lock(A);
while (!trylock(B)) {     // B is busy: back off
    unlock(A);
    lock(A);
}
// ... use A and B, then unlock both
```

> [!SOLUTION] Show solution
>
> 1. **(a) Neither.** Take the worst start: T1 holds A, T2 holds B. T1's trylock fails, and T2 blocks on A while holding B. T1 then releases A, T2 gets it, finishes and releases both, and T1 succeeds. One polite thread breaks the cycle. The argument assumes that a waiting thread eventually gets a lock that is released; a lock that lets T1 grab A back every time could starve T2, although no deadlock is possible.
> 2. **(b) Livelock is possible, deadlock is not.** Neither thread ever waits while holding a lock. With equal speed, T1 takes A and T2 takes B, both trylocks fail, both release, both take their first lock again, and the round repeats forever with both threads busy and neither progressing. A random pause before retrying breaks the rhythm, as in [Deadlock prevention](/deadlock-prevention#no-preemption).

**Problem 25.** Semaphores start at S = 2 and Q = 1. T1 runs `wait(S); wait(Q); signal(Q); signal(S)` and T2 runs `wait(Q); wait(S); signal(S); signal(Q)`. Can they deadlock?

> [!SOLUTION] Show solution
>
> 1. With S = 1, the textbook case, yes: T1 takes S, T2 takes Q, T1 sleeps on Q and T2 sleeps on S.
> 2. With S = 2, try the same timing. T1's `wait(S)` leaves S at 1, T2 takes Q, T1 sleeps on Q, and T2's `wait(S)` succeeds because S is still 1. T2 finishes and signals Q, which wakes T1.
> 3. **No.** S has room for both threads, so T2 never waits on it. Read the initial values before you recognise the pattern.

**Problem 26.** A transfer function avoids ABBA by locking the account at the lower address first. What happens on `transfer(a, a, 5)`, a transfer from an account to itself?

```text
transfer(x, y, amount):
    first  = lower address of x and y
    second = higher address of x and y
    lock(first);  lock(second)
    move amount; unlock both
```

> [!SOLUTION] Show solution
>
> 1. Here `first` and `second` are the same mutex. The thread locks it, then asks for it again.
> 2. Relocking a default mutex is undefined in POSIX; on Linux (glibc) the thread waits for itself forever, a deadlock with one thread, and an [error-checking mutex](/mutexes#mutex-types) would return `EDEADLK` instead. This is a cycle of length one. The lock order protects against other threads and does nothing about this.
> 3. The fix is one line at the start: when `x == y`, take one lock or return at once.

**Problem 27.** Under which of the four conditions does the textbook file each technique? (a) Request every resource at the start. (b) Release everything you hold before asking for more. (c) A global lock order. (d) Spooling the printer. (e) `trylock`, releasing what you hold on failure.

> [!SOLUTION] Show solution
>
> 1. **(a)** and **(b)** break hold and wait: a process never holds something while it waits.
> 2. **(c)** breaks circular wait, since every arrow of the lock-order graph points forward in the order.
> 3. **(d)** breaks mutual exclusion for the programs: they write to a queue, and only the spooler daemon touches the printer.
> 4. **(e)** is filed under no preemption. It is the textbook no-preemption rule (give back what you hold on failure). Strictly, the thread also never waits while holding, so hold and wait is broken too; the two conditions overlap here.

> [!DEEPER] Going deeper: a lock order in a real kernel
>
> The teaching kernel xv6 keeps one lock order in the code that ends a process and the code that waits for it. [kexit](xv6:kernel/proc.c#kexit) takes `wait_lock` first and then the exiting process's own lock, and [kwait](xv6:kernel/proc.c#kwait) takes `wait_lock` first and then the lock of each child it examines. Every arrow of the lock-order graph for these two functions points from `wait_lock` to a process lock, so the graph has no cycle. If `kexit` took the process lock first, the pair would be the first puzzle over again: a parent in `kwait` holds `wait_lock` and asks for the child's lock, while the child in `kexit` holds its own lock and asks for `wait_lock`. That hang would need a parent to be waiting at the moment its child exits, so it could pass many tests.

<Quiz id="q7" />

> [!PROSES] Practice in Proses
> - [A lock-order graph, built for you](proses:topic/dl-lockdep) records the arrows of three threads in a ring, the case of the second puzzle.
> - [Two locks in opposite orders](proses:topic/dl-lock-order) steps the bad interleaving of the first puzzle and the same threads with one order.
> - [Record the lock orders](proses:exercise/dl-x-lockdep-edges) asks you to write down the arrows of a program.
> - [A warning after a good run](proses:exercise/dl-x-lockdep-warn) asks why a warning appears although nothing hung.

## Designing without deadlock {#design}

Three small systems follow, each first written the obvious way, which deadlocks, and then fixed. They share one recipe: find the resources an operation holds together, ask whether two operations can take them in opposite orders, and then either order them by something fixed or limit how many can be held at once.

### Bank transfers {#design-bank}

Ten accounts each have a lock, and teller threads move money between random pairs, locking `from` and then `to`. [Deadlock prevention](/deadlock-prevention#bank-transfer) runs this program: two transfers in opposite directions form the ABBA cycle, and three can form a longer one. A transfer 3 → 7 holds 3 and waits for 7, a transfer 7 → 5 holds 7 and waits for 5, and a transfer 5 → 3 holds 5 and waits for 3. The order depends on the role of an account in a call, which changes from call to call.

Locking the lower account number first turns the three arrows into 3 → 7, 5 → 7 and 3 → 5. Every arrow points from a smaller number to a larger one, so no path can return to its start. The run then completes, and the total money stays at 10000, which also shows that each transfer held both locks while it moved money.

### A four-block railway junction {#design-junction}

A square junction is cut into blocks 0 to 3 arranged in a ring. A train from direction $d$ enters block $d$ and needs block $d+1$ to leave, wrapping round, so the train from direction 3 needs blocks 3 and 0. Four trains, one per direction, each make 1000 trips. When all four enter at once, each holds its block and waits for the next: the dining philosophers with four philosophers and four forks.

![Two panels, each a square junction of four blocks: 0 top left, 1 top right, 2 bottom right, 3 bottom left. A train in block d needs block d plus 1, going round clockwise. Left, naive: trains T0 to T3 each hold their own block and wait for the next, so the four waits form a cycle. Right, at most three trains inside: T3 is kept out, block 3 is free, so T2, which waits for block 3, can move on and leave, and then T1 and T0 follow.](figures/junction.svg)

*Figure 5. Four trains can close the ring of waits. With three inside, some block is free, and the train behind it can leave.*

Two fixes are the [waiter](/readers-writers-problem#waiter) and the [asymmetric](/readers-writers-problem#asymmetric) solutions of the dining philosophers. A counting semaphore `room`, initialised to 3, admits at most three trains; or every train takes its lower-numbered block first, so the train from direction 3 takes block 0 before block 3.

```c id="train"
void *train(void *arg) {
    int d = (int)(long)arg;
    int a = d, b = (d + 1) % 4;   /* own block, next block */
    if (mode == 2 && b < a) {     /* ordered: lower-numbered block first */
        a = b;
        b = d;
    }
    for (int k = 0; k < TRIPS; k++) {
        if (mode == 1)
            sem_wait(&room);
        pthread_mutex_lock(&block[a]);
        usleep(50);               /* moving into the first block */
        pthread_mutex_lock(&block[b]);
        atomic_fetch_add(&trips[d], 1);
        pthread_mutex_unlock(&block[b]);
        pthread_mutex_unlock(&block[a]);
        if (mode == 1)
            sem_post(&room);
    }
    return NULL;
}
```

If all three trains inside were waiting, each would hold one block, so at least one block would be free. The train in the block just before it in the ring needs exactly that block, so it moves on and leaves, and the train behind it can then follow. A cycle of waits needs all four blocks held by four waiting trains. The counting bound of [the resource-bounds section](#resource-bounds) assumes interchangeable units. Blocks are not interchangeable, but in a ring every waiting train wants the block of the next train, so the ring argument above gives the same number, 4: three trains that each need 2 blocks need $3 \times (2-1) + 1 = 4$ blocks, which is exactly what the junction has. Four trains would need 5.

> [!REALRUN] On a real machine
> On an Intel i9 machine with 32 hardware threads, each mode of the program below ran three times with gcc and three times with clang. The naive version hung every time before a single trip completed, and the watchdog reported it after one second. Both fixes completed all 4000 trips in about 0.3 to 0.4 s:
>
> ```text
> naive: stuck after 0 of 4000 trips
> three_inside: trips 1000 1000 1000 1000
> ordered: trips 1000 1000 1000 1000
> ```
>
> The pause between the two locks gives every train time to take its first block, so the cycle forms at once.

<details><summary>Full program</summary>

```c title="junction.c"
/* junction.c: a square junction cut into 4 blocks. A train from direction d
   holds block d and needs block d+1 (mod 4) to leave. 4 trains, 1000 trips each.
   Usage: ./junction naive | three_inside | ordered */
#define _DEFAULT_SOURCE   /* usleep under -std=c17 */
#include <pthread.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

enum { TRIPS = 1000 };
pthread_mutex_t block[4];
sem_t room;                       /* three_inside: at most 3 trains inside */
int mode;                         /* 0 naive, 1 three_inside, 2 ordered */
atomic_int trips[4];

void *train(void *arg) {
    int d = (int)(long)arg;
    int a = d, b = (d + 1) % 4;   /* own block, next block */
    if (mode == 2 && b < a) {     /* ordered: lower-numbered block first */
        a = b;
        b = d;
    }
    for (int k = 0; k < TRIPS; k++) {
        if (mode == 1)
            sem_wait(&room);
        pthread_mutex_lock(&block[a]);
        usleep(50);               /* moving into the first block */
        pthread_mutex_lock(&block[b]);
        atomic_fetch_add(&trips[d], 1);
        pthread_mutex_unlock(&block[b]);
        pthread_mutex_unlock(&block[a]);
        if (mode == 1)
            sem_post(&room);
    }
    return NULL;
}

int total(void) {
    return trips[0] + trips[1] + trips[2] + trips[3];
}

int main(int argc, char *argv[]) {
    const char *m = argc > 1 ? argv[1] : "naive";
    mode = !strcmp(m, "three_inside") ? 1 : !strcmp(m, "ordered") ? 2 : 0;
    sem_init(&room, 0, 3);
    for (int i = 0; i < 4; i++)
        pthread_mutex_init(&block[i], NULL);
    pthread_t t[4];
    for (long d = 0; d < 4; d++)
        pthread_create(&t[d], NULL, train, (void *)d);
    int last = -1, idle = 0;      /* watchdog: 1 s without a trip = stuck */
    while (total() < 4 * TRIPS && idle < 10) {
        usleep(100000);
        int now = total();
        idle = (now == last) ? idle + 1 : 0;
        last = now;
    }
    if (idle == 10) {
        printf("%s: stuck after %d of %d trips\n", m, last, 4 * TRIPS);
        return 1;
    }
    for (int d = 0; d < 4; d++)
        pthread_join(t[d], NULL);
    printf("%s: trips %d %d %d %d\n", m, trips[0], trips[1], trips[2], trips[3]);
    return 0;
}
```

With the argument `ordered`, it prints:

```text output-of="junction-ordered"
ordered: trips 1000 1000 1000 1000
```

</details>

### Renaming across directories {#design-rename}

A rename moves an entry from one directory to another and must lock both. The program below has eight directories in a small tree: 0 is the root, 1 and 2 are below it, 3, 4 and 5 are below 1, and 6 and 7 below 2. Eight threads make random renames. Locking the source directory first deadlocks as soon as a rename from 3 to 6 meets one from 6 to 3, the bank's mistake once more.

The rest of a file system walks paths downward, locking a parent before its child, so a rename must agree with that. The fix is to lock an **ancestor before its descendant**, and two unrelated directories in some fixed order.

```c id="do-rename"
void do_rename(int src, int dst) {    /* src != dst */
    int first = src, second = dst;    /* source_first: as given */
    if (mode == 2)                    /* one cross-directory rename at a time */
        pthread_mutex_lock(&rename_mutex);
    if (mode != 0 && (is_ancestor(dst, src) ||        /* ancestor first */
        (mode == 1 && !is_ancestor(src, dst) && dst < src))) {
        first = dst;                  /* ancestor_first: else lower number */
        second = src;
    }
    pthread_mutex_lock(&dirlock[first]);
    pthread_mutex_lock(&dirlock[second]);
    if (entries[src] > 0) {
        entries[src]--;
        entries[dst]++;
    }
    pthread_mutex_unlock(&dirlock[second]);
    pthread_mutex_unlock(&dirlock[first]);
    if (mode == 2)
        pthread_mutex_unlock(&rename_mutex);
}
```

Why not simply order by the directory's number, as the bank ordered accounts? In a real file system the number is the directory's [inode](/file-system-implementation-and-allocation#unix-inode) number, assigned from whatever is free when the directory is created, and moves keep it. Suppose directories a and b get numbers 4 and 9, and then a is moved into b. Now d9 is the parent of d4. A path walk locks d9 then d4, while a rename ordered by number locks d4 then d9: the ABBA cycle between two rules that are each sensible alone.

In this program the numbers happen to grow downward, so "ancestor first, else lower number" is a single consistent order. With real inode numbers it is not, and Linux's rename code, in the [virtual file system layer](/vfs-nfs-and-modern-file-systems#vfs), adds one more lock: it takes a per-file-system rename mutex before locking the two directories, ancestor first. The `linux_style` mode does the same.

> [!REALRUN] On a real machine
> Each mode ran three times with gcc and three times with clang on the same machine. `source_first` hung every time, after between 115 and 1604 of the 800,000 renames. The other two finished in about 0.1 to 0.2 s, and the 800 entries the directories start with were all still there:
>
> ```text
> source_first: stuck after 1604 of 800000 renames
> ancestor_first: 100000 renames by each of 8 threads, entries 800
> linux_style: 100000 renames by each of 8 threads, entries 800
> ```

> [!DEEPER] Going deeper: why the rename mutex is needed
>
> "Ancestor first, else lower number" compares two directories at a time, and with real inode numbers that comparison is not transitive. Let d9 be an ancestor of d4, and let d6 be unrelated to both. The rule puts d9 before d4 (ancestor), d4 before d6 (lower number) and d6 before d9 (lower number), a cycle. Three concurrent renames, between d9 and d4, d4 and d6, and d6 and d9, can each take their first lock and wait for the next. An exhaustive search over all interleavings of those three renames finds the deadlock, and finds none once each rename first takes a single rename mutex. With the mutex, at any moment at most one rename holds two directory locks, so among the locks held at that moment the only sideways arrow comes from that rename. Every other arrow points from a parent to a child, and a path that leaves a directory sideways can never come back down to it. Over the whole run the lock-order graph still contains the cycle; the rename mutex is an outer lock that every rename on the cycle must hold first. That is the case where a cycle in that graph cannot actually close, which is why lockdep needs annotations for it.

<details><summary>Full program</summary>

```c title="rename.c"
/* rename.c: a directory tree of 8 directories, 100 entries in each. A rename
   moves one entry between two directories and locks both. 8 threads, random renames.
   Usage: ./rename source_first | ancestor_first | linux_style */
#define _DEFAULT_SOURCE   /* rand_r and usleep under -std=c17 */
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { DIRS = 8, THREADS = 8, RENAMES = 100000 };
/* 0 is the root; 1 and 2 are under it; 3, 4, 5 under 1; 6, 7 under 2 */
const int parent[DIRS] = { -1, 0, 0, 1, 1, 1, 2, 2 };
pthread_mutex_t dirlock[DIRS];
pthread_mutex_t rename_mutex = PTHREAD_MUTEX_INITIALIZER;
int entries[DIRS];
int mode;            /* 0 source_first, 1 ancestor_first, 2 linux_style */
atomic_long done;

int is_ancestor(int a, int b) {       /* is a above b in the tree? */
    for (b = parent[b]; b >= 0; b = parent[b])
        if (b == a)
            return 1;
    return 0;
}

void do_rename(int src, int dst) {    /* src != dst */
    int first = src, second = dst;    /* source_first: as given */
    if (mode == 2)                    /* one cross-directory rename at a time */
        pthread_mutex_lock(&rename_mutex);
    if (mode != 0 && (is_ancestor(dst, src) ||        /* ancestor first */
        (mode == 1 && !is_ancestor(src, dst) && dst < src))) {
        first = dst;                  /* ancestor_first: else lower number */
        second = src;
    }
    pthread_mutex_lock(&dirlock[first]);
    pthread_mutex_lock(&dirlock[second]);
    if (entries[src] > 0) {
        entries[src]--;
        entries[dst]++;
    }
    pthread_mutex_unlock(&dirlock[second]);
    pthread_mutex_unlock(&dirlock[first]);
    if (mode == 2)
        pthread_mutex_unlock(&rename_mutex);
}

void *worker(void *arg) {
    unsigned seed = (unsigned)(long)arg;
    for (int k = 0; k < RENAMES; k++) {
        int s = rand_r(&seed) % DIRS, d = rand_r(&seed) % DIRS;
        if (s != d)
            do_rename(s, d);
        atomic_fetch_add(&done, 1);
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    const char *m = argc > 1 ? argv[1] : "source_first";
    mode = !strcmp(m, "ancestor_first") ? 1 : !strcmp(m, "linux_style") ? 2 : 0;
    for (int i = 0; i < DIRS; i++) {
        entries[i] = 100;
        pthread_mutex_init(&dirlock[i], NULL);
    }
    pthread_t t[THREADS];
    for (long i = 0; i < THREADS; i++)
        pthread_create(&t[i], NULL, worker, (void *)(i + 1));
    long last = -1;
    int idle = 0;                     /* watchdog: 1 s without progress = stuck */
    while (atomic_load(&done) < (long)THREADS * RENAMES && idle < 10) {
        usleep(100000);
        long now = atomic_load(&done);
        idle = (now == last) ? idle + 1 : 0;
        last = now;
    }
    if (idle == 10) {
        printf("%s: stuck after %ld of %d renames\n", m, last, THREADS * RENAMES);
        return 1;
    }
    for (int i = 0; i < THREADS; i++)
        pthread_join(t[i], NULL);
    int sum = 0;
    for (int i = 0; i < DIRS; i++)
        sum += entries[i];
    printf("%s: %d renames by each of %d threads, entries %d\n", m, RENAMES, THREADS, sum);
    return 0;
}
```

With the argument `linux_style`, it prints:

```text output-of="rename-linux"
linux_style: 100000 renames by each of 8 threads, entries 800
```

</details>

### The recipe, and testing it {#design-recipe}

The three designs follow one recipe.

1. List the resources that one operation holds at the same time.
2. Ask whether two operations can take them in opposite orders. A rule based on roles, such as source and destination, usually allows it.
3. Order by identity: an account number, a lock's address, or a position in a tree that agrees with the code's other locking rules.
4. Or limit how many operations hold resources at once, so that a full cycle cannot form.

Then test under load, because a bad interleaving is rare. In debug builds, Linux's lockdep checks every lock acquisition against the order seen so far and reports an inversion the first time both orders occur, even if that run did not hang, as described in [deadlock detection](/deadlock-detection-and-recovery#lockdep).

<Quiz id="q8" />

A last exercise ties the chapter together. Five philosophers share five chopsticks, and a waiter admits at most $m$ of them to the table. Use the ring argument (the counting bound gives the same number here) to find the largest $m$ that rules out deadlock, then check your answer against the lock-order graph of the philosophers who are seated.
