---
title: "Viruses, Worms and Network Threats"
slug: "viruses-worms-and-network-threats"
date: "2026-12-13"
updated: "2026-12-13"
description: "How malicious programs copy themselves and how attacks travel over the network: file, boot, macro, stealth, encrypted and polymorphic viruses, the Morris worm, sniffing, spoofing, replay, man in the middle, session hijacking, SYN floods, DDoS and port scanning."
tags: [operating-systems, security, malware, viruses, worms, network-attacks, denial-of-service]
series: "Operating Systems"
series_order: 54
teaches: [viruses-worms, network-threats]
mentions: [trojan-horse, logic-bomb, rootkit, polymorphic-virus, morris-worm, buffer-overflow, masquerading, replay-attack, man-in-the-middle, session-hijacking, syn-flood, syn-cookies, ddos, port-scanning]
prerequisites: [the-security-problem-and-program-threats]
merged_from: []
---

[The Security Problem](/the-security-problem-and-program-threats) classified breaches, met malware that waits for a user to run it, such as the [trojan horse](/the-security-problem-and-program-threats#trojan-horse), and followed one unchecked copy in C from a stack buffer to a takeover. This chapter turns to programs that copy themselves and to attacks that travel over the network. A virus hides inside other programs, while a worm spreads on its own; in 1988 one worm used that same stack overflow to reach machines across the Internet. On the network, the attacker uses the methods listed in [How attackers get in](/the-security-problem-and-program-threats#attack-methods): pretending to be someone else, replaying or changing a captured message, sitting in the middle of a conversation, or taking over a connection after the login. Each is drawn here as a timeline, followed by denial of service and port scanning.

**Prerequisites:** [The Security Problem](/the-security-problem-and-program-threats) for breach types, the trojan horse and the stack buffer overflow.

## Viruses and worms {#viruses-worms}

Three kinds of malicious program differ in whether they need a host, whether they copy themselves, and how they spread. A trojan horse is a whole program that users install themselves. A virus is a piece of code inside a legitimate program, its host, and spreads through files, e-mail and downloads. A worm is a standalone program that copies itself as new processes and spreads over the network on its own.

| | Host? | Copies itself? | Spreads by |
|:--|:--|:--|:--|
| Trojan | none | no | users installing it |
| Virus | a program | into programs | files, e-mail |
| Worm | none | as processes | the network |

In the textbook's definition, a **virus** is self-replicating and designed to infect other programs; it can modify or destroy files and crash systems. It usually arrives by spam or phishing e-mail. The user opens an attachment, and a **virus dropper** runs, often itself a trojan horse that the user runs for some other reason. The dropper installs the virus, which starts infecting other programs. Each virus is written for one architecture, one operating system and often one application, which is why viruses are mostly a PC problem: multiuser systems such as Unix stop ordinary users from writing to the system's program files and protect the rest of the system as well.

<Quiz id="q1" />

### Kinds of virus {#virus-kinds}

A **file virus** appends its code to the end of a program file and changes the program's start, its entry point in the file header, so that execution begins with the virus. After doing its work it jumps to the original start, and the program behaves as before, so nobody notices. It is called **parasitic** because it has no file of its own and its host stays alive.

![Two program files side by side. Left, the clean file: a header whose entry point arrow goes to the start of the program code. Right, the infected file: the same header, now with its entry point arrow going to virus code appended after the program code, and a second arrow from the end of the virus code back to the original start of the program code.](figures/file-virus.svg)

*Figure 1. A file virus appends itself and redirects the entry point, then jumps back to the original start.*

A **boot virus** copies the real boot sector to a free block, takes its place, and runs the real one afterwards so that booting looks normal; it therefore runs before the operating system on every boot. It hides at the top of memory and lowers the memory size that the firmware reports, so the operating system never uses that area. It also points the disk interrupt handler at its own code (it hooks the interrupt), so every disk request passes through it: it can block writes to the boot sector and infect every new bootable disk, perhaps with a [logic bomb](/the-security-problem-and-program-threats#trap-doors) attached. It runs before any antivirus program and has no file, so it is also called a **memory virus**.

Most viruses are written in assembly language or C. A **macro virus** is written in a high-level language such as Visual Basic for Applications, the macro language of Microsoft Office, and lives inside a document as a macro, a small program for tasks such as automating spreadsheet calculations; it runs when the file is opened. Documents are shared more often than programs, so macro viruses spread quickly. A **source-code virus** inserts itself into source code and travels with every build. A **rootkit** was originally a back door to root on Unix; the term now means malware that infects the operating system itself, after which nothing on the system can be trusted, detection tools included.

A **stealth virus** modifies the parts of the system that could detect it. In the textbook's example the virus hooks `read`, so its code sits on the path of every read: the infected bytes come from the disk, the hook hands the scanner the original bytes, and the scanner reports the file as clean. A scanner that asks an infected system for the truth can be lied to, so scans should run from a separately booted clean system. A **multipartite** virus infects the boot sector, memory and files at once, so cleaning one part lets another reinfect it. An **armored** virus is obfuscated and compressed, and keeps its files under hidden attributes or names that are hard to view.

> [!DEEPER] Going deeper: the two places a virus hooks into a kernel
> A file virus works because an executable names its own first instruction. In xv6, [kexec](xv6:kernel/exec.c#kexec) opens the program, reads its header in the ELF format, the file format xv6's programs use, and checks the magic number that marks an ELF file. It then [walks the program headers](xv6:kernel/exec.c#L60), loading into a fresh address space only the bytes each loadable segment covers, with execute permission only where the segment's flags ask for it, and [sets the process's starting address to the header's entry field](xv6:kernel/exec.c#L136). The kernel never checks what lies at that address. So a virus that appends its code, enlarges the last loadable segment (its file and memory sizes, plus the execute flag) to cover that code, and redirects the entry field gets its code run first, as in Figure 1. Changing the entry field alone would jump to memory that was never loaded. The `read` hook of a stealth virus has a counterpart too: [syscall()](xv6:kernel/syscall.c#syscall) finds the handler for each call in [a table of function pointers](xv6:concept/syscall-table), so code that replaced the entry for `read` would sit on the path of every read. Only kernel code can write that table, which is why the same trick against a kernel needs a rootkit that already runs inside it.

### Encrypted and polymorphic viruses {#polymorphic}

A scanner keeps a **signature** for each known virus, a sequence of bytes from its code, and searches files for it. Take a toy virus body of four bytes, 41 42 43 44 in hex. An **encrypted virus** stores its body XORed with a key. XOR compares two numbers bit by bit and gives 1 where the bits differ and 0 where they agree. With key 5A:

$$
\begin{aligned}
\texttt{41} &= \texttt{0100 0001}\\
\texttt{5A} &= \texttt{0101 1010}\\
\texttt{41} \oplus \texttt{5A} &= \texttt{0001 1011} = \texttt{1B}
\end{aligned}
$$

XORing 1B with 5A again flips the same bits back and gives 41, so a decryptor only has to XOR each byte with the key once more. The program below encrypts the toy body with two keys, decrypts it again, and checks each result against the signature.

```c title="xor.c"
#include <stdio.h>
#include <string.h>

static const unsigned char body[4] = { 0x41, 0x42, 0x43, 0x44 };  /* toy body */

static void scan(const char *label, const unsigned char *b) {
    printf("%-10s %02X %02X %02X %02X  match: %s\n", label, b[0], b[1], b[2], b[3],
           memcmp(b, body, sizeof body) == 0 ? "yes" : "no");
}

int main(void) {
    const unsigned char keys[2] = { 0x5A, 0x3C };
    scan("plain", body);
    for (int k = 0; k < 2; k++) {
        unsigned char enc[4], dec[4];
        char label[16];
        for (int i = 0; i < 4; i++) enc[i] = body[i] ^ keys[k];
        for (int i = 0; i < 4; i++) dec[i] = enc[i] ^ keys[k];
        snprintf(label, sizeof label, "key %02X", keys[k]);
        scan(label, enc);
        scan("decrypted", dec);
    }
    return 0;
}
```

```text output-of="xor.c"
plain      41 42 43 44  match: yes
key 5A     1B 18 19 1E  match: no
decrypted  41 42 43 44  match: yes
key 3C     7D 7E 7F 78  match: no
decrypted  41 42 43 44  match: yes
```

Each encrypted copy looks different, and none matches the signature. But every copy also carries a small decryptor in front of the body, say the instructions D0 D1 D2, and that code does not depend on the key. The scanner simply uses the decryptor as the signature: encryption hid the body and left the decryptor in plain view.

A **polymorphic virus** answers this by changing itself, decryptor included, every time it installs. One copy has D0 D1 D2, the next has a `nop` (an instruction that does nothing) in the middle, a third uses different registers for the same work. The behaviour stays the same and no fixed byte pattern remains, so the scanner must look at what the code does, a technique of [the defences chapter](/authentication-and-security-defenses#sandboxing), which also covers [anomaly detection](/authentication-and-security-defenses#intrusion-detection).

**Problem.** Name the kind of virus. (1) Opening a spreadsheet runs code that mails the file to every contact. (2) After every cleaning it returns at the next boot, runs before the operating system, and has no file. (3) Two copies share no byte pattern, not even in the decryption code, and behave the same. (4) The scanner sees the infected file as clean.

> [!SOLUTION] Show solution
>
> 1. A macro virus: it lives inside a document and runs when the document is opened.
> 2. A boot virus: it runs before the operating system and does not appear in the file system.
> 3. Polymorphic, because even the decryptor changed. An encrypted virus also looks different in every copy, but its decryptor stays the same; that is the trap.
> 4. A stealth virus, which intercepts `read` and returns the original bytes.

<Quiz id="q2" />

### Worms and the Morris worm {#morris-worm}

In the textbook's definition a **worm** is a process that uses a spawn mechanism, creating new processes, to copy itself, and uses up system resources. Every new copy at once looks for new targets, so on a network a worm can shut the whole network down. It needs no host program and no click from a user.

On 2 November 1988, Robert Tappan Morris, a graduate student at Cornell, released a worm on the Internet. It ran on VAX and Sun 3 machines running BSD Unix. On a target, a small program called the **grappling hook**, 99 lines of C compiled on the target itself, connected back to the infected machine, fetched the main worm and started it. The new worm then searched for more targets. It had three ways in:

- **rsh**, the remote shell, which runs a command on another machine. The files `.rhosts` and `/etc/hosts.equiv` listed trusted machines and users, and logins from them needed no password.
- **finger**, a service that reports who is logged in. Its daemon, the server process running in the background, read each request with `gets` into a 512-byte buffer, and a 536-byte request ran over it onto the stack, the overflow of [The Security Problem](/the-security-problem-and-program-threats#buffer-overflow).
- **sendmail**, the mail-delivery server, whose debug option let a remote sender run commands.

It also guessed passwords from account names and a list of 432 favourite passwords. The worm checked whether a copy was already running, but to defeat a false "yes" it kept the new copy anyway about 1 time in 7. Copies piled up, and machines ground to a halt within hours. Morris was convicted under the Computer Fraud and Abuse Act and sentenced to 3 years of probation, 400 hours of community service and a fine of about 10,000 US dollars.

**Problem.** A worm starts on 1 host. Every hour, each infected host infects 3 new ones, and 10,000 hosts are vulnerable. (a) In which hour are all of them infected? (b) One host receives 15 probes. The first finds no copy and installs one; each later probe finds a copy running and still keeps its own copy 1 time in 7. How many copies run on that host, on average?

> [!SOLUTION] Show solution
>
> 1. Each infected host stays infected and keeps spreading, so every hour each host becomes $1 + 3 = 4$. From hour 0 to hour 5 the count is 1, 4, 16, 64, 256 and 1024.
> 2. At hour 6 there are 4096 infected hosts, 41 percent. Hour 7 would need 16,384, more than 10,000, so all hosts are infected during hour 7.
> 3. The 14 later probes each add a copy with probability 1/7, on average $14 / 7 = 2$ copies. With the first one there are 3 copies, each using CPU time.
> 4. Multiplying by 3 instead of 4 forgets the hosts already infected. Note also that at hour 5 only 10 percent were infected: an administrator might see nothing alarming, and two hours later every host is infected. This is how exponential growth misleads.

<Quiz id="q3" />

## Network threats {#network-threats}

On a network, data travels in **packets**, and each packet carries a source and a destination address. In the timelines below, A sends, B receives and E is the attacker; [the cryptography chapter](/cryptography-for-operating-systems#encryption-model) calls the same three Alice, Bob and Eve. E may be far away, and nothing checks the sender address that a packet claims.

### Sniffing and spoofing {#sniffing-spoofing}

In **sniffing**, E only listens, on shared WiFi or on a link that E controls. A sends the user name `asha` and the password `tiger7`, both pass E, and E keeps a copy. B replies "welcome". Nothing changed and nobody noticed, so this is a **passive** attack. The defence is [encryption](/cryptography-for-operating-systems#encryption-model): E still sees the packets but not the data inside.

In **spoofing**, E forges the sender address. E sends B a packet with source address A that says "copy my files"; to B it is a packet from A. B's reply goes to A, so E never sees it, which is called **blind spoofing**. It still pays off: B may trust A's address, as rsh did, E stays hidden, and the replies can flood A. A request over UDP, which has no connection setup, can be forged with one packet; over TCP, E must also fake a handshake blind, as [the next section](#dos) shows. An address is no proof of identity, and proving identity is the job of [authentication](/cryptography-for-operating-systems#authentication).

### Replay, man in the middle and session hijacking {#replay-mitm}

In a **replay**, E sends a valid message again. E does not have to read it or know any key. A sends "pay E 500" with A's **signature**, a tag that only A can create and that B can check, as [the cryptography chapter](/cryptography-for-operating-systems#signatures) explains; this is a different thing from a scanner's virus signature in [the previous section](#polymorphic). E records the message. B checks the signature and pays. An hour later E sends the same message again; the signature is genuine, so B pays a second time. The defence is to make each message usable once: the signed part must contain a **nonce** (a random number used only once), a sequence number or a timestamp, and B remembers the nonces it has seen and rejects a repeat.

In a **man-in-the-middle** attack, E plays B to A and A to B. A sends "pay account 1234 500"; E forwards "pay account 9999 500" to B; B answers "OK", and E tells A that 1234 was paid. Both believe they are talking to each other, and E can read or change anything. E gets into the middle through a fake WiFi access point or a hijacked router, the machine that forwards every packet. If the two sides exchange keys through E, E simply gives each side a key of its own. The defence is to authenticate the other end, with public keys signed by someone both sides trust, also in the cryptography chapter under [public-key certificates](/cryptography-for-operating-systems#certificates).

![Two timelines, each with three vertical lanes A, E and B and time running downward. Top, replay: A sends "pay E 500, signed by A" to B and E records a copy; B checks and pays; one hour later E sends the same message to B and B pays again. Bottom, man in the middle: A sends "pay 1234: 500" to E; E sends "pay 9999: 500" to B; B replies OK to E; E tells A "paid 1234".](figures/replay-mitm.svg)

*Figure 2. Replay re-sends a genuine message; a man in the middle rewrites messages in both directions.*

In **session hijacking**, E takes over a connection after the login. A logs in, and B returns `7f3a`, a random **session token** that travels with every later request so that the password is not needed each time. E copies the token from A's next request and sends a request of its own with it. B checks only the token, so E never needed the password. The defences are to encrypt the whole session, as [TLS](/cryptography-for-operating-systems#tls) does, and to use tokens that expire.

<Quiz id="q4" />

### Denial of service and SYN floods {#dos}

Denial of service, the fifth breach type in [Five kinds of breach](/the-security-problem-and-program-threats#breach-types), steals nothing; it keeps legitimate users out, either by using up a resource such as CPU time, memory or connection slots, or by flooding the network so that genuine packets cannot get through. A defence can itself become a denial of service: if an account locks after 3 wrong passwords, E can lock every account. DoS is harder to prevent than break-ins, and a genuine rush of users looks much like an attack.

**The TCP handshake.** TCP sets up a reliable connection between two machines, and before any data flows the client C and the server S exchange three messages. C sends **SYN** (synchronize) to a port of S, the number that picks one service on S, as in [Least privilege](/the-security-problem-and-program-threats#least-privilege), with its starting sequence number. S answers **SYN-ACK** (synchronize and acknowledge) and keeps a **half-open** entry for C, which takes memory and starts a timer waiting for the acknowledgement. C sends **ACK**, and the connection is open. If no program listens on the port, S answers **RST** (reset) instead.

This handshake is why blind spoofing over TCP takes more than one forged packet. When E sends a SYN as A, B's SYN-ACK goes to A, so E must guess the sequence number inside it to send a valid ACK and then the data, and must keep A from answering the unexpected SYN-ACK with RST, for instance by flooding A. Kevin Mitnick did exactly this in 1994 against a host that trusted another by address. Modern systems choose starting sequence numbers at random, so the guess fails.

In a **SYN flood**, E sends many SYNs with forged source addresses. The SYN-ACKs go to addresses that never answer, the half-open slots fill up, and each waits for its timeout. When C's genuine SYN arrives, no slot is free. Each of E's SYNs costs E one packet but costs S memory and a timer. The defence is **SYN cookies**: S keeps no slot at all, and instead encodes the details it needs, mixed with a secret, into its SYN-ACK. A genuine client's ACK brings that value back, and S checks it and creates the connection; the forged addresses never send an ACK, so nothing is stored for them. Most Linux systems switch to SYN cookies when the queue fills.

![Three lanes C, S and E with time running downward. At the top, a normal handshake: C sends SYN, S replies SYN-ACK and opens one half-open slot, C sends ACK and the connection opens. Below, E sends many SYNs with fake source addresses; S sends SYN-ACKs to the fake addresses, which never reply, and a row of half-open slots on S fills up, each held until a 60-second timeout. Finally C's genuine SYN arrives and finds no free slot.](figures/syn-flood.svg)

*Figure 3. A SYN flood fills the server's half-open slots with connections that will never complete.*

**Problem.** A server has 512 half-open slots, each held for 60 seconds, and a SYN is 60 bytes. (a) How many SYNs per second keep all slots full, and how many bits per second is that? (b) How many zombies, compromised machines that take orders from the attacker (described below), with 20 megabit per second uplinks does it take to fill a 10 gigabit per second link?

> [!SOLUTION] Show solution
>
> 1. Each slot empties 60 seconds after its SYN, so E has to refill slots at the rate they empty, all 512 every 60 seconds:
>
>    $$
>    512 / 60 \approx 8.53,
>    $$
>
>    about 9 SYNs per second.
> 2. In bits: $9 \times 60 \times 8 = 4320$ bits per second, about 4.3 kilobits per second, which an old modem could send.
> 3. Filling the link: 10 gigabits divided by 20 megabits is $10{,}000 / 20 = 500$ zombies.
> 4. Filling a table is cheap, and filling a link takes many machines, which is why large floods come from zombies. Multiplying 512 by 60 is the trap: the slots keep emptying, so divide by the holding time.

A **distributed denial of service** (DDoS) uses many machines. E gives instructions to a **command server**, the machine from which all the zombies take their orders. The **zombies** are machines compromised earlier that still do their owners' work. On a signal they all send traffic to the target. The same machines often relay spam, and their owners do not know. A DDoS is hard to trace, since the packets come from the zombies, and hard to filter, since each source looks like a normal user.

<Quiz id="q5" />

### Port scanning {#port-scanning}

**Port scanning** is not an attack in itself, but it tells an attacker where to attack. It is an automated attempt to connect to a range of ports. A SYN to port 22 that gets a SYN-ACK means the port is **open**. A reply of RST from port 23 means that no program listens there, so the port is **closed**. No reply at all from port 445 often means a **firewall** in between, a filter that passes or drops packets by rules, covered in [the defences chapter](/authentication-and-security-defenses#firewalls). The replies can also reveal the service and the operating-system version; nmap is a well-known open-source scanner. Scans can be run from zombies too, and detecting them is a task of [intrusion detection](/authentication-and-security-defenses#intrusion-detection).

**Problem.** A scanner sends 1000 probes per second. (a) How long does it take to probe every port of one host, 1 to 65535? (b) How long for 10 ports on each of 65536 addresses? (c) How long for every port of one host at one probe every 10 seconds, slow enough to stay below a detector's threshold?

> [!SOLUTION] Show solution
>
> 1. $65535 / 1000 = 65.5$ seconds, about a minute.
> 2. With 10 probes per address, $65536 \times 10 = 655{,}360$ probes, which take 655 seconds, about 11 minutes even for such a large network.
> 3. Each probe now takes 10 seconds, so $65535 \times 10 = 655{,}350$ seconds. A day has 86,400 seconds, so this is about 7.6 days.
> 4. A fast scan is noisy and a slow scan takes days. Forgetting the 10 ports in (b), or stopping at 182 hours in (c) without converting to days, are the usual slips.

<Quiz id="q6" />

## Where the defences come from {#next}

Almost every network attack in this chapter exploits one gap: nothing in a packet proves who sent it, whether it was changed, or whether it was sent before. Encryption closes the gap that sniffing uses, signatures and nonces close the replay gap, and keys signed by a trusted party stop the man in the middle. Those tools are the subject of [Cryptography for Operating Systems](/cryptography-for-operating-systems).

## Sources {#sources}

- The virus kinds, the Morris worm and the network attacks follow A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts, the chapter on security.
- E. H. Spafford, "The Internet Worm Program: An Analysis", Purdue technical report CSD-TR-823, 1988.
