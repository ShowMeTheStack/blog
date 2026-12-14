---
title: "The Security Problem: Malware, Buffer Overflows and Their Defenses"
slug: "the-security-problem-and-program-threats"
date: "2026-12-13"
updated: "2026-12-13"
description: "What it means for a system to be secure and how attackers break in: trojan horses and other malware, least privilege, stack buffer overflows, and the canary, NX, ASLR and other defenses against them."
tags: [operating-systems, security, malware, buffer-overflow, stack-canary, aslr]
series: "Operating Systems"
series_order: 51
teaches: [security-goals, stack-smashing-defenses]
mentions: [protection, vulnerability-threat-attack, breach-types, masquerading, privilege-escalation, social-engineering, phishing, trojan-horse, search-path-trojan, spyware, ransomware, trap-door, logic-bomb, least-privilege, buffer-overflow, return-address, stack-canary, nx-bit, aslr, pie, return-to-libc, return-oriented-programming, fortify-source, shadow-stack, morris-worm, replay-attack, man-in-the-middle, session-hijacking, setuid]
prerequisites: [processes, processes-creating-processes, paging-and-the-tlb, directories-links-and-file-protection]
merged_from: []
---

The protection mechanisms of earlier chapters, such as permission bits on files and protection bits in page-table entries, decide which process may touch which resource. They assume that the process asking really acts for the user it claims to be, and that each program does what its author intended. This chapter is about what happens when those assumptions fail: how breaches are classified, how malicious programs get in, and how one unchecked copy in C hands a program to an attacker and how the operating system defends against that. Viruses, worms and network attacks follow in [the next chapter](/viruses-worms-and-network-threats).

**Prerequisites:** [What Is a Process](/processes#layout) for the stack and its frames; [fork, exec, wait](/processes-creating-processes) for fork and exec; [Paging and the TLB](/paging-and-the-tlb#protection-bits) for protection bits in page-table entries; [Directories, Links and File Protection](/directories-links-and-file-protection#special-bits) for setuid programs. The buffer overflow is taught from the C side in [Defensive C](/secure-coding-in-c#buffer-overflow).

## Security and protection {#security-vs-protection}

**Protection** is an internal problem: which processes and users may access which files, memory regions and devices. **Security** adds the world outside: is the person who logged in really the account's owner, and can the system resist attack? If an attacker has stolen a teacher's password, a perfect protection system carries out every check correctly for the wrong person. Protection domains and the access matrix have [their own chapter](/protection-and-the-access-matrix#domains).

A system is **secure** if its resources are used and accessed as intended under all circumstances. No real system achieves that, so the practical goal is to make a breach cost the attacker more than it gains. Violations are malicious or accidental; accidental misuse is easier to guard against, and this chapter deals with the malicious kind.

> [!DEFINITION] Vulnerability, threat, attack, breach
> A **vulnerability** is a weakness, a hole in the system. A **threat** is the potential for a violation, for instance once a vulnerability has been discovered. An **attack** is an actual attempt to break security, made by an **attacker** or **intruder**. An attack that succeeds is a **breach**.

## Five kinds of breach {#breach-types}

The standard textbook (Silberschatz, Galvin and Gagne) sorts breaches into five kinds.

- **Confidentiality**: data is read without permission, such as credit-card numbers, identity data or an exam paper.
- **Integrity**: data is changed without permission, such as altered records or a line quietly added to source code.
- **Availability**: data is destroyed without permission. Defacing a website is a common example.
- **Theft of service**: resources are used without permission, for instance an intruder running a file server on your machine.
- **Denial of service (DoS)**: legitimate users are prevented from using the system. This can also happen by accident.

Much of the security literature states the goals as confidentiality, integrity and availability, the **CIA triad**, and counts denial of service as a loss of availability. In this five-way list the two are separate, and availability means that data was destroyed.

**Problem.** Classify each incident. (A) Fake requests flood the results portal and students cannot get in. (B) A student copies the exam-paper file two days before the exam. (C) An intruder deletes the backup of the marks database. (D) A mark changes from 41 to 91. (E) The lab's GPU servers mine cryptocurrency every night for someone unknown.

> [!SOLUTION] Show solution
>
> 1. B: the paper was only read and nothing changed, so this is a breach of confidentiality.
> 2. D: data was changed, 41 became 91, so this is a breach of integrity.
> 3. C: the backup was destroyed, which in this list is a breach of availability.
> 4. E: nothing was read or changed, but the servers worked for somebody else. This is theft of service.
> 5. A: legitimate users were kept out, so this is denial of service. Calling both A and C "availability" is the usual mistake; in A the data is intact and only access is blocked.

<Quiz id="q1" />

## How attackers get in {#attack-methods}

A few methods recur throughout this chapter.

- **Masquerading**: one party pretends to be another, for example an attacker telling a receiver that it is the sender. The aim is often **privilege escalation**, gaining rights the attacker should not have.
- **Replay**: a valid message captured earlier, such as a money transfer, is sent again, so the money moves twice. **Message modification** changes a message on its way.
- **Man in the middle**: the attacker sits between two parties, and each believes it is talking to the other.
- **Session hijacking**: the attacker takes over a connection that someone else has already logged in on.

[Network threats](/viruses-worms-and-network-threats#network-threats) draws each of them as a timeline.

## Four levels, and the people at every level {#levels}

Security has to hold at four levels.

1. **Physical**: machine rooms, servers and laptops must be locked and protected against forced or covert entry.
2. **Network**: data crosses shared lines, the Internet and WiFi, where it can be read, changed or cut off on the way.
3. **Operating system**: a very large code base, with security bugs, insecure default settings and configuration mistakes.
4. **Application**: third-party programs, above all those with many privileges. Some are malicious and some are merely buggy.

A system is only as secure as its weakest level; however strong the kernel, an open server room leaves it open. People are a weak point at every level, since even an authorised user can be bribed or tricked. In **social engineering**, someone phones, claims to be from IT and asks for your password. In **phishing**, a genuine-looking e-mail or web page asks you to confirm your login and passes the password on. In **dumpster diving**, the attacker searches the rubbish for passwords on notes, printouts and old disks. None of these breaks any code: the operating system gets the correct password from the wrong person. Strong authentication, in [User Authentication](/authentication-and-security-defenses#mfa), lowers the value of a stolen password.

**Problem.** Which level failed in each incident? (1) A thief carries a file server out of an open lab. (2) On café WiFi, someone reads a password that was sent as plain text. (3) A kernel bug lets any logged-in student become root. (4) The marks web application pastes a roll number straight into a database query, the command it sends to the database. (5) A caller claiming to be from IT obtains a teacher's password.

> [!SOLUTION] Show solution
>
> 1. No software was involved; the machine itself left. Physical.
> 2. The password travelled unscrambled and was read on the way. Network.
> 3. The fault is in the kernel, so the operating-system level failed. A student ran a program, which makes it look like an application problem, but the hole is in the kernel. This is privilege escalation.
> 4. The application puts unchecked input into a query, so whatever the input says can become part of the command. Application.
> 5. A person was fooled. Human factor, social engineering.

## Program threats {#program-threats}

Attackers want programs that steal, damage or leave a back door. **Malware** is software designed to exploit, disable or damage computer systems. The textbook sorts program threats into three groups: malware proper (trojan horses, spyware, ransomware, trap doors and logic bombs), **code injection**, whose best-known form is the buffer overflow, and **viruses and worms**. This section takes the first group; viruses and worms have [a chapter of their own](/viruses-worms-and-network-threats#viruses-worms).

### Trojan horses {#trojan-horse}

A **trojan horse** is a program that secretly does harm besides, or instead of, what it claims to do. The key point is that it runs with the rights of the user who started it.

The textbook's example is a fake login screen. An attacker leaves a program running on a lab terminal that looks exactly like the real login prompt. Asha types her name and password; the program saves them, prints "wrong password" and hands control to the real login program. Asha tries again, gets in, and never learns what happened. Two defenses help: a key sequence that no program can intercept and that always reaches the operating system, such as Ctrl+Alt+Del on Windows, and a report of recent logins shown at every logout, which exposes a fake prompt.

### A trojan on the search path {#path-trojan}

`PATH` is an environment variable holding a list of directories separated by colons. When you type a command name, the shell looks for a file of that name in these directories from left to right and runs the first one it finds. The entry `.` means the current directory.

The program below plants files called `ls` and `sl` in the current directory, as a student might in a shared directory such as `/tmp/share`, and then does the same search for both names under three settings of `PATH`.

```c title="path_search.c"
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
/* Search PATH as a shell does: the first directory that has cmd wins. */
static void lookup(const char *path, const char *cmd) {
    char dirs[256], file[512];
    snprintf(dirs, sizeof dirs, "%s", path);
    for (char *d = strtok(dirs, ":"); d != NULL; d = strtok(NULL, ":")) {
        snprintf(file, sizeof file, "%s/%s", d, cmd);
        if (access(file, X_OK) == 0) { printf("  %s -> %s\n", cmd, file); return; }
    }
    printf("  %s -> not found\n", cmd);
}

int main(void) {
    const char *paths[] = { ".:/usr/local/bin:/usr/bin:/bin",
                            "/usr/local/bin:/usr/bin:/bin:.", "/usr/local/bin:/usr/bin:/bin" };
    close(open("ls", O_CREAT | O_WRONLY, 0755));   /* plant "ls" and "sl" here */
    close(open("sl", O_CREAT | O_WRONLY, 0755));
    for (int i = 0; i < 3; i++) {
        printf("PATH=%s\n", paths[i]);
        lookup(paths[i], "ls"); lookup(paths[i], "sl");
    }
}
```

```text output-of="path_search.c"
PATH=.:/usr/local/bin:/usr/bin:/bin
  ls -> ./ls
  sl -> ./sl
PATH=/usr/local/bin:/usr/bin:/bin:.
  ls -> /usr/bin/ls
  sl -> ./sl
PATH=/usr/local/bin:/usr/bin:/bin
  ls -> /usr/bin/ls
  sl -> not found
```

With `.` first, a teacher who changes into the shared directory and types `ls` runs the student's program with the teacher's rights, and the real `ls` is never reached. Moving `.` to the end protects `ls`, but a typing slip such as `sl` still finds the planted file, because no other directory has that name. Putting `.` last only reduces the risk. The safe rule is to leave `.` out of `PATH` and to type `./prog` when a program in the current directory is wanted; root's `PATH` should not contain `.` at all.

> [!DEEPER] Going deeper: entries that mean "here"
> An empty entry in `PATH` also means the current directory: a leading colon, a trailing colon or two colons in a row. A `PATH` ending in `/usr/bin:/bin:` has the same hole as one ending in `:.`, with no dot to notice. The program above splits with `strtok`, which skips empty entries, so it would miss this case; shells do not.

<Quiz id="q2" />

### Spyware and ransomware {#spyware-ransomware}

**Spyware** often arrives bundled with a free program that the user installed on purpose. It shows advertisements and pop-ups, or sends data from the machine to a central site. Sending data out in secret is a **covert channel**, a communication the user never agreed to.

**Ransomware** encrypts some or all of the victim's files: it transforms them with a secret key so that they cannot be read without that key, as [the cryptography chapter](/cryptography-for-operating-systems#symmetric) explains. The attacker holds the key and demands payment, and paying does not guarantee getting it. The real defense is backups that the malware cannot reach, including older copies.

**Problem.** Backups run every 4 hours, at 00:00, 04:00 and so on, and only the last 3 are kept. Ransomware starts encrypting files silently at 13:10, and the ransom note appears at 21:30. (a) Which backup do you restore, and how much work is lost? (b) Suppose instead that nobody notices until 01:30 the next night. What can be restored, and by when did the attack have to be noticed?

> [!SOLUTION] Show solution
>
> 1. At 21:30 the kept backups are those of 12:00, 16:00 and 20:00; older ones have been deleted.
> 2. The 16:00 and 20:00 backups were taken after 13:10 and already contain encrypted files, so only 12:00 is clean. Restore it. The work from 12:00 to 21:30 is lost, 9 hours 30 minutes. Taking the newest copy, 20:00, and counting a loss of only 1 hour 30 minutes is the trap: that copy is already encrypted.
> 3. (b) At 01:30 the kept backups are 16:00, 20:00 and 00:00. All three were taken after 13:10, so no clean copy is left.
> 4. The 12:00 copy dropped out of the last three when the 00:00 backup was taken. The attack had to be noticed before midnight, within 10 hours 50 minutes of its start at 13:10.
> 5. Keep copies for longer than an attack can stay hidden, and keep one copy offline.

### Trap doors and logic bombs {#trap-doors}

A **trap door**, or back door, is a hole that the designer leaves on purpose so that only he can use it, for example a login program that always accepts one secret user ID or password. A cleverer version hides in the compiler. The source of the login program is clean, but the compiler adds the back door whenever it compiles that program, so the binary contains the trap door and the source does not. Reading the source then proves little; the tools that built a program must be checked too.

A **logic bomb** is code that starts a security incident only when some condition holds. A programmer's code might check whether its author is still employed and, if not, open remote access or delete data. Until the condition holds it does nothing, so testing does not reveal it.

> [!DEEPER] Going deeper: trusting trust
> Ken Thompson described the compiler trap door in his Turing Award lecture "Reflections on Trusting Trust" (1984). His compiler did two things: it inserted the back door when compiling login, and it inserted both tricks into any compiler it compiled. After one rebuild the compiler's own source could be cleaned too, and the trap door lived on in binaries alone. A known countermeasure is diverse double-compiling: rebuild the compiler with an independent compiler and compare the two results.

## Least privilege {#least-privilege}

The [**principle of least privilege**](/protection-and-the-access-matrix#principles), stated by Saltzer and Schroeder in 1975, says that every program and every privileged user should run with only the privileges its task needs. A process can damage only what its rights let it touch, and code that breaks into a process inherits exactly those rights. Malware thrives where users work as administrators every day, because anything that runs or breaks in then owns the whole machine, kernel included; the same bug in a process with small rights stays inside that boundary. Setuid programs, which run with their owner's rights, were covered in [file protection](/directories-links-and-file-protection#special-bits).

**Problem.** A photo uploader must listen on port 443, read `/srv/photos` and write into `/srv/photos/new`. (A port is a number that identifies one network service on a machine; 443 is the port of HTTPS, the secure web.) A bug lets an attacker run code inside the uploader. Which of these can the attacker do if the uploader runs as root, and which if it runs as an ordinary user called `photos`? (a) Read `/etc/shadow`. (b) Replace `ls` with a trojan. (c) Load a kernel module. (d) Add a file to `/srv/photos/new`.

> [!SOLUTION] Show solution
>
> 1. The attacker's code runs with the uploader's rights. As root it can do all four. `/etc/shadow` holds password hashes, a one-way scrambled form explained in [the cryptography chapter](/cryptography-for-operating-systems#hashes); replacing `ls` needs write access to its directory; and a kernel module runs inside the kernel with full rights, as in [How a Kernel Is Built](/a-brief-on-kinds-of-os-kernels).
> 2. As `photos`, only (d) is possible, because writing new photos is its job.
> 3. Port 443 is below 1024, and on most Linux systems binding such a port needs privilege. The uploader should get that single right instead of all of root's; Linux capabilities belong to [Beyond the access matrix](/beyond-the-access-matrix#linux-capabilities).
> 4. Least privilege does not remove the bug. The bug is still there, and least privilege limits what it costs.

## Code injection: the stack buffer overflow {#buffer-overflow}

Most software attacks add executable code to a program or change the code it runs. C and C++ reach memory through pointers without bounds checks, so a copy can run past the end of a buffer. This section recaps the mechanism, which [Defensive C](/secure-coding-in-c#buffer-overflow) teaches in detail, and counts which bytes a copy reaches.

**Call and ret.** On x86-64 the stack grows toward lower addresses in 8-byte slots. `call greet` pushes the **return address**, the address of the instruction after the call, and jumps to `greet`. `ret` pops the 8 bytes at the top of the stack into `rip`, the program counter, and does not check whether that address makes sense.

**The frame of greet.** A function `greet` has a local array `char buf[32]` and runs `strcpy(buf, name)` on its argument. After the call, `greet` pushes the caller's frame pointer `rbp` (the **saved rbp**) and makes room for `buf` below it, as Figure 1 shows; this frame has no padding and no canary. On return, `rbp` is reloaded from its slot and `ret` uses the return address. `strcpy` copies from `buf[0]` upward, including the terminating NUL byte of value 0, and never looks at the size of `buf`, since a C array does not carry its length. The stack grows down, the copy runs up, and directly above `buf` lie the two slots that `greet` needs to return correctly.

![The frame of greet drawn as a column of 8-byte slots, higher addresses at the top. From the top: the caller's frame, the return address at offsets 40 to 47, the saved rbp at offsets 32 to 39, and buf at offsets 0 to 31 in four slots. An arrow on the left says the stack grows down; an arrow on the right says strcpy writes up from buf[0]. A marker at offset 40 shows where the NUL byte of a 40-character name lands.](figures/greet-frame.svg)

*Figure 1. The frame of greet with a 32-byte buffer. Offsets count bytes from buf[0].*

How far the copy goes decides the damage. A small overflow lands in padding unnoticed; a larger one changes other locals and the saved rbp, giving wrong values or a crash. One that reaches the return address decides where `greet` returns to, so an attacker who chooses those bytes chooses the code that runs next, with the program's privileges. In the textbook's version the attacker places code in the buffer and points the return address at it. The functions that copy without a size are `strcpy`, `strcat`, `sprintf` and `gets`.

**Problem.** Use the frame of Figure 1. (a) At which offset from `buf[0]` does the return address start? (b) What does a name of 40 characters change? (c) What is the longest name that leaves the return address untouched, and the longest that also leaves the saved rbp untouched?

> [!SOLUTION] Show solution
>
> 1. The buffer has 32 bytes and the saved rbp 8, so the return address starts at offset $32 + 8 = 40$.
> 2. `strcpy` writes the characters and the NUL, $40 + 1 = 41$ bytes at offsets 0 to 40. The saved rbp is overwritten completely, and the NUL lands at offset 40, the lowest byte of the return address, so `ret` will go somewhere else.
> 3. To keep the return address, the last byte written must be at offset 39: 40 bytes, so 39 characters plus the NUL. To keep the saved rbp as well, the name may have only 31 characters, since 31 characters and the NUL fill the 32 bytes of `buf`. Forgetting the NUL is the trap: 40 characters seem to fit, but byte 41 reaches the return address.

In Proses the same copy can be stepped: 41 bytes into a 32-byte buffer leave 9 bytes past its end, and with no canary the return goes to a garbage address.

<ProsesReplay input="verify/proses/overrun.json" label="Replay the 41-byte copy in Proses" />

**Problem.** Off by one. Now `buf` has 16 bytes, with the saved rbp and the return address above it, and the name has exactly 16 characters. Which bytes change, does `greet` return to the right place, and where does the error show up?

> [!SOLUTION] Show solution
>
> 1. 16 characters and a NUL make 17 bytes. Bytes 0 to 15 fill `buf`.
> 2. Byte 16 is the lowest byte of the saved rbp. x86-64 is little-endian (the least significant byte sits at the lowest address), so this byte holds the low 8 bits of the caller's `rbp`. It becomes 0.
> 3. The return address is intact, so `greet` returns to the right place in `main`. If the byte held 0x40, `main`'s `rbp` is now 64 lower; in general it drops by 0 to 255 bytes, depending on what the byte held.
> 4. `main` finds its locals through `rbp`, so it reads wrong values or crashes later, far from the bug. Thinking that 16 characters fit in 16 bytes is the off-by-one trap.

Proses shows the same case with a 16-byte buffer: one byte past the end, and the return address survives.

<ProsesReplay input="verify/proses/offbyone.json" label="Replay the off-by-one copy in Proses" />

As [least privilege](#least-privilege) predicts, the danger depends on who runs the program and who can send it input: in a setuid-root program any local user can reach root, and in a network server anyone who reaches its port, for whom even a crash is a denial of service. The [Morris worm](/viruses-worms-and-network-threats#morris-worm) of 1988 spread partly through a `gets` overflow in a network service.

<Quiz id="q3" />

> [!PROSES] Practice in Proses
> - [A buffer, a canary, and a bounded copy](proses:topic/prot-canary) lets you set the buffer size and the input length, switch the canary and the copy between unchecked and bounded, and watch which slots are damaged.
> - [How far past the buffer?](proses:exercise/prt-x-overrun) gives a buffer and an input length and asks how many bytes land past the end.
> - [The lesson on canaries and bounded copies](proses:lesson/prt-canary) steps through the frame and ends with a short check.

## Defenses against stack smashing {#defenses}

Overwriting the stack this way is called **stack smashing**. Modern systems defend against it in five layers: fix the copy; catch the overflow before `ret` with a stack canary; refuse to run stack or heap bytes as code (NX); hide the addresses an attacker needs (ASLR and PIE); and add compiler checks, shadow stacks and safe languages. Each layer stops something, and no layer stops everything.

### Bounded copies {#bounded-copies}

`gets` has no size parameter at all, so the 2011 revision of the C standard removed it; `fgets` replaces it. In place of `strcpy`, `strcat` and `sprintf`, use `snprintf`, which takes the size of the destination, or `strlcat` for appending. With the 16-byte `buf`, `snprintf(buf, sizeof buf, "%s", name)` writes at most 15 characters and a NUL; a longer name is cut off and the slots above `buf` are never touched. This removes the bug, though only in the call that was fixed.

A favourite exam question uses `strncpy(buf, name, 16)` on a 16-byte `buf` with a 20-character name. The program below tries it, then the two usual fixes.

```c title="bounded.c"
#include <stdio.h>
#include <string.h>

int main(void) {
    char name[21], buf[16];
    for (int i = 0; i < 20; i++) name[i] = 'A' + i;   /* "ABC...T", 20 chars */
    name[20] = '\0';

    strncpy(buf, name, 16);                  /* the exam favourite */
    printf("strncpy, n = 16: terminated? %s\n",
           memchr(buf, '\0', sizeof buf) ? "yes" : "no");

    strncpy(buf, name, sizeof buf - 1);      /* the textbook fix */
    buf[sizeof buf - 1] = '\0';
    printf("strncpy, n = 15: \"%s\", %zu chars\n", buf, strlen(buf));

    int want = snprintf(buf, sizeof buf, "%s", name);
    printf("snprintf: \"%s\", %zu chars, wanted %d\n", buf, strlen(buf), want);
    return 0;
}
```

```text output-of="bounded.c"
strncpy, n = 16: terminated? no
strncpy, n = 15: "ABCDEFGHIJKLMNO", 15 chars
snprintf: "ABCDEFGHIJKLMNO", 15 chars, wanted 20
```

`strncpy` writes at most $n$ bytes, so nothing outside `buf` is written, but it adds a NUL only when the source ends within those $n$ bytes. Here it does not, so `buf` holds 16 characters and no terminator, and a later `printf` of `buf` would read on into the slots above until it met a 0 byte, printing garbage and possibly leaking stack memory. The fixes are to pass `sizeof buf - 1` and store the NUL yourself, or to use `snprintf`, whose return value is the length it wanted to write; a result of `sizeof buf` or more means the text was cut. `strncpy` prevents the overflowing write and leaves the overflowing read possible.

### Stack canaries {#canary}

The second layer is the **stack canary**, named after the birds miners carried to warn of gas. The compiler adds one 8-byte slot between the locals and the saved rbp. On entry the function copies a random secret into it; the secret is chosen when the process starts, and a copy is kept elsewhere. Just before `ret`, the slot is compared with that copy. A copy running up from `buf` must cross all 8 canary bytes before it reaches the saved rbp, so the comparison fails and the program aborts before the altered return address is ever used.

With the 41-byte copy of the 32-byte buffer, the 9 bytes past its end land in the canary and beyond, and the program stops before `ret`.

<ProsesReplay input="verify/proses/canary-caught.json" label="Replay the same copy with a canary in Proses" />

On Linux, gcc's option `-fstack-protector-strong` puts a canary into every function that has a local array or takes the address of a local, and Ubuntu's gcc turns it on by default. The GNU C library keeps the secret in thread-local storage, a private area of each [thread](/threads), chooses it once at process start, and always makes its lowest byte 0. A string copy stops at a 0 byte, so it cannot reproduce the canary and carry on past it, and a printed string stops there too, so the canary is not printed with it. On a mismatch the program prints `*** stack smashing detected ***` and is killed by SIGABRT, the abort signal. The cost is one load, one store and one comparison per call. gcc also places arrays next to the canary, so that an array overflow hits the canary first.

The canary has blind spots:

- Damage that is used before the check, such as a second array in the frame, a field next to an array in a struct, or a corrupted pointer used before the function returns.
- Writes that skip over it: `buf[i] = c` with a bad `i` changes a distant slot directly.
- A leaked canary, through any bug that prints stack memory, and heap overflows, where there is no canary.
- **fork without exec.** A child created by fork is a copy of its parent, canary included, so a server that forks a worker per client gives every worker the same secret. An exec chooses a new one.

What it reliably stops is the most common overflow, a straight run of bytes from a stack array up to the return address. The program below compares the canary, the program's base and the C library's base in a fork child and after an exec: the child keeps all three, exec changes all three, and the canary's lowest byte is 0.

<details><summary>Full program</summary>

```c title="forkexec.c"
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>

static int global;                           /* lives in the program's own image */

static unsigned long canary(void) {          /* glibc keeps it at %fs:0x28 on x86-64 */
    unsigned long c;
    __asm__ volatile ("mov %%fs:0x28, %0" : "=r"(c));
    return c;
}

/* Three secrets an attacker would like to know: canary, program base, libc base. */
static void take(unsigned long v[3]) {
    v[0] = canary();
    v[1] = (unsigned long)&global;
    v[2] = (unsigned long)(void *)stdout;    /* a FILE object inside libc */
}

static void compare(const char *who, const unsigned long old[3]) {
    unsigned long now[3];
    const char *name[3] = { "canary", "program", "libc" };
    take(now);
    printf("%-11s", who);
    for (int i = 0; i < 3; i++)
        printf(" %s %s%s", name[i], now[i] == old[i] ? "same" : "differs", i < 2 ? "," : "\n");
}

int main(int argc, char *argv[]) {
    unsigned long v[3];
    if (argc == 4) {                          /* we are the exec'd image */
        for (int i = 0; i < 3; i++) v[i] = strtoul(argv[i + 1], NULL, 16);
        compare("after exec:", v);
        return 0;
    }
    take(v);
    printf("canary lowest byte: %lu\n", v[0] & 0xff);
    fflush(stdout);
    if (fork() == 0) { compare("fork child:", v); return 0; }
    wait(NULL);
    if (fork() == 0) {
        char a[3][32];
        for (int i = 0; i < 3; i++) snprintf(a[i], sizeof a[i], "%lx", v[i]);
        execl(argv[0], argv[0], a[0], a[1], a[2], (char *)NULL);
        _exit(127);
    }
    wait(NULL);
    return 0;
}
```

It prints:

```text output-of="forkexec.c"
canary lowest byte: 0
fork child: canary same, program same, libc same
after exec: canary differs, program differs, libc differs
```

</details>

**Problem.** A canary has 64 bits and its lowest byte is always 0. An attacker guesses whole canaries at 1000 guesses per second. How long does an average search take?

> [!SOLUTION] Show solution
>
> 1. The zero byte is known to everyone, so $64 - 8 = 56$ bits are random.
> 2. There are $2^{56} \approx 7.2 \times 10^{16}$ possible values. On average the search covers half of them:
>
>    $$
>    2^{55} \approx 3.6 \times 10^{16}\ \text{guesses}.
>    $$
>
> 3. At 1000 per second this takes $3.6 \times 10^{13}$ seconds. A year has about $3.15 \times 10^{7}$ seconds, so the search takes about 1.14 million years.
> 4. Counting 64 random bits is the trap. Guessing whole canaries is hopeless even against a forking server, whose fixed canary only halves the work compared with a fresh one each time. The real weaknesses are a leaked canary and a byte-at-a-time attack on a forking server.
> 5. Byte at a time: the attacker overflows by just one byte, into the lowest canary byte not yet known. A wrong value makes the worker abort; if the worker survives, the guess was right, and the attacker moves on to the next byte. Each byte takes at most 256 tries, so the 7 random bytes take at most $7 \times 256 = 1792$ guesses and on average about $7 \times 128 = 896$, about 0.9 seconds at 1000 per second instead of 1.14 million years. The attack needs a copy that takes a length, such as `read` or `memcpy`; a `strcpy` would add a NUL that overwrites the next byte. Bittau and others used it in 2014 against real servers (see Sources).

<Quiz id="q4" />

### Non-executable pages {#nx}

The third layer uses a bit in each page-table entry that forbids fetching instructions from the page: NX (no execute) in AMD's name, XD in Intel's. Code pages are readable and executable, while heap and stack pages are readable and writable but not executable. In the textbook's attack the return address points into `buf` on the stack; the processor's fetch there faults, the kernel sends SIGSEGV, and the bytes in `buf` never run. The rule behind this is called **W xor X**: no page is writable and executable at the same time. Windows calls the feature DEP, data execution prevention.

The program below puts the single byte 0xC3, the x86-64 instruction `ret`, on the stack, on the heap and in a page that is then switched to read-and-execute, and jumps to each copy in a child process.

```c title="nx.c"
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

/* Jump to p in a child process; the byte 0xC3 is the x86-64 "ret". */
static void try_run(const char *where, unsigned char *p) {
    int st;
    if (fork() == 0) { ((void (*)(void))p)(); _exit(0); }
    wait(&st);
    if (WIFSIGNALED(st)) printf("%-12s killed by signal %d\n", where, WTERMSIG(st));
    else                 printf("%-12s ran and returned\n", where);
}

int main(void) {
    unsigned char stackbuf[16] = { 0xC3 }, *heap = malloc(16);
    unsigned char *page = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    heap[0] = page[0] = 0xC3;
    mprotect(page, 4096, PROT_READ | PROT_EXEC);   /* writable OR executable */
    try_run("stack", stackbuf);
    try_run("heap", heap);
    try_run("code page", page);
}
```

```text output-of="nx.c"
stack        killed by signal 11
heap         killed by signal 11
code page    ran and returned
```

Signal 11 is SIGSEGV. The same instruction runs from a page marked executable and faults everywhere else.

NX has its own blind spot. The return address can point to code that is already executable, such as a function in the C library or in the program itself. Every instruction then comes from an executable page, and NX sees nothing wrong; this is **return-to-libc**. Chaining many short pieces of existing code that each end in `ret` is called **return-oriented programming** (ROP). Just-in-time (JIT) compilers, such as those inside Java virtual machines and web browsers, write machine code into memory and then run it, so they need exceptions from W xor X.

> [!DEEPER] Going deeper: how xv6 sets page permissions
> xv6, a small teaching kernel, loads a program in [kexec](xv6:kernel/exec.c#kexec). It gives each segment of the executable file the permissions the file asks for through [flags2perm](xv6:kernel/exec.c#flags2perm), which turns the file's execute flag into the page-table bit for execution and its write flag into the bit for writing. The user stack is mapped writable only, so code placed there cannot run. Below the stack sits a guard page, made inaccessible to user code by [uvmclear](xv6:kernel/vm.c#uvmclear), so a stack that grows too far faults instead of running into other memory. That guard helps against runaway recursion; a copy that runs upward never touches it. xv6 has no stack canary and no randomized layout.

### ASLR and PIE {#aslr}

The fourth layer is **address space layout randomization** (ASLR). At every exec the kernel places the stack, the libraries and the heap at random addresses, so an address learned yesterday is wrong today, and most wrong addresses are unmapped. An attack built on a fixed address then ends in a crash instead of a takeover. A program built without PIE, however, is loaded at the fixed address chosen when it was linked, so its own code does not move. A **position-independent executable** (PIE) can run at any address, like a shared library, and the loader chooses a random base for it too. ASLR is on by default on most Linux systems and on Windows, and most Linux distributions now build programs as PIE by default.

<details><summary>Full program</summary>

```c title="layout.c"
#include <stdio.h>
#include <stdlib.h>

static int global;

int main(void) {
    int local;
    void *heap = malloc(16);
    printf("code   %p\n", (void *)main);
    printf("global %p\n", (void *)&global);
    printf("heap   %p\n", heap);
    printf("libc   %p\n", (void *)stdout);
    printf("stack  %p\n", (void *)&local);
    free(heap);
    return 0;
}
```

</details>

> [!REALRUN] On a real machine
> The program above prints one address from each region. Built by gcc on x86-64 Linux once as PIE (the default) and once with `-no-pie`, each version ran twice:
>
> ```text
> $ ./layout                 $ ./layout   (again)
> code   0x5e61327221a9      code   0x5be793d2c1a9
> global 0x5e613272501c      global 0x5be793d2f01c
> heap   0x5e614e0c2010      heap   0x5be796778010
> libc   0x7845f6613580      libc   0x7bb1c1813580
> stack  0x7ffe3244810c      stack  0x7ffeaa691e5c
>
> $ ./layout_nopie           $ ./layout_nopie   (again)
> code   0x401196            code   0x401196
> global 0x40403c            global 0x40403c
> heap   0xf90a010           heap   0x36bda010
> libc   0x742166c13580      libc   0x7fb77f213580
> stack  0x7ffcb1a850ec      stack  0x7fffbe9d72dc
> ```
>
> Without PIE, the code and the global sit at the same address in both runs, while the heap, the library and the stack still move. Code, global, heap and library keep their last three hex digits (`1a9`, `01c`, `010`, `580`) in every run, because ASLR shifts them by whole 4 KB pages. Linux also shifts the top of the stack by a random multiple of 16 bytes inside its page, which is why the stack's last digits change as well.

ASLR leaves several openings.

- **Leaks.** The program image, the heap and each library move by whole pages of 4 KB, $2^{12}$ bytes, so the last 12 bits of their addresses, the last three hex digits, do not change, and every offset inside a library is fixed (the stack also moves within its page). One leaked address in a library therefore reveals the address of every function in it.
- **Non-PIE code** is not randomized at all.
- **fork without exec** gives every child the same layout, as the canary program showed.
- **Few random bits.** On 32-bit systems the whole range of positions can be tried.

ASLR stops an address worked out in advance and used blind. It does not remove the bug; it makes the bug harder to exploit.

**Problem.** A forking server gives every child the same layout, and each wrong guess of a library's address crashes one child. ASLR with $b$ random bits can start the library at $2^b$ different places, one page apart. At 100 guesses per second, find the average number of guesses and the average time for $b = 8$, as on old 32-bit Linux, and for $b = 28$, as on 64-bit Linux.

> [!SOLUTION] Show solution
>
> 1. With $b = 8$ there are $2^8 = 256$ places. The layout never changes, so each wrong guess rules out one place, and on average the attacker tries half of them, 128 guesses, which take 1.28 seconds.
> 2. With $b = 28$ there are $2^{28} = 268{,}435{,}456$ places and on average 134,217,728 guesses.
> 3. At 100 per second that is 1,342,177 seconds. A day has 86,400 seconds, so this is about 15.5 days, with more than 134 million crashes along the way.
> 4. Taking the whole space as the average is the trap; it is half, because the layout stays fixed and each wrong place is crossed off. If every attempt met a fresh layout, the average would be $2^b$, twice as many. Noticing millions of crashes is a job for the intrusion detection of [the defenses chapter](/authentication-and-security-defenses#intrusion-detection).

<Quiz id="q5" />

### Compiler checks, shadow stacks and safe languages {#more-layers}

The fifth layer is a collection of tools.

- **`_FORTIFY_SOURCE`** is a macro set on the compiler command line (`-D_FORTIFY_SOURCE=2` or `3`) and implemented by the C library's headers. When optimisation is on and the compiler can tell the destination's size, calls to `memcpy`, `strcpy`, `sprintf` and similar functions go to checked versions that abort on overflow.
- A **shadow stack**, such as the one in Intel's Control-flow Enforcement Technology (CET), has the processor keep a second copy of every return address in protected memory; `ret` faults if the two differ.
- **AddressSanitizer** checks every memory access during testing and finds overflows early. It is too slow for production.
- **Safe languages** such as Java, C#, Go, Rust and Python check every index. A bad index raises an exception or a panic, and nothing is written outside the array. Code marked unsafe and native libraries are exceptions; language-based protection appears in [Beyond the access matrix](/beyond-the-access-matrix#language-based).

The C-side view of these options is in [hardening flags](/secure-coding-in-c#hardening-flags).

### What each layer stops {#defense-table}

| Layer | Stops | Does not stop |
|:--|:--|:--|
| Bounded copy | the overflow in that call | the next unchecked copy |
| Canary | a straight overwrite, before `ret` | other locals, skipping writes, leaks, the heap, fork |
| NX | running bytes on the stack or heap | jumps into existing code |
| ASLR | fixed addresses | non-PIE code, leaks, few bits |
| PIE | a fixed address for the program's code | leaks |
| Safe language | out-of-bounds writes | unsafe code |

Only the first row removes the bug. Combining the layers is called defense in depth, a theme of [the defenses chapter](/authentication-and-security-defenses#defense-in-depth).

**Problem.** A machine has NX and ASLR. For each case, does NX stop it, does ASLR stop it, and does a canary stop it? (A) The return address is made to point at bytes that the input placed inside `buf`. (B) The return address is made to point at a function of the program, which was built without PIE and without a canary. (C) A heap overflow changes a function pointer in the next object.

> [!SOLUTION] Show solution
>
> 1. Case A. NX stops it, because the stack is not executable. ASLR stops it too, because the stack moves and the address of `buf` is unknown. A canary, if compiled in, stops it as well, because the straight copy runs through it.
> 2. Case B. NX does not stop it, because the target is executable code. ASLR does not, because non-PIE code is at a fixed address. There is no canary. Only PIE, a canary or a bounded copy could have stopped it.
> 3. Case C. NX does not stop it if the pointer is aimed at existing code. ASLR can stop it if the target's address is unknown. A canary does not, because the stack is not involved.
> 4. Case B passes every layer that is present. Believing that NX prevents an overflow from running code is the trap: case B runs code that was always executable.

<Quiz id="q6" />

> [!PROSES] Practice in Proses
> - [Non-executable pages and shuffled addresses](proses:topic/prot-nx-aslr) compares a W xor X layout, an executable stack and a code generator, then repeats the run with new random layouts.
> - [Non-executable pages and shuffled addresses, the lesson](proses:lesson/prt-nx) walks through both defenses with short checks along the way.
> - [How many places to start?](proses:exercise/prt-x-aslr) asks how many positions a given number of random bits allows, the count behind the guessing problem above.
> - [What each defence does](proses:exercise/prt-x-canary-table) is a table to fill in, in the spirit of the table of layers above.

## Programs that spread and attacks on the network {#next}

The threats so far wait for a user to run them or for input to reach a buggy program. [Viruses, Worms and Network Threats](/viruses-worms-and-network-threats) continues with programs that copy themselves, among them a worm that used the stack overflow of this chapter, and with attacks on the network: sniffing, spoofing, replay, man in the middle, session hijacking, denial of service and port scanning.

## Sources {#sources}

- The breach types, security levels and program threats follow A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts, the chapter on security.
- J. H. Saltzer and M. D. Schroeder, "The Protection of Information in Computer Systems", Proceedings of the IEEE 63(9), 1975.
- K. Thompson, "Reflections on Trusting Trust", Communications of the ACM 27(8), 1984.
- A. Bittau, A. Belay, A. Mashtizadeh, D. Mazières and D. Boneh, "Hacking Blind", IEEE Symposium on Security and Privacy, 2014.
