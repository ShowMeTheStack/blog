---
title: "Beyond the Access Matrix: Roles, Labels, Capabilities and Sandboxes"
slug: "beyond-the-access-matrix"
date: "2026-12-13"
updated: "2026-12-13"
description: "Real systems build on the access matrix with further mechanisms. This chapter covers roles, mandatory labels with Bell-LaPadula and SELinux, Linux capabilities, system-call filters and sandboxes, code signing and language-based protection with Java stack inspection."
tags: [operating-systems, protection, rbac, mandatory-access-control, selinux, linux-capabilities, seccomp, sandboxing, code-signing]
series: "Operating Systems"
series_order: 58
teaches: [mandatory-access-control]
mentions: [principle-of-least-privilege, access-matrix, confinement-problem, defense-in-depth, setuid, rbac, bell-lapadula, biba, selinux, apparmor, linux-capabilities, entitlements, system-integrity-protection, seccomp, sandboxing, code-signing, language-based-protection, stack-inspection]
prerequisites: [protection-and-the-access-matrix, authentication-and-security-defenses, cryptography-for-operating-systems]
merged_from: []
---

The [access matrix](/protection-and-the-access-matrix#access-matrix) records which domain may perform which operation on which object, and the [copy, owner and control rights](/protection-and-the-access-matrix#changing-the-matrix) say who may change it. Real systems build on it. Roles group rights so that they scale to many users, labels enforce a policy that owners cannot change and so answer part of the [confinement problem](/protection-and-the-access-matrix#confinement), root is split into separate privileges, the kernel calls a process may make are filtered, and code is checked by its signature or by the language before it runs. This chapter takes these mechanisms in turn.

**Prerequisites:** [Protection domains and the access matrix](/protection-and-the-access-matrix), [Unix permission bits and setuid](/directories-links-and-file-protection#special-bits), [sandboxing and seccomp strict mode](/authentication-and-security-defenses#sandboxing), and [hashes and digital signatures](/cryptography-for-operating-systems#signatures) for the section on code signing.

## Roles {#rbac}

Rights given user by user do not scale: 500 people mean 500 sets of grants to maintain. **Role-based access control** (RBAC) puts roles between users and privileges. A **privilege** is the right to use a system call or one of its options. Privileges are assigned to roles, and roles to users. For example, the role printadm may cancel anyone's print job and manage queues, and the role netadm may bind to port 80 and configure network interfaces. meera is assigned printadm, arjun netadm, and ravi no role. Silberschatz's example is Solaris 10: a user takes on a role, often with the role's own password, and while the role is active the user's processes hold its privileges.

**Problem.** A hospital has 60 nurses who need 8 privileges each, 20 doctors who need 12 and 4 administrators who need 15. How many grants are needed user by user, and how many links with three roles? What changes when one nurse joins, and when every nurse needs one new privilege?

> [!SOLUTION] Show solution
>
> 1. User by user:
>
>    $$
>    \begin{aligned}
>    60 \times 8 &= 480,\\
>    20 \times 12 &= 240,\\
>    4 \times 15 &= 60,
>    \end{aligned}
>    $$
>
>    780 grants in total.
> 2. With roles: one user-to-role link per person, $60 + 20 + 4 = 84$, and the role-to-privilege links $8 + 12 + 15 = 35$, so 119 links.
> 3. A new nurse costs 8 grants user by user and 1 link with roles. A new privilege for every nurse costs 60 grants user by user and 1 link with roles.
> 4. The common mistake is to forget the 35 role-to-privilege links, or to count $60 \times 8$ for the nurse role. A role holds its 8 privileges once, and the saving comes from exactly that.

Privileges come only from the role that is *active*. meera without an active role cannot cancel ravi's print job, although printadm is assigned to her. After she takes on printadm the same request succeeds. With printadm active she still cannot bind port 80, which belongs to netadm. arjun cannot take on printadm at all, since it is not assigned to him. This is [least privilege](/protection-and-the-access-matrix#principles) again: meera's web browser never runs with printadm's privileges.

<Quiz id="q1" />

## Mandatory access control {#mac}

The access matrix, and the roles above, are **discretionary access control** (DAC): the owner decides the rights, and root can override everything. One careless `chmod` opens the data to everyone. **Mandatory access control** (MAC) adds a system-wide policy set by a security administrator. Every **subject** (a process, the one that accesses) and every **object** (such as a file) carries a **label**, and neither the owner nor root can change the policy, unless the policy itself grants that power to an administrator role (on many distributions an unconfined root can run `setenforce 0`, which hardened policies forbid). Every access must pass both checks, DAC and MAC. A `chmod 777`, which gives owner, group and others read, write and execute, opens a file under DAC, but MAC still refuses what its policy forbids. Silberschatz's examples are SELinux on Linux, TrustedBSD on macOS and integrity levels on Windows.

**Bell-LaPadula.** The classic use of labels is secrecy. Levels run unclassified < confidential < secret < top secret, and two rules apply:

- **no read up:** a subject reads only objects at its own level or below;
- **no write down:** a subject writes only objects at its own level or above.

Information can therefore flow only upwards. The kernel checks both rules on every open, and no user can turn them off.

Bell-LaPadula protects secrecy only: a low process may still overwrite a top secret file. The **Biba** model protects integrity with the opposite rules, no read down and no write up, so untrusted data cannot flow into trusted objects. Windows integrity levels follow Biba's no write up: a browser at low integrity cannot modify files at medium integrity.

![Four levels stacked from top secret at the top to unclassified at the bottom, with a process at level secret beside the secret row. The process may only write top secret objects, may read and write secret objects, and may only read confidential and unclassified objects. An arrow beside the levels points upwards, the only direction in which information may flow.](figures/bell-lapadula.svg)

*Figure 1. Bell-LaPadula for a process at level secret: it reads at its own level and below, and writes at its own level and above.*

**Problem.** A process runs at level secret, and DAC allows every request. Decide each: (1) read `report`, labelled confidential; (2) read `plan`, top secret; (3) append to `audit.log`, top secret; (4) write `memo`, confidential.

> [!SOLUTION] Show solution
>
> 1. Allow: confidential is below secret, and reading down is permitted.
> 2. Deny: reading top secret is a read up.
> 3. Allow: writing up cannot move secret data downwards. The process may write the log, though it cannot read it back. This allowed write up is exactly the integrity gap that Biba closes.
> 4. Deny: this is a write down.
> 5. The trap in (4) is to think a write down is harmless because the process knows everything anyway. The danger is the readers of `memo`. A [trojan horse](/the-security-problem-and-program-threats#trojan-horse) running at level secret, a program that secretly does more than it claims, could copy `plan` into `memo`. No write down stops that copy however malicious the program is, which is MAC's answer to the [confinement problem](/protection-and-the-access-matrix#confinement) for flows through files. It cannot stop covert channels, such as a trojan horse that signals bits by how long it holds the CPU or by whether a file exists, which is why confinement stays unsolvable in general.

**SELinux**, developed by the NSA and part of the mainline Linux kernel since 2003, labels every process and file. On most SELinux systems a label has four fields, user, role, type and level, and the rules look only at the type; a process's type is also called its domain. The web server runs with type `httpd_t`, the web page `index.html` has type `httpd_sys_content_t`, and `/etc/shadow`, which holds the [password hashes](/authentication-and-security-defenses#storing-passwords), has type `shadow_t`. A simplified rule reads:

```text title="selinux-rule"
allow httpd_t httpd_sys_content_t : file { read open getattr };
```

It names the source type (the process), the target type (the file), the object class and the permissions; `getattr` reads attributes such as size and owner. The web server may therefore read `index.html`. No rule pairs `httpd_t` with `shadow_t`, and whatever is not written is denied, so a hijacked web server running as root still cannot read `/etc/shadow`.

**AppArmor**, enabled by default on Ubuntu and Debian, gives each program a profile of paths. A profile for nginx might allow `/var/www/** r,` and `/var/log/nginx/* w,`, where `**` matches any file at any depth under `/var/www`, `r` is read and `w` is write. The difference is that an SELinux label travels with the file, while AppArmor looks at the path: move the file and the AppArmor rule that applies to it changes.

> [!PROSES] Practice in Proses
> - [Mechanism against policy](proses:topic/prot-mechanism-policy) sends the same requests through one checking function under two sets of rules, so that only the rules differ.
> - [Mechanism or policy?](proses:exercise/prt-x-policy) asks which change a school should make to bar students from a folder on exam day.

<Quiz id="q2" />

## Splitting root: Linux capabilities {#linux-capabilities}

Root is all or nothing: a process with uid 0 passes every check, so a program that only needs to bind port 80 (ports below 1024 are privileged on Linux by default) is handed all of root. **Linux capabilities** split root's power into separate bits. Despite the name, they are privileges in the sense of the [section on roles](#rbac); they have nothing to do with the entries of a [capability list](/protection-and-the-access-matrix#storing). Some of them are `CAP_CHOWN` (bit 0), `CAP_KILL` (bit 5), `CAP_NET_BIND_SERVICE` (bit 10), `CAP_NET_RAW` (bit 13) and `CAP_SYS_ADMIN` (bit 21); current kernels define more than 40.

A process has three main sets. **Permitted** is what it may take, **effective** is what the kernel checks right now, and **inheritable** is what may pass across an `exec` to the next program. A program raises a bit in its effective set only when it needs it, and a bit dropped from the permitted set cannot be raised again, unless the process later execs a [setuid-root](/protection-and-the-access-matrix#unix-domains) program or one with file capabilities (which the bounding set and `PR_SET_NO_NEW_PRIVS`, below, rule out). A web server that holds only `CAP_NET_BIND_SERVICE` can bind port 80, and if it is hijacked it still cannot load [kernel modules](/a-brief-on-kinds-of-os-kernels#modules), set the clock or kill other users' processes.

Each set is a 64-bit mask in which bit $k$ is capability $k$. A permitted set with bits 0 and 10 has hex digit 2 equal to 4 and digit 0 equal to 1, so it reads 0x0401. Hex digit $k$ covers bits $4k$ to $4k+3$, and its values 1, 2, 4 and 8 stand for bits $4k$, $4k+1$, $4k+2$ and $4k+3$. If the effective set is empty, the program raises bit 10 before binding: port 80 now works, but `chown` still fails, because the kernel checks only the effective set.

**Problem.** On most Linux systems the kernel shows each process's sets as hex in the text file `/proc/<pid>/status`. A process shows `CapEff: 2420`. Can it bind port 443, send packets it builds itself on a raw socket as classic `ping` does, kill any process, or change a file's owner?

> [!SOLUTION] Show solution
>
> 1. Read the hex digits from the right: digit 0 is 0, digit 1 is 2, digit 2 is 4 and digit 3 is 2.
> 2. Digit 1 = 2 is binary 0010, bit $4 + 1 = 5$. Digit 2 = 4 is 0100, bit $8 + 2 = 10$. Digit 3 = 2 is bit $12 + 1 = 13$.
> 3. Bits 5, 10 and 13 are `CAP_KILL`, `CAP_NET_BIND_SERVICE` and `CAP_NET_RAW`. Port 443, raw packets and kill: yes. Bit 0 is clear, so changing the owner fails, even if the process has uid 0.
> 4. To keep only port binding, AND the mask with 0x400, which has only bit 10 set: $\texttt{0x2420} \mathbin{\&} \texttt{0x400} = \texttt{0x400}$. The trap is to count bits from 1, which turns bit 10 into bit 11 and misreads the mask.

The program below decodes the masks of this section.

```c title="capmask.c"
#include <stdio.h>

static const char *cap_name[64] = {
    [0] = "CAP_CHOWN",              [5] = "CAP_KILL",
    [10] = "CAP_NET_BIND_SERVICE",  [12] = "CAP_NET_ADMIN",
    [13] = "CAP_NET_RAW",           [21] = "CAP_SYS_ADMIN",
};

static void decode(unsigned long long mask)
{
    printf("%#06llx:", mask);
    for (int bit = 0; bit < 64; bit++)
        if (mask >> bit & 1)
            printf(" %d %s", bit, cap_name[bit] ? cap_name[bit] : "?");
    printf("\n");
}

int main(void)
{
    decode(0x0401);
    decode(0x2420);
    decode(0x2420 & 1ULL << 10);    /* keep only bit 10 */
    return 0;
}
```

```text output-of="capmask.c"
0x0401: 0 CAP_CHOWN 10 CAP_NET_BIND_SERVICE
0x2420: 5 CAP_KILL 10 CAP_NET_BIND_SERVICE 13 CAP_NET_RAW
0x0400: 10 CAP_NET_BIND_SERVICE
```

> [!DEEPER] Going deeper: bounding and ambient sets
>
> Besides permitted, effective and inheritable, Linux keeps two more sets per thread. The **bounding set** limits what any later `exec` can ever add to the permitted set, and bits dropped from it are gone for the process and its descendants. The **ambient set** carries capabilities across `exec` of a program that has no file capabilities of its own, which lets a launcher start an ordinary binary with, say, only `CAP_NET_BIND_SERVICE`. Files can carry capabilities as well, stored in an extended attribute, so a program can get one capability when executed without being setuid root.

**Darwin entitlements.** Apple's systems, built on the Darwin core, take a different route. A program lists the privileges it needs in an XML property list of key and value pairs, for example `com.apple.security.network.client` (open outgoing connections), `com.apple.security.network.server` (accept incoming ones) and `com.apple.security.device.camera` (use the camera), and gets nothing else. The list sits inside the program's [code signature](#code-signing), so changing it breaks the signature and a program cannot grant itself more. When the program asks for a privileged operation, the kernel or a system service checks the entitlement, and some entitlements Apple gives only to its own programs.

**System Integrity Protection** (SIP), introduced with OS X El Capitan, restricts root itself, even after every DAC check has passed. Root may not modify system directories such as `/System`, `/bin` and `/usr` (but `/usr/local` is outside the protection), may not attach a debugger to or inject code into system processes, and may not load unsigned kernel extensions, code that runs inside the kernel such as a driver. SIP can be turned off only from the recovery system, a separate small OS chosen at boot. Malware that becomes root through a bug still cannot change the OS on disk or return as part of the system after a reboot.

> [!PROSES] Practice in Proses
> - [setuid: running with the owner's rights](proses:topic/prot-setuid) follows a program that runs with its owner's rights and ends with a list of such programs found on the system.
> - [Writing a setuid program carefully](proses:exercise/prt-x-setuid-care) asks which design of a small setuid-root program follows least privilege best.

<Quiz id="q3" />

## System-call filters and sandboxes {#seccomp}

Normally a process may make any system call. Every call has a number (the [system-calls chapter](/system-calls#table-and-return) shows the kernel's table), which on x86-64 the process places in the `rax` register, and a **system-call filter** sits between the process and the kernel and examines the number and the arguments of each call. An allowed call proceeds; any other kills the process or returns an error. Linux calls this **seccomp** (secure computing mode). In its strict mode, which [the defenses chapter ran](/authentication-and-security-defenses#sandboxing), only `read`, `write`, `exit` and `sigreturn` (the return from a signal handler) are allowed. With **seccomp-BPF**, a small filter program decides; BPF, the Berkeley Packet Filter, is a language for small programs that run inside the kernel. A filter cannot be removed once installed; children inherit it, and it stays in force when the process calls exec to run another program. Browser renderer processes and every Android app use one, so a hijacked process can reach only a small part of the kernel.

**Problem.** On x86-64, an allow list holds `read` (0), `write` (1), `open` (2), `close` (3), `brk` (12, which grows the heap) and `exit_group` (231, which ends every thread of the process); anything else kills. An image converter calls `read`, `brk` and `write`, and then opens a log file in append mode with `fopen`. Which call is the last to run?

> [!SOLUTION] Show solution
>
> 1. `read` (0), `brk` (12) and `write` (1) are on the list and run.
> 2. `fopen` is a C library function. Current versions of glibc, the standard C library on Linux, implement it with the system call `openat`, which works like `open` but can also take a path relative to a directory, and whose number is 257.
> 3. 257 is not on the list, so the process dies at `openat`; `write` was the last call to run.
> 4. The trap is to reason that `open` is allowed, so `fopen` works. The filter sees only system-call numbers; function names do not reach it.

The program below installs that allow list. Instead of killing at once, its last rule sends the signal SIGSYS, and a handler prints the refused number. The filter is a list of instructions that the kernel runs on every call. `BPF_STMT` loads a value or returns a verdict; `BPF_JUMP` compares the loaded value with a constant and skips the given number of instructions, the first count if they are equal and the second if not. The first three instructions kill any call made with another architecture's numbering, such as a 32-bit call, where the numbers mean different calls. Each `ALLOW(nr)` is a pair: if the number equals `nr`, skip nothing and reach the return of `ALLOW`; otherwise skip that return and try the next pair. A number that matches no pair falls through to the last line.

```c id="filter-core"
#define ALLOW(nr) BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, (nr), 0, 1), \
                  BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW)

static struct sock_filter prog[] = {
    /* refuse anything that is not an x86-64 system call */
    BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, arch)),
    BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, AUDIT_ARCH_X86_64, 1, 0),
    BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_KILL_PROCESS),
    /* load the system-call number and compare it with the allow list */
    BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, nr)),
    ALLOW(SYS_read), ALLOW(SYS_write), ALLOW(SYS_open), ALLOW(SYS_close),
    ALLOW(SYS_brk), ALLOW(SYS_exit_group),
    BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_TRAP),     /* anything else */
};
```

<details><summary>Full program</summary>

```c title="filter.c"
#define _GNU_SOURCE
#include <linux/audit.h>
#include <linux/filter.h>
#include <linux/seccomp.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <unistd.h>

#define ALLOW(nr) BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, (nr), 0, 1), \
                  BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW)

static struct sock_filter prog[] = {
    /* refuse anything that is not an x86-64 system call */
    BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, arch)),
    BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, AUDIT_ARCH_X86_64, 1, 0),
    BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_KILL_PROCESS),
    /* load the system-call number and compare it with the allow list */
    BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, nr)),
    ALLOW(SYS_read), ALLOW(SYS_write), ALLOW(SYS_open), ALLOW(SYS_close),
    ALLOW(SYS_brk), ALLOW(SYS_exit_group),
    BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_TRAP),     /* anything else */
};

/* SECCOMP_RET_TRAP sends SIGSYS; report the refused number, then exit */
static void refused(int sig, siginfo_t *si, void *ctx)
{
    char msg[] = "refused system call ???\n";
    int nr = si->si_syscall;
    (void)sig;
    (void)ctx;
    msg[20] = (char)('0' + nr / 100);
    msg[21] = (char)('0' + nr / 10 % 10);
    msg[22] = (char)('0' + nr % 10);
    if (write(1, msg, sizeof msg - 1) < 0)
        _exit(2);
    _exit(1);
}

int main(void)
{
    struct sigaction sa = {0};
    sa.sa_sigaction = refused;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSYS, &sa, NULL);

    struct sock_fprog f = {sizeof prog / sizeof prog[0], prog};
    prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);
    if (prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &f) != 0)
        return 3;

    if (write(1, "filter installed\n", 17) < 0)
        return 2;
    FILE *log = fopen("log.txt", "a");      /* open is allowed ... */
    if (write(1, "fopen returned\n", 15) < 0)
        return 2;
    return log == NULL;
}
```

</details>

> [!REALRUN] On a real machine
>
> On an x86-64 Linux machine with a current glibc, the program prints:
>
> ```text output-of="filter.c"
> filter installed
> refused system call 257
> ```
>
> The second message never appears: `fopen` went through `openat`, number 257, and the handler ended the process with exit status 1. Before installing a filter, an unprivileged process must promise with `PR_SET_NO_NEW_PRIVS` that it will never gain privileges through `exec`, for example by running a setuid program; without that promise an unprivileged user could start a setuid program under a filter that makes it misbehave.

Proses runs an allow-list policy of the same shape on an image viewer. The viewer may call `read`, `write`, `open`, `close` and `exit`, may read under one folder and write only under that folder's `out` subfolder, and has no network. Of its eight requests, three are allowed and five are refused with the error `EPERM`. One refused request starts inside the allowed folder, climbs out with two `..` parts and ends at `/etc/passwd`; Proses resolves the path before it judges it. The filter above sees only call numbers, and a path is memory that an argument merely points to, so in a real system folder rules come from another layer, such as an AppArmor profile; Proses puts both kinds of rule in one policy.

<ProsesReplay input="verify/proses/viewer.json" label="Replay the viewer's sandbox in Proses" />

> [!DEEPER] Going deeper: the system-call table in xv6
>
> A filter needs a place in the kernel where the call number is already known. In xv6 on RISC-V, the user program puts the number in register `a7` and executes `ecall`. After the trap, [syscall()](xv6:kernel/syscall.c#syscall) reads the number from the saved registers and calls the handler found in [the table of handlers](xv6:concept/syscall-table). A number outside the table prints a message and returns an error to the caller. xv6 has no filter, so every process may use every call; a filter would sit between reading the number and calling the handler, which is roughly where Linux runs its seccomp filters.

**Sandboxing**, [met in the defenses chapter](/authentication-and-security-defenses#sandboxing), combines these tools: a process's limits are fixed before it starts, and it can never leave them. Android gives every app its own Linux user ID, an SELinux label (a shared domain for apps, with categories that keep each app's files apart) and a seccomp filter; Apple's app sandboxing, which a program turns on with an entitlement of its own, gives an app exactly its entitlements. An untrusted app must break through every layer, and each layer catches what the one inside it missed. The [practice chapter](/protection-practice#autograder) works out complete sandboxing for an autograder.

> [!PROSES] Practice in Proses
> - [What two processes share](proses:topic/prot-isolation) compares the user id, files, network and process ids of two processes, for three pairs, one of them two boxed services.
> - [What the box refuses](proses:exercise/prt-x-sandbox-set) lists six requests of a chart maker and asks which of them the box refuses.
> - [Count the paths between two services](proses:exercise/prt-x-isolate) asks how many things a web server and a database still share.

<Quiz id="q4" />

## Code signing {#code-signing}

A vendor computes a hash of the program file and signs the hash with its private key $d$, as in [digital signatures with RSA](/cryptography-for-operating-systems#signatures) ([why the hash is signed](/cryptography-for-operating-systems#hash-then-sign)). At load time the system computes the hash of the file again, recovers the original hash from the signature with the vendor's public key $e$, and runs the program only if the two are equal. Changing a single byte changes the hash, the comparison fails, and the system refuses to run the program. iOS runs only code signed through Apple, and 64-bit Windows loads only signed kernel drivers. The [defenses chapter](/authentication-and-security-defenses#code-signing) checked a genuine, a tampered and a re-signed file with toy RSA. A signature tells who wrote the code and that nobody changed it; it says nothing about whether the code is safe.

## Protection inside the language {#language-based}

Protection can also be declared in the program's types and enforced by the compiler. This goes further than the index checks of [safe languages](/the-security-problem-and-program-threats#more-layers). If a class makes `balance` private and offers only `deposit(amount)`, which checks the amount, then any other class that assigns to `balance` directly is rejected at compile time, and the check costs nothing at run time. Silberschatz compares this with kernel checks. The kernel is stronger for security, because a compiler's check trusts the compiler and the code that is loaded. The language is more flexible, and it is more efficient because a check needs no system call.

**Java** runs code in the Java virtual machine (JVM). Its class loader gives every class a **protection domain** (the [domain](/protection-and-the-access-matrix#domains) of the previous chapter, for Java code), a set of permissions chosen by where the code came from and who signed it. The JVM checks every reference: there is no pointer arithmetic and an integer cannot be turned into an object, so code cannot forge a reference. Before a protected operation, the library calls `checkPermission`, which performs **stack inspection**: it walks the call stack from the top down, and every frame's domain must hold the permission. A frame marked with `doPrivileged` stops the walk ("do not look at my callers"), but its own domain must still hold the permission.

![Two call stacks side by side, each with three frames, growing upwards. Stack A: main in App at the bottom, LogLib.log with doPrivileged in the middle, FileOutputStream in system code at the top. Walking down from the top, FileOutputStream passes, LogLib.log passes and stops the walk, and main is never examined: allowed. Stack B: main in App, LogLib.dump without doPrivileged, FileOutputStream. FileOutputStream passes, LogLib.dump passes, the walk continues to main, which lacks the permission: denied.](figures/stack-walk.svg)

*Figure 2. The same library, the same file, two outcomes. Only doPrivileged decides whether the walk reaches main.*

In Figure 2, App may read only `/tmp`, LogLib may write under `/var/log/app`, and system code may do anything. Both stacks try to write a file in `/var/log/app`. In stack A the walk stops at `LogLib.log`, so the request is allowed. In stack B, `LogLib.dump` has no `doPrivileged`, the walk reaches `main`, App lacks the permission, and the request is denied.

**Problem.** Game has no permissions, FontLib may read `/fonts`, and system code may read `/fonts` and `/home`. `FontLib.loadFont` uses `doPrivileged` and `FontLib.readAny` does not. Decide each request, with the frames listed from the bottom of the stack to the top: (1) Game → loadFont → FileInputStream on a font; (2) Game → FileInputStream on a font; (3) Game → readAny → FileInputStream on a font; (4) Game → loadFont → FileInputStream on a file in `/home`.

> [!SOLUTION] Show solution
>
> 1. Allow. FileInputStream (system) passes; loadFont (FontLib) holds `/fonts` and is privileged, so the walk stops and Game is never examined.
> 2. Deny. FileInputStream passes, then Game holds nothing.
> 3. Deny. FileInputStream and FontLib pass, but readAny is not privileged, so the walk reaches Game.
> 4. Deny. FileInputStream passes, but FontLib has no right on `/home`, privileged or not.
> 5. Case 3 is the trap: FontLib may read fonts, yet readAny fails. Case 4 shows that `doPrivileged` never grants more than the frame's own domain holds.

Recent Java releases have deprecated the Security Manager and then disabled it for good, but stack inspection remains the idea the textbook teaches, and it reappears wherever a library must act for a less trusted caller.

<Quiz id="q5" />

## Who decides, and what each mechanism limits {#comparison}

| Mechanism | Who decides | What it limits |
|---|---|---|
| RBAC | the administrator, per role | which privileges a user's active role holds |
| MAC labels | the system policy, on every access, root included | which flows between labels are allowed |
| Linux capabilities | the program, by dropping bits | which parts of root it keeps |
| entitlements and SIP | the vendor: entitlements inside the program's signature, SIP built into the OS | what a program, or root, may touch |
| system-call filter | the program, before it runs untrusted work | which kernel calls remain |
| code signing | the vendor and the system's trust rules | which code may run at all |
| language checks | the compiler and the runtime | access inside one process |

No single mechanism covers everything, which is why systems stack them in layers, as the [defense-in-depth arithmetic](/protection-and-the-access-matrix#principles) predicted. The [protection practice chapter](/protection-practice) practises the access-matrix operations on fresh matrices, drills roles, labels, capability masks and seccomp filters in [its mechanisms section](/protection-practice#mechanisms), and works out sandboxing for an autograder from these parts, and the [chapter on virtual machines](/protection-virtual-everything) takes the [ring −1](/protection-and-the-access-matrix#rings) idea to a whole guest operating system.

## Sources {#sources}

- A. Silberschatz, P. B. Galvin and G. Gagne, *Operating System Concepts*, chapter "Protection": role-based access control, mandatory access control, capabilities, system-call filtering, sandboxing, code signing and language-based protection.
- D. E. Bell and L. J. LaPadula, "Secure Computer Systems: Mathematical Foundations", MITRE Technical Report 2547, 1973.
- K. J. Biba, "Integrity Considerations for Secure Computer Systems", MITRE Technical Report 3153, 1977.
- The Linux manual pages capabilities(7) and seccomp(2), and the kernel's seccomp filter documentation.
