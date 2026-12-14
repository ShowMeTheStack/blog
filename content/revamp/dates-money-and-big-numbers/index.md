---
title: "Dates, Money and Big Numbers: java.time, BigDecimal and BigInteger"
slug: "dates-money-and-big-numbers"
date: "2026-12-14"
updated: "2026-12-14"
description: "How Java represents calendar dates, moments in time, amounts of money and integers too large for a long: the java.time types, time zones and daylight saving, Duration and Period, formatting, BigDecimal with its scale and rounding modes, and BigInteger."
tags: [java, java-time, localdate, zoneddatetime, bigdecimal, biginteger, rounding, time-zones]
series: "Java"
series_order: 15
teaches: [legacy-date-calendar-problems, java-time-local-types, instant-and-zoned-time, duration-and-period, datetimeformatter, floating-point-money-bug, bigdecimal-for-money, bigdecimal-scale-and-rounding, biginteger-arithmetic]
mentions: [java-integer-division-and-remainder, overflow-detection-math-exact, recursion-in-java, ieee754-layout, equals-hashcode-contract, hashset-linkedhashset-treeset, java-time-immutable-design, why-immutability, string-immutability]
prerequisites: [basics-of-java-for-c-programmers, java-operators-and-expressions, java-control-flow-and-methods, java-object-methods, java-exception-handling, arrays-strings-and-stringbuilder-in-java]
merged_from: []
---

A library system has to answer questions such as these: a book borrowed on 20 January for two weeks is due on which day, and how many days late is it when it comes back on 10 February? What is the fine in rupees and paise, and how is a fine of ₹100.00 split between three members? Each question looks like simple arithmetic, and each goes wrong with the obvious tools. Months have different lengths, clocks jump forward and back once a year in many countries, a `double` cannot hold 0.1 exactly, and a `long` overflows at 21!.

The Java library has a type for each of these jobs. The `java.time` package handles dates, times and time zones, `BigDecimal` handles exact decimal amounts such as money, and `BigInteger` handles integers of any size. This chapter covers all three, along with the rules that interviewers like to probe: why money needs `BigDecimal` rather than `double`, why `equals` and `compareTo` disagree on `BigDecimal`, and how an `Instant` differs from a `LocalDateTime`.

The chapter uses exceptions from the [exceptions chapter](/java-exception-handling) and the `equals` and `hashCode` contract from the [chapter on Object's methods](/java-object-methods).

## What was wrong with Date and Calendar {#legacy}

Java 1.0 shipped `java.util.Date`, and Java 1.1 added `java.util.Calendar` to fix its shortcomings. Both are still in the library, and old code and old interview questions use them, so it helps to know why they were replaced.

- **Months count from 0.** January is month 0 and December is month 11, while days count from 1. The deprecated `Date` constructors also store the year minus 1900, so `new Date(125, 0, 1)` means 1 January 2025.
- **Out-of-range fields are accepted silently.** A `Calendar` is lenient by default: asking for 30 February rolls over into March instead of failing.
- **Both are mutable.** A `Date` has `setTime`, and a `Calendar` has `set` and `add`. An object that stores a `Date` and hands it out through a getter lets any caller change it.
- **The names mislead.** A `Date` holds no calendar date at all. It is a count of milliseconds since 1 January 1970 at midnight UTC, a moment in time, and its `toString` silently converts that moment to the JVM's default time zone.
- **SimpleDateFormat is not thread-safe.** It keeps the date it is working on in a field, so two threads sharing one formatter can produce or parse wrong dates, often without any exception.

The program below shows the first three problems. It asks a `Calendar` for "month 1, day 30" in 2025 and then changes a `Date` through a second reference.

```java title="LegacyDates.java"
import java.util.Calendar;
import java.util.Date;
import java.util.TimeZone;

public class LegacyDates {
    public static void main(String[] args) {
        Calendar cal = Calendar.getInstance(TimeZone.getTimeZone("UTC"));
        cal.clear();
        cal.set(2025, 1, 30);                    // month 1 means February
        System.out.println("month " + cal.get(Calendar.MONTH)
                + ", day " + cal.get(Calendar.DAY_OF_MONTH));

        Date due = cal.getTime();                // the loan's due date
        Date shown = due;                        // a second reference, not a copy
        shown.setTime(0);                        // someone "resets" the shown date
        System.out.println(due.getTime());       // the due date changed too
    }
}
```

The first line of output is `month 2, day 2`. February 2025 has 28 days, so day 30 of month 1 rolled over by 2 days into month 2, which is March. The second line is 0: `due` and `shown` refer to the same object, so the due date is now the start of 1970. A class that wants to protect a `Date` field has to copy it in the constructor and again in the getter, the defensive copies of the [Object chapter](/java-object-methods#copying).

Java 8 replaced both classes with the `java.time` package, whose design was co-led by Stephen Colebourne, the author of the Joda-Time library. Its types are immutable, its months run from 1 to 12, invalid dates throw an exception, and each kind of value has its own type. The rest of the date part of this chapter uses only `java.time`. Older libraries still pass `Date` objects around, so the two can be converted: `date.toInstant()` and `Date.from(instant)` go in each direction.

## LocalDate, LocalTime and LocalDateTime {#local-types}

Most dates in a program are dates on a wall calendar: a birthday, a due date, a holiday. They do not belong to a time zone, because a book due on 3 February is due on 3 February wherever the member is. `java.time` has three types for such values.

- `LocalDate` is a year, a month and a day, such as `2025-02-03`.
- `LocalTime` is a time of day, such as `18:30`, with nanosecond precision.
- `LocalDateTime` is both together, such as `2025-02-03T18:30`.

The word *local* means that the value carries no time zone, so it does not identify one moment on the global timeline: 18:30 on 3 February happens at different moments in Kolkata and in London. Figure 1 shows what each type holds, including the two types with a zone that the [next section](#zones) introduces.

![Five rows, one per type, with columns for date, time, offset and zone. LocalDate holds only a date, 2025-02-03. LocalTime holds only a time, 18:30. LocalDateTime holds a date and a time. ZonedDateTime holds the date 2025-03-30, the time 12:00, the offset +01:00 and the zone Europe/London. Instant holds none of these fields; it is one count, 1743249600 seconds since 1970-01-01T00:00Z.](figures/java-time-types.svg)

*Figure 1. What each java.time type stores. Only ZonedDateTime and Instant pin down one moment on the timeline.*

The program below computes a due date 14 days after a loan on 20 January 2025, the number of days late for a return on 10 February, and two traps.

```java title="DueDates.java"
import java.time.LocalDate;
import java.time.LocalDateTime;
import java.time.LocalTime;
import java.time.temporal.ChronoUnit;

public class DueDates {
    public static void main(String[] args) {
        LocalDate borrowed = LocalDate.of(2025, 1, 20);
        LocalDate due = borrowed.plusDays(14);
        System.out.println("due " + due + ", a " + due.getDayOfWeek());

        LocalDate returned = LocalDate.of(2025, 2, 10);
        long lateDays = ChronoUnit.DAYS.between(due, returned);
        System.out.println("late by " + lateDays + " days: " + returned.isAfter(due));

        borrowed.plusDays(7);                    // result thrown away
        System.out.println("borrowed is still " + borrowed);

        LocalDate endOfJanuary = LocalDate.of(2025, 1, 31);
        System.out.println(endOfJanuary.plusMonths(1) + " " + endOfJanuary.plusMonths(13));

        LocalDateTime deskCloses = LocalDateTime.of(due, LocalTime.of(18, 30));
        System.out.println(deskCloses + ", one hour later " + deskCloses.plusHours(1).toLocalTime());
    }
}
```

```text output-of="DueDates"
due 2025-02-03, a MONDAY
late by 7 days: true
borrowed is still 2025-01-20
2025-02-28 2026-02-28
2025-02-03T18:30, one hour later 19:30
```

Line by line:

- `LocalDate.of(2025, 1, 20)` means 20 January: the month is 1. Adding 14 days crosses the end of January correctly, since January has 31 days: $20 + 14 = 34$ and $34 - 31 = 3$, so the book is due on 3 February. `getDayOfWeek` returns the [enum](/java-enums) constant `MONDAY`. `LocalDate.of(2025, 2, 30)` would throw a `DateTimeException` instead of rolling over.
- `ChronoUnit.DAYS.between(a, b)` counts whole days from `a` to `b`, and is negative when `b` is earlier. From 3 to 10 February is 7 days. `isBefore`, `isAfter` and `isEqual` compare two dates.
- `borrowed.plusDays(7)` does not change `borrowed`. Every `java.time` object is immutable, so each "change" returns a new object, and a call whose result is ignored does nothing. This is the same rule as for `String`, and the bug is easy to miss in a code review. The design reasons are the subject of [immutability in Java](/immutability-in-java#java-time).
- `plusMonths(1)` on 31 January gives 28 February. When the day does not exist in the target month, `java.time` uses the last valid day of that month. The same rule makes `plusMonths(13)` land on 28 February 2026.
- `LocalDateTime.of(date, time)` joins a date and a time, and `toLocalTime()` takes the time back out.

Because of this clamping, adding months in two steps can give a different date from adding them in one step. Adding one month twice to 31 January gives 28 February and then 28 March, while adding two months at once gives 31 March. A loan of two months should therefore be computed as `plusMonths(2)` on the original date, which gives 31 March.

<Quiz id="q1" />

## Instants, time zones and daylight saving {#zones}

Some values are moments: the instant a payment was made, when a book was returned, when an online renewal expires. For these the program needs a value that means the same moment everywhere.

An **Instant** is a point on the global timeline, stored as seconds and nanoseconds since the **epoch**, `1970-01-01T00:00:00Z`. The `Z` means UTC, the time standard with no offset. An `Instant` has no year or month of its own, because those depend on where you look at it.

A **ZoneId** names a region with its rules, such as `Asia/Kolkata` or `Europe/London`. A zone's rules give the **offset** from UTC at every moment. India uses `+05:30` all year. The United Kingdom uses `+00:00` (GMT) in winter and `+01:00` (British Summer Time) in summer. In 2025 its clocks went forward on 30 March at 01:00 GMT, jumping straight to 02:00, and went back on 26 October at 02:00 BST, returning to 01:00.

A **ZonedDateTime** is a `LocalDateTime` plus a zone and the offset in force, so it names one moment and also says how the clocks in that zone show it. Store moments as `Instant` (or as `OffsetDateTime` when a database column wants an offset), and convert to a `ZonedDateTime` when you need to show a time to a person or do calendar arithmetic in their zone. Prefer region names such as `Europe/London` over fixed offsets such as `+01:00`, because only the region knows when the offset changes.

The program below takes one renewal deadline, the instant 12:00 UTC on Saturday 29 March 2025, and looks at it from both zones. It then crosses the London clock change.

```java title="Zones.java"
import java.time.*;

public class Zones {
    public static void main(String[] args) {
        ZoneId kolkata = ZoneId.of("Asia/Kolkata");
        ZoneId london = ZoneId.of("Europe/London");

        Instant renewed = Instant.parse("2025-03-29T12:00:00Z");
        System.out.println(renewed.getEpochSecond());
        System.out.println(renewed.atZone(kolkata));
        ZonedDateTime inLondon = renewed.atZone(london);
        System.out.println(inLondon);

        LocalDateTime missing = LocalDateTime.of(2025, 3, 30, 1, 30);
        System.out.println(missing.atZone(london));               // 01:30 never happened

        ZonedDateTime nextDay = inLondon.plus(Period.ofDays(1));    // same clock time
        ZonedDateTime later = inLondon.plus(Duration.ofHours(24));  // 24 real hours
        System.out.println(nextDay + " is " + Duration.between(inLondon, nextDay) + " later");
        System.out.println(later);

        LocalDate start = LocalDate.of(2025, 1, 31);
        LocalDate end = LocalDate.of(2025, 3, 1);
        System.out.println(Period.between(start, end) + " " + Duration.ofHours(30));
    }
}
```

```text output-of="Zones"
1743249600
2025-03-29T17:30+05:30[Asia/Kolkata]
2025-03-29T12:00Z[Europe/London]
2025-03-30T02:30+01:00[Europe/London]
2025-03-30T12:00+01:00[Europe/London] is PT23H later
2025-03-30T13:00+01:00[Europe/London]
P1M1D PT30H
```

The import `java.time.*` brings in every class of the package. The first four lines of output are about zones; the last three belong to the [next section](#duration-period).

- The instant is 1743249600 seconds after the epoch. In Kolkata the same instant reads 17:30, five and a half hours ahead of UTC. In London on 29 March it reads 12:00 with offset `Z`, since winter time equals UTC.
- The local time 01:30 on 30 March does not exist in London: the clocks went from 00:59:59 straight to 02:00. Attaching the zone to such a time moves it forward by the length of the gap, to 02:30 BST. Figure 2 shows the gap.
- In the autumn the opposite happens. On 26 October the local times from 01:00 to 01:59 occur twice, once with offset `+01:00` and once with `+00:00`, and `atZone` picks the earlier offset.

![Two horizontal time axes for 30 March 2025. The upper axis is UTC and runs from 00:00 to 03:00. The lower axis is the London wall clock: it shows 00:00 and 00:30 under the matching UTC times, then at 01:00 UTC it jumps to 02:00, marked with a red dot, and continues 02:30, 03:00, 03:30, 04:00. The London axis is blue for GMT, +00:00, and orange for BST, +01:00. A note says that the local times from 01:00 to 01:59 do not exist and that 01:30 is moved forward to 02:30 BST.](figures/london-dst.svg)

*Figure 2. The London clock change on 30 March 2025. One UTC hour has no matching local times, so a local time in the gap is moved forward by one hour.*

**Instant versus LocalDateTime.** This is a frequent interview question. An `Instant` is a moment with no calendar; a `LocalDateTime` is a calendar reading with no zone. To turn a `LocalDateTime` into a moment you must supply a zone, and the answer then depends on the zone and, near a clock change, may not exist or may be ambiguous. Storing the return time of a loan as a `LocalDateTime` loses information; storing it as an `Instant` does not.

<Quiz id="q2" />

## Duration and Period {#duration-period}

Java has two types for an amount of time, and the difference shows exactly at a clock change.

- A **Duration** is an exact number of seconds and nanoseconds. `Duration.ofHours(24)` is 86,400 seconds, and adding it to a `ZonedDateTime` moves the instant by that much.
- A **Period** is a number of years, months and days on the calendar. `Period.ofDays(1)` means "the same clock time on the next day", however many hours that takes.

The last three lines of the Zones output show both. Adding `Period.ofDays(1)` to Saturday 12:00 in London gives Sunday 12:00, and `Duration.between` reports `PT23H`: that Sunday had only 23 hours because the clocks went forward. Adding `Duration.ofHours(24)` gives Sunday 13:00 local time. For a loan that is "due back tomorrow at noon" the `Period` is right; for an online login that "expires after 24 hours" the `Duration` is right. On `ZonedDateTime`, `plusDays` behaves like a `Period` and `plusHours` like a `Duration`.

The `toString` forms follow the ISO 8601 standard: `P` starts an amount of time and `T` starts its time part, so `PT23H` is 23 hours. `Duration.ofHours(30)` prints as `PT30H`, since a `Duration` never counts in days of uncertain length. `P1M1D` is one month and one day. Each type has methods to read its parts: `getSeconds`, `toMinutes` and `toHoursPart` on a `Duration`, and `getYears`, `getMonths` and `getDays` on a `Period`.

`Period.between(start, end)` counts whole months first and then the remaining days, so from 31 January to 1 March 2025 it gives one month and one day: one month from 31 January lands on 28 February, and one more day reaches 1 March. The same two dates are 29 days apart, which `ChronoUnit.DAYS.between` would report. A `Period` therefore cannot be converted to a number of days without knowing where it starts, and that is why `Period.getDays()` returns only the day part rather than a total.

Two more traps are worth knowing. `Duration.between` on two `LocalDate` values throws an `UnsupportedTemporalTypeException`, because a date has no seconds to count; use `ChronoUnit.DAYS.between` or `Period.between`. And a `Period` keeps the fields it was given, so `Period.ofMonths(14)` prints `P14M` until you call `normalized()`, which gives `P1Y2M`.

<Quiz id="q3" />

## Formatting and parsing with DateTimeFormatter {#formatting}

Every `java.time` type prints itself in ISO 8601 format, which sorts correctly as text and is the right choice for files, logs and data exchange. `LocalDate.parse("2025-02-03")` reads the same format back. For people, a `DateTimeFormatter` describes another layout. A pattern is built from letters, where the number of repeats chooses the width.

| Letters | Meaning | Example |
|---|---|---|
| `d`, `dd` | day of month | 3, 03 |
| `MM`, `MMM` | month as a number or a short name | 02, Feb |
| `uuuu` | year | 2025 |
| `EEE` | short day name | Mon |
| `HH`, `mm` | hour (00 to 23), minute | 18, 30 for 18:30 |

The pattern `EEE, d MMM uuuu` with the UK locale turns the due date into `Mon, 3 Feb 2025`, and the same formatter parses that text back into a `LocalDate`. Day and month names depend on the locale, so a formatter with names should always be given one; otherwise it uses the JVM's default locale and the output changes from machine to machine. Unlike `SimpleDateFormat`, a `DateTimeFormatter` is immutable and safe to share between threads, so it is usually kept in a `static final` field.

Three letters cause most of the bugs.

- **`YYYY` is the week-based year.** In ISO weeks a week belongs to the year that holds its Thursday, so Monday 30 December 2024 is in week 1 of 2025. With the pattern `YYYY-MM-dd` that Monday prints as `2025-12-30`, a whole year off. `Y` follows the week rules of the formatter's locale, which for the UK are the ISO rules. The bug shows only in the few days around New Year where the week-based year and the calendar year differ: in late December, as here, and in early January, where Friday 1 January 2021 prints as `2020-01-01`. Tests with ordinary dates do not reach those days, which is why the bug gets into production.
- **`mm` is minutes and `MM` is months,** and `hh` is the hour from 1 to 12, which needs `a` (AM or PM) beside it. Use `HH` for a 24-hour clock.
- **`yyyy` is the year of the era and `uuuu` is the plain year.** They agree for every year from 1 onwards. The difference matters when parsing strictly: a `yyyy` year means nothing without an era (AD or BC), so strict parsing with `yyyy-MM-dd` rejects even a valid date. Prefer `uuuu`.

The resolver style decides what happens to an impossible date. A formatter made with `ofPattern` defaults to `SMART`, which quietly turns `2025-02-29` into the last day of February. The predefined ISO formatters, which `LocalDate.parse(text)` uses, are already strict, so `LocalDate.parse("2025-02-29")` throws a `DateTimeParseException`. An `ofPattern` formatter set to `STRICT` rejects it too, while still accepting `2024-02-29`, since 2024 is a leap year. Input from users should be parsed strictly.

<details><summary>Full program</summary>

```java title="Formats.java"
import java.time.LocalDate;
import java.time.format.DateTimeFormatter;
import java.time.format.DateTimeParseException;
import java.time.format.ResolverStyle;
import java.util.Locale;

public class Formats {
    static void tryParse(String text, String pattern, ResolverStyle style) {
        DateTimeFormatter format = DateTimeFormatter.ofPattern(pattern).withResolverStyle(style);
        try {
            System.out.println(pattern + " " + style + ": " + LocalDate.parse(text, format));
        } catch (DateTimeParseException e) {
            System.out.println(pattern + " " + style + ": rejected " + text);
        }
    }

    public static void main(String[] args) {
        LocalDate due = LocalDate.of(2025, 2, 3);
        System.out.println(due + " " + due.format(DateTimeFormatter.ISO_LOCAL_DATE));
        DateTimeFormatter slip = DateTimeFormatter.ofPattern("EEE, d MMM uuuu", Locale.UK);
        System.out.println(due.format(slip));
        System.out.println(LocalDate.parse("Mon, 3 Feb 2025", slip).plusDays(1));

        LocalDate lastMonday = LocalDate.of(2024, 12, 30);
        DateTimeFormatter weekYear = DateTimeFormatter.ofPattern("YYYY-MM-dd", Locale.UK);
        System.out.println(lastMonday + " as YYYY-MM-dd: " + lastMonday.format(weekYear));
        LocalDate newYear = LocalDate.of(2021, 1, 1);
        System.out.println(newYear + " as YYYY-MM-dd: " + newYear.format(weekYear));

        tryParse("2025-02-29", "uuuu-MM-dd", ResolverStyle.SMART);
        tryParse("2025-02-29", "uuuu-MM-dd", ResolverStyle.STRICT);
        tryParse("2024-02-29", "uuuu-MM-dd", ResolverStyle.STRICT);
        tryParse("2024-02-29", "yyyy-MM-dd", ResolverStyle.STRICT);
    }
}
```

```text output-of="Formats"
2025-02-03 2025-02-03
Mon, 3 Feb 2025
2025-02-04
2024-12-30 as YYYY-MM-dd: 2025-12-30
2021-01-01 as YYYY-MM-dd: 2020-01-01
uuuu-MM-dd SMART: 2025-02-28
uuuu-MM-dd STRICT: rejected 2025-02-29
uuuu-MM-dd STRICT: 2024-02-29
yyyy-MM-dd STRICT: rejected 2024-02-29
```

</details>

Formatting numbers is a separate job: `String.format` and `formatted`, from the [strings chapter](/arrays-strings-and-stringbuilder-in-java#text-blocks), print a `BigDecimal` with `%s` exactly as it is, or with `%.2f` rounded to two places.

## Why double cannot hold money {#double-money}

Fines are amounts in rupees and paise, and it is tempting to store ₹1.10 as the `double` 1.10. The trouble, covered in detail in [the C chapter on floating point](/know-your-floats-better), is that a `double` is a binary fraction. A decimal fraction such as 0.1 has no finite binary form, just as 1/3 has no finite decimal form, so the `double` closest to 0.1 is slightly more than 0.1. Each arithmetic step rounds again, and the errors show up in the printed result.

```java title="Money.java"
import java.math.BigDecimal;
import java.util.HashSet;
import java.util.Set;
import java.util.TreeSet;

public class Money {
    public static void main(String[] args) {
        System.out.println(0.1 + 0.2);
        System.out.println(1.10 - 1.00);

        System.out.println(new BigDecimal(0.1));         // the double's exact value
        System.out.println(BigDecimal.valueOf(0.1));     // via Double.toString
        BigDecimal paid = new BigDecimal("1.10");
        BigDecimal change = paid.subtract(new BigDecimal("1.00"));
        System.out.println(change + " has scale " + change.scale());

        BigDecimal a = new BigDecimal("2.0");
        BigDecimal b = new BigDecimal("2.00");
        System.out.println(a.equals(b) + " " + a.compareTo(b));
        Set<BigDecimal> hashed = new HashSet<>(Set.of(a, b));
        Set<BigDecimal> sorted = new TreeSet<>(Set.of(a, b));
        System.out.println(hashed.size() + " " + sorted.size());
    }
}
```

```text output-of="Money"
0.30000000000000004
0.10000000000000009
0.1000000000000000055511151231257827021181583404541015625
0.1
0.10 has scale 2
false 0
2 1
```

The first two lines are the failure. `0.1 + 0.2` is not 0.3, and paying ₹1.10 for a ₹1.00 fine leaves change that is not ₹0.10. Rounding when printing hides the error but does not remove it: added over thousands of transactions, or compared with `==`, it produces totals that are off by a paisa and accounts that do not balance. Money therefore needs a decimal type in which 0.10 is exactly 0.10. Storing whole paise in a `long` also works and is fast, as long as every amount really is a whole number of paise; `BigDecimal` is the general answer, and the one this chapter uses.

## BigDecimal: an unscaled value and a scale {#bigdecimal}

A `BigDecimal` stores two integers: an **unscaled value** of any size and a **scale**, the number of digits after the decimal point. Its value is the unscaled value times $10^{-\text{scale}}$. The text `"1.10"` becomes unscaled value 110 with scale 2, so $1.10 = 110 \times 10^{-2}$, which is exact. Like `String` and the `java.time` types, a `BigDecimal` is immutable: `add`, `subtract`, `multiply` and `divide` return new objects.

**Constructing from a string or from a double.** The constructor `new BigDecimal(0.1)` receives a `double`, which already holds the binary approximation, and converts that approximation exactly. That is the 55-digit value in the third line of the output: the error was made before the `BigDecimal` existed. `BigDecimal.valueOf(0.1)` goes through `Double.toString(0.1)`, which gives the shortest decimal text that identifies the `double`, `"0.1"`, so it yields 0.1. The safest habit is to build amounts from strings, such as `new BigDecimal("1.10")`, or from whole paise with `BigDecimal.valueOf(110, 2)`, which means unscaled value 110 with scale 2.

**Scale in arithmetic.** Subtracting `1.00` from `1.10` gives `0.10` with scale 2: addition and subtraction keep the larger scale of the two operands, and multiplication adds the scales, so $1.5 \times 2.25$ has scale $1 + 2 = 3$ and prints 3.375. The **precision** is the number of digits in the unscaled value: 123.4500 has precision 7 and scale 4.

**equals versus compareTo.** The last two lines of the Money output are the classic interview trap. `BigDecimal.equals` compares the unscaled value and the scale, so 2.0 (20 with scale 1) and 2.00 (200 with scale 2) are not equal. `compareTo` compares numeric values only and returns 0. Figure 3 shows the two objects.

![Two boxes. The left box is new BigDecimal("2.0"): unscaled value 20, scale 1, value 20 × 0.1 = 2. The right box is new BigDecimal("2.00"): unscaled value 200, scale 2, value 200 × 0.01 = 2. Between them, two comparisons: equals compares unscaled value and scale and returns false; compareTo compares the values and returns 0.](figures/scale.svg)

*Figure 3. Two BigDecimal objects with the same value and different scales. equals sees the difference, compareTo does not.*

The difference reaches the collections. A `HashSet` decides whether two elements are the same with `hashCode` and `equals`, following the [equals and hashCode contract](/java-object-methods#hashcode-contract), and `equals` says that 2.0 and 2.00 differ, so the set keeps both. A `TreeSet` orders its elements with `compareTo` and treats elements that compare as 0 as duplicates, so it keeps one. The same split applies to `HashMap` and `TreeMap` keys; the [collections chapter](/collections-in-java#sets) explains how each set decides that two elements are the same. An ordering that ranks as equal two objects that `equals` calls different is called *inconsistent with equals*, and `BigDecimal` is the standard example; [comparators the functional way](/comparators-the-functional-way#equals) defines the term. To compare amounts, use `compareTo`, or normalise both sides first with `setScale(2)` or `stripTrailingZeros()`.

<Quiz id="q4" />

<Quiz id="q5" />

## Rounding modes and division {#rounding}

Money is usually kept to two decimal places, so results with more digits must be rounded, and the program has to say how. `setScale(2, mode)` rounds to two places with a `RoundingMode`. The modes differ only when digits are discarded, and the half-way modes differ only when the discarded part is exactly half.

| Value | HALF_UP | HALF_EVEN | HALF_DOWN | DOWN | FLOOR | CEILING |
|---|---|---|---|---|---|---|
| 2.345 | 2.35 | 2.34 | 2.34 | 2.34 | 2.34 | 2.35 |
| 2.355 | 2.36 | 2.36 | 2.35 | 2.35 | 2.35 | 2.36 |
| 2.3451 | 2.35 | 2.35 | 2.35 | 2.34 | 2.34 | 2.35 |
| −2.345 | −2.35 | −2.34 | −2.34 | −2.34 | −2.35 | −2.34 |

- `HALF_UP` rounds a half away from zero, the rule taught in school.
- `HALF_EVEN` rounds a half to the neighbour whose last digit is even, so 2.345 goes down to 2.34 and 2.355 goes up to 2.36. It is called **banker's rounding**: over many amounts, halves go up and down equally often, so the total does not drift upwards as it does with `HALF_UP`. It is the default rounding of IEEE 754 arithmetic and of `MathContext.DECIMAL64`.
- `DOWN` truncates toward zero, `FLOOR` rounds toward minus infinity and `CEILING` toward plus infinity. The last row shows that `DOWN` and `FLOOR` differ for negative values.
- With 2.3451 the discarded part, 0.0051, is more than half of the last kept place, 0.01, so every half-way mode rounds up.
- `UNNECESSARY` asserts that no rounding is needed and throws an `ArithmeticException` otherwise.

![A number line from 2.34 to 2.36 with tick marks at 2.34, 2.35 and 2.36 and the half-way points 2.345 and 2.355 marked in between. Above the line, HALF_UP arrows take 2.345 to 2.35 and 2.355 to 2.36. Below the line, HALF_EVEN arrows take 2.345 down to 2.34 and 2.355 up to 2.36, the neighbours whose last digit is even.](figures/rounding-modes.svg)

*Figure 4. HALF_UP always rounds a half upwards; HALF_EVEN rounds it to the even neighbour, so half the ties go down.*

**Division needs a rule.** Adding, subtracting and multiplying two `BigDecimal` values always has an exact decimal result. Dividing may not: $1/3$ is $0.333\ldots$ without end. `divide(divisor)` with no rounding information therefore throws an `ArithmeticException` with the message "Non-terminating decimal expansion; no exact representable decimal result." when the quotient does not terminate. Give it a rounding mode, which keeps the scale of the dividend, or a scale and a mode, or a `MathContext`, which fixes the number of significant digits.

Splitting a fine of ₹100.00 between three members shows a second point. Dividing with `HALF_EVEN` gives ₹33.33 each, and $100.00 - 3 \times 33.33 = 0.01$, so one paisa is left over. Rounding cannot make the parts add up; the program has to decide who pays the extra paisa, for example the first member pays ₹33.34.

<details><summary>Full program</summary>

```java title="Rounding.java"
import java.math.BigDecimal;
import java.math.MathContext;
import java.math.RoundingMode;

public class Rounding {
    public static void main(String[] args) {
        RoundingMode[] modes = {RoundingMode.HALF_UP, RoundingMode.HALF_EVEN,
            RoundingMode.HALF_DOWN, RoundingMode.DOWN, RoundingMode.FLOOR, RoundingMode.CEILING};
        String[] fines = {"2.345", "2.355", "2.3451", "-2.345"};
        for (String text : fines) {
            StringBuilder row = new StringBuilder(text);
            for (RoundingMode mode : modes) {
                row.append(' ').append(new BigDecimal(text).setScale(2, mode));
            }
            System.out.println(row);
        }

        BigDecimal fine = new BigDecimal("100.00");
        BigDecimal three = BigDecimal.valueOf(3);
        try {
            fine.divide(three);
        } catch (ArithmeticException e) {
            System.out.println(e.getMessage());
        }
        BigDecimal share = fine.divide(three, RoundingMode.HALF_EVEN);
        System.out.println(share + " each, left over " + fine.subtract(share.multiply(three)));
        System.out.println(BigDecimal.ONE.divide(three, MathContext.DECIMAL64));
        BigDecimal rate = new BigDecimal("123.4500");
        System.out.println(rate.precision() + " " + rate.scale() + " " + rate.stripTrailingZeros());
        System.out.println(new BigDecimal("12.5").setScale(0, RoundingMode.HALF_EVEN)
            + " " + new BigDecimal("13.5").setScale(0, RoundingMode.HALF_EVEN));
    }
}
```

```text output-of="Rounding"
2.345 2.35 2.34 2.34 2.34 2.34 2.35
2.355 2.36 2.36 2.35 2.35 2.35 2.36
2.3451 2.35 2.35 2.35 2.34 2.34 2.35
-2.345 -2.35 -2.34 -2.34 -2.34 -2.35 -2.34
Non-terminating decimal expansion; no exact representable decimal result.
33.33 each, left over 0.01
0.3333333333333333
7 4 123.45
12 14
```

</details>

The full program also divides 1 by 3 with `MathContext.DECIMAL64`, which keeps 16 significant digits and prints 0.3333333333333333, and rounds 12.5 and 13.5 to whole numbers with `HALF_EVEN`, giving 12 and 14.

> [!DEEPER] Going deeper
> `BigDecimal` arithmetic is far slower than `double` arithmetic and creates a new object for every result, so numerical code (physics, graphics, statistics) stays with `double`, where the relative error of one operation, at most about $1.1 \times 10^{-16}$, is harmless. A few more details come up in interviews. `new BigDecimal("1E+3")` has a negative scale, $-3$, and prints in scientific notation; `toPlainString()` prints `1000`. `stripTrailingZeros()` on `100` gives `1E+2` for the same reason. The documentation of the `BigDecimal(double)` constructor itself warns that its results can be surprising and points to `BigDecimal.valueOf(double)`, which was added in Java 5. The `MathContext` presets are named after the decimal formats of IEEE 754: DECIMAL32, DECIMAL64 and DECIMAL128 keep 7, 16 and 34 significant digits, all with `HALF_EVEN`.

<Quiz id="q6" />

<Quiz id="q7" />

## BigInteger for integers of any size {#biginteger}

A `long` holds integers up to $2^{63} - 1$, about $9.2 \times 10^{18}$. The [recursion section](/java-control-flow-and-methods#recursion) of the control-flow chapter computed factorials in a `long` and stopped at 20!, because 21! is larger. `BigInteger` holds integers far beyond any `long`. OpenJDK stores one as an array of digits in base $2^{32}$ that grows as needed. The documented range stops just short of $2^{2^{31}-1}$ in magnitude, a number with about 646 million decimal digits, and beyond it the operations throw an `ArithmeticException`. In practice memory and time usually run out first. A `BigInteger` is immutable, and every operation is a method: `add`, `subtract`, `multiply`, `divide`, `mod`, `pow`, `gcd` and `compareTo` replace the operators, because Java does not let a class define its own operators (the `+` on `String` is built into the language).

```java title="BigNumbers.java"
import java.math.BigInteger;

public class BigNumbers {
    static BigInteger factorial(int n) {
        BigInteger product = BigInteger.ONE;
        for (int i = 2; i <= n; i++) {
            product = product.multiply(BigInteger.valueOf(i));
        }
        return product;
    }

    public static void main(String[] args) {
        System.out.println(factorial(20).longValueExact());
        System.out.println(factorial(25));
        BigInteger power = BigInteger.TWO.pow(100);
        System.out.println(power + " has " + power.toString().length() + " digits");
        System.out.println(power.mod(BigInteger.valueOf(7)) + " " + power.bitLength());
        try {
            factorial(21).longValueExact();
        } catch (ArithmeticException e) {
            System.out.println(e.getMessage());
        }
    }
}
```

The program prints 20! = 2432902008176640000, which still fits in a `long`, and 25! = 15511210043330985984000000, which does not. It then prints $2^{100}$ = 1267650600228229401496703205376, a number with 31 digits. The remainder of $2^{100}$ divided by 7 is 2: since $2^3 = 8$ leaves remainder 1, $2^{99} = (2^3)^{33}$ leaves remainder 1 as well, and one more factor of 2 makes it 2. The bit length of $2^{100}$ is 101, a 1 followed by 100 zeros. The last line is `BigInteger out of long range`: `longValueExact` converts back to a `long` and throws when the value does not fit, like `Math.multiplyExact` from the [operators chapter](/java-operators-and-expressions#overflow). The plain `longValue` would silently keep the low 64 bits.

Three habits keep `BigInteger` code correct.

- Use the constants `BigInteger.ZERO`, `ONE`, `TWO` and `TEN` and the factory `BigInteger.valueOf(long)`; there is no automatic conversion from `int`. `TWO` arrived in Java 9.
- Compare with `equals` or `compareTo`, never with `==`, which compares references, exactly as for boxed `Integer` values in the [Java basics chapter](/basics-of-java-for-c-programmers#integer-cache).
- Remember that the result of each method is a new object. `product.multiply(x);` on its own line changes nothing; the program above assigns the result back to `product`.

`BigInteger` also has methods aimed at number theory and cryptography, such as `modPow`, `modInverse` and `isProbablePrime`, which RSA-style code uses on numbers with hundreds of digits.

## floorDiv and floorMod for calendar arithmetic {#floor-arithmetic}

Calendar code often turns a count into a position in a cycle: a day number into a day of the week, a number of minutes into hours and minutes, a month count into years and months. The [operators chapter](/java-operators-and-expressions#remainder) showed that Java's `/` truncates toward zero and that `%` takes the sign of the dividend, so `-2 % 7` is $-2$. A position in a cycle must lie between 0 and $n - 1$, which is what `Math.floorMod` gives; `Math.floorDiv` is the matching quotient, rounded toward minus infinity. Both arrived in Java 8 together with `java.time`, and `java.time` uses them internally for exactly this kind of conversion.

The epoch day of a date is the number of days since 1 January 1970, which was a Thursday. Numbering the days of the week from Monday as 0, the day of the week of epoch day $d$ is

$$
(d + 3) \bmod 7,
$$

since day 0 must give 3 (Thursday). For 3 February 2025, epoch day 20122, both `%` and `floorMod` give $20125 \bmod 7 = 0$, Monday, which matches the DueDates output. For dates before 1970 the epoch day is negative, and the two operators part ways.

**Problem.** Saturday 27 December 1969 is epoch day $-5$. What do `(d + 3) % 7` and `Math.floorMod(d + 3, 7)` give, and which is right? What do `-5 / 7` and `Math.floorDiv(-5, 7)` give for the number of the week?

> [!SOLUTION] Show solution
>
> 1. The argument is $d + 3 = -5 + 3 = -2$.
>
> 2. Java's `%` keeps the sign of the dividend, so `-2 % 7` is $-2$. That is not a valid index from 0 to 6; used to index an array of day names it throws an `ArrayIndexOutOfBoundsException`.
>
> 3. `floorMod` uses the quotient rounded down, $\lfloor -2/7 \rfloor = -1$, so
>
>    $$
>    -2 - 7 \times (-1) = 5,
>    $$
>
>    which is Saturday when Monday is 0. That is correct.
>
> 4. For the week number, `-5 / 7` truncates to 0, which puts 27 December 1969 in the same week as the epoch day itself, while `Math.floorDiv(-5, 7)` gives $-1$, the week before. The floor versions keep every week exactly 7 days long on both sides of day 0.

<details><summary>Full program</summary>

```java title="EpochDays.java"
import java.time.LocalDate;

public class EpochDays {
    static final String[] NAMES = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};

    public static void main(String[] args) {
        long[] epochDays = {0, 20122, -1, -5};
        for (long day : epochDays) {
            long truncated = (day + 3) % 7;
            long floored = Math.floorMod(day + 3, 7);
            LocalDate date = LocalDate.ofEpochDay(day);
            System.out.println(day + " " + date + " % gives " + truncated
                    + ", floorMod gives " + floored + " (" + NAMES[(int) floored] + "), "
                    + date.getDayOfWeek());
        }
        System.out.println(-5 / 7 + " " + Math.floorDiv(-5, 7));
    }
}
```

```text output-of="EpochDays"
0 1970-01-01 % gives 3, floorMod gives 3 (Thu), THURSDAY
20122 2025-02-03 % gives 0, floorMod gives 0 (Mon), MONDAY
-1 1969-12-31 % gives 2, floorMod gives 2 (Wed), WEDNESDAY
-5 1969-12-27 % gives -2, floorMod gives 5 (Sat), SATURDAY
0 -1
```

</details>

<Quiz id="q8" />

Names such as `LocalDate`, `ZonedDateTime` and `BigDecimal` make declarations long. The [next chapter](/var-type-inference) introduces `var`, which lets the compiler infer the type of a local variable from its initializer, as in `var due = borrowed.plusDays(14);`, and explains where that helps a reader and where it hides too much.
