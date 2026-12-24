---
title: "Complex Numbers and the Geometry of Phase"
slug: "complex-numbers-and-phase"
date: "2026-12-24"
updated: "2026-12-24"
description: "Complex numbers as arrows in a plane: their arithmetic and the conjugate, polar form, multiplication as rotation, Euler's formula, roots of unity and their cancelling sums, and the first appearance of interference, the effect every quantum algorithm is built on."
tags: [quantum-computing, complex-numbers, complex-plane, euler-formula, phase, roots-of-unity, interference]
series: "quantum-computing"
series_order: 5
teaches: [qc-complex-numbers, qc-complex-conjugate-and-modulus, qc-complex-plane-and-polar-form, qc-multiplication-as-rotation, qc-euler-formula, qc-phase, qc-roots-of-unity, qc-interference, qc-global-and-relative-phase, qc-rotating-phasors]
mentions: [born-rule, discrete-fourier-transform, number-theoretic-transform, ml-kem, quantum-fourier-transform, shor-algorithm, schrodinger-equation, beats]
prerequisites: [randomness-and-reversible-computing]
merged_from: []
---

In the [previous chapter](/randomness-and-reversible-computing) a probabilistic bit was described by two numbers $p_0$ and $p_1$, the chances of reading 0 and 1. Those numbers are real, they are never negative, and they add up to 1. A qubit is also described by two numbers, but they are complex numbers, and most of what is new in quantum computing follows from that one change. Two probabilities can only pile up. Two complex numbers can point in opposite directions and cancel each other.

This chapter builds complex numbers from school algebra and then draws them as arrows in a plane. Multiplying two of them turns one arrow by the angle of the other, and that angle, the phase, decides whether two contributions reinforce or cancel when they are added. The cancellation is called interference. Every quantum algorithm in this series relies on it, and the same sums of turning arrows run inside the fast transforms of post-quantum standards such as ML-KEM.

## A number whose square is negative {#imaginary-unit}

The equation $x^2 = -1$ has no real solution, since squaring a real number never gives a negative result: $3^2 = 9$ and $(-3)^2 = 9$ as well. To solve it we have to invent a new number.

For a long time mathematicians thought that was cheating. They came to accept the new number because it gave correct answers to questions about ordinary real numbers. In the sixteenth century Italian algebraists found a formula for the roots of cubic equations. For the cubic $x^3 = 15x + 4$, whose root $x = 4$ is easy to check ($4^3 = 64 = 15 \cdot 4 + 4$), the formula produces

$$
x = \sqrt[3]{2 + \sqrt{-121}} + \sqrt[3]{2 - \sqrt{-121}} .
$$

Rafael Bombelli, in his *Algebra* of 1572, decided to carry $\sqrt{-121}$ along as if it were an ordinary number, writing it as 11 times a square root of $-1$. He found that the two cube roots are $2$ plus and minus one square root of $-1$, so the strange parts cancel and the formula gives $2 + 2 = 4$. The impossible number appeared in the middle of the calculation and vanished at the end, leaving a correct real answer. The program below repeats his check.

> [!DEFINITION] Complex numbers
> The **imaginary unit** $\mathrm{i}$ is a number whose square is $-1$: $\mathrm{i}^2 = -1$. A **complex number** is $z = a + b\mathrm{i}$ with real numbers $a$ and $b$. The number $a$ is the **real part** $\operatorname{Re} z$ and $b$ is the **imaginary part** $\operatorname{Im} z$. All complex numbers together form the set $\mathbb{C}$. Every real number $a$ counts as the complex number $a + 0\mathrm{i}$, so $\mathbb{R} \subset \mathbb{C}$.

This series prints the imaginary unit upright, $\mathrm{i}$, because the slanted letter $i$ will soon be busy as an index in sums. Electrical engineers write $j$ for the same number, since $i$ already means current to them.

**Arithmetic.** There are no new rules to learn. Complex numbers are added, subtracted and multiplied with ordinary algebra, and wherever $\mathrm{i}^2$ appears it is replaced by $-1$. For $z = a + b\mathrm{i}$ and $w = c + d\mathrm{i}$,

$$
\begin{aligned}
z + w &= (a + c) + (b + d)\mathrm{i},\\
zw &= ac + ad\mathrm{i} + bc\mathrm{i} + bd\mathrm{i}^2\\
   &= (ac - bd) + (ad + bc)\mathrm{i}.
\end{aligned}
$$

Division needs one trick. To compute $z/w$, multiply the top and the bottom by $c - d\mathrm{i}$. The bottom becomes real, $(c + d\mathrm{i})(c - d\mathrm{i}) = c^2 - d^2\mathrm{i}^2 = c^2 + d^2$, and

$$
\frac{z}{w} = \frac{(ac + bd) + (bc - ad)\mathrm{i}}{c^2 + d^2} .
$$

The denominator is a sum of two squares of real numbers, so it is positive unless $c = d = 0$. Division by any complex number except zero therefore works, just as it does for real numbers.

Take $z = 3 + 4\mathrm{i}$ and $w = 1 - 2\mathrm{i}$.

- Sum: $z + w = 4 + 2\mathrm{i}$.
- Product: $zw = (3 \cdot 1 - 4 \cdot (-2)) + (3 \cdot (-2) + 4 \cdot 1)\mathrm{i} = 11 - 2\mathrm{i}$.
- Quotient: the top becomes $(3 + 4\mathrm{i})(1 + 2\mathrm{i}) = 3 + 6\mathrm{i} + 4\mathrm{i} + 8\mathrm{i}^2 = -5 + 10\mathrm{i}$ and the bottom $1^2 + 2^2 = 5$, so $z/w = -1 + 2\mathrm{i}$.

Multiplying back checks the quotient: $(1 - 2\mathrm{i})(-1 + 2\mathrm{i}) = -1 + 2\mathrm{i} + 2\mathrm{i} - 4\mathrm{i}^2 = 3 + 4\mathrm{i}$, which is $z$. Bombelli's cube root works out the same way: $(2 + \mathrm{i})^2 = 4 + 4\mathrm{i} + \mathrm{i}^2 = 3 + 4\mathrm{i}$, and one more factor gives $(2 + \mathrm{i})(3 + 4\mathrm{i}) = 2 + 11\mathrm{i}$, which is $2 + \sqrt{-121}$.

The program stores a complex number as a pair of reals, implements the four operations with the formulas above, and compares every result with Python's built-in complex type.

```python title="complex_arith.py"
# Complex numbers as pairs (a, b) meaning a + bi, checked against Python's complex type.
def add(z, w):
    return (z[0] + w[0], z[1] + w[1])

def mul(z, w):
    (a, b), (c, d) = z, w
    return (a * c - b * d, a * d + b * c)          # i*i is replaced by -1

def conj(z):
    return (z[0], -z[1])

def div(z, w):
    top = mul(z, conj(w))                          # multiply top and bottom by w*
    bottom = mul(w, conj(w))[0]                    # c^2 + d^2, a positive real
    return (top[0] / bottom, top[1] / bottom)

def show(z):
    return f"{z[0]:g} {'-' if z[1] < 0 else '+'} {abs(z[1]):g}i"

z, w, b = (3, 4), (1, -2), (2, 1)
for name, got, want in [("z + w", add(z, w), complex(*z) + complex(*w)),
                        ("z w", mul(z, w), complex(*z) * complex(*w)),
                        ("z / w", div(z, w), complex(*z) / complex(*w)),
                        ("z z*", mul(z, conj(z)), complex(*z) * complex(*z).conjugate()),
                        ("w (z/w)", mul(w, div(z, w)), complex(*z)),
                        ("(2+i)^3", mul(mul(b, b), b), complex(*b) ** 3)]:
    assert complex(*got) == want
    print(f"{name:8} = {show(got)}")
assert conj(add(z, w)) == add(conj(z), conj(w)) and conj(mul(z, w)) == mul(conj(z), conj(w))
```

```text output-of="complex_arith"
z + w    = 4 + 2i
z w      = 11 - 2i
z / w    = -1 + 2i
z z*     = 25 + 0i
w (z/w)  = 3 + 4i
(2+i)^3  = 2 + 11i
```

## Conjugate and modulus {#conjugate-modulus}

The program used one more operation, `conj`, and the line `z z*` printed a real number. That operation and that line carry the identity this series uses more than any other.

> [!DEFINITION] Conjugate and modulus
> The **complex conjugate** of $z = a + b\mathrm{i}$ is $z^* = a - b\mathrm{i}$; mathematicians often write $\bar z$. The **modulus** of $z$ is $|z| = \sqrt{a^2 + b^2}$.

Multiply a number by its own conjugate:

$$
\begin{aligned}
zz^* &= (a + b\mathrm{i})(a - b\mathrm{i})\\
     &= a^2 - ab\mathrm{i} + ab\mathrm{i} - b^2\mathrm{i}^2\\
     &= a^2 + b^2 = |z|^2 .
\end{aligned}
$$

The cross terms cancel, so $zz^*$ is a real number. It is a sum of two squares, so it is never negative, and it is zero only when $a = b = 0$, that is, when $z = 0$. For $z = 3 + 4\mathrm{i}$ we get $z^* = 3 - 4\mathrm{i}$ and $zz^* = 9 + 16 = 25$, so $|z| = 5$.

The reason this identity matters so much comes a few chapters later, with the Born rule. A qubit's state gives each measurement outcome a complex **amplitude** $\alpha$, and the probability of that outcome is

$$
|\alpha|^2 = \alpha\alpha^* .
$$

Squaring the amplitude itself, $\alpha^2$, gives a complex number in general, which cannot be a probability. Multiplying by the conjugate always gives a real number that is zero or positive.

Conjugation also passes through sums and products:

$$
(z + w)^* = z^* + w^*, \qquad (zw)^* = z^* w^* .
$$

The first is clear from the components. For the second, expand both sides. From the product formula, $(zw)^* = (ac - bd) - (ad + bc)\mathrm{i}$. On the other side, $z^* w^* = (a - b\mathrm{i})(c - d\mathrm{i}) = (ac - bd) - (ad + bc)\mathrm{i}$, the same number. A useful consequence is that moduli multiply:

$$
|zw|^2 = zw\,(zw)^* = zz^*\,ww^* = |z|^2\,|w|^2 .
$$

With the numbers above, $|11 - 2\mathrm{i}|^2 = 121 + 4 = 125$, which is $25 \cdot 5 = |z|^2\,|w|^2$.

> [!WARNING]
> Dividing the real parts and the imaginary parts separately gives a wrong answer: $3/1 + (4/(-2))\mathrm{i} = 3 - 2\mathrm{i}$ is a different number from $(3 + 4\mathrm{i})/(1 - 2\mathrm{i}) = -1 + 2\mathrm{i}$. Multiply the top and the bottom by the conjugate of the bottom, so that the bottom becomes real, and only then divide.

<Quiz id="q1" />

## The complex plane {#complex-plane}

A complex number is a pair of real numbers, so it can be drawn as a point. Put the real part on the horizontal axis and the imaginary part on the vertical axis. Then $z = a + b\mathrm{i}$ is the point $(a, b)$, or an arrow drawn out to that point from the origin. The drawing is called the complex plane, or the **Argand diagram** after Jean-Robert Argand, one of the first to publish it.

![The complex plane with axes Re and Im. A blue arrow from the origin to z = 3 + 2i, with dashed lines down to 3 on the real axis and across to 2 on the imaginary axis, the angle theta at the origin and the label |z| squared = 13. A green arrow to w = -2 + i points up and to the left. A red arrow to z* = 3 - 2i is the mirror image of z below the real axis.](figures/complex-plane.svg)

*Figure 1. The numbers $z = 3 + 2\mathrm{i}$, $w = -2 + \mathrm{i}$ and the conjugate $z^* = 3 - 2\mathrm{i}$ as arrows.*

Three facts can be read straight off the picture.

1. **Addition is head to tail.** To add $w$ to $z$, move $w$ without turning it until it starts where $z$ ends; then $z + w$ runs from the origin to the new tip of $w$. The components add, exactly as forces or velocities add in physics. In Figure 1, $z + w = (3 + 2\mathrm{i}) + (-2 + \mathrm{i}) = 1 + 3\mathrm{i}$.
2. **The modulus is the length.** Pythagoras' theorem gives the length of the arrow to $(a, b)$ as $\sqrt{a^2 + b^2}$, which is $|z|$. For $z = 3 + 2\mathrm{i}$, $|z|^2 = 9 + 4 = 13$ and $|z| = \sqrt{13} \approx 3.606$.
3. **Conjugation is a mirror.** Changing the sign of the imaginary part reflects the arrow in the real axis, so $z^* = 3 - 2\mathrm{i}$ is the reflection of $z$.

An arrow is also fixed by how long it is and which way it points, without naming its two components. The **argument** $\arg z = \theta$ is the angle from the positive real axis to the arrow, measured anticlockwise. The right triangle in Figure 1 has hypotenuse $|z|$ and angle $\theta$ at the origin, so $a = |z|\cos\theta$ and $b = |z|\sin\theta$. Substituting gives the **polar form**

$$
z = |z|\,(\cos\theta + \mathrm{i}\sin\theta) ,
$$

where the length $|z|$ is often called $r$. From now on angles are measured in radians: a full turn is $2\pi$, a half turn is $\pi$ and a right angle, 90°, is $\pi/2$.

**Converting to polar form.** For $z = 3 + 2\mathrm{i}$, $r = \sqrt{13}$ and $\theta = \arctan(2/3) \approx 33.69°$, about 0.588 radians. The formula $\theta = \arctan(b/a)$ needs care, because it sees only the ratio $b/a$ and cannot tell $1 + \mathrm{i}$ from $-1 - \mathrm{i}$. For $w = -2 + \mathrm{i}$ it gives $\arctan(-1/2) \approx -26.57°$, an arrow pointing down and to the right, while $w$ points up and to the left. The correct argument is $180° - 26.57° = 153.43°$. Look at the signs of $a$ and $b$ to decide the quadrant first; the library function `atan2(b, a)` does exactly that, and Python's `cmath.phase` uses it.

<Quiz id="q2" />

## Multiplication is rotation {#rotation}

Adding complex numbers moves arrows head to tail. Multiplying them does something more interesting, and it is the operation a quantum gate performs on amplitudes, so it is worth seeing exactly what happens. Write both numbers in polar form:

$$
\begin{aligned}
z &= r_1(\cos\theta_1 + \mathrm{i}\sin\theta_1),\\
w &= r_2(\cos\theta_2 + \mathrm{i}\sin\theta_2).
\end{aligned}
$$

Multiplying out and collecting the real and imaginary parts gives

$$
\begin{aligned}
zw = r_1 r_2\,[\,&(\cos\theta_1\cos\theta_2 - \sin\theta_1\sin\theta_2)\\
 {}+ \mathrm{i}\,&(\sin\theta_1\cos\theta_2 + \cos\theta_1\sin\theta_2)\,] .
\end{aligned}
$$

The two brackets are the angle-addition formulas from trigonometry,

$$
\begin{aligned}
\cos(a + b) &= \cos a\cos b - \sin a\sin b,\\
\sin(a + b) &= \sin a\cos b + \cos a\sin b,
\end{aligned}
$$

so the product is

$$
zw = r_1 r_2\,[\cos(\theta_1 + \theta_2) + \mathrm{i}\sin(\theta_1 + \theta_2)] .
$$

> [!THEOREM] Multiplication in polar form
> When two complex numbers are multiplied, their lengths multiply and their angles add: $|zw| = |z|\,|w|$ and $\arg(zw) = \arg z + \arg w$, up to whole turns.

Multiplying by $w$ therefore stretches an arrow by the factor $r_2$ and turns it anticlockwise by $\theta_2$. If $|w| = 1$, the arrow keeps its length and only turns. A small check: $1 + \mathrm{i}$ has length $\sqrt{2}$ and angle 45°, so its square should have length 2 and angle 90°, and indeed $(1 + \mathrm{i})^2 = 1 + 2\mathrm{i} + \mathrm{i}^2 = 2\mathrm{i}$.

![A dashed unit circle around the origin. A blue arrow z of length 1.5 just above the real axis. A green arrow w of length 1 at 60 degrees ends on the circle. A dashed blue arrow zw, as long as z, points 60 degrees further anticlockwise than z. A purple arrow iz, also as long as z, is at 90 degrees to z.](figures/rotation.svg)

*Figure 2. Multiplying by a number of length 1 at angle 60° turns $z$ by 60° and keeps its length; multiplying by $\mathrm{i}$ turns it by 90°.*

**Multiplying by $\mathrm{i}$.** The number $\mathrm{i}$ sits on the imaginary axis at distance 1 from the origin, so it has length 1 and angle 90°. Multiplying by it is a quarter turn anticlockwise: $1 \to \mathrm{i} \to -1 \to -\mathrm{i} \to 1$. For example, $\mathrm{i}(3 + 2\mathrm{i}) = -2 + 3\mathrm{i}$, the arrow $3 + 2\mathrm{i}$ turned through a right angle. Two quarter turns make a half turn, which takes 1 to $-1$, and that is the geometric meaning of $\mathrm{i}^2 = -1$. The rule that looked like an invention in the first section is just a rotation. It also explains why powers of $\mathrm{i}$ repeat every four steps, so that $\mathrm{i}^n$ depends only on the remainder of $n$ divided by 4; for example $\mathrm{i}^{10} = \mathrm{i}^2 = -1$.

**De Moivre's formula.** For a number of length 1, multiplying $n$ copies adds its angle $n$ times and leaves the length at 1:

$$
(\cos\theta + \mathrm{i}\sin\theta)^n = \cos n\theta + \mathrm{i}\sin n\theta .
$$

With $\theta = 30°$, $\cos 30° + \mathrm{i}\sin 30° = (\sqrt{3} + \mathrm{i})/2$, and three copies should give the angle 90°, which is $\mathrm{i}$. Checking by algebra: $(\sqrt{3} + \mathrm{i})^2 = 2 + 2\sqrt{3}\,\mathrm{i}$, then $(2 + 2\sqrt{3}\,\mathrm{i})(\sqrt{3} + \mathrm{i}) = 8\mathrm{i}$, and dividing by $2^3 = 8$ leaves $\mathrm{i}$.

<Quiz id="q3" />

## Euler's formula {#euler}

The rule "angles add when numbers multiply" should remind you of the exponential function, which turns addition into multiplication: $\mathrm{e}^{x + y} = \mathrm{e}^x\,\mathrm{e}^y$. The function $f(\theta) = \cos\theta + \mathrm{i}\sin\theta$ behaves the same way, since $f(\theta_1)\,f(\theta_2) = f(\theta_1 + \theta_2)$ by the theorem above. Leonhard Euler showed that it really is an exponential, and power series make the argument short.

**The series.** Calculus gives three series, valid for every real $x$:

$$
\begin{aligned}
\mathrm{e}^x &= 1 + x + \frac{x^2}{2!} + \frac{x^3}{3!} + \frac{x^4}{4!} + \cdots\\
\cos x &= 1 - \frac{x^2}{2!} + \frac{x^4}{4!} - \frac{x^6}{6!} + \cdots\\
\sin x &= x - \frac{x^3}{3!} + \frac{x^5}{5!} - \frac{x^7}{7!} + \cdots
\end{aligned}
$$

Here $n! = 1 \cdot 2 \cdots n$, so $3! = 6$ and $4! = 24$. Each coefficient is fixed by asking the series to match the function, and every derivative of it, at $x = 0$. The facts needed are that differentiating $\mathrm{e}^x$ gives $\mathrm{e}^x$ back, differentiating $\sin$ gives $\cos$, and differentiating $\cos$ gives $-\sin$. We take these series as given.

**Substituting $x = \mathrm{i}\theta$.** The exponential series also makes sense for complex $x$, and it needs only the powers of $\mathrm{i}$, which repeat with period four: $\mathrm{i}^0 = 1$, $\mathrm{i}^1 = \mathrm{i}$, $\mathrm{i}^2 = -1$, $\mathrm{i}^3 = -\mathrm{i}$, then $\mathrm{i}^4 = 1$ again. So

$$
\begin{aligned}
\mathrm{e}^{\mathrm{i}\theta} = 1 &+ \mathrm{i}\theta - \frac{\theta^2}{2!} - \mathrm{i}\frac{\theta^3}{3!}\\
 &+ \frac{\theta^4}{4!} + \mathrm{i}\frac{\theta^5}{5!} - \frac{\theta^6}{6!} - \cdots
\end{aligned}
$$

Sort the terms into those without $\mathrm{i}$ and those with it. The first group is $1 - \theta^2/2! + \theta^4/4! - \cdots$, the series for $\cos\theta$. The second is $\mathrm{i}$ times $\theta - \theta^3/3! + \theta^5/5! - \cdots$, the series for $\sin\theta$.

> [!THEOREM] Euler's formula
> For every real $\theta$, $\mathrm{e}^{\mathrm{i}\theta} = \cos\theta + \mathrm{i}\sin\theta$.

> [!DEEPER] Going deeper: why the sorting is allowed
> Rearranging the terms of an infinite sum can change its value, so the sorting step needs a reason. Stop the series for $\mathrm{e}^{\mathrm{i}\theta}$ at the power $\theta^n$. That is a finite sum, and sorting a finite sum is ordinary algebra: it equals the cosine series stopped at $\theta^n$ plus $\mathrm{i}$ times the sine series stopped at $\theta^n$. This holds for every $n$. As $n$ grows, the left side approaches $\mathrm{e}^{\mathrm{i}\theta}$ and the two parts on the right approach $\cos\theta$ and $\sin\theta$, so the limits are equal too. The important detail is that both parts are cut at the same power.

Euler's formula turns the polar form into $z = r\,\mathrm{e}^{\mathrm{i}\theta}$, and the multiplication rule and De Moivre's formula become the familiar laws of exponents:

$$
\begin{aligned}
r_1\mathrm{e}^{\mathrm{i}\theta_1}\, r_2\mathrm{e}^{\mathrm{i}\theta_2} &= r_1 r_2\,\mathrm{e}^{\mathrm{i}(\theta_1 + \theta_2)},\\
(\mathrm{e}^{\mathrm{i}\theta})^n &= \mathrm{e}^{\mathrm{i}n\theta} .
\end{aligned}
$$

A few values are worth knowing by heart, because some quantum gates of later chapters multiply amplitudes by exactly these numbers:

| $\theta$ | $\mathrm{e}^{\mathrm{i}\theta}$ |
|---|---|
| $\pi/4$ | $(1 + \mathrm{i})/\sqrt{2}$ |
| $\pi/2$ | $\mathrm{i}$ |
| $\pi$ | $-1$ |
| $3\pi/2$ | $-\mathrm{i}$ |
| $2\pi$ | $1$ |

The entry for $\pi$ rearranges to $\mathrm{e}^{\mathrm{i}\pi} + 1 = 0$, a favourite equation of many mathematicians because it links five basic constants: $\mathrm{e}$, $\mathrm{i}$, $\pi$, 1 and 0.

**Getting cosine and sine back.** Put $-\theta$ into Euler's formula. Cosine is even and sine is odd, so $\mathrm{e}^{-\mathrm{i}\theta} = \cos\theta - \mathrm{i}\sin\theta$. Adding this to the formula at $\theta$ and subtracting it give

$$
\cos\theta = \frac{\mathrm{e}^{\mathrm{i}\theta} + \mathrm{e}^{-\mathrm{i}\theta}}{2},
\qquad
\sin\theta = \frac{\mathrm{e}^{\mathrm{i}\theta} - \mathrm{e}^{-\mathrm{i}\theta}}{2\mathrm{i}} .
$$

The same comparison shows that $\mathrm{e}^{-\mathrm{i}\theta} = (\mathrm{e}^{\mathrm{i}\theta})^*$: conjugating a number on the unit circle flips the sign of its angle, which is the mirror of Figure 1.

**Length one.** By the identity of the second section,

$$
|\mathrm{e}^{\mathrm{i}\theta}|^2 = \mathrm{e}^{\mathrm{i}\theta}\,\mathrm{e}^{-\mathrm{i}\theta} = \mathrm{e}^0 = 1 ,
$$

which is the familiar $\cos^2\theta + \sin^2\theta = 1$ in a new form. So $\mathrm{e}^{\mathrm{i}\theta}$ never leaves the unit circle, and each point of that circle is $\mathrm{e}^{\mathrm{i}\theta}$ for some angle $\theta$.

> [!DEFINITION] Phase
> A complex number of modulus 1, $\mathrm{e}^{\mathrm{i}\theta}$, is called a **phase** or phase factor, and $\theta$ is its phase angle. It carries a direction and no size: multiplying by it turns an arrow through $\theta$ and leaves the length unchanged.

In quantum computing the moduli of the amplitudes set the probabilities and the phases set how amplitudes interfere. That makes the word "imaginary" an unfortunate historical name. The imaginary part of an amplitude is as physical as the real part, and dropping it gives wrong predictions. A matter wave travelling in one direction cannot be described by a real function. By the formula for cosine above, the real wave $\cos kx$ is an equal mixture of $\mathrm{e}^{\mathrm{i}kx}$ and $\mathrm{e}^{-\mathrm{i}kx}$, which in quantum mechanics describe waves moving right and left, so only a complex wave can move one way. Likewise, the state of an electron whose spin points along the $y$ axis contains a factor $\mathrm{i}$ that no choice of real numbers can replace.

The program adds up the exponential series at $\theta = \pi/3$ (60°) and watches it approach $\cos 60° + \mathrm{i}\sin 60° = 1/2 + (\sqrt{3}/2)\,\mathrm{i}$.

```python title="euler_series.py"
# Partial sums of the exponential series at x = i*theta, compared with cos(theta) + i sin(theta).
import cmath
import math

p, cycle = 1, []
for n in range(8):                        # powers of i repeat with period four
    cycle.append({1: "1", 1j: "i", -1: "-1", -1j: "-i"}[p])
    p *= 1j
print("i^0 .. i^7:", " ".join(cycle))

theta = math.pi / 3                       # 60 degrees
target = complex(math.cos(theta), math.sin(theta))
term, total = 1 + 0j, 0j                  # term = (i theta)^n / n!
for n in range(13):
    total += term
    term *= 1j * theta / (n + 1)
    if n % 2 == 0:
        print(f"up to power {n:2}: {total.real:.6f} + {total.imag:.6f}i"
              f"   error {abs(total - target):.1e}")
print(f"cos 60 + i sin 60   : {target.real:.6f} + {target.imag:.6f}i")
print("e^(i pi) + 1 is zero to rounding:", abs(cmath.exp(1j * math.pi) + 1) < 1e-15)
print("|e^(i theta)| = 1 for 1000 angles:",
      all(abs(abs(cmath.exp(1j * k / 100)) - 1) < 1e-15 for k in range(1000)))
```

```text output-of="euler_series"
i^0 .. i^7: 1 i -1 -i 1 i -1 -i
up to power  0: 1.000000 + 0.000000i   error 1.0e+00
up to power  2: 0.451689 + 1.047198i   error 1.9e-01
up to power  4: 0.501796 + 0.855801i   error 1.0e-02
up to power  6: 0.499965 + 0.866295i   error 2.7e-04
up to power  8: 0.500000 + 0.866021i   error 4.2e-06
up to power 10: 0.500000 + 0.866025i   error 4.1e-08
up to power 12: 0.500000 + 0.866025i   error 2.9e-10
cos 60 + i sin 60   : 0.500000 + 0.866025i
e^(i pi) + 1 is zero to rounding: True
|e^(i theta)| = 1 for 1000 angles: True
```

The error shrinks faster with every extra pair of terms, because the factorials in the denominators grow much faster than the powers of $\pi/3$ in the numerators. After the terms up to $\theta^{12}$ the error is about $2.9 \times 10^{-10}$.

<Quiz id="q4" />

## Roots of unity {#roots-of-unity}

The numbers in this section come back again and again. The quantum Fourier transform is built from them, Shor's factoring algorithm uses their sums to find a period, and ML-KEM, the post-quantum key-exchange standard, uses an integer version of them to multiply polynomials quickly.

The question is which numbers $z$ satisfy $z^N = 1$. Among the reals, only 1 does, together with $-1$ when $N$ is even. In the complex plane there are exactly $N$ solutions, and polar form finds them all. A solution must have length 1, since $|z|^N = 1$, so write $z = \mathrm{e}^{\mathrm{i}\theta}$. Then $z^N = \mathrm{e}^{\mathrm{i}N\theta}$, which equals 1 exactly when $N\theta$ is a whole number of turns, that is, $\theta = 2\pi k/N$ for an integer $k$. The values $k = 0, 1, \dots, N - 1$ give $N$ different points, and a polynomial of degree $N$ cannot have more than $N$ roots.

> [!DEFINITION] N-th roots of unity
> We write $\omega_N = \mathrm{e}^{2\pi\mathrm{i}/N}$ and call it the **principal $N$-th root of unity**. Its powers $\omega_N^0, \omega_N^1, \dots, \omega_N^{N-1}$ are the $N$-th roots of unity. A root is called **primitive** when its powers first reach 1 at the $N$-th power; $\omega_N$ is primitive.

Each power really is a root, because $(\omega_N^k)^N = \mathrm{e}^{2\pi\mathrm{i}k} = 1$ for every integer $k$. Geometrically, $\omega_N^k$ sits at angle $2\pi k/N$, so the roots are $N$ evenly spaced points on the unit circle, starting at 1. Figure 3 shows $N = 8$. The step is $2\pi/8$, or 45°, so $\omega_8^2 = \mathrm{i}$, $\omega_8^4 = -1$ and $\omega_8^6 = -\mathrm{i}$.

![Eight arrows from the origin to points spaced evenly on a dashed unit circle, one every 45 degrees, labelled anticlockwise from the positive real axis: 1, omega, i, omega cubed, -1, omega to the fifth, -i, omega to the seventh. The angle 2 pi over 8 between the first two arrows is marked, and a note says that the sum of all eight arrows is 0.](figures/roots-of-unity.svg)

*Figure 3. The eighth roots of unity. Every arrow has an opposite arrow, so the eight cancel in pairs.*

> [!THEOREM] The roots of unity sum to zero
> For $N \ge 2$, $\displaystyle\sum_{k=0}^{N-1} \omega_N^k = 0$.

> [!PROOF]
> Call the sum $S$ and write $\omega$ for $\omega_N$. Multiplying by $\omega$ raises every power by one: $\omega S = \omega^1 + \omega^2 + \cdots + \omega^N$. Since $\omega^N = 1 = \omega^0$, these are the same $N$ terms as in $S$, in a different order, so $\omega S = S$ and $(\omega - 1)S = 0$. For $N \ge 2$, $\omega \ne 1$, so $S = 0$.

For even $N$ the picture explains the result: each arrow has an opposite, $\omega_N^{k + N/2} = -\omega_N^k$, and the pairs cancel. For odd $N$ there are no opposite pairs, but the cancellation is still exact. For $N = 3$ the roots are $1$ and $-1/2 \pm (\sqrt{3}/2)\,\mathrm{i}$; the real parts add to $1 - 1/2 - 1/2 = 0$ and the imaginary parts cancel.

The same proof gives a more general sum, which is the form the rest of the series uses. Replace $\omega_N$ by $\omega_N^j$ for an integer $j$. If $j$ is not a multiple of $N$, then $\omega_N^j \ne 1$ and the argument goes through unchanged. If $j$ is a multiple of $N$, every term is 1 and the sum is $N$:

$$
\sum_{k=0}^{N-1} \omega_N^{jk} =
\begin{cases}
N & \text{if } j \equiv 0 \pmod{N},\\
0 & \text{otherwise.}
\end{cases}
$$

This identity is known as **orthogonality**. For $N = 4$, $\omega_4 = \mathrm{e}^{2\pi\mathrm{i}/4} = \mathrm{e}^{\mathrm{i}\pi/2} = \mathrm{i}$, and the roots are $1, \mathrm{i}, -1, -\mathrm{i}$. With $j = 1$ the sum is $1 + \mathrm{i} - 1 - \mathrm{i} = 0$. With $j = 2$ it is $1 + (-1) + 1 + (-1) = 0$. With $j = 4$ every term is $\omega_4^{4k} = 1$ and the sum is $4 = N$. Only the sum over a complete set of $N$ powers cancels: the first two terms alone give $1 + \mathrm{i}$.

**The discrete Fourier transform.** Orthogonality is what makes the discrete Fourier transform (DFT) reversible. The DFT turns a list $x_0, \dots, x_{N-1}$ into the list

$$
X_j = \sum_{k=0}^{N-1} x_k\,\omega_N^{-jk} .
$$

Apply the same kind of sum to the $X_j$ with the opposite sign in the exponent. Exchanging the order of the two finite sums gives

$$
\begin{aligned}
\sum_{j=0}^{N-1} X_j\,\omega_N^{jk}
&= \sum_{m=0}^{N-1} x_m \sum_{j=0}^{N-1} \omega_N^{j(k - m)}\\
&= N x_k ,
\end{aligned}
$$

because the inner sum is $N$ when $m = k$ and 0 for every other $m$. Dividing by $N$ recovers the original list. A quantum computer applies the same transform to amplitudes, and when the amplitudes repeat with some period, the cancellation leaves large amplitudes only at or near multiples of $N$ divided by that period. That is how Shor's algorithm reads off a period from a single transformed state, as a later part of the series shows.

**The same sums with integers.** The proof of the sum formula used only two facts: $\omega^N = 1$, and division by $\omega^j - 1$ is allowed whenever it is not zero. Both hold in the [integers modulo a prime](/finite-fields), where every nonzero number has an inverse. ML-KEM, standardised by NIST in FIPS 203, computes modulo the prime $q = 3329$ and uses $\zeta = 17$, a primitive 256th root of unity modulo 3329: $17^{256}$ leaves remainder 1 when divided by 3329, and no smaller positive power does. Such a root can exist because 256 divides $q - 1 = 3328 = 13 \cdot 256$. The integer transform built from $\zeta$ is the number-theoretic transform (NTT), and its cancelling sums are what make ML-KEM's polynomial multiplication fast.

> [!DEEPER] Going deeper: ML-KEM's transform stops one level early
> ML-KEM multiplies polynomials modulo $X^{256} + 1$ with coefficients modulo 3329. A full NTT of length 256 for that ring would need a primitive 512th root of unity, and 3329 has none, since 512 does not divide 3328. FIPS 203 therefore uses the 256th root $\zeta = 17$ and splits $X^{256} + 1$ into 128 factors of degree 2, one $X^2 - r$ for each odd power $r$ of $\zeta$; each such $r$ has $r^{128} = -1$, so $X^2 - r$ divides $X^{256} + 1$. Its transform turns a polynomial into 128 polynomials of degree at most 1, and multiplication in that form costs a few integer products per pair of coefficients.

The program checks orthogonality numerically for $N = 8$, runs the DFT on a short list and inverts it, compares its DFT with NumPy's, and then repeats the cancelling sums with integers modulo 3329. The modular lines are a model for learning; real ML-KEM implementations come from vetted cryptographic libraries.

```python title="roots.py"
# Roots of unity: the cancelling sums, the DFT round trip, and the same sums modulo 3329.
import cmath
import numpy as np

N = 8
w = cmath.exp(2j * cmath.pi / N)                 # the principal 8th root of unity
assert all(abs((w ** k) ** N - 1) < 1e-12 for k in range(N))
sums = [abs(sum(w ** (j * k) for k in range(N))) for j in range(N + 1)]
print("|sum of w^(jk)| for j = 0..8:", " ".join(f"{s + 0.0:.0f}" for s in sums))

x = [1, 2, 3, 4, 0, 0, 0, 0]
X = [sum(x[k] * w ** (-j * k) for k in range(N)) for j in range(N)]
print("DFT agrees with numpy.fft:", np.allclose(X, np.fft.fft(x)))
back = [sum(X[j] * w ** (j * k) for j in range(N)) / N for k in range(N)]
assert all(abs(b - xk) < 1e-9 for b, xk in zip(back, x))
print("inverse gives back x:", [round(v.real) for v in back])

q, zeta = 3329, 17                               # ML-KEM's modulus and root of unity
order = next(k for k in range(1, q) if pow(zeta, k, q) == 1)
print("smallest k with 17^k = 1 (mod 3329):", order, "  17^128 mod 3329 =", pow(zeta, 128, q))
print("3328 = 256 *", (q - 1) // 256)
mod_sums = [sum(pow(zeta, j * k, q) for k in range(256)) % q for j in range(256)]
print("j = 0 gives", mod_sums[0], " every j = 1..255 gives 0:", not any(mod_sums[1:]))
```

```text output-of="roots"
|sum of w^(jk)| for j = 0..8: 8 0 0 0 0 0 0 0 8
DFT agrees with numpy.fft: True
inverse gives back x: [1, 2, 3, 4, 0, 0, 0, 0]
smallest k with 17^k = 1 (mod 3329): 256   17^128 mod 3329 = 3328
3328 = 256 * 13
j = 0 gives 256  every j = 1..255 gives 0: True
```

The line $17^{128} \equiv 3328$ says that $\zeta^{128} \equiv -1 \pmod{3329}$, the integer counterpart of $\omega_8^4 = -1$ in Figure 3: half of a full set of powers lands on minus one.

<Quiz id="q5" />

## Interference makes its first appearance {#interference}

Here is the question that leads into quantum computing. Take two complex numbers of length 1 with different phases and add them. How long is the sum?

Turning the whole picture does not change any length, so turn it until the first number is 1. The second is then $\mathrm{e}^{\mathrm{i}\theta}$, where $\theta$ is the difference between the two original angles. Using $|z|^2 = zz^*$ and the formula for cosine,

$$
\begin{aligned}
|1 + \mathrm{e}^{\mathrm{i}\theta}|^2
&= (1 + \mathrm{e}^{\mathrm{i}\theta})(1 + \mathrm{e}^{-\mathrm{i}\theta})\\
&= 1 + \mathrm{e}^{-\mathrm{i}\theta} + \mathrm{e}^{\mathrm{i}\theta} + 1\\
&= 2 + 2\cos\theta = 4\cos^2(\theta/2) ,
\end{aligned}
$$

where the last step uses $1 + \cos\theta = 2\cos^2(\theta/2)$.

Each number alone has squared modulus 1. If squared moduli added the way probabilities do, the answer would be $1 + 1 = 2$ at every angle. The real answer runs all the way from 0 to 4, as Figure 4 shows.

- At $\theta = 0$ the two arrows point the same way: $|1 + 1|^2 = 4$, twice the classical guess. This is **constructive interference**: the contributions reinforce.
- At $\theta = \pi$ they point in opposite directions: $|1 + (-1)|^2 = 0$. This is **destructive interference**: two equal contributions cancel completely.
- At $\theta = \pi/2$ they are at right angles: $|1 + \mathrm{i}|^2 = 1 + 1 = 2$, exactly the classical guess.

![The curve 2 + 2 cos theta for theta from 0 to 2 pi. It starts at 4 at theta = 0, labelled constructive, passes through 2 at pi/2, reaches 0 at pi, labelled destructive, and climbs back to 4 at 2 pi. A dashed red line at height 2 is labelled classical guess 1 + 1 = 2.](figures/interference.svg)

*Figure 4. The squared length of $1 + \mathrm{e}^{\mathrm{i}\theta}$ swings between 0 and 4, while adding probabilities would always give 2.*

This is the central idea of the chapter. Probabilities are never negative, so adding them can only accumulate. Amplitudes are arrows, so adding them can also cancel. A quantum algorithm is a way of arranging phases so that the contributions to wrong answers cancel and the contributions to right answers reinforce.

**Global and relative phase.** Multiply both terms by the same phase $\mathrm{e}^{\mathrm{i}\varphi}$. Because moduli multiply,

$$
|\mathrm{e}^{\mathrm{i}\varphi}(1 + \mathrm{e}^{\mathrm{i}\theta})|^2
= |\mathrm{e}^{\mathrm{i}\varphi}|^2\,|1 + \mathrm{e}^{\mathrm{i}\theta}|^2
= |1 + \mathrm{e}^{\mathrm{i}\theta}|^2 .
$$

A phase that multiplies everything, called a **global phase**, changes no squared modulus and therefore no probability. The **relative phase** $\theta$ between the terms decides the result. Later chapters state this as a principle of quantum mechanics: two states that differ only by a global phase cannot be told apart by any measurement.

The program computes the squared length three ways for five angles, next to the classical guess, and then compares a global phase with a relative one.

```python title="interference.py"
# Two arrows of length 1 at relative phase theta: add the amplitudes first, then square.
import cmath
import math

print(" theta    |1 + e^(i theta)|^2   2 + 2cos   4cos^2(theta/2)   squares added")
for label, theta in [("0", 0), ("pi/3", math.pi / 3), ("pi/2", math.pi / 2),
                     ("2pi/3", 2 * math.pi / 3), ("pi", math.pi)]:
    amp = 1 + cmath.exp(1j * theta)
    p = abs(amp) ** 2
    assert abs(p - (2 + 2 * math.cos(theta))) < 1e-12
    assert abs(p - 4 * math.cos(theta / 2) ** 2) < 1e-12
    classical = abs(1) ** 2 + abs(cmath.exp(1j * theta)) ** 2
    print(f"{label:>6}   {p:18.3f}   {round(2 + 2 * math.cos(theta), 3) + 0.0:8.3f}"
          f"   {4 * math.cos(theta / 2) ** 2:15.3f}   {classical:13.3f}")

# A global phase multiplies both arrows; a relative phase moves only one.
a, b, g = 1, cmath.exp(1j * math.pi / 3), cmath.exp(0.7j)
print(f"original         |a + b|^2 = {abs(a + b) ** 2:.3f}")
print(f"global phase     |ga + gb|^2 = {abs(g * a + g * b) ** 2:.3f}")
print(f"relative phase   |a + gb|^2 = {abs(a + g * b) ** 2:.3f}")
```

```text output-of="interference"
 theta    |1 + e^(i theta)|^2   2 + 2cos   4cos^2(theta/2)   squares added
     0                4.000      4.000             4.000           2.000
  pi/3                3.000      3.000             3.000           2.000
  pi/2                2.000      2.000             2.000           2.000
 2pi/3                1.000      1.000             1.000           2.000
    pi                0.000      0.000             0.000           2.000
original         |a + b|^2 = 3.000
global phase     |ga + gb|^2 = 3.000
relative phase   |a + gb|^2 = 1.649
```

Turning both arrows by 0.7 radians leaves the answer at 3, while turning only the second one by the same angle moves the relative phase from $\pi/3$ to about 1.747 radians and drops the answer to $2 + 2\cos(1.747) \approx 1.649$.

<Quiz id="q6" />

<Quiz id="q7" />

## Rotating arrows and time {#rotating-arrows}

Phases also describe how things change in time. Consider the arrow

$$
\mathrm{e}^{-\mathrm{i}\omega t},
$$

where $t$ is time in seconds and $\omega$ is an **angular frequency** in radians per second. At $t = 0$ it equals 1. As $t$ grows, its angle $-\omega t$ decreases, so the arrow turns clockwise at $\omega$ radians per second; the minus sign in the exponent is what makes the turn clockwise. Its length stays 1, and it completes a full turn every

$$
T = \frac{2\pi}{\omega}
$$

seconds, the **period**. With $\omega = \pi/2$ radians per second, for example, $T = 4$ seconds. Snapshots every $T/8 = 0.5$ seconds, at $t = 0, 0.5, 1, 1.5, 2$, find the arrow at 0°, −45°, −90°, −135° and −180°: it starts at 1, passes $-\mathrm{i}$ after one second and reaches $-1$ after two.

The real part of the arrow is $\cos\omega t$, an ordinary oscillation such as the position of a mass on a spring. The arrow carries more information than its real part. The values $\cos 45°$ and $\cos(-45°)$ are equal, but the arrow tells the two moments apart, because it records where in the cycle it is. Arrows also combine easily, since multiplying them adds their angles.

**Beats.** Add two arrows that turn at slightly different rates, $\omega_1$ and $\omega_2$. Factor out the first:

$$
\mathrm{e}^{-\mathrm{i}\omega_1 t} + \mathrm{e}^{-\mathrm{i}\omega_2 t}
= \mathrm{e}^{-\mathrm{i}\omega_1 t}\,\bigl(1 + \mathrm{e}^{-\mathrm{i}(\omega_2 - \omega_1)t}\bigr) .
$$

The factor in front is a global phase, so it does not affect the squared length. Inside the bracket the relative phase $(\omega_2 - \omega_1)t$ grows steadily, and the interference formula, with cosine being even, gives

$$
|\mathrm{e}^{-\mathrm{i}\omega_1 t} + \mathrm{e}^{-\mathrm{i}\omega_2 t}|^2 = 2 + 2\cos\bigl((\omega_2 - \omega_1)t\bigr) .
$$

The sum swells and fades at the difference frequency $\omega_2 - \omega_1$, however fast the two arrows turn. Musicians hear exactly this when they tune two strings. A string at 440 Hz and one at 442 Hz turn at $\omega = 2\pi f$ radians per second, $f$ being the frequency in hertz, and their sum swells to full loudness every 0.5 seconds and falls to silence halfway between: two beats per second, which disappear as the strings come into tune. In quantum mechanics the same thing happens with the amplitudes of states of different energy, each turning as an arrow at its own rate. Every oscillating probability in the dynamics of a quantum system arises this way, and the Schrödinger equation, later in the series, is built around arrows of the form $\mathrm{e}^{-\mathrm{i}\omega t}$.

<details><summary>Full program: the two tuning arrows and their beat</summary>

```python title="beats.py"
# Two arrows turning clockwise at 440 and 442 turns per second, and the beat of their sum.
import cmath
import math

f1, f2 = 440, 442                                # frequencies in hertz
w1, w2 = 2 * math.pi * f1, 2 * math.pi * f2      # angular frequencies in rad/s

def arrow(w, t):
    return cmath.exp(-1j * w * t)

def angle(z):                                    # direction in degrees, in (-180, 180]
    d = round(math.degrees(cmath.phase(z)))
    return 180 if d == -180 else d

print("   t (s)   arrow 1   arrow 2   |sum|^2   2 + 2cos(2 pi (f2 - f1) t)")
for t in [0, 0.125, 0.25, 0.375, 0.5]:
    a, b = arrow(w1, t), arrow(w2, t)
    p = abs(a + b) ** 2
    beat = 2 + 2 * math.cos((w2 - w1) * t)
    assert abs(p - beat) < 1e-9
    print(f"{t:8.3f}   {angle(a):5d}     {angle(b):5d}     {p:6.3f}   {round(beat, 3) + 0.0:6.3f}")
print("beat period 1/(f2 - f1) =", 1 / (f2 - f1), "s")
```

```text output-of="beats"
   t (s)   arrow 1   arrow 2   |sum|^2   2 + 2cos(2 pi (f2 - f1) t)
   0.000       0         0      4.000    4.000
   0.125       0       -90      2.000    2.000
   0.250       0       180      0.000    0.000
   0.375       0        90      2.000    2.000
   0.500       0         0      4.000    4.000
beat period 1/(f2 - f1) = 0.5 s
```

</details>

At each sampled moment the 440 Hz arrow has made a whole number of turns and points at 1, while the 442 Hz arrow has gained a quarter turn more every 0.125 seconds. After 0.25 seconds it points the opposite way and the sum vanishes; after 0.5 seconds the two are back together.

<Quiz id="q8" />

**A last exercise.** Three arrows of length 1 are spaced at equal relative phases: $1$, $\mathrm{e}^{\mathrm{i}\theta}$ and $\mathrm{e}^{2\mathrm{i}\theta}$. Show that

$$
|1 + \mathrm{e}^{\mathrm{i}\theta} + \mathrm{e}^{2\mathrm{i}\theta}|^2 = 3 + 4\cos\theta + 2\cos 2\theta ,
$$

and find its largest value and the angles between 0 and $2\pi$ where it is zero.

> [!SOLUTION] Show solution
> 1. Write $u = \mathrm{e}^{\mathrm{i}\theta}$. Then $u^* = \mathrm{e}^{-\mathrm{i}\theta}$ and $uu^* = 1$, so
>
>    $$
>    \begin{aligned}
>    &|1 + u + u^2|^2\\
>    &\quad = (1 + u + u^2)(1 + u^* + u^{*2})\\
>    &\quad = 3 + 2(u + u^*) + (u^2 + u^{*2}) .
>    \end{aligned}
>    $$
>
>    The 3 comes from the three products of a term with its own conjugate; the cross terms pair up as $u + u^*$ (twice) and $u^2 + u^{*2}$.
> 2. By the formula for cosine, $u + u^* = 2\cos\theta$ and $u^2 + u^{*2} = 2\cos 2\theta$, which gives $3 + 4\cos\theta + 2\cos 2\theta$.
> 3. With $\cos 2\theta = 2\cos^2\theta - 1$ the expression becomes
>
>    $$
>    \begin{aligned}
>    &3 + 4\cos\theta + 4\cos^2\theta - 2\\
>    &\quad = (1 + 2\cos\theta)^2 .
>    \end{aligned}
>    $$
>
>    It is largest when $\cos\theta = 1$, that is $\theta = 0$ (and $2\pi$), where it equals 9. There all three arrows line up, and 9 is three times the classical guess of 3.
> 4. It is zero exactly when $\cos\theta = -1/2$, which for $\theta$ between 0 and $2\pi$ means $\theta = 2\pi/3$ and $\theta = 4\pi/3$. At these angles $1, u, u^2$ are the cube roots of unity, which agrees with the theorem on roots of unity.

The next chapter, [vectors, inner products and Dirac notation](/vectors-and-dirac-notation), collects a qubit's two complex amplitudes into a vector and turns the identity $|z|^2 = zz^*$ into the inner product that measures lengths and angles between quantum states.

## Sources {#sources}

- Paul J. Nahin, *An Imaginary Tale: The Story of $\sqrt{-1}$*, Princeton University Press, 1998.
- Leonhard Euler, *Introductio in analysin infinitorum*, 1748.
- Tristan Needham, *Visual Complex Analysis*, Oxford University Press, 1997.
- NIST FIPS 203, *Module-Lattice-Based Key-Encapsulation Mechanism Standard*, August 2024.
