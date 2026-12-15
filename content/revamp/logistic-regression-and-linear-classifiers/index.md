---
title: "Logistic Regression, Softmax and the Perceptron"
slug: "logistic-regression-and-linear-classifiers"
date: "2026-12-14"
updated: "2026-12-14"
description: "Linear classifiers from the ground up: the sigmoid and log-odds, the log loss as maximum likelihood and its gradient, the straight decision boundary, what separable data does to the weights, softmax regression for many classes, and the perceptron with its convergence theorem."
tags: [machine-learning, logistic-regression, softmax, perceptron, classification, log-loss, gradient-descent, scikit-learn]
series: "Machine Learning with Python"
series_order: 12
teaches: [sigmoid-function, logistic-regression, log-odds, log-loss-cross-entropy, logistic-mle-derivation, logistic-gradient, decision-boundary, softmax, softmax-regression, softmax-shift-invariance, perceptron-algorithm, perceptron-convergence-idea, linear-separability, class-probabilities-vs-labels]
mentions: [simple-linear-regression, least-squares-derivation, bernoulli-binomial, maximum-likelihood-estimation, cross-entropy, entropy, chain-rule-multivariate, numerical-gradient-check, gradient-descent-update, quadratic-forms-convexity, ridge-regression, polynomial-and-interaction-features, threshold-choice, roc-curve, hard-margin-svm, hinge-loss, artificial-neuron, multiclass-ovr-ovo, standard-minmax-robust-scaling]
prerequisites: [introduction-to-linear-and-logistic-regression-in-python, probability-and-statistics-for-ml, linear-algebra-and-calculus-for-ml, gradient-descent-and-optimizers]
merged_from: []
---

Linear regression predicts a number. Many questions ask for a class instead: is this email spam, will this student pass, is this tumour benign. A useful classifier also says how sure it is, because a probability of 0.51 and a probability of 0.99 call for different actions. This chapter builds the three standard linear classifiers. Logistic regression turns a linear score into a probability with the sigmoid function and is fitted by maximum likelihood. Softmax regression extends it to any number of classes. The perceptron, the oldest of the three, learns a separating line from its mistakes alone. All three decide with a straight line (a plane or hyperplane when there are more features), and the chapter shows where that line comes from, how each method finds it, and what happens when the classes can be separated perfectly or overlap.

**Prerequisites:** [linear regression](/introduction-to-linear-and-logistic-regression-in-python) for the linear score and least squares, [maximum likelihood and cross-entropy](/probability-and-statistics-for-ml#mle) from the probability chapter, the chain rule and the numerical gradient check from [linear algebra and calculus](/linear-algebra-and-calculus-for-ml#gradient-check), and the update rule of [gradient descent](/gradient-descent-and-optimizers#surface). The notation is the series' own: row $i$ of the data is an example $\mathbf{x}_i$ with $d$ features, its label is $y_i \in \{0, 1\}$, and the model's score is $z = \mathbf{w} \cdot \mathbf{x} + b$.

## Why least squares fails for classes {#why-not-least-squares}

Labels 0 and 1 are numbers, so one could fit a line to them by least squares and call a prediction above 0.5 class 1. Take six students who studied 1, 2, 3, 4, 5 and 6 hours. The first three failed ($y = 0$) and the last three passed ($y = 1$). Least squares gives

$$
\hat{y} = \tfrac{9}{35}x - 0.4 \approx 0.257x - 0.4,
$$

which crosses 0.5 at $x = 3.5$, exactly between the two groups. Two problems already show. The predictions run from $-0.143$ at 1 hour to $1.143$ at 6 hours, so they cannot be read as probabilities. And the squared error charges the student at 6 hours for a prediction of 1.143, although that prediction is on the right side and more confident than it needs to be.

The second problem does real damage. Add a seventh student who studied 20 hours and passed. Under the first line this student would get $0.257 \cdot 20 - 0.4 = 4.743$, an error of $3.743$ whose square, $14.0$, is larger than all the other squared errors together. Least squares tilts the line to shrink it. The new line is $\hat{y} = 0.0461x + 0.301$, which crosses 0.5 at $x = 4.31$, so the student who studied 4 hours and passed now gets 0.486 and is classified as failing (Figure 1). Nothing near the boundary changed. One easy example, far away and on the right side, moved the boundary because least squares punishes it for being too right.

![Six students at 1 to 6 hours of study with labels 0, 0, 0, 1, 1, 1, and a seventh at 20 hours with label 1. The dashed least-squares line through the six crosses 0.5 at 3.5 hours. With the seventh student the solid line is much flatter and crosses 0.5 at 4.31 hours, so the ringed student at 4 hours, who passed, falls below 0.5.](figures/ls-classes.svg)

*Figure 1. Least squares on 0/1 labels. One far, correctly placed example drags the 0.5 crossing past a passing student.*

A classifier needs two things that least squares lacks: a way to turn a score of any size into a number between 0 and 1, and a loss that charges an example almost nothing once it is confidently on the right side. Logistic regression supplies both.

## The sigmoid and the log-odds {#sigmoid}

The **sigmoid** (or logistic) function squeezes any real number into the interval between 0 and 1:

$$
\sigma(z) = \frac{1}{1 + e^{-z}}.
$$

Its properties are easy to read from the formula and from Figure 2.

- $\sigma(z)$ lies strictly between 0 and 1. It approaches 1 as $z \to \infty$ and 0 as $z \to -\infty$, and never reaches either.
- $\sigma(0) = 1/2$, and the curve is symmetric about that point: $\sigma(-z) = 1 - \sigma(z)$.
- It is increasing, and its derivative has a simple form. Differentiating gives $\sigma'(z) = e^{-z}/(1 + e^{-z})^2$, which factors as

$$
\sigma'(z) = \frac{1}{1 + e^{-z}} \cdot \frac{e^{-z}}{1 + e^{-z}} = \sigma(z)\bigl(1 - \sigma(z)\bigr).
$$

The slope is largest at $z = 0$, where it is $\tfrac{1}{2} \cdot \tfrac{1}{2} = \tfrac{1}{4}$, and it dies away in both tails.

**Logistic regression** models the probability of class 1 as the sigmoid of a linear score:

$$
P(y = 1 \mid \mathbf{x}) = p = \sigma(\mathbf{w} \cdot \mathbf{x} + b).
$$

Take a spam filter with one feature, the number of suspicious keywords in an email, and suppose the model has learned $b = -1.5$ and $w = 0.8$. For an email with 4 such keywords,

$$
\begin{aligned}
z &= -1.5 + 0.8 \cdot 4 = 1.7,\\
p &= \frac{1}{1 + e^{-1.7}} = 0.8455.
\end{aligned}
$$

The model gives this email a probability of 0.8455 of being spam. It is the model's estimate, and it is only as good as the model.

![The sigmoid curve for z from −6 to 6. It passes through 0.5 at z = 0, where a dashed tangent line of slope 1/4 touches it, and reaches 0.8455 at z = 1.7, marked with dotted guide lines.](figures/sigmoid.svg)

*Figure 2. The sigmoid. Its steepest point is $\sigma(0) = 0.5$ with slope 1/4.*

**Log-odds.** Solving $p = \sigma(z)$ for $z$ shows what the linear score means. From $p(1 + e^{-z}) = 1$ we get $e^{-z} = (1 - p)/p$, so

$$
z = \ln \frac{p}{1 - p}.
$$

The ratio $p/(1-p)$ is the **odds** of class 1, and its logarithm, the **log-odds** or **logit**, is the inverse of the sigmoid. Logistic regression is therefore a linear model of the log-odds. For the email, the odds are $e^{1.7} = 5.474$: spam is 5.47 times as likely as not, and $p = 5.474/6.474 = 0.8455$ again. Each extra keyword adds $w = 0.8$ to the log-odds and so multiplies the odds by $e^{0.8} = 2.226$. A fifth keyword gives $z = 2.5$ and $p = 0.9241$. The odds change by the same factor for every keyword, while the probability changes by less and less as it approaches 1. This is how a weight of logistic regression is read: one more unit of feature $j$, with the other features held fixed, multiplies the odds by $e^{w_j}$.

**Problem.** With $b = -1.5$ and $w = 0.8$, how many keywords does an email need before the model gives it a spam probability of at least 0.9?

> [!SOLUTION] Show solution
>
> 1. Turn the probability into log-odds: $p \ge 0.9$ exactly when
>
>    $$
>    z \ge \ln \frac{0.9}{0.1} = \ln 9 = 2.197.
>    $$
>
> 2. Solve the linear score for the number of keywords:
>
>    $$
>    \begin{aligned}
>    -1.5 + 0.8x &\ge 2.197,\\
>    x &\ge \frac{3.697}{0.8} = 4.62.
>    \end{aligned}
>    $$
>
> 3. Keywords come in whole numbers, so the email needs 5 keywords. Four give 0.8455 and five give 0.9241.

<Quiz id="q1" />

## Log loss from maximum likelihood {#log-loss}

The model gives each example a probability. To fit $\mathbf{w}$ and $b$ we need a loss, and [maximum likelihood](/probability-and-statistics-for-ml#mle) gives one. A label $y_i \in \{0, 1\}$ is a [Bernoulli variable](/probability-and-statistics-for-ml#distributions) with probability $p_i$ of being 1, so the probability the model gives the observed label is

$$
P(y_i \mid \mathbf{x}_i) = p_i^{\,y_i}(1 - p_i)^{1 - y_i},
$$

which is $p_i$ when $y_i = 1$ and $1 - p_i$ when $y_i = 0$. If the examples are independent, the likelihood of the whole training set is the product of these terms. A product of many numbers below 1 is awkward to work with, so we take the logarithm, turn the maximisation into a minimisation by changing the sign, and divide by $n$ to get a mean:

$$
\begin{aligned}
L(\mathbf{w}, b) = -\frac{1}{n}\sum_{i=1}^{n}\Bigl[&y_i \ln p_i\\
&+ (1 - y_i)\ln(1 - p_i)\Bigr].
\end{aligned}
$$

This is the **log loss**, also called the **binary cross-entropy** (it is the [cross-entropy](/probability-and-statistics-for-ml#entropy) between the label and the model's prediction). Only one of the two terms is nonzero for each example, so each example pays $-\ln$ of the probability the model gave its true class. Figure 3 shows what that costs.

- A confident, correct prediction costs little: $p = 0.9$ for a true 1 costs $-\ln 0.9 = 0.105$.
- A shrug costs $-\ln 0.5 = \ln 2 = 0.693$.
- A confident mistake costs a lot, without limit: $p = 0.1$ for a true 1 costs $2.303$, and $p = 0.01$ costs $4.605$.

![Two curves over the probability p that the model gives class 1. For an example of class 1 the loss is minus ln p, which falls to 0 at p = 1 and rises without limit as p goes to 0; it is 0.105 at p = 0.9 and 2.303 at p = 0.1. For class 0 the loss is minus ln of 1 minus p, the mirror image. The curves cross at p = 0.5, where both equal ln 2 = 0.693.](figures/log-loss.svg)

*Figure 3. The log loss of one example. Confident mistakes are expensive, and confident correct answers are almost free.*

At $\mathbf{w} = \mathbf{0}$ and $b = 0$ every score is 0, every $p_i$ is 0.5, and the log loss is $\ln 2 = 0.693$ whatever the data. That is the value any trained model must beat.

**Why not the squared error?** One could plug $p = \sigma(z)$ into a squared error instead. The derivative with respect to the score shows the trouble. For one example,

$$
\frac{\partial}{\partial z}(p - y)^2 = 2(p - y)\,p(1 - p),
$$

and the factor $p(1-p)$ goes to zero whenever the model is confident, including when it is confidently wrong. For a true 1 predicted at $p = 0.01$ this derivative is $-0.0196$, while the log loss (derived in the next section) gives $p - y = -0.99$, more than 50 times as large. The squared error nearly ignores the examples that most need fixing. The log loss is also [convex](/gradient-descent-and-optimizers#landscape) in $\mathbf{w}$ and $b$, so gradient descent cannot be trapped in a local minimum; the squared error of a sigmoid is not convex.

> [!DEEPER] Going deeper
> **Convexity.** For one example the log loss as a function of the score is $\ell(z) = \ln(1 + e^{z}) - yz$, whose second derivative is $\sigma(z)(1 - \sigma(z)) > 0$. A convex function of a linear function of $(\mathbf{w}, b)$ is convex, and a mean of convex functions is convex. In matrix form the Hessian is $\frac{1}{n}\tilde{X}^\top S \tilde{X}$, where $\tilde{X}$ is $X$ with a column of ones and $S$ is diagonal with entries $p_i(1 - p_i)$, a positive semidefinite matrix ([quadratic forms](/linear-algebra-and-calculus-for-ml#hessian)).
>
> **The squared error is not convex.** For a true 1, $f(z) = (1 - \sigma(z))^2$ falls from 1 towards 0 as $z$ grows. A convex function on the whole real line that stays between two bounds must be constant, so $f$ is not convex. It is flat on the far wrong side, which is where the small gradient above comes from.

<Quiz id="q2" />

## The gradient and one step of gradient descent {#gradient}

To minimise the log loss we need its gradient. Take one example and follow the [chain rule](/linear-algebra-and-calculus-for-ml#chain-rule) from the loss back to the weights. The loss depends on $p$, $p$ on $z$, and $z$ on $\mathbf{w}$ and $b$:

$$
\begin{aligned}
\ell &= -\bigl[y \ln p + (1 - y)\ln(1 - p)\bigr],\\
\frac{\partial \ell}{\partial p} &= -\frac{y}{p} + \frac{1 - y}{1 - p} = \frac{p - y}{p(1 - p)},\\
\frac{\partial p}{\partial z} &= p(1 - p),\\
\frac{\partial \ell}{\partial z} &= p - y.
\end{aligned}
$$

The factor $p(1-p)$ from the sigmoid cancels the denominator, and what remains is the error $p - y$, a number between $-1$ and $1$. Since $\partial z/\partial w_j = x_j$ and $\partial z/\partial b = 1$, averaging over the $n$ examples gives

$$
\begin{aligned}
\nabla_{\mathbf{w}} L &= \frac{1}{n}\sum_{i=1}^{n}(p_i - y_i)\,\mathbf{x}_i = \frac{1}{n}X^\top(\mathbf{p} - \mathbf{y}),\\
\frac{\partial L}{\partial b} &= \frac{1}{n}\sum_{i=1}^{n}(p_i - y_i).
\end{aligned}
$$

This has the same form as the [gradient of the squared error in linear regression](/introduction-to-linear-and-logistic-regression-in-python#gradient-descent), with $p_i$ in place of $\hat{y}_i$. Each example pulls on the weights with its own input, scaled by how wrong it is.

**No closed form.** For linear regression, setting the gradient to zero gave linear equations, the [normal equations](/introduction-to-linear-and-logistic-regression-in-python#normal-equations). Here it gives $X^\top(\sigma(X\mathbf{w} + b) - \mathbf{y}) = \mathbf{0}$, with $\mathbf{w}$ inside the sigmoid, and these equations have no closed-form solution. The weights are found iteratively, by [gradient descent](/gradient-descent-and-optimizers#surface) or by Newton-type methods that also use the curvature, which is what library solvers do. Because the loss is convex, gradient descent with a [small enough step](/gradient-descent-and-optimizers#stability) approaches the minimum whenever one exists.

**One step by hand.** Three students studied 1, 2 and 3 hours. The first failed and the other two passed, so $\mathbf{x} = (1, 2, 3)$ and $\mathbf{y} = (0, 1, 1)$. Start from $w = 0$ and $b = 0$, where every $p_i = 0.5$ and the errors $p_i - y_i$ are $(0.5, -0.5, -0.5)$:

$$
\begin{aligned}
\frac{\partial L}{\partial w} &= \tfrac{1}{3}(0.5 \cdot 1 - 0.5 \cdot 2 - 0.5 \cdot 3)\\
&= -\tfrac{2}{3} = -0.6667,\\
\frac{\partial L}{\partial b} &= \tfrac{1}{3}(0.5 - 0.5 - 0.5)\\
&= -\tfrac{1}{6} = -0.1667.
\end{aligned}
$$

With learning rate $\eta = 0.6$ the step is $w = 0 - 0.6 \cdot (-\tfrac{2}{3}) = 0.4$ and $b = 0 - 0.6 \cdot (-\tfrac{1}{6}) = 0.1$. The new scores are $0.5$, $0.9$ and $1.3$, giving probabilities $0.6225$, $0.7109$ and $0.7858$, and the loss falls from $0.6931$ to

$$
\begin{aligned}
&-\tfrac{1}{3}\bigl[\ln(1 - 0.6225) + \ln 0.7109\\
&\qquad + \ln 0.7858\bigr] = 0.5187.
\end{aligned}
$$

The program below repeats the step and then checks the gradient formula at the new point against central differences, $\bigl(L(w + h) - L(w - h)\bigr)/2h$, as in the [gradient check](/linear-algebra-and-calculus-for-ml#gradient-check) of the calculus chapter.

```python title="logistic_step.py"
import numpy as np

x = np.array([1.0, 2.0, 3.0])          # hours of study
y = np.array([0.0, 1.0, 1.0])          # failed, passed, passed

def probs(w, b):
    return 1 / (1 + np.exp(-(w * x + b)))

def loss(w, b):
    p = probs(w, b)
    return -np.mean(y * np.log(p) + (1 - y) * np.log(1 - p))

def grad(w, b):
    err = probs(w, b) - y              # p - y for each student
    return np.mean(err * x), np.mean(err)

w, b, eta, h = 0.0, 0.0, 0.6, 1e-6
gw, gb = grad(w, b)
print(f"start: loss {loss(w, b):.4f}, gradient ({gw:.4f}, {gb:.4f})")
w, b = w - eta * gw, b - eta * gb
print(f"one step: w = {w:.4f}, b = {b:.4f}, loss {loss(w, b):.4f}")
gw, gb = grad(w, b)
nw = (loss(w + h, b) - loss(w - h, b)) / (2 * h)
nb = (loss(w, b + h) - loss(w, b - h)) / (2 * h)
print(f"formula   ({gw:.8f}, {gb:.8f})")
print(f"numerical ({nw:.8f}, {nb:.8f})")
```

```text output-of="logistic_step.py"
start: loss 0.6931, gradient (-0.6667, -0.1667)
one step: w = 0.4000, b = 0.1000, loss 0.5187
formula   (-0.19937890, 0.03974794)
numerical (-0.19937890, 0.03974794)
```

The formula and the central differences agree to all eight printed decimals. These three students are separable (every pass studied more than every fail), which matters if we keep stepping; [a later section](#separable) shows what happens then.

**What the intercept guarantees.** At the minimum $\partial L/\partial b = 0$, which says $\frac{1}{n}\sum_i p_i = \frac{1}{n}\sum_i y_i$. A fitted logistic regression with an intercept predicts, on average over its training rows, exactly the fraction of positives in them. For linear regression the same condition says the [residuals sum to zero](/introduction-to-linear-and-logistic-regression-in-python#derivation).

<Quiz id="q3" />

## The decision boundary {#decision-boundary}

To turn the probability into a label, the usual rule predicts class 1 when $p \ge 0.5$. Since $\sigma$ is increasing and $\sigma(0) = 0.5$,

$$
p \ge 0.5 \iff z \ge 0 \iff \mathbf{w} \cdot \mathbf{x} + b \ge 0.
$$

The **decision boundary** is the set where $\mathbf{w} \cdot \mathbf{x} + b = 0$: a line when there are two features, a plane with three, a hyperplane in general. Whatever the data look like, the boundary of logistic regression is straight. The vector $\mathbf{w}$ is perpendicular to it and points towards class 1, and the signed distance of a point from the boundary is $z/\lVert\mathbf{w}\rVert$.

Take $\mathbf{w} = (2, 1)$ and $b = -4$, so the boundary is the line $2x_1 + x_2 = 4$ (Figure 4). The point $(3, 1)$ has $z = 6 + 1 - 4 = 3$ and $p = \sigma(3) = 0.953$, and its distance from the line is $3/\sqrt{5} = 1.342$. Every other level of probability is also a straight line parallel to the boundary: $p = c$ where $z = \ln\bigl(c/(1 - c)\bigr)$, so $p = 0.9$ is the line $2x_1 + x_2 = 4 + \ln 9 = 6.197$, and $p = 0.1$ is $2x_1 + x_2 = 4 - \ln 9 = 1.803$.

![The plane with x1 and x2 from 0 to 4. The solid line 2 x1 + x2 = 4 is the decision boundary, where p = 0.5. Dashed lines on either side, parallel to it, are where p = 0.1 and p = 0.9. An arrow for w = (2, 1) starts on the boundary and points across it towards class 1. The point (3, 1) has p = 0.953 and lies at distance 1.342 from the boundary, shown by a dotted perpendicular.](figures/boundary.svg)

*Figure 4. The boundary $z = 0$ and the parallel lines of equal probability. The direction of $\mathbf{w}$ and the value of $b$ place the line; the length of $\mathbf{w}$ sets how fast $p$ changes across it.*

Doubling the parameters to $\mathbf{w} = (4, 2)$ and $b = -8$ leaves the boundary where it is but doubles every score: the point $(3, 1)$ now gets $z = 6$ and $p = 0.9975$. The direction of $\mathbf{w}$ and $b$ decide where the line is; the length of $\mathbf{w}$ decides how confident the model is away from it.

**Probabilities and labels.** A logistic regression produces probabilities, and the label is a second decision made with a threshold $t$. Predicting class 1 when $p \ge t$ is the same as $z \ge \ln\bigl(t/(1-t)\bigr)$, which moves the boundary parallel to itself. A screening test that must miss few sick patients uses a low threshold; a spam filter that must not lose real mail uses a high one. Keep the probabilities and choose the threshold from the costs of the two kinds of error; [evaluating models](/model-evaluation-and-validation#roc) shows how.

**Curved boundaries need curved features.** The boundary is straight in the features the model receives. Giving it $x_1^2$, $x_2^2$ and $x_1x_2$ as extra features ([feature engineering](/ml-feature-engineering-and-encoding#interactions)) makes the boundary a straight hyperplane in that larger space, which can be a circle or an ellipse back in the original plane. Without such features, logistic regression cannot separate two interleaved half-moons or the four corners of an XOR pattern, where no line puts both diagonals on one side.

**Watching it train.** In Nooral's version of this picture, 80 points in two overlapping clouds, 40 of each class, are fitted by gradient descent on standardised inputs with $\eta = 0.5$. At the start the loss is $\ln 2 = 0.693$ and the gradient is $(-0.412, -0.321)$ for the two weights and exactly 0 for $b$: with 40 points of each class, $\sum_i (p_i - y_i) = 40 \cdot 0.5 - 40 \cdot 0.5 = 0$. After 150 epochs the mean log loss is 0.189, and 74 of the 80 points (92.5%) are on their own side. The six that remain sit where the clouds overlap, and no straight line can fix them. Nooral runs in the browser and sends nothing anywhere.

<NooralReplay input="verify/nooral/boundary.json" label="Replay this in Nooral" />

> [!NOORAL] Practice in Nooral
> - [The sigmoid and log loss](nooral:lesson/li-sigmoid) trains a one-feature model on exam results and shows each student's loss as a bar.
> - [A decision boundary forming](nooral:lesson/li-boundary) follows the line and the weights through the epochs; try the two-moons and XOR presets.
> - [A probability from a score](nooral:exercise/li-x-cl-sigmoid) asks for $\sigma(z)$ at a given input and checks it.
> - [One step of logistic regression](nooral:exercise/li-x-cl-grad) asks for the gradient and the new weights on three students.

## Separable data and weights that grow {#separable}

Two classes are **linearly separable** if some line (hyperplane) has all of class 1 strictly on one side and all of class 0 strictly on the other: there are $\mathbf{w}$ and $b$ with $\mathbf{w} \cdot \mathbf{x}_i + b > 0$ for every example of class 1 and $< 0$ for every example of class 0. The three students of the previous section are separable, and so is any data set with a clean gap between the classes.

Separable data break maximum likelihood. Suppose $(\mathbf{w}, b)$ separates the classes, and multiply both by a number $c > 1$. Every score keeps its sign and grows in size, so every $p_i$ moves closer to its own label and every term of the loss, $-\ln$ of the probability the model gives the example's own class, shrinks. Making $c$ larger always lowers the loss, which approaches 0 but never reaches it. The loss has no minimum, and gradient descent never stops: it keeps lengthening $\mathbf{w}$, ever more slowly, while the sigmoid sharpens towards a step.

Nooral's far-apart example shows it. Thirty students fall into two groups that do not overlap: the failing students studied at most 9.72 hours and the passing ones at least 12.23 hours. Gradient descent with $\eta = 1$ gives, with the weight converted back to hours:

| epoch | $w$ (per hour) | mean log loss |
|---:|---:|---:|
| 88 | 1.27 | 0.0297 |
| 362 | 1.82 | 0.0123 |
| 600 | 2.07 | 0.00873 |

Every point has been on its own side since the first epoch, and both columns would keep moving for as long as the training ran.

<NooralReplay input="verify/nooral/apart.json" label="Replay this in Nooral" />

Separation causes practical trouble. The fitted weights depend on when training stopped, the probabilities are close to 0 and 1 even for points near the gap, and statistics packages report enormous standard errors or refuse to fit ("perfect separation"). It is also common: with many features and few rows, data are almost always separable, since $n \le d + 1$ points in general position can be split into any two groups by a hyperplane.

The cure is a penalty that grows with the weights, such as $\lambda \lVert\mathbf{w}\rVert^2$ added to the loss. The penalised loss rises again when $\mathbf{w}$ grows, so it has a unique minimum. scikit-learn's `LogisticRegression` adds this penalty by default; its parameter `C` is the inverse of the penalty's strength, so a large `C` means a weak penalty. [Ridge regression](/bias-variance-and-regularization#ridge) develops the same penalty for linear regression.

The Iris flowers show the effect on real data. Setosa and versicolor are separable using only the sepal length and width, which is why a classifier trained on that pair scores 100% on a test split. The program fits them with weaker and weaker penalties.

```python title="separable.py"
import numpy as np
from sklearn.datasets import load_iris
from sklearn.linear_model import LogisticRegression
from sklearn.metrics import log_loss

X, y = load_iris(return_X_y=True)
keep = y < 2                            # setosa (0) and versicolor (1)
X, y = X[keep][:, :2], y[keep]          # sepal length and sepal width
print(f"{len(y)} flowers, {y.sum()} of them versicolor")
for C in [0.01, 1, 100, 10000]:
    m = LogisticRegression(C=C, max_iter=10000).fit(X, y)
    p = m.predict_proba(X)[:, 1]
    print(f"C = {C:<6} |w| = {np.linalg.norm(m.coef_):7.3f}  "
          f"accuracy {m.score(X, y):.2f}  log loss {log_loss(y, p):.4f}")
```

```text output-of="separable.py"
100 flowers, 50 of them versicolor
C = 0.01   |w| =   0.259  accuracy 0.99  log loss 0.6228
C = 1      |w| =   4.315  accuracy 1.00  log loss 0.1312
C = 100    |w| =  16.046  accuracy 1.00  log loss 0.0103
C = 10000  |w| =  41.825  accuracy 1.00  log loss 0.0003
```

From $C = 1$ on, every flower is classified correctly, and each hundredfold weakening of the penalty makes the weights longer and the training loss smaller. With no penalty at all there would be no finite answer. A perfect score on such data shows that the two species are easy to tell apart. It says little about how well [calibrated](/model-evaluation-and-validation#calibration) the probabilities are.

> [!DEEPER] Going deeper
> In the separable case the direction of the weights still converges. For gradient descent on the unpenalised log loss of separable data, $\mathbf{w}/\lVert\mathbf{w}\rVert$ tends to the direction of the maximum-margin separator, the one a [hard-margin support vector machine](/introduction-to-support-vector-machines-svms#hard-margin) finds. (With an intercept treated as one more weight, the margin counts the intercept in the length too, so the line can differ slightly from the usual SVM, which leaves the intercept free.) Meanwhile $\lVert\mathbf{w}\rVert$ grows like the logarithm of the number of steps. The slow growth in the table above has this shape. A small penalty, on the other hand, stops the growth and keeps the probabilities honest.

<Quiz id="q4" />

## Softmax regression for many classes {#softmax}

With $K$ classes, give each class $k$ its own weights and its own score, $z_k = \mathbf{w}_k \cdot \mathbf{x} + b_k$. The **softmax** function turns the $K$ scores into probabilities:

$$
p_k = \frac{e^{z_k}}{\sum_{j=1}^{K} e^{z_j}}.
$$

Every $p_k$ is positive, they add up to 1, and a larger score gets a larger share. For scores $(2, 1, 0)$ the probabilities are $0.665$, $0.245$ and $0.090$. The loss is again $-\ln$ of the probability of the true class, averaged over the examples. With the labels written one-hot, $y_{ik} = 1$ when example $i$ is of class $k$ and 0 otherwise, this **cross-entropy** is

$$
L = -\frac{1}{n}\sum_{i=1}^{n}\sum_{k=1}^{K} y_{ik} \ln p_{ik}.
$$

When all weights are zero every class gets $1/K$, so the starting loss is $\ln K$; for three classes it is $\ln 3 = 1.0986$. This model is **softmax regression**, also called multinomial logistic regression.

**Shift invariance.** Adding the same number $c$ to every score changes nothing:

$$
\frac{e^{z_k + c}}{\sum_j e^{z_j + c}} = \frac{e^{c}\,e^{z_k}}{e^{c}\sum_j e^{z_j}} = \frac{e^{z_k}}{\sum_j e^{z_j}}.
$$

Only the differences between scores matter, and this has three consequences.

1. **Numerical stability.** Scores of $(1002, 1001, 1000)$ overflow: $e^{1000}$ is far beyond the largest double, about $1.8 \times 10^{308}$, and the naive formula returns infinity divided by infinity. Subtracting the largest score first gives $(0, -1, -2)$ and the correct probabilities. Library implementations of softmax do this.
2. **The parameters are not unique.** Adding the same vector to every $\mathbf{w}_k$ and the same number to every $b_k$ changes no probability, so one class's weights can be fixed at zero, or a penalty can pick one solution.
3. **Two classes give logistic regression.** With $K = 2$, dividing the top and bottom by $e^{z_1}$ gives $p_2 = 1/(1 + e^{-(z_2 - z_1)}) = \sigma(z_2 - z_1)$: the sigmoid of a difference of two linear scores, which is itself a linear score.

**The gradient.** For one example of class $y$ the loss is $\ell = -z_y + \ln \sum_j e^{z_j}$. Differentiating with respect to $z_k$ gives $-y_k + e^{z_k}/\sum_j e^{z_j}$, where $y_k$ is 1 for the true class and 0 for the others, that is

$$
\frac{\partial \ell}{\partial z_k} = p_k - y_k,
$$

the same "probability minus label" as in the binary case, now one entry per class. With $P$ the $n \times K$ matrix of probabilities and $Y$ the one-hot labels, the gradient for the weight matrix is $\frac{1}{n}X^\top(P - Y)$. The program checks both the stable softmax and this gradient.

```python title="softmax.py"
import numpy as np

def softmax(z):
    e = np.exp(z - z.max())             # shift by the largest score
    return e / e.sum()

def cross_entropy(z, k):                # -ln p_k, computed stably
    return np.log(np.exp(z - z.max()).sum()) + z.max() - z[k]

z = np.array([2.0, 1.0, 0.0])
print("p(z)        ", np.round(softmax(z), 4))
print("p(z + 1000) ", np.round(softmax(z + 1000), 4))
with np.errstate(over="ignore", invalid="ignore"):
    print("naive       ", np.exp(z + 1000) / np.exp(z + 1000).sum())
print(f"loss at zero scores {cross_entropy(np.zeros(3), 0):.4f}")

k, h = 1, 1e-6                          # the true class is class 1
num = [(cross_entropy(z + h * e, k) - cross_entropy(z - h * e, k)) / (2 * h)
       for e in np.eye(3)]
print("p - y       ", np.round(softmax(z) - np.eye(3)[k], 6))
print("numerical   ", np.round(num, 6))
```

```text output-of="softmax.py"
p(z)         [0.6652 0.2447 0.09  ]
p(z + 1000)  [0.6652 0.2447 0.09  ]
naive        [nan nan nan]
loss at zero scores 1.0986
p - y        [ 0.665241 -0.755272  0.090031]
numerical    [ 0.665241 -0.755272  0.090031]
```

**Boundaries between classes.** Class $k$ beats class $j$ where $z_k > z_j$, that is where $(\mathbf{w}_k - \mathbf{w}_j) \cdot \mathbf{x} + (b_k - b_j) > 0$, a half-plane. The region where class $k$ wins is the intersection of $K - 1$ such half-planes, so it is convex and bounded by straight lines. In Nooral's three-cloud example, 120 points start at a cross-entropy of $\ln 3 = 1.0986$; after 120 epochs of gradient descent the loss is 0.255 and 108 of the 120 points (90%) lie in their own class's region.

<NooralReplay input="verify/nooral/softmax.json" label="Replay this in Nooral" />

**Multinomial or one-vs-rest.** Another way to handle $K$ classes trains $K$ separate binary classifiers, each class against all the others, and predicts the class with the largest score. This **one-vs-rest** scheme is simple and works with any binary classifier, but its $K$ sigmoids are fitted separately and their probabilities do not add up to 1 until they are renormalised. The multinomial model fits all classes together with one softmax and gives a proper distribution. For three or more classes, scikit-learn's `LogisticRegression` fits the multinomial model; wrapping it in `OneVsRestClassifier` gives one-vs-rest.

**Problem.** Show that softmax regression with two classes, scores $z_0$ and $z_1$, predicts the same probabilities as a logistic regression, and say which weights that logistic regression has.

> [!SOLUTION] Show solution
>
> 1. Divide the top and bottom of $p_1$ by $e^{z_1}$:
>
>    $$
>    \begin{aligned}
>    p_1 &= \frac{e^{z_1}}{e^{z_0} + e^{z_1}}\\
>    &= \frac{1}{1 + e^{-(z_1 - z_0)}}\\
>    &= \sigma(z_1 - z_0).
>    \end{aligned}
>    $$
>
> 2. The difference of the scores is itself a linear score:
>
>    $$
>    \begin{aligned}
>    z_1 - z_0 &= (\mathbf{w}_1 - \mathbf{w}_0) \cdot \mathbf{x}\\
>    &\quad + (b_1 - b_0).
>    \end{aligned}
>    $$
>
> 3. So the two-class softmax is a logistic regression with weights $\mathbf{w}_1 - \mathbf{w}_0$ and intercept $b_1 - b_0$, and $p_0 = 1 - p_1$. Only the difference is determined by the data, which is shift invariance again.

<Quiz id="q5" />

## The perceptron {#perceptron}

The **perceptron**, published by Frank Rosenblatt in 1958, is the oldest learning rule for a linear classifier and the simplest. It writes the labels as $t_i = +1$ and $t_i = -1$, predicts the sign of $z = \mathbf{w} \cdot \mathbf{x} + b$, and has no probabilities and no loss to differentiate. It learns only from mistakes.

> [!DEFINITION] The perceptron rule
> Start with $\mathbf{w} = \mathbf{0}$ and $b = 0$. Go through the examples in order. If example $i$ is on the wrong side or on the line, $t_i(\mathbf{w} \cdot \mathbf{x}_i + b) \le 0$, update
> $$
> \mathbf{w} \leftarrow \mathbf{w} + \eta\, t_i \mathbf{x}_i, \qquad b \leftarrow b + \eta\, t_i;
> $$
> otherwise change nothing. Stop after a full pass with no mistakes.

The update turns the line towards the misclassified example. After it, the same example's value of $t_i z_i$ has grown by $\eta(\lVert\mathbf{x}_i\rVert^2 + 1)$, because $t_i^2 = 1$:

$$
\begin{aligned}
&t_i\bigl((\mathbf{w} + \eta t_i \mathbf{x}_i) \cdot \mathbf{x}_i + b + \eta t_i\bigr)\\
&\quad = t_i z_i + \eta\bigl(\lVert\mathbf{x}_i\rVert^2 + 1\bigr).
\end{aligned}
$$

One update may not be enough to fix the example, and it may break others, but each one moves in the right direction for the example that caused it.

**Two updates by hand.** In Nooral's well-apart example, 24 points with $\eta = 1$, everything starts at zero, so the first point scores 0 and counts as a mistake. That point, ringed and labelled 1 in Figure 5, is at $(0.83, -0.81)$ with $t = -1$, so

$$
\begin{aligned}
\mathbf{w} &= (0, 0) - (0.83, -0.81)\\
&= (-0.83, 0.81),\\
b &= 0 - 1 = -1.
\end{aligned}
$$

The second point, labelled 2 in Figure 5, is at $(0.61, 1.08)$ with $t = +1$. Its score is $-0.83 \cdot 0.61 + 0.81 \cdot 1.08 - 1 = -0.6315$, the wrong sign, so

$$
\begin{aligned}
\mathbf{w} &= (-0.83, 0.81) + (0.61, 1.08)\\
&= (-0.22, 1.89),\\
b &= -1 + 1 = 0.
\end{aligned}
$$

The other 22 points are already on their own sides, and the second pass makes no mistakes. The perceptron stops after 2 updates (Figure 5).

![Twenty-four points in the square from −3.2 to 3.2, orange points with label +1 in the upper half and blue points with label −1 in the lower half. A dashed line, the perceptron's line after its first update on the ringed point 1, runs diagonally and leaves several points on the wrong side. A solid, almost horizontal line, the line after the second update on the ringed point 2, has every point on its own side.](figures/perceptron.svg)

*Figure 5. The perceptron's two updates. The second line separates the classes, and the algorithm stops.*

<NooralReplay input="verify/nooral/perceptron.json" label="Replay this in Nooral" />

The step size $\eta$ makes no difference when the weights start at zero. Every update adds $\eta$ times a point, so the weights and intercept of a run with step $\eta$ are exactly $\eta$ times those of a run with step 1, the signs of all scores are the same, and the same mistakes happen in the same order.

**The convergence theorem.** Fold the intercept into the weights by giving every example an extra feature equal to 1. Suppose every example has $\lVert\mathbf{x}_i\rVert \le R$, and some unit vector $\mathbf{u}$ separates the data with margin $\gamma > 0$: $t_i\, \mathbf{u} \cdot \mathbf{x}_i \ge \gamma$ for every $i$. Then the perceptron makes at most

$$
\left(\frac{R}{\gamma}\right)^2
$$

mistakes, in any order of the examples. This result is due to Novikoff (1962). With $R = 2$ and $\gamma = 0.5$, for example, there can be at most 16 updates. A wide gap compared with the size of the data means few updates; a narrow one allows many.

> [!DEEPER] Going deeper
> **Proof of the bound.** Take $\eta = 1$ and let $\mathbf{w}_k$ be the weights after $k$ mistakes, with $\mathbf{w}_0 = \mathbf{0}$. Each mistake on an example $(\mathbf{x}, t)$ gives two inequalities.
>
> 1. Progress along $\mathbf{u}$: $\mathbf{u} \cdot \mathbf{w}_k = \mathbf{u} \cdot \mathbf{w}_{k-1} + t\,\mathbf{u} \cdot \mathbf{x} \ge \mathbf{u} \cdot \mathbf{w}_{k-1} + \gamma$, so $\mathbf{u} \cdot \mathbf{w}_k \ge k\gamma$.
> 2. Slow growth of the length: $\lVert\mathbf{w}_k\rVert^2 = \lVert\mathbf{w}_{k-1}\rVert^2 + 2t\,\mathbf{w}_{k-1} \cdot \mathbf{x} + \lVert\mathbf{x}\rVert^2 \le \lVert\mathbf{w}_{k-1}\rVert^2 + R^2$, because a mistake means $t\,\mathbf{w}_{k-1} \cdot \mathbf{x} \le 0$. So $\lVert\mathbf{w}_k\rVert^2 \le kR^2$.
>
> By the Cauchy-Schwarz inequality, $k\gamma \le \mathbf{u} \cdot \mathbf{w}_k \le \lVert\mathbf{w}_k\rVert \le \sqrt{k}\,R$, hence $k \le R^2/\gamma^2$. The weights gain length along $\mathbf{u}$ linearly in $k$ but their total length only like $\sqrt{k}$, and the two cannot both continue for long.

**When no line separates.** On overlapping classes every pass finds a mistake, so the plain perceptron never stops; its line keeps jumping as different points take turns being wrong. In practice one caps the number of passes and keeps the best line seen (the pocket algorithm) or the average of all the weights (the averaged perceptron). Minsky and Papert's book *Perceptrons* (1969) made the limits of a single unit famous with the XOR pattern, which no line can separate.

**Perceptron, logistic regression and one neuron.** With labels $t = \pm 1$ the log loss of one example is $\ln(1 + e^{-tz})$, so logistic regression charges every example a smooth amount that shrinks as $tz$ grows, and a [stochastic gradient step](/gradient-descent-and-optimizers#sgd) on it is $\mathbf{w} \leftarrow \mathbf{w} + \eta\, t\, \sigma(-tz)\,\mathbf{x}$. That is the perceptron's update scaled by $\sigma(-tz)$: almost 1 for a bad mistake, small for a point that is right but close to the line, and near 0 for a confident correct point. The perceptron's own loss, $\max(0, -tz)$, is zero for every correct point however close it lies, which is why it settles on any separating line, often one that passes close to some points. A [support vector machine](/introduction-to-support-vector-machines-svms#hinge) asks for the widest gap instead. In neural-network terms a perceptron is one unit with a step activation, and logistic regression is [one unit with a sigmoid](/neural-nets-the-talk-of-the-town#neuron); [neural networks](/neural-nets-the-talk-of-the-town#why-depth) stack such units to get curved boundaries.

<Quiz id="q6" />

> [!NOORAL] Practice in Nooral
> - [Softmax regression: many classes](nooral:lesson/li-softmax) reads the scores and probabilities at a probe point as the three regions form.
> - [The perceptron](nooral:lesson/li-perceptron) steps through every update; its overlapping preset shows a perceptron that never settles.
> - [A hundred more for every class](nooral:exercise/li-x-cl-shift) asks what adding 100 to every score does.
> - [The flower bed in the lawn](nooral:challenge/li-ch-ring) asks for a linear model that separates a ring, which needs curved features.

## Logistic regression in scikit-learn {#sklearn}

The Breast Cancer Wisconsin data that come with scikit-learn describe 569 tumours by 30 measurements of their cell nuclei; 212 are malignant. scikit-learn codes malignant as 0 and benign as 1, so the model's $p$ is the probability that a tumour is benign. The program standardises the features, fits `LogisticRegression` with its defaults (an L2 penalty with $C = 1$), and prints the test accuracy, the three largest weights, and the score and probability for three test tumours.

```python title="cancer.py"
import numpy as np
from sklearn.datasets import load_breast_cancer
from sklearn.linear_model import LogisticRegression
from sklearn.model_selection import train_test_split
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import StandardScaler

data = load_breast_cancer()             # target 0 = malignant, 1 = benign
X_tr, X_te, y_tr, y_te = train_test_split(
    data.data, data.target, test_size=0.25, stratify=data.target, random_state=0)
model = make_pipeline(StandardScaler(), LogisticRegression()).fit(X_tr, y_tr)
clf = model[-1]
print(f"test accuracy {model.score(X_te, y_te):.4f}")
for j in np.argsort(-np.abs(clf.coef_[0]))[:3]:
    print(f"{data.feature_names[j]:<22} w = {clf.coef_[0][j]:+.3f}")
print(f"intercept              b = {clf.intercept_[0]:+.3f}")
z = model.decision_function(X_te[:3])   # w.x + b for three test tumours
p = model.predict_proba(X_te[:3])[:, 1]
for zi, pi, label in zip(z, p, model.predict(X_te[:3])):
    print(f"z = {zi:+7.3f}  sigma(z) = {1 / (1 + np.exp(-zi)):.4f}  "
          f"P(benign) = {pi:.4f}  -> {data.target_names[label]}")
```

```text output-of="cancer.py"
test accuracy 0.9580
radius error           w = -1.213
worst texture          w = -1.107
mean concave points    w = -1.106
intercept              b = +0.331
z =  +5.457  sigma(z) = 0.9958  P(benign) = 0.9958  -> benign
z = -10.578  sigma(z) = 0.0000  P(benign) = 0.0000  -> malignant
z =  -8.390  sigma(z) = 0.0002  P(benign) = 0.0002  -> malignant
```

The stratified split keeps 143 tumours for testing, and the model classifies 137 of them correctly. The last three lines confirm the model's structure: `predict_proba` is exactly the sigmoid of `decision_function`, the score $\mathbf{w} \cdot \mathbf{x} + b$, and `predict` reports benign when the score is positive, that is when the probability is above 0.5. The first of these tumours sits far on the benign side and the other two far on the malignant side.

Because the inputs are standardised, each weight is the change in log-odds for one standard deviation of its feature. One more standard deviation of radius error, with the other 29 features held fixed, multiplies the odds of benign by $e^{-1.213} = 0.297$. Reading weights as importances needs care here. The 30 features are strongly correlated (radius, perimeter and area measure nearly the same thing), the penalty shares weight among such features, and "holding the others fixed" may describe tumours that do not exist. [Explaining models](/explaining-models#permutation) treats importance properly.

Two practical points come from the earlier sections. [Scaling matters](/ml-feature-engineering-and-encoding#which-models): the penalty $\lVert\mathbf{w}\rVert^2$ depends on the units of each feature, and unscaled features also make the solver converge slowly. And `C` is worth tuning, because it trades the fit on the training rows against the size of the weights; [evaluating models](/model-evaluation-and-validation#model-selection) shows how to choose it by cross-validation and how to judge these probabilities beyond a single accuracy.

<Quiz id="q7" />
