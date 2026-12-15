---
title: "Python Essentials for Machine Learning and a First Model"
slug: "getting-started-with-python-for-machine-learning-a-beginners-guide"
date: "2024-12-10T05:38:15.663Z"
updated: "2026-12-14"
description: "A fast course in the Python that machine-learning libraries assume, for readers who already program in C or Java: types, operators, lists, dictionaries, functions and modules. It ends with NumPy, pandas and a first scikit-learn model that fits a line to five points and predicts with it."
tags: [machine-learning, python, numpy, pandas, scikit-learn, linear-regression, matplotlib]
series: "Machine Learning with Python"
series_order: 4
teaches: [python-types-dynamic-typing, type-conversion, python-operators, control-flow, functions-and-scope, lists-slicing-comprehensions, dictionaries, dict-views, f-strings-formatting, modules-and-imports, numpy-teaser, pandas-teaser, sklearn-fit-predict, first-linear-regression, matplotlib-teaser]
mentions: [ndarray, dtype-shape-ndim, vectorization-vs-loops, pandas-dataframe, pandas-series, simple-linear-regression, least-squares-derivation, sklearn-linearregression, conda-environments, jupyter-kernel, train-validation-test-split]
prerequisites: [getting-started-with-anaconda-and-jupyter-notebook-on-windows-for-python-programming]
merged_from: [getting-started-with-python-for-machine-learning-a-beginners-guide]
---

The machine-learning libraries of this series, NumPy for arrays, pandas for tables, scikit-learn for classical models, matplotlib for plots and PyTorch for neural networks, are all used from Python. This chapter teaches the part of Python they take for granted. It is written for readers who already program in C or Java, so it moves quickly over what every language has and slows down where Python differs: names that refer to objects, integers without a size limit, slices, dictionary views, default arguments, and the difference between `is` and `==`. It ends with a first model: a straight line fitted to five points, and a prediction made with it.

Most sections show one short program and its exact output. Run them as you read, in a notebook cell or a file, and try changing a line and predicting the new output before you run it.

**Prerequisites:** a working Python with NumPy, pandas, scikit-learn and matplotlib, set up as in [the environment chapter](/getting-started-with-anaconda-and-jupyter-notebook-on-windows-for-python-programming), and some programming experience in any language. The chapter often compares Python with C and Java; [Java for C programmers](/basics-of-java-for-c-programmers) covers the Java side of those comparisons.

## Names, objects and types {#types}

In C, `int x = 10;` reserves a box named x that can only ever hold an int. In Python, every value is an **object** in memory that carries its own type. A variable is a **name** that refers to an object, and the assignment `x = 10` binds the name x to an int object whose value is 10. A later assignment `x = "ten"` binds the same name to a str object. The name itself has no type. This is what **dynamic typing** means: types belong to objects, they are checked while the program runs, and they are never declared.

The built-in types you need first are these:

- `int` holds whole numbers of any size.
- `float` holds numbers with a fractional part, stored as 64-bit IEEE 754 doubles.
- `bool` has the two values `True` and `False`.
- `str` holds text, as an immutable sequence of characters.
- `None` is the single value of type `NoneType`, meaning "no value". A function that returns nothing returns `None`.

Two of these behave differently from their C and Java namesakes. An int never overflows, because Python stores as many digits as the value needs, so $2^{100}$ comes out exact. A float is the same IEEE double as C's `double`, with 53 bits of precision, so most decimal fractions are stored only approximately: 0.1 + 0.2 prints as 0.30000000000000004. [Know your floats better](/know-your-floats-better#decimal-to-binary) explains why. For machine learning the practical rules are to round when you print and to compare floats with a tolerance.

```python title="basics.py"
x = 10                       # the name x refers to an int object
print(type(x).__name__, x)
x = "ten"                    # now x refers to a str object
print(type(x).__name__, x)
print(2 ** 100)              # an int grows as large as it needs to
print(0.1 + 0.2)             # a float is a 64-bit IEEE 754 double
print(7 / 2, 7 // 2, 7 % 2, -7 // 2, -7 % 2)
print(int("25") + 1, int(5.7), int(-5.7), float("3.5"), str(42) + "!")
print(bool(""), bool("False"), bool(0.0), bool([0]))
print(True + True, 1 < 3 < 5, 0 or "default", 3 and 4)
a = [1, 2, 3]
b = [1, 2, 3]
print(a == b, a is b)
qty, price = 3, 2.5
print(f"{qty} items cost {qty * price:.2f}, {2 / 3:.3f}, {0.256:.1%}, {qty=}")
```

```text output-of="basics.py"
int 10
str ten
1267650600228229401496703205376
0.30000000000000004
3.5 3 1 -4 1
26 5 -5 3.5 42!
False True False True
2 True default 4
True False
3 items cost 7.50, 0.667, 25.6%, qty=3
```

The first two output lines show one name with two types in turn. The third line is $2^{100}$, all 31 digits of it, where a C int would have wrapped around long before and Java would need `BigInteger`.

Because names only refer to objects, two names can refer to the same object. In the program, a and b refer to two separate lists that happen to hold equal values. The operator `==` compares values, so `a == b` is True. The operator `is` compares identity, that is, whether both names refer to the very same object, so `a is b` is False. After `c = a`, the names c and a refer to one list, and `c is a` is True.

![Left: the names a and b each point to their own list object, and the two lists hold equal values, so a == b is True and a is b is False. Right: after c = a, both names point to the same list object, so c is a is True and a change made through c is seen through a.](figures/names-objects.svg)

*Figure 1. Names refer to objects. `==` compares the values of two objects, while `is` asks whether two names refer to the same object.*

Use `is` for one thing only, testing for `None` as in `if result is None:`. For everything else, compare values with `==`.

> [!DEEPER] Going deeper
> The C implementation of Python, CPython, keeps one shared object for each integer from −5 to 256 and reuses it, so `x is y` can be True for two small ints that were computed separately, and is often False for two equal ints of 1000 computed separately. Short strings are often shared in the same way. These are details of one implementation and may change, which is why `is` between numbers or strings is a bug even when it seems to work, and why Python warns when you write `is` next to a literal. Interviewers like this question because the honest answer is "`is` compares identity, and identity of equal immutable values is not guaranteed".

### Operators {#operators}

The arithmetic operators `+`, `-` and `*` work as in C. The others need care.

- `/` is true division and always gives a float: 7 / 2 is 3.5, and even 10 / 5 is 2.0.
- `//` is floor division. It rounds down, toward minus infinity, so 7 // 2 is 3 and -7 // 2 is -4. C and Java round toward zero and give -3.
- `%` is the remainder that goes with `//`, so that `a == (a // b) * b + a % b` always holds. Its sign follows the divisor: -7 % 2 is 1, where C gives -1.
- `**` is the power operator. It binds more tightly than a unary minus, so `-2 ** 2` is -4.

Comparisons can be chained as in mathematics: `1 < 3 < 5` means `1 < 3 and 3 < 5`. The logical operators are the words `and`, `or` and `not`. Like `&&` and `||` in C, `and` and `or` stop as soon as the answer is known, and they return the operand that decided the answer, which need not be a bool. `0 or "default"` evaluates to `"default"` because 0 counts as false, and `3 and 4` evaluates to 4.

In a condition, every built-in object counts as true or false. Zero of any numeric type, `None`, `False`, the empty string and empty containers count as false, and every other built-in value as true. That is why `bool("False")` is True (a non-empty string) and `bool([0])` is True (a list with one element). `bool` is a subclass of `int` with `True` equal to 1, so `True + True` is 2. Summing comparison results therefore counts the True ones, a common way to count correct predictions.

> [!DEEPER] Going deeper
> NumPy arrays and pandas tables do not follow this rule. `if arr:` on an array with more than one element raises `ValueError` ("The truth value of an array with more than one element is ambiguous"), and pandas does the same for a Series or DataFrame. Say what you mean with `arr.any()`, `arr.all()`, `arr.size > 0` or `df.empty`.

There is no `++` operator; write `n += 1`.

<Quiz id="q1" />

### Converting between types {#conversion}

Python never converts between a str and a number on its own: `"42" + 1` raises a `TypeError` where Java would build the string `"421"`. You convert explicitly with the type's name.

- `int("25")` parses the string and gives 25. Surrounding spaces are allowed, but `int("3.5")` raises `ValueError`; write `int(float("3.5"))` when the text may contain a decimal point.
- `int(5.7)` is 5 and `int(-5.7)` is -5. Converting a float to an int truncates toward zero, unlike `//`.
- `float("3.5")` and `str(42)` work as their names suggest.
- `bool(x)` applies the truth rules above.

Reading a CSV file by hand gives you strings, so conversions like these come first in any data-loading code; pandas does them for whole columns at once.

> [!DEEPER] Going deeper
> `round` rounds halves to the even neighbour, which avoids a bias when many halves are rounded: `round(2.5)` is 2 and `round(3.5)` is 4. `round(2.675, 2)` gives 2.67, because the double nearest to 2.675 is slightly smaller than 2.675. Both surprise people who expect the school rule, and both are correct IEEE behaviour.

### Formatting with f-strings {#f-strings}

An f-string is a string literal with an `f` in front. Inside it, any expression in braces is evaluated and inserted, and a format specification after a colon controls how it looks. The last line of the program shows the four you will use most:

- `{qty * price:.2f}` prints a float with exactly 2 decimals, here 7.50.
- `{2 / 3:.3f}` prints 0.667, the value rounded to 3 decimals for display only.
- `{0.256:.1%}` multiplies by 100 and adds a percent sign: 25.6%.
- `{qty=}` prints the expression, an equals sign and the value, which is handy for debugging.

Width and alignment go before the precision: `{name:>10}` right-aligns in 10 characters, and `{n:,}` puts commas between thousands. Every program in this series rounds its floats this way.


## Lists, tuples and dictionaries {#collections}

Data in a machine-learning program usually starts in Python's built-in containers before reaching NumPy and pandas. A **list** is an ordered, growable sequence of any objects, written `[10, 20, 30]`. A **tuple** is an ordered sequence that cannot change after it is created, written `(3, 4)`. A **dictionary** maps keys to values, written `{"apple": 100}`. The program below uses all three.

```python title="collections.py"
import copy

nums = [10, 20, 30, 40, 50, 60]
print(nums[1:4], nums[:2], nums[-2:], nums[::2], nums[::-1])
nums.append(70)
nums.insert(0, 5)
nums.remove(40)
print(nums, len(nums), sorted([3, 1, 2]), [3, 1, 2].sort())
squares = [n * n for n in range(1, 6)]
print(squares, [s for s in squares if s % 2 == 1])
point = (3, 4)
x, y = point
print(x * y, point[1])
grid = [[1, 2], [3, 4]]
alias, shallow, deep = grid, grid[:], copy.deepcopy(grid)
grid[0][0] = 99
print(alias[0][0], shallow[0][0], deep[0][0], shallow is grid)
prices = {"apple": 100, "banana": 30, "cherry": 200}
keys = prices.keys()
prices["date"] = 150
del prices["banana"]
print(keys)
print(prices.get("kiwi", 0), "apple" in prices, list(prices.items())[0])
```

```text output-of="collections.py"
[20, 30, 40] [10, 20] [50, 60] [10, 30, 50] [60, 50, 40, 30, 20, 10]
[5, 10, 20, 30, 50, 60, 70] 7 [1, 2, 3] None
[1, 4, 9, 16, 25] [1, 9, 25]
12 4
99 99 1 False
dict_keys(['apple', 'cherry', 'date'])
0 True ('apple', 100)
```

### Indexing and slicing {#slicing}

Indexes start at 0, as in C. A negative index counts from the end, so `nums[-1]` is the last element and `nums[-2]` the one before it. An index past either end raises `IndexError`.

A **slice** `nums[start:stop:step]` picks out a new list. It starts at index `start`, goes up to but not including `stop`, and moves by `step`. Any part may be left out: start defaults to the beginning, stop to the end, and step to 1. The easiest way to read a slice is to picture the indexes as cuts between the elements, as in Figure 2. Then `nums[1:4]` is everything between cut 1 and cut 4, the three elements 20, 30 and 40, and for cuts inside the list the length of `nums[a:b]` is $b - a$.

![The list nums drawn as six boxes. Above the boxes, the cuts between them are numbered from the left starting at 0; below, they are numbered from the end with negative numbers. The slice nums[1:4] is highlighted as the three boxes between cut 1 and cut 4. The slice nums[-2:] is highlighted as the last two boxes.](figures/slicing.svg)

*Figure 2. Slice positions are cuts between the elements. `nums[1:4]` takes the three elements between cut 1 and cut 4.*

The first output line shows five slices: the middle three elements, the first two, the last two, every second element, and the whole list reversed by a step of −1. With a negative step the slice walks backwards, starting from the end when no start is given. Slices are forgiving where indexes are strict: `nums[4:100]` simply stops at the end of the list and `nums[100:]` is the empty list, without an error.

Strings are sequences too, so `"python"[1:4]` is `"yth"`. Unlike lists, strings are immutable, and assigning to `s[0]` raises `TypeError`. NumPy arrays and pandas use the same slice notation.

<Quiz id="q2" />

### List methods and comprehensions {#comprehensions}

A list changes in place through its methods. `append(x)` adds x at the end, `insert(i, x)` puts x before index i, `remove(x)` deletes the first element equal to x, and `pop()` removes and returns the last element. After the three calls in the program the list has 7 elements, as the second output line shows.

There are two ways to sort. The function `sorted(seq)` returns a new sorted list and leaves its argument alone. The method `lst.sort()` sorts the list in place and returns `None`, which the output shows. Writing `nums = nums.sort()` is therefore a classic bug: it sorts the list and then throws it away.

A **list comprehension** builds a list from a loop in one expression:

$$
[\,n \cdot n \text{ for } n \text{ in range}(1, 6)\,] = [1, 4, 9, 16, 25].
$$

`range(1, 6)` produces the integers from 1 up to, but not including, 6, following the same half-open rule as slices. An `if` clause at the end keeps only some elements, so `[s for s in squares if s % 2 == 1]` gives the odd squares 1, 9 and 25. A comprehension says what the new list contains rather than how to append to it, and it is slightly faster than the equivalent loop. The same form builds dictionaries: `{w: len(w) for w in ["fit", "predict"]}` maps each word to its length.

<Quiz id="q3" />

### Tuples {#tuples}

A tuple is a sequence that cannot change: it has no `append`, and assigning to an element raises `TypeError`. Use a list for a varying number of similar items, such as the rows of a data set, and a tuple for a fixed group of values that belong together, such as a point `(3, 4)` or the shape `(5, 1)` of an array. A tuple whose elements are all hashable, such as numbers, strings or other such tuples, can be used as a dictionary key, which a list cannot. A tuple fixes only which objects it holds: in `([1, 2], 3)` the inner list can still change, and that tuple cannot be a key.

The line `x, y = point` **unpacks** the tuple into two names, giving the product 12 in the output. Unpacking works with any sequence of the right length, and it is how a function returns several values: `return mean, std` returns one tuple, and `m, s = stats(data)` unpacks it. One detail catches everyone once: `(1)` is just the int 1 in parentheses, and a tuple with one element needs a trailing comma, `(1,)`.

### Aliases, shallow copies and deep copies {#copies}

Since names refer to objects, `alias = grid` copies nothing. It binds a second name to the same list. A slice such as `grid[:]`, or `list(grid)`, or `grid.copy()`, makes a **shallow copy**: a new outer list whose elements are the same objects as before. For a list of lists, the inner lists are shared. `copy.deepcopy(grid)` makes a **deep copy**, copying the inner lists too, all the way down.

The fifth output line shows the difference. After `grid[0][0] = 99`, the alias sees 99 because it is the same list. The shallow copy also sees 99, because its first element is the very same inner list as grid's, although `shallow is grid` is False. Only the deep copy still holds 1.

![Top: the names grid and alias point to one outer list. The name shallow points to a second outer list, but the slots of both outer lists point to the same two inner lists, so the changed element shows through all three names. Bottom: the name deep points to its own outer list with its own inner lists, which still hold the original values.](figures/copies.svg)

*Figure 3. After `grid[0][0] = 99`: an alias is the same list, a shallow copy shares the inner lists, and a deep copy shares nothing.*

The same question comes back with NumPy arrays and pandas tables, where some operations return a view of the same data and others a copy; the [NumPy and pandas chapter](/pandas-and-numpy-heroes-behind-the-scenes#views) gives the rules.

<Quiz id="q4" />

### Dictionaries {#dicts}

A dictionary, `dict`, stores key-value pairs and finds the value for a key in constant time on average, using a hash table. Keys must be hashable, which in practice means immutable: strings, numbers and tuples of those are fine, and a list as a key raises `TypeError`. Values may be anything.

- `prices["apple"]` reads a value and raises `KeyError` if the key is missing. `prices.get("kiwi", 0)` returns a default instead, 0 in the program.
- `prices["date"] = 150` adds a new key or overwrites an existing one.
- `del prices["banana"]` removes a key.
- `"apple" in prices` tests whether a key is present.

A dictionary remembers the order in which keys were first inserted, and the language guarantees this order. Overwriting the value of an existing key keeps its position.

### Dictionary views {#views}

The methods `keys()`, `values()` and `items()` return **views**: small objects of types `dict_keys`, `dict_values` and `dict_items` that look into the dictionary without copying it. A view is live. In the program, `keys` was taken while the dictionary held apple, banana and cherry. Printing it after the insertion and the deletion shows the current keys, `dict_keys(['apple', 'cherry', 'date'])`.

Views are iterable, so `for name, price in prices.items():` walks through the pairs, each as a tuple. They support `len` and `in`, and key and item views also support set operations such as `prices.keys() & {"apple", "kiwi"}`. They cannot be indexed: `keys[0]` raises `TypeError`. When you need a list, or a snapshot that will not change, call `list(prices.items())`, as the last output line does.

Adding or removing keys while you iterate over a dictionary or one of its views is a bug. CPython raises a `RuntimeError` ("dictionary changed size during iteration") when the number of keys has changed, but a loop that deletes one key and adds another can finish silently with keys skipped, and the language only promises that such a loop may raise or may miss entries. To add or remove keys in a loop, iterate over a snapshot such as `list(prices)`.

<Quiz id="q5" />

## Control flow and functions {#functions}

This program shows decisions, loops and functions, and ends with a default argument that remembers values from earlier calls.

```python title="functions.py"
def grade(score, pass_mark=50):
    """Return a letter for a score out of 100."""
    if score >= 80:
        return "A"
    elif score >= pass_mark:
        return "B"
    else:
        return "F"

for i, s in enumerate([91, 65, 42]):
    print(i, s, grade(s), grade(s, pass_mark=70))

balance, years = 1000, 0
while balance < 2000:
    balance = balance * 1.1
    years += 1
print(years, f"{balance:.2f}")

rate = 0.5
def scaled(x):
    rate = 2                      # a new local name
    return x * rate

print(scaled(5), rate)

def add_item(item, basket=[]):    # the default list is made once
    basket.append(item)
    return basket

print(add_item("a"))
print(add_item("b"))
```

```text output-of="functions.py"
0 91 A A
1 65 B F
2 42 F F
8 2143.59
10 0.5
['a']
['a', 'b']
```

### if, for and while {#control-flow}

Python marks blocks by indentation instead of braces. The colon at the end of `if`, `elif`, `else`, `for`, `while` and `def` opens a block, and every line of the block is indented by the same amount, by convention 4 spaces. A line indented less ends the block. `elif` is Python's "else if".

The `for` loop always iterates over a collection or another iterable object. There is no C-style `for (i = 0; i < n; i++)`. To loop over numbers, iterate over `range(n)`, which gives 0, 1, ..., n − 1. When you need both the position and the element, `enumerate` gives pairs, which the program unpacks into i and s. `zip(a, b)` walks two sequences side by side and stops at the end of the shorter one.

The `while` loop repeats while its condition is true. In the program, 1000 grows by 10% a year until it reaches at least 2000, which takes 8 years: $1000 \times 1.1^{7} \approx 1948.72$ is still short and $1000 \times 1.1^{8} \approx 2143.59$ is enough. `break` leaves a loop early and `continue` skips to the next iteration, as in C.

> [!DEEPER] Going deeper
> A `for` or `while` loop may have an `else` block, which runs only if the loop ended without `break`. It reads oddly, but it expresses "search, and do this if nothing was found" without a flag variable. A loop over `[3, 5, 7]` that breaks at the first even number never breaks, so its `else` block runs and can report that no even number was found. Most style guides suggest a comment next to such an `else`, because many readers expect it to belong to an `if`.

### Defining functions {#defining}

`def` defines a function. The string literal on the first line of the body is its **docstring**, which `help(grade)` and editors show. A function that reaches its end without `return` returns `None`.

Parameters can have default values, as `pass_mark=50` does, and a call can name its arguments, as in `grade(s, pass_mark=70)`. Named arguments make calls readable, and scikit-learn uses them everywhere, for example `LinearRegression(fit_intercept=False)`. With a pass mark of 70, the score 65 becomes an F, which is the last column of the second output line. A parameter written `*args` collects any extra positional arguments into a tuple, and `**kwargs` collects extra named arguments into a dictionary.

Arguments are passed by assignment: the parameter becomes a new name for the caller's object. If the function changes a mutable object, for example by appending to a list, the caller sees the change. If it rebinds the parameter with `=`, only the local name changes. This is sometimes called call by object reference: nothing is copied, and the function cannot rebind the caller's variable.

### Scope {#scope}

A name assigned inside a function is **local** to that function. In the program, `scaled` assigns `rate = 2`, which creates a local name and leaves the global `rate` at 0.5, as the fifth output line shows. When Python looks a name up, it searches four scopes in order: the local function, any enclosing functions, the module's global names, and the built-in names such as `len` and `print`. This is often remembered as LEGB.

The rule has a sharp edge. If a function assigns to a name anywhere in its body, the name is local in the whole body. So a function that runs `counter += 1` with a global `counter` fails with `UnboundLocalError`, because `counter` is local and has no value yet when it is read. Writing `global counter` at the top of the function makes the name refer to the module's variable. Passing values in and returning results is usually the better design.

### The mutable default argument {#mutable-default}

The last two output lines are the most famous Python interview question. `add_item("b")` returns `['a', 'b']` although the caller passed no list. The reason is that a default value is evaluated once, when the `def` statement runs, and the same object is used by every call that does not pass the argument. The first call appends `'a'` to that single list and the second call appends `'b'` to the same list.

The standard fix uses `None` as the default and creates the list inside the function. The header becomes `def add_item(item, basket=None):`, and the body starts with `if basket is None:` followed by `basket = []` on the next, indented line. Now each call that omits the basket gets a fresh list, and the two calls print `['a']` and `['b']`. Immutable defaults such as numbers, strings and `None` are safe, since nothing can change them.

<Quiz id="q6" />

## Modules and imports {#modules}

A **module** is usually a Python file, and a **package** is a folder of modules. `import math` finds the module, runs its code the first time it is imported, keeps the resulting module object, and binds the name `math` to it, so you call `math.sqrt(2)`. Later imports of the same module reuse the stored object instead of running it again. Three forms are common:

- `import numpy as np` imports a module under a shorter name. The aliases `np`, `pd` and `plt` for NumPy, pandas and matplotlib's `pyplot` are conventions that nearly all code and documentation use.
- `from math import sqrt` imports one name from a module, so you can write `sqrt(2)` without a prefix. The first-model program below imports `LinearRegression` from scikit-learn this way.
- `from math import *` imports every public name. It makes it hard to see where a name came from and can silently replace one of yours, so avoid it outside quick experiments.

The standard library comes with Python and covers everyday tasks with modules such as `math`, `random`, `csv` and `json`. NumPy, pandas, scikit-learn and matplotlib are third-party packages that you install into an environment with `pip` or `conda`, as [the environment chapter](/getting-started-with-anaconda-and-jupyter-notebook-on-windows-for-python-programming) shows.

When a file is run as a program, Python sets its global `__name__` to `"__main__"`; when it is imported, `__name__` is the module's name. Code placed under `if __name__ == "__main__":` therefore runs when you execute the file but not when another file imports its functions.

One mistake costs beginners hours. If you name your own experiment file after a library, such as numpy or random, then `import numpy` in that folder imports your file instead of the library, and you get strange errors about missing attributes. Give your files names that no library uses.

## A first model {#first-model}

The data for a first model are five points $(x, y)$: (1, 3), (2, 5), (3, 6), (4, 9) and (5, 10). They lie close to a straight line but not exactly on one, which is what real measurements look like. The task is to find the line that fits them best and to use it to predict y for a new input, x = 6. Finding a function from examples and using it on new inputs is exactly the [supervised learning](/what-is-machine-learning#supervised) setting of this series.

The program below holds the data in a pandas DataFrame, turns it into NumPy arrays, fits scikit-learn's `LinearRegression` and predicts.

```python title="first_model.py"
import numpy as np
import pandas as pd
from sklearn.linear_model import LinearRegression

df = pd.DataFrame({"x": [1, 2, 3, 4, 5], "y": [3, 5, 6, 9, 10]})
print(df.head(2))
print(df.shape, df["y"].mean())

X = df[["x"]].to_numpy()          # 2-D: 5 rows, 1 feature
y = df["y"].to_numpy()            # 1-D: 5 targets
print(X.shape, y.shape, y - y.mean(), y.sum())

model = LinearRegression()
model.fit(X, y)                   # learns coef_ and intercept_
print(model.coef_, model.coef_[0], model.intercept_)

pred = model.predict(np.array([[6], [7]]))
print(pred)
print(f"slope {model.coef_[0]:.2f}, intercept {model.intercept_:.2f}")
print(f"Prediction for input 6: {pred[0]:.2f}")
```

```text output-of="first_model.py"
   x  y
0  1  3
1  2  5
(5, 2) 6.6
(5, 1) (5,) [-3.6 -1.6 -0.6  2.4  3.4] 33
[1.8] 1.7999999999999998 1.2000000000000002
[12.  13.8]
slope 1.80, intercept 1.20
Prediction for input 6: 12.00
```

### A pandas DataFrame {#pandas}

A **DataFrame** is a table with named columns, and each column is a **Series**, a one-dimensional array with labels. Building one from a dictionary of lists, as the program does, gives one column per key. `df.head(2)` shows the first two rows with their row labels 0 and 1, `df.shape` is the tuple (rows, columns), here (5, 2), and `df["y"].mean()` is the mean of the y column, 6.6.

Notice the brackets. `df["x"]` with one name gives a Series, which is one-dimensional. `df[["x"]]` with a list of names gives a DataFrame with one column, which is two-dimensional. The difference matters on the next line. Reading, cleaning, grouping and joining tables are the subject of the [NumPy and pandas chapter](/pandas-and-numpy-heroes-behind-the-scenes).

### NumPy arrays {#numpy}

`to_numpy()` turns the table into NumPy arrays, the format every scikit-learn model takes. A NumPy array, `ndarray`, holds numbers of one type in one block of memory, and its `shape` tuple gives its size along each axis. The series follows [one convention](/what-is-machine-learning#data) for its data: **X** is the matrix of inputs with one row per example and one column per feature, so its shape is $n \times d$, and **y** holds the $n$ targets. Here $n = 5$ examples and $d = 1$ feature, so X has shape (5, 1) and y has shape (5,).

Arithmetic on an array works element by element without a loop. `y - y.mean()` subtracts the mean 6.6 from all five targets at once, and `y.sum()` adds them up to 33. This style, called vectorisation, is shorter than a Python loop and [much faster](/pandas-and-numpy-heroes-behind-the-scenes#vectorisation), because the loop runs inside NumPy's compiled code. The same operator can mean different things on different types: `[1, 2, 3] * 2` repeats a list to six elements, while `np.array([1, 2, 3]) * 2` doubles each element.

### fit and predict {#fit-predict}

Every scikit-learn model, from linear regression to random forests, is used in the same three steps.

1. **Create** the model object, passing any settings as named arguments. `LinearRegression()` uses the defaults. Nothing is learned yet.
2. **Fit** it with `model.fit(X, y)`. The model learns its parameters from the training examples and stores them as attributes whose names end in an underscore, such as `coef_` and `intercept_`. `fit` returns the model itself, so `LinearRegression().fit(X, y)` on one line also works.
3. **Predict** with `model.predict(X_new)`, which applies the learned function to new rows. X_new must be two-dimensional, one row per example, even for a single example. That is why the program writes `[[6], [7]]`, two rows with one feature each. Passing a one-dimensional `[6]` raises a `ValueError` that begins "Expected 2D array, got 1D array instead".

![Top: the training data, a matrix X with five rows and one column next to the vector y of five targets. An arrow labelled fit leads to the fitted model, which stores coef_ and intercept_. Bottom: a new matrix with two rows goes into predict, which uses the stored parameters and returns one prediction per row.](figures/fit-predict.svg)

*Figure 4. `fit` turns the training data into stored parameters; `predict` applies them to new rows.*

For a linear regression with one feature, the learned function is a line, $\hat{y} = w x + b$, where $w$ is the slope `coef_[0]` and $b$ the intercept `intercept_`. The hat on $\hat y$ marks a prediction, as opposed to a true target. The fitted model gives $w = 1.8$ and $b = 1.2$, so its prediction for $x = 6$ is $1.2 + 1.8 \times 6 = 12$, and for $x = 7$ it is 13.8.

<Quiz id="q7" />

### The line by hand {#by-hand}

`LinearRegression` chooses the line that makes the sum of squared vertical distances between the points and the line as small as possible, which is called **least squares**. For one feature the best line has a closed form. With $\bar x$ and $\bar y$ the means of the inputs and targets,

$$
w = \frac{\sum_i (x_i - \bar x)(y_i - \bar y)}{\sum_i (x_i - \bar x)^2},
\qquad
b = \bar y - w \bar x .
$$

Where these formulas come from is the subject of [the linear regression chapter](/introduction-to-linear-and-logistic-regression-in-python#derivation). Here they serve to check the library's answer.

**Problem.** Compute the slope and the intercept of the least-squares line through (1, 3), (2, 5), (3, 6), (4, 9) and (5, 10), and the sum of the squared residuals.

> [!SOLUTION] Show solution
>
> 1. The means are $\bar x = 15/5 = 3$ and $\bar y = 33/5 = 6.6$.
>
> 2. The deviations of x from its mean are −2, −1, 0, 1, 2, and those of y are −3.6, −1.6, −0.6, 2.4, 3.4, the same numbers the program printed for `y - y.mean()`.
>
> 3. Multiply the deviations in pairs and add to get the numerator $S_{xy}$, then square the x deviations and add to get the denominator $S_{xx}$:
>
>    $$
>    \begin{aligned}
>    S_{xy} &= 7.2 + 1.6 + 0 + 2.4 + 6.8\\
>    &= 18,\\
>    S_{xx} &= 4 + 1 + 0 + 1 + 4 = 10.
>    \end{aligned}
>    $$
>
> 4. So $w = 18/10 = 1.8$ and $b = 6.6 - 1.8 \times 3 = 1.2$, the values scikit-learn found.
>
> 5. The line predicts 3, 4.8, 6.6, 8.4 and 10.2 at x = 1 to 5, so the residuals $y_i - \hat y_i$ are 0, 0.2, −0.6, 0.6 and −0.2. They add up to 0, as they always do for a least-squares line with an intercept, and their squares add up to
>
>    $$
>    \begin{aligned}
>    &0 + 0.04 + 0.36 + 0.36 + 0.04\\
>    &= 0.8.
>    \end{aligned}
>    $$
>
>    No other straight line has a smaller sum of squares on these five points.

![A scatter plot of the five data points with the fitted line rising through them from the left edge to the right edge. Short orange vertical segments join each point to the line; these are the residuals. A cross on the line marks the prediction at x = 6.](figures/fitted-line.svg)

*Figure 5. The least-squares line through the five points, its residuals, and the prediction at x = 6.*

<Quiz id="q8" />

### Why the slope prints as 1.7999999999999998 {#float-noise}

The sixth output line shows `[1.8]` for the coefficient array, then `1.7999999999999998` for the same number taken out of the array, and `1.2000000000000002` for the intercept. Neither 1.8 nor 1.2 has an exact binary representation, and the library reaches them through a chain of floating-point operations, each rounded to a double, so the results land one step away from the doubles nearest to 1.8 and 1.2. The difference is about $2 \times 10^{-16}$, far below anything that matters for a prediction.

The two printouts differ because NumPy prints the elements of an array with at most 8 digits after the decimal point by default, which hides the noise, while printing a single number shows the shortest decimal that identifies the double exactly. The prediction happens to come out as exactly 12.0 here, but with other data it could land one step away from a round number in the same way. None of this is an error in scikit-learn. It is why the last two lines of the program round with `:.2f`, and why a computed float is compared with a tolerance, as in `abs(w - 1.8) < 1e-9`, rather than with `==`.

> [!NOORAL] Practice in Nooral
> - [The least-squares line](nooral:topic/ls-line) fits a line to noisy points you generate; add an outlier and watch the line tilt toward it.
> - [The workflow canvas](nooral:page/canvas) holds the same create, fit and predict steps as blocks; open the sample ["A first pipeline"](/nooral-the-ml-workbench#first-pipeline) and compare its Train block with `model.fit`.
>
> Nooral runs entirely in the browser and sends nothing anywhere.

## Drawing the data and the line {#plotting}

A plot is the quickest check that a model does what you expect. matplotlib is the most widely used plotting library for Python, and its `pyplot` module, imported as `plt`, draws figures like Figure 5. The usual pattern has four steps:

1. `fig, ax = plt.subplots()` creates a figure with one set of axes.
2. `ax.scatter(xs, ys)` draws points and `ax.plot(xs, ys)` draws a line through points in order. A straight line needs only its two ends.
3. `ax.set_xlabel`, `ax.set_ylabel` and `ax.legend()` label the picture.
4. In a notebook the figure appears below the cell. In a script, `plt.show()` opens a window and `fig.savefig("line.png")` writes the figure to a file.

The program below draws the five points, the fitted line from x = 0 to x = 7, and the prediction at x = 6 as a cross, and saves the result to a file.

<details><summary>Full program</summary>

```python title="plot_line.py"
import matplotlib
matplotlib.use("Agg")                  # draw into a file, no window
import matplotlib.pyplot as plt
import numpy as np
from sklearn.linear_model import LinearRegression

X = np.array([[1], [2], [3], [4], [5]])
y = np.array([3, 5, 6, 9, 10])
model = LinearRegression().fit(X, y)

xs = np.array([[0], [7]])              # two ends of the drawn line
ys = model.predict(xs)
fig, ax = plt.subplots(figsize=(4, 3))
ax.scatter(X[:, 0], y, label="data")
ax.plot(xs[:, 0], ys, label="fitted line")
ax.scatter([6], model.predict([[6]]), marker="x", label="prediction")
ax.set_xlabel("x")
ax.set_ylabel("y")
ax.legend()
fig.savefig("line.png", dpi=100)
print(f"line from (0, {ys[0]:.2f}) to (7, {ys[1]:.2f}); saved line.png")
```

```text output-of="plot_line.py"
line from (0, 1.20) to (7, 13.80); saved line.png
```

</details>

`X[:, 0]` is NumPy's two-dimensional slice: all rows, column 0, which turns the (5, 1) matrix into the five x values that `scatter` expects. The ends of the line, (0, 1.2) and (7, 13.8), are the intercept and the prediction at 7 that you computed above.

## Where a straight line stops being useful {#limits}

The model answers any question, including ones it cannot answer well. At $x = 100$ it predicts $1.2 + 1.8 \times 100 = 181.2$, far outside the range 1 to 5 where it saw data. Whether the straight line still holds out there is something the five points cannot tell you. Predicting outside the range of the training inputs is called **extrapolation**, and it is where simple models fail most quietly.

The fit also says nothing yet about how well the model predicts new points. The residuals measure how well the line fits the five points it was fitted on, which is a weaker claim. Measuring performance properly needs [examples the model has never seen](/what-is-machine-learning#generalisation), which is the subject of [model evaluation](/model-evaluation-and-validation#holdout).

**Problem.** Change the targets in the first-model program to 1, 3, 4, 6 and 7, keeping x at 1 to 5. Before running it, compute by hand the slope, the intercept and the prediction for x = 6.

> [!SOLUTION] Show solution
>
> 1. $\bar x = 3$ and $\bar y = 21/5 = 4.2$, so the y deviations are −3.2, −1.2, −0.2, 1.8, 2.8.
>
> 2. The cross sum is
>
>    $$
>    6.4 + 1.2 + 0 + 1.8 + 5.6 = 15,
>    $$
>
>    and the x sum of squares is again 10, so $w = 15/10 = 1.5$.
>
> 3. $b = 4.2 - 1.5 \times 3 = -0.3$.
>
> 4. The prediction is $-0.3 + 1.5 \times 6 = 8.7$, which is what the program prints after rounding.

The next chapter, [NumPy and pandas for machine learning](/pandas-and-numpy-heroes-behind-the-scenes), turns the two short teasers of this one into working knowledge: array shapes and broadcasting, views and copies, and pandas tables that are read, cleaned and grouped.
