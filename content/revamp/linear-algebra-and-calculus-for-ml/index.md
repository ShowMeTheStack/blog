---
title: "The Linear Algebra and Calculus Machine Learning Uses"
slug: "linear-algebra-and-calculus-for-ml"
date: "2026-12-14"
updated: "2026-12-14"
description: "Vectors, norms, matrices, rank, projections, eigenvectors and the SVD, then derivatives, gradients, the chain rule, the Hessian and a numerical gradient check: the mathematics the rest of the series uses, each idea with a small worked example and a NumPy program."
tags: [machine-learning, linear-algebra, calculus, numpy, gradient, eigenvalues, svd, projection, chain-rule]
series: "Machine Learning with Python"
series_order: 6
teaches: [vectors-and-dot-product, norms-l1-l2, cosine-similarity, matrices-as-maps, matrix-multiplication-shapes, transpose-and-symmetric, linear-independence-rank, inverse-and-solving, orthogonal-projection, eigenvalues-eigenvectors, symmetric-eigendecomposition, svd-intuition, derivative-and-gradient, partial-derivatives, chain-rule-multivariate, jacobian-and-hessian, quadratic-forms-convexity, numerical-gradient-check]
mentions: [broadcasting, numpy-linalg, least-squares-as-projection, normal-equation, covariance-correlation, pca-covariance-eigendecomposition, pca-via-svd, gradient-descent-update, condition-number, convexity, local-minima-saddles-plateaus, computational-graph, backpropagation-chain-rule, forward-pass-matrix-form, ridge-closed-form, lasso-sparsity-geometry, one-hot-encoding]
prerequisites: [pandas-and-numpy-heroes-behind-the-scenes]
merged_from: []
---

A dataset in machine learning is a table of numbers, a model is a function with adjustable parameters, and training changes the parameters until [a loss](/what-is-machine-learning#models), a number that measures the model's mistakes, is as small as it can be made. Linear algebra is the language of the first two: a row of the table is a vector, a layer of a neural network is a matrix, and fitting a line turns out to be a projection. Calculus handles the third, because the gradient of the loss says which way to move the parameters.

This chapter collects the pieces the later chapters use and says, for each one, where it is used. Every example is small enough to do by hand, and the results are checked with short NumPy programs.

**Prerequisites:** NumPy arrays, the `@` operator and broadcasting from [NumPy and pandas for machine learning](/pandas-and-numpy-heroes-behind-the-scenes), and derivatives of simple functions from school.

## Vectors, dot products and norms {#vectors}

A vector is an ordered list of numbers. The most common vector in machine learning is one row of a data table: a flat described by its floor area in square metres, its number of rooms and its age in years is the vector (70, 3, 12), and a dataset with $d$ features has its rows in $\mathbb{R}^d$. A vector can be drawn as an arrow from the origin to the point with those coordinates, which is how the two-dimensional examples below are pictured.

The **dot product** of two vectors of the same length multiplies them entry by entry and adds:

$$
\mathbf{a}\cdot\mathbf{b} = a_1 b_1 + a_2 b_2 + \dots + a_d b_d .
$$

For $\mathbf{a} = (3, 4)$ and $\mathbf{b} = (4, 3)$ it is $3 \cdot 4 + 4 \cdot 3 = 24$. Dot products appear all over machine learning: a linear model scores an example as $\mathbf{w}\cdot\mathbf{x} + b$, one dot product plus a bias, and a neuron in a neural network computes the same thing before its activation.

The **L2 norm** or length of a vector is $\|\mathbf{a}\|_2 = \sqrt{\mathbf{a}\cdot\mathbf{a}}$, the straight-line length of the arrow; for $\mathbf{a}$ it is $\sqrt{9 + 16} = 5$. The **L1 norm** adds absolute values, $\|\mathbf{a}\|_1 = |3| + |4| = 7$, the distance a taxi drives on a grid of streets. The norm of a difference is a distance: $\mathbf{a} - \mathbf{b} = (-1, 1)$ has L2 length $\sqrt{2} \approx 1.414$ and L1 length 2. Both norms come back as penalties on a model's weights, the squared L2 norm in ridge regression and the L1 norm in the lasso. The set of vectors with L1 norm at most 1 is a diamond with corners on the axes (Figure 1, right), and those corners are why the lasso sets some weights exactly to zero, as the [regularisation chapter](/bias-variance-and-regularization#lasso) shows.

**The angle between two vectors.** The dot product also measures how closely two arrows point the same way:

$$
\mathbf{a}\cdot\mathbf{b} = \|\mathbf{a}\|\,\|\mathbf{b}\|\cos\theta ,
$$

where $\theta$ is the angle between them and $\|\cdot\|$ without a subscript means the L2 norm. For our pair, $\cos\theta = 24/(5 \cdot 5) = 0.96$, so $\theta \approx 16.3°$. Two vectors are **orthogonal**, at right angles, exactly when their dot product is 0. Since a cosine lies between −1 and 1, the formula contains the **Cauchy–Schwarz inequality**

$$
|\mathbf{a}\cdot\mathbf{b}| \le \|\mathbf{a}\|\,\|\mathbf{b}\| ,
$$

with equality only when one vector is a multiple of the other. The [gradient section](#gradient) uses it to show which way is downhill.

![Left: two arrows from the origin, a = (3, 4) and b = (4, 3), and the small angle θ ≈ 16.3° between them marked by an arc. Right: the unit circle, all vectors of L2 length 1, and inside it the diamond of all vectors of L1 length 1, whose corners sit on the axes at 1 and −1.](figures/vectors.svg)

*Figure 1. Left: the dot product of a and b is 24, and the angle between them follows from it. Right: the unit balls of the L2 and L1 norms.*

**Cosine similarity** is $\cos\theta$ used as a measure of how alike two vectors are, regardless of their lengths. Word counts show why that is useful. A short review that uses two words 3 and 4 times, and a review twice as long that uses them 6 and 8 times, say much the same thing; their cosine similarity is 1, while the Euclidean distance between (3, 4) and (6, 8) is 5. Search engines, recommenders and the word vectors of [language models](/language-models-and-tokenization#analogies) compare vectors by cosine for this reason. For vectors scaled to length 1, cosine and Euclidean distance put neighbours in the same order, because

$$
\begin{aligned}
\|\mathbf{a} - \mathbf{b}\|^2 &= \|\mathbf{a}\|^2 + \|\mathbf{b}\|^2 - 2\,\mathbf{a}\cdot\mathbf{b}\\
&= 2 - 2\cos\theta .
\end{aligned}
$$

> [!DEEPER] Going deeper
> **More norms.** The Lp norm is $\|\mathbf{a}\|_p = (|a_1|^p + \dots + |a_d|^p)^{1/p}$, with L1 and L2 as the cases $p = 1$ and $p = 2$, and the L∞ norm is the largest absolute entry (4 for $\mathbf{a}$). Its unit ball is a square. A norm must be 0 only for the zero vector, scale as $\|c\mathbf{a}\| = |c|\,\|\mathbf{a}\|$, and satisfy the triangle inequality $\|\mathbf{a} + \mathbf{b}\| \le \|\mathbf{a}\| + \|\mathbf{b}\|$. The "L0 norm", the number of nonzero entries, fails the scaling rule and is therefore not a norm, although sparse methods use the name.
>
> **Cosine and correlation.** If two vectors are centred first, by subtracting each vector's own mean from its entries, their cosine is exactly the Pearson correlation of the two lists of numbers. Correlation is defined in [the next chapter](/probability-and-statistics-for-ml#correlation); a classic interview question asks for this connection.

<Quiz id="q1" />

## Matrices as maps and the shapes of a product {#matrices}

A matrix is a rectangular table of numbers, and its shape $m \times n$ means $m$ rows and $n$ columns. Multiplying a vector with $n$ entries by an $m \times n$ matrix gives a vector with $m$ entries, so the matrix is a function from $\mathbb{R}^n$ to $\mathbb{R}^m$. There are two ways to read the product. Row by row, each entry of $A\mathbf{x}$ is the dot product of one row of $A$ with $\mathbf{x}$. Column by column, $A\mathbf{x}$ is a mix of the columns $\mathbf{a}_1, \dots, \mathbf{a}_n$ of $A$, with the entries of $\mathbf{x}$ as the amounts:

$$
A\mathbf{x} = x_1 \mathbf{a}_1 + \dots + x_n \mathbf{a}_n .
$$

The column view shows what the map does to the plane. Take

$$
A = \begin{pmatrix} 2 & 1\\ 1 & 2 \end{pmatrix}.
$$

It sends (1, 0) to its first column (2, 1) and (0, 1) to its second column (1, 2), so the unit square becomes the parallelogram spanned by the two columns (Figure 2). Every other point follows, because the map is **linear**: $A(\mathbf{x} + \mathbf{y}) = A\mathbf{x} + A\mathbf{y}$ and $A(c\mathbf{x}) = cA\mathbf{x}$. The area of the parallelogram is the **determinant**, $\det A = 2 \cdot 2 - 1 \cdot 1 = 3$, the factor by which the map scales every area. A determinant of 0 means the map squashes the plane onto a line or a point, and then no map can undo it.

![Left: the unit square with corners (0, 0), (1, 0), (1, 1) and (0, 1). An arrow labelled A leads to the right: the parallelogram with corners (0, 0), (2, 1), (3, 3) and (1, 2), its area 3. The image of (1, 0) is the first column (2, 1) and the image of (0, 1) is the second column (1, 2).](figures/map.svg)

*Figure 2. The matrix A maps the unit square to the parallelogram spanned by its columns; the area grows by det A = 3.*

**The product of two matrices** is the map "apply $B$, then $A$". Entry $(i, j)$ of $AB$ is the dot product of row $i$ of $A$ with column $j$ of $B$, so the rows of $A$ and the columns of $B$ must have the same length:

$$
\underbrace{A}_{m \times k}\;\underbrace{B}_{k \times n} = \underbrace{AB}_{m \times n}.
$$

The inner sizes must match and disappear, and the outer sizes give the shape of the result. Computing $AB$ takes $mkn$ multiplications and about as many additions.

**A dense layer.** In this series a batch of data is a matrix $X$ with one row per example, of shape $n \times d$. A layer with $m$ units has a weight matrix $W$ of shape $d \times m$ and a bias vector $\mathbf{b}$ with $m$ entries, and computes

$$
Z = XW + \mathbf{b},
$$

an $n \times m$ matrix with one row of $m$ outputs per example; NumPy's broadcasting adds $\mathbf{b}$ to every row. For a batch of 32 examples with 4 features and a layer of 3 units, the shapes are $(32 \times 4)(4 \times 3) = 32 \times 3$, the layer has $4 \cdot 3 + 3 = 15$ parameters, and the product costs $32 \cdot 4 \cdot 3 = 384$ multiply-adds. This is the [forward pass of a neural network](/neural-nets-the-talk-of-the-town#forward), and it is why graphics processors, built to do [many multiply-adds at once](/data-level-parallelism), became the hardware of deep learning.

Order matters: $AB$ and $BA$ are usually different matrices, and often only one of them has compatible shapes. In the example, $WX$ is not defined, since $W$ has 3 columns and $X$ has 32 rows. Grouping does not change the result, $(AB)C = A(BC)$, though it can change the cost a great deal (see the box below).

**Transpose and symmetric matrices.** The transpose $A^\top$ swaps rows and columns, so an $m \times n$ matrix becomes $n \times m$. Two rules are used constantly: the transpose of a product reverses the order, $(AB)^\top = B^\top A^\top$, and a dot product of column vectors is a matrix product, $\mathbf{a}\cdot\mathbf{b} = \mathbf{a}^\top\mathbf{b}$. A matrix with $A^\top = A$ is **symmetric**, like the $A$ above. The most important symmetric matrix in this series is $X^\top X$, a $d \times d$ matrix whose entry $(i, j)$ is the dot product of feature column $i$ with feature column $j$. It is symmetric because $(X^\top X)^\top = X^\top X$, and for every vector $\mathbf{v}$

$$
\mathbf{v}^\top X^\top X\,\mathbf{v} = \|X\mathbf{v}\|^2 \ge 0 ,
$$

a property called **positive semidefinite** that returns in the sections on eigenvalues and convexity. The program checks these facts in NumPy.

```python title="basics.py"
import numpy as np

a = np.array([3.0, 4.0])
b = np.array([4.0, 3.0])
print("a @ b =", a @ b)
l2, l1 = np.linalg.norm(a), np.linalg.norm(a, 1)
print("L2:", l2, " L1:", l1, " distance:", round(np.linalg.norm(a - b), 4))
cos = a @ b / (l2 * np.linalg.norm(b))
print(f"cosine = {cos:.2f}, angle = {np.degrees(np.arccos(cos)):.1f} degrees")

rng = np.random.default_rng(0)
X = rng.normal(size=(32, 4))           # a batch: 32 examples, 4 features
W = rng.normal(size=(4, 3))            # a dense layer with 3 units
bias = np.array([0.1, 0.2, 0.3])
Z = X @ W + bias                       # bias is added to every row
print("X", X.shape, "@ W", W.shape, "->", Z.shape)
G = X.T @ X
print("X.T @ X:", G.shape, " symmetric:", np.allclose(G, G.T))
try:
    W @ X
except ValueError:
    print("W @ X: shapes", W.shape, "and", X.shape, "do not fit")
```

```text output-of="basics.py"
a @ b = 24.0
L2: 5.0  L1: 7.0  distance: 1.4142
cosine = 0.96, angle = 16.3 degrees
X (32, 4) @ W (4, 3) -> (32, 3)
X.T @ X: (4, 4)  symmetric: True
W @ X: shapes (4, 3) and (32, 4) do not fit
```

> [!DEEPER] Going deeper
> **The cost of a chain of products.** Let $A$ and $B$ be $100 \times 100$ and $\mathbf{v}$ a vector with 100 entries. Computing $(AB)\mathbf{v}$ costs $100^3 + 100^2 = 1\,010\,000$ multiply-adds, while $A(B\mathbf{v})$ costs $2 \cdot 100^2 = 20\,000$, because it only ever multiplies a matrix by a vector. Backpropagation relies on exactly this ordering, as the [chain rule section](#chain-rule) explains.
>
> **Outer products.** The product $\mathbf{u}\mathbf{v}^\top$ of a column and a row is a matrix whose rows are all multiples of $\mathbf{v}^\top$, so it has rank 1 in the language of the next section. A matrix product $AB$ is the sum of the outer products of the columns of $A$ with the rows of $B$, which is how the gradient of a dense layer's weights over a batch is assembled.

<Quiz id="q2" />

## Rank, independence and solving linear systems {#rank}

Vectors are **linearly independent** if none of them is a mix of the others; equivalently, the only way to combine them into the zero vector is with every amount 0. The **rank** of a matrix is the largest number of independent columns it has. A theorem that is far from obvious says this always equals the largest number of independent rows, so an $n \times d$ matrix has rank at most the smaller of $n$ and $d$. The vectors $A\mathbf{x}$ form the **column space** of $A$, all the mixes of its columns, and its dimension is the rank.

Rank matters in machine learning because features are columns. A table that stores height in centimetres and again in inches has one column equal to the other divided by 2.54, so the matrix has one rank fewer than it has columns. Two weights then describe one effect: moving weight from the centimetre column to the inch column, scaled by 2.54, leaves every prediction unchanged, so no amount of data can decide the weights. The same thing happens when a [one-hot encoding](/what-is-machine-learning#feature-types) keeps a column for every category next to an intercept column (the category columns add up to the column of ones), and whenever there are more features than examples. Such a matrix is **rank-deficient**, and $X^\top X$ then has no inverse.

**Solving $A\mathbf{x} = \mathbf{b}$.** For a square $n \times n$ matrix, the system has exactly one solution for every right-hand side when $A$ has full rank $n$. Then $A$ is **invertible**, $\det A \ne 0$, and $\mathbf{x} = A^{-1}\mathbf{b}$. Take

$$
\begin{aligned}
2x_1 + x_2 &= 3,\\
x_1 + 3x_2 &= 5.
\end{aligned}
$$

Subtracting half of the first equation from the second leaves $2.5\,x_2 = 3.5$, so $x_2 = 1.4$, and then $x_1 = (3 - 1.4)/2 = 0.8$. This is **Gaussian elimination**; recorded as matrices, it is the LU factorisation that numerical libraries use.

In code, call `np.linalg.solve(A, b)` rather than `np.linalg.inv(A) @ b`. Solving factors $A$ once, in about $\tfrac{2}{3}n^3$ operations, and then substitutes. Forming the inverse costs about three times as much before the final product, and its rounding errors are larger when $A$ is nearly singular. The inverse belongs in formulas such as $(X^\top X)^{-1}X^\top\mathbf{y}$; code solves the system instead. The **condition number**, the ratio of a matrix's largest to its smallest stretch (defined with the [SVD](#svd) below), measures how nearly singular it is; the [gradient descent chapter](/gradient-descent-and-optimizers#stability) shows how the same number slows training.

A tall system, with more equations than unknowns, usually has no exact solution, and a rank-deficient one has either none or infinitely many. `np.linalg.lstsq` and the pseudo-inverse `np.linalg.pinv` handle every case: they return the least-squares solution, and when there are many, the one of smallest length, as the next two sections explain.

<Quiz id="q3" />

## Orthogonal projection {#projection}

Most linear systems in machine learning have no exact solution. Three data points rarely lie on one line, so the equations "prediction = target" outnumber the unknowns, and the target vector $\mathbf{y}$ is not in the column space of $X$. The useful question is which vector of the column space is closest to $\mathbf{y}$. The answer is the **orthogonal projection** of $\mathbf{y}$, the point where a line from $\mathbf{y}$ meets the column space at a right angle.

**Onto a line.** The projection of $\mathbf{y}$ onto the line through $\mathbf{a}$ is

$$
\hat{\mathbf{y}} = \frac{\mathbf{a}\cdot\mathbf{y}}{\mathbf{a}\cdot\mathbf{a}}\,\mathbf{a},
$$

and the residual $\mathbf{y} - \hat{\mathbf{y}}$ is orthogonal to $\mathbf{a}$. Project $\mathbf{y} = (1, 3, 2)$ onto the line through the column of ones, $\mathbf{1} = (1, 1, 1)$: since $\mathbf{1}\cdot\mathbf{y} = 6$ and $\mathbf{1}\cdot\mathbf{1} = 3$, the projection is (2, 2, 2). The best constant prediction is the mean of the targets, and its residual (−1, 1, 0) sums to zero, which is what orthogonality to $\mathbf{1}$ means.

**Onto a column space.** Now let $X$ have two columns, $\mathbf{1}$ and the inputs $\mathbf{x} = (0, 1, 2)$ of the three data points. For $\boldsymbol\beta = (b, w)$, the vector $X\boldsymbol\beta$ holds the predictions $b + w x_i$ of a straight line. The projection $\hat{\mathbf{y}} = X\boldsymbol\beta$ is the one whose residual $\mathbf{r} = \mathbf{y} - X\boldsymbol\beta$ is orthogonal to every column of $X$:

$$
\begin{aligned}
X^\top(\mathbf{y} - X\boldsymbol\beta) &= \mathbf{0},\\
X^\top X\,\boldsymbol\beta &= X^\top\mathbf{y}.
\end{aligned}
$$

These are the **normal equations**. When $X$ has full column rank, $X^\top X$ is invertible and $\boldsymbol\beta$ is unique. For the example,

$$
X^\top X = \begin{pmatrix} 3 & 3\\ 3 & 5 \end{pmatrix},\quad
X^\top\mathbf{y} = \begin{pmatrix} 6\\ 7 \end{pmatrix},
$$

and solving gives $b = 1.5$ and $w = 0.5$, the intercept and slope that `lstsq` returned for the same three points in [the NumPy chapter](/pandas-and-numpy-heroes-behind-the-scenes#linalg). The predictions are $\hat{\mathbf{y}} = (1.5, 2, 2.5)$, the residual is $\mathbf{r} = (-0.5, 1, -0.5)$, and both right angles check: $\mathbf{r}\cdot\mathbf{1} = -0.5 + 1 - 0.5 = 0$ and $\mathbf{r}\cdot\mathbf{x} = 0 + 1 - 1 = 0$.

![A shaded parallelogram represents the plane spanned by the columns 1 and x, drawn as two arrows in it from the origin. The target arrow y = (1, 3, 2) rises out of the plane. Directly below its tip lies the projection ŷ = (1.5, 2, 2.5) in the plane, and the dashed residual r = (−0.5, 1, −0.5) joins them, with a right-angle mark where it meets the plane.](figures/projection.svg)

*Figure 3. Least squares as a projection: the residual meets the plane of the columns at a right angle.*

**Why the foot of the perpendicular is the closest point.** Take any other point $X\boldsymbol\beta'$ of the column space. The difference $\hat{\mathbf{y}} - X\boldsymbol\beta'$ lies in the column space, so it is orthogonal to $\mathbf{r}$, and Pythagoras gives

$$
\begin{aligned}
\|\mathbf{y} - X\boldsymbol\beta'\|^2 &= \|\mathbf{r}\|^2 + \|\hat{\mathbf{y}} - X\boldsymbol\beta'\|^2\\
&\ge \|\mathbf{r}\|^2 .
\end{aligned}
$$

So $\hat{\mathbf{y}}$ makes the sum of squared residuals $\|\mathbf{y} - X\boldsymbol\beta\|^2$ as small as it can be: 1.5 here, against 2 for the flat guess (2, 2, 2). Fitting a line by least squares is projecting the targets onto the column space of the data. This is why least squares has a closed-form solution, a linear system to solve, where most models need an iterative search. The [linear regression chapter](/introduction-to-linear-and-logistic-regression-in-python#normal-equations) derives the same equations from the loss and puts them to work.

<NooralReplay input="verify/nooral/ls-projection.json" label="Replay this projection in Nooral" />

The program solves the small system of the previous section, measures the rank of the height table, and computes the projection.

```python title="project.py"
import numpy as np

A = np.array([[2.0, 1.0], [1.0, 3.0]])
print("solve:", np.linalg.solve(A, [3.0, 5.0]))

cm = np.array([150.0, 160.0, 170.0, 180.0])
H = np.column_stack([np.ones(4), cm, cm / 2.54])    # height in cm and in inches
print("rank of H:", np.linalg.matrix_rank(H), "with", H.shape[1], "columns")
print(f"condition number of H.T @ H: {np.linalg.cond(H.T @ H):.1e}")

X = np.column_stack([np.ones(3), [0.0, 1.0, 2.0]])  # columns 1 and x
y = np.array([1.0, 3.0, 2.0])
b, w = np.linalg.solve(X.T @ X, X.T @ y)            # the normal equations
r = y - X @ [b, w]
print(f"b = {b:.2f}, w = {w:.2f}, residual = {r}")
print("X.T @ r:", np.abs(X.T @ r).max() < 1e-12, " |r|^2 =", round(r @ r, 4))
print("lstsq agrees:", np.allclose(np.linalg.lstsq(X, y)[0], [b, w]))
```

```text output-of="project.py"
solve: [0.8 1.4]
rank of H: 2 with 3 columns
condition number of H.T @ H: 3.6e+16
b = 1.50, w = 0.50, residual = [-0.5  1.  -0.5]
X.T @ r: True  |r|^2 = 1.5
lstsq agrees: True
```

The height table has 3 columns but rank 2, and the condition number of about $4 \times 10^{16}$ (mathematically infinite; the digits are rounding noise) says that $H^\top H$ is singular up to rounding: solving the normal equations with it would return meaningless weights.

> [!DEEPER] Going deeper
> **The projection matrix.** With full column rank, $\hat{\mathbf{y}} = P\mathbf{y}$ for $P = X(X^\top X)^{-1}X^\top$. It is symmetric, and $P^2 = P$, because projecting a second time changes nothing; $I - P$ projects onto the directions orthogonal to the column space, where the residuals live.
>
> **Why libraries avoid $X^\top X$.** The condition number of $X^\top X$ is the square of that of $X$, so forming it doubles the number of digits lost to rounding. `np.linalg.lstsq` works on $X$ directly through the SVD, and statistics packages use the QR factorisation, which writes $X = QR$ with orthonormal columns in $Q$ and reduces the normal equations to $R\boldsymbol\beta = Q^\top\mathbf{y}$.

<Quiz id="q4" />

## Eigenvalues and eigenvectors {#eigen}

Most vectors change direction when a matrix acts on them. An **eigenvector** of a square matrix $A$ is a nonzero vector that keeps its direction and is only stretched,

$$
A\mathbf{v} = \lambda\mathbf{v},
$$

and the stretch factor $\lambda$ is its **eigenvalue**. For the matrix $A$ of Figure 2, $A(1, 1) = (3, 3) = 3\,(1, 1)$ and $A(1, -1) = (1, -1)$. So (1, 1) is an eigenvector with eigenvalue 3 and (1, −1) is one with eigenvalue 1: the map stretches one diagonal by 3 and leaves the other alone. Every nonzero multiple of an eigenvector is an eigenvector too, so software returns them scaled to length 1, with a sign that can come out either way.

To find the eigenvalues, note that $(A - \lambda I)\mathbf{v} = \mathbf{0}$ has a nonzero solution only when $A - \lambda I$ is singular, that is, when $\det(A - \lambda I) = 0$. For our $A$,

$$
(2 - \lambda)^2 - 1 = 0
\;\Rightarrow\; \lambda = 3 \text{ or } \lambda = 1 .
$$

Two checks are always available: the eigenvalues add up to the **trace**, the sum of the diagonal ($2 + 2 = 4 = 3 + 1$), and they multiply to the determinant ($3 = 3 \cdot 1$). A matrix that is not symmetric can have complex eigenvalues. A rotation by 90° turns every vector, so it has no real eigenvector at all.

**Symmetric matrices.** Every real symmetric matrix has real eigenvalues and a full set of eigenvectors at right angles to each other; this is the **spectral theorem**. Put unit eigenvectors as the columns of $Q$ and the eigenvalues on the diagonal of $\Lambda$; then

$$
A = Q\Lambda Q^\top, \qquad Q^\top Q = I .
$$

Read from right to left, the map turns the plane so that the eigenvectors lie along the axes ($Q^\top$), stretches each axis by its eigenvalue ($\Lambda$) and turns back ($Q$). Figure 4 draws this for our $A$: the unit circle becomes an ellipse whose axes point along (1, 1) and (1, −1), with half-lengths 3 and 1. Powers are easy in this form, $A^k = Q\Lambda^k Q^\top$, so applying a matrix many times is dominated by the eigenvalue of largest size.

![Left: the unit circle with two unit arrows along the diagonals (1, 1) and (1, −1). An arrow labelled A leads to the right: an ellipse tilted at 45 degrees, whose long half-axis along (1, 1) has length 3 and whose short half-axis along (1, −1) has length 1, labelled λ = 3 and λ = 1.](figures/ellipse.svg)

*Figure 4. A symmetric matrix stretches the plane along its eigenvectors: the circle becomes an ellipse with half-axes equal to the eigenvalues.*

Writing $\mathbf{c} = Q^\top\mathbf{v}$ gives $\mathbf{v}^\top A\mathbf{v} = \sum_i \lambda_i c_i^2$, so a symmetric matrix is positive semidefinite exactly when all its eigenvalues are at least 0, and **positive definite** ($\mathbf{v}^\top A\mathbf{v} > 0$ for every nonzero $\mathbf{v}$) when all are positive. $X^\top X$ therefore has no negative eigenvalues, and a zero eigenvalue is the sign of a rank-deficient $X$.

**The eigenvectors of a covariance matrix.** For data whose columns have been centred, the covariance matrix (defined in [the next chapter](/probability-and-statistics-for-ml#correlation)) is $\Sigma = X^\top X/(n - 1)$. The variance of the data along a unit direction $\mathbf{u}$, the spread of the points' shadows on a line in that direction, is $\mathbf{u}^\top\Sigma\mathbf{u}$. By the eigendecomposition it is largest along the top eigenvector, where it equals the top eigenvalue. A tilted cloud of 60 points in Nooral has

$$
\Sigma = \begin{pmatrix} 1.989 & 1.313\\ 1.313 & 1.330 \end{pmatrix},
$$

with eigenvalues 3.013 and 0.306. The top eigenvector, (0.788, 0.615), points along the length of the cloud and carries $3.013/3.319 = 90.8\%$ of the total variance, where 3.319 is the trace. That direction is the first principal component, the subject of the [PCA chapter](/pca-and-dimensionality-reduction#greatest-variance).

<NooralReplay input="verify/nooral/pca-project.json" label="Find this direction in Nooral" />

<Quiz id="q5" />

## The singular value decomposition {#svd}

Eigenvectors need a square matrix, and the clean picture of Figure 4 needs a symmetric one. The **singular value decomposition** (SVD) gives the same picture for every matrix, of any shape:

$$
A = U S V^\top ,
$$

where $U$ and $V$ have orthonormal columns and $S$ is diagonal with the **singular values** $\sigma_1 \ge \sigma_2 \ge \dots \ge 0$. Read from right to left again, the matrix turns ($V^\top$), stretches each axis by a singular value ($S$) and turns ($U$). So every matrix maps the unit circle to an ellipse, and the singular values are the ellipse's half-axes.

The singular values come from eigenvalues: $A^\top A = V S^2 V^\top$, so the squared singular values are the eigenvalues of $A^\top A$, and $V$ holds its eigenvectors. For

$$
B = \begin{pmatrix} 3 & 0\\ 4 & 5 \end{pmatrix},\quad
B^\top B = \begin{pmatrix} 25 & 20\\ 20 & 25 \end{pmatrix},
$$

the eigenvalues of $B^\top B$ are $25 + 20 = 45$ and $25 - 20 = 5$, so $\sigma_1 = \sqrt{45} \approx 6.708$ and $\sigma_2 = \sqrt{5} \approx 2.236$. Their product, 15, equals $|\det B| = 3 \cdot 5 - 0 \cdot 4 = 15$, the area scale again. For a symmetric positive semidefinite matrix the SVD and the eigendecomposition coincide, so the singular values of $A$ are its eigenvalues 3 and 1, and Figure 4 is also its SVD.

Four later uses rest on the SVD:

- **Rank** is the number of nonzero singular values. In floating point, `np.linalg.matrix_rank` counts those above a small tolerance, which is how it found rank 2 for the height table.
- **Condition number** is $\sigma_1/\sigma_n$ for an $n \times n$ matrix, the largest stretch over the smallest: $6.708/2.236 = 3$ for $B$. A singular matrix has $\sigma_n = 0$ and an infinite condition number. For $H^\top H$ the computed smallest singular value is rounding noise, so the printed value of about $4 \times 10^{16}$ only says 'singular', and its digits differ from machine to machine.
- **Low-rank approximation**: keeping the $k$ largest singular values and their vectors gives the closest matrix of rank $k$ in squared error (the Eckart–Young theorem), the basis of [PCA](/pca-and-dimensionality-reduction#svd), image compression and recommender systems.
- **Least squares for any $X$**: the pseudo-inverse $X^+ = V S^+ U^\top$ inverts the nonzero singular values and leaves the zeros alone. For a rank-deficient $X$, $X^+\mathbf{y}$ is the shortest of all the least-squares solutions, the answer `lstsq` returns.

```python title="eigen.py"
import numpy as np

A = np.array([[2.0, 1.0], [1.0, 2.0]])
lam, Q = np.linalg.eigh(A)              # for symmetric matrices, ascending
print("eigenvalues:", lam)
print("eigenvectors (columns):")
print(np.round(Q, 4))
print("Q diag(lam) Q.T == A:", np.allclose(Q @ np.diag(lam) @ Q.T, A))
det = round(np.linalg.det(A), 6)
print("trace", np.trace(A), "= sum", lam.sum(), "; det", det, "= product", lam.prod())

B = np.array([[3.0, 0.0], [4.0, 5.0]])
U, s, Vt = np.linalg.svd(B)
print("singular values of B:", np.round(s, 4))
ev = np.linalg.eigvalsh(B.T @ B)
print("their squares:", np.round(s**2, 4), " eigenvalues of B.T B:", ev.round(4))
print("U diag(s) Vt == B:", np.allclose(U @ np.diag(s) @ Vt, B))
```

```text output-of="eigen.py"
eigenvalues: [1. 3.]
eigenvectors (columns):
[[-0.7071  0.7071]
 [ 0.7071  0.7071]]
Q diag(lam) Q.T == A: True
trace 4.0 = sum 4.0 ; det 3.0 = product 3.0
singular values of B: [6.7082 2.2361]
their squares: [45.  5.]  eigenvalues of B.T B: [ 5. 45.]
U diag(s) Vt == B: True
```

The eigenvector columns are (1, −1) and (1, 1) scaled to length 1, the first with its sign flipped. Both signs are correct, which is why two libraries, or two versions of one library, can return principal components that point in opposite directions.

## Derivatives and gradients {#gradient}

Training changes parameters to make a loss smaller, and the derivative says what a small change does. For a function of one variable,

$$
f'(w) = \lim_{h \to 0} \frac{f(w + h) - f(w)}{h}
$$

is the slope of the graph at $w$, and near $w$ the function is close to its tangent line, $f(w + h) \approx f(w) + f'(w)\,h$. For $f(w) = w^2$ at $w = 3$ the slope is 6, so $f(3.1) \approx 9 + 6 \cdot 0.1 = 9.6$; the true value is 9.61.

A loss depends on many parameters. A **partial derivative** $\partial L/\partial w_i$ is the ordinary derivative with respect to $w_i$ while all the other parameters are held fixed, and the **gradient** collects the partial derivatives in a vector, $\nabla L = (\partial L/\partial w_1, \dots, \partial L/\partial w_d)$. The running example for the rest of the chapter is Nooral's tilted valley, a loss of two parameters $u$ and $v$:

$$
L(u, v) = \tfrac{1}{2}\,(1.2u^2 + 1.6uv + 1.2v^2).
$$

Its partial derivatives are $\partial L/\partial u = 1.2u + 0.8v$ and $\partial L/\partial v = 0.8u + 1.2v$. At the point $(-2.5, 0.6)$, where the loss is 2.766, the gradient is

$$
\begin{aligned}
\nabla L &= (-3 + 0.48,\; -2 + 0.72)\\
&= (-2.52,\; -1.28).
\end{aligned}
$$

**Why the gradient points uphill.** Move a small distance $h$ from $\mathbf{w}$ in the direction of a unit vector $\mathbf{u}$. The tangent-line approximation extends to several variables as

$$
L(\mathbf{w} + h\mathbf{u}) \approx L(\mathbf{w}) + h\,\nabla L(\mathbf{w})\cdot\mathbf{u},
$$

so the rate of change in direction $\mathbf{u}$, the **directional derivative**, is $\nabla L\cdot\mathbf{u}$. By Cauchy–Schwarz, $\nabla L\cdot\mathbf{u} \le \|\nabla L\|\,\|\mathbf{u}\| = \|\nabla L\|$, with equality only when $\mathbf{u}$ points along $\nabla L$. The gradient is therefore the direction of steepest increase, its length is the rate of increase in that direction (2.826 at our point), and $-\nabla L$ is the direction of steepest decrease. In directions perpendicular to the gradient the rate is zero, so the gradient is perpendicular to the contour line through the point (Figure 5).

**One step of gradient descent** moves against the gradient, scaled by a learning rate $\eta$:

$$
\mathbf{w} \leftarrow \mathbf{w} - \eta\,\nabla L(\mathbf{w}).
$$

With $\eta = 0.3$ the step from $(-2.5, 0.6)$ is $(0.756, 0.384)$, which lands at $(-1.744, 0.984)$, and the loss drops from 2.766 to 1.033. The [gradient descent chapter](/gradient-descent-and-optimizers#stability) studies how $\eta$ must be chosen and what goes wrong in long, narrow valleys.

![Contour lines of the tilted valley: three nested ellipses tilted at 45 degrees around the minimum at (0, 0), drawn at loss 0.25, 1.033 and 2.766. Dashed lines through the centre mark the eigenvector directions (1, 1), where the curvature is 2, and (1, −1), where it is 0.4. The start point (−2.5, 0.6) lies on the outer contour; an arrow for the step −η∇L leaves it at right angles to that contour and ends at (−1.744, 0.984) on the middle contour.](figures/bowl.svg)

*Figure 5. The tilted valley. The gradient step leaves P at a right angle to its contour; the valley is long along (1, −1), where its curvature is small.*

<NooralReplay input="verify/nooral/opt-gd.json" label="Walk down this valley in Nooral" />

**Two gradients to remember.** For a constant vector $\mathbf{a}$ and a symmetric matrix $A$,

$$
\nabla_{\mathbf{w}}(\mathbf{a}^\top\mathbf{w}) = \mathbf{a},\qquad
\nabla_{\mathbf{w}}(\mathbf{w}^\top A\mathbf{w}) = 2A\mathbf{w}.
$$

The second follows from $\mathbf{w}^\top A\mathbf{w} = \sum_{i,j} a_{ij}w_iw_j$: the derivative with respect to $w_k$ is $\sum_j a_{kj}w_j + \sum_i a_{ik}w_i$, which is $2(A\mathbf{w})_k$ when $A$ is symmetric. The tilted valley is $\tfrac{1}{2}\mathbf{w}^\top A\mathbf{w}$ with the symmetric matrix $A$ of entries 1.2 on the diagonal and 0.8 off it, so its gradient is $A\mathbf{w}$, the pair of partial derivatives found above.

## The chain rule {#chain-rule}

A model's loss is a composition: the parameters give a score, the score gives a prediction, and the prediction gives a loss. The **chain rule** differentiates a composition by multiplying the derivatives of its steps. For $L(u(w))$,

$$
\frac{dL}{dw} = \frac{dL}{du}\cdot\frac{du}{dw}.
$$

Take $u = 3w + 1$ and $L = u^2$. At $w = 1$, $u = 4$, the local derivatives are $dL/du = 2u = 8$ and $du/dw = 3$, and their product is $dL/dw = 24$. Expanding $L = (3w + 1)^2$ and differentiating directly gives $6(3w + 1) = 24$ as well.

When $w$ reaches $L$ along several paths, the contributions of the paths add:

$$
\frac{\partial L}{\partial w} = \sum_j \frac{\partial L}{\partial u_j}\,\frac{\partial u_j}{\partial w}.
$$

Take $u_1 = 2w$, $u_2 = w^2$ and $L = u_1u_2$ at $w = 3$, so $u_1 = 6$ and $u_2 = 9$. The path through $u_1$ contributes $\partial L/\partial u_1 \cdot \partial u_1/\partial w = u_2 \cdot 2 = 18$, the path through $u_2$ contributes $u_1 \cdot 2w = 36$, and the total is 54. Directly, $L = 2w^3$ and $L' = 6w^2 = 54$.

**In matrix form.** For a function $\mathbf{g}$ from $\mathbb{R}^n$ to $\mathbb{R}^m$, the **Jacobian** $J_{\mathbf{g}}$ is the $m \times n$ matrix of all first partial derivatives, with entry $(i, j)$ equal to $\partial g_i/\partial w_j$. For a linear map $\mathbf{g}(\mathbf{w}) = X\mathbf{w}$ the Jacobian is $X$ itself. The chain rule for vector functions multiplies Jacobians, $J_{\mathbf{f}\circ\mathbf{g}}(\mathbf{w}) = J_{\mathbf{f}}(\mathbf{g}(\mathbf{w}))\,J_{\mathbf{g}}(\mathbf{w})$, and for a scalar loss $L(\mathbf{u}(\mathbf{w}))$ it reads

$$
\nabla_{\mathbf{w}} L = J_{\mathbf{u}}^\top\,\nabla_{\mathbf{u}} L .
$$

Apply it to the squared error $L(\mathbf{w}) = \|X\mathbf{w} - \mathbf{y}\|^2$. With $\mathbf{u} = X\mathbf{w} - \mathbf{y}$, the inner Jacobian is $X$ and the gradient of $\mathbf{u}\cdot\mathbf{u}$ is $2\mathbf{u}$, so

$$
\nabla L(\mathbf{w}) = 2X^\top(X\mathbf{w} - \mathbf{y}).
$$

Setting this gradient to zero gives $X^\top X\mathbf{w} = X^\top\mathbf{y}$, the normal equations of the [projection section](#projection), reached this time by calculus.

A neural network is a long chain of such steps, and **backpropagation** is the chain rule applied from the loss backwards: each step receives the gradient with respect to its output and multiplies it by its own transposed Jacobian. Working backwards keeps every product a vector times a matrix, the cheap order from the box in the [matrices section](#matrices). The [neural networks chapter](/neural-nets-the-talk-of-the-town#graph) builds this on a computational graph.

<Quiz id="q6" />

## Hessians, quadratic forms and convexity {#hessian}

The gradient gives the slope; second derivatives describe the curvature. The **Hessian** of $L$ is the matrix of second partial derivatives, with entry $(i, j)$ equal to $\partial^2 L/\partial w_i\,\partial w_j$. It is the Jacobian of the gradient, and it is symmetric for every smooth function, since the order of differentiation does not matter. Adding the second-order term to the tangent-line approximation gives

$$
\begin{aligned}
L(\mathbf{w} + \mathbf{d}) \approx L(\mathbf{w}) &+ \nabla L^\top\mathbf{d}\\
&+ \tfrac{1}{2}\,\mathbf{d}^\top H\mathbf{d}.
\end{aligned}
$$

The last term is a **quadratic form**, $\mathbf{d}^\top H\mathbf{d}$, a single number computed from a vector and a symmetric matrix. Differentiating the tilted valley's gradient $(1.2u + 0.8v,\; 0.8u + 1.2v)$ once more gives the same Hessian at every point:

$$
H = \begin{pmatrix} 1.2 & 0.8\\ 0.8 & 1.2 \end{pmatrix}.
$$

Like the matrix of Figure 2, it has the eigenvectors (1, 1) and (1, −1), here with eigenvalues $1.2 + 0.8 = 2$ and $1.2 - 0.8 = 0.4$. These are the curvatures along the two directions: the valley rises steeply along (1, 1) and gently along (1, −1). Its contour lines are ellipses with axes along the eigenvectors, and since a contour $\tfrac{1}{2}\lambda t^2 = c$ crosses an axis at $t = \sqrt{2c/\lambda}$, the long axis is $\sqrt{2/0.4} = \sqrt{5} \approx 2.24$ times the short one (Figure 5). The ratio of the eigenvalues, $2/0.4 = 5$, is the condition number of the valley. The larger it is, the more gradient descent zigzags across the valley instead of running along it.

**Convexity.** A function is **convex** if the chord between any two points of its graph lies on or above the graph. A twice-differentiable function is convex exactly when its Hessian is positive semidefinite at every point, and it is strictly convex when the Hessian is positive definite everywhere. Convexity makes an optimisation problem easy: every local minimum of a convex function is a global minimum, so any point with zero gradient is a solution. The tilted valley is strictly convex, with its single minimum at (0, 0).

At a point where the gradient is zero, the Hessian's eigenvalues tell what kind of point it is: all positive, a minimum; all negative, a maximum; mixed signs, a **saddle point**, which curves up in some directions and down in others. The function $u^2 - v^2$ has a saddle at the origin, with Hessian eigenvalues 2 and −2. The loss surfaces of neural networks are far from convex and have many saddles, a theme of the [gradient descent chapter](/gradient-descent-and-optimizers#landscape).

**Least squares is convex.** Differentiating $\nabla L = 2X^\top(X\mathbf{w} - \mathbf{y})$ once more gives the Hessian $2X^\top X$, constant and positive semidefinite. The squared error is therefore convex, and any solution of the normal equations is a global minimum. If $X$ has full column rank, $2X^\top X$ is positive definite and the minimum is unique. If $X$ is rank-deficient, as with the centimetre and inch columns, some nonzero direction $\mathbf{v}$ has $X\mathbf{v} = \mathbf{0}$, the loss is flat along it, and a whole line of weight vectors fits equally well.

<Quiz id="q7" />

## Checking a gradient numerically {#gradient-check}

Gradients derived by hand, and gradients written into code by hand, can be wrong in ways that crash nothing: the model still trains, only worse. The standard test compares them with finite differences. The **forward difference** $(f(w + h) - f(w))/h$ has an error proportional to $h$, because the next term of the Taylor expansion, $\tfrac{1}{2}f''(w)h^2$, survives the division by $h$. The **central difference**

$$
f'(w) \approx \frac{f(w + h) - f(w - h)}{2h}
$$

cancels that term, which appears with the same sign in both values, and its error is about $f'''(w)\,h^2/6$. For $f(w) = w^3$ at $w = 2$, where $f'(2) = 12$, with $h = 0.1$:

$$
\begin{aligned}
\text{forward: } & (9.261 - 8)/0.1 = 12.61,\\
\text{central: } & (9.261 - 6.859)/0.2 = 12.01.
\end{aligned}
$$

The forward error is 0.61 and the central error is 0.01, which is exactly $h^2$ here because $f''' = 6$.

For a gradient, nudge one coordinate at a time: the $i$-th component is approximately $(L(\mathbf{w} + h\mathbf{e}_i) - L(\mathbf{w} - h\mathbf{e}_i))/(2h)$, where $\mathbf{e}_i$ is the $i$-th unit vector. The program checks the least-squares gradient $2X^\top(X\mathbf{w} - \mathbf{y})$ on random data, and then a version with a bug: it forgets the factor 2.

```python title="gradcheck.py"
import numpy as np

rng = np.random.default_rng(0)
X = rng.normal(size=(5, 3))
y = rng.normal(size=5)
w = rng.normal(size=3)

def loss(w):
    r = X @ w - y
    return r @ r                          # ||Xw - y||^2

def grad(w):
    return 2 * X.T @ (X @ w - y)          # from the chain rule

h = 1e-6
num = np.array([(loss(w + h * e) - loss(w - h * e)) / (2 * h) for e in np.eye(3)])
g = grad(w)
print("analytic:", np.round(g, 6))
print("central: ", np.round(num, 6))
rel = np.max(np.abs(g - num)) / np.max(np.abs(g) + np.abs(num))
print(f"relative error: {rel:.1e}")
bug = X.T @ (X @ w - y)                   # forgot the factor 2
rel_bug = np.max(np.abs(bug - num)) / np.max(np.abs(bug) + np.abs(num))
print(f"relative error of the buggy gradient: {rel_bug:.2f}")
```

```text output-of="gradcheck.py"
analytic: [ 8.768329  5.563841 -2.429051]
central:  [ 8.768329  5.563841 -2.429051]
relative error: 1.8e-11
relative error of the buggy gradient: 0.33
```

The two gradients agree in all six printed decimals, and the relative error of $1.8 \times 10^{-11}$ is rounding noise. The bug gives 0.33, a failure nobody can miss: the buggy gradient is half the true one, and $|g/2 - g|/(|g/2| + |g|) = 1/3$. Three habits make the check reliable. Compare relative errors, because gradients range over many orders of magnitude. Work in double precision with $h$ around $10^{-6}$ to $10^{-5}$. Check a few small examples, because the test costs two loss evaluations per parameter. The [neural networks chapter](/neural-nets-the-talk-of-the-town#gradient-check) uses this test on backpropagation.

> [!DEEPER] Going deeper
> **Why $h$ cannot be tiny.** The central difference has two errors. Truncation error, from the curvature the formula ignores, grows like $h^2$. Rounding error, from subtracting two nearly equal losses each stored with a relative error of about $10^{-16}$, grows like $10^{-16}/h$. When the function and its third derivative are of size about 1, the sum of the two is smallest near the cube root of three times the rounding unit, about $7 \times 10^{-6}$. Below that the rounding error takes over, and at $h = 10^{-12}$ the estimate keeps only a few correct digits.
>
> **Points where the function has a kink.** A ReLU or an absolute value has no derivative at its kink, and a central difference that straddles the kink averages the two slopes. Gradient checks avoid such points.

> [!NOORAL] Practice in Nooral
> - [Least squares as a projection](nooral:topic/ls-projection) turns the three-point picture around; try targets that already lie on a line and watch the residual vanish.
> - [The cosine of two rows](nooral:exercise/sq-x-cosine) asks for a cosine similarity and checks it.
> - [A gradient by hand](nooral:exercise/op-x-grad) asks for the tilted valley's gradient at another point.
> - [How badly conditioned?](nooral:exercise/op-x-hessian) asks for the ratio of the Hessian's eigenvalues.

Nooral runs entirely in the browser and sends nothing anywhere.

<Quiz id="q8" />

## A last exercise: ridge regression {#exercise}

**Problem.** Add a penalty $\lambda\|\mathbf{w}\|^2$, with $\lambda > 0$, to the squared error, so that $L(\mathbf{w}) = \|X\mathbf{w} - \mathbf{y}\|^2 + \lambda\|\mathbf{w}\|^2$. Find the gradient and the Hessian, and explain why the minimiser is unique for every $\lambda > 0$, even when $X$ is rank-deficient like the height table.

> [!SOLUTION] Show solution
>
> 1. The penalty is $\lambda\,\mathbf{w}^\top I\,\mathbf{w}$, a quadratic form with the symmetric matrix $\lambda I$, so its gradient is $2\lambda\mathbf{w}$. Adding the gradient of the squared error:
>
>    $$
>    \nabla L = 2X^\top(X\mathbf{w} - \mathbf{y}) + 2\lambda\mathbf{w}.
>    $$
>
> 2. Differentiating once more gives a constant Hessian:
>
>    $$
>    H = 2\,(X^\top X + \lambda I).
>    $$
>
> 3. For every nonzero $\mathbf{v}$,
>
>    $$
>    \begin{aligned}
>    &\mathbf{v}^\top(X^\top X + \lambda I)\mathbf{v}\\
>    &\quad= \|X\mathbf{v}\|^2 + \lambda\|\mathbf{v}\|^2 > 0,
>    \end{aligned}
>    $$
>
>    because the second term is positive. So $H$ is positive definite, $L$ is strictly convex and has exactly one minimiser. In eigenvalue terms, adding $\lambda I$ raises every eigenvalue of $X^\top X$ by $\lambda$, so the zero eigenvalue of a rank-deficient $X$ becomes $\lambda$.
>
> 4. Setting the gradient to zero gives the linear system
>
>    $$
>    (X^\top X + \lambda I)\,\mathbf{w} = X^\top\mathbf{y},
>    $$
>
>    which always has a unique solution, so `np.linalg.solve` can be used safely.

This penalised loss is ridge regression, which the [regularisation chapter](/bias-variance-and-regularization#ridge) studies as a way to trade a little bias for a large drop in variance. Its statistical side, why a penalty acts like prior knowledge about the weights, needs the probability of [the next chapter](/probability-and-statistics-for-ml#map).
