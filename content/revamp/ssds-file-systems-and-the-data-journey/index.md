---
title: "SSDs, File Systems and the Journey of Your Data"
slug: "ssds-file-systems-and-the-data-journey"
date: "2026-12-24"
updated: "2026-12-24"
description: "How flash memory traps electrons to keep your photos without power, why an SSD can never simply overwrite its data, how a file system turns numbered blocks into named files and folders, and how far a photo travels between the drive and the screen."
tags: [how-computers-work, ssd, flash-memory, file-system, inode, journaling, storage, beginners]
series: "how-computers-work"
series_order: 13
teaches: [hcw-ssd, hcw-flash-memory, hcw-floating-gate, hcw-flash-wear-and-wear-leveling, hcw-flash-pages-and-blocks, hcw-write-amplification, hcw-garbage-collection, hcw-trim, hcw-file-system, hcw-file-metadata, hcw-directory, hcw-inode, hcw-hard-link, hcw-fragmentation, hcw-journaling, hcw-backup-versus-sync, hcw-data-path, hcw-processor-time-scale, hcw-ram-versus-storage, hcw-storage-arithmetic]
mentions: [hard-drive, controller, error-correction, secure-erase, fat32, ntfs, ext4, apfs, jpeg, prefetching, buffering, utf-8]
prerequisites: [the-memory-hierarchy-and-caches]
merged_from: []
---

Take a photo, let the phone's battery run flat, charge it the next day, and the photo is still there. The [previous chapter](/the-memory-hierarchy-and-caches) ended with the hard drive, which keeps data as tiny magnets on a spinning platter. Phones, and most laptops sold today, have no spinning platter at all. They keep everything in flash memory, built from a special transistor that can hold on to a few electrons for years.

This chapter opens up that transistor, explains the strange rules flash memory must follow and how a drive works around them, and then turns to the file system, the bookkeeping that lets you find a photo by its name. It ends by following one photo from the drive to the screen and back, and with some arithmetic about how much a phone can hold.

## Flash: storage with no moving parts {#ssd}

A hard drive has real weaknesses. Its platters spin thousands of times a minute while the head hovers a few nanometres above them, so a hard knock can destroy data. Every read waits milliseconds for the arm to move and the platter to turn. The motor uses power, makes noise and eventually wears out.

> [!DEFINITION] Solid-state drive (SSD)
> A storage device that keeps data in flash memory: chips of special transistors that store bits by trapping electrons. It has no moving parts. "Solid state" is an old name for electronics built entirely from solid chips, with no tubes or motors.

Flash memory is inside every phone, in memory cards and USB sticks, and in nearly every new laptop. A phone has good reasons to use it. Flash survives being dropped, because nothing inside it moves. It is silent, and it needs very little power, which matters when everything runs from a battery. It is also fast: an SSD answers in tens of microseconds, where a hard drive needs milliseconds.

## The floating gate: a trap for electrons {#floating-gate}

The transistor of the [first chapter](/electricity-and-the-transistor#transistor) forgets. A voltage on its control terminal lets current pass, and the moment that voltage is removed the transistor goes back to blocking it. Circuits built from ordinary transistors, such as the [registers and RAM](/registers-addresses-and-ram) of an earlier chapter, hold their bits only while the power is on. To keep a bit with the power off, a flash transistor has one extra part.

> [!DEFINITION] Floating gate
> A small piece of conducting material inside a flash transistor, wrapped on every side in an insulator. It sits between the channel, where current flows from the source to the drain, and the control terminal, which receives the controlling voltage. Electrons placed on the floating gate have no conducting path by which to leave.

![Two flash cells drawn side by side as stacks of layers. From the top: the control terminal, a thin insulator, the floating gate, another thin insulator, and the silicon underneath with the source at the left end and the drain at the right end. In the left cell, labelled erased, the floating gate is empty and the cell reads as 1. In the right cell, labelled programmed, six electrons sit on the floating gate and the cell reads as 0.](figures/floating-gate.svg)

*Figure 1. A flash cell stores one bit. An empty floating gate reads as 1; a floating gate holding trapped electrons reads as 0.*

Each flash cell stores one bit by whether its floating gate holds trapped electrons, as Figure 1 shows. An empty floating gate stands for 1 and a gate holding trapped electrons stands for 0. The drive's controller, a small processor inside the drive that runs it, changes and reads the cells in three ways. Writing a 0 is also called programming the cell.

| Step | What the controller does | Reads |
|---|---|---|
| Write 0 | a high voltage on the control terminal forces electrons through the lower insulator onto the floating gate | 0 |
| Erase | a high voltage in the opposite direction pulls the electrons back out | 1 |
| Read | a moderate voltage on the control terminal; the controller senses how much current flows | as before |

Reading works because electrons carry negative charge. Trapped electrons partly cancel the pull of the control terminal on the channel. In an empty cell the moderate voltage is enough to switch the channel on, and current flows from source to drain. In a cell holding electrons the same voltage cannot overcome them, and almost no current flows. The controller senses the difference and reports a 1 or a 0.

The insulator alone keeps the electrons in place, and it needs no power to do so. They stay on the floating gate for years, so flash is [non-volatile](/the-memory-hierarchy-and-caches#hdd). The photo survived the flat battery because each of its bits is a floating gate that holds electrons or does not.

<Quiz id="q1" />

## Why flash wears out {#wear}

Forcing electrons through an insulator is rough treatment. Each write and erase damages the insulator a little, and after enough of them it begins to leak, so the cell can no longer keep its electrons reliably. Depending on the kind of flash, a cell survives about 1,000 to 100,000 cycles of writing and erasing.

Suppose the cells of a drive survive 3,000 cycles, and suppose a phone saved one small settings file 100 times a day, always into the same cells. Those cells would be worn out after $3{,}000 \div 100 = 30$ days, while the rest of the drive was barely used. Drives prevent this.

> [!DEFINITION] Wear leveling
> The controller spreads writing evenly over all the cells of the drive, so that no part of the flash wears out long before the rest. Each new version of a piece of data goes to a different, little-used place.

With the writing spread evenly, a 256 GB drive whose cells survive 3,000 cycles can take $256 \times 3{,}000 = 768{,}000$ GB, or 768 TB, of writing before it wears out. A heavy user who writes 20 GB a day would need $768{,}000 \div 20 = 38{,}400$ days, about 105 years, to get there. Real drives promise much less than this ideal count, because they write extra data of their own (the next two sections show why), but the conclusion stands: a typical SSD lasts many years.

Two further defences help. A drive contains more flash than its label says, and spare cells take over from cells that fail. It also stores a few extra check bits with every piece of data, an error-correcting code, which lets the controller detect and repair a small number of bits that have flipped.

> [!DEFINITION] Error-correcting code
> Extra bits computed from the data and stored beside it. When the data is read back, the controller recomputes them; a mismatch shows that some bits changed, and the pattern of the mismatch shows which ones, so they can be put right.

> [!DEEPER] Going deeper
> Cheaper flash stores more than one bit in each cell by trapping different amounts of electrons on the floating gate: two bits need four distinguishable amounts and three bits need eight. The amounts then lie closer together, so a little leakage is enough to blur one into the next. That is why flash with more bits per cell wears out sooner, near the low end of the range above, while flash with one bit per cell reaches the high end.

## Pages, blocks and the erase rule {#pages-blocks}

Flash cells are not reached one at a time. They are grouped, and the groups come in two sizes.

> [!DEFINITION] Page and block (in flash)
> A page is the smallest piece of flash that can be read or written, typically 4 to 16 KB. A block is the smallest piece that can be erased, a group of typically 128 to 256 pages: from $128 \times 4 = 512$ KB up to $256 \times 16 = 4{,}096$ KB, about 4 MB.

The two sizes lead to the most awkward rule of flash memory. Writing can only add electrons, which turns 1s into 0s. The only way to get a 1 back is to erase, and erasing works only on a whole block at once, which leaves every cell in it reading 1. A page that already holds data therefore cannot be overwritten. Using flash is like keeping a notebook in pen with an eraser that can only wipe a whole chapter.

Changing one page in place would take three steps. The controller would read the whole block into a buffer, a temporary memory inside the drive; erase the block; and write the whole block back with the one page changed. With 4 KB pages and 128 pages to a block, changing 4 KB of data means writing $128 \times 4 = 512$ KB.

> [!DEFINITION] Write amplification
> The effect in which a small write requested by the computer causes a larger amount of writing inside the flash. It is measured as the ratio of the two; in the example above it is $512 \div 4 = 128$.

Write amplification makes writing slow and wears the cells out far faster than the computer's own writing would. Drives therefore avoid updating pages in place. The controller writes the new version of the page into a page that is already erased, somewhere else, and marks the old copy as stale, meaning it holds an out-of-date version that nobody will read again. The controller keeps a table recording where the current copy of each piece of data lives, and updates it after every such write. Figure 2 shows this in a toy drive whose blocks have only 8 pages.

![Two blocks of eight pages each, drawn as rows of boxes. Before: block 1 holds pages A to H and block 2 is empty, all eight of its pages erased. The computer asks to change page C. After: page C in block 1 is greyed and marked stale, and the new version, C2, sits in the first page of block 2. A note says that nothing was erased and only one page was written.](figures/write-elsewhere.svg)

*Figure 2. Writing elsewhere. The new version of page C goes to an erased page in another block, and the old copy is marked stale.*

<Quiz id="q2" />

## Garbage collection {#garbage-collection}

Writing elsewhere uses up erased pages, and stale pages pile up behind it. Sooner or later the drive has to turn stale pages back into erased ones, and because erasing works only on whole blocks, it does this a block at a time.

> [!DEFINITION] Garbage collection
> Background work in which the controller chooses a block that is mostly stale, copies its few valid pages into an erased block, and then erases the old block so that all its pages can be written again.

Take two blocks of 8 pages in the toy drive. Block A holds 2 valid pages and 6 stale ones; block B holds 6 valid pages and 2 stale ones. Collecting block A means copying 2 pages and erasing A, which turns all 8 of its pages back into erased pages. The 2 copies themselves use up 2 erased pages elsewhere, so the drive gains $8 - 2 = 6$ free pages. Collecting block B means copying 6 pages for a gain of only $8 - 6 = 2$. A controller therefore picks the blocks with the fewest valid pages.

![Three steps of garbage collection. Step 1: block A has two valid pages, P and Q, and six stale greyed pages; block C is erased. Step 2: P and Q are copied into the first two pages of block C. Step 3: block A has been erased, and all eight of its pages are free again.](figures/garbage-collection.svg)

*Figure 3. Garbage collection. The two valid pages move to block C, then all of block A is erased in one step.*

The copies are extra writing that the computer never asked for, so garbage collection adds to the write amplification. Drives do as much of it as they can while they are otherwise idle. A nearly full drive has few erased pages to spare and its blocks hold more valid pages, so it has to copy more for each block it reclaims, which is why an SSD can slow down when it is almost full.

<Quiz id="q3" />

## Deleting a file and TRIM {#trim}

When you delete a photo, the operating system, the master program that runs the computer and the subject of later chapters, does not wipe the photo's pages. It only notes in its own records that the space is free for new files. The SSD is not told. As far as the drive knows, those pages still hold valid data, so garbage collection keeps carefully copying them from block to block.

> [!DEFINITION] TRIM
> A command with which the operating system tells the SSD which parts of the drive no longer hold any useful data. The controller marks those pages stale, so garbage collection can skip them.

Suppose a block of 8 pages holds 2 pages of live data, 3 pages that belong to a deleted photo and 3 stale pages. Without TRIM, garbage collection copies $2 + 3 = 5$ pages before it erases the block. With TRIM, the drive knows the photo is gone and copies only 2. Less copying makes garbage collection faster and wears the cells less. Modern operating systems send TRIM commands automatically.

Deleting a file therefore does not destroy it. Until garbage collection erases the block, the photo's bytes are still sitting in the flash, which is why specialists can sometimes recover deleted files from a drive. Removing data for good needs a special secure-erase command that the drive carries out on itself.

<Quiz id="q4" />

## From numbered blocks to named files {#file-systems}

A drive presents itself to the computer as a long row of numbered blocks, rather like the [numbered boxes of RAM](/registers-addresses-and-ram#addresses) but far more of them. It knows nothing about photos or folders. Used raw, storage would leave the bookkeeping to you: you would have to remember that a photo occupies block 7,491,203, block 7,491,204, block 7,492,880, block 8,001,442 and about a thousand more, and you would have to keep track of which blocks are still free.

> [!NOTE]
> The word block now has a second meaning. Inside the flash, a block is the erase unit of hundreds of pages. The numbered blocks the computer works with are much smaller, usually 4,096 bytes each, and the controller's table decides which flash page holds each one. From here on, "block" means one of these numbered blocks.

> [!DEFINITION] File system
> The records and rules that an operating system uses to organise a drive's numbered blocks into named files kept in folders. It records which blocks belong to which file, what each file is called and which blocks are still free.

> [!DEFINITION] File and metadata
> A file is a named sequence of bytes: a photo, a song, a document. Its metadata is data about the file: its size, when it was created and last changed, who may read or change it (its permissions), and which blocks hold its bytes.

## Directories and inodes {#inodes}

A folder is surprisingly plain. Its contents are a table, and each row of the table pairs a name with a number.

> [!DEFINITION] Directory
> The file system's name for a folder: a special file whose bytes form a table of entries, each pairing a name with an inode number. The name can belong to a file or to another directory.

> [!DEFINITION] Inode
> Short for "index node": a record on the drive that holds one file's metadata and the list of blocks containing its bytes. Each file has exactly one inode, known by its number. The file's name is not stored in the inode. It is stored in the directory entry that points to the inode.

![On the left, the table of the directory Holiday, with two rows: beach.jpg points to inode 42 and map.png points to inode 87. Below it, the table of the directory Favourites, with one row: best.jpg also points to inode 42. In the middle, the box of inode 42 lists its size, 4.2 MB, its last change, 15 January, its 2 names, and its blocks: 1,001 to 1,800 and 5,001 to 5,226. On the right, two strips of data blocks, one for each of the two runs.](figures/inode.svg)

*Figure 4. Two directory entries point to inode 42, which holds the photo's metadata and the two runs of blocks that hold its bytes.*

In Figure 4, the inode of beach.jpg says that the photo is 4.2 MB and lists its blocks as two runs. At 4,096 bytes per block a 4.2 MB file needs 1,026 blocks, and the two runs supply $800 + 226 = 1{,}026$. Opening the file by its path, Holiday/beach.jpg, takes these steps:

1. Start at the root directory, the folder at the top of the drive. Its inode number is fixed in advance, so the file system always knows where to begin; in this example it is inode 2.
2. Read the root directory's table and find the entry for Holiday. It points to inode 12.
3. Read inode 12, which lists the blocks holding the Holiday directory's own table, and read that table.
4. Find the entry for beach.jpg. It points to inode 42.
5. Read inode 42 for the size, the permissions and the list of blocks.
6. Read blocks 1,001 to 1,800 and then 5,001 to 5,226.

Every step is a read from the drive, which is one reason the operating system keeps recently used directories and inodes in RAM.

### Hard links {#hard-links}

Because names live in directories and everything else lives in the inode, two directory entries can point to the same inode. In Figure 4 the entry best.jpg in Favourites points to inode 42, just as beach.jpg in Holiday does.

> [!DEFINITION] Hard link
> A directory entry pointing to an inode. Every file name is a hard link, and a file with two hard links has two names, possibly in different folders, for one and the same file.

No bytes are copied. The photo exists once, and an edit made through either name shows up under the other. The inode keeps a count of its names, 2 for this photo. Deleting Holiday/beach.jpg removes one entry and lowers the count to 1, and the photo is still there under Favourites. Only when the count reaches 0 does the file system mark the inode and its blocks as free.

<Quiz id="q5" />

## Fragmentation {#fragmentation}

As files are created, grow and are deleted, the free space on a drive breaks up into scattered gaps, and a new file may have to be stored in several of them.

> [!DEFINITION] Fragmentation
> The state in which a file's blocks lie in several separate runs on the drive instead of one unbroken run. Each run is called a fragment.

The photo in Figure 4 is in 2 fragments. On a hard drive every fragment costs a fresh seek and a fresh wait for the platter. With the drive of the [previous chapter](/the-memory-hierarchy-and-caches#hdd-timing), a seek of 4 ms plus an average rotation wait of 4.17 ms comes to about 8.17 ms per fragment. A file in one piece waits about 8 ms before its data starts to flow; the same file in 100 fragments waits about 817 ms, most of a second, before counting the time to read the data itself. For years, operating systems came with defragmentation tools that rearranged the blocks so each file lay in one run.

On an SSD fragmentation matters far less. There is no head to move, so reading block 1,000 takes the same time as reading block 5,000,000. Rearranging files to make them contiguous would only add writes, and so add wear.

## Journaling and backups {#journaling}

Saving a new photo changes several records on the drive. The file system has to mark some free blocks as used and write the photo into them, write a new inode, and add an entry to the directory. If the battery dies between two of these steps, the records disagree. A directory entry may point to an inode that was only half written, or blocks may be marked as used although no file owns them. Such orphaned blocks would be lost space for good.

> [!DEFINITION] Journaling
> Before changing its records, the file system writes a description of the changes it is about to make into a reserved area of the drive called the journal. Then it makes the changes, and finally marks the journal entry as done.

After a crash, the file system reads the journal when the computer starts up. A complete entry that is not marked done is replayed: the changes it describes are made again, which is harmless if some of them had already happened. An entry that was cut off part-way through is thrown away. The file system changes nothing until an entry is complete, so throwing it away undoes the whole operation. Either way, each operation has happened completely or not at all, and the records agree with one another. The idea resembles a removal crew that writes its list of moves on a clipboard before lifting anything, so that after an interruption anyone can see what was planned.

Journaling protects the file system's own bookkeeping. It does nothing for a phone that is lost, a drive that dies, or a photo you delete yourself. For those, the only remedy is another copy. A useful rule says that one copy is zero copies: data that exists in one place can be lost in one accident. Keep at least two copies, in two different places.

Syncing a phone's photos to an online service is not a backup. Sync keeps the two copies identical, so when you delete a photo on the phone, the service deletes it too. A backup is an independent copy that keeps older versions, so that you can go back to the photos as they were last week.

<Quiz id="q6" />

## Common file systems {#common-file-systems}

Different operating systems use different file systems, and a drive formatted with one may not be readable everywhere.

| File system | Where you meet it | Main features |
|---|---|---|
| FAT32 | USB sticks, memory cards | simple and readable by almost any device; no journal; largest file 4 GB |
| NTFS | Windows | journaling, permissions, very large files |
| ext4 | Linux | journaling, fast, very large drives |
| APFS | macOS and iOS | designed for SSDs, built-in encryption, snapshots |

A snapshot is a frozen record of every file's state at one moment, which the file system can keep cheaply and return to later. FAT32's limit comes from storing each file's size in 32 bits. The largest size that fits is $2^{32} - 1 = 4{,}294{,}967{,}295$ bytes, one byte short of 4 GiB, which is why the limit is quoted as 4 GB. A phone that records full-HD video at 16 megabits per second produces 120 MB a minute, so a recording longer than about 36 minutes cannot be stored as one file on a FAT32 memory card. NTFS has the opposite problem: it handles huge files, but many devices that do not run Windows can only read it, or cannot use it at all.

## Opening and saving a photo {#open-and-save}

Every layer of the [memory hierarchy](/the-memory-hierarchy-and-caches#hierarchy) takes part when you open one photo. The left column of Figure 5 follows it.

1. From storage to RAM. The file system finds the photo, a 4 MB JPEG file, through its directory entry and inode, and its blocks are copied from flash into RAM. This takes a few hundred microseconds.
2. From RAM to the cache. The processor decompresses the JPEG into the colour numbers of every pixel, about 36.6 MB for the [12-megapixel photo](/bytes-hex-text-and-images#image-size) of an earlier chapter. As it works, the bytes it is using are copied into the cache automatically.
3. From the cache to registers. The ALU takes its inputs from registers, so each value it computes with is loaded into a register first, and each result leaves the same way.
4. To the screen. The finished pixels go to the display controller, the circuit that drives the screen.

![Two columns of boxes joined by downward arrows. The left column, opening a photo, runs from flash storage holding the 4 MB file, to RAM, to the cache, to the registers and ALU, to the screen, with the step numbers 1 to 4 beside the arrows. The right column, saving a photo, runs from the camera sensor, to RAM, to the ALU where the photo is compressed, back to RAM, and on to flash storage, which is marked safe.](figures/data-path.svg)

*Figure 5. Opening a photo moves data up the hierarchy toward the processor; saving one moves it back down to flash, where it is safe.*

Taking a photo runs the other way, down the right column of Figure 5. The camera's sensor measures the light falling on each pixel, and those numbers go into RAM. The processor compresses them into a JPEG, working through the cache and its registers, and the result goes back into RAM. The file system then picks free blocks, writes the file from RAM to flash, and updates the inode and the directory, with a journal entry first. Until that write is finished the new photo lives only in volatile RAM, and a sudden power cut would lose it. Once it is in flash, it is safe.

## How long each step feels to the processor {#processor-time}

The previous chapter stretched one nanosecond into one second. A sharper yardstick is the processor's own heartbeat. A [clock running at 3.2 GHz](/the-clock-and-the-alu#frequency) ticks about every 0.3 ns, and the table stretches that single tick to one second.

| Where | Real time | Stretched time |
|---|---|---|
| A register | about 0.3 ns | 1 second |
| L1 cache | about 1 ns | about 3 seconds |
| L2 cache | about 4 ns | about 13 seconds |
| L3 cache | about 10 ns | about 33 seconds |
| RAM | about 80 ns | about 4 minutes |
| SSD | about 50 µs | about 2 days |
| Hard drive | about 10 ms | about a year |

Each row is the real time divided by 0.3 ns. An SSD feels instant to a person, yet on this scale every read from it keeps the processor waiting for two days, and a hard drive keeps it waiting for a year.

That gap shapes the design of the whole machine. Caches keep recently used data close to the processor. Prefetching fetches data before it is asked for, guessing from what was used just before. Buffering collects data in RAM so that it can move to or from storage in large batches. Pipelining and virtual memory, which later chapters explain, exist for the same reason.

<Quiz id="q7" />

## How much memory? {#how-much}

The box of a phone might say "8 GB RAM, 128 GB storage". Those two numbers describe very different things. RAM is the desk where the phone works on what is open right now; it is fast and it forgets everything when the power goes. Storage is the warehouse where everything is kept, the photos, the apps and the messages, and it remembers without power. Typical figures for phones and laptops of the mid-2020s look like this:

| | Phone | Laptop |
|---|---|---|
| RAM | 6-8 GB, high-end models 12-16 GB | 8-16 GB, high-end models 32-64 GB |
| Storage | 128-256 GB, some 512 GB or 1 TB | an SSD of 256 GB to 1 TB |

Both also have a few megabytes of cache and a few hundred bytes of registers, which no advert mentions. The sizes of everyday things put these numbers in proportion. A kilobit is 1,000 bits and a megabit is 1,000,000 bits; like bytes, sound and video are usually counted in these decimal units.

| Item | Size | Why |
|---|---|---|
| A letter of English text | 1 byte | one byte per letter in [UTF-8](/bytes-hex-text-and-images#unicode) |
| An emoji | 4 bytes | four bytes in UTF-8 |
| A text message | about 140 bytes | at most 160 characters of 7 bits each |
| A page of text | about 2 KB | 40 lines of 50 characters |
| A minute of sound | about 1 MB | 128 kilobits per second |
| A four-minute song | about 4 MB | four such minutes |
| A phone photo | 3-5 MB | a compressed JPEG |
| A minute of full-HD video | about 120 MB | 16 megabits per second |

A film takes a few gigabytes, and a large game tens of gigabytes. Open apps take a share of RAM: a calculator needs a few megabytes, while a game or a social-media feed can need hundreds. When RAM fills up, the operating system removes apps you have not used for a while. Switching back to one of them means loading it again from slower storage, which is why an app sometimes restarts from its opening screen.

### Napkin maths {#napkin}

A phone with 128 GB of storage and photos of 4 MB each could hold $128{,}000 \div 4 = 32{,}000$ photos, counting 128 GB as 128,000 MB. In practice it holds fewer, because the operating system and the apps occupy part of the storage. The phone may also report its size in binary units: 128,000,000,000 bytes are only about 119.2 GiB.

The same phone's 8 GB of RAM, filled with 4 MB songs, would hold $8{,}000 \div 4 = 2{,}000$ of them. A music app never does that: it keeps one song, or only a part of one, in RAM and reads the rest from storage as it plays.

Text messages are tiny by comparison. At 140 bytes each, 128 GB holds

$$128{,}000{,}000{,}000 \div 140 \approx 914 \text{ million}$$

messages. To fill the phone with texts in one year you would have to send about 2.5 million of them every day.

<Quiz id="q8" />

## Going further {#going-further}

The next chapter, [Inside the CPU: Meet SimplePC](/inside-the-cpu-simplepc), turns to the processor that all this data travels to and builds a small one that can be traced by hand. The operating systems series treats storage in full: [file-system structure, allocation and the Unix inode](/file-system-implementation-and-allocation), modern designs such as ext4, btrfs and ZFS in [VFS, NFS and modern file systems](/vfs-nfs-and-modern-file-systems), and the drives themselves in [mass storage structure](/storage).
