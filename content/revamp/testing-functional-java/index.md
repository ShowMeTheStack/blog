---
title: "Testing Modern Java: JUnit, AssertJ, Property-Based and Concurrent Tests"
slug: "testing-functional-java"
date: "2026-12-14"
updated: "2026-12-14"
description: "How to test modern Java code: pure functions with JUnit 6 and AssertJ, properties with jqwik and shrinking, generators for algebraic laws, collector combiners without a parallel stream, approval tests for reports, and deterministic tests for concurrent code."
tags: [java, testing, junit, assertj, jqwik, property-based-testing, approval-testing, concurrency, functional-programming]
series: "Java"
series_order: 78
teaches: [pure-function-testing, junit-parameterized-and-dynamic-tests, assertj-assertions, property-based-testing, law-testing, testing-combiners-in-parallel, approval-tests, testing-concurrent-code]
mentions: [junit-first-test, pure-functions-and-referential-transparency, functional-core-imperative-shell, java-records, sealed-interfaces-with-records, optional, result-type, monads, custom-collectors, sequential-and-parallel-gatherers, countdownlatch, virtual-thread-executor, structuredtaskscope, completablefuture-async-pipelines]
prerequisites: [junit-first-test, pure-functions-and-referential-transparency, java-records, collector-interface, virtual-threads, structured-concurrency]
merged_from: []
---

How hard a test is to write depends less on the framework than on the code it tests. Code whose result depends only on its arguments is tested by choosing arguments and comparing results; code that reads the clock, keeps state or starts threads needs much more care. This chapter covers the tools of modern Java projects, JUnit 6, AssertJ and the property-based testing library jqwik, and then the hardest parts of functional code to test well: data for algebraic laws, the combiner of a collector, text reports, and code that runs on several threads.

**Prerequisites:** the first JUnit test from [build tools](/java-build-tools-maven-gradle#first-test); [records](/java-records) and sealed interfaces; [custom collectors](/custom-collectors); [virtual threads](/java-virtual-threads) and [structured concurrency](/structured-concurrency) for the last sections. The test reports shown here come from a small program that runs the tests through the JUnit Platform's launcher API, as IDEs and build tools do.

## Why pure functions are easy to test {#pure}

Here is a late-fee rule for invoices: the fee is 2% of the amount for every started week of lateness, and at most 10%. The first version finds out for itself what day it is, and adds every fee it charges to a running total.

```java id="impure"
    /** Charges the fee for paying today. */
    public static long charge(Invoice invoice) {
        LocalDate today = LocalDate.now();             // hidden input
        long daysLate = ChronoUnit.DAYS.between(invoice.due(), today);
        long fee = 0;
        if (daysLate > 0) {
            long weeks = (daysLate + 6) / 7;
            fee = invoice.cents() * Math.min(2 * weeks, 10) / 100;
        }
        charged += fee;                                // hidden output
        return fee;
    }
```

The method has a hidden input and a hidden output. The hidden input is `LocalDate.now()`: a test that expects a certain fee for an invoice due a few days ago passes this week and fails next week. The hidden output is the static field `charged`: two tests that call `charge` and look at `charged` interfere, and their outcome depends on the order in which they run. Testing this method needs control over the system clock, or a rewrite.

The rewrite takes the payment day as a parameter and only returns a value. An invoice is a record of an amount in cents and a due date.

```java id="pure"
    /** 2% of the amount per started week late, at most 10%. */
    public static long fee(Invoice invoice, LocalDate paid) {
        long daysLate = ChronoUnit.DAYS.between(invoice.due(), paid);
        if (daysLate <= 0) {
            return 0;
        }
        long weeks = (daysLate + 6) / 7;
        return invoice.cents() * Math.min(2 * weeks, 10) / 100;
    }
```

Amounts are whole cents in a `long`. The number of started weeks is `(daysLate + 6) / 7`, an integer division that rounds up: 1 to 7 days late is one week, and 8 days late is two weeks. Each week costs 2%, and `Math.min` caps the percentage at 10, which is reached after 5 weeks. For an invoice of 100.00 (10000 cents) paid 8 days late, the fee is $10000 \times 4 / 100 = 400$ cents.

![Two panels, one above the other. In the top panel, labelled impure, the method charge(invoice) takes an invoice and returns a fee. A dashed arrow labelled hidden input comes into it from a box reading LocalDate.now(), and a dashed arrow labelled hidden output leaves it for a box reading charged += fee. In the bottom panel, labelled pure, the function fee(invoice, paid) takes an invoice and a payment day and returns a fee, with nothing else going in or out. A line under it says that a test chooses the arguments and compares the result.](figures/hidden-io.svg)

*Figure 1. The impure method depends on the clock and changes a static field. The pure function has only arguments and a result.*

A test of `fee` has nothing to set up or clean up. It passes an invoice and a day and compares the result, so it can run in any order, in parallel, and any number of times. This is what [referential transparency](/functional-architecture#purity) buys in practice: a call can be replaced by its value, so a test only compares values.

The rest of the program still has to read the clock and record the fee. The functional answer is the [functional core with an imperative shell](/functional-architecture#core-shell): a thin shell reads the clock and writes to the database, and calls the pure core for every decision. The core gets many fast tests and the shell a few integration tests. Most of this chapter tests cores; the section on [concurrent code](#concurrent) returns to the shell.

> [!DEEPER] Going deeper
> When a dependency cannot be removed, a test replaces it with a **test double**. A stub returns canned answers. A fake is a small working implementation, such as the fake clock later in this chapter. A mock records the calls made to it so that the test can check them afterwards, usually with a library such as Mockito. A test that checks calls describes how the code does its work instead of what it returns, so it breaks when the implementation changes even if the result stays the same. A pure core needs few doubles: a dependency passed in as a value or a function is replaced in a test by another value or a lambda.

<Quiz id="q1" />

## JUnit 6 for functional code {#junit}

JUnit 6 is the current major version of JUnit. It needs Java 17 or later, and all its modules share one version number. The [build tools chapter](/java-build-tools-maven-gradle#first-test) ran a first test with JUnit 5; the annotations and assertions used here, such as `@Test`, `@ParameterizedTest` and `assertEquals`, are the same in both. By default JUnit calls each `@Test` method on a fresh instance of the test class, so instance fields start clean for every test; `@TestInstance(Lifecycle.PER_CLASS)` switches to one shared instance. For pure functions, three further features matter most: parameterized tests, parameterized classes and dynamic tests.

The listing starts with a plain test of `fee`, for an invoice of 100.00 due on 1 March 2026. Then comes a **parameterized test**, which runs one method for each row of a table. The rows are CSV in a text block, where `#` starts a comment, and JUnit converts each column to the type of its parameter.

```java id="fees"
    @Test
    void payingOnTheDueDateCostsNothing() {
        assertEquals(0, LateFees.fee(INVOICE, INVOICE.due()));
    }

    @ParameterizedTest(name = "{0} days late costs {1}")
    @CsvSource(textBlock = """
            # days late, fee in cents
                      1,  200
                      7,  200
                      8,  400
                     35, 1000
                    365, 1000
            """)
    void theFeeGrowsByTheWeekUpToACap(int daysLate, long fee) {
        LocalDate paid = INVOICE.due().plusDays(daysLate);
        assertEquals(fee, LateFees.fee(INVOICE, paid));
    }
```

`assertEquals` takes the expected value first and the actual value second. Swapped arguments pass and fail in the same cases, but the failure message then calls the wrong value "expected". The `name` attribute sets each invocation's display name, with `{0}` and `{1}` replaced by the arguments. The rows test the edges of the rule: one and seven days late are both the first week, 8 days starts the second, and 35 and 365 days both reach the cap of 1000 cents.

Arguments can also come from a method (`@MethodSource`), an enum (`@EnumSource`) or a field (`@FieldSource`). The chapter's tests use a field holding an immutable list of two dates, the day before the due date and `LocalDate.MIN`, to check that paying early is free.

A **parameterized class** runs every test of a class once for each set of arguments, which JUnit passes to the constructor. The class can be a record, which suits a test whose whole state is one immutable fixture. `@ParameterizedClass` is still marked experimental in JUnit 6.1, so its details may change.

<details><summary>A record as a parameterized test class</summary>

```java id="rules"
@ParameterizedClass(name = "{0}")
@MethodSource("invoices")
record LateFeeRulesTest(Invoice invoice) {

    static Stream<Invoice> invoices() {
        return Stream.of(new Invoice(50_00, LocalDate.of(2026, 1, 1)),
                         new Invoice(7, LocalDate.of(2026, 6, 30)));
    }

    @Test
    void aDayLateCostsTwoPercent() {
        assertEquals(invoice.cents() * 2 / 100,
                LateFees.fee(invoice, invoice.due().plusDays(1)));
    }

    @Test
    void theFeeNeverFalls() {
        LocalDate day = invoice.due();
        for (int i = 0; i < 100; i++, day = day.plusDays(1)) {
            assertTrue(LateFees.fee(invoice, day)
                    <= LateFees.fee(invoice, day.plusDays(1)));
        }
    }
}
```

</details>

For each invoice the record checks that a day late costs 2% and that the fee never falls as the payment gets later. For the 7-cent invoice, 2% is $7 \times 2 / 100$, which is 0 in integer division, and the test expects exactly that.

Finally, a **test factory** returns tests as values. A `@TestFactory` method returns a stream or collection of `DynamicTest` objects, each a display name and an `Executable` lambda, and a `DynamicContainer` groups them under a name. Because tests are values, a stream can build them from data: below, two tests for each of two invoices, one of 0 cents and one due on the leap day 29 February 2028. The second test pays on `LocalDate.MAX`, and the fee must still be at most a tenth of the amount.

<details><summary>Tests built by a stream</summary>

```java id="factory"
    static final List<Invoice> INVOICES = List.of(
            new Invoice(0, LocalDate.of(2026, 1, 31)),
            new Invoice(1_000_00, LocalDate.of(2028, 2, 29)));

    @TestFactory
    Stream<DynamicContainer> everyInvoiceObeysTheRules() {
        return INVOICES.stream().map(invoice -> dynamicContainer(
                invoice.cents() + " cents due " + invoice.due(),
                Stream.of(
                    dynamicTest("on time is free", () -> assertEquals(
                            0, LateFees.fee(invoice, invoice.due()))),
                    dynamicTest("never more than 10%", () -> assertTrue(
                            LateFees.fee(invoice, LocalDate.MAX)
                                    <= invoice.cents() / 10)))));
    }
```

</details>

The runner prints what a `TestExecutionListener` saw as each test started and finished. Every test passes; three details of the report deserve a look.

- CSV arguments appear in quotes, as in `"8" days late costs "400"`. They are text before JUnit converts them, and JUnit 6 quotes text arguments in display names. The dates from the field are `LocalDate` objects and appear without quotes.
- `LocalDate.MIN` prints as `-999999999-01-01`, the earliest date a `LocalDate` can hold.
- The methods do not run in the order they were written. JUnit's default method order is fixed but deliberately not obvious, so that nobody relies on it. `@TestMethodOrder` can impose an order; tests that share nothing need none.

<details><summary>The report of the fee tests</summary>

```text id="fee-out" output-of="runfees"
LateFeesTest
  payingEarlyIsFree(LocalDate)
    ok     [1] paid = 2026-02-28
    ok     [2] paid = -999999999-01-01
  theFeeGrowsByTheWeekUpToACap(int, long)
    ok     "1" days late costs "200"
    ok     "7" days late costs "200"
    ok     "8" days late costs "400"
    ok     "35" days late costs "1000"
    ok     "365" days late costs "1000"
  ok     payingOnTheDueDateCostsNothing()
  everyInvoiceObeysTheRules()
    0 cents due 2026-01-31
      ok     on time is free
      ok     never more than 10%
    100000 cents due 2028-02-29
      ok     on time is free
      ok     never more than 10%
LateFeeRulesTest
  Invoice[cents=5000, due=2026-01-01]
    ok     aDayLateCostsTwoPercent()
    ok     theFeeNeverFalls()
  Invoice[cents=7, due=2026-06-30]
    ok     aDayLateCostsTwoPercent()
    ok     theFeeNeverFalls()
```

</details>

> [!WARNING]
> A shared fixture must be a value. A `static final List<Invoice>` built with `List.of` is safe to share, because the list is unmodifiable and holds records. A shared `ArrayList` that one test adds to brings back the order dependence that pure code removed: a test may pass alone and fail when another test runs first.

<Quiz id="q2" />

## Fluent assertions with AssertJ {#assertj}

JUnit's own assertions compare two values. Functional code produces streams, `Optional`s, records and sealed types, and the AssertJ library has assertions for each that read as a sentence and fail with a message saying what was there. Every assertion starts with `assertThat(actual)`, and the type of `actual` decides which methods follow. The examples use the sample ledger of Tally, a small program that reads a text file of dated transactions, each moving money between accounts, and checks the balance assertions written in the file. A first assertion filters the sample ledger's lines down to food and checks their descriptions in order:

```java id="assertj-stream"
    @Test
    void foodIsBoughtFourTimes() {
        assertThat(LEDGER.lines())
                .filteredOn(l -> l.account().isUnder("Expenses:Food"))
                .extracting(Line::description)
                .containsExactly("Groceries", "Groceries", "Dinner out",
                                 "Farmers market");
    }
```

- **Streams.** `assertThat` collects a `Stream`, so a pipeline can continue inside the assertion, with `filteredOn` and `extracting` in the roles of `filter` and `map`. `containsExactly` then requires exactly these elements in this order; `containsExactlyInAnyOrder` drops the order, and `contains` only requires presence.
- **Optionals.** `hasValue` and `isEmpty` check the two cases, so a test never calls `get()` on the optional itself. Calling `get()` on the assertion moves to the value inside, where `returns(expected, from(accessor))` checks a record one component at a time.
- **Sealed types,** case by case. `LEDGER.check()` returns one outcome for each balance assertion in the file, a sealed type whose records are `Holds`, `Fails` (whose `difference` is the actual minus the expected balance) and `UnknownAccount`. `satisfiesExactly` takes one lambda per element, in order, and `asInstanceOf(type(Fails.class))` narrows an assertion to one record of the hierarchy, so that `extracting(Fails::difference)` reads the difference with the right type. In the sample ledger, the card's balance assertion fails by -6.50 EUR.

<details><summary>AssertJ on Optionals and on a sealed type</summary>

```java id="assertj"
    @Test
    void lookupsThatMayFindNothing() {
        assertThat(LEDGER.balance(CHECKING, EUR))
                .hasValue(Money.of("976.30", "EUR"));
        assertThat(LEDGER.balance(new Account("Assets:Savings"), EUR))
                .isEmpty();
        assertThat(LEDGER.latestPrice(Currency.getInstance("USD")))
                .get()
                .returns(LocalDate.of(2026, 1, 1),
                         from(PriceDirective::date))
                .returns(Money.of("0.92", "EUR"),
                         from(PriceDirective::price));
    }

    @Test
    void everyAssertionHasAnOutcome() {
        assertThat(LEDGER.check()).satisfiesExactly(
                first -> assertThat(first).isInstanceOf(Holds.class),
                second -> assertThat(second).isInstanceOf(Holds.class),
                card -> assertThat(card)
                        .asInstanceOf(type(Fails.class))
                        .extracting(Fails::difference)
                        .isEqualTo(Money.of("-6.50", "EUR")),
                savings -> assertThat(savings)
                        .isInstanceOf(UnknownAccount.class));
    }
```

</details>

For larger values, `assertSoftly` keeps going after a failed check and reports every failure at the end, like the `Validation` type of [errors as values](/errors-as-values#validation). `usingRecursiveComparison()` compares two object graphs field by field and can leave out named fields; the chapter's tests use it to check that a reversed transaction equals the original except for its date, description, status and amounts. For records, plain `isEqualTo` is usually better, since a record's `equals` already compares every component. Code that must throw is checked with `assertThatThrownBy(() -> ...)`, followed by `isInstanceOf`, `hasMessageContaining` or `cause()`. JUnit's own `assertThrows(Type.class, () -> ...)` returns the exception for further checks.

> [!WARNING]
> An AssertJ assertion checks nothing until a method such as `isEqualTo` is called on it: `assertThat(total);` alone compiles, runs and always passes. A related trap is `BigDecimal`, whose `equals` compares the scale as well as the value, so `isEqualTo` fails for 0.92 against 0.920. `isEqualByComparingTo` uses `compareTo` instead, as [dates, money and big numbers](/dates-money-and-big-numbers#bigdecimal) explains.

## Property-based testing with jqwik {#jqwik}

An example-based test checks the inputs someone thought of. A **property** states something that must hold for every input, and a library such as jqwik generates inputs and tries to find one for which it fails. The idea comes from QuickCheck, a Haskell library that Koen Claessen and John Hughes described in 2000. jqwik runs on the JUnit Platform next to Jupiter, so properties and ordinary tests run in the same build.

Here is a property for splitting a bill into $n$ parts. The first draft of the split, `Split.evenly`, divides the amount by $n$, rounds to the amount's scale (two decimal places here) with `HALF_EVEN`, and returns $n$ copies. The property says that the parts add up to the total.

```java id="split-draft"
    @Property(seed = "45")
    void thePartsAddUpToTheTotal(
            @ForAll @BigRange(min = "-1000", max = "1000") @Scale(2)
            BigDecimal amount,
            @ForAll @IntRange(min = 1, max = 12) int n) {
        Money total = new Money(amount, Currency.getInstance("EUR"));
        List<Money> parts = Split.evenly(total, n);
        assertThat(parts.stream().reduce(Money::plus))
                .hasValue(total);
    }
```

jqwik runs a `@Property` method 1000 times by default, each time with newly generated values for the `@ForAll` parameters. Constraint annotations narrow the values: amounts between -1000 and 1000 with two decimal places, and between 1 and 12 parts. The `seed` fixes the random choices so that this failure repeats on every run; ordinary properties leave it out and get a new seed each time. The report:

```text id="split-out" output-of="showsplit"
SplitDraftProperties
  FAILED thePartsAddUpToTheTotal
         AssertionFailedError: Expecting actual:
           Optional[0.00 EUR]
         to contain:
           0.01 EUR
         but did not.
         Shrunk Sample (2 steps)
         -----------------------
           amount: 0.01
           n: 2
         Original Sample
         ---------------
           amount: 26.54
           n: 6
```

The first failing try split 26.54 EUR six ways. Each part, $26.54 / 6 = 4.4233\ldots$, was rounded to 4.42, and $6 \times 4.42 = 26.52$, so two cents were lost. jqwik then **shrinks** the failing input: it tries simpler values, keeps any that still fail, and stops when nothing simpler fails. Two steps later it reports one cent split in two. Half a cent, 0.005, is exactly halfway between 0.00 and 0.01, and `HALF_EVEN` rounds a tie to the neighbour with an even last digit, 0.00, so the cent is lost.

![Three boxes from top to bottom. The first box is the original failing sample, 26.54 split 6 ways: each part 4.4233 rounds to 4.42, the parts add up to 26.52 and 0.02 is lost. An arrow labelled shrink, 2 steps, leads to the second box, the shrunk sample, 0.01 split 2 ways: each part 0.005 rounds half-even to 0.00, the parts add up to 0.00 and 0.01 is lost. A third box below says that nothing simpler fails, so jqwik reports 0.01 and 2.](figures/shrinking.svg)

*Figure 2. jqwik found the bug with a messy input and shrank it to the smallest input that still fails.*

Hand-written examples would probably have missed this bug: nobody writes 0.01 and 2 as a test case. The fix, `Split.fairly`, works in whole cents. It divides the unscaled amount with `Math.floorDiv` and hands out the leftover cents, `Math.floorMod`, one each to the first parts, so 26.54 becomes two parts of 4.43 and four of 4.42. Two properties pin down fairness: the parts add up to the total, and no two differ by more than a cent.

<details><summary>Split.fairly and its two properties</summary>

```java id="fair"
    /** Parts differ by at most one cent, and add up to the total. */
    public static List<Money> fairly(Money total, int n) {
        BigDecimal amount = total.amount();
        long units = amount.unscaledValue().longValueExact();
        long base = Math.floorDiv(units, n);
        long extra = Math.floorMod(units, n);   // the leftover cents
        var parts = new ArrayList<Money>(n);
        for (int i = 0; i < n; i++) {
            long mine = base + (i < extra ? 1 : 0);
            BigDecimal part = BigDecimal.valueOf(mine, amount.scale());
            parts.add(new Money(part, total.currency()));
        }
        return List.copyOf(parts);
    }
```

```java id="fair-props"
    @Property
    void thePartsAddUpToTheTotal(
            @ForAll @BigRange(min = "-1000", max = "1000") @Scale(2)
            BigDecimal amount,
            @ForAll @IntRange(min = 1, max = 12) int n) {
        Money total = new Money(amount, EUR);
        List<Money> parts = Split.fairly(total, n);
        assertThat(parts).hasSize(n);
        assertThat(parts.stream().reduce(Money::plus))
                .hasValue(total);
    }

    @Property
    void thePartsDifferByAtMostOneCent(
            @ForAll @BigRange(min = "-1000", max = "1000") @Scale(2)
            BigDecimal amount,
            @ForAll @IntRange(min = 1, max = 12) int n) {
        List<BigDecimal> cents = Split.fairly(new Money(amount, EUR), n)
                .stream().map(Money::amount).sorted().toList();
        assertThat(cents.getLast().subtract(cents.getFirst()))
                .isLessThanOrEqualTo(new BigDecimal("0.01"));
    }
```

</details>

> [!DEEPER] Going deeper
> `floorDiv` and `floorMod` matter for negative totals. Java's `/` and `%` round toward zero, so for -1 cent split two ways, `-1 / 2` is 0 and `-1 % 2` is -1, and the leftover would be negative. `Math.floorDiv(-1, 2)` is -1 and `Math.floorMod(-1, 2)` is 1, so the parts are 0.00 and -0.01, which add up and differ by one cent.
>
> jqwik mixes **edge cases**, such as zero, the bounds of each range and empty lists, into every run. Shrinking works on the generation: every value remembers how it was made, and jqwik shrinks it through the same generator, so a shrunk value still satisfies its generator's constraints. jqwik also stores a failing sample in a small database and tries it first on the next run, so a failure does not vanish when the next random sequence misses it.

### Generators for records and sealed types {#generators}

jqwik generates numbers, strings, lists, dates and `Optional`s by itself. For a type of your own you write an `Arbitrary<T>`, a generator, by combining built-in ones. `Combinators.combine(a, b).as(...)` builds a value from one value of each generator; Tally uses it for account names such as `Expenses:Food:Dining`. A transaction must balance, its postings adding up to zero. Filtering random postings until they balance would almost never succeed, and jqwik stops with an error when a filter rejects too many values. A generator should construct valid values instead: Tally's makes one to three random legs and computes the last one.

<details><summary>A generator that constructs balanced postings</summary>

```java id="balanced"
    /** One to three legs in a currency, and one that balances them. */
    static Arbitrary<List<Posting>> balanced(Currency currency) {
        Arbitrary<Posting> leg = Combinators
                .combine(accounts(), money(currency)).as(Posting::new);
        return Combinators.combine(leg.list().ofMinSize(1)
                        .ofMaxSize(3), accounts())
                .as((legs, other) -> {
                    Money sum = legs.stream().map(Posting::amount)
                            .reduce(Money::plus).orElseThrow();
                    var all = new ArrayList<>(legs);
                    all.add(new Posting(other, sum.negate()));
                    return List.copyOf(all);
                });
    }
```

</details>

A sealed hierarchy is generated with `Arbitraries.oneOf`, one generator per permitted record. Tally's `Status` has four cases (pending, cleared on a day, reconciled, voided), and a transaction cannot clear before it happened, so the generator makes the date first and then, with `flatMap`, everything that depends on it. `Arbitraries.frequencyOf` picks the kind of ledger entry by weight, 6 for a transaction, 2 for a balance assertion, 1 for a price and 1 for a comment. A property asks for a named generator with `@ForAll("ledgers")` and a method annotated `@Provide`.

<details><summary>Generators for a sealed type and for whole ledgers</summary>

```java id="sealed-gen"
    /** Every kind of status, each valid for a transaction on date. */
    static Arbitrary<Status> statuses(LocalDate date) {
        var later = Arbitraries.integers().between(0, 30)
                .map(date::plusDays);
        return Arbitraries.oneOf(
                Arbitraries.just(new Pending()),
                later.map(Cleared::new),
                Combinators.combine(later, words().filter(
                        w -> !w.isBlank())).as(Reconciled::new),
                words().filter(w -> !w.isBlank()).map(Voided::new));
    }

    static Arbitrary<Transaction> transactions(
            Arbitrary<LocalDate> dates) {
        return dates.flatMap(date -> Combinators.combine(
                words(), statuses(date),
                currencies().flatMap(LedgerArbitraries::balanced))
                .as((text, status, postings) -> new Transaction(
                        date, text, status, postings)));
    }

    static Arbitrary<Entry> entries(Arbitrary<Transaction> txs) {
        return Arbitraries.frequencyOf(
                Tuple.of(6, txs),
                Tuple.of(2, assertions()),
                Tuple.of(1, prices()),
                Tuple.of(1, words().map(Comment::new)));
    }

    public static Arbitrary<Ledger> ledgers() {
        return entries(transactions()).list().ofMaxSize(12)
                .map(Ledger::new);
    }
```

</details>

> [!IMPORTANT]
> A property is a specification. "For all totals and all $n$, the parts add up to the total" says what any correct split must satisfy, and nothing about how it works. Most useful properties have one of four shapes: an **invariant** (something that always holds), a **round trip** (printing and then parsing gives the value back), an **oracle** (two independent implementations agree), and a **law** (an algebraic rule such as associativity).

### Properties of every ledger {#ledger}

Example-based tests check one sample ledger; properties check every ledger that the generators above can build, with all four kinds of entry, three currencies, voided transactions and failing balance assertions. Four properties state what must hold however a ledger was built, one of each shape.

1. **An invariant.** In double-entry bookkeeping money is never created or destroyed, so a ledger's postings add up to zero in each currency.
2. **An oracle.** `Ledger.state()` computes balances with a fold over the entries, while `lines()` flattens transactions into postings. The two are written independently, so summing `lines()` per account and currency and comparing with `state().balances()` makes each an oracle for the other.
3. **A law.** A ledger with every transaction followed by its reversal has a zero balance in every account.
4. **A round trip.** `LedgerPrinter` writes entries in the text format that Tally's parser reads, and parsing the printed text must give the same ledger back.

<details><summary>The invariant, and the report of all four properties</summary>

```java id="zero"
    @Property(tries = 300)
    void postingsSumToZeroInEveryCurrency(
            @ForAll("ledgers") Ledger ledger) {
        var totals = ledger.lines().collect(groupingBy(
                line -> line.amount().currency(),
                reducing(BigDecimal.ZERO,
                         line -> line.amount().amount(),
                         BigDecimal::add)));
        assertThat(totals.values())
                .allSatisfy(total -> assertThat(total).isZero());
    }
```

```text id="ledger-out" output-of="ledgerprops"
LedgerInvariants
  ok     postingsSumToZeroInEveryCurrency
  ok     reversingEveryTransactionCancelsEveryBalance
  ok     aPrintedLedgerParsesBack
  ok     theStateFoldAgreesWithTheLines
```

</details>

The first round trip generated every kind of status and failed, after 9 shrinking steps, with one transaction on 1 January 2026 cleared on 2 January.

<details><summary>The failing round trip</summary>

```text id="print-out" output-of="showprint"
PrintAnyLedgerProperties
  FAILED aPrintedLedgerParsesBack
         IllegalArgumentException: cannot write Cleared[on=2026-01-02]
         Shrunk Sample (9 steps)
         -----------------------
           ledger:
             Ledger[entries=[Transaction[date=2026-01-01, description=,
               status=Cleared[on=2026-01-02],
               postings=[Posting[account=Assets, amount=0.00 EUR],
               Posting[account=Assets, amount=0.00 EUR]]]]]
```

</details>

The file format has two flags, `*` for cleared on the transaction's date and `!` for pending, so it cannot express a later clearing, a reconciliation or a voided transaction. The printer refuses such entries rather than lose their status silently, and the property is stated for the ledgers the format can express, whose generator maps every other status to one the format can write. All four properties then hold for 300 generated ledgers each. The counterexample revealed a limit of the file format.

<details><summary>The round-trip property over printable ledgers</summary>

```java id="round-trip"
    @Property(tries = 300)
    void aPrintedLedgerParsesBack(@ForAll("printable") Ledger ledger) {
        var errors = new ArrayList<String>();
        var text = LedgerPrinter.print(ledger);
        assertThat(Ledger.parse(text, errors::add)).isEqualTo(ledger);
        assertThat(errors).isEmpty();
    }
```

</details>

<Quiz id="q3" />

## Generating for laws {#laws}

The monoid, functor and monad laws of [the patterns behind the types](/monoids-functors-monads#laws-as-tests) make natural properties, and whether they find anything depends on their generators. A law about `Result`, the success-or-error type of [errors as values](/errors-as-values#result-type), that only ever sees successes has tested half of the type.

A generator for a sealed type should produce every case, at rates that suit the test. For `Result`, `frequencyOf` with weights 3 and 1 makes $3 / (3 + 1) = 75\%$ of the values `Ok` and 25% `Err`, and a generic method reuses it for any value and error types. For `Maybe`, the sum-type `Optional` of [Optional done right](/optional-done-right), `injectNull(0.25)` on the integer generator, mapped with `Maybe::ofNullable`, makes a quarter of the values `Nothing`.

The monad laws quantify over functions as well as values. Associativity of `flatMap` says that `m.flatMap(f).flatMap(g)` equals `m.flatMap(x -> f.apply(x).flatMap(g))` for every `m`, `f` and `g`, and a law checked only with `x -> Result.ok(x + 1)` never sees a step that returns an error. jqwik's `Functions.function(...)` generates random pure functions: for each input the function returns a value from a given generator, and the same value whenever it sees that input again. A named interface for each kind of function, such as `ToResult`, keeps the properties readable.

<details><summary>Generators for Result, Maybe and functions that return them</summary>

```java id="law-domain"
    /** Both cases of the sealed type, at rates that suit a test. */
    static <T, E> Arbitrary<Result<T, E>> results(
            Arbitrary<T> values, Arbitrary<E> errors) {
        return Arbitraries.frequencyOf(
                Tuple.of(3, values.map(Result::<T, E>ok)),
                Tuple.of(1, errors.map(Result::<T, E>err)));
    }

    @Provide
    Arbitrary<Result<Integer, String>> integerResults() {
        return results(Arbitraries.integers(),
                       Arbitraries.of("bad", "worse"));
    }

    @Provide
    Arbitrary<Maybe<Integer>> maybes() {
        return Arbitraries.integers().injectNull(0.25)
                .map(Maybe::ofNullable);
    }

    /** Named, so that a parameter's type says what it generates. */
    public interface ToResult
            extends Function<Integer, Result<Integer, String>> { }

    public interface ToMaybe
            extends Function<Integer, Maybe<Integer>> { }

    @Provide
    Arbitrary<ToResult> toResults() {
        return Functions.function(ToResult.class)
                .returning(integerResults());
    }

    @Provide
    Arbitrary<ToMaybe> toMaybes() {
        return Functions.function(ToMaybe.class).returning(maybes());
    }
```

</details>

These generators live in a **domain**, a class that extends `DomainContextBase`. A property class annotated `@Domain(LawDomain.class)` gets its generators by type, so a parameter needs only `@ForAll`. Naming a domain replaces jqwik's defaults, so the class also names the global domain to keep the generators for `int`, `String` and the other built-in types.

<details><summary>The associativity laws for Result and Maybe</summary>

```java id="law-props"
@Domain(LawDomain.class)
@Domain(DomainContext.Global.class)       // keep int, String, ...
class LawProperties {

    @Property
    void resultBindIsAssociative(@ForAll Result<Integer, String> m,
                                 @ForAll ToResult f,
                                 @ForAll ToResult g) {
        assertThat(m.flatMap(f).flatMap(g))
                .isEqualTo(m.flatMap(x -> f.apply(x).flatMap(g)));
    }

    @Property
    void maybeBindIsAssociative(@ForAll Maybe<Integer> m,
                                @ForAll ToMaybe f,
                                @ForAll ToMaybe g) {
        assertThat(m.flatMap(f).flatMap(g))
                .isEqualTo(m.flatMap(x -> f.apply(x).flatMap(g)));
    }
```

</details>

A generator can be wrong in a way that makes every property pass, for example by never producing an error. jqwik's statistics catch this: `Statistics.label("case").collect(...)` labels each try, and `coverage` fails the property if a label is too rare. This property tests the test data. With weights 3 and 1 the expected shares, 75% and 25%, are comfortably above the required 60% and 15%.

<details><summary>A property that checks the generator's coverage</summary>

```java id="coverage"
    @Property
    void theGeneratorMakesBothCases(
            @ForAll Result<Integer, String> result) {
        Statistics.label("case")
                .collect(result.isOk() ? "Ok" : "Err")
                .coverage(cases -> {
                    cases.check("Ok").percentage(p -> p > 60);
                    cases.check("Err").percentage(p -> p > 15);
                });
    }
```

</details>

<Quiz id="q4" />

## Testing a combiner without a parallel stream {#combiners}

A collector or gatherer with a combiner promises that collecting a list in pieces and combining the pieces gives the same result as collecting it in one go. [Custom collectors](/custom-collectors#testing) checked this by splitting a list in two, and [gatherers](/stream-gatherers#parallel) by comparing a parallel stream with a sequential one. Both leave gaps. One split never checks that the combiner is associative, which a parallel stream relies on when it combines many pieces in a tree. And a parallel stream chooses its own splits, from the input size and the number of cores, so a test that relies on it may pass on one machine and fail on another.

Take run-length encoding, which turns `[a, a, b]` into `[a x2, b x1]`. The accumulator adds each element as a run of one, merged into the last run when the values are equal. The first draft of the combiner simply appends the right chunk's runs to the left chunk's list.

<details><summary>The first draft of the run-length collector</summary>

```java id="runs-draft"
    /** First draft: the combiner appends one chunk to the other. */
    public static <T> Collector<T, ?, List<Run<T>>> draft() {
        return Collector.<T, List<Run<T>>, List<Run<T>>>of(
                ArrayList::new, Runs::add,
                (left, right) -> {
                    left.addAll(right);
                    return left;
                },
                List::copyOf);
    }
```

</details>

The test makes the splitting explicit. `Chunks.cut` cuts a list at generated points; repeated points make empty chunks, which check that a fresh container behaves as an identity. `Chunks.collect` then does what a parallel stream does, deterministically: one container per chunk, combined either from the left, $(c_1 + c_2) + c_3$, or from the right, $c_1 + (c_2 + c_3)$.

![At the top, the list 0, 0, 1 is cut into three chunks: 0, then 0, then 1. Below on the left, the grouping from the left combines the first two chunks and then the third; below on the right, the grouping from the right combines the last two chunks and then the first. Under each grouping, the draft combiner gives 0 x1, 0 x1, 1 x1 and the fixed combiner gives 0 x2, 1 x1. A note at the bottom says that a sequential stream gives 0 x2, 1 x1 and never calls the combiner.](figures/chunks.svg)

*Figure 3. Explicit chunks in both groupings. The draft combiner fails at the seam between the two zeros, while a sequential stream never reaches the combiner.*

<details><summary>Chunks.collect and the property that uses it</summary>

```java id="chunks-collect"
    /**
     * Collects each chunk into its own container and combines them,
     * as ((c1 + c2) + c3) + ... or as c1 + (c2 + (c3 + ...)).
     */
    public static <T, A, R> R collect(Collector<T, A, R> collector,
            List<List<T>> chunks, boolean fromTheRight) {
        List<A> parts = new ArrayList<>();
        for (List<T> chunk : chunks) {
            A part = collector.supplier().get();
            chunk.forEach(t -> collector.accumulator().accept(part, t));
            parts.add(part);
        }
        var combine = collector.combiner();
        A all = fromTheRight
                ? parts.reversed().stream()
                       .reduce((right, left) ->
                               combine.apply(left, right))
                       .orElseThrow()
                : parts.stream().reduce(combine).orElseThrow();
        return collector.finisher().apply(all);
    }
```

```java id="runs-prop"
    @Property
    void encodingIgnoresHowTheInputIsCut(
            @ForAll List<@IntRange(max = 2) Integer> xs,
            @ForAll @Size(max = 4)
            List<@IntRange(max = 30) Integer> cuts) {
        List<Run<Integer>> whole = xs.stream().collect(Runs.encode());
        var chunks = Chunks.cut(xs, cuts);
        assertThat(Chunks.collect(Runs.encode(), chunks, false))
                .isEqualTo(whole);
        assertThat(Chunks.collect(Runs.encode(), chunks, true))
                .isEqualTo(whole);
    }
```

</details>

The property compares both groupings with the sequential result, so it checks agreement and associativity at once. Values between 0 and 2 make runs likely, and up to four cuts between 0 and 30 put seams anywhere in a short list. Run against the draft, grouped from the left, it fails:

```text id="runs-out" output-of="showruns"
RunsDraftProperties
  FAILED encodingIgnoresHowTheInputIsCut
         AssertionFailedError: expected: [0 x2]
          but was: [0 x1, 0 x1]
         Shrunk Sample (13 steps)
         ------------------------
           xs: [0, 0]
           cuts: [1]
         Original Sample
         ---------------
           xs: [1, 2, 0, 0, 0, 2, 1, 1, 2, 0, 2, 2, 2, 2, 0, 1, 1, 0,
             2, 2, 0, 1, 2, 1, 0, 2]
           cuts: [9, 1, 13]
```

In the original sample of 26 elements, the cut at 13 falls inside a run of four 2s. After 13 shrinking steps the counterexample is minimal: `[0, 0]`, cut after the first element. The whole list is one run of two, but the draft gives two runs of one, because it never merges the runs that meet at a seam. A sequential stream never calls the combiner, so every example-based test passes, and a parallel stream fails only when it happens to split inside a run. The fixed combiner, `Runs.merge`, merges the last run on the left with the first on the right when their values are equal, and the accumulator uses the same method.

A gatherer with a combiner makes the same promise. `Chunks.gather` integrates each chunk into its own state, combines the states and runs the finisher once, and the gatherer `Runs.longest`, which uses the same merge, passes the same property. A real parallel stream still deserves a property, with inputs large enough to be split (the chapter's tests use up to 5000 elements), for what chunks cannot see, such as a collector's declared characteristics. It is a poor way to find combiner bugs.

<Quiz id="q5" />

## Approval tests for reports {#approval}

A report is a pure function from data to text, but a dozen lines of expected output inside a Java string are hard to read and harder to update. An **approval test**, a close relative of the snapshot test, keeps the expected text in a file next to the tests. The first run has nothing to compare with, so it fails and writes what it received to a file. Some snapshot tools instead record the first output and pass, which leaves the review to whoever reads the commit. A person reads the file and, if it is right, renames it to mark it approved. From then on the test fails whenever the text changes, and writes the new text next to the approved file for a diff tool.

No library is needed. The helper is a record, `Approvals`, whose only component is a directory. `verify(name, received)` compares the text with `name.approved.txt`. On a mismatch it writes `name.received.txt` and throws opentest4j's `AssertionFailedError`, the exception JUnit's own assertions throw, with both texts attached, so an IDE offers its side-by-side comparison. A test is one line per report.

<details><summary>The approval helper and a test that uses it</summary>

```java id="approvals"
/**
 * Approval testing in one class: the text a test produces must equal
 * a file that a person has read and approved. On a mismatch the new
 * text is written next to it as NAME.received.txt, for a diff tool;
 * approving it is renaming it to NAME.approved.txt.
 */
public record Approvals(Path directory) {

    public void verify(String name, String received)
            throws IOException {
        Path approved = directory.resolve(name + ".approved.txt");
        Path pending = directory.resolve(name + ".received.txt");
        String expected = Files.exists(approved)
                ? Files.readString(approved) : null;
        if (received.equals(expected)) {
            Files.deleteIfExists(pending);         // nothing to review
            return;
        }
        Files.createDirectories(directory);
        Files.writeString(pending, received);
        String see = "; see " + pending.getFileName();
        throw new AssertionFailedError(expected == null
                        ? "nothing approved yet" + see
                        : firstDifference(expected, received, see),
                expected, received);
    }

    /** Where the texts part, shown as in a diff. */
    static String firstDifference(String expected, String received,
                                  String see) {
        List<String> a = expected.lines().toList();
        List<String> b = received.lines().toList();
        int i = 0;
        while (i < a.size() && i < b.size()
                && a.get(i).equals(b.get(i))) {
            i++;
        }
        return "line " + (i + 1) + " differs" + see
                + "\n- " + (i < a.size() ? a.get(i) : "(end)")
                + "\n+ " + (i < b.size() ? b.get(i) : "(end)");
    }
}
```

```java id="approve"
    // Relative to the module: Gradle runs tests there.
    static final Approvals APPROVALS =
            new Approvals(Path.of("src/test/resources/approved"));

    @Test
    void theSampleReport() throws IOException {
        Ledger sample = Ledger.fromResource("/sample.ledger", e -> { });
        APPROVALS.verify("balance-report",
                         BalanceReport.render(sample));
    }
```

</details>

<details><summary>The approved balance report of the sample ledger</summary>

```text id="report-out" output-of="reportdemo"
Balances
  Assets:Checking                976.30 EUR
  Expenses:Food:Dining            86.50 EUR
  Expenses:Food:Groceries        373.70 EUR
  Expenses:Rent                  950.00 EUR
  Expenses:Travel                420.00 EUR
  Income:Salary                -2500.00 EUR
  Liabilities:Card              -306.50 EUR
Assertions
  2026-01-31 Assets:Checking: holds
  2026-03-31 Assets:Checking: holds
  2026-03-31 Liabilities:Card: off by -6.50 EUR
  2026-03-31 Assets:Savings: unknown account
```

</details>

Suppose a change moves a number. Below, the approved file says the card is off by -6.00 EUR and the code now produces -6.50 EUR, on line 12 of the report. The test fails, names the received file, and shows both versions of the first differing line, in the style of a diff.

<details><summary>The failure report</summary>

```text id="approval-out" output-of="showapproval"
StaleApprovalTest
  FAILED theReportChanged()
         AssertionFailedError: line 12 differs; see report.received.txt
         -   2026-03-31 Liabilities:Card: off by -6.00 EUR
         +   2026-03-31 Liabilities:Card: off by -6.50 EUR
```

</details>

Approval tests suit output that people read: reports, generated code, error messages, e-mails. They check everything at once, including layout, which is their strength and their weakness: a change in a column width fails every report with that column, and each diff needs a look. Keep the output deterministic. Sort whatever has no order of its own, such as the keys of a `HashMap`, and replace anything that changes between runs, such as the time, with a placeholder before comparing, using a function called a scrubber.

<Quiz id="q6" />

## Testing concurrent code {#concurrent}

A concurrent test whose outcome depends on timing is only a sample: it passes or fails depending on the machine, the load and luck. Three techniques make such tests deterministic, and all three follow the lesson of the [first section](#pure): make the hidden inputs explicit.

- **Inject the clock.** Code that calls `Instant.now()` cannot be tested at the moment a cache entry expires. Code that asks a `java.time.Clock` it was given can be handed a clock that moves only when the test says so.
- **Inject the executor.** Code that receives an `Executor` can be given `Runnable::run`, which runs each task at once on the caller's thread, or a virtual-thread executor when real concurrency is the point.
- **Order events with latches.** A [`CountDownLatch`](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#latch-barrier) holds a task at a known point until the test releases it. A `Thread.sleep` only makes a race less likely, and slows every run.

Here is a cache of exchange rates that uses all three. `RateCache` fetches a rate at most once per time to live, however many threads ask at once, by storing the future of a fetch instead of its result. The source, the clock, the executor and the time to live are constructor arguments. `rate` calls `ConcurrentHashMap.compute`, which runs its function atomically for one key: a fresh entry stays, and otherwise a new fetch starts with [`CompletableFuture.supplyAsync`](/completablefuture-async-pipelines#starting) on the injected executor, stored with the current time. Every caller then joins the entry's future. An entry is fresh while its fetch has not failed and the clock is before its creation time plus the time to live.

<details><summary>The rate cache</summary>

```java id="cache"
    private final Source source;
    private final Clock clock;
    private final Executor executor;
    private final Duration ttl;
    private final ConcurrentHashMap<String, Cached> cache =
            new ConcurrentHashMap<>();

    public RateCache(Source source, Clock clock, Executor executor,
                     Duration ttl) {
        this.source = source;
        this.clock = clock;
        this.executor = executor;
        this.ttl = ttl;
    }

    public BigDecimal rate(String pair) {
        Cached entry = cache.compute(pair, (key, old) ->
                old != null && fresh(old) ? old
                        : new Cached(fetch(key), clock.instant()));
        return entry.rate().join();
    }

    private boolean fresh(Cached entry) {
        return !entry.rate().isCompletedExceptionally()
                && clock.instant()
                        .isBefore(entry.fetchedAt().plus(ttl));
    }

    private CompletableFuture<BigDecimal> fetch(String pair) {
        return CompletableFuture.supplyAsync(() -> {
            try {
                return source.fetch(pair);
            } catch (Exception e) {
                throw new IllegalStateException(pair + ": " + e, e);
            }
        }, executor);
    }
```

</details>

A fake clock takes a dozen lines: a `Clock` subclass whose `instant()` returns a field that only `advance` changes. With it and the direct executor, the expiry test has no threads and no waiting. The time to live is 5 minutes. The test asks for a rate, moves the clock 4 minutes, asks again and checks for 1 fetch. After one more minute the clock stands exactly at the creation time plus 5 minutes, `isBefore` is false, and the rate is fetched again: 2 fetches. A second test checks that a failed fetch is not kept, with a source that throws on its first call only.

<details><summary>The fake clock and the expiry test</summary>

```java id="fake-clock"
/** A clock that moves only when the test says so. */
public final class FakeClock extends Clock {

    private volatile Instant now =
            Instant.parse("2026-01-01T09:00:00Z");

    public void advance(Duration by) {
        now = now.plus(by);
    }

    @Override
    public Instant instant() {
        return now;
    }

    @Override
    public ZoneId getZone() {
        return ZoneOffset.UTC;
    }

    @Override
    public Clock withZone(ZoneId zone) {
        throw new UnsupportedOperationException();
    }
}
```

```java id="expiry"
    @Test
    void aRateIsFetchedAgainOnlyAfterItExpires() {
        var cache = new RateCache(pair -> {
            fetches.incrementAndGet();
            return new BigDecimal("0.92");
        }, clock, DIRECT, TTL);

        cache.rate("USD/EUR");
        clock.advance(Duration.ofMinutes(4));
        cache.rate("USD/EUR");
        assertThat(fetches).hasValue(1);

        clock.advance(Duration.ofMinutes(1));
        cache.rate("USD/EUR");
        assertThat(fetches).hasValue(2);
    }
```

</details>

The concurrent case needs real threads, and [virtual threads](/java-virtual-threads) (Java 21) make a thousand callers cheap. The fetch runs on a virtual thread of its own, started through `Thread.ofVirtual()::start`, which fits `Executor` because the `Thread` it returns is ignored. The fetch counts down `inside` and then blocks on `release`, so it is certainly running when the test gets past `inside.await()`. The test then releases it, and leaving the try-with-resources block closes the executor, which waits for every caller (an `ExecutorService` is `AutoCloseable` since Java 19).

```java id="latch"
    @Test
    @Timeout(10)
    void concurrentCallersShareOneFetch() throws Exception {
        var inside = new CountDownLatch(1);
        var release = new CountDownLatch(1);
        var cache = new RateCache(pair -> {
            fetches.incrementAndGet();
            inside.countDown();
            release.await();                  // hold the fetch open
            return new BigDecimal("0.92");
        }, clock, Thread.ofVirtual()::start, TTL);

        List<Future<BigDecimal>> callers = new ArrayList<>();
        try (var pool = Executors.newVirtualThreadPerTaskExecutor()) {
            for (int i = 0; i < 1_000; i++) {
                callers.add(pool.submit(() -> cache.rate("USD/EUR")));
            }
            inside.await();                   // one fetch is running
            release.countDown();
        }                                     // close() waits for all
        for (Future<BigDecimal> caller : callers) {
            assertThat(caller.get()).isEqualByComparingTo("0.92");
        }
        assertThat(fetches).hasValue(1);
    }
```

![Two columns of boxes with time running downward. In the test thread's column, the test submits 1000 callers, then inside.await() returns, then it calls release.countDown(), then close() waits for all callers, and finally it asserts 0.92 and 1 fetch. In the column of the fetch's virtual thread, the fetch calls inside.countDown(), then release.await() blocks, and once released it returns 0.92. A dashed arrow goes from inside.countDown() to the end of the test's wait, and another from release.countDown() to the release of the fetch. A note at the bottom says that early callers wait on the entry's future, late callers find it completed, and all get 0.92.](figures/latch-timeline.svg)

*Figure 4. The latches fix one order: the fetch has started before the test releases it. Everything else may interleave freely, and the assertions hold for every interleaving.*

The test does not know how many callers arrived during the fetch and how many after it, and it does not need to. Under every schedule, each of the 1000 callers gets 0.92 and there is exactly 1 fetch: early callers wait for the entry's future, and later ones find a fresh, completed entry. That is the rule for concurrent tests. Assert only what holds in every interleaving, and use latches to make the interesting interleaving happen; the assertion must hold without their help. `@Timeout(10)` interrupts the test after 10 seconds, which turns a deadlock into a failure when the blocked code responds to interrupts, as latch waits do. `CompletableFuture.join` does not respond to them, so a test that can hang there needs the `SEPARATE_THREAD` thread mode of `@Timeout`, which fails on time in every case.

> [!DEEPER] Going deeper
> `ConcurrentHashMap.compute` runs its function atomically, and while it runs, other threads' updates to the map may be blocked (the JDK's implementation locks the part of the table that holds the key). So the function must be short, and it must not modify the map at all. `RateCache` keeps it short by storing a future: with an asynchronous executor, the function only starts the fetch, and the slow call happens outside the lock. Storing the rate itself would call the source inside `compute`, and every caller whose key shares that part of the table would wait for the web service. With the direct executor the fetch does run inside `compute`, which is harmless in a single-threaded test. `computeIfAbsent` would not do, because an expired entry must be replaced while it is still present. A failed fetch leaves a future that completed exceptionally: callers already waiting receive the `CompletionException`, and `fresh` treats the entry as stale, so the next caller starts a new fetch.

### Structured concurrency {#structured}

Structured concurrency is a preview API in Java 25 (JEP 505), so code that uses it compiles and runs only with `--enable-preview`. A [scope](/structured-concurrency#scope) guarantees that no subtask outlives it, and that makes new properties testable. `Quotes.first` asks several sources at once and returns the first successful answer: it opens a scope with the joiner `anySuccessfulResultOrThrow` and a timeout, forks one subtask per source, and joins. The scope cancels the losers.

<details><summary>Quotes.first, the first answer with a deadline</summary>

```java id="quotes"
    /** The first successful answer; the others are cancelled. */
    public static <T> T first(List<? extends Callable<T>> sources,
                              Duration deadline)
            throws InterruptedException {
        try (var scope = StructuredTaskScope.open(
                Joiner.<T>anySuccessfulResultOrThrow(),
                config -> config.withTimeout(deadline))) {
            sources.forEach(scope::fork);
            return scope.join();
        }
    }
```

</details>

Its tests use two sources. The slow one starts and then waits on a latch that never opens, so only an interrupt, which is how a scope cancels a subtask, can end it. The fast one answers 42, but only after the slow one has started, so there is always something to cancel. Both count down a latch `finished` when they end. The tests assert what the scope promises, without timing: the winner's answer is returned, the loser was interrupted, and when `first` returns both subtasks have ended, so `finished.getCount()` is already zero. With two sources that never answer and a deadline of 100 milliseconds, only the deadline can end the scope, and the test expects the scope's own unchecked `StructuredTaskScope.TimeoutException` with certainty, using AssertJ's `assertThatThrownBy(() -> ...)` and `isInstanceOf`. A fourth test checks that when every source fails, `join` throws a `FailedException` whose cause is the sources' `IOException`. All four pass.

<details><summary>The two sources, the cancellation tests and the report</summary>

```java id="quote-sources"
    /** Starts, then waits until it is interrupted. */
    final Callable<Integer> slow = () -> {
        try {
            slowStarted.countDown();
            new CountDownLatch(1).await();       // never opens
            return 0;
        } catch (InterruptedException e) {
            interrupted.set(true);
            throw e;
        } finally {
            finished.countDown();
        }
    };

    /** Answers, but only once the slow source is surely running. */
    final Callable<Integer> fast = () -> {
        try {
            slowStarted.await();
            return 42;
        } finally {
            finished.countDown();
        }
    };
```

```java id="quote-cancel"
    @Test
    void theFirstAnswerWinsAndTheOthersAreInterrupted()
            throws Exception {
        assertThat(Quotes.first(List.of(slow, fast), LONG))
                .isEqualTo(42);
        assertThat(interrupted).isTrue();
    }

    @Test
    void noSubtaskOutlivesTheScope() throws Exception {
        Quotes.first(List.of(slow, fast), LONG);
        assertThat(finished.getCount()).isZero();    // no waiting
    }
```

```text id="quotes-out" output-of="runquotes"
QuotesTest
  ok     whenEverySourceFailsAFailureIsReported()
  ok     noSubtaskOutlivesTheScope()
  ok     aDeadlineEndsAScopeThatWouldWaitForever()
  ok     theFirstAnswerWinsAndTheOthersAreInterrupted()
```

</details>

<Quiz id="q7" />

<Quiz id="q8" />

## Problem: the cache with two pairs {#exercise}

**Problem.** A `RateCache` has a time to live of 5 minutes, a fake clock and the direct executor. The test asks for USD/EUR at minute 0 and for GBP/EUR at minute 2. Then it asks for both pairs one nanosecond before minute 5, again at minute 5 exactly, and again at minute 7. How many fetches does the source see in total?

> [!SOLUTION] Show solution
>
> 1. Each pair has its own entry with its own creation time, so count the pairs separately. An entry is fresh while the clock is strictly before its creation time plus 5 minutes.
> 2. USD/EUR is fetched at minute 0 and is fresh until just before minute $0 + 5 = 5$, so it is reused one nanosecond before minute 5. At minute 5 exactly `isBefore` is false, so it is fetched again, fresh until minute $5 + 5 = 10$, and reused at minute 7. That makes 2 fetches.
> 3. GBP/EUR is fetched at minute 2 and is fresh until just before minute $2 + 5 = 7$. It is reused one nanosecond before minute 5 and at minute 5, and fetched again at minute 7 exactly. That makes 2 fetches.
> 4. In total the source sees
>
>    $$2 + 2 = 4$$
>
>    fetches. A boundary test needs exactly these moments, just before, exactly at and after the time to live, and the fake clock places them precisely.

The [next chapter](/performance-of-modern-java) asks how fast correct code is, and measuring speed with JMH needs the same care about hidden inputs as testing concurrent code.
