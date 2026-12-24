---
title: "Data-Oriented Attacks and Information Leaks: When Control Flow Stays Legal"
slug: "data-oriented-attacks-and-information-leaks"
date: "2026-12-24"
updated: "2026-12-24"
description: "Some memory-corruption attacks change only data, such as a login flag, a user ID or a pointer the program later follows, so every jump stays legal. This chapter builds them up from one flipped flag to data-oriented programming, shows how information leaks undo randomisation, and compares the defences that look at data."
tags: [hardware-security, memory-safety, non-control-data, data-oriented-programming, information-leak, aslr, data-flow-integrity, risc-v]
series: "Hardware Security"
series_order: 60
teaches: [hws-non-control-data-attacks, hws-data-oriented-programming-concept, hws-information-leak-role]
mentions: [hws-code-reuse-concept]
prerequisites: [code-reuse-attacks-and-their-defences]
merged_from: []
---

The [previous chapter](/code-reuse-attacks-and-their-defences) followed attacks that overwrite a return address or a function pointer and send the program into code it already contains. Those attacks leave a mark in the control flow: a return lands somewhere no call came from, or an indirect call reaches a function it never reaches in a correct run. [Control-flow integrity](/control-flow-integrity-principles), the subject of the next chapter, checks for exactly that mark.

This chapter is about attacks that leave no such mark. They overwrite data that the program only reads and compares: a login flag, a user ID, a path in a configuration, a pointer the program later follows. Every jump the program takes is one it also takes in some correct run, so a defence that watches jumps sees nothing wrong. The chapter covers single overwrites of security-critical data, data-oriented programming, which chains many small overwrites into a computation, and information leaks, which read memory and give the attacker the addresses and secrets other attacks need. The experiments use two small C programs under `qemu-riscv64`, the user-mode emulator for 64-bit RISC-V Linux, and a Python model of a server loop.

**Prerequisites:** [code-reuse attacks](/code-reuse-attacks-and-their-defences) for gadgets and why W^X is not enough; [the Eternal War model](/memory-safety-errors-on-riscv#eternal-war) for the steps from a memory bug to an attack.

## Control data and non-control data {#two-kinds}

From the attacker's point of view, a program's memory holds two kinds of values. **Control data** are values that the processor loads into the program counter at some point: saved return addresses, function pointers, and the entries of jump tables and of the tables that calls into shared libraries go through. **Non-control data** are everything else: integers, flags, lengths, strings, and pointers to data. On RISC-V the line is visible in the instructions. A value is control data if it ends up as the target of `jalr`, the instruction behind every return and indirect call. It is non-control data if it only ever reaches loads, stores, arithmetic and the comparisons of conditional branches.

> [!DEFINITION] Non-control-data attack
> A **non-control-data attack** corrupts or reads only non-control data and leaves every return address and code pointer intact. Chen and colleagues introduced the term in 2005. A single overwrite of one variable, such as a flag or a user ID, is also called **direct data manipulation**, the name used in Brohet and Regazzoni's survey of memory-corruption defences for RISC-V. Authors differ on the boundaries; in this chapter, **data-oriented attack** and non-control-data attack both name the whole class, which includes direct data manipulation and the chained form of the [data-oriented programming section](#dop).

Figure 1 puts the two outcomes side by side. In both halves a copy runs past the end of a 16-byte buffer. At the top, the next word in memory is a saved return address, and the function's `ret` jumps to an address the attacker chose. That jump is not an edge of the program's [**control-flow graph**](/code-reuse-attacks-and-their-defences#three-ways) (CFG), the graph whose nodes are blocks of code and whose edges are the jumps the program may make, so a defence that knows the CFG can catch it. At the bottom, the next word is a flag. The program later tests the flag with an ordinary branch and takes the side that opens the door. That edge is in the CFG, because a user who logs in correctly takes it too.

![Two panels. Top: a copy runs past a 16-byte buffer into the saved return address; the return then jumps to an address the attacker chose, an edge that is not in the control-flow graph, so control-flow integrity can catch it. Bottom: the copy runs past a 16-byte buffer into a flag; the program later tests the flag with an ordinary branch and takes the side that opens the door, an edge that is in the graph, so control-flow integrity sees nothing wrong.](figures/two-kinds.svg)

*Figure 1. The same overflow, aimed at control data (top) and at non-control data (bottom).*

The [Eternal War model](/memory-safety-errors-on-riscv#eternal-war) shows the same fork. Its six steps run from a pointer going out of bounds to the attacker's goal. At step 3 the attacker modifies something, and the paths separate there: a control-flow hijack goes on to use a corrupted code pointer, a data-only attack goes on to use a corrupted data variable, and an information leak leaves the chain right after step 3 by sending data out. The model names the defences on the data path: data-space randomisation against modifying the variable and data-flow integrity against using it. Canaries, [W^X](/memory-safety-errors-on-riscv#wx) and CFI all sit on the control-flow path.

<Quiz id="q1" />

## Four kinds of data worth corrupting {#chen}

Non-control-data attacks were known in principle long before 2005, and they were widely believed to be rare in practice. Overwriting a return address works the same way in every program, while a data attack has to understand what one particular program does with one particular variable. Chen, Xu, Sezer, Gauriar and Iyer set out to test that belief (USENIX Security 2005). Their threat model is a remote attacker who can send requests to a network server with a known memory-corruption bug, such as a buffer overflow, a format-string bug or an integer overflow, while the defences in place protect control data. For each server they took a bug whose published exploits overwrote a return address or a function pointer, and they built a second attack that touched no control data. Each of these attacks gave the same result as the control-data attack on the same bug, usually a root shell.

| Server | Bug | Data overwritten | Kind |
|---|---|---|---|
| WU-FTPD | format string | the cached user ID `pw->pw_uid` | user identity |
| Null HTTPD | heap overflow | the CGI directory path | configuration |
| NetKit Telnetd | heap overflow | the login program's name | configuration |
| GHTTPD | stack overflow | a saved copy of the URL pointer | user input |
| SSH server | integer overflow | the flag `authenticated` | decision-making |

In WU-FTPD, the server runs as the logged-in user but briefly switches to root for a few privileged operations, and switches back by calling `seteuid(pw->pw_uid)`. The format-string bug, reachable only after login, writes 0 into `pw->pw_uid`. The next time the server drops its privileges, it sets its effective user ID to 0, which is root, and the attacker replaces the password file through ordinary FTP commands. In Null HTTPD, the overflow rewrites the configured directory of permitted programs, `/usr/local/httpd/cgi-bin`, into `/bin`, so a request for `/cgi-bin/sh` runs the shell. In Telnetd, it rewrites the login program `/bin/login` into `/bin/sh`.

In the SSH server, the function `do_authentication` loops until a local flag `authenticated` becomes true, reading one packet per iteration. The integer overflow sits in the code that reads a packet and lets a packet write anywhere in memory. The attack writes a non-zero value into `authenticated` while the password check fails, and the loop exits into the code that starts the user's shell.

GHTTPD shows a subtler variant. The server checks that the requested URL contains no `/..`, which would leave the directory of permitted programs, and only then logs the request. The overflow in the logging function changes a saved register that holds the pointer to the URL, so after the check the pointer refers to a different string that does contain `/..`. The check was correct when it ran, and the data changed before use: a time-of-check-to-time-of-use attack carried out through memory corruption.

The paper also asked which defences of the time would notice. W^X has nothing to stop, because no injected code runs. Defences that check only control data see a legal program counter throughout. Intrusion detectors that model a program by its system calls see the calls of a normal run; the SSH attack makes no unusual call at all. Stack canaries stop stack overflows only when the target lies beyond the canary, and GHTTPD's saved register sat in the same frame as the buffer, between the buffer and the canary.

Chen and colleagues also report what made the attacks hard to build. The first obstacle is knowledge: each attack needed an understanding of one server's logic, such as how WU-FTPD raises and drops privileges. The second is the **lifetime** of the data. A corrupted value matters only if the program reads it after the overwrite and before it assigns the variable again. Most candidate variables were ruled out because the bug ran before the variable was set or after its last use. This suggests a cheap hardening rule: keep security-critical values short-lived. In the SSH loop, setting `authenticated = 0` again right after the vulnerable read discards whatever the overflow wrote before the loop tests it.

<Quiz id="q2" />

## A flag one byte past a buffer {#toy}

The chapter's toy firmware is a door controller with a serial console. It reads one command per line into a 16-byte buffer: `pin 4711` logs in, and `open` opens the door if the user has logged in. The buffer and the flag that records the login sit side by side in one structure, as state often does in small firmware, and as `admin` sat beside `name` in [the memory-safety chapter](/memory-safety-errors-on-riscv#spatial-temporal).

```c title="console.c"
#include <stdio.h>
#include <string.h>

struct console {
    char line[16];          /* one command from the serial port */
    int authenticated;      /* set only by the right PIN */
};

static struct console con;  /* zero at start: not authenticated */

int main(void)
{
    while (scanf(" %[^\n]", con.line) == 1) {     /* bug: no width */
        if (strcmp(con.line, "pin 4711") == 0)
            con.authenticated = 1;
        else if (strncmp(con.line, "pin ", 4) == 0)
            puts("wrong pin");
        else if (strcmp(con.line, "open") == 0)
            puts(con.authenticated ? "door opened" : "denied");
        else
            printf("unknown command, %zu characters\n", strlen(con.line));
    }
    return 0;
}
```

The bug is the conversion `%[^\n]` without a width: `scanf` stores every character up to the end of the line, however many there are, and then a terminating zero. The line occupies bytes 0 to 15 of the structure and the `int` flag bytes 16 to 19, 20 bytes in all, as a small program that prints `offsetof` and `sizeof` confirms for this compiler. RISC-V Linux stores data little-endian, so byte 16 is the lowest byte of the flag.

Three sessions show the difference. The honest user types `open`, `pin 4711` and `open`. The attacker does not know the PIN and types a 17-character line, `pin` and a space followed by thirteen zeros, and then `open`. A second build, `console_fixed`, changes only the conversion to `%15[^\n]`, which stores at most 15 characters and the zero.

```text output-of="console_runs"
$ qemu-riscv64 ./console < honest.txt
denied
door opened
$ qemu-riscv64 ./console < long.txt
wrong pin
door opened
$ qemu-riscv64 ./console_fixed < long.txt
wrong pin
unknown command, 2 characters
denied
```

The over-long line is a wrong PIN, and the program says so. But `scanf` stored the line's 17th character, the digit 0 with code 0x30, in byte 16, and the terminating zero in byte 17 (Figure 2). The flag became 48, which C treats as true, and the next `open` command opened the door. The fixed build stores the first 15 characters, rejects them as a wrong PIN, reads the remaining two zeros as a separate command, and keeps the door shut.

![Twenty byte cells in two rows of ten. Bytes 0 to 15 are line, bytes 16 to 19 are authenticated. The line pin followed by thirteen zeros fills bytes 0 to 16; its terminating zero goes to byte 17. Byte 16, the lowest byte of authenticated, now holds the digit 0, code 0x30, so the flag reads 48.](figures/console.svg)

*Figure 2. The console structure after the attacker's line. The two bytes outlined in red are the ones written past the end of the buffer.*

Three details of this run hold beyond the toy. First, the attack needed no address. The flag lies at a fixed distance from the buffer inside one structure, so address randomisation, which moves whole regions, changes nothing. Second, every branch the program took is one that an honest session also takes: the test for a wrong PIN, then the true side of `con.authenticated ? ...`. A CFI policy built from this program's exact CFG accepts the whole run. Third, the write never leaves the structure. A monitor that knows only where allocations begin and end, as [a heap monitor](/memory-safety-errors-on-riscv#spatial-temporal) does, sees an access inside a live object and has nothing to report.

> [!DEEPER] Going deeper: the same bug can log a user out
> A line of exactly 16 characters fills `line` and puts only its terminating zero into byte 16. If an honest user has logged in, the flag is 1, its lowest byte becomes 0 and the user is silently logged out. Data corruption does not always grant something; it can just as well deny service. The C standard makes every write past `line` undefined behaviour, and the compiler owes the program nothing once one happens. The results above are what this compiler did at `-O0`, where it stores each byte where the layout puts it; at higher optimisation the same source might behave differently, and it would be just as wrong.

<Quiz id="q3" />

## Data-oriented programming {#dop}

A single overwrite has a single effect, and it needs a variable that happens to matter, such as a flag or a user ID, which made non-control-data attacks look limited. Hu, Shinde, Adrian, Chua, Saxena and Liang answered it in 2016 (IEEE Symposium on Security and Privacy). They showed that one memory error can make a program carry out a computation of the attacker's choosing without a single illegal jump, and called the technique **data-oriented programming** (DOP).

The idea mirrors [return-oriented programming](/code-reuse-attacks-and-their-defences#rop). A **data-oriented gadget** is a short piece of the program's own code that performs one simple operation on memory through pointers the attacker can influence: an assignment `*p = *q`, an addition `*p += *q`, a load through two pointers. A **gadget dispatcher**, the counterpart of the [dispatcher gadget in JOP](/code-reuse-attacks-and-their-defences#jop), is a loop whose body contains such gadgets and whose iterations the attacker can keep going, typically a server's request loop. If the memory error lets each iteration overwrite the pointers that the gadgets use, each iteration performs one operation of the attacker's choosing, and the loop strings the operations together. The gadgets run in their normal order along normal paths; only the addresses they work on change. ROP gadgets differ in two ways: they may start anywhere, even in the middle of an instruction on x86, and they are chained through corrupted return addresses, which is exactly what CFI forbids.

Hu and colleagues' running example, modelled on an FTP server, is a loop of a few lines. Each request is read into a buffer without a length check, and the variables after the buffer are pointers named `type`, `size` and `srv`. If the request's type is `STREAM`, the loop executes `*size = *(srv->cur_max)`, a load through two pointers. Otherwise it executes `srv->typ = *type` and `srv->total += *size`, an assignment and an addition. With these three gadgets and the loop as dispatcher, repeated requests make the server walk a linked list and add a constant to every element, a function the server's code does not contain.

The chapter's Python model reproduces that loop over a memory of 64 words, in which a pointer is simply an index. It also reproduces the paper's first end-to-end attack in miniature. A secret sits at a random address chosen at every boot, and the only way to it is a chain of pointers: a root pointer at the fixed address 2 points to a word at a random address, which points to another, which points to the secret. The attacker's requests contain fixed addresses only: the root's, a zero word's, the buffer's own, and that of a reply word the server sends back when the connection closes. In the loop body below, `go` records each control-flow edge the loop takes, `ptr` reads one of the three pointer variables, and `BUF`, `TYPE`, `SIZE` and `SRV` are their fixed addresses; the attacker's five requests follow it:

```python id="dop-core"
    for req in requests:
        go('read')
        for i, w in enumerate(req[:limit]):   # the bug: no length check (limit=None)
            mem[BUF + i] = w
        go('none?')
        if mem[ptr(TYPE)] == NONE:
            go('exit')
            break
        go('stream?')
        if mem[ptr(TYPE)] == STREAM:                       # *size = *(srv->cur_max)
            go('deref')
            mem[ptr(SIZE)] = mem[mem[ptr(SRV)]]
        else:                                              # srv->typ = *type;
            go('assign')                                   # srv->total += *size;
            mem[ptr(SRV) + 2] = mem[ptr(TYPE)]
            mem[ptr(SRV) + 1] += mem[ptr(SIZE)]
        go('top')
    return edges


NORMAL = [[2, 30], [STREAM, 500], [2, 12], [NONE]]
ATTACK = [[0, 0, 0, 0, ROOT, ZERO, OUT - 2]] \
    + [[STREAM, 0, 0, 0, BUF, OUT, OUT]] * 3 + [[NONE, 0, 0, 0, BUF, ZERO, 48]]
```

Each request is a list of words. The first four fill the buffer; the next three, when present, overwrite `type`, `size` and `srv`. The first attack request runs the assignment gadget with `type` pointing at the root and `srv->typ` placed on the reply word, which receives the root's value, a randomised address the attacker never sees. Each of the next three requests puts the type code `STREAM` in the buffer and points `type` at it, and points both `srv` and `size` at the reply word. The load gadget then executes `reply = *reply` and follows one link of the chain. The last request restores the pointers and ends the loop normally. The model runs a normal session first, then the same attack against two boots with different layouts:

```text output-of="dop_model"
normal session: total 42, 8 distinct edges
boot 1: chain 2 -> 12 -> 26 -> 35, reply 7351, 23 edges, 0 outside the CFG
boot 2: chain 2 -> 35 -> 9 -> 10, reply 7351, 23 edges, 0 outside the CFG
bounds-checked copy: reply 0
data-flow check: stopped in round 1, word 44 last written by the copy, allowed: init
```

The two boots placed the chain differently, and the same requests returned the secret, 7351, both times. All 23 control-flow edges the attack took are edges of the loop's CFG, and the normal session uses all 8 of them. Address randomisation did not help, because the attacker never needed a randomised address: the program's own load gadget followed the randomised pointers inside the process. Figure 3 traces boot 1. The last two lines of the output show two defences that do stop the attack; the [defences section](#defences) explains them.

![Top: the server loop as a flow chart. Read a request, the copy also overwrites type, size and srv. If the type is NONE the loop exits; if it is STREAM the load gadget runs, size gets the value at the address stored at srv; otherwise the assignment and addition gadgets run; both return to the top. Bottom: boot 1 of the model. The root at address 2 points to 12, which points to 26, which points to 35, which holds 7351. The reply word holds 12 after request 1, then 26, 35 and finally 7351.](figures/dop.svg)

*Figure 3. The dispatcher loop (top) and the pointer walk it performs for the attacker in boot 1 (bottom).*

<details><summary>Full program</summary>

```python title="dop_model.py"
"""A toy server loop with one overflow, modelled in Python (seeded, deterministic).

Memory is a list of 64 words and a pointer is an index into it. The loop is the
FTP-style example of Hu et al. (2016) in miniature: each request is copied into
buf[4] without a length check, and the words after buf are the loop's own
pointer variables type, size and srv. The program runs a normal session, then
the same five attacker requests against two boots with different layouts, then
the bounds-checked copy, then a data-flow check.
"""
import random

NONE, STREAM = 0, 1                       # request type codes
BUF, TYPE, SIZE, SRV = 40, 44, 45, 46     # buf[4], then the three pointers
ROOT, ZERO, OUT = 2, 3, 60                # fixed: chain root, a zero word, reply word
SECRET = 7351
CFG = {('top', 'read'), ('read', 'none?'), ('none?', 'exit'), ('none?', 'stream?'),
       ('stream?', 'deref'), ('stream?', 'assign'), ('deref', 'top'), ('assign', 'top')}


def boot(seed):
    """Fresh memory; the key and the two pointers to it sit at random places."""
    rng = random.Random(seed)
    mem = [0] * 64
    a, b, key = rng.sample(range(8, 36), 3)
    mem[ROOT], mem[a], mem[b], mem[key] = a, b, key, SECRET
    mem[48], mem[52] = 52, 100            # server struct at 48: cur_max -> 52 (max 100)
    mem[TYPE], mem[SIZE], mem[SRV] = BUF, BUF + 1, 48
    return mem, (a, b, key)


def serve(mem, requests, limit=None, dfi=False):
    edges, at = [], ['top']
    writer = {TYPE: 'init', SIZE: 'init', SRV: 'init'}

    def go(node):
        edges.append((at[0], node))
        at[0] = node

    def ptr(slot):                        # read one of the three pointer variables
        if dfi and writer[slot] != 'init':
            raise RuntimeError(f'word {slot} last written by the copy, allowed: init')
        return mem[slot]

    for req in requests:
        go('read')
        for i, w in enumerate(req[:limit]):   # the bug: no length check (limit=None)
            mem[BUF + i] = w
            writer[BUF + i] = 'copy'
        go('none?')
        if mem[ptr(TYPE)] == NONE:
            go('exit')
            break
        go('stream?')
        if mem[ptr(TYPE)] == STREAM:                       # *size = *(srv->cur_max)
            go('deref')
            mem[ptr(SIZE)] = mem[mem[ptr(SRV)]]
        else:                                              # srv->typ = *type;
            go('assign')                                   # srv->total += *size;
            mem[ptr(SRV) + 2] = mem[ptr(TYPE)]
            mem[ptr(SRV) + 1] += mem[ptr(SIZE)]
        go('top')
    return edges


NORMAL = [[2, 30], [STREAM, 500], [2, 12], [NONE]]
ATTACK = [[0, 0, 0, 0, ROOT, ZERO, OUT - 2]] \
    + [[STREAM, 0, 0, 0, BUF, OUT, OUT]] * 3 + [[NONE, 0, 0, 0, BUF, ZERO, 48]]

mem, _ = boot(0)
normal = serve(mem, NORMAL)
print(f'normal session: total {mem[49]}, {len(set(normal))} distinct edges')
for seed in (1, 2):
    mem, (a, b, key) = boot(seed)
    edges = serve(mem, ATTACK)
    bad = sum(e not in CFG for e in edges)
    print(f'boot {seed}: chain {ROOT} -> {a} -> {b} -> {key}, reply {mem[OUT]}, '
          f'{len(edges)} edges, {bad} outside the CFG')
mem, _ = boot(1)
serve(mem, ATTACK, limit=4)
print(f'bounds-checked copy: reply {mem[OUT]}')
mem, _ = boot(1)
try:
    serve(mem, ATTACK, dfi=True)
except RuntimeError as err:
    print(f'data-flow check: stopped in round 1, {err}')
```

</details>

The real programs give larger numbers. In nine x86 Linux programs, Hu and colleagues found 7518 data-oriented gadgets and 5052 gadget dispatchers. In 8 of the 9 the gadgets sufficed to simulate arbitrary computation, and for 2 they confirmed that Turing-complete attacks can be built. Their three end-to-end attacks all worked with ASLR and W^X enabled. The first read the private key of the ProFTPD server through a chain of 8 pointers, 7 of them at randomised addresses, without sending a single address over the network. The second ran a small bot inside the server, driven by more than 700 requests. The third changed the permissions of read-only memory pages, which matters because several CFI designs keep their tables in such pages and trust that they cannot change.

<Quiz id="q4" />

## Information leaks {#leaks}

The attacks so far write memory. An **information leak** reads memory that the program did not mean to reveal and lets it reach the attacker: an over-read past the end of a buffer, bytes of a buffer that were never cleared and still hold old data, a format string that prints words from the stack, or a read through a dangling pointer. A leak corrupts nothing. That is why the Eternal War model lets it leave the chain after step 3, and why defences that watch writes or jumps never notice it.

The toy firmware has a radio module with an echo command for testing the link. A request carries a length and a word; the firmware copies the word into a 16-byte reply buffer and sends back as many bytes of the buffer as the length asks for. The session key is stored in the next 16 bytes.

```c title="leak.c"
#include <stdio.h>
#include <string.h>

struct radio {
    char reply[16];             /* outgoing message */
    unsigned char key[16];      /* session key, never meant to leave */
};

static struct radio r = { "", { 0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
                                0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff } };

int main(void)
{
    unsigned len;
    char text[16];
    while (scanf("%u %15s", &len, text) == 2) {   /* "echo": a length, a word */
        strcpy(r.reply, text);
        for (unsigned i = 0; i < len; i++)          /* bug: trusts len */
            printf("%02x%s", (unsigned char)r.reply[i],
                   i % 16 == 15 || i + 1 == len ? "\n" : " ");
    }
    return 0;
}
```

Given the two requests `5 hello` and `32 hi`, it prints, in hexadecimal:

```text output-of="leak"
68 65 6c 6c 6f
68 69 00 6c 6f 00 00 00 00 00 00 00 00 00 00 00
00 11 22 33 44 55 66 77 88 99 aa bb cc dd ee ff
```

The first request asks for 5 bytes and gets the 5 letters of `hello`. The second sends the 2-letter word `hi` but asks for 32 bytes. The reply holds `h`, `i` and the terminating zero, then `lo` left over from `hello`, then zeros, and its second half is the whole session key. Nothing was written out of bounds and nothing crashed, so a canary, W^X and CFI had nothing to detect. The fix is one comparison: send at most `strlen(text)` bytes, or reject a request whose length is larger.

The same shape caused Heartbleed, disclosed in 2014. In the TLS heartbeat extension, a peer sends a message carrying a payload and a 16-bit field `payload_length`, and the other side echoes the payload back. The protocol says that a message whose `payload_length` is too large must be discarded. OpenSSL did not check, and copied `payload_length` bytes into its response, so a request with a short payload and a length near $2^{16} - 1 = 65535$ returned that many bytes of whatever lay after the request in the server's memory. The vulnerability record notes that private keys were read this way.

Leaks matter for a second reason. Many defences depend on a secret kept in memory: ASLR on where each region starts, a [stack canary](/memory-safety-errors-on-riscv#canary) on its value, pointer encryption on its key. Strackx and colleagues called this the memory secrecy assumption (EuroSec 2009) and showed that buffer over-reads and format-string bugs break it. Figure 4 shows the arithmetic for ASLR with friendly numbers. A library is loaded at a random page-aligned base that the attacker does not know. A leak returns one pointer into the library, 0x2d1a10, and the attacker knows from the library file that this pointer lies 0xda10 bytes after the library's start. The base is then

$$
\mathtt{0x2d1a10} - \mathtt{0xda10} = \mathtt{0x2c4000},
$$

and every function in the library sits at that base plus its offset in the file. One leaked pointer cancels the randomisation of its whole region.

![Top: the radio structure, a 16-byte reply followed by the 16-byte key. The request asks for 32 bytes, so the reply sent back covers the reply and the whole key. Bottom: a library loaded at an unknown base. A leaked pointer, 0x2d1a10, minus its known offset in the library file, 0xda10, gives the base 0x2c4000; every other address in the library is that base plus its offset.](figures/leak.svg)

*Figure 4. An over-read sends the key (top); one leaked pointer and one subtraction give the library's base (bottom).*

Without a leak the attacker has to guess. The [previous chapter](/code-reuse-attacks-and-their-defences#defence-ladder) worked out what guessing costs against the 16 bits of randomness that Shacham and colleagues (ACM CCS 2004) found in 32-bit Linux with PaX ASLR: tens of thousands of expected tries, and 216 seconds on average for their attack against Apache. A leak replaces those tens of thousands of crashes with one request; [ASLR on 64-bit RISC-V Linux](/memory-safety-errors-on-riscv#aslr) has more randomness but the same weakness.

Finer randomisation, which shuffles code inside a program so that one leaked pointer reveals only its own neighbourhood, does not end the story either. Snow and colleagues (IEEE Symposium on Security and Privacy 2013), already met in the [previous chapter](/code-reuse-attacks-and-their-defences#defence-ladder), used a leak that can be triggered again and again to read code pages at run time, follow the pointers found in them to further pages, and pick code-reuse gadgets out of what they had read, all after the randomisation was done. Their just-in-time code reuse showed that randomisation is only as strong as the program's ability to keep its memory unread.

<Quiz id="q5" />

## Defences that look at data {#defences}

A data-oriented attack keeps the control flow legal, so the defences that work against it look at memory accesses and data. Figure 5 maps the main families against four attacks: a control-flow hijack, the toy's flipped flag, data-oriented programming and an over-read leak.

![A grid with seven defences as rows and four attacks as columns: a control-flow hijack, the flipped flag of the toy, data-oriented programming, and an over-read leak. W^X: hijack partly, flag no, DOP no, leak no. ASLR: hijack partly, flag no, DOP partly, leak no. CFI: hijack stops, flag no, DOP no, leak no. DIFT: hijack stops, flag no, DOP stops, leak no. DFI: hijack stops, flag partly, DOP stops, leak partly. CHERI bounds: hijack stops, flag partly, DOP partly, leak partly. Bounds checks: hijack stops, flag stops, DOP stops, leak stops.](figures/defences.svg)

*Figure 5. Which defence stops which attack. "Partly" means that it stops the attack only in some forms or designs, as the text explains.*

**Bounds checking and memory-safe languages** remove the bug itself, which is why they stop all four. In the toy, the bounded conversion `%15[^\n]` is enough, and in the model, copying at most four words leaves the pointers alone and the reply empty. In general, a language such as Rust checks every array index and does not let a pointer outlive its object. Hu and colleagues note that complete memory safety for C would prevent every DOP attack, and that the complete scheme they cite, SoftBound with CETS, slowed programs down by 116% on average. Rewriting firmware in a memory-safe language costs engineering effort instead of run time.

**Capabilities.** On a CHERI processor every pointer carries the bounds of the object it was derived from, and the hardware traps the first access outside them ([CHERI bounds](/cheri-capabilities#bounds)). An overflow from one object into another, or an over-read past the end of an allocation as in Heartbleed, stops at the first byte. The toy is harder, because the line and the flag are two fields of one structure and a capability's bounds cover the whole allocation by default. CHERI C can narrow the bounds of a pointer taken to a field, so that `con.line` covers exactly its 16 bytes, but this sub-object mode is off by default, because some C code computes a pointer to a structure from a pointer to one of its fields. The simplest fix for the toy is to give the flag an object of its own.

**Data-flow integrity** (DFI), introduced by Castro, Costa and Harris (OSDI 2006), compiles the program with a table of which instructions may write each piece of data, and at run time checks every read against the instruction that last wrote the location. In the toy, the only writes allowed to reach a read of `authenticated` are its initial zero and `con.authenticated = 1`. The value the read finds was written by `scanf`, so the check fails before the door opens. This needs an analysis that tells the fields of a structure apart. Castro and colleagues' prototype did not, and they name a buffer overflowing into a field of the same structure as a case it can miss. The model's last line is the same check: the read of the pointer `type` finds that the copy in the request handler wrote it, while only its initialisation may, and the attack stops in its first round. DFI also catches control-data attacks, because a return address may be written only by the call that saved it. Castro and colleagues' prototype detected the Null HTTPD configuration overwrite at its first use and stopped the SSH attack, at an average slowdown of 44% to 103% on the SPEC CPU 2000 benchmarks. Leaks are a partial case. With the same field-sensitive analysis, a read that runs past `r.reply` into `r.key` finds bytes written by the key's initialisation and fails, but the stale `lo` inside the buffer was written by the same copy that fills the buffer, and passes. The [data-flow integrity chapter](/data-flow-integrity) develops the analysis and the hardware designs that cut the cost.

**Dynamic information flow tracking** (DIFT) tags every value that comes from input and follows the tags through copies and arithmetic. The design of Suh, Lee, Zhang and Devadas (ASPLOS 2004) traps when a tagged value is used as an instruction, a jump target or a store address. That stops a control-flow hijack, and it stops the model's attack, whose corrupted pointers are tagged and used as store addresses. It misses the toy's flag. The flag is tagged after the overflow, but the program only tests it with a branch, and branches neither propagate tags nor trap. A leak is outside the policy altogether. [Information-flow tracking](/dynamic-information-flow-tracking#policies) covers the policies and their costs.

**Randomising data.** ASLR moves whole regions, so it cannot stop an overwrite of a neighbouring field, and it slows DOP only where the gadgets need randomised addresses. Data-space randomisation, proposed by Bhatkar and Sekar (DIMVA 2008), stores each data object XORed with its own random mask, so a value written by an overflow from a different object decodes to an unpredictable value. Hu and colleagues list fine-grained data randomisation as a possible defence against DOP, at a high cost because all data must be masked and unmasked.

**Shorter lifetimes and separation.** Chen and colleagues' lifetime rule (reset `authenticated` right after the vulnerable read) and read-only configuration both shrink the window in which a corrupted value is used. On a microcontroller, a flag that matters can live in a memory region that only machine mode may write, enforced by [PMP](/pmp-as-a-security-boundary); an overflow in user-mode code then faults instead of writing it. This protects the few variables that someone thought to separate. DOP needs only ordinary pointers, which are far too many to separate one by one.

<Quiz id="q6" />

<Quiz id="q7" />

## Exercise: a longer line {#exercise}

Suppose the firmware's buffer grows to `char line[24]` and the flag becomes an `unsigned char` placed right after it. (1) What is the shortest line that changes the flag from 0, and what does the flag hold if that line is `pin` and a space followed by zeros? (2) An honest user has logged in, so the flag is 1, and then types a command of exactly 24 characters. What happens?

> [!SOLUTION] Show solution
> 1. An `unsigned char` needs no alignment, so the flag sits at byte 24, right after the 24 bytes of `line`.
> 2. A line of $L$ characters writes bytes 0 to $L - 1$ and puts the terminating zero in byte $L$. A non-zero byte reaches byte 24 only if $L - 1 \ge 24$, so the shortest such line has
>
>    $$
>    L = 24 + 1 = 25 \text{ characters.}
>    $$
>
> 3. That line is `pin` and a space followed by 21 zeros. Its 25th character, the digit 0 with code 0x30, lands in the flag, which then holds 48.
> 4. A 24-character command puts its terminating zero in byte 24, so the flag drops from 1 to 0. The user is logged out and the next `open` is denied, a denial of service through the same bug.

The defence these attacks walk around is the subject of the next chapter. [Control-flow integrity](/control-flow-integrity-principles) builds the CFG that every attack in this chapter respected and enforces it on every jump; reading it with the console and the DOP model in mind shows both what it guarantees and where its guarantee ends.

## Sources {#sources}

- S. Chen, J. Xu, E. C. Sezer, P. Gauriar and R. K. Iyer, "Non-Control-Data Attacks Are Realistic Threats", USENIX Security Symposium, 2005.
- H. Hu, S. Shinde, S. Adrian, Z. L. Chua, P. Saxena and Z. Liang, "Data-Oriented Programming: On the Expressiveness of Non-control Data Attacks", IEEE Symposium on Security and Privacy, 2016.
- M. Brohet and F. Regazzoni, "A Survey on Thwarting Memory Corruption in RISC-V", ACM Computing Surveys, 2023.
- L. Szekeres, M. Payer, T. Wei and D. Song, "SoK: Eternal War in Memory", IEEE Symposium on Security and Privacy, 2013.
- R. Seggelmann, M. Tuexen and M. Williams, "Transport Layer Security (TLS) and Datagram Transport Layer Security (DTLS) Heartbeat Extension", RFC 6520, 2012.
- R. Strackx, Y. Younan, P. Philippaerts, F. Piessens, S. Lachmund and T. Walter, "Breaking the Memory Secrecy Assumption", European Workshop on System Security, 2009.
- H. Shacham, M. Page, B. Pfaff, E.-J. Goh, N. Modadugu and D. Boneh, "On the Effectiveness of Address-Space Randomization", ACM CCS, 2004.
- K. Z. Snow, F. Monrose, L. Davi, A. Dmitrienko, C. Liebchen and A.-R. Sadeghi, "Just-In-Time Code Reuse: On the Effectiveness of Fine-Grained Address Space Layout Randomization", IEEE Symposium on Security and Privacy, 2013.
- M. Castro, M. Costa and T. Harris, "Securing Software by Enforcing Data-flow Integrity", OSDI, 2006.
- G. E. Suh, J. W. Lee, D. Zhang and S. Devadas, "Secure Program Execution via Dynamic Information Flow Tracking", ASPLOS, 2004.
- R. N. M. Watson et al., "CHERI C/C++ Programming Guide", University of Cambridge technical report, 2020.
- S. Bhatkar and R. Sekar, "Data Space Randomization", DIMVA, 2008.
