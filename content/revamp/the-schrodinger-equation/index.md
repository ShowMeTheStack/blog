---
title: "Waves of Matter and the Schrödinger Equation"
slug: "the-schrodinger-equation"
date: "2026-12-24"
updated: "2026-12-24"
description: "How the wave equation for matter can be guessed from de Broglie's relations, what its complex solution means as a probability amplitude, how stationary states separate time from space, and how a particle in a box gets discrete energy levels from its boundary conditions alone."
tags: [quantum-computing, physics, schrodinger-equation, wavefunction, born-rule, stationary-states, particle-in-a-box]
series: "quantum-computing"
series_order: 11
teaches: [qc-travelling-waves, qc-partial-derivatives, qc-classical-wave-equation, qc-schrodinger-equation, qc-dispersion-of-matter-waves, qc-linearity-and-superposition-of-solutions, qc-wavefunction-as-probability-amplitude, qc-normalisation, qc-wave-packets, qc-separation-of-variables, qc-time-independent-schrodinger-equation, qc-stationary-states, qc-particle-in-a-box, qc-quantisation-from-boundary-conditions, qc-orthonormal-energy-eigenfunctions]
mentions: [qc-de-broglie-wavelength, qc-euler-formula, qc-born-rule, qc-global-and-relative-phase, qc-double-slit-interference, qc-hydrogen-spectrum, qc-dirac-notation, qc-complex-inner-product, qc-tunnelling]
prerequisites: [why-classical-physics-failed, complex-numbers-and-phase, vectors-and-dirac-notation, probability-and-the-born-rule]
merged_from: []
---

The [previous chapter](/why-classical-physics-failed#de-broglie) gave every moving particle a wavelength, $\lambda = h/p$, and the electron fringes behind two slits showed that this wave is real. A wavelength is still a long way from a theory. To say where an electron will be found, how an atom holds on to it and which energies it may have, physics needs an equation that tells the wave how to change from one moment to the next. Erwin Schrödinger published such an equation in 1926.

This chapter rebuilds it the way a curious student might guess it, explains what its solution means, and then solves it for the simplest trapped particle, one bouncing between two hard walls. Discrete energy levels fall out of the mathematics with no extra rule added by hand. You need the complex exponential from [Euler's formula](/complex-numbers-and-phase#euler), the [Born rule](/probability-and-the-born-rule#born-rule) for a list of amplitudes, and the inner product of [Dirac notation](/vectors-and-dirac-notation#dirac). Ordinary derivatives are used freely; the one new piece of calculus is explained when it appears. The short Python programs are models for learning, and real physics work uses tested numerical libraries.

## Waves and the words that describe them {#classical-waves}

A wave on a long rope is a displacement $y$ that depends on two things at once: the position $x$ along the rope and the time $t$. The simplest wave that travels without changing its shape is

$$
y(x,t) = A\cos(kx - \omega t).
$$

$A$ is the amplitude, the largest displacement. The expression $kx - \omega t$ is the phase, measured in radians, and two constants control it.

- The **wavenumber** $k$ counts radians of phase per metre. Freeze time and walk along the rope: the cosine repeats when the phase has grown by $2\pi$, and by definition that happens after one wavelength $\lambda$. So $k\lambda = 2\pi$ and $k = 2\pi/\lambda$.
- The **angular frequency** $\omega$ counts radians per second. Stand at one spot and watch: the cosine repeats after one period $T$, so $\omega T = 2\pi$ and $\omega = 2\pi/T = 2\pi\nu$, where $\nu = 1/T$ is the ordinary frequency in hertz.

One wavelength of distance and one period of time each correspond to $2\pi$ radians of phase.

**Following a crest.** A crest is a place where the cosine equals 1, which means the phase is 0 or a multiple of $2\pi$. Take the crest that sits at $x = 0$ when $t = 0$. It keeps phase zero as it moves, so $kx - \omega t = 0$ and $x = (\omega/k)\,t$. The crest therefore travels at the **phase velocity**

$$
v = \frac{\omega}{k} = \frac{2\pi\nu}{2\pi/\lambda} = \lambda\nu .
$$

For light $v$ is the speed of light $c$, and the familiar $c = \lambda\nu$ is this formula. For sound in air $v$ is about 340 m/s. On a rope with $\lambda = 2$ m and $\nu = 2$ Hz we get $k = \pi$ rad/m, $\omega = 4\pi$ rad/s and $v = 4$ m/s. A quarter period later, at $t = 0.125$ s, every crest has moved 0.5 m, a quarter of a wavelength.

![The wave y = A cos(kx - omega t) drawn from x = 0 to two wavelengths, with ticks at every half wavelength and the amplitude marked +A and -A. The solid blue curve is the wave at t = 0, with crests at 0, lambda and 2 lambda. The dashed orange curve is the same wave at t = T/4; every crest has moved a quarter wavelength to the right. An arrow over the crest at lambda is labelled v = omega/k.](figures/wave-snapshot.svg)

*Figure 1. A travelling cosine at two instants a quarter period apart. The crests move right at $v = \omega/k$.*

**Partial derivatives.** Because $y$ depends on two variables, "the derivative of $y$" is ambiguous. The partial derivative $\partial y/\partial x$ is the ordinary derivative with respect to $x$ while $t$ is held fixed, treated as if it were a number. In the same way $\partial y/\partial t$ differentiates with respect to $t$ and holds $x$ fixed. Nothing else about calculus changes. For the travelling wave,

$$
\begin{aligned}
\frac{\partial y}{\partial x} &= -Ak\sin(kx-\omega t), &
\frac{\partial^2 y}{\partial x^2} &= -k^2\, y,\\
\frac{\partial y}{\partial t} &= +A\omega\sin(kx-\omega t), &
\frac{\partial^2 y}{\partial t^2} &= -\omega^2\, y .
\end{aligned}
$$

Both second derivatives are multiples of $y$ itself. Divide one by the other and use $v = \omega/k$ to get the **classical wave equation**

$$
\frac{\partial^2 y}{\partial t^2} = v^2\,\frac{\partial^2 y}{\partial x^2}.
$$

Ropes, organ pipes and light all obey it. The program below checks it numerically for the rope wave above. It estimates each second derivative from three nearby values of $y$ and finds the two sides equal to about five figures, which is as close as that estimate allows.

<details><summary>Full program: the rope wave and the classical wave equation</summary>

```python title="wave_eq.py"
# A travelling wave y = A cos(kx - wt) and the classical wave equation.
import math

A, lam, nu = 1.0, 2.0, 2.0                # amplitude 1 m, wavelength 2 m, frequency 2 Hz
k, w = 2 * math.pi / lam, 2 * math.pi * nu
v = w / k
print(f"k = {k:.4f} rad/m, omega = {w:.4f} rad/s, v = {v:.1f} m/s")


def y(x, t):
    return A * math.cos(k * x - w * t)


T = 1 / nu                                # follow the crest that starts at x = 0
xs = [i / 1000 for i in range(2001)]      # 0 to 2 m in steps of 1 mm
crest = max(xs, key=lambda x: y(x, T / 4))
print(f"crest at t = T/4: x = {crest:.3f} m, v T/4 = {v * T / 4:.3f} m")

h = 1e-3                                  # central differences for both second derivatives
for x, t in [(0.3, 0.1), (1.1, 0.7)]:
    ytt = (y(x, t + h) - 2 * y(x, t) + y(x, t - h)) / h**2
    yxx = (y(x + h, t) - 2 * y(x, t) + y(x - h, t)) / h**2
    print(f"x = {x}, t = {t}: y_tt = {ytt:.3f}, v^2 y_xx = {v * v * yxx:.3f}")
```

```text id="wave-eq-out"
k = 3.1416 rad/m, omega = 12.5664 rad/s, v = 4.0 m/s
crest at t = T/4: x = 0.500 m, v T/4 = 0.500 m
x = 0.3, t = 0.1: y_tt = -150.183, v^2 y_xx = -150.185
x = 1.1, t = 0.7: y_tt = -92.818, v^2 y_xx = -92.819
```

</details>

Three features of this equation are worth noting, because the matter wave will differ on every one of them.

1. **It is second order in time.** To predict a rope's future you must know both its initial shape and the initial velocity of every point. A plucked string and a struck string can start from the same shape and still move differently.
2. **Its solutions are real.** A real cosine works perfectly well.
3. **Every wavelength travels at the same speed.** The equation contains $v$ and nothing that depends on $k$, so a pulse made of many wavelengths keeps its shape as it travels.

<Quiz id="q1" />

## Guessing an equation for matter waves {#guessing}

The previous chapter ended with de Broglie's rules written in wave language, with $\hbar = h/2\pi$:

$$
E = \hbar\omega, \qquad p = \hbar k .
$$

A particle of mass $m$ moving in a potential energy $V(x)$ also obeys the classical bookkeeping of energy, kinetic plus potential:

$$
E = \frac{p^2}{2m} + V(x).
$$

For a free particle, $V = 0$, the two together demand $\hbar\omega = \hbar^2k^2/2m$. So the frequency must grow as the **square** of the wavenumber, $\omega \propto k^2$. Compare the rope, where $\omega = vk$.

**Counting derivatives.** Each derivative of a wave with respect to $x$ brings down a factor of $k$, and each derivative with respect to $t$ brings down a factor of $\omega$. An equation that turns into "$\omega$ equals a constant times $k^2$" therefore needs one time derivative on one side and two space derivatives on the other.

**A real wave cannot do it.** Try the most general linear equation of that shape, $a\,\psi_t = b\,\psi_{xx} + c\,\psi$, where subscripts mark partial derivatives and the constant $c$ will later carry the potential. Put in $\psi = \cos\theta$ with $\theta = kx - \omega t$. Then $\psi_t = \omega\sin\theta$ and $\psi_{xx} = -k^2\cos\theta$, so

$$
a\omega\sin\theta = (c - bk^2)\cos\theta
$$

must hold at every $x$ and $t$, which means for every angle $\theta$. At $\theta = 0$ the left side is zero, so $c = bk^2$. At $\theta = \pi/2$ the right side is zero, so $a\omega = 0$. Either $a = 0$, and the equation has no time derivative and nothing evolves, or $\omega = 0$, and nothing oscillates. The trouble is that differentiating once turns a cosine into a sine, while differentiating twice brings it back to a cosine, and no choice of constants can match the two.

> [!DEEPER] Going deeper
> One could try to rescue the cosine by adding a first space derivative, $a\psi_t = b\psi_{xx} + c\psi + d\psi_x$. The extra term produces $-dk\sin\theta$, and matching the sine parts now gives $a\omega = -dk$. The cosine fits, but with $\omega = -dk/a$, which is proportional to $k$. That is the dispersion of a rope and contradicts $\omega \propto k^2$.

**A complex wave can.** The exponential $\psi = e^{i(kx - \omega t)} = \cos\theta + i\sin\theta$ has the property that every derivative returns $\psi$ times a constant:

$$
\begin{aligned}
\frac{\partial \psi}{\partial t} &= -i\omega\,\psi,\\
\frac{\partial \psi}{\partial x} &= ik\,\psi,\\
\frac{\partial^2 \psi}{\partial x^2} &= -k^2\,\psi .
\end{aligned}
$$

There is no sine left over to mismatch. Multiplying by the right constants recovers the energy and the kinetic energy:

$$
\begin{aligned}
i\hbar\,\frac{\partial \psi}{\partial t} &= \hbar\omega\,\psi = E\,\psi,\\
-\frac{\hbar^2}{2m}\frac{\partial^2 \psi}{\partial x^2} &= \frac{\hbar^2k^2}{2m}\,\psi = \frac{p^2}{2m}\,\psi .
\end{aligned}
$$

Now take $E\psi = \frac{p^2}{2m}\psi + V\psi$ and replace each side by its derivative form. The result is the **time-dependent Schrödinger equation**:

$$
\begin{aligned}
i\hbar\,\frac{\partial \psi}{\partial t}
&= -\frac{\hbar^2}{2m}\,\frac{\partial^2 \psi}{\partial x^2}\\
&\quad + V(x)\,\psi .
\end{aligned}
$$

![The plane wave psi = e^(ikx) at one instant, drawn from x = 0 to two wavelengths. The solid blue curve is the real part, cos kx. The dashed orange curve is the imaginary part, sin kx, the same curve shifted a quarter wavelength to the right. A dotted green line at height 1 shows that the squared modulus of psi equals 1 at every x.](figures/plane-wave.svg)

*Figure 2. A plane wave has a real and an imaginary part a quarter wavelength apart, and its squared modulus is the same everywhere.*

This is a guess, and it should be read as one. Nothing deeper forces it; it is the simplest linear equation that agrees with de Broglie's relations and with the conservation of energy. Its authority comes from experiment. In the first of his 1926 papers Schrödinger solved its time-independent form, which appears later in this chapter, for the hydrogen atom and recovered the measured energy levels.

The program below tests the guess numerically in units where $\hbar = m = 1$, so that the free equation reads $i\psi_t = -\tfrac12\psi_{xx}$. It estimates the derivatives from nearby values and prints how far the two sides are apart.

```python title="tdse_guess.py"
# Which waves solve i psi_t = -(1/2) psi_xx?  (units with hbar = m = 1, V = 0)
import cmath
import math


def residual(psi, x, t, h=1e-3):          # |left side - right side| by central differences
    psi_t = (psi(x, t + h) - psi(x, t - h)) / (2 * h)
    psi_xx = (psi(x + h, t) - 2 * psi(x, t) + psi(x - h, t)) / h**2
    return abs(1j * psi_t + 0.5 * psi_xx)


k = 2.0
w = k * k / 2                             # hbar omega = (hbar k)^2 / 2m
plane = lambda x, t: cmath.exp(1j * (k * x - w * t))
cosine = lambda x, t: math.cos(k * x - w * t)
for x, t in [(0.0, 0.0), (0.4, 0.3), (1.3, 2.0)]:
    print(f"x = {x}, t = {t}: plane wave {residual(plane, x, t):.1e}, "
          f"cosine {residual(cosine, x, t):.3f}")

for k in (1, 2, 4):                       # crest speed omega/k against particle speed p/m
    print(f"k = {k}: phase velocity {k * k / 2 / k}, particle speed {k}")
```

```text id="tdse-out"
x = 0.0, t = 0.0: plane wave 6.7e-07, cosine 2.000
x = 0.4, t = 0.3: plane wave 6.7e-07, cosine 2.000
x = 1.3, t = 2.0: plane wave 6.7e-07, cosine 2.000
k = 1: phase velocity 0.5, particle speed 1
k = 2: phase velocity 1.0, particle speed 2
k = 4: phase velocity 2.0, particle speed 4
```

The plane wave misses by $6.7 \times 10^{-7}$, which is the error of estimating derivatives from points $10^{-3}$ apart (it shrinks a hundredfold if the spacing shrinks tenfold). The cosine misses by 2 at every point: with $k = 2$ and $\omega = 2$ the two sides differ by $|2i\sin\theta - 2\cos\theta| = 2$.

**How the matter wave differs from a rope wave.** The equation we guessed breaks all three features of the classical one.

1. **It is first order in time.** Knowing $\psi$ everywhere at one instant fixes its whole future; no separate initial velocity is needed. The state at one moment is all the information there is.
2. **Its solutions are complex.** The $i$ in the equation makes a real solution impossible. The phase of $\psi$ cannot be seen directly, as the next section explains, yet it decides how waves combine.
3. **Different wavelengths travel at different speeds.** The phase velocity is $v = \omega/k = \hbar k/2m = p/2m$, which depends on $k$; the last three lines of output show it in the program's units. A localised lump of matter wave is built from many wavelengths, the fast ones run ahead of the slow ones, and the lump spreads as it travels. This spreading is called **dispersion**.

The crests move at only half the particle's speed $p/m$. For the electron of the previous chapter, accelerated through 100 V, the particle moves at $5.93 \times 10^6$ m/s while its crests move at $2.97 \times 10^6$ m/s. That is no contradiction, because the particle is found where the lump is, and the lump moves differently from the crests inside it.

> [!DEEPER] Going deeper
> A lump built from wavenumbers near $k_0$ travels at the **group velocity** $d\omega/dk$ evaluated at $k_0$. With $\omega = \hbar k^2/2m$ this is $\hbar k_0/m = p/m$, exactly the classical speed of the particle. For the rope, $\omega = vk$ gives a group velocity equal to the phase velocity, which is why a rope pulse keeps its shape.

**Superposition.** Each term of the Schrödinger equation contains $\psi$ exactly once, which makes the equation linear. Given two solutions $\psi_1$ and $\psi_2$, the combination $\alpha\psi_1 + \beta\psi_2$ solves it as well, whatever complex numbers $\alpha$ and $\beta$ we pick. This is the **superposition principle**. In the two-slit experiment the waves from the two slits add, each with its own phase, and the fringes come from that sum.

<Quiz id="q2" />

<Quiz id="q3" />

<Quiz id="q4" />

## What the wavefunction means {#born}

For a rope, $y$ is how far the rope is displaced. For an electron, what is waving? The answer that stuck came from Max Born in 1926: $\psi(x,t)$ is a **probability amplitude**. A detector covering the small interval from $x$ to $x + dx$ clicks at time $t$ with probability

$$
P(x,t)\,dx = |\psi(x,t)|^2\,dx .
$$

Born shared the 1954 Nobel Prize in Physics for this interpretation.

This is the Born rule of the earlier chapter with a continuous label. There, a state was a finite list of amplitudes $a_j$, outcome $j$ had probability $|a_j|^2$, and the probabilities summed to 1. Here the label is the position $x$, the list becomes a function, and the sum becomes an integral. The **normalisation condition** says that the particle is somewhere:

$$
\int_{-\infty}^{\infty} |\psi(x,t)|^2\,dx = 1 .
$$

The probability of finding it in a stretch from $a$ to $b$ is the integral of $|\psi|^2$ from $a$ to $b$, so $|\psi|^2$ is a probability per unit length. A friendly example: suppose $\psi(x) = C$ between $x = 0$ and $x = 4$ nm and zero elsewhere. Normalisation gives $C^2 \times 4\ \text{nm} = 1$, so $C^2 = 1/4$ per nanometre, and the chance of finding the particle in the first nanometre is $1/4$.

**Global phase.** Because the equation is linear, any constant multiple of a solution is again a solution. Normalisation fixes the size of that constant but leaves its phase free: $\psi$ and $e^{i\alpha}\psi$ are both normalised, and

$$
|e^{i\alpha}\psi|^2 = |e^{i\alpha}|^2\,|\psi|^2 = |\psi|^2 .
$$

No measurement can tell them apart, so they describe the same physical state. Scaling by a number whose modulus is not 1 is different: $2\psi$ has total probability 4 and is no longer a valid state.

**Relative phase.** The phase between two contributions is a different matter. In $\psi_1 + e^{i\varphi}\psi_2$ the density contains the cross term $2\,\mathrm{Re}(\psi_1^*\,e^{i\varphi}\psi_2)$, and changing $\varphi$ turns addition into cancellation. This is the global and relative phase of [the chapter on phase](/complex-numbers-and-phase#interference), now with functions in place of numbers.

**Plane waves cannot be normalised.** For the plane wave, $|e^{i(kx-\omega t)}|^2 = 1$ at every $x$, as Figure 2 shows, so the integral over the whole line is infinite. A plane wave describes a particle whose momentum $\hbar k$ is known exactly and whose position is completely unknown. It is a useful idealisation, and a real particle needs a more localised state. A real particle is described by a **wave packet**: a superposition of plane waves with nearby wavenumbers that add up in one region and cancel everywhere else. A packet is normalisable, and because it contains many wavenumbers, it disperses as the previous section described.

The program builds a packet from 161 plane waves with wavenumbers between 1 and 9, weighted by $e^{-(k-5)^2}$, and then tests which changes of phase show up in the density.

```python title="packet.py"
# A wave packet: add plane waves, normalise the sum, and see which phases show.
import numpy as np

dx = 0.01
x = (np.arange(4000) + 0.5) * dx - 20           # grid from -20 to 20


def packet(k0):                                  # plane waves near k0, Gaussian weights
    ks = np.linspace(k0 - 4, k0 + 4, 161)
    return sum(np.exp(-(k - k0) ** 2) * np.exp(1j * k * x) for k in ks)


def prob(f, where=True):                         # integral of |f|^2 over a region
    return np.sum(abs(f) ** 2 * where) * dx


psi = packet(5.0)
psi = psi / np.sqrt(prob(psi))                   # normalise
print(f"total {prob(psi):.6f}, P(-1 < x < 1) = {prob(psi, abs(x) < 1):.4f}")
print(f"2 psi: total {prob(2 * psi):.6f}")
glob = np.exp(0.9j) * psi                        # a global phase
boost = np.exp(2j * x) * psi                     # a phase that grows with x
print("global phase, same density:", np.allclose(abs(glob) ** 2, abs(psi) ** 2))
print("e^(2ix) psi, same density: ", np.allclose(abs(boost) ** 2, abs(psi) ** 2))
print("e^(2ix) psi, same wave:    ", np.allclose(boost, psi))
k7 = packet(7.0) / np.sqrt(prob(packet(7.0)))
print("e^(2ix) psi = packet built near k = 7:", np.allclose(boost, k7))
```

```text id="packet-out"
total 1.000000, P(-1 < x < 1) = 0.6827
2 psi: total 4.000000
global phase, same density: True
e^(2ix) psi, same density:  True
e^(2ix) psi, same wave:     False
e^(2ix) psi = packet built near k = 7: True
```

The packet is concentrated near the origin: 68 per cent of the probability lies between $-1$ and 1. The last three lines carry a warning. Multiplying by $e^{2ix}$ leaves the density untouched, just as a global phase does, yet the result is a different wave: every plane wave $e^{ikx}$ in the sum becomes $e^{i(k+2)x}$, so the new packet is built around $k = 7$ and its momentum is larger by $2\hbar$. A phase that varies from place to place is physical. The density alone does not determine the state.

<Quiz id="q5" />

## Separating time from space {#separation}

The time-dependent equation involves $x$ and $t$ together. When the potential $V(x)$ does not change with time, which is true of an atom or of a box with fixed walls, the two can be pulled apart.

**Try a product.** Look for solutions of the form $\psi(x,t) = \varphi(x)\,f(t)$, a shape in space multiplied by a factor in time. Substituting into the Schrödinger equation and dividing both sides by $\varphi f$ gives

$$
i\hbar\,\frac{f'(t)}{f(t)} = \frac{1}{\varphi(x)}\Bigl(-\frac{\hbar^2}{2m}\varphi''(x) + V(x)\,\varphi(x)\Bigr).
$$

The left side depends only on $t$ and the right side only on $x$. Hold $x$ fixed and let $t$ vary: the right side cannot change, so the left side must be constant. The same argument with the roles swapped shows the right side is constant too. Both equal one constant, which we call $E$, because it plays the part that $\hbar\omega = E$ played for the plane wave.

**The time part** is $i\hbar f' = Ef$, whose solution is a pure rotating phase:

$$
f(t) = e^{-iEt/\hbar}.
$$

Differentiating gives $f' = (-iE/\hbar)f$, and multiplying by $i\hbar$ returns $Ef$.

**The space part** is called the **time-independent Schrödinger equation**:

$$
-\frac{\hbar^2}{2m}\,\varphi''(x) + V(x)\,\varphi(x) = E\,\varphi(x).
$$

Neither $i$ nor $t$ appears in it. It is an ordinary differential equation in $x$ with the energy $E$ as a parameter, and for most values of $E$ it has no acceptable solution. The next section shows how that selects the allowed energies.

**Stationary states.** A solution $\psi(x,t) = \varphi(x)\,e^{-iEt/\hbar}$ is called a **stationary state**, and its probability density does not change:

$$
|\psi(x,t)|^2 = |\varphi(x)|^2\,\bigl|e^{-iEt/\hbar}\bigr|^2 = |\varphi(x)|^2 .
$$

The state still depends on time through its phase, which turns at the angular frequency $E/\hbar$; for an energy of 1 eV it completes a turn every $h/E = 4.14 \times 10^{-15}$ s. That rotation is a global phase, so nothing measurable moves. "Stationary" describes the observable quantities, and the wavefunction itself keeps turning.

This settles one of the puzzles that broke classical physics. An electron orbiting a nucleus is an accelerating charge, and classically it should radiate and [spiral inwards](/why-classical-physics-failed#hydrogen). The ground state of hydrogen is a stationary state: its charge density is frozen in place, nothing oscillates, and nothing radiates. The atom is stable.

<Quiz id="q6" />

## The particle in a box {#box}

The simplest bound system is a particle of mass $m$ trapped on a line segment of length $L$ by walls it cannot pass. The potential is zero inside and infinite outside:

$$
V(x) = \begin{cases} 0, & 0 \le x \le L,\\ \infty, & \text{otherwise.} \end{cases}
$$

The model is crude, yet it describes the electrons that roam along a short chain molecule, an electron trapped at a missing atom in a crystal (a colour centre), and the modes of a narrow semiconductor wire.

### Solving inside the box {#box-solution}

**Outside**, the time-independent equation would need $V\varphi$ to stay finite with $V$ infinite and $E$ finite, so $\varphi = 0$. The particle is never found outside.

**Inside**, $V = 0$ and the equation becomes $-\frac{\hbar^2}{2m}\varphi'' = E\varphi$. Writing $k = \sqrt{2mE}/\hbar$,

$$
\varphi''(x) = -k^2\,\varphi(x),
$$

the equation of a mass on a spring, with solutions

$$
\varphi(x) = C\sin kx + D\cos kx .
$$

**Boundary conditions.** A wavefunction cannot jump, and it is zero outside the box, so it is zero at both walls as well. At $x = 0$, $\varphi(0) = D = 0$, which removes the cosine. At $x = L$, $\varphi(L) = C\sin kL = 0$. We cannot take $C = 0$, since that leaves $\varphi = 0$ everywhere and no particle at all, so $\sin kL = 0$ and

$$
kL = n\pi, \qquad n = 1, 2, 3, \dots
$$

The value $n = 0$ gives $\varphi = 0$ again, and a negative $n$ gives $-\varphi$, the same state with global phase $-1$. Energies of zero or below are impossible too, as the box below shows.

> [!PROOF]
> For $E < 0$ the inside equation is $\varphi'' = \kappa^2\varphi$ with $\kappa = \sqrt{-2mE}/\hbar$, solved by $\varphi = Ce^{\kappa x} + De^{-\kappa x}$. The condition $\varphi(0) = 0$ gives $D = -C$, and then $\varphi(L) = C(e^{\kappa L} - e^{-\kappa L}) = 0$ forces $C = 0$. For $E = 0$ the equation is $\varphi'' = 0$, solved by $\varphi = C + Dx$, and vanishing at both walls forces $C = D = 0$. Either way there is no particle, so every allowed energy is positive.

**The energies.** Since $k_n = n\pi/L$ and $E = \hbar^2k^2/2m$,

$$
E_n = \frac{n^2\pi^2\hbar^2}{2mL^2} = \frac{n^2h^2}{8mL^2}, \qquad n = 1, 2, 3, \dots
$$

The second form uses $\hbar = h/2\pi$. The energies grow as $n^2$, so $E_2 = 4E_1$ and $E_3 = 9E_1$, and they fall as $1/(mL^2)$: a heavier particle or a wider box has more closely spaced levels. The lowest energy $E_1$ is not zero, so a confined particle can never be completely at rest.

**Standing waves.** The wavelength of state $n$ is $\lambda_n = 2\pi/k_n = 2L/n$, so $L = n\lambda_n/2$: a whole number of half-wavelengths fits between the walls, exactly like the harmonics of a guitar string. De Broglie's picture of a matter wave that must fit its container has become an exact result. Quantisation came from the boundary conditions alone, with no rule added by hand.

**Normalisation.** Using $\sin^2\theta = \tfrac12(1 - \cos 2\theta)$,

$$
\begin{aligned}
&\int_0^L C^2\sin^2\frac{n\pi x}{L}\,dx\\
&\quad = C^2\Bigl[\frac{x}{2} - \frac{L}{4n\pi}\sin\frac{2n\pi x}{L}\Bigr]_0^L\\
&\quad = \frac{C^2L}{2} .
\end{aligned}
$$

Setting this equal to 1 gives $C = \sqrt{2/L}$, and the normalised states are

$$
\varphi_n(x) = \sqrt{\frac{2}{L}}\,\sin\frac{n\pi x}{L}.
$$

![A box with walls at x = 0 and x = L where the potential is infinite. Dashed lines mark the energies E1, 4 E1 and 9 E1 on an energy axis. On each line sits its wavefunction: half a sine wave for n = 1, a full sine wave with one node in the middle for n = 2, and one and a half sine waves with two nodes for n = 3. Every wavefunction is zero at both walls.](figures/box-levels.svg)

*Figure 3. The first three states of a particle in a box, each drawn at its energy.*

### Electrons and cricket balls {#box-numbers}

Put an electron, of mass $9.109 \times 10^{-31}$ kg, in a box of length $L = 1$ nm. Then

$$
\begin{aligned}
h^2 &= (6.626 \times 10^{-34})^2\\
&= 4.390 \times 10^{-67}\ \text{J}^2\text{s}^2,\\
8mL^2 &= 8 \times 9.109 \times 10^{-31}\\
&\quad \times (10^{-9})^2\\
&= 7.287 \times 10^{-48}\ \text{kg m}^2,
\end{aligned}
$$

and their ratio is $E_1 = 6.02 \times 10^{-20}$ J $= 0.376$ eV. The next levels are $E_2 = 1.50$ eV and $E_3 = 3.38$ eV. An electron that drops from level 2 to level 1 emits a photon of $E_2 - E_1 = 1.13$ eV, and with $hc \approx 1240$ eV nm its wavelength is about $1240/1.13 \approx 1100$ nm, in the near infrared.

Now put a cricket ball of 0.16 kg in a box 1 m long. Its ground-state energy is $3.4 \times 10^{-67}$ J. If the ball rolls at 1 m/s its kinetic energy is 0.08 J, so the ball sits near level $n = \sqrt{E/E_1} \approx 5 \times 10^{32}$. Adjacent levels are separated by $(2n + 1)E_1$, a fraction of about $4 \times 10^{-33}$ of the ball's energy. No instrument could resolve such steps, so the energies look continuous. Quantisation is invisible for everyday objects because $h$ is so small.

```python title="box_levels.py"
# Particle in a box: E_n = n^2 h^2 / (8 m L^2) for an electron and for a cricket ball.
h, eV, c = 6.62607015e-34, 1.602176634e-19, 299792458   # exact SI values
m_e = 9.1093837139e-31                                   # electron mass in kg


def level(n, m, L):
    return n * n * h * h / (8 * m * L * L)


E1 = level(1, m_e, 1e-9)                                 # an electron in a 1 nm box
print(f"electron: E1 = {E1:.3e} J = {E1 / eV:.3f} eV")
for n in (1, 2, 3):
    print(f"  E{n} = {level(n, m_e, 1e-9) / eV:.3f} eV")
gap = level(2, m_e, 1e-9) - E1
print(f"photon from 2 to 1: {gap / eV:.3f} eV, wavelength {h * c / gap * 1e9:.0f} nm")

B1 = level(1, 0.16, 1.0)                                 # a 0.16 kg ball in a 1 m box
E = 0.5 * 0.16 * 1.0**2                                  # rolling at 1 m/s
n = (E / B1) ** 0.5
print(f"ball: E1 = {B1:.1e} J, E = {E:.2f} J, n = {n:.1e}")
print(f"gap to the next level / E = {(2 * n + 1) / n**2:.0e}")
```

```text id="box-levels-out"
electron: E1 = 6.025e-20 J = 0.376 eV
  E1 = 0.376 eV
  E2 = 1.504 eV
  E3 = 3.384 eV
photon from 2 to 1: 1.128 eV, wavelength 1099 nm
ball: E1 = 3.4e-67 J, E = 0.08 J, n = 4.8e+32
gap to the next level / E = 4e-33
```

The box also explains a piece of chemistry. In a dye molecule, electrons move along a chain of alternating single and double bonds, and a longer chain is a longer box. Since the energies scale as $1/L^2$, a longer chain has smaller gaps, absorbs longer wavelengths, and the dye looks redder. Be careful with the numbers, though. A single electron in a 1 nm box absorbs in the infrared, as computed above. A real dye has many such electrons, which fill the lowest levels two at a time, so its first absorption is between two higher neighbouring levels, where the gap $(2n+1)E_1$ is larger, and lands in the visible.

### Where the particle is found {#box-densities}

The density of state $n$ is $|\varphi_n(x)|^2 = (2/L)\sin^2(n\pi x/L)$. Each curve in Figure 4 peaks at $2/L$, twice the uniform density $1/L$ of a classical particle that bounces back and forth and spends equal time everywhere.

![Three panels, one for each of n = 1, 2 and 3, show the density (2/L) sin squared of n pi x / L across the box from 0 to L. Each curve reaches a peak of 2/L. A dashed grey line at height 1/L marks the uniform density of a classical particle bouncing between the walls. The n = 1 density has one hump in the middle, n = 2 has two humps and a zero at L/2, and n = 3 has three humps.](figures/box-densities.svg)

*Figure 4. Probability densities of the first three states, with the classical density $1/L$ dashed.*

In state $n = 2$ the density is exactly zero at $L/2$. A common objection runs: the particle turns up on both sides, so surely it passes through the middle at some moment. That argument assumes the particle follows a path from one side to the other. Quantum mechanics assigns no such path; it gives the probability of finding the particle at each place when you look, and at $L/2$ that probability is zero.

For large $n$ the humps crowd together, and the chance of catching the particle inside a chosen stretch approaches the classical answer, the stretch's length divided by $L$. For the stretch from 0 to $0.3L$ the exact probability is $0.3 - \sin(0.6n\pi)/(2n\pi)$, which differs from 0.3 by at most $1/(2n\pi)$.

<details><summary>Full program: the classical limit of the box</summary>

```python title="classical_limit.py"
# Probability of finding the particle in 0 < x < 0.3 L, for higher and higher levels n.
import math


def p_numeric(n, a, steps=100000):        # midpoint rule for the integral of (2/L) sin^2(n pi x / L), L = 1
    dx = a / steps
    return sum(2 * math.sin(n * math.pi * (i + 0.5) * dx) ** 2 for i in range(steps)) * dx


a = 0.3
for n in (1, 2, 4, 16, 64, 256):
    formula = a - math.sin(2 * n * math.pi * a) / (2 * n * math.pi)
    print(f"n = {n:3d}: P = {p_numeric(n, a):.4f} (formula {formula:.4f}), classical {a}")
```

```text id="classical-out"
n =   1: P = 0.1486 (formula 0.1486), classical 0.3
n =   2: P = 0.3468 (formula 0.3468), classical 0.3
n =   4: P = 0.2622 (formula 0.2622), classical 0.3
n =  16: P = 0.3095 (formula 0.3095), classical 0.3
n =  64: P = 0.2976 (formula 0.2976), classical 0.3
n = 256: P = 0.3006 (formula 0.3006), classical 0.3
```

</details>

### The states are orthonormal {#box-orthonormal}

Two different box states are perpendicular in a precise sense. Using $\sin a\,\sin b = \tfrac12[\cos(a-b) - \cos(a+b)]$,

$$
\begin{aligned}
\int_0^L \varphi_m\varphi_n\,dx
&= \frac{1}{L}\int_0^L \Bigl[\cos\frac{(m-n)\pi x}{L}\\
&\qquad - \cos\frac{(m+n)\pi x}{L}\Bigr]dx .
\end{aligned}
$$

For a nonzero whole number $j$, $\int_0^L \cos(j\pi x/L)\,dx = \frac{L}{j\pi}\sin(j\pi) = 0$. When $m \ne n$ both cosines are of this kind and the integral vanishes; when $m = n$ it is the normalisation integral, equal to 1. In one line,

$$
\int_0^L \varphi_m(x)\,\varphi_n(x)\,dx = \delta_{mn},
$$

where the Kronecker delta $\delta_{mn}$ is 1 when $m = n$ and 0 otherwise. Compare the inner product of [Dirac notation](/vectors-and-dirac-notation#dirac): for vectors, $\langle a|b\rangle = \sum_j a_j^* b_j$, and an orthonormal basis has $\langle m|n\rangle = \delta_{mn}$. The integral of a product is the same operation with a continuous index, and the box states behave like orthonormal basis kets $|n\rangle$.

The program turns the box into a matrix. It samples $\varphi$ at 999 points inside the box, replaces $-\varphi''$ by the difference $(2\varphi_j - \varphi_{j-1} - \varphi_{j+1})/\Delta x^2$, and asks NumPy for the eigenvalues. In units where $\hbar^2/2m = 1$ and $L = 1$ the formula predicts $E_n = n^2\pi^2$.

```python title="box_matrix.py"
# Solve -phi'' = E phi on 0 < x < 1 with phi = 0 at both walls (units: hbar^2/2m = 1, L = 1).
import numpy as np

N = 999                                          # grid points inside the box
dx = 1 / (N + 1)
x = np.arange(1, N + 1) * dx
H = (2 * np.eye(N) - np.eye(N, k=1) - np.eye(N, k=-1)) / dx**2   # -d^2/dx^2
E, vecs = np.linalg.eigh(H)
print("E_n / pi^2:", " ".join(f"{e:.4f}" for e in E[:4] / np.pi**2))

phi = np.array([np.sqrt(2) * np.sin(n * np.pi * x) for n in (1, 2, 3)])
print("overlaps of phi_1, phi_2, phi_3:")
for row in phi @ phi.T * dx:
    print("  ", " ".join(f"{round(v, 6) + 0.0:9.6f}" for v in row))
ground = vecs[:, 0] / np.sqrt(dx)                # the matrix's lowest state, normalised
print("lowest state = sqrt(2) sin(pi x):", np.allclose(abs(ground), phi[0]))
print(f"n = 2 density at x = 1/2: {phi[1][N // 2] ** 2:.6f}")
```

```text id="box-matrix-out"
E_n / pi^2: 1.0000 4.0000 8.9999 15.9998
overlaps of phi_1, phi_2, phi_3:
    1.000000  0.000000  0.000000
    0.000000  1.000000  0.000000
    0.000000  0.000000  1.000000
lowest state = sqrt(2) sin(pi x): True
n = 2 density at x = 1/2: 0.000000
```

The eigenvalues come out as 1, 4, 9 and 16 times $\pi^2$, up to the small error of the grid, and the lowest eigenvector is the sine of the formula. The overlaps form the identity matrix. A matrix with real symmetric entries has orthogonal eigenvectors, and the box states inherit that property from the equation they solve.

<Quiz id="q7" />

<Quiz id="q8" />

## A last exercise {#exercise}

Squeeze the electron into a box half as long, $L = 0.5$ nm. What is its ground-state energy, and what wavelength does it emit when it drops from level 2 to level 1?

> [!SOLUTION] Show solution
> 1. The energies scale as $1/L^2$. Halving $L$ multiplies every level by 4, so $E_1 = 4 \times 0.376 = 1.50$ eV.
> 2. The photon carries $E_2 - E_1 = 4E_1 - E_1 = 3E_1 = 4.51$ eV.
> 3. Its wavelength is $\lambda = hc/E \approx 1240/4.51 \approx 275$ nm, in the ultraviolet.
>
> A smaller box pushes the light toward shorter wavelengths, which is the dye rule read backwards.

The walls in this chapter were infinitely high. The [next chapter](/wavefunctions-tunnelling-and-two-levels) lowers them to a finite height and finds the particle where classical physics forbids it, and it shows what happens when two stationary states are superposed.

## Sources {#sources}

- E. Schrödinger, "Quantisierung als Eigenwertproblem (Erste Mitteilung)", *Annalen der Physik* 384(4), 361-376, 1926.
- M. Born, "Zur Quantenmechanik der Stoßvorgänge", *Zeitschrift für Physik* 37(12), 863-867, 1926.
- L. de Broglie, "Recherches sur la théorie des quanta", *Annales de Physique* 3, 1925.
- Bureau International des Poids et Mesures, *The International System of Units (SI)*, 9th edition, 2019, for the exact values of $h$, $e$ and $c$.
- CODATA recommended values of the fundamental physical constants, 2022 adjustment, published by NIST, for the electron mass.
