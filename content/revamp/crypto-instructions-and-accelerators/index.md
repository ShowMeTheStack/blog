---
title: "Crypto in the ISA and in Accelerators: RISC-V Zk, AES-NI, Arm Crypto and Constant-Time Guarantees"
slug: "crypto-instructions-and-accelerators"
date: "2026-12-23"
updated: "2026-12-23"
description: "How processors compute AES, SHA-2 and GHASH in instructions instead of lookup tables: the RISC-V scalar and vector cryptography extensions run on QEMU, AES-NI and the Arm Cryptographic Extension compared, what the Zkt, DIT and DOIT timing promises do and do not cover, and crypto accelerators that hold keys software never sees."
tags: [hardware-security, cryptography, aes, risc-v, zkn, zvkned, aes-ni, arm-crypto, dit, doit, crypto-accelerators, opentitan]
series: "hardware-security"
series_order: 22
teaches: [hws-riscv-scalar-crypto, hws-riscv-vector-crypto, hws-aesni, hws-dit-doit, hws-crypto-accelerator-integration]
mentions: [hws-aes-ttables, hws-zkt-data-independent-timing]
prerequisites: [hashes-macs-and-lightweight-aead, riscv-security-extensions-map]
merged_from: []
---

A table-based AES-128 makes 160 table lookups per block, and the address of every lookup depends on the key. [The AES chapter](/aes-inside-out#ttables) showed how the cache line a lookup touches reveals the upper half of a key byte. Processor designers answered with instructions that compute an AES round, or part of one, inside the core: AES-NI on x86, the Cryptographic Extension on Arm, and the scalar and vector cryptography extensions on RISC-V. The S-box becomes a small circuit beside the ALU, so a round runs faster and reads no secret-dependent address.

This chapter takes the RISC-V instructions apart first, because their definitions are short and public, and runs them on QEMU against the FIPS 197 example.

**Prerequisites:** [AES inside out](/aes-inside-out) for the round structure, the S-box and T-tables; [hashes, MACs and lightweight AEAD](/hashes-macs-and-lightweight-aead) for SHA-2 and GHASH; [the RISC-V security map](/riscv-security-extensions-map#crypto) for the names of the crypto extensions and the [Zkt promise](/riscv-security-extensions-map#zkt).

## Why AES moved into the instruction set {#why}

Count the work in a T-table AES-128. Each of the 9 middle rounds makes 16 lookups into the four 1 KiB tables, and the last round makes 16 lookups into the S-box, so one block needs $9 \times 16 + 16 = 160$ loads. Every index is a byte of the state, so every address depends on the key, and forming each address costs extra instructions. The table approach is slow and leaks the key.

Software alone can remove the leak. A [bitsliced AES](/aes-inside-out#bitsliced) computes the S-box as a fixed sequence of logic instructions with no table at all, but it is fast only on many blocks at once, one per bit lane, which suits counter mode but not a single block or a chained mode.

A dedicated instruction removes both problems. Its S-box is a circuit inside the execution unit, so no address depends on the data, and its latency can be made independent of its operands. The design questions are how much of a round one instruction does and how it fits the register file. On x86 and Arm the 128-bit SIMD registers hold a whole AES state. RISC-V must also serve 32-bit microcontrollers and 64-bit cores without a vector unit, so its scalar extension works in general-purpose registers, with at most two sources and one destination.

In 2020, Marshall, Newell, Page, Saarinen and Wolf surveyed existing AES instructions and built and measured five candidate designs for RISC-V (IACR Transactions on Cryptographic Hardware and Embedded Systems, 2021). They recommended separate designs for 32-bit and 64-bit cores. Compared with a T-table implementation, they measured AES-128 block encryption 4 times faster on the 32-bit design and 10 times faster on the 64-bit design, for a hardware cost of about 1100 and 8200 logic gates. The same year, Marshall, Page and Pham described the first complete open-source implementation of the draft 32-bit extension in a working CPU (HASP 2020). The ratified extensions follow these recommendations.

![Two data paths side by side. Left, a T-table AES: the state byte p XOR k forms an address into a 1 KiB table in memory, the load goes through the data cache, and which of the 16 cache lines it touches depends on the key; 160 such loads per block. Right, the RISC-V instruction aes64esm: two 64-bit registers rs1 and rs2 feed a block of 8 S-box circuits and 2 MixColumns circuits inside the core, which writes one 64-bit register rd; no memory access, and, on a core with Zkt, the same latency for every operand.](figures/table-vs-instruction.svg)

*Figure 1. A table lookup puts a key-dependent address on the memory system. An instruction keeps the S-box inside the core.*

## RV64 scalar AES: a round in four instructions {#rv64-aes}

The AES state has 128 bits and an RV64 register has 64. The Zkne extension therefore keeps the state in two registers. With the 16 state bytes $s_0, \dots, s_{15}$ in FIPS 197 order, where byte $i$ sits in column $\lfloor i/4 \rfloor$, the register `rs1` holds $s_0$ to $s_7$, columns 0 and 1, and `rs2` holds $s_8$ to $s_{15}$, columns 2 and 3. A little-endian 64-bit load of the 16-byte block puts them there directly, with byte $i$ of a register in bits $8i+7$ to $8i$.

ShiftRows moves bytes between columns. Row $r$ moves left by $r$ positions, so the new column 0 is made of $s_0, s_5, s_{10}, s_{15}$ and the new column 1 of $s_4, s_9, s_{14}, s_3$. Both new columns need bytes from both registers, which is why the instruction reads two. `aes64esm rd, rs1, rs2` selects these 8 bytes (ShiftRows), replaces each by its S-box value (SubBytes), multiplies each of the two columns by the MixColumns matrix, and writes the two new columns to `rd`.

The other half of the state comes from the same instruction with the source registers swapped. With `rs1` and `rs2` exchanged, the same byte positions pick $s_8, s_{13}, s_2, s_7$ and $s_{12}, s_1, s_6, s_{11}$, which are exactly the new columns 2 and 3. ShiftRows looks the same from every column, and the instruction relies on that symmetry. AddRoundKey is an ordinary XOR, so a middle round of AES on RV64 is four instructions, plus two loads when the round keys sit in memory. With the state in `t0` and `t1` and the round key in `a2` and `a3`:

```asm id="rv64-round"
aes64esm t2, t0, t1        # new columns 0 and 1
aes64esm t3, t1, t0        # new columns 2 and 3: operands swapped
xor      t2, t2, a2        # AddRoundKey, low half
xor      t3, t3, a3        # AddRoundKey, high half
```

The last round has no MixColumns, so it uses `aes64es`, which stops after SubBytes. A whole AES-128 encryption is 2 XORs for the initial round key, 4 instructions for each of the 9 middle rounds and 4 for the last round:

$$
2 + 9 \times 4 + 4 = 42
$$

instructions, plus 22 loads of round keys, against the 160 table loads of the T-table version and its address arithmetic. A single-cycle `aes64esm` needs 8 S-box circuits and 2 MixColumns circuits, which is where the larger gate count of the 64-bit design comes from.

![Left, the 16 bytes of the AES state, numbered 0 to 15, as a 4 by 4 grid with byte i in column i/4: columns 0 and 1 are in register rs1, columns 2 and 3 in rs2. Right, the state after ShiftRows, each cell showing the input byte it came from. New columns 0 and 1 hold bytes 0, 5, 10, 15 and 4, 9, 14, 3 and come from aes64esm rs1, rs2; new columns 2 and 3 hold bytes 8, 13, 2, 7 and 12, 1, 6, 11 and come from aes64esm rs2, rs1. Each new column then gets 4 S-boxes and MixColumns.](figures/aes64esm-halves.svg)

*Figure 2. One AES round on RV64. Each `aes64esm` produces half of the new state, and swapping the operands selects the other half.*

**The FIPS 197 example.** After the initial AddRoundKey of the standard's example, the state bytes are `19 3d e3 be a0 f4 e2 2b` in `rs1` and `9a c6 8d 2a e9 f8 48 08` in `rs2`. New column 0 takes $s_0, s_5, s_{10}, s_{15}$ = `19 f4 8d 08`. The S-box maps them to `d4 bf 5d 30`, MixColumns turns that column into `04 66 81 e5`, and XOR with the first word of round key 1, `a0 fa fe 17`, gives `a4 9c 7f f2`, the first column of the state after round 1 in FIPS 197.

The definitions in the specification translate line by line into Python on 64-bit integers, using the S-box and MixColumns of the [reference AES](/aes-inside-out#reference):

```python id="zkn-core"
def shiftrows_fwd(rs1, rs2):             # columns 0 and 1 of ShiftRows(state)
    return pack([byte(rs1, 0), byte(rs1, 5), byte(rs2, 2), byte(rs2, 7),
                 byte(rs1, 4), byte(rs2, 1), byte(rs2, 6), byte(rs1, 3)])

def mix64(x, m=(2, 3, 1, 1)):            # MixColumns on the two columns held in x
    col = lambda c: [byte(x, 4 * c + i) for i in range(4)]
    return pack(mix_column(col(0), m) + mix_column(col(1), m))

def aes64es(rs1, rs2):                   # final round: ShiftRows, SubBytes
    return pack([SBOX[byte(shiftrows_fwd(rs1, rs2), i)] for i in range(8)])

def aes64esm(rs1, rs2):                  # middle round: ShiftRows, SubBytes, MixColumns
    return mix64(aes64es(rs1, rs2))
```

A driver runs round 1 of the example, compares it with the reference AES, and encrypts and decrypts both example blocks of FIPS 197:

```text id="zkn-demo-out"
start of round 1: rs1 = 2be2f4a0bee33d19, rs2 = 0848f8e92a8dc69a
after round 1:    lo  = 2b359f68f27f9ca4, hi  = 49506a0243ea5b6b
as state bytes:   a4 9c 7f f2 68 9f 35 2b 6b 5b ea 43 02 6a 50 49
same as aes_ref:  True
key 2b7e1516...: ciphertext 3925841d02dc09fbdc118597196a0b32, aes_ref agrees: True, decrypts: True
key 00010203...: ciphertext 69c4e0d86a7b0430d8cdb78070b4c55a, aes_ref agrees: True, decrypts: True
```

The registers print as 64-bit numbers, so byte 0 of the state is the last pair of digits: `rs1` ends in `19`, the first state byte. Both ciphertexts are the ones FIPS 197 gives.

<details><summary>Full program</summary>

```python title="zkn_model.py"
"""The RV64 scalar AES instructions (Zkne, Zknd) on 64-bit integers, written from their definitions in the
RISC-V Cryptography Extensions Volume I. A 128-bit AES state lives in two registers: rs1 holds state bytes
0-7 (columns 0 and 1) and rs2 holds bytes 8-15 (columns 2 and 3), byte i of a register in bits 8i+7..8i.
"""
from aes_ref import SBOX, INV_SBOX, RCON, mix_column

M64 = (1 << 64) - 1


def byte(x, i):                          # byte i of a 64-bit register
    return (x >> 8 * i) & 0xFF


def pack(bs):                            # bytes, lowest first, into one register
    return sum(b << 8 * i for i, b in enumerate(bs))


def shiftrows_fwd(rs1, rs2):             # columns 0 and 1 of ShiftRows(state)
    return pack([byte(rs1, 0), byte(rs1, 5), byte(rs2, 2), byte(rs2, 7),
                 byte(rs1, 4), byte(rs2, 1), byte(rs2, 6), byte(rs1, 3)])


def mix64(x, m=(2, 3, 1, 1)):            # MixColumns on the two columns held in x
    col = lambda c: [byte(x, 4 * c + i) for i in range(4)]
    return pack(mix_column(col(0), m) + mix_column(col(1), m))


def aes64es(rs1, rs2):                   # final round: ShiftRows, SubBytes
    return pack([SBOX[byte(shiftrows_fwd(rs1, rs2), i)] for i in range(8)])


def aes64esm(rs1, rs2):                  # middle round: ShiftRows, SubBytes, MixColumns
    return mix64(aes64es(rs1, rs2))


def shiftrows_inv(rs1, rs2):             # columns 0 and 1 of InvShiftRows(state)
    return pack([byte(rs1, 0), byte(rs2, 5), byte(rs2, 2), byte(rs1, 7),
                 byte(rs1, 4), byte(rs1, 1), byte(rs2, 6), byte(rs2, 3)])


def aes64ds(rs1, rs2):                   # final decryption round: InvShiftRows, InvSubBytes
    return pack([INV_SBOX[byte(shiftrows_inv(rs1, rs2), i)] for i in range(8)])


def aes64dsm(rs1, rs2):                  # middle decryption round: ... and InvMixColumns
    return mix64(aes64ds(rs1, rs2), (14, 11, 13, 9))


def aes64im(rs1):                        # InvMixColumns on two columns (decryption key schedule)
    return mix64(rs1, (14, 11, 13, 9))


def aes64ks1i(rs1, rnum):                # RotWord (unless rnum is 10), SubWord, round constant, twice
    w = rs1 >> 32
    if rnum != 10:
        w = (w >> 8 | w << 24) & 0xFFFFFFFF
    w = pack([SBOX[byte(w, i)] for i in range(4)]) ^ (RCON[rnum] if rnum < 10 else 0)
    return w << 32 | w


def aes64ks2(rs1, rs2):                  # the XOR chain of the key schedule, two words at a time
    w0 = (rs1 >> 32) ^ (rs2 & 0xFFFFFFFF)
    w1 = w0 ^ (rs2 >> 32)
    return w1 << 32 | w0


def load(b):                             # 16 bytes -> (low register, high register), little-endian
    return int.from_bytes(b[:8], "little"), int.from_bytes(b[8:], "little")


def store(lo, hi):
    return lo.to_bytes(8, "little") + hi.to_bytes(8, "little")


def round_keys(key):                     # 11 round keys as 22 registers: 3 instructions per round key
    rk = list(load(key))
    for r in range(10):
        t = aes64ks1i(rk[-1], r)
        rk.append(aes64ks2(t, rk[-2]))
        rk.append(aes64ks2(rk[-1], rk[-2]))
    return rk


def encrypt(pt, key, rounds=10):         # AES-128 encryption; rounds < 10 stops early (for tracing)
    rk = round_keys(key)
    s0, s1 = load(pt)
    s0, s1 = s0 ^ rk[0], s1 ^ rk[1]
    for r in range(1, rounds + 1):
        f = aes64esm if r < 10 else aes64es
        s0, s1 = f(s0, s1) ^ rk[2 * r], f(s1, s0) ^ rk[2 * r + 1]
    return store(s0, s1)


def decrypt(ct, key):                    # equivalent inverse cipher: middle round keys go through aes64im
    rk = round_keys(key)
    s0, s1 = load(ct)
    s0, s1 = s0 ^ rk[20], s1 ^ rk[21]
    for r in range(9, 0, -1):
        s0, s1 = aes64dsm(s0, s1) ^ aes64im(rk[2 * r]), aes64dsm(s1, s0) ^ aes64im(rk[2 * r + 1])
    return store(aes64ds(s0, s1) ^ rk[0], aes64ds(s1, s0) ^ rk[1])
```

```python title="zkn_demo.py"
import aes_ref
from zkn_model import load, round_keys, aes64esm, encrypt, decrypt, store

key = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")      # FIPS 197, Appendix B
pt = bytes.fromhex("3243f6a8885a308d313198a2e0370734")
rk = round_keys(key)
s0, s1 = load(pt)
s0, s1 = s0 ^ rk[0], s1 ^ rk[1]                               # round 0: AddRoundKey
print(f"start of round 1: rs1 = {s0:016x}, rs2 = {s1:016x}")
lo = aes64esm(s0, s1) ^ rk[2]                                  # columns 0 and 1
hi = aes64esm(s1, s0) ^ rk[3]                                  # columns 2 and 3: operands swapped
print(f"after round 1:    lo  = {lo:016x}, hi  = {hi:016x}")
print("as state bytes:  ", store(lo, hi).hex(" "))
trace = []
aes_ref.encrypt(pt, key, trace)
print("same as aes_ref: ", store(lo, hi) == bytes(trace[1][0]))
for k, p in ((key, pt), (bytes(range(16)), bytes.fromhex("00112233445566778899aabbccddeeff"))):
    c = encrypt(p, k)
    print(f"key {k.hex()[:8]}...: ciphertext {c.hex()}, aes_ref agrees: {c == aes_ref.encrypt(p, k)},"
          f" decrypts: {decrypt(c, k) == p}")
```

</details>

<Quiz id="q1" />

## Running the instructions on QEMU {#qemu}

QEMU implements Zkne and Zknd, and the GNU toolchain accepts them with `-march=rv64gc_zkne_zknd`. The program in the box below wraps each instruction in a one-line inline assembly function named after it, so its encryption loop reads like the model: two `aes64esm` and two XORs per middle round, two `aes64es` in the last. It expands the key with the instructions of the next section and decrypts with the inverse instructions. Compiled for RV64 and run under QEMU's user-mode emulator, it prints:

```text id="zkn-aes-out"
round key 1:    a0 fa fe 17 88 54 2c b1 23 a3 39 39 2a 6c 76 05
after round 1:  a4 9c 7f f2 68 9f 35 2b 6b 5b ea 43 02 6a 50 49
ciphertext:     39 25 84 1d 02 dc 09 fb dc 11 85 97 19 6a 0b 32
decrypted:      32 43 f6 a8 88 5a 30 8d 31 31 98 a2 e0 37 07 34
```

The state after round 1 and the ciphertext equal the model's output and FIPS 197. An emulator reproduces what an instruction computes and says nothing about how long it takes; [the timing promises](#dit-doit) come from the hardware's documentation.

<details><summary>Full program</summary>

```c title="zkn_aes.c"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define OP2(name)                                                        \
    static inline uint64_t name(uint64_t a, uint64_t b) {                \
        uint64_t r;                                                      \
        __asm__(#name " %0, %1, %2" : "=r"(r) : "r"(a), "r"(b));         \
        return r;                                                        \
    }
OP2(aes64esm) OP2(aes64es) OP2(aes64dsm) OP2(aes64ds) OP2(aes64ks2)

static inline uint64_t aes64im(uint64_t a) {
    uint64_t r;
    __asm__("aes64im %0, %1" : "=r"(r) : "r"(a));
    return r;
}

/* one round key from the previous one: 3 instructions; rnum must be a constant */
#define KS(n)                                                            \
    do {                                                                 \
        uint64_t t;                                                      \
        __asm__("aes64ks1i %0, %1, " #n : "=r"(t) : "r"(rk[2 * n + 1])); \
        rk[2 * n + 2] = aes64ks2(t, rk[2 * n]);                          \
        rk[2 * n + 3] = aes64ks2(rk[2 * n + 2], rk[2 * n + 1]);          \
    } while (0)

static void expand(uint64_t rk[22], const uint8_t key[16]) {
    memcpy(rk, key, 16);
    KS(0); KS(1); KS(2); KS(3); KS(4); KS(5); KS(6); KS(7); KS(8); KS(9);
}

static void encrypt(uint64_t s[2], const uint64_t rk[22], int rounds) {
    uint64_t s0 = s[0] ^ rk[0], s1 = s[1] ^ rk[1];
    for (int r = 1; r <= rounds; r++) {
        uint64_t n0, n1;
        if (r < 10) {
            n0 = aes64esm(s0, s1) ^ rk[2 * r];      /* columns 0 and 1 */
            n1 = aes64esm(s1, s0) ^ rk[2 * r + 1];  /* columns 2 and 3 */
        } else {
            n0 = aes64es(s0, s1) ^ rk[20];
            n1 = aes64es(s1, s0) ^ rk[21];
        }
        s0 = n0;
        s1 = n1;
    }
    s[0] = s0;
    s[1] = s1;
}

static void decrypt(uint64_t s[2], const uint64_t rk[22]) {
    uint64_t s0 = s[0] ^ rk[20], s1 = s[1] ^ rk[21];
    for (int r = 9; r >= 1; r--) {
        uint64_t n0 = aes64dsm(s0, s1) ^ aes64im(rk[2 * r]);
        uint64_t n1 = aes64dsm(s1, s0) ^ aes64im(rk[2 * r + 1]);
        s0 = n0;
        s1 = n1;
    }
    s[0] = aes64ds(s0, s1) ^ rk[0];
    s[1] = aes64ds(s1, s0) ^ rk[1];
}

static void show(const char *label, const uint64_t s[2]) {
    uint8_t b[16];
    memcpy(b, s, 16);
    printf("%-15s", label);
    for (int i = 0; i < 16; i++)
        printf(" %02x", b[i]);
    printf("\n");
}

int main(void) {
    const uint8_t key[16] = {0x2b, 0x7e, 0x15, 0x16, 0x28, 0xae, 0xd2, 0xa6,
                             0xab, 0xf7, 0x15, 0x88, 0x09, 0xcf, 0x4f, 0x3c};
    const uint8_t pt[16] = {0x32, 0x43, 0xf6, 0xa8, 0x88, 0x5a, 0x30, 0x8d,
                            0x31, 0x31, 0x98, 0xa2, 0xe0, 0x37, 0x07, 0x34};
    uint64_t rk[22], s[2];
    expand(rk, key);
    show("round key 1:", &rk[2]);
    memcpy(s, pt, 16);
    encrypt(s, rk, 1);
    show("after round 1:", s);
    memcpy(s, pt, 16);
    encrypt(s, rk, 10);
    show("ciphertext:", s);
    decrypt(s, rk);
    show("decrypted:", s);
    return 0;
}
```

</details>

## The key schedule, decryption and the RV32 design {#keys-decryption}

**The key schedule.** An AES-128 round key is four 32-bit words, two per register. Two instructions compute the next round key:

- `aes64ks1i rd, rs1, rnum` takes the upper word of `rs1`, the last word $w_3$ of the previous round key, applies RotWord and SubWord, XORs the round constant selected by `rnum`, and writes the result to both halves of `rd`. `rnum` runs from 0 to 9 for AES-128; 10 skips the rotation and the constant, the extra SubWord step of AES-256, and larger values are reserved.
- `aes64ks2 rd, rs1, rs2` computes the XOR chain: the low word of `rd` is the upper word of `rs1` XOR the low word of `rs2`, and the high word is that value XOR the upper word of `rs2`.

With the previous round key in `a2` (words $w_0, w_1$) and `a3` ($w_2, w_3$), three instructions replace it by the next one:

```asm id="rv64-keystep"
aes64ks1i t4, a3, 0        # t4 = SubWord(RotWord(w3)) ^ rcon, in both halves
aes64ks2  a2, t4, a2       # w4 = t4 ^ w0,  w5 = w4 ^ w1
aes64ks2  a3, a2, a3       # w6 = w5 ^ w2,  w7 = w6 ^ w3
```

For the example key, $w_3$ = `09 cf 4f 3c`. RotWord gives `cf 4f 3c 09`, SubWord gives `8a 84 eb 01`, and the round constant `01` makes it `8b 84 eb 01`. XOR with $w_0$ = `2b 7e 15 16` gives $w_4$ = `a0 fa fe 17`, the first word of round key 1 that the QEMU run printed. Ten such steps, 30 instructions, expand the key, so a core can compute round keys on the fly without ever storing them in memory. Both `aes64ks1i` and `aes64ks2` belong to Zkne and to Zknd, because encryption and decryption both need round keys.

**Decryption.** `aes64dsm` applies InvShiftRows, InvSubBytes and InvMixColumns, in that order, and the round key is XORed afterwards. The inverse cipher of FIPS 197 instead adds the round key before InvMixColumns. Because InvMixColumns is linear over XOR,

$$
\mathrm{IMC}(x \oplus k) = \mathrm{IMC}(x) \oplus \mathrm{IMC}(k),
$$

so the order can be swapped if each middle round key $k$ is replaced by $\mathrm{IMC}(k)$. This is the equivalent inverse cipher of FIPS 197, and `aes64im` computes InvMixColumns on two columns for exactly this purpose. The 9 middle round keys need $9 \times 2 = 18$ `aes64im` instructions, once per key, and the first and last round keys are used unchanged.

[CTR mode](/cipher-modes-for-memory-and-storage#ctr) and [GCM](/cipher-modes-for-memory-and-storage#gcm) use only the forward cipher, which is why encryption (Zkne) and decryption (Zknd) are separate extensions: a small core can implement just one.

**The RV32 design.** On a 32-bit core the state takes four registers, and an instruction that reads two of them cannot see a whole ShiftRows column. RV32 Zkne therefore works one byte at a time:

$$
\begin{aligned}
&\mathtt{aes32esmi}\ rd, rs1, rs2, bs:\\
&rd = rs1 \oplus \mathrm{rol}\big(\mathrm{MC}(S(b)),\ 8 \cdot bs\big),
\end{aligned}
$$

where $b$ is byte $bs$ of `rs2`, $\mathrm{MC}$ forms the 4-byte column that one byte contributes to MixColumns, and $\mathrm{rol}$ rotates it into place. This is one T-table lookup and one XOR, computed in logic instead of read from memory. An output column needs four such instructions, one per contributing byte, and starting the chain from the round-key word makes AddRoundKey free. A middle round takes 16 `aes32esmi`, the last needs 16 `aes32esi`, and an AES-128 block costs

$$
4 + 9 \times 16 + 16 = 164
$$

instructions, 4 of them XORs for the initial round key. The hardware is a single S-box and a small MixColumns network, which is why the 32-bit design costs about 1100 logic gates against 8200 for the 64-bit one. The same byte-wise idea gives `sm4ed` and `sm4ks` for the Chinese block cipher SM4 in Zksed.

<Quiz id="q2" />

## Hashes, GHASH and small S-boxes {#helpers}

The other scalar extensions give smaller steps that make the rest of a cryptographic library fast and constant time.

**Zknh, SHA-2.** [SHA-256](/hashes-macs-and-lightweight-aead#sha256) spends much of its time in four functions of a 32-bit word:

$$
\begin{aligned}
\Sigma_0(x) &= R^{2}(x) \oplus R^{13}(x) \oplus R^{22}(x),\\
\Sigma_1(x) &= R^{6}(x) \oplus R^{11}(x) \oplus R^{25}(x),\\
\sigma_0(x) &= R^{7}(x) \oplus R^{18}(x) \oplus S^{3}(x),\\
\sigma_1(x) &= R^{17}(x) \oplus R^{19}(x) \oplus S^{10}(x).
\end{aligned}
$$

Here $R^n$ rotates a word right by $n$ bits and $S^n$ shifts it right by $n$ bits. Zknh computes each in one instruction: `sha256sum0`, `sha256sum1`, `sha256sig0` and `sha256sig1`. Each 64-byte block runs 64 rounds that use $\Sigma_0$ and $\Sigma_1$ once each, and expands 48 message words with $\sigma_0$ and $\sigma_1$ once each, so a block evaluates $64 \times 2 + 48 \times 2 = 224$ of these functions. Base RV64 has no rotate instruction: a 32-bit rotation takes 3 instructions (two shifts and an OR), so a $\Sigma$ costs 11 instructions and a $\sigma$ costs 9, and the functions take 2272 instructions per block. With the rotations of Zbkb each function takes 5 instructions, 1120 per block; with Zknh it takes 224. RV64 has the four matching `sha512` instructions for SHA-512, and RV32 builds each SHA-512 function from two instructions, one for each half of the 64-bit word.

**Zbkb, bit manipulation.** Rotations, `andn`, `orn`, `xnor`, packing (`pack`, `packh`, `packw`), byte reversal (`rev8`), bit reversal within bytes (`brev8`), and on RV32 `zip` and `unzip`, for ChaCha, SHA-3, bitsliced code and byte-order conversions.

**Zbkc, carry-less multiply.** `clmul` and `clmulh` return the low and high 64 bits of the carry-less product of two 64-bit registers, multiplication of polynomials over GF(2). GHASH, the authenticator of [GCM](/cipher-modes-for-memory-and-storage#gcm), multiplies 128-bit values in $\mathrm{GF}(2^{128})$. A schoolbook product of two 128-bit operands needs 4 products of 64-bit halves, 8 instructions; Karatsuba's trick needs 3 products, 6 instructions, plus XORs and the reduction. Without Zbkc each product is a loop over 64 bits, and a table-driven GHASH leaks through the cache like a T-table AES.

**Zbkx, crossbar permutations.** `xperm4 rd, rs1, rs2` treats `rs1` as a table of 16 nibbles and replaces each nibble of `rs2` by the table entry it indexes; `xperm8` does the same with bytes. A 4-bit S-box fits in one register, so 16 S-box lookups become one instruction with no memory access. With the S-box of the lightweight cipher PRESENT, `C 5 6 B 9 0 A D 3 E F 8 4 7 1 2`, the table register holds `21748fe3da09b65c` (entry 0 is the last digit), and applied to the input `0000000000003210` it returns `ccccccccccccb65c`: inputs 0, 1, 2 and 3 map to C, 5, 6 and B, and every zero nibble to C.

**The rest of the scalar family.** Zksh adds `sm3p0` and `sm3p1` for the SM3 hash. Zkr adds the `seed` CSR, 16 bits of health-tested entropy-source output per successful read, not necessarily fully conditioned, which software compresses 2:1 to seed a random bit generator ([the security map](/riscv-security-extensions-map#crypto) gives its interface and [the TRNG chapter](/true-random-number-generators) the health tests behind it). Zkt is the timing promise. The shorthand names group them: Zkn is Zbkb, Zbkc, Zbkx, Zkne, Zknd and Zknh; Zks is the three helpers with Zksed and Zksh; and Zk is Zkn, Zkr and Zkt.

<Quiz id="q3" />

## Vector cryptography: many blocks per instruction {#vector}

Disk encryption, TLS and memory encryption process many independent blocks in [CTR](/cipher-modes-for-memory-and-storage#ctr) or [XTS](/cipher-modes-for-memory-and-storage#xts) mode. The vector cryptography extensions, ratified in 2023, process several blocks per instruction.

A vector register has VLEN bits. The instruction `vsetivli` sets the element width SEW (`e32` is 32 bits), the number LMUL of registers that act as one group (`m1`, `m4`), and the vector length `vl` in elements ([the vector model](/rvv-vector-model#vtype) explains them). An AES block is wider than any element, so the extensions treat four 32-bit elements as one **element group** of 128 bits, one AES state or one round key. Hence `vl` must be a multiple of 4, and an instruction processes `vl`/4 element groups. With VLEN = 128 one register holds one block; grouping four registers with LMUL = 4 makes room for four blocks, and with VLEN = 512 a single register holds four.

Each AES instruction comes in two forms. The `.vv` form takes a different round key for every element group, from the corresponding group of the second register. The `.vs` form takes one **scalar element group**, the first group of the second register, and applies that single round key to every block, which is what counter mode needs. The AES instructions, in Zvkned, are:

- `vaesz.vs`, round 0: AddRoundKey alone;
- `vaesem` and `vaesef`, a middle and a final encryption round, each ending with AddRoundKey;
- `vaesdm` and `vaesdf`, the decryption rounds;
- `vaeskf1.vi` and `vaeskf2.vi`, one step of the AES-128 and AES-256 key schedules, with the round number as an immediate.

Unlike the scalar instructions, these include AddRoundKey, so a middle round on every block in the register group is one instruction.

![Vector registers v4 to v7 at VLEN 128, grouped by LMUL 4 into one register group of 16 elements of 32 bits. Every 4 elements form one element group holding one AES block, so the group holds blocks 0 to 3. Register v1 holds one round key as a scalar element group. An arrow from v1 fans out to all four blocks: vaesem.vs v4, v1 applies one middle round with the same key to all four.](figures/vector-groups.svg)

*Figure 3. Four AES blocks in one vector register group. The `.vs` form applies one round key to every element group.*

The kernel below encrypts four blocks under one key and computes each round key just before it is used. It switches `vl` between 4 elements, one element group for the key schedule, and 16 elements, four element groups for the data; `.irp` writes out the nine middle rounds:

```asm title="zvk_aes.S"
# aes128_ecb4(out, in, key): AES-128 on four 16-byte blocks at once with Zvkned.
# a0 = out (64 bytes), a1 = in (64 bytes), a2 = key (16 bytes). VLEN >= 128.
    .text
    .globl aes128_ecb4
.macro NEXTKEY r                     # round key r from round key r-1, in v1
    vsetivli zero, 4, e32, m1, ta, ma    # one element group: 4 words
    vaeskf1.vi v1, v1, \r
    vsetivli zero, 16, e32, m4, ta, ma   # four element groups: the four blocks
.endm
aes128_ecb4:
    vsetivli zero, 4, e32, m1, ta, ma
    vle32.v v1, (a2)                     # round key 0
    vsetivli zero, 16, e32, m4, ta, ma
    vle32.v v4, (a1)                     # blocks 0-3 in v4-v7
    vaesz.vs v4, v1                      # AddRoundKey with one key for all blocks
    .irp r, 1, 2, 3, 4, 5, 6, 7, 8, 9
    NEXTKEY \r
    vaesem.vs v4, v1                     # one middle round on all four blocks
    .endr
    NEXTKEY 10
    vaesef.vs v4, v1                     # final round
    vse32.v v4, (a0)
    ret
```

A C driver passes the four example blocks of NIST SP 800-38A for ECB mode with AES-128. Under QEMU with VLEN = 128 it prints the four ciphertexts the standard lists:

```text id="zvk-out"
block 0:3ad77bb40d7a3660a89ecaf32466ef97
block 1:f5d3d58503b9699de785895a96fdbaaf
block 2:43b1cd7f598ece23881b00e3ed030688
block 3:7b0c785e27e8ad3f8223207104725dd4
```

The four blocks took 11 AES round instructions and 10 key-schedule instructions, where scalar RV64 code needs 20 `aes64esm` or `aes64es` per block, 80 for four. How many element groups the hardware processes per cycle is the implementer's choice, and the code runs unchanged on any VLEN of at least 128 bits, because `vl` fixes the number of blocks.

<details><summary>Full program</summary>

```c title="zvk_main.c"
#include <stdint.h>
#include <stdio.h>

void aes128_ecb4(uint8_t out[64], const uint8_t in[64], const uint8_t key[16]);

static uint8_t nib(char c) { return (uint8_t)(c <= '9' ? c - '0' : c - 'a' + 10); }

static void hex(uint8_t *b, const char *s, int n) {
    for (int i = 0; i < n; i++)
        b[i] = (uint8_t)(nib(s[2 * i]) << 4 | nib(s[2 * i + 1]));
}

int main(void) {
    /* NIST SP 800-38A, F.1.1: ECB-AES128, four plaintext blocks under one key */
    const char *p[4] = {"6bc1bee22e409f96e93d7e117393172a", "ae2d8a571e03ac9c9eb76fac45af8e51",
                        "30c81c46a35ce411e5fbc1191a0a52ef", "f69f2445df4f9b17ad2b417be66c3710"};
    uint8_t key[16], in[64], out[64];
    hex(key, "2b7e151628aed2a6abf7158809cf4f3c", 16);
    for (int i = 0; i < 4; i++)
        hex(in + 16 * i, p[i], 16);
    aes128_ecb4(out, in, key);
    for (int i = 0; i < 4; i++) {
        printf("block %d:", i);
        for (int j = 0; j < 16; j++)
            printf("%02x", out[16 * i + j]);
        printf("\n");
    }
    return 0;
}
```

</details>

Zvknha provides SHA-256 (`vsha2ms` for the message schedule, `vsha2ch` and `vsha2cl` for two rounds each) and Zvknhb adds SHA-512 on 256-bit element groups. Zvkg provides `vghsh` and `vgmul` for GHASH, and Zvbc the general carry-less multiplies `vclmul` and `vclmulh`. Zvksed and Zvksh cover SM4 and SM3, and Zvkb is the bit-manipulation subset that cryptography needs. The composite Zvkn is Zvkned, Zvknhb, Zvkb and Zvkt; Zvknc adds Zvbc and Zvkng adds Zvkg, the two ways to get a fast AES-GCM.

The specification requires the cryptographic vector instructions to run with data-independent latency whether or not the core implements Zkt, and Zvkt extends that promise to general vector instructions that constant-time code uses, such as the bit manipulations and carry-less multiplies.

<Quiz id="q4" />

## AES-NI and the Arm Cryptographic Extension {#x86-arm}

**x86.** AES-NI shipped in 2010 with Intel's Westmere processors: six instructions on 128-bit XMM registers. `AESENC` performs a whole middle round: ShiftRows, SubBytes, MixColumns and the XOR with the round key in its second operand. `AESENCLAST` is the final round, `AESDEC` and `AESDECLAST` the inverse rounds, `AESIMC` applies InvMixColumns to a round key for the equivalent inverse cipher, the same job as `aes64im`, and `AESKEYGENASSIST` computes the SubWord and RotWord parts of a key-schedule step with an 8-bit round constant, leaving the XOR chain to shuffles in software. `PCLMULQDQ`, a 64-bit carry-less multiply, arrived alongside for GHASH. Later processors widened these instructions to 256-bit and 512-bit registers (VAES), which encrypt two or four blocks per instruction.

**Arm.** The Armv8 Cryptographic Extension draws the round boundaries differently. `AESE Vd, Vn` XORs the round key first and then applies SubBytes and ShiftRows; `AESMC` applies MixColumns as a separate instruction. An AES-128 encryption is therefore 9 pairs of `AESE` and `AESMC`, then a final `AESE` and an XOR with the last round key, and decryption uses `AESD` and `AESIMC` in the same way. The extension also has instructions for SHA-1 and SHA-256 and a 64-bit polynomial multiply (`PMULL`) for GHASH, and later versions added optional instructions for SHA-512, SHA-3, SM3 and SM4.

![The steps of AES-128 listed from top to bottom: AddRoundKey 0; SubBytes, ShiftRows, MixColumns and AddRoundKey 1; rounds 2 to 9; and SubBytes, ShiftRows and AddRoundKey 10. Three columns show how each instruction set covers them. x86: an XOR, AESENC for each whole middle round, AESENCLAST for the last. Arm: AESE for AddRoundKey, SubBytes and ShiftRows, AESMC for MixColumns, and a final XOR. RV64: two XORs, two aes64esm for ShiftRows, SubBytes and MixColumns, two XORs for AddRoundKey, and two aes64es in the last round.](figures/round-boundaries.svg)

*Figure 4. One cipher, three ways to cut it into instructions. The Arm sequence starts each instruction with the round key; x86 ends with it.*

A short program models both instruction sets with the reference AES. It reproduces the `AESENC` and `AESENCLAST` examples of Intel's white paper, whose XMM values are written as 128-bit numbers with byte 0 last, and checks that both cuttings of the cipher encrypt the FIPS 197 block correctly:

```text id="isa-out"
white paper AESENC:     a8311c2f9fdba3c58b104b58ded7e595
white paper AESENCLAST: c7fb881e938c5964177ec42553fdc611
FIPS 197 by x86 model: 3925841d02dc09fbdc118597196a0b32
FIPS 197 by Arm model: 3925841d02dc09fbdc118597196a0b32
both equal aes_ref:    True
```

<details><summary>Full program</summary>

```python title="isa_models.py"
from aes_ref import sub_bytes, shift_rows, mix_columns, add_round_key, expand_key, encrypt

# x86 AES-NI: one instruction is a whole round, ending with the round key
aesenc = lambda s, k: add_round_key(mix_columns(shift_rows(sub_bytes(s))), k)
aesenclast = lambda s, k: add_round_key(shift_rows(sub_bytes(s)), k)
# Arm: AESE starts with the round key; AESMC is MixColumns alone
aese = lambda s, k: shift_rows(sub_bytes(add_round_key(s, k)))

xmm = lambda h: list(bytes.fromhex(h))[::-1]     # an xmm value written as one number: byte 0 is last
num = lambda s: bytes(s[::-1]).hex()
x1, x2 = xmm("7b5b54657374566563746f725d53475d"), xmm("48692853686179295b477565726f6e5d")
print("white paper AESENC:    ", num(aesenc(x1, x2)))
print("white paper AESENCLAST:", num(aesenclast(x1, x2)))

key = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")
pt = list(bytes.fromhex("3243f6a8885a308d313198a2e0370734"))
rk = expand_key(key)
s = add_round_key(pt, rk[0])                     # x86: 1 XOR, 9 AESENC, 1 AESENCLAST
for r in range(1, 10):
    s = aesenc(s, rk[r])
x86 = aesenclast(s, rk[10])
s = pt                                           # Arm: 9 x (AESE, AESMC), AESE, then 1 XOR
for r in range(9):
    s = mix_columns(aese(s, rk[r]))             # AESMC
arm = add_round_key(aese(s, rk[9]), rk[10])
print("FIPS 197 by x86 model:", bytes(x86).hex())
print("FIPS 197 by Arm model:", bytes(arm).hex())
print("both equal aes_ref:   ", bytes(x86) == bytes(arm) == encrypt(bytes(pt), key))
```

</details>

**Latency and throughput.** Intel's white paper measured AES-128 on a Westmere core over a 1 KiB buffer. ECB encryption took 1.28 cycles per byte, against 15.38 for OpenSSL's table-based code on the same processor, about 12 times slower. CBC encryption took 4.15 cycles per byte and CBC decryption 1.30. In CBC encryption each block depends on the previous ciphertext, so the 10 rounds of one block must finish before the next starts: $4.15 \times 16 \approx 66$ cycles per block, about 6.6 per round. In CBC decryption, ECB and CTR the blocks are independent, and the pipelined AES unit can start a round of another block every cycle or two, so the white paper recommends interleaving 4 or 8 blocks. The ratio $4.15/1.30 \approx 3.2$ is the price of a serial mode, one reason memory and disk encryption use [CTR and XTS](/cipher-modes-for-memory-and-storage#mode-choice).

<Quiz id="q5" />

## What the timing promises cover: Zkt, DIT and DOIT {#dit-doit}

Whether an AES instruction is promised to run in data-independent time depends on the architecture. The RISC-V vector AES instructions always carry the promise. The scalar ones carry it only on a core that implements Zkt. Arm's carry it only while PSTATE.DIT is 1. On Intel processors that enumerate DOIT, AES-NI carries it only while the operating system has the mode on. Constant-time software also needs the GHASH multiplies and the tag comparison around them to be free of data-dependent timing, so each architecture states its promise for a list of instructions.

**RISC-V Zkt** is a static property of the core, read from the ISA string or a profile. It covers the listed integer, multiply, bit-manipulation and scalar-crypto instructions, and excludes loads, stores, branches and division. [The security map](/riscv-security-extensions-map#zkt) lists it in full.

**Arm DIT** is a bit in the processor state, PSTATE.DIT, that software sets and clears with `MSR DIT` at any exception level, including EL0. The feature is optional from Armv8.3 and mandatory from Armv8.4. When it is 1, a listed set of instructions must take time independent of their data: integer data processing, most SIMD operations, the AES, SHA, SM3 and SM4 instructions, and loads and stores. For a load or store the promise covers the value loaded or stored; a secret-dependent address still selects a cache line.

**Intel DOIT**, data operand independent timing, is a mode switch in the model-specific register `IA32_UARCH_MISC_CTL` (bit 0), which processors from Ice Lake (and Atom cores from Gracemont) enumerate. Only the operating system can write it. Intel lists the instructions covered when the mode is on, including AES-NI; for older processors that do not enumerate the register, developers may assume the listed instructions behave as if the mode were on. Intel warns that enabling DOIT may cost performance and does not recommend enabling it globally, so whether a given thread runs under it is an operating-system policy.

![A green box: covered by Zkt, Arm DIT and Intel DOIT is how many cycles a listed instruction takes for any values of its operands. Below, six red boxes for what none of them covers, each with an example: memory addresses (T-table lookups), branches (a secret if-else), speculation (Spectre), power and EM (PLATYPUS), clock frequency (Hertzbleed) and prefetchers (GoFetch).](figures/timing-promise-scope.svg)

*Figure 5. The timing promises cover one channel: how long a listed instruction takes for given operands.*

Three published attacks show the edges of these promises.

- **Power.** In 2021, Lipp, Kogler, Oswald, Schwarz, Easdon, Canella and Gruss showed with PLATYPUS (IEEE Symposium on Security and Privacy) that an unprivileged program can read Intel's RAPL energy counters often enough for correlation power analysis. They recovered AES-NI keys from an SGX enclave and from a Linux kernel module in 26 hours with little I/O noise and up to 277 hours under realistic conditions, because the energy of an instruction depends on its data. Intel filtered the reported energy when SGX is enabled, and Linux restricted unprivileged access to the counters ([software-visible power channels](/software-visible-power-channels)).
- **Frequency.** In 2022, Wang, Paccagnella, He, Shacham, Fletcher and Kohlbrenner showed with Hertzbleed (USENIX Security) that frequency scaling turns power into time: the processor lowers its clock when it draws more power, so constant-time code runs longer on data that draws more power. They extracted keys remotely from two constant-time implementations of the post-quantum scheme SIKE. Intel's DOIT guidance states this limit itself.
- **Prefetchers.** In 2024, Chen and colleagues showed with GoFetch (USENIX Security) that the data memory-dependent prefetcher of Apple's processors dereferences values that look like pointers, so it leaks data that constant-time code merely loads. Setting DIT disables the prefetcher on the M3 but not on the M1 or M2: there the bit switches off more than its instruction list, which the architecture does not require ([data-dependent prefetchers](/data-dependent-prefetchers-and-value-prediction)).

**Problem.** A library on an Armv8.4 core sets DIT and encrypts with `AESE` and `AESMC`, using round keys computed once and stored at fixed addresses. Which of these attackers does DIT stop? (a) A process on the same core that probes the L1 data cache after each encryption. (b) A process that reads an energy counter. (c) A remote client that times the server while the processor changes its clock frequency with load.

> [!SOLUTION] Show solution
>
> 1. Attacker (a) sees which cache lines the encryption touched. The AES instructions read no tables, and the round keys are loaded from the same addresses for every key and plaintext, so no line depends on a secret. The cache channel is closed by the choice of instructions and by fixed addresses; DIT adds that the AES instructions themselves take the same time for all data.
> 2. Attacker (b) measures energy. DIT promises timing only, and the energy of `AESE` depends on the state it transforms, as PLATYPUS showed for AES-NI. DIT does not stop it; removing access to the counter or masking the implementation does.
> 3. Attacker (c) measures wall-clock time that depends on frequency. Each instruction still takes the same number of cycles, but the cycles get longer when the data draws more power. DIT does not stop it; fixing the frequency or making power independent of data does.
>
> DIT stops none of the three on its own: (a) is stopped by the instructions and fixed addresses, and (b) and (c) need defences outside the timing promise.

<Quiz id="q6" />

## Crypto accelerators on a system-on-chip {#accelerators}

A system-on-chip can also put cryptography in a separate engine. The choice depends on message size, where the key lives and what attacks the device must resist. There are three common ways to attach the hardware:

1. **An instruction in the core's pipeline**, like Zkne or AES-NI. There is no setup cost, but the key passes through general registers and memory that software, the operating system and a memory dump can see.
2. **A tightly coupled coprocessor** with its own instruction stream and registers, for long computations such as RSA and elliptic-curve arithmetic.
3. **A memory-mapped peripheral** on the bus, often with DMA. The driver writes the key, the IV and the data to registers, starts the engine and waits for an interrupt or polls a status bit.

A peripheral pays a fixed cost per request for programming registers and waiting, so it wins only for long messages. With friendly numbers: suppose a request costs 400 cycles of setup and the engine then needs 1 cycle per byte, while the in-core instructions need 5 cycles per byte. The two take equal time when

$$
5n = 400 + n, \qquad n = \frac{400}{5 - 1} = 100 \text{ bytes},
$$

so messages shorter than 100 bytes are faster in the core and longer ones on the peripheral.

**Where the key lives.** A peripheral's key registers are usually write-only, but software wrote the key, so it once sat in software-visible memory. **Key sideloading** removes that step. A key manager derives the key inside hardware from secrets in one-time-programmable fuses and sends it over dedicated wires into the cipher engine; software selects which key to derive and starts the operation, and never sees the key. The open-source root of trust OpenTitan has three sideload ports, one each for its AES engine, its KMAC engine for SHA-3-based MACs, and OTBN, its big-number coprocessor for RSA and elliptic curves. Clearing a sideload slot makes the key manager overwrite it with fresh random values every clock cycle until software ends the clearing. [Keys in hardware](/keys-in-hardware) covers key managers and their derivation chains.

![An SoC block diagram. The CPU and a key manager sit on a bus that carries data and commands, and an AES engine, a KMAC engine and the OTBN coprocessor hang below it. The key manager reads secrets from OTP fuses and drives red sideload wires straight into AES, KMAC and OTBN, bypassing the bus, so the key never crosses the bus.](figures/sideload.svg)

*Figure 6. Key sideloading. The CPU sends commands; the key manager delivers keys over its own wires, so no key appears on the bus or in a register the CPU can read.*

**Masking inside the engine.** The RISC-V scalar crypto specification does not aim to support power and electromagnetic countermeasures above the instruction set, and leaves them to implementers. An engine can carry them inside: OpenTitan's AES engine is protected by first-order masking with domain-oriented masking, and its documentation states the cost in latency: 12, 14 and 16 cycles per block for AES-128, 192 and 256 without masking, and 56, 66 and 72 cycles with it. For AES-128 that is $56/12 \approx 4.7$ times slower, or 3.5 cycles per byte instead of 0.75. [Masking in hardware](/masking-in-hardware) explains the technique.

> [!DEEPER] Going deeper
> **OTBN, a coprocessor for public keys.** OTBN has 32 general registers of 32 bits for control flow and 32 wide data registers of 256 bits for arithmetic. Its design keeps control flow separate from data and small, so that branches carry as little information about the data as possible, and it can securely wipe its instruction memory, data memory and internal state. [The OpenTitan case study](/case-study-opentitan) shows how these engines fit into the chip.

<Quiz id="q7" />

## Exercise: choosing an AES path for a sensor {#exercise}

A battery-powered sensor has an RV32 core with Zkne and an AES peripheral with a sideload port, built like OpenTitan's. It encrypts each 32-byte reading with AES-128 in CTR mode under a device key. The in-core code runs the 164 instructions of an AES-128 block plus 44 round-key loads, 208 cycles per block at one instruction per cycle. The peripheral costs 400 cycles per request for setup, then 12 cycles per block unmasked or 56 cycles per block masked. Which path is faster, and which would you choose if the threat model includes an attacker with an oscilloscope on the power supply?

> [!SOLUTION] Show solution
>
> 1. A 32-byte reading is 2 blocks of 16 bytes, so CTR mode encrypts 2 counter blocks.
> 2. In the core:
>
>    $$
>    2 \times 208 = 416 \text{ cycles}.
>    $$
>
> 3. On the peripheral, unmasked and masked:
>
>    $$
>    \begin{aligned}
>    400 + 2 \times 12 &= 424 \text{ cycles},\\
>    400 + 2 \times 56 &= 512 \text{ cycles}.
>    \end{aligned}
>    $$
>
> 4. Without a power attacker the core is fastest, by 8 cycles over the unmasked peripheral, but the device key must then sit in memory where software can read it.
> 5. With a power attacker, the in-core instructions and the unmasked engine both leak through power, so the masked peripheral with a sideloaded key is the right choice. It costs $512/416 \approx 1.23$ times the cycles of the in-core code, and the key never enters software-visible memory.

The next chapter, [reading RTL for security](/reading-rtl-for-security), opens Part IV by reading the hardware descriptions that engines like these are written in.

## Sources {#sources}

- RISC-V International, *RISC-V Cryptography Extensions Volume I: Scalar and Entropy Source Instructions*, published 2022 (ratified 2021).
- RISC-V International, *RISC-V Cryptography Extensions Volume II: Vector Instructions*, ratified 2023.
- Marshall, Newell, Page, Saarinen and Wolf, "The design of scalar AES Instruction Set Extensions for RISC-V", IACR Transactions on Cryptographic Hardware and Embedded Systems, 2021.
- Marshall, Page and Pham, "Implementing the Draft RISC-V Scalar Cryptography Extensions", HASP 2020.
- Gueron, *Intel Advanced Encryption Standard (AES) New Instructions Set*, Intel white paper, 2010.
- Arm, *Arm Architecture Reference Manual for A-profile architecture*: the Cryptographic Extension and PSTATE.DIT.
- Intel, *Data Operand Independent Timing ISA Guidance*.
- NIST, FIPS 197, *Advanced Encryption Standard*, and SP 800-38A, *Recommendation for Block Cipher Modes of Operation*.
- Lipp, Kogler, Oswald, Schwarz, Easdon, Canella and Gruss, "PLATYPUS: Software-based Power Side-Channel Attacks on x86", IEEE Symposium on Security and Privacy, 2021.
- Wang, Paccagnella, He, Shacham, Fletcher and Kohlbrenner, "Hertzbleed: Turning Power Side-Channel Attacks Into Remote Timing Attacks on x86", USENIX Security 2022.
- Chen, Wang, Shome, Fletcher, Kohlbrenner, Paccagnella and Genkin, "GoFetch: Breaking Constant-Time Cryptographic Implementations Using Data Memory-Dependent Prefetchers", USENIX Security 2024.
- lowRISC, OpenTitan documentation: the AES, key manager and OTBN hardware blocks.
