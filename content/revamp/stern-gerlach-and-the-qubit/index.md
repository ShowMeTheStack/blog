---
title: "Stern-Gerlach and the Birth of the Qubit"
slug: "stern-gerlach-and-the-qubit"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a beam of silver atoms split into two spots, what a row of tilted magnets reveals about measurement, and how those results force the two-component complex state vector, the Pauli spin operators and the definition of a qubit."
tags: [quantum-computing, stern-gerlach, spin, qubit, measurement, born-rule, pauli-matrices, polarisation, malus-law]
series: "quantum-computing"
series_order: 13
teaches: [qc-stern-gerlach, qc-gradient-force-on-a-moment, qc-electron-spin, qc-sequential-measurements, qc-spin-half-states, qc-half-angle-law, qc-complex-amplitudes-forced, qc-mutually-unbiased-bases, qc-spin-operators, qc-photon-polarisation, qc-malus-law, qc-qubit-definition]
mentions: [qc-born-rule, qc-pauli-matrices, qc-commutator, qc-spectral-decomposition, qc-global-and-relative-phase, qc-hidden-variables, qc-bell-test, qc-bloch-sphere, qc-two-level-system]
prerequisites: [wavefunctions-tunnelling-and-two-levels, probability-and-the-born-rule, matrices-as-transformations, vectors-and-dirac-notation, complex-numbers-and-phase]
merged_from: []
---

Otto Stern and Walther Gerlach, working in Frankfurt in 1922, passed a narrow stream of silver atoms between the poles of an oddly shaped magnet and collected it on a glass plate. Classical physics said the atoms should spread into a continuous band. They landed in two separate spots. That result, and the experiments with several magnets in a row that followed, are the cleanest route to the idea at the centre of this series: a physical system with exactly two outcomes, described by a unit vector of two complex numbers. Such a system is a qubit.

The chapter follows the evidence. It explains why a magnet in a non-uniform field feels a force, estimates the size of the split, and then treats the magnet as a black box and asks what chains of boxes do. Each result fixes one more piece of the mathematical model, until the model has no freedom left, and the same model then turns up again in polarised light. You will need the [Born rule](/probability-and-the-born-rule#born-rule), [Dirac notation](/vectors-and-dirac-notation#dirac), the [Pauli matrices](/matrices-as-transformations#pauli) and the [two-level systems](/wavefunctions-tunnelling-and-two-levels) of the previous chapter. The programs are small learning models in Python; real quantum software uses tested libraries.

## Forces on a magnet in a non-uniform field {#gradient}

To understand what Stern and Gerlach measured, we first need to know how a magnetic field can move a small magnet, and when it cannot.

Any small magnet, such as a compass needle or a single atom, is described by its **magnetic moment** $\vec\mu$. This is an arrow that points from the magnet's south pole to its north pole, and its length says how strong the magnet is. In a magnetic field $\vec B$, with $\alpha$ the angle between the two arrows, the magnet has energy

$$
U = -\vec\mu\cdot\vec B = -\mu B\cos\alpha .
$$

The energy is lowest, $-\mu B$, when $\alpha = 0$, which is why a compass needle swings round until it points along the field: it is settling into its lowest energy.

In a **uniform** field the needle turns but does not move as a whole. The field pulls the north pole one way and the south pole the other way with forces of the same size, so the forces cancel. What is left is a twist, a torque, that rotates the needle. To push a magnet bodily, the field must be stronger at one pole than at the other. A net force needs a field that is stronger in some places than in others.

Here is the calculation. Suppose the field is directed along $z$ and grows or shrinks with height, $\vec B = (0, 0, B_z(z))$. Only the component of the moment along the field enters the energy, so with $\mu_z = \mu\cos\alpha$ we have $U = -\mu_z B_z(z)$. The force on an object is the negative of the rate at which its energy changes with position:

$$
F_z = -\frac{dU}{dz} = \mu_z\,\frac{dB_z}{dz} .
$$

A real magnet also has a small sideways field component, because a field cannot change along $z$ alone, but that component vanishes on the centre line where the atoms travel.

The formula has two factors with different owners. The experimenter controls the gradient $dB_z/dz$ by shaping the magnet. The atom brings $\mu_z$, and the experimenter has no say over which way its moment points. With a positive gradient, an atom with $\mu_z > 0$ is pushed up toward the stronger field, one with $\mu_z < 0$ is pushed down, and one with $\mu_z = 0$ goes straight through. How far an atom is deflected therefore measures $\mu_z$: a magnet with a gradient is a meter for one component of the moment.

To get a large gradient, Stern and Gerlach shaped one pole piece as a sharp knife edge and the other as a groove (a trough) facing it. The field lines crowd together near the edge, so the field grows steeply as you approach it. Silver was heated in an oven, atoms escaped through a small hole, narrow slits trimmed them into a thin beam, and the beam ran along the knife edge and landed on a glass plate at the exit of the magnet. The silver deposit was far too thin to see at first; the experimenters developed it until it became visible and examined it under a microscope. They published the result in 1922.

![Side view of the apparatus. On the left an oven, then a slit, then a long magnet whose upper pole S is a knife edge pointing down and whose lower pole N is a trough. The beam enters along the horizontal beam axis and splits inside the magnet into two paths, one bending up and one bending down. On the screen at the right the paths end in two blue spots labelled mu_z = +mu_B and mu_z = -mu_B. A red dashed band between them marks where classical physics expected a continuous smear. A small arrow at the left marks the vertical z axis.](figures/apparatus.svg)

*Figure 1. The Stern-Gerlach apparatus seen from the side. The atoms reach the plate in two spots; classical physics expected the dashed band.*

How big is the split? Take friendly round numbers. A silver atom has mass $m \approx 1.8\times10^{-25}$ kg, and its magnetic moment is one **Bohr magneton**, $\mu_B \approx 9.3\times10^{-24}$ J/T, the natural unit of magnetism for an atom. Take a gradient of $10^3$ T/m, a tesla per millimetre, and an atom whose moment points straight up. Then

$$
\begin{aligned}
F &= \mu_B\,\frac{dB_z}{dz} \approx (9.3\times10^{-24})(10^3) \\
  &= 9.3\times10^{-21}\ \text{N},\\
a &= F/m \approx 5.2\times10^{4}\ \text{m/s}^2 .
\end{aligned}
$$

That is more than five thousand times the acceleration of gravity, acting on something very light. Atoms streaming out of an oven at about 1300 K move at roughly 600 m/s. Take the magnet to be 3.5 cm long; then each atom spends $t = 0.035/600 \approx 5.8\times10^{-5}$ s between the poles. Under a constant force it falls sideways by

$$
s = \tfrac12 a t^2 \approx 8.8\times10^{-5}\ \text{m} \approx 0.09\ \text{mm} .
$$

An atom with its moment straight down moves the same distance the other way, so the two extremes end up $2s \approx 0.18$ mm apart. The measured separation was about 0.2 mm. The program below repeats the estimate with precise constants, computing the Bohr magneton from the electron's charge and mass and the beam speed from the oven temperature.

```python title="deflection.py"
# The Stern-Gerlach split for silver, from CODATA 2018 constants.
import math
e, h, m_e = 1.602176634e-19, 6.62607015e-34, 9.1093837015e-31
k_B, u = 1.380649e-23, 1.66053906660e-27
mu_B = e * h / (4 * math.pi * m_e)       # Bohr magneton e*hbar/(2 m_e), J/T
assert abs(mu_B - 9.2740100783e-24) < 1e-33   # CODATA's published value
m = 107.8682 * u                         # mass of one silver atom, kg
T = 1300.0                               # oven temperature, K
v = math.sqrt(9 * math.pi * k_B * T / (8 * m))   # mean speed in the beam
grad, L = 1e3, 0.035                     # gradient T/m, magnet length m

F = mu_B * grad                          # force when mu_z = mu_B
a = F / m
t = L / v
s = 0.5 * a * t**2
print(f"mu_B = {mu_B:.4e} J/T   m = {m:.4e} kg   v = {v:.0f} m/s")
print(f"F = {F:.3e} N   a = {a:.3e} m/s^2   t = {t:.3e} s")
print(f"s = {s * 1e3:.3f} mm   two extremes 2s = {2 * s * 1e3:.2f} mm")
```

```text output-of="deflection"
mu_B = 9.2740e-24 J/T   m = 1.7912e-25 kg   v = 595 m/s
F = 9.274e-21 N   a = 5.178e+04 m/s^2   t = 5.881e-05 s
s = 0.090 mm   two extremes 2s = 0.18 mm
```

The precise numbers move each step slightly and land on the same answer: a split of about a fifth of a millimetre, small but easy to see under a microscope.

<Quiz id="q1" />

<Quiz id="q2" />

## Two spots on the plate {#two-spots}

The size of the split agreed with expectations, but its shape did not.

Atoms leave a hot oven with their moments pointing in every direction. Classically, $\mu_z = \mu\cos\alpha$ can then take any value from $-\mu$ to $+\mu$, and since the directions are spread evenly over a sphere, the values of $\cos\alpha$ are spread evenly over that interval. The beam should have smeared into a continuous band of even density, as the dashed region in Figure 1 shows.

<details><summary>Full program: the classical prediction for random directions</summary>

```python title="smear.py"
# Classical prediction: mu_z = mu cos(alpha) for moments pointing in random directions.
import math, random

rng = random.Random(1922)                   # seeded, so every run prints the same
N, BINS = 100_000, 10
counts = [0] * BINS
for _ in range(N):
    x, y, z = (rng.gauss(0, 1) for _ in range(3))   # a random direction in space
    c = z / math.sqrt(x * x + y * y + z * z)         # cos(alpha), between -1 and +1
    counts[min(int((c + 1) / 2 * BINS), BINS - 1)] += 1
for i, n in enumerate(counts):
    lo = -1 + 2 * i / BINS
    bar = "#" * round(n / N * 200)
    print(f"mu_z/mu {lo:+.1f} to {lo + 2 / BINS:+.1f}: {n / N:6.2%}  {bar}")
```

```text output-of="smear"
mu_z/mu -1.0 to -0.8:  9.98%  ####################
mu_z/mu -0.8 to -0.6: 10.05%  ####################
mu_z/mu -0.6 to -0.4: 10.10%  ####################
mu_z/mu -0.4 to -0.2:  9.96%  ####################
mu_z/mu -0.2 to +0.0: 10.08%  ####################
mu_z/mu +0.0 to +0.2:  9.97%  ####################
mu_z/mu +0.2 to +0.4:  9.91%  ####################
mu_z/mu +0.4 to +0.6: 10.11%  ####################
mu_z/mu +0.6 to +0.8:  9.95%  ####################
mu_z/mu +0.8 to +1.0:  9.90%  ####################
```

</details>

Each tenth of the range from $-\mu$ to $+\mu$ receives about a tenth of the atoms, which is the evenly filled band. What Stern and Gerlach saw instead was two spots with nothing between them. Every atom was deflected as if $\mu_z$ were either $+\mu_B$ or $-\mu_B$. Later experiments confirmed that however the atoms are prepared and whichever way the magnet is turned, the same two values come out along the magnet's own axis.

Silver was a lucky choice. A silver atom has 47 electrons. Forty-six of them pair up, and the magnetic moments of each pair cancel, so the moment of the whole atom comes from the one unpaired outer electron. That electron sits in a state with no orbital motion, so the moment is not caused by the electron circling the nucleus. It belongs to the electron itself.

In 1922 nobody knew this. Stern and Gerlach were testing a prediction of Bohr's atomic model, that the orbital angular momentum of an atom could point only in certain directions, and they read their two spots as a confirmation. In 1925 George Uhlenbeck and Samuel Goudsmit proposed that the electron carries an intrinsic angular momentum of its own, its **spin**, and the Stern-Gerlach split was understood afterwards as the first observation of it.

> [!DEFINITION] Spin of the electron
> The electron has an intrinsic angular momentum called spin. Measured along any axis, its component is either $+\hbar/2$ or $-\hbar/2$, and its magnetic moment along that axis is correspondingly $\mp\mu_B$. The sign flips because the electron's charge is negative. This chapter ignores that sign and calls an atom **spin up**, or $+$, when the magnet deflects it toward $+z$.

A quantity that always comes out as one of two values looks very much like a bit. The rest of the chapter builds the model of this two-valued quantity, the qubit, and no experiment in the century since has contradicted it.

<Quiz id="q3" />

## Chains of magnets {#magnets-in-a-row}

From here on we treat the magnet as a black box. Atoms go in through one opening and come out through one of two exits, labelled $+$ and $-$. Call the box $\mathrm{SG}_z$ when its gradient points along $z$, and $\mathrm{SG}_x$ when the same magnet is turned by $90^\circ$ about the beam so that its gradient points along $x$. A stopper can block either exit, and the atoms from the other exit can be sent into another box. Four experiments with such chains tell us almost everything.

**(a) $z$ then $z$.** Keep the $+$ atoms from an $\mathrm{SG}_z$ and send them into a second $\mathrm{SG}_z$. All of them come out of the $+$ exit and none out of the $-$ exit. The measurement is repeatable, so "spin up along $z$" is a condition we can prepare and check.

**(b) $z$ then $x$.** Send the $+z$ atoms into an $\mathrm{SG}_x$ instead. Half come out $+$ and half $-$. Which exit a given atom takes is random; only the ratio is fixed. So far a classical explanation survives: perhaps each atom carries a definite $\mu_z$ and a definite $\mu_x$, and the oven happens to make equal numbers of atoms that are up along $x$ and down along $x$.

**(c) $z$, then $x$, then $z$.** Keep only the $+x$ atoms from (b) and pass them to one more $\mathrm{SG}_z$. Were both values stored in each atom, these atoms were selected as $+z$ by the first box and as $+x$ by the second, so all of them should leave the third box through $+$. The experiment gives half $+$ and half $-$ once more.

![Three chains of Stern-Gerlach boxes drawn as rectangles. Row a: an SG_z box whose minus exit is blocked by a grey bar feeds an SG_z box whose outputs are labelled plus 100 percent and minus 0 percent. Row b: an SG_z box with its minus exit blocked feeds an SG_x box with outputs plus 50 percent and minus 50 percent. Row c: an SG_z box with minus blocked, then an SG_x box with minus blocked, then an SG_z box with outputs plus 50 percent and minus 50 percent.](figures/chains.svg)

*Figure 2. Experiments (a), (b) and (c). Grey bars block an exit. The percentages are for the atoms entering the last box.*

The measurement along $x$ has wiped out what the first box established about $z$. The atom does not carry definite values of $\mu_x$ and $\mu_z$ at the same time; learning one destroys the other. The hidden-values picture that explained (b) fails at (c).

**(d) A tilted box.** Finally, keep the $+z$ atoms and send them into a box tilted by an angle $\theta$ from the $z$ axis, turned within the $xz$-plane. The fraction leaving through $+$ follows

$$
P_+(\theta) = \cos^2\frac{\theta}{2}, \qquad P_-(\theta) = \sin^2\frac{\theta}{2} .
$$

At $\theta = 0$ this gives 1, experiment (a). At $\theta = 90^\circ$ it gives one half, experiment (b). At $\theta = 180^\circ$ the box is an $\mathrm{SG}_z$ turned upside down, and every atom leaves through its $-$ exit, so $P_+ = 0$. The angle inside the cosine is half the tilt of the magnet, which is a clue the model will have to explain.

![A graph of probability against tilt angle from 0 to 360 degrees. A solid blue curve, cos squared of theta over 2, starts at 1, falls to 0 at 180 degrees and climbs back to 1 at 360 degrees. A dashed amber curve, sin squared of theta over 2, does the opposite. Dots mark the solid curve at 0, 90 and 180 degrees with values 1, 0.5 and 0.](figures/tilt-law.svg)

*Figure 3. The fraction of $+z$ atoms leaving a box tilted by $\theta$ through its $+$ exit (solid) and its $-$ exit (dashed).*

<Quiz id="q4" />

## A model that reproduces the magnets {#model}

We now look for the simplest mathematics that reproduces (a) to (d). The [previous chapter](/wavefunctions-tunnelling-and-two-levels) showed that a system restricted to two levels lives in a space of two-component vectors, and the [Born rule](/probability-and-the-born-rule#born-rule) turns such vectors into probabilities. Those two ideas are enough.

> [!DEFINITION] The spin model
> - The state of the spin is a unit vector $|\psi\rangle$ in $\mathbb{C}^2$.
> - Every box $\mathrm{SG}_n$ comes with an orthonormal basis $\{|{+n}\rangle, |{-n}\rangle\}$; each exit has its own vector.
> - An atom in state $|\psi\rangle$ leaves through exit $\pm$ with probability $P(\pm) = |\langle{\pm n}|\psi\rangle|^2$.
> - An atom that leaves through $+$ is afterwards in the state $|{+n}\rangle$, and likewise for $-$.

The last rule is what makes a measurement repeatable: an atom that has just left a $+$ exit is in that exit's vector, so the same box sends it through $+$ again with probability 1.

Start with the $z$ box and choose its basis as the two standard columns,

$$
|{+z}\rangle = \begin{pmatrix}1\\0\end{pmatrix}, \qquad |{-z}\rangle = \begin{pmatrix}0\\1\end{pmatrix},
$$

which are the $|0\rangle$ and $|1\rangle$ of earlier chapters. Experiment (a) checks at once: $|\langle{+z}|{+z}\rangle|^2 = 1$ and $|\langle{-z}|{+z}\rangle|^2 = 0$.

For the $x$ box we need two orthonormal vectors that each have overlap one half with $|{+z}\rangle$. The simplest real choice is

$$
|{\pm x}\rangle = \tfrac{1}{\sqrt2}\big(|{+z}\rangle \pm |{-z}\rangle\big) = \tfrac{1}{\sqrt2}\begin{pmatrix}1\\ \pm1\end{pmatrix},
$$

the basis written $|\pm\rangle$ in the [vectors chapter](/vectors-and-dirac-notation#second-basis). They are orthonormal, since $\langle{+x}|{+x}\rangle = \tfrac12(1 + 1) = 1$ and $\langle{+x}|{-x}\rangle = \tfrac12(1 - 1) = 0$. Experiment (b) follows:

$$
|\langle{+x}|{+z}\rangle|^2 = \Big|\tfrac{1}{\sqrt2}(1\cdot1 + 1\cdot0)\Big|^2 = \tfrac12 ,
$$

and the same for $-x$. In experiment (c) the atoms leave the $x$ box in state $|{+x}\rangle$, so the third box gives $|\langle{+z}|{+x}\rangle|^2 = |1/\sqrt2|^2 = \tfrac12$ for $+z$, and the same for $-z$. The model reproduces the erasure because a measurement overwrites the state with the exit's vector. Whatever the first box established is gone.

Notice what the model says about a $+z$ atom. Its state $|{+z}\rangle$ is one definite vector, and a second $\mathrm{SG}_z$ confirms it every time. It is not one of the two $x$ basis vectors, so an $x$ measurement on it has a genuinely random outcome. It is tempting to say that a $+z$ atom "really" is up or down along $x$ and we just do not know which. Experiment (c) rules out the simplest form of that idea, in which the box merely reads a stored $\mu_x$: reading would leave $\mu_z$ alone and the third box would show $+$ every time. A hidden value that the box disturbs while reading it escapes this argument. The decisive test, in the chapter on Bell's theorem, uses two distant particles, and every model in which each particle carries its own local hidden values fails it.

Now the tilted box. Its basis vectors are

$$
\begin{aligned}
|{+n_\theta}\rangle &= \cos\tfrac\theta2\,|{+z}\rangle + \sin\tfrac\theta2\,|{-z}\rangle,\\
|{-n_\theta}\rangle &= -\sin\tfrac\theta2\,|{+z}\rangle + \cos\tfrac\theta2\,|{-z}\rangle .
\end{aligned}
$$

Each has length 1 because $\cos^2 + \sin^2 = 1$, and they are orthogonal because $\langle{+n_\theta}|{-n_\theta}\rangle = -\cos\tfrac\theta2\sin\tfrac\theta2 + \sin\tfrac\theta2\cos\tfrac\theta2 = 0$. The Born rule gives $P_+ = |\langle{+n_\theta}|{+z}\rangle|^2 = \cos^2\tfrac\theta2$ and $P_- = \sin^2\tfrac\theta2$, which is experiment (d). Three checks confirm the formula: $\theta = 0$ gives $|{+z}\rangle$; $\theta = \pi/2$ gives $\tfrac{1}{\sqrt2}(|{+z}\rangle + |{-z}\rangle) = |{+x}\rangle$; and $\theta = \pi$ gives $|{-z}\rangle$, so "up along the downward axis" is "down along $z$". Because $|\langle a|b\rangle| = |\langle b|a\rangle|$, the order inside the bracket does not matter for probabilities: $+n_\theta$ atoms sent into an $\mathrm{SG}_z$ also leave through $+$ with probability $\cos^2\tfrac\theta2$.

**Why the half angle.** Turning the magnet through a full turn, $2\pi$, leaves it as it was, so the probabilities must be those at 0. Turning it through $\pi$ swaps its exits, so the outcome must be certain the other way. The function $\cos^2(\theta/2)$ takes the values 1, 0, 1 at $0, \pi, 2\pi$, as required. The function $\cos^2\theta$ would return to 1 at $\pi$ and send every up atom through the $+$ exit of an upside-down magnet, which is wrong. The underlying reason is a mismatch of angles: two opposite directions in space, up and down, are represented by two *perpendicular* state vectors. Every angle in the state space is half the angle in the laboratory. The chapter on the Bloch sphere turns this into a picture.

The program below encodes the four rules and runs all four experiments, first as exact Born-rule fractions and then atom by atom for 10,000 atoms through the chain of experiment (c).

```python title="sgchain.py"
# Stern-Gerlach boxes as orthonormal bases: exact Born-rule fractions, then single atoms.
import numpy as np

def up(th):   return np.array([np.cos(th / 2), np.sin(th / 2)])    # |+n> at tilt th
def down(th): return np.array([-np.sin(th / 2), np.cos(th / 2)])   # |-n> at tilt th
def probs(psi, th):                                  # (P+, P-) by the Born rule
    return abs(np.vdot(up(th), psi))**2, abs(np.vdot(down(th), psi))**2
Z, X = 0.0, np.pi / 2

print("(a) z then z:  P+ = %.3f  P- = %.3f" % probs(up(Z), Z))
print("(b) z then x:  P+ = %.3f  P- = %.3f" % probs(up(Z), X))
print("(c) +x into z: P+ = %.3f  P- = %.3f" % probs(up(X), Z))
for deg in (0, 60, 90, 180):
    print(f"(d) tilt {deg:3d}:   P+ = {probs(up(Z), np.radians(deg))[0]:.3f}")

rng = np.random.default_rng(1922)                    # seeded: the same atoms every run
def measure(psi, th):                                # random exit; state becomes its vector
    return (+1, up(th)) if rng.random() < probs(psi, th)[0] else (-1, down(th))
counts = {+1: 0, -1: 0}
for _ in range(10_000):
    sign, psi = measure(up(Z), X)                    # middle box: SG_x
    if sign == +1:                                   # the -x exit is blocked
        sign, psi = measure(psi, Z)
        counts[sign] += 1
print("z, x, z with 10000 atoms: +z", counts[+1], " -z", counts[-1])
```

```text output-of="sgchain"
(a) z then z:  P+ = 1.000  P- = 0.000
(b) z then x:  P+ = 0.500  P- = 0.500
(c) +x into z: P+ = 0.500  P- = 0.500
(d) tilt   0:   P+ = 1.000
(d) tilt  60:   P+ = 0.750
(d) tilt  90:   P+ = 0.500
(d) tilt 180:   P+ = 0.000
z, x, z with 10000 atoms: +z 2525  -z 2477
```

About half of the 10,000 atoms pass the middle box, and those split roughly evenly at the last box. The counts differ from exact halves by a few dozen, the usual scatter of random outcomes.

> [!DEEPER] Going deeper: undoing the middle box
> Suppose in experiment (c) we block neither exit of the $\mathrm{SG}_x$ box and instead bring its two beams back together into one with a second, reversed magnet, keeping no record of which path each atom took. The model says the atom was never measured along $x$. Its state passes through as $|{+z}\rangle = \tfrac{1}{\sqrt2}(|{+x}\rangle + |{-x}\rangle)$, with both parts intact, and an ideal recombiner hands back $|{+z}\rangle$ itself, so the final $\mathrm{SG}_z$ shows $+$ for every atom. Block either path and the last box shows half and half again. The same thing happens with the double slit, where closing one slit destroys the interference pattern. Blocking a path is a measurement; splitting and recombining without a record is not.

<Quiz id="q5" />

## The y direction needs complex numbers {#third-axis}

Up to now all our vectors had real entries. Space, though, has a third direction, and that direction changes the picture.

In our layout the beam travels along $y$, so to measure $\mu_y$ we turn the entire apparatus, oven included, so that the beam runs along $x$ and the gradient points along $y$. Experiment says that this $\mathrm{SG}_y$ splits $+z$ atoms half and half, and it splits $+x$ atoms half and half too. No horizontal direction is special.

Write $|{+y}\rangle = a|{+z}\rangle + b|{-z}\rangle$. The half-and-half split against the $z$ basis requires $|a|^2 = |b|^2 = \tfrac12$. If $a$ and $b$ are real, each is $\pm 1/\sqrt2$, and then $|{+y}\rangle$ is $\pm|{+x}\rangle$ or $\pm|{-x}\rangle$. Its overlap with $|{+x}\rangle$ squared is then 1 or 0, never one half. No real vector satisfies both conditions.

Complex entries give more freedom. Multiplying a state by a phase $e^{i\alpha}$ changes no probability, since $|e^{i\alpha}c|^2 = |c|^2$, so the [global phase](/complex-numbers-and-phase) can be chosen to make $a$ real: $a = 1/\sqrt2$ and $b = e^{i\delta}/\sqrt2$, with only the relative phase $\delta$ left unknown. Then

$$
\begin{aligned}
\langle{+x}|{+y}\rangle &= \tfrac{1}{\sqrt2}\Big(\tfrac{1}{\sqrt2} + \tfrac{1}{\sqrt2}e^{i\delta}\Big) = \frac{1 + e^{i\delta}}{2},\\
|\langle{+x}|{+y}\rangle|^2 &= \frac{2 + 2\cos\delta}{4} = \cos^2\frac\delta2 ,
\end{aligned}
$$

using $|1 + e^{i\delta}|^2 = 2 + 2\cos\delta$. This must equal one half, so $\cos\delta = 0$, $\delta = \pm\pi/2$ and $e^{i\delta} = \pm i$. The two signs give the two exits:

$$
|{\pm y}\rangle = \tfrac{1}{\sqrt2}\big(|{+z}\rangle \pm i\,|{-z}\rangle\big) = \tfrac{1}{\sqrt2}\begin{pmatrix}1\\ \pm i\end{pmatrix}.
$$

To check that they are orthogonal, remember that a bra conjugates its entries: $\langle{+y}| = \tfrac{1}{\sqrt2}(\langle{+z}| - i\langle{-z}|)$. Then $\langle{+y}|{-y}\rangle = \tfrac12\big(1\cdot1 + (-i)(-i)\big) = \tfrac12(1 + i^2) = 0$. Forgetting the conjugate gives $\tfrac12(1 + i(-i)) = 1$, which would wrongly make the two exits the same state.

Three bases in which every vector of one has overlap one half with every vector of another are called **mutually unbiased**. Three perpendicular directions in space need three mutually unbiased bases. The real plane holds only two, a pair of perpendicular axes and the pair turned $45^\circ$ from them, while $\mathbb{C}^2$ holds three. The $i$ is forced on us by the experiment. It has the same root as the [phase of matter waves](/the-schrodinger-equation): amplitudes carry a phase, a point on the unit circle of the complex plane.

For a box pointing in a general direction, with polar angle $\theta$ measured from $z$ and azimuth $\varphi$ measured from $x$, the $+$ vector is

$$
|{+n}\rangle = \cos\tfrac\theta2\,|{+z}\rangle + e^{i\varphi}\sin\tfrac\theta2\,|{-z}\rangle .
$$

At $\varphi = 0$ this is the tilted vector of the last section, and at $\theta = \pi/2$, $\varphi = \pm\pi/2$ it is $|{\pm y}\rangle$. The chapter on the Bloch sphere is built on this formula.

<details><summary>Full program: searching for the y state, and the six states side by side</summary>

```python title="ystate.py"
# Which relative phase delta makes (1, e^{i delta})/sqrt(2) split +x atoms half and half?
import numpy as np

s = 1 / np.sqrt(2)
plus_x = np.array([s, s])
for deg in range(0, 181, 30):
    y = np.array([s, s * np.exp(1j * np.radians(deg))])
    print(f"delta = {deg:3d} deg   |<+x|+y>|^2 = {abs(np.vdot(plus_x, y))**2:.3f}")

# |<a|b>|^2 for all six spin states: 1 on the diagonal, 0 for partners, 1/2 elsewhere
states = {"+z": [1, 0], "-z": [0, 1], "+x": [s, s], "-x": [s, -s],
          "+y": [s, 1j * s], "-y": [s, -1j * s]}
print("    " + "".join(f"{b:>6}" for b in states))
for a, va in states.items():
    row = [abs(np.vdot(va, vb))**2 for vb in states.values()]
    print(f"{a:>4}" + "".join(f"{p:6.2f}" for p in row))
```

```text output-of="ystate"
delta =   0 deg   |<+x|+y>|^2 = 1.000
delta =  30 deg   |<+x|+y>|^2 = 0.933
delta =  60 deg   |<+x|+y>|^2 = 0.750
delta =  90 deg   |<+x|+y>|^2 = 0.500
delta = 120 deg   |<+x|+y>|^2 = 0.250
delta = 150 deg   |<+x|+y>|^2 = 0.067
delta = 180 deg   |<+x|+y>|^2 = 0.000
        +z    -z    +x    -x    +y    -y
  +z  1.00  0.00  0.50  0.50  0.50  0.50
  -z  0.00  1.00  0.50  0.50  0.50  0.50
  +x  0.50  0.50  1.00  0.00  0.50  0.50
  -x  0.50  0.50  0.00  1.00  0.50  0.50
  +y  0.50  0.50  0.50  0.50  1.00  0.00
  -y  0.50  0.50  0.50  0.50  0.00  1.00
```

</details>

The scan shows the overlap falling from 1 at $\delta = 0$ (the vector $|{+x}\rangle$ itself) to 0 at $\delta = 180^\circ$ (the vector $|{-x}\rangle$), passing one half only at $90^\circ$. The table shows the three bases at once: every state has overlap 1 with itself, 0 with its partner, and one half with the other four.

<Quiz id="q6" />

## Spin operators and the Pauli matrices {#spin-operators}

A measurement has a list of possible values and a basis of exit states. A Hermitian matrix packages both: by the [spectral decomposition](/matrices-as-transformations#spectral), it is the sum of its eigenvalues times the projectors onto its eigenvectors. The spin component along $z$ has values $\pm\hbar/2$ and exit states $|{\pm z}\rangle$, so

$$
\begin{aligned}
S_z &= \frac\hbar2\Big(|{+z}\rangle\langle{+z}| - |{-z}\rangle\langle{-z}|\Big)\\
&= \frac\hbar2\begin{pmatrix}1&0\\0&-1\end{pmatrix} = \frac\hbar2 Z .
\end{aligned}
$$

The same recipe with the $x$ states gives

$$
\begin{aligned}
S_x &= \frac\hbar2\cdot\frac12\left[\begin{pmatrix}1&1\\1&1\end{pmatrix} - \begin{pmatrix}1&-1\\-1&1\end{pmatrix}\right]\\
&= \frac\hbar2\begin{pmatrix}0&1\\1&0\end{pmatrix} = \frac\hbar2 X .
\end{aligned}
$$

For $y$ the projectors are $|{+y}\rangle\langle{+y}| = \tfrac12\begin{pmatrix}1&-i\\i&1\end{pmatrix}$ and $|{-y}\rangle\langle{-y}| = \tfrac12\begin{pmatrix}1&i\\-i&1\end{pmatrix}$, and their difference gives $S_y = \tfrac\hbar2\begin{pmatrix}0&-i\\i&0\end{pmatrix} = \tfrac\hbar2 Y$. As a check, $Y(1, i)^T = (-i\cdot i,\ i\cdot 1)^T = (1, i)^T$, so $(1, i)^T$ is an eigenvector of $Y$ with eigenvalue $+1$, as $|{+y}\rangle$ should be.

So the spin vector is $\vec S = \tfrac\hbar2(X, Y, Z)$. The Pauli matrices, met earlier as plain matrices, are the components of the electron's angular momentum, and that is the job Pauli introduced them for.

The products $XY = iZ$ and $YX = -iZ$ give the commutator

$$
\begin{aligned}
[S_x, S_y] &= \frac{\hbar^2}{4}(XY - YX)\\
&= \frac{\hbar^2}{4}\cdot 2iZ = i\hbar\,S_z ,
\end{aligned}
$$

and in the same way $[S_y, S_z] = i\hbar S_x$ and $[S_z, S_x] = i\hbar S_y$. Operators that do not commute have no complete set of shared eigenvectors. A state certain to give a definite value of both $S_x$ and $S_z$ would need to be an eigenvector of $X$ and of $Z$ at once, and their eigenvectors, $|{\pm x}\rangle$ and $|{\pm z}\rangle$, have none in common. This is the algebraic form of experiment (c).

The operators also give averages. For the tilted state $|{+n_\theta}\rangle$ the expectation value of $S_z$ is

$$
\langle S_z\rangle = \frac\hbar2\Big(\cos^2\tfrac\theta2 - \sin^2\tfrac\theta2\Big) = \frac\hbar2\cos\theta ,
$$

and similarly $\langle S_x\rangle = \tfrac\hbar2\sin\theta$ and $\langle S_y\rangle = 0$. The average spin vector $\tfrac\hbar2(\sin\theta, 0, \cos\theta)$ points along the tilt, just like a classical arrow. At $\theta = 60^\circ$, three quarters of the atoms come out $+\hbar/2$ and one quarter $-\hbar/2$, so $\langle S_z\rangle = (\tfrac34 - \tfrac14)\tfrac\hbar2 = \hbar/4$. Yet each single measurement still gives $\pm\hbar/2$, which equals $\tfrac\hbar2\cos\theta$ only when $\theta = 0$ or $\pi$. Only the average behaves like the classical arrow.

```python title="spinops.py"
# Spin operators built from their eigenvectors (units of hbar/2), checked against Pauli.
import numpy as np

s = 1 / np.sqrt(2)
kets = {"x": ([s, s], [s, -s]), "y": ([s, 1j * s], [s, -1j * s]), "z": ([1, 0], [0, 1])}
def proj(v):                                     # the projector |v><v|
    v = np.array(v, dtype=complex)
    return np.outer(v, v.conj())
S = {a: proj(p) - proj(m) for a, (p, m) in kets.items()}   # S_a in units of hbar/2
X, Y, Z = np.array([[0, 1], [1, 0]]), np.array([[0, -1j], [1j, 0]]), np.diag([1, -1])
print("S_x, S_y, S_z match X, Y, Z:", all(np.allclose(S[a], P) for a, P in zip("xyz", (X, Y, Z))))
print("XY = iZ:", np.allclose(X @ Y, 1j * Z), "  YX = -iZ:", np.allclose(Y @ X, -1j * Z))
Sx, Sy, Sz = (S[a] / 2 for a in "xyz")           # hbar = 1
print("[S_x, S_y] = i S_z:", np.allclose(Sx @ Sy - Sy @ Sx, 1j * Sz))
vals, vecs = np.linalg.eigh(Y)
print("eigenvalues of Y:", " ".join(f"{v:+.0f}" for v in vals),
      "  Y(1, i) = (1, i):", np.allclose(Y @ [1, 1j], [1, 1j]))
th = np.radians(60)
psi = np.array([np.cos(th / 2), np.sin(th / 2)])
for a in "xyz":
    print(f"<S_{a}> at 60 degrees = {np.vdot(psi, S[a] @ psi).real + 0.0:+.3f} hbar/2")
```

```text output-of="spinops"
S_x, S_y, S_z match X, Y, Z: True
XY = iZ: True   YX = -iZ: True
[S_x, S_y] = i S_z: True
eigenvalues of Y: -1 +1   Y(1, i) = (1, i): True
<S_x> at 60 degrees = +0.866 hbar/2
<S_y> at 60 degrees = +0.000 hbar/2
<S_z> at 60 degrees = +0.500 hbar/2
```

<Quiz id="q7" />

## Polarised light obeys the same rules {#polarisation}

The rules above say nothing about magnets. Any system with two outcomes per measurement that obeys the same rules is described by the same vectors, and light offers one you can try at home.

A **polariser** passes the part of the light's electric field that lies along its axis and blocks the perpendicular part. A single photon either passes or is absorbed, so a polariser is a two-outcome measurement. Take as basis the horizontal and vertical states $|H\rangle$ and $|V\rangle$. A photon polarised at angle $\alpha$ from horizontal has the state $|\alpha\rangle = \cos\alpha\,|H\rangle + \sin\alpha\,|V\rangle$, and the perpendicular state is $|\alpha^\perp\rangle = -\sin\alpha\,|H\rangle + \cos\alpha\,|V\rangle$.

A photon in state $|\alpha\rangle$ meets a polariser at angle $\beta$. By the Born rule it passes with probability

$$
\begin{aligned}
P &= |\langle\beta|\alpha\rangle|^2\\
&= (\cos\beta\cos\alpha + \sin\beta\sin\alpha)^2\\
&= \cos^2(\beta - \alpha).
\end{aligned}
$$

For a beam of many photons this is **Malus's law**, $I = I_0\cos^2(\beta - \alpha)$, which Étienne-Louis Malus found in 1809, the same work in which he discovered that reflection polarises light. The Born rule explains it photon by photon. The angle here is the full $\beta - \alpha$ instead of a half angle because $|H\rangle$ and $|V\rangle$, the two perpendicular states, are $90^\circ$ apart in space, whereas spin up and spin down are $180^\circ$ apart. The vectors are the same; only the dictionary from physical angle to state angle differs.

**Three polarisers.** Start with unpolarised light of intensity 1. A polariser at $0^\circ$ passes half of it and leaves every surviving photon in $|H\rangle$. A second polariser at $90^\circ$ passes $|\langle V|H\rangle|^2 = 0$, so the crossed pair is dark. Now slide a third polariser at $45^\circ$ between them. It passes $\cos^2 45^\circ = \tfrac12$ of the light, leaving the state $\tfrac{1}{\sqrt2}(|H\rangle + |V\rangle)$, and the last polariser then passes $|\langle V|45^\circ\rangle|^2 = \tfrac12$ of what arrives. The intensities along the chain are $\tfrac12$, $\tfrac14$ and $\tfrac18$, so

$$
\tfrac12\cdot\tfrac12\cdot\tfrac12 = \tfrac18
$$

of the light gets through where none did before. Adding a filter lets more light through, for the same reason that the middle $\mathrm{SG}_x$ box in experiment (c) brings back atoms with spin down along $z$. You can see this with three pairs of polarising sunglasses.

![Two rows of polarising filters drawn as discs with a line showing each axis. Row i: unpolarised light of intensity 1 meets a filter at 0 degrees, leaving 1/2, then a filter at 90 degrees, leaving 0. Row ii: intensity 1 meets filters at 0, 45 and 90 degrees, leaving 1/2, then 1/4, then 1/8.](figures/polarisers.svg)

*Figure 4. Crossed polarisers block everything; a third one at 45 degrees placed between them lets an eighth of the light through.*

The $y$ states have a partner in light too. The **circular** polarisations, in one common convention $|R\rangle = \tfrac{1}{\sqrt2}(|H\rangle + i|V\rangle)$ and $|L\rangle = \tfrac{1}{\sqrt2}(|H\rangle - i|V\rangle)$, describe light whose field vector rotates as it travels. The factor $i$ is a delay of a quarter of an oscillation between the horizontal and vertical parts, which a quarter-wave plate produces. The table lines up the two systems.

| | Electron spin | Photon polarisation |
|---|---|---|
| standard states | $\lvert{+z}\rangle, \lvert{-z}\rangle$ | $\lvert H\rangle, \lvert V\rangle$ |
| equal mix, real signs | $\lvert{\pm x}\rangle$ | $\pm45^\circ$ linear |
| equal mix with $\pm i$ | $\lvert{\pm y}\rangle$ | $\lvert R\rangle, \lvert L\rangle$ |
| instrument | magnet with a gradient | polarising filter or birefringent crystal |
| physical angle between the two states | $180^\circ$ | $90^\circ$ |
| pass probability at physical angle $\theta$ | $\cos^2(\theta/2)$ | $\cos^2\theta$ |

```python title="polarisers.py"
# Photons through polarisers: Malus's law from the Born rule, and three filters in a row.
import math, random

def ket(deg):                                  # |alpha> = cos(alpha)|H> + sin(alpha)|V>
    a = math.radians(deg)
    return (math.cos(a), math.sin(a))
def p_pass(state, deg):                        # Born rule |<beta|alpha>|^2, real states
    b = ket(deg)
    return (b[0] * state[0] + b[1] * state[1]) ** 2

assert abs(p_pass(ket(30), 0) - math.cos(math.radians(30)) ** 2) < 1e-12   # Malus
rng = random.Random(1809)                      # unpolarised: random angle per photon
N = 100_000
avg = sum(p_pass(ket(rng.uniform(0, 180)), 0) for _ in range(N)) / N
print(f"unpolarised light through 0 deg: {avg:.3f}")
def chain(angles):                             # intensity after each filter
    I, state, out = 0.5, ket(angles[0]), [0.5]
    for deg in angles[1:]:
        I *= p_pass(state, deg)
        state = ket(deg)
        out.append(I)
    return out
for angles in ([0, 90], [0, 45, 90], [0, 30, 60, 90]):
    print(f"{str(angles):15}", "  ".join(f"{I:.4f}" for I in chain(angles)))
```

```text output-of="polarisers"
unpolarised light through 0 deg: 0.499
[0, 90]         0.5000  0.0000
[0, 45, 90]     0.5000  0.2500  0.1250
[0, 30, 60, 90] 0.5000  0.3750  0.2813  0.2109
```

The last line goes one step further: three steps of $30^\circ$ instead of two of $45^\circ$ let through more, because each step loses less.

<Quiz id="q8" />

## What a qubit is {#qubit}

Everything above can now be said in one definition.

> [!DEFINITION] Qubit
> A **qubit** is a two-level physical system described by the rules of this chapter: its state is a unit vector in $\mathbb{C}^2$, each measurement comes with an orthonormal basis, and outcomes follow the Born rule. Its standard basis is written $|0\rangle, |1\rangle$.

The electron spin is a qubit with $|0\rangle = |{+z}\rangle$ and $|1\rangle = |{-z}\rangle$. Photon polarisation is a qubit with $|0\rangle = |H\rangle$ and $|1\rangle = |V\rangle$. So are the lowest two energy levels of an atom, or of a superconducting circuit cooled until only those two matter; there the standard basis is the two energy eigenstates, as in the [two-level systems](/wavefunctions-tunnelling-and-two-levels) of the previous chapter. The mathematics is the same in every case, which is why a quantum algorithm can be written without saying what the qubits are made of.

A popular slogan says that a qubit can be "0 and 1 at the same time". Look at what the slogan describes. The state $|{+x}\rangle = \tfrac{1}{\sqrt2}(|0\rangle + |1\rangle)$ is perfectly definite: the atom is spin up along $x$, and an $\mathrm{SG}_x$ box confirms it every single time. It gives a random answer only to the $z$ question, because it is not one of the $z$ basis states. The slogan confuses being definite in one basis with being indefinite in another. A better picture is this: a qubit's state is a direction, a measurement asks a yes-or-no question about a direction, and the answer is random unless the question is lined up with the state.

Compared with a classical bit, a qubit has far more states, a whole continuum of directions, and measuring along one axis disturbs what another axis would show, which has no classical counterpart. But a measurement extracts exactly one bit, one of two exits, and afterwards the state has been replaced by the exit's vector. The two continuous numbers that describe the state cannot be read off a single qubit. Quantum algorithms have to work within that limit, and much of this series is about how they do it.

## A last exercise {#exercise}

An atom leaves the $+$ exit of an $\mathrm{SG}_x$ box and enters a box tilted by $60^\circ$ from $z$ in the $xz$-plane. What is the probability that it leaves through $+$?

> [!SOLUTION] Show solution
> 1. The atom's state is $|{+x}\rangle = |{+n_{90^\circ}}\rangle$, and the box measures in the basis of $|{+n_{60^\circ}}\rangle$.
> 2. Their bracket is
>
>    $$
>    \begin{aligned}
>    &\langle{+n_{60^\circ}}|{+x}\rangle\\
>    &\quad= \tfrac{1}{\sqrt2}\big(\cos 30^\circ + \sin 30^\circ\big)\\
>    &\quad\approx \tfrac{1}{\sqrt2}(0.866 + 0.5) \approx 0.966 .
>    \end{aligned}
>    $$
>
> 3. Squaring gives $P_+ \approx 0.933$.
> 4. As a check, the two directions are $30^\circ$ apart in the laboratory, so the half-angle law gives $\cos^2 15^\circ \approx 0.933$, the same number. The rule $P_+ = \cos^2(\text{angle}/2)$ holds between any two directions in the plane, which is what the Bloch sphere will make visible.

## Sources {#sources}

- W. Gerlach and O. Stern, "Der experimentelle Nachweis der Richtungsquantelung im Magnetfeld", *Zeitschrift für Physik* 9, 349-352 (1922).
- G. E. Uhlenbeck and S. Goudsmit, "Ersetzung der Hypothese vom unmechanischen Zwang durch eine Forderung bezüglich des inneren Verhaltens jedes einzelnen Elektrons", *Die Naturwissenschaften* 13, 953-954 (1925).
- É.-L. Malus, "Sur une propriété de la lumière réfléchie", *Mémoires de physique et de chimie de la Société d'Arcueil* 2, 145-158 (1809).
- E. Tiesinga, P. J. Mohr, D. B. Newell and B. N. Taylor, "CODATA recommended values of the fundamental physical constants: 2018", *Reviews of Modern Physics* 93, 025010 (2021).
