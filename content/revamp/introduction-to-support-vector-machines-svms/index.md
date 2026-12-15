---
title: "Support Vector Machines: Margins, the Dual and the Kernel Trick"
slug: "introduction-to-support-vector-machines-svms"
date: "2025-01-03T10:40:45.737Z"
updated: "2026-12-14"
description: "A support vector machine separates two classes by the widest possible street. This chapter derives the margin, the hard and soft margin problems, the dual and its KKT conditions, the hinge loss and the kernel trick, then tunes C and gamma on real data and extends the idea to many classes, regression and novelty detection."
tags: [machine-learning, svm, support-vector-machines, kernel-trick, hinge-loss, lagrangian-dual, scikit-learn]
series: "Machine Learning with Python"
series_order: 17
teaches: [hyperplane, functional-geometric-margin, hard-margin-svm, soft-margin-slack-c, hinge-loss, lagrangian-dual, kkt-conditions, support-vectors, smo-idea, kernel-trick, mercer-kernels, linear-poly-rbf-sigmoid-kernels, rbf-gamma, feature-scaling-for-svm, multiclass-ovr-ovo, svr-epsilon-tube, one-class-svm, svm-scaling-limits, gridsearchcv]
mentions: [logistic-regression, log-loss-cross-entropy, decision-boundary, linear-separability, perceptron-algorithm, quadratic-forms-convexity, vectors-and-dot-product, norms-l1-l2, ridge-regression, bias-variance-decomposition, standard-minmax-robust-scaling, why-distance-models-need-scaling, sklearn-pipelines, kfold-cross-validation, nested-cv, confusion-matrix, hyperparameter-search-grid-random, stochastic-gradient-descent, anomaly-detection]
prerequisites: [logistic-regression-and-linear-classifiers, linear-algebra-and-calculus-for-ml, model-evaluation-and-validation, bias-variance-and-regularization]
merged_from: [introduction-to-support-vector-machines-svms]
---

When two classes can be separated by a straight line, they can usually be separated by many. [Logistic regression](/logistic-regression-and-linear-classifiers#decision-boundary) and [the perceptron](/logistic-regression-and-linear-classifiers#perceptron) each return one of them, and which one depends on the loss and on where the training started. A support vector machine (SVM) asks for a particular line: the one that leaves the widest empty street between the classes. That choice leads to a convex optimisation problem with a unique answer, to a solution that depends only on a few training points, the support vectors, and through the dual problem to the kernel trick, which lets the same method draw curved boundaries.

The maximum-margin idea goes back to Vladimir Vapnik's work in the Soviet Union, with Alexander Lerner in 1963 and with Alexey Chervonenkis in 1964. Bernhard Boser, Isabelle Guyon and Vapnik added kernels in 1992, and Corinna Cortes and Vapnik added the soft margin, which allows overlapping classes, in 1995. This is the SVM that libraries implement today.

**Prerequisites:** [logistic regression](/logistic-regression-and-linear-classifiers) for linear classifiers and the log loss, [linear algebra](/linear-algebra-and-calculus-for-ml) for dot products, norms and convex quadratic functions, [model evaluation](/model-evaluation-and-validation) for cross-validation and the confusion matrix, and [regularisation](/bias-variance-and-regularization) for the bias-variance trade-off.

## Hyperplanes and margins {#margin}

A linear classifier in $d$ dimensions computes $f(x) = w \cdot x + b$ and predicts $+1$ where $f(x) > 0$ and $-1$ where $f(x) < 0$. The labels are written $y_i \in \{-1, +1\}$ throughout this chapter, because the sign then does the bookkeeping. The set where $f(x) = 0$ is a **hyperplane**: a line in two dimensions, a plane in three, and a flat set of dimension $d - 1$ in general. The vector $w$ is perpendicular to it, and $b$ shifts it away from the origin.

The distance from a point $x_0$ to the hyperplane is

$$
\text{dist}(x_0) = \frac{|w \cdot x_0 + b|}{\|w\|}.
$$

To see why, walk from $x_0$ along the unit normal $w/\|w\|$ until $f$ reaches 0. Each unit step along that direction changes $f$ by $w \cdot w/\|w\| = \|w\|$, so $|f(x_0)|/\|w\|$ steps are needed. For example, with $w = (3, 4)$ and $b = -2$ the norm is $\|w\| = 5$. The point $(2, 1)$ has $f = 6 + 4 - 2 = 8$, so it lies $8/5 = 1.6$ from the line.

For a labelled point $(x_i, y_i)$, two margins are useful.

> [!DEFINITION] Functional and geometric margin
> The **functional margin** of $(x_i, y_i)$ is $\hat\gamma_i = y_i (w \cdot x_i + b)$. It is positive when the point is classified correctly. The **geometric margin** is $\gamma_i = \hat\gamma_i / \|w\|$, the signed distance from the point to the hyperplane. The margin of a whole training set is the smallest of these over its points.

Multiplying $w$ and $b$ by any $c > 0$ leaves the hyperplane where it is and leaves every geometric margin unchanged, but it multiplies every functional margin by $c$. The functional margin alone therefore means nothing, since it can be made as large as we like. SVMs use this freedom to fix the scale: $w$ and $b$ are chosen so that the closest points have functional margin exactly 1,

$$
\min_i \; y_i (w \cdot x_i + b) = 1.
$$

With this **canonical scaling** the closest points of each class lie on the two parallel hyperplanes $f(x) = +1$ and $f(x) = -1$. Their distance from the boundary is $1/\|w\|$ on each side, and the empty street between the two edges is $2/\|w\|$ wide. For the example above, $w = (3, 4)$ gives edges $1/5 = 0.2$ from the boundary and a street $2/5 = 0.4$ wide. Both numbers matter, so keep them apart: the margin is the distance to the nearest point, $1/\|w\|$, and $2/\|w\|$ is the full width of the street.

<Quiz id="q1" />

## The hard-margin SVM {#hard-margin}

If the classes can be separated, the SVM picks the hyperplane with the largest margin. Under canonical scaling the margin is $1/\|w\|$, so making it large means making $\|w\|$ small, and minimising $\tfrac12\|w\|^2$ does the same with a smoother function.

> [!DEFINITION] The hard-margin SVM (primal problem)
>
> $$
> \begin{aligned}
> \min_{w,\,b}\;\; & \tfrac12 \|w\|^2 \\
> \text{subject to}\;\; & y_i (w \cdot x_i + b) \ge 1, \\
> & \text{for } i = 1, \dots, n.
> \end{aligned}
> $$

The objective is a [convex quadratic](/linear-algebra-and-calculus-for-ml#hessian) and every constraint is linear in $(w, b)$, so this is a **convex quadratic program**. Any local minimum is the global minimum, and because $\tfrac12\|w\|^2$ is strictly convex in $w$, the optimal $w$ is unique. Logistic regression without a penalty has no finite optimum on separable data ([its weights grow without bound](/logistic-regression-and-linear-classifiers#separable)), and [the perceptron](/logistic-regression-and-linear-classifiers#perceptron) stops at whichever separating line it reaches first, so this uniqueness is a real difference.

A small example makes the geometry concrete. Three points of class $-1$ sit at $(1, 0)$, $(0, 1)$ and $(0, -1)$, and three of class $+1$ at $(3, 1)$, $(3, -1)$ and $(4, 0)$. The closest the two groups come is from $(1, 0)$ to the segment between $(3, 1)$ and $(3, -1)$, a distance of 2 along the first axis. The widest street is therefore the vertical band $1 \le x_1 \le 3$, with the boundary at $x_1 = 2$. Canonical scaling puts $f = -1$ at $x_1 = 1$ and $f = +1$ at $x_1 = 3$, so $w = (1, 0)$, $b = -2$, the margin is $1/\|w\| = 1$ and the street is 2 wide. scikit-learn's `SVC` solves the same problem. It has no hard-margin switch, so a very large `C` (the price of a violation, introduced [below](#soft-margin)) stands in for "no violations allowed".

```python title="margin.py"
import numpy as np
from sklearn.svm import SVC

X = np.array([[1, 0], [0, 1], [0, -1], [3, 1], [3, -1], [4, 0]])
y = np.array([-1, -1, -1, 1, 1, 1])
svm = SVC(kernel="linear", C=1e6, tol=1e-10).fit(X, y)  # huge C: no slack

w, b = svm.coef_[0].round(4) + 0.0, svm.intercept_[0]
print(f"w = ({w[0]:.4f}, {w[1]:.4f}), b = {b:.4f}")
print(f"street width 2/||w|| = {2 / np.linalg.norm(w):.4f}")
print("support vectors:", svm.support_vectors_.tolist())
print("alpha_i:", np.abs(svm.dual_coef_[0]).round(4).tolist())
print("y_i f(x_i):", (y * svm.decision_function(X)).round(4).tolist())
```

```text output-of="margin.py"
w = (1.0000, 0.0000), b = -2.0000
street width 2/||w|| = 2.0000
support vectors: [[1.0, 0.0], [3.0, 1.0], [3.0, -1.0]]
alpha_i: [0.5, 0.25, 0.25]
y_i f(x_i): [1.0, 2.0, 2.0, 1.0, 1.0, 2.0]
```

The last line lists $y_i f(x_i)$ for the six points in order. The three points with value 1 lie on the edges of the street and are the **support vectors**. The other three have value 2: they are farther away, and moving them a little (without crossing into the street) leaves the solution unchanged. The numbers called `alpha_i` come from the dual problem of the next section.

![Six points in the plane: blue squares at (1, 0), (0, 1) and (0, −1), orange circles at (3, 1), (3, −1) and (4, 0). A shaded vertical street runs from x1 = 1 to x1 = 3 with the solid boundary f = 0 in its middle and dashed edges f = −1 and f = +1. The weight vector w points to the right, across the street. The three points on the edges are ringed. Arrows below show that each edge is 1/‖w‖ from the boundary and the whole street is 2/‖w‖ wide.](figures/street.svg)

*Figure 1. The widest street for six points. Only the three ringed points on its edges hold it in place.*

Why prefer the widest street? A new point near a training point of its class is likely to fall on the correct side, and the wider the street, the farther a point can stray before it crosses the boundary. Nooral, which runs in your browser and sends nothing anywhere, shows this on 24 points: the widest street is 1.807 wide and rests on 3 support vectors. Deleting a point that is not a support vector changes nothing, while deleting the support vector with the largest multiplier lets the street turn and widen to 1.884.

<NooralReplay input="verify/nooral/max-margin.json" label="Replay the widest street in Nooral" />

> [!DEEPER] Going deeper
>
> Statistical learning theory makes the intuition precise. For hyperplanes that separate data lying in a ball of radius $R$ with margin at least $\rho$, the VC dimension, a measure of how many labellings the family can fit, is bounded by about $R^2/\rho^2$ however many features there are. A wide margin therefore limits the capacity of the classifier even in very high dimensions, which is part of why SVMs worked well on text, with tens of thousands of word features, long before deep learning.

## The Lagrangian dual and the KKT conditions {#dual}

The primal problem has $d + 1$ unknowns. Its dual has one unknown per training point, and it has two properties the primal lacks: it shows which points matter, and it uses the data only through dot products, which is what the kernel trick needs.

Attach a multiplier $\alpha_i \ge 0$ to each constraint $y_i(w \cdot x_i + b) - 1 \ge 0$ and form the **Lagrangian**

$$
\begin{aligned}
L(w, b, \alpha) &= \tfrac12\|w\|^2 \\
&\quad - \sum_{i=1}^{n} \alpha_i \big[\, y_i (w \cdot x_i + b) - 1 \,\big].
\end{aligned}
$$

For fixed $\alpha$, minimise over $w$ and $b$ by setting the derivatives to zero:

$$
\begin{aligned}
\frac{\partial L}{\partial w} = 0 &\;\Rightarrow\; w = \sum_{i} \alpha_i y_i x_i, \\
\frac{\partial L}{\partial b} = 0 &\;\Rightarrow\; \sum_{i} \alpha_i y_i = 0.
\end{aligned}
$$

Substituting both back, the term with $b$ vanishes and $\sum_i \alpha_i y_i\, w \cdot x_i = \|w\|^2$, so $L = \sum_i \alpha_i - \tfrac12 \|w\|^2$. Writing $\|w\|^2$ as a double sum gives the dual problem.

> [!DEFINITION] The SVM dual problem
>
> $$
> \begin{aligned}
> \max_{\alpha}\;\; & \sum_{i} \alpha_i \\
> & - \tfrac12 \sum_{i}\sum_{j} \alpha_i \alpha_j y_i y_j \, x_i \cdot x_j \\
> \text{subject to}\;\; & \alpha_i \ge 0, \quad \sum_i \alpha_i y_i = 0.
> \end{aligned}
> $$

Because the primal is convex with linear constraints, the two problems have the same optimal value (strong duality), and an optimal pair is characterised by the **Karush-Kuhn-Tucker (KKT) conditions**:

1. stationarity: $w = \sum_i \alpha_i y_i x_i$ and $\sum_i \alpha_i y_i = 0$;
2. primal feasibility: $y_i (w \cdot x_i + b) \ge 1$ for every $i$;
3. dual feasibility: $\alpha_i \ge 0$ for every $i$;
4. complementary slackness: $\alpha_i \big[\, y_i (w \cdot x_i + b) - 1 \,\big] = 0$ for every $i$.

Condition 4 is the important one. For each point, either $\alpha_i = 0$ or the point lies exactly on an edge of the street. Points strictly outside the street have $\alpha_i = 0$ and drop out of $w = \sum_i \alpha_i y_i x_i$. The points with $\alpha_i > 0$ are the support vectors, and they alone determine the classifier. Once $w$ is known, any support vector $x_s$ gives the offset, $b = y_s - w \cdot x_s$; solvers average over all of them for numerical stability.

For the six points, the support vectors are $s_1 = (1, 0)$ with $y = -1$ and $s_2 = (3, 1)$, $s_3 = (3, -1)$ with $y = +1$. By symmetry $\alpha_2 = \alpha_3 = a$, and $\sum_i \alpha_i y_i = 0$ gives $\alpha_1 = 2a$. Then $w = a(3, 1) + a(3, -1) - 2a(1, 0) = (4a, 0)$, and the two edge conditions read

$$
\begin{aligned}
f(s_2) &= 12a + b = 1, \\
f(s_1) &= 4a + b = -1.
\end{aligned}
$$

Subtracting gives $8a = 2$, so $a = 0.25$, $b = -2$, $w = (1, 0)$ and $\alpha = (0.5, 0.25, 0.25)$, which are the values the program printed. Two checks follow from the theory. First, $\sum_i \alpha_i = \|w\|^2$ holds for every hard-margin solution, because $\|w\|^2 = \sum_i \alpha_i y_i\, w \cdot x_i = \sum_i \alpha_i y_i (y_i - b) = \sum_i \alpha_i$; here both sides equal 1. Second, the dual objective is $\sum_i \alpha_i - \tfrac12\|w\|^2 = 0.5$, the same as the primal objective $\tfrac12\|w\|^2 = 0.5$.

Finally, predictions need only dot products with the support vectors:

$$
f(x) = \sum_{i \in \text{SV}} \alpha_i y_i \, x_i \cdot x + b.
$$

**Problem.** Two training points, $x_1 = (2, 2)$ with $y_1 = +1$ and $x_2 = (0, 0)$ with $y_2 = -1$. Find $\alpha$, $w$, $b$ and the width of the street.

> [!SOLUTION] Show solution
>
> 1. With only two points, both are support vectors, and $\alpha_1 y_1 + \alpha_2 y_2 = 0$ gives $\alpha_1 = \alpha_2 = a$.
> 2. Stationarity gives $w = a(2, 2) - a(0, 0) = (2a, 2a)$.
> 3. The edge conditions are $f(x_2) = b = -1$ and $f(x_1) = 8a + b = 1$, so $a = 0.25$:
>
>    $$
>    \begin{aligned}
>    w &= (0.5,\, 0.5), \quad b = -1, \\
>    \|w\| &= \sqrt{0.5} = 0.7071.
>    \end{aligned}
>    $$
>
> 4. The street is $2/\|w\| = 2.828$ wide, which is the distance $\sqrt{8}$ between the two points: with two points the boundary is their perpendicular bisector.
> 5. Check: $\alpha_1 + \alpha_2 = 0.5 = \|w\|^2$.

<Quiz id="q2" />

## The soft margin: slack and C {#soft-margin}

Real classes overlap, and then no empty street exists and the hard-margin problem has no solution. Even when a street exists, one mislabelled point can force it to be very narrow. The **soft margin** lets point $i$ fall short of its edge by a **slack** $\xi_i \ge 0$ and charges a price $C$ for each unit of slack.

> [!DEFINITION] The soft-margin SVM
>
> $$
> \begin{aligned}
> \min_{w,\,b,\,\xi}\;\; & \tfrac12 \|w\|^2 + C \sum_{i} \xi_i \\
> \text{subject to}\;\; & y_i (w \cdot x_i + b) \ge 1 - \xi_i, \\
> & \xi_i \ge 0.
> \end{aligned}
> $$

A point with $\xi_i = 0$ is on or outside its edge. With $0 < \xi_i \le 1$ it is inside the street but still on its own side, and with $\xi_i > 1$ it is on the wrong side of the boundary. Every training mistake therefore costs at least 1 unit of slack, so $\sum_i \xi_i$ is an upper bound on the number of training errors.

The dual is derived as before, with a second set of multipliers $\mu_i \ge 0$ for the constraints $\xi_i \ge 0$. Setting $\partial L/\partial \xi_i = 0$ gives $C - \alpha_i - \mu_i = 0$, and the slacks then cancel out of the Lagrangian. The dual is the hard-margin dual with one change: each multiplier is now capped, $0 \le \alpha_i \le C$. Complementary slackness sorts the points into three groups:

- $\alpha_i = 0$: the point is on or outside its edge, $y_i f(x_i) \ge 1$;
- $0 < \alpha_i < C$: the point is exactly on an edge, $y_i f(x_i) = 1$ (these give $b$);
- $\alpha_i = C$: the point is inside the street or misclassified, $y_i f(x_i) \le 1$.

Support vectors are the points of the last two groups. $C$ controls the trade-off. A small $C$ makes slack cheap, so the street is wide, many points sit inside it and nearly all of them are support vectors: a simpler, higher-bias model. A large $C$ pays almost any price to reduce slack, so the street narrows around the few points that remain, approaching the hard margin and the variance that comes with it. $C$ plays the role of $1/\lambda$ in [ridge regression](/bias-variance-and-regularization#ridge).

The program fits a linear SVM to 60 overlapping points for four values of $C$ and prints the street's width, the number of support vectors, how many of them sit at the cap $C$, the total slack, and both objective values.

```python title="soft_c.py"
import numpy as np
from sklearn.datasets import make_blobs
from sklearn.svm import SVC

X, y01 = make_blobs(n_samples=60, centers=[[0, 0], [2, 2]], cluster_std=1.0, random_state=0)
y = 2 * y01 - 1                                  # labels -1 and +1
for C in [0.01, 0.1, 1, 10]:
    svm = SVC(kernel="linear", C=C, tol=1e-10).fit(X, y)
    w, b = svm.coef_[0], svm.intercept_[0]
    xi = np.maximum(0, 1 - y * (X @ w + b))      # slack = hinge loss
    alpha = np.abs(svm.dual_coef_[0])
    primal = 0.5 * w @ w + C * xi.sum()
    dual = alpha.sum() - 0.5 * w @ w
    print(f"C={C:<6} width {2 / np.linalg.norm(w):.3f}  SVs {alpha.size:2d}  "
          f"alpha=C {np.isclose(alpha, C).sum():2d}  sum xi {xi.sum():6.2f}  "
          f"primal {primal:.4f}  dual {dual:.4f}")
```

```text output-of="soft_c.py"
C=0.01   width 4.068  SVs 46  alpha=C 44  sum xi  21.26  primal 0.3334  dual 0.3334
C=0.1    width 2.189  SVs 21  alpha=C 18  sum xi  11.49  primal 1.5668  dual 1.5668
C=1      width 1.509  SVs 13  alpha=C 12  sum xi  10.24  primal 11.1218  dual 11.1218
C=10     width 1.163  SVs 12  alpha=C  9  sum xi   9.72  primal 98.7078  dual 98.7078
```

As $C$ grows from 0.01 to 10, the street narrows from 4.068 to 1.163, the support vectors drop from 46 to 12, and the total slack falls from 21.26 to 9.72. Most support vectors sit at the cap, as expected for overlapping classes. In every row the primal and dual objectives agree, which is strong duality checked numerically. The Nooral replay sweeps $C$ on 40 points. At $C = 0.01$ the street is 5.541 wide and all 40 points are support vectors, at $C = 100$ it is 0.298 wide with 8, and at $C = 3$ it is 0.702 wide with $\sum_i \xi_i = 7.88$, 12 support vectors and a training accuracy of 92.5%. Training accuracy cannot choose $C$, because it rewards the narrow, high-variance end of the range; [cross-validation](#grid-search) can.

<NooralReplay input="verify/nooral/soft-c.json" label="Replay the sweep over C in Nooral" />

<Quiz id="q3" />

> [!DEEPER] Going deeper
>
> General-purpose quadratic programming solvers need the whole $n \times n$ matrix of dot products and become slow beyond a few thousand points. John Platt's **sequential minimal optimisation** (SMO, 1998) changes the fewest multipliers possible at each step. One multiplier cannot move alone, because $\sum_i \alpha_i y_i = 0$ ties it to the others, but two can: along the line that keeps the sum fixed, the dual objective is a one-variable quadratic whose maximum has a closed form, clipped to the box $0 \le \alpha_i \le C$. Each step picks a pair that violates the KKT conditions, and the solver stops when the largest violation, the gap, falls below a tolerance. LIBSVM, which scikit-learn's `SVC` calls, takes the worst violator as the first multiplier and chooses the second by a second-order rule, the one that promises the largest increase of the dual objective. In the replay below, 12 points with $C = 1$ need 7 steps; the dual objective ends at 2.2367 with 4 nonzero multipliers, and every other $\alpha_i$ is still exactly 0.
>
> <NooralReplay input="verify/nooral/smo.json" label="Replay the SMO steps in Nooral" />

## The hinge loss {#hinge}

At the optimum, each slack is as small as the constraints allow, $\xi_i = \max(0,\, 1 - y_i f(x_i))$. Substituting this removes the constraints:

$$
\min_{w,\,b}\;\; \tfrac12\|w\|^2 + C \sum_{i} \max\big(0,\; 1 - y_i f(x_i)\big).
$$

The function $\ell(m) = \max(0, 1 - m)$ of the margin $m = y f(x)$ is the **hinge loss**. Dividing the objective by $nC$ gives the familiar shape of a regularised average loss, $\tfrac1n \sum_i \ell(m_i) + \tfrac{\lambda}{2}\|w\|^2$ with $\lambda = 1/(nC)$. A linear SVM is logistic regression with an L2 penalty in which the [log loss](/logistic-regression-and-linear-classifiers#log-loss) has been replaced by the hinge loss.

For a worked example, take $f(x) = 2x_1 - x_2 - 1$ and four points:

| point | $y$ | $f(x)$ | $m$ | hinge |
|---|---|---|---|---|
| $(2, 1)$ | $+1$ | 2 | 2 | 0 |
| $(1, 0.5)$ | $+1$ | 0.5 | 0.5 | 0.5 |
| $(0, 0)$ | $-1$ | $-1$ | 1 | 0 |
| $(1, 0)$ | $-1$ | 1 | $-1$ | 2 |

The first point is beyond its edge and costs nothing; the third is exactly on its edge and also costs nothing; the second is inside the street and costs 0.5; the fourth is on the wrong side and costs 2. The total hinge loss is 2.5, and with $\|w\|^2 = 5$ and $C = 1$ the soft-margin objective is $2.5 + 2.5 = 5$.

![A plot of loss against the margin m = y·f(x) from −2 to 3. The zero-one loss is a step: 1 for negative margins, 0 otherwise. The hinge loss is a straight line from 3 at m = −2 down to 0 at m = 1 and stays at 0 after that. The log loss in base 2 is a smooth curve through 1 at m = 0 that approaches 0 but never reaches it.](figures/hinge.svg)

*Figure 2. The hinge loss and the log loss as convex stand-ins for the zero-one loss.*

Both the hinge loss and the log loss $\log_2(1 + e^{-m})$ are convex upper bounds on the zero-one loss, which counts mistakes but cannot be optimised directly. They differ in two ways that matter.

- The hinge loss is exactly 0 for $m \ge 1$. Points beyond their edge exert no pull on the solution, which is why the solution is sparse in the training points. Under the log loss every point contributes a little, however well it is classified.
- The log loss is the negative log-likelihood of a probability model, so logistic regression outputs probabilities. An SVM outputs a score $f(x)$ with no probabilistic meaning. scikit-learn's `SVC(probability=True)` fits a sigmoid to the scores ([Platt scaling](/model-evaluation-and-validation#calibration)) using an internal five-fold cross-validation, which makes training several times slower, and its probabilities can occasionally disagree with `predict`. This is also the only part of `SVC` that uses `random_state`: without `probability=True`, setting it changes nothing, and the fit is deterministic anyway.

The hinge loss has a kink at $m = 1$, where it has no derivative. Gradient methods use a subgradient there, and `SGDClassifier(loss="hinge")` trains a linear SVM this way with [stochastic gradient descent](/gradient-descent-and-optimizers#sgd). `LinearSVC` by default uses the squared hinge loss, $\max(0, 1 - m)^2$, which is differentiable.

<Quiz id="q4" />

> [!NOORAL] Practice in Nooral
> - [Which line would you trust?](nooral:lesson/sv-street) builds the widest street step by step and deletes points to see which ones matter.
> - [The soft margin and the price C](nooral:lesson/sv-soft) moves C and watches the street and the slacks change.
> - [The hinge loss of four points](nooral:exercise/sv-x-hinge-table) asks for each margin and its hinge loss and checks the table.
> - [How wide is the street?](nooral:exercise/sv-x-width) gives a learned f and asks for the width.

## The kernel trick {#kernel-trick}

Some classes cannot be separated by any hyperplane. Take an orange disc surrounded by a blue ring: every straight line leaves blue points on both sides. Now give each point $x = (x_1, x_2)$ a third coordinate, its squared distance from the centre,

$$
\phi(x) = (x_1,\; x_2,\; x_1^2 + x_2^2).
$$

The disc stays low and the ring rises, as on the inside of a bowl, and a flat plane between the two heights separates them. Where the plane meets the bowl, back in two dimensions, it draws a circle. Figure 3 shows the same idea one dimension lower.

![Top: points on a single axis, orange at −0.5, 0 and 0.5 between blue points at −2, −1.5, 1.5 and 2, so no single threshold separates them. Bottom: each point x is lifted to (x, x²) on a parabola. The orange points stay near the bottom, the blue ones are high, and a dashed horizontal line z = 1.25 separates them. Dashed marks on the top axis at −1.118 and 1.118, where the line meets the parabola, are the two thresholds the cut gives back on the line.](figures/lift.svg)

*Figure 3. A lift that turns two thresholds on a line into one flat cut on a parabola.*

The SVM could be trained on the lifted points, but the dual shows that it never needs them. The data enter the dual and the prediction only through dot products, so it is enough to know $K(x, x') = \phi(x) \cdot \phi(x')$, which here is

$$
K(x, x') = x \cdot x' + \|x\|^2 \, \|x'\|^2.
$$

A **kernel** is a function $K$ that equals a dot product $\phi(x) \cdot \phi(x')$ in some feature space. The kernel trick replaces every $x_i \cdot x_j$ in the dual by $K(x_i, x_j)$, and the classifier becomes

$$
f(x) = \sum_{i \in \text{SV}} \alpha_i y_i \, K(x_i, x) + b.
$$

In the Nooral replay, 60 points of a disc inside a ring defeat a straight line: a linear SVM fitted to the raw points gets only 53% of them right, and no line can get much more than two thirds. After the lift a linear SVM separates all of them with a plane resting on 4 support vectors. For two of the points, $x = (-0.738, -0.6044)$ and $x' = (0.1559, -0.4459)$, lifting and multiplying gives the same number as the kernel formula:

$$
\begin{aligned}
x \cdot x' &= 0.154448, \\
\|x\|^2 \|x'\|^2 &= 0.909943 \times 0.223132 \\
&= 0.203037, \\
K(x, x') &= 0.154448 + 0.203037 \\
&= 0.357485.
\end{aligned}
$$

<NooralReplay input="verify/nooral/kernel-lift.json" label="Replay the lift into 3-D in Nooral" />

The saving is small for a three-dimensional lift and enormous for large ones. The polynomial kernel $K(x, z) = (x \cdot z + 1)^2$ in two dimensions corresponds to six features,

$$
\phi(x) = \big(1,\; \sqrt2\, x_1,\; \sqrt2\, x_2,\; x_1^2,\; x_2^2,\; \sqrt2\, x_1 x_2\big),
$$

as expanding the square shows. For $x = (1, 2)$ and $z = (3, -1)$, $x \cdot z = 1$ and $K = (1 + 1)^2 = 4$. The degree-$p$ kernel in $d$ dimensions corresponds to all $\binom{d+p}{p}$ monomials of degree at most $p$: with 30 features and $p = 3$ that is 5456 features, while the kernel needs one dot product of length 30.

Not every function of two points is a kernel. **Mercer's condition** characterises the ones that are: $K$ is a dot product in some feature space exactly when it is symmetric and, for every finite set of points, the matrix $G_{ij} = K(x_i, x_j)$ (the Gram matrix) is [positive semidefinite](/linear-algebra-and-calculus-for-ml#eigen), meaning all its eigenvalues are $\ge 0$. It is also what keeps the dual a concave maximisation, in which every local maximum is a global one. The common kernels, in scikit-learn's parameterisation, are:

| kernel | $K(x, z)$ | parameters |
|---|---|---|
| linear | $x \cdot z$ | none |
| polynomial | $(\gamma\, x \cdot z + r)^p$ | `gamma`, `coef0` $= r$, `degree` $= p$ |
| RBF (Gaussian) | $\exp(-\gamma \|x - z\|^2)$ | `gamma` |
| sigmoid | $\tanh(\gamma\, x \cdot z + r)$ | `gamma`, `coef0` |

The linear and RBF kernels ($\gamma > 0$) always satisfy Mercer's condition, and the polynomial kernel does when $\gamma > 0$ and $r \ge 0$ (scikit-learn's default $r$ is 0). The sigmoid kernel, borrowed from neural networks, does not for many values of $\gamma$ and $r$; the dual is then no longer concave, and the solver can stop at a poor answer. A short NumPy program checks both claims. For $x = (1, 2)$ and $z = (3, -1)$ the six features give $\phi(x) \cdot \phi(z) = 4$, the kernel's value. On 8 random points the smallest eigenvalue of the Gram matrix is 0.0499 for the cubic kernel $(x \cdot z + 1)^3$ and 0.0136 for the RBF kernel with $\gamma = 0.5$, but $-1.2320$ for the sigmoid kernel with $\gamma = 2$ and $r = 1$.

<details><summary>Full program: the six features and three Gram matrices</summary>

```python title="kernels.py"
import numpy as np

def phi(v):  # the six features behind (x.z + 1)^2 in two dimensions
    a, b = v
    r = np.sqrt(2)
    return np.array([1, r * a, r * b, a * a, b * b, r * a * b])

x, z = np.array([1.0, 2.0]), np.array([3.0, -1.0])
print(f"phi(x).phi(z) = {phi(x) @ phi(z):.4f}, (x.z + 1)^2 = {(x @ z + 1) ** 2:.4f}")

P = np.random.default_rng(0).normal(size=(8, 2))    # 8 random points
D2 = ((P[:, None, :] - P[None, :, :]) ** 2).sum(axis=2)
grams = {"poly": (P @ P.T + 1) ** 3, "rbf": np.exp(-0.5 * D2),
         "sigmoid": np.tanh(2 * P @ P.T + 1)}
for name, G in grams.items():
    print(f"{name:8s} smallest eigenvalue {np.linalg.eigvalsh(G).min():8.4f}")
```

```text output-of="kernels.py"
phi(x).phi(z) = 4.0000, (x.z + 1)^2 = 4.0000
poly     smallest eigenvalue   0.0499
rbf      smallest eigenvalue   0.0136
sigmoid  smallest eigenvalue  -1.2320
```

</details>

A negative eigenvalue means that some combination of the points would have a negative squared length in the supposed feature space, so the sigmoid kernel with these parameters is not a dot product at all.

<Quiz id="q5" />

> [!DEEPER] Going deeper
>
> Kernels can be built from kernels. If $K_1$ and $K_2$ are kernels and $c > 0$, then $cK_1$, $K_1 + K_2$, $K_1 K_2$ and $\exp(K_1)$ are kernels too, because each operation keeps every Gram matrix positive semidefinite (the product by the Schur product theorem). The RBF kernel follows: $\exp(-\gamma\|x - z\|^2) = e^{-\gamma\|x\|^2} \, e^{-\gamma\|z\|^2} \, e^{2\gamma\, x \cdot z}$, and expanding the last factor as a power series shows that its feature space contains monomials of every degree. The RBF kernel is therefore a dot product in an infinite-dimensional space, which no explicit lift could compute.

## The RBF kernel and gamma {#rbf}

The radial basis function (RBF) kernel $K(x, z) = \exp(-\gamma\|x - z\|^2)$ is the usual default. It equals 1 when the two points coincide and falls towards 0 as they move apart. At distance 1, $\gamma = 0.5$ gives $e^{-0.5} = 0.6065$, $\gamma = 2$ gives $e^{-2} = 0.1353$, and $\gamma = 10$ gives $e^{-10} = 0.0000454$. The kernel's reach is about $1/\sqrt{\gamma}$.

![Three curves of the RBF kernel value against the distance between two points, from 0 to 3. All start at 1 at distance 0. The curve for gamma = 0.5 falls slowly and is still about 0.6 at distance 1; the curve for gamma = 2 is about 0.14 there; the curve for gamma = 10 has dropped to almost 0 by distance 1.](figures/rbf.svg)

*Figure 4. The RBF kernel against distance. A larger γ makes each support vector's influence more local.*

With this kernel the decision function $f(x) = \sum_i \alpha_i y_i \exp(-\gamma\|x_i - x\|^2) + b$ is a sum of bumps centred on the support vectors. A small $\gamma$ gives wide, overlapping bumps and a smooth, almost linear boundary. A large $\gamma$ gives narrow bumps that can wrap each training point separately: the training accuracy climbs to 100% while new points, far from every bump, are classified poorly. $\gamma$ and $C$ both move the model along the [bias-variance trade-off](/bias-variance-and-regularization#decomposition) and are tuned together. scikit-learn's default, `gamma="scale"`, sets $\gamma = 1/(d \cdot \operatorname{Var}(X))$ from the number of features and the variance of all the entries of $X$.

The program fits a linear SVM and RBF SVMs with five values of $\gamma$ to 300 points of two noisy concentric circles, 70% for training and 30% for testing.

```python title="circles.py"
from sklearn.datasets import make_circles
from sklearn.model_selection import train_test_split
from sklearn.svm import SVC

X, y = make_circles(n_samples=300, noise=0.15, factor=0.4, random_state=0)
X_tr, X_te, y_tr, y_te = train_test_split(X, y, test_size=0.3, stratify=y, random_state=0)

models = [("linear", SVC(kernel="linear"))]
models += [(f"rbf gamma={g}", SVC(kernel="rbf", gamma=g)) for g in [0.1, 1, 10, 100, 1000]]
for name, svm in models:
    svm.fit(X_tr, y_tr)
    print(f"{name:16s} train {svm.score(X_tr, y_tr):.3f}  test {svm.score(X_te, y_te):.3f}  "
          f"SVs {svm.n_support_.sum()}")
```

```text output-of="circles.py"
linear           train 0.590  test 0.511  SVs 208
rbf gamma=0.1    train 0.890  test 0.889  SVs 204
rbf gamma=1      train 0.971  test 0.967  SVs 57
rbf gamma=10     train 0.990  test 0.944  SVs 69
rbf gamma=100    train 1.000  test 0.933  SVs 183
rbf gamma=1000   train 1.000  test 0.744  SVs 206
```

The linear SVM is close to guessing, with a test accuracy of 0.511. The RBF kernel with $\gamma = 1$ reaches 0.967 on the test points with only 57 support vectors. Beyond that, the training accuracy keeps rising to 1.000 while the test accuracy falls to 0.744 at $\gamma = 1000$, and almost every training point becomes a support vector. A support vector count close to the number of training rows (here 210) means that the model is either too rigid, as for the linear SVM and $\gamma = 0.1$, where most points sit inside a wide street, or too local, as at $\gamma = 1000$, where every point needs its own bump. The gap between training and test accuracy tells the two apart.

<Quiz id="q6" />

> [!NOORAL] Practice in Nooral
> - [A straight cut in a higher space](nooral:lesson/sv-lift) lifts the ring onto the bowl and finds the plane.
> - [The polynomial kernel](nooral:lesson/sv-poly) expands a polynomial kernel and compares the two computations.
> - [The RBF kernel and γ](nooral:lesson/sv-rbf) moves γ and watches the boundary go from smooth to wrapped round single points.

## Scaling the features {#scaling}

The RBF kernel compares points by Euclidean distance, so a feature measured in large units dominates the distance and the others hardly count, exactly as it did for [k-nearest neighbours](/k-nearest-neighbours#scaling). The same holds for the polynomial kernel and even for the linear SVM, whose penalty $\|w\|^2$ treats every coordinate alike; [Data Preprocessing II](/ml-feature-engineering-and-encoding#which-models) lists both reasons. The Breast Cancer Wisconsin data in scikit-learn show the problem. Each of its 569 tumours is described by 30 measurements; the mean area ranges from 143.5 to 2501, while the mean smoothness ranges from 0.0526 to 0.1634. The program fits an RBF SVM with default settings to raw and to standardised features, training on 75% of the rows and testing on the rest.

<details><summary>Full program: an RBF SVM with and without scaling</summary>

```python title="scaling.py"
from sklearn.datasets import load_breast_cancer
from sklearn.model_selection import train_test_split
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import StandardScaler
from sklearn.svm import SVC

data = load_breast_cancer()
X, y = data.data, data.target
for j in [3, 4]:
    print(f"{data.feature_names[j]:16s} from {X[:, j].min():8.4f} to {X[:, j].max():8.4f}")
X_tr, X_te, y_tr, y_te = train_test_split(X, y, test_size=0.25, stratify=y, random_state=0)

raw = SVC(kernel="rbf").fit(X_tr, y_tr)
scaled = make_pipeline(StandardScaler(), SVC(kernel="rbf")).fit(X_tr, y_tr)
for name, m in [("raw", raw), ("scaled", scaled)]:
    print(f"{name:6s} train {m.score(X_tr, y_tr):.4f}  test {m.score(X_te, y_te):.4f}")
print("support vectors raw", raw.n_support_.sum(), " scaled", scaled[-1].n_support_.sum())
```

```text output-of="scaling.py"
mean area        from 143.5000 to 2501.0000
mean smoothness  from   0.0526 to   0.1634
raw    train 0.9225  test 0.9161
scaled train 0.9930  test 0.9580
support vectors raw 113  scaled 104
```

</details>

On raw features the kernel is essentially a function of the few columns measured in large units, such as the areas, and the test accuracy is 0.9161. Standardising each feature to mean 0 and standard deviation 1 raises it to 0.9580 and the training accuracy from 0.9225 to 0.9930, with 104 support vectors instead of 113. The scaler sits inside a pipeline so that its means and standard deviations come from the training rows only; [scaling the whole data set first](/ml-pipelines-leakage-and-imbalance#fit-on-train) lets the test rows leak into the model.

## Choosing C and gamma by grid search {#grid-search}

$C$ and $\gamma$ interact, so they are searched together, on a logarithmic grid because their useful values span several powers of ten, as $\lambda$'s did in [the regularisation chapter](/bias-variance-and-regularization#search). `GridSearchCV` fits the pipeline for every pair on every [cross-validation fold](/model-evaluation-and-validation#cross-validation) of the training rows, keeps the pair with the best mean score, and refits it on all the training rows. Because the scaler is part of the pipeline, it is refitted on each fold's training part as well.

```python title="grid.py"
from sklearn.datasets import load_breast_cancer
from sklearn.metrics import confusion_matrix
from sklearn.model_selection import GridSearchCV, train_test_split
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import StandardScaler
from sklearn.svm import SVC

X, y = load_breast_cancer(return_X_y=True)
X_tr, X_te, y_tr, y_te = train_test_split(X, y, test_size=0.25, stratify=y, random_state=0)

pipe = make_pipeline(StandardScaler(), SVC(kernel="rbf"))
grid = {"svc__C": [0.1, 1, 10, 100], "svc__gamma": [0.001, 0.01, 0.1, 1]}
search = GridSearchCV(pipe, grid, cv=5).fit(X_tr, y_tr)

print("best:", search.best_params_)
print(f"best mean CV accuracy {search.best_score_:.4f}")
print(f"test accuracy {search.score(X_te, y_te):.4f}")
print(confusion_matrix(y_te, search.predict(X_te)))
scores = search.cv_results_["mean_test_score"].reshape(4, 4)
print("rows C, columns gamma:\n", scores.round(3))
```

```text output-of="grid.py"
best: {'svc__C': 100, 'svc__gamma': 0.001}
best mean CV accuracy 0.9883
test accuracy 0.9580
[[48  5]
 [ 1 89]]
rows C, columns gamma:
 [[0.709 0.941 0.946 0.627]
 [0.944 0.967 0.97  0.627]
 [0.974 0.981 0.967 0.629]
 [0.988 0.967 0.967 0.629]]
```

Three things in this output are worth reading closely.

- The table runs along a ridge. A small $\gamma$ (a smooth boundary) needs a large $C$, and the best cells lie on the diagonal from $(C, \gamma) = (100, 0.001)$ towards $(1, 0.1)$. Every entry in the $\gamma = 1$ column is about 0.63: in 30 standardised dimensions every point is far from every other, the kernel is almost 0 off the diagonal, and the model does little better than always answering "benign", which is right for 357 of the 569 tumours, a share of 0.627.
- The best mean cross-validated accuracy, 0.9883, is the largest of 16 noisy estimates and therefore optimistic. The test accuracy of the refitted model is 0.9580, no better than the default settings gave. An honest estimate of the whole tuning procedure needs [nested cross-validation](/model-evaluation-and-validation#model-selection).
- In scikit-learn's copy of the data, class 0 is malignant, so the first row of the confusion matrix counts malignant tumours: 48 are found and 5 are called benign. Those 5 are the costly errors; `class_weight` raises the price of slack for one class when misses of that class matter more, as [class weights](/ml-pipelines-leakage-and-imbalance#imbalance) do for any model.

Nothing here depends on a random seed except the split. `GridSearchCV` with `cv=5` uses stratified folds without shuffling, and the SVM itself is deterministic.

<Quiz id="q7" />

## More than two classes {#multiclass}

An SVM separates two classes. Two standard constructions handle $k$ classes.

- **One-vs-rest (OvR)** trains $k$ machines, each separating one class from all the others, and predicts the class whose machine gives the largest score. Each machine sees all $n$ rows, and the scores of different machines are not calibrated against each other.
- **One-vs-one (OvO)** trains a machine for every pair of classes, $k(k-1)/2$ in all, and predicts by a vote. Each machine sees only the rows of its two classes, about $2n/k$ of them. Because kernel SVM training grows faster than linearly in the number of rows, many small problems are often cheaper than $k$ large ones.

scikit-learn's `SVC` always trains one-vs-one; its default `decision_function_shape="ovr"` only reshapes the votes into one column per class. `LinearSVC` uses one-vs-rest. On scikit-learn's 8 × 8 digit images, with $k = 10$ classes, the one-vs-one RBF model has $10 \cdot 9/2 = 45$ machines and classifies 0.9867 of the test digits correctly, and a one-vs-rest model built from 10 RBF machines scores 0.9822.

<details><summary>Full program: one-vs-one and one-vs-rest on the digits</summary>

```python title="multiclass.py"
from sklearn.datasets import load_digits
from sklearn.model_selection import train_test_split
from sklearn.multiclass import OneVsRestClassifier
from sklearn.svm import SVC

X, y = load_digits(return_X_y=True)
X_tr, X_te, y_tr, y_te = train_test_split(X, y, test_size=0.25, stratify=y, random_state=0)

ovo = SVC(kernel="rbf", decision_function_shape="ovo").fit(X_tr, y_tr)
print("one-vs-one decision values per row:", ovo.decision_function(X_te).shape[1])
print(f"one-vs-one test accuracy {ovo.score(X_te, y_te):.4f}")

ovr = OneVsRestClassifier(SVC(kernel="rbf")).fit(X_tr, y_tr)
print("one-vs-rest machines:", len(ovr.estimators_))
print(f"one-vs-rest test accuracy {ovr.score(X_te, y_te):.4f}")
```

```text output-of="multiclass.py"
one-vs-one decision values per row: 45
one-vs-one test accuracy 0.9867
one-vs-rest machines: 10
one-vs-rest test accuracy 0.9822
```

</details>


<Quiz id="q8" />

## Regression and novelty detection {#svr-one-class}

The margin idea carries over to two other tasks.

**Support vector regression (SVR)** fits a function $f(x) = w \cdot x + b$ (or its kernel form) and ignores errors smaller than $\varepsilon$. Its loss, $\max(0, |t - f(x)| - \varepsilon)$, is zero inside a **tube** of half-width $\varepsilon$ around $f$, and the problem is

$$
\begin{aligned}
\min_{w,\,b,\,\xi,\,\xi^*}\;\; & \tfrac12\|w\|^2 + C \sum_i (\xi_i + \xi_i^*) \\
\text{subject to}\;\; & t_i - f(x_i) \le \varepsilon + \xi_i, \\
& f(x_i) - t_i \le \varepsilon + \xi_i^*, \quad \xi_i, \xi_i^* \ge 0.
\end{aligned}
$$

Points strictly inside the tube have zero multipliers, so the support vectors are the points on or outside it. A wider tube gives fewer support vectors and a flatter function.

The **one-class SVM** learns a border round normal data and flags points outside it, with no labels at all; the [anomaly-detection section](/pca-and-dimensionality-reduction#anomalies) of the PCA chapter sets it beside other detectors. In the feature space of an RBF kernel it separates the data from the origin with the largest margin. Its parameter $\nu \in (0, 1]$ is an upper bound on the fraction of training points left outside the border and a lower bound on the fraction that are support vectors. The program below fits SVRs with four tube widths to 80 noisy points of a sine curve and a one-class SVM with $\nu = 0.05$ to 200 points from a standard normal distribution.

<details><summary>Full program: SVR tubes and a one-class border</summary>

```python title="beyond.py"
import numpy as np
from sklearn.svm import SVR, OneClassSVM

rng = np.random.default_rng(0)
x = np.sort(rng.uniform(0, 6, 80)).reshape(-1, 1)
t = np.sin(x[:, 0]) + rng.normal(0, 0.1, 80)
for eps in [0.05, 0.1, 0.2, 0.4]:
    svr = SVR(kernel="rbf", C=10, epsilon=eps, tol=1e-8).fit(x, t)
    outside = np.sum(np.abs(t - svr.predict(x)) > eps + 1e-6)
    print(f"epsilon {eps:4}: {svr.support_.size:2d} support vectors, {outside:2d} outside the tube")

normal = rng.normal(0, 1, size=(200, 2))
oc = OneClassSVM(kernel="rbf", gamma=0.5, nu=0.05).fit(normal)
fresh = rng.normal(0, 1, size=(1000, 2))
print(f"one-class: {oc.support_.size} support vectors of 200")
print(f"new normal points flagged: {np.mean(oc.predict(fresh) == -1):.3f}")
print("(0, 0) and (4, 4):", oc.predict([[0, 0], [4, 4]]).tolist())
```

```text output-of="beyond.py"
epsilon 0.05: 49 support vectors, 41 outside the tube
epsilon  0.1: 29 support vectors, 21 outside the tube
epsilon  0.2:  5 support vectors,  0 outside the tube
epsilon  0.4:  3 support vectors,  0 outside the tube
one-class: 26 support vectors of 200
new normal points flagged: 0.093
(0, 0) and (4, 4): [1, -1]
```

</details>

The 80 targets are a sine curve plus noise with standard deviation 0.1. With $\varepsilon = 0.05$, narrower than the noise, 49 points are support vectors; with $\varepsilon = 0.2$ the tube holds every point and only 5 support vectors remain on its edges. The one-class SVM keeps 26 of its 200 training points as support vectors, at least the 5% that $\nu$ requires. It flags 0.093 of fresh points from the same distribution, more than $\nu$, because $\nu$ bounds the fraction outside on the training points and the border is fitted to them. The point $(4, 4)$, far out in the tail, is flagged as $-1$.

> [!NOORAL] Practice in Nooral
> - [Many classes from two-class machines](nooral:lesson/sv-multi) compares one-vs-rest and one-vs-one on the same points.
> - [Support vector regression and its ε-tube](nooral:lesson/sv-svr) widens the tube and counts the support vectors.
> - [The one-class SVM: a border round normal data](nooral:lesson/sv-oneclass) moves ν and watches the border shrink.

## Where SVMs stop scaling {#limits}

A kernel SVM is a good choice for small and medium data sets, especially with many features, as in text classification. Its costs grow quickly with the number of rows $n$.

- **Memory.** The Gram matrix has $n^2$ entries. For $n = 100{,}000$ that is $10^{10}$ numbers, 80 GB in double precision, so solvers keep only a cache of rows and recompute the rest.
- **Training time.** SMO-type solvers take between about $n^2$ and $n^3$ operations in practice, depending on $C$, the kernel and how many points end up as support vectors. scikit-learn's documentation warns that `SVC`'s fit time grows at least quadratically and suggests other estimators beyond a few tens of thousands of rows.
- **Prediction time.** Each prediction evaluates the kernel against every support vector, so a model with many support vectors is slow to use as well as to train.

For large $n$ the usual replacements keep the hinge loss and drop the kernel: `LinearSVC` and `SGDClassifier(loss="hinge")` train in time roughly linear in $n$, and a kernel can be approximated by explicit random features (`RBFSampler`, `Nystroem`) followed by a linear SVM. The other limits are practical. An SVM gives scores instead of probabilities, needs scaled features, and with a non-linear kernel offers no coefficients to inspect.

**Problem.** A data set has 40,000 rows. How much memory would the full Gram matrix take in double precision, and how much more training time than for 10,000 rows should you expect if the time grows as $n^2$?

> [!SOLUTION] Show solution
>
> 1. The matrix has 40,000 × 40,000 = $1.6 \times 10^{9}$ entries of 8 bytes each:
>
>    $$
>    \begin{aligned}
>    1.6 \times 10^{9} \times 8 &= 1.28 \times 10^{10} \text{ bytes} \\
>    &= 12.8 \text{ GB}.
>    \end{aligned}
>    $$
>
> 2. Four times the rows gives $4^2 = 16$ times the training time under quadratic growth, and up to $4^3 = 64$ times under cubic growth.

Decision trees, the subject of [the next chapter](/from-branches-to-forests-decision-trees-and-random-forests-in-python), take the opposite approach: they split one feature at a time, so they need no scaling and no kernel, and they scale to large data sets with little effort.
