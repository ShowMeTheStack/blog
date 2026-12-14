---
title: "Protection Practice: Access-Matrix Questions and an Autograder Sandbox"
slug: "protection-practice"
date: "2026-12-13"
updated: "2026-12-13"
description: "Graded practice for the protection chapter: step-by-step access-matrix questions, access lists, capabilities and revocation, Linux protection mechanisms, and a layered design that confines untrusted programs in an autograder."
tags: [operating-systems, security, protection, access-matrix, seccomp, namespaces, cgroups, practice-problems]
series: "Operating Systems"
series_order: 56
teaches: [access-matrix-questions, sandbox-design]
mentions: [principle-of-least-privilege, protection-domains, access-matrix, acls-vs-capabilities, revocation, mandatory-access-control, unix-permission-bits, sandboxing, defense-in-depth, auditing, cgroups, oom-killer, namespaces-cgroups-shared-kernel]
prerequisites: [protection-and-the-access-matrix, beyond-the-access-matrix, authentication-and-security-defenses, security-and-protection-practice]
merged_from: []
---

Protection questions in exams and interviews test whether you apply a rule exactly: which row a process may use, which right a star lets it copy, whether a check happens at open or at every read, which privilege a setuid bit hands over. This chapter collects such questions in the order the protection chapter taught them, and ends with a worked design that confines untrusted student programs on a shared grading server. Rates and sizes are assumptions stated in each problem; each solution works the problem step by step and then names the trap.

**Prerequisites:** [Protection domains and the access matrix](/protection-and-the-access-matrix), [roles, labels, capabilities and system-call filters](/beyond-the-access-matrix) and [User authentication and security defenses](/authentication-and-security-defenses). The setuid questions also use [Unix permission bits](/directories-links-and-file-protection#permission-bits). The cryptography, password and attack questions are in [Security practice](/security-and-protection-practice).

## Access-matrix questions {#access-matrix}

These problems use the rules of [the protection chapter](/protection-and-the-access-matrix#changing-the-matrix). Rows are domains; columns are objects and also domains. A process in domain $D_i$ uses only row $D_i$.

- **switch** in cell $(D_i, D_j)$ lets a process move from $D_i$ to $D_j$, and only in that direction.
- **Copy.** A star marks a right that may be copied. With $R^*$ in its cell, $D_i$ may write $R$ or $R^*$ into any cell of the same column, keeping its own star. **Limited copy** writes only $R$. **Transfer** moves $R^*$ to the other cell and removes it from the giver.
- **owner** of a column may add or remove any right in that column, with or without a star.
- **control** over $D_j$ (in cell $(D_i, D_j)$) lets $D_i$ remove rights from row $D_j$, never add them.
- Removing $R$ also removes $R^*$, and copying never removes anything. Every step is checked against the matrix as it is at that moment.

**Problem 1.** The switch entries are D1 to D2, D2 to D3, D3 to D1 and D4 to D1, and print appears only in row D4 (column printer). A process starts in D1. Which domains can it reach, and can it ever print? Which single added switch entry would let it print? Where can a process starting in D4 go?

> [!SOLUTION] Show solution
>
> 1. From D1 the switches lead to D2, then D3, then back to D1, a cycle of three domains that never includes D4.
> 2. Print is only in row D4, and no row has a switch in column D4, so nobody can enter D4. The cell (D4, D1) leads only from D4 to D1. D1 never prints.
> 3. A switch into D4 must sit in column D4 of a row the process reaches: (D1, D4), (D2, D4) or (D3, D4). All three work, because the cycle passes through all three rows.
> 4. From D4 the process reaches D1, then D2 and D3: all four domains.
>
> The trap is reading the cell (D4, D1) backwards.

**Problem 2.** Column F2 starts with write\* for D1, read for D2 and nothing for D3. F2 has no owner and nobody has control over any domain. Each column A to E below is claimed to be the result of exactly one operation on the start column. For each, which operation (copy, limited copy or transfer) and by whom, or is it impossible?

| Domain | Start | A | B | C | D | E |
|:--|:--|:--|:--|:--|:--|:--|
| D1 | write\* | write\* | | write\* | | write\* |
| D2 | read | read, write | read, write\* | read | read | |
| D3 | | | | write\* | write | |

> [!SOLUTION] Show solution
>
> 1. A: D2 gained write without a star and D1 kept its star, so this is no transfer. A limited copy fits, and so does a plain copy, which may give $R$ without the star. Either way, D1 did it.
> 2. B: write\* left D1 and arrived at D2. Only a transfer does that.
> 3. C: D3 gained write\* and D1 kept its own. A limited copy cannot give a star, and a transfer would empty D1, so this is a plain copy by D1.
> 4. D: D1 lost its write\*, but D3 got only write. A transfer moves write\* unchanged, and a copy takes nothing from D1. Impossible.
> 5. E: D2's read vanished. Copies never remove, and nobody has owner or control. Impossible.
>
> The traps are calling D a transfer, and calling A only a limited copy.

**Problem 3.** In column F1 only D1 has read\*, and F1 has no owner. In three systems offering only plain copy, only limited copy, or only transfer: which domains can ever read F1, how many can read it at once, and can D4 get read without D1 giving it directly?

> [!SOLUTION] Show solution
>
> | System | Who can ever read | Most at once | D4 without D1 directly |
> |:--|:--|:--|:--|
> | copy | all four | 4 | yes, through D2's star |
> | limited copy | all four | 4 | no |
> | transfer | all four | 1 | yes, but D1 then has nothing |
>
> 1. Plain copy: D1 gives D2 read\* and keeps its own; D2 gives D4 read, and D1 gives D3 read.
> 2. Limited copy: D1 gives plain read to D2, D3 and D4 itself, so all four read at once. D2's read has no star, so D2 can give nothing.
> 3. Transfer: read\* moves from D1 to D2 and from D2 to D4, and is always in exactly one cell.
>
> Limited copy limits how far a right travels from D1; it does not limit who ends up with it. Only transfer limits how many hold it at once, and the giver pays. The traps are believing that D4 can never read under limited copy, and counting four readers under transfer.

**Problem 4.** D3 owns column exam and D1 owns column notes; D1 has read\* on exam, D2 read on exam, D3 write on notes. In order: (1) D3 gives D4 write\* on exam; (2) D4 copies write on exam to D2; (3) D3 removes read from D1's exam cell; (4) D3 adds write to D2's notes cell; (5) D4 removes write from D2's exam cell; (6) D3 removes write from D4's exam cell. Which steps are legal? Who can write and who can read exam at the end?

> [!SOLUTION] Show solution
>
> 1. Legal: D3 owns exam and may give rights with a star.
> 2. Legal: D4 now has write\*.
> 3. Legal: the owner removes read, and read\* goes with it; D1's cell is empty.
> 4. Illegal: notes is owned by D1.
> 5. Illegal: D4's star lets it give, not take, and D4 neither owns exam nor controls D2.
> 6. Legal: the owner removes D4's write\*. D2's write is in a different cell and stays.
>
> Steps 1, 2, 3 and 6 are legal. At the end only D2 can write exam, and only D2 can read it. D3 is the owner but cannot read: owner is a right of its own, and D3 would first have to add read to its own cell. The traps are thinking that step 6 also removes D2's write because it came from D4 (removing a right does not recall its copies), and that the owner can read.

**Problem 5.** D1 has switch and control on D2, D2 has switch and control on D3, and D3 has switch on D1. D3 holds read and write on F2. Nobody owns F2 or any domain. A process starts in D1 and has two tasks: (i) remove write from D3's F2 cell, and (ii) remove control from the cell (D2, D3). In which domain must it be for each task? Find an order that works. Does doing (ii) before (i) work?

> [!SOLUTION] Show solution
>
> 1. Task (i) changes row D3, which needs control over D3, found only in row D2. The process must be in D2.
> 2. Task (ii) changes row D2, which needs control over D2, found only in row D1. The process must be in D1.
> 3. Doing (ii) first is legal from D1, but afterwards no row has control over D3, and F2 has no owner, so write can never leave D3's row. Control cannot be added back, because control only removes.
> 4. An order that works, drawn in Figure 1: switch from D1 to D2; in D2, remove write from (D3, F2), keeping read; row D2 has no switch back to D1, so switch to D3; row D3 switches to D1; in D1, remove control from (D2, D3), keeping switch.
>
> That is five steps, three switches and two removals, and no shorter order exists. The trap is to think that since D1 controls D2 and D2 controls D3, D1 can clear row D3 directly. Control does not chain; the process uses only its current row, so it must really travel to D2.

![Three domains D1, D2 and D3 in a triangle. Arrows labelled switch and control run from D1 to D2 and from D2 to D3, and an arrow labelled switch runs from D3 to D1. D3 is joined to a box F2 holding read and write. Numbered badges show the order. Badges 1, 3 and 4 sit on the D1 to D2, D2 to D3 and D3 to D1 arrows: these are the switches. Badge 2 sits beside D2, with a dashed line to the cell (D3, F2): from D2 the process removes write there. Badge 5 sits beside D1, with a dashed line to the control entry from D2 to D3: from D1 the process removes that control. A key under the drawing lists the five steps.](figures/control-tour.svg)

*Figure 1. The five-step tour of Problem 5. Each removal happens from the row that holds the needed control.*

**Problem 6.** Columns are F1, F2, the printer and D3. D1 has read\* on F1, owns F2 and has control over D3. D3 has read and write\* on F1 (the star is on write only) and print on the printer. Six steps: (1) D1 copies read on F1 to D2; (2) D3 copies read on F1 to D4; (3) D3 transfers write\* on F1 to D4; (4) D1 adds read\* to D3's F2 cell; (5) D1 removes print from D3's printer cell; (6) D4 gives write on F1 to D2 by limited copy. Exactly one step is illegal. Which, and what is the final matrix?

> [!SOLUTION] Show solution
>
> 1. Legal: D1 has read\*.
> 2. Illegal: D3's star is on write, and read carries none.
> 3. Legal: D3 keeps read, and D4 receives write\*.
> 4. Legal: D1 has no star on F2 but owns it, and an owner needs no star.
> 5. Legal: D1 has nothing in the printer column, but control over D3 covers the whole row D3.
> 6. Legal: D4 received write\* in step 3.
>
> Only step 2 is illegal, the one that looked most innocent. The final matrix: D1 has read\* on F1, owner on F2 and control on D3; D2 has read and write on F1; D3 has read on F1, read\* on F2 and an empty printer cell; D4 has write\* on F1. The trap is reading the star as if it covered both rights.

**Problem 7.** At the start, D1 owns F1 and has read on it and read\* on F2; D2 has write\* on F2; D3 has read\* on F1 and owns F3. At the end, D3's F1 cell is empty, and in column F2 D1 has read\* and write\*, D2 nothing and D3 write; all else is unchanged. Step 1 was D1 removing read from D3's F1 cell, and step 3 was D1 copying write on F2 to D3. What was step 2, and is it unique?

> [!SOLUTION] Show solution
>
> 1. Step 1 is legal for the owner D1, and removing read also removes read\*, so D3's F1 cell is empty, as at the end. Only column F2 still differs.
> 2. Step 3 copies write on F2 from D1, so D1 must hold write\* by then, and only step 2 can provide it.
> 3. Only D2 had write\*, and at the end D2's cell is empty: D2 gave write\* away and lost it. That is a transfer from D2 to D1.
> 4. With it, step 3 gives D3 write and the end matrix matches. No other single operation does.
>
> The answer is unique. The trap is calling it a copy, which would leave D2 holding write\*.

**Problem 8.** D1 owns F1, D2 has control over D3, and D3 has write on F1 and read\* on F2. Two domains' processes run at once, so the system may order their steps either way. For each pair, run both orders from this matrix: do the results agree? Pair 1: X, D1 adds read to D3's F1 cell; Y, D2 removes read from it. Pair 2: P, D1 removes write from D3's F1 cell; Q, D2 removes the same write. Pair 3: T, D3 transfers read\* on F2 to D4; C, D3 copies read on F2 to D1.

> [!SOLUTION] Show solution
>
> 1. Pair 1. X then Y: read is added and removed, leaving write. Y then X: Y finds no read and changes nothing, then X adds read, leaving read and write. The results differ: between an owner and a controller neither ranks higher, and the later step wins.
> 2. Pair 2. Whichever runs first removes write, and the second finds nothing to remove. Both orders give the same matrix.
> 3. Pair 3. T then C: read\* has gone to D4, so C is illegal and D1 gets nothing. C then T: D1 gets read, then read\* moves to D4. The results differ in D1's row.
>
> Order matters when one step changes what the other needs, or when an add and a remove meet in one cell; removing the same right twice is the same in either order. The trap is deciding by cells alone: pair 2 touches one cell and still agrees, while pair 3 touches different cells and still differs.

**Problem 9.** D1 reads secret and writes F2 and F3; D2 reads F2 and writes F3; D3 only reads F3. No cell holds a star, owner or control, and D1 needs secret for its job. (a) Can D3 ever get a right on secret? (b) Can secret's contents reach D3? (c) If write is removed from D1's F3 cell, is secret safe from D3? (d) Which single entry, removed, cuts D3 off completely?

> [!SOLUTION] Show solution
>
> 1. (a) No. Without stars, owners or controls the matrix never changes, so D3 never gets a right on secret.
> 2. (b) Yes. Information flows from object to domain on a read and from domain to object on a write. D1 reads secret and writes F3, and D3 reads F3: every access is allowed and the secret arrives. A second path runs D1 to F2, F2 to D2 (a read), D2 to F3 (a write), and F3 to D3; D2 never touched secret but still forms a bridge.
> 3. (c) No. The path through D2 remains.
> 4. (d) Every path starts with D1 reading secret and ends with D3 reading F3. Removing either entry cuts all paths, but each also stops real work.
>
> The trap is to think that a right that can never be granted keeps the information safe. The matrix limits rights; information is outside its view. This is the **confinement problem**, which is unsolvable in general.

<Quiz id="q1" />

> [!PROSES] Practice in Proses
> - [The access matrix and its operations](proses:topic/prot-matrix-ops) steps through copy and transfer, an owner's changes, and control and switch; watch which step is refused and why.
> - [Four operations on a matrix](proses:exercise/prt-x-after-ops) asks for the matrix after four operations in a row, as in Problem 4.
> - [Protection domains and rings](proses:topic/prot-domains) shows a switch entry as the only way from one domain into another.

## Lists, revocation and Linux mechanisms {#mechanisms}

**Problem 10.** A system has 2400 domains and 15,000 objects; its access lists take 3,840,000 bytes at 8 bytes per entry. (a) How many matrix cells are filled, and what fraction? (b) How large are capability lists with 16-byte capabilities? (c) In lock and key, each lock or key takes 8 bytes; the domains form 75 teams of 32, each team's key is held by all members, and each object is open to exactly one team. How large is it? (d) Removing one team's access to one object changes how many entries in how many lists, under each scheme?

> [!SOLUTION] Show solution
>
> 1. (a) $3840000 / 8 = 480000$ entries, one per filled cell. The matrix has $2400 \times 15000 = 3.6 \times 10^7$ cells, so 1.33% are filled, 32 per object on average, which matches one team of 32 per object.
> 2. (b) The same 480,000 cells, cut by rows: $480000 \times 16 = 7680000$ bytes, twice as much, 200 per domain on average. There are fewer lists (2400 instead of 15,000) but not fewer entries, and each capability is larger because it holds an object pointer and the rights.
> 3. (c) One lock per object, $15000 \times 8 = 120000$ bytes, and one key per domain, $2400 \times 8 = 19200$ bytes: 139,200 bytes in all, 27.6 times smaller than the access lists.
> 4. (d) Access lists: open the object's one list and delete the team's 32 entries. Capability lists: the 32 capabilities sit in 32 different lists, which must first be found; the object does not know where its capabilities are, the classic weakness of capability lists. Lock and key: change one lock.
>
> The saving comes from the teams: one lock does the work of 32 cells. An access list with one entry per team would be just as small, and if rights varied domain by domain, every cell would need its own lock. The traps are counting 480,000 locks, and calling capability lists smaller because there are fewer lists.

**Problem 11.** D7 has read and write in the list of report.db. At time 3 a D7 process A opens it for writing, writes at 9, 14 and 21 and closes at 25. At 10 the owner removes write from D7; at 12 another D7 process B opens the file for writing. Scheme 1 checks the list only at open, and the descriptor is a capability until close. Scheme 2 purges capabilities at 6, 12, 18 and 24, and the next use after a purge checks the list again. Which writes succeed, and B's open? How long after the revocation is the last write? Which purge period bounds the delay by 4 seconds, and at what cost for 300 processes with 20 capabilities each?

> [!SOLUTION] Show solution
>
> 1. Scheme 1. At open the list held write, so the descriptor holds write, and writes look only at the descriptor. All three writes, at 9, 14 and 21, succeed. B's open checks the new list and is refused.
> 2. Scheme 2. The purge at 6 drops A's capability; at 9 A reacquires it while the list still holds write, which is correct, since 9 is before the revocation. The purge at 12 drops it again, and at 14 and 21 the list has no write: refused. B is refused too.
> 3. In scheme 1 the last write comes 11 seconds after the revocation, and without a close it never ends. In scheme 2 the effect comes at the purge at 12, 2 seconds after, and always within one period; the worst case is a revocation just after a purge.
> 4. A delay of at most one period means a period of 4 seconds. The cost is $300 \times 20 / 4 = 1500$ reacquisitions per second, each with a list check.
>
> The trap is to expect the write at 14 to fail in scheme 1 because the list changed. A's open descriptor is a capability, and the list is not consulted again.

**Problem 12.** The object ledger keeps keys K1, K2, K3. D1 got a capability carrying K1 and D2 one carrying K2; D3 copied D1's and D4 copied D2's; D5 got one carrying K3. A capability works only while its key is listed, and a copy carries the original's key. Who is cut off if K1 is removed? How can D3 be cut off while D1 keeps access? Who is cut off when only D3 is revoked under a master key, under indirection (where every capability for ledger points to the same table entry) and under back pointers?

> [!SOLUTION] Show solution
>
> 1. Removing K1 cuts off D1 and D3, since the copy carries K1 as well; the other three keep access.
> 2. One key cannot separate D1 from D3. Remove K1, add a new key K4, and give D1 a new capability carrying K4: only D3 is cut off. The cost is reissuing D1's capability, and any copies D1 had handed out fall with K1.
> 3. Master key: changing it voids all five capabilities. Indirection: all five go through one table entry, and deleting it cuts off all five at once, fast but not selective. Back pointers: follow D3's pointer and change only it; only D3 is cut off, provided every copy left a pointer at the object.
>
> The trap is to expect that removing K1 cuts off D1 alone. Keys revoke by key, whatever the domain.

**Problem 13.** On an ARMv8 phone, an app runs at EL0, a guest kernel at EL1, a hypervisor at EL2 and the secure monitor at EL3; a larger EL is more [privileged](/protection-and-the-access-matrix#rings). The steps: the app executes an add; the app executes SVC (system call); the kernel executes HVC (hypervisor call); the hypervisor executes ERET (exception return); the kernel executes ERET; the app executes SMC (secure monitor call). Give the EL after each step. How often did privilege rise, how often did the app ask, and what was the highest EL?

> [!SOLUTION] Show solution
>
> 1. add: no exception, still EL0.
> 2. SVC: an exception to the kernel, EL1. The first rise, requested by the app.
> 3. HVC: to the hypervisor, EL2. The second rise, requested by the kernel.
> 4. ERET returns to the level the exception came from, the guest kernel at EL1.
> 5. ERET again: EL0.
> 6. SMC is undefined at EL0. The CPU raises an undefined-instruction exception, taken to EL1; the kernel usually ends the app with SIGILL (illegal instruction).
>
> The levels are EL0, EL1, EL2, EL1, EL0, EL1. Privilege rose three times (steps 2, 3 and 6), the app asked once, and the highest level was EL2; EL3 never ran. The trap is EL3 for step 6: less privileged code cannot jump to the top, and a faulting instruction goes to the level just above. On ARM a larger number is more privileged, the opposite of x86 rings.

> [!DEEPER] Going deeper: three levels in a small kernel
> The teaching kernel xv6 runs on RISC-V, which has three levels that matter here: machine mode at the top, supervisor mode for the kernel and user mode for programs. At boot, [start()](xv6:kernel/start.c#start) sets the previous-mode field to supervisor and executes `mret`, which drops the CPU out of machine mode and into the kernel. A program asks for the kernel with the `ecall` instruction, which raises the system-call exception; [usertrap](xv6:kernel/trap.c#usertrap) runs the call when the cause is that one, and otherwise handles a device interrupt or a page fault. Any other cause, such as a user program executing a privileged instruction, reaches the last branch, which prints a message and marks the process killed. xv6 has no signals, so there is no SIGILL to deliver. That is step 6 of Problem 13 on a smaller machine: the instruction faults into the next level up, and the kernel ends the program.

<Quiz id="q2" />

**Problem 14.** User dev (uid 2003) is not in group ops, whose user ops has uid 2002. In a four-digit mode the first digit holds the special bits, 4 meaning setuid. Dev runs `mount` (root, 4755), `rotate` (ops, 4750), `report` (ops, 4755), `cleanup` (a shell script, root, 4755) and `fixperm` (root, 4755, on a file system mounted nosuid, which ignores setuid bits). Give each run's real and effective uid, or why it did not start. Which file gives dev real uid 2003 and effective uid 2002?

> [!SOLUTION] Show solution
>
> 1. `mount`, 4755: setuid, and the others digit 5 is read and execute, so dev may run it. Real 2003, effective 0, the root domain; while it runs, permission checks use root's identity.
> 2. `rotate`, 4750: dev is neither owner nor in ops, so the others bits apply, and they are 0. Permission denied; the program never starts, so no switch happens.
> 3. `report`, 4755: real 2003, effective 2002. Setuid gives the uid of the file's owner, here ops.
> 4. `cleanup`: Linux ignores setuid on scripts (as do most modern Unix systems). Both uids are 2003.
> 5. `fixperm`: nosuid ignores the bit. Both are 2003.
>
> The converse is `report`, the only setuid file owned by ops that dev can run. The real uid never changes. The traps are assuming that a setuid bit on a root-owned file always means effective uid 0 (scripts and nosuid say otherwise) and that setuid means root. The [file protection chapter](/directories-links-and-file-protection#special-bits) covers the bits.

**Problem 15.** In [role-based access control](/beyond-the-access-matrix#rbac) (RBAC), clerk has view and enter, approver view and approve, payer view and release, auditor view and log, and manager everything of approver and auditor plus limits. Neha is assigned clerk and approver, Kabir payer, Tara manager. Rule 1: clerk and approver are never active together in one login session. Rule 2: payer and approver are never assigned to one user. Neha activates clerk and enters invoice 31: can she ever approve it? Can Tara approve and log, and how many privileges does she hold? Can Kabir be made approver? Which login session can both enter and release?

> [!SOLUTION] Show solution
>
> 1. With clerk active, Neha lacks approve, and activating approver now breaks rule 1: denied. But she can start a new login session with only approver and approve her own invoice 31. Rule 1 separates roles in time and does nothing to separate people.
> 2. Tara's manager role holds approve, log, view and limits: 4 privileges, since view comes from two roles but is one privilege.
> 3. Kabir holds payer, so rule 2 refuses approver. It is a static rule, applied at assignment, before any login session exists.
> 4. Enter is only in clerk and release only in payer, and no user holds both. No login session can do both, as intended.
>
> The trap is to think rule 1 prevents self-approval. That needs a static rule like rule 2, or a check of who entered the invoice. Counting 5 privileges for Tara is the other trap.

**Problem 16.** Levels are U < C < S < TS, and a label is a level plus a set of categories (NUC, EU, CRYPTO). Label $A$ **dominates** $B$ when $A$'s level is at least $B$'s and $A$'s categories include all of $B$'s. A subject may read an object whose label it dominates and write one whose label dominates its own (the [Bell-LaPadula rules](/beyond-the-access-matrix#mac)). The subject is S {NUC, EU}; the objects are o1 C {NUC}, o2 S {NUC, CRYPTO}, o3 TS {NUC, EU, CRYPTO}, o4 S {NUC, EU} and o5 U {}. What may it read and write? o4 also has mode 0444: may it write o4? What is the smallest label that reads o2 and everything the subject reads now?

> [!SOLUTION] Show solution
>
> 1. o1: lower level and NUC is held, so read is allowed. Writing down is denied: S data would land where C subjects can read it.
> 2. o2: same level, but the subject lacks CRYPTO and o2 lacks EU. Neither label dominates the other; they are **incomparable**, and both read and write are denied.
> 3. o3: above the subject. Reading up is denied; writing up is allowed, blind, since the subject cannot read back what it wrote and no secret flows down.
> 4. o4: equal labels, so read and write are both allowed by the labels. o5: read allowed, write down denied.
> 5. The mandatory and discretionary checks must both say yes, and mode 0444 gives this subject no write, so writing o4 is denied.
> 6. To dominate both labels, take the higher level and the union of the categories: S with {NUC, EU, CRYPTO}. TS with {NUC, EU} is not enough, since it still lacks CRYPTO.
>
> Reads: o1, o4, o5. Writes: o3 and o4 by label, and o4 is then refused by its mode. The traps are granting both rights on o2 because the levels are equal, and believing that a higher level alone fixes everything.

**Problem 17.** A uid-0 process in a [container](/protection-virtual-everything#containers) (isolated processes sharing the host kernel) shows `CapEff: a80425fb` in its status file, its effective [capability set](/beyond-the-access-matrix#linux-capabilities). Bit numbers: chown 0, dac_override 1 (skips permission-bit checks on files), setgid 6, setuid 7, net_bind_service 10, net_raw 13, sys_module 16, sys_admin 21, sys_time 25. Which bits are set? Which of these work: binding port 80, ping, loading a module, setting the clock, reading another user's 0600 file, chown, mount? What is the mask without net_raw, and the mask of exactly setgid, setuid and net_bind_service?

> [!SOLUTION] Show solution
>
> 1. Read from the right; hex digit $k$ holds bits $4k$ to $4k+3$. b = 1011 gives bits 0, 1 and 3; f gives 4 to 7; 5 = 0101 gives 8 and 10; 2 gives 13; 4 gives 18; 0 gives nothing; 8 gives 27; a = 1010 gives 29 and 31. That is 14 bits.
> 2. Port 80 (bit 10), ping (13), reading another user's 0600 file (1) and chown (0) work. Loading a module (16), setting the clock (25) and mounting (21) do not.
> 3. Clearing bit 13 changes digit 3 from 2 to 0: a80405fb.
> 4. Bits 6, 7 and 10 give $40 + 80 + 400$ in hex, 4c0. A service that needs only these three loses nothing when the other 11 bits are dropped.
>
> The container's root lost modules, the clock and mounting, but it can still read any file it can see, whatever its mode. The trap is to judge by uid 0 or by "it is a container"; read every bit.

A loop over the bits prints the names and the mask without net_raw:

```c title="capmask.c"
#include <stdio.h>
#include <stdlib.h>

static const char *name[32] = {
    [0] = "chown", [1] = "dac_override", [3] = "fowner",
    [4] = "fsetid", [5] = "kill", [6] = "setgid",
    [7] = "setuid", [8] = "setpcap", [10] = "net_bind_service",
    [13] = "net_raw", [18] = "sys_chroot", [21] = "sys_admin",
    [25] = "sys_time", [27] = "mknod", [29] = "audit_write",
    [31] = "setfcap"};

int main(int argc, char **argv) {
    const char *hex = argc > 1 ? argv[1] : "a80425fb";
    unsigned long m = strtoul(hex, NULL, 16);
    int n = 0;
    for (int b = 0; b < 32; b++)
        if (m >> b & 1) {
            printf("bit %2d  %s\n", b, name[b] ? name[b] : "?");
            n++;
        }
    printf("%d bits set; without net_raw: %lx\n",
           n, m & ~(1UL << 13));
    return 0;
}
```

```text output-of="capmask.c"
bit  0  chown
bit  1  dac_override
bit  3  fowner
bit  4  fsetid
bit  5  kill
bit  6  setgid
bit  7  setuid
bit  8  setpcap
bit 10  net_bind_service
bit 13  net_raw
bit 18  sys_chroot
bit 27  mknod
bit 29  audit_write
bit 31  setfcap
14 bits set; without net_raw: a80405fb
```

These 14 capabilities are the default set that a common container runtime grants.

<Quiz id="q3" />

**Problem 18.** An autograder's [seccomp filter](/beyond-the-access-matrix#seccomp) has five lines. (1) A call that did not come through the x86-64 system-call entry is killed. (2) openat with a write, create or truncate flag (`O_WRONLY`, `O_RDWR`, `O_CREAT`, `O_TRUNC`) is killed, other openat calls allowed. (3) socket fails with EPERM. (4) read, write, fstat, close, brk and exit_group are allowed. (5) Everything else is killed. The program calls brk, a read-only openat, fstat, read, socket, write, an openat with `O_WRONLY | O_CREAT`, close and exit_group. What does each call get, which is the last call that works, and how does the program end? Without line 1, a call arrives through the 32-bit entry with number 5, which is open there. What does the filter believe, and what does the kernel run?

> [!SOLUTION] Show solution
>
> 1. brk, the read-only openat, fstat and read are allowed by lines 4 and 2.
> 2. socket meets line 3 and returns -1 with EPERM. The process is not killed; it prints "no network" with write, which is allowed. ERRNO denies the call and leaves the program alive to handle the error.
> 3. The second openat carries write and create flags and is killed. close and exit_group never run. The last working call was the write, and the autograder sees death by a signal instead of an exit code.
> 4. Without line 1, the filter compares 5 with its x86-64 numbers, where 5 is fstat, and line 4 allows it. The kernel, however, uses the table of the entry the call came through, where 5 is open, which can create files. Line 2 never sees this call, since its rule names openat.
>
> A call number has a meaning only together with its architecture, so the architecture check comes first. The traps are believing that socket killed the program, and calling the architecture check useless for a 64-bit program.

The same filter in C, where `IS(nr), RET(v)` returns `v` for call `nr` and otherwise skips the return:

```c id="seccomp-filter"
#define LD(f) BPF_STMT(BPF_LD | BPF_W | BPF_ABS, \
                       offsetof(struct seccomp_data, f))
#define JEQ(k, t, f) BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, (k), t, f)
#define IS(nr) JEQ(nr, 0, 1)  /* match: run the next line */
#define RET(v) BPF_STMT(BPF_RET | BPF_K, (v))
#define KILL SECCOMP_RET_KILL_PROCESS
#define ALLOW SECCOMP_RET_ALLOW
#define WMASK (O_WRONLY | O_RDWR | O_CREAT | O_TRUNC)

static struct sock_filter rules[] = {
    LD(arch),                         /* 1: wrong ABI: kill */
    JEQ(AUDIT_ARCH_X86_64, 1, 0), RET(KILL),
    LD(nr),                           /* 2: openat by flags */
    JEQ(__NR_openat, 0, 4), LD(args[2]),
    BPF_JUMP(BPF_JMP | BPF_JSET | BPF_K, WMASK, 0, 1),
    RET(KILL), RET(ALLOW),
    IS(__NR_socket), RET(SECCOMP_RET_ERRNO | EPERM), /* 3 */
    IS(__NR_read), RET(ALLOW),        /* 4: the allow list */
    IS(__NR_write), RET(ALLOW),
    IS(__NR_fstat), RET(ALLOW),
    IS(__NR_close), RET(ALLOW),
    IS(__NR_brk), RET(ALLOW),
    IS(__NR_exit_group), RET(ALLOW),
    RET(KILL),                        /* 5: everything else */
};
```

The full program forks a child that sets no_new_privs ([Decision 4](#decision-privilege)), installs the filter and tries a socket, a read-only open and an open for writing; the parent reports how the child ended:

```text output-of="seccomp"
socket: EPERM, still alive
open read-only: allowed
open for writing ...
child killed by signal 31 (Bad system call)
```

<details><summary>Full program</summary>

```c title="seccomp.c"
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/audit.h>
#include <linux/filter.h>
#include <linux/seccomp.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#define LD(f) BPF_STMT(BPF_LD | BPF_W | BPF_ABS, \
                       offsetof(struct seccomp_data, f))
#define JEQ(k, t, f) BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, (k), t, f)
#define IS(nr) JEQ(nr, 0, 1)  /* match: run the next line */
#define RET(v) BPF_STMT(BPF_RET | BPF_K, (v))
#define KILL SECCOMP_RET_KILL_PROCESS
#define ALLOW SECCOMP_RET_ALLOW
#define WMASK (O_WRONLY | O_RDWR | O_CREAT | O_TRUNC)

static struct sock_filter rules[] = {
    LD(arch),                         /* 1: wrong ABI: kill */
    JEQ(AUDIT_ARCH_X86_64, 1, 0), RET(KILL),
    LD(nr),                           /* 2: openat by flags */
    JEQ(__NR_openat, 0, 4), LD(args[2]),
    BPF_JUMP(BPF_JMP | BPF_JSET | BPF_K, WMASK, 0, 1),
    RET(KILL), RET(ALLOW),
    IS(__NR_socket), RET(SECCOMP_RET_ERRNO | EPERM), /* 3 */
    IS(__NR_read), RET(ALLOW),        /* 4: the allow list */
    IS(__NR_write), RET(ALLOW),
    IS(__NR_fstat), RET(ALLOW),
    IS(__NR_close), RET(ALLOW),
    IS(__NR_brk), RET(ALLOW),
    IS(__NR_exit_group), RET(ALLOW),
    RET(KILL),                        /* 5: everything else */
};

static void say(const char *s) {
    if (write(1, s, strlen(s)) < 0)
        _exit(2);
}

static void child(void) {
    struct sock_fprog prog = {
        .len = sizeof rules / sizeof rules[0], .filter = rules};
    if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) != 0 ||
        prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &prog) != 0)
        _exit(3);
    int s = socket(AF_INET, SOCK_STREAM, 0);
    say(s < 0 && errno == EPERM ? "socket: EPERM, still alive\n"
                                : "socket: unexpected\n");
    int fd = open("/etc/passwd", O_RDONLY);
    say(fd >= 0 ? "open read-only: allowed\n"
                : "open read-only: failed\n");
    say("open for writing ...\n");
    open("out.txt", O_WRONLY | O_CREAT, 0600);
    say("not reached\n");
    _exit(0);
}

int main(void) {
    fflush(stdout);
    pid_t pid = fork();
    if (pid == 0)
        child();
    int st;
    if (pid < 0 || waitpid(pid, &st, 0) != pid)
        return 1;
    if (WIFSIGNALED(st))
        printf("child killed by signal %d (%s)\n",
               WTERMSIG(st), strsignal(WTERMSIG(st)));
    else
        printf("child exited with %d\n", WEXITSTATUS(st));
    return 0;
}
```

</details>

Signal 31 is SIGSYS, and no file was created. The C library's `open` issues openat, which is why the filter names openat.

**Problem 19.** A web server runs as uid 0 with only net_bind_service among its effective capabilities. Its SELinux type web_t may read only web content and bind HTTP ports, and a seccomp filter allows openat, read, socket, bind and a few others. A request meets seccomp, then the discretionary check (mode bits, which capabilities may override), then the mandatory check. R1 reads `/etc/shadow` (root, 0640); R2 reads Neha's 0600 file; R3 binds port 443; R4 loads a kernel module with finit_module. Which are allowed, and which layer stops the others first?

> [!SOLUTION] Show solution
>
> 1. R1: openat is allowed. Uid 0 owns the file and the owner bits give read and write, so the discretionary check passes with no capability needed. SELinux then refuses: web_t may not read shadow_t. Dropping capabilities did not remove root's identity as owner.
> 2. R2: uid 0 is not Neha, the others bits give nothing, and dac_override and dac_read_search (which skips read checks) were dropped. EACCES (permission denied) at the discretionary check; the mandatory check is never reached. Here dropping capabilities shows: root is checked like an ordinary user.
> 3. R3: socket and bind are allowed, net_bind_service is kept, and the policy allows the bind. Allowed.
> 4. R4: finit_module is not in the filter's list, so the process is killed before any permission check. Even full root could not do this. The filter runs before every other check, so it is the cheapest and earliest wall.
>
> MAC stops R1, DAC stops R2, R3 is allowed and seccomp stops R4. Each layer asks its own question, and uid 0 decides nothing by itself. The traps are thinking that root without capabilities cannot read `/etc/shadow` (it owns the file), and that uid 0 passes R2.

> [!PROSES] Practice in Proses
> - [Storing the matrix: lists, capabilities, keys](proses:topic/prot-matrix-impl) sends one question to all four stores and counts the entries each reads, as in Problem 10.
> - [Taking rights away](proses:topic/prot-revocation) counts what revoking costs under access lists and under each form of capability, as in the two revocation problems.
> - [setuid: running with the owner's rights](proses:topic/prot-setuid) follows the real and effective user ids through a setuid program, as in Problem 14.

## Design: confining an autograder {#autograder}

The questions above test one mechanism at a time. A real design must combine them, and the way to combine them is to break a simple design on paper, attack by attack, and add one layer per decision. Every number below is an assumption of the exercise.

### The brief and the threat {#brief}

A course of 300 students submits programs in C and Python. A grader compiles each one, runs it on 10 tests, compares the output with the expected output and records a score. Each student submits about 8 times per assignment: 2400 submissions and 24,000 test runs. At the deadline, 60% of the class submits in the last 10 minutes: 180 submissions, 1800 test runs, in 600 seconds.

One shared server has 16 cores, 32 GiB of memory and 250 GB of free disk. Two cores and 4 GiB are kept for the operating system, the grader and compilation, so 14 tests run at once, one per core, sharing 28 GiB. Each test may use 2 seconds of CPU time, 4 seconds of wall-clock time, 256 MiB of memory, 64 processes, 64 MiB of scratch disk and 1 MiB of output, and no network at all.

The assets are the hidden tests and expected outputs and other students' code (confidentiality), the grader and the scores (integrity), the host and the other 13 runs (availability), and the university network (theft of service). The attacker is already inside: the program is written by a student and runs with whatever rights the grader gives it, and one curious student in 300 is enough.

### The direct design and seven attacks {#direct-design}

The direct design compiles each submission with gcc, runs the 10 tests, captures the output, compares it with the answer file and adds a point when they are equal. Everything lives under `/srv/grader`, owned by the user grader: the grading script, the answers, the tests and all 300 submissions. `/tmp` is shared, and the student's program runs as grader. Find seven attacks that this design does not stop.

> [!SOLUTION] Show solution
>
> 1. **Read the answers.** The program reads test 3's answer file and prints it. Even compilation leaks: a submission that includes the answer file makes gcc read it as C and quote the bad lines in error messages, which the student sees.
> 2. **Read or change others' work.** It copies another student's source, or writes into the grading script so that everyone scores 10 out of 10. Every permission check passes, because every file belongs to the user running the program.
> 3. **Loop forever.** Fourteen infinite loops hold all 14 slots, and the 180 deadline submissions wait forever.
> 4. **Fork bomb.** Each process makes another, so the count doubles each round: after 20 rounds there are $2^{20}$, over a million processes, the process table is full, and the grader cannot fork the next run.
> 5. **Fill the disk.** At 500 MB/s, 250 GB fill in 500 seconds. A 4-second time limit alone does not help: each test then writes 2 GB, each submission 20 GB, and 13 submissions fill the disk.
> 6. **Reach out.** It connects to a friend's server with the hidden inputs, or scans other machines from a university address. And `kill(-1, SIGKILL)` sends the uncatchable SIGKILL to every process the caller may signal, here every process of grader: 13 runs and the grader die.
> 7. **Gain privilege.** It runs a buggy setuid-root program of the host, or leaves a setuid copy of a shell owned by grader in `/tmp` for later.

The fix takes six decisions, in this order: (1) whom the program runs as, (2) how much it may use, (3) what it can see, (4) which privileges remain, (5) which kernel calls are allowed, and (6) time, output and logs. For each layer, ask what it stops and what it does not.

### Decision 1: who the program runs as {#decision-user}

In Unix, the user id is the protection domain. The candidates are one shared user, say `runner`, for all runs, or a separate user id for each of the 14 slots. Which should it be, and what does it stop?

> [!SOLUTION] Show solution
>
> 1. The direct answer: make the answers and submissions mode 0700, owned by grader (owner may read, write and execute; group and others nothing), and run every program as one user such as `runner` or `nobody`. Reading the answers and changing the grading script now fail.
> 2. It still fails three ways, because all runs share one domain. `kill(-1, SIGKILL)` still kills the other 13 runs. Run A reads run B's files in `/tmp`, since both have the same owner. And the process limit is counted per user, so one fork bomb uses up the limit of all 14 runs. `nobody` is worse, because on many systems daemons share it.
> 3. The fix: each slot gets its own unprivileged user id, 60001 to 60014, with no login, no home directory and no files on disk. Slot 7 is always 60007.
> 4. When 60007 sends a signal to 60014, the kernel refuses: the sender's uid must match the target's, or the sender needs CAP_KILL (capability bit 5), and it has neither. Answers and submissions are mode 0700, so 60007 falls under "others" and gets nothing; the student's source is copied into the slot's scratch space, owned by 60007.
>
> This stops reading the answers and others' code, changing the grader, and killing other runs. It does not stop reading world-readable files (`/etc`, and on many systems home directories with mode 755), and CPU, memory, disk, network and setuid programs are all still open. The traps are a shared user or `nobody`, and treating a user id as complete confinement.

### Decision 2: limits that hold for the whole run {#decision-limits}

Two tools exist. `setrlimit` sets a resource limit on one process, and its children inherit a copy. A **cgroup** (control group) limits a group of processes counted together. Which tool, which numbers, and does the deadline burst fit?

> [!SOLUTION] Show solution
>
> 1. The first direct answer is generous limits, 10 seconds and 2 GiB, so that no honest program fails. Since every slot may reach its limit at the same moment, the worst case for memory is
>
>    $$
>    \begin{aligned}
>    &14 \times (2048 + 64) \text{ MiB}\\
>    &= 29568 \text{ MiB} \approx 28.9 \text{ GiB},
>    \end{aligned}
>    $$
>
>    more than the 28 GiB available, so the host runs out of memory during the burst.
> 2. Time is worse. A slot-second is one slot busy for one second, and the burst may need $180 \times 10 \times 10 = 18000$ slot-seconds, 1285.7 seconds on 14 slots, or 21.4 minutes for a 10-minute burst. Results arrive after the deadline, and waiting students submit again.
> 3. The second direct answer is `setrlimit` alone: RLIMIT_CPU of 2 seconds, RLIMIT_AS (address space) of 256 MiB, RLIMIT_NPROC of 64, and RLIMIT_FSIZE (largest file) of 16 MiB. But each limit is checked per process, and only NPROC counts across the user. After a fork every child has its own 256 MiB, so 64 processes may use $64 \times 256 = 16384$ MiB, 16 GiB per run and 224 GiB for 14 runs. CPU is the same: 64 processes times 2 seconds is 128 seconds per test. A program that sleeps or waits for input that never comes uses no CPU at all, and RLIMIT_CPU never fires.
> 4. The fix is one cgroup per run. In cgroup v2 a cgroup is a directory under `/sys/fs/cgroup`, made with `mkdir`; writing a pid into its `cgroup.procs` file moves that process in, and children start in their parent's cgroup. Each limit is a file, and the kernel counts all processes of the directory together: three processes of 100 MiB count as 300 MiB against `memory.max`. For slot 7 the files are `memory.max` 320 MiB (256 for the program, 64 for the scratch space, which is a tmpfs whose pages are charged to the same cgroup), `memory.swap.max` 0, `pids.max` 64 for the whole run, and `cpu.max` of 100000 out of every 100000 microseconds, one core. Writing 1 to `cgroup.kill` kills every process in the group at once. `cpu.max` caps the rate of CPU use and leaves the total unbounded, so the grader reads `usage_usec` in the cgroup's `cpu.stat` and writes 1 to `cgroup.kill` when it reaches 2,000,000 microseconds, the 2 seconds of CPU for the whole run. `setrlimit` stays as a second line, with RLIMIT_FSIZE 16 MiB, no core files, and RLIMIT_CPU of 2 seconds as a per-process backstop.
> 5. The numbers: memory $14 \times 320 = 4480$ MiB, about 4.4 GiB of the 28; at most $14 \times 64 = 896$ processes across all runs; and with the wall-clock deadline of Decision 6, each test holds its slot for at most 4 seconds, however many processes it has. The burst's worst case is $180 \times 10 \times 4 = 7200$ slot-seconds against $14 \times 600 = 8400$ available in 10 minutes, 85.7% busy. Even if all 180 submissions arrived in the last second, the queue would drain in $7200/14 \approx 514.3$ seconds, 8.6 minutes.
>
> The bottleneck is the number of cores; memory has room to spare. The traps are `setrlimit` alone, where 64 processes multiply every limit by 64, and generous limits, which need 28.9 GiB and 21.4 minutes in the worst case. The sleeping program defeats both tools; Decision 6 handles it.

The memory limit behaves like the one in [the chapter on virtual memory in real systems](/virtual-memory-in-real-systems#oom-killer): when a cgroup reaches `memory.max`, the out-of-memory killer picks its victim inside that cgroup only.

<Quiz id="q4" />

### Decision 3: what the program can see {#decision-view}

Slot 7 now runs as 60007 in its own cgroup, yet it still sees `/proc` with every process and its command line, every world-readable file, and the network, and compilation still runs as grader next to the answers. Which kernel mechanism hides all this, and what goes inside?

> [!SOLUTION] Show solution
>
> 1. The direct answer is `chroot`, which changes the directory where path names start, so `/srv/grader/answers` is looked up inside the jail and is not there. But `kill` takes a process id, which no path rule covers, so other runs can still be signalled. `connect` takes an address, so the network is unchanged. System V shared memory and abstract Unix sockets (local connections whose names are not in the file system) have no path either. A process with root privilege can also leave a chroot. It was built to change paths and was never meant as a wall.
> 2. The fix is **namespaces**. A namespace gives a group of processes its own copy of one of the kernel's name lists. In a new pid namespace, slot 7's processes are 4711 and 4712 to the host and 1 and 2 inside; a process outside has no number inside at all, so no call can name it, and `kill(-1, ...)` from inside reaches only the run's own processes.
> 3. A mount namespace gives the run its own mount table, so it sees only what is mounted for it. A net namespace contains only `lo`, the loopback device, with no route out, so `connect` fails with "network unreachable". The ipc and uts namespaces give private shared memory, message queues and host name. Linux has 8 kinds: mount, pid, net, ipc, uts, user, cgroup and time; every process is in exactly one of each kind, and all of them share one kernel.
> 4. The view for each test: an empty read-only root; `/usr` and `/lib` with the compilers and Python as read-only nosuid bind mounts of the host's directories (setuid bits ignored, as in Problem 14); `/work`, a 64 MiB tmpfs, nosuid and nodev (device files do not work there), owned by 60007 and holding only the source and the program; the test's input, read-only; `/dev` with only null, zero and urandom; and a `/proc` for the run's own pid namespace.
> 5. The grader's directory, the answers, other submissions, home directories and the host's `/tmp` are simply absent. The expected output never enters: the grader compares outside. Compilation runs in the same kind of view, so an include of the answer file finds nothing.
>
> This stops seeing or killing other runs, connecting out and reading anything not mounted. It does not stop kernel bugs: every call from every namespace runs in the one shared kernel. The traps are calling `chroot` a jail (kill, connect and shared memory never use paths) and trusting a read-only `/usr`, which still brings its setuid-root programs unless mounted nosuid.

### Decision 4: privilege that arrives at exec {#decision-privilege}

Creating namespaces needs privilege, so the launcher starts as root (or as root inside a [user namespace](/protection-virtual-everything#vm-protection), where uid 0 maps to an ordinary uid outside and its capabilities work only on its own namespaces) and then switches to 60007. Most systems have setuid-root programs such as passwd and su in `/usr/bin`, and some programs carry file capabilities. What privilege can the student's program still get, and what must the launcher do before `execve`?

> [!SOLUTION] Show solution
>
> 1. The direct answer: the effective uid is 60007, not root, so there is no privilege. Three holes remain. Executing a setuid-root program gives effective uid 0, and a bug in it makes the run root on the host. Executing a program with file capabilities adds those capabilities. And in a user namespace, a launcher that forgets to switch leaves the program as uid 0 there with a full capability set, able to mount, reconfigure the network and reach privileged kernel code.
> 2. Capabilities live in five 64-bit sets per process, bit $k$ for capability $k$. Permitted, effective and inheritable were in [the chapter on Linux capabilities](/beyond-the-access-matrix#linux-capabilities). The **bounding set** limits what any later exec may put into permitted, and it can only shrink. The **ambient set** holds capabilities kept across the exec of an ordinary program, one with no setuid bit and no file capabilities.
> 3. On exec the new permitted set is
>
>    $$
>    \begin{aligned}
>    P' ={}& (F_p \mathbin{\&} \text{bnd})\\
>    &\mid (F_i \mathbin{\&} P_i) \mid \text{amb},
>    \end{aligned}
>    $$
>
>    where $F_p$ and $F_i$ are the file's permitted and inheritable sets. For ping with file capability net_raw (bit 13) and bit 13 clear in the bounding set, $1 \mathbin{\&} 0 = 0$, and with the other terms 0, ping gets nothing.
> 4. Every process also has a **no_new_privs** flag. `prctl` sets it, nothing clears it, and children inherit it. Once set, every exec ignores setuid bits and file capabilities.
> 5. The launch order, where the order is the design: `unshare` creates the mount, pid, net, ipc and uts namespaces; fork, because a new pid namespace applies to children, so the child becomes pid 1; mount the view while privilege remains; clear the bounding set, which needs CAP_SETPCAP and so must happen before the uid changes; `setgroups` to drop root's extra groups, then the gid, then the uid last, since after `setuid` the process cannot change its groups (the uid change to a nonzero id also clears the permitted, effective and ambient sets); clear the inheritable set; set no_new_privs; install the seccomp filter last, so that it never blocks the launcher's own mount and setuid calls (with no_new_privs set, an unprivileged process may install it); and only then `execve` the student's program, with `execve` itself on the allow list.
>
> The traps are equating "not root" with "no privilege" (privilege also arrives at exec, through setuid bits and file capabilities, and no_new_privs closes that door) and dropping only the effective set, which the permitted set can restore.

### Decision 5: which kernel calls are allowed {#decision-calls}

Allow list A has 18 calls, found by tracing the reference solutions, and kills everything else. Deny list D, written years ago, kills ptrace (used by debuggers), mount, kexec_load and init_module (which load a new kernel or a kernel module), bpf, keyctl, socket and connect, and allows everything else. Four runs: R1 calls socket and connect; R2 uses io_uring, the asynchronous I/O interface of [the kernel I/O chapter](/the-kernel-io-subsystem#io-uring); R3 is an honest Python program using `os.fork` and `os.pipe`, which issue clone, pipe2 and wait4; R4 calls keyctl, which manages the kernel's key store. Which list kills which run, and which decisions are wrong?

> [!SOLUTION] Show solution
>
> | Run | Kind | Allow list A | Deny list D |
> |:--|:--|:--|:--|
> | R1 socket, connect | hostile | kill | kill |
> | R2 io_uring | hostile | kill | allowed |
> | R3 clone, pipe2, wait4 | honest | kill | allowed |
> | R4 keyctl | hostile | kill | kill |
>
> 1. D let R2 through. io_uring was added to Linux in 2019, after D was written, and a deny list allows every call added later.
> 2. A killed the honest R3, a false positive in the sense of [the intrusion-detection problems](/security-and-protection-practice#auth). An allow list that errs stays closed; a deny list that errs stays open.
> 3. The fix: keep the allow list and add clone, pipe2 and wait4, $18 + 3 = 21$ calls. Forking is safe now, because `pids.max` caps a run at 64 processes.
> 4. On a call outside the list, kill and log which call it was, and review kills as you would review false alarms.
>
> The list stops calls that are never needed, so a bug in them cannot be reached. It does not stop a bug inside read or mmap. Seccomp sees only the call number and the registers, never the path behind a pointer; files are the mount namespace's job. The traps are a deny list, which fails open for every new call such as io_uring, and an allow list without review, whose wrong kills look like student bugs.

<Quiz id="q5" />

### Decision 6: time, output and logs {#decision-grader}

Each test gets 4 seconds of wall-clock time and 1 MiB of output, and the student sees the start of the output as feedback. Run R5 prints in a loop at, say, 1 GB/s; run R6 calls `sleep(1000)` and uses no CPU. How should the grader read output, when should it kill, and what should it keep and log?

> [!SOLUTION] Show solution
>
> 1. The direct answer is the naive grader's capture-everything: the whole output goes into the grader's memory, and only CPU time is limited.
> 2. R5 writes $1 \times 4 = 4$ GB per test into the grader, 56 GB for 14 slots. A GiB is $2^{30}$ bytes and a GB $10^9$, so the machine's 32 GiB are about 34.4 GB. The out-of-memory killer picks the largest process, now the grader: the student was limited, the grader was not.
> 3. R6 uses no CPU, so a CPU limit never fires; only a wall clock catches it, and without one the slot is held for 1000 seconds.
> 4. The fix: set a deadline 4 seconds after the start, and write 1 to `cgroup.kill` when it passes (verdict: time limit). Read the pipe in 64 KiB chunks, and kill the group as soon as 1 MiB has passed (verdict: output limit). Give every read a timeout that ends at the deadline, so that a silent R6 cannot block the grader. Compute the score outside the confined run.
> 5. The grader now buffers at most $14 \times 1$ MiB = 14 MiB. Keeping the first 64 KiB of each run for feedback costs 1500 MiB per assignment of 24,000 runs, about 1.46 GiB.
> 6. Every test also gets one log record: the Unix time, submission, test, uid 60007, a verdict such as killed, the reason (seccomp, call socket), and CPU, memory and output used. At about 200 bytes, 24,000 records are 4.8 MB per assignment. The grader writes them outside the confined run and ships them to another machine, where the program cannot touch them: the [audit trail](/authentication-and-security-defenses#auditing) of the authentication and protection chapters. The log tells a confinement bug from an attack, and shows which honest calls the allow list still misses.
>
> The traps are limiting the student and forgetting the grader (56 GB arrived in the grader and the OOM killer chose it), and treating a CPU limit as a time limit; only a wall clock catches a sleeper.

### The six layers against twelve attacks {#layers}

The finished design has six layers: one user id per slot; one cgroup per run with 320 MiB, 64 pids and one core, killed after 2 seconds of CPU; a view of five namespaces; no capabilities and no_new_privs; a seccomp allow list of 21 calls; and the grader's deadline, output cap and logs. In the burst, 14 slots use 4.4 GiB and drain in 8.6 minutes at worst. Figure 2 sets every attack against every layer.

![A grid of twelve attacks against six layers. Reading the answers, reading others' code and killing other runs are stopped by the user id and the view; a fork bomb by the user id and the limits; an infinite loop and an output flood by the limits and the grader; filling the disk by the limits and the view; connecting out by the view and the call filter; a setuid program by the view and the privilege layer. Sleeping is stopped only by the grader, and a bug in a rarely used call only by the call filter. A bug inside an allowed call is stopped by no layer.](figures/layers.svg)

*Figure 2. Which layers stop which attack. Nine attacks meet two layers, two meet one, and one meets none.*

Nine attacks meet two layers, so a hole in one leaves the other standing; that is defence in depth. Sleeping and a bug in a rare call meet one layer each, but both layers are simple and logged. A bug inside read or mmap meets none, because the runs and the host share one kernel. Removing that hole means giving each run its own kernel under a hypervisor far smaller than Linux, a virtual machine, which is the subject of [Virtual Machines: Why, How, and Their Role in Protection](/protection-virtual-everything#vm-protection).

> [!PROSES] Practice in Proses
> - [What two processes share](proses:topic/prot-isolation) counts what two runs under one user id, or under two, still have in common; every shared thing is a path between them.
> - [Control groups: shares, quotas, memory limits](proses:topic/virt-cgroups) has a setup where one group runs out of memory and only its own largest process is killed.
> - [Namespaces: one kernel, many views](proses:topic/virt-namespaces) sends a signal from inside a container's process-id space; watch which targets can be named at all.
> - [A sandbox policy](proses:topic/prot-sandbox) puts each request of a program to a list of allowed calls and folders, and shows which are refused.
