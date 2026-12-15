---
title: "Bit Manipulation for Algorithms"
slug: "bit-manipulation"
date: "2026-12-14"
updated: "2026-12-14"
description: "How subtracting 1 exposes the lowest set bit, and what follows from it: the power-of-two test, Kernighan's bit count, XOR cancellation for the single and missing number problems, subsets as bitmasks, bitsets for sets of small integers, and the signed-integer rules that break these tricks in C."
tags: [data-structures, algorithms, bit-manipulation, bitmasks, xor, popcount, bitsets, c]
series: "Data Structures and Algorithms"
series_order: 46
teaches: [bit-tricks, power-of-two-test, lowest-set-bit, popcount-kernighan, xor-tricks-single-number, bitmask-subsets, bitsets]
mentions: [bitwise-and-or-xor-not, shift-operators, bit-masks-set-clear-toggle-test, shift-ub-rules, twos-complement, signed-overflow-ub, lowbit, prefix-xor, bitmask-dp, subsets-permutations-generation, bitmaps, big-theta, auxiliary-vs-total-space]
prerequisites: [are-you-logical, numbers-in-a-computer, performance-of-algorithms]
merged_from: []
---

An `unsigned int` is a row of 32 bits, and the processor combines two such rows bit by bit in a single instruction. Algorithms use this in two ways. Short arithmetic identities answer questions about one number in constant time: whether it is a power of two, where its lowest set bit is, and how many of its bits are set. And one word can stand for a whole set, with bit $i$ equal to 1 when element $i$ belongs to it, so that the union of two sets is a single OR. This chapter develops both uses, the XOR tricks that interviewers ask about, subsets as bitmasks and bitsets for larger sets, and then collects the rules that make the same expressions undefined on signed integers in C.

**Prerequisites:** [Truth, Logic, and Bits](/are-you-logical) for the bitwise operators, shifts and masks; [Numbers in a Computer](/numbers-in-a-computer#twos-complement) for two's complement; [Measuring Algorithms](/performance-of-algorithms) for $\Theta$ notation.

## Bits, positions and unsigned words {#ground-rules}

A value is a row of bits numbered from 0 at the right, the least significant end. Bit $i$ has weight $2^i$, so $44 = 101100_2$ has bits 2, 3 and 5 set and equals $4 + 8 + 32$. The operators come from [Truth, Logic, and Bits](/are-you-logical#bitwise-operators): `&` gives 1 where both operands have a 1, `|` where at least one has, `^` where exactly one has, `~` flips every bit, and `<<` and `>>` move the bits left or right. The mask for bit $i$ is `1u << i`, and [masks](/are-you-logical#bit-masks) set, clear, toggle and test single bits with it.

The programs in this chapter work on `unsigned` values and assume that `unsigned` has 32 bits, as it does with every common compiler for desktops, servers and phones (the C standard promises only 16). Unsigned arithmetic is arithmetic modulo $2^{32}$: when a result does not fit, the bits above bit 31 are dropped, and nothing is undefined. The same expressions on signed `int` values run into undefined behaviour in a few places, which the [last section](#signed-pitfalls) collects.

One consequence of the modular arithmetic is used throughout. For an unsigned `x`, the value `-x` is $2^{32} - x$ (and 0 when `x` is 0), which has the same bits as `~x + 1`, the two's complement negation. The reason is that `x` and `~x` together have a 1 in every position, so for a width of $w$ bits

$$
\begin{aligned}
x + {\sim}x &= 2^{w} - 1\\
{\sim}x + 1 &= 2^{w} - x
\end{aligned}
$$

With 8 bits, which are easier to read, $12 = 00001100_2$, ${\sim}12 = 11110011_2$ and ${\sim}12 + 1 = 11110100_2 = 244$, which is $256 - 12$.

## Subtracting 1: the lowest set bit {#lowest-set-bit}

Most tricks in this chapter rest on what subtracting 1 does to the bits. Take $x = 44 = 101100_2$. Bit 0 is 0, so the subtraction has to borrow, and the borrow passes over every 0 at the bottom until it reaches the lowest set bit, here bit 2. That bit becomes 0, the zeros below it become 1s, and the bits above it do not change: $43 = 101011_2$.

In general, let the lowest set bit of a nonzero $x$ be bit $k$, so that $x$ ends in a 1 followed by $k$ zeros, and let $h$ stand for the bits above position $k$. Then

$$
\begin{aligned}
x &= h \cdot 2^{k+1} + 2^k\\
x - 1 &= h \cdot 2^{k+1} + (2^k - 1)
\end{aligned}
$$

The two values agree above bit $k$, and from bit $k$ down each has a 1 exactly where the other has a 0. Two expressions follow from this.

- **Clear the lowest set bit** with `x & (x - 1)`. Above bit $k$ both operands hold $h$, and from bit $k$ down the AND is 0, so the result is $h \cdot 2^{k+1} = x - 2^k$. For 44 it gives $101000_2 = 40$.
- **Keep only the lowest set bit** with `x & -x`. The complement ${\sim}x$ has ${\sim}h$ above bit $k$, a 0 at bit $k$ and $k$ ones below it. Adding 1 turns those $k$ ones into zeros and carries into bit $k$, so $-x$ consists of ${\sim}h$, a 1 and $k$ zeros. In the AND with $x$, the bits above position $k$ meet their own complements and give 0, and only bit $k$ survives: the result is $2^k$. For 44 it gives $100_2 = 4$.

![Six eight-bit rows. x = 44 is 00101100, x minus 1 = 43 is 00101011 and x AND (x minus 1) = 40 is 00101000. Below them, NOT x is 11010011, minus x = NOT x plus 1 is 11010100, and x AND minus x = 4 is 00000100. The column of bit 2 is shaded in every row.](figures/lowest-bit.svg)

*Figure 1. The lowest set bit of 44 is bit 2 (shaded). Subtracting 1 flips it and every bit below it; negating flips every bit above it.*

The same reasoning gives a family of one-line operations. For $x = 44$:

| Expression | Effect | Result for 44 |
|---|---|---|
| `x & (x - 1)` | clears the lowest set bit | $101000_2 = 40$ |
| `x & -x` | keeps only the lowest set bit | $000100_2 = 4$ |
| `x ^ (x - 1)` | keeps the lowest set bit and every bit below it | $000111_2 = 7$ |
| `x \| (x - 1)` | fills the zeros below the lowest set bit | $101111_2 = 47$ |
| `x \| (x + 1)` | sets the lowest 0 bit | $101101_2 = 45$ |
| `~x & (x + 1)` | keeps only the lowest 0 bit, as a 1 | $000001_2 = 1$ |

The last row is `x & -x` applied to ${\sim}x$, whose lowest set bit is the lowest 0 bit of $x$. The row before it is `x & (x - 1)` applied to ${\sim}x$ and then complemented again: clearing the lowest 1 of ${\sim}x$ is the same as setting the lowest 0 of $x$. The position $k$ itself, the number of trailing zeros, is $\log_2$ of `x & -x`; for 44 it is 2.

Taking the lowest bit and then removing it visits the set bits of a mask one at a time. The loop `for (; m != 0; m &= m - 1)` runs once per set bit of `m`, and inside it `m & -m` is the bit being visited, so the cost grows with the number of set bits and does not depend on the width of the word. [Fenwick trees](/segment-trees-and-fenwick-trees) move between their nodes by adding and subtracting `i & -i` in the same way.

<Quiz id="q1" />

### Testing for a power of two {#power-of-two}

A power of two has exactly one set bit, and a nonzero number has exactly one set bit when clearing its lowest set bit leaves nothing. The test is therefore `x != 0 && (x & (x - 1)) == 0`, which takes constant time, where dividing by 2 until an odd number appears takes up to $\log_2 x$ steps (exactly that many for a power of two).

Two details make this a favourite interview question (LeetCode 231, Power of Two). The guard `x != 0` is needed because `0 & (0 - 1)` is 0, which would make 0 a power of two. The parentheses are needed because `==` binds more tightly than `&`: written without them, `x & (x - 1) == 0` means `x & ((x - 1) == 0)`, which is true only for $x = 1$. On LeetCode the argument is a signed `int n`. Testing `n > 0` first rejects 0 and the negative numbers, none of which is a power of two, and also keeps `n - 1` from overflowing when `n` is `INT_MIN`.

> [!DEEPER] Going deeper: rounding up to a power of two, and powers of four
> [Hash tables](/hashing#rehashing) often keep their capacity a power of two, because then `i % cap` can be computed as `i & (cap - 1)`. To round a capacity $x$ (from 1 to $2^{31}$) up to the next power of two, subtract 1, copy the highest set bit into every lower position by ORing in the value shifted right by 1, 2, 4, 8 and 16, and add 1. For 44: $43 = 101011_2$ becomes $111111_2 = 63$, and $63 + 1 = 64$. Subtracting 1 first makes a power of two map to itself.
>
> LeetCode 342 (Power of Four) adds one condition to the power-of-two test: the single set bit must sit at an even position, since $4^j = 2^{2j}$. The mask `0x55555555` has 1s at all the even positions, so the extra test is `(x & 0x55555555) != 0`. It accepts $16 = 10000_2$ and rejects $8 = 1000_2$.

<Quiz id="q2" />

## Counting the set bits {#popcount}

The number of set bits in a word is its population count, or popcount (also called its Hamming weight). It is the size of a set stored as a mask, and the [Hamming distance](/are-you-logical#exercise-hamming) between two words is the popcount of their XOR.

The direct method adds bit 0 to a counter and shifts the value right until it is 0. It makes one pass for every position up to the highest set bit, so it needs 32 passes for $2^{31}$, which has a single set bit. Kernighan's method needs only one pass per set bit: it clears the lowest set bit with `x &= x - 1` until nothing is left and counts the steps. On 44 it takes three steps, $44 \to 40 \to 32 \to 0$, because 44 has three set bits.

![Four eight-bit rows: x = 44 (00101100) with n = 0, x = 40 (00101000) with n = 1, x = 32 (00100000) with n = 2 and x = 0 (00000000) with n = 3. In each nonzero row the lowest set bit is shaded.](figures/kernighan.svg)

*Figure 2. Kernighan's loop on 44. Each step removes the shaded bit, the lowest set bit, and adds 1 to the count n.*

Each step removes exactly one set bit and leaves the others in place, so the loop runs exactly $\mathrm{popcount}(x)$ times: its cost is $\Theta(\mathrm{popcount}(x))$, at most 32 for a 32-bit word. On a sparse word such as $2^{31}$ it takes 1 step where the direct method takes 32, and on a word of all ones both take 32. LeetCode 191 (Number of 1 Bits) asks for exactly this function. The method is named after Brian Kernighan because it appears as an exercise in Kernighan and Ritchie's book on C, but Peter Wegner had published it in 1960.

The program below collects the operations so far.

```c title="bits.c"
#include <stdio.h>
#include <stdbool.h>

bool is_pow2(unsigned x)          { return x != 0 && (x & (x - 1)) == 0; }
unsigned lowest_bit(unsigned x)   { return x & -x; }
unsigned clear_lowest(unsigned x) { return x & (x - 1); }

int popcount(unsigned x) {
    int n = 0;
    while (x != 0) {
        x &= x - 1;             /* remove the lowest 1 bit */
        n++;
    }
    return n;
}

int main(void) {
    unsigned xs[] = {44, 64, 96, 200, 0};
    printf("  x  pow2  lowest  cleared  ones\n");
    for (int i = 0; i < 5; i++) {
        unsigned x = xs[i];
        printf("%3u  %4d  %6u  %7u  %4d\n", x, is_pow2(x),
               lowest_bit(x), clear_lowest(x), popcount(x));
    }
    return 0;
}
```

```text output-of="bits.c"
  x  pow2  lowest  cleared  ones
 44     0       4       40     3
 64     1      64        0     1
 96     0      32       64     2
200     0       8      192     3
  0     0       0        0     0
```

<SeeLink src="verify/see/bits.c" label="Step through this in See" />

Only 64 is a power of two; its lowest bit is the whole number, so clearing it leaves 0. For $96 = 1100000_2$ the lowest bit is 32 and clearing it leaves 64, and for $200 = 11001000_2$ the lowest bit is 8. Zero passes through every function safely: it has no lowest bit and no set bits, and the guard keeps it from counting as a power of two.

> [!DEEPER] Going deeper: popcount in hardware and libraries
> Most processors count bits in one instruction, and gcc and clang expose the common bit operations as built-in functions: `__builtin_popcount`, `__builtin_ctz` (trailing zeros) and `__builtin_clz` (leading zeros). The last two are undefined for an argument of 0, so code calls them only after testing for 0. The C23 standard adds the header `<stdbit.h>` with portable versions such as `stdc_count_ones`, `stdc_trailing_zeros` and `stdc_has_single_bit`. In Java's library the same operations are `Integer.bitCount`, `Integer.lowestOneBit` and `Integer.numberOfTrailingZeros` (see [Collections in Java](/collections-in-java) for the library at large). Java's `int` and `long` are always signed, so Java defines `>>` as an arithmetic shift and adds `>>>`, which shifts in zeros.
>
> Without such an instruction, a well-known portable count works on all bits in parallel. It first adds neighbouring bits in pairs using the mask `0x55555555`, then adds the pairs into 4-bit fields with `0x33333333`, then the fields into bytes with `0x0F0F0F0F`, and finally multiplies by `0x01010101`, which adds the four byte counts into the top byte. That is a fixed dozen operations whatever the value.

<Quiz id="q3" />

## XOR: values that cancel {#xor-tricks}

Two properties of XOR make equal values cancel. The first, an identity element, OR has as well; the second, that every value is its own inverse, belongs to XOR alone among the bitwise operators:

$$
\begin{aligned}
x \oplus 0 &= x\\
x \oplus x &= 0
\end{aligned}
$$

It is also commutative and associative, so a chain of XORs can be reordered and regrouped freely. If the values of a list are paired up, equal with equal, every pair gives 0. The XOR of a whole list is therefore the XOR of the values that occur an odd number of times. Seen one bit position at a time, each result bit is 1 exactly when its column holds an odd number of 1s.

**Single Number (LeetCode 136).** Every value in an array appears twice except one, which appears once; find it in $\Theta(n)$ time with $O(1)$ extra space. For $[4, 1, 2, 1, 2]$ the running XOR is 4, 5, 7, 6 and finally 4. The intermediate values mean nothing on their own; only the end result counts, and Figure 3 shows why it is 4.

![The values 4, 1, 2, 1, 2 as three-bit rows 100, 001, 010, 001, 010. Below a line, the number of ones in the columns for bits 2, 1 and 0 is 1, 2 and 2, and the XOR row is 100, which equals 4.](figures/xor-columns.svg)

*Figure 3. Each bit of the XOR is the parity of its column. Only the column of bit 2 has an odd count, so the result is 100, which is 4.*

The obvious alternatives cost more. A hash set of values seen so far takes $\Theta(n)$ expected time and $\Theta(n)$ extra space, and sorting takes $\Theta(n \log n)$ time. The XOR solution reads the array once and keeps one variable.

**Missing Number (LeetCode 268).** An array holds $n$ distinct numbers from the range 0 to $n$, so exactly one of those $n + 1$ numbers is missing. XOR together the indices 0 to $n - 1$, the number $n$ and all the values. Every number that is present appears twice, once among the indices or as $n$ and once as a value, and cancels; the missing number appears only once. For $[3, 0, 1]$, with $n = 3$:

$$
(0 \oplus 1 \oplus 2 \oplus 3) \oplus (3 \oplus 0 \oplus 1) = 2
$$

The sum formula works as well: $0 + 1 + 2 + 3 = 6$, the values add up to 4, and $6 - 4 = 2$. In `int` arithmetic, though, the product $n(n + 1)$ in $n(n + 1)/2$ overflows once $n$ reaches 46341, while XOR stays within the bits it is given.

```c title="xor.c"
#include <stdio.h>

int single_number(const int *a, int n) {
    int x = 0;
    for (int i = 0; i < n; i++)
        x ^= a[i];              /* pairs cancel: v ^ v == 0 */
    return x;
}

int missing_number(const int *a, int n) {   /* a holds n of 0..n */
    int x = n;
    for (int i = 0; i < n; i++)
        x ^= i ^ a[i];
    return x;
}

int main(void) {
    int a[] = {4, 1, 2, 1, 2};
    int b[] = {3, 0, 1};
    int c[] = {9, 6, 4, 2, 3, 5, 7, 0, 1};
    printf("single(4 1 2 1 2) = %d\n", single_number(a, 5));
    printf("missing(3 0 1) = %d\n", missing_number(b, 3));
    printf("missing(9 6 4 2 3 5 7 0 1) = %d\n", missing_number(c, 9));
    return 0;
}
```

```text output-of="xor.c"
single(4 1 2 1 2) = 4
missing(3 0 1) = 2
missing(9 6 4 2 3 5 7 0 1) = 8
```

`missing_number` starts with `x = n` because the indices stop at $n - 1$. XOR on `int` cannot overflow, so `single_number` also works for negative values; the [last section](#signed-pitfalls) shows which operations on signed values do cause trouble, and why the chapter otherwise prefers `unsigned`.

> [!DEEPER] Going deeper: the XOR of 1 to n without a loop
> For even $m$, the numbers $m$ and $m + 1$ differ only in bit 0, so $m \oplus (m + 1) = 1$, and four consecutive numbers starting at a multiple of 4 XOR to 0. The XOR of all numbers from 1 to $n$ therefore depends only on $n \bmod 4$: it is $n$, 1, $n + 1$ or 0 when $n \bmod 4$ is 0, 1, 2 or 3. For example, 1 to 6 gives $6 + 1 = 7$. With prefix XORs $P_i = a_0 \oplus \dots \oplus a_{i-1}$, the XOR of a slice $a_l, \dots, a_r$ is $P_{r+1} \oplus P_l$, the XOR version of [prefix sums](/prefix-sums-and-subarray-problems#prefix-xor).

### Swapping without a temporary {#xor-swap}

Three XORs exchange two variables without a third one. With $a = 6 = 110_2$ and $b = 3 = 011_2$:

$$
\begin{aligned}
a &\leftarrow a \oplus b = 101_2 = 5\\
b &\leftarrow b \oplus a = 110_2 = 6\\
a &\leftarrow a \oplus b = 011_2 = 3
\end{aligned}
$$

Call the original values $A$ and $B$. After the first step $a$ holds $A \oplus B$. The second step gives $b = B \oplus A \oplus B = A$, and the third gives $a = A \oplus B \oplus A = B$.

The trick is a classic interview question, and the expected answer includes the reasons not to use it.

1. If both pointers refer to the same object, the first step computes $v \oplus v = 0$ and the value is lost. A sort that calls `swap(&a[i], &a[j])` with `i == j` hits exactly this case, and a swap through a temporary handles it correctly.
2. The one-line form `a ^= b ^= a ^= b` modifies `a` twice in one expression with no sequence point in between, which the C standard leaves undefined.
3. It is not faster. The three XORs depend on each other and must run one after another, while compilers turn a swap through a temporary into register moves or into no instructions at all.

<details><summary>Full program</summary>

```c title="xorswap.c"
#include <stdio.h>

void xor_swap(int *p, int *q) {
    *p ^= *q;
    *q ^= *p;
    *p ^= *q;
}

void temp_swap(int *p, int *q) {
    int t = *p;
    *p = *q;
    *q = t;
}

int main(void) {
    int a = 6, b = 3;
    xor_swap(&a, &b);
    printf("xor_swap(&a, &b): a = %d, b = %d\n", a, b);

    int v[] = {7, 8};
    temp_swap(&v[0], &v[0]);
    printf("temp_swap(&v[0], &v[0]): v[0] = %d\n", v[0]);
    xor_swap(&v[0], &v[0]);
    printf("xor_swap(&v[0], &v[0]):  v[0] = %d\n", v[0]);
    return 0;
}
```

```text output-of="xorswap.c"
xor_swap(&a, &b): a = 3, b = 6
temp_swap(&v[0], &v[0]): v[0] = 7
xor_swap(&v[0], &v[0]):  v[0] = 0
```

</details>

<Quiz id="q4" />

## Subsets as bitmasks {#bitmask-subsets}

Number the elements of an $n$-element set from 0 to $n - 1$. A subset is then an $n$-bit number whose bit $i$ is 1 exactly when element $i$ belongs to the subset. For $\{a, b, c\}$, with $a$ as bit 0, $b$ as bit 1 and $c$ as bit 2, the subset $\{a, c\}$ is $101_2 = 5$, the empty set is 0 and the whole set is $111_2 = 7 = 2^3 - 1$. Every number from 0 to $2^n - 1$ is exactly one subset, so counting from 0 to $2^n - 1$ visits every subset once.

![A table with one row per mask from 0 to 7. The columns c, b and a are bits 2, 1 and 0. Mask 0 is 000, the empty set; 1 is 001, {a}; 2 is 010, {b}; 3 is 011, {a, b}; 4 is 100, {c}; 5 is 101, {a, c}, shaded; 6 is 110, {b, c}; 7 is 111, {a, b, c}.](figures/subsets.svg)

*Figure 4. The eight subsets of {a, b, c}. Bit 0 stands for a, so a appears in every odd mask.*

Set operations become single bitwise operations on the masks. With `full = (1u << n) - 1`, the mask of the whole set:

| Set operation | Mask expression |
|---|---|
| union $A \cup B$ | `a \| b` |
| intersection $A \cap B$ | `a & b` |
| difference $A \setminus B$ | `a & ~b` |
| complement of $A$ | `full ^ a` |
| is element $i$ in $A$? | `(a >> i) & 1` |
| add element $i$ | `a \| (1u << i)` |
| size of $A$ | `popcount(a)` |
| is $A \subseteq B$? | `(a & b) == a` |

The complement uses `full ^ a`, because `~a` would also set the 29 unused bits above bit 2.

**Subsets (LeetCode 78)** asks for all subsets of an array of distinct numbers. The program prints the masks of $\{a, b, c\}$ in binary and the subset each one stands for.

```c title="subsets.c"
#include <stdio.h>

int main(void) {
    const char name[] = "abcd";
    int n = 3;
    for (unsigned mask = 0; mask < (1u << n); mask++) {
        printf("%u = ", mask);
        for (int i = n - 1; i >= 0; i--)          /* bits c b a */
            putchar('0' + ((mask >> i) & 1));
        printf(" = {");
        for (int i = 0; i < n; i++)
            if (mask & (1u << i))
                printf(" %c", name[i]);
        printf(" }\n");
    }
    unsigned m = 13;                              /* 1101 = {a, c, d} */
    printf("submasks of %u:", m);
    for (unsigned s = m; ; s = (s - 1) & m) {
        printf(" %u", s);
        if (s == 0)
            break;
    }
    printf("\n");
    return 0;
}
```

```text output-of="subsets.c"
0 = 000 = { }
1 = 001 = { a }
2 = 010 = { b }
3 = 011 = { a b }
4 = 100 = { c }
5 = 101 = { a c }
6 = 110 = { b c }
7 = 111 = { a b c }
submasks of 13: 13 12 9 8 5 4 1 0
```

There are $2^n$ subsets and the program spends $\Theta(n)$ on each, so it runs in $\Theta(n \cdot 2^n)$ time. That is practical up to about $n = 20$, where $2^{20} = 1048576$ subsets have to be visited. The mask must also fit its type: with a 32-bit `unsigned`, `1u << n` is defined only for $n \le 31$, and larger sets need `unsigned long long` with `1ull << i`. [Backtracking](/backtracking#choose-explore-unchoose) generates the same subsets recursively, which lets it skip whole groups of subsets that cannot lead to a solution.

<Quiz id="q5" />

### Submasks of a mask {#submasks}

Some algorithms need every subset of a given subset $m$, its submasks. The last loop of the program finds them with one line, `s = (s - 1) & m`, starting from $s = m$. For $m = 13 = 1101_2$, standing for $\{a, c, d\}$ in a four-element set, it produces 13, 12, 9, 8, 5, 4, 1 and 0: all $2^3 = 8$ submasks, from largest to smallest.

The step works like a counter whose digits are the set bits of $m$. Subtracting 1 from $s$ clears its lowest set bit and sets every bit below it, which is exactly how a binary counter counts down; ANDing with $m$ keeps only the positions that belong to $m$. So the loop counts down from $m$ to 0 through the $2^{\mathrm{popcount}(m)}$ submasks and skips everything else. The loop has to test for 0 after handling it, because $(0 - 1) \mathbin{\&} m$ is $m$ again and the loop would start over.

> [!DEEPER] Going deeper: 3 to the n, and the next subset of the same size
> Looping over every mask $m$ of an $n$-element set and, inside, over every submask of $m$ costs $3^n$ steps in total, far fewer than the $4^n$ pairs of masks, because each element is either outside $m$, inside $m$ but outside the submask, or inside both. Bitmask dynamic programming, in [Dynamic Programming Patterns](/dynamic-programming-patterns#bitmask-dp), relies on this count.
>
> Gosper's hack steps through the masks with exactly $k$ ones in increasing order. With `c = x & -x` and `r = x + c`, the next mask is `(((r ^ x) >> 2) / c) | r`. Starting from $7 = 0111_2$, the three-element subsets of a five-element set begin 7, 11, 13, 14, 19.

## Bitsets: sets of small integers {#bitsets}

A mask in one word handles sets drawn from at most 32 or 64 elements. For a larger universe, say the integers from 0 to $N - 1$, a bitset uses an array of words. With 32-bit words, element $i$ lives in word $\lfloor i / 32 \rfloor$, at bit $i \bmod 32$ of that word, and because $32 = 2^5$ both are bit operations: `i >> 5` and `i & 31`. Element 37 is in word 1, at bit 5, since $37 = 32 + 5$.

![Four boxes for words 0 to 3 hold the elements 0 to 31, 32 to 63, 64 to 95 and 96 to 127. Word 1 is enlarged below: its bits 7 down to 0 stand for the elements 39 down to 32, and bit 5, element 37, is 1. At the bottom, 37 >> 5 = 1 gives the word and 37 & 31 = 5 gives the bit.](figures/bitset.svg)

*Figure 5. Element 37 in a bitset of 32-bit words. Shifting right by 5 finds the word; the low 5 bits give the position inside it.*

A bitset spends one bit per possible element. For a million possible elements that is 31250 words or 125000 bytes, against 1000000 bytes for an array of `bool`, which takes 1 byte per element with common compilers. The bitset is eight times smaller, so much more of the set fits in the processor's caches. Adding, removing and testing an element cost $\Theta(1)$. Union, intersection and difference work a word at a time, so they cost $\Theta(N / 32)$ word operations, and the size of the set is the sum of the popcounts of its words.

The program runs the sieve of Eratosthenes on a bitset of 4 words: it marks every number below 100 that is not prime, so the unmarked numbers are the primes and their count is $N$ minus the size of the set. The key part is the bitset itself:

```c id="bitset-key"
#define N 100
#define WORDS ((N + 31) / 32)
uint32_t composite[WORDS];             /* bit i is 1: i is not prime */

void bs_add(int i) { composite[i >> 5] |= UINT32_C(1) << (i & 31); }
int  bs_has(int i) { return (composite[i >> 5] >> (i & 31)) & 1; }

int bs_count(void) {                   /* sum of the words' popcounts */
    int n = 0;
    for (int w = 0; w < WORDS; w++)
        for (uint32_t x = composite[w]; x != 0; x &= x - 1)
            n++;
    return n;
}
```

<details><summary>Full program</summary>

```c title="bitset.c"
#include <stdio.h>
#include <stdint.h>

#define N 100
#define WORDS ((N + 31) / 32)
uint32_t composite[WORDS];             /* bit i is 1: i is not prime */

void bs_add(int i) { composite[i >> 5] |= UINT32_C(1) << (i & 31); }
int  bs_has(int i) { return (composite[i >> 5] >> (i & 31)) & 1; }

int bs_count(void) {                   /* sum of the words' popcounts */
    int n = 0;
    for (int w = 0; w < WORDS; w++)
        for (uint32_t x = composite[w]; x != 0; x &= x - 1)
            n++;
    return n;
}

int main(void) {
    bs_add(0);
    bs_add(1);
    for (int p = 2; p * p < N; p++)
        if (!bs_has(p))
            for (int m = p * p; m < N; m += p)
                bs_add(m);
    printf("primes below 40:");
    for (int i = 0; i < 40; i++)
        if (!bs_has(i))
            printf(" %d", i);
    printf("\n%d primes below %d, stored in %d words\n",
           N - bs_count(), N, WORDS);
    return 0;
}
```

</details>

```text output-of="bitset.c"
primes below 40: 2 3 5 7 11 13 17 19 23 29 31 37
25 primes below 100, stored in 4 words
```

<SeeLink src="verify/see/bitset.c" label="Watch the four words fill in See" />

Four words hold 128 bits, so the last 28 bits of word 3 stand for no element. They start at 0 and nothing sets them, so the popcount does not see them. Code that complements a bitset has to clear them again, or the size would count 28 elements that do not exist.

Bitsets are common wherever the elements are small integers: the [bitmap of free blocks](/free-space-performance-and-recovery#bit-vectors) in a file system, the visited marks of a graph search, and the sieve above.

> [!DEEPER] Going deeper: bitsets in libraries
> Libraries use the machine's widest convenient word. C++ has `std::bitset<N>`, whose size is fixed at compile time, and Java's `java.util.BitSet` keeps its bits in an array of 64-bit `long` words that grows as needed. With 64-bit words the index arithmetic becomes `i >> 6` and `i & 63`.

<Quiz id="q6" />

## Signed integers: where the tricks break {#signed-pitfalls}

Every program above did its bit work on `unsigned` values, and the chapter's tricks are safe there. On a signed `int`, the same expressions run into the shift and overflow rules of [Truth, Logic, and Bits](/are-you-logical#shift-ub). Four cases come up again and again in algorithm code.

1. **Shifting a 1 into the sign bit.** With a 32-bit `int`, `1 << 31` is undefined, because $2^{31}$ is one more than `INT_MAX`. A subset loop that writes `1 << i` therefore breaks at $i = 31$; writing `1u << i` avoids it. A shift by the full width or more is undefined even for unsigned values, so `(1u << n) - 1` cannot build the mask of all 32 elements; use `~0u` for that. For 64-bit masks the left operand must already be 64 bits wide: `1 << 40` is an `int` shift and undefined, while `1ull << 40` is fine.
2. **Negating `INT_MIN`.** For `int x = INT_MIN`, both `-x` and `x - 1` overflow, which is undefined, so `x & -x` and `x & (x - 1)` are undefined there. Convert first: `(unsigned)x & -(unsigned)x` is well defined for every `int`.
3. **Shifting a negative value right.** The result is implementation-defined, and gcc and clang copy the sign bit into the vacated positions. A bit-counting loop of the form `while (x != 0) { n += x & 1; x >>= 1; }` on `int x = -8` sees $-8, -4, -2, -1$ and then $-1$ forever, since $-1 \gg 1$ is $-1$. In C, convert to `unsigned` and loop on that.
4. **Adding without `+` (LeetCode 371).** The usual solution shifts the carry `(a & b) << 1` to the left, and for negative operands that is a left shift of a negative value, which is undefined. The [interview section](#interview) does the work in `unsigned`.

Converting an `unsigned` result back to `int` when it is larger than `INT_MAX` is implementation-defined; gcc and clang reduce it modulo $2^{32}$, which gives the two's complement value. That is why the interview programs below may return `(int)result`.

<Quiz id="q7" />

## Interview questions {#interview}

LeetCode 136 and 268 were solved in [the XOR section](#xor-tricks), 191 in [Counting the set bits](#popcount), 231 in [the power-of-two test](#power-of-two) and 78 in [Subsets as bitmasks](#bitmask-subsets). Four more problems use the same tools.

**Problem 1: Single Number II (LeetCode 137).** Every value in an array appears three times except one, which appears once. Find it in $\Theta(n)$ time and $O(1)$ extra space. Example: $[2, 2, 3, 2]$ gives 3.

> [!SOLUTION] Show solution
> 1. XOR no longer helps, because three copies of a value XOR to the value itself. Count instead, one bit position at a time. In each position, the values that appear three times contribute a multiple of 3 ones, so the count modulo 3 is the bit of the single value.
> 2. For $[2, 2, 3, 2]$, written as $10_2, 10_2, 11_2, 10_2$: bit 0 is 1 only in the 3, a count of 1, and bit 1 is 1 in all four values, a count of 4. Both counts leave remainder 1:
>
>    $$
>    \begin{aligned}
>    1 \bmod 3 &= 1\\
>    4 \bmod 3 &= 1
>    \end{aligned}
>    $$
>
>    so the answer is $11_2 = 3$.
> 3. The loop runs over 32 positions and $n$ values: $\Theta(32n) = \Theta(n)$ time and $O(1)$ space. Counting on the `unsigned` bits and converting back at the end also handles negative values.

**Problem 2: Single Number III (LeetCode 260).** Exactly two values appear once and every other value appears twice. Find the two. Example: $[1, 2, 1, 3, 2, 5]$ gives 3 and 5.

> [!SOLUTION] Show solution
> 1. XOR everything. The pairs cancel and what remains is $x = 3 \oplus 5 = 011_2 \oplus 101_2 = 110_2 = 6$. Since the two singles differ, $x \ne 0$.
> 2. Any set bit of $x$ is a position where the two singles differ. Take the lowest one, $d = x \mathbin{\&} {-x} = 010_2 = 2$.
> 3. Split the array by whether `a & d` is nonzero, that is, by bit 1, the bit that $d$ marks. The values with that bit set are 2, 3 and 2, which XOR to 3; the others are 1, 1 and 5, which XOR to 5. Each pair lands in the same group, so it still cancels, and each single lands in a different group.
> 4. Two passes over the array: $\Theta(n)$ time, $O(1)$ space.

**Problem 3: Counting Bits (LeetCode 338).** Return the popcounts of all numbers from 0 to $n$ in $\Theta(n)$ time. Example: $n = 5$ gives 0, 1, 1, 2, 1, 2.

> [!SOLUTION] Show solution
> 1. Shifting $i$ right by one drops bit 0 and keeps the other bits, so the popcount of $i$ is the popcount of $i \gg 1$, a smaller number already computed, plus bit 0 of $i$:
>
>    $$
>    \mathrm{ans}[i] = \mathrm{ans}[i \gg 1] + (i \mathbin{\&} 1)
>    $$
>
> 2. For $n = 5$: ans[0] = 0, ans[1] = ans[0] + 1 = 1, ans[2] = ans[1] + 0 = 1, ans[3] = ans[1] + 1 = 2, ans[4] = ans[2] + 0 = 1 and ans[5] = ans[2] + 1 = 2.
> 3. Each entry takes constant time, so the whole table costs $\Theta(n)$. The recurrence $\mathrm{ans}[i] = \mathrm{ans}[i \mathbin{\&} (i - 1)] + 1$, which removes the lowest set bit instead, works equally well.

**Problem 4: Sum of Two Integers (LeetCode 371).** Add two integers without using `+` or `-`. Example: 5 and 3 give 8.

> [!SOLUTION] Show solution
> 1. Adding bit by bit, $a \oplus b$ is the sum without carries, and $a \mathbin{\&} b$ marks the positions that produce a carry, which moves one place left. So $a + b = (a \oplus b) + ((a \mathbin{\&} b) \ll 1)$, and the same step can be repeated on the two new numbers until the carry is 0. This is the column-by-column addition of [Signed Number Arithmetic](/signed-number-arithmetic#binary-addition), done on all 32 columns at once.
> 2. For $5 = 101_2$ and $3 = 011_2$ the pairs (sum without carries, carry) are
>
>    $$
>    \begin{aligned}
>    (5, 3) &\to (6, 2)\\
>    (6, 2) &\to (4, 4)\\
>    (4, 4) &\to (0, 8)\\
>    (0, 8) &\to (8, 0)
>    \end{aligned}
>    $$
>
>    so the sum is 8, after 4 rounds.
> 3. The loop ends: after round $t$ the lowest $t$ bits of the carry are 0, so with 32-bit words the carry is 0 after at most 32 rounds. A long carry chain gets close to that: $-2 + 3$ takes 31 rounds, because the carry runs through the 30 ones of $-2$ above bit 1.
> 4. In C the work must be done in `unsigned`: for a negative operand, `(a & b) << 1` would left-shift a negative value, which is undefined. The result is converted back to `int` at the end.

<details><summary>Full program</summary>

```c title="interview.c"
#include <stdio.h>

int single_of_three(const int *a, int n) {           /* LeetCode 137 */
    unsigned result = 0;
    for (int b = 0; b < 32; b++) {
        int ones = 0;
        for (int i = 0; i < n; i++)
            ones += ((unsigned)a[i] >> b) & 1;
        if (ones % 3 != 0)
            result |= 1u << b;
    }
    return (int)result;
}

void two_singles(const int *a, int n, int *p, int *q) { /* LeetCode 260 */
    unsigned x = 0, r = 0, s = 0;
    for (int i = 0; i < n; i++)
        x ^= (unsigned)a[i];
    unsigned d = x & -x;              /* a bit in which the two differ */
    for (int i = 0; i < n; i++) {
        if ((unsigned)a[i] & d)
            r ^= (unsigned)a[i];
        else
            s ^= (unsigned)a[i];
    }
    *p = (int)r;
    *q = (int)s;
}

void count_bits(int n, int *ans) {                    /* LeetCode 338 */
    ans[0] = 0;
    for (int i = 1; i <= n; i++)
        ans[i] = ans[i >> 1] + (i & 1);
}

int add(int a, int b, int *rounds) {                  /* LeetCode 371 */
    unsigned x = (unsigned)a, y = (unsigned)b;
    *rounds = 0;
    while (y != 0) {
        unsigned carry = (x & y) << 1;
        x ^= y;                       /* sum without the carries */
        y = carry;
        ++*rounds;
    }
    return (int)x;
}

int main(void) {
    int a[] = {2, 2, 3, 2}, b[] = {0, 1, 0, 1, 0, 1, 99};
    printf("single_of_three(2 2 3 2) = %d\n", single_of_three(a, 4));
    printf("single_of_three(0 1 0 1 0 1 99) = %d\n", single_of_three(b, 7));

    int c[] = {1, 2, 1, 3, 2, 5}, p, q;
    two_singles(c, 6, &p, &q);
    printf("two_singles(1 2 1 3 2 5) = %d %d\n", p, q);

    int ans[6];
    count_bits(5, ans);
    printf("count_bits(5) =");
    for (int i = 0; i <= 5; i++)
        printf(" %d", ans[i]);
    printf("\n");

    int r1, r2;
    int s1 = add(5, 3, &r1), s2 = add(-2, 3, &r2);
    printf("add(5, 3) = %d in %d rounds\n", s1, r1);
    printf("add(-2, 3) = %d in %d rounds\n", s2, r2);
    return 0;
}
```

```text output-of="interview.c"
single_of_three(2 2 3 2) = 3
single_of_three(0 1 0 1 0 1 99) = 99
two_singles(1 2 1 3 2 5) = 3 5
count_bits(5) = 0 1 1 2 1 2
add(5, 3) = 8 in 4 rounds
add(-2, 3) = 1 in 31 rounds
```

</details>

<Quiz id="q8" />

The subsets of this chapter were generated by counting. [Backtracking](/backtracking), the next chapter, builds them one decision at a time instead, which is what makes it possible to abandon a partial subset as soon as it cannot succeed.
