---
title: "Tunnelling, Wavefunctions as Vectors and Two-Level Systems"
slug: "wavefunctions-tunnelling-and-two-levels"
date: "2026-12-24"
updated: "2026-12-24"
description: "What a superposition of two energy levels does in time, operators and the uncertainty principle, how a particle crosses a barrier it cannot climb, why a wavefunction is a vector moved by a unitary matrix, and how two levels of a real system become a qubit driven by Rabi oscillation."
tags: [quantum-computing, physics, superposition, uncertainty-principle, tunnelling, hilbert-space, unitary-evolution, rabi-oscillation, qubit]
series: "quantum-computing"
series_order: 12
teaches: [qc-superposition-in-time, qc-superposition-vs-mixture, qc-expectation-integrals, qc-momentum-operator, qc-hamiltonian-operator, qc-quantisation-as-eigenvalue-problem, qc-uncertainty-principle, qc-zero-point-energy, qc-tunnelling, qc-tunnelling-leakage, qc-wavefunction-as-vector, qc-function-inner-product, qc-energy-basis-born-rule, qc-hamiltonian-matrix, qc-time-evolution-operator, qc-two-level-system, qc-anharmonicity, qc-rabi-oscillation, qc-pi-pulse]
mentions: [qc-schrodinger-equation, qc-particle-in-a-box, qc-stationary-states, qc-born-rule, qc-hermitian-matrix, qc-unitary-matrix, qc-functions-of-matrices, qc-pauli-matrices, qc-global-and-relative-phase, qc-bloch-sphere, qc-decoherence, qc-uncertainty-relation, qc-unitary-evolution, qc-qubit-definition]
prerequisites: [the-schrodinger-equation, matrices-as-transformations, probability-and-the-born-rule]
merged_from: []
---

[The previous chapter](/the-schrodinger-equation) solved the Schrödinger equation for an electron trapped in a box of width $L$. Its stationary states are standing waves $\varphi_n(x) = \sqrt{2/L}\,\sin(n\pi x/L)$ with energies $E_n = n^2E_1$, and each one changes in time only by turning its phase, $\varphi_n(x)\,e^{-iE_nt/\hbar}$. For a box 1 nm wide the ground energy is $E_1 = 0.376$ eV. This chapter asks what happens to everything else. A sum of stationary states moves; the quantities we measure become operators; a wave leaks through a wall it does not have the energy to climb; and the whole description can be rewritten as a list of coefficients that a unitary matrix carries forward in time. Keep two entries of that column and you have a qubit.

The programs are small learning models written with NumPy; real physics and quantum software is built on tested numerical libraries.

## Superpositions that move {#interference-in-time}

The Schrödinger equation is linear: if two functions solve it, so does any combination of them with constant complex coefficients. A stationary state is therefore a special case, and the general state of the box is a sum of them. The simplest sum that does something uses the two lowest levels:

$$
\psi(x,t) = c_1\varphi_1(x)\,e^{-iE_1t/\hbar} + c_2\varphi_2(x)\,e^{-iE_2t/\hbar}.
$$

Take $c_1$ and $c_2$ real. The total probability $\int|\psi|^2\,dx$ comes out as $c_1^2 + c_2^2$, because the mixed terms contain $\int\varphi_1\varphi_2\,dx$, which is zero. So the state is normalised when $c_1^2 + c_2^2 = 1$, and that total does not depend on time.

The density at a single point is another matter. Squaring the sum and using $e^{i\theta} + e^{-i\theta} = 2\cos\theta$ gives

$$
\begin{aligned}
|\psi|^2 &= c_1^2\varphi_1^2 + c_2^2\varphi_2^2 \\
&\quad + 2c_1c_2\,\varphi_1\varphi_2\cos(\omega_{21}t),
\end{aligned}
$$

where $\omega_{21} = (E_2 - E_1)/\hbar$. The first two terms never change. All of the motion is in the third one, the **interference term**, which oscillates at the difference of the two frequencies. Its shape is the product $\varphi_1\varphi_2$. The ground state $\varphi_1$ is a single positive hump, while $\varphi_2$ rises above zero in the left half and dips below zero in the right half. Their product therefore has the sign of $\varphi_2$: above zero on the left, below zero on the right. At $t = 0$ the interference term piles density onto the left half and takes it from the right. Half a period later the cosine is $-1$ and the lump sits on the right. The probability sloshes from wall to wall and back with period

$$
T_{21} = \frac{2\pi}{\omega_{21}} = \frac{h}{E_2 - E_1}.
$$

![Three panels show the probability density across a box from 0 to L for an equal superposition of the two lowest states. At t = 0 a tall lump sits in the left half, which holds 92 percent of the probability. At a quarter period the density is symmetric with two equal humps and 50 percent in each half. At half a period the lump sits on the right, and the left half holds 8 percent. A dashed orange curve, the same in all three panels, is the density of a mixture of the two states; in the middle panel it lies exactly under the solid curve.](figures/slosh.svg)

*Figure 1. The density of $(\varphi_1 + \varphi_2)/\sqrt2$ at three times (solid), and the density of a mixture of the two states (dashed), which never moves.*

For the equal superposition $c_1 = c_2 = 1/\sqrt2$, integrating the density over the left half of the box gives

$$
P_{\text{left}}(t) = \frac12 + \frac{4}{3\pi}\cos(\omega_{21}t),
$$

so the left half holds 92.4% of the probability at $t = 0$ and 7.6% half a period later. The average position swings between $0.32L$ and $0.68L$.

With friendly numbers, put an electron in the 1 nm box. Since $E_n = n^2E_1$, the gap is $E_2 - E_1 = 3E_1 = 1.13$ eV. Planck's constant in electron-volt units is $h = 4.136\times10^{-15}$ eV s, so

$$
T_{21} = \frac{4.136\times10^{-15}\ \text{eV s}}{1.13\ \text{eV}} = 3.7\times10^{-15}\ \text{s}.
$$

The electron's probability crosses the box and comes back about 270 trillion times a second. The program below computes the same numbers and integrates the density on a grid.

```python title="slosh.py"
import numpy as np

h, hc, mc2 = 4.135667696e-15, 1239.84198, 0.51099895e6   # eV s, eV nm, eV
L = 1.0                                                   # box width in nm

def E(n):                                   # E_n = n^2 h^2 / (8 m L^2)
    return (n * hc / (2 * L)) ** 2 / (2 * mc2)

dE = E(2) - E(1)
T = h / dE
print(f"E1 = {E(1):.3f} eV, E2 - E1 = {dE:.3f} eV, light at {hc / dE:.0f} nm")
print(f"T21 = {T:.2e} s, {1 / T:.2e} round trips per second")

x = np.linspace(0, L, 20001)
phi1 = np.sqrt(2 / L) * np.sin(np.pi * x / L)
phi2 = np.sqrt(2 / L) * np.sin(2 * np.pi * x / L)
left = x <= L / 2
for frac in (0, 0.25, 0.5):
    psi = (phi1 + phi2 * np.exp(-2j * np.pi * frac)) / np.sqrt(2)
    rho = abs(psi) ** 2
    print(f"t = {frac:.2f} T21: P(left half) = {np.trapezoid(rho[left], x[left]):.3f},"
          f" <x> = {np.trapezoid(x * rho, x):.3f} nm")
mix = (phi1 ** 2 + phi2 ** 2) / 2           # "E1 or E2, we do not know"
print(f"mixture at every t: P(left half) = {np.trapezoid(mix[left], x[left]):.3f}")
```

```text id="slosh-out"
E1 = 0.376 eV, E2 - E1 = 1.128 eV, light at 1099 nm
T21 = 3.67e-15 s, 2.73e+14 round trips per second
t = 0.00 T21: P(left half) = 0.924, <x> = 0.320 nm
t = 0.25 T21: P(left half) = 0.500, <x> = 0.500 nm
t = 0.50 T21: P(left half) = 0.076, <x> = 0.680 nm
mixture at every t: P(left half) = 0.500
```

**Where light comes from.** The electron carries charge, so a sloshing probability is an oscillating charge, and an oscillating charge radiates at its own frequency. That frequency is $\nu = 1/T_{21}$, which is the same as

$$
h\nu = E_2 - E_1,
$$

the rule Bohr wrote down for the light an atom emits when it [jumps between levels](/why-classical-physics-failed#hydrogen). For the 1 nm box the light has a wavelength of about 1100 nm, in the infrared. This gives a picture of a quantum jump: as long as both levels are occupied, the interference term emits light, the radiation carries energy away, and $c_2$ shrinks until the electron sits in $\varphi_1$. The picture is incomplete, though. An electron that is exactly in $\varphi_2$ has no interference term at all, so by this argument it would never radiate, yet excited atoms do decay. Explaining that decay requires treating the electromagnetic field itself as a quantum system.

**Superposition versus a mixture.** It is tempting to read $\psi$ as "the electron has energy $E_1$ or $E_2$, and we do not know which". If that were the meaning, the density would be the average of the two densities, $c_1^2\varphi_1^2 + c_2^2\varphi_2^2$, with no interference term and nothing that moves. The program prints exactly this for the mixture: one half of the probability in each half of the box at every moment. The difference is the order of operations. Amplitudes add first and are squared afterwards, which produces the cross term, while ignorance adds probabilities that have already been squared. Experiments side with the amplitudes: atoms prepared in superpositions emit light at the difference frequency, which a mixture cannot do.

<Quiz id="q1" />

<Quiz id="q2" />

## Operators and expectation values {#operators}

A particle in a superposition has no single position or momentum, so the useful questions are about averages and spreads. For position this is ordinary probability: $|\psi|^2$ is a density, and its [mean](/probability-and-the-born-rule#expectation) is

$$
\langle x\rangle = \int \psi^*(x)\,x\,\psi(x)\,dx .
$$

Writing $x$ sandwiched between $\psi^*$ and $\psi$ looks fussy for position, but it is the pattern that works for momentum, where no density of momentum is in sight.

The clue is the plane wave $e^{ikx}$, which by de Broglie has momentum $p = \hbar k$. Differentiating it gives

$$
-i\hbar\frac{\partial}{\partial x}e^{ikx} = \hbar k\,e^{ikx} = p\,e^{ikx}.
$$

So $-i\hbar\,\partial/\partial x$ returns the plane wave multiplied by its momentum. Any wavefunction can be built by adding plane waves of many wavenumbers $k$, and the derivative acts on each one separately, pulling out each one's momentum. This motivates the definitions

> [!DEFINITION] Position, momentum and energy operators
> The **position operator** $\hat x$ multiplies a wavefunction by $x$. The **momentum operator** is $\hat p = -i\hbar\,\partial/\partial x$. The **Hamiltonian** is the energy operator, kinetic plus potential:
> $$\hat H = \frac{\hat p^2}{2m} + V(\hat x) = -\frac{\hbar^2}{2m}\frac{\partial^2}{\partial x^2} + V(x).$$
> The expectation value of an operator $\hat A$ is $\langle A\rangle = \int\psi^*\,\hat A\psi\,dx$, so $\langle p\rangle = \int\psi^*(-i\hbar\,\psi')\,dx$.

A hat on a symbol says it is an operator, something that acts on a function and produces a new function. With it, both Schrödinger equations become short:

$$
i\hbar\frac{\partial\psi}{\partial t} = \hat H\psi, \qquad \hat H\varphi = E\varphi.
$$

The second one has the form of an [eigenvalue equation](/matrices-as-transformations#eigen). The Hamiltonian plays the part of a matrix, the stationary state $\varphi$ is its eigenvector, and the energy $E$ is the eigenvalue. So the energies a system may have are exactly the eigenvalues of $\hat H$, and finding the quantised levels means solving an eigenvalue problem. Schrödinger said as much in the title of his first paper on the equation in 1926, "Quantisation as an Eigenvalue Problem".

**Momentum in the box.** The box states are real and vanish at the walls, so

$$
\langle p\rangle = -i\hbar\int_0^L\varphi_n\varphi_n'\,dx = -i\hbar\left[\tfrac12\varphi_n^2\right]_0^L = 0 .
$$

A standing wave is an equal mix of a wave moving left and a wave moving right, so the average momentum is zero. The particle is not at rest, however. For the square, use $\varphi_n'' = -k_n^2\varphi_n$ with $k_n = n\pi/L$:

$$
\langle p^2\rangle = -\hbar^2\int_0^L\varphi_n\varphi_n''\,dx = \hbar^2k_n^2 = \frac{n^2\pi^2\hbar^2}{L^2}.
$$

Divided by $2m$ this is exactly $E_n$, as it must be, because the potential is zero inside the box and all the energy is kinetic. The spread of momentum is $\Delta p = \sqrt{\langle p^2\rangle - \langle p\rangle^2} = n\pi\hbar/L$. An average of zero with a large spread means that individual momentum measurements scatter widely: typical results have size about $\hbar k_n$, some positive (moving right) and some negative (moving left), and their mean square is $\hbar^2k_n^2$.

### The uncertainty principle {#uncertainty}

A wave with a single wavelength fills all of space. To build a lump confined to a small region you must add many wavelengths, and by de Broglie many wavelengths means many momenta. The narrower the lump, the wider the spread of momenta. Heisenberg drew this conclusion in 1927, and Kennard proved it the same year in its exact form:

$$
\Delta x\,\Delta p \ge \frac{\hbar}{2},
$$

where $\Delta x$ and $\Delta p$ are standard deviations. A later chapter proves it for any pair of observables; here we check it on the box.

For the ground state, symmetry gives $\langle x\rangle = L/2$, and an integral gives $\langle x^2\rangle = L^2\left(\tfrac13 - \tfrac{1}{2\pi^2}\right)$. So

$$
\begin{aligned}
\Delta x &= L\sqrt{\tfrac{1}{12} - \tfrac{1}{2\pi^2}} = 0.181L,\\
\Delta x\,\Delta p &= 0.181L\cdot\frac{\pi\hbar}{L} = 0.57\,\hbar .
\end{aligned}
$$

That is larger than $0.5\hbar$, as the principle requires, and not by much: the ground state of the box is close to the most compact state possible.

<details><summary>Full program</summary>

```python title="uncertainty.py"
import numpy as np

L, hbar = 1.0, 1.0                           # units: box width 1, hbar 1
x = np.linspace(0, L, 200001)
dx = x[1] - x[0]

def integ(f):
    return np.trapezoid(f, x)

def spreads(psi):
    """<x>, Delta x, <p> and Delta p of a wavefunction sampled on the grid."""
    d1 = np.gradient(psi, dx)                # psi'
    d2 = np.gradient(d1, dx)                 # psi''
    mx = integ(np.conj(psi) * x * psi).real
    sx = np.sqrt(integ(np.conj(psi) * x ** 2 * psi).real - mx ** 2)
    mp = integ(np.conj(psi) * (-1j * hbar) * d1)       # p acts as -i hbar d/dx
    mp2 = integ(np.conj(psi) * (-hbar ** 2) * d2).real
    return mx, sx, abs(mp), np.sqrt(mp2 - abs(mp) ** 2)

for n in (1, 2, 3):
    phi = np.sqrt(2 / L) * np.sin(n * np.pi * x / L) + 0j
    mx, sx, mp, sp = spreads(phi)
    print(f"n = {n}: <x> = {mx:.3f}, dx = {sx:.4f}, <p> = {mp:.4f},"
          f" dp = {sp:.4f}, dx*dp = {sx * sp:.3f}")
```

```text id="uncertainty-out"
n = 1: <x> = 0.500, dx = 0.1808, <p> = 0.0000, dp = 3.1416, dx*dp = 0.568
n = 2: <x> = 0.500, dx = 0.2658, <p> = 0.0000, dp = 6.2832, dx*dp = 1.670
n = 3: <x> = 0.500, dx = 0.2788, <p> = 0.0000, dp = 9.4248, dx*dp = 2.627
```

</details>

The program applies the operators to the box states on a grid, in units where $L = \hbar = 1$. It finds $\Delta p = \pi, 2\pi, 3\pi$ and products of 0.568, 1.670 and 2.627 for the three lowest states, so the higher states sit further above the bound.

> [!DEEPER] Going deeper: the integral for the ground state
> With $\varphi_1^2 = \tfrac{2}{L}\sin^2(\pi x/L) = \tfrac1L\left(1 - \cos(2\pi x/L)\right)$, the constant part gives $\tfrac1L\int_0^L x^2\,dx = L^2/3$. Integrating $x^2\cos(2\pi x/L)$ by parts twice gives $L^3/(2\pi^2)$, so the cosine part contributes $-L^2/(2\pi^2)$. Subtracting $\langle x\rangle^2 = L^2/4$ leaves $\Delta x^2 = L^2\left(\tfrac1{12} - \tfrac1{2\pi^2}\right)$.

**Confinement costs energy.** Squeeze the box to half its width and $\Delta x$ halves, $\Delta p$ doubles, and the ground energy $\langle p^2\rangle/2m$ grows four times. A particle can never have zero energy in a box, because zero energy would mean zero momentum spread, which would require an infinite position spread. The same reason keeps the electron of a hydrogen atom from sitting still on the proton: pulling it closer would lower its potential energy but raise its confinement energy, and the size of the atom is the balance between the two.

<Quiz id="q3" />

<Quiz id="q4" />

## Tunnelling through a barrier {#tunnelling}

Put a wall of potential energy $V_0$ and width $a$ in the path of a particle whose energy $E$ is less than $V_0$. A classical ball with too little energy to climb the hill rolls back every time. A quantum particle sometimes appears on the other side.

Inside the barrier the time-independent equation reads $-\tfrac{\hbar^2}{2m}\varphi'' + V_0\varphi = E\varphi$, which rearranges to

$$
\varphi'' = \kappa^2\varphi, \qquad \kappa = \frac{\sqrt{2m(V_0 - E)}}{\hbar}.
$$

Compare the box, where $\varphi'' = -k^2\varphi$ and the solutions oscillate. Here the sign has flipped, and the solutions are the exponentials $e^{\pm\kappa x}$. In a thick barrier the decaying one dominates, $\varphi \propto e^{-\kappa x}$, so the wave shrinks by a factor of $e$ every distance $1/\kappa$. Past the barrier the potential is zero again and the wave oscillates with the same wavelength as before, since the energy has not changed, but its amplitude is smaller by roughly $e^{-\kappa a}$. Probability is the square of amplitude, so the chance of getting through is

$$
T \approx e^{-2\kappa a}.
$$

This estimate holds when $\kappa a$ is large, and it misses only a prefactor, a modest number set by the ratio $E/V_0$.

![A rectangular barrier of height V0 stands between x = 0 and x = a, with the particle's energy E drawn as a dashed line below its top. To the left, a large oscillating wave labelled incoming plus reflected. Inside the barrier the wave falls smoothly as e to the minus kappa x. To the right, a smaller wave of the same wavelength labelled transmitted, with its amplitude multiplied by e to the minus kappa a.](figures/barrier.svg)

*Figure 2. A wave meeting a barrier: oscillation outside, exponential decay inside, and a weaker wave of the same wavelength beyond.*

With friendly numbers, take an electron 1 eV below the top of the barrier, so $V_0 - E = 1$ eV $= 1.602\times10^{-19}$ J. With the electron mass $m = 9.109\times10^{-31}$ kg and $\hbar = 1.055\times10^{-34}$ J s,

$$
\kappa = \frac{\sqrt{2m\,(V_0 - E)}}{\hbar} = 5.1\times10^{9}\ \text{m}^{-1}.
$$

The decay length $1/\kappa$ is 0.2 nm, about the size of an atom. Through a barrier 1 nm wide, $T \approx e^{-10.2} \approx 4\times10^{-5}$. Through 0.5 nm, $T \approx e^{-5.1} \approx 6\times10^{-3}$, more than a hundred times larger. Halving the width takes the square root of $T$, which is why tunnelling currents are so sensitive to distance. Mass enters through $\kappa \propto \sqrt m$: a proton is about 1836 times heavier than an electron, so its $\kappa$ is about 43 times larger, and its chance of crossing the same 1 nm barrier is of order $10^{-191}$.

```python title="tunnel.py"
import math

hbar, me, mp, eV = 1.054571817e-34, 9.1093837015e-31, 1.67262192369e-27, 1.602176634e-19
V0, E = 2.0, 1.0                    # barrier height and particle energy in eV

def kappa(m):                       # decay constant inside the barrier, per metre
    return math.sqrt(2 * m * (V0 - E) * eV) / hbar

def T_exact(m, a):                  # the exact result for a rectangular barrier, E < V0
    s = math.sinh(kappa(m) * a)
    return 1 / (1 + V0 ** 2 * s ** 2 / (4 * E * (V0 - E)))

k = kappa(me)
print(f"electron: kappa = {k:.2e} per metre, 1/kappa = {1e9 / k:.3f} nm")
for a_nm in (0.5, 1.0, 2.0):
    a = a_nm * 1e-9
    print(f"a = {a_nm} nm: exp(-2 kappa a) = {math.exp(-2 * k * a):.1e},"
          f" exact T = {T_exact(me, a):.1e}")
print(f"proton, a = 1.0 nm: exp(-2 kappa a) = {math.exp(-2 * kappa(mp) * 1e-9):.0e}")
```

```text id="tunnel-out"
electron: kappa = 5.12e+09 per metre, 1/kappa = 0.195 nm
a = 0.5 nm: exp(-2 kappa a) = 6.0e-03, exact T = 2.4e-02
a = 1.0 nm: exp(-2 kappa a) = 3.5e-05, exact T = 1.4e-04
a = 2.0 nm: exp(-2 kappa a) = 1.3e-09, exact T = 5.0e-09
proton, a = 1.0 nm: exp(-2 kappa a) = 2e-191
```

The exact transmission is four times the estimate here, a factor of order one, while each extra nanometre of width divides both by tens of thousands.

> [!DEEPER] Going deeper: the exact rectangular barrier
> Matching $\varphi$ and $\varphi'$ at both edges of the barrier gives the exact result
> $$T = \left[1 + \frac{V_0^2\sinh^2(\kappa a)}{4E(V_0 - E)}\right]^{-1}.$$
> For large $\kappa a$, $\sinh(\kappa a) \approx \tfrac12 e^{\kappa a}$, and $T \approx 16\,\tfrac{E}{V_0}\left(1 - \tfrac{E}{V_0}\right)e^{-2\kappa a}$. The prefactor is at most 4, reached at $E = V_0/2$, which is the case in the program.

**Tunnelling sets a limit on transistors.** A transistor is switched by a control electrode that sits on a thin insulating film above the channel. Until about 2007 that film was silicon dioxide about 1 nm thick, only a few atoms, and electrons tunnelled straight through it. The leakage current was a substantial part of a chip's power, and because $T$ grows exponentially as the film thins, the film could not be made thinner. The way out was a different material. Since then chips have used hafnium-based insulators, whose higher dielectric constant gives the same electrical effect from a physically thicker film, and the change cut the tunnelling leakage by more than a factor of 25. [The chapter on transistors](/from-transistors-to-turing-machines#transistor-switch) met this leakage from the circuit side.

Tunnelling is also put to work. Flash memory stores a bit by pushing electrons through an oxide onto an isolated storage layer, where they stay for years. The scanning tunnelling microscope holds a sharp tip a few tenths of a nanometre above a surface; because the tunnelling current changes by about an order of magnitude for every tenth of a nanometre of gap, scanning the tip maps individual atoms. Superconducting qubits are built around Josephson junctions, in which pairs of electrons tunnel through a thin insulating layer between two superconductors.

<Quiz id="q5" />

## A wavefunction is a column of numbers {#vectors}

The box states do more than describe states of definite energy. Any reasonable wavefunction on the box that vanishes at the walls can be written as a sum of them,

$$
\psi(x) = \sum_{n\ge1} c_n\varphi_n(x).
$$

This is Fourier's theorem for sine waves on $[0, L]$, and it returns in a much later chapter on quantum field theory. To find a coefficient, multiply both sides by $\varphi_m^*$ and integrate. The box states are orthonormal, $\int\varphi_m^*\varphi_n\,dx = \delta_{mn}$, so every term except one vanishes:

$$
\int\varphi_m^*\psi\,dx = \sum_n c_n\,\delta_{mn} = c_m .
$$

The box states happen to be real, so the conjugate changes nothing here, but for complex basis functions it must be kept.

That integral is an inner product. For complex vectors the [inner product](/vectors-and-dirac-notation#complex) is $\langle\phi|\psi\rangle = \sum_i\phi_i^*\psi_i$, and for functions the sum over components becomes an integral over $x$:

$$
\langle\phi|\psi\rangle = \int\phi^*(x)\,\psi(x)\,dx .
$$

It obeys the same rules: it is linear in the second slot, $\langle\phi|\psi\rangle = \langle\psi|\phi\rangle^*$, and $\langle\psi|\psi\rangle \ge 0$, with equality only for the zero function. Writing $|n\rangle$ for $\varphi_n$, the coefficient is $c_m = \langle m|\psi\rangle$, the component of $|\psi\rangle$ along $|m\rangle$.

**Probabilities of energy.** The same orthonormality gives the normalisation and the average energy:

$$
\begin{aligned}
\langle\psi|\psi\rangle &= \sum_{m,n}c_m^*c_n\,\delta_{mn}\\
&= \sum_n|c_n|^2 = 1,\\
\langle E\rangle &= \langle\psi|\hat H|\psi\rangle\\
&= \sum_{m,n}c_m^*c_nE_n\,\delta_{mn}\\
&= \sum_n E_n|c_n|^2 .
\end{aligned}
$$

Applying $\hat H$ twice, or $k$ times, gives $\langle E^k\rangle = \sum_n E_n^k|c_n|^2$. Every moment of the energy is that of a random quantity that takes the value $E_n$ with probability $|c_n|^2$. So $|c_n|^2$ is the probability that a measurement of the energy gives $E_n$. This is the [Born rule](/probability-and-the-born-rule#born-rule) in the energy basis, the same rule that makes $|\psi(x)|^2$ the density of position.

For an example, take the smooth bump $\psi(x) = \sqrt{30/L^5}\,x(L - x)$, which vanishes at both walls and is normalised. It is symmetric about the middle of the box, while every even-numbered state is antisymmetric there, so all even coefficients vanish. The odd ones are $c_n = 8\sqrt{15}/(n\pi)^3$, and $c_1 = 0.99928$. An energy measurement gives $E_1$ with probability 0.99856: the bump is almost, but not exactly, the ground state. Its average energy is $10/\pi^2 = 1.0132$ times $E_1$.

<details><summary>Full program</summary>

```python title="expand.py"
import numpy as np

L = 1.0
x = np.linspace(0, L, 100001)
psi = np.sqrt(30 / L ** 5) * x * (L - x)            # a smooth bump, already normalised

def phi(n):
    return np.sqrt(2 / L) * np.sin(n * np.pi * x / L)

def inner(f, g):                                     # <f|g> = integral of f* g
    return np.trapezoid(np.conj(f) * g, x)

print(f"<psi|psi> = {inner(psi, psi).real:.6f}")
c = np.array([inner(phi(n), psi).real for n in range(1, 41)])
for n in range(1, 6):
    print(f"c{n} = {c[n - 1] + 0.0:+.5f}")
P = c ** 2
print(f"P(E1) = {P[0]:.5f}, sum of |c_n|^2 for n <= 40: {P.sum():.6f}")
En = np.arange(1, 41) ** 2                           # E_n / E1 = n^2
d2 = np.gradient(np.gradient(psi, x), x)             # psi''
E_op = -np.trapezoid(psi * d2, x) * L ** 2 / np.pi ** 2   # <psi|H|psi> / E1
print(f"<E>/E1: from the column {np.sum(En * P):.4f}, from the operator {E_op:.4f}")
```

```text id="expand-out"
<psi|psi> = 1.000000
c1 = +0.99928
c2 = +0.00000
c3 = +0.03701
c4 = +0.00000
c5 = +0.00799
P(E1) = 0.99856, sum of |c_n|^2 for n <= 40: 1.000000
<E>/E1: from the column 1.0132, from the operator 1.0132
```

</details>

The program computes the coefficients as inner products on a grid and finds the average energy twice, once as $\sum E_n|c_n|^2$ from the coefficients and once by applying the Hamiltonian to $\psi$; both give 1.0132.

**The state as a column.** Since the coefficients determine $\psi$ and $\psi$ determines the coefficients, the function and the list carry the same information:

$$
|\psi\rangle \;\longleftrightarrow\; \begin{pmatrix}c_1\\ c_2\\ c_3\\ \vdots\end{pmatrix},\qquad \sum_n|c_n|^2 = 1 .
$$

The basis states are the columns $|1\rangle = (1, 0, 0, \dots)^T$, $|2\rangle = (0, 1, 0, \dots)^T$ and so on. Compared with the vectors of earlier chapters, the one new feature is the length: this list never ends. The space of such lists whose squared entries have a finite sum is called a **Hilbert space**.

### The Hamiltonian as a matrix {#hamiltonian-matrix}

An operator becomes a matrix in the same way. Its entries are $H_{mn} = \langle m|\hat H|n\rangle$, and since $\hat H\varphi_n = E_n\varphi_n$,

$$
\begin{aligned}
H_{mn} &= E_n\,\delta_{mn},\\
H &= \operatorname{diag}(E_1, E_2, E_3, \dots).
\end{aligned}
$$

In the basis of its own eigenstates the Hamiltonian is diagonal with real entries. It is [Hermitian](/matrices-as-transformations#hermitian-unitary), which is why its eigenvalues are real and its eigenvectors orthogonal. In any other basis it would be a Hermitian matrix with entries off the diagonal.

Time evolution is now a statement about the column. Put $\psi = \sum_m c_m(t)\varphi_m$ into $i\hbar\,\partial_t\psi = \hat H\psi$ and take the component along $|m\rangle$. Each component obeys its own simple equation:

$$
\begin{aligned}
i\hbar\,\dot c_m &= E_mc_m,\\
c_m(t) &= c_m(0)\,e^{-iE_mt/\hbar}.
\end{aligned}
$$

Each component turns its own phase at its own rate. In vector form, $i\hbar\,\tfrac{d}{dt}|\psi\rangle = H|\psi\rangle$ and $|\psi(t)\rangle = U(t)|\psi(0)\rangle$ with

$$
\begin{aligned}
U(t) &= \operatorname{diag}\left(e^{-iE_1t/\hbar}, e^{-iE_2t/\hbar}, \dots\right)\\
&= e^{-iHt/\hbar}.
\end{aligned}
$$

The second equality is the rule for a [function of a matrix](/matrices-as-transformations#spectral): apply the function to the eigenvalues. That rule does not depend on the basis, so $U = e^{-iHt/\hbar}$ holds in every basis, including those where $H$ is not diagonal.

Because the energies are real, $U^\dagger = \operatorname{diag}(e^{+iE_nt/\hbar})$, and

$$
U^\dagger U = \operatorname{diag}\left(e^{iE_nt/\hbar}e^{-iE_nt/\hbar}\right) = I .
$$

Time evolution is unitary, so it preserves length, and the probabilities add up to 1 at every moment. Suppose instead that one energy were complex, $E' - i\Gamma/2$. Its coefficient would carry the factor $e^{-iE't/\hbar}e^{-\Gamma t/2\hbar}$ and shrink, and the total probability would leak away. Physicists use exactly this to describe unstable particles, whose probability of still being there decays. A closed system has a Hermitian Hamiltonian and a unitary $U$, and a later chapter takes this as one of the postulates of quantum mechanics. Here it follows from the wave equation.

The program below redoes the sloshing of the first section in this language. It keeps six box states, builds $H$ and $U(t) = e^{-iHt}$ from the eigenvalues, and reads off $\langle x\rangle$ from the matrix of $\hat x$.

```python title="evolve.py"
import numpy as np

x = np.linspace(0, 1, 20001)                       # a box of width 1
basis = [np.sqrt(2) * np.sin(n * np.pi * x) for n in range(1, 7)]
X = np.array([[np.trapezoid(a * x * b, x) for b in basis] for a in basis])  # <m|x|n>
E = np.arange(1, 7) ** 2 * 1.0                     # E_n = n^2 E1, units E1 = hbar = 1
H = np.diag(E)

def U(t, H=H):                                     # e^{-iHt} from the eigenvalues of H
    w, V = np.linalg.eig(H)
    return V @ np.diag(np.exp(-1j * w * t)) @ np.linalg.inv(V)

c0 = np.array([1, 1, 0, 0, 0, 0]) / np.sqrt(2)     # (|1> + |2>)/sqrt 2
T21 = 2 * np.pi / (E[1] - E[0])
for frac in (0, 0.25, 0.5, 1.0):
    c = U(frac * T21) @ c0
    p1, p2 = abs(c[0]) ** 2, abs(c[1]) ** 2
    print(f"t = {frac:.2f} T21: |c1|^2 = {p1:.3f}, |c2|^2 = {p2:.3f},"
          f" <x> = {(c.conj() @ X @ c).real:.3f}")
u = U(0.7)
print("U(t)^dagger U(t) = I:", np.allclose(u.conj().T @ u, np.eye(6)))
leaky = H - 0.1j * np.eye(6)                # every E_n gets -i Gamma/2 with Gamma = 0.2
c = U(10.0, leaky) @ c0
print(f"complex energies, t = 10: total probability = {np.vdot(c, c).real:.3f}")
```

```text id="evolve-out"
t = 0.00 T21: |c1|^2 = 0.500, |c2|^2 = 0.500, <x> = 0.320
t = 0.25 T21: |c1|^2 = 0.500, |c2|^2 = 0.500, <x> = 0.500
t = 0.50 T21: |c1|^2 = 0.500, |c2|^2 = 0.500, <x> = 0.680
t = 1.00 T21: |c1|^2 = 0.500, |c2|^2 = 0.500, <x> = 0.320
U(t)^dagger U(t) = I: True
complex energies, t = 10: total probability = 0.135
```

The energy probabilities never change, yet the average position swings from 0.32 to 0.68 and back, exactly as the integrals over $x$ gave. With complex energies the total probability falls to $e^{-\Gamma t/\hbar} = e^{-2} = 0.135$.

**One structure, two descriptions.** None of the statements above mentions $x$. A state is a unit vector in a Hilbert space; an observable is a Hermitian matrix whose eigenvalues are the possible results; time evolution is a unitary matrix; and the Born rule gives probabilities as squared components in the eigenbasis. Historically the two descriptions arrived separately. Heisenberg's matrix mechanics appeared in 1925 and Schrödinger's wave mechanics in 1926, and within months Schrödinger showed that they are equivalent. They are two ways of writing one vector. Chemists computing molecules work with $\psi(x, y, z)$, and quantum-computing theorists work with columns. The rules apply equally to a column with infinitely many entries and to a column with two, and the physics of many particles and of fields uses the same skeleton with larger spaces.

<Quiz id="q6" />

## Two levels make a qubit {#two-levels}

Now freeze the ladder at its lowest two rungs. If the system is cold enough that heat cannot lift it higher, $k_BT \ll E_3 - E_1$, and if the operations we apply only connect levels 1 and 2, then every state of interest has the form $c_1|1\rangle + c_2|2\rangle$. Renaming the levels 0 and 1 gives

$$
|\psi\rangle = c_0|0\rangle + c_1|1\rangle, \qquad |c_0|^2 + |c_1|^2 = 1,
$$

a unit vector in $\mathbb C^2$. This is a qubit. Every qubit that has been built is a physical ladder of levels restricted in this way to two rungs.

The restriction needs one more property: the ladder must be uneven, which is called **anharmonicity**. If all spacings were equal, a drive tuned to the jump from 0 to 1 would drive the jump from 1 to 2 just as well, and the state would leak out of the qubit. A **transmon**, the most common superconducting qubit, is an electrical oscillator made uneven by a Josephson junction, so its 0-to-1 frequency differs from its 1-to-2 frequency and a microwave tuned to the first leaves the second alone. A **trapped-ion** qubit uses two internal states of a single trapped ion whose energy gap corresponds to a radio-frequency or optical transition, chosen so that the drive reaches no other level.

![Left: an uneven ladder of four energy levels labelled ket 0 to ket 3, whose spacing shrinks going up, so the gap hbar omega01 between the two lowest levels is larger than the gap hbar omega12 above it. An arrow labelled cold, drive at omega01 points to the right, where the same ladder has ket 0 and ket 1 drawn solid and labelled qubit, while ket 2 and ket 3 are dashed, grey and marked unused.](figures/ladder.svg)

*Figure 3. An anharmonic ladder becomes a qubit when it is cold and driven only at the frequency of its lowest gap.*

For a sense of scale, take a transmon whose two lowest levels are 5 GHz apart, a typical value. Their energy gap is $hf = 21\ \mu$eV. In a refrigerator at 20 mK the thermal energy is $k_BT = 1.7\ \mu$eV, about a twelfth of the gap, so the qubit sits in $|0\rangle$ when left alone.

**Left alone, nothing flips.** With no drive the Hamiltonian is $\operatorname{diag}(E_0, E_1)$, which only turns the phase of each coefficient. A qubit in $|0\rangle$ stays in $|0\rangle$, and the probabilities never change. To move between the levels they must be coupled, which light or microwaves do by adding entries off the diagonal. The simplest case has equal diagonal entries and a real coupling $g$:

$$
H = \begin{pmatrix}E_0 & g\\ g & E_0\end{pmatrix} = E_0I + gX ,
$$

where $X$ is the [Pauli matrix](/matrices-as-transformations#pauli). Real hardware has unequal levels and a coupling that oscillates at the drive frequency; viewed in a frame that rotates along with the drive, it reduces to this equal-energy form.

### Rabi oscillation {#rabi}

The eigenvectors of $X$ are $|\pm\rangle = (|0\rangle \pm |1\rangle)/\sqrt2$, with eigenvalues $\pm1$, so $H$ has eigenvalues $E_0 \pm g$. Start in $|0\rangle = (|+\rangle + |-\rangle)/\sqrt2$ and let each eigenvector turn its own phase:

$$
\begin{aligned}
|\psi(t)\rangle = \tfrac{1}{\sqrt2}\big(&e^{-i(E_0+g)t/\hbar}|+\rangle\\
&+ e^{-i(E_0-g)t/\hbar}|-\rangle\big).
\end{aligned}
$$

Write $\theta = gt/\hbar$ and collect the parts along $|0\rangle$ and $|1\rangle$. The two combinations that appear are $\tfrac12(e^{-i\theta} + e^{i\theta}) = \cos\theta$ and $\tfrac12(e^{-i\theta} - e^{i\theta}) = -i\sin\theta$, so

$$
|\psi(t)\rangle = e^{-iE_0t/\hbar}\left(\cos\tfrac{gt}{\hbar}\,|0\rangle - i\sin\tfrac{gt}{\hbar}\,|1\rangle\right).
$$

The probability of finding the qubit in $|1\rangle$ is

$$
P_1(t) = \sin^2\!\left(\frac{gt}{\hbar}\right).
$$

This is **Rabi oscillation**: the population swings fully from $|0\rangle$ to $|1\rangle$ and back. The square of a sine repeats twice as often as the sine itself, so $P_1$ oscillates at the **Rabi frequency** $\Omega = 2g/\hbar$. It is the sloshing of the first section again: the eigenstates $|\pm\rangle$ have energies $E_0 \pm g$, which differ by $2g$, and two levels in superposition beat at their energy difference divided by $\hbar$.

> [!DEEPER] Going deeper: the same answer as a function of a matrix
> Since $I$ commutes with $X$, $e^{-iHt/\hbar} = e^{-iE_0t/\hbar}e^{-i\theta X}$. Because $X^2 = I$, the power series of the exponential splits into even and odd powers, giving $e^{-i\theta X} = \cos\theta\,I - i\sin\theta\,X$. Applied to $|0\rangle$ this gives $\cos\theta|0\rangle - i\sin\theta|1\rangle$ times the phase, as before.

![The probability P1 of finding the qubit in ket 1, plotted against drive time. The curve starts at 0, reaches 0.5 at half the pi-pulse time, marked as the pi over 2 pulse, reaches 1 at t_pi, marked as the pi pulse that takes ket 0 to minus i times ket 1, and returns to 0 at 2 t_pi, where the state is minus ket 0.](figures/rabi.svg)

*Figure 4. Rabi oscillation, $P_1 = \sin^2(gt/\hbar)$, with the two pulse lengths used as quantum gates.*

### Pulses as quantum gates {#pulses}

Switch the drive on for exactly the time that makes $gt/\hbar = \pi/2$:

$$
t_\pi = \frac{\pi\hbar}{2g}.
$$

This **π pulse** takes $|0\rangle$ to $-i|1\rangle$ and, by the same formula, $|1\rangle$ to $-i|0\rangle$. Up to the overall factor $-i$, it is the NOT gate $X$. Half that time, a **π/2 pulse**, gives $(|0\rangle - i|1\rangle)/\sqrt2$, an equal superposition close to what the Hadamard gate produces; the chapter on the Bloch sphere sorts out the phases. Shifting the phase of the drive turns the coupling $gX$ into $gY$, and simply waiting with the drive off lets the relative phase advance, which is a rotation about $Z$. Every single-qubit quantum gate is $U = e^{-iHt/\hbar}$ for some Hamiltonian and some time, and a quantum program is a timed sequence of chosen Hamiltonians.

How strong is the coupling? For a flip in $t_\pi = 20$ ns,

$$
\begin{aligned}
g &= \frac{\pi\hbar}{2t_\pi} = \frac{\pi\,(6.582\times10^{-16}\ \text{eV s})}{2\,(20\ \text{ns})}\\
&= 5.2\times10^{-8}\ \text{eV} = 52\ \text{neV}.
\end{aligned}
$$

A chemical bond holds a few eV, so this coupling is weaker than a bond by a factor of more than ten million. Such a tiny coupling is enough to control a qubit, which also means that a stray field of the same tiny size disturbs it. This sensitivity to the environment, called decoherence, is the main enemy of quantum hardware.

```python title="rabi.py"
import numpy as np

hbar = 6.582119569e-16                  # eV s
t_pi = 20e-9                            # we want a flip in 20 ns
g = np.pi * hbar / (2 * t_pi)           # the coupling that gives it
print(f"g = {g:.2e} eV = {g * 1e9:.0f} neV")
Omega = 2 * g / hbar                    # Rabi frequency in radians per second
print(f"Omega = {Omega:.3e} rad/s, Omega/2pi = {Omega / (2 * np.pi) / 1e6:.0f} MHz")

X = np.array([[0, 1], [1, 0]], dtype=complex)
H = g * X                               # E0 = 0: equal levels, no overall phase
w, V = np.linalg.eigh(H)
print(f"eigenvalues of H in units of g: {w[0] / g:+.0f}, {w[1] / g:+.0f}")

def U(t):                               # e^{-iHt/hbar}
    return V @ np.diag(np.exp(-1j * w * t / hbar)) @ V.conj().T

def show(z):
    return f"{round(z.real, 4) + 0.0:+.4f}{round(z.imag, 4) + 0.0:+.4f}i"

for frac in (0.5, 1.0, 2.0):
    psi = U(frac * t_pi) @ np.array([1, 0])
    th = g * frac * t_pi / hbar
    same = np.allclose(psi, [np.cos(th), -1j * np.sin(th)])
    print(f"t = {frac} t_pi: c0 = {show(psi[0])}, c1 = {show(psi[1])},"
          f" P1 = {abs(psi[1]) ** 2:.4f}, formula: {same}")
```

```text id="rabi-out"
g = 5.17e-08 eV = 52 neV
Omega = 1.571e+08 rad/s, Omega/2pi = 25 MHz
eigenvalues of H in units of g: -1, +1
t = 0.5 t_pi: c0 = +0.7071+0.0000i, c1 = +0.0000-0.7071i, P1 = 0.5000, formula: True
t = 1.0 t_pi: c0 = +0.0000+0.0000i, c1 = +0.0000-1.0000i, P1 = 1.0000, formula: True
t = 2.0 t_pi: c0 = -1.0000+0.0000i, c1 = +0.0000+0.0000i, P1 = 0.0000, formula: True
```

The last line holds a subtlety. After $2t_\pi$ the qubit is back in $|0\rangle$, but with its sign flipped. For a lone qubit the factor $-1$ is a global phase and no measurement can detect it. When the qubit belongs to a bigger system and the pulses act on only one branch of a superposition, the same $-1$ becomes a relative phase between branches, and interference reveals it.

<Quiz id="q7" />

<Quiz id="q8" />

## A last exercise {#last-exercise}

A qubit's π pulse lasts 40 ns. Starting from $|0\rangle$ with the drive on, find the coupling $g$ in neV, the probability of $|1\rangle$ after 10 ns, and the state after 80 ns.

> [!SOLUTION] Show solution
>
> 1. The coupling is
>
>    $$
>    \begin{aligned}
>    g &= \frac{\pi\hbar}{2t_\pi} = \frac{\pi\,(6.582\times10^{-16}\ \text{eV s})}{2\,(40\ \text{ns})}\\
>    &= 2.6\times10^{-8}\ \text{eV} = 26\ \text{neV}.
>    \end{aligned}
>    $$
>
> 2. After 10 ns, $gt/\hbar = \tfrac{\pi}{2}\cdot\tfrac{10}{40} = \tfrac{\pi}{8}$, so $P_1 = \sin^2(\pi/8) = 0.146$.
> 3. After 80 ns $= 2t_\pi$, $gt/\hbar = \pi$, and the state is $\cos\pi\,|0\rangle - i\sin\pi\,|1\rangle = -|0\rangle$. Every probability is back where it started; the sign is a global phase and shows only relative to another branch of a larger superposition.

The qubit in this chapter came from freezing a ladder. [The next chapter](/stern-gerlach-and-the-qubit) meets a two-level system that nature supplies with no freezing at all: the spin of an electron, as the Stern-Gerlach experiment first revealed it.

## Sources {#sources}

- E. Schrödinger, "Quantisierung als Eigenwertproblem (Erste Mitteilung)", *Annalen der Physik* 384 (1926) 361-376.
- E. Schrödinger, "Über das Verhältnis der Heisenberg-Born-Jordanschen Quantenmechanik zu der meinen", *Annalen der Physik* 384 (1926) 734-756.
- W. Heisenberg, "Über quantentheoretische Umdeutung kinematischer und mechanischer Beziehungen", *Zeitschrift für Physik* 33 (1925) 879-893.
- W. Heisenberg, "Über den anschaulichen Inhalt der quantentheoretischen Kinematik und Mechanik", *Zeitschrift für Physik* 43 (1927) 172-198.
- E. H. Kennard, "Zur Quantenmechanik einfacher Bewegungstypen", *Zeitschrift für Physik* 44 (1927) 326-352.
- K. Mistry et al., the 45 nm high-k logic technology paper, IEEE International Electron Devices Meeting (IEDM) 2007, pages 247-250.
- G. Binnig, H. Rohrer, Ch. Gerber and E. Weibel, "Surface Studies by Scanning Tunneling Microscopy", *Physical Review Letters* 49 (1982) 57-61.
- J. Koch et al., "Charge-insensitive qubit design derived from the Cooper pair box", *Physical Review A* 76 (2007) 042319.
- I. I. Rabi, "Space Quantization in a Gyrating Magnetic Field", *Physical Review* 51 (1937) 652-654.
- E. Tiesinga, P. J. Mohr, D. B. Newell and B. N. Taylor, "CODATA recommended values of the fundamental physical constants: 2018", *Reviews of Modern Physics* 93 (2021) 025010.
