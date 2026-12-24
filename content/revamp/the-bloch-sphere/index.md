---
title: "The Qubit and the Bloch Sphere"
slug: "the-bloch-sphere"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why every state of one qubit is a point on a sphere: two angles, a vector of Pauli expectation values, quantum gates as rotations, the three-rotation decomposition, measurement along any axis, and mixed states inside the ball."
tags: [quantum-computing, qubit, bloch-sphere, pauli-matrices, rotations, density-matrix, measurement]
series: "quantum-computing"
series_order: 15
teaches: [qc-bloch-sphere, qc-bloch-vector, qc-gates-as-rotations, qc-euler-decomposition, qc-axis-measurement, qc-bloch-ball]
mentions: [qc-global-phase, qc-pauli-matrices, qc-density-matrix, qc-spinor-sign]
prerequisites: [postulates-of-quantum-mechanics, stern-gerlach-and-the-qubit, matrices-as-transformations]
merged_from: []
---

The state of one qubit is described by two complex numbers, which makes four real numbers in all. Even so, one picture holds every state a single qubit can be in: a point on the surface of an ordinary ball. On that ball, the operations of a quantum computer turn into rotations, a measurement asks how high the point sits along an axis, and noise pulls the point inward toward the centre. This chapter builds the picture from the amplitudes, checks each step with a few lines of NumPy, and then uses it to follow a circuit of three quantum gates in two ways.

**Prerequisites:** states, global phase and measurement from the chapter on the postulates of quantum mechanics, spin directions from the Stern-Gerlach chapter, Hermitian and unitary matrices from the chapter on matrices as transformations, and expectation values from the chapter on the Born rule.

## Two angles describe a qubit {#two-angles}

Before drawing anything, count how many numbers a qubit state really needs. A state is

$$
\ket{\psi} = \alpha\ket{0} + \beta\ket{1}, \qquad \alpha, \beta \in \mathbb{C}.
$$

Each complex amplitude has a real part and an imaginary part, so the pair holds four real numbers. Two of them carry no physics.

Normalisation removes the first. The probabilities of the outcomes add up to one, so $|\alpha|^2 + |\beta|^2 = 1$. That is a single real equation, and it leaves three free numbers.

The global phase removes the second. Write each amplitude in polar form, $\alpha = |\alpha|e^{ia}$ and $\beta = |\beta|e^{ib}$. Multiplying the whole vector by one phase factor changes no measurement probability whatsoever, which is why the postulates treat $\ket{\psi}$ and $e^{i\chi}\ket{\psi}$ as the same state. Choose the factor $e^{-ia}$:

$$
e^{-ia}\ket{\psi} = |\alpha|\,\ket{0} + |\beta|\,e^{i(b-a)}\ket{1}.
$$

The first amplitude is now a real number that is zero or positive, and of the two phases only their difference survives. This difference is the **relative phase** $\varphi = b - a$, taken in the range $0 \le \varphi < 2\pi$.

Two numbers remain: the pair of moduli, tied together by $|\alpha|^2 + |\beta|^2 = 1$, and $\varphi$. Two numbers that are zero or positive and whose squares add to one are the cosine and sine of an angle between 0 and $\pi/2$. We call that angle $\theta/2$, so that $\theta$ itself runs from 0 to $\pi$.

> [!DEFINITION] Bloch form of a qubit state
> Up to a global phase, each state of a single qubit equals
>
> $$
> \ket{\psi} = \cos\tfrac{\theta}{2}\,\ket{0} + e^{i\varphi}\sin\tfrac{\theta}{2}\,\ket{1}
> $$
>
> for an angle $0 \le \theta \le \pi$ and a phase $0 \le \varphi < 2\pi$.

The half angle looks odd at first, and the reason for it is the range. With $\cos\theta$ and $\sin\theta$ in the amplitudes, $\theta$ would only need a quarter turn, from 0 to $\pi/2$. Halving it stretches the range to 0 to $\pi$, which is exactly the range of the polar angle on a sphere, measured down from the north pole. The relative phase runs once around, like a longitude. So the pair $(\theta, \varphi)$ names a point on a sphere. The next section shows that this sphere is more than a coincidence of ranges.

**An example.** Take $\alpha = 0.6i$ and $\beta = -0.8$. The squares of the moduli are 0.36 and 0.64, which add to 1. The phase of $\alpha$ is $a = \pi/2$, since $0.6i$ points straight up the imaginary axis, and the phase of $\beta$ is $b = \pi$. Multiplying by $e^{-i\pi/2} = -i$ gives the same state as

$$
0.6\,\ket{0} + 0.8i\,\ket{1},
$$

so $\varphi = \pi/2$. From $\cos(\theta/2) = 0.6$ and $\sin(\theta/2) = 0.8$ we get $\theta/2 = 53.13°$ and $\theta = 106.26°$. The state sits a little below the equator, a quarter turn around from the $x$ direction. We will call it $\ket{\psi}$ and use it as a running example.

A few special states fix the landmarks.

- $\theta = 0$ gives $\ket{0}$, at the north pole.
- $\theta = \pi$ gives $e^{i\varphi}\ket{1}$, which equals $\ket{1}$ up to a global phase for every $\varphi$. This is the south pole.
- $\theta = \pi/2$ puts the state on the equator, with amplitudes of equal size. Then $\varphi = 0$ gives $\ket{+} = (\ket{0} + \ket{1})/\sqrt{2}$ and $\varphi = \pi$ gives $\ket{-} = (\ket{0} - \ket{1})/\sqrt{2}$. The choices $\varphi = \pi/2$ and $\varphi = 3\pi/2$ give $(\ket{0} \pm i\ket{1})/\sqrt{2}$, which we call $\ket{+y}$ and $\ket{-y}$.

> [!WARNING]
> At the two poles $\varphi$ has no meaning. Every value of it describes the same state, just as the North Pole has no particular longitude. A program that computes $\varphi$ from amplitudes still prints some number there, usually 0, and that number should be ignored.

<Quiz id="q1" />

## The Bloch vector holds three expectation values {#bloch-vector}

Matching ranges suggest a sphere, but they do not say that the sphere means anything physical. It does: the three coordinates of the point are the average results of three measurements.

> [!DEFINITION] Pauli matrices and expectation values
> The Pauli matrices are
>
> $$
> \begin{gathered}
> X = \begin{pmatrix} 0 & 1\\ 1 & 0 \end{pmatrix},\quad
> Y = \begin{pmatrix} 0 & -i\\ i & 0 \end{pmatrix},\\
> Z = \begin{pmatrix} 1 & 0\\ 0 & -1 \end{pmatrix}.
> \end{gathered}
> $$
>
> Each squares to the identity $I$ and has eigenvalues $+1$ and $-1$. The expectation value of a Hermitian matrix $A$ in the state $\ket{\psi}$ is $\langle A \rangle = \bra{\psi}A\ket{\psi}$, the average outcome when $A$ is measured on many copies of $\ket{\psi}$.

Compute the three averages for $\ket{\psi} = \alpha\ket{0} + \beta\ket{1}$.

- $Z$ leaves $\ket{0}$ alone and flips the sign of $\ket{1}$, so $\langle Z \rangle = |\alpha|^2 - |\beta|^2$.
- $X$ swaps the two amplitudes, so $\langle X \rangle = \alpha^*\beta + \beta^*\alpha = 2\,\mathrm{Re}(\alpha^*\beta)$.
- $Y$ sends the amplitudes to $(-i\beta, i\alpha)$, so $\langle Y \rangle = -i\alpha^*\beta + i\beta^*\alpha = 2\,\mathrm{Im}(\alpha^*\beta)$.

In Bloch form, $|\alpha|^2 - |\beta|^2 = \cos^2\frac{\theta}{2} - \sin^2\frac{\theta}{2} = \cos\theta$. The product of the amplitudes is

$$
\alpha^*\beta = \cos\tfrac{\theta}{2}\sin\tfrac{\theta}{2}\,e^{i\varphi} = \tfrac{1}{2}\sin\theta\, e^{i\varphi},
$$

using $2\sin u\cos u = \sin 2u$. Its real and imaginary parts give $\langle X \rangle = \sin\theta\cos\varphi$ and $\langle Y \rangle = \sin\theta\sin\varphi$.

> [!DEFINITION] Bloch vector and Bloch sphere
> The Bloch vector of a state is
>
> $$
> \begin{aligned}
> \mathbf{r} &= (\langle X\rangle, \langle Y\rangle, \langle Z\rangle)\\
> &= (\sin\theta\cos\varphi,\ \sin\theta\sin\varphi,\ \cos\theta).
> \end{aligned}
> $$
>
> The Bloch sphere is the set of Bloch vectors of all pure states.

The second line is the familiar formula for a point on a sphere with polar angle $\theta$ and azimuth $\varphi$. Its length is 1, since $\sin^2\theta(\cos^2\varphi + \sin^2\varphi) + \cos^2\theta = 1$, so every pure state lands on the surface.

The direction has a physical meaning, which the Stern-Gerlach experiment supplies. A magnet whose field gradient points along a unit vector $\mathbf{n}$ splits spins into up and down along $\mathbf{n}$. The state that always comes out up, $\ket{+\mathbf{n}}$, has Bloch vector $\mathbf{n}$. So the Bloch vector points the way the spin points, on average, and the angles $\theta$ and $\varphi$ give the direction of that average spin. With $\theta$ measured from $+z$ and $\varphi$ measured from $+x$, the six special states sit at the ends of the three axes, as Figure 1 shows.

![A sphere with axes x (toward the viewer, lower left), y (right) and z (up). The six axis ends are marked: |0⟩ at the top, |1⟩ at the bottom, |+⟩ at +x, |−⟩ at −x, |+y⟩ at +y and |−y⟩ at −y. A blue arrow from the centre to a point |ψ⟩ on the surface makes the polar angle θ with the z axis; a dashed line drops from its tip to the equatorial plane, where the azimuth φ is measured from the x axis.](figures/bloch-sphere.svg)

*Figure 1. The Bloch sphere. The polar angle θ is measured from |0⟩ at the top, and the azimuth φ is measured around the equator from |+⟩.*

For the running example, $\sin\theta = 2(0.6)(0.8) = 0.96$ and $\cos\theta = 0.36 - 0.64 = -0.28$. With $\varphi = \pi/2$ the Bloch vector is $(0, 0.96, -0.28)$: almost along $+y$, tipped slightly below the equator.

> [!WARNING]
> The sign pattern of $Y$ matters. Its $-i$ sits in the upper right. If you swap the two entries, every $\langle Y \rangle$ changes sign, and the whole sphere is mirrored through the $xz$-plane, so $\ket{+y}$ appears at $-y$.

The program below takes amplitudes, removes the global phase to find $\theta$ and $\varphi$, then computes the Bloch vector as three expectation values and checks it against the formula for the six axis states and the example. Like every simulator in this series, it is a small model for learning; real quantum software uses tested libraries.

```python title="bloch.py"
import numpy as np

X = np.array([[0, 1], [1, 0]], dtype=complex)
Y = np.array([[0, -1j], [1j, 0]])
Z = np.array([[1, 0], [0, -1]], dtype=complex)

def angles(psi):
    a, b = psi / np.linalg.norm(psi)              # normalise first
    theta = 2 * np.arctan2(abs(b), abs(a))        # |a| = cos(theta/2), |b| = sin(theta/2)
    phi = (np.angle(b) - np.angle(a)) % (2 * np.pi)   # relative phase only
    return theta, phi

def bloch(psi):                                   # (<X>, <Y>, <Z>)
    return np.real([psi.conj() @ P @ psi for P in (X, Y, Z)])

s = 1 / np.sqrt(2)
states = {"0": [1, 0], "1": [0, 1], "+": [s, s], "-": [s, -s],
          "+y": [s, 1j * s], "-y": [s, -1j * s], "psi": [0.6j, -0.8]}
for name, amp in states.items():
    psi = np.array(amp, dtype=complex)
    (t, p), r = angles(psi), bloch(psi)
    assert np.allclose(r, [np.sin(t) * np.cos(p), np.sin(t) * np.sin(p), np.cos(t)])
    r = np.round(r, 9) + 0                        # print -0.00 as 0.00
    print(f"{name:>3}: theta {np.degrees(t):6.2f}  phi {np.degrees(p):6.2f}"
          f"  r = ({r[0]:5.2f}, {r[1]:5.2f}, {r[2]:5.2f})")
```

```text id="bloch-out"
  0: theta   0.00  phi   0.00  r = ( 0.00,  0.00,  1.00)
  1: theta 180.00  phi   0.00  r = ( 0.00,  0.00, -1.00)
  +: theta  90.00  phi   0.00  r = ( 1.00,  0.00,  0.00)
  -: theta  90.00  phi 180.00  r = (-1.00,  0.00,  0.00)
 +y: theta  90.00  phi  90.00  r = ( 0.00,  1.00,  0.00)
 -y: theta  90.00  phi 270.00  r = ( 0.00, -1.00,  0.00)
psi: theta 106.26  phi  90.00  r = ( 0.00,  0.96, -0.28)
```

The $\varphi$ printed for $\ket{1}$ is the meaningless pole value from the warning in the previous section.

<Quiz id="q2" />

## Orthogonal states sit at opposite points {#antipodal}

In the amplitudes, $\ket{0}$ and $\ket{1}$ are perpendicular vectors. On the sphere they sit at opposite poles, 180° apart. The same thing happens for every orthogonal pair, and the half angle is the reason.

Start from a state in Bloch form and build a partner for it:

$$
\ket{\psi^\perp} = \sin\tfrac{\theta}{2}\,\ket{0} - e^{i\varphi}\cos\tfrac{\theta}{2}\,\ket{1}.
$$

The overlap is

$$
\begin{aligned}
\braket{\psi}{\psi^\perp}
&= \cos\tfrac{\theta}{2}\sin\tfrac{\theta}{2}\\
&\quad - e^{-i\varphi}e^{i\varphi}\sin\tfrac{\theta}{2}\cos\tfrac{\theta}{2} = 0,
\end{aligned}
$$

so the partner is orthogonal. To find where it sits, rewrite it in Bloch form. Since $\sin\frac{\theta}{2} = \cos\frac{\pi - \theta}{2}$, $\cos\frac{\theta}{2} = \sin\frac{\pi-\theta}{2}$ and $-e^{i\varphi} = e^{i(\varphi + \pi)}$, the partner has polar angle $\pi - \theta$ and azimuth $\varphi + \pi$. Reflecting the latitude and going halfway around in longitude lands on the opposite point of the sphere, so the partner's Bloch vector is $-\mathbf{r}$. For the running example the partner is $0.8\ket{0} - 0.6i\ket{1}$, with Bloch vector $(0, -0.96, 0.28)$.

The general rule connects the two kinds of angle. If two pure states have Bloch vectors an angle $\gamma$ apart, then

$$
|\braket{\phi}{\psi}|^2 = \cos^2\tfrac{\gamma}{2}.
$$

The [measurement section](#measurement) derives this. Two checks: $\ket{0}$ and $\ket{+}$ are 90° apart on the sphere, and $|\braket{+}{0}|^2 = \cos^2 45° = 1/2$. The running example is $\gamma = \theta = 106.26°$ away from $\ket{0}$, and $|\braket{0}{\psi}|^2 = \cos^2 53.13° = 0.36$, which is $|\alpha|^2$ as it should be. Orthogonal states have overlap 0, which needs $\gamma/2 = 90°$, so $\gamma = 180°$.

The counting agrees as well. The space $\mathbb{C}^2$ has room for only two mutually orthogonal directions, and a sphere has exactly one pair of opposite points on each axis. Because $\theta$ stops at $\pi$, each state appears on the sphere once, apart from the meaningless $\varphi$ at the poles.

> [!WARNING]
> $\theta$ is not the angle between $\ket{\psi}$ and $\ket{0}$ in the space of amplitudes. That angle, $\Theta$ with $\cos\Theta = |\braket{0}{\psi}|$, is $\theta/2$. The sphere shows directions in physical space, where spins point; the amplitudes live in $\mathbb{C}^2$. Every angle on the sphere is twice the corresponding angle between state vectors, so the two pictures should be kept apart.

> [!DEEPER] Going deeper: a full turn changes the sign
>
> The [section on rotations](#rotations) shows that a rotation of the Bloch sphere by $2\pi$ about any axis multiplies the state by $-1$. On its own that sign is a global phase and cannot be seen. It becomes visible when only part of a superposition is rotated. Split a neutron beam in two, turn the spins in one arm through $2\pi$ with a magnetic field and leave the other arm alone, then recombine the arms. The rotated arm now carries an extra factor of $-1$, a relative phase of $\pi$, and the interference pattern shifts accordingly. Two groups saw exactly this shift with neutron interferometers in 1975: Rauch, Zeilinger, Badurek, Wilfing, Bauspiess and Bonse, and Werner, Colella, Overhauser and Eagen. A spin-½ particle returns to its starting state only after a turn of $4\pi$. Objects with this property are called spinors.

<details><summary>Full program: orthogonal partners and the half-angle rule</summary>

```python title="antipodal.py"
import numpy as np

X = np.array([[0, 1], [1, 0]], dtype=complex)
Y = np.array([[0, -1j], [1j, 0]])
Z = np.array([[1, 0], [0, -1]], dtype=complex)
bloch = lambda psi: np.real([psi.conj() @ P @ psi for P in (X, Y, Z)])
state = lambda t, p: np.array([np.cos(t / 2), np.exp(1j * p) * np.sin(t / 2)])
partner = lambda t, p: np.array([np.sin(t / 2), -np.exp(1j * p) * np.cos(t / 2)])

rng = np.random.default_rng(2026)                 # seeded: the same pairs on every run
for _ in range(1000):
    (t1, t2), (p1, p2) = rng.uniform(0, np.pi, 2), rng.uniform(0, 2 * np.pi, 2)
    a, b = state(t1, p1), state(t2, p2)
    assert abs(np.vdot(a, partner(t1, p1))) < 1e-12          # orthogonal
    assert np.allclose(bloch(partner(t1, p1)), -bloch(a))    # antipodal
    gamma = np.arccos(np.clip(bloch(a) @ bloch(b), -1, 1))   # angle on the sphere
    assert np.isclose(abs(np.vdot(a, b)) ** 2, np.cos(gamma / 2) ** 2)
print("1000 random pairs: partner orthogonal and at -r, overlap^2 = cos^2(gamma/2)")

w = partner(2 * np.arctan2(0.8, 0.6), np.pi / 2)  # partner of 0.6|0> + 0.8i|1>
r = np.round(bloch(w), 9) + 0
print(f"partner = {w[0].real:.2f}|0> + ({w[1].imag:.2f}i)|1>,"
      f" r = ({r[0]:.2f}, {r[1]:.2f}, {r[2]:.2f})")
turn = np.cos(np.pi) * np.eye(2) - 1j * np.sin(np.pi) * Z    # Rz(2 pi)
print("Rz(2 pi) = -I:", np.allclose(turn, -np.eye(2)))
```

```text id="antipodal-out"
1000 random pairs: partner orthogonal and at -r, overlap^2 = cos^2(gamma/2)
partner = 0.80|0> + (-0.60i)|1>, r = (0.00, -0.96, 0.28)
Rz(2 pi) = -I: True
```

</details>

<Quiz id="q3" />

## Single-qubit quantum gates are rotations {#rotations}

A quantum gate on one qubit is a $2 \times 2$ unitary matrix $U$. It sends pure states to pure states, so it moves points of the sphere to points of the sphere. The claim of this section is that, up to a global phase, every such move is a rigid rotation of the whole sphere about some axis. We build the rotations first and then recognise the familiar gates among them.

**A Pauli matrix for every axis.** For a unit vector $\mathbf{n} = (n_x, n_y, n_z)$, define

$$
\mathbf{n}\cdot\boldsymbol{\sigma} = n_x X + n_y Y + n_z Z.
$$

This matrix squares to the identity. Expanding the square gives $n_x^2X^2 + n_y^2Y^2 + n_z^2Z^2$ plus cross terms such as $n_xn_y(XY + YX)$. Each Pauli matrix squares to $I$, distinct Pauli matrices anticommute ($XY = -YX$ and so on), so every cross term vanishes, and $n_x^2 + n_y^2 + n_z^2 = 1$. Hence $(\mathbf{n}\cdot\boldsymbol{\sigma})^2 = I$.

**The exponential.** Rotations come from exponentials of these matrices, as in the time evolution given by the Schrödinger equation. Because $M = \mathbf{n}\cdot\boldsymbol{\sigma}$ squares to $I$, every even power of $M$ is $I$ and every odd power is $M$, so the exponential series splits into two familiar series.

> [!DEFINITION] Rotation about an axis
> The rotation by angle $\theta$ about the unit axis $\mathbf{n}$ is
>
> $$
> \begin{aligned}
> R_{\mathbf{n}}(\theta) &= e^{-i\theta\,\mathbf{n}\cdot\boldsymbol{\sigma}/2}\\
> &= \cos\tfrac{\theta}{2}\, I - i\sin\tfrac{\theta}{2}\,\mathbf{n}\cdot\boldsymbol{\sigma}.
> \end{aligned}
> $$
>
> With $c = \cos\frac{\theta}{2}$ and $s = \sin\frac{\theta}{2}$, the rotations about the coordinate axes are
>
> $$
> \begin{aligned}
> R_x(\theta) &= \begin{pmatrix} c & -is\\ -is & c \end{pmatrix},\\
> R_y(\theta) &= \begin{pmatrix} c & -s\\ s & c \end{pmatrix},\\
> R_z(\theta) &= \begin{pmatrix} e^{-i\theta/2} & 0\\ 0 & e^{i\theta/2} \end{pmatrix}.
> \end{aligned}
> $$

> [!PROOF]
> Put $u = \theta/2$ and expand $e^{-iuM} = \sum_k (-iu)^k M^k / k!$. The powers of $-i$ cycle through $-i$, $-1$, $i$, $1$. Collecting the even terms, which carry $M^{2j} = I$, and the odd terms, which carry $M$:
>
> $$
> \begin{aligned}
> e^{-iuM} &= \Big(1 - \tfrac{u^2}{2!} + \tfrac{u^4}{4!} - \cdots\Big) I\\
> &\quad - i\Big(u - \tfrac{u^3}{3!} + \cdots\Big) M\\
> &= \cos u\, I - i \sin u\, M.
> \end{aligned}
> $$
>
> Since $M$ is Hermitian, $R_{\mathbf{n}}(\theta)^\dagger = \cos u\, I + i\sin u\, M$, and multiplying out with $M^2 = I$ gives $R^\dagger R = (\cos^2 u + \sin^2 u)\,I = I$. So every $R_{\mathbf{n}}(\theta)$ is unitary.

**Why the name is right.** Apply $R_z(\gamma)$ to a state in Bloch form:

$$
\begin{aligned}
R_z(\gamma)\ket{\psi} = e^{-i\gamma/2}\Big[&\cos\tfrac{\theta}{2}\ket{0}\\
&+ e^{i(\varphi+\gamma)}\sin\tfrac{\theta}{2}\ket{1}\Big].
\end{aligned}
$$

The factor in front is a global phase. Inside the bracket $\theta$ is unchanged and the azimuth has grown from $\varphi$ to $\varphi + \gamma$. That is a turn of the sphere by $\gamma$ about the $z$ axis, anticlockwise when seen from the tip of the axis, carrying $+x$ toward $+y$. A positive angle always means this anticlockwise sense.

The same holds for any axis. Pick unit vectors $\mathbf{u}$ and $\mathbf{v}$ so that $\mathbf{n}, \mathbf{u}, \mathbf{v}$ are perpendicular and $\mathbf{n}\times\mathbf{u} = \mathbf{v}$. The three matrices $\mathbf{n}\cdot\boldsymbol\sigma$, $\mathbf{u}\cdot\boldsymbol\sigma$, $\mathbf{v}\cdot\boldsymbol\sigma$ multiply exactly as $Z$, $X$, $Y$ do ($XY = iZ$, $YZ = iX$, $ZX = iY$), so the calculation for $R_z$ goes through word for word in the new coordinates. $R_{\mathbf{n}}(\theta)$ keeps the component $\mathbf{n}\cdot\mathbf{r}$ of the Bloch vector and turns the components along $\mathbf{u}$ and $\mathbf{v}$ by $\theta$.

This is also how a quantum gate happens in a laboratory. A field along $\mathbf{n}$ gives the qubit the Hamiltonian $H = \frac{\hbar\omega}{2}\,\mathbf{n}\cdot\boldsymbol{\sigma}$, and the evolution it causes is $U(t) = e^{-iHt/\hbar} = R_{\mathbf{n}}(\omega t)$. The Bloch vector precesses about $\mathbf{n}$ at angular speed $\omega$. To apply a rotation by $\theta$, the experimenter switches the field on for the time $\theta/\omega$.

**The Pauli matrices are half-turns.** At $\theta = \pi$ the cosine vanishes and $R_{\mathbf{n}}(\pi) = -i\,\mathbf{n}\cdot\boldsymbol{\sigma}$. Hence

$$
X = iR_x(\pi), \quad Y = iR_y(\pi), \quad Z = iR_z(\pi).
$$

A half-turn about $x$ swaps the poles, swaps $\ket{+y}$ with $\ket{-y}$, and leaves $\ket{+}$ and $\ket{-}$, which lie on the axis, where they are: $X\ket{+} = \ket{+}$. Swapping the poles is the classical NOT, so $X$ is called the bit flip. A half-turn about $z$ fixes the poles and swaps $\ket{+}$ with $\ket{-}$, which changes only the relative sign, so $Z$ is called the phase flip.

**The Hadamard matrix is a diagonal half-turn.** With $\mathbf{n} = (1, 0, 1)/\sqrt{2}$, halfway between $x$ and $z$,

$$
\begin{aligned}
R_{\mathbf{n}}(\pi) &= -i\,\frac{X + Z}{\sqrt{2}}\\
&= -i\cdot\frac{1}{\sqrt{2}}\begin{pmatrix} 1 & 1\\ 1 & -1 \end{pmatrix} = -iH,
\end{aligned}
$$

so $H = iR_{\mathbf{n}}(\pi)$. A half-turn about this diagonal swaps the $z$ and $x$ axes and reverses $y$. That is why $H\ket{0} = \ket{+}$ and $H\ket{+} = \ket{0}$, while $H\ket{+y} = \ket{-y}$ up to a phase.

![Two spheres. (a) A red rotation axis along x. A blue state |ψ⟩ in the y-z plane, 30 degrees from the north pole toward +y, is carried by a half-turn about x along a blue arc over the north pole to the point X|ψ⟩, 30 degrees from the south pole toward −y. The poles trade places, and |+⟩, on the axis, stays put. (b) A red axis along the diagonal halfway between x and z. A half-turn about it carries |0⟩ at the north pole along a blue arc to |+⟩ on the x axis.](figures/gate-turns.svg)

*Figure 2. Two quantum gates as half-turns: X about the x axis, H about the diagonal between x and z.*

**S and T turn about z by smaller angles.** The two phase operations are

$$
S = \begin{pmatrix} 1 & 0\\ 0 & i \end{pmatrix}, \qquad T = \begin{pmatrix} 1 & 0\\ 0 & e^{i\pi/4} \end{pmatrix},
$$

and factoring a phase out of $R_z$ gives $R_z(\pi/2) = e^{-i\pi/4}S$ and $R_z(\pi/4) = e^{-i\pi/8}T$. So $S$ turns the sphere about $z$ by a quarter of a full turn, and $T$ by one eighth. Both fix the poles. $S$ carries $\ket{+}$ to $\ket{+y}$, and $T$ carries $\ket{+}$ to the point of the equator at azimuth 45°. Because of the factor $e^{-i\pi/8}$, $T$ is often called the $\pi/8$ quantum gate, although it turns the sphere by $\pi/4$.

| Matrix | Axis | Angle |
|---|---|---|
| $X$ | $x$ | $\pi$ |
| $Y$ | $y$ | $\pi$ |
| $Z$ | $z$ | $\pi$ |
| $H$ | $(x+z)/\sqrt{2}$ | $\pi$ |
| $S$ | $z$ | $\pi/2$ |
| $T$ | $z$ | $\pi/4$ |

Two cautions come with the table. Each matrix equals its rotation only up to a global phase. That is harmless when the operation stands alone, but the phase has to be tracked once the operation is controlled by another qubit. And the order of rotations about different axes matters. Start at $\ket{0}$. A quarter turn about $x$ takes the north pole to $-y$, and a quarter turn about $z$ then takes $-y$ to $+x$. In the other order, the turn about $z$ leaves the north pole where it is and the turn about $x$ then takes it to $-y$. The two orders end at different points.

The program below checks the closed form against the exponential series, checks on the running example that the Bloch vector really turns about a tilted axis $\mathbf{n} = (1, 2, 2)/3$ by Rodrigues' rotation formula, and checks each row of the table.

```python title="rotations.py"
import numpy as np

I = np.eye(2)
X = np.array([[0, 1], [1, 0]], dtype=complex)
Y = np.array([[0, -1j], [1j, 0]])
Z = np.array([[1, 0], [0, -1]], dtype=complex)
sig = lambda n: n[0] * X + n[1] * Y + n[2] * Z                # n . sigma
R = lambda n, a: np.cos(a / 2) * I - 1j * np.sin(a / 2) * sig(n)
bloch = lambda psi: np.real([psi.conj() @ P @ psi for P in (X, Y, Z)])
n, a = np.array([1, 2, 2]) / 3, 1.0               # a unit axis and 1 radian
M, series, term = -1j * a / 2 * sig(n), np.zeros((2, 2)), np.eye(2)
for k in range(1, 40):                            # e^M from its Taylor series
    series, term = series + term, term @ M / k
psi = np.array([0.6j, -0.8]); r = bloch(psi)
turned = r * np.cos(a) + np.cross(n, r) * np.sin(a) + n * (n @ r) * (1 - np.cos(a))
H, S, T = (X + Z) / np.sqrt(2), np.diag([1, 1j]), np.diag([1, np.exp(1j * np.pi / 4)])
x, z, d, q = [1, 0, 0], [0, 0, 1], np.array([1, 0, 1]) / np.sqrt(2), np.pi / 2
for name, ok in [("closed form = series", np.allclose(R(n, a), series)),
                 ("Bloch vector turns about n", np.allclose(bloch(R(n, a) @ psi), turned)),
                 ("X = i Rx(pi)", np.allclose(X, 1j * R(x, np.pi))),
                 ("H = i R(x+z)(pi)", np.allclose(H, 1j * R(d, np.pi))),
                 ("S = e^(i pi/4) Rz(pi/2)", np.allclose(S, np.exp(1j * q / 2) * R(z, q))),
                 ("T = e^(i pi/8) Rz(pi/4)", np.allclose(T, np.exp(1j * q / 4) * R(z, q / 2))),
                 ("Rx Rz = Rz Rx", np.allclose(R(x, q) @ R(z, q), R(z, q) @ R(x, q)))]:
    print(f"{name:28} {ok}")
```

```text id="rotations-out"
closed form = series         True
Bloch vector turns about n   True
X = i Rx(pi)                 True
H = i R(x+z)(pi)             True
S = e^(i pi/4) Rz(pi/2)      True
T = e^(i pi/8) Rz(pi/4)      True
Rx Rz = Rz Rx                False
```

<Quiz id="q4" />

## Every quantum gate is three rotations {#euler}

Rotations about every possible axis are more than a machine needs. Two axes are enough.

> [!THEOREM] Euler decomposition
> For each $2 \times 2$ unitary $U$ there are real angles $\alpha, \beta, \gamma, \delta$ such that
>
> $$
> U = e^{i\alpha}\,R_z(\beta)\,R_y(\gamma)\,R_z(\delta).
> $$

Multiplying out the three rotations gives

$$
\begin{pmatrix}
e^{-i(\beta+\delta)/2}\cos\frac{\gamma}{2} & -e^{-i(\beta-\delta)/2}\sin\frac{\gamma}{2}\\[4pt]
e^{i(\beta-\delta)/2}\sin\frac{\gamma}{2} & e^{i(\beta+\delta)/2}\cos\frac{\gamma}{2}
\end{pmatrix}.
$$

This product has determinant 1, and every unitary with determinant 1 has the shape

$$
V = \begin{pmatrix} a & -b^*\\ b & a^* \end{pmatrix}, \qquad |a|^2 + |b|^2 = 1.
$$

> [!PROOF]
> The first column $(a, b)$ of a unitary has length 1. The second column has length 1 and is orthogonal to the first, and in $\mathbb{C}^2$ every such vector is $\lambda(-b^*, a^*)$ for some $\lambda$ with $|\lambda| = 1$. The determinant is then $\lambda(|a|^2 + |b|^2) = \lambda$, so a determinant of 1 forces $\lambda = 1$.

Matching the two matrices is now a matter of reading off angles. Choose $\gamma$ between 0 and $\pi$ with $\cos\frac{\gamma}{2} = |a|$ and $\sin\frac{\gamma}{2} = |b|$, which is possible because the moduli are zero or positive with squares adding to 1. The phase of $a$ fixes $\beta + \delta$, and the phase of $b$ fixes $\beta - \delta$, which together give $\beta$ and $\delta$. A general unitary has a determinant of modulus 1, say $e^{2i\alpha}$, and is $e^{i\alpha}$ times a unitary of determinant 1. That is the role of the phase in front: without it the right-hand side could never have a determinant other than 1. The count works out too: a $2\times 2$ unitary has four real parameters, and the decomposition has four angles.

**The Hadamard matrix as an example.** Take $\alpha = \pi/2$, $\beta = 0$, $\gamma = \pi/2$ and $\delta = \pi$. The two rotations that remain are

$$
\begin{aligned}
R_z(\pi) &= \begin{pmatrix} -i & 0\\ 0 & i \end{pmatrix} = -iZ,\\
R_y(\pi/2) &= \frac{1}{\sqrt{2}}\begin{pmatrix} 1 & -1\\ 1 & 1 \end{pmatrix},
\end{aligned}
$$

and their product is

$$
R_y(\pi/2)\,R_z(\pi) = \frac{1}{\sqrt{2}}\begin{pmatrix} -i & -i\\ -i & i \end{pmatrix} = -iH.
$$

Multiplying by $e^{i\pi/2} = i$ gives $H$, so $H = e^{i\pi/2}R_z(0)R_y(\pi/2)R_z(\pi)$. The phase is needed because $\det H = -1$. The sphere agrees: the half-turn about $z$ leaves $\ket{0}$ at the north pole, and the quarter turn about $y$ carries the north pole down to $+x$, which is $\ket{+}$.

The theorem has a direct consequence for hardware. A device that can rotate its qubits about $z$ and about one perpendicular axis can perform every single-qubit operation. Many devices get the $z$ rotations by shifting the phase reference of later control pulses and get the $x$ or $y$ rotations from a resonant pulse. Later chapters show that adding one suitable two-qubit quantum gate makes the set universal.

<details><summary>Full program: four angles for any unitary</summary>

```python title="euler.py"
import numpy as np

Rz = lambda a: np.diag([np.exp(-0.5j * a), np.exp(0.5j * a)])
Ry = lambda a: np.array([[np.cos(a / 2), -np.sin(a / 2)], [np.sin(a / 2), np.cos(a / 2)]])

def euler(U):                          # U = e^(i al) Rz(be) Ry(ga) Rz(de)
    al = np.angle(np.linalg.det(U)) / 2
    V = U * np.exp(-1j * al)           # det V = 1, so V = [[a, -b*], [b, a*]]
    a, b = V[0, 0], V[1, 0]
    ga = 2 * np.arctan2(abs(b), abs(a))
    s, d = -2 * np.angle(a), 2 * np.angle(b)      # be + de and be - de
    return al, (s + d) / 2, ga, (s - d) / 2

rebuild = lambda al, be, ga, de: np.exp(1j * al) * Rz(be) @ Ry(ga) @ Rz(de)
rng = np.random.default_rng(2026)      # seeded: the same unitaries on every run
for _ in range(1000):                  # random unitaries from a QR factorisation
    Q, _ = np.linalg.qr(rng.normal(size=(2, 2)) + 1j * rng.normal(size=(2, 2)))
    assert np.allclose(rebuild(*euler(Q)), Q)
print("1000 random unitaries rebuilt from four angles")

H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
assert np.allclose(rebuild(*euler(H)), H)
print("H: alpha, beta, gamma, delta in units of pi:",
      ", ".join(f"{round(v / np.pi, 9) + 0:.2f}" for v in euler(H)))
```

```text id="euler-out"
1000 random unitaries rebuilt from four angles
H: alpha, beta, gamma, delta in units of pi: 0.50, 0.00, 0.50, 1.00
```

</details>

<Quiz id="q5" />

## Measurement along any axis {#measurement}

Measuring in the computational basis is the simplest case. The probability of outcome 0 is

$$
p(0) = \cos^2\tfrac{\theta}{2} = \tfrac{1}{2}(1 + \cos\theta) = \tfrac{1}{2}(1 + r_z).
$$

It depends only on the height of the point. On the equator the outcomes are equally likely, and at a pole one of them is certain. For the running example, $p(0) = \frac{1}{2}(1 - 0.28) = 0.36$, which is $|\alpha|^2$.

A Stern-Gerlach magnet can point along any unit vector $\mathbf{m}$, and the matching measurement asks for the eigenvalue of the observable $\mathbf{m}\cdot\boldsymbol{\sigma}$. That matrix squares to $I$, so its eigenvalues are $\pm 1$, and its trace is 0, so it has one of each. Outcome $+1$ means spin up along $\mathbf{m}$.

> [!DEFINITION] Projector for an axis
> The projector onto outcome $+1$ along $\mathbf{m}$ is
>
> $$
> P_{+\mathbf{m}} = \tfrac{1}{2}(I + \mathbf{m}\cdot\boldsymbol{\sigma}).
> $$

Write $M = \mathbf{m}\cdot\boldsymbol{\sigma}$ and $P = P_{+\mathbf{m}}$. It is Hermitian because $M$ is. It is idempotent, since

$$
P^2 = \tfrac{1}{4}(I + 2M + M^2) = \tfrac{1}{4}(2I + 2M) = P.
$$

It satisfies $MP = \frac{1}{2}(M + I) = P$, so every vector it produces is an eigenvector of $M$ with eigenvalue $+1$. That eigenspace is one-dimensional and $P$ has trace 1, so $P$ is the projector onto $\ket{+\mathbf{m}}$. The Born rule then gives

$$
\begin{aligned}
p(+) &= \bra{\psi}P\ket{\psi} = \tfrac{1}{2}\big(1 + \mathbf{m}\cdot\mathbf{r}\big) = \cos^2\tfrac{\gamma}{2},\\
p(-) &= \tfrac{1}{2}\big(1 - \mathbf{m}\cdot\mathbf{r}\big) = \sin^2\tfrac{\gamma}{2},
\end{aligned}
$$

where $\gamma$ is the angle between $\mathbf{m}$ and $\mathbf{r}$. The middle step uses $\bra{\psi}M\ket{\psi} = m_x\langle X\rangle + m_y\langle Y\rangle + m_z\langle Z\rangle = \mathbf{m}\cdot\mathbf{r}$. With $\mathbf{r}$ the Bloch vector of a second pure state $\ket{\phi}$, the probability $p(+)$ is $|\braket{\phi}{\psi}|^2$, which proves the half-angle rule of the [previous section](#antipodal).

![A circle cut through the Bloch sphere. A red measurement axis through the centre, tilted from vertical, has ends labelled +m and −m. A blue Bloch vector r makes an angle γ with +m. A dashed line drops from the tip of r onto the axis at height cos γ. Below the circle: p(+) = (1 + cos γ)/2 and p(−) = (1 − cos γ)/2.](figures/measure-axis.svg)

*Figure 3. Measuring along an axis m. Only the height of r along m matters.*

This is the law for a tilted Stern-Gerlach magnet, which earlier chapters took from experiment and which now follows from the geometry. Two examples:

- The state $\ket{0}$ sent through a magnet tilted 60° from $z$ comes out up with probability $\frac{1}{2}(1 + \cos 60°) = 0.75$.
- The running example measured along $y$ gives $+1$ with probability $\frac{1}{2}(1 + 0.96) = 0.98$, because its Bloch vector points almost along $+y$.

After the measurement the state is $\ket{+\mathbf{m}}$ or $\ket{-\mathbf{m}}$, so the Bloch vector jumps to $+\mathbf{m}$ or $-\mathbf{m}$.

> [!WARNING]
> Only the component of $\mathbf{r}$ along the measurement axis matters. Two states whose Bloch vectors have the same height along $\mathbf{m}$ give identical statistics in that measurement, however far apart they are on the sphere.

<details><summary>Full program: projectors and probabilities along any axis</summary>

```python title="measure.py"
import numpy as np

I = np.eye(2)
X = np.array([[0, 1], [1, 0]], dtype=complex)
Y = np.array([[0, -1j], [1j, 0]])
Z = np.array([[1, 0], [0, -1]], dtype=complex)
sig = lambda m: m[0] * X + m[1] * Y + m[2] * Z
proj = lambda m: (I + sig(m)) / 2                 # outcome +1 along axis m
bloch = lambda psi: np.real([psi.conj() @ P @ psi for P in (X, Y, Z)])
unit = lambda v: v / np.linalg.norm(v)
prob = lambda psi, m: np.real(psi.conj() @ proj(m) @ psi)

rng = np.random.default_rng(2026)                 # seeded: the same draws on every run
for _ in range(1000):
    m = unit(rng.normal(size=3))
    psi = unit(rng.normal(size=2) + 1j * rng.normal(size=2))
    P = proj(m)
    assert np.allclose(P, P.conj().T) and np.allclose(P @ P, P)
    assert np.allclose(sig(m) @ P, P) and np.isclose(np.trace(P).real, 1)
    assert np.isclose(prob(psi, m), (1 + m @ bloch(psi)) / 2)
    assert np.allclose(bloch(unit(P @ psi)), m)   # after outcome +1 the state is +m
print("1000 random states and axes: p(+) = (1 + m.r)/2, then the state is at +m")

m60 = [np.sin(np.pi / 3), 0, np.cos(np.pi / 3)]   # 60 degrees from z
psi = np.array([0.6j, -0.8])
print(f"|0> on the 60-degree axis: p(+) = {prob(np.array([1, 0j]), m60):.2f}")
print(f"psi along z: p(+) = {prob(psi, [0, 0, 1]):.2f}, along y: p(+) = {prob(psi, [0, 1, 0]):.2f}")
```

```text id="measure-out"
1000 random states and axes: p(+) = (1 + m.r)/2, then the state is at +m
|0> on the 60-degree axis: p(+) = 0.75
psi along z: p(+) = 0.36, along y: p(+) = 0.98
```

</details>

<Quiz id="q6" />

## Mixed states fill the ball {#mixed-states}

So far every state has been pure. A preparation device that produces $\ket{0}$ on some runs and $\ket{1}$ on others, at random, makes a mixed state, and the sphere has room for those too: they fill its inside.

> [!DEFINITION] Density matrix
> A device that prepares $\ket{\psi_k}$ with probability $p_k$ is described by
>
> $$
> \rho = \sum_k p_k \ket{\psi_k}\bra{\psi_k}.
> $$
>
> $\rho$ is Hermitian, has trace 1 and has no negative eigenvalues. Every measurement statistic follows from it, and $\langle A \rangle = \mathrm{Tr}(\rho A)$.

**Expanding in Pauli matrices.** The four matrices $I, X, Y, Z$ are linearly independent and span all $2\times 2$ matrices, so $\rho = aI + bX + cY + dZ$, and the coefficients are real because $\rho$ is Hermitian. The Pauli matrices have trace 0 and $\mathrm{Tr}\,I = 2$, so $\mathrm{Tr}\,\rho = 1$ forces $a = \frac{1}{2}$. Writing $\mathbf{r} = 2(b, c, d)$,

$$
\rho = \tfrac{1}{2}\big(I + \mathbf{r}\cdot\boldsymbol{\sigma}\big).
$$

The products of two different Pauli matrices also have trace 0, and each Pauli matrix squared has trace 2, so $\mathrm{Tr}(\rho X) = r_x$, and likewise for $y$ and $z$. The vector $\mathbf{r}$ is once again the vector of expectation values, and for a pure state $\rho = \ket{\psi}\bra{\psi}$ it is the Bloch vector found earlier.

**How long can r be?** The matrix $\mathbf{r}\cdot\boldsymbol{\sigma}$ has eigenvalues $\pm|\mathbf{r}|$, so the eigenvalues of $\rho$ are $\frac{1}{2}(1 \pm |\mathbf{r}|)$. No eigenvalue may be negative, so $|\mathbf{r}| \le 1$. The **purity** measures how far a state is from pure:

$$
\mathrm{Tr}\,\rho^2 = \tfrac{1}{2}\big(1 + |\mathbf{r}|^2\big).
$$

It equals 1 exactly when $|\mathbf{r}| = 1$. Pure states lie on the surface, mixed states inside, and the state $\frac{1}{2}I$, with purity $\frac{1}{2}$, sits at the centre.

**Mixing is a straight line.** The density matrix $p\rho_1 + (1-p)\rho_2$ has vector $p\mathbf{r}_1 + (1-p)\mathbf{r}_2$, a point on the segment between the two. A 50/50 mixture of $\ket{0}$ and $\ket{1}$ lands halfway between the poles, at the centre. A 50/50 mixture of $\ket{+}$ and $\ket{-}$ lands halfway between the ends of the $x$ axis, also at the centre. The two devices prepare different states run by run, yet they have the same density matrix, and no experiment on their output can tell them apart.

**An example.** A device that prepares $\ket{0}$ three times in four and $\ket{1}$ otherwise has $\mathbf{r} = (0, 0, \frac{3}{4} - \frac{1}{4}) = (0, 0, \frac{1}{2})$. Its eigenvalues are $\frac{1}{2}(1 \pm \frac{1}{2})$, that is $\frac{3}{4}$ and $\frac{1}{4}$, and its purity is $\frac{1}{2}(1 + \frac{1}{4}) = \frac{5}{8}$.

![A disk, the x-z cross-section of the Bloch ball. A blue vertical diameter joins |0⟩ at the top to |1⟩ at the bottom; a green horizontal diameter joins |−⟩ on the left to |+⟩ on the right. They cross at the centre, labelled I/2. An amber point on the blue diameter halfway up is the mixture of three quarters |0⟩ and one quarter |1⟩. A pure state on the circle at 60 degrees from the top has, on the same ray at half the length, an amber mixed point with |r| = 1/2.](figures/bloch-ball.svg)

*Figure 4. The Bloch ball, cut through the x-z plane. Both diameters pass through the maximally mixed state at the centre.*

**Quantum gates and noise.** A unitary $U$ acts on a density matrix as $\rho \mapsto U\rho U^\dagger$, and it rotates the whole ball rigidly, so lengths do not change. Noise does change them. Depolarising noise, for example, replaces the state by $\frac{1}{2}I$ with probability $p$ and shrinks $\mathbf{r}$ to $(1 - p)\mathbf{r}$. No unitary can shrink a Bloch vector, so a vector that points the same way as before but is shorter describes a mixed state along the same axis.

```python title="mixed.py"
import numpy as np

I = np.eye(2)
X = np.array([[0, 1], [1, 0]], dtype=complex)
Y = np.array([[0, -1j], [1j, 0]])
Z = np.array([[1, 0], [0, -1]], dtype=complex)
proj = lambda v: np.outer(v, np.conj(v))                  # |v><v|
vec = lambda rho: np.real([np.trace(rho @ P) for P in (X, Y, Z)])
show = lambda v: "(" + ", ".join(f"{x:.2f}" for x in np.round(v, 9) + 0) + ")"
s = 1 / np.sqrt(2)
k0, k1, kp, km = [1, 0], [0, 1], [s, s], [s, -s]

print("50/50 of |0>, |1>: r =", show(vec(0.5 * proj(k0) + 0.5 * proj(k1))))
print("50/50 of |+>, |->: r =", show(vec(0.5 * proj(kp) + 0.5 * proj(km))))
rho = 0.75 * proj(k0) + 0.25 * proj(k1)
r = vec(rho)
assert np.allclose(rho, (I + r[0] * X + r[1] * Y + r[2] * Z) / 2)
print("3/4, 1/4 mix: r =", show(r), " eigenvalues", show(np.linalg.eigvalsh(rho)[::-1]),
      f" purity {np.trace(rho @ rho).real:.3f}")
H, p = (X + Z) / np.sqrt(2), 0.4                          # p: depolarising strength
print(f"|r| = {np.linalg.norm(r):.2f}, after H {np.linalg.norm(vec(H @ rho @ H.conj().T)):.2f},"
      f" after noise {np.linalg.norm(vec((1 - p) * rho + p * I / 2)):.2f}")
```

```text id="mixed-out"
50/50 of |0>, |1>: r = (0.00, 0.00, 0.00)
50/50 of |+>, |->: r = (0.00, 0.00, 0.00)
3/4, 1/4 mix: r = (0.00, 0.00, 0.50)  eigenvalues (0.75, 0.25)  purity 0.625
|r| = 0.50, after H 0.50, after noise 0.30
```

The Hadamard matrix moves the vector without changing its length, and depolarising noise of strength 0.4 shrinks it from 0.5 to $0.6 \times 0.5 = 0.3$.

<Quiz id="q7" />

## Following H, T, H in both pictures {#worked-circuit}

The two pictures in this chapter, points on a sphere and pairs of amplitudes, must always agree, and comparing them is a good way to catch mistakes. Take the circuit that applies $H$, then $T$, then $H$ to $\ket{0}$.

**On the sphere.** The point begins at the north pole, $(0, 0, 1)$.

1. $H$ swaps the $z$ and $x$ axes, so the point moves to $(1, 0, 0)$, which is $\ket{+}$.
2. $T$ turns the sphere by 45° about $z$, taking the point to $(\cos 45°, \sin 45°, 0) = (1/\sqrt{2}, 1/\sqrt{2}, 0)$.
3. $H$ swaps $x$ and $z$ again and reverses $y$, giving $(0, -1/\sqrt{2}, 1/\sqrt{2})$.

The height is $r_z = 1/\sqrt{2}$, so $p(0) = \frac{1}{2}(1 + 1/\sqrt{2}) \approx 0.854$.

**In the amplitudes.** $H\ket{0} = \ket{+}$, and $T$ multiplies the $\ket{1}$ amplitude by $e^{i\pi/4}$:

$$
T\ket{+} = \tfrac{1}{\sqrt{2}}\big(\ket{0} + e^{i\pi/4}\ket{1}\big).
$$

Applying $H$ and collecting terms,

$$
\begin{aligned}
HT\ket{+} = {}&\tfrac{1}{2}\big(1 + e^{i\pi/4}\big)\ket{0}\\
&+ \tfrac{1}{2}\big(1 - e^{i\pi/4}\big)\ket{1}.
\end{aligned}
$$

So $\alpha = \frac{1}{2}(1 + e^{i\pi/4})$ and $\beta = \frac{1}{2}(1 - e^{i\pi/4})$. With $|1 + e^{iu}|^2 = 2 + 2\cos u$,

$$
p(0) = |\alpha|^2 = \tfrac{1}{4}\big(2 + 2\cos\tfrac{\pi}{4}\big) = \tfrac{1}{2}\big(1 + \tfrac{1}{\sqrt{2}}\big),
$$

the same value as before. For the other two coordinates, expand

$$
\begin{aligned}
\alpha^*\beta &= \tfrac{1}{4}\big(1 + e^{-i\pi/4}\big)\big(1 - e^{i\pi/4}\big)\\
&= \tfrac{1}{4}\big(e^{-i\pi/4} - e^{i\pi/4}\big) = -\tfrac{i}{2}\sin\tfrac{\pi}{4}.
\end{aligned}
$$

It is purely imaginary, so $\langle X \rangle = 0$ and $\langle Y \rangle = 2\,\mathrm{Im}(\alpha^*\beta) = -\sin\frac{\pi}{4} = -1/\sqrt{2}$, in agreement with the sphere.

There is a neater way to see the result. Conjugating by $H$ swaps the roles of $x$ and $z$, since $HZH = X$, so it turns a rotation about $z$ into the same rotation about $x$. Because $T = e^{i\pi/8}R_z(\pi/4)$,

$$
HTH = e^{i\pi/8}R_x(\pi/4).
$$

The whole circuit is an eighth of a turn about $x$, which tilts the north pole 45° toward $-y$.

```python title="hth.py"
import numpy as np

X = np.array([[0, 1], [1, 0]], dtype=complex)
Y = np.array([[0, -1j], [1j, 0]])
Z = np.array([[1, 0], [0, -1]], dtype=complex)
H = (X + Z) / np.sqrt(2)
T = np.diag([1, np.exp(1j * np.pi / 4)])
bloch = lambda psi: np.real([psi.conj() @ P @ psi for P in (X, Y, Z)])

psi = np.array([1, 0], dtype=complex)                    # start in |0>
for name, gate in [("H", H), ("T", T), ("H", H)]:
    psi = gate @ psi
    r = np.round(bloch(psi), 9) + 0
    print(f"after {name}: r = ({r[0]:.3f}, {r[1]:.3f}, {r[2]:.3f})")
a, b = psi
print(f"alpha = {a:.3f}, beta = {b:.3f}, p(0) = {abs(a) ** 2:.3f}")
Rx = np.cos(np.pi / 8) * np.eye(2) - 1j * np.sin(np.pi / 8) * X     # Rx(pi/4)
print("HTH = e^(i pi/8) Rx(pi/4):", np.allclose(H @ T @ H, np.exp(1j * np.pi / 8) * Rx))
```

```text id="hth-out"
after H: r = (1.000, 0.000, 0.000)
after T: r = (0.707, 0.707, 0.000)
after H: r = (0.000, -0.707, 0.707)
alpha = 0.854+0.354j, beta = 0.146-0.354j, p(0) = 0.854
HTH = e^(i pi/8) Rx(pi/4): True
```

<Quiz id="q8" />

## Where one sphere is not enough {#limits}

The Bloch sphere describes one qubit. Two qubits have four complex amplitudes, a vector in the four-dimensional space $\mathbb{C}^4$ built in the chapter on tensor products, and a general two-qubit state cannot be drawn as two points on two spheres. The state $(\ket{00} + \ket{11})/\sqrt{2}$ shows the problem plainly. The pair is in a pure state, yet each qubit on its own behaves exactly like the maximally mixed state $\frac{1}{2}I$ at the centre of its ball, because its outcomes are 50/50 along every axis. All the information sits in the correlations between the two qubits, and no picture of the separate qubits shows it. Such entangled states get their own chapter shortly.

Within one qubit, though, the sphere covers everything: preparation, quantum gates, noise and measurement. The next chapter, on superposition and interference, puts the amplitudes back in the foreground and shows how they interfere.

**A last exercise.** Where on the sphere does $\ket{\chi} = \frac{1}{\sqrt{3}}\big(\ket{0} + (1+i)\ket{1}\big)$ sit, and with what probability does a magnet along $+x$ send it up?

> [!SOLUTION] Show solution
>
> 1. The amplitudes are $\alpha = 1/\sqrt{3}$ and $\beta = (1+i)/\sqrt{3}$, with $|\alpha|^2 = 1/3$ and $|\beta|^2 = 2/3$, which add to 1.
> 2. The height is $r_z = |\alpha|^2 - |\beta|^2 = -1/3$.
> 3. The product $\alpha^*\beta = (1+i)/3$ gives $r_x = 2\,\mathrm{Re}(\alpha^*\beta) = 2/3$ and $r_y = 2\,\mathrm{Im}(\alpha^*\beta) = 2/3$.
> 4. So $\mathbf{r} = (2/3, 2/3, -1/3)$. Its length is $\sqrt{4/9 + 4/9 + 1/9} = 1$, as a pure state requires.
> 5. In angles, $\varphi = 45°$, since $r_x = r_y$, and $\theta = \arccos(-1/3) \approx 109.47°$, just below the equator.
> 6. Along $+x$, $p(+) = \frac{1}{2}(1 + r_x) = \frac{1}{2}(1 + 2/3) = 5/6$.
