---
title: "Bus Arbitration and Interrupts in Depth"
slug: "arbitration-and-interrupts"
date: "2026-12-13"
updated: "2026-12-13"
description: "When several devices want the bus or the processor at the same moment, hardware has to pick one. This chapter covers central and distributed bus arbitration, then the interrupt machinery that many devices need: three levels of enabling, the control registers, priority by software and by vectors, and nested interrupts with priority levels."
tags: ["computer-architecture", "bus-arbitration", "daisy-chain", "interrupts", "interrupt-priority", "nested-interrupts", "risc-v"]
series: "coa"
series_order: 42
teaches: ["centralized-vs-distributed-arbitration", "daisy-chain", "fixed-vs-round-robin-priority", "interrupt-enable-levels", "priority-levels-in-ps", "nested-interrupts-and-stack", "polling-vs-vectored-identification", "processor-control-registers"]
mentions: ["bus-master-slave", "dma", "starvation", "wired-or", "interrupt-service-routine", "interrupt-latency", "vectored-interrupts", "priority-encoder", "plic", "csr-instructions", "mstatus-mie-mepc-mret", "shadow-registers", "can-bus-arbitration", "stack-push-pop"]
prerequisites: ["memory-and-io-around-the-processor", "bus-structure-and-operation", "addressing-modes"]
merged_from: []
---

A bus carries one transfer at a time, and a processor runs one interrupt service routine at a time. When several devices want either at once, the hardware must choose one and make the others wait without losing them. The first half makes that choice for the bus, called **bus arbitration**; the second half makes it for interrupts: enabling many devices, finding out which one asked, choosing which to serve first, and letting an urgent device interrupt a running routine.

**Prerequisites:** [Memory and I/O around the processor](/memory-and-io-around-the-processor#interrupts) for PS, IE, IPS, ILOC, Return-from-interrupt and the keyboard and display registers at 0x4000 to 0x4018; [bus structure and operation](/bus-structure-and-operation) for masters, slaves and bus cycles; [addressing modes](/addressing-modes#stack) for the stack. The operating-system view of the same hardware is in [I/O hardware, interrupts and DMA](/io-hardware-interrupts-and-dma).

**Conventions.** Arbitration examples count time in abstract units. Interrupt examples use the model processor of Hamacher's textbook, described under [control registers](#control-registers). The listings are RISC-V.

## Several masters, one bus {#bus-masters}

A **[bus master](/bus-structure-and-operation#master-slave)** is a unit that can start a transfer: the processor, or a DMA controller moving a block between a device and memory. Two masters cannot drive the address lines at once, so a circuit called the **arbiter** grants the bus to one master at a time.

In a central scheme, each master $i$ has its own **bus request** line $BR_i$ to the arbiter and its own **bus grant** line $BG_i$ back. One transfer goes like this:

1. Master 1 needs the bus and raises $BR_1$.
2. No other request is pending, so the arbiter raises $BG_1$.
3. Master 1 transfers its data and keeps $BR_1$ raised the whole time.
4. When it has finished, master 1 drops $BR_1$, and the arbiter then drops $BG_1$. The bus is free.

Because one arbiter decides, this is **centralized arbitration**. It is simple, but if the arbiter fails, no master gets the bus.

## Fixed priority and round robin {#fixed-vs-round-robin}

Under **fixed priority**, each master has a rank, and the arbiter picks the highest-ranked pending request.

**Worked example.** M1 outranks M2, which outranks M3. M3 asks at time 1 for 4 units of bus time, M2 asks at time 2 for 3 units, and M1 asks at time 3 for 2 units.

- At time 1 only $BR_3$ is up, so M3 gets $BG_3$ and holds the bus until time 5.
- $BR_2$ and $BR_1$ arrive while the bus is busy, and both wait.
- At time 5, M1 outranks M2, so M1 gets $BG_1$ and uses the bus from 5 to 7.
- At time 7, M2 gets $BG_2$ and holds the bus until 10.

The grant order is 3, 1, 2: M1 asked after M2 and was served first. The waits are 0 for M3, 2 for M1 and 5 for M2.

![Six signals against time from 0 to 11. BR3 rises at 1 and BG3 is given at once; master 3 uses the bus from 1 to 5. BR2 rises at 2 and BR1 at 3; both wait while the bus is busy. At 5 the arbiter gives BG1 because master 1 has the higher priority, and master 1 uses the bus from 5 to 7, after waiting 2. At 7 master 2 gets BG2 and uses the bus until 10, after waiting 5.](figures/arbiter-timeline.svg)

*Figure 1. Request (blue) and grant (green) lines in the fixed-priority example. A request stays up until its transfer ends; the labels mark the waits.*

**Starvation.** Now let all three masters ask at time 0, let every transfer take 1 unit, and let each master ask again 1 unit after releasing the bus. Under fixed priority the grants go M1, M2, M1, M2, and so on: at every free slot M1 or M2 is waiting, so M3 never gets the bus. It **starves**.

**Round robin** fixes this: after serving a master, the arbiter gives the next turn to the first waiting master after it in circular order. The grants become M1, M2, M3, M1, M2, M3, and M3 is served at time 2. With $n$ masters, a waiting master sees at most $n - 1$ other transfers first, here 2. Round robin suits equally urgent requests; an urgent master, such as a DMA controller feeding a device that cannot wait, needs fixed priority or a mix of both.

The choice of the next master is one function, where `up[m]` is 1 when master $m$'s request line is raised:

```c id="arbiter-pick"
static int pick(const int up[N + 1], int last, int rr) {
    for (int k = 1; k <= N; k++) {
        int m = rr ? (last + k - 1) % N + 1 : k;
        if (up[m])
            return m;
    }
    return 0;
}
```

With `rr` = 0 the loop tries masters 1, 2, 3 in rank order; with `rr` = 1 it starts just after `last`, the master served last, and wraps round. The program prints the grants and both sequences above.

<details><summary>Full program</summary>

```c title="arbiter.c"
/* arbiter.c: a central bus arbiter with fixed priority or round robin */
#include <stdio.h>

#define N 3   /* masters 1..3; under fixed priority, master 1 is the highest */

/* The master that gets the bus among those whose request line is up.
   Fixed priority: the lowest number. Round robin: the first one after the
   master served last, wrapping round from N to 1. 0 means nobody asks. */
static int pick(const int up[N + 1], int last, int rr) {
    for (int k = 1; k <= N; k++) {
        int m = rr ? (last + k - 1) % N + 1 : k;
        if (up[m])
            return m;
    }
    return 0;
}

int main(void) {
    /* Example 1, fixed priority: M3 asks at time 1 for 4 units,
       M2 at 2 for 3 units, M1 at 3 for 2 units. */
    int ask[N + 1] = {0, 3, 2, 1}, hold[N + 1] = {0, 2, 3, 4};
    int done[N + 1] = {0}, free_at = 0;
    for (int t = 0; t < 20; t++) {
        int up[N + 1] = {0};
        for (int m = 1; m <= N; m++)
            up[m] = !done[m] && ask[m] <= t;
        int m = pick(up, 0, 0);
        if (t < free_at || m == 0)
            continue;
        printf("t=%d  BG%d: M%d asked at %d, waited %d, releases at %d\n",
               t, m, m, ask[m], t - ask[m], t + hold[m]);
        done[m] = 1;
        free_at = t + hold[m];
    }

    /* Example 2: all three ask at 0, a transfer takes 1 unit, and a
       master asks again 1 unit after it releases the bus. */
    for (int rr = 0; rr <= 1; rr++) {
        int next_ask[N + 1] = {0}, last = 0;
        printf("%s:", rr ? "round robin   " : "fixed priority");
        for (int t = 0; t < 6; t++) {
            int up[N + 1] = {0};
            for (int m = 1; m <= N; m++)
                up[m] = next_ask[m] <= t;
            int m = pick(up, last, rr);
            if (m == 0)
                continue;
            printf(" M%d", m);
            next_ask[m] = t + 2;
            last = m;
        }
        printf("\n");
    }
    return 0;
}
```

```text output-of="arbiter"
t=1  BG3: M3 asked at 1, waited 0, releases at 5
t=5  BG1: M1 asked at 3, waited 2, releases at 7
t=7  BG2: M2 asked at 2, waited 5, releases at 10
fixed priority: M1 M2 M1 M2 M1 M2
round robin   : M1 M2 M3 M1 M2 M3
```

</details>

<Quiz id="q1" />

## Daisy-chaining the grant {#daisy-chain}

A pair of lines per master costs wires. The **daisy chain** uses one request line shared by all devices, active when any device asks. The grant line leaves the arbiter and runs from device to device: a device that has not asked passes the grant on, and a device that has asked keeps it and takes the bus.

![An arbiter and four devices D1 to D4. All devices share one bus request line BR. The grant line BG leaves the arbiter, enters D1, which did not ask and passes it on, and enters D2, which asked and keeps it. The links from D2 to D3 and from D3 to D4 carry no grant, so D4, which also asked, waits until D2 has finished.](figures/daisy-chain.svg)

*Figure 2. A daisy chain with D2 and D4 asking. The grant stops at D2, the first device on the chain that asked.*

In Figure 2, D2 and D4 ask together. D1 passes the grant on and D2 keeps it. D4 keeps the shared request line up while D2 transfers, so that line cannot tell the arbiter when D2 is done. A third shared line, **Bus Busy** (BBSY), does: the device that takes the grant raises BBSY and drops it when finished, and the arbiter issues the next grant, which D4 keeps, only when BBSY is 0. Saving wires has three costs:

- **Priority is fixed by the wiring:** position on the chain is the priority.
- **Each device delays the grant** for every device behind it.
- **The last devices can starve** while busy devices near the arbiter keep taking the grant, and a failed or powered-off device that stops passing it cuts off every device behind it.

**Problem 1.** The grant passes through Printer, Disk, Network, Keyboard and Camera in that order. The arbiter raises it 2 ns after the request, and each device that passes it on adds 3 ns. (a) Disk, Network and Camera ask together. Who gets the bus, and when? (b) In what order are the three served? (c) When does Camera's grant arrive if it asks alone? (d) Network is powered off and passes nothing; Keyboard and Camera ask. What happens?

> [!SOLUTION] Show solution
>
> 1. (a) The grant reaches Printer at 2 ns. Printer has not asked, so it passes the grant on, and Disk receives it at
>
>    $$
>    2 + 3 = 5 \text{ ns}.
>    $$
>
>    Disk has asked, so it keeps the grant and gets the bus.
> 2. (b) Only the position on the chain counts, so the order is Disk, Network, Camera. Names and speeds play no part.
> 3. (c) Four devices stand before Camera and each adds 3 ns:
>
>    $$
>    2 + 4 \times 3 = 14 \text{ ns}.
>    $$
>
>    Writing $2 + 5 \times 3 = 17$ is a common slip: Camera receives the grant and passes nothing on, so it adds no delay of its own.
> 4. (d) The grant stops at Network. Keyboard and Camera never get the bus. The shared request line stays active, so nothing in the hardware even notices; only a timeout in the requesting devices could reveal the fault.

## Distributed arbitration {#distributed}

**Distributed arbitration** removes the arbiter: the devices decide among themselves over shared lines, so no single circuit can stop the bus. In a classic scheme each device has a unique 4-bit ID, and four arbitration lines ARB3 to ARB0 are **[wired-OR](/bus-structure-and-operation#electrical)**: a line reads 1 when any device drives 1 onto it. Four lines carry 16 IDs.

Every device drives its whole ID, then compares the lines with its ID from ARB3 down. At the first position where its own bit is 0 but the line is 1, a larger ID is present, so the device stops driving that bit and every lower bit. The devices compare again until nothing changes; the lines then show the largest ID, the winner.

**Worked example.** Devices 6, 9 and 11 contend. Each column shows what one device drives in a round; the last column is the OR of the three.

| Round | ID 6 | ID 9 | ID 11 | Lines |
|:--|:--|:--|:--|:--|
| 0 | 0110 | 1001 | 1011 | 1111 |
| 1 | 0000 | 1000 | 1000 | 1000 |
| 2 | 0000 | 1001 | 1011 | 1011 |
| 3 | 0000 | 1000 | 1011 | 1011 |

- Round 1: ID 6 has 0 on ARB3, where the line is 1, so it drops everything. IDs 9 and 11 have 0 on ARB2, where 6 drove a 1, so both drop ARB2 and below.
- Round 2: on 1000, neither 9 nor 11 finds a line at 1 where its own bit is 0, so both drive their full IDs: $1001 \lor 1011 = 1011$.
- Round 3: ID 9 has 0 on ARB1, where the line is 1, so it drops ARB1 and ARB0. Nothing changes after this, and the lines settle on 1011, which is 11.

The lines read 1111 and then 1000 on the way, neither a contender's ID, so the result cannot be read off early. To be fair to low IDs, a system can change the IDs over time.

The rule fits in one function, which returns what a device drives given the lines it sees:

```c id="wiredor-drive"
static unsigned drive(unsigned id, unsigned lines) {
    for (int b = 3; b >= 0; b--)
        if (!(id >> b & 1) && (lines >> b & 1))
            return id & ~((2u << b) - 1);
    return id;
}
```

The mask `(2u << b) - 1` has ones in bit `b` and below, so ANDing with its complement clears those bits. The full program repeats the rule until the lines stop changing, prints the rounds above, and checks all 560 sets of two or three distinct IDs from 1 to 15: each settles on its largest ID.

<details><summary>Full program</summary>

```c title="wiredor.c"
/* wiredor.c: distributed arbitration on four wired-OR lines ARB3..ARB0 */
#include <stdio.h>

/* What a device drives, given the lines it sees. Scan from ARB3 down; at the
   first position where the device's own bit is 0 but the line is 1, a larger
   ID is present, so the device drops that bit and every lower one. */
static unsigned drive(unsigned id, unsigned lines) {
    for (int b = 3; b >= 0; b--)
        if (!(id >> b & 1) && (lines >> b & 1))
            return id & ~((2u << b) - 1);
    return id;
}

static void bits(unsigned v) {
    for (int b = 3; b >= 0; b--)
        putchar('0' + (v >> b & 1));
}

/* Runs the contest round by round until nothing changes; returns the lines. */
static unsigned contest(const unsigned *id, int n, int show) {
    unsigned d[16], lines = 0;
    for (int i = 0; i < n; i++) {
        d[i] = id[i];               /* round 0: every device drives its full ID */
        lines |= id[i];             /* wired OR: a line is 1 if anyone drives 1 */
    }
    for (int round = 0;; round++) {
        if (show) {
            printf("round %d:", round);
            for (int i = 0; i < n; i++) {
                putchar(' ');
                bits(d[i]);
            }
            printf("   lines ");
            bits(lines);
            putchar('\n');
        }
        unsigned next = 0;
        int changed = 0;
        for (int i = 0; i < n; i++) {
            unsigned x = drive(id[i], lines);
            changed |= x != d[i];
            d[i] = x;
            next |= x;
        }
        if (!changed && next == lines)
            return lines;
        lines = next;
    }
}

int main(void) {
    const unsigned a[] = {6, 9, 11}, b[] = {7, 9, 10}, c[] = {7, 9}, q[] = {5, 12};
    printf("IDs 6, 9, 11\n");
    printf("winner %u\n", contest(a, 3, 1));
    printf("IDs 7, 9, 10\n");
    printf("winner %u\n", contest(b, 3, 1));
    printf("IDs 7, 9\n");
    printf("winner %u\n", contest(c, 2, 1));
    printf("IDs 5, 12: winner %u\n", contest(q, 2, 0));

    /* every set of two or three distinct IDs from 1..15 */
    int sets = 0, ok = 0;
    for (unsigned x = 1; x <= 15; x++)
        for (unsigned y = x + 1; y <= 15; y++) {
            unsigned two[] = {x, y};
            sets++;
            ok += contest(two, 2, 0) == y;
            for (unsigned z = y + 1; z <= 15; z++) {
                unsigned three[] = {x, y, z};
                sets++;
                ok += contest(three, 3, 0) == z;
            }
        }
    printf("%d of %d sets settle on their largest ID\n", ok, sets);
    return 0;
}
```

```text output-of="wiredor"
IDs 6, 9, 11
round 0: 0110 1001 1011   lines 1111
round 1: 0000 1000 1000   lines 1000
round 2: 0000 1001 1011   lines 1011
round 3: 0000 1000 1011   lines 1011
winner 11
IDs 7, 9, 10
round 0: 0111 1001 1010   lines 1111
round 1: 0000 1000 1000   lines 1000
round 2: 0000 1001 1010   lines 1011
round 3: 0000 1000 1010   lines 1010
winner 10
IDs 7, 9
round 0: 0111 1001   lines 1111
round 1: 0000 1000   lines 1000
round 2: 0000 1001   lines 1001
winner 9
IDs 5, 12: winner 12
560 of 560 sets settle on their largest ID
```

</details>

> [!DEEPER] Going deeper: why the largest ID always wins, and arbitration on real buses
>
> **The argument, bit by bit.** Let $p$ be the highest bit position at which any contender has a 1. No device ever drives a 1 above $p$, so a device with a 1 at $p$ never sees a reason to drop bit $p$, and line $p$ stays 1. Every device with 0 at $p$ then sees that 1 and drops out for good. Among the survivors, which all agree at $p$, the same reasoning applies to the next position down. After at most a few rounds per bit, only the devices that match the largest ID in every position are left, and IDs are unique, so one device remains. The time to settle grows with the number of bits, which is why the ID width matters.
>
> **CAN.** The CAN bus in cars uses the same idea with one line. Its line is wired-AND: a 0 is dominant and overrides a 1. Every node sends its message identifier most significant bit first and reads the line back; a node that sends 1 but reads 0 stops sending. The lowest identifier therefore wins, and it wins without losing a bit, because the winner's frame was never disturbed. The I²C bus resolves two masters the same way on its data line.
>
> **Parallel SCSI.** A device that wants the bus drives the one data line that matches its ID, and the device with the highest-priority ID among the lines it sees wins (ID 7 on an 8-bit bus). This needs one line per device, so it suits buses with eight or sixteen devices.

**Problem 2.** (a) Devices 7, 9 and 10 contend on the wired-OR lines. Show each round until nothing changes. Who wins? (b) Repeat without device 10. (c) How many lines does a bus with 40 devices need?

> [!SOLUTION] Show solution
>
> 1. (a) The rounds are:
>
>    | Round | ID 7 | ID 9 | ID 10 | Lines |
>    |:--|:--|:--|:--|:--|
>    | 0 | 0111 | 1001 | 1010 | 1111 |
>    | 1 | 0000 | 1000 | 1000 | 1000 |
>    | 2 | 0000 | 1001 | 1010 | 1011 |
>    | 3 | 0000 | 1000 | 1010 | 1010 |
>
>    In round 1, ID 7 meets a 1 on ARB3 and drops out, and 9 and 10 meet a 1 on ARB2 and keep only ARB3. In round 2 neither finds a line at 1 where its own bit is 0, so both drive their full IDs. In round 3, ID 9 meets a 1 on ARB1 and keeps only ARB3, while ID 10 meets a 1 on ARB0, a bit it was not driving anyway. Round 4 changes nothing, the lines settle on 1010, and ID 10 wins.
> 2. (b) Round 0 gives 1111 again, round 1 gives 1000, and in round 2 ID 9 drives 1001 unopposed. The lines settle on 1001, and ID 9 wins after two rounds. Reading the winner from the first OR (15) or from round 2 of part (a) (1011, which is 11) is the classic mistake: neither is a contender.
> 3. (c) Forty devices need forty distinct IDs. Five lines give $2^5 = 32$ IDs, too few, and six give $2^6 = 64$, so the bus needs 6 lines.

<Quiz id="q2" />

## Three levels of enabling {#enable-levels}

Many devices raise four questions: which device asked, where its routine is, whether another device may interrupt a running routine, and which of two simultaneous requests goes first. First, though, the hardware must decide who may interrupt at all, with three switches: one in the device and two in the processor.

Recall **KIN**, bit 1 of KBD_STATUS, which is 1 while a character waits and [clears when the processor reads KBD_DATA](/interface-circuits-and-exceptions#status-flag), and **KIE**, bit 1 of KBD_CONT, written by the program. A third bit records the request: **KIRQ**, bit 0 of KBD_STATUS, equals KIE AND KIN. While it is 1, the interface drives its request line and the request is unserved. The display has DOUT (bit 2 of DISP_STATUS), DIE (bit 2 of DISP_CONT) and DIRQ (bit 0 of DISP_STATUS). Testing bit 0 of a status register, the **IRQ bit**, tells a program whether that device is requesting.

The three levels, for the keyboard, are:

1. **In the device:** KIE. With KIE = 0 the keyboard never raises its request line.
2. **In the processor, per device:** the keyboard's bit in **IENABLE**, a processor register with one enable bit per device: keyboard bit 1 (value 2), display bit 2 (value 4), timer bit 3 (value 8). With it 0, the processor ignores that line.
3. **In the processor, for everyone:** IE, bit 0 of PS. With IE = 0 no request is accepted.

![A keyboard request has to pass three enable bits in series. In the keyboard interface, KIN = 1 means a character is waiting, and level 1, KIE = 1 in KBD_CONT, lets the interface set KIRQ, bit 0 of KBD_STATUS, and raise its request line. In the processor, level 2 is the keyboard bit, bit 1, of IENABLE, and level 3 is IE, bit 0 of PS. Only when all three are 1 is the request accepted, after the current instruction.](figures/enable-levels.svg)

*Figure 3. The three levels of enabling for one keyboard request. They sit in two places: the interface and the processor.*

With a key already pressed (KIN = 1), the switches give four cases:

| KIE | KBD bit of IENABLE | IE | Result |
|:--|:--|:--|:--|
| 0 | any | any | no request is sent |
| 1 | 0 | any | KIRQ is 1, but the processor ignores it |
| 1 | 1 | 0 | the request stays active and waits for IE = 1 |
| 1 | 1 | 1 | accepted after the current instruction |

The third row is normal inside a service routine, since the processor clears IE on acceptance.

**Problem 3.** Just after a key press: KBD_CONT = 0x02 and KIN = 1; DISP_CONT = 0x00 and DOUT = 1; the timer, enabled in its interface, is asking; IENABLE = 0x06 and PS = 0x41. (a) Which devices send a request, and which is accepted? (b) What are PS and IPS after acceptance? (c) The programmer ORs IENABLE with 4 to get display interrupts. Will the display interrupt now?

> [!SOLUTION] Show solution
>
> 1. Read every register in bits. KBD_CONT 0x02 is 0000 0010, so KIE = 1. DISP_CONT 0x00 gives DIE = 0. IENABLE 0x06 is 0110: timer 0, display 1, keyboard 1. PS 0x41 is 0100 0001, so IE = 1.
> 2. (a) Check the three levels device by device.
>    - Keyboard: KIE and KIN are 1, so it sends a request; its IENABLE bit is 1 and IE is 1, so the request is **accepted**.
>    - Display: DIE = 0, so it sends nothing although DOUT = 1. Its IENABLE bit being 1 does not help.
>    - Timer: it asks, but bit 3 of IENABLE is 0, so the processor **ignores** it.
> 3. (b) On acceptance PS is copied into IPS, so IPS = 0x41, and then IE is cleared: 0100 0001 becomes 0100 0000, so PS = 0x40.
> 4. (c) $0110 \lor 0100 = 0110$: nothing changes, because bit 2 was already 1. The missing switch is level 1, in the interface. The fix is to write 4 into DISP_CONT, at 0x4018, which sets DIE. Looking only at the processor is the usual mistake: all three levels must be 1, and they live in two places.

**Problem 4.** Start with KIE = 0, KIN = 0, IE = 1. In order: key p is pressed; the program writes 2 into KBD_CONT; the request is accepted; the routine reads KBD_STATUS, then reads KBD_DATA and stores it; keys q and r are pressed before the routine finishes; it returns; the request is accepted again and the routine reads KBD_DATA. (a) Give KIN, KIE, the request and IE after each event. (b) Which characters reach memory?

> [!SOLUTION] Show solution
>
> 1. (a) Each row is the state after the event.
>
>    | Event | KIN | KIE | Request | IE |
>    |:--|:--|:--|:--|:--|
>    | key p | 1 | 0 | 0 | 1 |
>    | write 2 to KBD_CONT | 1 | 1 | 1 | 1 |
>    | accepted | 1 | 1 | 1 | 0 |
>    | read KBD_STATUS | 1 | 1 | 1 | 0 |
>    | read KBD_DATA (p) | 0 | 1 | 0 | 0 |
>    | key q | 1 | 1 | 1 | 0 |
>    | key r | 1 | 1 | 1 | 0 |
>    | return | 1 | 1 | 1 | 1 |
>    | accepted, read KBD_DATA (r) | 0 | 1 | 0 | 0 |
>
> 2. The request appears the moment KIE becomes 1, because KIN was already 1; KIE acts on the present value of KIN, so it also covers a character that arrived earlier. Reading the status register leaves KIN alone; only reading the data register clears it.
> 3. (b) The data register holds one character, so r overwrites q, and memory receives p and r. Key q is lost. A request bit remembers that something is waiting, and it cannot count how many characters arrived.

<Quiz id="q3" />

## The processor's control registers {#control-registers}

Hamacher's model keeps the interrupt state in four **control registers**:

- **PS**, the processor status register. Bit 0 is IE.
- **IPS**, a single register that receives PS when a request is accepted; Return-from-interrupt copies it back.
- **IENABLE**, one enable bit per device, laid out as above.
- **IPENDING**, with the same layout, set by the hardware for each device whose request is active and enabled in IENABLE.

Add or Load cannot name these registers; the instruction MoveControl copies one to a general-purpose register or back. Being 32 bits wide, IENABLE and IPENDING have room for 32 devices.

**Worked example.** IENABLE holds 0x8, so the timer is already enabled, and PS holds 0x30. The program must enable the keyboard and the display.

1. **Level 1.** Store the byte 2 into KBD_CONT (KIE, bit 1) and 4 into DISP_CONT (DIE, bit 2).
2. **Level 2.** Read IENABLE: 0x8 is 1000, the timer's bit. OR it with 6 (0110, the display and keyboard): $1000 \lor 0110 = 1110$. Write 0xE back.
3. **Level 3.** Read PS: 0x30 is 0011 0000, so IE is 0. OR with 1 and write back 0x31; the other bits are unchanged.

The trap is in step 2: writing 6 straight into IENABLE would clear the timer's bit and silently stop timer interrupts. Read, OR, write back changes only the intended bits.

**Taking the request.** Arkitek's one-bus processor follows this model. When an instruction ends with IE = 1 and a request up, three control steps replace the next fetch: save the PC and acknowledge; copy the status register into IPS while clearing IE, so IPS keeps the old value; load the handler's address (0x200) into the PC. Return-from-interrupt takes two steps and restores IE with the status register. Arkitek's status register keeps the flags N, Z, V and C below IE, which is bit 4 (value 0x10), so the replay's 0x10 means IE = 1.

<ArkitekReplay input="verify/arkitek/interrupt-sequence.json" label="Replay the interrupt sequence in Arkitek" />

**In RISC-V.** The control registers are **CSRs** (control and status registers), reached by CSR instructions. In machine mode IE is MIE, bit 3 of `mstatus` (mask 8), and IENABLE and IPENDING are `mie` and `mip`, one bit per interrupt line. Bits 16 and up are left to the platform; this chapter's example machine wires the keyboard, display and timer to lines 25, 26 and 27, so `mip` shifted right by 24 has the IPENDING layout. (This timer is a platform device, separate from the standard machine timer, bit 7.) The enable sequence:

```asm title="enable.s"
        li    t0, 0x4000         # base of the device registers
        li    t1, 2
        sb    t1, 8(t0)          # KBD_CONT = 2: KIE = 1      (level 1)
        li    t1, 4
        sb    t1, 0x18(t0)       # DISP_CONT = 4: DIE = 1     (level 1)
        li    t1, 6 << 24        # the keyboard and display bits of mie
        csrs  mie, t1            # mie = mie OR t1            (level 2)
        csrsi mstatus, 8         # MIE, bit 3, = 1            (level 3)
```

`csrs mie, t1` sets the bits of `t1` in `mie` and leaves the others alone: the read-OR-write is one instruction, and `csrc` clears bits the same way. Replacing `csrs` by `csrw`, which writes the whole register, reproduces the trap and silences the timer.

| Textbook model | RISC-V, machine mode | MIPS32 |
|:--|:--|:--|
| IE in PS | MIE, bit 3 of `mstatus` | IE, bit 0 of Status |
| IPS | MPIE (and MPP) in `mstatus` | none; EXL = 1 blocks interrupts |
| saved PC | `mepc` | EPC |
| IENABLE | `mie` | IM bits of Status |
| IPENDING | `mip` | IP bits of Cause |
| ILOC | `mtvec` | exception vector |
| MoveControl | `csrr`, `csrw`, `csrs`, `csrc` | `mfc0`, `mtc0` |
| Return-from-interrupt | `mret` | `eret` |

> [!DEEPER] Going deeper: why the read-modify-write should be one instruction
>
> In the textbook model, enabling a device takes three instructions: read IENABLE, OR, write back. Suppose an interrupt arrives between the read and the write, and its routine enables or disables some device in IENABLE. When the interrupted code resumes, it writes back its stale copy and undoes the routine's change. Code that changes shared control bits with separate instructions must therefore run with IE = 0, or use an instruction that does the whole update at once. RISC-V's `csrs`, `csrc` and `csrrw` are such instructions, and MIPS32 added `ei` and `di` to set and clear IE in one step for the same reason.

> [!ARKITEK] Practice in Arkitek
> - [Interrupts between instructions](arkitek:lesson/bus11-interrupt) is the lesson around the replay above, with a prediction at the point where IPS takes its value.
> - [When a request is taken](arkitek:exercise/bus11-x-int-when) asks when the sequence starts if the request arrives in the middle of a Load.
> - [Coming back](arkitek:exercise/bus11-x-rfi) asks what Return-from-interrupt restores.

<Quiz id="q4" />

## Saving registers and choosing by software {#software-priority}

In the simplest arrangement every request leads to one routine at ILOC, which finds out who asked and decides the order. First it saves the registers it uses. The stack grows downwards; with SP = 0x7000, subtracting 12 leaves room for three words at 0x6FF4. The return-address register (LINK in the model, `ra` in RISC-V) goes to 0x6FFC and two working registers to 0x6FF8 and 0x6FF4. The return address must be saved because the interrupt may arrive inside a subroutine, and the handler's own calls overwrite it. Then the handler reads IPENDING and tests one device at a time:

```asm title="dispatch.s"
handler:                         # every device enters here
        addi  sp, sp, -12
        sw    ra, 8(sp)          # the interrupted code's return address
        sw    t0, 4(sp)
        sw    t1, 0(sp)
        csrr  t0, mip            # the pending requests
        csrr  t1, mie
        and   t0, t0, t1         # only the enabled requests
        srli  t0, t0, 24         # now TIM = 8, DISP = 4, KBD = 2
        andi  t1, t0, 8          # timer first
        beqz  t1, TDISP
        call  TISR
TDISP:  andi  t1, t0, 4          # then the display
        beqz  t1, TKBD
        call  DISR
TKBD:   andi  t1, t0, 2          # the keyboard last
        beqz  t1, DONE
        call  KISR
DONE:   lw    t1, 0(sp)
        lw    t0, 4(sp)
        lw    ra, 8(sp)
        addi  sp, sp, 12
        mret                     # PC = mepc, MIE = MPIE
```

`mip` shows every request, enabled or not, so the handler masks it with `mie`. TISR, DISR and KISR each serve one device, clear its request and save any register they use, so `t0` survives. If IPENDING reads 0x0A (1010, timer and keyboard), AND with 8 gives $1010 \land 1000 = 1000$, not 0, so TISR is called; AND with 4 gives 0, so DISR is skipped; AND with 2 gives 0010, so KISR is called. **The order of the tests is the priority**, and changing it changes the priorities.

The RISC-V calling convention keeps `sp` a multiple of 16 at calls, so a real handler would reserve 16 bytes; this one keeps 12 to match the three words. RISC-V hardware can also identify the device itself: `mcause` holds the number of the line that was taken.

**Problem 5.** A handler tests the timer, then the keyboard, then the display. Entry (accept and save) takes 20 cycles, reading IPENDING 1, each test 2, and exit (restore and return) 15. TISR takes 30 cycles, KISR 60, DISR 45. At entry, cycle 0, IPENDING = 0x06; the timer asks at cycle 40. (a) In what order do the routines run, when does TISR start, and how long does the timer wait? (b) Same questions if the handler rereads IPENDING after every call and leaves only when no test hits.

> [!SOLUTION] Show solution
>
> 1. (a) Entry runs from 0 to 20, and IPENDING is read at 20 to 21: 0110, the keyboard and the display. The timer test (21 to 23) fails; the keyboard test (23 to 25) hits, and KISR runs from 25 to $25 + 60 = 85$.
> 2. The timer asks at 40. IE is 0 inside the handler, and the copy in the register still has the timer's bit 0, so nothing happens. The display test runs 85 to 87 and hits; DISR runs 87 to 132; leaving takes 132 to 147, and IE becomes 1.
> 3. The timer's request is still active and is accepted at once. The new entry runs 147 to 167, IPENDING is read at 167, the timer test hits at 170, and TISR runs 170 to 200. Two more tests and the exit end everything at 219. The order is keyboard, display, timer, and the timer waits $170 - 40 = 130$ cycles.
> 4. (b) The start is the same: KISR runs 25 to 85. At 85 the handler reads IPENDING again and gets 1100. The keyboard's bit is 0, because KISR read KBD_DATA and cleared KIN. The timer test hits, and TISR runs 88 to 118. At 118 it reads 0100, the timer and keyboard tests fail, and DISR runs 125 to 170. At 170 it reads 0000, all three tests fail, and the exit ends at 192.
> 5. The timer now waits only $88 - 40 = 48$ cycles, and everything ends at 192 instead of 219. One entry and one exit fewer save $20 + 15 = 35$ cycles, and the extra reads and tests cost $2 \times 1 + 3 \times 2 = 8$, a net gain of 27.
> 6. The tempting wrong answer is that the timer, being tested first, interrupts KISR at cycle 40. IE is 0 throughout the handler, so nothing interrupts it, and the test order sets priority only among the bits of the copy the handler has read.

<Quiz id="q5" />

## Finding the device: polling or vectors {#identification}

The handler above identifies the device by **polling**, checking request bits in a fixed order, so the cost grows with position. With 6 devices and 3 instructions per test (load, AND, branch), device $k$ costs $3k$ instructions and device 6 costs 18. For equally likely devices the average is

$$
\frac{3 + 6 + 9 + 12 + 15 + 18}{6} = \frac{63}{6} = 10.5
$$

instructions before any useful work starts.

With **[vectored interrupts](/memory-and-io-around-the-processor#vectored)**, the device identifies itself, by its own line or by sending a code, and the hardware reads the routine's address from that entry of the **interrupt vector table**. In the model the table has 32 entries of 4 bytes, 128 bytes in all. Code 21 selects the entry at $21 \times 4 = 84$, which is 0x54; if it holds 0x9C80, the PC gets 0x9C80 with no search.

**Who sends the code?** Only one device may drive the bus at a time, which needs arbitration again: the daisy chain of Figure 2 with new names. All devices share one **INTR** line, and the processor answers with **INTA**, interrupt acknowledge, which travels from device to device. If D2 and D3 raise INTR, D1 passes INTA on, and D2 keeps it and alone sends its code. D3, still asking, is served next.

Alternatively each device gets its own line, and a **priority encoder** outputs the 3-bit number of the highest active line among INTR7 (highest) to INTR1. If INTR4 and INTR1 ask, it outputs 4 (100); the vector at $4n$ is then at 16, 0x10, a shift left by two places.

**In RISC-V**, with `mtvec` in vectored mode, cause $n$ jumps to the base plus $4n$, where each entry is an instruction, usually a jump; the display, cause 26, lands at the base plus 104. Larger systems use the **PLIC** (platform-level interrupt controller), which holds a priority and enable bits per source. The handler reads its **claim** register, which returns the highest-priority pending source and clears its pending bit, and writes the number back when done. MIPS32 also has one vector per interrupt line.

> [!DEEPER] Going deeper: the 8259 and source 0
>
> The original IBM PC used Intel's 8259A interrupt controller, which combines everything in this section. It has eight request inputs, a mask register (IENABLE), a request register (IPENDING) and an in-service register recording which routines are running. Its default mode gives fixed priority with input 0 highest, and a rotating mode gives round robin. During the processor's interrupt-acknowledge cycle it places the vector number on the data bus, exactly the INTA scheme above, and several 8259s can be cascaded under a master. In the PLIC, source number 0 is reserved to mean "no interrupt", which is the same choice the priority encoder of Problem 6 has to make.

**Problem 6.** Use the encoder above (INTR7 highest, vector at $4n$, entry 0 unused); routines run with IE = 0. (a) INTR2, INTR5 and INTR6 are active. What are the code and the entry address? (b) INTR7 starts asking during ISR 6. In what order, and at which entries, are the rest served? (c) The hardware reads the entry at 0x0C. Which line asked? (d) Why can code 000 not belong to a device?

> [!SOLUTION] Show solution
>
> 1. (a) The highest active line is INTR6, so the code is 110, which is 6. The entry is at
>
>    $$
>    6 \times 4 = 24 = \texttt{0x18}.
>    $$
>
>    If that entry holds 0x2740, the PC becomes 0x2740.
> 2. (b) IE is 0 in ISR 6, so INTR7 waits. After ISR 6, lines 7, 5 and 2 are active. The encoder gives 111 (entry 0x1C), then 101 (entry 0x14), then 010 (entry 0x08). INTR5 has waited longest, but the encoder looks only at which lines are active now.
> 3. (c) 0x0C is 12, and $12 / 4 = 3$, so INTR3 asked. Using the code itself as the address is the common slip: every vector is 4 bytes, so the code must be multiplied by 4.
> 4. (d) With no line active the encoder outputs 000. A device with code 0 could not be told apart from silence, so entry 0 belongs to no device, and the encoder needs a separate output that says whether any line is active.

<Quiz id="q6" />

## Why interrupts must nest {#why-nesting}

So far a routine runs with IE = 0 throughout, which hurts when routines are long. A clock interrupts every 100 µs, and its 2 µs routine counts ticks. A disk routine runs from 30 to 280 µs with IE = 0, and the clock has one request bit.

- At 100 µs the clock ticks. Its request bit is set, and the request waits.
- At 200 µs it ticks again. The bit is already 1, so this tick is not recorded at all.
- At 280 µs the disk routine ends and the clock routine finally runs, 180 µs late.
- At 300 µs the next tick is served on time.

Three ticks happened and the counter grew by 2, so the clock is 100 µs behind. The cure, called **nesting**, lets the clock interrupt the disk routine: the clock routine runs at 100 and 200 µs, and the disk routine ends 4 µs later, at 284 µs.

## Priority levels in the PS {#priority-levels}

Each device gets a **priority level**, and the processor keeps its current level in PS. It accepts a request only from a level above its own, and a starting routine takes on its device's level; equal and lower levels wait. In this chapter's example bits 3 to 1 of PS hold the level (0 to 7) and bit 0 is IE, so

$$
\text{PS} = 2 \times \text{level} + \text{IE}.
$$

- A program at level 0 with interrupts on: level 000, IE 1, so PS = 0001 = 0x1.
- The disk, level 4, is accepted: level 100, and IE becomes 0, so PS = 1000 = 0x8.
- The disk routine sets IE to 1: PS = 1001 = 0x9.
- Level 6 with IE 1: $6 \times 2 + 1 = 13$, which is 0xD.

**Worked example.** Printer: level 2, 15 µs routine. Disk: level 4, 45 µs. Clock: level 6, 5 µs. The program runs at level 0.

- At 10 the disk asks. 4 is above 0, so it is accepted, and the level becomes 4.
- At 20 the printer asks. 2 is not above 4, so the printer waits.
- At 30 the clock asks. 6 is above 4, so the clock is accepted inside the disk routine: a nested interrupt.
- At 35 the clock routine ends, the level returns to 4, and the disk routine does its remaining 25 µs, until 60.
- At 60 the level drops to 0, and the printer is accepted. It waited 40 µs; the clock waited for nobody.

![The processor's priority level against time from 0 to 80 microseconds. The program runs at level 0 until 10, when the disk, level 4, asks and is accepted. At 20 the printer, level 2, asks and waits, because 2 is not above 4. At 30 the clock, level 6, asks and interrupts the disk routine; it runs from 30 to 35. The disk routine resumes from 35 to 60. At 60 the level drops to 0 and the printer is accepted after waiting 40; it runs from 60 to 75, and the program resumes.](figures/nesting-timeline.svg)

*Figure 4. Priority levels with nesting. The clock cuts into the disk routine; the printer waits until the level falls below 2.*

The acceptance rule is a few lines of a simulation that advances in 1 µs steps:

```c id="levels-accept"
        int level = top ? d[stack[top - 1]].level : 0;
        int best = -1;
        for (int i = 0; i < n; i++) {
            int may = nesting ? d[i].level > level : top == 0;
            if (pending[i] && may && (best < 0 || d[i].level > d[best].level))
                best = i;
        }
```

Started, unfinished routines form a stack, and the current level is that of the routine on top; without nesting, a request is accepted only when no routine runs. The program prints the events above, the tick lost at 200 µs without nesting, and the disk ending at 284 µs with it.

<details><summary>Full program</summary>

```c title="levels.c"
/* levels.c: interrupt priority levels, with and without nesting, in 1 us steps */
#include <stdio.h>

#define NDEV 4

struct dev {
    const char *name;
    int level, service;      /* priority level, length of its routine in us */
    int req[6], nreq;        /* the times at which it raises a request */
};

/* Each device has one request bit. A request that arrives while the bit is
   still 1 is lost. The bit clears when the device's routine starts. */
static void run(const struct dev *d, int n, int nesting, int horizon) {
    int pending[NDEV] = {0}, since[NDEV] = {0}, left[NDEV] = {0};
    int stack[NDEV], top = 0;
    for (int t = 0; t < horizon; t++) {
        for (int i = 0; i < n; i++)
            for (int k = 0; k < d[i].nreq; k++)
                if (d[i].req[k] == t) {
                    if (pending[i]) {
                        printf("t=%3d  %-8s request lost\n", t, d[i].name);
                    } else {
                        pending[i] = 1;
                        since[i] = t;
                    }
                }
        /* the processor's level is the level of the routine on top */
        int level = top ? d[stack[top - 1]].level : 0;
        int best = -1;
        for (int i = 0; i < n; i++) {
            int may = nesting ? d[i].level > level : top == 0;
            if (pending[i] && may && (best < 0 || d[i].level > d[best].level))
                best = i;
        }
        if (best >= 0) {
            pending[best] = 0;
            left[best] = d[best].service;
            stack[top++] = best;
            printf("t=%3d  %-8s accepted, level %d -> %d, waited %d\n",
                   t, d[best].name, level, d[best].level, t - since[best]);
        }
        if (top && --left[stack[top - 1]] == 0) {
            int i = stack[--top];
            printf("t=%3d  %-8s done,     level %d -> %d\n", t + 1, d[i].name,
                   d[i].level, top ? d[stack[top - 1]].level : 0);
        }
    }
}

int main(void) {
    struct dev a[] = {{"printer", 2, 15, {20}, 1},
                      {"disk", 4, 45, {10}, 1},
                      {"clock", 6, 5, {30}, 1}};
    printf("== printer 2, disk 4, clock 6, with nesting\n");
    run(a, 3, 1, 100);

    struct dev b[] = {{"disk", 4, 250, {30}, 1},
                      {"clock", 6, 2, {100, 200, 300}, 3}};
    printf("== clock every 100 us, disk routine 250 us, no nesting\n");
    run(b, 2, 0, 400);
    printf("== the same, with nesting\n");
    run(b, 2, 1, 400);

    struct dev c[] = {{"logger", 2, 40, {5}, 1},
                      {"ADC", 6, 3, {10, 25, 40, 55}, 4},
                      {"keyboard", 4, 6, {12}, 1}};
    printf("== logger, ADC, keyboard, with nesting\n");
    run(c, 3, 1, 100);
    printf("== logger, ADC, keyboard, no nesting\n");
    run(c, 3, 0, 100);
    return 0;
}
```

```text output-of="levels"
== printer 2, disk 4, clock 6, with nesting
t= 10  disk     accepted, level 0 -> 4, waited 0
t= 30  clock    accepted, level 4 -> 6, waited 0
t= 35  clock    done,     level 6 -> 4
t= 60  disk     done,     level 4 -> 0
t= 60  printer  accepted, level 0 -> 2, waited 40
t= 75  printer  done,     level 2 -> 0
== clock every 100 us, disk routine 250 us, no nesting
t= 30  disk     accepted, level 0 -> 4, waited 0
t=200  clock    request lost
t=280  disk     done,     level 4 -> 0
t=280  clock    accepted, level 0 -> 6, waited 180
t=282  clock    done,     level 6 -> 0
t=300  clock    accepted, level 0 -> 6, waited 0
t=302  clock    done,     level 6 -> 0
== the same, with nesting
t= 30  disk     accepted, level 0 -> 4, waited 0
t=100  clock    accepted, level 4 -> 6, waited 0
t=102  clock    done,     level 6 -> 4
t=200  clock    accepted, level 4 -> 6, waited 0
t=202  clock    done,     level 6 -> 4
t=284  disk     done,     level 4 -> 0
t=300  clock    accepted, level 0 -> 6, waited 0
t=302  clock    done,     level 6 -> 0
== logger, ADC, keyboard, with nesting
t=  5  logger   accepted, level 0 -> 2, waited 0
t= 10  ADC      accepted, level 2 -> 6, waited 0
t= 13  ADC      done,     level 6 -> 2
t= 13  keyboard accepted, level 2 -> 4, waited 1
t= 19  keyboard done,     level 4 -> 2
t= 25  ADC      accepted, level 2 -> 6, waited 0
t= 28  ADC      done,     level 6 -> 2
t= 40  ADC      accepted, level 2 -> 6, waited 0
t= 43  ADC      done,     level 6 -> 2
t= 55  ADC      accepted, level 2 -> 6, waited 0
t= 58  ADC      done,     level 6 -> 2
t= 63  logger   done,     level 2 -> 0
== logger, ADC, keyboard, no nesting
t=  5  logger   accepted, level 0 -> 2, waited 0
t= 25  ADC      request lost
t= 40  ADC      request lost
t= 45  logger   done,     level 2 -> 0
t= 45  ADC      accepted, level 0 -> 6, waited 35
t= 48  ADC      done,     level 6 -> 0
t= 48  keyboard accepted, level 0 -> 4, waited 36
t= 54  keyboard done,     level 4 -> 0
t= 55  ADC      accepted, level 0 -> 6, waited 0
t= 58  ADC      done,     level 6 -> 0
```

</details>

**Real processors.** RISC-V's base architecture has no level field: a routine raises its level by clearing the `mie` bits of its own line and every lower one, as the next listing does, and a PLIC passes on only sources whose priority is above each processor's **threshold** register. MIPS32 with an external interrupt controller keeps the level in the IPL field of Status.

## Saving IPS and the PC on the stack {#nesting-stack}

Nesting has a trap. In the example, PS = 2 × level + IE, so the program's PS is 0x1.

1. The disk is accepted: IPS receives 0x1. The disk routine sets IE, so PS = 0x9.
2. The clock is accepted: IPS receives 0x9. The program's 0x1 is overwritten.
3. The clock routine returns: PS = 0x9, which is right for the disk routine.
4. The disk routine returns: PS is 0x9 again, the program runs at level 4, and the printer stays blocked. The saved return address is overwritten the same way.

Hence the rule: **before setting IE to 1, a routine pushes the saved PC and IPS onto the stack, and pops them back before returning.** Let P be where the program stopped and D a place in the disk routine.

| Step | Saved PC | IPS | PS | Stack |
|:--|:--|:--|:--|:--|
| disk accepted | P | 0x1 | 0x8 | empty |
| disk pushes, sets IE | P | 0x1 | 0x9 | P, 0x1 |
| clock accepted at D | D | 0x9 | 0xC | P, 0x1 |
| clock returns | D | 0x9 | 0x9 | P, 0x1 |
| disk clears IE, pops | P | 0x1 | 0x8 | empty |
| disk returns | | | 0x1 | empty |

The clock routine never sets IE, so it pushes nothing. The disk routine clears IE before popping, so that no request can overwrite IPS before the return. Then PS is 0x1 and the PC holds P: the program is back at level 0, and the printer can be accepted.

**In RISC-V.** The same rule applies to `mepc` and to `mstatus`, whose MPIE bit is the saved IE. This display routine lets the timer nest:

```asm title="nest.s"
DISP_ISR:                        # entered with MIE = 0
        addi  sp, sp, -32
        sw    ra, 0(sp)
        sw    t0, 4(sp)
        csrr  t0, mepc           # the saved PC
        sw    t0, 8(sp)
        csrr  t0, mstatus        # its MPIE bit is the saved IE
        sw    t0, 12(sp)
        li    t0, 6 << 24        # the display and keyboard bits
        csrrc t0, mie, t0        # raise the level; t0 = old mie
        sw    t0, 16(sp)
        csrsi mstatus, 8         # MIE = 1: the timer may nest
        call  DISR
        csrci mstatus, 8         # MIE = 0 before restoring
        lw    t0, 16(sp)
        csrw  mie, t0            # back to the old level
        lw    t0, 12(sp)
        csrw  mstatus, t0        # MPIE back
        lw    t0, 8(sp)
        csrw  mepc, t0           # the saved PC back
        lw    t0, 4(sp)
        lw    ra, 0(sp)
        addi  sp, sp, 32
        mret                     # PC = mepc, MIE = MPIE
```

`csrrc` reads `mie` into `t0` and clears the display and keyboard bits in one instruction, raising the level: the timer may interrupt, but display and keyboard requests wait. The display's own bit must be cleared because its request stays active until DISR serves it, and would re-enter the routine at once. Five words take 20 bytes; the frame is 32 to keep `sp` a multiple of 16. If keyboard and timer requests arrive during DISR, only the timer nests; the keyboard is served right after the return. Without the lines that save and restore `mepc`, the final `mret` jumps back into DISR, where the timer had interrupted it.

> [!DEEPER] Going deeper: what mstatus adds in RISC-V
>
> `mepc` is the obvious register to save, but `mstatus` matters too. Its MPP field records the privilege mode the interrupted code ran in. Every `mret` sets MPP to the least-privileged mode, user mode. If DISP_ISR had interrupted machine-mode code and did not restore `mstatus`, the nested timer's `mret` would leave MPP set to user mode, and the routine's own `mret` would return to machine-mode code in user mode, where its next privileged instruction traps. A handler that may run on an untrusted stack, such as a user program's, also swaps `sp` with the scratch register `mscratch` before it saves anything.

**Problem 7.** A logger (level 2, 40 µs routine) asks at 5 µs; an ADC, an analog-to-digital converter (level 6, 3 µs), asks at 10 µs and every 15 µs after; a keyboard (level 4, 6 µs) asks at 12 µs. The program runs at level 0. Each device has one request bit, cleared when its routine starts; a request arriving while it is 1 is lost. (a) With nesting, when does the logger finish, and how long does the keyboard wait? (b) Without nesting (IE = 0 in every routine), how many ADC requests are lost, and how long do the ADC and the keyboard wait? (c) Without nesting, how long may any routine be if no ADC request is ever to be lost?

> [!SOLUTION] Show solution
>
> 1. (a) At 5 the logger starts and the level becomes 2. At 10 the ADC (6 > 2) nests and runs 10 to 13. At 12 the keyboard asks, but 4 is not above 6, so it waits; at 13 the level is back to 2, and the keyboard runs 13 to 19 after waiting 1 µs. The ADC's requests at 25, 40 and 55 each nest at once. The logger runs in pieces of 5, 6, 12, 12 and 5 µs:
>
>    $$
>    5 + 6 + 12 + 12 + 5 = 40,
>    $$
>
>    and it finishes at 63. Nothing is lost, and every ADC request starts immediately.
> 2. (b) The logger runs 5 to 45 with IE = 0. The ADC's request at 10 sets its bit and waits. The requests at 25 and at 40 find the bit still 1, so both are lost. At 45 the ADC (level 6) is chosen before the keyboard (level 4) and runs 45 to 48 after waiting 35 µs; the keyboard runs 48 to 54 after waiting 36 µs; the request at 55 is served on time. Two of the four ADC requests are lost. The logger finishes at 45, 18 µs sooner than with nesting, but it has no deadline, while the ADC must be served within 15 µs.
> 3. (c) In the worst case an ADC request arrives just after a long routine has started, so it waits for the whole routine, and the next request comes 15 µs after the first. Every routine that runs with IE = 0 must therefore be shorter than 15 µs (a little less still, if other waiting routines can run first). Thinking that requests queue up is the trap: one request bit remembers one request.

<Quiz id="q7" />

## Interrupt latency and overhead {#latency-overhead}

Besides the latency defined in [the I/O chapter](/memory-and-io-around-the-processor#vectored), frequent interrupts bring **overhead**: the cycles spent on everything except the routine's real work. **Shadow registers**, a second register set for interrupt routines, remove the saving: 32-bit ARM's fast interrupt mode has its own r8 to r14, and MIPS32 offers optional shadow sets.

**Problem 8.** A 500 MHz processor's longest instruction takes 20 cycles, and accepting a request 6. The routine saves and restores 8 registers at 1 cycle each, returns in 4 cycles, and does 40 cycles of real work. (a) What is the worst-case latency, and when does the first useful instruction run? (b) The operating system keeps IE = 0 for up to 150 cycles. What is the worst latency now? (c) A network card sends 2 million interrupts per second. What fraction of the processor does it take, and how much of that is overhead? (d) With shadow registers, what is the fraction, and what is the highest interrupt rate that keeps the card at 50% of the processor, with and without them?

> [!SOLUTION] Show solution
>
> 1. At 500 MHz one cycle is 2 ns.
> 2. (a) In the worst case the request arrives just as a 20-cycle instruction starts, and the processor finishes it first. Accepting takes 6 more, so the routine starts after 26 cycles, which is 52 ns. Saving 8 registers delays the first useful instruction to cycle 34, which is 68 ns.
> 3. (b) If the request arrives just as IE goes to 0, it waits up to 150 cycles (any instruction in progress ends inside that stretch) and then 6 for acceptance: 156 cycles, 312 ns, six times the answer to (a).
> 4. (c) One interrupt costs
>
>    $$
>    6 + 8 + 40 + 8 + 4 = 66 \text{ cycles}.
>    $$
>
>    At 2 million per second that is 132 million cycles of the 500 million available, 26.4%. The overhead is $6 + 8 + 8 + 4 = 26$ cycles per interrupt, which is 10.4% of the processor.
> 5. (d) Shadow registers remove the 16 save and restore cycles, leaving 50 cycles, and $2 \times 10^6 \times 50 = 10^8$ cycles per second is 20%. Half of the processor is 250 million cycles per second: $250 / 66 \approx 3.79$ million interrupts per second without shadow registers and $250 / 50 = 5$ million with them.
> 6. Adding the 20-cycle instruction to the cost, which gives 34.4%, is the classic slip. That instruction belongs to the interrupted program and only delays the start; latency is a delay, while overhead is time taken away from the program.

<Quiz id="q8" />

When the processor itself must stop the program (a divide by zero, an illegal instruction, a breakpoint), the event is an exception, the subject of [I/O interface circuits and exceptions](/interface-circuits-and-exceptions#exceptions), which also builds [the circuits behind KIN, KIRQ](/interface-circuits-and-exceptions#kin-and-kie) and [the address](/interface-circuits-and-exceptions#address-decoding) 0x4000. The [design study for a sensor](/design-the-io-path-for-a-sensor#compare) then chooses among polling, interrupts and DMA under a latency budget.

## Sources {#sources}

- C. Hamacher, Z. Vranesic, S. Zaky and N. Manjikian, *Computer Organization and Embedded Systems*, 6th ed., McGraw-Hill, 2012: Section 3.2 (interrupts, enabling, IENABLE and IPENDING, priority, nesting) and Section 7.3 (arbitration). The daisy chain and the distributed wired-OR scheme follow the book's earlier editions.
- The RISC-V Instruction Set Manual, Volume II: Privileged Architecture, for `mstatus`, `mie`, `mip`, `mepc`, `mcause`, `mtvec` and `mret`, and the RISC-V Platform-Level Interrupt Controller Specification for priorities, thresholds and claim/complete.
- MIPS32 Architecture for Programmers, Volume III: The MIPS32 Privileged Resource Architecture, for Status, Cause, EPC, `eret`, `ei`/`di`, vectored and external-controller interrupt modes and shadow register sets.
- Intel, 8259A Programmable Interrupt Controller data sheet; ISO 11898-1 for CAN arbitration; NXP UM10204, the I²C-bus specification.
