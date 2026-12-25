---
title: "Databases: Tables, Queries, Indexes and Transactions"
slug: "databases-tables-queries-and-indexes"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why apps keep their data in databases instead of plain files, how tables, rows and columns organise that data, how a query asks for exactly the rows you want, how an index finds one row among millions in a few steps, and how a transaction stops a bank transfer from happening only halfway."
tags: [how-computers-work, databases, sql, indexes, binary-search, b-trees, transactions, beginners]
series: "how-computers-work"
series_order: 31
teaches: [hcw-database-and-dbms, hcw-tables-rows-columns, hcw-queries-and-sql, hcw-declarative-queries, hcw-full-table-scan, hcw-database-index, hcw-algorithm, hcw-binary-search, hcw-b-tree, hcw-logarithmic-growth, hcw-transactions, hcw-commit-and-rollback, hcw-acid]
mentions: [spreadsheet, file-system, sorting, query-planner, journaling, sqlite]
prerequisites: [files-system-calls-and-devices, encryption-https-and-passwords]
merged_from: []
---

Open a music app, type three letters into its search box, and a list of matching songs appears before you have typed the fourth. The catalogue behind that box can hold 100 million songs, and for every match the app also knows the artist, the album, the year of release and the cover picture. Finding a few matching entries among 100 million in well under a second is everyday work for a kind of program called a database. This chapter explains what a database is, how it arranges data into tables, how you ask it questions, how an index lets it skip almost all of its data, and how it makes sure that a bank transfer is never left half done.

## Too much data, too many questions {#too-much-data}

Earlier chapters of this series introduced [files](/files-system-calls-and-devices): named sequences of bytes that the operating system keeps on a drive, as described in the chapter on [SSDs and file systems](/ssds-file-systems-and-the-data-journey). A file can hold anything at all, whether a photo, a document or a program. For a handful of items, a file is all you need.

Suppose you keep your contacts in one text file, with one person per line and the name, phone number and email address separated by commas. With 500 contacts this still works. Then the questions start:

- Which names start with the letter A?
- Who has a phone number but no email address?
- Can I see everyone sorted by last name?
- Maria has a new phone number. Can I change hers and leave everyone else alone?

Every one of these questions means reading the whole file from the first line to the last, cutting each line apart at the commas and checking the pieces. The last question also means writing the whole file out again. Somebody has to write a small program for each kind of question. With 500 lines the computer does all this in a blink, so nobody notices.

Now picture a music service with 100 million songs, a social network with billions of posts, or a bank holding the accounts of millions of customers. Reading everything for every question becomes far too slow when thousands of people ask at once. The plain file is also fragile: a program that crashes while rewriting it can leave a file that is half old and half new. What these services need is a specialist program whose whole job is to keep data organised, to answer questions about it quickly, and to keep it safe when something goes wrong.

> [!DEFINITION] Database and DBMS
> A **database** is a collection of data stored in an organised, structured form. The program that looks after it (storing the data, arranging it, searching it, changing it and protecting it) is a **database management system**, or **DBMS**. In everyday speech, "the database" usually means both together: the program and the data it manages.

A DBMS is an ordinary program that runs on top of the operating system, like any app. It does not replace the file system. It keeps its data in files on the drive and reads and writes them through the operating system, exactly as a text editor would. What makes it special is the way it arranges the bytes inside those files, so that it can answer a question without reading everything.

> [!NOTE]
> Many apps on your phone, such as the contacts list and the message history, keep their data in a small database that lives in one or a few ordinary files. The files look like any others to the operating system. Only the database program knows how the bytes inside are arranged.

<Quiz id="q1" />

## Tables, rows and columns {#tables}

The easiest way to picture the data in a database is as a spreadsheet: a grid with a heading at the top of each column and one entry per line. Most databases you will meet store their data in exactly such grids, called tables.

> [!DEFINITION] Column, row and table
> A **column** (also called a **field**) is one kind of information, such as a phone number. It has a name and a type, which says what sort of value it holds: text, a number or a date. A **row** (also called a **record**) is one entry, such as one person, and it has a value for every column. A **table** is a set of rows that all share the same columns.

A contacts table might have three columns, called Name, Phone and Email, and four rows:

| Name | Phone | Email |
|---|---|---|
| Alice | 555-0101 | alice@mail.com |
| Bob | 555-0102 | bob@mail.com |
| Carlos | 555-0103 | carlos@mail.com |
| Diana | 555-0104 | diana@mail.com |

Figure 1 picks out one column, one row and the single value where they cross.

![The Contacts table with the Phone column outlined from top to bottom, Bob's row outlined from left to right, and the cell where they cross, 555-0102, marked as one value.](figures/contacts-table.svg)
*Figure 1. A column runs down the table and a row runs across it. Where Bob's row meets the Phone column sits exactly one value.*

A database table is much stricter than a spreadsheet. In a spreadsheet you can type a phone number in one cell, a shopping list in the cell beside it and a picture below them. A table allows none of that. Every row has exactly the same columns, and each column holds one kind of value. When a table is created, the database is told which columns it has and what type each one holds, and most databases refuse a row that does not fit.

That strictness is what makes a database fast. Because every row has the same shape, the database knows where to find the phone number inside any row. Because every value in the Name column is text, it can compare them, sort them and build the search structures described later in this chapter. A free-form spreadsheet gives a program none of these guarantees.

<Quiz id="q2" />

## Queries: asking for what you want {#queries}

A table on its own just sits there. You get information out of it by asking a question.

> [!DEFINITION] Query
> A **query** is a request to a database for particular data. It says which table to look in, which columns you want back and which conditions a row must meet. The database answers with the rows that match.

Say the question in plain English first: "From the Contacts table, give me the name and phone number of everyone whose name starts with A." Most databases that store tables understand a language called **SQL**, short for Structured Query Language. Many people pronounce it "sequel", because the first version, written at IBM in the 1970s, was called SEQUEL. Half a century later it is still the standard way to talk to such databases. Figure 2 shows the same question in SQL, split into its three parts.

![The SQL query SELECT Name, Phone FROM Contacts WHERE Name LIKE 'A%', split into three labelled parts: the SELECT part says which columns to return, the FROM part says which table, the WHERE part says which rows. Below it, the answer: a one-row table containing Alice and 555-0101.](figures/query-parts.svg)
*Figure 2. A query has three parts: the columns to return, the table to look in and the rule a row must pass. The answer is a small table of its own.*

The SELECT part lists the columns you want back. The FROM part names the table. The WHERE part gives the condition. In the condition, LIKE means "matches this pattern", and the pattern 'A%' means "an A first, then anything at all". The percent sign stands for any run of letters, including none. On the four-row table, the answer is one row: Alice, 555-0101. Bob, Carlos and Diana are left out because their names do not start with A, and the Email column is left out because the query did not ask for it. The result of a query is itself a small table, holding the matching rows and the requested columns and nothing else.

A pattern describes every name that fits it. If you later add a contact called Amit, with phone number 555-0105, the very same query returns two rows, Alice and Amit, without any change to its wording.

Notice what the query leaves out. It does not say "open the file, read the lines one by one, split each at the commas, look at the first letter". It only describes the answer. A language that describes the result you want, and leaves the method to the computer, is called **declarative**. The DBMS has a part called the query planner that reads your query and picks the fastest way it knows to find the rows. One of its choices is whether to read the whole table or to use an index, which is the subject of the next section. If you later add an index, the same query simply runs faster.

Queries do more than look things up. Four other kinds of request come up all the time:

| Kind of request | Example | What happens |
|---|---|---|
| Insert | add a new contact, Eve | the table now has 5 rows |
| Update | change Bob's phone number | Bob's row now holds 555-0199 |
| Delete | remove Carlos | 4 rows are left |
| Aggregate | count the contacts | the answer is the single number 4 |

The examples are applied one after another to the four-row table, so the delete leaves 4 rows and the count reports them. Aggregates also include sums and averages: a shop's database might be asked for the average price of everything in its Products table.

<Quiz id="q3" />

<Quiz id="q4" />

## Indexes: finding rows without reading them all {#indexes}

On a table of 500 rows, the database can answer any question by looking at every row in turn. A computer checks 500 rows faster than you can blink. On a table of 100 million rows, checking every row for every question takes far too long, especially when thousands of users are waiting.

> [!DEFINITION] Full table scan
> A **full table scan** answers a query by examining every row of the table, one after another, and keeping the rows that match. It always works, and it is slow on big tables.

A thick cookbook makes the problem familiar. To find every recipe that uses lemons, you could read the book from the first page to the last. Or you could turn to the index at the back, where ingredients are listed in alphabetical order, each with the pages that use it. You find "lemon" in a moment because the list is sorted, and you open only the pages it points to. A database index works the same way.

> [!DEFINITION] Index
> An **index** is an extra structure that a database keeps beside a table to speed up searches on one column or a few columns. It holds the values of those columns in sorted order, and next to each value a pointer: a note of where in the table that value's row is stored.

Take a table of eight contacts, stored in the order they were added: Diana, Bob, Alice, Eve, Carlos, Frank, Grace and Amit, in rows 1 to 8. The query asks for every name that starts with A.

- **Full table scan.** The database examines all 8 rows. It finds two matches, Alice in row 3 and Amit in row 8, but it has no way of knowing that until it has looked at every row.
- **With an index on Name.** The index lists the names in order: Alice, Amit, Bob, Carlos, Diana, Eve, Frank, Grace, each with its row number. The database jumps to the place where names starting with A begin, reads 2 entries, and follows their pointers to rows 3 and 8. It examines only 2 rows, and the other 6 are never touched.

Figure 3 draws both searches.

![On the left, the index on Name in sorted order, Alice, Amit, Bob, Carlos, Diana, Eve, Frank, Grace, each with the number of its row. On the right, the table in storage order, rows 1 to 8: Diana, Bob, Alice, Eve, Carlos, Frank, Grace, Amit. A line joins every index entry to its row; the two lines from Alice and Amit, to rows 3 and 8, are drawn bold. Below, the scan examines 8 of 8 rows and the index lookup examines 2.](figures/scan-vs-index.svg)
*Figure 3. The table is in no useful order, so a scan has to look at every row. The index is sorted, so the A names sit together at its start, and their pointers lead straight to the two rows that match.*

With eight rows the saving is small. With millions of rows it is enormous, and an index lookup can be thousands of times faster than a scan. The next section shows why: finding a name among a million sorted entries takes only about 20 steps.

Indexes are not free, though. An index is extra data that has to be stored, and it has to stay correct. Every time a row is inserted, changed or deleted, the database must change the table and also every index on that table. If a table has three indexes, adding one new row means 4 writes: one to the table and one to each index. So each extra index makes reading faster and writing slower. Database designers therefore put indexes on the columns that people search often, such as a name or an email address, and leave the rest alone. Trading speed in one place against speed in another is one of the oldest bargains in computing, and you will meet it again and again.

<Quiz id="q5" />

## How an index finds one row in a billion {#how-indexes-work}

The index promise sounds almost too good: out of a billion rows, go straight to the one you want and ignore the rest. Two ideas make it work. The first is a search method you have probably used yourself without giving it a name. The second is a way of arranging sorted data so that the method needs very few trips to the drive.

### Binary search {#binary-search}

Imagine an old paper phone book with 1,000,000 names in alphabetical order, and you want Martinez. You would not start at page one. You open the book near the middle. The names on that page begin with L, and Martinez sorts after all of them, so it cannot be in the first half: you can ignore that whole half, and 500,000 names are left. You open the middle of what remains and see names starting with P. Martinez comes before P, so you ignore the back part, and 250,000 names are left. Each look throws away half of what is left.

| Look number | Names still possible |
|---|---|
| 0 | 1,000,000 |
| 1 | 500,000 |
| 2 | 250,000 |
| 3 | 125,000 |
| 4 | 62,500 |
| 10 | 977 |
| 15 | 31 |
| 20 | 1 |

When a halving leaves an odd number, the table rounds up, to be safe. After 20 looks only one name is left, and either it is Martinez or Martinez is not in the book.

> [!DEFINITION] Binary search
> **Binary search** finds an item in a sorted list by looking at the middle entry, deciding which half the item must be in, and repeating on that half. Every step halves the number of places the item could be.

> [!DEFINITION] Algorithm
> An **algorithm** is a recipe of exact instructions, carried out one after another, that anyone (or any machine) can follow without needing to be clever, and that always comes to an end. Binary search is one of the best-known algorithms in computing.

How many steps does binary search need for $n$ entries? It needs as many as the number of times you can halve $n$ before you reach 1. Mathematicians call that number the **logarithm of $n$ to base 2**, written $\log_2 n$. Another way to say the same thing: it is how many 2s you must multiply together to reach $n$. Twenty 2s multiplied together, written $2^{20}$, make 1,048,576, just over a million, so a million entries need about 20 steps. A billion entries need about 30. And if the phone book doubles to 2,000,000 names, the search needs just one more step, 21, because the first look cuts the bigger book back to the size of the old one.

All of this depends on one thing: the names are in order. That is the only reason a look at the middle tells you which half to keep. In a shuffled pile of a million names, seeing Lopez in the middle tells you nothing at all about where Martinez is, and you are back to checking every name. So when a database builds an index, it first sorts the column's values. Putting things in order is itself a famous family of algorithms, studied for decades, and every database contains a good one.

### B-trees: many branches at every step {#b-trees}

Binary search halves the candidates at each step. An index can do much better by cutting them into a hundred pieces or more at each step, which is what most database indexes do.

There is a practical reason too. A big index lives on the drive, and each step of a binary search jumps to a distant place in it. As the chapter on [the memory hierarchy](/the-memory-hierarchy-and-caches) explained, every trip to the drive is slow compared with work in memory. The fewer separate places a search has to visit, the faster it runs.

> [!DEFINITION] B-tree
> A **B-tree** is a sorted, tree-shaped structure that most database indexes use. It is made of **nodes**, small blocks that each hold a few sorted entries. The **root** is the node at the top, where every search starts. Its entries are guideposts that say which branch to follow. The **leaves** are the nodes at the bottom; they hold the index entries themselves, each with its pointer to a row. A B-tree is **balanced**: every leaf is the same number of steps from the root.

Figure 4 draws a small B-tree for an index of 14 names, with the root on the left and the leaves on the right. Each node holds one or two guideposts, which are single letters. The rule at every node is the same: a name that comes before a guidepost in alphabetical order goes to the branch above that guidepost, and a name that comes after it goes further down. A name that starts with the guidepost letter counts as coming after it, so Kate comes after K.

![A B-tree drawn sideways. On the left, the root with guideposts F and N and three branches. In the middle, three nodes: one with guideposts B and D, one with K, one with S. On the right, seven leaves holding two names each: Alice and Amit, Bob and Carlos, Diana and Eve, Frank and Grace, Kate and Liam, Nora and Pat, Sara and Tom. The path to Liam is highlighted: root, then the K node, then the leaf with Kate and Liam.](figures/btree-search.svg)
*Figure 4. Searching for Liam visits three nodes: the root, one middle node and one leaf. Every name in this tree is three steps away.*

Searching for Liam takes three steps:

1. **Root.** The guideposts are F and N. Liam comes after F and before N, so the search follows the middle branch.
2. **Middle node.** Its only guidepost is K. Liam comes after K, so the search takes the lower branch.
3. **Leaf.** The leaf holds Kate and Liam. Liam is found, and its pointer leads to the row.

The tree in the figure is tiny, with at most three branches per node. Real B-tree nodes are sized to fill one block of the drive, and they hold hundreds of guideposts. If every node has 100 branches, each level divides the candidates by 100:

| Levels | Entries reached |
|---|---|
| 1 | 100 |
| 2 | 10,000 |
| 3 | 1,000,000 |
| 4 | 100,000,000 |
| 5 | 10,000,000,000 |

Binary search, which splits only in two, needs 30 steps for a billion entries. With several hundred to a thousand branches per node, a B-tree reaches a billion entries in only 3 or 4 levels, and the top levels are used by every search, so the database keeps them in memory. That is how a search can find one row among a billion with at most three or four reads from the drive, and the count hardly changes whether the table holds a thousand rows or a billion.

B-trees were invented by Rudolf Bayer and Edward McCreight and published in 1972. Most people assume the B stands for "balanced", but the inventors never said what it means.

### Steps that grow slowly {#growth}

Computer scientists compare algorithms by asking how many extra steps each one needs when it is given more data. They do not compare them in seconds, because the same algorithm takes different times on a fast server and an old phone, while the step count is the same on both. The table below counts the steps each method needs, at most, to find one row.

| Rows | Full scan | Binary search |
|---|---|---|
| A thousand | 1,000 | 10 |
| A million | 1,000,000 | 20 |
| A billion | 1,000,000,000 | 30 |

A full scan grows in step with the table: double the rows and you double the work. Binary search and B-trees grow with the logarithm: double the rows and you add a single step.

> [!DEFINITION] $O(\log n)$
> An algorithm is **$O(\log n)$**, read "order log n", when its number of steps grows like the logarithm of the amount of data $n$. Every doubling of the data adds about the same small number of steps. A full scan, whose steps grow in proportion to $n$, is called $O(n)$.

The guarantee holds only while the tree stays balanced. Imagine a careless tree in which every new name, arriving in alphabetical order, hangs below the previous one. It would turn into one long chain, and a search would walk down it one node at a time, no better than a scan. A B-tree repairs itself as rows are added and removed, so that every leaf stays at the same depth. That is why searching, inserting and deleting all take a small, predictable number of steps, however big the table grows.

> [!DEEPER] Going deeper
> A B-tree stays balanced by growing at the top. Every node has room for a fixed number of entries. When an insert overfills a leaf, the leaf splits into two half-full leaves, and one guidepost moves up into the parent node to tell searches which of the two to take. If that overfills the parent, it splits too, and so on upward. When the root itself splits, a new root is made above it, and every leaf becomes one step deeper at the same moment. Deleting works the other way: a node that becomes too empty borrows entries from a neighbour or merges with it. The tree drawn in this chapter, with every entry in the leaves and only guideposts above, is strictly a B+ tree, the form most databases use. The original B-tree also stores entries in its upper nodes. In a B+ tree the leaves are linked side by side, so a range query such as "every name starting with A" can walk along the leaves once it has found the first one.

<Quiz id="q6" />

<Quiz id="q7" />

## Transactions: all or nothing {#transactions}

Fast searching is only half of what a database offers. The other half is safety, and the classic example is a bank transfer. Suppose you move 500 dollars from your checking account to your savings account. To the database, that is two separate changes:

1. Subtract 500 from Checking.
2. Add 500 to Savings.

Now suppose the power fails, or the program crashes, after step 1 and before step 2. Checking has already lost 500 dollars, and Savings never gained them. The money has simply vanished.

Think of two children swapping trading cards. Each holds out a card, and both let go at the same moment, so either the swap happens completely or it does not happen at all. Nobody ends up holding both cards, and nobody ends up with none. A database gives a group of changes exactly that property.

> [!DEFINITION] Transaction, commit and rollback
> A **transaction** is a group of changes that the database treats as one indivisible unit: either all of them take effect, or none of them do. When every change has succeeded, the transaction **commits**, and its changes become permanent. If anything goes wrong before the commit, the transaction is **rolled back**: every change it had made is undone, and the data returns to the state it was in before the transaction began.

### Commit and rollback {#commit-rollback}

Inside a transaction, the transfer becomes: begin the transaction, subtract 500 from Checking, add 500 to Savings, commit. Follow it through a crash, starting with 800 dollars in Checking and 200 in Savings:

| Moment | Checking | Savings | Total |
|---|---|---|---|
| Before the transfer | 800 | 200 | 1,000 |
| At the crash, after step 1 | 300 | 200 | 500 |
| After the restart | 800 | 200 | 1,000 |

At the crash, the total has dropped to 500 dollars, and 500 dollars are missing. When the database starts up again, it finds that a transaction had begun and never committed, and it rolls that transaction back. Checking returns to 800 and the total to 1,000, exactly as if the transfer had never been attempted. Nothing is lost, and the app can simply try the transfer again. Figure 5 shows the three moments.

![Three pairs of bars for Checking and Savings. Before: 800 and 200, total 1,000. At the crash: 300 and 200, total 500, with a dashed outline where the missing 500 should be. After the restart: 800 and 200 again, total 1,000.](figures/transfer-rollback.svg)
*Figure 5. A crash in the middle of a transfer leaves the books 500 dollars short. The rollback on restart puts every account back where it was before the transfer began.*

> [!REALRUN] On a real machine
> The transfer was tried on SQLite, the small database built into most phones. A program began the transaction and took 500 from Checking. At that moment it saw Checking 300 and Savings 200. The program was then killed before it could add the 500 to Savings. When the database file was opened again, it held Checking 800 and Savings 200, total 1,000: the half-finished transfer had been undone. The same transfer, run to the end and committed, left Checking 300 and Savings 700, still 1,000 in total.

> [!DEEPER] Going deeper
> To undo a change after a crash, the database must remember what the data looked like before. It keeps a log on the drive, much like the file-system journal from the chapter on [SSDs and file systems](/ssds-file-systems-and-the-data-journey). Some databases, SQLite in its usual mode among them, copy the old contents of every block they are about to change into a separate journal file first; on restart, a journal that belongs to an uncommitted transaction is copied back, which restores the old data. Other databases write each change into a write-ahead log before touching the table itself, and mark the transaction as committed in the log only at the end. In both designs, the moment of commit is a single small step on the drive (marking the log as committed, or deleting the journal file), and that is what makes the whole group of changes happen all at once or not at all.

### The four ACID promises {#acid}

Database designers sum up what a good transaction system guarantees with four words whose first letters spell ACID. The name was coined in 1983, and it is still how people talk about database safety.

- **Atomicity: all or nothing.** A transaction's changes either all happen or none do. A half-done transfer is never left behind. ("Atomic" comes from the Greek for "uncuttable".)
- **Consistency: from one valid state to another.** The database checks the rules it has been given, such as "a balance cannot be negative", and refuses a transaction that would break one. Each transaction starts from data that obeys every rule and leaves data that still obeys them.
- **Isolation: no interference.** When two transactions run at the same time, for example two transfers from the same account, neither sees the other's half-finished work. The result is as if they had run one after the other. Many databases let a program relax this promise in return for speed, accepting some overlap, while still keeping every single transaction all or nothing.
- **Durability: committed means saved.** Once the database has said a transaction is committed, the changes survive even if the power fails a millisecond later. The database writes the commit to the drive before it reports success.

Atomicity and durability are easy to mix up, so compare them. Atomicity is about a transaction that has not finished: it must leave no trace. Durability is about a transaction that has finished: it must never be lost. You do not need to memorise the four letters; the idea behind them is that a transfer happens completely and permanently, or not at all.

Transactions also add one more layer to the story of this series. The storage hardware reads and writes blocks of bytes. The operating system turns those blocks into named files. The database turns files into tables you can query, and adds transactions, so that even a power cut in the middle of an update cannot leave the data broken. Each layer gives a guarantee that the layer below it lacks.

<Quiz id="q8" />

## Exercise: a transfer that breaks a rule {#exercise}

The bank's database has the rule "a balance cannot be negative". Checking holds 800 dollars and Savings holds 200. An app starts a transaction to move 900 dollars from Checking to Savings, and it happens to do the two steps in the other order: first add 900 to Savings, then subtract 900 from Checking. What does the database do, and what are the two balances afterwards?

> [!SOLUTION] Show solution
> 1. **First change.** Inside the transaction, Savings becomes $200 + 900 = 1{,}100$. No rule is broken yet, so the database accepts this change.
> 2. **Second change.** Checking would become $800 - 900 = -100$. That breaks the rule, so the database refuses the change. This is the consistency promise at work.
> 3. **No commit.** The transaction cannot finish, so it is rolled back. The rollback also undoes the first change, which had already succeeded: atomicity means the transaction keeps all of its changes or none of them.
> 4. **Result.** Checking still holds 800 dollars and Savings 200, a total of 1,000, as before the transaction began. Without a transaction, the first change would have stayed, and the bank would have created 900 dollars out of nothing.

## Going further {#going-further}

The next chapter, [Joins, NoSQL and Databases at Scale](/joins-nosql-and-databases-at-scale), connects several tables to one another, looks at databases that do not use tables at all, and follows a database as it grows across many machines. If you want the search ideas of this chapter at a programmer's depth, the data structures series teaches [binary search](/binary-search) with all its tricky edge cases and builds real [B-trees](/b-trees), including their splits and merges.
