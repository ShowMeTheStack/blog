---
title: "Matrices as Transformations"
slug: "matrices-as-transformations"
date: "2026-12-24"
updated: "2026-12-24"
description: "Matrices read as transformations of vectors: the row rule, products and their order, rotations and reflections, inverses, determinants and adjoints, the Hermitian and unitary matrices of quantum mechanics, eigenvalues, spectral decomposition, functions of matrices and the Pauli matrices."
tags: [quantum-computing, linear-algebra, matrices, unitary, hermitian, eigenvalues, spectral-decomposition, pauli-matrices]
series: "quantum-computing"
series_order: 7
teaches: [qc-matrix-as-linear-map, qc-matrix-multiplication, qc-plane-transformations, qc-inverse-and-determinant, qc-transpose-and-adjoint, qc-hermitian-matrix, qc-unitary-matrix, qc-eigenvalues-and-eigenvectors, qc-hermitian-spectral-theorem, qc-spectral-decomposition, qc-functions-of-matrices, qc-pauli-matrices, qc-commutator]
mentions: [qc-superposition, qc-no-cloning, qc-born-rule, qc-observable, qc-measurement, qc-schrodinger-equation, qc-phase-estimation, qc-bloch-sphere, qc-rotation-gates, qc-uncertainty-principle, qc-tensor-product, ml-kem]
prerequisites: [vectors-and-dirac-notation]
merged_from: []
---

In [the chapter on randomness and reversibility](/randomness-and-reversible-computing#gates-as-matrices), a noisy wire became a small table of probabilities that acted on a vector of probabilities. A quantum gate has the same shape: a table of complex numbers that acts on a vector of amplitudes. What changes is the rule for which tables are allowed. This chapter reads a matrix as a transformation, something that moves vectors, and asks which transformations quantum mechanics permits. They turn out to be the ones that preserve length, the unitary matrices. Along the way we meet the second family that runs through the whole series, the Hermitian matrices, whose eigenvectors will become the possible outcomes of a measurement and whose eigenvalues (defined in [the eigenvalue section](#eigen)) the numbers the measurement reports.

The chapter uses the kets, bras, inner products and completeness relation of [the previous chapter](/vectors-and-dirac-notation). The programs are small learning models written with NumPy; real quantum software is built on the same kind of tested numerical library.

## Matrices as linear maps {#linear-maps}

Think of a matrix as a grid of numbers. An $m\times n$ matrix has $m$ horizontal rows and $n$ vertical columns, and the number sitting in row $j$, column $k$ is called $A_{jk}$. Its job is to act on a column vector with $n$ entries and return a column vector with $m$ entries:

$$
(A\mathbf v)_j = \sum_{k=1}^{n} A_{jk}\,v_k .
$$

So $A$ is a map from $\mathbb C^n$ to $\mathbb C^m$. In words, entry $j$ of the result is row $j$ of the matrix multiplied entry by entry with the vector and added up, the row rule of the reversibility chapter. For a square matrix of size two the rule reads

$$
\begin{pmatrix} a & b \\ c & d \end{pmatrix}\begin{pmatrix} v_1 \\ v_2 \end{pmatrix} = \begin{pmatrix} a v_1 + b v_2 \\ c v_1 + d v_2 \end{pmatrix}.
$$

No complex conjugate appears in this rule, even when the entries are complex. Conjugation belongs to turning a ket into a bra, and it returns later in this chapter as the adjoint.

With friendly numbers, take $A = \begin{pmatrix} 1 & 2 \\ 3 & 4 \end{pmatrix}$ and $\mathbf v = (2, 1)^T$. The top row gives $1\cdot 2 + 2\cdot 1 = 4$ and the bottom row gives $3\cdot 2 + 4\cdot 1 = 10$, so $A\mathbf v = (4, 10)^T$.

Two consequences of the row rule carry the rest of the chapter. First, the map is **linear**:

$$
A(\mathbf u + \mathbf v) = A\mathbf u + A\mathbf v, \qquad A(c\,\mathbf v) = c\,A\mathbf v .
$$

Every output entry is a sum of terms, and each term scales a single input entry, so sums and multiples pass straight through. Second, **each column of $A$ is where a basis vector lands**. Feed in $|0\rangle = (1, 0)^T$ and the row rule picks the first entry of every row, which is the first column. The ket $|1\rangle$ picks out the second column:

$$
A|0\rangle = \begin{pmatrix} a \\ c \end{pmatrix}, \qquad A|1\rangle = \begin{pmatrix} b \\ d \end{pmatrix}.
$$

Together the two facts say that a matrix is fixed completely by what it does to a basis. Every vector is a combination of basis vectors, and linearity sends the combination to the same combination of their images. Writing those images next to each other as columns gives the matrix. In the example, $\mathbf v = 2|0\rangle + |1\rangle$, so $A\mathbf v = 2\,(1, 3)^T + (2, 4)^T = (4, 10)^T$, the same answer read off the columns.

For a qubit, linearity is the superposition principle written as mathematics. A quantum gate acting on $\alpha|0\rangle + \beta|1\rangle$ produces $\alpha A|0\rangle + \beta A|1\rangle$: it acts on each part separately and keeps the amplitudes. A linear map has no way to treat a superposition as a new kind of object with a rule of its own; it can only treat it as the sum of its parts. The restriction has strong consequences: the chapter on the postulates of quantum mechanics turns it into the no-cloning theorem, which says that no physical process can copy an arbitrary unknown state.

```python title="matvec.py"
# A matrix acts on a column by the row rule; its columns are A|0> and A|1>.
import numpy as np

def apply(A, v):                        # (Av)_j = sum over k of A_jk v_k
    m, n = A.shape
    return np.array([sum(A[j, k] * v[k] for k in range(n)) for j in range(m)])

A = np.array([[1, 2], [3, 4]])
ket0, ket1, v = np.array([1, 0]), np.array([0, 1]), np.array([2, 1])
print("A|0> =", apply(A, ket0), "  A|1> =", apply(A, ket1))
print("A v =", apply(A, v), "  2 A|0> + A|1> =", 2 * apply(A, ket0) + apply(A, ket1))
print("row rule agrees with A @ v:", np.array_equal(apply(A, v), A @ v))

T = np.array([[1, 0], [0, 1], [1, 1]])  # 3 rows, 2 columns: two entries in, three out
print("T has shape", T.shape, "and T v =", apply(T, v))

u, w, c = np.array([1j, 2]), np.array([3, -1j]), 2 - 1j
print("A(cu + w) equals cAu + Aw:", np.allclose(apply(A, c * u + w), c * apply(A, u) + apply(A, w)))
```

```text id="matvec-out"
A|0> = [1 3]   A|1> = [2 4]
A v = [ 4 10]   2 A|0> + A|1> = [ 4 10]
row rule agrees with A @ v: True
T has shape (3, 2) and T v = [2 1 3]
A(cu + w) equals cAu + Aw: True
```

The matrix `T` is not square. It has three rows and two columns, so it takes vectors with two entries to vectors with three, which is the $m\times n$ rule at work.

<Quiz id="q1" />

## Composition and the product rule {#composition}

Apply a matrix $B$ to a vector and then a matrix $A$ to the result. The combined map $\mathbf v \mapsto A(B\mathbf v)$ is linear, because each step is, so it has a matrix of its own. To find it, expand entry $j$ with the row rule twice and swap the order of the two sums:

$$
\begin{aligned}
\big(A(B\mathbf v)\big)_j &= \sum_k A_{jk}\,(B\mathbf v)_k\\
&= \sum_l \Big(\sum_k A_{jk}B_{kl}\Big)\,v_l .
\end{aligned}
$$

The bracket depends only on $j$ and $l$. It is therefore the entry in row $j$ and column $l$ of the combined matrix, and that is the definition of the product.

> [!DEFINITION] Matrix product
> If $A$ is $m\times n$ and $B$ is $n\times p$, their product $AB$ is the $m\times p$ matrix with
> $$
> (AB)_{jl} = \sum_{k=1}^{n} A_{jk}B_{kl} ,
> $$
> row $j$ of $A$ times column $l$ of $B$.

This is the only definition for which $(AB)\mathbf v = A(B\mathbf v)$ holds for every vector, and that equation is the reason to multiply matrices at all. The inner sizes must agree, because each row of $A$ has to meet a column of $B$ of the same length.

Reading a product as one map after another explains its two main properties. Products are **associative**, $(AB)C = A(BC)$, because doing $C$, then $B$, then $A$ is the same sequence of moves however you group it. Products are usually **not commutative**, $AB \ne BA$. Rotate $|0\rangle$ a quarter turn anticlockwise and you get $|1\rangle$; reflect that in the horizontal axis and you get $-|1\rangle$. Reflect first instead, and $|0\rangle$ stays where it is, so the rotation then gives $|1\rangle$. The two orders give different transformations.

In $AB\mathbf v$ the matrix nearest the vector acts first, so a product is read from right to left. Circuit diagrams are drawn from left to right. A circuit that applies $B$ and then $A$ therefore has the matrix $AB$, written in the opposite order to the drawing, as Figure 1 shows. The reversibility chapter met this mismatch already, and it remains a common source of mistakes.

![Top: a horizontal wire starts at the label ket psi on the left, passes through a box B and then a box A, and ends at the label A B ket psi on the right. An arrow under the wire says time runs left to right. Bottom: the same circuit written as the product A B ket psi, with a curved arrow from right to left showing that B, next to the ket, acts first.](figures/compose-order.svg)

*Figure 1. The circuit applies B first, so the matrix of the circuit is AB: product order is the reverse of drawing order.*

Here is a first example with two genuine quantum gates. The matrix $X$ swaps the two entries of a vector, and $Z$ flips the sign of the second:

$$
X = \begin{pmatrix} 0 & 1 \\ 1 & 0 \end{pmatrix}, \qquad Z = \begin{pmatrix} 1 & 0 \\ 0 & -1 \end{pmatrix}.
$$

The top-right entry of $XZ$ is the top row of $X$ times the right column of $Z$, which is $0\cdot 0 + 1\cdot(-1) = -1$. The top-left entry is $0\cdot 1 + 1\cdot 0 = 0$. Working out all four entries of both products gives

$$
XZ = \begin{pmatrix} 0 & -1 \\ 1 & 0 \end{pmatrix}, \qquad ZX = \begin{pmatrix} 0 & 1 \\ -1 & 0 \end{pmatrix}.
$$

So $XZ = -ZX$. The two quantum gates do not commute, and exchanging them flips the sign of the result. Non-commuting matrices like these are the reason a qubit cannot have a definite value along two different axes at once, a point the section on [the Pauli matrices](#pauli) returns to.

```python title="product.py"
# The product rule (AB)_jl = sum over k of A_jk B_kl, so that (AB)v = A(Bv).
import numpy as np

def product(A, B):
    (m, n), (n2, p) = A.shape, B.shape
    assert n == n2, "inner sizes must agree"
    return np.array([[sum(A[j, k] * B[k, l] for k in range(n)) for l in range(p)]
                     for j in range(m)])

X = np.array([[0, 1], [1, 0]])
Z = np.array([[1, 0], [0, -1]])
K = np.array([[1, 1], [0, 1]])
v = np.array([3, 5])
print("XZ =", product(X, Z).tolist(), "  ZX =", product(Z, X).tolist())
print("XZ = -ZX:", np.array_equal(product(X, Z), -product(Z, X)))
print("(XZ)v =", product(X, Z) @ v, "  X(Zv) =", X @ (Z @ v))
print("(XZ)K = X(ZK):", np.array_equal(product(product(X, Z), K), product(X, product(Z, K))))
print("agrees with NumPy's @:", np.array_equal(product(X, Z), X @ Z))
try:
    product(np.ones((2, 3)), np.ones((2, 2)))
except AssertionError as err:
    print("a 2x3 matrix times a 2x2 matrix:", err)
```

```text id="product-out"
XZ = [[0, -1], [1, 0]]   ZX = [[0, 1], [-1, 0]]
XZ = -ZX: True
(XZ)v = [-5  3]   X(Zv) = [-5  3]
(XZ)K = X(ZK): True
agrees with NumPy's @: True
a 2x3 matrix times a 2x2 matrix: inner sizes must agree
```

<Quiz id="q2" />

## A gallery of two-by-two matrices {#gallery}

The column rule turns geometry into matrices. To find the matrix of a transformation of the plane, ask where it sends $|0\rangle = (1, 0)^T$ and $|1\rangle = (0, 1)^T$, and write the two answers down as the columns. Four examples are worth knowing by heart, and Figure 2 draws each one acting on the unit square.

- **Rotation** anticlockwise by an angle $\theta$ sends $|0\rangle$ to $(\cos\theta, \sin\theta)^T$ and $|1\rangle$ to $(-\sin\theta, \cos\theta)^T$, so
  $$
  R(\theta) = \begin{pmatrix} \cos\theta & -\sin\theta \\ \sin\theta & \cos\theta \end{pmatrix}.
  $$
  For a turn of $45^\circ$ every entry has size $1/\sqrt2 \approx 0.7071$.
- **Reflection** in the horizontal axis keeps $|0\rangle$ and reverses $|1\rangle$, so $F = \mathrm{diag}(1, -1)$. Here $\mathrm{diag}$ lists the entries of a diagonal matrix, one whose off-diagonal entries are all zero. The matrix $F$ is the $Z$ of the previous section.
- **Scaling** by $s_1$ horizontally and $s_2$ vertically is the diagonal matrix $S = \mathrm{diag}(s_1, s_2)$. The figure uses $s_1 = 1.5$ and $s_2 = 0.5$.
- **Shear** keeps $|0\rangle$ fixed and pushes $|1\rangle$ sideways to $(1, 1)^T$, so $K = \begin{pmatrix} 1 & 1 \\ 0 & 1 \end{pmatrix}$.

![Four panels, each with a grey unit square and its image drawn in blue. In every panel a blue arrow is the image of ket 0 and an amber arrow the image of ket 1; these two arrows are the columns of the matrix. Rotation by 45 degrees turns the square into a square standing on a corner. Reflection in the horizontal axis flips the square below the axis. Scaling by 1.5 horizontally and 0.5 vertically gives a wide flat rectangle. The shear pushes the top edge of the square one unit to the right, giving a slanted parallelogram.](figures/gallery.svg)

*Figure 2. Rotation, reflection, scaling and shear acting on the unit square. The blue and amber arrows are the two columns of each matrix.*

The rotation and the reflection move the square without changing its size or shape. Scaling and shear distort it: lengths change, and the shear also destroys the right angle between the sides. Quantum mechanics allows only transformations of the first kind, for a reason the section on [unitary matrices](#hermitian-unitary) makes precise. Scaling and shear are perfectly good matrices, but they are not quantum gates.

As a check on the product rule, show that a rotation by $\varphi$ followed by a rotation by $\theta$ is the single rotation $R(\theta + \varphi)$.

> [!SOLUTION] Show solution
> 1. The first rotation acts first, so the combined matrix is $R(\theta)R(\varphi)$.
> 2. The top-left entry is the top row of $R(\theta)$ times the left column of $R(\varphi)$: $\cos\theta\cos\varphi - \sin\theta\sin\varphi = \cos(\theta + \varphi)$ by the addition formula.
> 3. The bottom-left entry is $\sin\theta\cos\varphi + \cos\theta\sin\varphi = \sin(\theta+\varphi)$. The right column works the same way and gives $-\sin(\theta+\varphi)$ above $\cos(\theta+\varphi)$.
> 4. So $R(\theta)R(\varphi) = R(\theta + \varphi)$. Geometrically this says that turning by one angle and then another turns by their sum, and it also shows that two rotations of the plane commute.

## Identity, inverse, determinant and adjoint {#inverse-adjoint}

Five more words describe what a matrix does. Each one names something the transformation does, which is easier to remember than a rule about entries.

The **identity** matrix $I$ has ones on its diagonal and zeros everywhere else. It leaves every vector alone, $I\mathbf v = \mathbf v$, and $AI = IA = A$ for every square $A$ of the same size. You met it in the [completeness relation](/vectors-and-dirac-notation#completeness), $\sum_k |e_k\rangle\langle e_k| = I$.

The **inverse** $A^{-1}$ undoes $A$: $A^{-1}A = AA^{-1} = I$. For a square matrix of size two there is a formula, which you can confirm by multiplying out:

$$
\begin{pmatrix} a & b \\ c & d \end{pmatrix}^{-1} = \frac{1}{ad - bc}\begin{pmatrix} d & -b \\ -c & a \end{pmatrix}.
$$

It works exactly when $ad - bc \ne 0$. That number is the **determinant**, $\det A = ad - bc$, and it has a geometric meaning. The unit square, whose sides are $|0\rangle$ and $|1\rangle$, is carried to the parallelogram whose sides are the columns $(a, c)^T$ and $(b, d)^T$, and that parallelogram has area $|ad - bc|$. So $|\det A|$ is the factor by which the transformation scales every area.

Take $M = \begin{pmatrix} 2 & 1 \\ 1 & 2 \end{pmatrix}$. Its determinant is $2\cdot 2 - 1\cdot 1 = 3$, so it triples areas, and its inverse is $M^{-1} = \tfrac13\begin{pmatrix} 2 & -1 \\ -1 & 2 \end{pmatrix}$. In the gallery, the scaling has determinant $1.5 \times 0.5 = 0.75$ and shrinks every area to three quarters. The shear has determinant $1\cdot 1 - 1\cdot 0 = 1$: it changes the shape of the square and keeps its area. The rotation has determinant $\cos^2\theta + \sin^2\theta = 1$. The reflection has determinant $-1$, where the magnitude 1 says that areas are kept and the minus sign records that the reflection turns the plane over.

When the determinant is zero the plane is squashed onto a line. The matrix $\begin{pmatrix} 1 & 2 \\ 1 & 2 \end{pmatrix}$ has columns $(1, 1)^T$ and $(2, 2)^T$, both on the diagonal line, and so every vector lands on that line. Different inputs now share an output, for example $(2, 0)^T$ and $(0, 1)^T$ both go to $(2, 2)^T$. Information is lost, and no matrix can bring it back, which is why there is no inverse.

![Left panel: the grey unit square and its image under M, the parallelogram with corners at 0, (2, 1), (3, 3) and (1, 2), drawn in blue and marked area 3. Right panel: the grey unit square and its image under the matrix with rows (1, 2) and (1, 2), which is a blue line segment along the diagonal from 0 to (3, 3), marked area 0.](figures/determinant.svg)

*Figure 3. The determinant is the area factor. M triples the area of the unit square; a matrix with determinant 0 squashes the square onto a line.*

Determinants multiply, $\det(AB) = \det A\,\det B$, since scaling areas by one factor and then by another scales them by the product.

The **transpose** flips a matrix across its diagonal, $(A^T)_{jk} = A_{kj}$. The **adjoint**, also called the conjugate transpose or Hermitian conjugate, flips and conjugates: $(A^\dagger)_{jk} = A_{kj}^{*}$. For $C = \begin{pmatrix} 1 & i \\ 2 & 3-i \end{pmatrix}$,

$$
C^T = \begin{pmatrix} 1 & 2 \\ i & 3-i \end{pmatrix}, \qquad C^\dagger = \begin{pmatrix} 1 & 2 \\ -i & 3+i \end{pmatrix}.
$$

For a real matrix the two agree. For a complex one, forgetting the conjugation is the most common slip.

The adjoint is the matrix form of turning a ket into a bra. A ket with $n$ entries is an $n\times 1$ matrix, and its adjoint is the $1\times n$ row of conjugates, $\langle\psi| = |\psi\rangle^\dagger$. Two rules follow from the definition:

$$
(A^\dagger)^\dagger = A, \qquad (AB)^\dagger = B^\dagger A^\dagger .
$$

The order reverses in the second rule, as it does for inverses. Combining them, the bra of $A|\psi\rangle$ is $\langle\psi|A^\dagger$, and the inner product of $A|\phi\rangle$ with $B|\psi\rangle$ is $\langle\phi|A^\dagger B|\psi\rangle$. In particular $\langle\phi|A\psi\rangle = \langle A^\dagger\phi|\psi\rangle$: the adjoint is the matrix that does the same job on the other side of an inner product.

<details><summary>Full program: inverse, determinants and the adjoint, checked in NumPy</summary>

```python title="adjoint.py"
# Inverse, determinant as area factor, and the adjoint (conjugate transpose).
import numpy as np

def det2(A):
    (a, b), (c, d) = A
    return a * d - b * c

M = np.array([[2, 1], [1, 2]])
Minv = np.array([[2, -1], [-1, 2]]) / det2(M)          # the formula for the inverse
print("det M =", det2(M), "  M^-1 M = I:", np.allclose(Minv @ M, np.eye(2)))
c = np.cos(np.pi / 4)
gallery = {"rotation": [[c, -c], [c, c]], "reflection": [[1, 0], [0, -1]],
           "scaling": [[1.5, 0], [0, 0.5]], "shear": [[1, 1], [0, 1]], "squash": [[1, 2], [1, 2]]}
print("  ".join(f"{name} {det2(G):+.2f}" for name, G in gallery.items()))

dag = lambda A: A.conj().T
show = lambda A: " | ".join("  ".join(f"{z.real + 0:g}{z.imag + 0:+g}i" for z in r) for r in A)
C = np.array([[1, 1j], [2, 3 - 1j]])
print("C^T =", show(C.T), "    C^+ =", show(dag(C)))
print("(CM)^+ = M^+ C^+:", np.allclose(dag(C @ M), dag(M) @ dag(C)))
print("det(CM) = det C det M:", np.isclose(det2(C @ M), det2(C) * det2(M)))
phi, psi = np.array([1, 2j]), np.array([3, 1 - 1j])
print("<phi|C psi> = <C^+ phi|psi>:", np.isclose(np.vdot(phi, C @ psi), np.vdot(dag(C) @ phi, psi)))
```

```text id="adjoint-out"
det M = 3   M^-1 M = I: True
rotation +1.00  reflection -1.00  scaling +0.75  shear +1.00  squash +0.00
C^T = 1+0i  2+0i | 0+1i  3-1i     C^+ = 1+0i  2+0i | 0-1i  3+1i
(CM)^+ = M^+ C^+: True
det(CM) = det C det M: True
<phi|C psi> = <C^+ phi|psi>: True
```

</details>

<Quiz id="q3" />

## Hermitian and unitary matrices {#hermitian-unitary}

Two kinds of square matrix matter more than any others in quantum computing.

> [!DEFINITION] Two special kinds of square matrix
> We call a square matrix $A$ **Hermitian** when $A^\dagger = A$. We call a square matrix $U$ **unitary** when $U^\dagger U = I$, that is, when its inverse is its adjoint, $U^{-1} = U^\dagger$.

For real matrices the conjugation does nothing, so Hermitian matrices with only real entries are the **symmetric** ones, $A^T = A$, and unitary matrices with only real entries are called **orthogonal**. In the gallery, $R(\theta)$ and $F$ are orthogonal; for the rotation, $R(\theta)^T R(\theta) = I$ comes down to $\cos^2\theta + \sin^2\theta = 1$. The scaling and the shear are not: $S^T S = \mathrm{diag}(2.25, 0.25)$, which is not $I$.

Unitary matrices preserve inner products. Let $|\psi'\rangle = U|\psi\rangle$ and $|\phi'\rangle = U|\phi\rangle$. By the adjoint rules,

$$
\langle\phi'|\psi'\rangle = \langle\phi|U^\dagger U|\psi\rangle = \langle\phi|\psi\rangle .
$$

Taking $|\phi\rangle = |\psi\rangle$ shows that lengths are kept, $\|U\psi\| = \|\psi\|$, and taking two orthogonal vectors shows that they stay orthogonal. A unitary moves vectors around rigidly, the way a rotation or a reflection does.

This is exactly what physics demands. The [next chapter](/probability-and-the-born-rule) makes precise that the squared moduli of a state's amplitudes are probabilities and must add up to 1, which says that a state is a unit vector. Any physical process must turn every unit vector into a unit vector, so it must preserve lengths, and the linear maps that preserve lengths are exactly the unitary ones. The chapter on the postulates records this as a postulate of quantum mechanics: every quantum gate is a unitary matrix.

> [!DEEPER] Going deeper: why keeping lengths forces unitarity
> Keeping lengths sounds weaker than keeping inner products, but it is the same. For any two vectors, $\|\phi + \psi\|^2 = \|\phi\|^2 + \|\psi\|^2 + 2\,\mathrm{Re}\langle\phi|\psi\rangle$, and replacing $\psi$ by $i\psi$ recovers the imaginary part as well. So a linear map that keeps every length keeps every inner product, and then $\langle\phi|U^\dagger U - I|\psi\rangle = 0$ for all $\phi$ and $\psi$, which forces $U^\dagger U = I$.

The columns of a unitary have a clean description. Write the columns of $U$ as $|u_1\rangle, \dots, |u_n\rangle$. The rows of $U^\dagger$ are then the bras $\langle u_j|$, so by the product rule the entry in row $j$ and column $k$ of $U^\dagger U$ is $\langle u_j|u_k\rangle$. Asking for $U^\dagger U = I$ is asking for $\langle u_j|u_k\rangle$ to be 1 when $j = k$ and 0 otherwise. **A matrix is unitary exactly when its columns are orthonormal.** Since the columns are the images of the computational basis, a unitary carries the computational basis onto some other orthonormal basis, namely its columns.

Determinants give one more property. From $U^\dagger U = I$ we get $\det(U^\dagger)\det U = 1$. The determinant of a transpose equals the original determinant, while taking the conjugate of all the entries conjugates the determinant. Hence $\det U^\dagger = (\det U)^*$ and therefore $|\det U|^2 = 1$. **Every unitary has $|\det U| = 1$**: it keeps areas, and in higher dimensions volumes. The converse fails, as the shear shows: its determinant is 1, and it is not unitary.

The Hadamard matrix from the reversibility chapter is the standard example:

$$
H = \frac{1}{\sqrt 2}\begin{pmatrix} 1 & 1 \\ 1 & -1 \end{pmatrix}.
$$

It is real and symmetric, so $H^\dagger = H$, and

$$
H^\dagger H = \frac12\begin{pmatrix} 1 + 1 & 1 - 1 \\ 1 - 1 & 1 + 1 \end{pmatrix} = I .
$$

So $H$ is both Hermitian and unitary, it is its own inverse, and two applications in a row leave every vector unchanged. Its first column is $|+\rangle$ and its second is $|-\rangle$, so $H|0\rangle = |+\rangle$ and $H|1\rangle = |-\rangle$. It is one of the most used quantum gates of all.

Being Hermitian and being unitary are different conditions that sometimes overlap, and students often confuse them.

| Matrix | Hermitian | Unitary |
|---|---|---|
| scaling $S = \mathrm{diag}(1.5, 0.5)$ | yes | no |
| rotation $R(45^\circ)$ | no | yes |
| Hadamard $H$ | yes | yes |
| $X$ and $Z$ | yes | yes |
| shear $K$ | no | no |

The two families play different roles. Hermitian matrices describe measurements, which physicists call observables, and their eigenvalues, defined in the [next section](#eigen), are the possible results. Unitary matrices describe how states change, and they are the quantum gates. A bridge between them, $U = e^{i\theta A}$, appears in the section on [functions of matrices](#spectral).

```python title="unitary.py"
# Which matrices are Hermitian (A^+ = A), and which are unitary (A^+ A = I)?
import numpy as np

c, s = np.cos(np.pi / 4), 1 / np.sqrt(2)
mats = {"S = diag(1.5, 0.5)": np.diag([1.5, 0.5]), "K, a shear": np.array([[1, 1], [0, 1]]),
        "R(45 degrees)": np.array([[c, -c], [c, c]]), "H": s * np.array([[1, 1], [1, -1]])}
dag = lambda A: A.conj().T
print(f"{'matrix':<20}{'Hermitian':>10}{'unitary':>9}{'|det|':>7}")
for name, A in mats.items():
    herm = np.allclose(dag(A), A)
    unit = np.allclose(dag(A) @ A, np.eye(2))
    print(f"{name:<20}{str(herm):>10}{str(unit):>9}{abs(np.linalg.det(A)):7.2f}")

H = mats["H"]
phi, psi = np.array([1, 2j]), np.array([3, 1 - 1j])
print("<H phi|H psi> = <phi|psi>:", np.isclose(np.vdot(H @ phi, H @ psi), np.vdot(phi, psi)))
print("columns of H orthonormal:", np.isclose(np.vdot(H[:, 0], H[:, 1]), 0),
      "  H H = I:", np.allclose(H @ H, np.eye(2)))
```

```text id="unitary-out"
matrix               Hermitian  unitary  |det|
S = diag(1.5, 0.5)        True    False   0.75
K, a shear               False    False   1.00
R(45 degrees)            False     True   1.00
H                         True     True   1.00
<H phi|H psi> = <phi|psi>: True
columns of H orthonormal: True   H H = I: True
```

The table has a row in which $|\det| = 1$ and the matrix is still not unitary: the shear. A determinant of size 1 is necessary for a unitary and far from sufficient.

<Quiz id="q4" />

## Eigenvalues and eigenvectors {#eigen}

Under a typical matrix, almost every vector gets turned to a new direction. The rare vectors whose direction survives tell you more about the matrix than any others.

> [!DEFINITION] Eigenvector and eigenvalue
> A nonzero vector $|v\rangle$ is an **eigenvector** of a square matrix $A$, with **eigenvalue** $\lambda$, when $A|v\rangle = \lambda|v\rangle$. The number $\lambda$ may be complex. The prefix comes from the German word for "own" or "characteristic".

The zero vector is excluded, since $A\mathbf 0 = \lambda\mathbf 0$ for every $\lambda$ and would say nothing. Any nonzero multiple of an eigenvector is again an eigenvector, so in quantum computing we normalise them to unit length.

To find them, rewrite the equation as $(A - \lambda I)|v\rangle = 0$. A matrix can send a nonzero vector to zero only if it squashes the plane, and that happens exactly when its determinant is zero. So the eigenvalues are the roots of the **characteristic equation** $\det(A - \lambda I) = 0$, which for a square matrix of size two is the quadratic

$$
(a - \lambda)(d - \lambda) - bc = 0 .
$$

A quadratic has two roots, which may be equal or complex. The procedure is: find the roots, then for each root solve $(A - \lambda I)|v\rangle = 0$ for the direction of $|v\rangle$, and normalise.

A diagonal matrix needs no work, because its basis vectors are its eigenvectors and its diagonal entries are its eigenvalues. For $Z$ the characteristic equation is $(1 - \lambda)(-1 - \lambda) = 0$, so $\lambda = \pm 1$. For $\lambda = 1$, $Z - I = \mathrm{diag}(0, -2)$ forces $v_2 = 0$, which gives $|0\rangle$. For $\lambda = -1$, $Z + I = \mathrm{diag}(2, 0)$ forces $v_1 = 0$, which gives $|1\rangle$. As a check, $Z|0\rangle = |0\rangle$ and $Z|1\rangle = -|1\rangle$.

For $X$ the characteristic equation is $\lambda^2 - 1 = 0$, so again $\lambda = \pm 1$. For $\lambda = 1$,

$$
X - I = \begin{pmatrix} -1 & 1 \\ 1 & -1 \end{pmatrix}
$$

forces $v_1 = v_2$, and the normalised eigenvector is $\tfrac{1}{\sqrt2}(1, 1)^T = |+\rangle$. For $\lambda = -1$ every entry of $X + I$ is 1, which forces $v_2 = -v_1$ and gives $|-\rangle$. Figure 4 shows what is going on. $X$ is the reflection in the line at $45^\circ$. A vector on the mirror line stays put, so $|+\rangle$ has eigenvalue $+1$; a vector perpendicular to the mirror is reversed, so $|-\rangle$ has eigenvalue $-1$. The vector $|0\rangle$ is not an eigenvector of $X$ at all, since $X$ swaps it with $|1\rangle$.

![A unit circle with axes. A dashed mirror line runs through the origin at 45 degrees. A green arrow along the mirror line is ket plus, labelled lambda = +1. A red arrow perpendicular to the mirror is ket minus, labelled lambda = -1. A solid amber arrow along the horizontal axis is ket 0, and a dashed amber arrow along the vertical axis is its image X ket 0 = ket 1. All four arrows end on the circle.](figures/x-mirror.svg)

*Figure 4. X is the reflection in the 45-degree line. Its eigenvectors lie on the mirror and across it; the amber vector is moved off its own line, so it is not an eigenvector.*

> [!EXAMPLE] The eigenvectors of the Hadamard matrix
> The characteristic equation of $H$ is
> $$
> \begin{aligned}
> &\big(\tfrac{1}{\sqrt2} - \lambda\big)\big(-\tfrac{1}{\sqrt2} - \lambda\big) - \tfrac12\\
> &\quad = \lambda^2 - 1 = 0 ,
> \end{aligned}
> $$
> so $\lambda = \pm 1$ as for $X$. For $\lambda = 1$ the top row of $H - I$ says $\big(\tfrac{1}{\sqrt2} - 1\big)v_1 + \tfrac{1}{\sqrt2}v_2 = 0$, so $v_2 = (\sqrt2 - 1)\,v_1$. With $v_1 = 1$ the squared length is $1 + (\sqrt2 - 1)^2 = 4 - 2\sqrt2$, and normalising gives
> $$
> \begin{aligned}
> |h_+\rangle &\approx (0.924, 0.383)^T\\
> &= (\cos\tfrac{\pi}{8}, \sin\tfrac{\pi}{8})^T .
> \end{aligned}
> $$
> For $\lambda = -1$ the same steps give $v_2 = -(\sqrt2 + 1)\,v_1$ and $|h_-\rangle \approx (-0.383, 0.924)^T = (-\sin\frac{\pi}{8}, \cos\frac{\pi}{8})^T$. The two are orthogonal, since $-\cos\frac{\pi}{8}\sin\frac{\pi}{8} + \sin\frac{\pi}{8}\cos\frac{\pi}{8} = 0$. Geometrically $H$ reflects the plane in the line at $22.5^\circ$, which bisects the angle between $|0\rangle$ and $|+\rangle$. That is why it swaps $|0\rangle$ with $|+\rangle$ and $|1\rangle$ with $|-\rangle$.

Every example so far had real eigenvalues and eigenvectors at right angles to each other. For Hermitian matrices this always happens.

> [!THEOREM] Spectral theorem for Hermitian matrices
> Suppose $A^\dagger = A$. (i) All its eigenvalues are real. (ii) Two eigenvectors belonging to different eigenvalues are orthogonal. (iii) Some orthonormal basis consists entirely of eigenvectors of $A$.

> [!PROOF]
> For (i), take $A|v\rangle = \lambda|v\rangle$ and form $\langle v|A|v\rangle = \lambda\langle v|v\rangle$. The adjoint of the number $\langle v|A|v\rangle$ is its complex conjugate, and by the product rule it is also $\langle v|A^\dagger|v\rangle = \langle v|A|v\rangle$. A number equal to its own conjugate is real. Since $\langle v|v\rangle$ is real and positive, $\lambda$ is real.
>
> For (ii), take $A|v\rangle = \lambda|v\rangle$ and $A|w\rangle = \mu|w\rangle$ with $\lambda \ne \mu$. Letting $A$ act to the right, $\langle w|A|v\rangle = \lambda\langle w|v\rangle$. Letting it act to the left, $\langle w|A = (A|w\rangle)^\dagger = \mu^*\langle w| = \mu\langle w|$ by (i), so $\langle w|A|v\rangle = \mu\langle w|v\rangle$. Subtracting, $(\lambda - \mu)\langle w|v\rangle = 0$, and so $\langle w|v\rangle = 0$.

> [!DEEPER] Going deeper: part (iii) in two dimensions
> If the two eigenvalues differ, part (ii) makes the two normalised eigenvectors an orthonormal basis. If they are equal, write the Hermitian matrix as $A = \begin{pmatrix} p & q \\ q^* & r \end{pmatrix}$ with $p$ and $r$ real. Its characteristic polynomial is $\lambda^2 - (p + r)\lambda + pr - |q|^2$, with discriminant $(p - r)^2 + 4|q|^2$. That is a sum of squares, so it vanishes only when $p = r$ and $q = 0$, which means $A = pI$, and then every orthonormal basis is made of eigenvectors. In $n$ dimensions the proof is an induction that splits off one eigenvector at a time; we take it on trust.

Physicists care because a measurement has to behave in two particular ways. Its results are real numbers, and measuring a second time straight away gives the same result again, which needs the states belonging to different results to be perfectly distinguishable, that is, orthogonal. A Hermitian matrix supplies both: real eigenvalues and orthogonal eigenvectors. The postulates chapter gives the complete rule: each measurable quantity corresponds to a Hermitian matrix, a measurement can only return one of that matrix's eigenvalues, and once $\lambda_k$ has been obtained the state has become $|v_k\rangle$.

Unitary matrices have their own eigenvalue rule. If $U|v\rangle = \lambda|v\rangle$, then $\|U v\| = |\lambda|\,\|v\|$, and since $U$ keeps lengths, $|\lambda| = 1$. **Every eigenvalue of a unitary is a phase**, $\lambda = e^{i\theta}$. A rotation of the plane by $\theta$ has the eigenvalues $e^{\pm i\theta}$, which are complex unless the turn is a whole or a half turn. Quantum phase estimation, a later algorithm in the series, is built on reading out such a phase.

> [!DEEPER] Going deeper: eigenvectors of a unitary
> Eigenvectors of a unitary with different eigenvalues are orthogonal too. From $U|w\rangle = \mu|w\rangle$ we get $U^\dagger|w\rangle = \mu^{-1}|w\rangle$, so $\langle w|U = (U^\dagger|w\rangle)^\dagger = (\mu^{-1})^*\langle w| = \mu\langle w|$, using $|\mu| = 1$. The same subtraction as in part (ii) then gives $(\lambda - \mu)\langle w|v\rangle = 0$. That every unitary has an orthonormal basis of eigenvectors is also true, and we take it on trust.

```python title="eigen.py"
# Eigenvalues and normalised eigenvectors from NumPy's Hermitian solver.
import numpy as np

s = 1 / np.sqrt(2)
mats = {"Z": np.array([[1, 0], [0, -1]]), "X": np.array([[0, 1], [1, 0]]),
        "H": s * np.array([[1, 1], [1, -1]])}

def cell(z):                                   # a complex number, rounded, without -0
    z = complex(round(z.real, 9) + 0.0, round(z.imag, 9) + 0.0)
    return f"{z.real:+.3f}" if z.imag == 0 else f"{z.real:+.3f}{z.imag:+.3f}i"

for name, A in mats.items():
    vals, vecs = np.linalg.eigh(A)             # ascending eigenvalues, orthonormal columns
    for lam, v in zip(vals, vecs.T):
        v = v * np.sign(v[np.flatnonzero(abs(v) > 1e-9)[0]])   # first nonzero entry > 0
        assert np.allclose(A @ v, lam * v)
        print(f"{name}: lambda = {lam:+.0f}   v = ({cell(v[0])}, {cell(v[1])})")

c = np.cos(np.pi / 4)
lams = sorted(np.linalg.eigvals(np.array([[c, -c], [c, c]])), key=lambda z: z.imag)
print("R(45 degrees):", ", ".join(cell(z) for z in lams),
      "  moduli", ", ".join(f"{abs(z):.4f}" for z in lams))
```

```text id="eigen-out"
Z: lambda = -1   v = (+0.000, +1.000)
Z: lambda = +1   v = (+1.000, +0.000)
X: lambda = -1   v = (+0.707, -0.707)
X: lambda = +1   v = (+0.707, +0.707)
H: lambda = -1   v = (+0.383, -0.924)
H: lambda = +1   v = (+0.924, +0.383)
R(45 degrees): +0.707-0.707i, +0.707+0.707i   moduli 1.0000, 1.0000
```

The program flips each eigenvector so that its first nonzero entry is positive, so for $H$ it prints $-|h_-\rangle$. An eigenvector is defined only up to a scale factor, and the two answers describe the same direction. The last line shows the rotation by $45^\circ$: it has no real eigenvalue, and its two complex eigenvalues $e^{\pm i\pi/4}$ both have modulus 1.

<Quiz id="q5" />

## Spectral decomposition and functions of matrices {#spectral}

The spectral theorem says much more than "the eigenvalues are real". Let the vectors $|v_k\rangle$ be an orthonormal basis of eigenvectors of a Hermitian $A$, with $A|v_k\rangle = \lambda_k|v_k\rangle$. Insert the completeness relation for this basis:

$$
\begin{aligned}
A = A\,I &= A\sum_k |v_k\rangle\langle v_k|\\
&= \sum_k \big(A|v_k\rangle\big)\langle v_k|\\
&= \sum_k \lambda_k\,|v_k\rangle\langle v_k| .
\end{aligned}
$$

This is the **spectral decomposition**. It writes $A$ as projectors onto mutually orthogonal directions, each weighted by its eigenvalue: $A$ stretches by the factor $\lambda_k$ along $|v_k\rangle$, independently in each direction. For $Z$ it reads $Z = (+1)|0\rangle\langle 0| + (-1)|1\rangle\langle 1| = \mathrm{diag}(1, -1)$, as it should. For $X$, using the [Hadamard projectors](/vectors-and-dirac-notation#outer),

$$
\begin{aligned}
&|+\rangle\langle +| - |-\rangle\langle -|\\
&\quad = \tfrac12\begin{pmatrix} 1 & 1 \\ 1 & 1 \end{pmatrix} - \tfrac12\begin{pmatrix} 1 & -1 \\ -1 & 1 \end{pmatrix} = X .
\end{aligned}
$$

The form makes powers cheap. The projectors are orthogonal to one another, $|v_j\rangle\langle v_j|v_k\rangle\langle v_k| = \delta_{jk}|v_k\rangle\langle v_k|$, where $\delta_{jk}$ is 1 when $j = k$ and 0 otherwise. So when $A$ is squared every cross term vanishes, $A^2 = \sum_k \lambda_k^2|v_k\rangle\langle v_k|$, and in the same way $A^m = \sum_k \lambda_k^m|v_k\rangle\langle v_k|$. The matrix $M$ of the determinant example has eigenvalues 3 and 1 with eigenvectors $|+\rangle$ and $|-\rangle$, so

$$
\begin{aligned}
M^{10} &= 3^{10}\,|+\rangle\langle +| + |-\rangle\langle -|\\
&= \begin{pmatrix} 29525 & 29524 \\ 29524 & 29525 \end{pmatrix},
\end{aligned}
$$

because $3^{10} = 59049$ and the entries are $(59049 \pm 1)/2$. Nine matrix multiplications have been replaced by raising two numbers to a power.

Any function given by a power series can be treated the same way: transform the eigenvalues and keep the projectors.

> [!DEFINITION] Function of a Hermitian matrix
> For a Hermitian $A = \sum_k \lambda_k|v_k\rangle\langle v_k|$, define $f(A) = \sum_k f(\lambda_k)\,|v_k\rangle\langle v_k|$. In particular $e^{i\theta A} = \sum_k e^{i\theta\lambda_k}\,|v_k\rangle\langle v_k|$.

The definition agrees with putting $A$ into the power series of $f$ term by term, because each power $A^m$ obeys the rule with $f(\lambda) = \lambda^m$. It also does not depend on which eigenvectors you pick when an eigenvalue repeats: the choice of vectors is then free, but the sum of their projectors is fixed, so $f(A)$ is well defined.

For $Z$ the exponential is immediate, $e^{i\theta Z} = e^{i\theta}|0\rangle\langle 0| + e^{-i\theta}|1\rangle\langle 1| = \mathrm{diag}(e^{i\theta}, e^{-i\theta})$. For $X$,

$$
e^{i\theta X} = \frac{e^{i\theta}}{2}\begin{pmatrix} 1 & 1 \\ 1 & 1 \end{pmatrix} + \frac{e^{-i\theta}}{2}\begin{pmatrix} 1 & -1 \\ -1 & 1 \end{pmatrix} .
$$

The diagonal entries are $\tfrac12(e^{i\theta} + e^{-i\theta}) = \cos\theta$ and the off-diagonal entries are $\tfrac12(e^{i\theta} - e^{-i\theta}) = i\sin\theta$, by [Euler's formula](/complex-numbers-and-phase#euler). So

$$
\begin{aligned}
e^{i\theta X} &= \begin{pmatrix} \cos\theta & i\sin\theta \\ i\sin\theta & \cos\theta \end{pmatrix}\\
&= \cos\theta\,I + i\sin\theta\,X .
\end{aligned}
$$

The last form is an instance of a general shortcut. **If $A^2 = I$, then $e^{i\theta A} = \cos\theta\,I + i\sin\theta\,A$.** In the power series every even power of $A$ is $I$ and every odd power is $A$, so the terms sort themselves into the series for cosine and sine, exactly as in Euler's formula. The shortcut needs $A^2 = I$; for $M$ it gives the wrong answer.

The exponential is also the bridge between the two families. If $A$ is Hermitian and $\theta$ is real, then $U = e^{i\theta A}$ is unitary. Its adjoint conjugates each phase, $U^\dagger = e^{-i\theta A}$, and the projectors are orthogonal, so

$$
\begin{aligned}
U^\dagger U &= \sum_k e^{-i\theta\lambda_k}e^{i\theta\lambda_k}\,|v_k\rangle\langle v_k|\\
&= \sum_k |v_k\rangle\langle v_k| = I .
\end{aligned}
$$

Physics uses this in one particular way: a system whose energy is described by the Hermitian matrix $\hat H$ evolves for a time $t$ by the unitary $e^{-i\hat H t/\hbar}$, which the chapter on the Schrödinger equation derives. As a check on the shortcut, evaluate $e^{i\pi Z/2}$ and $e^{i\pi X}$.

> [!SOLUTION] Show solution
> 1. Both $Z^2 = I$ and $X^2 = I$, so the shortcut applies to each.
> 2. With $\theta = \pi/2$: $e^{i\pi Z/2} = \cos\frac{\pi}{2}\,I + i\sin\frac{\pi}{2}\,Z = iZ$.
> 3. With $\theta = \pi$: $e^{i\pi X} = \cos\pi\,I + i\sin\pi\,X = -I$.

<details><summary>Full program: functions of a matrix three ways</summary>

```python title="funcs.py"
# Functions of a Hermitian matrix through f(A) = sum over k of f(lam_k) |v_k><v_k|.
import numpy as np
from math import factorial

def f_of(A, f):
    vals, vecs = np.linalg.eigh(A)
    return sum(f(lam) * np.outer(v, v.conj()) for lam, v in zip(vals, vecs.T))

M = np.array([[2, 1], [1, 2]])
print("eigenvalues of M:", [round(float(x), 6) for x in np.linalg.eigvalsh(M)])
print("M^10 from eigenvalues:", np.rint(f_of(M, lambda x: x**10)).astype(int).tolist())
print("M^10 from products:   ", np.linalg.matrix_power(M, 10).tolist())

X, Z, I = np.array([[0, 1], [1, 0]]), np.diag([1, -1]), np.eye(2)
t = 0.3
U1 = f_of(X, lambda x: np.exp(1j * t * x))
U2 = sum((1j * t) ** m / factorial(m) * np.linalg.matrix_power(X, m) for m in range(30))
U3 = np.cos(t) * I + 1j * np.sin(t) * X
print("spectral = series:", np.allclose(U1, U2), "  spectral = cos I + i sin X:", np.allclose(U1, U3))
print(f"diagonal {U1[0, 0].real:.4f}, off-diagonal {U1[0, 1].imag:.4f}i,",
      "unitary:", np.allclose(U1.conj().T @ U1, I))
print("exp(i pi Z/2) = iZ:", np.allclose(f_of(Z, lambda x: np.exp(1j * np.pi / 2 * x)), 1j * Z))
print("exp(i pi X) = -I:", np.allclose(f_of(X, lambda x: np.exp(1j * np.pi * x)), -I))
```

```text id="funcs-out"
eigenvalues of M: [1.0, 3.0]
M^10 from eigenvalues: [[29525, 29524], [29524, 29525]]
M^10 from products:    [[29525, 29524], [29524, 29525]]
spectral = series: True   spectral = cos I + i sin X: True
diagonal 0.9553, off-diagonal 0.2955i, unitary: True
exp(i pi Z/2) = iZ: True
exp(i pi X) = -I: True
```

</details>

With $\theta = 0.3$ the diagonal of $e^{i\theta X}$ is $\cos 0.3 \approx 0.9553$ and the off-diagonal entry is $i\sin 0.3 \approx 0.2955\,i$, and the series, the spectral formula and the shortcut all agree.

<Quiz id="q6" />

## The Pauli matrices {#pauli}

Three matrices appear in almost every paper on qubits. Together with $I$ they are the **Pauli matrices**, named after Wolfgang Pauli, who used them to describe the spin of the electron:

$$
\begin{aligned}
X = \sigma_x &= \begin{pmatrix} 0 & 1 \\ 1 & 0 \end{pmatrix},\\
Y = \sigma_y &= \begin{pmatrix} 0 & -i \\ i & 0 \end{pmatrix},\\
Z = \sigma_z &= \begin{pmatrix} 1 & 0 \\ 0 & -1 \end{pmatrix}.
\end{aligned}
$$

$X$ is the **bit flip**, which swaps $|0\rangle$ and $|1\rangle$. $Z$ is the **phase flip**, which leaves $|0\rangle$ alone and changes the sign of $|1\rangle$. $Y$ does both, up to a factor: $Y = iXZ$, which you can confirm from the product $XZ$ worked out earlier.

The **trace** of a square matrix is the sum of its diagonal entries, $\mathrm{Tr}\,A = \sum_k A_{kk}$, and it equals the sum of the eigenvalues. The three Pauli matrices share a list of properties:

| Property | $X$ | $Y$ | $Z$ |
|---|---|---|---|
| Hermitian | yes | yes | yes |
| unitary | yes | yes | yes |
| $X^2$, $Y^2$, $Z^2$ | $I$ | $I$ | $I$ |
| eigenvalues | $\pm 1$ | $\pm 1$ | $\pm 1$ |
| trace | 0 | 0 | 0 |
| determinant | $-1$ | $-1$ | $-1$ |

Each Pauli matrix squares to the identity, $X^2 = Y^2 = Z^2 = I$, which the shortcut for exponentials relies on.

The eigenvectors are $|\pm\rangle$ for $X$, the computational basis for $Z$, and for $Y$ the pair $|\pm i\rangle = \tfrac{1}{\sqrt2}(|0\rangle \pm i|1\rangle)$. Trace 0 and determinant $-1$ say the same thing as the eigenvalues: they add up to 0 and multiply to $-1$.

Products of two different Pauli matrices give the third, times $\pm i$. For example,

$$
XY = \begin{pmatrix} 0 & 1 \\ 1 & 0 \end{pmatrix}\begin{pmatrix} 0 & -i \\ i & 0 \end{pmatrix} = \begin{pmatrix} i & 0 \\ 0 & -i \end{pmatrix} = iZ .
$$

In full, $XY = iZ$, $YZ = iX$ and $ZX = iY$, going round the cycle $X \to Y \to Z \to X$, while the reversed products carry a minus sign: $YX = -iZ$, $ZY = -iX$, $XZ = -iY$. Two different Pauli matrices therefore **anticommute**, $XY + YX = 0$, and so on. The **commutator** $[A, B] = AB - BA$ measures how far two matrices are from commuting, and for the Paulis

$$
[X, Y] = 2iZ, \quad [Y, Z] = 2iX,
$$

and $[Z, X] = 2iY$.

Commutators matter because of a fact about measurement. When two Hermitian matrices commute, some orthonormal basis consists of eigenvectors of both, so a state can be an eigenvector of both at once and both quantities can be measured together. Two that do not commute have no such shared basis. No two of the Pauli matrices commute, so no state of a qubit has definite values of $X$ and $Z$, or of any two of the three, at the same time. The uncertainty principle, in the postulates chapter, puts a number on this trade-off.

One more fact explains why these three matrices are everywhere. Every Hermitian matrix of size two can be written as $aI + bX + cY + dZ$ with real numbers $a, b, c, d$. In the chapter on the Bloch sphere, the coefficients of $X$, $Y$ and $Z$ become the coordinates of a qubit's state.

As a worked example, take $|\psi\rangle = \tfrac{1}{\sqrt2}(1, i)^T$, which is $|{+i}\rangle$. Then

$$
\begin{aligned}
X|\psi\rangle &= \tfrac{1}{\sqrt2}(i, 1)^T = \tfrac{i}{\sqrt2}(1, -i)^T,\\
Z|\psi\rangle &= \tfrac{1}{\sqrt2}(1, -i)^T,\\
H|\psi\rangle &= \tfrac12(1 + i, 1 - i)^T .
\end{aligned}
$$

$X|\psi\rangle$ and $Z|\psi\rangle$ differ only by the factor $i$, a global phase, so they describe the same physical state. The last vector has squared length $\tfrac14\big(|1 + i|^2 + |1 - i|^2\big) = \tfrac14(2 + 2) = 1$, as a unitary guarantees.

<details><summary>Full program: the Pauli products, commutators and the worked state</summary>

```python title="pauli.py"
# The Pauli matrices: products, commutators, trace, determinant and one state.
import numpy as np

I2 = np.eye(2)
P = {"X": np.array([[0, 1], [1, 0]]), "Y": np.array([[0, -1j], [1j, 0]]),
     "Z": np.array([[1, 0], [0, -1]])}

def name(M):                                   # write M as c times I, X, Y or Z
    for c, cs in [(1, ""), (-1, "-"), (1j, "i"), (-1j, "-i"), (2j, "2i")]:
        for n, Q in {**P, "I": I2}.items():
            if np.allclose(M, c * Q):
                return cs + n
    return "?"

for a, b in [("X", "Y"), ("Y", "Z"), ("Z", "X")]:
    A, B = P[a], P[b]
    print(f"{a}{b} = {name(A @ B):3} {b}{a} = {name(B @ A):4} [{a},{b}] = {name(A @ B - B @ A):4}",
          f"anticommute: {np.allclose(A @ B + B @ A, 0)}")
for n, A in P.items():
    det = (A[0, 0] * A[1, 1] - A[0, 1] * A[1, 0]).real
    print(f"{n}: trace {np.trace(A).real:+.0f}, det {det:+.0f}, square is I: {np.allclose(A @ A, I2)}")

psi, H = np.array([1, 1j]) / np.sqrt(2), np.array([[1, 1], [1, -1]]) / np.sqrt(2)
print("X psi = i Z psi:", np.allclose(P["X"] @ psi, 1j * P["Z"] @ psi),
      "  squared length of H psi:", f"{np.vdot(H @ psi, H @ psi).real:.4f}")
```

```text id="pauli-out"
XY = iZ  YX = -iZ  [X,Y] = 2iZ  anticommute: True
YZ = iX  ZY = -iX  [Y,Z] = 2iX  anticommute: True
ZX = iY  XZ = -iY  [Z,X] = 2iY  anticommute: True
X: trace +0, det -1, square is I: True
Y: trace +0, det -1, square is I: True
Z: trace +0, det -1, square is I: True
X psi = i Z psi: True   squared length of H psi: 1.0000
```

</details>

<Quiz id="q7" />

<Quiz id="q8" />

### Reading matrices in papers {#papers}

Papers use this notation without explanation, so here is how to unpack the common forms.

- $U|\psi\rangle$ is a quantum gate $U$ applied to the state $|\psi\rangle$, and $\langle\phi|U|\psi\rangle$ is a single number: the amplitude for the state $|\psi\rangle$ to end up as $|\phi\rangle$ under $U$.
- "$A$ is diagonal in the basis $\{|v_k\rangle\}$" means $A = \sum_k \lambda_k|v_k\rangle\langle v_k|$, the spectral decomposition.
- "$P \in \{I, X, Y, Z\}^{\otimes n}$" means a list of Pauli matrices, one for each of $n$ qubits, combined by the tensor product of a coming chapter. These are the errors that quantum error correction is designed to handle.
- $e^{-i\theta X/2}$, $e^{-i\theta Y/2}$ and $e^{-i\theta Z/2}$ are the rotation quantum gates $R_x(\theta)$, $R_y(\theta)$ and $R_z(\theta)$ of the Bloch-sphere chapter. Each Pauli squares to $I$, so the shortcut evaluates them at once.
- In the lattice cryptography of the later chapters, such as ML-KEM, a matrix lives in $\mathbb Z_q^{m\times n}$: its entries are integers [modulo](/modular-arithmetic) $q$. Multiplication still goes row by column, with every sum and product reduced mod $q$.

## A last exercise {#exercise}

Use the shortcut to show that the quantum gate $e^{-i\theta Y/2}$ is the real rotation $R(\theta/2)$ from the gallery, and write out its matrix for $\theta = \pi/2$.

> [!SOLUTION] Show solution
> 1. $Y^2 = I$, so with angle $-\theta/2$ the shortcut gives $e^{-i\theta Y/2} = \cos\frac{\theta}{2}\,I - i\sin\frac{\theta}{2}\,Y$.
> 2. Multiply out $-iY$: its top-right entry is $-i\cdot(-i) = -1$ and its bottom-left entry is $-i\cdot i = 1$, so $-iY = \begin{pmatrix} 0 & -1 \\ 1 & 0 \end{pmatrix}$, a real matrix.
> 3. Therefore
>    $$
>    \begin{aligned}
>    e^{-i\theta Y/2} &= \begin{pmatrix} \cos\frac{\theta}{2} & -\sin\frac{\theta}{2} \\ \sin\frac{\theta}{2} & \cos\frac{\theta}{2} \end{pmatrix}\\
>    &= R(\theta/2) .
>    \end{aligned}
>    $$
> 4. For $\theta = \pi/2$ this is $R(\pi/4)$, the rotation by $45^\circ$, with entries $\pm 1/\sqrt2 \approx \pm 0.7071$. It sends $|0\rangle$ to $|+\rangle$, the same first column as the Hadamard matrix, although the two matrices differ in their second column.

The half angle is no accident: a turn by $\theta$ on the Bloch sphere is a turn by $\theta/2$ of the state vector, which a later chapter explains. The [next chapter](/probability-and-the-born-rule) turns to what the entries of a state vector mean, the probabilities a measurement produces.
