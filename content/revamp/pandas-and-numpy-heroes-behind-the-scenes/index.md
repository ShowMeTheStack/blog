---
title: "NumPy and pandas for Machine Learning"
slug: "pandas-and-numpy-heroes-behind-the-scenes"
date: "2025-01-16T07:04:22.571Z"
updated: "2026-12-14"
description: "How NumPy stores numbers in typed arrays and computes on whole arrays at once, and how pandas adds labels, grouping, joins, missing values and dates on top, with the Copy-on-Write rules of pandas 3."
tags: [numpy, pandas, python, machine-learning, arrays, broadcasting, dataframes, vectorization]
series: "Machine Learning with Python"
series_order: 5
teaches: [ndarray, dtype-shape-ndim, array-creation, indexing-slicing-fancy-boolean, views-vs-copies, reshape-ravel-transpose, stacking-splitting, ufuncs, broadcasting, vectorization-vs-loops, numpy-linalg, random-generator-api, pandas-series, pandas-dataframe, loc-vs-iloc, missing-data-handling, groupby-agg-pivot, merge-concat-melt, time-series-resample-rolling, memory-dtypes-downcasting, copy-on-write-chained-assignment, chunked-io-parquet, dask-intro]
mentions: [numpy-teaser, pandas-teaser, lists-slicing-comprehensions, row-major-order, multimedia-simd-mmx-sse-avx, spatial-locality, rounding-error, nan-infinity, inverse-and-solving, eigenvalues-eigenvectors, svd-intuition, descriptive-statistics-skew-quantiles, simple-imputation, standard-minmax-robust-scaling, data-leakage, time-series-leakage]
prerequisites: [getting-started-with-python-for-machine-learning-a-beginners-guide]
merged_from: [pandas-and-numpy-heroes-behind-the-scenes]
---

Every model in this series receives its data as a table of numbers: [one row per example and one column per feature](/what-is-machine-learning#data), written $X$ with shape $n \times d$. NumPy stores such a table as one block of typed numbers and computes on the whole block with a single call. pandas wraps the same kind of block with row and column labels and adds what real tables need: grouping, joining, filling gaps and handling dates. scikit-learn accepts both.

This chapter teaches the parts of the two libraries that the rest of the series uses, together with the rules interviewers like to probe: when a slice shares memory with its array, how broadcasting matches shapes, how `loc` differs from `iloc`, and what Copy-on-Write changed in pandas 3. Every program prints the same output on every run.

**Prerequisites:** [Python essentials](/getting-started-with-python-for-machine-learning-a-beginners-guide) for lists, slicing, dictionaries and functions.

## An array is one block of typed numbers {#arrays}

A Python list of a million floats holds a million references, each pointing to a separate float object somewhere in memory. A NumPy array, the `ndarray`, holds the raw values side by side in one buffer and keeps a small header that says how to read them:

- **dtype**, the type of every element: `int64`, `float64`, `float32`, `bool` and so on. All elements share it.
- **shape**, a tuple with the length of each axis. A table of 3 rows and 4 columns has shape `(3, 4)`.
- **ndim**, the number of axes, and **size**, the number of elements (the product of the shape).
- **itemsize**, the bytes per element, and **strides**, the bytes to skip to move one step along each axis.

The program below builds the numbers 0 to 11 as 3 rows of 4, prints the header, and then indexes the array in three different ways.

```python title="arrays.py"
import numpy as np

a = np.arange(12).reshape(3, 4)      # 0..11 laid out as 3 rows of 4
print(a)
print(a.shape, a.ndim, a.size, a.dtype, a.itemsize, a.strides)

row = a[1]                           # basic slice: a view
pick = a[[0, 2]]                     # fancy index: a copy
big = a[a > 8]                       # boolean mask: a copy
print(np.shares_memory(a, row), np.shares_memory(a, pick),
      np.shares_memory(a, big))

row[0] = 100                         # writes into a itself
print(a[1], big)
print(a[:, 1], a[0:2, 1:3].shape, a[2, -1])

print(np.linspace(0, 1, 5), np.zeros((2, 3)).dtype)
print(np.array([1, 2.5]).dtype, np.array([7, 8]) / 2, np.array([7, 8]) // 2)
```

```text output-of="arrays.py"
[[ 0  1  2  3]
 [ 4  5  6  7]
 [ 8  9 10 11]]
(3, 4) 2 12 int64 8 (32, 8)
True False False
[100   5   6   7] [ 9 10 11]
[1 5 9] (2, 2) 11
[0.   0.25 0.5  0.75 1.  ] float64
float64 [3.5 4. ] [3 4]
```

The strides `(32, 8)` describe the layout in Figure 1. The rows are stored one after another (row-major order, as for [C arrays](/introduction-to-arrays)), so stepping to the next column skips one 8-byte element and stepping to the next row skips a whole row of $4 \times 8 = 32$ bytes. If the buffer starts at address 1000, element `a[1, 2]` sits at $1000 + 1 \cdot 32 + 2 \cdot 8 = 1048$. Every indexing operation in NumPy is arithmetic of this kind on the header.

![Top: the array a drawn as 3 rows of 4 cells holding 0 to 11, with row 1 (4, 5, 6, 7) shaded. Bottom: the same 12 values in one strip of memory, 8 bytes each, with row 0 starting at address 1000, row 1 at 1032 and row 2 at 1064. Arrows mark a step of 8 bytes to the next column and 32 bytes to the next row, and a note gives a[1, 2] at 1000 + 32 + 16 = 1048. The shaded row is the view a[1]: a new header over the same 4 cells.](figures/strides.svg)

*Figure 1. The shape and strides of a 3 × 4 array of 8-byte integers, and the view `a[1]` over its second row.*

**Creating arrays.** `np.array` converts a list and picks the dtype that holds every element: whole numbers give `int64`, and one float makes the whole array `float64`. `np.zeros` and `np.ones` fill a given shape and default to `float64`, and `np.full(shape, value)` takes its dtype from the value (`np.full((2, 2), 7)` holds `int64`); `np.eye(k)` is the identity matrix. `np.arange(start, stop, step)` stops before `stop`, like `range`. `np.linspace(0, 1, 5)` gives 5 evenly spaced values with both ends included. Division with `/` always gives floats, while `//` floors and keeps integers.

> [!DEEPER] Going deeper
>
> Prefer `linspace` whenever the step is a float. `arange` computes its length as $\lceil (\text{stop} - \text{start}) / \text{step} \rceil$ in floating point, and for `np.arange(1, 1.3, 0.1)` that quotient is slightly above 3 because 0.1 has no exact binary form, so the result has 4 elements and ends at 1.3, the value that `stop` was supposed to exclude. [Floating-point rounding](/know-your-floats-better) explains why 0.1 cannot be stored exactly.

### Indexing: slices, fancy indexes and masks {#indexing}

A two-dimensional array takes one index per axis, separated by a comma. `a[2, -1]` is the last element of row 2, `a[:, 1]` is column 1, and `a[0:2, 1:3]` is the $2 \times 2$ block of rows 0 to 1 and columns 1 to 2. Slices follow the Python rules: the start is included and the end is excluded.

NumPy adds two more kinds of index. A **fancy index** is a list or array of integers: `a[[0, 2]]` takes rows 0 and 2 in that order, and `a[[0, 2], [1, 3]]` pairs the lists up and takes the two elements `a[0, 1]` and `a[2, 3]`. A **boolean mask** is an array of `True` and `False` with the shape of the data: `a[a > 8]` returns the elements where the mask is true as a one-dimensional array, whatever the shape of `a`. Conditions combine with `&`, `|` and `~` and need parentheses, as in `(a > 2) & (a < 6)`. Python's `and` raises a `ValueError` on arrays, because it needs a single truth value and an array holds many.

### Views and copies {#views}

The line `True False False` in the output shows the rule that matters most for correctness. It is the alias-or-copy question of [Python lists](/getting-started-with-python-for-machine-learning-a-beginners-guide#copies), asked again for arrays. A **basic index**, made only of integers and slices, returns a **view**: a new header over the same buffer, built by changing the start, the shape and the strides. A fancy index or a mask returns a **copy**, because the chosen elements cannot in general be described by one stride per axis. `np.shares_memory` confirms it: `row` shares memory with `a`, while `pick` and `big` do not.

Writing through a view changes the original. After `row[0] = 100`, row 1 of `a` reads `[100 5 6 7]`, while the earlier copy `big` still holds `[9 10 11]`. When independent data is needed, call `.copy()`.

> [!DEEPER] Going deeper
>
> A view keeps its whole base array alive. Keeping `small = huge[:10]` from an array of a billion elements keeps all of it in memory, because `small.base` is `huge`; `huge[:10].copy()` lets the large buffer be freed. A view with a step, such as `a[:, ::2]`, simply has larger strides, and `a[::-1]` has a negative stride, so reversing an array costs no copying either.

<Quiz id="q1" />

## Reshaping, stacking and splitting {#reshape}

`reshape` gives the same elements a new shape, read in row-major order. `np.arange(6).reshape(2, 3)` has rows `[0 1 2]` and `[3 4 5]`, and one length may be `-1`, which NumPy computes from the others: `reshape(3, -1)` gives shape `(3, 2)`. When the data is contiguous, reshape only writes a new header and returns a view.

The transpose `m.T` swaps the shape and also swaps the strides: for the $2 \times 3$ integer array the strides `(24, 8)` become `(8, 24)`. No element moves, so transposing is free. The price comes later: the transposed array is no longer contiguous in row-major order, so flattening it with `ravel` has to copy, and the result is `[0 3 1 4 2 5]`. `ravel` returns a view when it can, while `flatten` always copies.

Two shape changes appear in almost every scikit-learn program. A single feature stored as a one-dimensional array must become a column, `x.reshape(-1, 1)`, because scikit-learn expects a two-dimensional $X$. And `m[:, np.newaxis, :]` inserts an axis of length 1, which broadcasting uses below.

Arrays are joined with `np.concatenate` along an existing axis, or with its short forms: `np.vstack` puts arrays on top of each other, `np.hstack` joins them side by side, and `np.stack` creates a new axis. `np.split(arr, 3)` cuts an array into 3 equal parts and raises an error when the length does not divide evenly; `np.array_split` allows unequal parts.

<details><summary>Full program</summary>

```python title="shapes.py"
import numpy as np

a = np.arange(6)                     # [0 1 2 3 4 5]
m = a.reshape(2, 3)                  # a view with a new shape
print(m)
print(a.reshape(3, -1).shape, m.T.shape, m.T.strides, m.strides)
print(np.shares_memory(a, m), np.shares_memory(m, m.ravel()),
      np.shares_memory(m, m.flatten()))
print(m.T.ravel(), np.shares_memory(m, m.T.ravel()))
print(m.T.flags["C_CONTIGUOUS"], m[:, ::2].flags["C_CONTIGUOUS"])

x, y = np.array([1, 2]), np.array([3, 4])
print(np.vstack([x, y]))
print(np.hstack([x, y]), np.stack([x, y], axis=1).shape)
print(np.concatenate([m, m], axis=0).shape,
      np.concatenate([m, m], axis=1).shape)
print(np.split(np.arange(6), 3))
print(m[:, np.newaxis, :].shape, m.reshape(-1, 1).shape)
```

```text output-of="shapes.py"
[[0 1 2]
 [3 4 5]]
(3, 2) (3, 2) (8, 24) (24, 8)
True True False
[0 3 1 4 2 5] False
False False
[[1 2]
 [3 4]]
[1 2 3 4] (2, 2)
(4, 3) (2, 6)
[array([0, 1]), array([2, 3]), array([4, 5])]
(2, 1, 3) (6, 1)
```

</details>

## Universal functions and reductions {#ufuncs}

A **universal function**, or ufunc, applies one operation to every element in compiled code. The arithmetic operators are ufuncs (`+` is `np.add`), and so are `np.exp`, `np.log`, `np.sqrt`, `np.abs` and `np.maximum`. `np.where(cond, x, y)` picks from `x` where the condition holds and from `y` elsewhere, which replaces an if statement inside a loop.

A **reduction** such as `sum`, `mean`, `std`, `min`, `max` or `argmax` collapses an axis. The argument `axis` names the axis that disappears. For $X$ with 100 rows and 4 columns, `X.mean(axis=0)` averages down the rows and returns one mean per feature, shape `(4,)`; `X.mean(axis=1)` returns one value per example, shape `(100,)`. With `keepdims=True` the collapsed axis stays with length 1, so the result still lines up with $X$ for broadcasting.

Three details catch people out. Mixing types promotes the result, so an integer array plus a float gives floats. A single `NaN` makes the plain `np.mean` return `nan`, while `np.nanmean` skips missing values (masked arrays in `np.ma` generalise the idea to any set of entries to ignore). And `np.std` divides by $n$ unless told otherwise with `ddof=1`, which gives the sample standard deviation that pandas computes by default; the [section on describing data](#groupby) shows the difference on real numbers.

## Broadcasting {#broadcasting}

[Standardising](/what-is-machine-learning#preparing) a feature means subtracting its mean and dividing by its standard deviation, column by column. With broadcasting this is one expression, `(X - X.mean(axis=0)) / X.std(axis=0)`, although $X$ has shape $(n, d)$ and the means have shape $(d,)$.

> [!DEFINITION] Broadcasting rules
>
> To combine two arrays elementwise, NumPy compares their shapes from the right. Two lengths are compatible when they are equal or when one of them is 1. A shape with fewer axes is padded with 1s on the left. Each axis of the result takes the larger length, and an axis of length 1 is stretched by reading the same values again (a stride of 0), without copying. If any pair of lengths is incompatible, NumPy raises a `ValueError`.

For a column of shape `(3, 1)` and a row of shape `(4,)`, the row is first padded to `(1, 4)`. Axis 0 pairs 3 with 1 and axis 1 pairs 1 with 4, so the result has shape `(3, 4)`, as Figure 2 shows.

![Left: a column of 10, 20, 30 with shape (3, 1), stretched across 4 columns, the copies drawn dashed. Middle: a row of 1, 2, 3, 4 with shape (4,), padded to (1, 4) and stretched down 3 rows, the copies dashed. Right: their sum, a 3 by 4 grid from 11 to 34. Below, a table aligns the shapes on the right: (3, 1) and (1, 4) give (3, 4).](figures/broadcasting.svg)

*Figure 2. Broadcasting a `(3, 1)` column against a `(4,)` row.*

```python title="broadcast.py"
import numpy as np

X = np.array([[1.0, 200.0],
              [2.0, 300.0],
              [3.0, 400.0]])         # 3 examples, 2 features
mu = X.mean(axis=0)                  # shape (2,): one mean per column
sd = X.std(axis=0)
Z = (X - mu) / sd                    # (3, 2) with (2,) gives (3, 2)
print(mu, sd.round(4))
print(Z.round(4))

col = np.array([[10], [20], [30]])   # shape (3, 1)
row = np.array([1, 2, 3, 4])         # shape (4,)
print(col + row)

try:
    X - np.array([1.0, 2.0, 3.0])    # (3, 2) with (3,)
except ValueError as e:
    print("ValueError:", e)
print((X - X.mean(axis=1, keepdims=True)).shape)
```

```text output-of="broadcast.py"
[  2. 300.] [ 0.8165 81.6497]
[[-1.2247 -1.2247]
 [ 0.      0.    ]
 [ 1.2247  1.2247]]
[[11 12 13 14]
 [21 22 23 24]
 [31 32 33 34]]
ValueError: operands could not be broadcast together with shapes (3,2) (3,) 
(3, 2)
```

The two features have means 2 and 300 and standard deviations $\sqrt{2/3} \approx 0.8165$ and 81.6497, a scale ratio of 100. After standardising, both columns read $-1.2247$, 0 and 1.2247, so a distance-based model would now weigh them equally.

The failed line is the classic mistake. Subtracting one value per row from a `(3, 2)` array with a `(3,)` vector aligns the 3 with the column axis of length 2, and the shapes are incompatible. The fix is to make the vector a column, `v[:, None]` with shape `(3, 1)`, or to reduce with `keepdims=True` as the last line does. The opposite mistake is quieter: for a square $X$ a wrong alignment raises no error and silently subtracts the wrong values, so check shapes whenever $n = d$ is possible.

Broadcasting also builds whole grids at once. For $n$ points and $m$ centres, both with $d$ features, `P[:, None, :] - C[None, :, :]` has shape $(n, m, d)$ and holds every difference. The memory grows as $n \cdot m \cdot d$, which limits the trick to moderate sizes.

<Quiz id="q2" />

## Why vectorised code is fast {#vectorisation}

**Vectorised** code replaces a Python loop over elements with one call that runs the loop in compiled code. A Python loop that doubles a million integers fetches each object, checks its type, looks up the multiplication, creates a new integer object and stores a reference to it, a million times. `arr * 2` checks the dtype once and then runs a tight C loop over contiguous 8-byte values.

Two hardware effects add to the saving. Contiguous values stream through the caches one line at a time, so a 64-byte cache line delivers eight `float64` values per memory access ([caches and locality](/caching-and-performance-of-cpus)). And the compiled loops use SIMD instructions that add or multiply several numbers in one instruction ([data-level parallelism](/data-level-parallelism)). A list of references to scattered objects gets neither benefit.

Vectorising has costs too. An expression such as `a * b + c` creates a temporary array for `a * b`, so very long chains use extra memory. In pandas, `apply` with a Python function, `iterrows` and loops over `df.loc[i, ...]` bring the slow loop back. Measure before and after with the `timeit` module, or with `%timeit` in a notebook, and find the slow lines in the first place with the profiler `cProfile` from the standard library. A loop that cannot be written with array operations can still be compiled to machine code with Numba or Cython.

> [!REALRUN] On a real machine
>
> The program below times both versions with `timeit`, keeping the best of 5 repeats of 10 calls each.
>
> ```python title="speed.py"
> import timeit
> import numpy as np
>
> n = 1_000_000
> xs = list(range(n))
> arr = np.arange(n)
>
> def loop():
>     return [x * 2 for x in xs]
>
> def vectorised():
>     return arr * 2
>
> for name, f in [("list comprehension", loop), ("NumPy arr * 2", vectorised)]:
>     best = min(timeit.repeat(f, number=10, repeat=5)) / 10
>     print(f"{name}: {best * 1000:.2f} ms per call")
> ```
>
> ```text output-of="speed.py"
> list comprehension: 30.58 ms per call
> NumPy arr * 2: 0.46 ms per call
> ```
>
> On this machine the vectorised version is about 66 times faster. The exact ratio depends on the processor and the array size.

## Random numbers and linear algebra {#random-linalg}

### Random numbers with a Generator {#random}

Machine learning draws random numbers to split data, initialise weights and shuffle batches, and the results must be reproducible. Modern NumPy does this with a **Generator** object: `rng = np.random.default_rng(0)` creates one from the seed 0, and its methods draw from it: `rng.integers(1, 7, size=5)` gives five dice (the upper bound is excluded), `rng.normal(loc, scale, size)` draws Gaussian values, and `rng.permutation(6)` shuffles 0 to 5. Seeded with 0, the program at the end of this section prints the dice 6, 4, 4, 2 and 2 every time.

The older style, `np.random.seed(0)` followed by `np.random.rand()`, uses one hidden global state shared by every library in the process, so any other code that draws a number shifts your sequence. A Generator is an ordinary object that you pass to the code that needs it. For parallel workers, `rng.spawn(4)` returns 4 independent child generators. The legacy functions and a Generator with the same seed produce different numbers, because they use different algorithms.

### The linear algebra calls later chapters use {#linalg}

`A @ B` is the matrix product, and its shapes follow the rule $(n, d) \mathbin{@} (d, k) \to (n, k)$; for two one-dimensional arrays it is the dot product. `A * B` is the elementwise product, a frequent interview trap. For

$$
A = \begin{bmatrix} 1 & 2 \\ 3 & 4 \end{bmatrix},
$$

`A @ A` is `[[7, 10], [15, 22]]`, while `A * A` squares each entry.

- `np.linalg.solve(A, b)` solves $A x = b$. For $b = (5, 6)$ it returns $x = (-4, 4.5)$. Computing `np.linalg.inv(A) @ b` gives the same answer with more work and more rounding error, so use `solve`; [the linear algebra chapter](/linear-algebra-and-calculus-for-ml#rank) explains why.
- `np.linalg.det(A)` is $1 \cdot 4 - 2 \cdot 3 = -2$ in exact arithmetic, but NumPy prints `-2.0000000000000004`. It computes the determinant from an LU factorisation in floating point, and the last bit is lost on the way. Compare such results with `np.isclose` rather than `==`.
- `np.linalg.eigh` returns the eigenvalues of a symmetric matrix in ascending order: 1 and 3 for $\begin{bmatrix} 2 & 1 \\ 1 & 2 \end{bmatrix}$. `np.linalg.eig` handles general matrices, whose eigenvalues can be complex.
- `np.linalg.svd` gives the singular value decomposition; the singular values of $A$ are 5.465 and 0.366.
- `np.linalg.lstsq(X, y)` returns the least-squares solution. For the points $(0, 1)$, $(1, 3)$ and $(2, 2)$, with a column of ones in $X$ for the intercept, it returns intercept 1.5 and slope 0.5.

What these quantities mean is the subject of [the linear algebra chapter](/linear-algebra-and-calculus-for-ml): [solving systems](/linear-algebra-and-calculus-for-ml#rank), [least squares as a projection](/linear-algebra-and-calculus-for-ml#projection), [eigenvalues](/linear-algebra-and-calculus-for-ml#eigen) and [the SVD](/linear-algebra-and-calculus-for-ml#svd). Least squares is derived in [the linear regression chapter](/introduction-to-linear-and-logistic-regression-in-python#normal-equations).

<details><summary>Full program</summary>

```python title="rng_linalg.py"
import numpy as np

rng = np.random.default_rng(0)               # one seeded generator
print(rng.integers(1, 7, size=5))            # five dice
print(rng.normal(loc=0, scale=1, size=3).round(4))
print(rng.permutation(6))

A = np.array([[1.0, 2.0], [3.0, 4.0]])
b = np.array([5.0, 6.0])
print(A @ np.array([1.0, 1.0]), (A @ A).tolist())
print(np.linalg.solve(A, b))                 # x with A @ x = b
print(np.linalg.det(A))
print(np.linalg.eigh(np.array([[2.0, 1.0], [1.0, 2.0]])).eigenvalues)
print(np.linalg.svd(A, compute_uv=False).round(4))

X = np.array([[1.0, 0.0], [1.0, 1.0], [1.0, 2.0]])   # a ones column, then x
y = np.array([1.0, 3.0, 2.0])
w, *_ = np.linalg.lstsq(X, y)
print(w.round(4))
```

```text output-of="rng_linalg.py"
[6 4 4 2 2]
[ 0.1049 -0.5357  0.3616]
[0 2 3 4 5 1]
[3. 7.] [[7.0, 10.0], [15.0, 22.0]]
[-4.   4.5]
-2.0000000000000004
[1. 3.]
[5.465 0.366]
[1.5 0.5]
```

</details>

<Quiz id="q3" />

## pandas: Series and DataFrame {#pandas}

A **Series** is a one-dimensional array with an **index**, a label for every element. Arithmetic between two Series matches elements by label, takes the union of the labels, and puts `NaN` (not a number, pandas' usual mark for a missing value) where one side has no entry. In the program below, prices and quantities are listed in different orders. The product is 3 for apples ($3 \times 1$) and 4 for milk ($2 \times 2$), and bread and eggs get `NaN`. Multiplying the underlying arrays by position would have paired the apple price with the milk quantity.

A **DataFrame** is a table: a set of columns that share one row index, where each column is a Series with its own dtype. The frame below has text, integer and float columns. pandas 3 stores text in its own string dtype, printed `str`; older versions used the general `object` dtype. `df.to_numpy()` or `df["score"].to_numpy()` returns the NumPy array that scikit-learn works on.

**Looking at a table and transforming columns.** `df.head()` and `df.tail()` show the first and last rows, `df.info()` lists each column's dtype and count of non-missing values, and `value_counts()` counts the distinct values of a column. Most transformations are column expressions that return a new Series: arithmetic such as `df["a"] / df["b"]`, the string methods under `.str` (`str.upper()`, `str.contains("e")`) and the date parts under `.dt`. `Series.map` applies a dictionary or a function to each value, `DataFrame.map` does it for every cell (it replaced `applymap`), and `pd.cut` sorts numbers into labelled bins. A boolean result such as `str.contains(...)` belongs in a new column or serves directly as a row mask; assigning it back to the text column would replace the names with `True` and `False`. `df.query("age > 20")` filters rows with a string expression, `drop_duplicates()` removes repeated rows, and `rename(columns={...})` renames columns.

### Selecting rows with loc and iloc {#loc-iloc}

pandas has two selectors, and mixing them up is a common bug.

- `df.loc[rows, cols]` selects by **label**. A slice of labels includes both ends, so `df.loc[20:40]` returns the rows labelled 20, 30 and 40.
- `df.iloc[rows, cols]` selects by **position**, counted from 0. A slice excludes its end, as in Python, so `df.iloc[1:3]` returns the rows at positions 1 and 2.

The difference shows only when the labels are not 0, 1, 2 and so on, which is why the frame below uses the index 10 to 40. With it, `df.loc[10]` is the first row, while `df.iloc[10]` raises an `IndexError`. A boolean Series inside `loc` selects rows, as in `df.loc[df["age"] > 20, cols]`, and the same form on the left of `=` writes into the frame. Plain `df["col"]` selects a column.

```python title="frames.py"
import pandas as pd

price = pd.Series([3.0, 5.0, 2.0], index=["apple", "bread", "milk"])
qty = pd.Series([2, 1, 4], index=["milk", "apple", "eggs"])
print(price * qty)                     # matched by label, not position

df = pd.DataFrame({"name": ["Asha", "Ben", "Chen", "Dev"],
                   "age": [21, 25, 19, 30],
                   "score": [88.0, 92.5, 79.0, 85.0]},
                  index=[10, 20, 30, 40])
print(df.dtypes)
print(df.loc[20:40, "age"].tolist())   # labels 20 to 40, both ends
print(df.iloc[1:3, 1].tolist())        # positions 1 and 2
print(df.loc[df["age"] > 20, ["name", "score"]])
print(df.loc[10, "name"], df.iloc[0, 0], df["score"].to_numpy())
print(df["name"].str.upper().tolist(), df["name"].str.contains("e").tolist())
print(pd.cut(df["age"], bins=[0, 20, 25, 100], labels=["teen", "young", "adult"]).tolist())
```

```text output-of="frames.py"
apple    3.0
bread    NaN
eggs     NaN
milk     4.0
dtype: float64
name         str
age        int64
score    float64
dtype: object
[25, 19, 30]
[25, 19]
    name  score
10  Asha   88.0
20   Ben   92.5
40   Dev   85.0
Asha Asha [88.  92.5 79.  85. ]
['ASHA', 'BEN', 'CHEN', 'DEV'] [False, True, True, True]
['young', 'young', 'teen', 'adult']
```

<Quiz id="q4" />

## Describing and grouping data {#groupby}

The Iris data from scikit-learn has 150 flowers, four measurements in centimetres and a species. `df["petal_len"].describe()` summarises one column: the count, the mean 3.758, the standard deviation 1.7653, the minimum 1, the quartiles 1.6, 4.35 and 5.1, and the maximum 6.9. The quartiles are interpolated linearly between sorted values. The mean lies well below the median of 4.35 because the 50 short setosa petals form a separate cluster, a first sign that the column mixes groups.

pandas' `std` divides by $n - 1$ (the sample standard deviation, `ddof=1`), while NumPy's `std` divides by $n$ and gives 1.7594 for the same 150 values. Neither is wrong: the sample version estimates the spread of the population the rows were drawn from ([the probability chapter](/probability-and-statistics-for-ml#describe) defines both), and the gap between the two shrinks as $n$ grows.

[Nooral](/nooral-the-ml-workbench#what-nooral-is), the browser workbench of this series, draws the same summary for the same column as a box plot with its whiskers, step by step. Nooral runs in your browser and sends nothing anywhere. Its spread is the population value 1.76, NumPy's convention.

<NooralReplay input="verify/nooral/describe-petal.json" label="Replay this column in Nooral" />

**groupby** follows the pattern split, apply, combine: split the rows by a key, apply a function to each group, and combine the results. Figure 3 shows the two shapes the result can take. `agg` reduces each group to one row, so the mean petal length per species is a table of 3 rows: 1.462 for setosa, 4.26 for versicolor and 5.552 for virginica. `agg` also takes a list, `["mean", "min", "max", "count"]`, and gives one column per statistic. `transform` returns one value per original row, the statistic of that row's group, so `df["petal_len"] - g.transform("mean")` centres every flower on its species mean. The first setosa flower has petal length 1.4 and gets $1.4 - 1.462 = -0.062$.

![Left: a table of five rows with keys x, y, x, y, y and values 1, 4, 3, 6, 8. Middle: the rows split into group x with 1 and 3, mean 2, and group y with 4, 6 and 8, mean 6. Right, top: agg gives one row per group, x 2 and y 6. Right, bottom: transform gives one value per original row, 2, 6, 2, 6, 6, in the original order.](figures/groupby.svg)

*Figure 3. Split, apply, combine: `agg` returns one row per group, `transform` one value per original row.*

`apply` runs any Python function on each group and is the slowest choice; use built-in names such as `"mean"` with `agg` or `transform` where they suffice. `pivot_table`, with the arguments `index`, `columns`, `values` and `aggfunc`, groups by two keys and lays the result out as a table, and `pd.crosstab` counts rows per pair of keys. Counting flowers with sepals longer than 5.8 cm gives 0 of 50 setosa, 26 versicolor and 44 virginica. For a categorical key, pandas 3 forms groups only for the categories present in the data (`observed=True` is the default); older versions defaulted to `observed=False` and added empty groups for unused categories, so passing `observed=True` explicitly keeps code portable. Grouping by two keys, for example the species and a boolean column `df["long"] = df["sepal_len"] > 5.8`, as in `g2 = df.groupby(["species", "long"])` followed by `result = g2["petal_len"].mean()`, gives a result whose rows carry a two-level index, a **MultiIndex**: `result.loc["setosa"]` selects by the outer level, level 0, and `result.unstack()` turns the inner level into columns.

<details><summary>Full program</summary>

```python title="iris.py"
import pandas as pd
from sklearn.datasets import load_iris

iris = load_iris(as_frame=True)
df = iris.data.set_axis(["sepal_len", "sepal_wid", "petal_len", "petal_wid"], axis=1)
df["species"] = pd.Categorical.from_codes(iris.target, iris.target_names)
print(df.shape)
print(df["petal_len"].describe().round(4))
print(round(df["petal_len"].std(), 4), round(df["petal_len"].to_numpy().std(), 4))

g = df.groupby("species", observed=True)["petal_len"]
print(g.agg(["mean", "min", "max", "count"]))
df["centred"] = df["petal_len"] - g.transform("mean")
print(df.loc[[0, 50, 100], ["species", "petal_len", "centred"]].round(3))
print(pd.crosstab(df["species"], df["sepal_len"] > 5.8))
```

```text output-of="iris.py"
(150, 5)
count    150.0000
mean       3.7580
std        1.7653
min        1.0000
25%        1.6000
50%        4.3500
75%        5.1000
max        6.9000
Name: petal_len, dtype: float64
1.7653 1.7594
             mean  min  max  count
species                           
setosa      1.462  1.0  1.9     50
versicolor  4.260  3.0  5.1     50
virginica   5.552  4.5  6.9     50
        species  petal_len  centred
0        setosa        1.4   -0.062
50   versicolor        4.7    0.440
100   virginica        6.0    0.448
sepal_len   False  True 
species                 
setosa         50      0
versicolor     24     26
virginica       6     44
```

</details>

<Quiz id="q5" />

<Quiz id="q6" />

> [!NOORAL] Practice in Nooral
> - [Describing one column](nooral:topic/data-describe) draws the quartiles, mean and histogram of any column of eight data sets; try the skewed ones.
> - [One column at a glance](nooral:lesson/da-describe) is the short lesson behind the same picture.
> - [Quartiles by hand](nooral:exercise/da-x-five) asks for the five-number summary of a small column and checks it.

## Missing values, joins and reshaping {#tables}

**Missing values.** pandas marks a missing float as `NaN`, and `isna()` finds them. Its reductions skip missing values by default, unlike NumPy's: for the temperatures 31, missing, 25 and 27, the mean is $(31 + 25 + 27)/3 \approx 27.67$. `dropna()` removes every row with a gap, `fillna(0)` puts a constant in, and `ffill()` carries the last known value forward, which suits readings over time. A common fill is the group mean, made with `transform("mean")` on the rows grouped by city. An integer column that gains a missing value becomes `float64`, unless it uses the nullable dtype `"Int64"`, which stores the gap as `<NA>`. Choosing among these strategies is part of [data preprocessing](/data-preprocessing-in-machine-learning#imputation).

**Joins.** `merge` combines two tables on key columns, like a SQL join. `how="inner"` (the default) keeps keys present in both tables, `how="left"` keeps every row of the left table and fills the missing right-hand columns with `NaN`, and `"right"` and `"outer"` work likewise. Joining four temperature rows to a table of three cities on `city` gives 4 rows with the inner join; starting from the city table with a left join gives 5, because Agra has no temperatures and stays with a `NaN`. When a key repeats on both sides, every left match pairs with every right match: a key twice on the left and three times on the right yields 6 rows. Pass `validate="one_to_many"` (or `"many_to_one"`) to make pandas raise an error when a side you expected to be unique is not.

**Stacking and reshaping.** `pd.concat([df1, df2], ignore_index=True)` stacks tables row-wise and is how rows are added; `DataFrame.append` was removed in pandas 2.0. `pivot` with `index="city"`, `columns="day"` and `values="temp"` turns a long table with one row per reading into a wide table with one row per city, and `melt` turns it back. `pivot` raises an error on repeated index and column pairs, while `pivot_table` aggregates them.

<details><summary>Full program</summary>

```python title="tables.py"
import numpy as np
import pandas as pd

temps = pd.DataFrame({"city": ["Pune", "Pune", "Delhi", "Delhi"],
                      "day": [1, 2, 1, 2],
                      "temp": [31.0, np.nan, 25.0, 27.0]})
print(temps["temp"].isna().sum(), temps["temp"].mean(), temps.dropna().shape)
print(temps["temp"].fillna(0).tolist(), temps["temp"].ffill().tolist())
print(temps.groupby("city")["temp"].transform("mean").tolist())

info = pd.DataFrame({"city": ["Pune", "Delhi", "Agra"],
                     "state": ["MH", "DL", "UP"]})
print(temps.merge(info, on="city").shape,
      info.merge(temps, on="city", how="left").shape)
more = pd.DataFrame({"city": ["Agra"], "day": [1], "temp": [29.0]})
print(pd.concat([temps, more], ignore_index=True).shape)

wide = temps.pivot(index="city", columns="day", values="temp")
print(wide)
print(wide.reset_index().melt(id_vars="city", value_name="temp").shape)
```

```text output-of="tables.py"
1 27.666666666666668 (3, 3)
[31.0, 0.0, 25.0, 27.0] [31.0, 31.0, 25.0, 27.0]
[31.0, 31.0, 26.0, 26.0]
(4, 4) (5, 4)
(5, 3)
day       1     2
city             
Delhi  25.0  27.0
Pune   31.0   NaN
(4, 3)
```

</details>

<Quiz id="q7" />

## Time series: resample, rolling and shift {#time-series}

With a `DatetimeIndex`, made by `pd.date_range` or by `pd.to_datetime` on a column of dates, pandas groups and slides over time. The example has 60 days of sales from 1 January 2024, repeating a weekly cycle from 10 to 16.

- `resample("ME").sum()` groups by calendar month and labels each group with the month's last day: 397 for January (31 days) and 377 for February (29 days in 2024). The alias for month end is `"ME"`; the older `"M"` is no longer accepted.
- `rolling(window=7).mean()` averages each day with the six before it. The first six values are `NaN` because the window is not yet full, and every later value is 13, since each window covers one whole cycle.
- `shift(1)` moves the values one step later, so each day sees yesterday's sales, a **lag feature**.

These tools are also how future information slips into features. `shift(-1)`, a centred window, or a statistic computed over the whole series gives each row knowledge of later rows, which the model will not have when it predicts. [Pipelines and leakage](/ml-pipelines-leakage-and-imbalance#time-series) returns to this.

<details><summary>Full program</summary>

```python title="timeseries.py"
import numpy as np
import pandas as pd

days = pd.date_range("2024-01-01", periods=60, freq="D")
sales = pd.Series(np.arange(60) % 7 + 10.0, index=days)   # a weekly cycle
print(sales.iloc[:8].tolist())
print(sales.resample("ME").sum())
print(sales.rolling(window=7).mean().iloc[4:8].tolist())
print(sales.shift(1).iloc[:3].tolist())
print(sales.index[0].day_name(), sales.index[59].date())
```

```text output-of="timeseries.py"
[10.0, 11.0, 12.0, 13.0, 14.0, 15.0, 16.0, 10.0]
2024-01-31    397.0
2024-02-29    377.0
Freq: ME, dtype: float64
[nan, nan, 13.0, 13.0]
[nan, 10.0, 11.0]
Monday 2024-02-29
```

</details>

## Memory and dtypes {#memory}

pandas and NumPy default to 8-byte numbers, which is more than most columns need. `df.memory_usage(deep=True)` reports the bytes per column, with `deep=True` counting the text itself. For a frame of 1000 rows with an age, a city name and a score:

- The ages 0 to 89 fit in `int8`, whose range is $-128$ to 127. `pd.to_numeric(col, downcast="integer")` picks the smallest integer type that fits, and the column shrinks from 8000 to 1000 bytes.
- The score as `float32` takes 4000 bytes instead of 8000. A `float32` keeps about 7 significant decimal digits, which is enough for most features and is the usual type in deep learning.
- The city column repeats four names. As strings it takes 53000 bytes; as a `category` it stores one small integer code per row plus the four names once, and takes 1212 bytes. (This is the size when pandas keeps the strings as Python objects, which it does when the pyarrow library is not installed; with pyarrow, pandas 3 packs the text into one Arrow buffer and the column is several times smaller, though `category` is still the smallest.)

The danger of small integer types is overflow, which NumPy does not report for arrays. In `int8`, $100 + 100$ wraps around to $200 - 256 = -56$. Downcast only when the range of the data is known, and set types when loading with `pd.read_csv(..., dtype={...})` so the large version never exists. A matrix that is mostly zeros, such as word counts over a large vocabulary, belongs in a sparse format (`scipy.sparse` or pandas' `SparseDtype`), which stores only the nonzero entries; [the naive Bayes chapter](/naive-bayes-have-you-been-spammed#preprocessing) uses one.

<details><summary>Full program</summary>

```python title="memory.py"
import numpy as np
import pandas as pd

n = 1000
i = np.arange(n)
df = pd.DataFrame({"age": i % 90,
                   "city": np.array(["Pune", "Delhi", "Agra", "Goa"])[i % 4],
                   "score": i / 10})
print(df.memory_usage(deep=True, index=False).to_dict())
df["age"] = pd.to_numeric(df["age"], downcast="integer")
df["city"] = df["city"].astype("category")
df["score"] = df["score"].astype("float32")
print(df.dtypes.astype(str).to_dict())
print(df.memory_usage(deep=True, index=False).to_dict())
print(np.array([100, 27], dtype=np.int8) + np.int8(100))
```

```text output-of="memory.py"
{'age': 8000, 'city': 53000, 'score': 8000}
{'age': 'int8', 'city': 'category', 'score': 'float32'}
{'age': 1000, 'city': 1212, 'score': 4000}
[-56 127]
```

</details>

## Copy-on-Write in pandas 3 {#copy-on-write}

In older pandas, some selections were views and others copies, depending on internal details: a single column `df["A"]` or a row slice such as `df[1:3]` of a frame with one dtype was usually a view, so writing into it changed `df`, while a list of columns or a boolean mask always gave a copy. A `SettingWithCopyWarning` was the only hint. pandas 3 makes **Copy-on-Write** the default and only mode, and replaces that uncertainty with one rule: every object derived from a DataFrame behaves as a copy. pandas still avoids copying data until one of the two objects is modified, so selections stay cheap.

The program shows the consequences.

```python title="cow.py"
import warnings
import numpy as np
import pandas as pd

df = pd.DataFrame({"A": [1, 5, 12, 20], "B": [0, 0, 0, 0]})
col = df["A"]
col.iloc[0] = 99                       # wrote into df before pandas 3
print(df["A"].tolist(), col.tolist())

with warnings.catch_warnings(record=True) as caught:
    warnings.simplefilter("always")
    df["B"][df["A"] > 10] = 5          # chained: wrote through before pandas 3
print(df["B"].tolist(), [w.category.__name__ for w in caught])
df.loc[df["A"] > 10, "B"] = 5          # one .loc call: writes into df
print(df["B"].tolist())
print(df["A"].to_numpy().flags.writeable)

v = np.arange(4)
w = v[1:3]                             # a NumPy slice is still a view
w[0] = 50
print(v)
```

```text output-of="cow.py"
[1, 5, 12, 20] [99, 5, 12, 20]
[0, 0, 0, 0] ['ChainedAssignmentError']
[0, 0, 5, 5]
False
[ 0 50  2  3]
```

- Changing `col` leaves `df` alone, so `.copy()` after a selection is no longer needed for safety.
- **Chained assignment**, `df["B"][mask] = 5`, is two operations: the first builds a new object and the second writes into it. Under Copy-on-Write that object is never the original, so the line has no effect on `df`, and pandas warns with a `ChainedAssignmentError`. The fix is one `loc` call with the row mask and the column together.
- `to_numpy()` on a column returns a read-only view of the frame's data. Call `.copy()` on it before writing into the array.
- NumPy has not changed: a slice is still a view, and writing into `w` changed `v`.

A line such as `df["C"] = df["A"] * 2` computes a new array from column `A`, which stays unchanged, and adds that array to `df` as a new column.

<Quiz id="q8" />

## Data larger than memory {#large-data}

A file too large to load at once can be read in pieces. `pd.read_csv(path, chunksize=2500)` returns an iterator of DataFrames of 2500 rows each, and a running total over the pieces gives the same answer as one pass over the whole file. The program writes 10000 sales rows whose amounts cycle from 1 to 100 and reads them back in 4 chunks; the total is $100 \times 5050 = 505000$. Two more arguments keep each piece small: `usecols` reads only the named columns, and `dtype` sets compact types while parsing.

For data that is read repeatedly, a columnar format such as **Parquet** is better than CSV: it stores each column's type, compresses each column separately and lets a reader load only the columns it needs. `df.to_parquet(path)` and `pd.read_parquet(path, columns=[...])` read and write it, with the pyarrow library installed. When even one column does not fit, **Dask** splits a DataFrame or array into many pandas or NumPy pieces and runs the familiar operations on them in parallel, lazily, until `.compute()` is called.

<details><summary>Full program</summary>

```python title="chunks.py"
import numpy as np
import pandas as pd

i = np.arange(10_000)
pd.DataFrame({"user": i % 5, "amount": i % 100 + 1}).to_csv("sales.csv", index=False)

total, rows, chunks = 0, 0, 0
for chunk in pd.read_csv("sales.csv", chunksize=2_500, usecols=["amount"],
                         dtype={"amount": "int32"}):
    total += int(chunk["amount"].sum())
    rows += len(chunk)
    chunks += 1
print(chunks, rows, total)
```

```text output-of="chunks.py"
4 10000 505000
```

</details>

## A nearest-centroid classifier in one broadcast {#exercise}

The tools of this chapter already make a small classifier. Assign each Iris flower to the species whose mean measurements are closest.

**Problem.** `X` holds the 150 flowers with shape `(150, 4)`, and `M` holds the 3 species means with shape `(3, 4)`, both as NumPy arrays over the four measurement columns `features`: `X = df[features].to_numpy()`, and `M` is `df.groupby("species")[features].mean()` converted with `.to_numpy()`. Which expression gives the squared distance from every flower to every mean, and what shapes appear on the way to the predicted class of each flower?

> [!SOLUTION] Show solution
>
> 1. Give the flowers and the means different axes so that broadcasting pairs every flower with every mean: `X[:, None, :]` has shape `(150, 1, 4)` and `M[None, :, :]` has shape `(1, 3, 4)`.
> 2. Their difference broadcasts to shape `(150, 3, 4)`: for each flower, each species and each feature, one difference.
> 3. Square the differences and sum over the feature axis with `.sum(axis=2)`, which leaves shape `(150, 3)`, one squared distance per flower and species.
> 4. `.argmin(axis=1)` picks the closest mean in each row and returns shape `(150,)`, the predicted class of every flower.
> 5. Together: `diff = X[:, None, :] - M[None, :, :]`, then `d2 = (diff ** 2).sum(axis=2)` and `pred = d2.argmin(axis=1)`.

The next chapters put these tools to work. [Data preprocessing](/data-preprocessing-in-machine-learning) uses `describe`, `isna` and `groupby` to assess and clean a data set, [feature engineering](/ml-feature-engineering-and-encoding) builds scaled and encoded features with broadcasting and `category` columns, and [pipelines](/ml-pipelines-leakage-and-imbalance) make sure every statistic is computed on the training rows only. First, [the linear algebra chapter](/linear-algebra-and-calculus-for-ml) explains what `@`, `solve` and `svd` compute.
