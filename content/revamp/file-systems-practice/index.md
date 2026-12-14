---
title: "File Systems Practice: Inodes, Allocation, Links and Permissions"
slug: "file-systems-practice"
date: "2026-12-13"
updated: "2026-12-13"
description: "Graded file-system problems with step-by-step solutions on inode block maps, contiguous, linked and FAT allocation, hard and symbolic links, directory permissions, POSIX ACLs and the umask."
tags: [operating-systems, file-systems, inode, fat, permissions, acl, practice-problems]
series: "Operating Systems"
series_order: 50
teaches: [inode-questions, allocation-questions, link-permission-questions]
mentions: [inode, inode-max-file-size, sparse-files, contiguous-allocation-files, linked-allocation-fat, indexed-allocation, extents, external-vs-internal-fragmentation, compaction, general-graph-directories, hard-vs-soft-links, directory-link-counts, unix-permission-bits, access-control-lists, umask]
prerequisites: [file-system-implementation-and-allocation, directories-links-and-file-protection]
merged_from: []
---

This chapter is a problem set on the Unix inode, the allocation methods, links and file protection; each section links the parts of the earlier chapters it uses. Each problem hides one twist that a quick reading misses, and each solution names it. Several answers were checked on real file systems built inside image files on a Linux machine.

Work each problem on paper before opening its solution. The numbers are chosen so that every step can be done by hand.

## Rules every problem uses {#conventions}

A file-system answer depends on its counting rules as much as on the method. Every problem uses these rules unless its statement says otherwise.

- KiB, MiB, GiB and TiB are powers of two: 1 KiB is 1024 bytes.
- Blocks, clusters and bytes are numbered from 0. Byte $n$ of a file with block size $B$ lies in logical block $\lfloor n/B \rfloor$ at offset $n \bmod B$.
- A disk read is one block read from the disk. When a file is open, its inode or directory entry is already in memory. Index blocks are not cached unless the problem says so; a FAT is cached unless the problem says so.
- The classic Unix inode has 12 direct pointers, then one single, one double and one triple indirect pointer. With pointers of $p$ bytes, one index block holds $P = B/p$ pointers.
- Linked allocation keeps the next-block pointer inside each block, so a block carries $B - p$ bytes of data.

**Finding a block under an inode.** Take the logical block number $r$. Subtract 12; if the result is negative, the block is direct. Otherwise subtract $P$, then $P^2$, and stop at the first level whose range still contains $r$. Inside level $k$ the entries to follow are $\lfloor r/P^{k-1}\rfloor \bmod P$, and so on down to $r \bmod P$. With the inode in memory, a block at level $k$ costs $k$ index-block reads plus the data block itself.

Figure 1 runs the method on a toy inode with $P = 4$, small enough to draw whole. The direct pointers cover blocks 0 to 11, the single indirect 12 to 15, the double 16 to 31 and the triple 32 to 95. For block 57, $57 - 12 = 45$, $45 - 4 = 41$ and $41 - 16 = 25$, which is less than $4^3 = 64$, so the block sits in the triple tree at position $r = 25$. The triple block's entry is $\lfloor 25/16 \rfloor = 1$ with 9 left over, the next entry is $\lfloor 9/4 \rfloor = 2$ with 1 left over, and the last entry is 1. Reading it costs four disk reads: three index blocks and the data block.

![A tree drawn from an inode at the top. The inode's 12 direct pointers lead to blocks 0 to 11, its single indirect pointer to an index block for blocks 12 to 15, its double indirect pointer to blocks 16 to 31 through two levels, and its triple indirect pointer to blocks 32 to 95 through three levels. The path to block 57 is highlighted: triple block entry 1, then entry 2 of a level-2 block, then entry 1 of a level-3 block, then the data block. Under the tree the arithmetic 57 − 12 − 4 − 16 = 25, 25 = 1 × 16 + 2 × 4 + 1 is written out.](figures/inode-toy-tree.svg)

*Figure 1. The toy inode with four pointers per index block. Block 57 is reached through entries 1, 2 and 1 of the triple tree.*

The same steps in C, applied to the toy tree and to two problems below:

```c id="blockpath-where"
/* Where byte n lives under a classic Unix inode (12 direct,
   1 single, 1 double, 1 triple indirect); inode in memory. */
void where(long long B, long long ptr, long long n)
{
    long long P = B / ptr, r = n / B, span = 1;
    printf("P=%lld byte %lld: block %lld offset %lld, ",
           P, n, r, n % B);
    if (r < 12) { printf("direct, 1 read\n"); return; }
    r -= 12;
    for (int level = 1; level <= 3; level++) {
        span *= P;                /* blocks under this pointer */
        if (r < span) {
            printf("level %d, entries", level);
            for (long long s = span / P; s >= 1; s /= P)
                printf(" %lld", r / s % P);
            printf(", %d reads\n", level + 1);
            return;
        }
        r -= span;
    }
    printf("beyond the triple indirect\n");
}
```

The full program calls `where` for the toy tree and for Problems 3 and 4.

<details><summary>Full program</summary>

```c title="blockpath.c"
#include <stdio.h>

/* Where byte n lives under a classic Unix inode (12 direct,
   1 single, 1 double, 1 triple indirect); inode in memory. */
void where(long long B, long long ptr, long long n)
{
    long long P = B / ptr, r = n / B, span = 1;
    printf("P=%lld byte %lld: block %lld offset %lld, ",
           P, n, r, n % B);
    if (r < 12) { printf("direct, 1 read\n"); return; }
    r -= 12;
    for (int level = 1; level <= 3; level++) {
        span *= P;                /* blocks under this pointer */
        if (r < span) {
            printf("level %d, entries", level);
            for (long long s = span / P; s >= 1; s /= P)
                printf(" %lld", r / s % P);
            printf(", %d reads\n", level + 1);
            return;
        }
        r -= span;
    }
    printf("beyond the triple indirect\n");
}

int main(void)
{
    where(16, 4, 57 * 16);          /* the toy tree */
    where(4096, 4, 5000000000LL);   /* Problem 3 */
    where(2048, 8, 548814);         /* Problem 4 */
    where(2048, 8, 548913);
    return 0;
}
```

</details>

```text output-of="blockpath"
P=4 byte 912: block 57 offset 0, level 3, entries 1 2 1, 4 reads
P=1024 byte 5000000000: block 1220703 offset 512, level 3, entries 0 167 83, 4 reads
P=256 byte 548814: block 267 offset 1998, level 1, entries 255, 2 reads
P=256 byte 548913: block 268 offset 49, level 2, entries 0 0, 3 reads
```

A block size of 16 bytes with 4-byte pointers gives $P = 4$, which is how the toy tree is fed to the same function.

## Inode questions {#inode}

These problems practise the [maximum file size](/file-system-implementation-and-allocation#max-file-size), the [offset-to-block mapping](/file-system-implementation-and-allocation#offset-to-block) and the [count of index blocks](/file-system-implementation-and-allocation#index-block-count) of the classic Unix inode.

**Problem 1.** A Unix file system uses the classic inode with 8 KiB blocks and 4-byte block numbers. (a) How large a file can the inode's pointer tree describe? (b) How large a file can this file system actually hold?

> [!SOLUTION] Show solution
>
> 1. One index block holds $P = 8192/4 = 2048 = 2^{11}$ pointers.
> 2. The direct pointers reach $12 \times 8\text{ KiB} = 96$ KiB, and the single indirect $2048 \times 8\text{ KiB} = 16$ MiB.
> 3. The double indirect reaches $2^{22}$ blocks of $2^{13}$ bytes:
>
>    $$
>    2^{22} \times 2^{13} = 2^{35} \text{ B} = 32 \text{ GiB}.
>    $$
>
> 4. The triple indirect reaches $2^{33}$ blocks:
>
>    $$
>    2^{33} \times 2^{13} = 2^{46} \text{ B} = 64 \text{ TiB}.
>    $$
>
>    The tree therefore describes $64\text{ TiB} + 32\text{ GiB} + 16\text{ MiB} + 96\text{ KiB}$, about 64 TiB. This answers (a).
> 5. A 4-byte block number can name only $2^{32}$ different blocks, so the whole volume is at most
>
>    $$
>    2^{32} \times 2^{13} = 2^{45} \text{ B} = 32 \text{ TiB},
>    $$
>
>    half of what the tree describes. A file cannot be larger than its volume, and the superblock, inode table and index blocks also take space, so the answer to (b) is a little less than 32 TiB.
>
> The trap is to stop at the tree. Always compare the tree with $2^{\text{pointer bits}} \times B$; the smaller of the two is the limit. Real ext2 adds further limits of its own, such as the 32-bit count of 512-byte sectors in the inode, which caps files at 2 TiB; ext4's huge_file feature lifts that cap.

**Problem 2.** A file-system manual says that its classic Unix inode's single indirect pointer alone reaches 4 MiB of a file and its double indirect pointer alone reaches 4 GiB. Find the block size, the pointer size and the largest file.

> [!SOLUTION] Show solution
>
> 1. With $P$ pointers per block of $B$ bytes, the single indirect reaches $P \cdot B$ bytes and the double indirect $P^2 \cdot B$ bytes.
> 2. Divide the two coverages; $B$ and one $P$ cancel:
>
>    $$
>    P = \frac{4\text{ GiB}}{4\text{ MiB}} = \frac{2^{32}}{2^{22}} = 2^{10} = 1024.
>    $$
>
> 3. Then $B = 2^{22}/2^{10} = 2^{12} = 4096$ bytes, and the pointer size is $4096/1024 = 4$ bytes.
> 4. The largest file is $12 \times 4\text{ KiB} + 4\text{ MiB} + 4\text{ GiB} + 4\text{ TiB}$, which is 4,402,345,721,856 bytes, about 4 TiB. Each level is exactly $P$ times the one before it.
>
> The trap is to take the square root of 4 GiB as the number of pointers. The double coverage is $P \cdot P \cdot B$, so the square root also contains the block size. Dividing neighbouring levels gives $P$ directly.

**Problem 3.** A 64 MiB image file is formatted as ext2 with 4096-byte blocks; ext2 keeps the classic block map with 4-byte block numbers, and its large-file feature allows files above 2 GiB. A new file `sp` receives one byte at offset 0 and one byte at offset 5,000,000,000, and nothing in between. (a) What size does `ls` report? (b) How many blocks are allocated, and which ones? (c) How many disk reads does reading byte 5,000,000,000 take, with the inode in memory?

> [!SOLUTION] Show solution
>
> 1. The size is the last byte's offset plus one, 5,000,000,001 bytes. The size records where the file ends; the space it occupies is counted separately.
> 2. Byte 0 is in logical block 0, reached by direct pointer 0: one data block and no index block.
> 3. For the far byte, $5000000000 = 1220703 \times 4096 + 512$, so it is logical block 1220703 at offset 512, and $P = 1024$.
> 4. Subtracting 12, then 1024, then $1024^2 = 1048576$ leaves $r = 171091$, which is less than $1024^3$, so the block lies in the triple tree.
> 5. The entries are $\lfloor 171091/1048576 \rfloor = 0$ in the triple block, $\lfloor 171091/1024 \rfloor \bmod 1024 = 167$ in the level-2 block and $171091 \bmod 1024 = 83$ in the level-3 block.
> 6. Allocated: two data blocks plus the triple, level-2 and level-3 index blocks on the path, five blocks or 20 KiB. Reading the far byte takes four disk reads: triple, level 2, level 3 and data.
> 7. Every other pointer is zero. These unwritten ranges are holes; reading one returns zeros without touching the disk.
>
> The trap is to divide the size by the block size and answer 1,220,704 blocks. A hole has no block. Only written blocks and the index blocks on their paths are allocated.

> [!REALRUN] On a real machine
>
> The file was built with `dd` in an ordinary directory, copied into a fresh 64 MiB ext2 image with `debugfs`, and its inode was printed. Blockcount is in 512-byte sectors, so 40 sectors are the predicted 20 KiB. The block map shows logical block 0, the triple (TIND), level-2 (DIND) and level-3 (IND) index blocks, and logical block 1220703, five blocks in all.
>
> ```text
> $ debugfs -R "stat sp" sp.img
> User:     0   Group:     0   Project:     0   Size: 5000000001
> Links: 1   Blockcount: 40
> BLOCKS:
> (0):1037, (TIND):1038, (DIND):1039, (IND):1040, (1220703):1041
> TOTAL: 5
> ```

**Problem 4.** A Unix inode uses 2 KiB blocks and 8-byte pointers (64-bit block numbers). A file is open, so its inode is in memory, and no other block of the file is cached. One `read` call asks for 100 bytes starting at byte 548,814. How many disk reads does this call cause?

> [!SOLUTION] Show solution
>
> 1. $P = 2048/8 = 256$. Direct blocks are 0 to 11, the single indirect covers 12 to $12 + 256 - 1 = 267$, and the double starts at 268.
> 2. The first byte: $548814 = 267 \times 2048 + 1998$, so block 267 at offset 1998. The last byte is $548814 + 99 = 548913$, which is block 268 at offset 49.
> 3. The 100 bytes straddle a block boundary that is also the boundary between the single and double ranges: 50 bytes lie in block 267 and 50 in block 268.
> 4. Block 267 is the last entry (255) of the single indirect block: read the single indirect block, then the data block. That is 2 reads.
> 5. Block 268 is entry 0 of the double indirect block and entry 0 of its first level-2 block: double, level 2, data. That is 3 reads.
> 6. The call costs 5 disk reads for 100 bytes.
>
> The trap is to notice that 100 bytes fit in one block and answer 2. Always check both the first and the last byte of a range.

**Problem 5.** This block map comes from a real ext2 image with 1 KiB blocks. The file `big` is 300 KiB long.

| Logical blocks | Disk blocks |
|:--|:--|
| 0 to 11 | 658 to 669 |
| single indirect block | 1170 |
| 12 to 15 | 670 to 673 |
| 16 to 63 | 1201 to 1248 |
| 64 to 127 | 1281 to 1344 |
| 128 to 255 | 1409 to 1536 |
| 256 to 267 | 1665 to 1676 |
| double indirect block | 1171 |
| its first level-2 block | 1172 |
| 268 to 299 | 1677 to 1708 |

(a) Which disk blocks hold byte 200,000 and byte 280,000 of `big`? (b) How many disk reads does each take, with the inode in memory and nothing cached? (c) The image starts with disk block 0. At which byte offset of the image file does byte 200,000 of `big` lie?

> [!SOLUTION] Show solution
>
> 1. $200000 = 195 \times 1024 + 320$: logical block 195, offset 320. It lies between 12 and 267, so under the single indirect, in the run 128 to 255 that starts at disk block 1409. Disk block $1409 + (195 - 128) = 1476$.
> 2. Reads: the single indirect block 1170, then data block 1476, 2 reads.
> 3. $280000 = 273 \times 1024 + 448$: logical block 273, offset 448, past 267, so under the double indirect, in the run 268 to 299 that starts at 1677. Disk block $1677 + (273 - 268) = 1682$.
> 4. Reads: double indirect 1171, level-2 block 1172, data 1682, 3 reads.
> 5. In the image file, block 1476 starts at byte $1476 \times 1024$, so the byte lies at
>
>    $$
>    1476 \times 1024 + 320 = 1511744.
>    $$
>
> The trap is $658 + 195 = 853$, as if the file were contiguous. A block map holds one pointer per block, and here the data lies in five separate runs (the table splits two of them where the single and the double indirect ranges begin).

**Problem 6.** Two designs use the same classic Unix inode and 4 KiB blocks. Design A stores block numbers in 4 bytes and design B in 8 bytes. (a) What is the largest file in each? (b) How many index blocks does a file of exactly 1 GiB need in each? (c) Why would anyone choose B?

> [!SOLUTION] Show solution
>
> 1. $P = 4096/4 = 1024$ for A and $4096/8 = 512$ for B. Doubling the pointer halves $P$.
> 2. Single indirect: 4 MiB and 2 MiB. Double: $P^2 \times 4$ KiB, 4 GiB and 1 GiB. Triple: $P^3 \times 4$ KiB, 4 TiB and 512 GiB.
> 3. Largest file: about 4 TiB for A and about 513 GiB for B. The triple range shrank by $2^3 = 8$.
> 4. A 1 GiB file has $2^{30}/2^{12} = 262144$ blocks. After the direct and single ranges, A has $262144 - 1036 = 261108$ blocks left for the double range and B has $262144 - 524 = 261620$.
> 5. Each level-2 block maps $P$ blocks: A needs $\lceil 261108/1024 \rceil = 255$ and B needs $\lceil 261620/512 \rceil = 511$. Adding the single and double blocks gives 257 index blocks (about 1 MiB) for A and 513 (about 2 MiB) for B.
> 6. The reason to choose B is the size of the volume. With 4-byte numbers a volume has at most $2^{32} \times 4$ KiB = 16 TiB, while 8-byte numbers remove any practical limit.
>
> In both designs a 1 GiB file ends inside the double range, so any byte costs at most 3 reads. The trap is to assume that larger pointers mean larger files: they give larger volumes, smaller files and more index blocks.

**Problem 7.** An old Unix variant uses 512-byte blocks and 4-byte pointers, with an unknown number $D$ of direct pointers followed by one single, one double and one triple indirect pointer. With the inode in memory and nothing cached, reading byte 69,600 takes 2 disk reads and reading byte 69,700 takes 3. Find $D$ and the largest file.

> [!SOLUTION] Show solution
>
> 1. $P = 512/4 = 128$.
> 2. $69600 = 135 \times 512 + 480$ and $69700 = 136 \times 512 + 68$: logical blocks 135 and 136.
> 3. With the inode in memory, 2 reads means the single range and 3 means the double range. So block 135 is the last block of the single range and 136 the first of the double range.
> 4. The single range covers blocks $D$ to $D + 127$, so $D + 127 = 135$ and $D = 8$.
> 5. The largest file:
>
>    $$
>    \begin{aligned}
>    &(8 + 128 + 128^2 + 128^3) \times 512\\
>    &\quad = 1082200064 \text{ bytes},
>    \end{aligned}
>    $$
>
>    about 1 GiB.
>
> The trap is to assume 12 direct pointers. Then the single range would be 12 to 139, and both bytes would cost 2 reads. The read counts locate the boundary.

**Problem 8.** A 128 MiB image is formatted as ext2 with 1 KiB blocks and 4-byte block numbers. A file `f` of exactly 67,383,296 bytes is written from the start. (a) How many 1 KiB units does `ls -s` report for `f`? (b) One more byte is then appended. How many new blocks does the file system allocate?

> [!SOLUTION] Show solution
>
> 1. $67383296/1024 = 65804$ data blocks, and $P = 1024/4 = 256$.
> 2. $12 + 256 + 256^2 = 12 + 256 + 65536 = 65804$, so the file fills the direct, single and double ranges exactly.
> 3. Index blocks: 1 single, 1 double and 256 full level-2 blocks under it, 258 in all. `ls -s` reports $65804 + 258 = 66062$.
> 4. The extra byte goes to logical block 65804, the first block of the triple range, which was empty. It needs a new triple block, a new level-2 block, a new level-3 block and a new data block: 4 new blocks, and `ls -s` reports 66066.
> 5. The next 1023 bytes fit in the same data block, and blocks 65805 to 66059 reuse the same level-3 block, so each of them costs only one new block.
>
> On a real 1 KiB ext2 image the file showed 66062 before the append and 66066 after it, and its new triple, level-2 and level-3 blocks appeared in the block map. The trap is to think one byte costs at most one block: the first block past a full level brings its whole path of index blocks.

**Problem 9.** A file system uses the classic inode with 4 KiB blocks and 4-byte pointers. A file of exactly 6 MiB is open and is read from start to end, 4 KiB at a time. Count the disk reads (a) if no index block stays in memory, so every block finds its path again, and (b) if every index block stays in memory once read.

> [!SOLUTION] Show solution
>
> 1. $P = 1024$, and $6\text{ MiB}/4\text{ KiB} = 1536$ blocks, logical 0 to 1535. Direct: 0 to 11; single: 12 to 1035; double: 1036 to 1535.
> 2. (a) The 12 direct blocks cost 1 read each, 12. The 1024 single blocks cost 2 each, 2048. The remaining $1536 - 1036 = 500$ blocks cost 3 each, 1500. The total is $12 + 2048 + 1500 = 3560$.
> 3. (b) Each data block is read once, 1536, plus the single indirect, the double indirect and one level-2 block (500 blocks fit under one), so 1539.
>
> Caching saves $3560 - 1539 = 2021$ reads. The trap is to answer 1536, which counts only data blocks. Without caching, the single indirect block alone is read 1024 times.

> [!DEEPER] Going deeper: the inode in xv6
>
> The teaching kernel xv6 has a small version of this inode. It keeps 12 direct block numbers and one single indirect block, with 1 KiB blocks and 4-byte block numbers, so one indirect block adds 256 more and a file has at most 268 blocks ([the limit in fs.h](xv6:kernel/fs.h#L28)). Its [bmap()](xv6:kernel/fs.c#bmap) is the subtraction of this section: a number below 12 is direct, otherwise 12 is subtracted and the number is looked up in the indirect block. Both levels allocate on demand, a data block or an index block the first time something is written under it. Byte 200,000 of Problem 5 would take the same walk in xv6, but the 300-block file itself could not exist there: block 273, which holds byte 280,000, is past xv6's limit of 268 blocks.

<Quiz id="q1" />

## Allocation questions {#allocation}

These problems compare [contiguous](/file-system-implementation-and-allocation#contiguous), [linked](/file-system-implementation-and-allocation#linked), [FAT](/file-system-implementation-and-allocation#fat) and [indexed](/file-system-implementation-and-allocation#indexed) allocation. Count the reads and writes as well as the blocks.

**Problem 10.** Contiguous allocation with 4096-byte blocks. The file `report` is 20 blocks long. The operating system reports that byte 50,000 of `report` is byte 848 of disk block 263; the start block is not given. (a) Where does `report` start, and which disk block holds its byte 70,000? (b) `report` must grow by 6 blocks. Blocks 271 to 274 are free and block 275 belongs to another file. What does this append cost in block reads and writes?

> [!SOLUTION] Show solution
>
> 1. $50000 = 12 \times 4096 + 848$, so byte 50,000 is in logical block 12, and the offset 848 matches the report.
> 2. Logical block $i$ lies at disk block $\text{start} + i$, so $\text{start} = 263 - 12 = 251$. The file occupies 251 to 270.
> 3. $70000 = 17 \times 4096 + 368$. Logical block 17 is inside the 20 blocks, at disk block $251 + 17 = 268$, offset 368.
> 4. Only 4 free blocks follow the file. Contiguous allocation needs one run, so the file must move to a hole of 26 blocks: read the 20 old blocks and write 26, 46 block I/Os, and update the start in the directory entry. With room after the file, the append would cost only 6 writes.
>
> The trap is counting blocks from 1. Then byte 50,000 lands in the 13th block, the start becomes 250, and every later answer shifts by one. Filling 271 to 274 and putting 2 blocks elsewhere is not contiguous allocation; that is an extent, as [ext4](/vfs-nfs-and-modern-file-systems#ext4-extents) would do it.

**Problem 11.** Linked allocation with 1024-byte blocks and 4-byte pointers. A file holds 30,700 bytes. (a) How many blocks does it occupy? (b) How many disk reads does reading its byte 28,600 take? (c) 2,000 bytes are appended. How many block reads and writes does that take if the directory entry records only the first block, and if it records the first and the last?

> [!SOLUTION] Show solution
>
> 1. Each block carries $1024 - 4 = 1020$ bytes of data. Thirty blocks hold only 30,600 bytes, so the file needs 31 blocks, index 0 to 30, and the last holds $30700 - 30 \times 1020 = 100$ bytes.
> 2. $28600 = 28 \times 1020 + 40$, so the byte is in chain block 28. Its address is stored in block 27, and so on back to the start: blocks 0 to 28 are read, 29 reads.
> 3. Block 30 has $1020 - 100 = 920$ free bytes. The remaining $2000 - 920 = 1080$ bytes need 2 new blocks, holding 1020 and 60 bytes.
> 4. First block only: walk the chain to block 30 (31 reads), rewrite block 30 with the new data and the pointer to the first new block, and write the 2 new blocks: $31 + 3 = 34$ I/Os.
> 5. First and last: read block 30, write it, write 2 new blocks: 4 I/Os.
>
> The trap is dividing by 1024, which gives 30 blocks and 28 reads, both wrong. Another trap is to count only the 2 new writes: the old last block must be read and rewritten.

Proses finds byte 28,600 at offset 40 of file block 28 but also reads the inode's block, so it reports 30 reads where this problem counts 29.

<ProsesReplay input="verify/proses/linked-walk.json" label="Follow the chain to the byte in Proses" />

**Problem 12.** A file of 400 blocks uses 4096-byte blocks and 4-byte pointers and is open. (a) One program reads the whole file in order, block 0 to block 399. (b) Later another program opens the file and reads only block 399. Count the disk reads in each case for contiguous allocation, linked allocation, a cached FAT, indexed allocation with one index block per file and a two-level index. An index block, once read, stays in memory.

> [!SOLUTION] Show solution
>
> 1. **Contiguous.** (a) 400. (b) Block 399 is at $\text{start} + 399$: 1 read.
> 2. **Linked.** (a) Each block read in order already holds the address of the next, so every block is read once: 400. (b) The address of block 399 is inside block 398, and so on: blocks 0 to 399, 400 reads.
> 3. **Cached FAT.** (a) The chain is followed in RAM, so only data is read: 400. (b) Walk the chain in RAM, then 1 read.
> 4. **One index block** (1024 pointers, enough for 400). (a) $1 + 400 = 401$. (b) Index and data: 2.
> 5. **Two levels.** (a) The outer block and one inner block: 402. (b) Outer, inner, data: 3.
>
> In order, every method costs about one read per block: 400, 400, 400, 401 and 402. The difference appears on a jump: 1, 400, 1, 2 and 3. The trap is to sum $1 + 2 + \dots + 400 = 80200$ for sequential linked reading, as if each block restarted the chain.

**Problem 13.** A disk holds 40,000 files of 6 KiB and 10,000 files of 1 MiB, with 4096-byte blocks and 4-byte pointers. Beyond the data blocks, how many extra blocks do all files together need under (a) linked allocation, (b) indexed allocation with one index block per file, and (c) the Unix inode with 12 direct pointers and indirect blocks?

> [!SOLUTION] Show solution
>
> 1. Data alone: 2 blocks per small file and 256 per large file, $40000 \times 2 + 10000 \times 256 = 2640000$ blocks.
> 2. **Linked:** each block carries 4092 bytes. A small file needs $\lceil 6144/4092 \rceil = 2$ blocks, no extra, because the slack in its last block absorbs the pointers. A large file needs $\lceil 1048576/4092 \rceil = 257$ blocks, since $1048576/4092 = 256.25$: the pointers cost one whole block. Total extra: 10,000.
> 3. **Indexed:** every file gets one index block (256 pointers fit in one), so $40000 + 10000 = 50000$ extra.
> 4. **Inode:** a small file uses 2 direct pointers and needs no index block. A large file uses 12 direct pointers and puts the other 244 under one single indirect block. Total extra: 10,000.
>
> Indexed allocation wastes 40,000 more blocks, about 156 MiB, all on small files. And to reach the last block of a 1 MiB file, linked allocation needs 257 reads, the other two 2. The inode wins both ways. A file of exactly 4096 bytes needs 2 blocks under linked allocation, because 4 bytes spill past 4092. The trap is to assume that linked allocation always wins because it costs only 4 bytes per block.

**Problem 14.** A disk of 40 blocks uses contiguous allocation. The files occupy A: 0 to 5, B: 9 to 12, C: 16 to 23, D: 27 to 29 and E: 34 to 37. A new file F needs 10 blocks. (a) Can F be placed now? (b) How many blocks does full compaction move? (c) What is the fewest blocks that must be moved to make room for F?

![A strip of 40 numbered blocks, drawn three times. The first strip shows files A at 0 to 5, B at 9 to 12, C at 16 to 23, D at 27 to 29 and E at 34 to 37, with free holes of 3, 3, 3, 4 and 2 blocks. The second strip shows full compaction: all files packed to the left and one free hole of 15 blocks at 25 to 39, with 19 blocks moved. The third strip shows D moved into the hole at 6 to 8, which joins the holes on both sides of D's old place into one free run of 10 blocks at 24 to 33, with 3 blocks moved.](figures/compaction.svg)

*Figure 2. Problem 14. Full compaction (middle) moves 19 blocks; moving the small file D (bottom) moves 3 and is enough for F.*

> [!SOLUTION] Show solution
>
> 1. The holes have 3, 3, 3, 4 and 2 free blocks, 15 in all, but the largest has 4. F needs 10 contiguous blocks, so it cannot be placed. This is external fragmentation.
> 2. Full compaction slides B, C, D and E left: $4 + 8 + 3 + 4 = 19$ blocks move. The 25 file blocks then fill 0 to 24, leaving one hole of 15 at 25 to 39.
> 3. F needs only one hole that is large enough. D sits between the holes 24 to 26 and 30 to 33, so removing it would join $3 + 3 + 4 = 10$ free blocks.
> 4. D has 3 blocks and the hole at 6 to 8 has exactly 3. Move D there: 3 reads and 3 writes, and F gets 24 to 33.
>
> The trap is to answer with full compaction. Look for a small file that sits between two holes; trying every file in every hole confirms that no move of fewer than 3 blocks works.

### Inside a FAT {#fat-inside}

A FAT is an array with one entry per cluster; in FAT32 each entry is 4 bytes, so entry $k$ sits at byte $4k$ of the table. Entries 0 and 1 are reserved for a media code and status flags, so data clusters are numbered from 2, and cluster 2 is the first cluster of the data area. Entry $k$ holds the next cluster of the same file, an end-of-chain mark (hex 0FFFFFF8 or more), or 0 for a free cluster. In FAT32 the root directory is itself a file, usually starting at cluster 2. On the 400 MiB image used below, FAT 1 starts after 32 reserved sectors of 512 bytes, at byte 16,384, so entry 100 is at byte $16384 + 400 = 16784$.

**Problem 15.** A 64 GiB SD card is formatted FAT32 with 32 KiB clusters, 4-byte entries and two copies of the FAT. Ignore the space of the reserved area and the FATs when counting clusters. (a) How large is one FAT, and both together, and what fraction of the card is that? (b) With 4 KiB clusters, how much RAM would caching one FAT take? (c) FAT16 allows at most 65,524 clusters. How large can a FAT16 volume with 32 KiB clusters be, and what cluster size would FAT16 need for this card?

> [!SOLUTION] Show solution
>
> 1. Clusters: $2^{36}/2^{15} = 2^{21} = 2097152$.
> 2. Entries 0 and 1 are reserved, so one FAT has $2097154 \times 4 = 8388616$ bytes, about 8 MiB; both copies about 16 MiB, $2^{24}/2^{36} = 0.024\%$ of the card.
> 3. With 4 KiB clusters there are 8 times as many clusters, so one FAT is about 64 MiB. Caching it needs 64 MiB of RAM, a lot for a small camera.
> 4. FAT16: $65524 \times 32\text{ KiB} = 2147090432$ bytes, just under 2 GiB, the well-known FAT16 limit.
> 5. For 64 GiB, $2^{36}/65524 \approx 1048768$ bytes per cluster, slightly more than 1 MiB. With 1 MiB clusters the card has 65,536 clusters, 12 above the limit, so FAT16 needs the next power of two, 2 MiB clusters. FAT16 implementations usually stop at 32 KiB clusters, so in practice FAT16 cannot format this card, and 2 MiB clusters would waste up to 2 MiB per small file.
>
> The trap is one entry per sector, which gives a FAT of 512 MiB, 64 times too large. A FAT has one entry per cluster.

**Problem 16.** A 400 MiB image file was formatted with `mkfs.vfat -F 32 -s 8` and its boot sector read back: 512-byte sectors, 8 sectors per cluster, 32 reserved sectors, 2 FATs of 800 sectors each and 819,189 sectors in all; the information sector reports 102,193 free clusters. (a) How many clusters does the data area hold? (b) How many entries can one FAT hold, and how many are unused? (c) Was 800 sectors the smallest possible FAT? If not, why 800? (d) Does the free count agree with (a)?

> [!SOLUTION] Show solution
>
> 1. Data sectors: $819189 - 32 - 2 \times 800 = 817557$.
> 2. $817557 = 102194 \times 8 + 5$: 102,194 clusters, and the last 5 sectors can never be used because they do not make a whole cluster.
> 3. One FAT holds $800 \times 512/4 = 102400$ entries. It needs $102194 + 2 = 102196$, so 204 entries are unused.
> 4. The smallest FAT would be $\lceil 102196 \times 4/512 \rceil = \lceil 798.4 \rceil = 799$ sectors. Then the data area would start at sector $32 + 2 \times 799 = 1630$, which is not a multiple of 8. With 800 sectors it starts at 1632, which is $204 \times 8$, a cluster boundary. The manual page of `mkfs.fat` says it aligns its structures to the cluster size, and its `-a` option turns that off.
> 5. Free clusters: $102194 - 1 = 102193$, because the root directory is a file that occupies cluster 2. The computation matches the real image to the cluster.
>
> The trap is $819189/8 = 102398$ clusters, which forgets that the reserved sectors and both FATs come before the first cluster. The real free count exposes the mistake at once.

**Problem 17.** On the image of Problem 16 (4096-byte clusters), two files were written alternately, 400 KiB at a time, like two downloads. Their chains were read back: `x.bin` occupies clusters 3 to 102, then 203 to 302, then 403 to 502, and `y.bin` fills the gaps. FAT entries 100 to 103, read straight from the image, hold 101, 102, 203 and 104. FAT entries are 4 bytes and a FAT sector is 512 bytes. A program reads byte 1,000,000 of `x.bin`. (a) Which cluster holds it? (b) How many disk reads with the FAT cached? (c) How many with the FAT not cached and one FAT sector kept in memory at a time? (d) How many if the same 300 clusters were linked, with the pointer inside each cluster?

> [!SOLUTION] Show solution
>
> 1. Entry 102 holds 203: the jump from the first piece of `x.bin` to the second. Entry 103 belongs to `y.bin`, whose next cluster is 104.
> 2. $1000000 = 244 \times 4096 + 576$: chain index 244 at offset 576.
> 3. The pieces cover indices 0 to 99, 100 to 199 and 200 to 299. Index 244 is position 44 (counting from 0) in the third piece, cluster $403 + 44 = 447$.
> 4. Cached FAT: walk the chain in RAM and read cluster 447, 1 read.
> 5. Uncached: one 512-byte sector holds 128 entries. The walk needs the entries of clusters 3 to 102 (sector 0), 203 to 255 (sector 1), 256 to 302 (sector 2) and 403 to 446 (sector 3). Each sector is read once, so $4 + 1 = 5$ reads.
> 6. Linked: each cluster carries 4092 bytes, $\lfloor 1000000/4092 \rfloor = 244$ again, but every address sits in the previous cluster, so clusters 0 to 244 of the chain are read: 245 reads.
>
> Two traps: one FAT read per cluster gives 245, as bad as linked allocation, but neighbouring entries share a sector. And $403 + 244$ is wrong, because the index counts from the start of the file.

> [!PROSES] Practice in Proses
> - [Five ways to allocate blocks](proses:topic/fsi-alloc) runs the same files under all five methods and compares moves and failures.
> - [Contiguous runs, fragmentation, compact](proses:setup/fs/6) leaves a hole too small and then compacts, as in Problem 14.
> - [FAT: the chain in a table](proses:setup/fs/5) interleaves two files and walks to a byte, as in Problem 17.
> - [Through the extents](proses:exercise/fi-x-extent-block) finds the disk block of a byte, the arithmetic of Problem 5.

<Quiz id="q2" />

<Quiz id="q3" />

## Directory, link and permission questions {#links-permissions}

These problems use [general-graph directories](/directories-links-and-file-protection#general-graph), [hard and symbolic links](/directories-links-and-file-protection#hard-and-symbolic-links), [directory link counts](/directories-links-and-file-protection#directory-link-counts), [permissions on directories](/directories-links-and-file-protection#directory-permissions), [the umask](/directories-links-and-file-protection#umask) and [POSIX ACLs](/directories-links-and-file-protection#posix-acls). One rule settles most of them: the kernel resolves a path one name at a time, each name looked up in the directory it has reached so far.

**Problem 18.** The current directory is `/srv`. The symbolic link `/srv/web` holds the text `../data/sites/web`, which names a directory. The file `/srv/conf/app.cfg` contains `srv copy` and `/data/sites/conf/app.cfg` contains `sites copy`. (a) What does `cat web/../conf/app.cfg` print? (b) In bash, what does `cd web/..` followed by `cat conf/app.cfg` print? (c) Looking up one name in one directory is one directory search, and `..` is a name too. How many searches does (a) take, and how many does `../data/sites/conf/app.cfg` take?

> [!SOLUTION] Show solution
>
> 1. Search 1 finds `web` in `/srv`: a symbolic link. A relative link text is resolved from the directory that holds the link, `/srv`.
> 2. Searches 2 to 5 follow the text: `..` in `/srv`, then `data`, `sites` and `web`. The walk now stands in the real `/data/sites/web`.
> 3. Search 6 is the path's own `..`, looked up in `/data/sites/web`: it leads to `/data/sites`, because the walk is no longer in `/srv`.
> 4. Searches 7 and 8 find `conf` and `app.cfg`. The command prints `sites copy` after 8 searches.
> 5. Bash's `cd` keeps the current directory as text in `PWD` and by default shortens `web/..` as text before asking the kernel. `web` and `..` cancel, the shell stays in `/srv`, and `cat` prints `srv copy`. `cd -P` and every other program walk like the kernel.
> 6. The direct path takes 5 searches (`..`, `data`, `sites`, `conf`, `app.cfg`) and reaches the same file as (a). The link costs 3 extra.
>
> On a real machine, `namei` printed 8 names for the first path and 5 for the second, `cat` printed `sites copy`, and after `cd web/..` the shell printed `srv copy`. The trap is to cancel `web/..` as text: only the shell's `cd` does that.

**Problem 19.** A general-graph directory as in the textbook: every arrow is a directory entry (a hard link). The root has entries for P and Q; P for f1 and R; R for f2 and S; Q for S and f3; and S has an entry back to P. A node's reference count is the number of entries that point to it. (a) Give every count. (b) The entry root to P is deleted. What does reference counting free, and what does garbage collection (mark from the root, then sweep) free? (c) Then the entry Q to S is deleted as well. Answer the same two questions. (d) Which cycle keeps the counts from reaching 0?

> [!SOLUTION] Show solution
>
> 1. P is pointed to by root and S, so 2; S by R and Q, so 2; every other node has 1.
> 2. After root to P goes, P drops to 1 because S still points to it. No count is 0, so counting frees nothing. Marking from the root reaches Q, f3, S, then P through S, then R, f1 and f2: all 8 nodes are marked and the sweep frees nothing. P lost its name in the root but kept a path from it.
> 3. After Q to S goes, S drops to 1 (only R points to it), and P, R and S are all at 1. Counting still frees nothing. Marking reaches only root, Q and f3, so the sweep frees P, R, S, f1 and f2.
> 4. The cycle P to R to S to P keeps each of its members at 1. Without any one of those three entries, the counts would fall to 0 one after another and counting alone would free all five.
>
> The trap in (b) is to call P garbage because the root no longer names it; garbage is whatever the root cannot reach. Linux avoids the problem by refusing hard links to directories.

**Problem 20.** In an empty directory these commands run in order:

1. `mkdir -p p/q p/r`
2. `echo data > p/q/f`
3. `ln p/q/f p/r/g`
4. `ln -s ../q/f p/r/s`
5. `mv p/q p/r/`
6. `rm p/r/g`

What are the link counts of `p`, `p/r` and the inode of `f` after step 4 and after step 6? Does `cat p/r/s` print `data` at those two moments?

> [!SOLUTION] Show solution
>
> 1. A directory's count is 2 plus its number of subdirectories: its name in the parent, its own `.`, and one `..` from each child. After step 1, `p` has 4 (its name, `.`, and the `..` of `q` and `r`) and `r` has 2.
> 2. Steps 2 to 4 create files. A file has no `.` or `..`, so the directory counts stay. The inode of `f` has two names, `q/f` and `r/g`: count 2.
> 3. The link `s` has its own inode, so `f` stays at 2. Its text `../q/f` is resolved from `p/r`, where the link lives: `..` is `p`, then `q/f`, which exists, so `cat` prints `data`.
> 4. Step 5 moves the entry `q` into `r`, and the `..` of `q` now points to `r`. So `p` drops to 3 and `r` rises to 3; `f` is still 2. The link `s` still looks for `p/q/f`, and `p` no longer has `q`: No such file or directory.
> 5. Step 6 removes the name `g`, so `f` drops to 1. The counts are `p` 3, `r` 3, `f` 1, and `s` stays broken.
>
> On a real machine `stat` reported 4, 2, 2 after step 4 and 3, 3, 1 after step 6, and `cat` failed with No such file or directory. Two traps: thinking that `mv` only renames and changes no count, and expecting `s` to work because `f` still exists. The link broke at step 5, when a directory moved, without any file being deleted.

**Problem 21.** A directory holds `cfg` with the text `v1`, a hard link `h` to `cfg`, a symbolic link `s` to `cfg`, and a file `new` with the text `v2`. Then one of three commands runs: `cat new > cfg`, `cp new cfg` or `mv new cfg`. Afterwards `ls -li` shows that `cfg` has the inode number that `new` had, `h` keeps the old inode of `cfg` with link count 1, and `new` is gone. Which command ran? What do `cat h` and `cat s` print now, and what would they print after each of the other two commands?

> [!SOLUTION] Show solution
>
> 1. A directory is a list of names and inode numbers. Before the command, `cfg` and `h` name one inode (count 2) holding `v1`; `s` holds only the text `cfg`; `new` names another inode holding `v2`.
> 2. The redirection and `cp` both open the existing `cfg` with `O_WRONLY | O_TRUNC`: they empty the same inode and write `v2` into it. The inode number of `cfg` would not change, and `new` would remain. Neither fits.
> 3. `mv` calls `rename`, which in one step points the entry `cfg` at the inode of `new` and removes the entry `new`. The old inode loses one name and keeps `h`, count 1. This matches, so `mv new cfg` ran.
> 4. `cat h` prints `v1`: nobody wrote to the old inode. `cat s` prints `v2`: the kernel looks up the name `cfg` again on every open and finds the new inode.
> 5. After `cat new > cfg` or `cp new cfg`, `cfg` and `h` would still be one inode holding `v2`, so both would print `v2`.
>
> A real run of all three commands gave exactly these results. Editors that write a new file and rename it over the old name leave hard links behind in the same way. The trap is to believe that a hard link always shows what the name shows: that holds only while the name still points to the same inode.

Proses replays the rename and then reads through the symbolic link.

<ProsesReplay input="verify/proses/rename-over.json" label="Step through the rename in Proses" />

**Problem 22.** A directory `a`, its subdirectory `a/b` and the file `a/b/f` belong to another user and have no special bits; the user `nobody` falls in the "other" class for all three. As `nobody`: `ls a` is denied, `cat a/b/f` prints `hello`, `ls a/b` lists `f`, `rm a/b/f` is denied and `touch a/new` succeeds. What are the "other" digits of `a` and `a/b`?

> [!SOLUTION] Show solution
>
> 1. `ls a` reads the names in `a`, which needs `r`; it was denied, so `a` lacks `r`.
> 2. `cat a/b/f` passed through `a` and `a/b`. Passing through needs `x`, so both have `x`.
> 3. `ls a/b` worked, so `a/b` has `r`.
> 4. `rm a/b/f` changes the list of `a/b`, which needs `w` and `x` on `a/b`. It has `x` and no sticky bit, so it lacks `w`.
> 5. `touch a/new` added a name to `a`, so `a` has `w`.
> 6. `a` has `w` and `x`, $2 + 1 = 3$; `a/b` has `r` and `x`, $4 + 1 = 5$.
>
> `a` is a drop box: anyone can add a name, nobody can list it. The trap is to read the failed `ls a` as a missing `x`; `cat` went through `a`, so `x` is there. And the failed `rm` says nothing about the bits of `f`, because removing a name changes the directory.

**Problem 23.** The file `plan.txt` has owner `alice` and group `eng`, and `getfacl` shows the entries `user::r--`, `user:alice:rw-`, `user:bob:---`, `group::r--`, `group:ops:rw-`, `group:qa:-w-`, `mask::rw-` and `other::r--`. Alice owns the file and is in `ops`; bob and carol are in `ops`; dave is in `eng` and `qa`; erin is in none of these groups. Who can open the file for reading, who for writing, and who for reading and writing in one open? Then alice runs `chmod g=r plan.txt`. What changes?

> [!SOLUTION] Show solution
>
> 1. Linux checks in this order: the owner uses `user::`; a named user uses that entry; a user who matches the owning group or any named group entry gets access only if one of those entries (limited by the mask) allows everything requested, and is denied otherwise, even if `other::` would allow it. Only a user who matches no group entry is checked against `other::`. The mask limits named users and all group entries, never the owner or other.
> 2. Alice is the owner, so only `user::` applies: read yes, write no. Her named entry is never consulted.
> 3. Bob's named entry matches before any group and grants nothing. Bob can do nothing, although `ops` and `other` would have given him something.
> 4. Carol matches `group:ops:rw-`, within the mask: read, write, and both in one open.
> 5. Dave matches two group entries, `eng` (`r`) and `qa` (`w`). Read alone: yes through `eng`. Write alone: yes through `qa`. Read and write in one open: no, because no single entry holds both.
> 6. Erin falls to `other::`: read only; the mask does not apply.
> 7. On a file with an ACL, the group digit of `chmod` sets the mask and leaves `group::` unchanged. The mask becomes `r--`. Carol keeps read and loses write; dave keeps read (through `eng`) and loses write. Now nobody can write the file, alice included.
>
> On a real machine, a user in two named groups that granted `r` and `w` separately could read and could append, but opening for read and write was denied. The trap is to add up rights from different group entries. Another is to let a user whose group entries grant nothing fall back to `other::`; a group match ends the search.

**Problem 24.** Under one umask, `touch notes.txt` and `mkdir box` produced `-rw-r---w-` and `drwxr---w-`. Which umask was it? If only the line for `notes.txt` were known, how many umasks would fit?

> [!SOLUTION] Show solution
>
> 1. `touch` asks for 666 and `mkdir` for 777; the umask only clears bits.
> 2. From the file: the owner asked for `rw` and got `rw`, so the umask's owner digit has neither `r` nor `w`; the file never asked for `x`, so the digit is 0 or 1. The group got `r` of `rw`: 2 or 3. Other got `w` of `rw`: 4 or 5. That leaves $2 \times 2 \times 2 = 8$ umasks.
> 3. The directory asked for `x` too. Owner `rwx`: 0. Group `r`, with `w` and `x` cleared: 3. Other `w`, with `r` and `x` cleared: 5.
> 4. The umask is 035. A real run with umask 035 reproduced both lines.
>
> The trap is subtraction: $666 - 642 = 024$ fits the file, but 024 gives the directory 753. A file never asks for `x`, so it cannot reveal the umask's `x` bits; always read the directory as well.

**Problem 25.** With umask 026, these commands run: `touch new`, `mkdir d`, `cp tool copy` where `tool` is a script with mode 755, `mkdir -m 777 pub`, and `echo hi > old`, where `old` already exists with mode 666. What are the five modes?

> [!SOLUTION] Show solution
>
> 1. The umask clears bits of the mode that the creating call asks for, and only when a file is created. In binary 026 is 000 010 110, its complement 111 101 001 is 751, and the result is the requested mode AND 751.
> 2. `touch` asks for 666: $666 \wedge 751 = 640$.
> 3. `mkdir` asks for 777: 751.
> 4. `cp` asks for the source's mode, 755: $755 \wedge 751 = 751$, so the "other" read bit is cut.
> 5. `mkdir -m 777` sets exactly the mode it is given: 777.
> 6. `old` already exists. The shell opens it and truncates it; no file is created, so the umask plays no part: 666.
>
> Only three of the five results show the umask. The trap is to apply 026 to everything. The program below makes the same system calls; tracing the real commands showed `cp` asking for 0755 and `mkdir -m` clearing the umask for its call.

```c title="umaskdemo.c"
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void)
{
    close(open("old", O_WRONLY | O_CREAT, 0666));
    chmod("old", 0666);                    /* exists beforehand */
    umask(026);
    close(open("new", O_WRONLY | O_CREAT, 0666));   /* touch new */
    mkdir("d", 0777);                               /* mkdir d */
    close(open("copy", O_WRONLY | O_CREAT, 0755));  /* cp tool copy */
    mkdir("pub", 0777);                             /* mkdir -m 777 pub */
    chmod("pub", 0777);
    close(open("old", O_WRONLY | O_TRUNC));         /* echo hi > old */
    const char *name[] = {"new", "d", "copy", "pub", "old"};
    for (int i = 0; i < 5; i++) {
        struct stat st;
        if (stat(name[i], &st) == 0)
            printf("%-6s %03o\n", name[i], (unsigned)(st.st_mode & 0777));
    }
    return 0;
}
```

```text output-of="umaskdemo.c"
new    640
d      751
copy   751
pub    777
old    666
```

> [!DEEPER] Going deeper: names and link counts in xv6
>
> In xv6 a directory is an inode whose data is an array of fixed-size entries, each a name and an inode number, and [dirlookup()](xv6:kernel/fs.c#dirlookup) searches one directory for one name. [namex()](xv6:kernel/fs.c#namex) resolves a path one name at a time, from the root for a path that starts with a slash and from the current directory otherwise; this is the walk of Problem 18 without symbolic links, which xv6 does not have. A hard link is a second entry for the same inode: [sys_link()](xv6:kernel/sysfile.c#sys_link) adds the entry, raises the inode's link count and refuses directories. When the last name and the last open reference are gone, [iput()](xv6:kernel/fs.c#iput) frees the file's blocks and then the inode.

> [!PROSES] Practice in Proses
> - [Path lookup, inode by inode](proses:topic/fsi-lookup) resolves a path through a symbolic link and a refused directory.
> - [A file: its name, its inode and its blocks](proses:topic/fs-file-ops) shows what `link`, `rename` and `unlink` change.
> - [Permissions: another user is refused](proses:setup/fs/14) tries a second user against the mode bits, as in Problem 22.

<Quiz id="q4" />

<Quiz id="q5" />

The free-space, crash-recovery, sharing and camera-design problems continue in [File systems practice: free space, recovery, sharing and a camera design](/file-recovery-sharing-practice).
