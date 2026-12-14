---
title: "Functional Architecture: Functional Core, Imperative Shell"
slug: "functional-architecture"
date: "2026-12-14"
updated: "2026-12-14"
description: "How to arrange a whole Java program so that most of it is pure: a functional core that returns its decisions as data, a thin imperative shell, dependencies passed as functions, event sourcing as a fold, and ports and adapters built from records and functional interfaces."
tags: [java, functional-programming, architecture, functional-core, dependency-injection, event-sourcing, hexagonal-architecture, records]
series: "Java"
series_order: 64
teaches: [pure-functions-and-referential-transparency, functional-core-imperative-shell, dependency-injection-with-functions, event-sourcing-as-fold, hexagonal-architecture-with-records, frameworks-and-functional-design]
mentions: [inversion-of-control, folds, currying-and-partial-application, mapmulti, record-patterns, bigdecimal-scale-and-rounding, builtin-gatherers, wildcards-extends-super, atomic-variables-and-cas, virtual-thread-executor, jdk-httpserver, property-based-testing, pure-function-testing, result-type, designing-immutable-classes]
prerequisites: [records, sealed-interfaces-with-records, pattern-matching-switch, functional-interface, folds]
merged_from: []
---

The chapters so far worked at the scale of one function or one type. This chapter works at the scale of a whole program. A real application reads files, answers requests, looks at the clock and writes to disks, so it cannot be pure as a whole. It can still be arranged so that nearly all of its decisions are made by pure functions, while a thin outer layer does the reading and writing. The arrangement needs no framework. It is built from the pieces of the earlier chapters: records, sealed interfaces, pattern matching, functional interfaces and folds.

**Prerequisites:** [records](/java-records), [sealed types](/sealed-types) and [record patterns](/record-and-unnamed-patterns) for the data, [functional interfaces](/java-functional-interfaces) for the dependencies, and [folds](/recursion-folds-and-trampolines) for event sourcing. Money is a `BigDecimal`, as in [dates, money and big numbers](/dates-money-and-big-numbers).

## Pure functions in real code {#purity}

A **pure function** computes its result from its arguments and does nothing else, as the [first functional chapter](/introduction-to-functional-programming-in-java) put it. Business code rarely starts out that way. Here is a job that reminds its user of bills that are due soon or overdue, written the way such code is usually written. Each line of the bills file holds a payee, an amount and a due date, separated by commas.

```java id="impure"
    static void remind(Path bills) throws IOException {
        LocalDate today = LocalDate.now();                  // input
        for (String line : Files.readAllLines(bills)) {     // input
            String[] f = line.split(",");
            LocalDate due = LocalDate.parse(f[2]);
            long days = ChronoUnit.DAYS.between(today, due);
            if (days < 0) {
                BigDecimal fee = new BigDecimal(f[1])
                        .multiply(new BigDecimal("0.02"));
                System.out.println("OVERDUE " + f[0]         // output
                        + ", fee " + fee);
            } else if (days <= 3) {
                System.out.println("due soon: " + f[0]);    // output
            }
        }
    }
```

The method mixes four kinds of work. It reads the clock and a file (inputs), splits and parses lines (a format), decides what is overdue and what the late fee is (the business rules), and prints (output). Only the rules are the reason the method exists, and they are the hardest part to test. A test has to create a file, cannot choose what "today" is, and must capture standard output to see the result. Whether a bill counts as overdue depends on the day the test happens to run.

The rules themselves are simple. What makes them hard to test is that they are tangled with the inputs and the output. Move the inputs into parameters and the output into the return value, and what remains is pure. The data becomes a record `Bill` with a `parse` method for one line of the file. The decisions become a sealed interface `Action` with two records: `Overdue` carries a bill and its fee, and `DueSoon` carries a bill and the number of days left.

<details><summary>The Bill record and the Action type</summary>

```java id="data"
    public record Bill(String payee, BigDecimal amount, LocalDate due) {

        /** Parses "payee,amount,due". */
        public static Bill parse(String line) {
            String[] f = line.split(",");
            return new Bill(f[0], new BigDecimal(f[1]),
                            LocalDate.parse(f[2]));
        }
    }

    /** What the core decides; the shell carries it out. */
    public sealed interface Action {
        record Overdue(Bill bill, BigDecimal fee) implements Action { }
        record DueSoon(Bill bill, long days) implements Action { }
    }
```

</details>

The core then decides what should happen and says so with values:

```java id="core"
    static final BigDecimal FEE_RATE = new BigDecimal("0.02");

    /** Pure: the same bills and day always give the same actions. */
    public static List<Action> plan(List<Bill> bills, LocalDate today) {
        return bills.stream()
                .<Action>mapMulti((bill, out) -> {
                    long days =
                            ChronoUnit.DAYS.between(today, bill.due());
                    if (days < 0) {
                        out.accept(new Action.Overdue(bill, fee(bill)));
                    } else if (days <= 3) {
                        out.accept(new Action.DueSoon(bill, days));
                    }
                })
                .toList();
    }

    static BigDecimal fee(Bill bill) {
        return bill.amount().multiply(FEE_RATE)
                .setScale(2, RoundingMode.HALF_EVEN);
    }
```

`plan` walks the bills with [`mapMulti`](/stream-intermediate-operations#mapmulti), which lets each bill emit zero or one action. A bill whose due date has passed gives an `Overdue`, a bill due within three days gives a `DueSoon`, and any other bill gives nothing. The fee is 2% of the amount, rounded to cents with `HALF_EVEN`. For an electricity bill of 84.20 the exact fee is $84.20 \times 0.02 = 1.684$, which rounds to 1.68. The impure method printed 1.6840 for the same bill, because `BigDecimal.multiply` adds the scales of its operands: two decimal places times two decimal places gives four. The rewrite therefore also fixed a formatting bug, which became visible once the rule was a function of its own.

> [!DEFINITION] Referential transparency
> An expression is **referentially transparent** if it can be replaced by its value without changing what the program does. A call of a pure function is referentially transparent: called twice with the same arguments, it returns equal results wherever and whenever it runs, and it changes nothing that the caller can observe.

The definition has consequences that interviewers like to probe.

- Reading the clock, a random number generator, a file, an environment variable or a mutable static field makes a method impure even if it writes nothing, because its result then depends on a hidden input. `LocalDate.now()` is the hidden input of `remind`.
- Writing anywhere the caller can see (a field, a file, the console, a log) is a side effect. A log line is harmless in practice, but strictly speaking it makes a method impure.
- Mutation that nobody outside can see does not count. `plan` fills its result through a consumer, and a pure method may fill a local `ArrayList` before returning it. Purity is about what the caller can observe.
- "Equal results" means equal by `equals`. Each call of `plan` builds a new list, so two calls return distinct objects that compare equal. Code that compares results with `==` can tell the calls apart, which is one more reason to compare values with `equals`.
- A method that always throws for the same bad arguments is still deterministic, and it is usually counted as pure. The possible failure is invisible in its return type, though, and [errors as values](/errors-as-values) turns it into a returned value instead.

A test of `plan` is now a function call with a list of bills and a date, followed by an assertion on the returned list. It needs no file, no clock, no captured output and no mocking library. A mock fakes the dependencies of a method, and a pure function has no dependencies to fake, only arguments. The test below passes a gas bill of 50.00 that was due the day before, which gets a fee of 1.00, a tax bill due in three days, which gets a `DueSoon`, and a car bill due in four days, which gets nothing.

<details><summary>A test of the core with three bills</summary>

```java id="pure-test"
    @Test
    void theCoreNeedsNoMocks() {
        var late = bill("Gas", "50.00", DAY.minusDays(1));
        var soon = bill("Tax", "10.00", DAY.plusDays(3));
        var later = bill("Car", "99.00", DAY.plusDays(4));
        assertThat(Reminders.plan(List.of(late, soon, later), DAY))
                .containsExactly(
                        new Action.Overdue(late,
                                           new BigDecimal("1.00")),
                        new Action.DueSoon(soon, 3));
    }
```

</details>

<Quiz id="q1" />

## Functional core, imperative shell {#core-shell}

Purity has to stop somewhere. The bills live in a file, today is today, and the reminders must reach a person. These effects move into a thin outer layer, the **shell**, which does only three things: it gathers the inputs, calls the core, and carries out the core's decisions. Gary Bernhardt named this arrangement **functional core, imperative shell** in a 2012 screencast of that name and developed it in his talk "Boundaries" later the same year.

![A large rounded box labelled imperative shell contains a smaller box labelled functional core. Above the shell, a bills file and a clock feed arrows into the shell's first step, gather the inputs. An arrow carrying the bills and today's date goes from that step into the core, which computes plan(bills, today) without I/O or clock and returns a list of actions. An arrow carrying the actions goes from the core to the shell's last step, carry out the actions, and from there an arrow leads down to the console.](figures/core-shell.svg)

*Figure 1. The shell gathers inputs, calls the core and carries out its decisions. Every arrow into the core carries data, and the core calls nothing outside itself.*

For the reminders, the shell proper is the last four statements of `main`. Carrying out a decision is a pattern `switch` over the sealed `Action`, with nested record patterns that take the bill apart in the same step. An underscore marks a component that is not needed, an [unnamed pattern](/record-and-unnamed-patterns#unnamed) from Java 22. A small helper `when`, left out here, turns a count of 0 days into " today", 1 into " tomorrow" and any other count into " in N days".

```java id="shell"
    static String render(Action action) {
        return switch (action) {
            case Overdue(Bill(var payee, _, var due), var fee) ->
                    "OVERDUE " + payee + " since " + due
                    + ", fee " + fee;
            case DueSoon(Bill(var payee, var amount, _), var days) ->
                    "due soon: " + payee + " " + amount + when(days);
        };
    }

    public static void main(String[] args) throws IOException {
        // A real shell would use Clock.systemDefaultZone().
        Clock clock = Clock.fixed(Instant.parse("2026-03-10T08:00:00Z"),
                                  ZoneOffset.UTC);
        List<Bill> bills = read("/bills.csv").lines()        // input
                .map(Bill::parse)
                .toList();
        LocalDate today = LocalDate.now(clock);              // input
        List<Action> actions = Reminders.plan(bills, today); // pure
        actions.forEach(a -> System.out.println(render(a))); // output
    }
```

```text id="shell-out" output-of="shell"
OVERDUE Electricity since 2026-03-02, fee 1.68
due soon: Internet 39.99 tomorrow
due soon: Rent 950.00 in 3 days
due soon: Phone 25.00 today
```

The bills file has five lines, and the clock is fixed at 10 March 2026. Electricity was due on 2 March, eight days earlier, so it is overdue with the fee of 1.68 computed above. Internet is due in one day, Rent in three days and Phone today, so each of them gets a `DueSoon`. Insurance, due on 1 April, is 22 days away and produces no action.

Two properties make the split work. First, the shell has no logic worth testing: it has no conditions and no arithmetic, so reading it once, or one end-to-end test, is enough. Second, the core never calls the shell. Dependencies point inwards, so the core can be compiled, tested and reused without any of the I/O code. The demo's shell uses `Clock.fixed` so that its output is repeatable. A real shell would use `Clock.systemDefaultZone()`, and nothing else would change. Passing a `Clock` to code that needs the time is the standard way to keep time testable, even in code that is not a pure core.

Returning actions instead of performing them may look like a way of delaying the effects. It is exactly that, and the delay is useful. A decision that is a value can be compared with `equals` in a test, logged, shown to a user for approval, batched with others, or thrown away, and an effect that has already happened allows none of that.

> [!DEEPER] Going deeper
> Gathering every input up front works when the shell knows in advance what the core will need. Sometimes it does not: a pricing rule might need an exchange rate only for the bills in a foreign currency. There are three common answers, in order of preference.
>
> - The shell gathers a superset, for example every rate the bills could need, when that is cheap.
> - The work is split into two pure steps with an effect between them. The first step returns the rates it needs, the shell fetches them, and the second step decides. This is sometimes called an impure-pure-impure sandwich.
> - The core receives the lookup as a function argument. Tests pass a deterministic lambda, but in production the core is no longer pure. This is the dependency injection of the next section, and it trades some purity for convenience.

<Quiz id="q2" />

## Dependency injection with functions {#di}

The shell above builds its inputs itself. A component that runs on a schedule, or in several environments, should receive them from outside instead. That is **dependency injection**. The usual Java answer is an interface per dependency plus a container that constructs everything; the [Spring Boot chapter](/the-ultimate-spring-boot-guide-from-fundamentals-to-production-ready-rest-apis) shows such a container and the idea of inversion of control behind it. The functional answer is smaller. A dependency is usually a single operation, a single operation is a [functional interface](/java-functional-interfaces), and a component that needs three operations is a record of three functions:

```java id="job"
public record ReminderJob(Supplier<List<Bill>> bills,
                          Supplier<LocalDate> today,
                          Consumer<? super Action> send) {

    /** Runs once; returns how many reminders went out. */
    public int run() {
        List<Action> actions = Reminders.plan(bills.get(), today.get());
        actions.forEach(send);
        return actions.size();
    }
}
```

The record is the component. Its components are its dependencies, its canonical constructor does the injection, and the wiring is the code that calls the constructor. There is no container and no annotation. `run` asks the suppliers for the bills and the date, lets the pure core decide, hands each action to `send`, and returns how many went out. The type `Consumer<? super Action>` accepts a consumer of `Action` or of any supertype of it, so a general `Consumer<Object>` such as a logger fits as well; [generics](/generics-in-java#wildcards) explains the `super` bound.

In production the arguments are method references to real resources, such as `LocalDate::now` and `mailer::send`. In a test they are lambdas and a list. The test wiring below gives the job one water bill of 40.00 that was due on 1 May 2026 and a date of 3 May. The job sends one `Overdue` with a fee of 0.80 and returns 1.

<details><summary>Wiring the job for a test, and its output</summary>

```java id="wiring"
        // Production wiring (shown, not run here):
        //   new ReminderJob(() -> loadBills(path), LocalDate::now,
        //                   mailer::send)

        // Test wiring: every dependency is a lambda or a list.
        List<Action> sent = new ArrayList<>();
        var job = new ReminderJob(
                () -> List.of(new Bill("Water", new BigDecimal("40.00"),
                                       LocalDate.of(2026, 5, 1))),
                () -> LocalDate.of(2026, 5, 3),
                sent::add);
        System.out.println(job.run() + " sent: "
                + RemindersShell.render(sent.getFirst()));
```

```text id="wiring-out" output-of="wiring"
1 sent: OVERDUE Water since 2026-05-01, fee 0.80
```

</details>

The same idea works at a smaller scale. When some inputs of a function are known early and others only later, a lambda fixes the first and waits for the rest. The lambda `day -> Reminders.plan(bills, day)` is `plan` with its bills already supplied, a `Function<LocalDate, List<Action>>`. This is partial application, from [composing functions](/composing-functions#currying).

When a dependency has several operations that belong together, such as a repository with `find` and `save`, a small interface names the group better than two loose functions. A record that needs five or six functions is usually a sign that the component does too much.

> [!WARNING]
> A record component cannot be called `notify`. That is the obvious name for the third component of `ReminderJob`, but the accessor of a component is a method without parameters, and one named `notify()` would clash with `Object.notify()`. The language forbids every name of a parameterless method of `Object`: `clone`, `finalize`, `getClass`, `hashCode`, `notify`, `notifyAll`, `toString` and `wait`. A component named `equals` is allowed, because `Object.equals` takes an argument and the accessor `equals()` is a separate overload.

<details><summary>The rejected record and the compiler's message</summary>

```java id="notify-src"
package vf.ch39;

import java.util.function.Consumer;

record NotifyComponent(Consumer<String> notify) { }
```

```text id="notify-err" output-of="notify"
NotifyComponent.java:6: error: illegal record component name notify
record NotifyComponent(Consumer<String> notify) { }
                                        ^
```

</details>

<Quiz id="q3" />

## Event sourcing as a fold {#event-sourcing}

Most programs store the current state, such as a balance column that every deposit overwrites. **Event sourcing** stores what happened instead: an append-only list of events, facts in the past tense that are never changed. The current state is not stored at all. It is computed by starting from an initial state and applying the events in order:

$$
\textit{state} = \textit{events}.\mathrm{reduce}(\textit{initial},\ \textit{evolve})
$$

That is a [left fold](/recursion-folds-and-trampolines#folds), and the whole design follows from taking it seriously. A small wallet shows every part. Its events, its commands and its states are three sealed interfaces of records:

- the events `Opened(owner)`, `Deposited(amount)`, `Withdrawn(amount)` and `Closed()`;
- the commands `Open(owner)`, `Deposit(amount)`, `Withdraw(amount)` and `Close()`;
- the states `Unopened()`, `Active(owner, balance)` and `Inactive(owner)`.

<details><summary>The wallet's three sealed interfaces</summary>

```java id="wallet-types"
    /** Facts that happened, in the past tense; never changed. */
    public sealed interface Event {
        record Opened(String owner) implements Event { }
        record Deposited(BigDecimal amount) implements Event { }
        record Withdrawn(BigDecimal amount) implements Event { }
        record Closed() implements Event { }
    }

    /** Requests that may be refused, in the imperative. */
    public sealed interface Command {
        record Open(String owner) implements Command { }
        record Deposit(BigDecimal amount) implements Command { }
        record Withdraw(BigDecimal amount) implements Command { }
        record Close() implements Command { }
    }

    public sealed interface State {
        record Unopened() implements State { }
        record Active(String owner, BigDecimal balance)
                implements State { }
        record Inactive(String owner) implements State { }
    }
```

</details>

Events are named in the past tense and commands in the imperative. A command may be refused, while an event has already happened. Two pure functions do all the work. The first, `evolve`, is the step of the fold. It takes a state and one event and returns the next state:

```java id="evolve"
    /** The state after one more event: total and pure. */
    public static State evolve(State state, Event event) {
        return switch (state) {
            case State.Unopened _
                    when event instanceof Event.Opened o ->
                    new State.Active(o.owner(), BigDecimal.ZERO);
            case State.Active(var who, var balance) -> switch (event) {
                case Event.Deposited(var amount) ->
                        new State.Active(who, balance.add(amount));
                case Event.Withdrawn(var amount) ->
                        new State.Active(who, balance.subtract(amount));
                case Event.Closed() -> new State.Inactive(who);
                case Event.Opened _ -> state;
            };
            default -> state;       // events that cannot apply: ignored
        };
    }
```

`evolve` never refuses anything. An event is a fact, and refusing to apply it would mean refusing to believe the store. The `default` deliberately ignores events that cannot apply, such as a deposit into a closed wallet. That combination can only come from a damaged store, because the second function, `decide`, never produces it. `decide` checks a command against the current state and answers with the events it causes, or refuses by throwing:

```java id="decide"
    /** Checks a command against the state; changes nothing. */
    public static List<Event> decide(State state, Command command) {
        return switch (command) {
            case Command.Open(var owner)
                    when state instanceof State.Unopened ->
                    List.of(new Event.Opened(owner));
            case Command.Deposit(var amount)
                    when state instanceof State.Active
                         && amount.signum() > 0 ->
                    List.of(new Event.Deposited(amount));
            case Command.Withdraw(var amount)
                    when state instanceof State.Active(_, var balance)
                         && amount.signum() > 0
                         && amount.compareTo(balance) <= 0 ->
                    List.of(new Event.Withdrawn(amount));
            case Command.Close()
                    when state instanceof State.Active(_, var b) ->
                    b.signum() == 0
                            ? List.of(new Event.Closed())
                            : List.of(new Event.Withdrawn(b),
                                      new Event.Closed());
            default -> throw new IllegalStateException(
                    "refused: " + command + " when " + state);
        };
    }
```

Each rule lives in exactly one place. The rules for what may happen are the guards in `decide`, and the rules for what an event means are in `evolve`. Closing a wallet that still holds money produces two events, the payout and the closing, so the history records where the money went. This split of a domain into `decide`, `evolve` and an initial state is often called the decider pattern, after Jérémie Chassaing's description of it.

`Close` tests `b.signum() == 0` on purpose. A `BigDecimal` balance of 0 and one of 0.00 have different scales, and `BigDecimal.equals` compares the scale as well as the value, so `b.equals(BigDecimal.ZERO)` is false for a balance of 0.00. The wallet below reaches exactly that balance when 74.50 is withdrawn from 74.50. The methods `signum` and `compareTo` compare only the value.

**Replaying the store.** The fold is written out once, generically, as a loop in a method `fold(events, initial, apply)`, and `replay(events)` is `fold(events, INITIAL, Wallet::evolve)`. `Stream.reduce` does not fit well here. Because the state and the events have different types, it would need its three-argument form, which also asks for a combiner that merges two partial states, and two wallet states cannot be merged; [terminal operations](/stream-terminal-operations#reduce) explains the combiner. A sibling method, `history`, uses `Gatherers.scan` (final in Java 24, see [gatherers](/stream-gatherers#fold-scan)) to return the state after every event, which is the wallet's history.

<details><summary>fold, replay and history</summary>

```java id="replay"
    /** state = events.reduce(initial, apply), written out. */
    public static <S, E> S fold(List<E> events, S initial,
                                BiFunction<S, ? super E, S> apply) {
        S state = initial;
        for (E event : events) {
            state = apply.apply(state, event);
        }
        return state;
    }

    public static State replay(List<Event> events) {
        return fold(events, INITIAL, Wallet::evolve);
    }

    /** Every intermediate state, with Gatherers.scan (Java 24). */
    public static List<State> history(List<Event> events) {
        return events.stream()
                .gather(Gatherers.scan(() -> INITIAL, Wallet::evolve))
                .toList();
    }
```

</details>

The shell keeps the store, which is a plain list here and a database table in production. For each command it replays the store, asks `decide`, and appends the resulting events. A refused command throws `IllegalStateException`, and the shell reports it. The demo opens a wallet for Ada, deposits 120.00, tries to withdraw 500.00, withdraws 45.50 and closes the wallet.

![A vertical chain of six state boxes joined by arrows labelled with events. Unopened goes by Opened(Ada) to Active(Ada, 0), by Deposited(120.00) to Active(Ada, 120.00), by Withdrawn(45.50) to Active(Ada, 74.50), by Withdrawn(74.50) to Active(Ada, 0.00), and by Closed() to Inactive(Ada). A note beside Active(Ada, 120.00) says that Withdraw(500.00) was refused and stored no event. A bracket beside the last two arrows says that the Close command produced both of those events.](figures/wallet-fold.svg)

*Figure 2. The wallet's store holds five events, and replaying them visits six states. The refused withdrawal leaves no event behind.*

The withdrawal of 500.00 is refused because the balance is only 120.00, and it leaves no trace: nothing happened, so nothing was stored. After the deposit and the smaller withdrawal the balance is $120.00 - 45.50 = 74.50$, and closing pays out those 74.50 before the `Closed` event. The store ends with five events, and the history has one state per event. The same store answers a question that a balance column cannot: what did this wallet look like at any point in the past? Replaying only the first three events gives the active wallet with 74.50.

<details><summary>The store loop and its output</summary>

```java id="store"
        List<Event> store = new ArrayList<>();      // append-only
        List<Command> commands = List.of(
                new Command.Open("Ada"),
                new Command.Deposit(new BigDecimal("120.00")),
                new Command.Withdraw(new BigDecimal("500.00")),
                new Command.Withdraw(new BigDecimal("45.50")),
                new Command.Close());
        for (Command command : commands) {
            try {
                var state = Wallet.replay(store);
                var events = Wallet.decide(state, command);
                store.addAll(events);
                System.out.println(command + " -> " + events);
            } catch (IllegalStateException e) {
                System.out.println(command + " -> refused");
            }
        }
```

The lines after the blank line come from `history` and from replaying the first three events:

```text id="store-out" output-of="store"
Open[owner=Ada] -> [Opened[owner=Ada]]
Deposit[amount=120.00] -> [Deposited[amount=120.00]]
Withdraw[amount=500.00] -> refused
Withdraw[amount=45.50] -> [Withdrawn[amount=45.50]]
Close[] -> [Withdrawn[amount=74.50], Closed[]]

Active[owner=Ada, balance=0]
Active[owner=Ada, balance=120.00]
Active[owner=Ada, balance=74.50]
Active[owner=Ada, balance=0.00]
Inactive[owner=Ada]
after 3 events: Active[owner=Ada, balance=74.50]
```

</details>

**Snapshots.** Replaying from the beginning for every command is fine for a wallet and too slow for an account with years of events. The fix is a **snapshot**: a stored state together with the number of events it includes. To handle the next command, the shell loads the latest snapshot and folds only the events after it. This is safe because of a law that every left fold obeys. Folding a list in two parts, and feeding the result of the first part into the second, gives the same state as folding it all at once:

$$
\mathrm{fold}(xs \mathbin{+\!\!+} ys,\ s) = \mathrm{fold}(ys,\ \mathrm{fold}(xs,\ s))
$$

The loop in `fold` shows why. After the last element of $xs$, the variable `state` holds $\mathrm{fold}(xs, s)$, and the remaining iterations are exactly a fold of $ys$ that starts from it. The law asks nothing of `evolve` beyond being a pure function: it needs no associativity and no identity element. Purity matters, because the snapshot was made by an earlier replay and must agree with a replay done today. A property-based test checks the law on random lists of up to 12 events; [testing modern Java](/testing-functional-java#jqwik) introduces the tool it uses, jqwik.

<details><summary>The snapshot law as a property</summary>

```java id="law"
    /** Replaying in two steps is replaying once: snapshots are safe. */
    @Property
    void replayingInPartsEqualsReplayingAll(
            @ForAll("events") List<Event> first,
            @ForAll("events") List<Event> second) {
        List<Event> all = new ArrayList<>(first);
        all.addAll(second);
        State snapshot = Wallet.replay(first);
        assertThat(Wallet.fold(second, snapshot, Wallet::evolve))
                .isEqualTo(Wallet.replay(all));
    }
```

</details>

> [!DEEPER] Going deeper
> A production event store adds several things that the wallet leaves out.
>
> - **Concurrent appends.** Two commands decided against the same state must not both be appended. The store accepts an append only if the stream still has the version that the command saw, which is optimistic concurrency, the same compare-and-set idea as in Tally's HTTP shell below.
> - **Event versions.** Events are kept for years, so their record types need a plan for change. Old events are converted to the new shape when they are read, which is often called upcasting. Snapshots made by an old `evolve` must be thrown away when the meaning of an event changes.
> - **Projections.** Queries that need other shapes, such as every wallet with a large balance, read from projections: further folds of the same events into tables built for reading. Separating the write model from these read models is the idea behind CQRS (command and query responsibility segregation).
>
> All of this adds complexity, so event sourcing pays off where the history itself has value: money, audits, workflows and collaborative editing.

<Quiz id="q4" />

<Quiz id="q5" />

<Quiz id="q6" />

## Hexagonal architecture with records and functions {#hexagonal}

Put the core in the middle of a picture and draw everything it talks to around it: users, a web browser, a file system, a clock, other services. Alistair Cockburn drew that picture as a hexagon in 2005 and called the result **ports and adapters**; the name hexagonal architecture comes from the picture. A **port** is a boundary that the core defines in its own terms. An **adapter** connects a port to one particular technology. Ports come in two kinds.

- **Driving** ports are how the outside world calls the core: its public functions. `Reminders.plan` is one.
- **Driven** ports are what the core, or a component around it, needs from the world. They are the functional interfaces of the [previous section](#di): `Supplier<LocalDate>` for the clock and `Consumer<Action>` for sending reminders. The `Books` interface of the [budget alerts](/interpreter-over-a-sealed-ast#budget-alerts) in the previous chapter is a driven port too.

With records and functions, both kinds of port are ordinary Java types, and an adapter is often a single method reference: `LocalDate::now`, `mailer::send`, `journal::add`. A test brings its own adapters, which are lambdas. The architecture needs no framework, only the rule that the core imports nothing from the adapters. The six sides of the hexagon carry no meaning; the shape simply leaves room to draw several ports.

![A hexagon in the middle is labelled functional core, with its driving ports plan and handle and its driven ports Supplier and Consumer. Above it, three driving adapters, a CLI shell, an HTTP shell and a test, have arrows pointing into the hexagon. Below it, three driven adapters, LocalDate::now, mailer::send and journal::add, receive arrows from the hexagon.](figures/hexagon.svg)

*Figure 3. Ports and adapters. Driving adapters call the core's functions; driven adapters are plugged in as functional interfaces such as Supplier and Consumer, and are called by the components around the pure core, never imported by it.*

A larger example is Tally, a small ledger program that records postings to accounts in a plain-text file and checks the balance assertions written in it. Its core is one function from a ledger and a request to a new ledger and a response. The request and the response are records that know nothing about HTTP, although they happen to fit HTTP well:

```java id="handle"
    public record Request(String method, String target, String body) { }

    public record Response(int status, String body) { }

    /** The ledger after the request, and the answer to it. */
    public record Outcome(Ledger ledger, Response response) { }

    public static Outcome handle(Ledger ledger, Request request) {
        String[] parts = request.target().split("\\?", 2);
        Map<String, String> query = query(parts.length > 1 ? parts[1]
                                                           : "");
        return switch (request.method() + " " + parts[0]) {
            case "GET /balances" -> read(ledger, 200,
                    balances(ledger, query.get("account")));
            case "GET /assertions" -> read(ledger, 200,
                    assertions(ledger));
            case "POST /transactions" -> add(ledger, request.body());
            case String route -> read(ledger, 404, "no route " + route);
        };
    }

    private static Outcome read(Ledger ledger, int status,
                                String body) {
        return new Outcome(ledger, new Response(status, body));
    }
```

`handle` routes with a `switch` on a string such as `"GET /balances"`. The last case, `String route`, is a type pattern that matches every other string and answers with status 404 (not found). A read returns the same ledger object it was given. A write returns a new ledger and leaves the old one unchanged, because `Ledger` is [immutable](/immutability-in-java). Posting transactions reuses the ledger parser, and a request with any bad entry adds nothing and gets status 400 (bad request). Because `handle` is pure, its tests are plain function calls, like the test of `plan`: one checks that a read returns the very same ledger object, and another that a write leaves the original untouched.

## Two shells around one core {#two-shells}

The command-line shell turns its arguments into a request, calls the core, and turns the response into output and an exit code. It exits with 1 when the status is 400 or more, and with 2 for a usage error. Run as `tally assertions` on the sample ledger, it prints each balance assertion: `ok` when it holds, `FAIL` with the actual balance when it does not, and `??` when the account has no postings at all.

<details><summary>The command-line shell and its output</summary>

```java id="cli"
    /** Turns command-line words into the core's request. */
    static Optional<Request> request(String... args) {
        return Optional.ofNullable(switch (args.length == 0 ? ""
                                                            : args[0]) {
            case "balances" -> new Request("GET", args.length > 1
                    ? "/balances?account=" + args[1] : "/balances", "");
            case "assertions" -> new Request("GET", "/assertions", "");
            default -> null;
        });
    }

    public static void main(String[] args) {
        Request request = request(args).orElse(null);
        if (request == null) {
            System.err.println("usage: tally balances [account]"
                               + " | tally assertions");
            System.exit(2);
        }
        Ledger ledger = Ledger.fromResource("/sample.ledger",
                error -> System.err.println("skipped " + error));
        Outcome outcome = TallyApp.handle(ledger, request);
        System.out.print(outcome.response().body());
        if (outcome.response().status() >= 400) {
            System.exit(1);
        }
    }
```

```text id="cli-out" output-of="cli"
ok    2026-01-31 Assets:Checking 2375.50 EUR
ok    2026-03-31 Assets:Checking 976.30 EUR
FAIL  2026-03-31 Liabilities:Card -300.00 EUR, is -306.50 EUR
??    2026-03-31 Assets:Savings 0.00 EUR
```

</details>

The HTTP shell uses the server that ships with the JDK, `com.sun.net.httpserver.HttpServer` from the `jdk.httpserver` module, which has been a supported API since Java 6. It runs each exchange on its own [virtual thread](/java-virtual-threads), a Java 21 feature. Both get chapters of their own later, and [HTTP in Java](/http-client-and-server#minimal-server) covers the server. What matters here is the state. The shell holds the only mutable state in the program, an `AtomicReference<Ledger>`, and several requests may run at the same time. Its `apply` method reads the current ledger, runs the core, and installs the new ledger with `compareAndSet` only if no other request has installed one in the meantime. Otherwise it loops and tries again with the newer ledger. [Atomic variables](/multithreading-in-java-a-comprehensive-guide-to-concurrency-and-parallelism#atomics) introduced compare-and-set.

![Two columns, request A and request B, each a sequence of boxes from top to bottom. Both start by reading the ledger before and running handle on it. A's compareAndSet from before to A's ledger succeeds, and A writes its journal entry. B's compareAndSet from before then fails because the reference now holds A's ledger. B reads A's ledger, runs handle again, and its compareAndSet succeeds, after which B writes its journal entry. A bar at the bottom shows the reference going from before to after A to after A and B, and a journal holding A's entry and then B's.](figures/cas-retry.svg)

*Figure 4. Two posts race. The loser runs the pure core again on the newer ledger, and each request writes to the journal once, after its own compare-and-set succeeds.*

Retrying is safe only because `handle` is pure. Running it twice has no effect except producing a second result, so a request that loses the race can simply run again. The one real effect, writing the posted text to the journal (a driven port), happens once, after the compare-and-set has succeeded. If `handle` wrote to the journal itself, a request that lost the race would leave an entry for a ledger that was never installed, and the retry would write a second one. The tests post 20 transactions concurrently and check that all 20 arrive, both in the ledger and in the journal.

A demo starts the server on port 0, so that the operating system picks a free port, and talks to it with the JDK's `HttpClient`, which is `AutoCloseable` since Java 21. A payment of 306.50 takes the card balance from -306.50 to 0.00. The second transaction is refused with status 400, because its only posting has no amount to balance, and the ledger stays as it was. The 404 for an unknown route comes from the core's last `switch` case, since the server itself knows no routes. Only one entry reaches the journal, because only one request changed the ledger.

<details><summary>The retry loop, the demo and its output</summary>

```java id="apply"
    /** Runs the pure core; retries if another request got in first. */
    private Response apply(Request request) {
        while (true) {
            Ledger before = ledger.get();
            Outcome outcome = TallyApp.handle(before, request);
            if (outcome.ledger() == before) {
                return outcome.response();            // a read
            }
            if (ledger.compareAndSet(before, outcome.ledger())) {
                journal.accept(request.body());       // the effect
                return outcome.response();
            }
        }
    }
```

```java id="server-demo"
        List<String> journal = new ArrayList<>();
        try (var server = TallyServer.start(ledger, 0, journal::add);
             var client = HttpClient.newBuilder()
                     .version(HttpClient.Version.HTTP_1_1).build()) {
            var address = server.address();
            URI base = URI.create("http://" + address.getHostString()
                                  + ":" + address.getPort());
            call(client, base, "GET", "/balances?account=Liabilities",
                 "");
            call(client, base, "POST", "/transactions", """
                    2026-03-20 * Card payment
                        Liabilities:Card    306.50 EUR
                        Assets:Checking
                    """);
            call(client, base, "GET", "/balances?account=Liabilities",
                 "");
            call(client, base, "POST", "/transactions",
                 "2026-03-21 * Nothing\n    Assets:Checking\n");
            call(client, base, "DELETE", "/ledger", "");
        }
        System.out.println("journal: " + journal.size() + " entry");
```

```text id="server-out" output-of="server-demo"
GET /balances?account=Liabilities -> 200
  Liabilities:Card           -306.50 EUR
POST /transactions -> 201
  added 1 entry
GET /balances?account=Liabilities -> 200
  Liabilities:Card              0.00 EUR
POST /transactions -> 400
  line 1: nothing to balance
DELETE /ledger -> 404
  no route DELETE /ledger
journal: 1 entry
```

</details>

<Quiz id="q7" />

## Where frameworks fit {#frameworks}

Application frameworks solve real problems. They route HTTP requests, parse and render JSON, manage configuration and transactions, pool database connections, and start and stop components in the right order. None of that conflicts with a functional core, as long as the framework stays in the shell. A few habits keep it there, whichever framework you use.

- **The core imports no framework types**: no annotations, no request objects, no framework exceptions. A test that fails the build when a core package imports a framework package keeps the rule from eroding.
- **Controllers are adapters.** A handler converts the framework's request into the core's records, calls one core function, and converts the result back, as the exchange method of Tally's HTTP shell does for the JDK server. In Spring, a method of a `@RestController` plays that role.
- **The container, if any, only wires.** A dependency injection container can construct a record of functions like `ReminderJob` as easily as a class; in Spring, a `@Bean` method can return `new ReminderJob(...)`. Business logic in managed, mutable singletons is what a functional core avoids.
- **Records at the boundary.** Current JSON libraries understand records (Jackson since version 2.12), so request and response bodies can be records. Features built on subclass proxies cannot use them. A JPA entity must be a class that is not final and has a no-argument constructor, so that the provider can instantiate it and subclass it for lazy-loading proxies. A record is final, and so are its fields, so a provider can neither subclass it for proxies nor fill in its fields after construction; the specification forbids both final entity classes and final persistent fields. Keep entities in the persistence adapter and map them to core records there; [Spring Data JPA](/spring-data-jpa) shows the entity side.

Business rules change slowly and frameworks change fast. With this arrangement the rules do not depend on the framework, so a framework upgrade touches only the adapters. The [Spring Boot chapter](/the-ultimate-spring-boot-guide-from-fundamentals-to-production-ready-rest-apis) shows a full container at work, and each of its pieces belongs to the shell of this chapter.

<Quiz id="q8" />

## Adding a command to the wallet {#exercise}

**Problem.** You add a record `Rename(String owner)` to the sealed `Command` interface and a record `Renamed(String owner)` to the sealed `Event` interface, and you do not yet touch `decide` or `evolve`. Which `switch` does the compiler flag, and what happens to a `Rename` command at run time?

> [!SOLUTION] Show solution
>
> 1. In `evolve`, the outer `switch` over the state ends with `default`, so it still compiles. The inner `switch` over the event, in the `Active` case, has no `default`: it lists the four event types and is exhaustive only because `Event` is sealed. With `Renamed` added it is no longer exhaustive, and the compiler rejects it. This is the `switch` the compiler flags.
> 2. In `decide`, the `switch` over the command ends with `default -> throw`. That `default` also covers the new `Rename` record, so `decide` compiles without complaint, and every `Rename` is refused with an `IllegalStateException` at run time until someone adds a case for it.
> 3. The general lesson: a `default` in a `switch` over a sealed type turns the compiler's reminder into a failure at run time. `decide` needs a fallback for commands whose guards fail, so it keeps its `default`; a test per command, or a separate refusal case for each command type, makes up for the lost check.

The shells in this chapter wait for each effect to finish before they go on. The [next chapter](/completablefuture-async-pipelines) turns to effects that complete later, and builds pipelines of them with `CompletableFuture`.
