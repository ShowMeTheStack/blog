---
title: "Joins, NoSQL and Databases at Scale"
slug: "joins-nosql-and-databases-at-scale"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why databases split information into linked tables, how a join puts it back together, when documents, key-value stores and graphs suit data better than tables, and how sharding, replication and backups keep huge databases fast and safe."
tags: [how-computers-work, databases, relational-model, joins, nosql, sharding, replication, beginners]
series: "how-computers-work"
series_order: 32
teaches: [hcw-relational-database, hcw-primary-and-foreign-keys, hcw-joins, hcw-nosql, hcw-json, hcw-document-databases, hcw-key-value-stores, hcw-graph-databases, hcw-sharding, hcw-replication, hcw-backups, hcw-database-layers]
mentions: [sql, database-index, b-tree, acid-transactions, cache, abstraction, cloud]
prerequisites: [databases-tables-queries-and-indexes]
merged_from: []
---

The [previous chapter](/databases-tables-queries-and-indexes) kept the songs of a music app in a table, asked that table questions in SQL, made the questions fast with an index and kept changes safe with transactions. A real music app keeps far more than songs. It stores artists, albums, listeners and playlists, and these things are tied to each other: every song has an artist, and every playlist holds songs.

This chapter is about those ties. It shows why a database splits information into several linked tables, how a join puts the pieces back together when somebody asks a question, which kinds of data fit better outside tables, and how companies keep databases with billions of rows fast and safe.

## One big table and its problems {#one-big-table}

Suppose a small music app keeps everything it knows about its songs in a single table, one row per song. The artists in this chapter are made up.

| Title | Artist | Country | Album |
|---|---|---|---|
| Paper Boats | Mira Sol | Spain | Harbour |
| Neon Rain | The Night Owls | Canada | City Lights |
| Morning Drum | Kofi Mensah | Ghana | Sunrise |
| Lighthouse | Mira Sol | Spain | Harbour |

The table looks tidy, but an artist's name and country are written out again in every row that belongs to that artist. Mira Sol has two songs, so her name and her country each appear twice. That repetition causes two problems.

The first problem is waste. A real catalogue might hold 1,000,000 songs by 50,000 artists. A single big table would store an artist name 1,000,000 times, once in every row, although there are only 50,000 different artists to remember.

The second problem is worse: the copies drift apart. If an artist with 200 songs moves to another country, someone has to change 200 rows. If one row is missed, the table gives two different answers to the question "where is this artist from?" A typing mistake does the same damage. Had the last row been typed "Mira Soll", a search for Mira Sol would find only 1 of her 2 songs, and nothing in the table would warn anyone. With millions of rows and many people editing them, mistakes of this kind are bound to happen.

## Related tables and keys {#relational}

The cure is to store each fact in exactly one place. Artists get a table of their own with one row per artist, and each song row points to its artist instead of repeating the artist's details.

The Artists table:

| artist_id | name | country |
|---|---|---|
| 1 | Mira Sol | Spain |
| 2 | The Night Owls | Canada |
| 3 | Kofi Mensah | Ghana |

The Songs table:

| song_id | title | album | artist_id |
|---|---|---|---|
| 101 | Paper Boats | Harbour | 1 |
| 102 | Neon Rain | City Lights | 2 |
| 103 | Morning Drum | Sunrise | 3 |
| 104 | Lighthouse | Harbour | 1 |

Every artist's name and country now appear once. A song carries only a small number, its artist_id, which says which row of Artists belongs to it. If Mira Sol moves to Portugal, one cell changes, and both of her songs see the change at once because they point to the same row.

To find out who sang Neon Rain, the database makes two lookups. It finds Neon Rain in Songs and reads its artist_id, which is 2. Then it finds the row of Artists whose artist_id is 2 and reads the name there: The Night Owls. Figure 1 draws these links.

![The Artists table above the Songs table. Arrows run from the artist_id of each song to the Artists row with the same artist_id; the two songs with artist_id 1 both point to Mira Sol.](figures/keys-artists-songs.svg)
*Figure 1. Each song points to its artist through artist_id. Mira Sol is stored once, and both of her songs point to her row.*

The column artist_id has a different job in each table, and the two jobs have names.

> [!DEFINITION] Primary key
> A column (or a group of columns) whose value differs from row to row, so that one value picks out exactly one row of the table. In Artists the primary key is artist_id: there is only one artist 1, one artist 2 and one artist 3. A database refuses to add a row whose primary key value is already taken.

> [!DEFINITION] Foreign key
> A column of one table that holds primary key values of another table. In Songs, artist_id is a foreign key: each value in it names one row of Artists. Foreign keys are the links between tables.

A primary key value appears once in its own table, while a foreign key value may appear many times, because one artist can have many songs. The value 1 appears twice in the artist_id column of Songs, once for each of Mira Sol's songs. Songs also has a primary key of its own, song_id, which tells its rows apart.

> [!DEFINITION] Relational database
> A database that keeps its data in several tables, each holding one kind of thing, and connects the tables through primary and foreign keys. It stores every fact once and combines tables when a question needs them.

The English computer scientist Edgar F. Codd proposed this way of organising data in 1970, in a paper he wrote while working at IBM. More than 50 years later it still holds most of the data that banks, hospitals, airlines and governments run on. Well-known relational database systems include PostgreSQL and MySQL, which run on servers, and SQLite, which is small enough to live inside a single app on a phone. All of them speak SQL, the query language of the previous chapter.

> [!DEEPER] Going deeper
> The word "relational" does not refer to the links between tables. In Codd's mathematics a *relation* is a set of rows that all have the same columns, which is what a table is. A relational database is therefore a database built from tables. A foreign key can also carry a rule: the database can refuse a song whose artist_id names no artist, and refuse to delete an artist who still has songs. Rules of this kind are called referential integrity, and they stop the links from pointing at nothing.

<Quiz id="q1" />

## Joins: putting the picture back together {#joins}

Splitting the table removed the repetition, but a listener wants to see "Paper Boats, Mira Sol, Harbour, Spain" on the screen. A bare artist number means nothing to a person. So whenever somebody asks, the database has to rebuild the full picture from the two tables. The operation that does this is called a join.

> [!DEFINITION] Join
> An operation that combines two or more tables into one result by pairing up rows that hold the same value in a column the tables share.

A SQL question that asks for the join reads like one long sentence. Its parts are shown in the table below. A name like Songs.title means "the title column of the Songs table".

| Part of the question | What it means |
|---|---|
| `SELECT Songs.title, Artists.name,` | show the song title, the artist's name, |
| `Songs.album, Artists.country` | the album and the artist's country |
| `FROM Songs` | start from the songs |
| `JOIN Artists` | and bring in the artists |
| `ON Songs.artist_id = Artists.artist_id` | pairing each song with the artist whose id matches |

The last part, after the word ON, is the matching rule. It says what counts as a match and nothing about how to find one; the database decides that for itself. The trace below follows the rule row by row. For each song, the database reads its artist_id, finds the Artists row with the same artist_id, and glues the two rows together.

| Song row | Its artist_id | Matching Artists row |
|---|---|---|
| 101 Paper Boats | 1 | 1 Mira Sol, Spain |
| 102 Neon Rain | 2 | 2 The Night Owls, Canada |
| 103 Morning Drum | 3 | 3 Kofi Mensah, Ghana |
| 104 Lighthouse | 1 | 1 Mira Sol, Spain |

Putting each pair together gives the result, which has 4 rows, one for each song:

| title | name | album | country |
|---|---|---|---|
| Paper Boats | Mira Sol | Harbour | Spain |
| Neon Rain | The Night Owls | City Lights | Canada |
| Morning Drum | Kofi Mensah | Sunrise | Ghana |
| Lighthouse | Mira Sol | Harbour | Spain |

This is the big table from the start of the chapter, rebuilt. Mira Sol appears 2 times in the result although she is stored 1 time in Artists. The repetition is back, but only in the answer, which the database builds, hands over and then forgets. The stored data still holds each fact once, so it cannot drift apart. That is the central habit of relational design: keep every fact in a single place, and let joins assemble whatever combined view a question needs.

One detail surprises beginners. Unless the question asks for a particular order (SQL has an ORDER BY clause for that), a database may return the rows of a result in any order, and the order can change from one day to the next. A program that needs sorted results must ask for them.

Joins are not limited to two tables. Suppose albums get a table of their own, with album_id 11 for Harbour (released in 2021), 12 for City Lights (2019) and 13 for Sunrise (2023). Songs then stores album_id instead of the album's name, so Lighthouse carries album_id 11. A single question can join Songs to Artists and Songs to Albums at the same time, with one matching rule for each pair: Songs.artist_id must equal Artists.artist_id, and Songs.album_id must equal Albums.album_id. For Lighthouse it returns Lighthouse, Mira Sol, Harbour, 2021. The person asking names only the columns that must match. Working out which table to read first and how to find the matches is the database's job, and large business systems routinely join many tables in one question.

> [!DEEPER] Going deeper
> Add a fourth artist, Lena Ford from Ireland, who has no songs yet. The ordinary join above still returns 4 rows, and Lena Ford is nowhere in it, because no song row matches her. This kind of join, which keeps only rows that find a partner, is called an inner join. When every artist must appear, even those without songs, SQL offers a left join: it keeps every row of the table named first (here Artists) and fills the missing song columns with an empty marker called NULL. Started from Artists, the left join returns 5 rows, and the one for Lena Ford has NULL as its title. "What is the difference between an inner join and a left join?" is one of the most common database questions in job interviews.

<Quiz id="q2" />

### What a join costs {#join-cost}

The simplest way to do a join compares every song with every artist. With 4 songs and 3 artists that is $4 \times 3 = 12$ comparisons, to find 4 matches. Now take 1,000,000 songs and 100,000 artists. Comparing everything with everything needs

$$1{,}000{,}000 \times 100{,}000 = 100{,}000{,}000{,}000$$

comparisons. Even a computer that managed 1,000,000,000 comparisons a second would need 100 seconds, far too long for a search box.

The index from the previous chapter fixes this. Most databases build an index on every primary key automatically, so Artists already has one on artist_id. That index is a B-tree whose nodes have about 100 children. Two levels reach $100 \times 100 = 10{,}000$ artists, which is too few, and three levels reach $100 \times 100 \times 100 = 1{,}000{,}000$, which is more than enough. So each song finds its artist in about 3 steps, and the whole join needs about $1{,}000{,}000 \times 3 = 3{,}000{,}000$ steps. At the same speed that is 3 milliseconds instead of 100 seconds.

An index on the foreign key helps questions that run the other way. To list every song by Mira Sol, the database needs the Songs rows whose artist_id is 1. Without an index on Songs.artist_id it must read all 1,000,000 song rows to find them; with one, it goes straight to her songs. Joining on a column that has no index is one of the most common reasons a database feels slow, and database designers usually index the foreign key columns that joins use.

> [!DEEPER] Going deeper
> A B-tree lookup per row is one of several ways to do a join. In a hash join the database first builds an in-memory lookup table of the 100,000 artists, keyed by artist_id, and then makes a single lookup in it for each of the 1,000,000 songs, about $100{,}000 + 1{,}000{,}000 = 1{,}100{,}000$ steps in all. In a merge join both tables are read in artist_id order and walked side by side, like merging two sorted piles of cards. A part of the database called the query planner estimates the cost of each method from the sizes of the tables and the indexes available, and picks the cheapest. This is why the person asking only states the matching rule.

<Quiz id="q3" />

## Beyond tables: NoSQL {#nosql}

Tables with fixed columns suit data in which every row has the same shape: every song has a title, an album and an artist. Some data has no such shape.

- **Posts on a social network.** One post is text, another a photo with a caption, another a video, another a poll with four options and a closing time. Fixed columns would leave most cells empty, or need a new column every time the app invents a kind of post.
- **Readings from sensors.** A network of sensors in a factory or a city can produce billions of readings a day, each just a time and a value. Here the speed of writing matters far more than the ability to ask clever questions.
- **Shopping carts.** A cart is always fetched by its shopper and always read or saved as one bundle. Nobody asks "which carts contain a kettle?"

For data like this, other designs work better.

> [!DEFINITION] NoSQL
> A name for databases that do not use the model of tables queried with SQL. It is usually read as "Not Only SQL". Several NoSQL systems have query languages of their own, and some of those look a lot like SQL.

The most common kinds of NoSQL database are document databases, key-value stores and graph databases. None of them is better or worse than a relational database in general; each has different strengths, summed up below and explained in the next three sections.

| Kind | Data kept as | Good at |
|---|---|---|
| Relational | tables linked by keys | joins, strict rules, transactions |
| Document | documents with their own fields | data whose shape varies |
| Key-value | values filed under keys | very fast lookups by key |
| Graph | things and the links between them | chains of connections |

<Quiz id="q4" />

### Document databases {#document}

A box of recipe cards is a good picture of a document database. Every card describes one dish, but a cake card has headings for oven temperature and baking time, while a salad card has neither. Each card is complete on its own, with its own headings.

> [!DEFINITION] Document database
> A database that stores records as documents. A document holds named fields and their values, and every document can have its own set of fields.

Most document databases store their documents in JSON or in a close relative of it.

> [!DEFINITION] JSON
> JavaScript Object Notation, a plain-text format for data. Curly braces `{ }` hold an object, a set of "name": value pairs separated by commas; square brackets `[ ]` hold a list. Although its name mentions JavaScript, nearly every programming language can read and write JSON.

Two products from a shop's catalogue, stored as two documents, could look like this:

```json
{
  "name": "Linen shirt",
  "price": 25,
  "sizes": ["S", "M", "L"],
  "colour": "white"
}
```

```json
{
  "name": "Notebook 14",
  "price": 640,
  "ram_gb": 16,
  "screen_inches": 14
}
```

Each document has 4 fields, and only 2 of them, name and price, are shared. The shirt has sizes, a list of 3 values, and a colour; the laptop has its memory and screen size. Both documents sit side by side in the same database, and adding a garden chair with a field for its weight needs no change to any design. In a relational table, every product would need a column for every field any product might have. Each document also names its own fields, so it can be understood without a separate description of the table.

Document databases suit product catalogues and content management systems, which store articles, pages and comments that differ from each other. MongoDB and CouchDB are two widely used examples. The freedom has a price: a relational database can refuse a product without a price, while a document database usually accepts whatever it is given, and the app has to do the checking.

### Key-value stores {#key-value}

Think of the parcel lockers at a station. You type in a code and one locker door opens. The machine does not know or care what is inside; it only matches codes to lockers.

> [!DEFINITION] Key-value store
> A database that works like a huge dictionary. Each value is filed under a unique key, and the main operations are to put a value under a key, to get the value for a key, and to delete a key.

A shop's key-value store might hold entries like these:

| Key | Value |
|---|---|
| cart:7 | tea, mug, kettle |
| session:x9f2 | logged in, user 7 |
| page:/home | the finished home page, ready to send |

A store like this has no tables or columns, and it understands neither SQL nor joins. Asking for a key that is not there simply returns nothing. Because every question has the form "what is under this key?", a key-value store can keep its data in memory and answer extremely fast, often handling millions of lookups a second across its servers. The same simplicity is its limit: to find every cart that holds a mug, it would have to open every value.

Key-value stores are used for caching (keeping a ready-made copy of something slow to produce, such as the home page, an idea from the [chapter on caches](/the-memory-hierarchy-and-caches)), for sessions (remembering who is logged in on which device) and for shopping carts. Redis and Amazon DynamoDB are well-known examples.

### Graph databases {#graph}

Some questions are about connections more than about things. "Who are the friends of my friends?" and "what is the shortest chain of people linking me to Farah?" are two of them.

> [!DEFINITION] Graph database
> A database that stores things as nodes and the connections between them as edges. A node might be a person, a place or a product; an edge says how two nodes are related, for example "friends with" or "follows".

Figure 2 shows a small network of 6 people joined by 7 links of three kinds.

![Six people drawn as circles: Asha, Ben, Chen, Dara, Emeka and Farah. Solid lines mark friendships: Asha-Ben, Asha-Chen, Ben-Chen, Ben-Dara and Chen-Emeka. A dashed line joins Dara and Farah, who work together, and an arrow runs from Emeka to Farah because Emeka follows Farah.](figures/friends-graph.svg)
*Figure 2. A small social network. Solid lines are friendships, the dashed line means "works with", and the arrow means "follows".*

Asha's friends are Ben and Chen. Her friends of friends are the people those two are friends with, leaving out Asha herself and her direct friends: that gives Dara and Emeka. The shortest chain from Asha to Farah uses 3 links, Asha to Ben, Ben to Dara and Dara to Farah, if every kind of link counts.

A relational database can store the same network as a table of links, one row per pair of people with the kind of link. Finding friends of friends then means joining that table with itself once; going one step further means a second join, and every extra step adds another. In a real network the links table holds billions of rows, and the work grows fast. If everyone has 200 friends, one step reaches 200 people, two steps reach up to $200 \times 200 = 40{,}000$ people and three steps up to $200 \times 200 \times 200 = 8{,}000{,}000$. A graph database stores, with each node, direct references to its neighbours, so following an edge is a single step with no index search. It can follow millions of connections in a few milliseconds.

Graph databases power social networks, recommendations ("people who bought this also bought..."), fraud detection, where a ring of accounts sharing one phone number shows up as a tight cluster, and maps, where the question is the shortest route. Neo4j and Amazon Neptune are well-known examples.

<Quiz id="q5" />

### Choosing a database {#choosing}

A kitchen has a chef's knife, a whisk and a rolling pin. Each is the best tool for one job and a poor tool for the others, and a cook uses whichever the recipe needs. Databases are chosen the same way, by looking at the work.

| Workload | A good fit | Why |
|---|---|---|
| a bank's ledger of payments | relational | transactions with all the ACID guarantees, strict rules, joins for reports |
| the last few minutes of chat messages, kept for quick display | key-value | fetched by conversation id, needs to be very fast |
| a catalogue of very different products | document | each product has its own fields |
| "people you may know" | graph | the question is a chain of connections |
| billions of sensor readings | key-value or a store built for timed readings | writing speed matters most |

A bank's ledger stays relational because a payment must never be half done, which is what transactions guarantee, as the [previous chapter](/databases-tables-queries-and-indexes) explained. Many apps use several databases at once. An online shop can keep orders and payments in a relational database, its catalogue in a document database, and carts and sessions in a key-value store.

<Quiz id="q6" />

## Databases at planet scale {#scale}

The tables in this chapter had a handful of rows. Real ones are a different matter. The photos kept by Facebook number in the hundreds of billions, roughly as many as the stars in our galaxy, and every one of them has a row of details such as who posted it and when. Google's index of the web covers hundreds of billions of pages and still answers a search in a fraction of a second. A large bank handles tens of millions of payments a day, each one a transaction. Spotify lists more than 100 million tracks, and its search finds a match in milliseconds thanks to indexes.

No single computer can store or serve that much. Two ideas make it possible: sharding spreads the data over many servers, and replication keeps several copies of it.

### Sharding {#sharding}

Think of a school handing out exam results in a crowded hall. Instead of one desk with one long queue, there are four desks, each with a sign: surnames A to F, G to L, M to R, S to Z. Every student knows at a glance which queue to join, and four desks work at once.

> [!DEFINITION] Sharding
> Splitting one database across several servers so that each server, called a shard, holds only part of the rows. A program called the router sends every question to the shard that holds the rows it needs.

Figure 3 shows a user database split this way over four servers. A search for the user Patel reaches the router, which looks at the first letter, P, sees that P falls in the range M to R, and passes the search to server 3. The other three servers are not disturbed. The app never knows any of this happened; the router does the work.

![A search for Patel goes into a box labelled router. Below it are four servers: server 1 for surnames A to F, server 2 for G to L, server 3 for M to R and server 4 for S to Z. The line from the router to server 3 is highlighted, and a note under server 3 says Patel is here.](figures/shard-router.svg)
*Figure 3. The router reads the first letter of the surname and sends the search to the one shard that can answer it.*

Large services spread their data over hundreds or thousands of servers this way. The price is paid by questions that need rows from several shards. "How many users live in Pune?" cannot be answered by any one server: the router must ask all 4 servers and add up their answers, and a join between rows on different servers has to send data across the network. Questions like these are harder to write and slower to run, so designers pick the split to match the questions asked most often.

> [!DEEPER] Going deeper
> Splitting by letter ranges is easy to picture but uneven, because surnames do not spread evenly over the alphabet. Many systems shard by a number computed from the key instead. A simple rule takes the customer number, divides by the number of servers and uses the remainder to pick one, here plus 1 so that the servers are numbered from 1: with 4 servers, customer 1234 has remainder 2 and goes to server 3, customer 1235 to server 4 and customer 1236 to server 1. Rows spread evenly, but a question about a range of customer numbers now touches every server. The rule also has a catch: with a fifth server the remainders change, and 4 out of every 5 customers would have to move. Real systems use a cleverer scheme, called consistent hashing, which moves only a small share of the rows when a server joins.

### Replication {#replication}

The previous chapter's durability promise means that a committed change survives a power cut. It cannot help if the disk holding the data breaks, and at this scale disks break every day. Hard drives in large data centres fail at a rate of roughly 1 to 2 percent a year. Suppose each of 1,000,000 disks has a 1.5 percent chance of failing in a year. Then about

$$1{,}000{,}000 \times \frac{1.5}{100} = 15{,}000$$

disks fail each year, about 41 a day, which is about 20 before lunch.

> [!DEFINITION] Replication
> Keeping the same data on several servers, called replicas, preferably spread over separate buildings or cities. Each committed change is copied to all of them.

With 3 copies, the loss of one disk leaves 2 that keep answering questions, and the system quietly builds a fresh third copy on another disk in the background. Users notice nothing. The copies are placed in different buildings because a fire, a flood or a power failure can take out every disk in one building at the same moment.

> [!DEEPER] Going deeper
> A database can wait for the replicas to confirm a change before it tells the app "committed", which is safe but slower, especially when the replicas are in other cities. Or it can confirm at once and copy the change a moment later, which is faster but can lose the last few changes if the main server dies before the copies arrive. The first style is called synchronous replication and the second asynchronous. Replicas have a second use: questions that only read data can be spread over all of them, so more people can be served at once.

### Backups {#backups}

A replica copies everything, including mistakes. If a bug in an app, or a tired administrator, deletes the table of customers, every replica deletes it too within seconds, because copying each change faithfully is exactly what replicas are for.

> [!DEFINITION] Backup
> A copy of a database frozen at one moment and stored separately from the live system, so that later changes, good or bad, do not reach it.

Replicas protect the present state of the data; backups protect its history. Suppose a backup is taken every night at 2 a.m. and the customers table is deleted by mistake at 3 p.m. Restoring the backup brings the table back as it was at 2 a.m., and the 13 hours of changes since then are lost. To avoid that, many databases also keep a log of every change made since the last backup, so they can restore the backup and replay the log up to the moment just before the mistake. A backup is only useful if it can be restored, so careful teams test their restores regularly.

Scale also raises questions that users rarely ask. When you press "delete" in an app, the row is often only marked as deleted, so that it can be undone, and copies of it may stay in backups for weeks or months. The data sits in a data centre in some country, and that country's laws decide who may demand to see it. It is worth knowing who holds your data and where.

Keeping three synchronised copies in three cities is expensive for one company to build. The cloud, the subject of the [next chapter](/apis-virtual-machines-and-the-cloud), rents that kind of setup to anyone.

<Quiz id="q7" />

## Where the database sits {#layers}

Type the first letter of a song into the search box of a music app, and the work passes down through five layers of the machine, each relying on the one below it. Figure 4 stacks them.

![Five boxes stacked from top to bottom: your app, the database, the operating system, the file system and the storage hardware. Arrows on the left point down from each layer to the next, and arrows on the right point back up.](figures/layers.svg)
*Figure 4. The five layers a search passes through. The request travels down the left side and the songs travel back up the right side.*

1. You press S. The app passes the database a query asking for songs whose titles begin with S.
2. The database reads the query, chooses an index, and works out which parts of its files it needs.
3. It asks the [operating system](/what-an-operating-system-does) to read those parts of the files, through the system calls described in the [chapter on files and devices](/files-system-calls-and-devices).
4. The operating system's file system works out where on the drive those bytes live, as the [chapter on SSDs and file systems](/ssds-file-systems-and-the-data-journey) showed, and sends commands to the storage hardware.
5. The SSD or hard drive returns the bits, stored as electric charges or magnetised spots. They travel back up through the operating system and the database, and the app shows a list of matching songs, all within a few milliseconds.

The app never touches the drive. It does not know which drive holds the songs, where on the drive they are, or whether the drive is a spinning disk or a chip; it only speaks to the database. The database in turn only speaks to the operating system.

> [!DEFINITION] Abstraction
> Dividing a system into layers so that each layer handles one concern, offers simple services to the layer above, and relies on the layer below without needing to know how that layer does its work.

Because of abstraction, a database can move to a faster drive with no change at all to the app, and the people who write the app never need to think about how bits are stored.

<Quiz id="q8" />

## Exercise: a library's database {#exercise}

A town library wants a database for its members, its books and its loans. A member can borrow many books, and a book can be lent many times over the years. Design the tables: say what each table holds, give each one a primary key, and name the foreign keys. Then say which tables a join needs in order to list the titles of the books that member 7 has out right now, and which kind of database would suit a list of "books you looked at recently" shown on the library's website.

> [!SOLUTION] Show solution
> 1. **Members**, one row per member: member_id (the primary key), name and address.
> 2. **Books**, one row per copy of a book on the shelves: book_id (the primary key), title and author.
> 3. **Loans**, one row per time a book is lent: loan_id (the primary key), member_id, book_id, the date it was lent and the date it was returned (empty while the book is still out).
> 4. In Loans, member_id is a foreign key pointing to Members and book_id is a foreign key pointing to Books. A loan table is how a relational database records a many-to-many tie: each row links one member to one book, so a member can appear in many rows and so can a book.
> 5. The titles of the books member 7 has out come from joining Loans with Books, matching Loans.book_id with Books.book_id, and keeping the loans whose member_id is 7 and whose return date is empty. Adding Members to the join, matching member_id, would also bring in the member's name.
> 6. The recently viewed list is always fetched by member and read as one bundle, so a key-value store with keys such as recent:7 fits it well. The loans themselves belong in the relational database, where transactions keep them consistent.

## Going further {#going-further}

The [next chapter](/apis-virtual-machines-and-the-cloud) explains how programs talk to other programs, such as an app to its database across the internet, and how the cloud rents out computers, storage and replicated databases. If you want the structures behind this chapter in more depth, the data-structures series explains the tree that indexes are built from in [B-Trees](/b-trees) and the walks that a graph database performs in [Graph Traversal](/graph-traversal), and the Java series shows a program sending SQL to a real database in [an introduction to JDBC](/introduction-to-jdbc).
