---
title: "Case Study: An Interpreter over a Sealed AST"
slug: "interpreter-over-a-sealed-ast"
date: "2026-12-14"
updated: "2026-12-14"
description: "A complete interpreter for a small language of budget rules, built from sealed records and pattern switch: a parser, an evaluator, a pretty-printer, a constant-folding optimizer, a type checker and immutable environments. At the end a new node is added and the compiler lists every place that must change."
tags: [java, interpreter, abstract-syntax-tree, sealed-types, records, pattern-matching, constant-folding, type-checking]
series: "Java"
series_order: 63
teaches: [sealed-ast, evaluator-with-pattern-switch, ast-pretty-printer, constant-folding-optimizer, ast-type-checker, immutable-environments]
mentions: [sealed-interfaces-with-records, pattern-matching-switch, record-patterns, unnamed-variables-and-patterns, exhaustiveness-checking, expression-problem, recursive-descent, parser-combinators-core, parser-generators, compilation-vs-interpretation, functional-interface, bigdecimal-for-money, property-based-testing, persistent-data-structures]
prerequisites: [sealed-interfaces-with-records, pattern-matching-switch, record-patterns, expression-problem]
merged_from: []
---

An interpreter reads a program as text and runs it. It is also the classic case for the data-oriented style of the previous chapters. The kinds of node in a program are fixed, while the operations on programs keep growing: first evaluation, then printing, simplifying and type checking. Each operation is one function with one `switch` case per kind of node. This is the side of the [expression problem](/algebraic-data-types) on which functions over a sealed type serve better than methods on the nodes.

This chapter builds a complete interpreter for a small language of budget rules. Its syntax tree is a sealed interface of records, and four functions walk the tree: an evaluator, a pretty-printer, an optimizer that folds constants, and a type checker. All of them look names up in immutable environments. At the end we add a new kind of node and let the compiler list every place that has to change. The interpreter needs Java 22 or later: records arrived in Java 16, sealed interfaces in Java 17, pattern matching for `switch` and record patterns in Java 21, and the unnamed pattern `_` in Java 22.

**Prerequisites:** [sealed types](/sealed-types), [pattern matching for switch](/switch-and-pattern-matching) and [record patterns](/record-and-unnamed-patterns). What an interpreter is, compared with a compiler, is explained in [how computers run programs](/how-do-computers-work#interpreter).

![A left-to-right pipeline. Rule text goes into the Parser, which builds a Program, a tree of sealed records. The TypeChecker computes a Type for each expression using an Env of types. The Optimizer turns each expression into an equivalent, simpler expression using an Env of known constants. The Evaluator computes a Value using an Env of values and the Books, which answer questions about the ledger, and returns the alerts that fire. Below, the Printer turns any tree back into text.](figures/pipeline.svg)

*Figure 1. The phases of the interpreter. Every phase after the parser is a function over the same sealed tree.*

## A small rules language {#language}

A small bookkeeping program records each payment as postings to accounts such as `Expenses:Food` or `Income:Salary`. Its users want to be warned when their spending leaves the plan, for example when food costs more than 150 euros in a month. Hard-coding each rule in Java would mean a new release for every new rule. The rules therefore live in a text file that the user edits, written in a language made for the job:

```text id="rules-file" output-of="rulesfile"
; Budget rules for the sample ledger. Names bound with let can be
; used by every rule below them; accounts start with a capital.
let food = month(Expenses:Food)
let lastFood = average(Expenses:Food, 1)
let travelBudget = 3000.00 EUR / 12

alert "Food over 150 a month" when food > 150.00 EUR
alert "Food up 20% on last month"
    when lastFood > 0.00 EUR and food > 1.2 * lastFood
alert "Travel over budget" when month(Expenses:Travel) > travelBudget
alert "Spent more than earned" when month(Expenses) > -month(Income)
```

A file is a list of statements, and a line that starts with `;` is a comment. A `let` binds a name to the value of an expression, and every statement below it may use the name. An `alert` has a name in quotes and a condition after `when`. If the name is left out, the text of the condition serves as the name.

Expressions have the usual arithmetic and comparisons, plus `and`, `or` and `not`. There are four kinds of value:

- **numbers** such as `1.2` or `12`;
- **amounts**, a number with a currency code, such as `150.00 EUR`;
- **Booleans**, which comparisons produce (and `true` and `false`);
- **accounts** such as `Expenses:Food`.

A word that starts with a capital letter is an account, and one that starts with a small letter is a name. Two built-in functions ask the ledger questions. `month(A)` is the total booked under account `A` and its sub-accounts in the month being checked. `average(A, n)` is the monthly average over the `n` months before it, so `lastFood` above is simply last month's food total. The ledger records debits as positive and credits as negative amounts, as plain-text accounting tools do, so income accounts have negative balances, which is why the last rule compares spending with `-month(Income)`.

The language keeps amounts and numbers apart on purpose. `1.2 * lastFood` is an amount, a number times an amount. But `month(Expenses:Food) > 400` compares an amount with a plain number, and is almost certainly a mistake: 400 of which currency? The [type checker](#types) will reject such a rule before any rule runs.

## The syntax tree as sealed records {#tree}

A program is text, but an interpreter does not work on the text. It works on a **syntax tree**, a data structure in which each node is one construct of the language and the parts of the construct are its children. The tree is called abstract because spaces, comments and parentheses have disappeared; only the structure is left.

The values come first. `Value` is a sealed interface with one record per kind of value: `Num(BigDecimal value)`, `Amount(Money money)`, `Bool(boolean value)` and `Acct(Account account)`. Numbers use `BigDecimal`, so `0.1 + 0.2` is exactly `0.3`, as money arithmetic needs. The expression tree needs six kinds of node:

```java id="expr"
public sealed interface Expr {

    /** A constant: 1.2, 400.00 EUR, true, Expenses:Food. */
    record Lit(Value value) implements Expr { }

    /** A name bound by let. */
    record Var(String name) implements Expr { }

    /** A built-in function: month(...), average(...). */
    record Call(String function, List<Expr> args) implements Expr {
        public Call {
            args = List.copyOf(args);
        }
    }

    record Neg(Expr operand) implements Expr { }

    record Not(Expr operand) implements Expr { }

    record Binary(Op op, Expr left, Expr right) implements Expr {
        public Binary {
            Objects.requireNonNull(op, "op");
        }
    }
}
```

Three choices shape everything that follows.

1. There is one `Lit` node for all constants, and it wraps a `Value`. The optimizer will replace whole subtrees by the constant they compute, and with a single literal node the result of an evaluation can be put straight back into the tree.
2. The twelve binary operators share one node, `Binary`, with an enum `Op` whose constants know their spelling and their precedence: `OR` is 1, `AND` is 2, the six comparisons are 4, `ADD` and `SUB` are 5, and `MUL` and `DIV` are 6. A record per operator would also work, but it would make every `switch` twelve cases longer, while most functions treat the operators alike.
3. A call holds a function name and a list of arguments, instead of one record per built-in. Adding a built-in then changes a table, and the tree stays as it is.

Statements are a second, smaller sealed interface, `Stmt`, with the records `Let(String name, Expr value)` and `Alert(String name, Expr condition)`, and a record `Program` holds the list of statements. Every record is immutable, and the compact constructor of `Call` copies its list with `List.copyOf`, so no one can change a tree after it is built. The phases can share one tree without copying it or worrying about who else holds it.

<details><summary>The values and the operators</summary>

```java id="value"
public sealed interface Value {

    record Num(BigDecimal value) implements Value {
    }

    record Amount(Money money) implements Value {
    }

    record Bool(boolean value) implements Value { }

    record Acct(Account account) implements Value {
    }
}
```

```java id="op"
public enum Op {
    OR("or", 1), AND("and", 2),
    EQ("==", 4), NE("!=", 4), LT("<", 4), LE("<=", 4),
    GT(">", 4), GE(">=", 4),
    ADD("+", 5), SUB("-", 5),
    MUL("*", 6), DIV("/", 6);

    public final String symbol;
    public final int precedence;

    Op(String symbol, int precedence) {
        this.symbol = symbol;
        this.precedence = precedence;
    }

    public boolean isComparison() {
        return precedence == 4;
    }
}
```

</details>

![The tree of the expression month(Expenses) > 1.2 * average(Expenses, 3). The root is a Binary node with operator greater-than. Its left child is a Call node named month with one child, a Lit holding the account Expenses. Its right child is a Binary node with operator times, whose left child is a Lit holding 1.2 and whose right child is a Call node named average with two children, a Lit holding Expenses and a Lit holding 3.](figures/tree.svg)

*Figure 2. The tree of `month(Expenses) > 1.2 * m`, where `m` is `average(Expenses, 3)`. Multiplication binds tighter than the comparison, so it sits lower in the tree.*

## From text to tree: a recursive-descent parser {#parser}

Before anything can run, a parser must turn the text into this tree. A grammar says which texts are programs. In the notation below, `{ }` means "repeated any number of times" and `[ ]` means "optional":

```java id="grammar"
    // program    = { "let" NAME "=" expr
    //              | "alert" [ STRING ] "when" expr }
    // expr       = and { "or" and }
    // and        = not { "and" not }
    // not        = "not" not | comparison
    // comparison = sum [ ("==" | "!=" | "<" | "<=" | ">" | ">=") sum ]
    // sum        = product { ("+" | "-") product }
    // product    = unary { ("*" | "/") unary }
    // unary      = "-" unary | atom
    // atom       = NUMBER [ CURRENCY ] | "true" | "false"
    //            | NAME "(" [ expr { "," expr } ] ")"
    //            | ACCOUNT | NAME | "(" expr ")"
```

Each rule sits one level of precedence below the one before it. `or` binds most loosely, then `and`, `not`, the comparisons, sums, products and unary minus. A **recursive-descent parser** turns such a grammar into code almost mechanically: one method per rule, each calling the method of the next tighter level. (The technique and the grammar notation are explained in [the chapter on parsers](/having-fun-with-parsers).)

A `{ }` becomes a loop, and building the tree inside the loop makes the operators left-associative. In `sum`, after reading `1 - 2` the loop wraps that tree as the left operand of the next `-`, so `1 - 2 - 3` means `(1 - 2) - 3`. A comparison is optional, written `[ ]`, so `comparison` reads at most one operator and has no loop: `a < b < c` is rejected. The recursion ends in `atom`, which reads one token and decides what it is. Its nested `switch` on the token's text uses guarded patterns such as `case String w when ...` to tell a call (a word followed by `(`), an account (a capital letter) and a name apart.

Parentheses need no node in the tree. `atom` parses the inner expression and returns it, and from then on the shape of the tree carries the grouping. The rest of the parser is plumbing: a lexer that splits the text into tokens and remembers each token's line and column, and two helpers, `accept` and `expect`, that consume a token if it is the expected one. Every error is a `RuleError`, an unchecked exception whose message begins with the line and column where the parser gave up.

<details><summary>Two of the parser's levels, and atom</summary>

```java id="levels"
    private Expr comparison() {
        Expr left = sum();
        for (Op op : List.of(Op.EQ, Op.NE, Op.LE, Op.GE, Op.LT,
                             Op.GT)) {
            if (accept(op.symbol)) {
                return new Binary(op, left, sum());
            }
        }
        return left;
    }

    private Expr sum() {
        Expr left = product();
        while (true) {
            if (accept("+")) {
                left = new Binary(Op.ADD, left, product());
            } else if (accept("-")) {
                left = new Binary(Op.SUB, left, product());
            } else {
                return left;
            }
        }
    }
```

```java id="atom"
    private Expr atom() {
        if (accept("(")) {
            Expr inner = expr();
            expect(")");
            return inner;
        }
        Token t = advance();
        return switch (t.kind()) {
            case NUMBER -> number(t);
            case WORD -> switch (t.text()) {
                case "true" -> new Lit(new Bool(true));
                case "false" -> new Lit(new Bool(false));
                case String w when peek().text().equals("(") ->
                        call(w);
                case String w when Character.isUpperCase(w.charAt(0))
                        -> new Lit(new Acct(account(t)));
                case String w when !KEYWORDS.contains(w) ->
                        new Var(w);
                default -> throw error(t, "unexpected '" + t.text()
                                          + "'");
            };
            default -> throw error(t, "expected a value, found "
                                      + describe(t));
        };
    }
```

</details>

A second printer, `Printer.tree`, draws a tree one node per line. Parsing the expression of Figure 2, and then four broken texts, prints the tree and four error messages. The errors come from an unclosed call, an unknown currency (`400.00 ABC`), an account whose second part starts with a small letter (`Expenses:food`), and an operator where a value should be, at the start of a second line.

<details><summary>Output: a parsed tree and four errors</summary>

```text id="parse-out" output-of="parsedemo"
Binary >
  Call month
    Lit Expenses
  Binary *
    Lit 1.2
    Call average
      Lit Expenses
      Lit 3

line 1, column 33: expected ')', found end of input
line 1, column 8: unknown currency ABC
line 1, column 7: not an account: Expenses:food
line 2, column 3: expected a value, found '*'
```

</details>

For a grammar of this size a hand-written parser is short and gives precise error messages. [Parser combinators](/parser-combinators#recursion) build the same kind of parser from small functions, and a parser generator such as ANTLR suits large grammars. Whichever you choose, the output is the same sealed tree, and nothing in the rest of this chapter changes.

<Quiz id="q1" />

## An evaluator with pattern switch {#evaluator}

Evaluation turns an expression into a value. Names are looked up in an [environment](#environments), and the built-in functions need the ledger. The evaluator does not need the whole ledger, though, only the answer to one question, so the question is all it receives: `Books` is a functional interface whose single method, `total(account, monthsAgo)`, returns the total booked under an account some months back. A test can pass a lambda, and the evaluator never learns that ledgers exist. The evaluator itself is one `switch` with a case per node:

```java id="eval"
    public Value eval(Expr e, Env<Value> env) {
        return switch (e) {
            case Lit(var value) -> value;
            case Var(var name) -> env.lookup(name).orElseThrow(
                    () -> new RuleError("unknown name " + name));
            case Call(var f, var args) -> call(f,
                    args.stream().map(a -> eval(a, env)).toList());
            case Neg(var x) -> negate(eval(x, env));
            case Not(var x) -> new Bool(!truth(eval(x, env)));
            case Binary(var op, var l, var r) when op == Op.AND ->
                    new Bool(truth(eval(l, env))
                             && truth(eval(r, env)));
            case Binary(var op, var l, var r) when op == Op.OR ->
                    new Bool(truth(eval(l, env))
                             || truth(eval(r, env)));
            case Binary(var op, var l, var r) ->
                    apply(op, eval(l, env), eval(r, env));
        };
    }
```

It reads like a definition of the language. A literal is its value, and a name is whatever the environment binds it to. A call evaluates its arguments and calls the function. An operator evaluates its operands and applies the operator. `truth` returns the `boolean` inside a `Bool` and throws a `RuleError` for any other value.

The two guarded `Binary` cases come before the general one because `and` and `or` **short-circuit**: `false and 1 / 0 > 1` is `false`, and the division never happens. Java's own `&&` and `||` provide that behaviour, since they skip their right operand. The order of the cases matters. The compiler rejects a guarded case placed after the unguarded `Binary(var op, var l, var r)`, because the unguarded case already matches every `Binary` and would [dominate](/switch-and-pattern-matching#dominance) it.

The `switch` has no `default`. Because `Expr` is sealed, the compiler knows the six records are all the cases there are, and it accepts the `switch` as exhaustive. This matters at the end of the chapter.

The built-ins are a `switch` on the function name. `month` asks the books for the total zero months ago. `average(A, n)` adds the totals one to `n` months ago and divides the sum by `n`.

### Applying an operator to two values {#apply}

Applying an operator depends on the operator and on the kinds of both operands, which is where nested record patterns help. A private record pairs the two values, and each case matches one combination, reaching into both values at once:

```java id="apply"
    private record Pair(Value left, Value right) { }

    /** Applies an operator to two values; the optimizer uses it too. */
    static Value apply(Op op, Value a, Value b) {
        return switch (new Pair(a, b)) {
            case Pair(Num(var x), Num(var y)) -> numbers(op, x, y);
            case Pair(Amount(var x), Amount(var y)) ->
                    amounts(op, x, y);
            case Pair(Num(var k), Amount(var m)) when op == Op.MUL ->
                    new Amount(times(m, k));
            case Pair(Amount(var m), Num(var k)) when op == Op.MUL ->
                    new Amount(times(m, k));
            case Pair(Amount(var m), Num(var k)) when op == Op.DIV ->
                    new Amount(divide(m, k));
            case Pair(Bool(var x), Bool(var y)) when op == Op.EQ ->
                    new Bool(x == y);
            case Pair(Bool(var x), Bool(var y)) when op == Op.NE ->
                    new Bool(x != y);
            case Pair _ -> throw new RuleError("cannot apply "
                    + op.symbol + " to " + Printer.show(a) + " and "
                    + Printer.show(b));
        };
    }
```

Numbers with numbers and amounts with amounts go to helpers that `switch` over the operator. A number times an amount, in either order, is an amount, and so is an amount divided by a number. Booleans can be compared for equality. The type pattern `Pair _`, whose variable is unnamed because nothing uses it, catches every other combination. Amount arithmetic checks the currencies first, so adding euros to dollars fails with the clear message `cannot mix EUR and USD`. Division uses `BigDecimal` with 16 significant digits (`MathContext.DECIMAL64`) and then strips trailing zeros, and dividing by zero gives the message `division by zero`. An amount is always kept at its currency's scale, two decimals for euros rounded half-even, so an amount divided by a number, such as an average, is rounded once more, to cents; that is why the average prints as `120.00 EUR`.

Here is the evaluator with invented books in which food cost 180, 150, 120 and 90 euros this month and in the three months before it, and with `limit` bound to 150 euros. `average(Expenses:Food, 3)` averages the three months before this one:

$$
\frac{150 + 120 + 90}{3} = 120,
$$

and the evaluator prints `120.00 EUR`. `month(Expenses:Food) > limit` is `true`, since 180 is more than 150. Dividing an amount by an amount gives a plain number, so the food total divided by `average(Expenses:Food, 2)` is $180 / 135 = 1.333333333333333$, rounded to 16 digits.

<details><summary>The invented books and what the evaluator prints</summary>

```java id="eval-books"
        Books books = (account, monthsAgo) -> switch (account.name()) {
            case "Expenses:Food" -> Money.of(
                    List.of("180", "150", "120", "90").get(monthsAgo),
                    "EUR");
            default -> Money.of("0", "EUR");
        };
        var evaluator = new Evaluator(books);
```

```text id="eval-out" output-of="evaldemo"
average(Expenses:Food, 3)
    = 120.00 EUR
month(Expenses:Food) > limit
    = true
month(Expenses:Food) / average(Expenses:Food, 2)
    = 1.333333333333333
1 / 0
    error: division by zero
limit + 5.00 USD
    error: cannot mix EUR and USD
budget * 2
    error: unknown name budget
```

</details>

The last three expressions fail at run time. Division by zero and mixed currencies can only be found by running the rule, since the values come from the ledger. The unknown name `budget` could have been found before running anything, and in the finished program it will be.

<Quiz id="q2" />

## A pretty-printer {#printer}

The opposite of parsing is printing, turning a tree back into text. A printer is needed more often than one might think: in error messages, as the name of an alert that has none, and to show what the optimizer did. A good printer writes only the parentheses that the parser needs. Each call receives the precedence of the context it is printed in, and adds parentheses only if its own operator binds less tightly than that context:

```java id="show"
    public static String show(Expr e) {
        return show(e, 0);
    }

    /** Prints e where the context binds with the given strength. */
    private static String show(Expr e, int context) {
        return switch (e) {
            case Lit(var v) -> show(v);
            case Var(var name) -> name;
            case Call(var f, var args) -> f + args.stream()
                    .map(Printer::show)
                    .collect(joining(", ", "(", ")"));
            case Neg(var x) -> parens(7 < context, "-" + show(x, 8));
            case Not(var x) -> parens(3 < context, "not " + show(x, 3));
            case Binary(var op, var l, var r) -> {
                int p = op.precedence;
                int left = op.isComparison() ? p + 1 : p;
                yield parens(p < context, show(l, left) + " "
                        + op.symbol + " " + show(r, p + 1));
            }
        };
    }

    private static String parens(boolean needed, String s) {
        return needed ? "(" + s + ")" : s;
    }
```

The `Binary` case is asymmetric, and the asymmetry follows the parser. Operators associate to the left, so a left operand of the same precedence needs no parentheses: the left operand of `-` is printed in context 5, and a `-` there prints bare. The right operand is printed in context 6, so a `-` there gets parentheses, because `1 - (2 - 3)` is a different tree from `1 - 2 - 3`. Comparisons do not chain at all, so both of their operands are printed one level tighter. Unary minus has precedence 7 and prints its operand in context 8, so a double negation comes out as `-(-x)`. `not` has precedence 3 and prints its operand in context 3, which keeps `not a > b` free of parentheses.

Parsing some over-parenthesized and under-parenthesized texts and printing them again shows the rules at work. `((1 + 2)) * (3 - 4)` comes back as `(1 + 2) * (3 - 4)`, and `1 + (2 * 3)` as `1 + 2 * 3`. `1 - (2 - 3)`, `not (a and b) or c` and `-(-x) == (y < z)` come back unchanged, because every pair of parentheses in them is needed.

<details><summary>Output: five texts, parsed and printed again</summary>

```text id="print-out" output-of="printdemo"
((1 + 2)) * (3 - 4)    (1 + 2) * (3 - 4)
1 + (2 * 3)            1 + 2 * 3
1 - (2 - 3)            1 - (2 - 3)
not (a and b) or c     not (a and b) or c
-(-x) == (y < z)       -(-x) == (y < z)
```

</details>

"Needed" has a precise meaning: parsing the printed text must give back the same tree. Records make this law easy to test, because two trees built from equal parts are `equals`, so the test is one comparison: `parse(show(t)).equals(t)`.

<Quiz id="q3" />

## An optimizer that folds constants {#optimizer}

Rules often contain arithmetic that does not depend on the ledger: `3000.00 EUR / 12` is a yearly travel budget spread over twelve months. An optimizer can compute such parts once, before the rules run against every month. This is called **constant folding**. The optimizer is a function from trees to trees, and it works bottom-up: it optimizes the children first and then looks at the node with its new children. A `Var` bound to a known constant is replaced by that constant, which is called **constant propagation**.

The interesting work happens in `binary`, and it is a showcase for nested record patterns. Each rule of algebra is one case that states the shape it looks for, several levels deep:

```java id="opt-binary"
    private static Expr binary(Binary b) {
        return switch (b) {
            case Binary(var op, Lit(var x), Lit(var y)) ->
                    fold(b, op, x, y);
            case Binary(var op, var x, Lit(Num(var one)))
                    when op == Op.MUL && isOne(one) -> x;
            case Binary(var op, Lit(Num(var one)), var x)
                    when op == Op.MUL && isOne(one) -> x;
            case Binary(var op, var x, Lit(Num(var zero)))
                    when (op == Op.ADD || op == Op.SUB)
                         && zero.signum() == 0 -> x;
            case Binary(var op, Lit(Bool(var t)), var x)
                    when op == Op.AND -> t ? x : b.left();
            case Binary(var op, Lit(Bool(var t)), var x)
                    when op == Op.OR -> t ? b.left() : x;
            case Binary other -> other;
        };
    }
```

The first case matches any operator applied to two literals, whatever their kind, and `fold` computes the result with the evaluator's own `apply`. The folded constant is therefore exactly what evaluation would have produced. The next cases remove multiplications by one and additions or subtractions of zero. The last two short-circuit `and` and `or` with a constant left side, as the evaluator does: `false and x` is `false`, and `true and x` is `x`. Two small functions handle the unary operators: `-(-x)` and `not not x` become `x`, and a negated literal becomes a literal.

Case order matters here. Once the sum in Figure 3 is folded, `1 * 150.00 EUR` has two literal operands, so the first case folds it before the multiplication-by-one cases are tried. Those cases fire only when the other operand is not a literal, as in `--month(Income) * 1`.

![Constant folding of month(Expenses) > 1 * (100.00 EUR + 50.00 EUR), in three stages from top to bottom. Top, the parsed tree: a greater-than node whose right child is a times node with children Lit 1 and a plus node over Lit 100.00 EUR and Lit 50.00 EUR. Middle, the plus node over two literals has been folded to Lit 150.00 EUR. Bottom, the times node now has two literal children, so it is folded as well: 1 times 150.00 EUR gives Lit 150.00 EUR, leaving month(Expenses) > 150.00 EUR.](figures/folding.svg)

*Figure 3. Bottom-up folding. The sum of two literals becomes one literal first; the multiplication then has two literal operands and is folded too.*

Two rewrites are deliberately missing. `fold` catches the `RuleError` of an operation that fails and leaves the node alone, so `1 / 0 > 2` stays as it is and fails when the rule runs, with the evaluator's message, instead of crashing the optimizer. And `0 * month(Income)` is not folded to zero. It is an amount, and a zero amount needs a currency that the optimizer cannot know. `x + 0` is folded to `x` because, in the finished program, the type checker runs first and guarantees that `x` is a number there. An optimizer must never change what a program means, and when in doubt it does nothing. Five examples show both sides:

- `3000.00 EUR / 12` becomes `250.00 EUR`;
- the comparison of Figure 3 becomes `month(Expenses) > 150.00 EUR`;
- `x + 0 > 2 * 3 and not not y` becomes `x > 6 and y`;
- `false and month(Expenses) > 0.00 EUR` becomes `false`;
- `--month(Income) * 1 + 0 * month(Income)` becomes `month(Income) + 0 * month(Income)`, with the double negation and the multiplication by one gone and the zero amount kept.

<details><summary>The rest of the optimizer and its output</summary>

```java id="opt-optimize"
    public static Expr optimize(Expr e, Env<Value> known) {
        return switch (e) {
            case Lit lit -> lit;
            case Var(var name) -> known.lookup(name)
                    .<Expr>map(Lit::new).orElse(e);
            case Call(var f, var args) -> new Call(f, args.stream()
                    .map(a -> optimize(a, known)).toList());
            case Neg(var x) -> negate(optimize(x, known));
            case Not(var x) -> not(optimize(x, known));
            case Binary(var op, var l, var r) -> binary(new Binary(op,
                    optimize(l, known), optimize(r, known)));
        };
    }
```

```java id="opt-fold"
    /** Computes a constant, unless that fails at run time. */
    private static Expr fold(Binary b, Op op, Value x, Value y) {
        try {
            return new Lit(Evaluator.apply(op, x, y));
        } catch (RuleError e) {
            return b;               // keep it: the error is not ours
        }
    }
```

```java id="opt-unary"
    private static Expr negate(Expr x) {
        return switch (x) {
            case Neg(var inner) -> inner;
            case Lit(var v) when Type.of(v).isNumeric() ->
                    new Lit(Evaluator.negate(v));
            default -> new Neg(x);
        };
    }

    private static Expr not(Expr x) {
        return switch (x) {
            case Not(var inner) -> inner;
            case Lit(Bool(var b)) -> new Lit(new Bool(!b));
            default -> new Not(x);
        };
    }
```

```text id="opt-out" output-of="optimizedemo"
3000.00 EUR / 12
    250.00 EUR
month(Expenses) > 1 * (100.00 EUR + 50.00 EUR)
    month(Expenses) > 150.00 EUR
--month(Income) * 1 + 0 * month(Income)
    month(Income) + 0 * month(Income)
x + 0 > 2 * 3 and not not y
    x > 6 and y
false and month(Expenses) > 0.00 EUR
    false
1 / 0 > 2
    1 / 0 > 2
```

</details>

For a whole program, the optimizer walks the statements with an environment of the names known to be constant. A `let` whose value folds to a literal is added to it and propagated into every later use. A later `let` that rebinds the name to something that is not constant removes the name again, since the old constant would now be wrong.

### Laws as properties {#laws}

"Never changes the meaning" is a claim about every possible tree, and no list of examples can confirm it. It can be tested, though, with a generator of random, well-typed trees and properties that must hold for all of them. The central one says that an expression and its optimized form have the same outcome, where an outcome is either a value (numbers compared by value, ignoring the scale of the `BigDecimal`) or the error message.

<details><summary>The value law as a jqwik property</summary>

```java id="laws"
    @Property
    void optimizingKeepsTheValue(@ForAll("expressions") Expr e) {
        String before = outcome(e);
        String after = outcome(Optimizer.optimize(e, Env.empty()));
        assertThat(after).isEqualTo(before);
    }
```

</details>

Three more properties sit beside it: printing and then parsing gives back the same tree, optimizing keeps the type, and optimizing twice changes nothing more than optimizing once. The property-testing library jqwik runs each one on a thousand random trees by default. When a rewrite is wrong it usually finds a counterexample within seconds and shrinks it to a tree of a few nodes. [Testing modern Java](/testing-functional-java#generators) shows how to write such generators.

<Quiz id="q4" />

<Quiz id="q5" />

## A type checker {#types}

The evaluator throws when a rule compares an amount with a number, but only when that rule runs, perhaps months after it was written. A **type checker** finds such mistakes by looking at the tree alone, before anything runs. It is an evaluator of a different kind: instead of the value of each node, it computes the *type* of that value. The types are an enum `Type` with the constants `NUMBER`, `MONEY`, `BOOLEAN` and `ACCOUNT`, and `Type.of(value)` is a `switch` that gives the type of each kind of `Value`.

The type checker follows the evaluator node for node. A literal has the type of its value, and a name has the type bound in a type environment. A call is checked against a map from each built-in to its parameter types: `month` takes an account, and `average` takes an account and a number. Both return money. A negation needs a number or an amount, and `not` needs a Boolean. For the binary operators the rules form a table, and `TypeChecker.binary` writes the table down as a `switch` over the operator:

| Operator | Operand types | Result |
|---|---|---|
| `+` `-` | number and number, or money and money | the same type |
| `*` | number times number | number |
| `*` | number times money, or money times number | money |
| `/` | number by number | number |
| `/` | money by number | money |
| `/` | money by money | number |
| `<` `<=` `>` `>=` | number and number, or money and money | Boolean |
| `==` `!=` | two equal types, except accounts | Boolean |
| `and` `or` | Boolean and Boolean | Boolean |

Every other combination has no type and is an error. Compare the table with `apply` in the [evaluator](#apply): each case there that computes a value has a row here that promises its type, and money times money, which `apply` rejects, has no row here either. Keeping the two in step is exactly what the property "optimizing keeps the type" and its companions test from the other side.

<details><summary>The type checker's code</summary>

```java id="typeof"
    public static Type typeOf(Expr e, Env<Type> env) {
        return switch (e) {
            case Lit(var value) -> Type.of(value);
            case Var(var name) -> env.lookup(name).orElseThrow(
                    () -> new RuleError("unknown name " + name));
            case Call(var f, var args) -> {
                List<Type> actual = args.stream()
                        .map(a -> typeOf(a, env)).toList();
                List<Type> expected = FUNCTIONS.get(f);
                if (expected == null) {
                    throw new RuleError("unknown function " + f);
                }
                if (!actual.equals(expected)) {
                    throw new RuleError(f + " takes " + expected
                                        + ", not " + actual);
                }
                yield MONEY;
            }
            case Neg(var x) -> {
                Type t = typeOf(x, env);
                if (!t.isNumeric()) {
                    throw new RuleError("cannot negate " + t);
                }
                yield t;
            }
            case Not(var x) -> expect(BOOLEAN, x, env);
            case Binary(var op, var l, var r) -> {
                Type left = typeOf(l, env);
                Type right = typeOf(r, env);
                yield binary(op, left, right).orElseThrow(
                        () -> new RuleError("cannot apply " + op.symbol
                                + " to " + left + " and " + right));
            }
        };
    }
```

```java id="type-binary"
    static Optional<Type> binary(Op op, Type l, Type r) {
        boolean same = l == r && l.isNumeric();
        return Optional.ofNullable(switch (op) {
            case ADD, SUB -> same ? l : null;
            case MUL -> l == NUMBER && r.isNumeric() ? r
                      : l == MONEY && r == NUMBER ? MONEY : null;
            case DIV -> l.isNumeric() && r == NUMBER ? l
                      : l == MONEY && r == MONEY ? NUMBER : null;
            case LT, LE, GT, GE -> same ? BOOLEAN : null;
            case EQ, NE -> l == r && l != ACCOUNT ? BOOLEAN : null;
            case AND, OR -> l == BOOLEAN && r == BOOLEAN ? BOOLEAN
                                                         : null;
        });
    }
```

```text id="check-out" output-of="checkdemo"
month(Expenses) / month(Income)
    number
month(Expenses:Food) > 400
    error: cannot apply > to money and number
2 * limit > limit * limit
    error: cannot apply * to money and money
average(Expenses:Food)
    error: average takes [account, number], not [account]

"too much": cannot apply > to money and boolean
"typo": unknown name fod
"food": expected boolean, found money in food
```

</details>

Each case of `binary` returns the result type, or `null` for a combination that has none, and `Optional.ofNullable` turns the `null` into an empty `Optional` that the caller converts into a `RuleError`. With `limit` known to be an amount, the type checker gives these answers:

- `month(Expenses) / month(Income)` has type number. Spending divided by income is a ratio, so a rule such as `month(Expenses) / month(Income) < -0.8` is well typed.
- `month(Expenses:Food) > 400` fails with `cannot apply > to money and number`.
- `2 * limit > limit * limit` fails with `cannot apply * to money and money`.
- `average(Expenses:Food)` fails because `average` takes an account and a number.

A whole program is checked statement by statement. A `let` extends the type environment, and an `alert` must have a Boolean condition. Errors are collected instead of thrown: `check` catches the `RuleError` of each statement and adds its message to a list, so a user with three mistakes learns about all three at once. In a program whose `cap` is bound to a comparison, the type checker reports that one alert compares money with a Boolean, that another uses the misspelled name `fod`, and that an alert without a name has the condition `food`, which is money where a Boolean is expected.

> [!DEEPER] Going deeper
> The type checker is an evaluator over *abstract* values: a type stands for every value a node could have at run time. Computing facts that hold for all possible runs in this way is called abstract interpretation. Constant folding is another instance, whose abstract values are "this constant" and "unknown". Compilers use the same idea with richer abstract values, such as ranges of integers, to remove array bounds checks or prove that a reference is never null.

<Quiz id="q6" />

## Environments as immutable maps {#environments}

Each of the three phases that walk a program needs to know what the names mean at each point. The type checker needs their types, the evaluator their values, and the optimizer the constants among them. One generic record, `Env<V>`, serves all three. It wraps a `Map<String, V>`, and its compact constructor stores an unmodifiable copy made with `Map.copyOf`. `lookup(name)` returns an `Optional<V>`, and `with(name, value)` returns a *new* environment with one more binding, leaving the original as it was. `Env` is an immutable map with a friendlier interface, in the sense of [immutability in Java](/immutability-in-java).

That is what makes environments safe to hand around. When an alert fires, the evaluator's `run` method stores the alert together with the environment it saw in a record, `Fired(Alert alert, Env<Value> env)`. The local variable `env` in `run` is reassigned after every `let`, but no environment is ever changed, so each `Fired` record keeps its own version, and nothing that happens later can change it.

Consider a program that binds `limit` to 100 euros, raises an alert, rebinds `limit` to `limit * 2`, and raises a second alert, run against books in which every total is 250 euros. Both alerts fire. The first one's environment still says that `limit` is `100.00 EUR`, and the second one's says `200.00 EUR`. The same holds for an environment `base` with `limit` bound to 400 euros, extended into `strict` by rebinding `limit` to 300 euros and adding `months`: `base` still has one name and the old limit.

![Three environments created in order by the program let limit = 100.00 EUR, alert first, let limit = limit * 2, alert second. The empty environment leads by with(limit) to an environment holding limit = 100.00 EUR, and that one leads by with(limit) to an environment holding limit = 200.00 EUR. The first Fired record points at the middle environment and the second Fired record points at the last one. A note says the middle environment still holds 100.00 EUR after the rebinding.](figures/environments.svg)

*Figure 4. Each `let` makes a new environment. A fired alert keeps a reference to the version it saw.*

<details><summary>The Env record, the evaluator's run method and the output of both experiments</summary>

```java id="env"
public record Env<V>(Map<String, V> bindings) {

    public Env {
        bindings = Map.copyOf(bindings);
    }

    public static <V> Env<V> empty() {
        return new Env<>(Map.of());
    }

    public Optional<V> lookup(String name) {
        return Optional.ofNullable(bindings.get(name));
    }

    /** A new environment with one more binding; this is unchanged. */
    public Env<V> with(String name, V value) {
        Map<String, V> more = new HashMap<>(bindings);
        more.put(name, value);
        return new Env<>(more);
    }
}
```

```java id="run"
    /** An alert that fired, with the names bound at that point. */
    public record Fired(Alert alert, Env<Value> env) { }

    /** Runs a program top to bottom; returns the alerts that fire. */
    public List<Fired> run(Program program, Env<Value> start) {
        Env<Value> env = start;
        List<Fired> fired = new ArrayList<>();
        for (Stmt s : program.statements()) {
            switch (s) {
                case Let(var name, var value) ->
                        env = env.with(name, eval(value, env));
                case Alert a -> {
                    if (truth(eval(a.condition(), env))) {
                        fired.add(new Fired(a, env));
                    }
                }
            }
        }
        return List.copyOf(fired);
    }
```

```text id="env-out" output-of="envdemo"
[limit] limit = 400.00 EUR
[limit, months] limit = 300.00 EUR
first fired, limit = 100.00 EUR
second fired, limit = 200.00 EUR
```

</details>

With one mutable map shared by all the statements, the first alert would have reported 200 euros, the value after the rebinding. That bug is easy to write and hard to see, because the alert did fire for the right reason and only its report is wrong.

> [!DEEPER] Going deeper
> `with` copies the whole map twice, once into a `HashMap` and once more in `Map.copyOf`, so binding $n$ names one after another copies $1 + 3 + \dots + (2n - 1) = n^2$ entries in total, which is $O(n^2)$. For a rules file this cost cannot be measured; for a real language it is too slow. A chain of frames, a record `Frame<V>` holding a name, a value and a parent frame, extends an environment with one allocation and shares everything else, at the price of a lookup that walks the chain, $O(n)$ for $n$ names. A [persistent](/immutability-in-java#persistent) hash map, from libraries such as Vavr or PCollections (the JDK has none), copies only the path to the changed entry. Either fits behind the interface of `Env` without changing any phase.

<Quiz id="q7" />

## Adding a node and following the compiler errors {#new-node}

Sooner or later a language grows. Suppose users ask for a conditional expression, `if c then a else b`, so that a rule can use a limit of 400 euros in months with income and 200 euros in other months. The tree needs one more kind of node, a record `If` with three expressions, `test`, `yes` and `no`, added to the permitted records of `Expr`. Nothing else has been changed yet. Compiling the grown `Expr` together with the unchanged printer gives:

```text id="grown-err" output-of="grownexpr"
Printer.java:44: error: the switch expression does not cover all possible input values
        return switch (e) {
               ^
Printer.java:74: error: the switch expression does not cover all possible input values
        return indent + switch (e) {
                        ^
```

Both of the printer's `switch` expressions over `Expr` are reported, `show` and `tree`, each at its exact line. The same happens to the evaluator, the optimizer and the type checker, whose `switch` expressions are just as exhaustive and have no `default`. In total five `switch` expressions break: `Printer.show`, `Printer.tree`, `Evaluator.eval`, `Optimizer.optimize` and `TypeChecker.typeOf`. Nobody has to search the code base for "every place that handles expressions", because the compiler's [exhaustiveness check](/sealed-types#exhaustive) knows them all. This is the advantage that the [expression problem](/algebraic-data-types) promised for sealed types: adding an operation is one new function, and adding a node is a list of compile errors that guides you through every function.

<details><summary>The grown Expr</summary>

```java id="grown-src"
sealed interface Expr {
    record Lit(Value value) implements Expr { }
    record Var(String name) implements Expr { }
    record Call(String function, List<Expr> args) implements Expr { }
    record Neg(Expr operand) implements Expr { }
    record Not(Expr operand) implements Expr { }
    record Binary(Op op, Expr left, Expr right) implements Expr { }
    /** if test then yes else no: the new node */
    record If(Expr test, Expr yes, Expr no) implements Expr { }
}
```

</details>

> [!WARNING]
> The optimizer's `negate` and `not` end in `default`, and they stay silent when `If` is added. They treat an `If` like any expression they cannot simplify, which happens to be correct, but only a person's review makes it so. A `default` over a sealed type is a promise that no future alternative needs special treatment, and the compiler cannot check that promise. Prefer listing the cases when the list is short.

> [!DEEPER] Going deeper
> In a normal build you see the errors one class at a time. Compiling all of the interpreter's sources with the grown `Expr` reports only the type checker's `switch`: once `javac` has found errors, it skips flow analysis, where exhaustiveness is checked, for the classes that follow. The hidden option `-XDshould-stop.ifError=FLOW` makes it continue and list all five `switch` expressions at once. Because the option is undocumented, it may change between releases.

<Quiz id="q8" />

## Budget alerts against a ledger {#budget-alerts}

Budget alerts put the pieces together. The evaluator asks `Books` for totals, and the bookkeeping program answers from its ledger: a record `LedgerBooks` holds the ledger, the month being checked and a currency for empty totals, and its `total` method is a stream query that keeps the lines under the account in the wanted month and adds up their amounts. Loading a rules file runs the phases in order: parse, check, optimize. A file with type errors is refused as a whole, before any rule runs. Evaluating the checked program for a month produces the alerts that fire.

An alert is more useful when it says why it fired. Most conditions end in a comparison, and a helper, `because`, finds it with a `while` loop whose condition is a record pattern: `last instanceof Binary(var op, _, var r)` follows `and` and `or` nodes to their right operand. It then evaluates both sides of the comparison in the environment the alert fired in.

<details><summary>Loading the rules and finding the alerts</summary>

```java id="ledger-books"
public record LedgerBooks(Ledger ledger, YearMonth month,
                          Currency currency) implements Books {

    @Override
    public Money total(Account account, int monthsAgo) {
        YearMonth wanted = month.minusMonths(monthsAgo);
        return ledger.lines()
                .filter(l -> l.account().isUnder(account.name()))
                .filter(l -> YearMonth.from(l.date()).equals(wanted))
                .map(Line::amount)
                .reduce(Money.zero(currency), Money::plus);
    }
}
```

```java id="load"
    /** Parses, checks and optimizes a rules file, or fails. */
    public static Program load(String text) {
        Program program = Parser.program(text);
        List<String> errors = TypeChecker.check(program);
        if (!errors.isEmpty()) {
            throw new RuleError(String.join("\n", errors));
        }
        return Optimizer.optimize(program);
    }
```

</details>

Running the rules file from the start of the chapter against a sample ledger for January, February and March 2026 first prints the optimized program and then the alerts of each month:

<details><summary>Output: the optimized rules and three months of alerts</summary>

```text id="alerts-out" output-of="budgetalerts"
let food = month(Expenses:Food)
let lastFood = average(Expenses:Food, 1)
let travelBudget = 250.00 EUR
alert "Food over 150 a month"
    when food > 150.00 EUR
alert "Food up 20% on last month"
    when lastFood > 0.00 EUR and food > 1.2 * lastFood
alert "Travel over budget"
    when month(Expenses:Travel) > 250.00 EUR
alert "Spent more than earned"
    when month(Expenses) > -month(Income)

2026-01  no alerts
2026-02
  Food over 150 a month: 184.50 EUR > 150.00 EUR
  Food up 20% on last month: 184.50 EUR > 149.40 EUR
  Spent more than earned: 1134.50 EUR > 0.00 EUR
2026-03
  Food over 150 a month: 151.20 EUR > 150.00 EUR
  Travel over budget: 420.00 EUR > 250.00 EUR
  Spent more than earned: 571.20 EUR > 0.00 EUR
```

</details>

The travel budget was folded to `250.00 EUR` and propagated into its rule, while `food` and `lastFood` depend on the ledger and stay names. January raises nothing: food cost 124.50 euros, and the salary of 2500 euros covered all spending. The second rule's first half, `lastFood > 0.00 EUR`, skips a month with no history. In February groceries of 98.00 and a dinner of 86.50 make $98.00 + 86.50 = 184.50$ euros of food, above the limit and above $1.2 \times 124.50 = 149.40$, so both food rules fire. March's 420 euros of train tickets break the travel budget. The last rule fires in February and March because the salary arrived only in January, so `-month(Income)` is zero in those months.

The ledger reaches the interpreter only through `Books`, a one-method boundary. A good exercise is to add a built-in `last(A)`, the total of the previous month: it changes the evaluator's `call` and the type checker's table of signatures, and leaves the tree, the parser, the printer and the optimizer untouched. Boundaries of this kind are what [functional architecture](/functional-architecture#hexagonal) builds whole programs around.
