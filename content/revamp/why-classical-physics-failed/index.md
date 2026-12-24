---
title: "Why Classical Physics Failed"
slug: "why-classical-physics-failed"
date: "2026-12-24"
updated: "2026-12-24"
description: "Four experiments that the physics of Newton and Maxwell could not explain: the glow of hot objects, the photoelectric effect, the sharp colours of hydrogen and single electrons passing two slits, and the rules of the quantum theory that grew out of them."
tags: [quantum-computing, physics, blackbody-radiation, photoelectric-effect, bohr-model, double-slit, de-broglie]
series: "quantum-computing"
series_order: 10
teaches: [qc-classical-assumptions, qc-blackbody-and-planck, qc-ultraviolet-catastrophe, qc-photoelectric-effect, qc-photon, qc-bohr-model, qc-hydrogen-spectrum, qc-double-slit-interference, qc-which-path-information, qc-de-broglie-wavelength, qc-experimental-rules-of-quantum-theory]
mentions: [qc-complex-numbers, qc-born-rule, qc-superposition, qc-schrodinger-equation, qc-dirac-notation]
prerequisites: [complex-numbers-and-phase, probability-and-the-born-rule]
merged_from: []
---

A quantum computer runs on rules that nobody would guess from everyday life. Before the next chapters write those rules down as equations, this one shows where they came from. Between 1900 and 1927 a handful of experiments refused to agree with the physics of Newton and Maxwell, and each disagreement forced a new idea on physicists: energy comes in packets, light arrives in lumps, atoms have fixed energy levels, and matter travels as a wave whose amplitudes add like complex numbers.

You need school algebra, the exponential function and the complex numbers and phases of [the chapter on phase](/complex-numbers-and-phase). The two-slit section uses the idea from [the Born rule chapter](/probability-and-the-born-rule) that a probability is the squared modulus of an amplitude. Each experiment comes with a short Python program that recomputes its numbers from the constants of nature.

## The classical picture in 1900 {#classical-world}

By the end of the nineteenth century physics rested on two theories. **Newton's mechanics** describes matter. At any moment a particle sits at a precise position $x(t)$ and moves with a precise momentum $p(t)$, and a force alters that momentum at the rate $F = dp/dt$. If you know every position and every momentum at one instant, the equations fix the whole future. A planet, a pendulum and a thrown ball each follow a trajectory, one definite curve through space.

**Maxwell's electromagnetism** describes light. A light beam is an electric field and a magnetic field oscillating together and travelling at $c = 2.998 \times 10^8$ m/s. Like any wave it has a wavelength $\lambda$, the distance between neighbouring crests, and a frequency $\nu$, the number of crests passing a point each second. The two are tied together by

$$
c = \lambda \nu .
$$

Green light with $\lambda = 500$ nm therefore oscillates $\nu = c/\lambda = 6.0 \times 10^{14}$ times a second. The energy of a wave is spread through space and grows with the square of its amplitude. Turn the amplitude down and the energy falls smoothly toward zero, so a wave can carry any amount of energy at all.

Together the two theories gave a tidy picture that rested on three assumptions:

1. Matter consists of particles, light consists of waves, and the two differ in kind.
2. A particle follows a definite trajectory.
3. Energy varies continuously, so any amount is possible.

At the turn of the century the subject looked nearly finished. A few measurements did not fit, and they turned out to break all three assumptions. The rest of the chapter goes through them one at a time.

<Quiz id="q1" />

## Hot objects and the ultraviolet catastrophe {#blackbody}

Heat a poker in a fire and it glows dull red, then orange, then yellowish white. The colour tells you the temperature, and it hardly depends on what the object is made of: iron, clay and carbon at the same temperature glow with the same colour. Physicists idealise this with a **blackbody**, a perfect absorber that swallows whatever light strikes it, of every colour. A small hole in the wall of a closed oven is a good blackbody, because light entering the hole bounces around inside until it is absorbed. The light that comes out of the hole is called blackbody radiation, and its spectrum depends on the temperature alone.

> [!DEFINITION] Spectral radiance
> The spectral radiance $B(\lambda, T)$ of a body at temperature $T$ is the power it emits per unit area of its surface, per unit interval of wavelength around $\lambda$, per unit solid angle. A plot of $B$ against $\lambda$ is the body's spectrum.

Experimenters in Berlin measured these spectra precisely in the closing years of the nineteenth century. Each curve rises from zero at short wavelengths, reaches a peak and falls off slowly toward long wavelengths. A hotter body gives a higher curve at every wavelength, and its peak sits further toward the blue (Figure 1). The task was to explain that shape.

![Radiance against wavelength from 0 to 3 micrometres. Solid Planck curves for 3000 K, 4000 K and 5000 K each rise from zero, peak and fall slowly; the hotter the body, the higher the curve and the further left its peak, near the shaded visible band. A dashed Rayleigh-Jeans curve for 5000 K matches the 5000 K curve at long wavelengths but climbs off the top of the graph at short ones.](figures/blackbody.svg)

*Figure 1. Blackbody spectra at three temperatures (solid) and the classical prediction at 5000 K (dashed).*

**The classical prediction.** Inside the oven the electromagnetic field settles into standing waves, in the way a guitar string vibrates only in patterns that fit a whole number of half wavelengths between its ends. Each allowed pattern is called a **mode**. Classical statistical physics has a rule called **equipartition**: in equilibrium at temperature $T$, every mode holds on average the same energy $k_BT$, where $k_B = 1.381 \times 10^{-23}$ J/K is Boltzmann's constant. Counting the modes in each wavelength interval and giving every one of them $k_BT$ yields the **Rayleigh-Jeans law**

$$
B_{\mathrm{RJ}}(\lambda, T) = \frac{2 c k_B T}{\lambda^4}.
$$

At long wavelengths this agrees with the measurements. At short wavelengths it fails completely. Short waves fit into the oven in far greater numbers than long ones, their count grows like $1/\lambda^4$, and since each mode gets the same $k_BT$, the predicted radiance climbs without limit as $\lambda$ shrinks. Adding up all wavelengths gives an infinite total power. The failure was later named the **ultraviolet catastrophe**. By this law a cup of warm tea would pour out ultraviolet light and X-rays.

> [!DEEPER] Going deeper
> **Counting the modes.** In a cubic box of side $L$ a standing wave fits a whole number of half wavelengths along each edge, so its wave vector is $\mathbf{k} = (\pi/L)(n_x, n_y, n_z)$ with positive whole numbers $n_x, n_y, n_z$. The modes are the points of a grid of spacing $\pi/L$. Those with $|\mathbf{k}| < K$ fill one eighth of a ball, and light has two polarisations, so their number is
> $$
> 2 \cdot \frac{1}{8}\cdot\frac{4\pi K^3/3}{(\pi/L)^3} = \frac{K^3L^3}{3\pi^2}.
> $$
> With $K = 2\pi/\lambda$ this is $8\pi L^3/(3\lambda^3)$ modes with wavelength above $\lambda$. Differentiating with respect to $\lambda$ gives $8\pi/\lambda^4$ modes per unit volume per unit wavelength. Equipartition turns this into the energy density $8\pi k_BT/\lambda^4$, and radiation leaving a surface carries $c/(4\pi)$ times the energy density per unit solid angle, which is $B_{\mathrm{RJ}}$.

**Planck's fix.** Max Planck, in 1900, produced a formula matching the measured curve at every wavelength. His derivation rested on the assumption that the vibrating charges in the oven walls can hold energy only in whole multiples of an amount proportional to their frequency,

$$
E = n h \nu, \qquad n = 0, 1, 2, \dots
$$

The constant $h = 6.626 \times 10^{-34}$ J s is now called **Planck's constant**. Planck himself called the step an act of desperation. The result is **Planck's law**

$$
\begin{aligned}
B(\lambda, T) &= \frac{2hc^2}{\lambda^5} \cdot \frac{1}{e^{u} - 1},\\
u &= \frac{hc}{\lambda k_B T}.
\end{aligned}
$$

Quantisation helps for a simple reason. A wall oscillator of frequency $\nu$ can hold energy only in steps of $h\nu$, and it trades energy with the oven modes of the same frequency. When $h\nu$ is much smaller than $k_BT$ the steps are too fine to notice and the oscillator and its modes behave classically. When $h\nu$ is much larger than $k_BT$, even one step costs more than the thermal jostling usually supplies, so the oscillator is almost never excited and the matching short-wavelength modes receive almost no energy. They are frozen out and the catastrophe disappears.

Both regimes can be read off the formula. At long wavelengths $u$ is small, the Taylor series $e^u = 1 + u + \dots$ gives $e^u - 1 \approx u$, and

$$
\begin{aligned}
B &\approx \frac{2hc^2}{\lambda^5}\cdot\frac{\lambda k_BT}{hc}\\
  &= \frac{2ck_BT}{\lambda^4},
\end{aligned}
$$

which is the Rayleigh-Jeans law. The constant $h$ has cancelled, so classical physics is the long-wavelength limit of Planck's law. At short wavelengths $u$ is large, and $e^u$ grows faster than $1/\lambda^5$ as $\lambda$ shrinks, so $B$ falls to zero. The dividing line is $\lambda \approx hc/(k_BT)$, which is about 2.9 μm at 5000 K. Classical physics works when $\lambda \gg hc/(k_BT)$ and quantum effects take over when $\lambda \ll hc/(k_BT)$. The constant $h$ sets the scale at which every quantum effect in this series appears.

The program compares the two laws at 5000 K and finds the peak by solving $dB/d\lambda = 0$.

```python title="planck.py"
# Planck's law against the Rayleigh-Jeans law for a body at 5000 K.
import math

h, c, kB = 6.62607015e-34, 299792458.0, 1.380649e-23    # SI values


def planck(lam, T):
    u = h * c / (lam * kB * T)
    return 2 * h * c**2 / lam**5 / math.expm1(u)


def rayleigh_jeans(lam, T):
    return 2 * c * kB * T / lam**4


T = 5000
print("lambda (um)     Planck        R-J   R-J/Planck")
for um in (10.0, 3.0, 1.0, 0.5, 0.2, 0.1):
    p, rj = planck(um * 1e-6, T), rayleigh_jeans(um * 1e-6, T)
    print(f"{um:11.1f}  {p:9.3e}  {rj:9.3e}  {rj / p:11.3g}")

x = 5.0                          # the peak solves x = 5(1 - e^-x), x = hc/(lambda kB T)
for _ in range(50):
    x = 5 * (1 - math.exp(-x))
b = h * c / (x * kB)
assert abs(b / 2.897771955e-3 - 1) < 1e-8      # CODATA 2018 Wien constant
print(f"x = {x:.4f}, Wien constant b = {b:.4e} m K")
print(f"the Sun at 5800 K peaks at {b / 5800 * 1e9:.0f} nm")
```

```text id="planck-out"
lambda (um)     Planck        R-J   R-J/Planck
       10.0  3.572e+09  4.139e+09         1.16
        3.0  3.045e+11  5.110e+11         1.68
        1.0  7.102e+12  4.139e+13         5.83
        0.5  1.211e+13  6.623e+14         54.7
        0.2  2.100e+11  2.587e+16     1.23e+05
        0.1  3.792e+06  4.139e+17     1.09e+11
x = 4.9651, Wien constant b = 2.8978e-03 m K
the Sun at 5800 K peaks at 500 nm
```

At 10 μm the classical law is only 16 percent too high. At 0.1 μm it is wrong by a factor of about $10^{11}$, an error in kind rather than in degree. The second program adds up the radiance over every wavelength above a cutoff. Halving the cutoff multiplies the Rayleigh-Jeans total by 8, without end, while Planck's total settles at a finite value that matches the Stefan-Boltzmann law for the total power of a blackbody.

<details><summary>Full program: the total power above a cutoff</summary>

```python title="power.py"
# Radiance added up over every wavelength above a cutoff, for T = 5000 K (W per m^2 per sr).
import math

h, c, kB, sigma = 6.62607015e-34, 299792458.0, 1.380649e-23, 5.670374419e-8
T = 5000


def planck(lam):
    return 2 * h * c**2 / lam**5 / math.expm1(h * c / (lam * kB * T))


def planck_above(cut, steps=20000):          # midpoint rule in ln(lambda), up to 1 m
    a, w = math.log(cut), -math.log(cut) / steps
    lams = (math.exp(a + (i + 0.5) * w) for i in range(steps))
    return sum(planck(lam) * lam * w for lam in lams)


def rj_above(cut):                           # exact integral of 2 c kB T / lambda^4
    return 2 * c * kB * T / (3 * cut**3)


for um in (1.0, 0.5, 0.25, 0.125, 0.0625):
    cut = um * 1e-6
    print(f"cutoff {um:6.4f} um:  R-J {rj_above(cut):9.3e}   Planck {planck_above(cut):9.3e}")
print(f"Stefan-Boltzmann, sigma T^4 / pi:      {sigma * T**4 / math.pi:9.3e}")
```

</details>

```text id="power-out"
cutoff 1.0000 um:  R-J 1.380e+07   Planck 4.132e+06
cutoff 0.5000 um:  R-J 1.104e+08   Planck 9.461e+06
cutoff 0.2500 um:  R-J 8.830e+08   Planck 1.125e+07
cutoff 0.1250 um:  R-J 7.064e+09   Planck 1.128e+07
cutoff 0.0625 um:  R-J 5.651e+10   Planck 1.128e+07
Stefan-Boltzmann, sigma T^4 / pi:      1.128e+07
```

**Wien's law.** Setting $dB/d\lambda = 0$ leads to the equation $x = 5(1 - e^{-x})$ for $x = hc/(\lambda k_BT)$ at the peak. Its solution is $x = 4.965$, so the peak wavelength obeys

$$
\lambda_{\max} T = \frac{hc}{4.965\,k_B} = 2.898 \times 10^{-3}\ \text{m K}.
$$

A hotter body peaks at a shorter wavelength, and its whole curve is higher. That is why heated iron goes from red to white. The surface of the Sun is at about 5800 K, so its light peaks at $2.898 \times 10^{-3}/5800 = 5.0 \times 10^{-7}$ m, which is 500 nm, green light near the centre of the range our eyes detect. The Sun looks white because it also emits strongly at every other visible wavelength.

A photon of that light, to borrow the next section's word, carries

$$
\begin{aligned}
h\nu = \frac{hc}{\lambda} &= \frac{(6.626 \times 10^{-34})(2.998 \times 10^{8})}{5.0 \times 10^{-7}}\\
&= 4.0 \times 10^{-19}\ \text{J}.
\end{aligned}
$$

Joules are awkward at this scale, so physicists use the **electronvolt**, $1\ \text{eV} = 1.602 \times 10^{-19}$ J, the energy an electron gains when it crosses a potential difference of one volt. In these units $hc = 1240$ eV nm, which gives the shortcut

$$
E\,(\text{eV}) = \frac{1240}{\lambda\,(\text{nm})},
$$

and the Sun's peak photon has $1240/500 = 2.5$ eV.

> [!WARNING]
> Planck quantised only the energy of the vibrating charges in the walls. He did not believe that light itself came in lumps, and for years he hoped the quantisation could be explained away. The step to quantised light came from the next experiment.

<Quiz id="q2" />

<Quiz id="q3" />

## Light that knocks electrons out of a metal {#photoelectric}

Shine ultraviolet light on a clean metal plate in a vacuum and electrons fly off its surface. This is the **photoelectric effect**. In 1902 Philipp Lenard measured the energies of the ejected electrons and found that they did not depend on how bright the light was. Careful experiments established four facts.

1. Each metal has a threshold frequency $\nu_0$. Light of lower frequency releases nothing, no matter how intense it is.
2. Above the threshold, electrons come out at once, even when the light is very dim.
3. The energy of the fastest electrons is set by the colour of the light, and brightness has no effect on it.
4. Brighter light releases more electrons, but each with the same range of energies.

The wave picture predicts the opposite in every case. A wave delivers energy continuously and in proportion to its intensity, so a sufficiently intense beam of any colour ought to succeed, and a brighter beam ought to produce faster electrons. Dim light should also need time to pour enough energy into a single electron. Suppose light of intensity 0.01 W/m² falls on sodium and one electron collects the energy arriving on the area of one atom, roughly $(0.1\ \text{nm})^2 = 10^{-20}$ m². It receives $10^{-22}$ W and needs 2.28 eV, which is $3.65 \times 10^{-19}$ J, to escape. That takes about 3700 s, roughly an hour. In the experiment the electrons appear immediately.

**Einstein's photons.** In 1905 Albert Einstein proposed that light itself consists of packets, each carrying energy $h\nu$. The packets were later named **photons**. An electron absorbs a whole photon or nothing. Escaping through the surface costs a fixed amount of energy, the **work function** $\phi$, whose size depends on the material. The fastest electrons therefore emerge with

$$
K_{\max} = h\nu - \phi .
$$

Emission needs $h\nu > \phi$, so the threshold frequency is $\nu_0 = \phi / h$. All four facts follow. Below $\nu_0$ a single photon cannot pay the exit cost, and an electron cannot save up energy from several photons. Above $\nu_0$ one photon is enough, so emission starts at once. $K_{\max}$ depends on $\nu$ through $h\nu$ alone. Brightness is the number of photons arriving per second, so brighter light frees more electrons with the same energies. The word maximum matters: an electron that loses energy on its way out, for instance in collisions inside the metal, leaves with less than $K_{\max}$.

Plotted against frequency, $K_{\max}$ is a straight line whose slope is $h$ and whose intercept is $-\phi$ (Figure 2). Robert Millikan doubted the photon idea and spent about ten years testing the equation. In 1916 he published measurements that followed the straight line, and its slope gave $h$ to within about 0.5 percent.

![K max in electronvolts against frequency in units of 10 to the 14 hertz for sodium. A straight line of slope h starts at the intercept minus 2.28 electronvolts and is dashed until it crosses zero at the threshold 5.51, then solid. The region left of the threshold is shaded and marked no emission. A dot marks 400 nanometre light at 0.82 electronvolts.](figures/photoelectric.svg)

*Figure 2. Einstein's line for sodium. Brightness appears nowhere on the graph.*

Sodium has a work function of about 2.28 eV, the value textbooks usually quote (measurements vary a little with the state of the surface). The program uses the shortcut constant $hc$ to find the photon energy for three colours.

<details><summary>Full program: photon energies for sodium</summary>

```python title="photo.py"
# Einstein's photoelectric equation for sodium: K_max = h nu - phi.
h, c, eV = 6.62607015e-34, 299792458.0, 1.602176634e-19
phi = 2.28                                   # work function of sodium, eV


def photon_eV(nm):
    return h * c / (nm * 1e-9) / eV


print(f"hc = {h * c / eV * 1e9:.1f} eV nm")
for nm in (400, 500, 650):
    E = photon_eV(nm)
    result = f"K_max = {E - phi:.2f} eV" if E > phi else "no electrons"
    print(f"{nm} nm: photon {E:.2f} eV, {result}")
print(f"threshold frequency {phi * eV / h:.3e} Hz")
print(f"threshold wavelength {h * c / (phi * eV) * 1e9:.0f} nm")
print(f"slope h = {h / eV:.4e} eV per Hz")
```

</details>

```text id="photo-out"
hc = 1239.8 eV nm
400 nm: photon 3.10 eV, K_max = 0.82 eV
500 nm: photon 2.48 eV, K_max = 0.20 eV
650 nm: photon 1.91 eV, no electrons
threshold frequency 5.513e+14 Hz
threshold wavelength 544 nm
slope h = 4.1357e-15 eV per Hz
```

Violet light at 400 nm has photons of $1240/400 = 3.10$ eV, so the fastest electrons leave with $3.10 - 2.28 = 0.82$ eV. Red light at 650 nm has photons of only $1240/650 = 1.91$ eV, less than the work function, so it releases nothing. Making the red source a million times more intense than the violet one changes nothing. The cut-off wavelength sits at $\lambda_0 = hc/\phi = 1240/2.28 = 544$ nm, in the green.

> [!IMPORTANT]
> Brighter light means more photons, and each photon carries the same energy $h\nu$. A faint ultraviolet source frees electrons from sodium, while a powerful red floodlight frees none.

<Quiz id="q4" />

## The sharp colours of hydrogen {#hydrogen}

Send a current through a tube of hydrogen and the gas glows. A prism spreads the glow into a few sharp lines: red at 656 nm, blue-green at 486 nm and two violet lines at 434 nm and 410 nm, with darkness in between. In 1885 Johann Balmer, a Swiss schoolteacher, found a formula that fitted them:

$$
\frac{1}{\lambda} = R\left(\frac{1}{2^2} - \frac{1}{n^2}\right), \quad n = 3, 4, 5, \dots
$$

with $R = 1.097 \times 10^7$ m⁻¹. Nobody could explain why it worked.

**Atoms should not exist.** In 1911 Ernest Rutherford concluded from scattering experiments that an atom is a tiny heavy nucleus with electrons around it. The natural classical model has the electron orbiting the nucleus like a planet. An electron moving in a circle is accelerating, though, and according to Maxwell any charge that accelerates gives off electromagnetic waves. Losing energy this way, the electron would spiral inward and fall into the nucleus, emitting a continuous smear of colours on the way. The calculation gives a lifetime of about $1.6 \times 10^{-11}$ s. Classically, atoms collapse almost at once and their light has no lines.

> [!DEEPER] Going deeper
> **The collapse time.** A charge $e$ with acceleration $a$ radiates the power $P = \tfrac{2}{3}\,k e^2 a^2 / c^3$ (Larmor's formula). On a circle of radius $r$ the electron has $a = ke^2/(mr^2)$ and energy $E = -ke^2/(2r)$, which is derived below. Setting $dE/dt = -P$ gives
> $$
> \frac{dr}{dt} = -\frac{4 r_e^2 c}{3 r^2}, \qquad r_e = \frac{ke^2}{mc^2},
> $$
> where $r_e$ is a length of about $2.8 \times 10^{-15}$ m. Integrating from $r = a_0$ down to 0 gives $t = a_0^3/(4 r_e^2 c) = 1.6 \times 10^{-11}$ s.

**Bohr's rule.** In 1913 Niels Bohr kept the orbit but added a rule by decree. Only orbits whose angular momentum $L = mvr$ is a whole multiple of $\hbar = h/2\pi$ are allowed:

$$
mvr = n\hbar, \qquad n = 1, 2, 3, \dots
$$

While it stays in an allowed orbit the electron emits nothing. Light is emitted only when the electron jumps to a lower allowed orbit, as one photon carrying the energy difference.

The rest is algebra. The Coulomb attraction supplies the force that keeps the electron on its circle,

$$
\frac{mv^2}{r} = \frac{ke^2}{r^2},
$$

where $e$ is the electron's charge and $k = 1/(4\pi\varepsilon_0) = 8.988 \times 10^9$ N m²/C² is Coulomb's constant.

Bohr's rule gives $v = n\hbar/(mr)$. Substituting it into the force equation gives $n^2\hbar^2/(mr) = ke^2$, so the allowed radii are

$$
r_n = \frac{n^2\hbar^2}{mke^2} = n^2 a_0 ,
$$

where $a_0 = 5.29 \times 10^{-11}$ m $= 0.0529$ nm is the **Bohr radius**. The orbits have radii $a_0$, $4a_0$, $9a_0$ and so on. For the energy, the force equation gives the kinetic energy $\tfrac12 mv^2 = ke^2/(2r)$, and the potential energy is $-ke^2/r$, so

$$
E = \frac{ke^2}{2r} - \frac{ke^2}{r} = -\frac{ke^2}{2r}.
$$

Putting in $r_n$,

$$
E_n = -\frac{mk^2e^4}{2\hbar^2}\cdot\frac{1}{n^2} = -\frac{13.6\ \text{eV}}{n^2}.
$$

A negative energy means the electron is bound. Freeing it from the lowest orbit costs 13.6 eV, which is the measured ionisation energy of hydrogen. When the electron drops from level $n$ to level 2, the photon carries $E_n - E_2$, and dividing by $hc$ gives

$$
\frac{1}{\lambda} = \frac{13.6\ \text{eV}}{hc}\left(\frac{1}{4} - \frac{1}{n^2}\right).
$$

This is Balmer's formula, with his constant computed from first principles: $R = 13.6/1240$ nm⁻¹ $= 1.097 \times 10^{-2}$ nm⁻¹ $= 1.097 \times 10^7$ m⁻¹.

<details><summary>Full program: Bohr's hydrogen from the constants</summary>

```python title="bohr.py"
# Bohr's hydrogen atom computed from the constants of nature.
import math

h, c, e = 6.62607015e-34, 299792458.0, 1.602176634e-19
m, eps0 = 9.1093837015e-31, 8.8541878128e-12   # electron mass, vacuum permittivity
k, hbar = 1 / (4 * math.pi * eps0), h / (2 * math.pi)

a0 = hbar**2 / (m * k * e**2)                   # radius of the n = 1 orbit
E1 = m * k**2 * e**4 / (2 * hbar**2) / e        # binding energy of n = 1, in eV
print(f"k = {k:.4e}, a0 = {a0:.4e} m, E1 = -{E1:.3f} eV")
for n in range(1, 6):
    print(f"n = {n}: r = {n * n * a0 * 1e9:.4f} nm, E = {-E1 / n**2:6.2f} eV")

R = E1 / (h * c / e)                            # Rydberg constant, per metre
assert abs(a0 / 5.29177210903e-11 - 1) < 1e-8   # CODATA 2018 Bohr radius
assert abs(R / 10973731.568160 - 1) < 1e-8      # CODATA 2018 Rydberg constant
print(f"R = {R:.4e} per metre (agrees with CODATA)")
for upper, lower in ((3, 2), (4, 2), (5, 2), (6, 2), (2, 1)):
    lam = 1 / (R * (1 / lower**2 - 1 / upper**2))
    print(f"{upper} -> {lower}: {lam * 1e9:.1f} nm")
```

</details>

```text id="bohr-out"
k = 8.9876e+09, a0 = 5.2918e-11 m, E1 = -13.606 eV
n = 1: r = 0.0529 nm, E = -13.61 eV
n = 2: r = 0.2117 nm, E =  -3.40 eV
n = 3: r = 0.4763 nm, E =  -1.51 eV
n = 4: r = 0.8467 nm, E =  -0.85 eV
n = 5: r = 1.3229 nm, E =  -0.54 eV
R = 1.0974e+07 per metre (agrees with CODATA)
3 -> 2: 656.1 nm
4 -> 2: 486.0 nm
5 -> 2: 433.9 nm
6 -> 2: 410.1 nm
2 -> 1: 121.5 nm
```

The levels are $-13.6$, $-3.40$, $-1.51$, $-0.85$ and $-0.54$ eV, and the jumps to level 2 give 656, 486, 434 and 410 nm, Balmer's four visible lines. Jumps that end on level 1 release more energy and form the ultraviolet **Lyman series**, starting at 122 nm. Figure 3 shows the ladder. As $n$ grows the levels crowd together toward 0 eV, the point at which the electron is free.

![Energy levels of hydrogen: n = 1 at minus 13.6 electronvolts, n = 2 at minus 3.40, n = 3 at minus 1.51, then n = 4 and n = 5 crowding together just below the dashed line at 0 electronvolts, where the electron is free. Arrows from n = 3, 4 and 5 down to n = 2 are labelled 656, 486 and 434 nanometres, the visible Balmer lines; an arrow from n = 2 to n = 1 is labelled Lyman 122 nanometres, ultraviolet.](figures/hydrogen-levels.svg)

*Figure 3. The hydrogen ladder in the Bohr model, with three Balmer lines and the first Lyman line.*

> [!DEEPER] Going deeper
> **Why 656.1 and not 656.3.** A lamp measured in air shows the red line at 656.28 nm, while the program prints 656.1 nm. Two small effects close the gap. The nucleus is not infinitely heavy: electron and proton circle their common centre, which replaces $m$ by the reduced mass $m/(1 + m/M)$ with $M/m = 1836$, raising every wavelength by a factor $1 + 1/1836$ to 656.5 nm in vacuum. Air then shortens wavelengths by its refractive index of about 1.00028, giving 656.3 nm.

The Bohr model is a hybrid of Newton's orbits and one quantum rule. It gets hydrogen right, it fails for helium and every heavier atom, and it gives no reason for its rule. What survives is the lesson: the energies of a bound system are quantised, and $h$ sets their scale. Later in this chapter de Broglie gives the rule a reason, and the next chapter derives quantised energies from an equation.

<Quiz id="q5" />

## One electron, two slits {#two-slits}

Richard Feynman described the two-slit experiment as containing the only mystery of quantum mechanics. It shows that matter behaves like a wave even more thoroughly than the hydrogen spectrum suggests, and it introduces the rule on which quantum computing rests.

**The wave calculation.** A wave of wavelength $\lambda$ reaches a wall pierced by two narrow slits separated by $d$, and far behind it stands a screen (Figure 4). The paths from the two slits to a point at angle $\theta$ are nearly parallel, and the path from the lower slit is longer by the short side of a small right triangle whose hypotenuse is $d$:

$$
\Delta = d \sin\theta .
$$

One wavelength of extra path turns the phase one full circle, so the phase difference is $\delta = 2\pi\Delta/\lambda$.

![A plane wave meets a barrier with two slits a distance d apart. Rays from slit 1 and slit 2 run to a point P on a distant screen at angle theta from the centre line. A dashed perpendicular from slit 1 to the lower ray marks off a short red segment, the extra path d sin theta. To the right of the screen a curve shows the intensity: equally spaced bright peaks with zeros between them.](figures/two-slits.svg)

*Figure 4. Two slits. The extra path $d\sin\theta$ sets the phase difference at the point P.*

Using the complex amplitudes of [the chapter on phase](/complex-numbers-and-phase), the wave from slit 1 arrives with amplitude $A$ and the wave from slit 2 with $Ae^{i\delta}$. The two amplitudes add, and the intensity is the squared modulus of the sum:

$$
\begin{aligned}
I &= |A + Ae^{i\delta}|^2 = |A|^2\,|1 + e^{i\delta}|^2\\
  &= |A|^2 (2 + 2\cos\delta) = 4I_0\cos^2(\delta/2),
\end{aligned}
$$

where $I_0 = |A|^2$ is the intensity with one slit open. With $\delta/2 = \pi d\sin\theta/\lambda$,

$$
I = 4I_0 \cos^2\!\left(\frac{\pi d \sin\theta}{\lambda}\right).
$$

Bright fringes sit where $d\sin\theta = m\lambda$ and dark fringes where $d\sin\theta = (m + \tfrac12)\lambda$, for $m = 0, \pm1, \pm2, \dots$ At a dark fringe, opening the second slit makes the spot darker: with one slit open the intensity there is $I_0$, and with both open it is zero. Particles arriving by two routes could only add to each other, so this darkening is the signature of a wave.

For a feel of the sizes, take green light with $\lambda = 500$ nm, slits 0.25 mm apart and a screen 2 m away. For small angles $\sin\theta \approx y/L$, where $y$ is the distance along the screen, so neighbouring bright fringes are $\lambda L/d = 4$ mm apart. The program puts the two rules side by side: adding amplitudes and then squaring, and adding the probabilities of the two routes.

```python title="twoslit.py"
# Two slits: add the complex amplitudes and square, or add the probabilities.
import cmath
import math

A = 1.0                                      # amplitude from each slit, so I0 = |A|^2 = 1
print("path diff   |A1 + A2|^2   |A1|^2 + |A2|^2   4 cos^2(delta/2)")
for frac in (0, 0.25, 0.5, 0.75, 1.0):
    delta = 2 * math.pi * frac               # phase difference for a path difference frac * lambda
    a1, a2 = A, A * cmath.exp(1j * delta)
    both = abs(a1 + a2) ** 2
    separate = abs(a1) ** 2 + abs(a2) ** 2
    print(f"{frac:4.2f} lam  {both:11.3f}  {separate:16.3f}  {4 * math.cos(delta / 2) ** 2:17.3f}")

# Preview of the which-path section: g says how alike the two detector records are (1 identical, 0 distinguishable); I = 2 + 2 g cos(delta).
for g in (1.0, 0.5, 0.0):
    bright, dark = 2 + 2 * g, 2 - 2 * g
    print(f"overlap {g:.1f}: bright {bright:.1f}, dark {dark:.1f}, visibility {(bright - dark) / (bright + dark):.1f}")
```

```text id="twoslit-out"
path diff   |A1 + A2|^2   |A1|^2 + |A2|^2   4 cos^2(delta/2)
0.00 lam        4.000             2.000              4.000
0.25 lam        2.000             2.000              2.000
0.50 lam        0.000             2.000              0.000
0.75 lam        2.000             2.000              2.000
1.00 lam        4.000             2.000              4.000
overlap 1.0: bright 4.0, dark 0.0, visibility 1.0
overlap 0.5: bright 3.0, dark 1.0, visibility 0.5
overlap 0.0: bright 2.0, dark 2.0, visibility 0.0
```

Adding probabilities gives 2 everywhere, a flat screen. Adding amplitudes gives the fringes, from 4 down to 0. The last three lines preview the which-path discussion below. The number $g$ says how alike the detector records for the two slits are, from 1 (identical records) to 0 (completely distinguishable). The visibility $(\text{bright} - \text{dark})/(\text{bright} + \text{dark})$ measures how sharp the fringes are: 1 for full fringes, 0 for none.

**Light, then electrons.** In 1803 Thomas Young demonstrated to the Royal Society that light interferes. He split a sunbeam with a thin slip of card and saw fringes in its shadow, which vanished when he blocked the light on either side of the card. For the next century interference was the main evidence that light is a wave. Electrons, on the classical view, are particles, and particles sent through two slits should pile up in two heaps behind the slits with no dark bands. They do not. In 1927 Clinton Davisson and Lester Germer scattered electrons from a nickel crystal and saw diffraction, with the rows of atoms acting as slits. In 1961 Claus Jönsson made genuine multi-slit interference with electrons passing through slits he had fabricated.

The most direct version came in 1989 from Akira Tonomura's group at Hitachi. They sent electrons through an electron biprism, a thin charged wire that splits an electron wave into two parts the way two slits do, at such a low rate that each electron reached the detector before the next one left the source. Each electron made one dot, at one spot on the detector. Dot by dot, the fringes built up (Figure 5). Because only one electron was in the apparatus at a time, the pattern cannot come from electrons in a beam jostling each other.

The program imitates that experiment. Each simulated electron lands at a random point, drawn with probability proportional to the intensity pattern.

<details><summary>Full program: electrons one at a time</summary>

```python title="buildup.py"
# Electrons arrive one at a time; each lands at a random point drawn from |amplitude|^2.
import math
import random

random.seed(1989)


def pattern(x):                  # x in fringe spacings: cos^2 fringes under a smooth envelope
    return math.cos(math.pi * x) ** 2 * math.exp(-(x / 3) ** 2)


def one_electron():              # rejection sampling: accept x with probability pattern(x)
    while True:
        x = random.uniform(-6, 6)
        if random.random() < pattern(x):
            return x


hits = [one_electron() for _ in range(970)]
for n in (10, 130, 970):
    offset = [abs(x % 1 - 0.5) for x in hits[:n]]      # 0.5 at a bright centre, 0 at a dark one
    bright = sum(1 for d in offset if d > 0.4)
    dark = sum(1 for d in offset if d < 0.1)
    print(f"{n:4d} electrons: {bright:3d} near bright centres, {dark:2d} near dark centres")
```

</details>

```text id="buildup-out"
  10 electrons:   4 near bright centres,  0 near dark centres
 130 electrons:  59 near bright centres,  1 near dark centres
 970 electrons: 366 near bright centres, 14 near dark centres
```

The bands near bright centres and near dark centres have the same width, yet after 970 electrons the first holds 366 dots and the second 14.

![Three dark panels of a detector screen with a yellow dot where each simulated electron landed. With 10 electrons the dots look scattered at random. With 130 they begin to gather in vertical stripes. With 970 the stripes are clear: bands with many dots separated by bands with almost none.](figures/buildup.svg)

*Figure 5. Simulated single-electron arrivals after 10, 130 and 970 electrons.*

**Asking which slit.** Place a detector at the slits that records which one each electron passes. The fringes vanish and the screen shows two overlapping heaps, intensity $2I_0$ everywhere, exactly what adding probabilities predicts. A detector that gathers only partial information leaves partly washed-out fringes, and the more information it gathers, the fainter the fringes. The loss does not come from the detector kicking the electron. What counts is whether a record of the path has been made somewhere, in any medium at all, and it makes no difference whether anyone ever reads it.

> [!DEEPER] Going deeper
> **Partial information as an inner product.** Let the detector end in state $|d_1\rangle$ when the electron passes slit 1 and $|d_2\rangle$ for slit 2, both unit vectors in the sense of [the chapter on Dirac notation](/vectors-and-dirac-notation). The intensity then becomes $I = |A|^2\big(2 + 2\,\mathrm{Re}(\langle d_1|d_2\rangle e^{i\delta})\big)$. If the two records are identical, $\langle d_1|d_2\rangle = 1$ and the full fringes return. If they are perfectly distinguishable, $\langle d_1|d_2\rangle = 0$ and the fringes are gone. For a real overlap $g$ in between, the brightest and darkest intensities are $2 + 2g$ and $2 - 2g$ (in units of $I_0$), and the fringe visibility, $(I_{\max} - I_{\min})/(I_{\max} + I_{\min})$, equals $g$. The last lines of the program print the case $g = 0.5$.

The experiments come down to four observations.

1. Each electron is detected at one point, whole.
2. The probability of landing at a point follows the interference pattern.
3. Both slits must be open for the pattern, even though electrons pass one at a time.
4. Knowing which slit an electron used destroys the pattern.

Quantum mechanics describes this as a **superposition**: the electron's state is a combination of "through slit 1" and "through slit 2", each with a complex amplitude. The amplitudes add, and squaring the modulus of their sum gives the probability. Probabilities are never negative, so adding them can only increase the total, while amplitudes carry phases and can cancel, as $|1 + e^{i\pi}|^2 = 0$ shows. The gap between adding amplitudes and adding probabilities sits at the heart of quantum mechanics. Quantum algorithms exploit it to outrun the best known classical methods on certain problems.

> [!WARNING]
> The phrase "the electron goes through both slits" is a metaphor. No detector ever finds half an electron, or half its charge, at one slit. What passes through each slit is a possibility with an amplitude.

<Quiz id="q6" />

<Quiz id="q7" />

## De Broglie's matter waves {#de-broglie}

Louis de Broglie, still working on his doctorate in Paris, reversed the photon argument in 1924. A photon of energy $E = h\nu$ carries momentum

$$
p = \frac{E}{c} = \frac{h\nu}{c} = \frac{h}{\lambda}.
$$

If light waves have particle properties, perhaps particles have wave properties. De Broglie suggested that anything in motion carries a wavelength

$$
\lambda = \frac{h}{p},
$$

so the larger the momentum, the shorter the wave. The electron fringes of the previous section obey $d\sin\theta = m\lambda$ with exactly this $\lambda$.

An electron accelerated through 100 V gains $K = 100$ eV $= 1.602 \times 10^{-17}$ J. Its momentum is $p = \sqrt{2mK} = 5.40 \times 10^{-24}$ kg m/s, and its wavelength is $\lambda = h/p = 1.23 \times 10^{-10}$ m $= 0.123$ nm. That is comparable to the distance between neighbouring atoms in a solid. Crystals therefore act as gratings for electrons, and electron microscopes can resolve single atoms. A cricket ball of 0.16 kg bowled at 40 m/s has $p = 6.4$ kg m/s and $\lambda = 1.0 \times 10^{-34}$ m, about $10^{-19}$ times the size of a proton. All matter is wavy in this sense. Planck's constant is tiny, though, and for a ball the wavelength lies hopelessly far below anything measurable, which explains why the effect went unnoticed before 1900.

The idea also explains Bohr's rule. If the electron in hydrogen is a wave travelling round its orbit, the wave must join up smoothly with itself after one trip, so a whole number of wavelengths must fit around the circumference:

$$
2\pi r = n\lambda = \frac{nh}{mv}
\;\Longrightarrow\;
mvr = \frac{nh}{2\pi} = n\hbar .
$$

Quantised energies are resonances of a matter wave, like the notes of a guitar string.

<details><summary>Full program: de Broglie wavelengths and standing waves</summary>

```python title="debroglie.py"
# De Broglie wavelengths, and Bohr's rule read as a standing wave.
import math

h, e, m = 6.62607015e-34, 1.602176634e-19, 9.1093837015e-31
hbar, a0 = h / (2 * math.pi), 5.29177210903e-11

K = 100 * e                                  # an electron accelerated through 100 V
p = math.sqrt(2 * m * K)
print(f"electron: K = {K:.3e} J, p = {p:.3e} kg m/s, lambda = {h / p * 1e9:.3f} nm")

p_ball = 0.16 * 40                           # a cricket ball, 0.16 kg at 40 m/s
print(f"ball: p = {p_ball:.1f} kg m/s, lambda = {h / p_ball:.1e} m")

for n in (1, 2, 3):                          # Bohr orbit n: radius n^2 a0, L = n hbar
    r = n * n * a0
    v = n * hbar / (m * r)
    turns = 2 * math.pi * r / (h / (m * v))  # wavelengths that fit around the orbit
    print(f"n = {n}: v = {v:.3e} m/s, wavelengths around the orbit = {turns:.6f}")
```

```text id="debroglie-out"
electron: K = 1.602e-17 J, p = 5.403e-24 kg m/s, lambda = 0.123 nm
ball: p = 6.4 kg m/s, lambda = 1.0e-34 m
n = 1: v = 2.188e+06 m/s, wavelengths around the orbit = 1.000000
n = 2: v = 1.094e+06 m/s, wavelengths around the orbit = 2.000000
n = 3: v = 7.292e+05 m/s, wavelengths around the orbit = 3.000000
```

</details>

Look back at the sequence. Planck in 1900, Einstein in 1905, Bohr in 1913 and de Broglie in 1924 each guessed one rule that fitted one experiment, and none of the rules came from a deeper theory. Within three years of de Broglie's thesis there were two complete theories. Werner Heisenberg's matrix mechanics appeared in 1925 and was recast in the language of matrices by Max Born and Pascual Jordan the same year. Erwin Schrödinger's wave mechanics followed in 1926. Before long the two were proved equivalent: one theory, written in two ways. Paul Dirac's transformation theory of 1927 unified them, his textbook of 1930 set out the result, and in 1939 he introduced the bra-ket notation of [the chapter on Dirac notation](/vectors-and-dirac-notation). The matrix form, hidden inside the wave equation, is what a quantum computer manipulates.

<Quiz id="q8" />

## Four rules for the new theory {#four-rules}

Classical physics predicted that a hot object radiates infinite power, that light of any colour ejects electrons if it is bright enough, that atoms collapse while emitting a continuous spectrum, and that electrons never interfere. All four predictions are wrong. Any theory that replaces classical physics has to reproduce four rules taken from the experiments.

1. **Energy comes in quanta.** Light of frequency $\nu$ is exchanged in photons of energy $h\nu$, and bound systems such as atoms have discrete energy levels.
2. **Matter has a wavelength** $\lambda = h/p$.
3. **The wave sets probabilities.** Particles always arrive whole, and the chance of detecting one at a place equals $|\text{amplitude}|^2$ there. It has to be a squared amplitude, because only amplitudes can cancel between alternatives.
4. **Records destroy interference.** Any record of which alternative happened, kept anywhere, removes the interference between the alternatives.

It helps to write the first two rules in the language of waves. With the wave number $k = 2\pi/\lambda$ and the angular frequency $\omega = 2\pi\nu$, they read

$$
p = \hbar k, \qquad E = \hbar\omega .
$$

The [next chapter](/the-schrodinger-equation) looks for an equation obeyed by a wave with exactly these two properties. Discrete energies, interference and probabilities all follow from it, with no extra rules added by hand.

## Sources {#sources}

- M. Planck, "Zur Theorie des Gesetzes der Energieverteilung im Normalspectrum", *Verhandlungen der Deutschen Physikalischen Gesellschaft* 2, 1900.
- P. Lenard, "Ueber die lichtelektrische Wirkung", *Annalen der Physik* 8, 1902.
- A. Einstein, "Über einen die Erzeugung und Verwandlung des Lichtes betreffenden heuristischen Gesichtspunkt", *Annalen der Physik* 17, 1905.
- R. A. Millikan, "A direct photoelectric determination of Planck's h", *Physical Review* 7, 1916.
- E. Rutherford, *Philosophical Magazine* 21, 1911; N. Bohr, "On the constitution of atoms and molecules", *Philosophical Magazine* 26, 1913.
- T. Young, Bakerian Lecture, *Philosophical Transactions of the Royal Society* 94, 1804.
- C. Davisson and L. H. Germer, *Physical Review* 30, 1927; C. Jönsson, *Zeitschrift für Physik* 161, 1961; A. Tonomura and others, *American Journal of Physics* 57, 1989.
- L. de Broglie, "Recherches sur la théorie des quanta", *Annales de Physique* 3, 1925.
- R. P. Feynman, R. B. Leighton and M. Sands, *The Feynman Lectures on Physics*, volume III, chapter 1, 1965.
