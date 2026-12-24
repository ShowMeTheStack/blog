---
title: "Building a Quantum Computer"
slug: "building-a-quantum-computer"
date: "2026-12-24"
updated: "2026-12-24"
description: "What a physical qubit has to offer, how a Hamiltonian switched on for a measured time becomes a quantum gate, and how superconducting circuits, trapped ions, neutral atoms, photons, silicon spins and topological proposals meet those demands, with the questions that make a hardware announcement readable."
tags: [quantum-computing, hardware, divincenzo-criteria, transmon, trapped-ions, neutral-atoms, rydberg-blockade, photonics, spin-qubits, majorana]
series: "quantum-computing"
series_order: 20
teaches: [qc-divincenzo-criteria, qc-coherence-to-gate-ratio, qc-drive-as-rotation, qc-rotating-wave-approximation, qc-virtual-z, qc-cz-from-zz, qc-transmon, qc-millikelvin-operation, qc-trapped-ions, qc-molmer-sorensen-gate, qc-neutral-atoms, qc-rydberg-blockade, qc-dual-rail-photons, qc-hong-ou-mandel, qc-silicon-spin-qubits, qc-topological-qubits, qc-platform-comparison, qc-scaling-problems, qc-reading-hardware-claims]
mentions: [qc-rabi-oscillation, qc-anharmonicity, qc-bloch-sphere, qc-t1-t2, qc-surface-code, qc-logical-qubit, qc-quantum-volume, qc-randomised-benchmarking]
prerequisites: [quantum-error-correction, decoherence-and-noise, wavefunctions-tunnelling-and-two-levels, the-bloch-sphere, tensor-products-and-many-qubits]
merged_from: []
---

So far a qubit has been a column of two complex numbers and a quantum gate has been a matrix. A machine has to hold those numbers in a physical object, change them on command and read them out, while its surroundings try to measure them first. This chapter lists the demands every candidate must meet, shows how a quantum gate is made physically, and then visits the six platforms that large teams are building. For each it asks how qubits are stored and driven, works one calculation, and weighs strengths against weaknesses. Status numbers are those of December 2026 and will change quickly.

The programs are small models for learning; laboratories use carefully validated simulation and control software.

**Prerequisites:** anharmonicity and [Rabi oscillation](/wavefunctions-tunnelling-and-two-levels#rabi), quantum gates as [Bloch-sphere rotations](/the-bloch-sphere#rotations), $T_1$ and $T_2$ from [decoherence](/decoherence-and-noise), and thresholds from [error correction](/quantum-error-correction).

## The scorecard: what a qubit must offer {#divincenzo}

In 2000 David DiVincenzo listed the conditions a physical system must satisfy to serve as a quantum computer. The list is still the field's scorecard.

1. **A scalable system of well-characterised qubits.** Each qubit is a two-level system that can be addressed on its own. Well-characterised means its Hamiltonian is known, including the terms that couple it to its surroundings; scalable means adding qubits needs no new invention each time.
2. **Initialisation** of the register to $\ket{00\cdots0}$. Every algorithm starts there, and error correction consumes a steady supply of fresh $\ket{0}$ ancillas.
3. **Coherence that lasts long compared with an operation.** The number that counts is the ratio $T_2/t_{\mathrm{op}}$, where $t_{\mathrm{op}}$ is the duration of one quantum gate: roughly how many operations fit inside the coherence time.
4. **A universal set of quantum gates,** such as $\{H, T, \mathrm{CNOT}\}$ or any set that generates the same operations.
5. **Measurement of individual qubits** in the computational basis, fast and accurate, without disturbing the others.

Two further conditions concern communication: converting a stationary qubit into a **flying qubit**, a photon that carries quantum information between places, and transmitting flying qubits faithfully. These are criteria six and seven. Every platform plans to grow by linking modules, so they now matter for computing too.

Criterion 3 is where raw numbers mislead. A qubit with $T_2 = 1$ s and operations of 1 ms, and another with $T_2 = 100\ \mu$s and operations of 100 ns, give

$$
\frac{1\ \text{s}}{1\ \text{ms}} = 10^3 = \frac{100\ \mu\text{s}}{100\ \text{ns}},
$$

so by criterion 3 they are equally good, although the first $T_2$ is ten thousand times longer.

The criteria also pull against each other. Long coherence asks for isolation; quantum gates and readout (criteria 4 and 5) ask for a qubit the controls can reach strongly. Whatever a control field can reach, a stray field can reach too, and each platform strikes its own balance.

<Quiz id="q1" />

## Making a quantum gate from a Hamiltonian {#gates}

In the laboratory a quantum gate is a time evolution $U = e^{-i\hat{H}t/\hbar}$ under a Hamiltonian the experimenter can switch on and off. Write the qubit's own Hamiltonian as

$$
\hat{H}_0 = -\tfrac{1}{2}\hbar\omega_q Z ,
$$

so $\ket{0}$ has energy $-\hbar\omega_q/2$, $\ket{1}$ has $+\hbar\omega_q/2$, and the gap is $\hbar\omega_q$. Left alone, the state precesses about $z$ at angular frequency $\omega_q$.

**The drive.** Shine on the qubit an oscillating field (microwaves or laser light) at the resonant frequency $\omega_q$, with strength given by the **Rabi frequency** $\Omega$ and phase $\varphi$. In a frame turning with the free precession, which is how control electronics referenced to a clock at $\omega_q$ see it, the drive becomes

$$
\begin{aligned}
\hat{H}_{\mathrm{drive}} &= \frac{\hbar\Omega}{2}\left(\cos\varphi\, X + \sin\varphi\, Y\right)\\
&= \frac{\hbar\Omega}{2}\,\mathbf{n}\cdot\boldsymbol{\sigma},
\end{aligned}
$$

with $\mathbf{n} = (\cos\varphi, \sin\varphi, 0)$ on the equator of the Bloch sphere. The transformed drive also has terms oscillating at $2\omega_q$, and the **rotating-wave approximation** drops them: when $\Omega \ll \omega_q$ they swing back and forth many times during one rotation and average to almost nothing. A constant $\hat{H}_{\mathrm{drive}}$ generates a rotation,

$$
U(t) = e^{-i\Omega t\,\mathbf{n}\cdot\boldsymbol{\sigma}/2} = R_{\mathbf{n}}(\Omega t),
$$

so the phase $\varphi$ picks the axis and $\Omega t$ is the angle. With $\Omega t = \pi$ and $\varphi = 0$ the pulse is a **$\pi$ pulse**, $R_x(\pi) = -iX$, a NOT operation carrying the global phase $-i$. With $\Omega t = \pi/2$ it takes $\ket{0}$ to the equator, and $\varphi = \pi/2$ rotates about $y$.

Rotations about $z$ need no pulse. The controller can redefine its phase reference, shifting the phase of every later pulse. This **virtual Z** takes no time and has no error, because nothing physical happens to the qubit.

A rotation by $\theta$ takes $t = \theta/\Omega$: at $\Omega/2\pi = 25$ MHz a $\pi$ pulse lasts 20 ns. A stronger drive is faster, but a qubit that couples strongly to its control line usually couples strongly to stray fields, which shortens $T_2$; and once $\Omega$ nears $\omega_q$ the approximation fails. The program drives a 5 GHz qubit in the laboratory frame, with no approximation, and compares the result with $R_{\mathbf{n}}(\Omega t)$.

```python title="drive.py"
import numpy as np

X = np.array([[0, 1], [1, 0]], dtype=complex)
Y = np.array([[0, -1j], [1j, 0]])
Z = np.diag([1, -1]).astype(complex)
def step(h, dt):                      # e^{-i (h . sigma) dt} for a real 3-vector h
    a = np.linalg.norm(h)
    return np.cos(a * dt) * np.eye(2) - 1j * np.sin(a * dt) * (h[0] * X + h[2] * Z) / a
def drive(w0, W, phi, t, steps=40000):  # lab frame, hbar = 1: H = -(w0/2) Z + W cos(w0 s - phi) X
    psi, dt = np.array([1, 0], dtype=complex), t / steps
    for k in range(steps):
        s = (k + 0.5) * dt
        psi = step([W * np.cos(w0 * s - phi), 0, -w0 / 2], dt) @ psi
    return np.exp(-1j * w0 * t / 2 * np.array([1, -1])) * psi   # remove the free precession
def R(phi, theta):                    # rotation by theta about the axis (cos phi, sin phi, 0)
    n = np.cos(phi) * X + np.sin(phi) * Y
    return np.cos(theta / 2) * np.eye(2) - 1j * np.sin(theta / 2) * n
w0 = 2 * np.pi * 5.0                  # a 5 GHz qubit; time in ns, frequencies in GHz
for f, phi, t in [(0.025, 0, 20), (0.025, 0, 10), (0.025, np.pi / 2, 20), (1.0, 0, 0.5), (2.5, 0, 0.2)]:
    W = 2 * np.pi * f                 # Rabi frequency Omega
    psi, ideal = drive(w0, W, phi, t), R(phi, W * t) @ [1, 0]
    print(f"Omega/2pi {f * 1000:5.0f} MHz  phi {phi:.2f}  t {t:4.1f} ns  "
          f"P1 {abs(psi[1]) ** 2:.4f}  miss {1 - abs(np.vdot(ideal, psi)) ** 2:.0e}")
```

```text id="drive-out"
Omega/2pi    25 MHz  phi 0.00  t 20.0 ns  P1 1.0000  miss 2e-06
Omega/2pi    25 MHz  phi 0.00  t 10.0 ns  P1 0.5000  miss 4e-07
Omega/2pi    25 MHz  phi 1.57  t 20.0 ns  P1 1.0000  miss 1e-05
Omega/2pi  1000 MHz  phi 0.00  t  0.5 ns  P1 0.9974  miss 3e-03
Omega/2pi  2500 MHz  phi 0.00  t  0.2 ns  P1 0.9818  miss 2e-02
```

Here `miss` is one minus the overlap probability with the ideal rotation. At 25 MHz all three pulses match the formula to a few parts in a million. A drive at a fifth of the qubit frequency misses by about $3\times10^{-3}$, and at half of it by about $2\times10^{-2}$.

> [!DEEPER] Going deeper: the rotating frame and the virtual Z
> In the laboratory frame the drive is $\hbar\Omega\cos(\omega_q t - \varphi)\,X$. Write $\ket{\psi} = U_0(t)\ket{\psi_{\mathrm{rot}}}$ with $U_0 = e^{-i\hat{H}_0 t/\hbar}$. In that frame $X$ becomes $X\cos\omega_q t + Y\sin\omega_q t$, and the product of cosines gives
> $$
> \begin{aligned}
> \hat{H}_{\mathrm{rot}} &= \tfrac{\hbar\Omega}{2}\left(\cos\varphi\,X + \sin\varphi\,Y\right)\\
> &\quad + \tfrac{\hbar\Omega}{2}\left(\cos(2\omega_q t - \varphi)\,X\right.\\
> &\qquad\left. +\ \sin(2\omega_q t - \varphi)\,Y\right).
> \end{aligned}
> $$
> The second part turns at $2\omega_q$, ten billion times per second for a 5 GHz qubit, and averages close to zero over a rotation; dropping it leaves $\hat{H}_{\mathrm{drive}}$. The virtual Z rests on the identity $R_z(\theta)\,R_{\varphi}(\alpha)\,R_z(-\theta) = R_{\varphi+\theta}(\alpha)$, where $R_\varphi$ rotates about $(\cos\varphi, \sin\varphi, 0)$. A $z$ rotation in mid-circuit can be pushed to the end by shifting the phase of every later pulse by $-\theta$; at the end it sits in front of a $Z$-basis measurement, which it cannot change.

**Two-qubit operations.** To entangle two qubits the Hamiltonian needs a term involving both, and the simplest is

$$
\hat{H}_{\mathrm{int}} = \tfrac{1}{2}\hbar J\, Z\otimes Z .
$$

It arises in any device where flipping one qubit changes the transition frequency of its partner. On $\ket{00}, \ket{01}, \ket{10}, \ket{11}$, $Z \otimes Z = \mathrm{diag}(1, -1, -1, 1)$, so leaving the interaction on for a time $t$ gives

$$
U(t) = \mathrm{diag}\!\left(e^{-iJt/2},\ e^{iJt/2},\ e^{iJt/2},\ e^{-iJt/2}\right).
$$

Stop when $Jt = \pi/2$. The phases are $e^{\mp i\pi/4}$, and removing the global phase $e^{-i\pi/4}$ leaves $\mathrm{diag}(1, i, i, 1)$. Apply $S^\dagger = \mathrm{diag}(1, -i)$ to each qubit; together they act as $\mathrm{diag}(1, -i, -i, (-i)^2) = \mathrm{diag}(1, -i, -i, -1)$, and the product of the diagonals is

$$
\mathrm{diag}(1, 1, 1, -1) = \mathrm{CZ}.
$$

Since $HZH = X$, Hadamards on the target before and after turn CZ into CNOT. The time is $t \approx \pi/(2J)$, so a coupling of $J/2\pi = 5$ MHz makes a CZ in 50 ns.

```python title="zz_cz.py"
import numpy as np

Z, I = np.diag([1, -1]), np.eye(2)
H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
zz = np.diag(np.kron(Z, Z))                  # Z(x)Z on 00, 01, 10, 11
J = 2 * np.pi * 5e6                          # coupling J/2pi = 5 MHz, in rad/s
t = np.pi / (2 * J)                          # interaction on until J t = pi/2
U = np.diag(np.exp(-1j * J * t * zz / 2))    # e^{-i (J t / 2) Z(x)Z}, hbar = 1
Sdg = np.diag([1, -1j])
CZ = np.exp(1j * np.pi / 4) * np.kron(Sdg, Sdg) @ U   # local S-dagger, drop global phase
CNOT = np.kron(I, H) @ CZ @ np.kron(I, H)    # Hadamards on the target
want = np.eye(4)[[0, 1, 3, 2]]
print("Z(x)Z diagonal  ", zz)
print("gate time        %.0f ns" % (t * 1e9))
print("U e^(i pi/4)    ", np.round(np.diag(U) * np.exp(1j * np.pi / 4), 6) + 0)
print("CZ diagonal     ", np.round(np.diag(CZ).real, 6) + 0)
print("CNOT is correct ", np.allclose(CNOT, want))
```

```text id="zz-out"
Z(x)Z diagonal   [ 1 -1 -1  1]
gate time        50 ns
U e^(i pi/4)     [1.+0.j 0.+1.j 0.+1.j 1.+0.j]
CZ diagonal      [ 1.  1.  1. -1.]
CNOT is correct  True
```

That is the whole job of the hardware: switch chosen Hamiltonian terms on chosen qubits for precisely timed intervals, a drive for one qubit and an interaction for two, and hold all other terms near zero while qubits wait. Each platform is one way of building those switches.

<Quiz id="q2" />

## Superconducting circuits {#transmons}

Superconducting circuits put the most qubits on one chip in 2026; Google, IBM, Rigetti, IQM and others build them. The usual design is the **transmon**: a Josephson junction shunted by a capacitor.

**Why the junction.** An LC circuit is a harmonic oscillator, with levels $E_n = \hbar\omega(n + \tfrac{1}{2})$ and $\omega = 1/\sqrt{LC}$. The levels are equally spaced, so a drive tuned to the $0\to1$ step also drives $1\to2$ and keeps climbing: the state leaks out of the qubit. A **Josephson junction** is two superconducting electrodes separated by an insulating film a few atoms thick; paired electrons (Cooper pairs) tunnel across the film, and the device acts as a nonlinear inductor. With it the ladder becomes uneven,

$$
E_n - E_0 \approx \hbar\omega_q\,n - \frac{E_C}{2}\,n(n-1),
$$

where $E_C$ is the charging energy. The $1\to2$ step is smaller than the $0\to1$ step by $E_C$. Typically $\omega_q/2\pi$ is 4 to 6 GHz and the $1\to2$ transition lies 100 to 300 MHz lower. A pulse addresses only the bottom two levels if its spread of frequencies stays below $E_C/\hbar$, and since shorter pulses spread wider, a transmon $\pi$ pulse takes 20 to 40 ns.

![Two energy ladders side by side. On the left, an LC oscillator with four equally spaced levels, 0 to 3, each gap 5 GHz; a blue arrow for a drive at 5 GHz excites 0 to 1, and red arrows show the same drive climbing on from 1 to 2 and 2 to 3, labelled leaks upward. On the right, a transmon drawn as a capacitor C in parallel with a junction J, a box with a cross. Its gaps are 5 GHz, 4.75 GHz and 4.5 GHz; the drive excites only 0 to 1, and a grey dashed arrow shows that the next step is off by 0.25 GHz.](figures/transmon-ladders.svg)

*Figure 1. An even ladder lets a drive climb out of the qubit; the junction makes the ladder uneven, so only the bottom step is driven.*

**Operations and readout.** One-qubit quantum gates are microwave pulses on a line on the chip. Two-qubit operations use a capacitive coupling between neighbours, often through a tunable coupler, giving a $ZZ$ or exchange interaction in about 40 to 100 ns. For readout, each qubit is coupled to a microwave resonator whose frequency shifts with the qubit's state; a weak microwave tone bounced off the resonator picks up that shift, and a near-quantum-limited amplifier boosts it.

**Why millikelvin.** In thermal equilibrium the excited state has relative weight $e^{-\hbar\omega_q/k_BT}$. For a 5 GHz qubit

$$
\begin{aligned}
\frac{\hbar\omega_q}{k_B} &= \frac{(1.055\times10^{-34})(2\pi)(5\times10^{9})}{1.381\times10^{-23}}\\
&\approx 0.24\ \text{K}.
\end{aligned}
$$

At 0.24 K the weights are 1 and $e^{-1}$, so $e^{-1}/(1 + e^{-1}) \approx 27\%$ of qubits start in $\ket{1}$, which is useless. At 20 mK the exponent is $0.24/0.020 = 12$ and the excited fraction is $e^{-12} \approx 6\times10^{-6}$, below any error rate that matters.

<details><summary>Full program</summary>

```python title="thermal.py"
import math

h, kB = 6.62607015e-34, 1.380649e-23      # exact SI values of Planck and Boltzmann
f01 = 5e9                                  # a 5 GHz transmon
T_q = h * f01 / kB                         # hbar omega01 / kB = h f01 / kB
print(f"h f01 / kB = {T_q:.3f} K")
for T in (0.24, 0.1, 0.05, 0.02):
    w = math.exp(-T_q / T)                 # Boltzmann weight of |1> relative to |0>
    print(f"T = {T * 1000:3.0f} mK  exponent {T_q / T:5.2f}  excited fraction {w / (1 + w):.1e}")
```

```text id="thermal-out"
h f01 / kB = 0.240 K
T = 240 mK  exponent  1.00  excited fraction 2.7e-01
T = 100 mK  exponent  2.40  excited fraction 8.3e-02
T =  50 mK  exponent  4.80  excited fraction 8.2e-03
T =  20 mK  exponent 12.00  excited fraction 6.2e-06
```

</details>

Transmons therefore run at 10 to 20 mK in a dilution refrigerator, colder than the 2.7 K of interstellar space. Superconductivity alone does not need this, since aluminium superconducts below 1.2 K. The extra cold is for initialisation and for suppressing thermal microwave photons that would dephase the qubits.

**Strengths.** Operations are fast, chips are made by lithography, and processors with a hundred or more qubits are common: Willow, from Google, has 105, IBM's Heron family about 156, and IBM's Condor put 1121 on one chip in 2023. The microwave toolchain is mature, and the best demonstrations of error correction below threshold are on transmons.

**Weaknesses.** $T_1$ is about 70 to 300 $\mu$s across large processors in December 2026, though single research devices passed 1 ms in 2025. It is limited by microscopic two-level defects in oxide layers, which drift daily and force recalibration. The wiring fixes which qubits can interact; on most chips each qubit talks to four neighbours on a square grid, which suits the surface code and makes other layouts cost extra swaps. A cosmic ray or radiation burst can hit the whole chip and cause correlated errors on many qubits, which local codes cannot handle.

<Quiz id="q3" />

## Trapped ions {#ions}

A trapped ion is a charged atom, usually missing one electron, so electric fields can grip it. Ions were among the first systems to perform a two-qubit quantum gate, proposed by Cirac and Zoller and demonstrated by Monroe's group, both in 1995, and they still hold the highest fidelities. Quantinuum, IonQ, AQT, Oxford Ionics and university laboratories build them.

**The qubit.** It lives in the hyperfine structure of the lowest electronic level of an ion such as $^{171}$Yb$^+$, $^{43}$Ca$^+$ or $^{137}$Ba$^+$, where two sublevels a few GHz apart serve as $\ket{0}$ and $\ket{1}$. Ions of one isotope are identical, since no fabrication step adds variation. Decay from $\ket{1}$ to $\ket{0}$ takes hours or longer, so $T_1$ is effectively infinite, and phase coherence lasting many seconds has been measured.

**Trapping, initialising, reading.** A **Paul trap** holds a line of ions with oscillating electric fields from electrodes, often patterned on a chip. Lasers cool the ions to the ground state of their motion, and **optical pumping**, light that keeps exciting every state except $\ket{0}$ until the ion settles there, initialises the qubit. Readout is **state-dependent fluorescence**: a laser drives a transition only $\ket{1}$ can make, so a $\ket{1}$ ion glows and a $\ket{0}$ ion stays dark, with fidelity above 99.9%.

![Seven ions, numbered 1 to 7, sit in a line between trap electrodes: RF, DC and RF segments above and one RF electrode below. A wavy band under the chain is labelled shared motion, the quantum bus. Two red laser beams come down through gaps in the upper electrodes onto ions 2 and 6, labelled addressed beams. An inset shows one ion's levels: ket 1 and ket 0, a hyperfine pair a few GHz apart, and an excited level above. A laser arrow from ket 1 to the excited level is marked laser drive; ket 1 glows and ket 0 stays dark.](figures/ion-chain.svg)

*Figure 2. A linear ion chain. The ions' shared motion couples any pair, and only an ion in $\ket{1}$ fluoresces.*

**Operations.** One-qubit quantum gates are laser or microwave pulses, the same drive as before. Two-qubit operations use motion: the ions repel each other, so the chain vibrates as a whole. In the **Mølmer-Sørensen scheme**, a laser gives ion $i$ a push whose direction depends on its qubit state, and a second pulse on ion $j$ undoes that push only for the right pairing of the two qubit states. What remains is a phase depending on both qubits jointly, an effective $ZZ$ or $XX$ interaction, which with single-qubit corrections is a controlled-phase operation. Every ion shares the motion, so any pair in a chain can be coupled directly: connectivity is all-to-all, with no swaps.

**Strengths.** Two-qubit fidelity of 99.9% is routine on Quantinuum's machines, and IonQ reported a record above 99.99% in late 2025 with control methods developed at Oxford Ionics. Coherence is long, the qubits identical and readout excellent, and Quantinuum's machines have been the workhorse of logical-qubit demonstrations.

**Weaknesses.** Ions are slow. Two-qubit operations take 10 to 100 $\mu$s and readout hundreds of microseconds. That is about a thousandfold slower than transmons for the same circuit. Once a chain holds more than a few dozen ions, its vibration frequencies bunch together, so larger machines use the **QCCD** (quantum charge-coupled device) design, shuttling ions between trap zones, which costs more time. The lasers are complex, and December 2026 machines have tens of qubits up to about 100.

<Quiz id="q4" />

## Neutral atoms {#neutral-atoms}

An **optical tweezer** is a tightly focused laser beam that traps one atom at its focus; a spatial light modulator or a pair of acousto-optic deflectors splits one beam into a whole array. From 2016 to 2025 array sizes rose from a handful of atoms to several thousand. QuEra, Pasqal, Atom Computing, Infleqtion and groups at Harvard and Caltech build them. Qubits are stored in hyperfine levels of the atomic ground state of rubidium, caesium, strontium or ytterbium, with coherence of seconds and identical atoms.

**Making atoms interact.** Ground-state atoms barely interact. In a **Rydberg state** the outer electron is excited to a huge orbit, principal quantum number $n$ around 50 to 70, and two Rydberg atoms a few micrometres apart shift the energy of $\ket{rr}$ by the van der Waals interaction $V(R) = C_6/R^6$.

**The blockade.** Let a laser with Rabi frequency $\Omega$ couple $\ket{1}$ to the Rydberg state $\ket{r}$. If atom 1 is already in $\ket{r}$ and $V(R) \gg \hbar\Omega$, the laser on atom 2 is off resonance and cannot excite it. $V$ equals $\hbar\Omega$ at the **blockade radius**

$$
R_b = \left(\frac{C_6}{\hbar\Omega}\right)^{1/6}.
$$

For rubidium in the $70S$ state, $C_6/h \approx 9\times10^5$ MHz $\mu$m$^6$, and with $\Omega/2\pi = 5$ MHz

$$
\begin{aligned}
R_b &= \left(\frac{9\times10^5}{5}\right)^{1/6}\\
&= (1.8\times10^5)^{1/6} \approx 7.5\ \mu\text{m}.
\end{aligned}
$$

Atoms are a few micrometres apart, so neighbours block each other while atoms several sites away are free.

![A grid of tweezer sites in three rows of five, 4 micrometres apart, each holding an atom except one empty ring. The centre atom, drawn red and marked r, is in a Rydberg state, and a shaded disc of radius R_b = 7.5 micrometres surrounds it. A diagonal neighbour inside the disc is labelled blocked; the atom two sites to the right, 8 micrometres away and outside the disc, is labelled free. A curved arrow under the grid shows a tweezer carrying an atom toward the empty site.](figures/rydberg-blockade.svg)

*Figure 3. A Rydberg atom blocks excitation inside the blockade disc, and moving tweezers carry atoms to new partners.*

**The CZ.** Apply a $\pi$ pulse to atom 1, a $2\pi$ pulse to atom 2 and a $\pi$ pulse to atom 1, all on $\ket{1}\leftrightarrow\ket{r}$. A full $2\pi$ rotation multiplies a state by $-1$, as the Bloch-sphere chapter showed. Follow each basis state:

- $\ket{00}$: no laser acts, phase $+1$.
- $\ket{01}$: atom 2 makes a $2\pi$ loop, phase $-1$.
- $\ket{10}$: atom 1 goes to $\ket{r}$ and back, two $\pi$ pulses making $2\pi$, phase $-1$.
- $\ket{11}$: atom 1 goes to $\ket{r}$, which blocks atom 2; atom 1 returns, completing $2\pi$, phase $-1$.

The result $\mathrm{diag}(1, -1, -1, -1)$ equals $(Z\otimes Z)\,\mathrm{CZ}$, a CZ up to single-qubit $Z$ corrections. The pulses add to $\pi + 2\pi + \pi = 4\pi$, so they last

$$
\frac{4\pi}{\Omega} = \frac{4\pi}{2\pi \times 5\ \text{MHz}} = 0.4\ \mu\text{s}.
$$

The program gives each atom three levels and shifts $\ket{rr}$ by $100\,\hbar\Omega$.

```python title="blockade.py"
import numpy as np

def evolve(H, t):                            # e^{-i H t} for a Hermitian H (hbar = 1)
    w, V = np.linalg.eigh(H)
    return V @ np.diag(np.exp(-1j * w * t)) @ V.conj().T
W = 2 * np.pi * 5.0                          # Omega/2pi = 5 MHz; time in microseconds
V_rr = 100 * W                               # van der Waals shift of |rr>, far above Omega
d = np.zeros((3, 3)); d[1, 2] = d[2, 1] = 0.5   # each atom has levels 0, 1, r; drive 1 <-> r
shift = np.zeros((9, 9)); shift[8, 8] = V_rr    # |r r> is basis state 3*2 + 2 = 8
H1 = W * np.kron(d, np.eye(3)) + shift       # laser on atom 1
H2 = W * np.kron(np.eye(3), d) + shift       # laser on atom 2
pi_ = np.pi / W                              # duration of a pi pulse
U = evolve(H1, pi_) @ evolve(H2, 2 * pi_) @ evolve(H1, pi_)
for a, b in [(0, 0), (0, 1), (1, 0), (1, 1)]:
    amp = U[3 * a + b, 3 * a + b]            # amplitude to return to |ab>
    re, im = np.round([amp.real, amp.imag], 3) + 0.0
    print(f"|{a}{b}> -> ({re:+.3f} {im:+.3f}i)|{a}{b}>   stays with prob {abs(amp) ** 2:.4f}")
print(f"three pulses last {4 * pi_:.2f} microseconds")
C6, f = 9e5, 5.0                             # C6/h in MHz um^6 (rubidium 70S), Omega/2pi in MHz
print(f"blockade radius R_b = {(C6 / f) ** (1 / 6):.1f} um")
```

```text id="blockade-out"
|00> -> (+1.000 +0.000i)|00>   stays with prob 1.0000
|01> -> (-1.000 +0.000i)|01>   stays with prob 1.0000
|10> -> (-1.000 +0.000i)|10>   stays with prob 1.0000
|11> -> (-1.000 -0.016i)|11>   stays with prob 1.0000
three pulses last 0.40 microseconds
blockade radius R_b = 7.5 um
```

The small imaginary part on $\ket{11}$ comes from the finite blockade: the shifted $\ket{rr}$ still pushes slightly on $\ket{r1}$ and leaves a phase error of about 0.016 rad, which a stronger interaction would shrink.

**Strengths.** Arrays of 1000 to 6000 atoms had been trapped by 2025, though far fewer have been used together as qubits. Most distinctive, connectivity can be reconfigured: tweezers carry atoms across the array mid-computation, so long-range operations and codes with non-local checks are cheap. The 48-logical-qubit experiment of December 2023 relied on this.

**Weaknesses.** Two-qubit fidelity is 99.5% to about 99.85% in December 2026, the upper figure from a single 2026 experiment, still below the best ions. Atoms are lost and reloading is slow, so a cycle of loading, computing and reading can take about a second. Imaging the atoms and moving them take far longer than the operations themselves, and a Rydberg atom decays quickly and reacts to any stray electric field.

<Quiz id="q5" />

## Photons {#photons}

Photons barely interact with anything, so a photon in flight suffers no decoherence, works at room temperature and travels at the speed of light; quantum communication protocols carry their qubits on photons for this reason. PsiQuantum, Xanadu and Quandela are building photonic computers.

**Dual rail.** One photon is shared between two waveguides, with $\ket{0}$ meaning top and $\ket{1}$ bottom (polarisation is another choice). A beam splitter coupling the guides acts as

$$
B = \frac{1}{\sqrt{2}}\begin{pmatrix} 1 & i\\ i & 1 \end{pmatrix},
$$

which, like a Hadamard, makes equal superpositions, and a slightly longer path in one guide is a phase shifter, a $z$ rotation. Together they make any one-qubit unitary, using standard silicon-photonics fabrication.

**The two-qubit problem.** There is no $\hat{H}_{\mathrm{int}}$: photons pass through each other. Knill, Laflamme and Milburn showed in 2001 that measurement can stand in for interaction: extra photons are mixed in and interfered, some outputs are detected, and certain detection patterns announce that the operation worked. It succeeds only with some probability.

**Hong-Ou-Mandel interference** is the effect underneath. Send one photon into each input $a$ and $b$ of a balanced beam splitter with outputs $c$ and $d$. One photon can end in each output in two ways: both pass straight through ($a\to c$, $b\to d$), amplitude $\tfrac{1}{\sqrt{2}}\cdot\tfrac{1}{\sqrt{2}} = \tfrac{1}{2}$, or both reflect ($a\to d$, $b\to c$), amplitude $\tfrac{i}{\sqrt{2}}\cdot\tfrac{i}{\sqrt{2}} = -\tfrac{1}{2}$. For identical photons nothing tells the histories apart, so the amplitudes add:

$$
\tfrac{1}{2} - \tfrac{1}{2} = 0 .
$$

They exit as a pair through $c$ or as a pair through $d$, with probability $\tfrac{1}{2}$ for each.

![Top panel: two waveguides labelled ket 0 on top and ket 1 below carry one photon. They come close at a coupler labelled beam splitter, like H, and the lower guide then passes through a phase shifter labelled R_z. Bottom panel: a beam splitter box with input a from the left, input b from below, output c to the right and output d upward, with one photon entering at a and one at b. The outcomes are listed: both in c with probability 1/2, both in d with probability 1/2, and one in each with probability 0.](figures/dual-rail-hom.svg)

*Figure 4. A dual-rail qubit with its two one-qubit elements, and Hong-Ou-Mandel bunching: identical photons leave a beam splitter together.*

```python title="hom.py"
import numpy as np

B = np.array([[1, 1j], [1j, 1]]) / np.sqrt(2)   # rows: outputs c, d; columns: inputs a, b
print("beam splitter is unitary:", np.allclose(B.conj().T @ B, np.eye(2)))
print(f"a->c, b->d amplitude {(B[0, 0] * B[1, 1]).real:+.2f}")
print(f"a->d, b->c amplitude {(B[1, 0] * B[0, 1]).real:+.2f}")
for name, rows in [("one in c, one in d", [0, 1]), ("both in c", [0, 0]), ("both in d", [1, 1])]:
    M = B[rows]                                  # row k: where photon k ends up
    straight, crossed = M[0, 0] * M[1, 1], M[0, 1] * M[1, 0]
    if rows[0] == rows[1]:                       # same port: one way, bosonic factor 2!
        same, diff = 2 * abs(straight) ** 2, abs(straight) ** 2
    else:                                        # different ports: two ways
        same = abs(straight + crossed) ** 2      # identical photons: amplitudes add
        diff = abs(straight) ** 2 + abs(crossed) ** 2   # distinguishable: probabilities add
    print(f"{name:19} identical {same:.2f}   distinguishable {diff:.2f}")
```

```text id="hom-out"
beam splitter is unitary: True
a->c, b->d amplitude +0.50
a->d, b->c amplitude -0.50
one in c, one in d  identical 0.00   distinguishable 0.50
both in c           identical 0.50   distinguishable 0.25
both in d           identical 0.50   distinguishable 0.25
```

The cancellation needs photons identical in every respect: colour, polarisation, shape and arrival time. If one arrives late, the histories become distinguishable, probabilities add, and half the time the photons separate. Interference followed by detection is how photonic machines entangle: detecting some photons in particular patterns projects the rest into an entangled state. **Fusion-based** architectures build small entangled clusters and join them by such measurements.

**Strengths.** Nothing decoheres in flight. The optics work at room temperature, and only the detectors are cryogenic, at a few kelvin rather than millikelvin. Commercial silicon-photonics foundries can make the chips, and networking comes naturally.

**Weaknesses.** The main error is losing photons, and a lost photon cannot be corrected the usual way; it can only be detected and tolerated through redundancy. Two-qubit operations are probabilistic, so much of the machine goes to repeating them until they succeed and to fast switching. Deterministic single-photon sources and efficient detectors are hard to make. By December 2026 nobody had demonstrated a programmable, universal photonic computer as large as the best ion, atom or transmon machines, although the theory of loss-tolerant designs is mature.

<Quiz id="q6" />

## Spins in silicon {#silicon-spins}

A **quantum dot** is a tiny puddle of charge held by voltages on surface electrodes. One electron in a dot has a spin, and in a magnetic field $B$ spin up and spin down differ by the **Zeeman energy** $\hbar\omega = g\mu_B B$. With $B = 1$ T and $g \approx 2$,

$$
\begin{aligned}
f &= \frac{g\mu_B B}{h}\\
&= \frac{2\times(9.274\times10^{-24})\times 1}{6.626\times10^{-34}} \approx 28\ \text{GHz},
\end{aligned}
$$

a microwave frequency. One-qubit quantum gates are microwave pulses from an on-chip antenna, or an electric field that wiggles the electron through the field gradient of a nearby micromagnet. Two-qubit operations use the **exchange interaction** $J\,\boldsymbol{\sigma}_1\cdot\boldsymbol{\sigma}_2$, switched on by lowering the barrier between neighbouring dots with an electrode voltage; it gives a SWAP-type operation within nanoseconds.

**Why silicon.** The main dephasing comes from the magnetic noise of nearby nuclear spins. The isotope $^{28}$Si has none, but natural silicon is only 92% $^{28}$Si, the rest mostly $^{29}$Si, which has nuclear spin. Purified to 99.99% $^{28}$Si, the material lets $T_2$ rise from microseconds to milliseconds, making $T_2/t_{\mathrm{op}}$ competitive.

**Strengths.** The qubits are tiny: in Intel's foundry arrays the control electrodes sit 45 to 100 nm apart. They use CMOS processes (Intel, imec). Operation above 1 K has been shown, against 20 mK for transmons, and two-qubit fidelities above 99% have been reached in commercial foundry devices.

**Weaknesses.** The gap between promise and demonstrated scale is the widest of any platform: in December 2026 fewer than twenty qubits have been operated together. Each dot differs slightly and needs individual tuning, and the dense electrode wiring is itself a scaling problem.

## Topological qubits {#topological}

The other platforms protect information in software, with error correction costing roughly a thousand physical qubits per logical one. A **topological qubit** would protect it by physics, storing it in a global property that no local disturbance changes. The leading proposal uses **Majorana zero modes**, predicted excitations at the ends of certain superconducting nanowires, each like half an electron. Two modes hold one qubit non-locally, so noise at one end can neither read nor flip it. Operations would be made by **braiding**, moving the modes around each other.

This is the only platform whose qubit has not yet been shown to exist. A 2018 Majorana claim was retracted in 2021 after an independent committee found that data had been presented selectively. Microsoft unveiled its Majorana 1 chip in February 2025 together with a measurement that the company read as a topological signature. Referees of the accompanying paper, and many physicists elsewhere, judged that the data fell short of showing it. In December 2026 the question is still open, with a critique of the analysis in print and a reply from Microsoft. If they work, the overhead arithmetic changes completely; until then the question is experimental, and announcements deserve care.

## Comparing the platforms {#comparison}

The table collects the numbers as of December 2026.

| Platform | Encoding | Longer of $T_1$, $T_2$ | One-qubit op | Two-qubit op | Two-qubit fidelity | Which pairs interact | Size |
|---|---|---|---|---|---|---|---|
| Superconducting | transmon | 0.07–0.3 ms | 20–40 ns | 40–100 ns | 99.5–99.9% | neighbours on a 2D grid | $10^2$–$10^3$ |
| Trapped ion | hyperfine levels | seconds | about 1 $\mu$s | 10–100 $\mu$s | 99.9% or better | any pair in a chain | 30–100 |
| Neutral atom | hyperfine levels | seconds | about 1 $\mu$s | about 0.3 $\mu$s | 99.5–99.85% | rearranged by tweezers | up to $6\times10^3$ trapped |
| Photonic | path of one photon | limited by loss | ns | heralded, succeeds by chance | none quoted | set by optical switching | none quoted |
| Silicon spin | electron spin | ms (purified) | tens of ns | ns–$\mu$s | above 99% | nearest neighbours | under 20 |
| Topological | Majorana pair | predicted long | not shown | not shown | no data | none yet | none shown |

No platform wins every row, so pick the two columns a question needs: fidelity and operation time for running deep circuits today, fidelity and qubit count for reaching fault tolerance. Fidelity converts into depth, since an operation of fidelity $F$ fails about once every

$$
N \approx \frac{1}{1 - F}
$$

operations: 99.9% allows about 1000 two-qubit operations before an error is expected, and 99.5% about 200. Operation time then sets the wall-clock time, and there platforms differ hugely: a transmon two-qubit operation is between $10\ \mu\text{s}/100\ \text{ns} = 100$ and $100\ \mu\text{s}/40\ \text{ns} = 2500$ times faster than an ion's.

> [!EXAMPLE] A press release
> Company A announces qubits with $T_2 = 10$ s, 50000 times better than company B's transmons with $T_2 = 200\ \mu$s. The ratio $10\ \text{s}/200\ \mu\text{s} = 50000$ is right, and the conclusion is unjustified. A's qubits are ions with two-qubit operations of about 100 $\mu$s, so $T_2/t_{\mathrm{op}} = 10^5$; B's take about 50 ns, so $T_2/t_{\mathrm{op}} = 4000$. The real factor is 25, and both machines hit their fidelity limit long before coherence runs out.

In short, transmons win on speed and lose on noise and fixed wiring, ions are precise but slow, atoms scale well with improving fidelity, photons communicate well but compute poorly, and silicon spins are small but few. Superconducting circuits have been shown below the surface-code threshold, and the others are close. A machine that threatens today's public-key cryptography needs 1000 to 10000 times the roughly hundred high-quality qubits of today, and transmons would also need errors a few times lower.

<Quiz id="q7" />

## The problems of scale {#scale}

What separates a hundred qubits from a million is mostly engineering.

**Wiring.** Each transmon needs at least one microwave line down to the 20 mK stage, and every line conducts heat. At the mixing chamber a dilution refrigerator can absorb some tens of microwatts, and at the 100 mK plate roughly one milliwatt. That limits a thousand qubits, and one line per qubit makes a million impossible. The fixes are multiplexing several qubits per line, **cryo-CMOS** control chips at 4 K, and optical links into the refrigerator. Ions and atoms have the same problem with laser beams.

**Crosstalk.** A pulse for one qubit is partly felt by its neighbours. At $10^{-3}$ that is an ordinary error, but across a large chip the errors become correlated, which codes handle much worse.

**Calibration.** Frequencies, pulse shapes and readout thresholds all drift. With about a hundred such numbers per qubit and its couplers, a thousand-qubit machine has about $10^5$ parameters to keep tuned, and automatic calibration is a research area of its own.

**Yield.** Fabricated qubits (transmons, spins) vary and some fail. Surface codes can route around a broken qubit by running at a smaller distance. Atoms and ions avoid the problem.

**Modularity.** Every serious roadmap joins many modules with quantum interconnects, usually optical, which brings back criteria six and seven; interconnect fidelity is a bottleneck.

**Decoding.** Error correction emits **syndrome data**, a continuous stream of check outcomes, at gigabits per second, and each round must be decoded within microseconds. That needs dedicated FPGAs or ASICs near the refrigerator, which makes decoding a hardware problem.

## How to read a hardware announcement {#announcements}

The headline qubit count says the least. Seven questions get to what matters.

1. **Physical or logical qubits?** A surface-code rule of thumb: $10^3$ physical qubits at an error rate of $10^{-3}$ make about one logical qubit at $10^{-12}$. A logical claim should state the code, its distance, and whether the logical error was measured below the physical error.
2. **How was fidelity measured?** Best pair or median over the chip? Randomised benchmarking, which fits the decay of long random sequences, is the standard method.
3. **How many qubits were used together** in one circuit with two-qubit operations? Six thousand trapped atoms are not a six-thousand-qubit computation.
4. **Does the error fall with code distance?** One distance-3 code proves little; distance 5 beating distance 3 beating distance 1 is evidence.
5. **What are the operation and cycle times?** A tenth of the error at a thousandth of the speed is no gain for an algorithm of fixed depth.
6. **What is the quantum volume,** a composite of width, depth and fidelity? It tracks one platform over time and is nearly useless across platforms.
7. **If quantum advantage is claimed,** on which problem, is it useful, and has a classical method caught up?

More qubits do not by themselves mean more power. Depth is set by the error of each operation, so more qubits with worse operations can be less capable than fewer, better ones. A fairer near-term figure of merit is qubits times operations per qubit before failure; for fault-tolerant machines it is the count of logical qubits together with the logical error rate they reach.

The cryptographic timeline hangs on these numbers. Gidney's 2025 estimate puts the factoring of a 2048-bit RSA modulus within reach of under one million noisy qubits with error rates near $10^{-3}$, running for less than a week. A 2026 design by Webster and colleagues, built on quantum LDPC codes, cuts the count to roughly $10^5$ qubits at the price of about a month of running time. Against that, December 2026 hardware offers about $10^2$ transmons whose two-qubit errors are a few times $10^{-3}$, and ion and atom machines of $10^2$ or more qubits that match or beat that error while running slower. Every one of them operates near threshold rather than well beneath it. Builders disagree on whether the gap closes in ten years or thirty, but hardly any of them doubt that it will.

<Quiz id="q8" />

## A last exercise: two machines {#last-exercise}

Machine A has 50 trapped ions with two-qubit fidelity 99.9% and two-qubit operations of 100 $\mu$s. Machine B has 100 transmons with fidelity 99.5% and operations of 50 ns. Using $N \approx 1/(1-F)$, estimate how many two-qubit operations each can perform in sequence before an error is expected, and how long that sequence takes.

> [!SOLUTION] Show solution
> 1. Machine A: $N \approx 1/(1 - 0.999) = 1000$. Machine B: $N \approx 1/(1 - 0.995) = 200$.
> 2. Machine A takes $1000 \times 100\ \mu\text{s} = 0.1$ s. Machine B takes $200 \times 50\ \text{ns} = 10\ \mu\text{s}$.
> 3. A runs a circuit five times deeper; B finishes its shorter circuit ten thousand times sooner. A fixed-depth experiment favours A, while error correction, which repeats its cycle billions of times in a long algorithm, rewards B's speed once B's errors fall far enough below threshold.

The next chapter, [the quantum circuit model](/the-quantum-circuit-model), returns to paper and treats these operations as the abstract quantum gates every machine here tries to provide.
