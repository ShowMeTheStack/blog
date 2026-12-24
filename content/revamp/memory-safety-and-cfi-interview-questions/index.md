---
title: "Memory Safety and Control-Flow Integrity in Interview Questions"
slug: "memory-safety-and-cfi-interview-questions"
date: "2026-12-24"
updated: "2026-12-24"
description: "Thirty-one interview questions on memory-safety errors, canaries, W^X and ASLR, code reuse and data-only attacks, CFI precision, RISC-V landing pads and shadow stacks, Intel CET, Arm BTI and pointer authentication, memory tagging, hardware CFI monitors, data-flow integrity, information-flow tracking and control-flow attestation, each with a worked answer that links to the chapter teaching it."
tags: [hardware-security, interview-questions, memory-safety, cfi, zicfilp, zicfiss, cet, pointer-authentication, mte, dfi, dift, control-flow-attestation]
series: "hardware-security"
series_order: 70
teaches: [hws-question-bank-memory-safety-and-cfi]
mentions: [hws-spatial-vs-temporal-errors, hws-non-control-data-attacks, hws-lpad-instruction, hws-intel-cet, hws-trace-based-cfi, hws-dift-taint-propagation]
prerequisites: [control-flow-attestation]
merged_from: []
---

Interviews for platform-security, compiler and secure-hardware roles keep returning to one chain of events. A write lands outside its object or outside the object's lifetime, a saved value changes, and the program later uses that value. Part VII of this course followed the chain from the bug itself to the defences that act at each step, in software and in hardware, on RISC-V, x86 and Arm. This chapter collects thirty questions on that material and ends with a whiteboard design. Each question comes first and its worked answer sits in a box underneath, so you can try it on paper before you compare. Every answer links to the chapter that teaches the idea in depth. Four short Python programs work out the numbers that need more than a line of arithmetic; they model the toy programs and the rules of the earlier chapters, and every result they print is simulated. Within each group the questions move from definitions to cost and design.

**Prerequisites:** Part VII of this series, from [memory-safety errors on RISC-V](/memory-safety-errors-on-riscv) to [control-flow attestation](/control-flow-attestation).

## Memory-safety errors and the classic mitigations {#errors}

The first five questions are about the bug itself and the three mitigations that ship almost everywhere: stack canaries, W^X and address randomisation. Interviewers use them to check that you can place a defence on the path from a bug to an exploit.

### Question 1. Spatial or temporal? {#spatial-temporal}

Classify each bug as a spatial or a temporal memory-safety error, and say whether a heap monitor that tracks every `malloc` and `free` notices it. (a) A loop writes `name[8]` in a heap structure that holds `char name[8]` followed by `int admin`. (b) A block is freed, a new block of the same size is allocated, and the program reads through the old pointer. (c) A function returns the address of its local array and the caller writes through it. (d) The same pointer is passed to `free` twice.

> [!SOLUTION] Show solution
>
> 1. An access is spatially safe if it stays inside the bounds of the object its pointer came from, and temporally safe if it happens during that object's lifetime. The two properties are independent, so a bounds check gives no temporal safety and a lifetime check gives no spatial safety ([spatial and temporal errors](/memory-safety-errors-on-riscv#spatial-temporal)).
> 2. (a) is spatial. `name[8]` is the first byte past the 8-byte array, which is the lowest byte of `admin` on little-endian RISC-V, so writing the letter A, 0x41, makes `admin` equal to 65. The write stays inside the 12-byte allocation, so a monitor that only asks whether an access lands in an allocated block sees nothing. Brohet and Regazzoni's survey of RISC-V defences makes this point about ARMOR, a hardware heap monitor of this kind.
> 3. (b) is temporal. The allocator hands the freed block to the next request of the same size, so the old pointer now aliases a live object of someone else's choosing. A heap monitor notices the read only while the block is still free; once it has been handed out again, the access lands in allocated memory and passes.
> 4. (c) is temporal: the array's lifetime ended when the function returned. A heap monitor does not watch the stack at all.
> 5. (d) is temporal. The allocator's lists then hold one block twice, so two later `malloc` calls can return the same memory. The C library detects some double frees and aborts, but not all.
> 6. The C standard makes all four undefined behaviour, so neither the compiler nor the library owes the program anything afterwards.

### Question 2. How far is the return address? {#frame-offset}

The unoptimised RISC-V build of `greet`, which copies a name into `char buf[16]` with `strcpy`, starts with `addi sp,sp,-48`, `sd ra,40(sp)`, `sd s0,32(sp)` and `addi s0,sp,48`, and forms the address of `buf` with `addi a5,s0,-32`. It is entered with `sp` = 1024. Where are `buf` and the saved `ra`? What is the shortest name that changes the saved `ra`, and the shortest that replaces all eight of its bytes with characters of the name?

The program below copies names of growing length into a model of the frame until the saved value changes. Its output also answers Questions 3, 8 and 9 and part of Question 10.

```python id="frame-core"
def copy(mem, base, text):
    """strcpy: every character, then the terminating zero byte."""
    for i, b in enumerate(text.encode() + b'\0'):
        mem[base + i] = b


def word(mem, addr, size):
    return int.from_bytes(bytes(mem.get(addr + i, 0) for i in range(size)), 'little')


def shortest(base, slot, size, init):
    """Shortest name that changes the value in slot .. slot + size - 1, and shortest that fills it with characters."""
    n = 0
    while True:
        mem = dict(init)
        copy(mem, base, 'A' * n)
        if word(mem, slot, size) != word(init, slot, size):
            break
        n += 1
    return n, slot + size - base
```

<details><summary>Full program</summary>

```python id="frame-full"
"""Overflow arithmetic for the memory-safety and code-reuse questions: where a copy of n characters lands in a
stack frame or a structure, which saved value it changes, and what the bytes become. Memory is a dictionary of
byte addresses; data is little-endian, as on RISC-V Linux. The frames and structures are the toy programs of
this part at friendly addresses. Nothing here is random."""


def copy(mem, base, text):
    """strcpy: every character, then the terminating zero byte."""
    for i, b in enumerate(text.encode() + b'\0'):
        mem[base + i] = b


def word(mem, addr, size):
    return int.from_bytes(bytes(mem.get(addr + i, 0) for i in range(size)), 'little')


def shortest(base, slot, size, init):
    """Shortest name that changes the value in slot .. slot + size - 1, and shortest that fills it with characters."""
    n = 0
    while True:
        mem = dict(init)
        copy(mem, base, 'A' * n)
        if word(mem, slot, size) != word(init, slot, size):
            break
        n += 1
    return n, slot + size - base


def frame(buf, canary=None):
    """The saved ra of greet's frame is at 1016; with the protector a canary whose lowest byte is 0 sits at canary."""
    init = {1016 + i: 0x10 + i for i in range(8)}                 # some return address, no zero bytes
    if canary is not None:
        init.update({canary + i: (0x00 if i == 0 else 0x5A) for i in range(8)})
    return init


if __name__ == '__main__':
    print('greet without the protector: buf at 992, saved ra at 1016')
    print('  changes ra: %d chars, fills ra: %d chars' % shortest(992, 1016, 8, frame(992)))
    print('greet with the strong protector: buf at 984, canary at 1000, saved ra at 1016')
    print('  changes the canary: %d chars, changes ra: %d chars'
          % (shortest(984, 1000, 8, frame(984, 1000))[0], shortest(984, 1016, 8, frame(984, 1000))[0]))
    req = {2016 + i: b for i, b in enumerate((0x1040).to_bytes(8, 'little'))}   # reply = &polite
    n16, _ = shortest(2000, 2016, 8, req)
    mem = dict(req)
    copy(mem, 2000, 'A' * 23)
    print('struct request at 2000, reply at 2016: changes reply: %d chars; 23 chars give %#018x'
          % (n16, word(mem, 2016, 8)))
    con = {}
    copy(con, 0, 'pin ' + '0' * 13)
    print('console: line[16] then int flag; "pin " + 13 zeros sets the flag to %d (%#x)' % (word(con, 16, 4),
                                                                                              word(con, 16, 4)))
    print('leak: %#x - %#x = %#x' % (0x2d1a10, 0xda10, 0x2d1a10 - 0xda10))
```

</details>

```text id="frame-out"
greet without the protector: buf at 992, saved ra at 1016
  changes ra: 24 chars, fills ra: 32 chars
greet with the strong protector: buf at 984, canary at 1000, saved ra at 1016
  changes the canary: 17 chars, changes ra: 32 chars
struct request at 2000, reply at 2016: changes reply: 16 chars; 23 chars give 0x0041414141414141
console: line[16] then int flag; "pin " + 13 zeros sets the flag to 48 (0x30)
leak: 0x2d1a10 - 0xda10 = 0x2c4000
```

> [!SOLUTION] Show solution
>
> 1. The prologue moves `sp` down by 48 bytes to 976, stores `ra` at $976 + 40 = 1016$ and the caller's `s0` at $976 + 32 = 1008$, and sets `s0` to 1024. Then `buf` is at $1024 - 32 = 992$ and occupies 992 to 1007 ([the RISC-V frame](/memory-safety-errors-on-riscv#frame)).
> 2. The distance from `buf` to the saved `ra` is
>
>    $$
>    (s_0 - 8) - (s_0 - 32) = 24 \text{ bytes.}
>    $$
>
> 3. A name of $L$ characters makes `strcpy` write $L + 1$ bytes, from 992 to $992 + L$. The terminating zero reaches the saved `ra` when $992 + L = 1016$, so $L = 24$. Data is little-endian, so that one zero byte replaces the lowest byte of the return address.
> 4. To cover 1016 to 1023 with characters, the last character must land on 1023: $992 + L - 1 = 1023$, so $L = 32$. The program prints both values.
> 5. Bytes 24 to 31 of the input then become the value that `ret` loads into the program counter. Under `qemu-riscv64` a name of 40 A's ends in `SIGSEGV`, because `ret` jumps to an address made of 0x41 bytes where nothing is mapped ([what a long name does](/memory-safety-errors-on-riscv#overflow)).

### Question 3. A canary with a zero byte {#canary}

With `-fstack-protector-strong`, the frame of `greet` grows to 64 bytes, `buf` moves to `s0 - 40` and the canary sits at `s0 - 24`, directly above `buf`; the saved `ra` stays at `s0 - 8`. A 16-character name returns normally and a 17-character name aborts with exit status 134. Explain both results. Then explain how an attacker learns a 64-bit canary from a server that forks one child per connection, how many attempts that takes at most, and what removes the shortcut.

> [!SOLUTION] Show solution
>
> 1. With `s0` = 1024, `buf` occupies 984 to 999, the canary 1000 to 1007 and the saved `ra` 1016 to 1023 (Figure 1). Any contiguous overflow from `buf` toward the saved registers crosses the canary first ([stack canaries](/memory-safety-errors-on-riscv#canary)).
> 2. A 16-character name writes 17 bytes, 984 to 1000. Its terminating zero lands on the canary's lowest byte, which the GNU C library always sets to zero, so the canary keeps its value and the check before `ret` passes.
> 3. A 17-character name puts its seventeenth character on byte 1000, so the canary changes. The epilogue's comparison fails, `__stack_chk_fail` aborts the process with `SIGABRT`, signal 6, and the shell reports $128 + 6 = 134$. The program's output line confirms that 17 is the shortest name that changes the canary.
> 4. The zero byte is deliberate: `strcpy` stops at a zero, so an overflow through a string function cannot write the canary back intact behind it, and a string read cannot print it out.
> 5. The canary is chosen once per process and inherited by every child of `fork`. Bittau and colleagues' "Hacking Blind" (2014) overwrites only the first unknown canary byte: the child survives exactly when the guess is right. Seven bytes are random, so the attack needs at most $7 \times 256 = 1792$ attempts, and on average $7 \times (256 + 1)/2 = 899.5$, against about $2^{56}$ for a blind guess of all seven ([guessing a canary](/memory-safety-errors-on-riscv#canary)).
> 6. Re-randomising the canary in each child, or executing a fresh program per connection, makes every guess independent again. The canary also misses arbitrary writes that skip it, leaks of its value, damage used before the return, heap overflows and corrupted function pointers.

![Two columns of 8-byte stack slots at addresses 1016 down to 960, higher addresses at the top, both with s0 = 1024. Left, no protector, a 48-byte frame: saved ra at 1016, saved s0 at 1008, buf from 992 to 1007, the spilled name at 984 and an unused slot at 976; an arrow marks 24 bytes from the start of buf to the saved ra. Right, strong protector, a 64-byte frame: saved ra at 1016, saved s0 at 1008, the canary at 1000 with its lowest byte zero, buf from 984 to 999, an unused slot at 976, the spilled name at 968 and an unused slot at 960; an arrow marks 32 bytes from buf to the saved ra, crossing the canary.](figures/frames.svg)

*Figure 1. The frame of `greet` without and with the stack protector.*

### Question 4. Guessing a randomised address {#aslr}

On RV64 Linux the kernel shifts the area where libraries are mapped by a random number of 4 KiB pages, 18 bits of randomness by default. (a) How many positions are there, and over how much memory? (b) What is the expected number of blind guesses for one address if every wrong guess crashes the program and it restarts with a fresh layout, and if the target is a forking server whose children keep the layout? (c) Where does the maximum of 24 bits with Sv39 come from, and what does RV32 get by default?

> [!SOLUTION] Show solution
>
> 1. There are $2^{18} = 262144$ positions, spread over $2^{18} \times 2^{12} = 2^{30}$ bytes, 1 GiB ([ASLR](/memory-safety-errors-on-riscv#aslr)).
> 2. With a fresh layout after each crash, every guess is an independent trial that succeeds with probability $1/262144$, so the expected number of guesses is 262144.
> 3. A forking server keeps the layout, so the attacker tries each position once. The right one is equally likely to be at any place in the order, so on average
>
>    $$
>    \frac{262144 + 1}{2} = 131072.5
>    $$
>
>    guesses are needed, about $2^{17}$. Re-randomisation therefore less than doubles the work. Shacham and colleagues made this point in 2004: on 32-bit Linux with PaX ASLR their attack faced 16 bits, $(65536 + 1)/2 = 32768.5$ expected guesses against a forking server, and took 216 seconds on average against Apache.
> 4. The kernel computes the maximum as the virtual-address bits minus the page-offset bits minus 3: $39 - 12 - 3 = 24$. On RV32 the default is 8 bits, only 256 positions.
> 5. More bits slow guessing; they do nothing against a leak, which reveals a whole region at once (Question 10).

### Question 5. Three cheap mitigations, priced {#mitigation-cost}

Place stack canaries, W^X and ASLR on the steps of the Eternal War model, and for each say what it costs and what it misses. Explain why full memory safety, which would stop every attack at the first step, was not what got deployed. Then give the evidence from microcontrollers, which have no MMU and no ASLR.

> [!SOLUTION] Show solution
>
> 1. Szekeres, Payer, Wei and Song's model (2013) has six steps: (1) a pointer goes out of bounds or dangles; (2) it is used to write or read; (3) the attacker modifies code, a code pointer or a data variable, or outputs data; (4) the attacker supplies a value that works, which needs addresses; (5) the program uses the corrupted value, for a code pointer at an indirect transfer; (6) the attacker's code runs ([the Eternal War model](/memory-safety-errors-on-riscv#eternal-war)).
> 2. A canary detects at step 5, for one code pointer: the return address of the current function. The model's survey lists 0% average and 5% worst-case overhead. It misses arbitrary writes, leaks, damage used before the return and the heap.
> 3. W^X acts at step 6 against injected code and costs 0% for ordinary programs; the cost falls on just-in-time compilers, which must switch pages between writable and executable with a system call. It misses code reuse and data-only attacks.
> 4. ASLR acts at step 4 and costs 0% for libraries, heap and stack; position-independent executables cost 10% on average and 26% at most on 32-bit x86, where they give up a scarce register, and little on RISC-V, which addresses relative to the pc with `auipc`. It misses leaks and repeated guessing.
> 5. SoftBound with CETS, which checks both bounds and lifetimes, averaged 116% extra run time and up to 300%. The deployed defences are the cheap ones late in the chain, and none of them touches steps 1 to 3: the overflow still happens and the saved `ra` still changes.
> 6. On a microcontroller, W^X comes from PMP: flash readable and executable, RAM readable and writable, and a fetch from RAM raises an instruction access fault, exception code 1 ([microcontrollers](/memory-safety-errors-on-riscv#embedded)). Roascio, Maunero and Costa ran the 105 attack combinations of the Em-RIPE benchmark on 32-bit Arm microcontrollers in 2026. The canary alone stopped 15 ($15/105 = 14.3\%$), execute-never alone 70 (66.7%), both together 85 (81.0%), and the authors' CFI monitor all 105. The 20 that survived both cheap defences were code-reuse attacks.

<Quiz id="q1" />

## Code reuse, data-only attacks and leaks {#reuse}

The next five questions follow the attacker once W^X forbids new code, first into code reuse and then away from code pointers altogether.

### Question 6. Why W^X does not stop code reuse {#wx}

Explain why a system with W^X on every page is still open to return-oriented programming. Then explain what changes on RISC-V, where `ret` is `jalr x0, 0(ra)` and reads no memory: which instruction sequences are useful gadgets there?

> [!SOLUTION] Show solution
>
> 1. A program's code can be changed in three ways: corruption overwrites instructions, injection writes new ones into data and jumps there, and reuse runs instructions already in memory in a new order. W^X stops the first two ([three ways](/code-reuse-attacks-and-their-defences#three-ways)).
> 2. Code reuse writes only data, such as return addresses, function pointers and dispatch tables, and every instruction it runs sits in a page that is legitimately executable. W^X answers whether some bytes may be executed. It does not ask who wrote a code pointer or whether its target is one the program meant to reach ([why W^X is not enough](/code-reuse-attacks-and-their-defences#wx-not-enough)).
> 3. In return-oriented programming the stack becomes the program: the overflow writes a list of gadget addresses, each gadget does a small piece of work and ends in a return, and the return fetches the next address ([ROP](/code-reuse-attacks-and-their-defences#rop)).
> 4. On RISC-V a sequence ending in `ret` helps the attacker only if something before it loads `ra` from memory the attacker wrote. Epilogues of non-leaf functions do exactly that: they reload `ra` and the saved registers from the frame, move `sp` up and return. A leaf function's `ret` is useless unless `ra` is already under control.
> 5. Fixed-length instructions do not prevent the attack. Buchanan and colleagues built a Turing-complete gadget set on SPARC in 2008, and two 2020 studies reached the same result for RISC-V (Jaloyan and colleagues, and a preprint by Gu and Shacham).

### Question 7. Instructions nobody wrote {#gadgets}

In 1000 bytes of code, at how many places can an instruction start on x86, on RISC-V with the C extension and on RISC-V without it? Shacham found 5,483 bytes with the value `c3`, the x86 return opcode, in 975,626 bytes of library code, and 3,429 of them were real return instructions. What fraction were unintended? Finally, why is a jump into the middle of `lui a0, 0x80820` dangerous on a core with C?

> [!SOLUTION] Show solution
>
> 1. x86 instructions vary in length and nothing marks where one ends, so all 1000 byte offsets are possible starts. With C, IALIGN is 16 and an instruction may start at any even address: $1000/2 = 500$. Without C, every instruction is 32 bits and starts at a multiple of 4: $1000/4 = 250$ ([what compressed instructions change](/code-reuse-attacks-and-their-defences#compressed)).
> 2. Unintended `c3` bytes number $5483 - 3429 = 2054$, so the fraction is $2054/5483 \approx 37\%$. A `c3` occurred once in every $975626/5483 \approx 178$ bytes, more often than the one in 256 of random bytes, because real returns are common ([gadgets](/code-reuse-attacks-and-their-defences#gadgets)).
> 3. `lui` is U-type: the immediate 0x80820 fills bits 31 to 12, so the upper halfword of the instruction is 0x8082, and that halfword is the encoding of `c.jr ra`, the compressed `ret`. Memory holds the lower halfword first, so a jump to the instruction's address plus 2 runs a return that no compiler emitted.
> 4. Without C, a jump to an address 2 past a multiple of 4 raises an instruction-address-misaligned exception, so every gadget is an intended one. SPARC showed that intended gadgets suffice. Alignment shrinks the attacker's choice of starting points without removing it, and the landing-pad extension turns the same idea to the defender's side (Question 16).

### Question 8. A function pointer after a buffer {#forward-edge}

A structure at address 2000 on RV64 holds `char name[16]` followed by a function pointer `reply`. The program copies a name into it with `strcpy` and then calls `r.reply(r.name)`. What is the shortest name that changes `reply`? What does `reply` hold after a name of 23 A's? Why does `-fstack-protector-strong` change nothing here, and which kind of code reuse does this corruption begin?

> [!SOLUTION] Show solution
>
> 1. `name` occupies 2000 to 2015 and the 8-byte pointer 2016 to 2023 ([a corrupted forward edge](/code-reuse-attacks-and-their-defences#jop)).
> 2. A name of $L$ characters writes 2000 to $2000 + L$. The terminating zero reaches the pointer's lowest byte at $L = 16$, as the program prints; the pointer holds a code address whose lowest byte is not zero, so the zero changes it.
> 3. With 23 A's, the first 16 fill `name`, the next 7 cover 2016 to 2022 with 0x41, and the terminator lands on 2023, the highest byte. Read little-endian, `reply` holds 0x0041414141414141, an address where nothing is mapped.
> 4. The call loads the pointer and executes `jalr ra` through it; nothing is mapped at that address, the fetch faults and the process dies by `SIGSEGV`, signal 11, exit status $128 + 11 = 139$.
> 5. The canary sits above the 24-byte structure and is checked only when the function returns. The copy never leaves the structure, and the call happens before the return.
> 6. Aimed at the start of a function, the pointer gives return-into-libc through a forward edge. Aimed into the middle of one, it starts jump-oriented or call-oriented programming, where a dispatcher gadget walks a dispatch table and functional gadgets end in indirect jumps or calls. A shadow stack sees none of this. Landing pads stop the jumps into the middle of a function, and labels narrow which function starts a call site may reach; pointer authentication on the function pointer or capabilities make the overwritten pointer itself unusable.

### Question 9. A flag that no jump reveals {#flag}

A door controller reads a console line into `char line[16]` with the conversion `%[^\n]`, which has no width, and keeps `int authenticated` right after the buffer in the same structure. The attacker types `pin` and a space followed by thirteen zeros, a wrong PIN, and then `open`. What does the flag hold? Why do ASLR, a CFI policy built from the program's exact control-flow graph, and a heap monitor all miss the attack? Give two cheap hardening rules.

> [!SOLUTION] Show solution
>
> 1. The line has $4 + 13 = 17$ characters. `scanf` stores them in bytes 0 to 16 and the terminating zero in byte 17. Byte 16 is the lowest byte of the flag, and it receives the digit 0, code 0x30, so the flag becomes 48, which C treats as true ([a flag one byte past a buffer](/data-oriented-attacks-and-information-leaks#toy)).
> 2. ASLR moves whole regions, and the flag lies at a fixed distance from the buffer inside one structure, so no address is needed.
> 3. Every branch the program takes, the wrong-PIN test and then the true side of the flag test, is one an honest session also takes. The flag is non-control data, and a CFI policy of any precision accepts the run ([control data and non-control data](/data-oriented-attacks-and-information-leaks#two-kinds)).
> 4. The write never leaves the allocation, so a monitor that knows only where allocations start and end sees an ordinary access.
> 5. Hardening: bound the conversion with `%15[^\n]`, which stores at most 15 characters and the zero; keep security-critical values short-lived, for example by clearing the flag right after the vulnerable read, the lifetime rule of Chen and colleagues (2005); and on a microcontroller keep such a flag in memory that only machine mode may write, enforced by PMP.

### Question 10. Data-oriented programming and leaks {#dop-leaks}

(a) What are a data-oriented gadget and a gadget dispatcher, and why did Hu and colleagues' attack on ProFTPD work with ASLR enabled although it never sent an address over the network? (b) A leak returns a pointer, 0x2d1a10, which the library file places 0xda10 bytes past the library's start. Where is the library loaded? (c) Why is an over-read such as Heartbleed invisible to canaries, W^X and CFI, and how many bytes could one heartbeat request return?

> [!SOLUTION] Show solution
>
> 1. A data-oriented gadget is a short piece of the program's own code that does one simple operation through pointers the attacker can influence, such as `*p = *q` or `*p += *q`. A gadget dispatcher is a loop whose iterations the attacker can keep going, typically a server's request loop, which runs a gadget each time with freshly corrupted pointers ([data-oriented programming](/data-oriented-attacks-and-information-leaks#dop)).
> 2. In 2016, Hu, Shinde, Adrian, Chua, Saxena and Liang found 7518 such gadgets and 5052 dispatchers in nine x86 programs. Their ProFTPD attack reached the private key through a chain of 8 pointers, 7 of them at randomised addresses. The attacker's requests held only fixed addresses, and the program's own load gadget followed the randomised pointers inside the process, so the randomisation never had to be broken.
> 3. (b) Randomisation moves a library as a whole, so the base is the leaked pointer minus its offset in the file:
>
>    $$
>    \mathtt{0x2d1a10} - \mathtt{0xda10} = \mathtt{0x2c4000},
>    $$
>
>    and every function sits at that base plus its own offset ([information leaks](/data-oriented-attacks-and-information-leaks#leaks)).
> 4. (c) An over-read corrupts nothing and changes no jump; in the Eternal War model a leak leaves the chain right after step 3. Heartbleed copied as many bytes as the 16-bit `payload_length` field asked for, up to $2^{16} - 1 = 65535$, whatever the real payload's length. The fix is one comparison against the real length.
> 5. Strackx and colleagues called the dependence of ASLR, canaries and pointer encryption on secrets kept in memory the memory secrecy assumption (2009). A leak breaks it, and a leak that can be repeated also defeats fine-grained randomisation, as Snow and colleagues showed with just-in-time code reuse in 2013.

Figure 2 collects the toy attacks of this part and the defences that the remaining questions examine. The five columns are the overflow into `greet`'s saved `ra` (Question 2), into the `reply` pointer (Question 8), into the console flag (Question 9), the data-oriented request loop and the over-read of a session key (Question 10).

![A grid with nine defences as rows and five attacks as columns: greet's return address, the reply pointer, the console flag, the data-oriented loop and the over-read. Bounds checks: yes in all five columns. Stack canary: yes for greet only. W^X: no in every column. ASLR: partly for greet and reply, no for the flag, the loop and the over-read. Shadow stack: yes for greet only. Landing pads: partly for reply only. Software DFI: yes for greet and the loop, partly for reply and the flag, no for the over-read. DIFT with Suh's policy: yes for greet, reply and the loop, no for the flag and the over-read. Attestation: reports greet and reply, no for the flag, the loop and the over-read.](figures/defence-grid.svg)

*Figure 2. Which defence stops which toy attack. "Part" means only in some forms or designs, as the answers explain; "report" means detected after the fact.*

<Quiz id="q2" />

## Control-flow integrity in principle {#cfi}

Five questions on the policy side of CFI: which transfers it checks, how precise a policy is and how to measure it, how labels and shadow stacks enforce it, and what passes every check.

### Question 11. Which transfers does CFI check? {#edges}

On RISC-V, `jal`, `beq`, `jalr ra, 0(a5)`, `jalr x0, 0(a4)` and `ret` all change the program counter. Which of them does a CFI scheme check? Which are forward edges and which backward? Why do the two kinds need different mechanisms?

> [!SOLUTION] Show solution
>
> 1. `jal` and `beq` are direct: the target is an offset inside the instruction, and code pages cannot be written, so a memory bug cannot change it and no check is needed ([which transfers](/control-flow-integrity-principles#transfers)).
> 2. `jalr ra, 0(a5)` writes the link register and jumps through a loaded pointer: an indirect call, a forward edge. `jalr x0, 0(a4)` is an indirect jump, such as a `switch` table or a tail call, also forward. `ret` is `jalr x0, 0(ra)`, a backward edge.
> 3. The legitimate targets of a forward edge can be computed before the program runs, from the control-flow graph and a points-to analysis. The legitimate target of a return depends on which caller entered the function this time, which only the running program knows, so returns need a run-time record such as a shadow stack.
> 4. Every code-reuse attack needs at least one indirect transfer whose target the attacker controls: ROP corrupts returns, JOP and COP corrupt forward edges.

### Question 12. Three policies on one program {#policies}

A program takes the address of six functions: `add`, `sub` and `mul` of type `int (int, int)`, `show` and `log_err` of type `void (int)`, and `quit` of type `void (void)`. It has three indirect call sites. S1 calls through an `int (*)(int, int)` pointer that a points-to analysis shows can hold `add` or `sub`; S2 calls through a `void (*)(int)` pointer that can hold only `show`; S3 calls through a `void (*)(void)` pointer that can hold only `quit`. How many targets do the coarse, type-based and fine policies allow at each site? With 1024 bytes of RISC-V code with compressed instructions, what is the AIR of each policy, and what does the comparison say about the metric?

The program below computes the target sets and the AIR. Its output also answers Questions 13, 16 and 18.

```python id="cfi-core"
def allowed(site, policy):
    typ, pts = SITES[site]
    if policy == 'coarse':
        return set(FUNCS)
    if policy == 'type':
        return {f for f, t in FUNCS.items() if t == typ}
    return pts


def air(policy, S):
    return sum(1 - len(allowed(s, policy)) / S for s in SITES) / len(SITES)


def lp_expected(op, rs1):
    """Zicfilp: jalr, c.jr and c.jalr set ELP unless rs1 is x1, x5 or x7."""
    return op in ('jalr', 'c.jr', 'c.jalr') and rs1 not in (1, 5, 7)


def lpad(label):
    return (label << 12) | 0x17                       # auipc x0, label
```

<details><summary>Full program</summary>

```python id="cfi-full"
"""CFI questions worked by code: target sets of three forward-edge policies and their AIR, label classes when two
call sites share a target, the landing-pad rule of Zicfilp (which jalr sets ELP, the lpad encoding, the check at
the target, a pad hidden inside a lui), and shadow-stack pushes and checks of Zicfiss on RV64 and RV32.
The toy programs are invented; the rules follow the RISC-V CFI chapter of the unprivileged specification."""

FUNCS = {'add': 'int(int,int)', 'sub': 'int(int,int)', 'mul': 'int(int,int)',     # address-taken functions
         'show': 'void(int)', 'log_err': 'void(int)', 'quit': 'void(void)'}
SITES = {'S1': ('int(int,int)', {'add', 'sub'}),                                   # site: pointer type, points-to
         'S2': ('void(int)', {'show'}),
         'S3': ('void(void)', {'quit'})}


def allowed(site, policy):
    typ, pts = SITES[site]
    if policy == 'coarse':
        return set(FUNCS)
    if policy == 'type':
        return {f for f, t in FUNCS.items() if t == typ}
    return pts


def air(policy, S):
    return sum(1 - len(allowed(s, policy)) / S for s in SITES) / len(SITES)


def lp_expected(op, rs1):
    """Zicfilp: jalr, c.jr and c.jalr set ELP unless rs1 is x1, x5 or x7."""
    return op in ('jalr', 'c.jr', 'c.jalr') and rs1 not in (1, 5, 7)


def lpad(label):
    return (label << 12) | 0x17                       # auipc x0, label


def lands(addr, word, x7):
    """The instruction at a target while ELP = 1: an aligned lpad whose label is 0 or equals x7[31:12]."""
    if word & 0xFFF != 0x017 or addr % 4:
        return 'fault: cause 18, tval 2'
    label = word >> 12
    return 'ok' if label in (0, (x7 >> 12) & 0xFFFFF) else 'fault: cause 18, tval 2'


def label_pairs(sites, merge):
    """Site-function pairs that pass with one label per merged class (merge=True) or with exact labels."""
    if not merge:
        return sum(len(t) for t in sites.values())
    classes = []
    for t in map(set, sites.values()):
        hit = [c for c in classes if c & t]
        for c in hit:
            t |= c
            classes.remove(c)
        classes.append(t)
    return sum(len(next(c for c in classes if t & c)) for t in sites.values())


def push_check(ssp, ras, xlen, corrupt=None):
    """sspush each return address, then sspopchk the innermost one against the (maybe corrupted) reloaded copy."""
    shadow = {}
    for ra in ras:
        ssp -= xlen // 8
        shadow[ssp] = ra
    reloaded = corrupt if corrupt is not None else ras[-1]
    if shadow[ssp] != reloaded:
        return ssp, 'cause 18, tval 3, ssp stays %#x' % ssp
    return ssp + xlen // 8, 'ok'


if __name__ == '__main__':
    S = 1024 // 2
    for p in ('coarse', 'type', 'fine'):
        n = [len(allowed(s, p)) for s in SITES]
        print('%-6s targets S1 S2 S3 = %s, mean %.2f, AIR %.2f%%' % (p, n, sum(n) / 3, 100 * air(p, S)))
    print('labels A{X,Y} B{Y,Z}: %d pairs pass with one label, %d with two labels and two entries for Y'
          % (label_pairs({'A': {'X', 'Y'}, 'B': {'Y', 'Z'}}, True), label_pairs({'A': {'X', 'Y'}, 'B': {'Y', 'Z'}}, False)))
    for op, rs1, rd in [('jalr', 15, 1), ('jalr', 1, 0), ('jalr', 7, 0), ('jalr', 5, 1), ('c.jr', 6, 0), ('jal', None, 1)]:
        print('%-6s rd=x%d rs1=%s: ELP %s' % (op, rd, 'x%d' % rs1 if rs1 is not None else '-',
                                              'set' if lp_expected(op, rs1) else 'unchanged'))
    print('lpad 0x2a = %#010x, low half %#06x' % (lpad(0x2a), lpad(0x2a) & 0xFFFF))
    x7 = 0x2a << 12                                    # lui t2, 0x2a
    for name, addr, w in [('lpad 0x2a', 0x1000, lpad(0x2a)), ('lpad 0', 0x1100, lpad(0)),
                          ('lpad 0x51', 0x1200, lpad(0x51)), ('addi a0, a0, 1', 0x1300, 0x00150513),
                          ('lpad 0x2a at +2', 0x1402, lpad(0x2a))]:
        print('  target %-16s at %#x: %s' % (name, addr, lands(addr, w, x7)))
    lui, nop = 0x00170537, 0x00000013                  # lui a0, 0x170 ; nop
    hidden = (lui >> 16) | ((nop & 0xFFFF) << 16)
    print('lui a0, 0x170 = %#010x; the word at A + 2 is %#010x = lpad %#x' % (lui, hidden, hidden >> 12))
    print('RV64 push 0x10a0, 0x2140, 0x31e8 from ssp 0x40000; reload 0x3000: ssp %#x, %s'
          % push_check(0x40000, [0x10a0, 0x2140, 0x31e8], 64, corrupt=0x3000))
    print('RV64 same, nothing overwritten: ssp after the check %#x, %s' % push_check(0x40000, [0x10a0, 0x2140, 0x31e8], 64))
    print('RV32 same pushes: innermost slot %#x' % push_check(0x40000, [0x10a0, 0x2140, 0x31e8], 32, 0)[0])
```

</details>

```text id="cfi-out"
coarse targets S1 S2 S3 = [6, 6, 6], mean 6.00, AIR 98.83%
type   targets S1 S2 S3 = [3, 2, 1], mean 2.00, AIR 99.61%
fine   targets S1 S2 S3 = [2, 1, 1], mean 1.33, AIR 99.74%
labels A{X,Y} B{Y,Z}: 6 pairs pass with one label, 4 with two labels and two entries for Y
jalr   rd=x1 rs1=x15: ELP set
jalr   rd=x0 rs1=x1: ELP unchanged
jalr   rd=x0 rs1=x7: ELP unchanged
jalr   rd=x1 rs1=x5: ELP unchanged
c.jr   rd=x0 rs1=x6: ELP set
jal    rd=x1 rs1=-: ELP unchanged
lpad 0x2a = 0x0002a017, low half 0xa017
  target lpad 0x2a        at 0x1000: ok
  target lpad 0           at 0x1100: ok
  target lpad 0x51        at 0x1200: fault: cause 18, tval 2
  target addi a0, a0, 1   at 0x1300: fault: cause 18, tval 2
  target lpad 0x2a at +2  at 0x1402: fault: cause 18, tval 2
lui a0, 0x170 = 0x00170537; the word at A + 2 is 0x00130017 = lpad 0x130
RV64 push 0x10a0, 0x2140, 0x31e8 from ssp 0x40000; reload 0x3000: ssp 0x3ffe8, cause 18, tval 3, ssp stays 0x3ffe8
RV64 same, nothing overwritten: ssp after the check 0x3fff0, ok
RV32 same pushes: innermost slot 0x3fff4
```

> [!SOLUTION] Show solution
>
> 1. The coarse policy allows any address-taken function, so 6 at every site. The type-based policy allows address-taken functions of the pointer's type: 3 at S1 (`add`, `sub`, `mul`), 2 at S2 (`show`, `log_err`) and 1 at S3. The fine policy allows the points-to set: 2, 1 and 1 ([policies](/control-flow-integrity-principles#policies)).
> 2. The mean number of allowed targets is 6, 2 and $4/3 \approx 1.33$. Figure 3 nests the sets.
> 3. Zhang and Sekar's average indirect-target reduction is $\mathrm{AIR} = \frac{1}{n}\sum_j (1 - |T_j|/S)$, where $S$ is the number of possible targets without CFI. With compressed instructions every 2-byte boundary can start one, so $S = 1024/2 = 512$ ([how CFI is evaluated](/control-flow-integrity-principles#evaluation)). Then
>
>    $$
>    \begin{aligned}
>    \text{coarse: } 1 - 6/512 &= 98.83\%,\\
>    \text{type: } 1 - 2/512 &= 99.61\%,\\
>    \text{fine: } 1 - 1.33/512 &= 99.74\%.
>    \end{aligned}
>    $$
>
> 4. AIR moves by less than one percentage point while the mean number of targets falls by a factor of $6/1.33 = 4.5$. The metric is relative to code size, averages over sites and weighs every target equally. A program with 10 MB of code and an AIR of 99% still leaves 100,000 targets, the example of Carlini and colleagues, and Burow and colleagues note that in the C library's 1.8 MB an AIR of 99.9% leaves 1,841. Better evaluations report the number of classes, the size of the largest one and an attack against a minimal vulnerable program.
> 5. Precision has a price. The coarse policy needs no analysis and works on binaries; the type-based one needs every type in the whole program, which is why Clang's checks require link-time optimisation; the fine one needs a whole-program points-to analysis.

![Three rows, one per call site, each with three nested rounded boxes: the outer grey box is the coarse set, the blue box the type-based set and the green box the fine set. S1: fine holds add and sub, the type-based set adds mul, the coarse set adds show, log_err and quit. S2: fine holds show, the type-based set adds log_err, the coarse set adds add, sub, mul and quit. S3: fine holds quit, the type-based set adds nothing, the coarse set adds add, sub, mul, show and log_err.](figures/cfi-sets.svg)

*Figure 3. The target sets of Question 12, from coarse (outer) to fine (inner).*

### Question 13. One label, two call sites {#labels}

In label-based CFI, call site A may call X and Y, and call site B may call Y and Z. With one ID per class of destinations, how many site-function pairs pass the checks, and how many should? How is it fixed? Which three assumptions do the label checks of Abadi and colleagues rely on, and what did the checks cost?

> [!SOLUTION] Show solution
>
> 1. In the scheme of Abadi, Budiu, Erlingsson and Ligatti (2005), destinations reachable from one site share a class. Y is reachable from both sites, so X, Y and Z end up in one class with one 32-bit ID ([label-based CFI](/control-flow-integrity-principles#labels)).
> 2. Each site then accepts all three functions, so $3 + 3 = 6$ pairs pass, where $2 + 2 = 4$ were intended. The two extra pairs are A to Z and B to X, which neither site needs.
> 3. The fix gives Y two entry points, each carrying its own label, so A's label covers X and Y's first entry and B's label covers Z and Y's second. RISC-V landing pads support this directly, since the call site states the label it expects in `x7` ([labels](/riscv-zicfilp-landing-pads#labels)).
> 4. The assumptions are unique IDs (no other code bytes match an ID), non-writable code and non-executable data. The last two are W^X, so CFI builds on the classic mitigations.
> 5. On SPEC CPU2000 the rewritten binaries ran 16% longer on average, between 0 and 45%, and grew by 8%. Hardware landing pads remove the software check before every call.

### Question 14. A shadow stack and its memory {#shadow-stack}

A function `show` is called from two places, return site R3 in `main` and return site R5 in `run`. During a call from `run`, an overflow rewrites its saved return address with R3. Which check catches this: a coarse return policy, the static control-flow graph or a shadow stack? Then size two shadow-stack layouts on a 64-bit machine with five active calls whose frames are 48, 64, 32, 32 and 96 bytes.

> [!SOLUTION] Show solution
>
> 1. R3 follows a call, so a coarse return policy accepts it. R3 is also in the static return set of `show`, which contains both R3 and R5, so the static graph accepts it. The shadow stack holds R5, the address pushed by this call, and the comparison fails ([shadow stacks](/control-flow-integrity-principles#shadow-stacks)).
> 2. A shadow stack allows exactly one target per return, more precise than any analysis done before the program runs, which is why Burow and colleagues recommend it for backward edges.
> 3. A compact shadow stack has its own pointer and one 8-byte entry per active call: $5 \times 8 = 40$ bytes.
> 4. A parallel shadow stack mirrors the regular stack at a fixed distance, so it needs no second pointer but reserves as much as the frames: $48 + 64 + 32 + 32 + 96 = 272$ bytes to hold the same five addresses.
> 5. In ordinary memory the bug that overwrote the frame may overwrite the shadow copy too. Hardware designs put the shadow stack on pages that only shadow-stack instructions write (Question 19), and `longjmp`, exceptions and threads need the shadow stack unwound or switched with the regular one.

### Question 15. What CFI cannot see {#cfi-limits}

Give three attacks that pass fully precise static CFI even with a shadow stack, and for each say which defence from this part would catch it.

> [!SOLUTION] Show solution
>
> 1. A legal target chosen by the attacker. A function pointer `panel` points to `admin_panel` after a correct password and to `user_panel` otherwise; an overflow of a neighbouring name buffer sets it to `admin_panel`. A correct run takes that edge, so CFI accepts it. Taint tracking catches it, because the overwritten pointer carries the taint of the input when the call uses it (Question 29), and so do bounds checks ([what CFI cannot stop](/control-flow-integrity-principles#limits)).
> 2. Control-flow bending. Carlini and colleagues (2015) gave six real programs fully precise static CFI and still built powerful attacks against five of them; a shadow stack removed arbitrary code execution in three. Printf-oriented programming computes through one `printf` call with an attacker's format string, with every call and return legal. Memory safety stops it; a lossless control-flow attestation log can reveal it to a remote verifier (Question 30).
> 3. Data-only attacks such as the flag of Question 9 and data-oriented programming. Data-flow integrity, information-flow tracking in part, and memory safety address them (Questions 27 to 29).
> 4. A fourth class sits outside the software model: a voltage glitch that flips a conditional branch or skips an instruction changes a direct transfer, which software CFI assumes fixed. Hardware monitors check for it (Question 26). Part XIII explains how such faults arise, starting with [voltage glitches](/why-faults-happen-timing-violations#voltage-glitch).
> 5. Every scheme also trusts its graph, its labels, its shadow-stack memory and the state saved across traps; an evaluation should say whether the attacker can reach them.

<Quiz id="q3" />

## RISC-V landing pads and shadow stacks {#zicfi}

Zicfilp and Zicfiss, ratified in 2024, put the two halves of CFI into the RISC-V instruction set. Interviewers ask for their exact rules, because the details decide what they stop.

### Question 16. Which jumps need a pad, and what is a pad? {#lpad}

With landing pads enabled, which of these set the expected-landing-pad state ELP: `jalr ra, 0(a5)`, `ret`, `jalr x0, 0(t2)`, `jalr ra, 0(t0)`, `c.jr t1` and `jal ra, f`? Encode `lpad 0x2a`. A call site executes `lui t2, 0x2a` and calls through `a5`; which of these targets pass: `lpad 0x2a` at 0x1000, `lpad 0` at 0x1100, `lpad 0x51` at 0x1200, `addi a0, a0, 1` at 0x1300 and `lpad 0x2a` at 0x1402? Finally, why must the assembler watch for `lui a0, 0x170` followed by a `nop`?

> [!SOLUTION] Show solution
>
> 1. A pad is expected after `jalr`, `c.jr` or `c.jalr` whose `rs1` is not `x1`, `x5` or `x7` ([which jumps](/riscv-zicfilp-landing-pads#which-jumps)). `jalr ra, 0(a5)` and `c.jr t1` (`x6`) set ELP. `ret` uses `x1`: returns are left to Zicfiss. `jalr x0, 0(t2)` uses `x7`, reserved for jumps the compiler guards itself, such as bounds-checked `switch` tables. `jalr ra, 0(t0)` uses `x5`; the exemption looks only at `rs1`, so a compiler that supports Zicfilp never calls through `t0` with a loaded pointer. `jal` is direct. The program's output agrees.
> 2. `lpad` is `auipc x0, label`, a hint that cores without Zicfilp execute as a no-op. The label fills bits 31 to 12 and the opcode 0x17 bits 6 to 0: $\mathtt{0x2a} \times 2^{12} + \mathtt{0x17} = \mathtt{0x0002A017}$, whose low half is 0xA017 ([the lpad instruction](/riscv-zicfilp-landing-pads#lpad)).
> 3. While ELP is set, the next instruction must be a 4-byte-aligned `lpad` whose label is 0 or equals bits 31 to 12 of `x7`, here 0x2a; the pads at 0x1000 and 0x1100 pass, the second because label 0 is a wildcard. The wrong label at 0x1200, the `addi` at 0x1300 and the misaligned pad at 0x1402 each raise a software-check exception, cause 18, with trap value 2 ([the ELP state](/riscv-zicfilp-landing-pads#elp)).
> 4. `lui a0, 0x170` is the word 0x00170537, stored as the bytes 37 05 17 00, so its upper half, 0x0017, has the shape of a pad's lower half. With a `nop` after it, the four bytes from its address plus 2 read 0x00130017, which is `lpad 0x130`. If the `lui` starts 2 bytes past an aligned address, the fake pad is aligned and a call expecting label 0x130 lands inside the `lui`. The assembler or linker must move the first instruction to a 4-byte boundary or choose other registers ([alignment](/riscv-zicfilp-landing-pads#alignment)).
> 5. A 20-bit label has $2^{20} = 1048576$ values, of which 1048575 restrict a call. A single unlabelled pad anywhere in the program, for example in a library built without labels, is reachable from every call site.

### Question 17. An interrupt between the jump and the pad {#elp-trap}

A program in S-mode makes an indirect call, and before the target's first instruction runs, the hart takes a timer interrupt into S-mode. What happens to ELP, and what must the handler do before it re-enables interrupts? What changes if instead a PMP entry denies S-mode execute permission on the target and the fetch faults into M-mode? Where does a missing pad finally surface, and with which cause and trap value?

> [!SOLUTION] Show solution
>
> 1. On a trap into mode x, the hart copies ELP into xPELP and clears ELP, so the handler runs without needing pads. Here SPELP becomes 1. On `sret`, ELP is set from SPELP if landing pads are enabled in the mode returned to, and SPELP is cleared, so the interrupted check still happens ([traps between the jump and the pad](/riscv-zicfilp-landing-pads#traps)).
> 2. If the handler re-enables interrupts before saving SPELP, a nested interrupt copies the handler's own ELP, 0, over the saved 1. When both handlers return, ELP is 0 and a corrupted target runs unchecked. A handler must save xPELP, and `x7` if it makes indirect calls itself, before it enables interrupts, and restore both before returning ([CFI state across traps](/control-flow-integrity-principles#traps)). Figure 4 draws both paths.
> 3. A fetch fault on the target outranks the landing-pad check: the specification places the check below instruction access faults and above illegal-instruction exceptions. The hart reports an instruction access fault, cause 1 (a page whose PTE has X = 0 would instead give an instruction page fault, cause 12, which also outranks the check), with MPELP = 1 even if the target is a correct pad, because the check has not happened yet. The handler grants execute permission, keeps MPELP and returns with `mret`, which restores ELP to 1.
> 4. The target is then checked as if no trap had happened. Without a pad, the hart raises cause 18 with trap value 2, and `mepc` or `sepc` holds the target address where the call tried to land. Setting bit 18 of `medeleg` sends the exception to the S-mode kernel, which normally ends the process ([the software-check exception](/riscv-zicfilp-landing-pads#software-check)).
> 5. The saved bits live in `mstatus`: SPELP is bit 23, also visible in `sstatus`, and MPELP is bit 41 on RV64 (bit 9 of `mstatush` on RV32).

![A timeline in five steps. 1, in S-mode an indirect call sets ELP to 1. 2, an interrupt traps into S-mode: SPELP becomes 1 and ELP becomes 0. Left path, the careful handler: 3, it saves SPELP before enabling interrupts; 4, at sret ELP becomes 1 again; 5, the target must be an lpad, and a missing pad raises cause 18 with trap value 2. Right path, the careless handler: 3, it enables interrupts first and a nested trap writes ELP = 0 into SPELP; 4, after both handlers return ELP is 0; 5, the target runs unchecked.](figures/elp-trap.svg)

*Figure 4. A pending landing-pad check across an interrupt, and how a careless handler loses it.*

### Question 18. Push, overflow, check {#sspush}

An RV64 hart with shadow stacks enabled starts with an empty shadow stack, `ssp` = 0x40000, and runs three nested non-leaf calls whose return addresses are 0x10a0, 0x2140 and 0x31e8 in that order. Where does each `sspush` store, and what is `ssp` after the third? In the innermost function an overflow rewrites the regular-stack copy of its return address with 0x3000 before the epilogue. What happens at `sspopchk`, and what is `ssp` afterwards? Which addresses would the three entries have on RV32?

> [!SOLUTION] Show solution
>
> 1. An entry is XLEN/8 bytes, 8 on RV64, and `sspush` stores below the current top and moves `ssp` down to the new entry ([sspush, sspopchk and ssrdp](/riscv-zicfiss-shadow-stacks#push-pop)). The pushes store 0x10a0 at 0x3FFF8, 0x2140 at 0x3FFF0 and 0x31e8 at 0x3FFE8, and `ssp` ends at 0x3FFE8, the innermost entry.
> 2. The epilogue reloads 0x3000 from the regular stack into `t0`, and `sspopchk t0` loads 0x31e8 from 0x3FFE8; the values differ, so the hart raises a software-check exception, cause 18, with trap value 3, "shadow stack fault", before `ret` executes.
> 3. `sspopchk` moves `ssp` only when its load succeeds and the values match, so `ssp` stays at 0x3FFE8 and the handler can see which entry failed. Had nothing been overwritten, the check would pass and `ssp` would go back up to 0x3FFF0, as the program's output shows.
> 4. On RV32 an entry is 4 bytes, so the entries go to 0x3FFFC, 0x3FFF8 and 0x3FFF4, one word apart.
> 5. Only `x1` and `x5` can be pushed or checked. GCC reloads the return address into `t0` and returns with `jr t0`, which the return-address predictor still treats as a return and which permits the 16-bit `c.sspopchk x5`.

### Question 19. Pages only shadow-stack instructions can write {#ss-pages}

Why can PMP not protect a shadow stack, and how does Zicfiss mark one in an Sv39 page-table entry? Which exception does an ordinary store to a shadow-stack page raise, which does `sspush` to a read-only page raise, and why do they differ? In which privilege mode can Zicfiss never be used?

> [!SOLUTION] Show solution
>
> 1. PMP grants read and write permission to a range of addresses and cannot tell an `sd` from an `sspush` ([shadow-stack pages](/riscv-zicfiss-shadow-stacks#ss-pages)).
> 2. Zicfiss gives the previously reserved combination R = 0, W = 1, X = 0 a meaning: when `menvcfg.SSE` is 1 it marks a shadow-stack page. Only `sspush`, `c.sspush` and `ssamoswap` may write it; ordinary loads may still read it, so debuggers and unwinders work.
> 3. An ordinary store or AMO to a shadow-stack page raises a store/AMO access fault, cause 7. The kernel can never fix such a store, so the fault is of the fatal kind and needs no decoding of the instruction.
> 4. A shadow-stack instruction on a read-only page raises a store/AMO page fault, cause 15, because that case is fixable: after `fork` the kernel maps shadow-stack pages read-only for copy-on-write, and the first `sspush` faults, copies the page and retries. On any other page type it raises an access fault. Faults of shadow-stack instructions are always reported as store/AMO faults, even for `sspopchk`.
> 5. The operating system must also keep writable aliases of the same physical pages out of every page table and put a guard page at each end of a shadow stack.
> 6. M-mode never has shadow stacks: the enable is always 0 there, and on a hart without S-mode it is 0 in U-mode too. A microcontroller with only M and U therefore cannot use Zicfiss; landing pads, enabled through `mseccfg.MLPE` and `menvcfg.LPE`, are its only standard hardware CFI ([turning shadow stacks on](/riscv-zicfiss-shadow-stacks#enables)). Intel CET marks its pages differently, as read-only and dirty.

### Question 20. What the RISC-V CFI extensions cost {#zicfi-cost}

Explain the defence and its cost. What did adding Zicfilp and Zicfiss to an application-class core cost in area, code size and run time in the first published implementation, and where does the run-time cost come from? How does the RISC-V shadow stack trade hardware for trust in the compiler, compared with Intel CET's?

> [!SOLUTION] Show solution
>
> 1. Manoni and colleagues added both extensions to CVA6, an open 64-bit core, and reported the result at ISCAS 2026. Synthesised for 22 nm at 800 MHz, the pipeline without caches grew from 96,382 to 97,358 µm², which is $976/96382 \approx 1.0\%$, with no change in frequency. The commit stage, which holds the two landing-pad units, about doubled, from 182 to 372 µm², but it is a tiny part of the core ([what it costs in hardware](/riscv-zicfilp-landing-pads#cost)).
> 2. On the MiBench automotive programs, code grew by 7.6% to 9.2% and run time by at most 15.6%. CFI instructions were under 0.5% of those executed; the slowdown came mostly from the memory accesses of `sspush` and `sspopchk`, a store on every protected call and a load to compare on every return ([what the hardware and the code pay](/riscv-zicfiss-shadow-stacks#cost)).
> 3. Landing pads are cheap: one bit of state, a 20-bit comparator and a check on the instruction after an indirect jump. CVA6-CFI checks at commit, so it never acts on a speculative path, and for the same reason it does not shrink the targets of branch target injection, the speculative attack of [Spectre v2](/spectre-branch-target-injection-and-bhi#bti) in Part X.
> 4. Intel CET's `CALL` pushes and `RET` pops and compares in hardware, on every call, with no compiler support. Zicfiss relies on the compiler to emit `sspush` and `sspopchk` in non-leaf functions, which spares leaf functions any traffic and keeps the hardware simpler, at the price of trusting the compiler to keep `ra` safe between the check and the return ([Zicfiss and Intel CET](/riscv-zicfiss-shadow-stacks#cet)).
> 5. Both stay compatible with old cores: `lpad` is a hint, and the shadow-stack instructions use may-be-operation encodings, so on a core with Zimop a protected binary runs without the checks.

<Quiz id="q4" />

## Intel CET, Arm BTI and PAC, and memory tagging {#cet-pac-mte}

x86 and Arm shipped hardware against the same attacks years earlier, and Arm added memory tagging, which goes after the corruption itself. Five questions compare the designs and their numbers.

### Question 21. CET and BTI on one slide {#cet-bti}

Compare Intel's indirect branch tracking with Arm's BTI: which instruction marks a target, what state the processor keeps and how precise each is. Then, a runtime creates a new CET shadow stack whose top is at 0x5000; where does it place the restore token, what value does the token hold, and what does `RSTORSSP` check?

> [!SOLUTION] Show solution
>
> 1. IBT marks targets with `ENDBR64`, the bytes `F3 0F 1E FA`, which older processors execute as a no-op. After an indirect `CALL` or `JMP` the tracker moves from IDLE to WAIT_FOR_ENDBRANCH, and any instruction other than `ENDBR64` raises a control-protection exception, #CP, with error code 3. All targets form one class. A bounds-checked jump table uses the NOTRACK prefix, the counterpart of RISC-V's `x7` exemption ([indirect branch tracking](/cet-bti-and-pointer-authentication#cet-ibt)).
> 2. Arm's BTI, added in Armv8.5-A, has the forms `BTI c`, `BTI j`, `BTI jc` and plain `BTI`, all hints. Only pages whose stage 1 descriptor has the GP bit set are checked. Each indirect branch writes PSTATE.BTYPE: `BLR` sets 10, `BR` through `x16` or `x17` sets 01, and `BR` through another register from a guarded page sets 11. A target that does not accept the BTYPE raises a Branch Target exception. `PACIASP` counts as an implicit `BTI c`. Splitting calls from jumps makes BTI finer than IBT and coarser than Zicfilp's labels ([Arm BTI](/cet-bti-and-pointer-authentication#arm-bti)).
> 3. CET's shadow stack is implicit: `CALL` pushes on both stacks and `RET` compares, raising #CP with code 1, NEAR-RET, on a mismatch ([the CET shadow stack](/cet-bti-and-pointer-authentication#cet-shadow-stack)).
> 4. The restore token is an 8-byte entry at the top of the new stack, at $\mathtt{0x5000} - 8 = \mathtt{0x4FF8}$. Its value is the address just above it with bit 0 set for 64-bit mode: $\mathtt{0x5000} + 1 = \mathtt{0x5001}$. `RSTORSSP` checks that the token points just above itself before it loads SSP, and raises #CP with code 4 otherwise. Only shadow-stack writes or the kernel can create a token, so a memory bug cannot forge one ([tokens](/cet-bti-and-pointer-authentication#ss-tokens)).

### Question 22. How many bits does a PAC get? {#pac-bits}

A pointer-authentication code fills the unused upper bits of a 64-bit pointer. How many bits does it get with 48-bit virtual addresses when Top Byte Ignore is on, and when it is off? What about 39-bit and 52-bit addresses with TBI on? For a Linux user return address with 48-bit addresses, how many independent guesses give an attacker an even chance, and what is the expected number of guesses against a server that forks its workers?

The program below computes the widths and the guesses. Its output also answers Question 24, with a seeded simulation of memory tags.

```python id="tag-core"
def pac_bits(va, tbi):
    return 55 - va + (0 if tbi else 8)          # bit 55 selects the range; the top byte holds a tag when TBI is on


def even_chance(b):
    """Independent guesses for a probability of at least one half that one is right."""
    return math.ceil(math.log(0.5) / math.log(1 - 2.0 ** -b))


def tags(policy, rng, n=3):
    """Tags for n adjacent one-granule chunks (tag 0 kept for untagged memory under 'nozero')."""
    if policy == 'random':
        return [rng.getrandbits(4) for _ in range(n)]
    if policy == 'nozero':
        return [1 + rng.randrange(15) for _ in range(n)]
    return [2 * rng.getrandbits(3) + (i % 2) for i in range(n)]     # odd-even: parity follows the position
```

<details><summary>Full program</summary>

```python id="tag-full"
"""Pointer authentication and memory tagging by numbers: PAC widths for three address sizes with Top Byte Ignore
on and off, the guesses an attacker needs, and the detection rates of 4-bit memory tags under three allocator
policies, measured with a seeded simulation (seed 2026, 100000 trials) beside the closed forms."""
import math
import random


def pac_bits(va, tbi):
    return 55 - va + (0 if tbi else 8)          # bit 55 selects the range; the top byte holds a tag when TBI is on


def even_chance(b):
    """Independent guesses for a probability of at least one half that one is right."""
    return math.ceil(math.log(0.5) / math.log(1 - 2.0 ** -b))


def tags(policy, rng, n=3):
    """Tags for n adjacent one-granule chunks (tag 0 kept for untagged memory under 'nozero')."""
    if policy == 'random':
        return [rng.getrandbits(4) for _ in range(n)]
    if policy == 'nozero':
        return [1 + rng.randrange(15) for _ in range(n)]
    return [2 * rng.getrandbits(3) + (i % 2) for i in range(n)]     # odd-even: parity follows the position


def caught(policy, trials, rng):
    """Fraction of bad accesses from chunk 0 caught: into chunk 1, into chunk 2, after free and reuse."""
    hits = [0, 0, 0]
    for _ in range(trials):
        t = tags(policy, rng)
        reuse = tags(policy, rng, 1)[0]             # the freed chunk 0 handed out again with a fresh tag
        hits[0] += t[1] != t[0]
        hits[1] += t[2] != t[0]
        hits[2] += reuse != t[0]
    return [h / trials for h in hits]


if __name__ == '__main__':
    print('VA  TBI  PAC bits  P(one guess)  guesses for 1/2')
    for va in (39, 48, 52):
        for tbi in (True, False):
            b = pac_bits(va, tbi)
            print('%2d  %-3s  %8d  %12.3g  %15d' % (va, 'on' if tbi else 'off', b, 2.0 ** -b, even_chance(b)))
    print('7-bit PAC: expected guesses %.1f after exec, %.1f against a forking server' % (2 ** 7, (2 ** 7 + 1) / 2))
    rng = random.Random(2026)
    for policy in ('random', 'nozero', 'oddeven'):
        r = caught(policy, 100000, rng)
        print('%-8s caught: neighbour %.4f, two away %.4f, reuse %.4f' % (policy, *r))
    print('closed forms: 15/16 = %.4f, 14/15 = %.4f, 7/8 = %.4f' % (15 / 16, 14 / 15, 7 / 8))
    n = next(n for n in range(1, 100) if 1 - (15 / 16) ** n >= 0.5)
    print('one needed match: success passes 1/2 at %d attempts (%.3f)' % (n, 1 - (15 / 16) ** n))
    print('two needed matches, 100 attempts: %.3f' % (1 - (255 / 256) ** 100))
```

</details>

```text id="tag-out"
VA  TBI  PAC bits  P(one guess)  guesses for 1/2
39  on         16      1.53e-05            45426
39  off        24      5.96e-08         11629080
48  on          7       0.00781               89
48  off        15      3.05e-05            22713
52  on          3         0.125                6
52  off        11      0.000488             1420
7-bit PAC: expected guesses 128.0 after exec, 64.5 against a forking server
random   caught: neighbour 0.9379, two away 0.9374, reuse 0.9375
nozero   caught: neighbour 0.9329, two away 0.9339, reuse 0.9337
oddeven  caught: neighbour 1.0000, two away 0.8742, reuse 0.8752
closed forms: 15/16 = 0.9375, 14/15 = 0.9333, 7/8 = 0.8750
one needed match: success passes 1/2 at 11 attempts (0.508)
two needed matches, 100 attempts: 0.324
```

> [!SOLUTION] Show solution
>
> 1. Addresses use bits 0 to VA − 1, bit 55 selects the user or kernel range, and with TBI on the top byte is kept for a tag, so the PAC gets bits VA to 54, which is $55 - \mathrm{VA}$ bits; with TBI off it also gets the 8 bits of the top byte ([how many bits](/cet-bti-and-pointer-authentication#pac-bits)). Figure 5 draws both layouts.
> 2. With 48-bit addresses: $55 - 48 = 7$ bits with TBI on and $7 + 8 = 15$ with TBI off. With 39-bit addresses and TBI on, 16 bits; with 52-bit addresses, only 3, so one guess in 8 succeeds.
> 3. The chance that $n$ independent guesses all fail is $(1 - 2^{-b})^n$. Setting it to one half gives $n = \ln 0.5 / \ln(1 - 2^{-b}) \approx 0.69 \cdot 2^b$, rounded up: 89 guesses for 7 bits and 45,426 for 16 bits.
> 4. Linux keeps TBI on for user space, so a user pointer with 48-bit addresses has 7 bits. Keys are set at `exec` and kept across `fork`, so a forking server's workers share them and the attacker can try the $2^7 = 128$ codes without repeating one: $(128 + 1)/2 = 64.5$ guesses on average. If every worker came from a fresh `exec`, each guess would be independent and the expectation would be 128 ([guessing](/cet-bti-and-pointer-authentication#guessing)).
> 5. The defences are a wider PAC, crash monitoring and throttling, and re-executing the server so that its keys change.

![Two 64-bit pointers for 48-bit virtual addresses drawn as bars, bit 63 at the left and bit 0 at the right. Top, TBI on: bits 63 to 56 form the top byte, where MTE keeps its 4-bit tag in bits 59 to 56; bit 55 selects the user or kernel range; bits 54 to 48 hold a 7-bit PAC; bits 47 to 0 hold the address. Bottom, TBI off: bits 63 to 56 and 54 to 48 hold a 15-bit PAC, bit 55 still selects the range, and bits 47 to 0 hold the address.](figures/pointer-bits.svg)

*Figure 5. Where the PAC and the memory tag go in a 64-bit Arm pointer with 48-bit addresses.*

### Question 23. Replayed pointers and a speculative oracle {#pac-limits}

`PACIASP` signs return addresses with the stack pointer as the modifier. Explain how an attacker who can read and write the stack, but cannot compute a PAC, can still redirect a return, and how PARTS closes that gap. Then explain PACMAN: which assumption does it remove, how long did testing every 16-bit PAC take, and why does FEAT_FPAC not help?

> [!SOLUTION] Show solution
>
> 1. A signed pointer is valid wherever its key and modifier recur. A return address signed by one function at some stack depth passes authentication in any other function at the same depth, so an attacker who reads the stack while different functions run can collect signed return addresses and chain them. Qualcomm's 2017 white paper records that an Arm partner described this attack during the design review. Code that signs a pointer loaded from writable memory is a signing oracle for the same reason ([signing gadgets and modifier reuse](/cet-bti-and-pointer-authentication#reuse)).
> 2. PARTS (Liljestrand and colleagues, 2019) signs return addresses with key IB and a modifier that combines the stack pointer with a compile-time function-id, so an address signed in one function fails in every other. It signs function pointers with key IA and data pointers with key DA, each with a type-id. With the signing instructions emulated, return and function pointers cost under 0.5%, and adding data pointers brought the geometric mean to 19.5% ([PAC it up](/cet-bti-and-pointer-authentication#parts)).
> 3. PACMAN (Ravichandran, Na, Lang and Yan, 2022) removes the assumption that a wrong guess is visible because it crashes. A gadget of a conditional branch, an `AUT` on a pointer from memory and a load through the result runs speculatively under a mistrained branch, and the TLB state afterwards shows whether the guessed PAC was right, with no crash ([PACMAN](/cet-bti-and-pointer-authentication#pacman)). Part X explains such speculative windows in general, starting with [what makes an attack transient](/transient-execution-attacks-model#definition).
> 4. On the Apple M1, whose kernel used 16-bit PACs, one test took 2.69 ms, so all $2^{16} = 65536$ codes take $65536 \times 2.69\ \text{ms} \approx 176\ \text{s}$, about 2.94 minutes.
> 5. FEAT_FPAC makes a failed `AUT` fault at once, but a fault inside a squashed speculative window is discarded too. The proposed defences are a fence after authentication, treating the output of `AUT` as tainted in schemes that track speculative data, and fixing the memory bug that the attack needs.

### Question 24. How likely is a tag mismatch? {#mte-probability}

Arm MTE gives each 16-byte granule a 4-bit tag. (a) If tags are drawn uniformly from all 16 values, what fraction of overflows into another chunk does it catch? (b) What if tag 0 is reserved for untagged memory? (c) Under the odd-even policy, what happens for the neighbour and for the chunk two away? (d) An exploit needs one tag match, and each failure restarts the process with fresh tags; after how many attempts does it pass an even chance? (e) How much memory do the tags take on a phone with 16 GiB?

> [!SOLUTION] Show solution
>
> 1. A bad access reaches a granule whose tag was drawn independently, so it matches with probability $1/16$ and is caught with probability $1 - 1/16 = 15/16 = 93.75\%$, the figure Serebryany and colleagues round to about 94% ([how likely](/memory-tagging-mte-and-adi#probability)).
> 2. With tag 0 reserved, both tags come from 15 values and the probability becomes $14/15 \approx 93.3\%$.
> 3. Odd-even gives chunks at even positions even tags and at odd positions odd tags, so a neighbour always differs and every linear overflow into it is caught. The chunk two away has the same parity, so its tag comes from 8 values and the catch rate falls to $7/8 = 87.5\%$. The seeded simulation in the program's output agrees with all three closed forms to within 0.002.
> 4. The attacker succeeds within $n$ attempts with probability $1 - (15/16)^n$, which first passes one half at $n = 11$, about 50.8%. An exploit that needs two independent matches succeeds with $1/256$ per attempt, or 0.324 within 100 attempts.
> 5. Tags cost 4 bits per 128 data bits, $1/32 = 3.125\%$, so 16 GiB of memory sets aside $16384/32 = 512$ MiB ([Arm MTE](/memory-tagging-mte-and-adi#mte)). SPARC ADI's 64-byte blocks need only about 0.78%, but aligning every object to 64 bytes grew Chrome's heap by 28%, which is why Arm chose 16 bytes ([SPARC ADI](/memory-tagging-mte-and-adi#adi)).
> 6. Tagging never sees an overflow into the slack of a chunk's last granule or between fields of one object, such as the flag of Question 9 ([where tagging fails](/memory-tagging-mte-and-adi#limits)).

### Question 25. Sync, async or asymmetric? {#mte-modes}

Explain the defence and its cost. What do MTE's three check modes guarantee, what did they cost on a Pixel 8, and why did Apple choose to run its enhanced MTE in synchronous mode? If an interviewer asks for one sentence each on MTE and CHERI, what do you say?

> [!SOLUTION] Show solution
>
> 1. In synchronous mode the faulting load or store is not performed, and Linux delivers `SIGSEGV` with the faulting address. In asynchronous mode the access is performed and only a sticky bit is set; the signal arrives at the next kernel entry, without an address. Asymmetric mode, which needs FEAT_MTE3, checks loads synchronously and stores asynchronously ([check modes](/memory-tagging-mte-and-adi#check-modes)).
> 2. Only synchronous mode prevents the corrupting write. Asynchronous mode leaves a window until the next kernel entry, and asymmetric mode closes it for reads, which stops mismatched leaks at once, but leaves it open for writes.
> 3. Noh and colleagues (2026) measured SPEC CPU2006 on the three core types of a Pixel 8. As a multiple of the run time without checks, the performance core took 1.08 in async, 1.10 in asymm and 1.56 in sync mode; the big cores 1.18, 1.17 and 1.23; the little in-order cores 1.08, 1.08 and 1.14. The worst case, `hmmer` in sync mode on the performance core, was 6.64 times slower, because that core refuses to execute stores speculatively in sync mode. Arm's guide puts async overhead in production at about 1 to 2 percent.
> 4. Apple's Memory Integrity Enforcement, announced in 2025 for its A19 chips, runs enhanced MTE in synchronous mode, always on, because asynchronous reporting leaves attackers a race window.
> 5. Tags can leak: TikTag (Kim and colleagues, 2024) observed tag-check results through speculative execution on a Pixel 8 with a success rate above 95% in under 4 seconds. The fixes are speculation barriers in software and hardware whose speculation does not depend on the tag check.
> 6. One sentence each: MTE is a cheap probabilistic detector that runs existing binaries with a new allocator and ships in phones; CHERI is deterministic enforcement with exact bounds and unforgeable capabilities that needs recompilation and new hardware ([memory tagging beside CHERI](/memory-tagging-mte-and-adi#vs-cheri)). RISC-V has ratified pointer masking, the hook for tags in pointers, but no tag-checking extension yet.

<Quiz id="q5" />

<Quiz id="q6" />

## Monitors, data-flow integrity, taint and attestation {#beyond-cfi}

The last group leaves the instruction-set extensions: monitors built around a core, checks on data instead of jumps, tags that follow input, and evidence sent to a remote verifier.

### Question 26. Detect or prevent? {#monitors}

A trace verifier on the E-Trace port watches a PIN check on a core that retires one instruction per cycle. A glitch skips the `bne`, so the grant path runs `li a0, 1`, `j` and `ret`, and then `main` executes the `sw` that stores the grant. The standard verifier flags the fault from the packet sent at `ret`. Suppose `ret` retires in cycle 0, its packet reaches the verifier one cycle later, and the verifier needs 3 cycles to check a packet. Does the flag come before the store? Which fault does the standard verifier miss altogether? SCRAMBLE-CFI instead lets a misdirected fetch decrypt into garbage; how often is a garbage word a legal RV32I instruction?

The program below works out that probability and the numbers of Questions 29 and 30.

```python id="trace-core"
def legal_rv32i():
    """Words that decode as one of the 40 RV32I instructions: free bits after the fixed fields."""
    return 3 * 2 ** 25 + 22 * 2 ** 22 + 13 * 2 ** 15 + 2


def precise_taint(f, vals, taints):
    """Output tainted iff changing only the tainted inputs can change f."""
    outs = set()
    for alt in product((0, 1), repeat=sum(taints)):
        it = iter(alt)
        outs.add(f(*[next(it) if t else v for v, t in zip(vals, taints)]))
    return len(outs) > 1


def add_taint(a, b, ta, tb, width=4):
    """Bits of a + b that the tainted bits of a and b can move: compare all-zero and all-one settings."""
    lo = (a & ~ta) + (b & ~tb)
    hi = (a | ta) + (b | tb)
    m = (1 << width) - 1
    return ((lo ^ hi) | ta | tb) & m
```

<details><summary>Full program</summary>

```python id="trace-full"
"""Monitoring, tracking and attestation by numbers: how often a random 32-bit word is a legal RV32I instruction
(SCRAMBLE-CFI's garbage), the precise taint of an AND gate and of a 4-bit adder (GLIFT, CellIFT), and how many
digests or records a control-flow attestation verifier must store for loops (every walk is hashed with SHA-256
to show that the digests really differ). Exhaustive enumeration, no randomness."""
import hashlib
from itertools import product


def legal_rv32i():
    """Words that decode as one of the 40 RV32I instructions: free bits after the fixed fields."""
    return 3 * 2 ** 25 + 22 * 2 ** 22 + 13 * 2 ** 15 + 2


def precise_taint(f, vals, taints):
    """Output tainted iff changing only the tainted inputs can change f."""
    outs = set()
    for alt in product((0, 1), repeat=sum(taints)):
        it = iter(alt)
        outs.add(f(*[next(it) if t else v for v, t in zip(vals, taints)]))
    return len(outs) > 1


def add_taint(a, b, ta, tb, width=4):
    """Bits of a + b that the tainted bits of a and b can move: compare all-zero and all-one settings."""
    lo = (a & ~ta) + (b & ~tb)
    hi = (a | ta) + (b | tb)
    m = (1 << width) - 1
    return ((lo ^ hi) | ta | tb) & m


def walks(loops, most, branchy=False):
    """Every walk through `loops` sequential loops that run 1..most times; a branchy loop picks T or E per pass."""
    out = []
    counts = product(range(1, most + 1), repeat=loops)
    for c in counts:
        if not branchy:
            out.append(''.join('L%d^%d;' % (i, n) for i, n in enumerate(c)))
        else:
            out.extend(''.join(p) for p in product('TE', repeat=c[0]))
    return out


if __name__ == '__main__':
    n = legal_rv32i()
    print('legal RV32I words %d of 2^32: p = %.4f, both words of a block %.4f' % (n, n / 2 ** 32, (n / 2 ** 32) ** 2))
    AND = lambda a, b: a & b
    rows = list(product((0, 1), repeat=4))
    print('AND gate rows tainted: OR rule %d, precise %d of %d'
          % (sum(1 for a, b, ta, tb in rows if ta or tb), sum(precise_taint(AND, (a, b), (ta, tb)) for a, b, ta, tb in rows),
             len(rows)))
    for a, b in ((6, 2), (6, 1)):
        print('%d + %d with bit 0 of A tainted: output taint %s' % (a, b, format(add_taint(a, b, 1, 0), '04b')))
    w = walks(4, 6)
    print('4 loops of 1..6 passes: %d walks, %d distinct SHA-256 digests; segmented: %d digests'
          % (len(w), len({hashlib.sha256(x.encode()).hexdigest() for x in w}), 4 * 6 + 1))
    b = walks(1, 6, branchy=True)
    rec = {(len(x), x.count('T')) for x in b}
    print('one if-else loop of 1..6 passes: %d walks, %d distinct digests, %d C-FLAT records'
          % (len(b), len({hashlib.sha256(x.encode()).hexdigest() for x in b}), len(rec)))
```

</details>

```text id="trace-out"
legal RV32I words 193363970 of 2^32: p = 0.0450, both words of a block 0.0020
AND gate rows tainted: OR rule 12, precise 8 of 16
6 + 2 with bit 0 of A tainted: output taint 0001
6 + 1 with bit 0 of A tainted: output taint 1111
4 loops of 1..6 passes: 1296 walks, 1296 distinct SHA-256 digests; segmented: 25 digests
one if-else loop of 1..6 passes: 126 walks, 126 distinct digests, 27 C-FLAT records
```

> [!SOLUTION] Show solution
>
> 1. A monitor prevents a bad edge if no instruction at the bad target can change state the outside world observes before the check fails, and detects it if the check fails later, possibly after such a change ([detection and prevention](/hardware-cfi-monitors#detection-vs-prevention)).
> 2. `ret` retires in cycle 0 and the `sw` in cycle 1. The packet arrives in cycle $0 + 1 = 1$ and the flag rises in cycle $1 + 3 = 4$ at the earliest, $4 - 1 = 3$ cycles after the grant was stored, and later still when the verifier must walk several records. Zgheib and colleagues' trace verifier detects; it never prevents ([a trace verifier](/hardware-cfi-monitors#trace-verifier)).
> 3. Flipping bits 14 to 12 of the `bne` from 001 to 000 turns it into `beq`, which falls through into the grant path with the wrong PIN. "Not taken" is a legal edge, so the standard verifier sees nothing. The extended encoder that sends a packet with the instruction word after every discontinuity catches it at the branch ([packets after every discontinuity](/hardware-cfi-monitors#every-discontinuity)). Holding security-critical stores until the verifier has acknowledged every packet would turn detection into prevention for those stores, at the cost of stalls.
> 4. Of the 40 RV32I instructions, 3 fix only the 7-bit opcode, 22 also a 3-bit function field and 13 a 7-bit one, and two are single words. The number of legal words $N$ and the probability $p$ that a random word is legal are
>
>    $$
>    \begin{aligned}
>    N &= 3 \cdot 2^{25} + 22 \cdot 2^{22}\\
>      &\quad + 13 \cdot 2^{15} + 2,\\
>    p &= N / 2^{32} \approx 0.0450,
>    \end{aligned}
>    $$
>
>    and both words of a 64-bit block with probability $p^2 \approx 0.0020$. Compressed instructions raise these numbers, and a legal garbage instruction executes, since no MAC checks it ([SCRAMBLE-CFI](/hardware-cfi-monitors#scramble-cfi)).
> 5. The designs that leave core and program unchanged detect, and the ones in the fetch or execute path prevent: SOFIA, which encrypts every instruction for the edge that reaches it, cost 28.2% area and 2.11 times the run time; SCRAMBLE-CFI, one tweak per function on OpenTitan, cost 3.97% of the core's area and 7.02% run time; HAFIX's active set costs 2% but lets a return reach any call site of an active function ([the designs side by side](/hardware-cfi-monitors#comparison)).

![A timeline of cycles 0 to 4 in two lanes. The core lane shows ret retiring in cycle 0 and the sw that stores the grant in cycle 1. The verifier lane shows the packet from ret arriving in cycle 1 and being checked during cycles 1 to 3, and the flag raised in cycle 4. A bracket marks the 3 cycles between the store and the flag.](figures/window.svg)

*Figure 6. The window between the grant store and the trace verifier's flag.*

### Question 27. Who last wrote this word? {#dfi}

In Castro, Costa and Harris's login loop, `authenticated` is set to 0 at line 1 and to 1 at line 8, the loop test at line 4 reads it, a 16-byte `packet` sits right before it, and the copy at line 5 has no length check. Which definitions may reach the read at line 4, and what does the runtime check see after a 17-byte packet? Castro's runtime definitions table keeps a 2-byte identifier for each 4-byte word: where is the entry of the word at 0x2468, and what does the table cost in memory? How is membership in {4, 5, 6} tested with one comparison?

> [!SOLUTION] Show solution
>
> 1. Line 1's definition reaches line 4 along the entry edge and line 8's along the back edge of the loop, so the allowed writers are {1, 8} ([reaching definitions](/data-flow-integrity#reaching-definitions)).
> 2. The compiler adds SETDEF before every write, which stores the writer's identifier in the table entry, and CHECKDEF before every read. The overflowing copy at line 5 writes its own identifier into the entry of `authenticated` together with the byte, so the test at line 4 finds 5, which is not in {1, 8}, and the program stops before processing the packet. The bad write has already happened; DFI catches it at the next read ([the runtime definitions table](/data-flow-integrity#runtime-check)).
> 3. The entry of a word at address $a$ lies $2\lfloor a/4 \rfloor$ bytes into the table: $\lfloor \mathtt{0x2468}/4 \rfloor = \mathtt{0x91A}$ and $2 \times \mathtt{0x91A} = \mathtt{0x1234}$. Two bytes per four is $2/4 = 50\%$ of the memory described; an entry per byte would cost 200%.
> 4. Compute $x - 4$ as an unsigned number and compare it with 2: values below 4 wrap around to huge numbers and fail. The compiler numbers identifiers so that frequently checked sets become ranges, and renames definitions that reach the same uses to one identifier ([making it affordable](/data-flow-integrity#optimizations)).
> 5. Even so, full DFI averaged 104% overhead on SPEC CPU2000 and the intraprocedural variant 43%. It misses writes its analysis allows: a field-insensitive analysis lets an overflow into a neighbouring field of the same structure pass, and a legitimate writer storing an attacker's value is a legal data flow ([what software DFI misses](/data-flow-integrity#dfi-limits)).

### Question 28. One tag bit per word {#hdfi}

Explain the defence and its cost. How does HDFI reduce data-flow integrity to one tag bit? What does a 24-character `strcpy` into a 16-byte buffer at offset 0 of a frame do to that bit when the saved `ra` sits at offset 24, even if the byte it writes over is already zero? What does HDFI cost in memory and time, and what do 8-bit and 16-bit tags per 64-bit word cost in memory?

> [!SOLUTION] Show solution
>
> 1. Song and colleagues' HDFI (2016) adds `sdset1`, which stores a word and sets its tag to 1, and `ldchk0` and `ldchk1`, which load a word and trap unless its tag is 0 or 1. Every ordinary store clears the tag, so only the instructions the compiler trusts can produce a 1 ([HDFI](/data-flow-integrity#hdfi)).
> 2. The prologue saves `ra` with `sdset1`. The copy writes 25 bytes, offsets 0 to 24, and the terminating zero lands on the lowest byte of the saved `ra`. That byte was already 0, so the value is unchanged, but the ordinary byte store clears the word's tag and the epilogue's `ldchk1` traps. HDFI looks at which kind of store last wrote the word.
> 3. One bit per 64-bit word costs $1/64 = 1.5625\%$ of memory; the prototype's core used 512 MiB and the kernel reserved $512/64 = 8$ MiB for tags. One 64-byte tag-table entry holds $64 \times 8 = 512$ tag bits and covers $512 \times 8 = 4096$ bytes ([inside the memory system](/data-flow-integrity#hdfi-hardware)).
> 4. With tag valid bits and a meta tag table, which skip all-zero tag entries, the overhead on seven SPEC CINT 2000 programs fell from between 12.19% and 36.89% to between −0.11% and 1.87%.
> 5. One bit separates trusted from untrusted writers and cannot express Castro's fine-grained sets: any `sdset1` produces a tag that any `ldchk1` accepts, and a trusted instruction with an attacker-chosen address or value acts as a deputy.
> 6. Wider tags name writers: $8/64 = 12.5\%$ for TMDFI and $16/64 = 25\%$ for RVDFI. Their reported run times, 39% and 17.8%, come from different benchmarks and platforms and cannot be ranked against each other ([wider tags](/data-flow-integrity#wider-tags)).

### Question 29. Taint through a table, an AND and an adder {#dift}

(a) A `switch` indexes a jump table with an input value after `andi t0, a0, 12`. Under a DIFT policy that ORs operand tags and propagates through load addresses, what happens at the indirect jump, and how did Suh's Policy 2 avoid it? (b) Why does the same DIFT miss the login-flag overwrite? (c) For a 2-input AND gate, in how many of the 16 rows of the shadow truth table is the output tainted under the OR rule, and under GLIFT's precise rule? (d) In a 4-bit adder with only bit 0 of A tainted, which output bits are tainted for $6 + 2$ and for $6 + 1$?

> [!SOLUTION] Show solution
>
> 1. (a) The `andi` result inherits the input's taint, the load through it inherits it again through the load-address rule, and the jump through the loaded handler address raises a false alarm, although the offset can only be 0, 4, 8 or 12. That is over-tainting. Suh's Policy 2 treats AND, OR and compare as bounded: the result is spurious only if both operands are, so the constant clears it ([policies](/dynamic-information-flow-tracking#policies)).
> 2. (b) The overflow does taint the flag, but the program only tests it with a branch, and branches neither propagate tags nor trap. The information reaches the path through control, an implicit flow ([three steps](/dynamic-information-flow-tracking#three-steps)).
> 3. (c) The OR rule taints every row with at least one tainted input, $16 - 4 = 12$. The precise rule, tainted exactly when changing the tainted inputs alone can change the output, taints 8: an authentic 0 on one input forces the output whatever the tainted one does. The shadow logic is $o_t = (a \wedge b_t) \vee (b \wedge a_t) \vee (a_t \wedge b_t)$ ([GLIFT](/dynamic-information-flow-tracking#glift)).
> 4. (d) With bit 0 of A free, A is 6 or 7. For $6 + 2$ the sums are 8 and 9, binary 1000 and 1001, so only bit 0 is tainted. For $6 + 1$ they are 7 and 8, binary 0111 and 1000, so all four bits are. CellIFT finds this by adding once with the tainted bits set to 0 and once with them set to 1 ([CellIFT](/dynamic-information-flow-tracking#cellift)).
> 5. The price of tracking every bit at the gate level was a 70% larger processor in the GLIFT prototype, which is why gate- and cell-level tracking is mostly used in simulation before tape-out ([IFT as a verification tool](/dynamic-information-flow-tracking#verification)).

### Question 30. Attesting a loop {#cfa}

A device runs four loops one after another, each 1 to 6 times depending on its input, and a verifier stores one final hash per legal walk, as C-FLAT's hash chain needs. How many digests must it store, and how many with segmented hashing? A separate loop runs 1 to 6 times with an if-else body: how many walks does it have, and how many distinct C-FLAT loop records? What does such a record lose, and why does control-flow attestation prevent nothing?

> [!SOLUTION] Show solution
>
> 1. The recorder folds each control-flow event into a running hash, $H_i = h(H_{i-1}, C_i)$, so the report carries one digest and the verifier needs the digest of every walk it accepts ([a hash chain](/control-flow-attestation#hash-chain)).
> 2. Each loop contributes one of 6 iteration counts independently, so there are $6^4 = 1296$ walks, and the program finds 1296 distinct digests. Segmented hashing restarts the chain at each loop and stores one digest per loop and count plus one for the loop-free walk: $4 \times 6 + 1 = 25$, with 5 digests in each report ([loops and path explosion](/control-flow-attestation#path-explosion)).
> 3. A run of $n$ passes through an if-else body has $2^n$ walks, so
>
>    $$
>    \sum_{n=1}^{6} 2^n = 2^7 - 2 = 126 .
>    $$
>
> 4. C-FLAT records each distinct body path with its count, so $n$ passes give $n + 1$ possible records, and $\sum_{n=1}^{6}(n + 1) = 21 + 6 = 27$. The record keeps how often each path ran and drops their order, so an attack that only reorders the passes is invisible.
> 5. The verifier checks the report after the run, when the hijacked code has already executed, so CFA suits systems where the remote party can still refuse the data, isolate the device or reflash it. In return, a lossless log lets the verifier notice control-flow bending in principle, which no static CFI policy sees ([attestation and integrity](/control-flow-attestation#cfa-vs-cfi)). The recorder needs a root of trust: a TrustZone secure world in C-FLAT, or hardware beside the pipeline in LO-FAT, which added about 20% to its core's logic ([where the recorder lives](/control-flow-attestation#recorder)).

<Quiz id="q7" />

<Quiz id="q8" />

## A whiteboard question {#whiteboard}

### Question 31. Harden a phone SoC and its sensor hub {#design}

A team builds an SoC with an RV64 application core that runs Linux and a small RV32 sensor hub that runs its firmware in M-mode and its tasks in U-mode. Both run C code that cannot be rewritten this year. Propose memory-safety and CFI defences for each core, say what each leaves open, and list the costs you would put on a slide.

> [!SOLUTION] Show solution
>
> 1. Application core, baseline: strong stack canaries, W^X and ASLR with position-independent executables, raised from the default 18 bits toward the Sv39 maximum of 24. They cost almost nothing and act late in the chain (Questions 3 to 5).
> 2. Application core, CFI: Zicfiss for returns and Zicfilp with labels derived from function types for forward edges, enabled per process by the loader only when every library is marked. The kernel must save SPELP, `x7` and `ssp` across traps and switches (Questions 16 to 19). Slide: about 1.0% pipeline area, 7.6% to 9.2% more code and at most 15.6% slower on MiBench in one implementation (Question 20). Left open: legal targets with the right label, control-flow bending and data-only attacks (Question 15).
> 3. Heap and data: RISC-V has no tag-checking extension, so there is no MTE equivalent; pointer masking allows software tagging in the style of HWASan, at roughly twice the run time, for testing builds. Security-critical data such as credentials can be kept short-lived and in separate memory. Software DFI, at about 104%, is too slow for production (Questions 9, 24 and 27).
> 4. Sensor hub: with only M and U modes it cannot use Zicfiss. Landing pads work through `mseccfg.MLPE` and `menvcfg.LPE`. PMP gives W^X with locked entries, or Smepmp, a no-permission guard region below each stack, and a canary seeded from the TRNG at boot. On Em-RIPE, canary plus execute-never stopped 81% of the attacks; the 20 code-reuse attacks left over needed a CFI monitor, and an instrumented external monitor cost 1.10% run time (Questions 5 and 19).
> 5. Fault attackers on the hub: a trace verifier detects skipped branches and calls but only after the fact, so the grant store must wait for its acknowledgement, or the decision must be computed redundantly (Question 26).
> 6. Evidence: the application core, or a remote server, verifies the hub's firmware with control-flow attestation using segmented hashing for its loops; it reports and prevents nothing (Question 30).
> 7. The slide ends with what remains: data-oriented attacks and over-reads, which only bounds checks or capabilities remove, and the cost figures above, each from another team's design and benchmarks, so they move with yours.

## After memory corruption: side channels {#next}

Every defence in this part assumes that the attacker changes something: a byte in a frame, a pointer, a flag, or the path the program takes. Part VIII starts from an attacker who changes nothing and only watches how long operations take, which cache lines they touch or how much power they draw. [Side-channel fundamentals](/side-channel-fundamentals) opens it with [the taxonomy](/side-channel-fundamentals#taxonomy), [the difference between covert and side channels](/side-channel-fundamentals#covert), and [leakage models](/side-channel-fundamentals#leakage).
