---
title: "Vectors, Inner Products and Dirac Notation"
slug: "vectors-and-dirac-notation"
date: "2026-12-24"
updated: "2026-12-24"
description: "Vectors from arrows to lists of complex numbers: components, the dot product and angles, bases and coordinates, the conjugated inner product, kets and bras, and the expansion and completeness rules that quantum computing uses on every page."
tags: [quantum-computing, linear-algebra, vectors, inner-product, dirac-notation, bases, outer-product, completeness]
series: "quantum-computing"
series_order: 6
teaches: [qc-vector-components, qc-dot-product, qc-basis-and-coordinates, qc-complex-inner-product, qc-dirac-notation, qc-computational-and-hadamard-basis, qc-outer-product-and-projector, qc-completeness-relation]
mentions: [qc-complex-numbers, qc-qubit, qc-tensor-product, qc-measurement]
prerequisites: [complex-numbers-and-phase]
merged_from: []
---

The state of a qubit is described by two complex numbers, and almost everything a quantum computer does to it is arithmetic on such pairs. This chapter builds that arithmetic from the arrows of school geometry. It contains no physics. By the end you will be able to read a line such as $|\psi\rangle = \alpha|0\rangle + \beta|1\rangle$, compute the bracket of two states, and use the two rules, expansion in a basis and completeness, that later chapters use on almost every page.

The notation with kets and bras is due to Paul Dirac, who introduced it in a short paper in 1939. It looks unusual at first, but it is only a compact way of writing columns, rows and their products. The chapter assumes the complex numbers, conjugates and phases of [the previous chapter](/complex-numbers-and-phase).

The programs here are small learning models written with NumPy; real quantum software builds on the same tested numerical libraries.

## Arrows and components {#arrows}

Picture a vector as an arrow. All it carries is a size and a direction. Where you draw it does not matter. Two arrows that are parallel, point the same way and have the same length are the same vector, even if one is drawn in the corner of the page and the other in the middle. This freedom is what makes addition easy.

To add $\mathbf{b}$ to $\mathbf{a}$, slide $\mathbf{b}$ until its tail sits on the tip of $\mathbf{a}$. The arrow from the tail of $\mathbf{a}$ to the new tip of $\mathbf{b}$ is $\mathbf{a} + \mathbf{b}$. Doing it in the other order, $\mathbf{a}$ placed on the tip of $\mathbf{b}$, reaches the same point, so $\mathbf{a} + \mathbf{b} = \mathbf{b} + \mathbf{a}$.

Scaling by a real number $c$ changes the length by the factor $|c|$ and keeps the line the arrow lies on. The vector $2\mathbf{a}$ points the same way as $\mathbf{a}$ and is twice as long, $\tfrac12\mathbf{a}$ is half as long, and $-\mathbf{a}$ has the same length as $\mathbf{a}$ but points the opposite way.

![Left panel: on a pair of axes, a blue arrow a = (3, 1) starts at the origin, an orange arrow b = (1, 2) starts at the tip of a, and a green arrow a + b = (4, 3) runs from the origin to the tip of b. Dashed copies of b from the origin and then a from its tip reach the same point. Right panel: a green arrow 2u on a line through a dot, an orange arrow -u pointing the other way along the same line, and a blue arrow u, half as long as 2u, drawn parallel to it a little lower.](figures/arrows.svg)

*Figure 1. Adding head to tail in either order gives the same sum. Scaling keeps the line and changes the length; u is drawn lower because a vector has no fixed position.*

Arrows are good for intuition but bad for calculation, so we attach numbers. Choose two perpendicular axes and call the arrows of length one along them $\hat x$ and $\hat y$. Every arrow in the plane is some amount of $\hat x$ plus some amount of $\hat y$:

$$
\mathbf{a} = a_x\,\hat x + a_y\,\hat y .
$$

The two numbers $a_x$ and $a_y$ are the **components** of $\mathbf{a}$, and we write them as a column:

$$
\mathbf{a} = \begin{pmatrix} a_x \\ a_y \end{pmatrix}.
$$

Head-to-tail addition now becomes arithmetic. Walking $a_x$ along $\hat x$ and then $b_x$ more gives $a_x + b_x$, and the same happens along $\hat y$, so the components of a sum are the sums of the components. Scaling multiplies every component:

$$
\mathbf{a} + \mathbf{b} = \begin{pmatrix} a_x + b_x \\ a_y + b_y \end{pmatrix},
\qquad
c\,\mathbf{a} = \begin{pmatrix} c\,a_x \\ c\,a_y \end{pmatrix}.
$$

With $\mathbf{a} = (3, 1)$ and $\mathbf{b} = (1, 2)$ the sum is $(3 + 1,\ 1 + 2) = (4, 3)$, which is the green arrow in Figure 1. For $\mathbf{u} = (1.5, 0.5)$ the scaled vectors are $2\mathbf{u} = (3, 1)$ and $-\mathbf{u} = (-1.5, -0.5)$.

Space adds a third axis $\hat z$ and a third component, and nothing else changes: $\mathbf{a} = (a_x, a_y, a_z)^T$, where the superscript $T$ (transpose) turns the row into a column. It lets us write columns inside a sentence without wasting vertical space, and this chapter uses it from now on. The program below repeats these sums with NumPy arrays, including one with three components.

<details><summary>Full program: adding and scaling with NumPy</summary>

```python title="arrows.py"
# Vectors as columns of numbers: adding and scaling work component by component.
import numpy as np

a = np.array([3.0, 1.0])
b = np.array([1.0, 2.0])
u = np.array([1.5, 0.5])

def show(name, v):
    print(f"{name:>6} = ({', '.join(f'{x:g}' for x in v)})")

show("a + b", a + b)
show("b + a", b + a)              # head to tail in the other order
show("2u", 2 * u)
show("-u", -u)
show("a/2", 0.5 * a)

# The same rules with three components, written as a column.
p = np.array([[2.0, 1.0, 3.0]]).T  # .T turns the row into a column
q = np.array([[1.0, 0.0, -1.0]]).T
show("p + q", (p + q).ravel())
print("shape of p:", p.shape)
```

```text id="arrows-out"
 a + b = (4, 3)
 b + a = (4, 3)
    2u = (3, 1)
    -u = (-1.5, -0.5)
   a/2 = (1.5, 0.5)
 p + q = (3, 1, 2)
shape of p: (3, 1)
```

</details>

In the program's last line the shape $(3, 1)$ says that `p` is a column: three rows, one column. Notice also that $2\mathbf{u}$ equals $\mathbf{a}$, so $\mathbf{u}$ is $\mathbf{a}$ at half length.

<Quiz id="q1" />

## The dot product and what it measures {#dot-product}

We can add and scale vectors, but we cannot yet ask how long a vector is or how far apart two directions are. One product answers both questions. The **dot product** of two vectors is a single number:

$$
\mathbf{a} \cdot \mathbf{b} = a_x b_x + a_y b_y \qquad (\text{plus } a_z b_z \text{ in space}).
$$

**Length.** Dotting a vector with itself gives $a_x^2 + a_y^2$, and by Pythagoras that is the square of the arrow's length. So we define the **norm**

$$
\|\mathbf{a}\| = \sqrt{\mathbf{a} \cdot \mathbf{a}}.
$$

**Angle.** Draw $\mathbf{a}$ and $\mathbf{b}$ from the same point, with angle $\theta$ between them. The third side of the triangle runs from the tip of $\mathbf{b}$ to the tip of $\mathbf{a}$, and it is the vector $\mathbf{a} - \mathbf{b}$. The cosine rule from school trigonometry gives its length:

$$
\|\mathbf{a} - \mathbf{b}\|^2 = \|\mathbf{a}\|^2 + \|\mathbf{b}\|^2 - 2\,\|\mathbf{a}\|\,\|\mathbf{b}\|\cos\theta .
$$

Now compute the same length from components. Expanding $(a_x - b_x)^2 + (a_y - b_y)^2$ gives the squares of all four components, which are $\|\mathbf{a}\|^2 + \|\mathbf{b}\|^2$, and the cross terms $-2(a_x b_x + a_y b_y)$:

$$
\|\mathbf{a} - \mathbf{b}\|^2 = \|\mathbf{a}\|^2 + \|\mathbf{b}\|^2 - 2\,\mathbf{a} \cdot \mathbf{b} .
$$

Both lines describe the same length, so their last terms agree:

$$
\mathbf{a} \cdot \mathbf{b} = \|\mathbf{a}\|\,\|\mathbf{b}\|\cos\theta .
$$

So one formula serves two purposes: paired with itself, a vector gives its squared length, and paired with another vector it gives the cosine of the angle between them once both lengths are divided out. Three consequences follow at once.

- **Orthogonality.** Two nonzero vectors are perpendicular exactly when their dot product is 0, because $\cos 90^\circ = 0$. For example $(2, 1) \cdot (-1, 2) = -2 + 2 = 0$. Perpendicular vectors are called **orthogonal**.
- **Unit vectors.** A vector of norm 1 is a **unit vector**. Dividing any nonzero vector by its norm gives the unit vector in its direction, $\hat a = \mathbf{a} / \|\mathbf{a}\|$. This step is called normalising.
- **Projection.** For a unit vector $\hat n$, the number $\mathbf{b} \cdot \hat n = \|\mathbf{b}\|\cos\theta$ measures how far $\mathbf{b}$ reaches along the line of $\hat n$, with a sign: it is the length of the shadow of $\mathbf{b}$ on that line, and $(\mathbf{b} \cdot \hat n)\,\hat n$ is that shadow as a vector, the **projection** of $\mathbf{b}$ onto $\hat n$. When the angle is more than $90^\circ$ the cosine is negative and so is the shadow length: $(1, 0) \cdot (-1, 1) = -1$.

Normalising before projecting matters. For a vector $\mathbf{n}$ that is not a unit vector, $\mathbf{b} \cdot \mathbf{n}$ is the shadow length multiplied by $\|\mathbf{n}\|$, so divide by the length first.

Take $\mathbf{a} = (4, 1)$ and $\mathbf{b} = (1.5, 2.5)$. Then

$$
\begin{aligned}
\mathbf{a} \cdot \mathbf{b} &= 4(1.5) + 1(2.5) = 8.5,\\
\|\mathbf{a}\| &= \sqrt{17} \approx 4.123,\\
\|\mathbf{b}\| &= \sqrt{8.5} \approx 2.915,\\
\cos\theta &= \frac{8.5}{4.123 \times 2.915} \approx 0.7071,
\end{aligned}
$$

so $\theta = 45^\circ$. The shadow of $\mathbf{b}$ on $\mathbf{a}$ has length $\|\mathbf{b}\|\cos\theta = 8.5/\sqrt{17} \approx 2.06$, and the projection vector is $\tfrac{8.5}{17}\,\mathbf{a} = (2, 0.5)$.

![Two arrows from one point: a blue a = (4, 1) and an orange b = (1.5, 2.5), with the angle theta between them marked by an arc. A dashed purple side a - b joins the tip of b to the tip of a. A dotted line drops from the tip of b to the line of a and meets it at a right angle. A green bar below a, from the common tail to the foot of the dotted line, is labelled as the shadow of b on a, about 2.06.](figures/dot-product.svg)

*Figure 2. The triangle behind the angle formula, and the projection of b onto the direction of a.*

```python title="angle.py"
# Dot product, length, angle and projection for a = (4, 1) and b = (1.5, 2.5).
import math
import numpy as np

a = np.array([4.0, 1.0])
b = np.array([1.5, 2.5])

dot = a[0] * b[0] + a[1] * b[1]          # the definition, by hand
assert dot == np.dot(a, b)               # NumPy agrees
na, nb = math.sqrt(a @ a), math.sqrt(b @ b)
cos_t = dot / (na * nb)
print(f"a.b = {dot}   |a| = {na:.3f}   |b| = {nb:.3f}")
print(f"cos(theta) = {cos_t:.4f}   theta = {math.degrees(math.acos(cos_t)):.1f} degrees")

# The cosine rule and the component expansion give the same |a - b|^2.
d = a - b
print("|a-b|^2 =", d @ d, "=", na**2 + nb**2 - 2 * dot)

n_hat = a / na                           # unit vector along a
shadow = b @ n_hat                       # signed length of b's shadow on a
p = shadow * n_hat                       # the projection vector
print(f"shadow length = {shadow:.3f}   projection = ({p[0]:g}, {p[1]:g})")

print("(2,1).(-1,2) =", np.dot([2, 1], [-1, 2]))      # perpendicular
print("(1,0).(-1,1) =", np.dot([1, 0], [-1, 1]))      # obtuse: negative
```

```text id="angle-out"
a.b = 8.5   |a| = 4.123   |b| = 2.915
cos(theta) = 0.7071   theta = 45.0 degrees
|a-b|^2 = 8.5 = 8.5
shadow length = 2.062   projection = (2, 0.5)
(2,1).(-1,2) = 0
(1,0).(-1,1) = -1
```

The third line checks the derivation numerically: the side $\mathbf{a} - \mathbf{b} = (2.5, -1.5)$ has squared length $6.25 + 2.25 = 8.5$, and the cosine-rule form gives $17 + 8.5 - 2(8.5) = 8.5$ as well.

<Quiz id="q2" />

## Bases and coordinates {#bases}

Nothing forced us to use horizontal and vertical axes. Any two arrows that are not parallel can play the role of $\hat x$ and $\hat y$, and different problems are easier in different axes. In quantum computing the choice of axes will turn out to mean the choice of what to measure, so it is worth getting the idea straight now.

> [!DEFINITION] Basis and coordinates
> Two vectors $\mathbf{e}_1, \mathbf{e}_2$ form a **basis** of the plane if every vector $\mathbf{v}$ can be written as $\mathbf{v} = v_1\mathbf{e}_1 + v_2\mathbf{e}_2$ in exactly one way. We call $(v_1, v_2)$ the **coordinates** of $\mathbf{v}$ relative to this basis. An **orthonormal** basis is one with $\mathbf{e}_j \cdot \mathbf{e}_k = 1$ when $j = k$ and $0$ when $j \ne k$: unit vectors, mutually perpendicular.

The axes we started with, $\hat x$ and $\hat y$, are the **standard basis**, and in it the coordinates of a vector are just its components. A second orthonormal basis comes from turning both axes anticlockwise by an angle $\varphi$:

$$
\mathbf{e}_1 = \begin{pmatrix} \cos\varphi \\ \sin\varphi \end{pmatrix},
\qquad
\mathbf{e}_2 = \begin{pmatrix} -\sin\varphi \\ \cos\varphi \end{pmatrix}.
$$

Both have length $\sqrt{\cos^2\varphi + \sin^2\varphi} = 1$, and $\mathbf{e}_1 \cdot \mathbf{e}_2 = -\cos\varphi\sin\varphi + \sin\varphi\cos\varphi = 0$, so the basis is orthonormal for every angle.

**Finding coordinates by dot products.** Suppose $\mathbf{v} = v_1\mathbf{e}_1 + v_2\mathbf{e}_2$ and we want $v_1$. Dot both sides with $\mathbf{e}_1$:

$$
\begin{aligned}
\mathbf{e}_1 \cdot \mathbf{v} &= v_1\,(\mathbf{e}_1 \cdot \mathbf{e}_1) + v_2\,(\mathbf{e}_1 \cdot \mathbf{e}_2)\\
&= v_1 \cdot 1 + v_2 \cdot 0 = v_1 .
\end{aligned}
$$

Orthonormality kills the second term, so in any orthonormal basis $v_k = \mathbf{e}_k \cdot \mathbf{v}$. Geometrically, each coordinate is the shadow of $\mathbf{v}$ on one axis. For the rotated basis this gives

$$
\begin{aligned}
v_1 &= \cos\varphi\,v_x + \sin\varphi\,v_y,\\
v_2 &= -\sin\varphi\,v_x + \cos\varphi\,v_y .
\end{aligned}
$$

![The arrow v = (1.2, 2.2) from the origin, with the usual x and y axes and a second pair of dashed axes e1 and e2 turned anticlockwise by phi. Dotted grey lines to the x and y axes mark the components 1.2 and 2.2. Dashed purple lines meet the turned axes at right angles, and green bars along e1 and e2 mark the coordinates v1, about 2.14, and v2, about 1.31.](figures/bases.svg)

*Figure 3. One arrow, two descriptions. With axes turned by 30 degrees the same v has coordinates of about (2.14, 1.31).*

Figure 3 shows $\mathbf{v} = (1.2, 2.2)$ in the standard basis and in the basis turned by $\varphi = 30^\circ$. Its coordinates there are about $(2.14, 1.31)$. The two pairs of numbers look nothing alike, yet the arrow did not move: only its description changed. Both pairs give the same length, $\sqrt{1.2^2 + 2.2^2} = \sqrt{6.28} \approx 2.506$, because length belongs to the arrow and not to the axes.

**A 45-degree example.** At $\varphi = 45^\circ$ the basis is $\mathbf{e}_1 = \tfrac{1}{\sqrt2}(1, 1)^T$ and $\mathbf{e}_2 = \tfrac{1}{\sqrt2}(-1, 1)^T$. The coordinates of $\hat x = (1, 0)^T$ are

$$
v_1 = \mathbf{e}_1 \cdot \hat x = \tfrac{1}{\sqrt2},
\qquad
v_2 = \mathbf{e}_2 \cdot \hat x = -\tfrac{1}{\sqrt2},
$$

so $\hat x = \tfrac{1}{\sqrt2}\mathbf{e}_1 - \tfrac{1}{\sqrt2}\mathbf{e}_2$. Check: $\tfrac12(1, 1) - \tfrac12(-1, 1) = (1, 0)$.

Here is the idea that the rest of the series leans on. The vector $\hat x$ is described by $(1, 0)$ in one basis and by $(\tfrac{1}{\sqrt2}, -\tfrac{1}{\sqrt2})$ in another. Later chapters will read a basis as a choice of measurement, and then this says that a state which gives a definite answer in one measurement is an equal-weight combination of the two basis states of the other measurement, a 50-50 superposition. The pair of bases used there is almost this one; only the sign of the second vector differs.

```python title="basis.py"
# Coordinates of one arrow in the standard basis and in rotated bases.
import math
import numpy as np

def rotated_basis(phi_deg):
    p = math.radians(phi_deg)
    e1 = np.array([math.cos(p), math.sin(p)])
    e2 = np.array([-math.sin(p), math.cos(p)])
    return e1, e2

def coords(v, e1, e2):               # valid only for an orthonormal basis
    return v @ e1, v @ e2

for phi, v in [(45, np.array([1.0, 0.0])), (30, np.array([1.2, 2.2]))]:
    e1, e2 = rotated_basis(phi)
    gram = [[x @ y for y in (e1, e2)] for x in (e1, e2)]
    assert np.allclose(gram, np.eye(2))          # orthonormal
    v1, v2 = coords(v, e1, e2)
    assert np.allclose(v1 * e1 + v2 * e2, v)     # rebuilds the same arrow
    print(f"phi = {phi}: v = ({v[0]:g}, {v[1]:g}) has coordinates "
          f"({v1:.4f}, {v2:.4f}), length {math.hypot(v1, v2):.4f}")

# A basis that is not orthonormal: dot products give wrong coordinates.
f1, f2 = np.array([1.0, 0.0]), np.array([1.0, 1.0])
v = np.array([3.0, 2.0])
c1, c2 = np.linalg.solve(np.column_stack([f1, f2]), v)
print(f"true coordinates ({c1:g}, {c2:g}), dot products ({v @ f1:g}, {v @ f2:g})")
```

```text id="basis-out"
phi = 45: v = (1, 0) has coordinates (0.7071, -0.7071), length 1.0000
phi = 30: v = (1.2, 2.2) has coordinates (2.1392, 1.3053), length 2.5060
true coordinates (1, 2), dot products (3, 5)
```

The last line is a warning. The vectors $(1, 0)$ and $(1, 1)$ form a basis, and $(3, 2) = 1\cdot(1, 0) + 2\cdot(1, 1)$, so its coordinates are $(1, 2)$. The dot products are $3$ and $5$. The shortcut $v_k = \mathbf{e}_k \cdot \mathbf{v}$ needs an orthonormal basis, because only then does the dot product with one basis vector remove all the others.

<Quiz id="q3" />

## More dimensions, and complex components {#complex}

**Any number of real components.** The space $\mathbb{R}^n$ holds columns of $n$ real numbers. Above three components there is no picture, but every formula carries over unchanged: $\mathbf{a} \cdot \mathbf{b} = \sum_k a_k b_k$, $\|\mathbf{a}\| = \sqrt{\mathbf{a} \cdot \mathbf{a}}$, an orthonormal basis is $n$ mutually orthogonal unit vectors, and $v_k = \mathbf{e}_k \cdot \mathbf{v}$ still finds coordinates. For instance $(1, 1, 1, 1)$ and $(1, -1, 1, -1)$ are orthogonal in $\mathbb{R}^4$, and each has norm $\sqrt4 = 2$. Quantum computing needs many dimensions: $m$ qubits are described in $n = 2^m$ dimensions, so three qubits already need 8, a fact a later chapter derives.

**Complex components.** The space $\mathbb{C}^n$ holds columns of $n$ complex numbers, added and scaled component by component, with complex scale factors allowed. The plain dot product now fails. For the one-component vector $a = i$ it gives $a \cdot a = i^2 = -1$, a negative squared length. For $(1, i)^T$ it gives $1 + i^2 = 0$, so a vector that is plainly not zero would have length zero.

The repair uses the fact from the previous chapter that $|z|^2 = z^* z$ is real and never negative. Conjugating one factor in each product gives a squared length of $\sum_k |a_k|^2$, which is positive for every nonzero vector. For $(1, i)^T$ it is $1\cdot 1 + (-i)(i) = 1 + 1 = 2$.

> [!DEFINITION] Inner product on $\mathbb{C}^n$
> $$
> \langle a, b\rangle = \sum_{k} a_k^*\, b_k .
> $$
> The first argument is conjugated. $\mathbb{C}^n$ with this inner product is the setting for every quantum state in this series.

Three properties do most of the work.

1. **Positive length.** $\langle a, a\rangle = \|a\|^2 \ge 0$, with equality only for the zero vector. For real vectors the conjugates do nothing and the inner product is the old dot product.
2. **Conjugate symmetry.** $\langle a, b\rangle^* = \langle b, a\rangle$. Swapping the arguments conjugates the result, so order matters.
3. **Linearity in the second argument, conjugate-linearity in the first.** $\langle a, c\,b + d\,u\rangle = c\langle a, b\rangle + d\langle a, u\rangle$, but $\langle c\,a, b\rangle = c^*\langle a, b\rangle$.

A small example shows all three. Let $a = (1 + i, 2)^T$, $b = (3, -i)^T$ and $c = 2i$. Then $\langle a, b\rangle = (1 - i)\cdot 3 + 2\cdot(-i) = 3 - 5i$, while $\langle b, a\rangle = 3 + 5i$, its conjugate. Pulling $c$ out of the second slot gives $\langle a, cb\rangle = 2i(3 - 5i) = 10 + 6i$, but out of the first slot it must be conjugated: $\langle ca, b\rangle = -2i(3 - 5i) = -10 - 6i$.

For two different complex vectors the result is usually a complex number. Only $\langle a, a\rangle$ is guaranteed to be real. This series follows the physicists' convention of conjugating the first slot; many mathematics texts conjugate the second instead, so check which one a source uses before copying a formula.

An orthonormal basis of $\mathbb{C}^n$ is a set of $n$ vectors with $\langle e_j, e_k\rangle = 1$ when $j = k$ and $0$ otherwise. Coordinates are found as before, $v_k = \langle e_k, v\rangle$, and the derivation needs linearity in the second slot, which is why the basis vector goes first. A space of this kind is called a **Hilbert space**. The term usually refers to infinite-dimensional spaces, such as the space of wavefunctions, but a machine with a set number of qubits needs only $\mathbb{C}^n$.

> [!WARNING]
> For real vectors $\mathbf{a} \cdot \mathbf{b}$ divided by the lengths is the cosine of an angle. For complex vectors $\langle a, b\rangle$ is complex and there is no single angle behind it. What survives is its modulus: for unit vectors, $|\langle a, b\rangle|$ lies between 0 and 1, equals 0 exactly when they are orthogonal, and equals 1 exactly when $b$ is $a$ multiplied by a phase $e^{i\theta}$. This phase has no analogue in real geometry, and it is what produces interference later in the series.

The program below recomputes every number in this section and compares the hand-written inner product with NumPy's `np.vdot`, which also conjugates its first argument.

<details><summary>Full program: the complex inner product and its rules</summary>

```python title="inner.py"
# The complex inner product <a, b> = sum of conj(a_k) * b_k, checked against NumPy.
import numpy as np

def inner(a, b):
    return sum(x.conjugate() * y for x, y in zip(a, b))

def fmt(z):                                   # 3-5i style, no negative zeros
    z = complex(z)
    return f"{z.real + 0.0:g}{z.imag + 0.0:+g}i"

v = np.array([1, 1j])
print("naive v.v   =", fmt(np.sum(v * v)), "  <v, v> =", fmt(inner(v, v)))

a = np.array([1 + 1j, 2])
b = np.array([3, -1j])
c = 2j
assert np.isclose(inner(a, b), np.vdot(a, b))  # vdot conjugates its first input
print("<a, b>      =", fmt(inner(a, b)))
print("<b, a>      =", fmt(inner(b, a)))
print("<c a, b>    =", fmt(inner(c * a, b)))
print("<a, c b>    =", fmt(inner(a, c * b)))
print("<a, a>      =", fmt(inner(a, a)))

u = v / np.sqrt(2)                             # a unit vector
w = 1j * u                                     # the same unit vector times a phase
print("<u, w>      =", fmt(inner(u, w)), f"  modulus {abs(inner(u, w)):.4f}")
```

```text id="inner-out"
naive v.v   = 0+0i   <v, v> = 2+0i
<a, b>      = 3-5i
<b, a>      = 3+5i
<c a, b>    = -10-6i
<a, c b>    = 10+6i
<a, a>      = 6+0i
<u, w>      = 0+1i   modulus 1.0000
```

</details>

Its last line shows the warning at work. The unit vectors $u$ and $w = iu$ differ only by the phase $i$, their inner product is $i$, which is not a cosine of anything, and its modulus is exactly 1.

<Quiz id="q4" />

## Dirac notation {#dirac}

Dirac's notation adds no new mathematics. It is a way of writing the columns, rows and inner products we already have so that the conjugation looks after itself.

> [!DEFINITION] Kets, bras and brackets
> - A **ket** $|\psi\rangle$ is a column vector in $\mathbb{C}^n$ with components $\psi_k$.
> - The **bra** $\langle\psi|$ is its conjugate transpose: the row whose entries are $\psi_k^*$.
> - The **bracket** $\langle\phi|\psi\rangle$ is the row $\langle\phi|$ times the column $|\psi\rangle$, which is $\sum_k \phi_k^*\psi_k = \langle\phi, \psi\rangle$.

The conjugation that the inner product needs is carried by the bra symbol: whenever a vector appears on the left in a bracket, its entries are conjugated. The label inside a ket is any name you like. $|\psi\rangle$, $|0\rangle$, $|\text{cat}\rangle$ and $|{\uparrow}\rangle$ are all just names for vectors. In particular $|0\rangle$ is a named, nonzero vector; the zero vector is written as a plain $0$.

Two rules from the previous section take a Dirac form.

- Swapping a bracket conjugates it: $\langle\phi|\psi\rangle^* = \langle\psi|\phi\rangle$.
- If $|\chi\rangle = c\,|\psi\rangle$, then $\langle\chi| = c^*\langle\psi|$. Forgetting this conjugate is a common slip.

**The computational basis.** In $\mathbb{C}^2$ we name the two standard basis vectors

$$
|0\rangle = \begin{pmatrix} 1 \\ 0 \end{pmatrix},
\qquad
|1\rangle = \begin{pmatrix} 0 \\ 1 \end{pmatrix}.
$$

They are $\hat x$ and $\hat y$ under new names, and they are orthonormal: $\langle 0|0\rangle = \langle 1|1\rangle = 1$ and $\langle 0|1\rangle = 0$. Every vector of $\mathbb{C}^2$ is a combination

$$
|\psi\rangle = \alpha|0\rangle + \beta|1\rangle = \begin{pmatrix} \alpha \\ \beta \end{pmatrix},
\qquad \alpha, \beta \in \mathbb{C},
$$

with bra $\langle\psi| = (\alpha^*, \beta^*)$ and squared length $\langle\psi|\psi\rangle = |\alpha|^2 + |\beta|^2$. For $\alpha = 3/5$ and $\beta = 4i/5$ that is $9/25 + 16/25 = 1$, a unit vector.

**Brackets in $\mathbb{C}^2$.** Let $|\psi\rangle = (1, i)^T$ and $|\phi\rangle = (2, 1)^T$. Their bras are $\langle\psi| = (1, -i)$ and $\langle\phi| = (2, 1)$. Then

$$
\begin{aligned}
\langle\psi|\psi\rangle &= 1\cdot 1 + (-i)(i) = 2,\\
\langle\phi|\psi\rangle &= 2\cdot 1 + 1\cdot i = 2 + i,\\
\langle\psi|\phi\rangle &= 1\cdot 2 + (-i)\cdot 1 = 2 - i .
\end{aligned}
$$

The last two are conjugates, as the swap rule says, and neither is real. Since $\|\psi\| = \sqrt2$, the unit vector in the direction of $|\psi\rangle$ is $\tfrac{1}{\sqrt2}(1, i)^T$.

```python title="brackets.py"
# Kets are columns, bras are conjugate-transposed rows, a bracket is row times column.
import numpy as np

def ket(*entries):
    return np.array(entries, dtype=complex).reshape(-1, 1)

def bra(k):
    return k.conj().T

def fmt(z):
    z = complex(np.asarray(z).item())
    return f"{z.real + 0.0:g}{z.imag + 0.0:+g}i"

psi, phi = ket(1, 1j), ket(2, 1)
print("<psi| = (" + ", ".join(fmt(x) for x in bra(psi).ravel()) + ")")
print("<psi|psi> =", fmt(bra(psi) @ psi))
print("<phi|psi> =", fmt(bra(phi) @ psi), "  <psi|phi> =", fmt(bra(psi) @ phi))

chi = 1j * psi                                 # |chi> = i|psi>
assert np.allclose(bra(chi), -1j * bra(psi))   # <chi| = (-i)<psi|
print("<chi| = (" + ", ".join(fmt(x) for x in bra(chi).ravel()) + ")")

q = ket(3 / 5, 4j / 5)                         # alpha|0> + beta|1>
print(f"<q|q> = |alpha|^2 + |beta|^2 = {(bra(q) @ q).real.item():.4f}")
print(f"norm of |psi>/sqrt(2): {np.linalg.norm(psi / np.sqrt(2)):.4f}")
```

```text id="brackets-out"
<psi| = (1+0i, 0-1i)
<psi|psi> = 2+0i
<phi|psi> = 2+1i   <psi|phi> = 2-1i
<chi| = (0-1i, -1+0i)
<q|q> = |alpha|^2 + |beta|^2 = 1.0000
norm of |psi>/sqrt(2): 1.0000
```

The fourth line is the scalar rule in action. For $|\chi\rangle = i|\psi\rangle = (i, -1)^T$ the bra is $(-i, -1)$, which is $-i$ times $\langle\psi| = (1, -i)$, and the assertion above it confirms that the factor came out conjugated.

<Quiz id="q5" />

## A second basis, expansion and completeness {#second-basis}

### The Hadamard basis {#hadamard}

The second basis that quantum computing uses constantly is

$$
\begin{aligned}
|+\rangle &= \frac{1}{\sqrt2}\big(|0\rangle + |1\rangle\big) = \frac{1}{\sqrt2}\begin{pmatrix} 1 \\ 1 \end{pmatrix},\\
|-\rangle &= \frac{1}{\sqrt2}\big(|0\rangle - |1\rangle\big) = \frac{1}{\sqrt2}\begin{pmatrix} 1 \\ -1 \end{pmatrix}.
\end{aligned}
$$

It is called the Hadamard basis. Its axes are the computational axes turned by $45^\circ$, with one difference from the rotated basis of the [bases section](#bases): the second vector there was $\tfrac{1}{\sqrt2}(-1, 1)^T$, and $|-\rangle$ is its negative. The basis is orthonormal:

$$
\begin{aligned}
\langle +|+\rangle &= \tfrac12(1 + 1) = 1,\\
\langle -|-\rangle &= \tfrac12(1 + 1) = 1,\\
\langle +|-\rangle &= \tfrac12(1 - 1) = 0 .
\end{aligned}
$$

![A unit circle with blue arrows |0> pointing right and |1> pointing up, and orange arrows |+> and |-> at 45 degrees above and below the horizontal. Dashed lines from the tip of |0> meet the |+> and |-> directions at right angles, and green bars beside |+> and |-> mark the two shadows, each of length 1 over root 2, about 0.707.](figures/two-bases.svg)

*Figure 4. The computational and Hadamard bases. The vector |0> sits at 45 degrees to both |+> and |->, so its two shadows are equal.*

Figure 4 shows why $|0\rangle$ has equal coordinates in the Hadamard basis: it makes the same $45^\circ$ angle with $|+\rangle$ and with $|-\rangle$, and each shadow has length $\cos 45^\circ = 1/\sqrt2$.

### Expanding in any orthonormal basis {#expansion}

The coordinate rule of the bases section, written in Dirac notation, is the most used formula in the subject. Let $|e_1\rangle, \dots, |e_n\rangle$ be an orthonormal basis of $\mathbb{C}^n$. The **Kronecker delta** $\delta_{jk}$ is 1 when $j = k$ and 0 otherwise, so orthonormality reads $\langle e_j|e_k\rangle = \delta_{jk}$. Write $|\psi\rangle = \sum_k c_k|e_k\rangle$ and apply the bra $\langle e_j|$ to both sides:

$$
\langle e_j|\psi\rangle = \sum_k c_k\,\langle e_j|e_k\rangle = \sum_k c_k\,\delta_{jk} = c_j .
$$

Every term but one vanishes, so the coefficients are forced and

$$
|\psi\rangle = \sum_{k} \langle e_k|\psi\rangle\,|e_k\rangle .
$$

We take from linear algebra, without proof, the fact that $n$ orthonormal vectors in $\mathbb{C}^n$ can build every vector; what the calculation adds is that the coefficients can only be these.

For $|0\rangle$ in the Hadamard basis, $\langle +|0\rangle = \tfrac{1}{\sqrt2}(1\cdot 1 + 1\cdot 0) = \tfrac{1}{\sqrt2}$ and $\langle -|0\rangle = \tfrac{1}{\sqrt2}(1\cdot 1 + (-1)\cdot 0) = \tfrac{1}{\sqrt2}$, so

$$
|0\rangle = \tfrac{1}{\sqrt2}|+\rangle + \tfrac{1}{\sqrt2}|-\rangle .
$$

Check: $\tfrac12\big(|0\rangle + |1\rangle + |0\rangle - |1\rangle\big) = |0\rangle$.

### Outer products and projectors {#outer}

A bra times a ket, $\langle\phi|\psi\rangle$, is a row times a column and gives a number. The other order, a ket times a bra, is a column times a row and gives a matrix. This is the **outer product**

$$
\big(|\phi\rangle\langle\psi|\big)_{jk} = \phi_j\,\psi_k^* ,
$$

an $n \times n$ matrix. For $|\phi\rangle = (2, 1)^T$ and $|\psi\rangle = (1, i)^T$,

$$
|\phi\rangle\langle\psi| = \begin{pmatrix} 2 \\ 1 \end{pmatrix}\begin{pmatrix} 1 & -i \end{pmatrix} = \begin{pmatrix} 2 & -2i \\ 1 & -i \end{pmatrix}.
$$

Acting on a third vector, the outer product can be regrouped, because matrix multiplication is associative:

$$
\big(|\phi\rangle\langle\psi|\big)|\chi\rangle = |\phi\rangle\,\langle\psi|\chi\rangle .
$$

Read the right side as a number, the bracket $\langle\psi|\chi\rangle$, multiplying the vector $|\phi\rangle$. With $|\chi\rangle = |1\rangle$ the bracket is $-i$, so the result is $-i(2, 1)^T = (-2i, -i)^T$, the second column of the matrix.

The outer product of a unit vector with itself is a **projector**. In $\mathbb{C}^2$,

$$
|0\rangle\langle 0| = \begin{pmatrix} 1 & 0 \\ 0 & 0 \end{pmatrix},
\qquad
|1\rangle\langle 1| = \begin{pmatrix} 0 & 0 \\ 0 & 1 \end{pmatrix}.
$$

Applied to $|\psi\rangle = \alpha|0\rangle + \beta|1\rangle$, the first gives $(\alpha, 0)^T = \alpha|0\rangle = |0\rangle\langle 0|\psi\rangle$. It keeps the part of $|\psi\rangle$ along $|0\rangle$ and throws the rest away, which is the projection of the dot-product section in new clothes. The Hadamard projectors are

$$
\begin{aligned}
|+\rangle\langle +| &= \frac12\begin{pmatrix} 1 & 1 \\ 1 & 1 \end{pmatrix},\\
|-\rangle\langle -| &= \frac12\begin{pmatrix} 1 & -1 \\ -1 & 1 \end{pmatrix}.
\end{aligned}
$$

The program below builds the outer product and the projector of this section and applies them to vectors.

<details><summary>Full program: outer products and a projector</summary>

```python title="outer.py"
# Outer products |phi><psi| are matrices; projectors keep one part of a vector.
import numpy as np

def ket(*entries):
    return np.array(entries, dtype=complex).reshape(-1, 1)

def bra(k):
    return k.conj().T

def show(name, m):                             # one row per line, a+bi entries
    for j, row in enumerate(m):
        cells = "  ".join(f"{z.real + 0.0:>4g}{z.imag + 0.0:+g}i" for z in row)
        print(f"{name if j == 0 else '':>11}  [ {cells} ]")

phi, psi, chi = ket(2, 1), ket(1, 1j), ket(0, 1)
M = phi @ bra(psi)                             # entry (j, k) is phi_j * conj(psi_k)
show("|phi><psi|", M)
assert np.allclose(M @ chi, phi * (bra(psi) @ chi))   # (|phi><psi|)|chi> = |phi><psi|chi>
show("... |chi>", M @ chi)

P0 = ket(1, 0) @ bra(ket(1, 0))                # the projector |0><0|
q = ket(0.6, 0.8j)                             # 0.6|0> + 0.8i|1>
show("|0><0|", P0)
show("|0><0| q", P0 @ q)
print("bra times ket:", (bra(q) @ q).shape, "  ket times bra:", (q @ bra(q)).shape)
```

```text id="outer-out"
 |phi><psi|  [    2+0i     0-2i ]
             [    1+0i     0-1i ]
  ... |chi>  [    0-2i ]
             [    0-1i ]
     |0><0|  [    1+0i     0+0i ]
             [    0+0i     0+0i ]
   |0><0| q  [  0.6+0i ]
             [    0+0i ]
bra times ket: (1, 1)   ket times bra: (2, 2)
```

</details>

Its last line is the order rule in one glance: bra times ket is a 1-by-1 array, a number, and ket times bra is a 2-by-2 matrix.

### The completeness relation {#completeness}

Add the two computational projectors and you get the identity matrix $I$. Add the two Hadamard projectors and you get

$$
|+\rangle\langle +| + |-\rangle\langle -| = \frac12\begin{pmatrix} 2 & 0 \\ 0 & 2 \end{pmatrix} = I
$$

as well. This is no coincidence.

> [!THEOREM] Completeness
> For every orthonormal basis $|e_1\rangle, \dots, |e_n\rangle$ of $\mathbb{C}^n$,
> $$
> \sum_{k=1}^{n} |e_k\rangle\langle e_k| = I .
> $$

> [!PROOF]
> Apply the left side to an arbitrary $|\psi\rangle$ and regroup each term as in the outer-product rule:
> $$
> \begin{aligned}
> \Big(\sum_k |e_k\rangle\langle e_k|\Big)|\psi\rangle &= \sum_k |e_k\rangle\,\langle e_k|\psi\rangle\\
> &= |\psi\rangle ,
> \end{aligned}
> $$
> where the last step is the expansion formula. A matrix that returns every vector unchanged is the identity.

In words: project a vector onto every axis of an orthonormal basis, add the pieces, and you get the whole vector back. The practical use is that you may insert $I = \sum_k |e_k\rangle\langle e_k|$ anywhere in a calculation, in whichever basis makes the next step easy. A later chapter will read each projector $|e_k\rangle\langle e_k|$ as the measurement outcome $k$, and completeness will say that the outcome probabilities sum to 1.

```python title="complete.py"
# The Hadamard basis, expansion in a basis, and the completeness relation.
import numpy as np

s = 1 / np.sqrt(2)
plus, minus = np.array([s, s]), np.array([s, -s])
pairs = [("<+|+>", plus, plus), ("<-|->", minus, minus), ("<+|->", plus, minus)]
print("   ".join(f"{n} = {round(np.vdot(x, y).real, 12) + 0.0:.4f}" for n, x, y in pairs))

def expand(v, basis):                          # the coefficients <e_k|v>
    return [np.vdot(e, v) for e in basis]

zero = np.array([1, 0])
c = expand(zero, [plus, minus])
print("|0> =", " + ".join(f"{x.real:.4f}|{n}>" for x, n in zip(c, "+-")))
assert np.allclose(c[0] * plus + c[1] * minus, zero)

def complete(basis):                           # is the sum of |e_k><e_k| the identity?
    total = sum(np.outer(e, e.conj()) for e in basis)
    return np.allclose(total, np.eye(len(basis)), atol=1e-12)

w = np.exp(2j * np.pi / 3)                     # a basis of C^3 built from phases
fourier = [np.array([1, w**k, w**(2 * k)]) / np.sqrt(3) for k in range(3)]
for name, basis in [("0/1", np.eye(2)), ("+/-", [plus, minus]), ("Fourier", fourier)]:
    print(f"{name:>7} basis: sum of |e_k><e_k| equals I: {complete(basis)}")
```

```text id="complete-out"
<+|+> = 1.0000   <-|-> = 1.0000   <+|-> = 0.0000
|0> = 0.7071|+> + 0.7071|->
    0/1 basis: sum of |e_k><e_k| equals I: True
    +/- basis: sum of |e_k><e_k| equals I: True
Fourier basis: sum of |e_k><e_k| equals I: True
```

The third basis is a test of the theorem on vectors with genuinely complex entries. Its three vectors are $\tfrac{1}{\sqrt3}(1, \omega^k, \omega^{2k})^T$ for $k = 0, 1, 2$, where $\omega = e^{2\pi i/3}$ is a complex number with $\omega^3 = 1$, and their projectors also add up to $I$.

<Quiz id="q6" />

### Reading kets in papers {#papers}

Research papers use this notation without comment, so here is how to unpack the common forms.

- $|\psi\rangle \in \mathbb{C}^{2^n}$ means a column of $2^n$ complex numbers: the state of $n$ qubits.
- $\{|x\rangle\}_{x \in \{0,1\}^n}$ is the computational basis of that space. The label $x$ is a string of $n$ bits, and $|x\rangle$ is the column with a single 1 in the position numbered by $x$ in binary and 0 everywhere else, so there are $2^n$ such columns.
- $\langle\psi|A|\psi\rangle$, with $A$ a matrix, is a number: apply $A$ to $|\psi\rangle$, then take the bracket of the result with $\langle\psi|$. The [next chapter](/matrices-as-transformations) is about such matrices.
- $\sum_x |x\rangle\langle x| = I$ is completeness in the computational basis, inserted to expand a state bit string by bit string.

<Quiz id="q7" />

## A last exercise {#exercise}

The unit vector $|\psi\rangle = \tfrac35|0\rangle + \tfrac{4i}{5}|1\rangle$ appeared in the Dirac section. Find its coordinates in the Hadamard basis, check that the squared moduli of the two coordinates add up to 1, and explain from completeness why they had to.

> [!SOLUTION] Show solution
> 1. By the expansion formula the coordinates are the brackets with the basis bras. With $\langle +| = \tfrac{1}{\sqrt2}(1, 1)$ and $\langle -| = \tfrac{1}{\sqrt2}(1, -1)$,
>    $$
>    \begin{aligned}
>    \langle +|\psi\rangle &= \tfrac{1}{\sqrt2}\big(\tfrac35 + \tfrac{4i}{5}\big),\\
>    \langle -|\psi\rangle &= \tfrac{1}{\sqrt2}\big(\tfrac35 - \tfrac{4i}{5}\big).
>    \end{aligned}
>    $$
> 2. Both brackets inside have modulus $\sqrt{9/25 + 16/25} = 1$, so each coordinate has squared modulus $\tfrac12 \cdot 1 = \tfrac12$, and the two add up to 1.
> 3. Completeness gives $\langle\psi|\psi\rangle = \langle\psi|\big(|+\rangle\langle +| + |-\rangle\langle -|\big)|\psi\rangle = |\langle +|\psi\rangle|^2 + |\langle -|\psi\rangle|^2$, and the left side is 1 because $|\psi\rangle$ is a unit vector. Any orthonormal basis gives the same total.
> 4. The equal split is worth noticing. In the computational basis the squared moduli are $\tfrac{9}{25}$ and $\tfrac{16}{25}$, and in the Hadamard basis they are equal. The same vector looks unbalanced in one basis and balanced in another, which is the bases section's lesson again with complex numbers.

The vectors in this chapter have stood still while we changed the axes under them. The next chapter, [matrices as transformations](/matrices-as-transformations), moves the vectors themselves: rotations, reflections and the matrices that preserve length, which are exactly the operations a quantum computer is allowed to perform.

## Sources {#sources}

- P. A. M. Dirac, "A new notation for quantum mechanics", *Mathematical Proceedings of the Cambridge Philosophical Society* 35(3), 1939, pages 416-418.
- M. A. Nielsen and I. L. Chuang, *Quantum Computation and Quantum Information*, 10th anniversary edition, Cambridge University Press, 2010, chapter 2 (linear algebra and Dirac notation, with the inner product conjugate-linear in its first argument).
