---
title: "Gradient Descent and Its Descendants: SGD, Momentum and Adam"
slug: "gradient-descent-and-optimizers"
date: "2026-12-14"
updated: "2026-12-14"
description: "How gradient descent walks down a loss surface, why the learning rate must stay below 2 over the largest curvature, and how stochastic mini-batches, momentum, Nesterov, AdaGrad, RMSProp, Adam, AdamW, schedules and warm-up change the walk, each derived on small quadratic bowls and checked in NumPy."
tags: [machine-learning, optimisation, gradient-descent, sgd, momentum, adam, learning-rate, convexity, numpy]
series: "Machine Learning with Python"
series_order: 11
teaches: [loss-surface, gradient-descent-update, learning-rate-stability-bound, condition-number, stochastic-gradient-descent, gradient-descent-batch-sgd-minibatch, momentum, nesterov-momentum, adagrad, rmsprop, adam, adamw-decoupled-weight-decay, learning-rate-schedules, warmup, convexity, local-minima-saddles-plateaus]
mentions: [derivative-and-gradient, jacobian-and-hessian, eigenvalues-eigenvectors, quadratic-forms-convexity, gradient-descent-for-regression, feature-scaling-and-conditioning, expectation-variance, logistic-regression, weight-decay-l2, adamw, backpropagation-chain-rule, early-stopping]
prerequisites: [introduction-to-linear-and-logistic-regression-in-python, linear-algebra-and-calculus-for-ml]
merged_from: []
---

Almost every model in this series is trained the same way: write down a loss that measures the model's mistakes, then change the parameters step by step in the direction that makes the loss smaller. [Linear regression](/introduction-to-linear-and-logistic-regression-in-python#gradient-descent) used gradient descent as an alternative to its closed form. Logistic regression and every neural network have no closed form, so they are trained iteratively, and for networks that almost always means gradient descent or one of its descendants.

This chapter studies the method itself. It works on two-parameter losses whose shape is known exactly, so every claim can be derived by hand and checked in NumPy, and the same surfaces can be explored in Nooral, the series' in-browser workbench.

**Prerequisites:** gradients, the Hessian and its eigenvalues from [the linear algebra and calculus chapter](/linear-algebra-and-calculus-for-ml), and gradient descent on a least-squares line from [linear regression](/introduction-to-linear-and-logistic-regression-in-python#gradient-descent).

## Loss surfaces and the gradient descent step {#surface}

A model with two parameters $u$ and $v$ has a loss $L(u, v)$ for every choice of them. Drawn over the $(u, v)$ plane, the loss is a surface, the **loss surface**, and training means finding its lowest point. Seen from above, the surface is drawn as a **contour map**: each curve joins the points of equal loss, like the height lines on a hiking map. Where the contours crowd together the surface is steep, and where they spread apart it is flat.

The running example is a long, narrow valley, the **ravine**

$$
L(u, v) = 0.1u^2 + 2v^2 .
$$

Along $u$ it rises gently and along $v$ it rises steeply. The second derivatives say how sharply: $\partial^2 L/\partial u^2 = 0.2$ and $\partial^2 L/\partial v^2 = 4$, so the Hessian is the diagonal matrix with entries 0.2 and 4, and these are its eigenvalues, the **curvatures** of the two directions. A contour $L = c$ is an ellipse that crosses the $u$-axis at $\sqrt{c/0.1}$ and the $v$-axis at $\sqrt{c/2}$, so every ellipse is $\sqrt{20} \approx 4.47$ times as long as it is wide (Figure 1).

The gradient points uphill, at right angles to the contour, so **gradient descent** steps the other way:

$$
\mathbf{w} \leftarrow \mathbf{w} - \eta\,\nabla L(\mathbf{w}),
$$

where $\mathbf{w} = (u, v)$ and $\eta > 0$ is the **learning rate**. For the ravine $\nabla L = (0.2u,\ 4v)$. From the start $(-4, 1.6)$, where the loss is $1.6 + 5.12 = 6.72$, the gradient is $(-0.8, 6.4)$. With $\eta = 0.1$ one step moves by $(0.08, -0.64)$ to $(-3.92, 0.96)$, and the loss falls to 3.38.

Each step costs one gradient. Training stops after a fixed number of steps, or when the gradient is so small that the steps no longer change anything, or, as later chapters do, when the loss on held-out data stops improving.

![Contour map of the ravine L = 0.1u² + 2v²: nested ellipses centred on the minimum at (0, 0), each about 4.5 times as long along u as across along v. A gradient descent path with learning rate 0.45 starts at (−4, 1.6) and zig-zags across the narrow direction: each step jumps over the floor of the valley to the opposite wall, while the path creeps only slowly along the long axis towards the minimum.](figures/ravine.svg)

*Figure 1. The ravine seen from above. With η = 0.45 each step overshoots the floor across the valley, and progress along the valley is slow.*

## How large a step: the stability bound {#stability}

The learning rate is the single most important setting of gradient descent. Too small and training crawls; too large and the loss grows without limit. On a quadratic loss the boundary between the two can be derived exactly.

**One dimension.** Take $L(w) = \tfrac{1}{2}\lambda w^2$ with curvature $\lambda > 0$ and minimum at $w = 0$. Its gradient is $\lambda w$, so one step gives

$$
w_{t+1} = w_t - \eta\lambda w_t = (1 - \eta\lambda)\,w_t ,
$$

and after $t$ steps $w_t = (1 - \eta\lambda)^t\,w_0$. The offset $w_t$ from the minimum is multiplied by the same factor $1 - \eta\lambda$ at every step, and the loss by its square. The iteration converges exactly when $|1 - \eta\lambda| < 1$, that is

$$
0 < \eta < \frac{2}{\lambda}.
$$

[Linear regression](/introduction-to-linear-and-logistic-regression-in-python#gradient-descent) met the same factor on its four points, with $c$ for the curvature; this chapter writes the curvature as $\lambda$, because in many dimensions the curvatures are eigenvalues.

Take $L(w) = w^2$, so $\lambda = 2$ and the bound is 1, and start at $w_0 = 1$. With $\eta = 0.25$ the factor is 0.5 and the iterates are 1, 0.5, 0.25, sliding down one wall. With $\eta = 0.5 = 1/\lambda$ the factor is 0 and one step lands on the minimum. With $\eta = 0.75$ the factor is $-0.5$: the iterates 1, −0.5, 0.25 jump over the floor to the other wall each time but still shrink. With $\eta = 1$ they bounce between 1 and −1 forever, and with $\eta = 1.25$ the factor is $-1.5$ and they run away: 1, −1.5, 2.25 (Figure 2).

![Three copies of the parabola L = w², each with the first iterates of gradient descent from w = 1 marked and joined by arrows. Left, η = 0.25, factor 0.5: the points 1, 0.5, 0.25 slide down the right wall. Middle, η = 0.75, factor −0.5: the points 1, −0.5, 0.25 alternate sides and close in on the bottom. Right, η = 1.25, factor −1.5: the points 1, −1.5, 2.25 alternate sides and climb ever higher.](figures/stability.svg)

*Figure 2. One step multiplies the offset from the minimum by 1 − ηλ. A negative factor overshoots the floor; a factor larger than 1 in size diverges.*

**Many dimensions.** A general quadratic bowl with minimum $\mathbf{w}^*$ is $L(\mathbf{w}) = \tfrac{1}{2}(\mathbf{w} - \mathbf{w}^*)^\top A\,(\mathbf{w} - \mathbf{w}^*)$, with a symmetric positive definite Hessian $A$. Its gradient is $A(\mathbf{w} - \mathbf{w}^*)$, so the error $\mathbf{e}_t = \mathbf{w}_t - \mathbf{w}^*$ obeys

$$
\mathbf{e}_{t+1} = (I - \eta A)\,\mathbf{e}_t .
$$

Write the error in the orthonormal eigenvectors $\mathbf{q}_i$ of $A$, with eigenvalues $\lambda_i$. Since $A\mathbf{q}_i = \lambda_i\mathbf{q}_i$, the matrix $I - \eta A$ multiplies the component along $\mathbf{q}_i$ by $1 - \eta\lambda_i$ and leaves the other components alone. The bowl splits into independent one-dimensional problems, one per eigenvector, and all of them converge only if every factor is smaller than 1 in size:

$$
0 < \eta < \frac{2}{\lambda_{\max}} .
$$

The steepest direction alone sets the limit. Losses that are not quadratic behave like this near a minimum, where the Hessian there plays the role of $A$.

**The tilted valley.** [The linear algebra chapter's valley](/linear-algebra-and-calculus-for-ml#gradient) $L(u, v) = \tfrac{1}{2}(1.2u^2 + 1.6uv + 1.2v^2)$ has Hessian eigenvalues $\lambda_{\max} = 2$ and $\lambda_{\min} = 0.4$, so gradient descent is stable for $\eta < 1$. Started at $(-2.5, 0.6)$, where the loss is 2.766, four rates give after 30 steps:

```python title="gd_rates.py"
import numpy as np

A = np.array([[1.2, 0.8], [0.8, 1.2]])      # the tilted valley's Hessian
loss = lambda w: 0.5 * w @ A @ w
lam = np.linalg.eigvalsh(A)                  # curvatures, smallest first
print(f"curvatures {lam[1]:.1f} and {lam[0]:.1f}, limit 2/lmax = {2 / lam[1]:.1f}")


def descend(eta, steps=30):
    w = np.array([-2.5, 0.6])
    for _ in range(steps):
        w = w - eta * (A @ w)                # the gradient of the bowl is A w
    return loss(w)


for eta in [0.075, 2 / (lam[1] + lam[0]), 0.6, 1.06]:
    print(f"eta = {eta:.3f}: loss after 30 steps {descend(eta):.4g}")
```

```text output-of="gd_rates.py"
curvatures 2.0 and 0.4, limit 2/lmax = 1.0
eta = 0.075: loss after 30 steps 0.1546
eta = 0.833: loss after 30 steps 7.523e-11
eta = 0.600: loss after 30 steps 6.785e-08
eta = 1.060: loss after 30 steps 1620
```

The small rate 0.075 multiplies the gentle direction by $1 - 0.075 \times 0.4 = 0.97$ per step and is still far from the bottom. The rate 1.06 lies just past the limit: its factor in the steep direction is $1 - 1.06 \times 2 = -1.12$, so the loss grows by $1.12^2 \approx 1.25$ per step and reaches 1620. The rate 0.833 is the best fixed rate, derived next.

<NooralReplay input="verify/nooral/opt-lr.json" label="Replay these four rates in Nooral" />

**The best fixed rate and the condition number.** The slowest direction decides the pace, so the best $\eta$ makes the largest factor $\max(|1 - \eta\lambda_{\min}|,\ |1 - \eta\lambda_{\max}|)$ as small as possible. Raising $\eta$ shrinks the first and, past $1/\lambda_{\max}$, grows the second, so the best rate makes them equal:

$$
\begin{aligned}
1 - \eta\lambda_{\min} &= \eta\lambda_{\max} - 1,\\
\eta^* &= \frac{2}{\lambda_{\max} + \lambda_{\min}},\\
\text{factor} &= \frac{\kappa - 1}{\kappa + 1},
\end{aligned}
$$

where $\kappa = \lambda_{\max}/\lambda_{\min}$ is the **condition number** of the bowl. For the tilted valley $\kappa = 5$, $\eta^* = 2/2.4 = 0.833$ and both directions shrink by $4/6 = 0.667$ per step, so after 30 steps the loss is $2.766 \times (2/3)^{60} = 7.52 \times 10^{-11}$, the program's value. Shrinking the error a thousandfold takes about $\ln 1000 / \ln 1.5 \approx 17$ steps.

The ravine has $\kappa = 4/0.2 = 20$, a factor of $19/21 = 0.905$ at its best rate, and about 69 steps for the same thousandfold shrinking. A badly conditioned bowl forces a learning rate small enough for its steepest direction, which leaves the flat directions crawling. Just below the limit the steep direction's factor is close to −1, and the path zig-zags across the valley as in Figure 1.

Poor conditioning is common in practice, and it is why [feature scaling](/introduction-to-linear-and-logistic-regression-in-python#scaling) matters. Fitting $\hat{y} = wx + b$ with the mean squared loss $\tfrac{1}{2}\,\text{mean}\,(wx + b - y)^2$ gives the Hessian with entries $\overline{x^2}$, $\bar{x}$, $\bar{x}$ and 1. For ages with mean 50 and standard deviation 10, $\overline{x^2} = 2600$ and $\kappa$ is about 68,000; after standardising, the Hessian is the identity and $\kappa = 1$, so one step with $\eta = 1$ solves the problem.

<Quiz id="q1" />

<Quiz id="q2" />

## Stochastic and mini-batch gradient descent {#sgd}

A training loss is a mean over $n$ examples, $L(\mathbf{w}) = \frac{1}{n}\sum_{i=1}^{n} \ell_i(\mathbf{w})$, where $\ell_i$ is the loss on example $i$. Its gradient is the mean of $n$ example gradients, so one step of **full-batch** gradient descent costs a pass over the whole training set. With a million examples that is a million gradients for one small step.

**Stochastic gradient descent** (SGD) uses one example, chosen at random, per step: $\mathbf{g} = \nabla\ell_i(\mathbf{w})$ with $i$ uniform on $1, \dots, n$. The estimate is **unbiased**, because each example is chosen with probability $1/n$:

$$
\mathbb{E}[\mathbf{g}] = \sum_{i=1}^{n} \frac{1}{n}\,\nabla\ell_i(\mathbf{w}) = \nabla L(\mathbf{w}).
$$

On average the step goes the right way, but each single step is noisy. **Mini-batch** gradient descent averages $B$ example gradients. If the $B$ examples are drawn independently and one example's gradient has variance $\sigma^2$, the mean of $B$ of them has [variance](/probability-and-statistics-for-ml#sampling) $\sigma^2/B$, so its standard deviation is $\sigma/\sqrt{B}$. Four times the batch halves the noise. In practice the data are shuffled once per **epoch**, a pass through all $n$ examples, and cut into consecutive batches; with $n = 1000$ and $B = 32$ an epoch is 32 steps, the last one with only 8 examples.

The program fits the line $\hat{y} = wx$ to 1000 points scattered around $y = 3x$, with loss $\tfrac{1}{2}\,\text{mean}\,(wx - y)^2$, whose example gradients are $x_i(wx_i - y_i)$. At $w = 0$ it draws 100,000 mini-batches of each size and measures their mean and spread. Then it runs SGD with one example per step and $\eta = 0.05$ for 3000 steps.

```python title="minibatch.py"
import numpy as np

rng = np.random.default_rng(0)
n = 1000
x = rng.normal(size=n)
y = 3 * x + rng.normal(size=n)               # points around the line y = 3x
g = x * (0 * x - y)                          # each example's gradient at w = 0
print(f"full gradient {g.mean():.3f}, sd of one example's {g.std():.3f}")

for B in [1, 4, 16, 64]:
    est = g[rng.integers(0, n, (100000, B))].mean(axis=1)
    print(f"B = {B:2d}: mean {est.mean():.3f}, sd {est.std():.3f},"
          f" predicted {g.std() / np.sqrt(B):.3f}")

w, path = 0.0, []
for t in range(3000):                        # SGD with one example per step
    i = rng.integers(0, n)
    w -= 0.05 * x[i] * (w * x[i] - y[i])
    path.append(w)
print(f"SGD's last 1000 steps: w between {min(path[-1000:]):.3f}"
      f" and {max(path[-1000:]):.3f}; best w {(x @ y) / (x @ x):.3f}")
```

```text output-of="minibatch.py"
full gradient -2.928, sd of one example's 4.612
B =  1: mean -2.909, sd 4.540, predicted 4.612
B =  4: mean -2.931, sd 2.306, predicted 2.306
B = 16: mean -2.929, sd 1.150, predicted 1.153
B = 64: mean -2.928, sd 0.576, predicted 0.577
SGD's last 1000 steps: w between 2.530 and 3.603; best w 3.062
```

Every batch size has the right mean, and the spread falls as $1/\sqrt{B}$, close to the predicted $\sigma/\sqrt{B}$. The last line shows the other side of the noise. At the least-squares slope the full gradient is zero, but a single example's gradient is not, so SGD with a fixed learning rate never settles: it keeps wandering in a band around the best $w$. The band narrows when $\eta$ shrinks, which is one reason for the schedules later in this chapter.

**Choosing the batch size.** A batch of 64 costs 64 gradients and cuts the noise only by a factor of 8, so per gradient computed, small batches make more progress. Hardware changes the balance: a GPU computes 64 example gradients in parallel in about the time of one, as long as the batch fits. Typical batches hold from a few dozen to a few thousand examples.

> [!DEEPER] Going deeper
> **Convergence with a decreasing rate.** Robbins and Monro (1951) showed that stochastic approximation converges when the rates satisfy $\sum_t \eta_t = \infty$ (the steps can still travel any distance) and $\sum_t \eta_t^2 < \infty$ (the accumulated noise stays finite), for example $\eta_t = \eta_0/t$. **Sampling without replacement**, as in shuffled epochs, has slightly less variance than independent draws: the variance of a batch mean is $\frac{\sigma^2}{B}\cdot\frac{n - B}{n - 1}$, and a batch of all $n$ examples has none. **Large batches** were trained to the accuracy of small ones by Goyal and colleagues (2017) with the *linear scaling rule*, which multiplies the learning rate by $k$ when the batch grows by $k$, together with a warm-up. A widely discussed view, supported by experiments of Keskar and colleagues (2017) but not a theorem, is that the noise of small batches steers training towards flatter minima that generalise better.

<Quiz id="q3" />

## Momentum and Nesterov {#momentum}

In the ravine, gradient descent wastes its steps: across the valley the gradient changes sign at every step, and along the floor it points the same way every time but is tiny. **Momentum** keeps a running sum of past gradients, the velocity $\mathbf{v}$, and steps along it:

$$
\begin{aligned}
\mathbf{v}_t &= \beta\,\mathbf{v}_{t-1} + \nabla L(\mathbf{w}_{t-1}),\\
\mathbf{w}_t &= \mathbf{w}_{t-1} - \eta\,\mathbf{v}_t ,
\end{aligned}
$$

with $0 \le \beta < 1$, commonly 0.9, and the velocity starting as the first gradient. This is the form PyTorch uses. Unrolling the recursion shows what the velocity is:

$$
\mathbf{v}_t = \mathbf{g}_t + \beta\,\mathbf{g}_{t-1} + \beta^2\,\mathbf{g}_{t-2} + \cdots,
$$

a sum of past gradients with weights that shrink geometrically.

**Constant and alternating gradients.** Where the gradient stays at $\mathbf{g}$, as on a valley floor, the velocity tends to $\mathbf{g}(1 + \beta + \beta^2 + \cdots) = \mathbf{g}/(1 - \beta)$, so the effective learning rate becomes $\eta/(1 - \beta)$: ten times $\eta$ for $\beta = 0.9$. Where the gradient alternates between $\mathbf{g}$ and $-\mathbf{g}$, as across a valley, the terms cancel in pairs and the velocity settles at a size of $\|\mathbf{g}\|/(1 + \beta)$, about half the gradient. Momentum speeds up the consistent direction and damps the oscillating one, which is what a ravine needs.

**Two steps by hand.** On the ravine with $\eta = 0.1$ and $\beta = 0.8$, the first step is the gradient step of the previous section, to $(-3.92, 0.96)$ with loss 3.38. The second gradient is $(-0.784, 3.84)$, and the velocity becomes

$$
\begin{aligned}
\mathbf{v}_2 &= 0.8\,(-0.8,\ 6.4) + (-0.784,\ 3.84)\\
&= (-1.424,\ 8.96),
\end{aligned}
$$

so the parameters move to $(-3.7776,\ 0.064)$ and the loss is 1.44. Plain gradient descent, after its own second step, is at 2.14.

**Nesterov momentum** looks ahead. The velocity is about to carry the parameters by $-\eta\beta\mathbf{v}$, so Nesterov evaluates the gradient there, at the look-ahead point, and corrects before overshooting. In formulas, $\mathbf{v}_t = \beta\mathbf{v}_{t-1} + \nabla L(\mathbf{w}_{t-1} - \eta\beta\mathbf{v}_{t-1})$ and $\mathbf{w}_t = \mathbf{w}_{t-1} - \eta\mathbf{v}_t$. Implementations store the look-ahead point $\tilde{\mathbf{w}}_t = \mathbf{w}_t - \eta\beta\mathbf{v}_t$ instead, so that the gradient $\mathbf{g}_t$ is taken at the stored point. Substituting $\mathbf{w}_{t-1} = \tilde{\mathbf{w}}_{t-1} + \eta\beta\mathbf{v}_{t-1}$ and $\beta\mathbf{v}_{t-1} = \mathbf{v}_t - \mathbf{g}_t$ gives

$$
\begin{aligned}
\tilde{\mathbf{w}}_t &= \mathbf{w}_{t-1} - \eta\mathbf{v}_t - \eta\beta\mathbf{v}_t\\
&= \tilde{\mathbf{w}}_{t-1} + \eta(\mathbf{v}_t - \mathbf{g}_t)\\
&\qquad - \eta\mathbf{v}_t - \eta\beta\mathbf{v}_t\\
&= \tilde{\mathbf{w}}_{t-1} - \eta(\mathbf{g}_t + \beta\mathbf{v}_t),
\end{aligned}
$$

and renaming $\tilde{\mathbf{w}}$ as $\mathbf{w}$ gives the form PyTorch uses:

$$
\begin{aligned}
\mathbf{v}_t &= \beta\,\mathbf{v}_{t-1} + \mathbf{g}_t,\\
\mathbf{w}_t &= \mathbf{w}_{t-1} - \eta\,(\mathbf{g}_t + \beta\,\mathbf{v}_t).
\end{aligned}
$$

Its first step is $0.1 \times 1.8 = 0.18$ times the gradient, which lands at $(-3.856, 0.448)$ with loss 1.89.

The program runs the three methods for 40 steps from $(-4, 1.6)$; the `direction` function returns what the learning rate multiplies.

```python title="optimizers.py"
import numpy as np

h = np.array([0.2, 4.0])                     # the ravine 0.1u^2 + 2v^2
loss = lambda w: 0.5 * np.sum(h * w * w)


def run(direction, eta, steps=40):
    w, state = np.array([-4.0, 1.6]), {}
    for t in range(1, steps + 1):
        w = w - eta * direction(h * w, state, t)    # h * w is the gradient
    return loss(w)


def momentum(g, s, t, beta=0.8, nesterov=False):
    s["v"] = g if t == 1 else beta * s["v"] + g
    return g + beta * s["v"] if nesterov else s["v"]


print(f"plain     {run(lambda g, s, t: g, 0.1):.3g}")
print(f"momentum  {run(momentum, 0.1):.3g}")
print(f"Nesterov  {run(lambda g, s, t: momentum(g, s, t, nesterov=True), 0.1):.3g}")
```

```text output-of="optimizers.py"
plain     0.318
momentum  0.000513
Nesterov  0.000166
```

With the same learning rate, momentum ends about 600 times lower than plain descent, and Nesterov three times lower again (Figure 3). Plain descent at $\eta = 0.1$ shrinks the flat direction by only $1 - 0.1 \times 0.2 = 0.98$ per step, and $0.98^{40} \approx 0.45$.

![Contour map of the ravine with three 40-step paths from (−4, 1.6). Plain gradient descent with η = 0.1 drops quickly to the floor of the valley and then creeps along it, ending well short of the minimum. Momentum with β = 0.8 overshoots the floor a few times, gathers speed along the valley and arrives near the minimum. Nesterov follows a similar route with smaller overshoots.](figures/momentum.svg)

*Figure 3. Plain descent, momentum and Nesterov on the ravine, η = 0.1 and β = 0.8, 40 steps each.*

<NooralReplay input="verify/nooral/opt-momentum.json" label="Replay the three runs in Nooral" />

> [!DEEPER] Going deeper
> **How much momentum buys.** On a quadratic, momentum is stable for $0 < \eta\lambda < 2(1 + \beta)$ in every eigen-direction, a wider range than plain descent. Polyak (1964) showed that the best choice, $\eta = 4/(\sqrt{\lambda_{\max}} + \sqrt{\lambda_{\min}})^2$ with $\beta = \big((\sqrt{\kappa} - 1)/(\sqrt{\kappa} + 1)\big)^2$, shrinks the error by about $(\sqrt{\kappa} - 1)/(\sqrt{\kappa} + 1)$ per step, with $\sqrt{\kappa}$ where plain descent has $\kappa$. For the ravine, $\kappa = 20$, that is a factor of 0.635 against 0.905, and about 15 steps against 69 for a thousandfold reduction. Nesterov (1983) gave a momentum method whose faster rate is guaranteed for every smooth convex function, where the heavy ball's guarantee covers quadratics and losses close to them near a minimum; this is why his method is called *accelerated*. The other common form of momentum, $\mathbf{u} \leftarrow \beta\mathbf{u} - \eta\,\nabla L$ and $\mathbf{w} \leftarrow \mathbf{w} + \mathbf{u}$, is the same algorithm with $\mathbf{u} = -\eta\mathbf{v}$ when $\eta$ is fixed; they differ only when a schedule changes $\eta$.

<Quiz id="q4" />

## Adaptive step sizes: AdaGrad, RMSProp and Adam {#adaptive}

Momentum still uses one learning rate for every parameter. In the ravine the first gradient is $(-0.8, 6.4)$, eight times larger in $v$ than in $u$, and any rate small enough for $v$ is too small for $u$. The adaptive methods give each parameter its own step size by dividing its gradient by a running measure of that parameter's gradient size. All operations below act on each coordinate separately.

**AdaGrad** (Duchi, Hazan and Singer, 2011) adds up the squared gradients and divides by the square root of the sum:

$$
\begin{aligned}
G_t &= G_{t-1} + g_t^2,\\
w_t &= w_{t-1} - \frac{\eta\, g_t}{\sqrt{G_t} + \epsilon},
\end{aligned}
$$

with a tiny $\epsilon$ against division by zero. On the first step $G_1 = g_1^2$, so every coordinate moves by $\eta$ against the sign of its gradient: in the ravine with $\eta = 0.3$ the step is $(0.3, -0.3)$, whatever the sizes of the two gradients. A parameter whose feature is rare, such as one word in a text model, has a small $G$ and so keeps large steps when its feature does appear. The weakness is that $G$ only grows: under a constant gradient the $t$-th step is $\eta/\sqrt{t}$, and over a long run the steps shrink towards nothing.

**RMSProp**, proposed by Hinton in his 2012 course lectures, replaces the sum by an exponentially decaying average, so old gradients are forgotten:

$$
\begin{aligned}
s_t &= \rho\, s_{t-1} + (1 - \rho)\, g_t^2,\\
w_t &= w_{t-1} - \frac{\eta\, g_t}{\sqrt{s_t} + \epsilon},
\end{aligned}
$$

with $\rho$ typically 0.9 or 0.99. The average starts at $s_0 = 0$, so it is far too small at first: with $\rho = 0.99$, $s_1 = 0.01\,g_1^2$ and the first step is $\eta/\sqrt{0.01} = 10\eta$ in every coordinate.

**Adam** (Kingma and Ba, 2015) combines a momentum-like average of the gradients with RMSProp's average of their squares, and corrects both for starting at zero:

$$
\begin{aligned}
m_t &= \beta_1 m_{t-1} + (1 - \beta_1)\, g_t,\\
v_t &= \beta_2 v_{t-1} + (1 - \beta_2)\, g_t^2,\\
\hat{m}_t &= \frac{m_t}{1 - \beta_1^t},\qquad
\hat{v}_t = \frac{v_t}{1 - \beta_2^t},\\
w_t &= w_{t-1} - \frac{\eta\,\hat{m}_t}{\sqrt{\hat{v}_t} + \epsilon}.
\end{aligned}
$$

The defaults are $\eta = 0.001$, $\beta_1 = 0.9$, $\beta_2 = 0.999$ and $\epsilon = 10^{-8}$.

**Where the bias correction comes from.** Unrolling $m_t$ from $m_0 = 0$ gives

$$
m_t = (1 - \beta_1) \sum_{s=1}^{t} \beta_1^{\,t-s}\, g_s .
$$

If the gradients have a steady mean $\mathbb{E}[g]$, then, by the geometric sum $\sum_{s=1}^{t}\beta_1^{\,t-s} = (1 - \beta_1^t)/(1 - \beta_1)$,

$$
\mathbb{E}[m_t] = (1 - \beta_1^t)\,\mathbb{E}[g],
$$

so $m_t$ underestimates the mean by the factor $1 - \beta_1^t$, and dividing by it removes the bias. The same holds for $v_t$ with $\beta_2$. On the first step $m_1 = 0.1\,g_1$ and $v_1 = 0.001\,g_1^2$, both corrected back to $g_1$ and $g_1^2$, so the first step is $\eta$ in every coordinate, up to $\epsilon$. Without the correction it would be $\eta \times 0.1/\sqrt{0.001} \approx 3.16\,\eta$. The bias in $v$ fades slowly: after 10 steps $1 - 0.999^{10} \approx 0.00996$, and the uncorrected step would still be 6.53 times too large.

Because Adam divides by the root of the squared gradients, its steps do not depend on the scale of the loss, as long as $\epsilon$ is small beside $\sqrt{\hat{v}}$: multiplying the loss by 100 multiplies $\hat{m}$ by 100 and $\sqrt{\hat{v}}$ by 100, and the steps stay the same. Where the gradients are steady, each step is about $\eta$.

The program runs plain descent and the three adaptive methods on the ravine, all with $\eta = 0.3$, for 40 steps, and prints each first step and the final loss.

```python title="adaptive.py"
import numpy as np

h = np.array([0.2, 4.0])                     # the ravine 0.1u^2 + 2v^2

def adagrad(g, s, t):
    s["G"] = s.get("G", 0) + g * g           # sum of squared gradients
    return g / (np.sqrt(s["G"]) + 1e-10)

def rmsprop(g, s, t, rho=0.99):
    s["S"] = rho * s.get("S", 0) + (1 - rho) * g * g
    return g / (np.sqrt(s["S"]) + 1e-8)

def adam(g, s, t, b1=0.9, b2=0.999):
    s["m"] = b1 * s.get("m", 0) + (1 - b1) * g
    s["v"] = b2 * s.get("v", 0) + (1 - b2) * g * g
    return s["m"] / (1 - b1**t) / (np.sqrt(s["v"] / (1 - b2**t)) + 1e-8)

methods = {"plain": lambda g, s, t: g, "AdaGrad": adagrad, "RMSProp": rmsprop, "Adam": adam}
for name, direction in methods.items():
    w, s, steps = np.array([-4.0, 1.6]), {}, []
    for t in range(1, 41):
        steps.append(-0.3 * direction(h * w, s, t))
        w = w + steps[-1]
    print(f"{name:8s} first step ({steps[0][0]:.3g}, {steps[0][1]:.3g}),"
          f" loss after 40: {0.5 * h @ (w * w):.3g}")
```

```text output-of="adaptive.py"
plain    first step (0.24, -1.92), loss after 40: 0.0113
AdaGrad  first step (0.3, -0.3), loss after 40: 0.17
RMSProp  first step (3, -3), loss after 40: 2.58e-24
Adam     first step (0.3, -0.3), loss after 40: 0.042
```

The first steps show the idea: plain descent moves eight times as far in $v$ as in $u$, while AdaGrad and Adam move 0.3 in both, and RMSProp, without a bias correction, jumps 3 in both and lands far up the other wall. The final losses need a careful reading. AdaGrad's steps have shrunk and it is the slowest. Adam ends above plain descent, because its built-in momentum ($\beta_1 = 0.9$) carries it past the bottom in both coordinates, and the swings die out slowly. RMSProp happens to settle fastest on this surface and rate. Rankings of optimisers change with the surface, the rate and the number of steps, so a single race proves little.

<NooralReplay input="verify/nooral/opt-adaptive.json" label="Replay the adaptive methods in Nooral" />

> [!DEEPER] Going deeper
> **Adam or SGD?** Adam with its defaults trains most networks without much tuning, which is why it is the usual first choice, and transformers are almost always trained with Adam or AdamW. For image classifiers, well-tuned SGD with momentum has often matched or beaten Adam on test accuracy; Wilson and colleagues (2017) reported examples where adaptive methods generalised worse. This is an empirical observation about particular tasks rather than a theorem, and it depends heavily on tuning. Adam can also fail to converge on some convex problems (Reddi, Kale and Kumar, 2018), because its effective step $\eta/\sqrt{\hat{v}}$ can grow again when $\hat{v}$ forgets a large gradient; their AMSGrad variant keeps the largest $\hat{v}$ seen so far.

<Quiz id="q5" />

## Weight decay in Adam: AdamW {#adamw}

[Regularisation](/bias-variance-and-regularization#ridge) adds a penalty $\tfrac{\lambda}{2}\|\mathbf{w}\|^2$ to the loss, whose gradient is $\lambda\mathbf{w}$. For plain gradient descent the step becomes $\mathbf{w} \leftarrow (1 - \eta\lambda)\,\mathbf{w} - \eta\nabla L$: every weight shrinks by the factor $1 - \eta\lambda$ before the usual step, which is why the penalty is also called **weight decay**.

In Adam the two descriptions differ. If $\lambda\mathbf{w}$ is added to the gradient, it enters $m$ and $v$ and is divided by $\sqrt{\hat{v}}$ like the rest. A weight with large loss gradients then hardly feels the penalty, while a weight with tiny gradients is pulled hard. Take a weight $w = 1$ whose loss gradient is 0, with $\lambda = 0.01$ and $\eta = 0.001$. Adam with the penalty in the gradient sees the gradient 0.01, normalises it, and takes a full first step of 0.001. **AdamW** (Loshchilov and Hutter, 2019) decouples the decay: it takes the Adam step on the loss gradient alone and shrinks the weight separately,

$$
\mathbf{w} \leftarrow \mathbf{w} - \eta\left(\frac{\hat{\mathbf{m}}}{\sqrt{\hat{\mathbf{v}}} + \epsilon} + \lambda\mathbf{w}\right),
$$

so the same weight moves by $\eta\lambda w = 0.00001$, a hundredth of Adam's step, and every weight decays at the rate $\eta\lambda$ whatever its gradient history. This is the form PyTorch's AdamW uses; the paper multiplies the decay by the schedule's factor only, so there $\lambda$ is not scaled by the base learning rate. AdamW is the standard optimiser for large networks; [training deep networks](/training-deep-networks#weight-decay) uses it and works through a second example.

<Quiz id="q6" />

## Learning-rate schedules and warm-up {#schedules}

A single learning rate is a compromise. Early in training a large rate makes fast progress; late in training SGD's noise keeps the parameters wandering in a band whose width grows with $\eta$, as the mini-batch program showed. A **schedule** changes $\eta$ with the step number $t$. Three are common, with a starting rate $\eta_0$ and $T$ steps in total:

- **Step decay** multiplies the rate by a factor $\gamma$ every $k$ steps: $\eta_t = \eta_0\,\gamma^{\lfloor t/k \rfloor}$.
- **Exponential decay** multiplies it by $\gamma$ at every step: $\eta_t = \eta_0\,\gamma^t$.
- **Cosine decay** (Loshchilov and Hutter, 2017) follows half a cosine from $\eta_0$ down to a floor $\eta_{\min}$: $\eta_t = \eta_{\min} + \tfrac{1}{2}(\eta_0 - \eta_{\min})\big(1 + \cos(\pi t/T)\big)$.

With $\eta_0 = 0.1$, $T = 100$, step decay halving every 25 steps, exponential decay with $\gamma = 0.97$ and a cosine down to 0, the three rates are, in the order step decay, exponential, cosine:

- at $t = 0$: 0.1, 0.1 and 0.1;
- at $t = 25$: 0.05, 0.0467 and 0.0854;
- at $t = 50$: 0.025, 0.0218 and 0.05;
- at $t = 75$: 0.0125, 0.0102 and 0.0146;
- at $t = 100$: 0.00625, 0.00476 and 0.

The cosine stays near $\eta_0$ for longer than the others, falls fastest in the middle and flattens out at the end, where small steps let the parameters settle.

**Warm-up** does the opposite at the start: it raises the rate from near zero to $\eta_0$ over the first few hundred or thousand steps, usually linearly. With $\eta_0 = 0.1$ and five warm-up steps the rates are 0.02, 0.04, 0.06, 0.08 and then 0.1. At the start the weights are random, the gradients are large and change direction quickly, and Adam's estimate $\hat{v}$ rests on only a few gradients, so full-size steps can throw the parameters into a bad region from which training never recovers. Warm-up lets the gradients settle and the averages fill in first. The original transformer was trained with 4000 warm-up steps, and warm-up is part of the linear scaling rule for large batches.

<Quiz id="q7" />

## Convexity, local minima, saddles and plateaus {#landscape}

Everything so far happened in bowls with a single bottom. Real losses are bumpier, and their shape decides what gradient descent can promise.

**Convexity.** A function is **convex** if the chord between any two points of its graph lies on or above the graph:

$$
\begin{aligned}
&L\big(\theta\mathbf{a} + (1 - \theta)\mathbf{b}\big)\\
&\quad\le \theta L(\mathbf{a}) + (1 - \theta)L(\mathbf{b})
\end{aligned}
$$

for all $\mathbf{a}$, $\mathbf{b}$ and $0 \le \theta \le 1$. For a twice-differentiable function this is the same as a [positive semidefinite Hessian](/linear-algebra-and-calculus-for-ml#hessian) everywhere. On a convex loss every local minimum is a global minimum: if some point $\mathbf{b}$ were lower than a local minimum $\mathbf{a}$, the chord from $\mathbf{a}$ to $\mathbf{b}$ would lie below $L(\mathbf{a})$ arbitrarily close to $\mathbf{a}$, so $\mathbf{a}$ would not be a local minimum. If a smooth convex loss has a minimum and its curvature is at most $\lambda_{\max}$ everywhere, gradient descent with $\eta < 2/\lambda_{\max}$ approaches the lowest value from any start. A convex loss need not have a minimum: on separable data the log loss keeps falling as the weights grow, as [the logistic regression chapter](/logistic-regression-and-linear-classifiers#separable) shows. The squared error of linear regression and the [log loss of logistic regression](/logistic-regression-and-linear-classifiers#log-loss) are convex.

**Local minima.** The one-parameter loss $L(w) = w^4 - 3w^2 + w$ is not convex. Its derivative $4w^3 - 6w + 1$ is zero at three points: a global minimum at $w \approx -1.30$ with loss $-3.51$, a local maximum at $w \approx 0.17$, and a **local minimum** at $w \approx 1.13$ with loss $-1.07$. The chord between the two minima passes far below the hump between them (Figure 4). Gradient descent with a small rate ends in the minimum of the basin it starts in: from $w = 0.5$ it slides to 1.13 and stays there, although a lower point exists.

![The curve L = w⁴ − 3w² + w for w from about −2 to 2. It has a deep valley on the left with the global minimum at w ≈ −1.30, loss −3.51, a small hump at w ≈ 0.17, and a shallower valley on the right with a local minimum at w ≈ 1.13, loss −1.07. A dashed chord joins the two minima and runs below the hump. An arrow shows a start at w = 0.5 sliding into the right-hand valley.](figures/landscape.svg)

*Figure 4. A non-convex loss. The chord between the two minima runs below the curve, and descent from w = 0.5 ends in the local minimum.*

In general, the loss of a network with a hidden layer of two or more units is not convex. Swapping two hidden units, with their weights, gives a different weight vector that computes the same function, so it has the same loss. If the loss were convex, the average of the two weight vectors would be at least as good, but the average makes the two units identical, which in general fits worse.

**Saddle points.** A point with zero gradient can also be a **saddle**, curving up in some directions and down in others. The loss $L(u, v) = \tfrac{1}{2}u^2 + \tfrac{1}{4}v^4 - \tfrac{1}{2}v^2$ has a saddle at the origin, with Hessian eigenvalues 1 and −1, and minima at $(0, \pm 1)$ with loss $-0.25$. Gradient descent started exactly on the line $v = 0$ never leaves it and converges to the saddle. Started at $(-2, 0.001)$ with $\eta = 0.1$, it first slides towards the saddle, where the gradient is small and the loss sits near 0; after 40 steps the loss is still −0.0006 and the gradient has length 0.054. Only then does the tiny $v$, which grows by the factor 1.1 per step near the saddle, carry it off to the minimum: by step 100 the loss is −0.25 to five decimals. Near a saddle, training looks as if it has stopped.

In high dimensions saddles are thought to be far more common than poor local minima. If the $d$ Hessian eigenvalues at a point of zero gradient were independently positive or negative with equal probability, all $d$ would be positive with probability $2^{-d}$, about 0.001 for $d = 10$. This coin-flip picture is a heuristic, but Dauphin and colleagues (2014) gave evidence that in large networks most points of zero gradient with high loss are saddles, and that the local minima found in practice have losses close to the best. Noise from mini-batches and the momentum of the optimisers help to move off saddles.

**Plateaus.** A **plateau** is a wide, nearly flat region where the gradient all but vanishes. On $L(u, v) = 1 - e^{-(u^2 + 2v^2)/2}$, a flat field around a pit, the gradient at $(3.6, 0.9)$ has length 0.00275, so plain gradient descent with $\eta = 1$ moves less than 0.003 per step. Adam's normalised steps move about $\eta$ even there, one reason adaptive methods are popular for networks whose losses have flat stretches.

<Quiz id="q8" />

> [!NOORAL] Practice in Nooral
> - [Six optimisers raced on the same surface](nooral:topic/opt-race) runs all six methods with their best rates; switch to the banana valley and the saddle and watch the ranking change.
> - [Learning-rate schedules](nooral:topic/opt-schedules) draws step, exponential and cosine decay and their paths; compare where each one settles.
> - [Local minima and their basins](nooral:topic/opt-local) starts descent from many points of a bumpy field; find which starts reach the deepest well.
> - [A loss that climbs](nooral:exercise/op-x-lr-choice) shows a training curve and asks what to change.

Nooral runs entirely in the browser and sends nothing anywhere.

## A last exercise: a bowl with condition number 2 {#exercise}

**Problem.** A loss near its minimum has the Hessian with entries 3 on the diagonal and 1 off it. Find the largest learning rate for which gradient descent converges, the best fixed rate and its factor per step, and how many steps that rate needs to shrink the error a millionfold. What effective rate does momentum with $\beta = 0.9$ reach on a stretch where the gradient is constant, if $\eta = 0.01$?

> [!SOLUTION] Show solution
>
> 1. The matrix has eigenvectors (1, 1) and (1, −1), with eigenvalues $3 + 1 = 4$ and $3 - 1 = 2$. So $\lambda_{\max} = 4$, $\lambda_{\min} = 2$ and $\kappa = 2$.
>
> 2. Gradient descent converges for
>
>    $$
>    \eta < \frac{2}{\lambda_{\max}} = \frac{2}{4} = 0.5 .
>    $$
>
> 3. The best fixed rate and its factor are
>
>    $$
>    \begin{aligned}
>    \eta^* &= \frac{2}{4 + 2} = \frac{1}{3},\\
>    \frac{\kappa - 1}{\kappa + 1} &= \frac{1}{3}.
>    \end{aligned}
>    $$
>
>    Check: $1 - \tfrac{1}{3} \times 2 = \tfrac{1}{3}$ and $1 - \tfrac{1}{3} \times 4 = -\tfrac{1}{3}$, the same size in both directions.
>
> 4. The error shrinks by 3 per step, so a millionfold reduction needs $3^t \ge 10^6$:
>
>    $$
>    t \ge \frac{\ln 10^6}{\ln 3} \approx 12.6,
>    $$
>
>    that is 13 steps.
>
> 5. On a constant gradient momentum's velocity tends to $\mathbf{g}/(1 - \beta)$, so the effective rate is
>
>    $$
>    \frac{\eta}{1 - \beta} = \frac{0.01}{0.1} = 0.1 .
>    $$

Logistic regression, in [the next chapter](/logistic-regression-and-linear-classifiers#gradient), has a convex loss with no closed-form minimum, and it is trained by gradient descent or by the Newton-type methods that build on it.
