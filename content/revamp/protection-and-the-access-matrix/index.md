---
title: "Protection Domains and the Access Matrix"
slug: "protection-and-the-access-matrix"
date: "2026-12-13"
updated: "2026-12-13"
description: "Protection decides which process may perform which operation on which object. This chapter builds the access matrix from protection domains, shows the rights that change it, and shows how systems store it and revoke rights."
tags: [operating-systems, protection, access-matrix, least-privilege, protection-rings, capabilities, access-control-lists, revocation]
series: "Operating Systems"
series_order: 57
teaches: [principle-of-least-privilege, protection-domains, access-matrix, acls-vs-capabilities, revocation]
mentions: [policy-vs-mechanism, compartmentalization, audit-trail, defense-in-depth, protection-rings, exception-levels, need-to-know, domain-switching, setuid, copy-owner-control-rights, confinement-problem, global-table, lock-and-key, mandatory-access-control, linux-capabilities]
prerequisites: [why-os, directories-links-and-file-protection]
merged_from: []
---

A computer runs many processes for many users, and they share files, memory, devices and the CPU. **Protection** is the part of the operating system that decides, on every access, whether a given process may perform a given operation on a given object. It is an internal problem: the rules are about the users and programs already on the machine. **Security** is the wider problem that also covers attacks from outside, which the chapters on [program threats](/the-security-problem-and-program-threats) and [security defenses](/authentication-and-security-defenses) treated. This chapter and the [next](/beyond-the-access-matrix) follow the protection chapter of Silberschatz, Galvin and Gagne's *Operating System Concepts*.

**Prerequisites:** [dual mode and system calls](/why-os#dual-mode) and [Unix permission bits and setuid](/directories-links-and-file-protection#special-bits).

## Goals, policy and mechanism {#goals}

Protection has two goals. The first is to stop a user from breaking an access rule on purpose. The second is more general: every user, program or subsystem should use resources only in the ways the stated policies allow. A side benefit is reliability: checks at the boundaries between subsystems catch hidden faults before a faulty part damages a healthy one.

The design separates two things.

- A **mechanism** says *how* something is enforced, for example the check made on every access.
- A **policy** says *what* is allowed. It may be fixed in the design, set by administrators, or set by users for their own files.

Policies differ between systems and change over time, while a general mechanism stays the same, and application writers can use it for their own resources.

## Four design principles {#principles}

**Least privilege.** Give every program, user and system exactly the rights its task needs, and only for as long as it needs them. Silberschatz compares it to a security guard whose passkey opens only the doors he guards, and only during his shift. In an operating system this means separate accounts for every user and doing root's work one command at a time. The reason is damage control: a buggy or hijacked process can use every right it holds, including those its task never needed. [The security problem](/the-security-problem-and-program-threats#least-privilege) met it first.

**Problem.** A nightly backup job runs as root. It reads the files under `/home`, writes into `/backup/archive` and reads its configuration file `/etc/backup.conf`. Count rights as (object, operation) pairs, with four operations (read, write, execute, delete) on five objects: the three above, `/etc/shadow` and `/lib/modules`. How many rights does the job hold, how many does it need, and how many are extra?

> [!SOLUTION] Show solution
>
> 1. Root passes every permission check, so the job holds all four operations on all five objects:
>
>    $$5 \times 4 = 20.$$
>
> 2. It needs read on `/home`, write on the archive and read on the configuration file: 3 rights.
> 3. The extra rights number $20 - 3 = 17$, among them all four on `/etc/shadow`, the file of password hashes. One bug in the job hands all of them to an attacker.
> 4. Least privilege means the right size, which is not always small: the job must read every home file. Linux can grant exactly that power without the rest of root, through `CAP_DAC_READ_SEARCH` (read any file, search any directory), one of the [Linux capabilities](/beyond-the-access-matrix#linux-capabilities) of the next chapter.

**Compartmentalization.** Put each part of a system behind its own permissions, so that breaking into one part does not open the others. A mail server built as one process with 12 rights can be split into three processes: one receives mail from the network, one queues it and one delivers it into mailboxes, each with only its own 4 rights. An attacker who breaks the network-facing part of the single process gets all 12 rights; in the split design he gets 4, about 33 percent.

**Audit trail.** Record who asked for what, on which object, and what the answer was, for later checking. A trail such as "uid 1001 opened `/etc/shadow` for reading: denied", followed by "uid 1001 ran `passwd`, effective uid 0" and "uid 0 wrote `/etc/shadow`", shows what happened in order. Denied attempts are often the first sign of an attack. An attacker who has become root can edit the log, so [logs belong on another machine](/authentication-and-security-defenses#auditing).

**Defense in depth.** No single layer is enough, so put several different layers between an attack and the asset: a firewall, least privilege, and [memory defenses](/the-security-problem-and-program-threats#defenses) such as non-executable stacks and address randomization. The [chapter on security defenses](/authentication-and-security-defenses#defense-in-depth) treats these layers; the arithmetic below shows why they must differ.

**Problem.** 10000 attacks arrive. Layer A lets 10 percent through, layer B 20 percent and layer C 5 percent. How many get past all three if the layers fail independently? How many at least if all three fail on the same kind of hole?

> [!SOLUTION] Show solution
>
> 1. Independent layers multiply:
>
>    $$
>    \begin{aligned}
>    10000 \times 0.10 &= 1000,\\
>    1000 \times 0.20 &= 200,\\
>    200 \times 0.05 &= 10.
>    \end{aligned}
>    $$
>
>    The chance that one attack passes is $0.1 \times 0.2 \times 0.05 = 0.001$.
> 2. If the three layers fail on the same hole, an attack that passes the strongest layer, C, passes the others too, so at least $10000 \times 0.05 = 500$ get through.
> 3. That is 50 times as many as 10. Before multiplying, ask whether the layers really are independent; checks of the same kind, written by the same team, tend to fail together, which is why the layers should differ in kind.

<Quiz id="q1" />

## Privilege in hardware: rings and exception levels {#rings}

Least privilege needs the CPU to know how privileged the running code is. The simplest form is the [dual mode](/why-os#dual-mode) of user mode and kernel mode, one bit. Intel x86 has four **rings**: ring 0 is the most privileged and ring 3 the least. The kernel runs in ring 0 and user code in ring 3; Linux and Windows do not use rings 1 and 2.

The current ring is kept in the lowest 2 bits of the 16-bit code segment register CS, called the **current privilege level** (CPL). On most Linux x86-64 systems the kernel's CS is 0x10, whose low bits 00 mean ring 0, and user code runs with CS 0x33, whose low bits 11 mean ring 3. No ordinary instruction can write CS. The CPU enters ring 0 in three ways, each time loading the kernel's CS itself and jumping to an entry point the kernel set up in advance (`sysret` or `iret` returns to ring 3):

1. a [**system call**](/system-calls#entry) instruction, with which the program asks for a service;
2. an **interrupt**, such as the timer, which arrives without the program asking;
3. a **fault** or **trap**, caused by the program itself, for example by touching a bad address.

Before a privileged instruction such as `hlt` (stop the CPU) the CPU checks the CPL, and in ring 3 it raises a general protection fault instead of executing it.

**Problem.** Process P starts in ring 3 and does six things in turn: (1) adds two numbers; (2) calls `read`, whose library wrapper executes the system-call instruction; (3) the kernel copies the data and executes `sysret`; (4) a timer interrupt arrives; (5) the scheduler picks P again and executes `iret`; (6) P executes `hlt`. How many times does the ring change, how many times does the CPU enter ring 0, and how many of those entries did P ask for?

> [!SOLUTION] Show solution
>
> 1. Step 1 stays in ring 3.
> 2. Step 2 moves to ring 0 (change 1, requested by P). Step 3 returns to ring 3 (change 2).
> 3. Step 4 moves to ring 0 (change 3, from outside). Step 5 returns to ring 3 (change 4).
> 4. Step 6: `hlt` is privileged and P is in ring 3, so it does not execute. The CPU raises a general protection fault and enters ring 0 (change 5). Linux usually answers by sending P the signal SIGSEGV, which ends it by default.
> 5. In total there are 5 changes and 3 entries into ring 0, of which P asked for 1. The trap is to think that `hlt` takes the CPU into ring 0 and halts it; the CPU checks the ring first.

**Virtual machines** add a level below ring 0. Each guest kernel runs in its own ring 0, and the hypervisor runs in a more privileged mode that Silberschatz calls ring −1 and Intel calls VMX root operation; the [chapter on virtual machines](/protection-virtual-everything#hardware-assist) develops this.

**ARM.** 32-bit ARM had a user mode (USR) and a supervisor mode (SVC) for the kernel, and its TrustZone extension adds a *secure world*, entered with the SMC (secure monitor call) instruction, that holds keys even the kernel cannot read. 64-bit ARMv8 has four **exception levels**: EL0 for applications, EL1 for the kernel, EL2 for a hypervisor and EL3 for the secure monitor. The numbering runs opposite to x86: a higher exception level means more privilege, so EL3 is the top.

> [!DEEPER] Going deeper: three privilege levels in xv6
>
> The teaching kernel xv6 runs on RISC-V, which has machine, supervisor and user modes. The CPU starts in machine mode, and [start()](xv6:kernel/start.c#start) sets the previous-mode field to supervisor, stores the address of `main` as the place to return to and executes `mret`, which lands in the kernel at supervisor level. A user program runs in user mode and enters the kernel with the `ecall` instruction; [usertrap()](xv6:kernel/trap.c#usertrap) then reads the cause of the trap and dispatches the system call. The instructions that read or write control registers are wrapped as small functions in [riscv.h](xv6:concept/privileged-instructions), and they trap when user code executes them, the same check that stops `hlt` in the outermost ring.

<Quiz id="q2" />

## Protection domains {#domains}

A computer is a collection of **objects**. Hardware objects include the CPU, memory segments, printers and disks; software objects include files, programs and semaphores. Each object has a unique name and a set of operations that fits its type: a CPU executes, memory is read and written, and a file is created, read, written and deleted.

A process should reach only the objects it needs for its current task. This is the **need-to-know principle**: a called procedure sees only its own variables and its parameters, and a compiler opens only the files it was given. In Silberschatz's terms, need-to-know is the policy and least privilege the mechanism that achieves it.

> [!DEFINITION] Access right and domain
>
> An **access right** is a pair $\langle$object, rights-set$\rangle$, where the rights-set is a subset of the operations valid on the object. A **domain** is a set of access rights. Every process runs in a domain, and the domain decides what it may do.

![Three overlapping ovals labelled D1, D2 and D3. D1 holds F1 with read and F2 with read and write. D2 holds F2 with read and F3 with execute. D3 holds F1 with read and write. The pair P1 with print lies in the overlap of D2 and D3.](figures/domains.svg)

*Figure 1. Three domains. Domains may share an access right, here print on the printer P1, and one object may appear in several domains with different rights.*

In Figure 1, D1 may write F2, but D2 may not, since its pair for F2 holds only read. A request passes only if the object is in the domain *and* the operation is in its rights-set. The rights belong to the domain: a process that moves from D1 to D2 loses write on F2.

**Static and dynamic association.** Suppose a process first reads its input and then writes its output. If its domain is fixed for its whole life (a **static** association), the domain must hold both rights from the start, more than either phase needs, which breaks least privilege. With a **dynamic** association the process moves from a read-only domain to a write-only domain between the phases (**domain switching**), or the contents of its domain are changed. A domain can be a user (switching at logout and login), a process (switching when one process sends a message to another and waits), or a procedure (every call switches).

**Rings as nested domains.** Rings are domains that nest: whatever ring 3 may do, ring 2 may do too, and so on down to ring 0, and MULTICS built its protection on such nesting. The domains of Figure 1 do not nest (D1 may write F2 but D2 may not, and D2 may execute F3 but D1 may not), so general domains need a table of domains by objects.

## Switching domains in Unix {#unix-domains}

In Unix the domain is the user ID. A program file with the **setuid** bit runs with the effective uid of the file's owner, while the real uid stays that of the user who started it; permission checks use the effective uid, so running such a program is a domain switch (details in the [chapter on file protection](/directories-links-and-file-protection#special-bits)). Silberschatz mentions two alternatives: only programs in one special directory may change their user ID, or the user ID never changes and users send requests to a daemon started at boot with a special ID, as in TOPS-20.

The risk is plain: a bug in a setuid-root program gives root to anyone who can run it, as a [buffer overflow](/the-security-problem-and-program-threats#buffer-overflow) does. Such programs should be few and small.

**Problem.** alice has uid 1001 and bob uid 1002. alice belongs to neither bob's group nor root's, and the directories let her reach every file. She runs four programs: `passwd` (owner root, mode 4755), `tool` (owner bob, mode 4755), `mine` (owner alice, mode 4755) and `t2` (owner bob, mode 4700). Give the real and effective uid of each run. Can `tool` read bob's file `report`, whose mode is 0600?

> [!SOLUTION] Show solution
>
> 1. In mode 4755 the leading 4 is setuid, the owner has rwx and group and others have r-x. For `passwd`: real 1001, effective 0.
> 2. For `tool`: real 1001, effective 1002, bob's domain.
> 3. For `mine`: real and effective are both 1001. alice is the owner, so nothing changes.
> 4. For `t2`: mode 4700 gives others nothing, not even execute, so the program does not run and no switch happens.
> 5. `tool` runs with effective uid 1002, the owner of `report`, so it can read it. alice herself cannot, since 0600 gives others nothing.
> 6. Two traps: the real uid stays 1001 in every run, and setuid gives the identity of the file's owner, which is root only when root owns the file.

> [!PROSES] Practice in Proses
> - [Protection domains and rings](proses:topic/prot-domains) steps requests through a matrix of rings.
> - [Three rings in a matrix](proses:exercise/prt-x-rings) asks you to fill in nested domains.
> - [setuid: running with the owner's rights](proses:lesson/prt-setuid) follows the real and effective uid.

<Quiz id="q3" />

## The access matrix {#access-matrix}

The **access matrix** has one row per domain and one column per object. The entry $\text{access}(i, j)$ is the set of operations that a process running in domain $D_i$ may invoke on object $O_j$. On every operation the system looks at exactly one cell, and an empty cell means no access.

|        | F1          | F2   | F3          | printer |
|--------|-------------|------|-------------|---------|
| **D1** | read        |      | read, write |         |
| **D2** |             | read |             | print   |
| **D3** | read, write | exec |             |         |
| **D4** |             |      | read        | print   |

Two requests show the rule. A write to F1 from D3 is allowed, since (D3, F1) holds write. A read of F1 from D2 is refused, since (D2, F1) is empty, even though D1 and D3 may read F1.

The matrix is the mechanism, and what its cells hold is policy, set by users and administrators. When D2 creates a file F4, a new column F4 appears and D2 decides what goes in it. Who may change entries later is itself recorded in the matrix, through four more rights: switch, copy, owner and control.

### Domains as objects: switch {#switch}

A domain can itself be an object, with one operation: **switch** into it. Add a column for every domain. If switch $\in \text{access}(i, D_j)$, a process in $D_i$ may switch to $D_j$; the process stays the same, but from then on the system checks its operations against row $D_j$. For the matrix above, the domain columns hold four switch entries:

|        | D1     | D2     | D3     | D4 |
|--------|--------|--------|--------|----|
| **D1** |        | switch |        |    |
| **D2** |        |        | switch |    |
| **D3** |        |        |        |    |
| **D4** | switch |        | switch |    |

**Problem.** A process starts in D1. Which domains can it reach? Can it ever print? Can it ever hold write on F1 and write on F3 at the same time?

> [!SOLUTION] Show solution
>
> 1. Row D1 holds switch only under D2, and row D2 only under D3. Row D3 holds no switch, so the path ends there. No row holds switch under D4, so nobody reaches D4. The process can be in D1, D2 or D3.
> 2. Print appears in rows D2 and D4. D2 is reachable, so the process can print after one switch.
> 3. Write on F3 is only in row D1 and write on F1 only in row D3. A process is in one domain at a time, so it never holds both, and there is no switch from D3 back to D1 either.
> 4. A switch replaces the row; it does not add the rows along the path.

## Rights that change the matrix {#changing-the-matrix}

Switch changes the row a process uses but leaves the matrix alone; three more rights change entries, each in one part of the matrix.

![A four-by-four access matrix with domain rows D1 to D4 and columns F1, F2, F3 and D2. The cell D1, F2 holds read-star and the whole column F2 is shaded: copy works in this column. The cell D3, F3 holds owner and column F3 is shaded: the owner can add or remove in this column. The cell D4, D2 holds control and row D2 is shaded: control can remove from this row.](figures/where-rights-act.svg)

*Figure 2. Copy and owner act within a column; control acts on a row.*

### Copy, transfer and limited copy {#copy}

A right written with an asterisk, $R^*$, carries the **copy** flag. If $R^* \in \text{access}(i, j)$, a process in $D_i$ may copy $R$ into any cell of column $j$, and only of column $j$. Copying only adds rights; it never removes one. There are three forms:

- **copy**: the giver may write $R$ or $R^*$ into the new cell and keeps its own $R^*$;
- **transfer**: $R^*$ moves to the new cell and leaves the giver's cell;
- **limited copy**: only $R$ is written, so the receiver may use the right but cannot pass it on.

A system may pick one of these or offer all three as separate rights.

|        | F1           | F2           | F3    |
|--------|--------------|--------------|-------|
| **D1** | read*, write |              | exec  |
| **D2** | exec         | read, write* |       |
| **D3** |              | read         | read* |

In this matrix D1 may copy read into (D3, F1). It may not copy write, which has no asterisk, and its read* says nothing about column F2, so it may not give D3 read on F2.

**Problem.** Starting from this matrix, four steps run in order. (1) D3 gives D2 read on F3 by limited copy. (2) D2 copies read on F3 to D1. (3) D3 transfers read* on F3 to D1. (4) D1 copies read on F3 to D3. Which steps are legal, and what is column F3 at the end?

> [!SOLUTION] Show solution
>
> 1. Legal. D3 holds read* on F3; a limited copy writes only read into (D2, F3).
> 2. Illegal. D2's read has no asterisk because step 1 was a limited copy. Nothing changes.
> 3. Legal. D3 still holds read*. It moves to (D1, F3), which already held exec, and (D3, F3) becomes empty.
> 4. Legal. D1 held only exec at the start, but after step 3 it holds read*, so it may give read to D3.
> 5. Column F3 ends as D1: exec, read*; D2: read; D3: read. Each step is checked against the matrix as it is at that moment.

### Owner {#owner}

If owner $\in \text{access}(i, j)$, a process in $D_i$ may add any right to, or remove any right from, any cell of column $j$, with or without the asterisk. Take this matrix:

|        | F1                 | F2           | F3          |
|--------|--------------------|--------------|-------------|
| **D1** | owner, read, write | read         |             |
| **D2** | exec               | owner, read* | write       |
| **D3** |                    |              | owner, exec |

D1 owns F1, so it may give D3 read on F1 (an owner needs no asterisk) and may remove exec from (D2, F1); copy could do neither, since D1's read on F1 has no asterisk and copy cannot remove. D1 may not give D3 write on F2, because column F2 belongs to D2.

If D2 wants D3 to read F2 and D1 to stop, it can give D3 read through owner or through its read*, but only owner lets it take D1's read away, because copy only gives. In general, taking a right away needs owner on the column or control over the row.

### Control {#control}

Control applies when the object is a domain. If control $\in \text{access}(i, D_j)$, a process in $D_i$ may remove any right from row $D_j$, and it may not add any. Take this matrix:

|        | F1          | F2          | D1     | D2     | D3      |
|--------|-------------|-------------|--------|--------|---------|
| **D1** | read        | write       |        | switch | control |
| **D2** | read, write | read        |        |        | switch  |
| **D3** | read, exec  | read, write | switch |        |         |

D1 has control over D3, so it may remove write from (D3, F2), leaving read, and may remove switch from (D3, D1), after which D3 can no longer switch to D1, since switch is a right like any other. D1 may not add exec to (D3, F2), because control only removes, and it may not remove write from (D2, F1), because its control covers row D3 only.

| Right | Condition | Effect |
|---|---|---|
| switch | switch in $\text{access}(i, D_j)$ | the process moves to $D_j$ |
| copy | $R^*$ in $\text{access}(i, j)$ | adds $R$ or $R^*$ in column $j$; giver keeps $R^*$ |
| transfer | $R^*$ in $\text{access}(i, j)$ | $R^*$ moves within column $j$ |
| limited copy | $R^*$ in $\text{access}(i, j)$ | adds $R$ only in column $j$ |
| owner | owner in $\text{access}(i, j)$ | adds or removes anything in column $j$ |
| control | control in $\text{access}(i, D_j)$ | removes anything from row $D_j$ |

### The rules in code {#matrix-code}

A cell fits in one word with one bit per right, and the copy flag of right $r$ is the same bit shifted left by 8. The three functions below apply the rules and return 1 for a legal operation and 0 otherwise.

```c id="matrix-rules"
/* copy (star = 1 gives R*), limited copy (star = 0), transfer (move = 1) */
static int copy(int i, unsigned r, int j, int k, int star, int move)
{
    if (!(M[i][j] & (r << 8)))          /* the giver needs R* in column j */
        return 0;
    if (move)
        M[i][j] &= ~STAR(r);
    M[k][j] |= star ? STAR(r) : r;      /* only column j can change */
    return 1;
}

static int add(int i, unsigned r, int k, int j)
{
    if (!(M[i][j] & OWNER))             /* owner: anywhere in column j */
        return 0;
    M[k][j] |= r;
    return 1;
}

static int remove_right(int i, unsigned r, int k, int j)
{
    if (!(M[i][j] & OWNER) && !(M[i][COL(k)] & CONTROL))
        return 0;                       /* needs owner of j or control of Dk */
    M[k][j] &= ~STAR(r);
    return 1;
}
```

**Problem.** Run six operations in order on the matrix below. (1) D2 copies read on F1 to D3. (2) D3 copies read on F2 to D2. (3) D1 transfers write* on F2 to D2. (4) D1 removes read from (D3, F1). (5) D1 adds write to (D2, F1). (6) D1 removes write from (D2, F2). Decide each step by hand before reading the program's output.

|        | F1          | F2     | D1 | D2     | D3      |
|--------|-------------|--------|----|--------|---------|
| **D1** | owner, read | write* |    | switch | control |
| **D2** | read*       |        |    |        | switch  |
| **D3** |             | read   |    |        |         |

<details><summary>Full program</summary>

```c title="matrix.c"
#include <stdio.h>

/* Each right is one bit; R* also sets the copy flag, the same bit shifted by 8. */
enum { OWNER = 1, CONTROL = 2, SWITCH = 4, READ = 8, WRITE = 16, EXEC = 32 };
#define STAR(r) ((r) | (r) << 8)
enum { F1, F2, D1, D2, D3, NCOL };          /* objects: two files, three domains */
#define COL(k) (D1 + (k))                   /* the column of domain index k */
static unsigned M[3][NCOL];                 /* row k is domain D(k+1) */

/* copy (star = 1 gives R*), limited copy (star = 0), transfer (move = 1) */
static int copy(int i, unsigned r, int j, int k, int star, int move)
{
    if (!(M[i][j] & (r << 8)))          /* the giver needs R* in column j */
        return 0;
    if (move)
        M[i][j] &= ~STAR(r);
    M[k][j] |= star ? STAR(r) : r;      /* only column j can change */
    return 1;
}

static int add(int i, unsigned r, int k, int j)
{
    if (!(M[i][j] & OWNER))             /* owner: anywhere in column j */
        return 0;
    M[k][j] |= r;
    return 1;
}

static int remove_right(int i, unsigned r, int k, int j)
{
    if (!(M[i][j] & OWNER) && !(M[i][COL(k)] & CONTROL))
        return 0;                       /* needs owner of j or control of Dk */
    M[k][j] &= ~STAR(r);
    return 1;
}

static void show(unsigned c, int last)
{
    static const char *nm[] = {"owner", "control", "switch",
                               "read", "write", "exec"};
    char buf[64] = "";
    int n = 0;
    for (int b = 0; b < 6; b++)
        if (c & 1u << b)
            n += sprintf(buf + n, "%s%s%s", n ? "," : "", nm[b],
                         c & 1u << (b + 8) ? "*" : "");
    printf(last ? " %s" : " %-12s", n ? buf : "-");
}

int main(void)
{
    static const char *col[NCOL] = {"F1", "F2", "D1", "D2", "D3"};
    M[0][F1] = OWNER | READ;   M[0][F2] = STAR(WRITE);
    M[0][D2] = SWITCH;         M[0][D3] = CONTROL;
    M[1][F1] = STAR(READ);     M[1][D3] = SWITCH;
    M[2][F2] = READ;

    int ok[6];
    ok[0] = copy(1, READ, F1, 2, 0, 0);     /* D2 copies read on F1 to D3 */
    ok[1] = copy(2, READ, F2, 1, 0, 0);     /* D3 copies read on F2 to D2 */
    ok[2] = copy(0, WRITE, F2, 1, 1, 1);    /* D1 transfers write* on F2 to D2 */
    ok[3] = remove_right(0, READ, 2, F1);   /* D1 removes read on F1 from D3 */
    ok[4] = add(0, WRITE, 1, F1);           /* D1 adds write on F1 for D2 */
    ok[5] = remove_right(0, WRITE, 1, F2);  /* D1 removes write on F2 from D2 */
    for (int s = 0; s < 6; s++)
        printf("step %d: %s\n", s + 1, ok[s] ? "legal" : "illegal");

    printf("  ");
    for (int j = 0; j < NCOL; j++)
        printf(j == NCOL - 1 ? " %s" : " %-12s", col[j]);
    printf("\n");
    for (int k = 0; k < 3; k++) {
        printf("D%d", k + 1);
        for (int j = 0; j < NCOL; j++)
            show(M[k][j], j == NCOL - 1);
        printf("\n");
    }
    return 0;
}
```

</details>

The program prints each verdict and then the final matrix:

```text output-of="matrix.c"
step 1: legal
step 2: illegal
step 3: legal
step 4: legal
step 5: legal
step 6: illegal
   F1           F2           D1           D2           D3
D1 owner,read   -            -            switch       control
D2 read*,write  write*       -            -            switch
D3 -            read         -            -            -
```

> [!SOLUTION] Show solution
>
> 1. Legal: D2 holds read* on F1, so it may copy read within column F1 to D3.
> 2. Illegal: D3's read on F2 has no asterisk.
> 3. Legal: D1 holds write*, which moves from (D1, F2) to (D2, F2).
> 4. Legal: D1 owns F1 and also controls D3, and either right lets it remove the read that step 1 put in (D3, F1).
> 5. Legal: D1 owns F1, so it may add write to (D2, F1).
> 6. Illegal. D1 does not own F2, after step 3 it holds no right on F2 at all, and its control covers row D3 only. The trap is to remember the write* that D1 held at the start: step 3 transferred it away.
> 7. Four steps are legal and two illegal, and the final matrix is the one printed.

> [!PROSES] Practice in Proses
> - [The access matrix and its operations](proses:topic/prot-matrix-ops) checks each step against the rules.
> - [Four operations on a matrix](proses:exercise/prt-x-after-ops) asks for the matrix after four steps.

<Quiz id="q4" />

## What the matrix cannot stop: confinement {#confinement}

Copy and owner limit how *rights* spread, but they leave the spread of *information* alone. Take two files: D1 may read `secret` and write `public`, and D2 may only read `public`. No cell holds an asterisk, owner or control, so no sequence of operations can ever give D2 a right on `secret`. Yet a process in D1 can read `secret`, write the same bytes into `public`, and a process in D2 can then read `public`. Every access was allowed, the matrix never changed, and D2 now knows the secret.

Guaranteeing that no information held in an object can migrate outside its execution environment is the **confinement problem**, and Silberschatz notes that it is unsolvable in general. Stopping the flow needs rules that follow the information itself, which is what [mandatory access control](/beyond-the-access-matrix#mac) does with labels that users cannot change.

## Storing a sparse matrix {#storing}

The system must store the matrix and consult it on every access. The running example has four domains and four objects:

|        | notes.txt   | grades.db   | a.out   | printer |
|--------|-------------|-------------|---------|---------|
| **D1** | read, write | read        | execute |         |
| **D2** | read        |             | execute | print   |
| **D3** |             | read, write |         | print   |
| **D4** | read        |             |         |         |

Nine of its 16 cells are filled and 7 are empty. Stored in full with 1 byte per cell (bit 0 read, bit 1 write, bit 2 execute, bit 3 print), the cell (D1, notes.txt) holds 03 in hexadecimal, and every empty cell still takes a byte. A **triple** $\langle$domain, object, rights$\rangle$ of three 4-byte fields takes 12 bytes, and only filled cells need one.

**Problem.** A server has 500 domains and 20000 objects, and a domain holds rights on 40 objects on average. How large is the full matrix at 1 byte per cell, what fraction is filled, and how large are the filled cells stored as 12-byte triples?

> [!SOLUTION] Show solution
>
> 1. Cells: $500 \times 20000 = 10000000$, which at 1 byte each is 10 MB.
> 2. Filled cells: $500 \times 40 = 20000$, a fraction of $20000 / 10000000 = 0.2$ percent.
> 3. As triples: $20000 \times 12 = 240000$ bytes, about 240 KB.
> 4. 99.8 percent of the matrix is empty, so no implementation stores empty cells. The real question is how to group the filled ones: all together, by column or by row.

**Global table.** The simplest layout keeps a list of triples, one per filled cell; the example has 9. A write to `grades.db` from D3 finds a matching triple and proceeds, and a read from D4 finds none and raises an exception. The table is usually too large for main memory, which costs extra I/O, and it cannot exploit groupings: if all 500 domains of the server may read `rules.pdf`, that one fact takes 500 triples, $500 \times 12 = 6000$ bytes.

**Access lists.** Cutting the matrix by columns gives each object an **access list** of $\langle$domain, rights$\rangle$ pairs with empty entries left out. The list of `grades.db` is $\langle$D1, {read}$\rangle$, $\langle$D3, {read, write}$\rangle$. A list can carry a **default set**: an operation in it is allowed without a search; otherwise the system looks for the domain's entry and raises an exception if there is none. If `rules.pdf` has the list $\langle$D1, {read, write}$\rangle$ and the default set {read}, D3 may read at once, D2's write finds no entry and fails, and D1's write finds its entry and succeeds. The Unix owner, group and other bits are a short fixed list of this kind (see [access-control lists](/directories-links-and-file-protection#access-control-lists)).

**Capability lists.** Cutting by rows gives each domain a **capability list**. D1's list is notes.txt {read, write}, grades.db {read}, a.out {execute}. Each entry is a **capability**: an object's name or address together with rights. A process names a capability to invoke an operation, and holding it is the permission; only the operating system may change the list itself. D2's list holds three capabilities, in slots 0 to 2, so a request through slot 7, which the process invented, finds nothing and fails.

Capabilities began as secure pointers that a program can use but not make or alter, so in memory they must be unforgeable. With **tags**, every word carries an extra bit that only hardware or firmware sets; a program that writes the same bit pattern produces a word with tag 0, which is just data. With a **split address space**, capabilities live where only the operating system may write.

**Lock and key.** A compromise between the two: every object has a list of unique bit patterns called **locks**, every domain has a list of patterns called **keys**, and a process gets access when one of its domain's keys matches one of the object's locks. The system keeps both lists out of users' reach.

**Problem.** Locks: `notes.txt` A7, `grades.db` 3C and E1, `printer` 5B. Keys: D1 holds A7 and 3C, D2 holds A7 and 5B, D3 holds E1 and 5B. Who reaches what? The owner then replaces lock E1 with 9D. Who loses access?

> [!SOLUTION] Show solution
>
> 1. D1: A7 opens `notes.txt` and 3C opens `grades.db`. D2: A7 opens `notes.txt` and 5B opens `printer`. D3: E1 opens `grades.db` and 5B opens `printer`. This is the same pattern as the matrix, leaving out `a.out` and D4.
> 2. After the change `grades.db` has locks 3C and 9D. No key of D3 matches, so D3 loses `grades.db`. D1's 3C still matches and D1 keeps its access.
> 3. Changing a lock removes access only for the keys that matched that lock, which gives selective revocation.

![The four-by-four running matrix in the middle. On the left, the column grades.db is cut out and becomes its access list: D1 read, D3 read and write. On the right, the row D1 is cut out and becomes its capability list: notes.txt read and write, grades.db read, a.out execute.](figures/matrix-slices.svg)

*Figure 3. An access list is one column of the matrix without its empty cells, and a capability list is one row.*

**Comparing the layouts.** An access list is searched on every access, and a capability, once handed out, is hard to revoke. Lock and key revokes by changing a lock, but its strength depends on key length: an 8-bit key has only 256 patterns, which are easy to guess.

**Problem.** On the server with 500 domains and 20000 objects, an auditor asks two questions: who can touch `grades.db`, and what can D2 touch? How many lists must be read for each, with access lists and with capability lists?

> [!SOLUTION] Show solution
>
> 1. Who can touch `grades.db`: with access lists, its list is the answer, 1 list. With capability lists, every domain's list must be read, 500 lists.
> 2. What can D2 touch: with capability lists, D2's list is the answer, 1 list. With access lists, every object's list must be read, 20000 lists.
> 3. Each layout answers one question from a single list and the other only by reading everything. That is the price of storing by column or by row.

<Quiz id="q5" />

## Checking once at open {#open-as-capability}

Real systems combine the two layouts: the first access searches the object's access list, and if it is allowed the process receives a capability for later accesses. In Unix a descriptor is an index into the process's own [file-descriptor table](/files-and-access-methods#unix-tables), whose entries 0, 1 and 2 are standard input, output and error. When a process opens `grades.db` for reading, the kernel checks the permissions once, creates an entry 3 that carries only the read right, and returns 3. A later `read(3, ...)` looks only at entry 3. At close the entry, and with it the capability, disappears. MULTICS and Berkeley's CAL did the same.

**Problem.** An access list has 300 entries and our domain is entry 120. The process reads 1000 times. How many comparisons are made if every read searches the list, and how many with a check at open? What happens to a write on the descriptor opened for reading?

> [!SOLUTION] Show solution
>
> 1. Every search stops at entry 120: $120 \times 1000 = 120000$ comparisons.
> 2. With open, the list is searched once (120 comparisons) and each read costs one check of the entry: $120 + 1000 = 1120$, about 107 times fewer.
> 3. The write is refused because entry 3 carries only read. On Linux it fails with `EBADF`, "bad file descriptor": the descriptor is not valid for that operation.
> 4. Every access is still checked after open, against the entry instead of the list.

The program below opens a file for reading, then has the owner remove every permission with `chmod`, and tries three accesses.

```c title="fdcap.c"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void)
{
    int fd = open("grades.db", O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0 || write(fd, "A B C", 5) != 5)
        return 1;
    close(fd);

    fd = open("grades.db", O_RDONLY);       /* the check happens here */
    chmod("grades.db", 0);                  /* owner now removes every right */

    char buf[8] = "";
    ssize_t n = read(fd, buf, 5);
    printf("read on the open descriptor: %zd bytes \"%s\"\n", n, buf);
    if (write(fd, "x", 1) < 0)
        printf("write on the same descriptor: %s\n", strerror(errno));
    if (open("grades.db", O_RDONLY) < 0)
        printf("a new open: %s\n", strerror(errno));

    close(fd);
    unlink("grades.db");
    return 0;
}
```

```text output-of="fdcap.c"
read on the open descriptor: 5 bytes "A B C"
write on the same descriptor: Bad file descriptor
a new open: Permission denied
```

Run it as an ordinary user: root holds `CAP_DAC_OVERRIDE`, so its new open would succeed despite mode 0. The descriptor keeps the right it was given at open, so the read still works after `chmod`; a new open sees the new permission bits and fails. The old right lasts until close, which is the revocation problem of capabilities in miniature.

> [!DEEPER] Going deeper: the capability half in xv6
>
> xv6 has no users and no permission bits, so its open call checks nothing against an access list, but it keeps the capability half of the design. [sys_open](xv6:kernel/sysfile.c#sys_open) stores the requested mode in the new file object as `readable` and `writable` and places a pointer to the object in the process's own table of open files. Every later [fileread](xv6:kernel/file.c#fileread) returns an error when the file was not opened for reading, and `filewrite` does the same for writing, so a descriptor opened for reading refuses a write just as the Linux program above shows. The [open-file table](xv6:concept/open-file-table) plays the role of the process's capability list.

## Revocation {#revocation}

Taking back rights that were handed out raises four questions:

- **Immediate or delayed:** does revocation take effect now or later, and if later, when?
- **Selective or general:** does it affect some domains or all of them?
- **Partial or total:** can a subset of the rights be taken, or only all of them?
- **Temporary or permanent:** can the right be given back later?

With access lists, deleting write from D3's entry for `grades.db` is selective and partial, deleting every entry is general and total, and either may be undone later or not. The next check reads the new list, so the effect is immediate.

Capabilities are harder: they are spread over many domains, may have been copied, and the object does not know where they are. Four schemes exist.

**Reacquisition.** Capabilities are deleted from every domain periodically; a process that still needs one asks again and is refused if the right has been revoked. Revocation is delayed, but never by more than the purge period.

![A time line from 0 to 80 seconds with purges marked at 0, 20, 40, 60 and 80. At 20 the capability is purged and at 25 it is requested again and granted. At 47 the owner revokes the right. At 52 the process still uses its capability successfully. At 60 a purge removes it, and at 63 a new request is refused. A bracket from 47 to 60 is labelled 13 seconds.](figures/reacquisition.svg)

*Figure 4. Reacquisition with a purge every 20 seconds. The revocation at second 47 takes effect at the purge at second 60, 13 seconds later.*

**Back pointers.** Each object keeps pointers to all of its capabilities. `grades.db` points to those of D1 and D3; to take write from D3, follow one pointer and change one capability (selective and partial), and to revoke from everybody, follow them all. The scheme is general but expensive, and MULTICS used it.

**Indirection.** A capability points to an entry in a global table of objects (unrelated to the table of triples), which points to the object, and both record the object's unique name. If the capabilities of D2 and D3 point to entry 7, which points to the printer, revocation deletes entry 7. A use by D2 then finds the entry empty and raises an exception. If entry 7 is later reused for `grades.db`, the names in capability and entry differ, the use raises an exception, and entries can be reused safely. One delete revokes from D2 and D3 together, so the scheme is not selective; CAL used it.

**Keys.** When a capability is created it receives the object's current **master key**, which the process can neither see nor change, and every use compares the two. If the master key of `grades.db` is 4E and the capabilities of D1 and D3 hold 4E, a `set-key` operation that changes the master key to 91 invalidates both at once, with no way to spare D1, so this is not selective either. A *list* of keys per object fixes that: removing one key from the list revokes only the capabilities that carry it. Usually only the owner may set keys, a policy that the protection system enforces but does not make.

> [!DEEPER] Going deeper: a global key table
>
> Silberschatz takes the key idea one step further. All keys live in one global table, a capability is valid only while its key is in the table, and the same key may serve several objects while one object may accept several keys. If key 4E serves both `grades.db` and `notes.txt`, deleting 4E from the table revokes every capability that carries it on either object at once, while capabilities with other keys survive. This is the most flexible of the key schemes.

| Scheme | When it takes effect | Selective? | Cost |
|---|---|---|---|
| access list | immediately | yes | a list edit |
| reacquisition | at the next purge | yes, at the next request | periodic purges |
| back pointers | immediately | yes | a pointer per capability |
| indirection | immediately | no | one delete |
| master key | immediately | no | one set-key |
| list of keys | immediately | yes | a key list per object |

**Problem.** In a capability-based system, which scheme fits each requirement? (a) Revoke from one user only, immediately. (b) Revoke from everyone at once, as cheaply as possible. (c) Keep it simple; an effect within 20 seconds is good enough.

> [!SOLUTION] Show solution
>
> 1. (a) Back pointers or a list of keys; both reach only that user's capability.
> 2. (b) A single master key, or one delete with indirection.
> 3. (c) Reacquisition with a purge every 20 seconds or more often.
> 4. The trap in (a) is to choose indirection or a master key. They are fast, but they revoke from everyone.

> [!PROSES] Practice in Proses
> - [Storing the matrix: lists, capabilities, keys](proses:topic/prot-matrix-impl) counts the entries each layout reads.
> - [Taking rights away](proses:topic/prot-revocation) compares the cost of revoking in each layout.
> - [Revoke one domain, at once](proses:exercise/prt-x-revoke-pick) asks which scheme does that.

<Quiz id="q6" />

Granting rights user by user does not scale, and an owner's discretion cannot stop the flow of information shown under [confinement](#confinement). The [next chapter](/beyond-the-access-matrix) answers with roles and mandatory labels, and adds Linux capabilities, system-call filters, code signing and checks inside the language.

## Sources {#sources}

- A. Silberschatz, P. B. Galvin and G. Gagne, *Operating System Concepts*, chapter "Protection": goals, principles, rings, domains, the access matrix and its operations, implementations and revocation.
- B. W. Lampson, "A Note on the Confinement Problem", Communications of the ACM 16(10), 1973.
