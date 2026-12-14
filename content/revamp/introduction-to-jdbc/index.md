---
title: "JDBC: Talking to Relational Databases from Java (with H2)"
slug: "introduction-to-jdbc"
date: "2025-03-12T16:48:09.273Z"
updated: "2026-12-14"
description: "How a Java program talks to a relational database through JDBC: drivers and connection URLs, Statement and PreparedStatement, the ResultSet cursor, batches, transactions, generated keys, SQLException and connection pools, all run against the H2 database."
tags: [java, jdbc, h2, sql, prepared-statement, sql-injection, transactions, connection-pool]
series: "Java"
series_order: 72
teaches: [jdbc-architecture-drivermanager, driver-types, service-loader-driver-registration, h2-in-memory-and-file-urls, statement-vs-preparedstatement, sql-injection, executeupdate-vs-executequery, resultset-cursor, scrollable-updatable-resultsets, batch-updates, transactions-autocommit-commit-rollback, try-with-resources-for-jdbc, generated-keys, datasource-and-connection-pooling, sqlexception-handling]
mentions: [try-with-resources, suppressed-exceptions, classpath, maven-dependencies, serviceloader, acid, isolation-levels, hikaricp, jpa]
prerequisites: [java-exception-handling, java-build-tools-maven-gradle, a-beginners-journey-into-java-writing-your-first-real-world-program]
merged_from: [introduction-to-jdbc]
---

Most programs that keep data for longer than one run store it in a relational database such as PostgreSQL, MySQL or Oracle. Each of these databases speaks its own network protocol, and a Java program should not have to know any of them. **JDBC** (Java Database Connectivity) is the standard API that sits in between: your code calls the interfaces in the package `java.sql`, and a **driver** supplied by the database vendor turns those calls into the database's own protocol. Changing the database then means changing the driver jar and the connection URL, while the code that sends SQL and reads rows stays the same. Spring's `JdbcTemplate` and Hibernate are built on these same interfaces.

The examples use **H2**, a small relational database written in Java. It runs inside your own program, keeps its tables in memory or in a file, and needs nothing installed beyond one jar.

**Prerequisites:** [try-with-resources](/java-exception-handling#try-with-resources) from the exceptions chapter, [the classpath](/a-beginners-journey-into-java-writing-your-first-real-world-program#classpath), and, for projects that declare the driver as a dependency, [build tools](/java-build-tools-maven-gradle). Basic SQL (`CREATE TABLE`, `INSERT`, `SELECT`, `UPDATE`) is enough.

## The JDBC architecture {#architecture}

JDBC has three layers. At the top is the **JDBC API**: mostly interfaces such as `Connection`, `Statement`, `PreparedStatement` and `ResultSet`, which your program uses. At the bottom is a **driver**, a library from the database vendor that implements those interfaces for one database. In the middle, `DriverManager` (or a `DataSource`, [described later](#datasource)) finds the right driver for a connection URL and asks it for a connection.

![Three layers stacked vertically. At the top, your program calls the JDBC API in java.sql: Connection, Statement, PreparedStatement, ResultSet. Below it, DriverManager receives the URL jdbc:h2:mem:library and picks a driver. At the bottom, two drivers side by side: the H2 driver runs the H2 engine inside the same JVM, and a PostgreSQL driver sends the database's own protocol over TCP to a PostgreSQL server on another machine.](figures/architecture.svg)

*Figure 1. Your code sees only the JDBC interfaces. The driver chosen by the URL does the real work, inside the JVM for embedded H2 or over the network for a database server.*

Work with any database follows the same steps. `DriverManager.getConnection` takes a URL, a user name and a password and returns a `Connection`, an open database session. The connection creates statements: a `Statement` runs SQL text as it is, a `PreparedStatement` runs SQL with `?` placeholders for values, and a `CallableStatement` calls a stored procedure. A query returns a `ResultSet`, which you read row by row. When you are done, you close the result set, the statement and the connection, in that order.

Drivers are traditionally sorted into four types by how they reach the database.

| Type | How the driver reaches the database | Status today |
|---|---|---|
| 1 | Translates JDBC calls into ODBC calls, handled by a native ODBC driver (the JDBC-ODBC bridge) | The bridge was removed from the JDK in Java 8 |
| 2 | Calls the vendor's native client library, for example Oracle's OCI | Rare; every machine needs the native library |
| 3 | Pure Java, talks to a middleware server that talks to the database | Rare |
| 4 | Pure Java, speaks the database's own protocol directly ("thin" driver) | The usual choice: PostgreSQL, MySQL, SQL Server, Oracle thin, H2 |

H2's driver is pure Java, so it counts as type 4. In the embedded mode used in this chapter there is no network at all: the driver runs the H2 database engine inside your JVM. A URL that starts with `jdbc:h2:tcp://` connects to a separate H2 server instead.

## Finding a driver {#finding-a-driver}

The JDK contains the JDBC API but no driver. The driver comes as a jar on the class path, and `DriverManager` has to discover it. Since JDBC 4.0, which came with Java 6, discovery is automatic. `DriverManager` uses `ServiceLoader` to read a file named `META-INF/services/java.sql.Driver` in every jar on the class path; the file lists the driver classes the jar provides, and the H2 jar lists `org.h2.Driver`. Each driver registers itself when its class is loaded. The [chapter on plugins](/dynamic-plugin-loading-in-java-from-configuration-to-annotation-based-dependency-injection#serviceloader) shows how `ServiceLoader` works in general.

When you call `getConnection`, `DriverManager` offers the URL to each registered driver in turn. A driver accepts only URLs in its own format, so the H2 driver takes `jdbc:h2:...` and declines `jdbc:postgresql:...`. The first driver that accepts the URL opens the connection. If none accepts it, `getConnection` throws an `SQLException` with the message "No suitable driver found".

The program below lists the drivers that `ServiceLoader` can see and then tries to connect to an in-memory H2 database. It was compiled once and run twice, first with nothing extra on the class path and then with the H2 jar added; the box after the program shows both runs.

```java title="Drivers.java"
import java.sql.Connection;
import java.sql.DatabaseMetaData;
import java.sql.Driver;
import java.sql.DriverManager;
import java.sql.SQLException;
import java.util.ServiceLoader;

public class Drivers {
    public static void main(String[] args) {
        int found = 0;
        for (Driver driver : ServiceLoader.load(Driver.class)) {
            System.out.println("driver on the class path: " + driver.getClass().getName());
            found++;
        }
        System.out.println("drivers found: " + found);
        String url = "jdbc:h2:mem:library";
        try (Connection conn = DriverManager.getConnection(url, "sa", "")) {
            DatabaseMetaData meta = conn.getMetaData();
            System.out.println("connected to " + meta.getDatabaseProductName()
                    + " " + meta.getDatabaseProductVersion());
        } catch (SQLException e) {
            System.out.println("failed: " + e.getMessage());
            System.out.println("SQLState: " + e.getSQLState());
        }
    }
}
```

> [!REALRUN] On a real machine
> The two runs of `Drivers`, with H2 2.3.232 as the driver jar. Each line that starts with `$` is a command; the lines under it are what the program printed.
>
> ```text id="drivers-console"
> $ javac Drivers.java
> $ java Drivers
> drivers found: 0
> failed: No suitable driver found for jdbc:h2:mem:library
> SQLState: 08001
> $ java -cp .:h2-2.3.232.jar Drivers
> driver on the class path: org.h2.Driver
> drivers found: 1
> connected to H2 2.3.232 (2024-08-11)
> ```
>
> In a Maven or Gradle project the same jar is the dependency `com.h2database:h2:2.3.232`.

Without the jar, `ServiceLoader` found no driver and `getConnection` failed with "No suitable driver found" and SQLState 08001, the SQL standard's code for "unable to establish a connection". With the jar on the class path, it found `org.h2.Driver` and connected. The source code did not change between the two runs; only the class path did. The program compiles without the jar because it uses nothing but `java.sql` types. A program that imports H2's own classes, such as the connection pool [at the end of this chapter](#datasource), needs the jar for `javac` as well.

The class path separator is a colon on Linux and macOS and a semicolon on Windows. In PowerShell the semicolon also separates commands, so the class path must be quoted, as in `java -cp ".;h2.jar" Drivers` (with the jar's full file name). In a Maven or Gradle project you [declare H2 as a dependency](/java-build-tools-maven-gradle#scopes) instead, and the build tool puts the jar on the class path.

Before JDBC 4.0, a program had to load the driver class itself with `Class.forName("org.h2.Driver")` so that its [static initializer](/dynamic-plugin-loading-in-java-from-configuration-to-annotation-based-dependency-injection#reflection) would register it. Many tutorials still show that line. It does no harm, but with a JDBC 4 driver on the class path it is unnecessary, and it ties your code to one vendor's class name.

> [!DEEPER] Going deeper
> `DriverManager` looks for drivers with `ServiceLoader` only once, the first time it is used, through the class loader that is current at that moment. It also hands out only drivers whose class is visible to the class loader of the code that calls `getConnection`. In an application server, a driver jar inside a web application can therefore be missed by that one scan, because the container used `DriverManager` first. Calling `Class.forName("org.h2.Driver")` from the application's own code then loads the driver and registers it. The call is also needed for old drivers that predate JDBC 4.0 and have no `META-INF/services` file. A `DataSource` configured by the container avoids the problem. The same registry is the reason a web application that bundles its own driver should call `DriverManager.deregisterDriver` when it is undeployed: the static registry holds a reference to the driver class, which keeps the application's whole [class loader](/dynamic-plugin-loading-in-java-from-configuration-to-annotation-based-dependency-injection#unloading) in memory.

<Quiz id="q1" />

## H2 connection URLs {#h2-urls}

A JDBC URL always starts with `jdbc:`, followed by a part that only the driver interprets. For H2, the URL decides where the database lives and how long it lasts. The first connection creates the database, and the user name and password it gives, conventionally `sa` and an empty password, become the database's administrator account.

| URL | Database | Lives until |
|---|---|---|
| `jdbc:h2:mem:` | private and unnamed, in memory | its one connection is closed |
| `jdbc:h2:mem:shop` | named, in memory, shared within the JVM | the last connection to it is closed |
| `jdbc:h2:mem:shop;DB_CLOSE_DELAY=-1` | named, in memory | the JVM exits |
| `jdbc:h2:./data/shop` | the file `data/shop.mv.db` | the file is deleted |
| `jdbc:h2:file:C:/data/shop` | a file at an absolute path | the file is deleted |

The second row surprises many people. A program that connects to `jdbc:h2:mem:shop`, creates a table, closes the connection and connects again gets a brand-new empty database. The setting `DB_CLOSE_DELAY=-1` keeps the database until the JVM exits, which suits tests that open and close connections many times. Nothing keeps an in-memory database after the process ends; for that you need a file.

The file form stores everything in one file whose name ends in `.mv.db`, and a relative path must start with `./`. Forward slashes work on every operating system, including Windows. An in-memory database and a file database with the same name are two unrelated databases, so switching a URL from `mem:` to a file starts with an empty database; it does not save what the in-memory one held.

The program in the box below tries each form and is run twice. In both runs `mem:shop` loses its table when the connection closes (SQLState 42S04, table not found) and keeps it while a second connection holds it open, `mem:kept` keeps its table, and the unnamed database is private to its connection. Only the file database survives into the second run, where its `INSERT` fails with SQLState 23505, a duplicate primary key, because row 101 is still there.

<details><summary>Full program and output</summary>

```java title="H2Urls.java"
import java.nio.file.Files;
import java.nio.file.Path;
import java.sql.Connection;
import java.sql.DriverManager;
import java.sql.ResultSet;
import java.sql.SQLException;
import java.sql.Statement;

public class H2Urls {
    static String addBook(String url) {
        try (Connection conn = DriverManager.getConnection(url, "sa", "");
             Statement st = conn.createStatement()) {
            st.executeUpdate("CREATE TABLE IF NOT EXISTS books (id INT PRIMARY KEY, title VARCHAR(80))");
            st.executeUpdate("INSERT INTO books VALUES (101, 'Dune')");
            return "insert ok";
        } catch (SQLException e) {
            return "insert failed (" + e.getSQLState() + ")";
        }
    }

    static String countBooks(String url) {
        try (Connection conn = DriverManager.getConnection(url, "sa", "");
             Statement st = conn.createStatement();
             ResultSet rs = st.executeQuery("SELECT COUNT(*) FROM books")) {
            rs.next();
            return rs.getInt(1) + " book(s)";
        } catch (SQLException e) {
            return "table missing (" + e.getSQLState() + ")";
        }
    }

    public static void main(String[] args) throws SQLException {
        String plain = "jdbc:h2:mem:shop";
        addBook(plain);
        System.out.println("mem:shop, reopened after close: " + countBooks(plain));

        try (Connection keeper = DriverManager.getConnection(plain, "sa", "")) {
            addBook(plain);
            System.out.println("mem:shop, while a connection stays open: " + countBooks(plain));
        }

        String kept = "jdbc:h2:mem:kept;DB_CLOSE_DELAY=-1";
        addBook(kept);
        System.out.println("mem:kept with DB_CLOSE_DELAY=-1, reopened: " + countBooks(kept));

        String unnamed = "jdbc:h2:mem:";
        addBook(unnamed);
        System.out.println("mem: (unnamed), second connection: " + countBooks(unnamed));

        String file = "jdbc:h2:./data/shop";
        String result = addBook(file);
        System.out.println("file ./data/shop: " + result + ", " + countBooks(file)
                + ", shop.mv.db exists: " + Files.exists(Path.of("data", "shop.mv.db")));
    }
}
```

```text id="urls-out"
run 1
mem:shop, reopened after close: table missing (42S04)
mem:shop, while a connection stays open: 1 book(s)
mem:kept with DB_CLOSE_DELAY=-1, reopened: 1 book(s)
mem: (unnamed), second connection: table missing (42S04)
file ./data/shop: insert ok, 1 book(s), shop.mv.db exists: true
run 2
mem:shop, reopened after close: table missing (42S04)
mem:shop, while a connection stays open: 1 book(s)
mem:kept with DB_CLOSE_DELAY=-1, reopened: 1 book(s)
mem: (unnamed), second connection: table missing (42S04)
file ./data/shop: insert failed (23505), 1 book(s), shop.mv.db exists: true
```

</details>

H2 can also run SQL each time a connection opens, with a URL setting such as `INIT=RUNSCRIPT FROM 'init.sql'`. The script runs on every connection, not only when the database is first created, so it must be safe to run again and again: `CREATE TABLE IF NOT EXISTS` instead of `CREATE TABLE`, and `MERGE INTO` instead of a plain `INSERT` for seed rows. The same applies to any program that creates its tables at startup against a file database, as the second run above shows.

<Quiz id="q2" />

## Running SQL with Statement {#statement}

A `Statement` sends a complete SQL string to the database. It has three methods for running it, and the right one depends on what the SQL returns.

- `executeUpdate(sql)` is for `INSERT`, `UPDATE`, `DELETE` and DDL such as `CREATE TABLE`. It returns the number of rows changed, which is 0 for DDL.
- `executeQuery(sql)` is for `SELECT`. It returns a `ResultSet` and throws an `SQLException` if the SQL does not produce one.
- `execute(sql)` runs anything and returns `true` if the first result is a result set; you then fetch it with `getResultSet()` or read `getUpdateCount()`. Tools that run SQL typed by a user need it; application code rarely does.

The program below creates a table of library books, adds three rows, gives one more copy to every book that has fewer than three, and lists the table.

```java title="FirstQuery.java"
import java.sql.Connection;
import java.sql.DriverManager;
import java.sql.ResultSet;
import java.sql.SQLException;
import java.sql.Statement;

public class FirstQuery {
    public static void main(String[] args) throws SQLException {
        try (Connection conn = DriverManager.getConnection("jdbc:h2:mem:library", "sa", "");
             Statement st = conn.createStatement()) {
            int created = st.executeUpdate(
                    "CREATE TABLE books (id INT PRIMARY KEY, title VARCHAR(80), copies INT)");
            int inserted = st.executeUpdate("INSERT INTO books VALUES "
                    + "(101, 'Dune', 3), (102, 'Emma', 2), (103, 'Ulysses', 0)");
            int updated = st.executeUpdate("UPDATE books SET copies = copies + 1 WHERE copies < 3");
            System.out.println("create " + created + ", insert " + inserted + ", update " + updated);
            try (ResultSet rs = st.executeQuery("SELECT id, title, copies FROM books ORDER BY id")) {
                while (rs.next()) {
                    System.out.println(rs.getInt("id") + " " + rs.getString("title")
                            + ", copies " + rs.getInt("copies"));
                }
            }
        }
    }
}
```

```text output-of="first"
create 0, insert 3, update 2
101 Dune, copies 3
102 Emma, copies 3
103 Ulysses, copies 1
```

The `CREATE TABLE` returned 0 and the `INSERT` returned 3, one for each row. The `UPDATE` returned 2, because only Emma (2 copies) and Ulysses (0 copies) matched `copies < 3`; Dune already had 3. The update count is how a program learns whether an `UPDATE ... WHERE id = ?` found its row at all: a count of 0 means no row had that id. Rows come back in an order only when the query says `ORDER BY`; without it, the database may return them in any order.

> [!DEEPER] Going deeper
> `CREATE TABLE IF NOT EXISTS` is not part of the SQL standard, and support arrived at different times. H2 and MySQL have long accepted it. PostgreSQL added it for tables in version 9.1 and for sequences in version 9.5. Oracle Database had no such clause until Oracle Database 23ai, which accepts `IF NOT EXISTS` and `IF EXISTS` on `CREATE` and `DROP`; older Oracle versions need a check against the data dictionary or a caught error. Schema changes in real projects are usually run by a migration tool such as Flyway or Liquibase, which records which scripts have already been applied.

<Quiz id="q3" />

## Closing connections, statements and result sets {#closing}

A connection holds a database session, often a network socket and memory on the server; a statement and a result set can hold a server-side cursor and locks. All three must be closed even when something fails. Since Java 7, `Connection`, `Statement` and `ResultSet` implement `AutoCloseable`, so the natural tool is the [try-with-resources statement](/java-exception-handling#try-with-resources): resources declared in its parentheses are closed when the block ends, in the reverse order of declaration, and an exception from `close()` is attached to the main exception as a suppressed one. `FirstQuery` declares the connection and the statement in one `try` and the result set in a nested one.

Code that calls `close()` by hand at the end of the `try` block leaks every resource whenever a statement in between throws, because the `close()` calls are skipped. A subtler leak is a statement that is never stored in a variable, as in `createStatement().executeUpdate(sql)`. Nothing ever closes it, so it stays open as long as the connection does, and with a connection pool that can be the lifetime of the application.

JDBC also closes some objects for you. Closing a statement closes its current result set, and so does running another query on the same statement. Closing a connection releases all of its statements; using one afterwards throws an `SQLException`. These rules are a safety net, and code is clearer when each object has its own try-with-resources.

<details><summary>Full program and output: what closing closes</summary>

```java title="Closing.java"
import java.sql.Connection;
import java.sql.DriverManager;
import java.sql.ResultSet;
import java.sql.SQLException;
import java.sql.Statement;

public class Closing {
    public static void main(String[] args) throws SQLException {
        Connection outside;
        Statement statement;
        ResultSet result;
        try (Connection conn = DriverManager.getConnection("jdbc:h2:mem:library", "sa", "");
             Statement st = conn.createStatement();
             ResultSet rs = st.executeQuery("SELECT 1")) {
            outside = conn;
            statement = st;
            result = rs;
            System.out.println("inside: closed " + rs.isClosed() + ", " + st.isClosed() + ", " + conn.isClosed());
        }
        System.out.println("after: closed " + result.isClosed() + ", " + statement.isClosed() + ", " + outside.isClosed());

        try (Connection conn = DriverManager.getConnection("jdbc:h2:mem:library", "sa", "")) {
            Statement st = conn.createStatement();
            ResultSet rs = st.executeQuery("SELECT 1");
            st.close();
            System.out.println("closing the statement closed its result set: " + rs.isClosed());
            Statement other = conn.createStatement();
            conn.close();
            try {
                other.executeQuery("SELECT 1");
            } catch (SQLException e) {
                System.out.println("using a statement of a closed connection: SQLState " + e.getSQLState());
            }
        }
    }
}
```

```text id="closing-out"
inside: closed false, false, false
after: closed true, true, true
closing the statement closed its result set: true
using a statement of a closed connection: SQLState 90007
```

</details>

## Reading rows with ResultSet {#resultset}

A `ResultSet` is a cursor over the rows of a query result. It starts before the first row, so a program must call `next()` before it can read anything. Each call to `next()` moves to the following row and returns `true`, or returns `false` once the cursor has moved past the last row. The loop `while (rs.next()) { ... }` therefore visits every row exactly once, and it also handles an empty result, for which the first `next()` already returns `false`.

![A result set with three rows drawn as a table with columns numbered 1, 2 and 3: id, title and copies. Row 1 is 101, Dune, 3; row 2 is 102, Emma, NULL; row 3 is 103, Ulysses, 0. An arrow on the left marks the cursor positions: before the first row at the start, then rows 1, 2 and 3 after each call to next, then after the last row, where next returns false. For row 2, getInt(3) returns 0 and wasNull returns true.](figures/cursor.svg)

*Figure 2. The cursor starts before the first row and moves one row per call to `next()`. Columns are numbered from 1, and a SQL NULL read with `getInt` comes back as 0.*

On the current row, a getter such as `getInt`, `getString`, `getBigDecimal` or `getObject` reads one column. A column can be named by its label, as in `getInt("copies")`, or by its position, and positions start at 1: in `SELECT id, title, copies`, `getInt(1)` is the id and `getInt(0)` throws an `SQLException`. Labels are matched without regard to case and survive a change in the column order of the query; positions are handy for an expression such as `COUNT(*)` that has no simple name.

SQL has `NULL` for a missing value, and a Java `int` cannot hold null. So `getInt`, `getLong` and `getDouble` return 0 for a SQL `NULL`, which looks exactly like a real 0. To tell them apart, call `wasNull()` immediately after the getter, or read the column with `getObject("copies", Integer.class)`, which returns `null`. The program in the box below has a book whose copies are `NULL` and another with 0 copies. For both, `getInt(3)` returned 0, and only `wasNull()` told them apart. It also shows three mistakes failing with an `SQLException`: reading a column after `next()` has returned `false`, asking for column 0, and calling `previous()` on an ordinary result set.

<details><summary>Full program and output: the cursor, column numbers and NULL</summary>

```java title="Cursor.java"
import java.sql.Connection;
import java.sql.DriverManager;
import java.sql.ResultSet;
import java.sql.SQLException;
import java.sql.Statement;

public class Cursor {
    public static void main(String[] args) throws SQLException {
        try (Connection conn = DriverManager.getConnection("jdbc:h2:mem:library", "sa", "");
             Statement st = conn.createStatement()) {
            st.executeUpdate("CREATE TABLE books (id INT PRIMARY KEY, title VARCHAR(80), copies INT)");
            st.executeUpdate("INSERT INTO books VALUES (101, 'Dune', 3), (102, 'Emma', NULL), (103, 'Ulysses', 0)");
            try (ResultSet rs = st.executeQuery("SELECT id, title, copies FROM books ORDER BY id")) {
                System.out.println("before the first row: " + rs.isBeforeFirst());
                while (rs.next()) {
                    int copies = rs.getInt(3);
                    boolean missing = rs.wasNull();
                    System.out.println("row " + rs.getRow() + ": id " + rs.getInt(1) + ", " + rs.getString(2)
                            + ", getInt(3) = " + copies + ", wasNull() = " + missing);
                }
                System.out.println("after the last row: " + rs.isAfterLast());
                try {
                    rs.getInt(1);
                } catch (SQLException e) {
                    System.out.println("reading after the last row: " + e.getSQLState());
                }
            }
            try (ResultSet rs = st.executeQuery("SELECT id FROM books ORDER BY id")) {
                rs.next();
                try {
                    rs.getInt(0);
                } catch (SQLException e) {
                    System.out.println("getInt(0): " + e.getSQLState());
                }
                try {
                    rs.previous();
                } catch (SQLException e) {
                    System.out.println("previous() on a forward-only result: " + e.getSQLState());
                }
            }
        }
    }
}
```

```text id="cursor-out"
before the first row: true
row 1: id 101, Dune, getInt(3) = 3, wasNull() = false
row 2: id 102, Emma, getInt(3) = 0, wasNull() = true
row 3: id 103, Ulysses, getInt(3) = 0, wasNull() = false
after the last row: true
reading after the last row: 02000
getInt(0): 90008
previous() on a forward-only result: 90128
```

</details>

<Quiz id="q4" />

### Scrollable and updatable result sets {#scrollable}

By default a result set is `TYPE_FORWARD_ONLY` and `CONCUR_READ_ONLY`: the cursor moves only forward, one row at a time, and the rows cannot be changed through it. This is the cheapest kind, because a driver can stream rows from the server and forget each one after it is read. Two arguments to `createStatement` (or `prepareStatement`) ask for more.

- The **type** is one of `TYPE_FORWARD_ONLY`, `TYPE_SCROLL_INSENSITIVE` and `TYPE_SCROLL_SENSITIVE`. Both scrollable types allow `previous()`, `first()`, `last()`, `absolute(n)`, `relative(n)`, `beforeFirst()` and `afterLast()`. An insensitive result set is a snapshot that does not show changes others make after the query ran; a sensitive one may show them.
- The **concurrency** is `CONCUR_READ_ONLY` or `CONCUR_UPDATABLE`. On an updatable result set, `updateInt("copies", 5)` followed by `updateRow()` writes the change to the table, `deleteRow()` deletes the current row, and `moveToInsertRow()`, the setters and `insertRow()` add a row.

Support varies between drivers. An updatable result set usually requires a query on a single table that selects its primary key, and a driver that cannot provide the requested type may quietly give a weaker one and record an `SQLWarning`, so check `rs.getType()` and `rs.getConcurrency()` when it matters. In the program below, H2 scrolled freely over the three books and wrote 5 copies for Ulysses through the result set, which a fresh query then confirmed. Most applications use neither feature.

<details><summary>Full program and output: scrolling and updating</summary>

```java title="Scroll.java"
import java.sql.Connection;
import java.sql.DriverManager;
import java.sql.ResultSet;
import java.sql.SQLException;
import java.sql.Statement;

public class Scroll {
    public static void main(String[] args) throws SQLException {
        try (Connection conn = DriverManager.getConnection("jdbc:h2:mem:library", "sa", "");
             Statement setup = conn.createStatement()) {
            setup.executeUpdate("CREATE TABLE books (id INT PRIMARY KEY, title VARCHAR(80), copies INT)");
            setup.executeUpdate("INSERT INTO books VALUES (101, 'Dune', 3), (102, 'Emma', 2), (103, 'Ulysses', 0)");
            try (Statement st = conn.createStatement(ResultSet.TYPE_SCROLL_INSENSITIVE,
                                                     ResultSet.CONCUR_UPDATABLE);
                 ResultSet rs = st.executeQuery("SELECT id, title, copies FROM books ORDER BY id")) {
                rs.last();
                System.out.println("last(): row " + rs.getRow() + ", " + rs.getString("title"));
                rs.absolute(2);
                System.out.println("absolute(2): " + rs.getString("title"));
                rs.previous();
                System.out.println("previous(): " + rs.getString("title"));
                rs.absolute(3);
                rs.updateInt("copies", 5);
                rs.updateRow();
                rs.beforeFirst();
                rs.next();
                System.out.println("beforeFirst() then next(): " + rs.getString("title"));
            }
            try (ResultSet rs = setup.executeQuery("SELECT copies FROM books WHERE id = 103")) {
                rs.next();
                System.out.println("Ulysses in the table now: " + rs.getInt(1) + " copies");
            }
        }
    }
}
```

```text id="scroll-out"
last(): row 3, Ulysses
absolute(2): Emma
previous(): Dune
beforeFirst() then next(): Dune
Ulysses in the table now: 5 copies
```

</details>

## PreparedStatement and SQL injection {#prepared}

Programs rarely run fixed SQL. A search form sends a title, and the program has to put that text into a query. The tempting way is to build the SQL string by concatenation. The input then becomes part of the SQL text, and the database cannot tell which characters came from the programmer and which from the user, so an input that contains a quote can end the string literal early and add SQL of its own. This attack is called **SQL injection**, and it has long been one of the most common security holes in web applications.

A `PreparedStatement` separates the two. Its SQL text is fixed when it is created and marks each value with a `?`. The values are bound afterwards with setters such as `setString(1, title)` and `setInt(2, id)`, numbered from 1 like result set columns, and the driver sends them as data. Whatever the value contains, it is compared as a whole string and never parsed as SQL.

The program below looks up titles both ways. The two methods differ only in how the title reaches the database.

```java id="injection-key"
    // UNSAFE: the input becomes part of the SQL text
    static int findByConcatenation(Connection conn, String title) throws SQLException {
        String sql = "SELECT id FROM books WHERE title = '" + title + "'";
        System.out.println("  SQL: " + sql);
        try (Statement st = conn.createStatement();
             ResultSet rs = st.executeQuery(sql)) {
            return countRows(rs);
        }
    }

    // SAFE: the SQL text is fixed and the input travels as a parameter value
    static int findByParameter(Connection conn, String title) throws SQLException {
        try (PreparedStatement ps = conn.prepareStatement("SELECT id FROM books WHERE title = ?")) {
            ps.setString(1, title);
            try (ResultSet rs = ps.executeQuery()) {
                return countRows(rs);
            }
        }
    }
```

The table holds three books, Dune, Emma and Ender's Game, and the program tries three inputs.

```text output-of="injection"
input: Dune
  SQL: SELECT id FROM books WHERE title = 'Dune'
  concatenation finds 1 row(s)
  parameter finds 1 row(s)
input: x' OR '1'='1
  SQL: SELECT id FROM books WHERE title = 'x' OR '1'='1'
  concatenation finds 3 row(s)
  parameter finds 0 row(s)
input: Ender's Game
  SQL: SELECT id FROM books WHERE title = 'Ender's Game'
  concatenation fails: SQLState 42000
  parameter finds 1 row(s)
```

<details><summary>Full program</summary>

```java title="Injection.java"
import java.sql.Connection;
import java.sql.DriverManager;
import java.sql.PreparedStatement;
import java.sql.ResultSet;
import java.sql.SQLException;
import java.sql.Statement;

public class Injection {
    static int countRows(ResultSet rs) throws SQLException {
        int rows = 0;
        while (rs.next()) {
            rows++;
        }
        return rows;
    }

    // UNSAFE: the input becomes part of the SQL text
    static int findByConcatenation(Connection conn, String title) throws SQLException {
        String sql = "SELECT id FROM books WHERE title = '" + title + "'";
        System.out.println("  SQL: " + sql);
        try (Statement st = conn.createStatement();
             ResultSet rs = st.executeQuery(sql)) {
            return countRows(rs);
        }
    }

    // SAFE: the SQL text is fixed and the input travels as a parameter value
    static int findByParameter(Connection conn, String title) throws SQLException {
        try (PreparedStatement ps = conn.prepareStatement("SELECT id FROM books WHERE title = ?")) {
            ps.setString(1, title);
            try (ResultSet rs = ps.executeQuery()) {
                return countRows(rs);
            }
        }
    }

    public static void main(String[] args) throws SQLException {
        try (Connection conn = DriverManager.getConnection("jdbc:h2:mem:library", "sa", "");
             Statement st = conn.createStatement()) {
            st.executeUpdate("CREATE TABLE books (id INT PRIMARY KEY, title VARCHAR(80))");
            st.executeUpdate("INSERT INTO books VALUES (101, 'Dune'), (102, 'Emma'), (103, 'Ender''s Game')");
            String[] inputs = {"Dune", "x' OR '1'='1", "Ender's Game"};
            for (String input : inputs) {
                System.out.println("input: " + input);
                try {
                    System.out.println("  concatenation finds " + findByConcatenation(conn, input) + " row(s)");
                } catch (SQLException e) {
                    System.out.println("  concatenation fails: SQLState " + e.getSQLState());
                }
                System.out.println("  parameter finds " + findByParameter(conn, input) + " row(s)");
            }
        }
    }
}
```

</details>

For an ordinary title the two methods agree. The second input is the classic attack. Its first quote closes the string literal, and the rest adds `OR '1'='1'`, a condition that is true for every row, so the concatenated query returns all 3 books. The same trick in a login query skips the password check, and a `UNION SELECT` can read other tables. The prepared statement looked for a book whose title is literally `x' OR '1'='1` and found none. The third input is honest: the apostrophe in "Ender's Game" breaks the concatenated SQL with a syntax error (SQLState 42000), while the prepared statement finds the book. Concatenation is a correctness bug as well as a security hole.

![Two panels. Left, concatenation: the SQL template with a gap, the user input x' OR '1'='1 poured into the gap, and the resulting text that the database parses, in which OR '1'='1' has become code and matches all 3 rows. Right, a prepared statement: the fixed SQL text with a question mark goes to the database separately from the value x' OR '1'='1, which is compared as one string and matches 0 rows.](figures/injection.svg)

*Figure 3. With concatenation the input becomes part of the SQL code. With a prepared statement the SQL text is fixed and the input stays a value.*

Placeholders stand only for values. A table name, a column name or the `ASC`/`DESC` of an `ORDER BY` cannot be a `?`, because they change the structure of the query. When such a part must vary, choose it from a fixed list in your code, for example a `switch` from the user's choice to one of a few known column names, and never paste the user's text in. A value used with `LIKE` can be a parameter too, as in `setString(1, "%" + term + "%")`; the `%` and `_` that a user types then act as wildcards, which is harmless but may need escaping if the search must be exact.

> [!DEEPER] Going deeper
> Whether a prepared statement is "precompiled" depends on the driver. H2 parses the SQL once when the `PreparedStatement` is created and reuses the parsed form for every execution. PostgreSQL's driver at first sends each execution with its parameters as a one-off, and switches to a named server-side prepared statement from the fifth execution of the same `PreparedStatement` object onward (the `prepareThreshold` setting, default 5). MySQL Connector/J by default does not prepare on the server at all (`useServerPrepStmts=false`): it substitutes the parameters into the SQL on the client, escaping them according to the connection's character set. In every case the protection against injection comes from the driver handling values and SQL text separately, which is why escaping input by hand is a poor substitute. Stored procedures and ORMs are safe only as long as they too pass user input as parameters.

<Quiz id="q5" />

## Batch updates {#batch}

Every `executeUpdate` is a round trip: the driver sends one statement and waits for the reply. With a database across a network, a thousand single-row inserts cost a thousand round trips. A **batch** collects many sets of parameters and sends them together. For each row you call the setters and then `addBatch()`; after the loop, `executeBatch()` runs them all and returns an `int[]` with one update count per entry. The loop at the heart of the program in the box below:

```java id="batch-key"
            for (int i = 0; i < ids.length; i++) {
                ps.setInt(1, ids[i]);
                ps.setString(2, titles[i]);
                ps.addBatch();
            }
            return ps.executeBatch();
```

The first batch inserts four books and returns the counts [1, 1, 1, 1]. The second batch has three rows, and the middle one reuses id 102, which already exists. The driver throws a `BatchUpdateException`, a subclass of `SQLException`, and its `getUpdateCounts()` tells which entries worked: [1, -3, 1], where -3 is the constant `Statement.EXECUTE_FAILED`. H2 went on after the failure and inserted the other two rows, so the table briefly held 6 books. Some drivers stop at the first failure instead, and then the array is shorter than the batch. A driver may also return `Statement.SUCCESS_NO_INFO` (-2) for an entry that succeeded without a known count.

Because the program had turned autocommit off, as the next section explains, `rollback()` removed the two rows and the table was back to 4 books. Inside a transaction a batch can be made all or nothing in this way, and it is also faster, since the database does not commit after each row. Batches also work with a plain `Statement`, through `addBatch(sql)`.

<details><summary>Full program and output</summary>

```java title="Batch.java"
import java.sql.BatchUpdateException;
import java.sql.Connection;
import java.sql.DriverManager;
import java.sql.PreparedStatement;
import java.sql.ResultSet;
import java.sql.SQLException;
import java.sql.Statement;
import java.util.Arrays;

public class Batch {
    static int[] insertAll(Connection conn, int[] ids, String[] titles) throws SQLException {
        String sql = "INSERT INTO books (id, title) VALUES (?, ?)";
        try (PreparedStatement ps = conn.prepareStatement(sql)) {
            for (int i = 0; i < ids.length; i++) {
                ps.setInt(1, ids[i]);
                ps.setString(2, titles[i]);
                ps.addBatch();
            }
            return ps.executeBatch();
        }
    }

    static int countBooks(Connection conn) throws SQLException {
        try (Statement st = conn.createStatement();
             ResultSet rs = st.executeQuery("SELECT COUNT(*) FROM books")) {
            rs.next();
            return rs.getInt(1);
        }
    }

    public static void main(String[] args) throws SQLException {
        try (Connection conn = DriverManager.getConnection("jdbc:h2:mem:library", "sa", "");
             Statement st = conn.createStatement()) {
            st.executeUpdate("CREATE TABLE books (id INT PRIMARY KEY, title VARCHAR(80))");
            conn.setAutoCommit(false);

            int[] counts = insertAll(conn, new int[] {101, 102, 103, 104},
                    new String[] {"Dune", "Emma", "Ulysses", "Beloved"});
            conn.commit();
            System.out.println("first batch: " + Arrays.toString(counts) + ", books: " + countBooks(conn));

            try {
                insertAll(conn, new int[] {105, 102, 106}, new String[] {"Hamlet", "Emma again", "Walden"});
                conn.commit();
            } catch (BatchUpdateException e) {
                System.out.println("second batch failed: " + Arrays.toString(e.getUpdateCounts())
                        + ", SQLState " + e.getSQLState());
                System.out.println("books before rollback: " + countBooks(conn));
                conn.rollback();
            }
            System.out.println("books after rollback: " + countBooks(conn));
            System.out.println("SUCCESS_NO_INFO = " + Statement.SUCCESS_NO_INFO
                    + ", EXECUTE_FAILED = " + Statement.EXECUTE_FAILED);
        }
    }
}
```

```text id="batch-out"
first batch: [1, 1, 1, 1], books: 4
second batch failed: [1, -3, 1], SQLState 23505
books before rollback: 6
books after rollback: 4
SUCCESS_NO_INFO = -2, EXECUTE_FAILED = -3
```

</details>

## Transactions {#transactions}

A **transaction** is a group of statements that the database treats as one unit: either all of their changes become permanent, or none do. The classic example is a transfer between two accounts. Money must leave one account and arrive in the other; a failure halfway must not create or destroy money.

A new JDBC connection is in **autocommit** mode: each statement is its own transaction and is committed as soon as it completes. To group statements, call `conn.setAutoCommit(false)`. From then on, the changes of every statement stay provisional until `conn.commit()` makes them permanent, or `conn.rollback()` undoes everything since the last commit. The usual shape is a `try` block that ends with `commit()` and a `catch` that calls `rollback()` and rethrows:

```java id="transfer-key"
    static void transfer(Connection conn, int from, int to, int amount) throws SQLException {
        conn.setAutoCommit(false);
        try {
            move(conn, from, to, amount);
            conn.commit();
        } catch (SQLException e) {
            conn.rollback();
            throw e;
        } finally {
            conn.setAutoCommit(true);
        }
    }
```

Here `move` runs two `UPDATE` statements: it first credits the receiving account and then debits the paying one. The table has a constraint `CHECK (balance >= 0)`, so a debit larger than the balance fails. Asha starts with 500 and Ravi with 200. The program moves 300, which succeeds, and then tries to move 400 twice: once by calling `move` directly in autocommit mode, and once, after restoring Ravi's balance, through `transfer`.

```text id="transfer-out"
autocommit at start: true
start: asha 500 ravi 200, total 700
after moving 300: asha 200 ravi 500, total 700
move 400 in autocommit mode failed: SQLState 23513
autocommit: asha 200 ravi 900, total 1100
transfer 400 in a transaction failed: SQLState 23513
transaction: asha 200 ravi 500, total 700
```

In autocommit mode the credit of 400 to Ravi was committed the moment it ran. The debit then failed on the check constraint (SQLState 23513), but nothing could undo the credit, so the bank now holds 1100 where it held 700. Inside the transaction the same failure led to `rollback()`, which also undid the credit, and the total stayed 700.

![Two timelines, one above the other, both starting with asha 200 and ravi 500. Top, autocommit: the credit of 400 to ravi is committed at once (ravi 900), the debit of 400 from asha fails the CHECK constraint, and the final state is asha 200, ravi 900, total 1100. Bottom, a transaction: the credit is provisional, the debit fails, rollback undoes the credit, and the final state is asha 200, ravi 500, total 700.](figures/transaction.svg)

*Figure 4. The same failing transfer with and without a transaction.*

<details><summary>Full program</summary>

```java title="Transfer.java"
import java.sql.Connection;
import java.sql.DriverManager;
import java.sql.PreparedStatement;
import java.sql.ResultSet;
import java.sql.SQLException;
import java.sql.Statement;

public class Transfer {
    static void move(Connection conn, int from, int to, int amount) throws SQLException {
        try (PreparedStatement credit = conn.prepareStatement(
                     "UPDATE accounts SET balance = balance + ? WHERE id = ?");
             PreparedStatement debit = conn.prepareStatement(
                     "UPDATE accounts SET balance = balance - ? WHERE id = ?")) {
            credit.setInt(1, amount);
            credit.setInt(2, to);
            credit.executeUpdate();
            debit.setInt(1, amount);
            debit.setInt(2, from);
            debit.executeUpdate();
        }
    }

    static void transfer(Connection conn, int from, int to, int amount) throws SQLException {
        conn.setAutoCommit(false);
        try {
            move(conn, from, to, amount);
            conn.commit();
        } catch (SQLException e) {
            conn.rollback();
            throw e;
        } finally {
            conn.setAutoCommit(true);
        }
    }

    static void show(Connection conn, String label) throws SQLException {
        try (Statement st = conn.createStatement();
             ResultSet rs = st.executeQuery("SELECT owner, balance FROM accounts ORDER BY id")) {
            StringBuilder line = new StringBuilder(label + ":");
            int total = 0;
            while (rs.next()) {
                line.append(" ").append(rs.getString(1)).append(" ").append(rs.getInt(2));
                total += rs.getInt(2);
            }
            System.out.println(line + ", total " + total);
        }
    }

    public static void main(String[] args) throws SQLException {
        try (Connection conn = DriverManager.getConnection("jdbc:h2:mem:bank", "sa", "");
             Statement st = conn.createStatement()) {
            st.executeUpdate("CREATE TABLE accounts (id INT PRIMARY KEY, owner VARCHAR(20), "
                    + "balance INT CHECK (balance >= 0))");
            st.executeUpdate("INSERT INTO accounts VALUES (1, 'asha', 500), (2, 'ravi', 200)");
            System.out.println("autocommit at start: " + conn.getAutoCommit());
            show(conn, "start");
            transfer(conn, 1, 2, 300);
            show(conn, "after moving 300");

            try {
                move(conn, 1, 2, 400);
            } catch (SQLException e) {
                System.out.println("move 400 in autocommit mode failed: SQLState " + e.getSQLState());
            }
            show(conn, "autocommit");

            st.executeUpdate("UPDATE accounts SET balance = 500 WHERE id = 2");
            try {
                transfer(conn, 1, 2, 400);
            } catch (SQLException e) {
                System.out.println("transfer 400 in a transaction failed: SQLState " + e.getSQLState());
            }
            show(conn, "transaction");
            System.out.println("isolation is READ_COMMITTED: "
                    + (conn.getTransactionIsolation() == Connection.TRANSACTION_READ_COMMITTED));
        }
    }
}
```

The program prints one more line, `isolation is READ_COMMITTED: true`, which is H2's default isolation level.

</details>

Three details matter in practice. The `finally` block restores autocommit, because a connection may be reused (from a pool, for example) by code that expects the default. A transaction belongs to the connection, so every statement that should be part of it must run on that same connection. And closing a connection while a transaction is still open is left to the driver by the JDBC specification: some roll back, some commit, so always end a transaction explicitly. For long jobs, `conn.setSavepoint()` marks a point inside a transaction that `rollback(savepoint)` can return to without undoing the earlier work.

Database transactions promise four properties, known as **ACID**.

| Property | Meaning | In the transfer |
|---|---|---|
| Atomicity | all of the transaction's changes happen, or none | the credit is undone when the debit fails |
| Consistency | each transaction takes the data from one valid state to another, respecting every constraint | no balance goes below 0 |
| Isolation | concurrent transactions do not see each other's half-finished work | another reader never sees Ravi's credit without Asha's debit |
| Durability | once committed, a change survives a crash | after `commit()`, the new balances survive a crash if the database is on disk (H2, for speed, may lose the last second of commits on a power failure) |

Isolation is a matter of degree. Full isolation makes concurrent transactions behave as if they ran one after another, which costs waiting or retries, so JDBC lets you choose a weaker level with `conn.setTransactionIsolation(...)`. The levels are defined by which anomalies they still allow. A **dirty read** sees another transaction's uncommitted change. A **non-repeatable read** reads the same row twice and gets different values because another transaction committed in between. A **phantom** is a row that appears when the same `WHERE` query runs again.

| Level (`Connection.TRANSACTION_...`) | Dirty read | Non-repeatable read | Phantom |
|---|---|---|---|
| `READ_UNCOMMITTED` | possible | possible | possible |
| `READ_COMMITTED` | prevented | possible | possible |
| `REPEATABLE_READ` | prevented | prevented | possible |
| `SERIALIZABLE` | prevented | prevented | prevented |

H2 uses `READ_COMMITTED` by default, as do PostgreSQL, Oracle and SQL Server, while MySQL's InnoDB engine defaults to `REPEATABLE_READ`. Real databases often prevent more than the table requires; PostgreSQL's `REPEATABLE_READ`, for example, also prevents phantoms.

<Quiz id="q6" />

<Quiz id="q7" />

## Generated keys {#generated-keys}

Many tables let the database number new rows, with a column declared `GENERATED BY DEFAULT AS IDENTITY` (`AUTO_INCREMENT` in MySQL). After an insert, the program usually needs the number the database chose, for example to insert child rows that refer to it. Pass `Statement.RETURN_GENERATED_KEYS` as the second argument of `prepareStatement`, or an array of the key column names, and after `executeUpdate` call `getGeneratedKeys()`. It returns a small `ResultSet` with one row per inserted row. In the program below the database numbered three loans 1, 2 and 3. Asking the table for `MAX(id)` afterwards would be wrong, because another connection may insert a row in between.

<details><summary>Full program and output</summary>

```java title="Loans.java"
import java.sql.Connection;
import java.sql.DriverManager;
import java.sql.PreparedStatement;
import java.sql.ResultSet;
import java.sql.SQLException;
import java.sql.Statement;

public class Loans {
    public static void main(String[] args) throws SQLException {
        try (Connection conn = DriverManager.getConnection("jdbc:h2:mem:library", "sa", "");
             Statement st = conn.createStatement()) {
            st.executeUpdate("CREATE TABLE loans (id INT GENERATED BY DEFAULT AS IDENTITY PRIMARY KEY, "
                    + "book_id INT NOT NULL, member VARCHAR(40) NOT NULL)");
            String sql = "INSERT INTO loans (book_id, member) VALUES (?, ?)";
            int[] books = {101, 102, 101};
            String[] members = {"asha", "ravi", "meera"};
            try (PreparedStatement ps = conn.prepareStatement(sql, Statement.RETURN_GENERATED_KEYS)) {
                for (int i = 0; i < books.length; i++) {
                    ps.setInt(1, books[i]);
                    ps.setString(2, members[i]);
                    ps.executeUpdate();
                    try (ResultSet keys = ps.getGeneratedKeys()) {
                        keys.next();
                        System.out.println("loan " + keys.getInt(1) + ": book " + books[i] + " to " + members[i]);
                    }
                }
            }
        }
    }
}
```

```text id="keys-out"
loan 1: book 101 to asha
loan 2: book 102 to ravi
loan 3: book 101 to meera
```

</details>

## SQLException {#sqlexception}

Almost every JDBC method declares `throws SQLException`, a checked exception. Besides its message, it carries two codes that a program can act on.

- `getSQLState()` returns a five-character code from the SQL standard (with X/Open extensions). The first two characters give the class of the error, and the codes are the same across databases for the common cases.
- `getErrorCode()` returns the vendor's own error number, which is more precise but differs from one database to another.

| SQLState class | Meaning | Seen in this chapter |
|---|---|---|
| 08 | connection exception | 08001, no suitable driver |
| 23 | integrity constraint violation | 23505 duplicate key, 23513 check constraint |
| 40 | transaction rollback | (40001 is a serialization failure, worth retrying) |
| 42 | syntax error or access rule violation | 42000 and 42001 syntax errors, 42S04 table not found |

Codes that start with other digits or letters are often vendor-specific; H2 uses its own 90xxx codes, such as 90008 for an invalid value. Since JDBC 4.0 there are also subclasses that let a `catch` clause tell kinds of failure apart: `SQLIntegrityConstraintViolationException` for class 23, `SQLSyntaxErrorException` for class 42, `SQLTransientException` for failures that may succeed if retried, such as a timeout or a deadlock victim, and `SQLRecoverableException` for failures after which the connection must be replaced.

A layer that wraps an `SQLException` should pass the original as the cause, as any [chained exception](/java-exception-handling#custom) does. In the program below, a method that records a loan catches the duplicate key and throws a new `SQLException` with its own message, the made-up SQLState `LOAN1` and the original as cause, so the caller still reaches SQLState 23505 through `getCause()`. Separately, `getNextException()` holds further exceptions that some drivers report from one call, and since `SQLException` implements `Iterable<Throwable>`, a `for` loop walks all of them. Warnings, such as a driver giving a weaker result set type, are not thrown; they wait in `getWarnings()`.

<details><summary>Full program and output</summary>

```java title="Errors.java"
import java.sql.Connection;
import java.sql.DriverManager;
import java.sql.PreparedStatement;
import java.sql.SQLException;
import java.sql.SQLIntegrityConstraintViolationException;
import java.sql.Statement;

public class Errors {
    static void describe(String what, SQLException e) {
        System.out.println(what + ": SQLState " + e.getSQLState() + ", error code " + e.getErrorCode()
                + ", integrity violation: " + (e instanceof SQLIntegrityConstraintViolationException));
    }

    static void addLoan(Connection conn, int id) throws SQLException {
        try (PreparedStatement ps = conn.prepareStatement("INSERT INTO loans VALUES (?, 101)")) {
            ps.setInt(1, id);
            ps.executeUpdate();
        } catch (SQLException e) {
            throw new SQLException("could not record loan " + id, "LOAN1", e);
        }
    }

    public static void main(String[] args) throws SQLException {
        try (Connection conn = DriverManager.getConnection("jdbc:h2:mem:library", "sa", "");
             Statement st = conn.createStatement()) {
            try {
                st.executeQuery("SELECT * FROM members");
            } catch (SQLException e) {
                describe("missing table", e);
            }
            try {
                st.executeQuery("SELEC id FROM books");
            } catch (SQLException e) {
                describe("syntax error", e);
            }
            st.executeUpdate("CREATE TABLE loans (id INT PRIMARY KEY, book_id INT)");
            addLoan(conn, 1);
            try {
                addLoan(conn, 1);
            } catch (SQLException e) {
                describe("wrapper", e);
                System.out.println("message: " + e.getMessage());
                SQLException cause = (SQLException) e.getCause();
                describe("cause", cause);
            }
        }
    }
}
```

```text id="errors-out"
missing table: SQLState 42S04, error code 42104, integrity violation: false
syntax error: SQLState 42001, error code 42001, integrity violation: false
wrapper: SQLState LOAN1, error code 0, integrity violation: false
message: could not record loan 1
cause: SQLState 23505, error code 23505, integrity violation: true
```

</details>

## DataSource and connection pools {#datasource}

`DriverManager.getConnection` opens a new physical connection on every call. With a database server that means a TCP connection, authentication and a new server process or thread, which can take far longer than the query itself.

The interface `javax.sql.DataSource` is the standard alternative: an object that produces connections, configured once with the URL, the credentials and other settings, while the rest of the code only calls `getConnection()`. That code does not care whether connections are new or reused, which is what makes pooling possible.

A **connection pool** is a `DataSource` that keeps a set of open physical connections and lends them out. `getConnection()` hands over an idle connection, or opens a new one if the pool is below its maximum, or waits when every connection is in use. Calling `close()` on a borrowed connection returns it to the pool instead of closing it. This is why the close rules matter even more with a pool: a connection that is never closed is never returned, and once the pool has lent out all of its connections, every further request waits and then fails.

H2 comes with a plain `DataSource` (`JdbcDataSource`) and a simple pool (`JdbcConnectionPool`). The program in the box below limits the pool to 2 connections with a wait of 1 second. With two connections borrowed, a third request failed with "Login timeout"; after both were closed the pool reported 0 active connections, and the next request was served at once.

<details><summary>Full program and output</summary>

```java title="Pool.java"
import java.sql.Connection;
import java.sql.SQLException;
import javax.sql.DataSource;
import org.h2.jdbcx.JdbcConnectionPool;
import org.h2.jdbcx.JdbcDataSource;

public class Pool {
    public static void main(String[] args) throws SQLException {
        JdbcDataSource h2 = new JdbcDataSource();
        h2.setURL("jdbc:h2:mem:library;DB_CLOSE_DELAY=-1");
        h2.setUser("sa");
        h2.setPassword("");
        DataSource plain = h2;
        try (Connection conn = plain.getConnection()) {
            System.out.println("plain DataSource gives a connection: " + conn.isValid(1));
        }

        JdbcConnectionPool pool = JdbcConnectionPool.create(h2);
        pool.setMaxConnections(2);
        pool.setLoginTimeout(1);
        DataSource pooled = pool;
        try (Connection first = pooled.getConnection();
             Connection second = pooled.getConnection()) {
            System.out.println("borrowed two, active: " + pool.getActiveConnections());
            try (Connection third = pooled.getConnection()) {
                System.out.println("borrowed a third");
            } catch (SQLException e) {
                System.out.println("third request: " + e.getMessage());
            }
        }
        System.out.println("after close, active: " + pool.getActiveConnections());
        try (Connection again = pooled.getConnection()) {
            System.out.println("borrowed again, active: " + pool.getActiveConnections());
        }
        pool.dispose();
    }
}
```

```text id="pool-out"
plain DataSource gives a connection: true
borrowed two, active: 2
third request: Login timeout
after close, active: 0
borrowed again, active: 1
```

</details>

In production the usual choice is **HikariCP**, a small and fast pool that Spring Boot uses by default. You give it the JDBC URL and credentials and a few limits: `maximumPoolSize` (10 by default) caps the number of physical connections, `connectionTimeout` (30 seconds by default) is how long a borrower waits before an exception, and `maxLifetime` retires connections before the database or a firewall drops them. A pool larger than the database can serve in parallel only moves the waiting from the pool to the database, so pools are usually kept small. In a Spring application the `DataSource` is built from configuration and handed to your code.

<Quiz id="q8" />

## Where JDBC leads next {#next}

Writing raw JDBC by hand repeats the same pattern for every query: borrow a connection, prepare a statement, bind parameters, loop over the result set, map columns to objects, close everything and translate exceptions. Spring's `JdbcTemplate` keeps the SQL but writes that pattern for you, and JPA with Hibernate generates the SQL from annotated classes. Both run on a `DataSource` and on the transactions described here, and the Spring Boot chapter on [Spring Data JPA](/spring-data-jpa) starts from that point.

**Exercise.** Extend `Transfer` so that `transfer` refuses an amount that is 0 or negative before it touches the database, and so that it detects a missing account: if either `UPDATE` changes 0 rows, the method should roll back and throw an exception that names the account. Test it with a transfer to account 3, which does not exist, and check that the total stays 700.
