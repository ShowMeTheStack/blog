---
title: "Linear Regression: Least Squares, the Normal Equations and Gradient Descent"
slug: "introduction-to-linear-and-logistic-regression-in-python"
date: "2024-12-17T02:58:27.413Z"
updated: "2026-12-14"
description: "How a line is fitted to data: least squares derived by hand, the normal equations for many features, why least squares is maximum likelihood under Gaussian noise, gradient descent and feature scaling, and the metrics and residual plots that judge the fit, ending with California housing in scikit-learn."
tags: [machine-learning, linear-regression, least-squares, normal-equations, gradient-descent, feature-scaling, r-squared, residuals, scikit-learn]
series: "Machine Learning with Python"
series_order: 10
teaches: [simple-linear-regression, least-squares-derivation, normal-equation, least-squares-as-projection, mle-gaussian-noise-equals-least-squares, gradient-descent-for-regression, feature-scaling-and-conditioning, multiple-linear-regression, mse-rmse-r2, residual-analysis, polynomial-regression-as-linear-model, sklearn-linearregression]
mentions: [first-linear-regression, orthogonal-projection, maximum-likelihood-estimation, gaussian-distribution, jacobian-and-hessian, gradient-descent-update, learning-rate-stability-bound, condition-number, standard-minmax-robust-scaling, polynomial-and-interaction-features, one-hot-encoding, train-validation-test-split, ridge-regression, overfitting-underfitting, logistic-regression]
prerequisites: [linear-algebra-and-calculus-for-ml, probability-and-statistics-for-ml, ml-feature-engineering-and-encoding]
merged_from: [introduction-to-linear-and-logistic-regression-in-python]
---

Many questions in machine learning ask for a number: the price of a house, tomorrow's demand for electricity, the yield of a field. Linear regression answers them with the simplest model that can learn from data, a weighted sum of the inputs plus a constant. It is often good enough, and when it is not, it is the baseline that every other model has to beat. Nearly every idea of the later chapters also appears here first in its simplest form: a loss and its minimum, a closed-form solution, gradient descent, feature scaling, and the metrics and residual plots that say whether a model can be trusted.

Suppose a model has learned that a house costs 50,000 dollars plus 100 dollars per square foot of floor area. For a house of 2000 square feet it predicts 50,000 + 100 × 2000 = 250,000 dollars. The 100 is the **weight** (or slope) of the input and the 50,000 is the **intercept** (or bias). This chapter shows where such numbers come from, how to compute them for one input or for many, and how to tell whether the resulting model is any good.

**Prerequisites:** gradients and the projection onto a column space from [the linear algebra and calculus chapter](/linear-algebra-and-calculus-for-ml), the Gaussian distribution and maximum likelihood from [the probability and statistics chapter](/probability-and-statistics-for-ml#mle), and standardisation from [the feature engineering chapter](/ml-feature-engineering-and-encoding#scaling). [A first model](/getting-started-with-python-for-machine-learning-a-beginners-guide#first-model) already used the formulas for the best line; here they are derived.

## A line through points {#line}

With one input $x$, the model predicts

$$
\hat y = w x + b .
$$

For each training example $(x_i, y_i)$ the **residual** $r_i = y_i - \hat y_i$ is how far the prediction misses, measured vertically, because $y$ is the quantity being predicted. Fitting the model means choosing $w$ and $b$ so that the residuals are small in some overall sense.

Take four points, (1, 2), (2, 3), (4, 7) and (5, 8). A first guess is the line $\hat y = 2x$, which predicts 2, 4, 8 and 10. Its residuals are 0, −1, −1 and −2. **Least squares** scores a line by the sum of its squared residuals,

$$
\text{SSE}(w, b) = \sum_{i=1}^{n} (y_i - w x_i - b)^2 ,
$$

which for the guess is $0 + 1 + 1 + 4 = 6$. The best line, derived in the next section, is $\hat y = 1.6x + 0.2$, and its squares add up to only 0.4.

![Two plots of the same four points (1, 2), (2, 3), (4, 7) and (5, 8). On the left the guess y-hat = 2x, with each residual drawn as a square whose side is the residual: sides 1, 1 and 2, total area 6. On the right the least-squares line y-hat = 1.6x + 0.2, whose four residual squares are tiny, total area 0.4.](figures/line-residuals.svg)

*Figure 1. Least squares draws each residual as a square and makes the total area as small as possible.*

There are four reasons for squaring rather than using the residuals as they are.

- Misses of opposite sign must not cancel. The flat line $\hat y = 5$ at the mean of the targets has residuals −3, −2, 2 and 3, which sum to zero although the line ignores $x$ completely.
- Squares are smooth functions of $w$ and $b$, so calculus finds the minimum in closed form.
- A large miss costs much more than several small ones: one residual of 6 costs 36, as much as nine residuals of 2. This is useful when large errors are what matter, and harmful when one bad data point drags the line towards itself.
- When the noise in $y$ is Gaussian, minimising the squares is exactly maximum likelihood, as [a later section](#mle) shows.

The main alternative is the sum of absolute residuals. It is far less sensitive to outliers, but it has no closed-form solution and its minimiser can be any line in a whole range of equally good lines. Dividing SSE by $n$ gives the **mean squared error** (MSE), which has the same minimiser and is the loss that libraries report.

Nooral, the browser workbench of this series, draws the squares literally; it runs in your browser and sends nothing anywhere. On its ten points the best line has slope 0.378, intercept 3.09 and squares that add up to 5.46. Turning the line about the mean point to slope 0.528 or 0.228 raises the total to 7.07 either way.

<NooralReplay input="verify/nooral/ls-line.json" label="Replay this line in Nooral" />

## Deriving the best line {#derivation}

SSE is a quadratic function of the two numbers $w$ and $b$, a bowl over the $(w, b)$ plane, and its lowest point is where both partial derivatives are zero. The derivative with respect to $b$ gives

$$
\begin{aligned}
\frac{\partial\,\text{SSE}}{\partial b} &= -2\sum_i (y_i - w x_i - b) = 0,\\
\sum_i r_i &= 0 .
\end{aligned}
$$

Dividing $\sum_i (y_i - w x_i - b) = 0$ by $n$ gives $\bar y = w \bar x + b$, so

$$
b = \bar y - w \bar x ,
$$

and the best line passes through the mean point $(\bar x, \bar y)$. The derivative with respect to $w$ gives

$$
\begin{aligned}
\frac{\partial\,\text{SSE}}{\partial w} &= -2\sum_i x_i (y_i - w x_i - b) = 0,\\
\sum_i x_i r_i &= 0 .
\end{aligned}
$$

Substitute $b = \bar y - w\bar x$, so that each residual is $r_i = (y_i - \bar y) - w(x_i - \bar x)$. Because the residuals sum to zero, $\sum_i \bar x\, r_i = 0$, and $x_i$ may be replaced by $x_i - \bar x$ in the second condition:

$$
\sum_i (x_i - \bar x)\big[(y_i - \bar y) - w(x_i - \bar x)\big] = 0 .
$$

Solving for $w$,

$$
w = \frac{S_{xy}}{S_{xx}} = \frac{\sum_i (x_i - \bar x)(y_i - \bar y)}{\sum_i (x_i - \bar x)^2} .
$$

This point is a minimum because SSE is a sum of squares of functions that are linear in $w$ and $b$, so the bowl opens upwards: along $w$ its second derivative, once $b$ follows its best value, is $2S_{xx}$, which is positive unless every $x_i$ is the same. If every $x_i$ is the same, $S_{xx} = 0$ and the slope is undefined: any line through the mean point fits equally well.

**The four points.** The means are $\bar x = 12/4 = 3$ and $\bar y = 20/4 = 5$. The deviations of $x$ are −2, −1, 1, 2 and those of $y$ are −3, −2, 2, 3, so

$$
\begin{aligned}
S_{xy} &= 6 + 2 + 2 + 6 = 16,\\
S_{xx} &= 4 + 1 + 1 + 4 = 10,\\
w &= 16/10 = 1.6,\\
b &= 5 - 1.6 \times 3 = 0.2 .
\end{aligned}
$$

The predictions are 1.8, 3.4, 6.6 and 8.2, and the residuals 0.2, −0.4, 0.4 and −0.2. They sum to zero, $\sum_i x_i r_i = 0.2 - 0.8 + 1.6 - 1 = 0$, and SSE $= 0.04 + 0.16 + 0.16 + 0.04 = 0.4$.

> [!DEEPER] Going deeper
> **Slope and correlation.** Dividing $S_{xy}$ and $S_{xx}$ by $n$ turns them into the covariance of $x$ and $y$ and the variance of $x$, so $w = \operatorname{cov}(x, y)/\operatorname{var}(x) = \rho\, s_y / s_x$, where $\rho$ is the correlation (Pearson's $r$ of [the statistics chapter](/probability-and-statistics-for-ml#correlation), written $\rho$ here because $r_i$ already names a residual). For the four points $S_{yy} = 26$ and $\rho = 16/\sqrt{10 \times 26} = 0.992$.
>
> **Regressing the other way.** Fitting $x$ from $y$ gives the slope $S_{xy}/S_{yy} = 16/26 = 0.615$, whose reciprocal 1.625 differs from 1.6. The two lines coincide only when $|\rho| = 1$. Because $|\rho| < 1$, a point one standard deviation above average in $x$ is predicted to be less than one standard deviation above average in $y$: this is regression towards the mean, the effect that gave regression its name.

<Quiz id="q1" />

## Many features: the normal equations {#normal-equations}

With $d$ features the model is $\hat y_i = w_1 x_{i1} + \dots + w_d x_{id} + b$, which is **multiple linear regression**. Each weight $w_j$ is the change in the prediction when feature $j$ rises by one unit and every other feature stays fixed. That clause matters: when features move together in the data, a weight describes a change that rarely happens on its own.

Matrices keep the algebra short. Put a column of ones in front of the $n \times d$ data matrix $X$ to make $\tilde X$, and collect the parameters as $\boldsymbol\theta = (b, w_1, \dots, w_d)$. Then the predictions are $\hat{\mathbf y} = \tilde X\boldsymbol\theta$ and

$$
\text{SSE}(\boldsymbol\theta) = \|\mathbf y - \tilde X\boldsymbol\theta\|^2 .
$$

The gradient is $-2\tilde X^\top(\mathbf y - \tilde X\boldsymbol\theta)$, and setting it to zero gives the **normal equations**

$$
\tilde X^\top \tilde X\,\boldsymbol\theta = \tilde X^\top \mathbf y ,
$$

one linear equation per parameter. The equation for $b$ says again that the residuals sum to zero, and the equation for $w_j$ says that the residuals are orthogonal to the column of feature $j$. So the residual vector is perpendicular, or normal, to every column of $\tilde X$, which is where the name comes from. In the picture of [orthogonal projection](/linear-algebra-and-calculus-for-ml#projection), $\hat{\mathbf y}$ is the projection of $\mathbf y$ onto the column space of $\tilde X$: of all the prediction vectors the model can make, it is the one closest to the targets.

For the four points the sums are $\sum x_i = 12$, $\sum x_i^2 = 46$, $\sum y_i = 20$ and $\sum x_i y_i = 76$, so

$$
\begin{pmatrix} 4 & 12\\ 12 & 46 \end{pmatrix}
\begin{pmatrix} b\\ w \end{pmatrix}
=
\begin{pmatrix} 20\\ 76 \end{pmatrix}.
$$

The determinant is $4 \times 46 - 12 \times 12 = 40$, and Cramer's rule gives $b = (46 \times 20 - 12 \times 76)/40 = 0.2$ and $w = (4 \times 76 - 12 \times 20)/40 = 1.6$, the same line as before.

The program solves the normal equations, compares the answer with NumPy's least-squares solver and with scikit-learn, and checks both right angles.

```python title="normal.py"
import numpy as np
from sklearn.linear_model import LinearRegression

x = np.array([1.0, 2.0, 4.0, 5.0])
y = np.array([2.0, 3.0, 7.0, 8.0])
Xt = np.column_stack([np.ones(4), x])           # a column of ones for b

A, c = Xt.T @ Xt, Xt.T @ y
print("Xt.T @ Xt =", A.tolist(), " Xt.T @ y =", c.tolist())
b, w = np.linalg.solve(A, c)                    # the normal equations
print(f"normal equations: w = {w:.4f}, b = {b:.4f}")
print("lstsq agrees:", np.allclose(np.linalg.lstsq(Xt, y)[0], [b, w]))

model = LinearRegression().fit(x.reshape(-1, 1), y)
print(f"scikit-learn:     w = {model.coef_[0]:.4f}, b = {model.intercept_:.4f}")

r = y - Xt @ [b, w]
print("residuals:", np.round(r, 4), " orthogonal to both columns:",
      np.allclose(Xt.T @ r, 0))
sse, sst = r @ r, ((y - y.mean()) ** 2).sum()
print(f"SSE = {sse:.4f}, SST = {sst:.4f}, R^2 = {1 - sse / sst:.4f}")
```

```text output-of="normal.py"
Xt.T @ Xt = [[4.0, 12.0], [12.0, 46.0]]  Xt.T @ y = [20.0, 76.0]
normal equations: w = 1.6000, b = 0.2000
lstsq agrees: True
scikit-learn:     w = 1.6000, b = 0.2000
residuals: [ 0.2 -0.4  0.4 -0.2]  orthogonal to both columns: True
SSE = 0.4000, SST = 26.0000, R^2 = 0.9846
```

The last line anticipates [the metrics section](#metrics).

**When the normal equations fail.** If $\tilde X$ has full column rank, $\tilde X^\top\tilde X$ is invertible and the solution is unique. It is singular when one column is an exact combination of others: the same area in square metres and in square feet, a column that is constant (it copies the column of ones), one-hot columns for every category together with an intercept (the [dummy-variable trap](/ml-feature-engineering-and-encoding#one-hot)), or more parameters than rows. Then infinitely many $\boldsymbol\theta$ reach the same minimum SSE. `np.linalg.lstsq` returns the one with the smallest length, and [ridge regression](/bias-variance-and-regularization#ridge) adds $\lambda I$ to $\tilde X^\top\tilde X$ to make the solution unique. A matrix that is nearly singular is a quieter problem: the weights become large, change sign from one sample to the next, and come in pairs that cancel.

In code, solve the system with `np.linalg.solve` or, better, `np.linalg.lstsq`, and never form the inverse. Forming $\tilde X^\top\tilde X$ squares the condition number of $\tilde X$, so least-squares routines work on $\tilde X$ itself through the QR factorisation or the SVD. scikit-learn's `LinearRegression` centres the columns, which removes the intercept from the system, and then calls such a least-squares routine.

**Problem.** Fit the four points with a line through the origin, $\hat y = w x$, which has no intercept. Find $w$, check which normal equation still holds, and compute SSE.

> [!SOLUTION] Show solution
>
> 1. With only $w$, SSE $= \sum_i (y_i - w x_i)^2$ and its derivative is zero when $\sum_i x_i (y_i - w x_i) = 0$:
>
>    $$
>    w = \frac{\sum x_i y_i}{\sum x_i^2} = \frac{76}{46} = 1.652 .
>    $$
>
> 2. The predictions are 1.652, 3.304, 6.609 and 8.261, so the residuals are 0.348, −0.304, 0.391 and −0.261.
>
> 3. Their sum is 0.174. Without a column of ones there is no equation forcing it to zero. The equation for $w$ still holds: $\sum_i x_i r_i = 0$.
>
> 4. SSE $= 0.435$, more than the 0.4 of the line with an intercept, because the line through the origin is a special case of $\hat y = wx + b$ with $b = 0$.

> [!DEEPER] Going deeper
> **Cost.** Forming $\tilde X^\top\tilde X$ takes about $n d^2$ multiplications and solving the system about $d^3$, so the closed form is cheap for thousands of features and impractical for millions. One pass of gradient descent costs about $n d$, which is why large models are trained iteratively.
>
> **Why centring removes the intercept.** Subtracting each column's mean from $X$ and the mean of $\mathbf y$ from the targets makes the column of ones orthogonal to every other column, so the normal equations split: $b = \bar y - \mathbf w \cdot \bar{\mathbf x}$, and $\mathbf w$ solves the smaller centred system. This is the many-feature version of $b = \bar y - w\bar x$.

<Quiz id="q2" />

> [!NOORAL] Practice in Nooral
> - [The least-squares line](nooral:lesson/li-line) builds the normal equations step by step on its own points.
> - [Least squares as a projection](nooral:lesson/li-projection) turns the same fit into the foot of a perpendicular in three dimensions.
> - [The normal equations of four points](nooral:exercise/li-x-ls-normal) asks for the sums and the solution and checks them.
> - [What the best line guarantees](nooral:exercise/li-x-ls-residuals) asks which statements about the residuals always hold.

## Least squares as maximum likelihood {#mle}

Least squares can also be derived from a model of how the data arose. Suppose each target is the line plus independent Gaussian noise with the same variance for every row:

$$
y_i = w x_i + b + \varepsilon_i ,\qquad \varepsilon_i \sim \mathcal N(0, \sigma^2) .
$$

Each $y_i$ is then Gaussian with mean $w x_i + b$ and variance $\sigma^2$, and by independence the likelihood of all the targets is the product of their densities. Its logarithm, as in [maximum likelihood estimation](/probability-and-statistics-for-ml#mle), is

$$
\begin{aligned}
\ell(w, b, \sigma^2) &= \sum_{i=1}^n \ln \frac{1}{\sqrt{2\pi\sigma^2}}\, e^{-r_i^2/(2\sigma^2)}\\
&= -\frac{n}{2}\ln(2\pi\sigma^2) - \frac{\text{SSE}(w, b)}{2\sigma^2} .
\end{aligned}
$$

For any fixed $\sigma^2$ the first term does not depend on $w$ and $b$, and the second is largest when SSE is smallest. So the maximum-likelihood line is the least-squares line, whatever the noise level. Setting the derivative with respect to $\sigma^2$ to zero then gives $\hat\sigma^2 = \text{SSE}/n$, which for the four points is $0.4/4 = 0.1$. This estimate is biased low, because the line was chosen to make SSE small; dividing by $n - 2$ instead (in general $n$ minus the number of parameters) gives the unbiased estimate, 0.2 here.

![A straight line rising from left to right. At three inputs a Gaussian bell is drawn sideways, centred on the line, showing where y is likely to fall: all three bells have the same width sigma. A few data points sit near the line inside the bells.](figures/noise.svg)

*Figure 2. The model behind least squares: at every input, y is Gaussian around the line with the same spread.*

The derivation shows what the squares assume, and so what to use when the assumptions fail.

- If the noise has heavier tails, such as the Laplace distribution, maximum likelihood minimises the sum of absolute residuals, which resists outliers.
- If the noise variance differs from row to row, maximum likelihood weights each squared residual by $1/\sigma_i^2$. This is weighted least squares.
- If the noise of neighbouring rows is correlated, as in a time series, the product of separate densities is wrong and the method underestimates its own uncertainty.

> [!DEEPER] Going deeper
> **Gauss–Markov.** Normality is not needed for least squares to be a good estimator. If the errors have mean zero, equal variance and no correlation, the Gauss–Markov theorem says that the least-squares weights have the smallest variance among all unbiased estimators that are linear in $\mathbf y$. Normality matters for exact confidence intervals and t-tests on the weights.
>
> **A prior gives ridge.** Putting a Gaussian prior with mean zero on the weights and maximising the posterior instead of the likelihood adds $\lambda\|\mathbf w\|^2$ to SSE. This is ridge regression, derived in [the regularisation chapter](/bias-variance-and-regularization#ridge).

<Quiz id="q3" />

## Gradient descent on the same loss {#gradient-descent}

The closed form is the best tool when it is affordable. Gradient descent is the alternative when it is not: when there are too many features for a $d \times d$ system, when the data do not fit in memory, or when the model, like [logistic regression](/logistic-regression-and-linear-classifiers#gradient) or a neural network, has no closed form at all. Linear regression is the best place to learn it, because the answer it should reach is known exactly.

Gradient descent uses the loss with a factor one half, which cancels the 2 of the derivative:

$$
L(w, b) = \frac{1}{2n}\sum_{i=1}^n (\hat y_i - y_i)^2 .
$$

The [gradient](/linear-algebra-and-calculus-for-ml#gradient) has two components,

$$
\begin{aligned}
\frac{\partial L}{\partial w} &= \frac{1}{n}\sum_i (\hat y_i - y_i)\, x_i ,\\
\frac{\partial L}{\partial b} &= \frac{1}{n}\sum_i (\hat y_i - y_i) ,
\end{aligned}
$$

or $\nabla L = \tfrac1n \tilde X^\top(\tilde X\boldsymbol\theta - \mathbf y)$ for many features. Each step moves the parameters a distance proportional to the **learning rate** $\eta$ against the gradient:

$$
w \leftarrow w - \eta\,\frac{\partial L}{\partial w},\qquad b \leftarrow b - \eta\,\frac{\partial L}{\partial b} .
$$

Where the gradient is zero, the update stops changing anything, and the gradient is zero exactly where the normal equations hold. So when gradient descent converges, it converges to the closed-form solution.

**One step by hand.** Start the four points at $w = b = 0$ with $\eta = 0.05$. Every prediction is 0, so the errors $\hat y_i - y_i$ are −2, −3, −7 and −8, and

$$
\begin{aligned}
\frac{\partial L}{\partial b} &= \frac{-20}{4} = -5,\\
\frac{\partial L}{\partial w} &= \frac{-2 - 6 - 28 - 40}{4} = -19 .
\end{aligned}
$$

The step gives $w = 0 + 0.05 \times 19 = 0.95$ and $b = 0 + 0.05 \times 5 = 0.25$, and the loss falls from $126/8 = 15.75$ to 2.383. The program takes the same steps, many more of them, and then tries a larger learning rate.

```python title="gd.py"
import numpy as np

x = np.array([1.0, 2.0, 4.0, 5.0])
y = np.array([2.0, 3.0, 7.0, 8.0])

def gd(x, y, eta, steps):
    w = b = 0.0
    for _ in range(steps):
        e = w * x + b - y                       # prediction minus target
        w, b = w - eta * np.mean(e * x), b - eta * np.mean(e)
    return w, b, np.mean((w * x + b - y) ** 2) / 2

for steps in (1, 10, 100, 1000):
    print(f"raw x, eta 0.05, {steps:4d} steps: w = %.4f, b = %.4f, L = %.4f"
          % gd(x, y, 0.05, steps))
print("raw x, eta 0.17,  100 steps: L = %.3g" % gd(x, y, 0.17, 100)[2])

z = (x - x.mean()) / x.std()                    # standardised: mean 0, sd 1
wz, bz, L = gd(z, y, 1.0, 1)
print(f"standardised, eta 1, 1 step: w = {wz:.4f}, b = {bz:.4f}, L = {L:.4f}")
print(f"back on the raw scale: w = {wz / x.std():.4f}, "
      f"b = {bz - wz * x.mean() / x.std():.4f}")
```

```text output-of="gd.py"
raw x, eta 0.05,    1 steps: w = 0.9500, b = 0.2500, L = 2.3831
raw x, eta 0.05,   10 steps: w = 1.5495, b = 0.3897, L = 0.0539
raw x, eta 0.05,  100 steps: w = 1.5799, b = 0.2756, L = 0.0506
raw x, eta 0.05, 1000 steps: w = 1.6000, b = 0.2000, L = 0.0500
raw x, eta 0.17,  100 steps: L = 5.2e+08
standardised, eta 1, 1 step: w = 2.5298, b = 5.0000, L = 0.0500
back on the raw scale: w = 1.6000, b = 0.2000
```

Three things stand out in the first five lines. After 10 steps the loss is already within 0.004 of its minimum, 0.05, yet $b$ is still nearly twice its final value. After 100 steps $b$ is still 0.276. And a learning rate of 0.17, barely more than three times 0.05, makes the loss explode. Both effects come from the shape of the bowl.

**How large a step is safe.** For a bowl in one parameter, $L = \tfrac{c}{2}(w - w^*)^2$ with curvature $c$, one step multiplies the distance to the minimum by a fixed factor:

$$
w - w^* \leftarrow (1 - \eta c)(w - w^*) .
$$

The distance shrinks only if $|1 - \eta c| < 1$, that is, if $0 < \eta < 2/c$. At $\eta = 1/c$ a single step lands on the minimum; between $1/c$ and $2/c$ the iterates overshoot and bounce in; above $2/c$ they bounce out. With two parameters, the bowl has two curvatures, the eigenvalues of the [Hessian](/linear-algebra-and-calculus-for-ml#hessian) of $L$, which here is $\tfrac1n\tilde X^\top\tilde X$:

$$
\begin{aligned}
H &= \begin{pmatrix} 1 & 3\\ 3 & 11.5 \end{pmatrix},\\
\lambda_{\max} &= 12.30,\quad \lambda_{\min} = 0.203 .
\end{aligned}
$$

A safe step must satisfy $\eta < 2/12.30 = 0.163$, which 0.17 violates. With $\eta = 0.05$, the error along the shallow direction shrinks by a factor of only $1 - 0.05 \times 0.203 = 0.990$ per step, so it takes hundreds of steps to disappear. The ratio $\lambda_{\max}/\lambda_{\min} = 60.5$, the **condition number** of $H$, measures how stretched the bowl is; [the optimisers chapter](/gradient-descent-and-optimizers#stability) derives the general bound and the methods built to cope with stretched bowls.

<Quiz id="q4" />

<Quiz id="q5" />

## Feature scaling and the shape of the bowl {#scaling}

The bowl is stretched for two reasons. The mean of $x^2$, 11.5, is much larger than 1, the corresponding entry for $b$; and the mean of $x$, 3, is not zero, which couples $w$ and $b$ so that changing one changes the best value of the other. [Standardising](/ml-feature-engineering-and-encoding#three-scalers) the input removes both. With $z = (x - \bar x)/s$, where $s = \sqrt{10/4} = 1.581$ is the standard deviation of $x$ (dividing by $n$, as NumPy does by default), the column $z$ has mean 0 and mean square 1, and

$$
H = \frac1n\begin{pmatrix} n & \sum z_i\\ \sum z_i & \sum z_i^2 \end{pmatrix} = \begin{pmatrix} 1 & 0\\ 0 & 1 \end{pmatrix}.
$$

Both curvatures are 1, the bowl is round, and the gradient points straight at the minimum. By the one-parameter rule, $\eta = 1 = 1/c$ lands there in a single step, which is what the program's last two lines show: $w_z = 2.530$ and $b = \bar y = 5$. Converting back with $w = w_z/s$ and $b = \bar y - w\bar x$ gives 1.6 and 0.2 again.

![Two contour plots of the loss over the plane of the slope w and the intercept b. Left, raw x with η = 0.05: the contours are long thin ellipses, almost upright, and the gradient-descent path from the origin first runs quickly to the valley and then creeps down it to the minimum at w = 1.6, b = 0.2. Right, standardised x with η = 0.5: the contours are circles around the minimum at w = 2.53, b = 5, and the path is a straight line from the origin to the centre, halving the distance at every step](figures/bowls.svg)

*Figure 3. The four points with raw and with standardised input. The left panel stretches the b axis so that the slow creep is visible.*

Scaling changes the path and leaves the fitted line unchanged, because a linear model can absorb any rescaling of its inputs into its weights. That holds for plain least squares only. Once a penalty on the size of the weights is added, as in ridge and lasso, scaling changes the answer too, which is one more reason to standardise.

With many features the effect is much larger. A district's median income is a single-digit number while its population runs into the thousands, and the curvatures of the bowl follow the squares of those scales, so for the California data of [the last section](#california) the condition number is about $6 \times 10^{10}$, against 45 after standardising every column. This is why gradient descent on raw features is slow or unstable, and why standardising, with means and standard deviations learned on the training rows only, comes first. Nooral's version of this experiment uses 20 points with $x$ between 0 and 10. With raw input the two curvatures are 38.8 and 0.145, a ratio of 269, so a step must stay below 0.0515, and with $\eta = 0.01$ the parameters are still 1.76 away from the minimum after 120 epochs (passes over the training points).

<NooralReplay input="verify/nooral/gd-raw.json" label="Replay the raw input in Nooral" />

After standardising, both curvatures are 1, the closed form is $w^* = 1.38$, $b^* = 5.51$ with loss 0.363, and $\eta = 0.1$ comes within 0.0102 of it in 60 epochs.

<NooralReplay input="verify/nooral/gd-std.json" label="Replay the standardised input in Nooral" />

<Quiz id="q6" />

> [!NOORAL] Practice in Nooral
> - [The closed form against gradient descent](nooral:lesson/li-descent) races the two methods on raw and scaled input.
> - [One step of gradient descent](nooral:exercise/li-x-gd-step) asks for the new weights after a single update.
> - [The largest safe step](nooral:exercise/li-x-gd-lrmax) asks for the learning rate at which the iterates stop converging.
> - [Write a gradient-descent step](nooral:exercise/li-x-gd-code) has you write the update and tests it.

## Measuring the fit: MSE, RMSE, MAE and R² {#metrics}

A fitted model needs a number that says how well it predicts. Four are standard, all computed from the residuals $r_i = y_i - \hat y_i$:

$$
\begin{aligned}
\text{MSE} &= \frac1n\sum_i r_i^2 , & \text{RMSE} &= \sqrt{\text{MSE}} ,\\
\text{MAE} &= \frac1n\sum_i |r_i| , & R^2 &= 1 - \frac{\text{SSE}}{\text{SST}} ,
\end{aligned}
$$

where $\text{SST} = \sum_i (y_i - \bar y)^2$ is the total sum of squares, the SSE of always predicting the mean.

- **MSE** is the loss that least squares minimises, but its units are the square of the target's.
- **RMSE** is in the units of the target, so it reads as a typical error, weighted towards the large ones.
- **MAE** is the average size of a miss. RMSE is never smaller than MAE, and the gap grows when a few errors are much larger than the rest.
- **$R^2$** compares the model with the constant prediction $\bar y$: 1 means a perfect fit, 0 means no better than the mean.

For the four points, MSE $= 0.4/4 = 0.1$, RMSE $= 0.316$, MAE $= (0.2 + 0.4 + 0.4 + 0.2)/4 = 0.3$, and with SST $= 9 + 4 + 4 + 9 = 26$, $R^2 = 1 - 0.4/26 = 0.985$. On training data, a least-squares fit with an intercept always has $0 \le R^2 \le 1$, and with one feature $R^2$ equals the squared correlation $\rho^2$.

**R² can be negative.** On new data nothing keeps $R^2$ above zero. Suppose a model predicts 6, 4 and 2 for three test rows whose targets are 2, 4 and 6. Then SSE $= 16 + 0 + 16 = 32$, while the test targets' own mean, 4, would give SST $= 8$, so $R^2 = 1 - 32/8 = -3$. A negative test $R^2$ means the model predicts worse than the mean of the very data it is tested on. scikit-learn's `r2_score` uses that test mean, as here.

**R² has pitfalls.** On training data it never decreases when a feature is added, even a column of random noise, because the extra weight can always be set to zero. It depends on the spread of the targets: the same RMSE gives a higher $R^2$ on targets that vary more. And a high $R^2$ does not show that the form of the model is right, as the next section shows. Compare models by a metric on held-out data, the subject of [the evaluation chapter](/model-evaluation-and-validation#holdout).

> [!DEEPER] Going deeper
> **Adjusted R².** To penalise useless features on training data, adjusted $R^2 = 1 - (1 - R^2)\frac{n - 1}{n - d - 1}$ charges for each of the $d$ features. For the four points with $d = 1$ it is $1 - (0.4/26) \times 3/2 = 0.977$. It is a rough correction; cross-validation is the reliable one.
>
> **Which metric to optimise.** The constant that minimises MSE is the mean of the targets, and the constant that minimises MAE is their median. The same holds conditionally: least squares estimates the conditional mean of $y$, absolute loss its conditional median. A skewed target such as a price therefore gives different answers under the two losses.

<Quiz id="q7" />

## Reading the residuals {#residuals}

A metric condenses the errors into one number; a **residual plot** shows them, one dot per row, with the prediction across and the residual up. If the model has captured the structure of the data, the dots form a horizontal band around zero with no pattern. A pattern is the model telling you what it missed.

![Three small residual plots, each with the prediction across, the residual up and a dashed line at zero. Left: a band of dots of even width around zero, labelled no pattern. Middle: dots that are above zero at both ends and below it in the middle, forming a U, labelled a curve. Right: dots that spread out more and more as the prediction grows, labelled a funnel.](figures/residuals.svg)

*Figure 4. Three residual plots. Only the first one says that the model's form is adequate.*

- **A curve.** Residuals positive at both ends and negative in the middle, or the reverse, mean that the truth bends and the line cannot. Add a transformed feature, such as $x^2$ or $\log x$, as in [the next section](#polynomial).
- **A funnel.** Residuals whose spread grows with the prediction mean that the noise variance is not constant. Prices often behave this way. Predicting $\log y$ instead, or weighting the rows, usually helps; left alone, the weights are still unbiased but their reported uncertainty is wrong.
- **Isolated far points.** A few huge residuals are outliers. A point with an extreme input is more dangerous: it can pull the line towards itself so strongly that its own residual looks small.
- **Runs in time order.** Long runs of residuals with the same sign, when the rows are ordered in time, mean that the errors are correlated, which breaks the independence the likelihood assumed.

These are the assumptions of linear regression, and each pattern tests one of them: the mean of $y$ is linear in the parameters, the errors are independent, their variance is constant, and, for exact intervals, they are Gaussian. A fifth condition, that no feature is an exact combination of others, is needed for unique weights.

Nooral's regression topic fits a straight line where the truth bends and plots 90 test rows. Sorted by prediction into thirds, the mean residuals are 0.283, −0.358 and 0.195: positive, negative, positive, the U of Figure 4. Yet $R^2$ is 0.805 and RMSE 0.821, numbers that alone would look respectable.

<NooralReplay input="verify/nooral/eval-curve.json" label="Replay this residual plot in Nooral" />

<Quiz id="q8" />

## Curves with a linear model: polynomial features {#polynomial}

The word "linear" in linear regression refers to the parameters. The inputs may enter in any form, and the model

$$
\hat y = b + w_1 x + w_2 x^2
$$

is a straight line in the features $x$ and $x^2$, so the normal equations, the projection picture and every metric apply unchanged: add a column holding $x^2$ to $\tilde X$ and solve. The same trick covers $x^3$, $\log x$, $\sqrt x$ and products of two features, which [the feature engineering chapter](/ml-feature-engineering-and-encoding#interactions) builds with `PolynomialFeatures`. The program fits a line and a parabola to 60 points from a curved truth and prints the mean residual over thirds of the predictions, as in the residual plot.

```python title="poly.py"
import numpy as np
from sklearn.linear_model import LinearRegression
from sklearn.preprocessing import PolynomialFeatures

rng = np.random.default_rng(0)
x = rng.uniform(-3, 3, 60)
y = 1 + 0.5 * x + 0.4 * x**2 + rng.normal(0, 0.5, 60)    # the truth bends

for degree in (1, 2):
    X = PolynomialFeatures(degree, include_bias=False).fit_transform(x.reshape(-1, 1))
    m = LinearRegression().fit(X, y)
    p = m.predict(X)
    order = np.argsort(p)                                 # rows sorted by prediction
    thirds = [(y - p)[g].mean() for g in np.array_split(order, 3)]
    print(f"degree {degree}: weights {np.round(m.coef_, 3)}, b = {m.intercept_:.3f}, "
          f"R^2 = {m.score(X, y):.3f}")
    print("  mean residual by thirds:", np.round(thirds, 3))
```

```text output-of="poly.py"
degree 1: weights [0.427], b = 2.313, R^2 = 0.312
  mean residual by thirds: [ 0.394 -0.952  0.557]
degree 2: weights [0.488 0.365], b = 1.155, R^2 = 0.868
  mean residual by thirds: [ 0.077 -0.119  0.041]
```

The straight line explains only 31% of the squared spread, and its residuals show the U: positive in the lowest third of the predictions, strongly negative in the middle and positive again at the top. With the column $x^2$ added, $R^2$ rises to 0.868, the thirds are close to zero, and the weights 0.488 and 0.365 and the intercept 1.155 are close to the 0.5, 0.4 and 1 that generated the data.

Each extra power lets the curve bend once more, and the training error never rises with the degree, because a higher degree can always copy a lower one by setting a weight to zero. Past some degree the curve starts to follow the noise, and the error on new data rises: this is overfitting, the subject of [the bias-variance chapter](/bias-variance-and-regularization#overfitting). Powers of a raw input are also nearly collinear: on $x$ between 1 and 10, the columns $x^3$ and $x^4$ have a correlation of 0.993. Standardise $x$ before taking powers.

> [!NOORAL] Practice in Nooral
> - [Errors of a number](nooral:lesson/ev-regression) walks through MAE, RMSE, R² and the residual plot on four cases.
> - [R² of the line](nooral:exercise/li-x-ls-r2) asks for R² of a fitted line from its residuals.
> - [Choose the degree](nooral:exercise/li-x-poly-pick) asks which polynomial degree the residuals call for.
> - [A forecast for the valley farms](nooral:challenge/li-ch-harvest) asks you to build a regression model that beats a target error.

## California housing with scikit-learn {#california}

The California housing data describe 20,640 districts from the 1990 United States census. Each row has eight features: median income (MedInc, in tens of thousands of dollars), median house age (HouseAge), average rooms and bedrooms per household (AveRooms, AveBedrms), population, average occupancy (AveOccup), latitude and longitude. The target is the district's median house value in hundreds of thousands of dollars. The program splits the rows into 80% for training and 20% for testing, fits one model on median income alone and one on all eight features, and reports test metrics. The test rows play no part in fitting, so their metrics estimate how the model does on districts it has not seen, which is why the data are [split first](/what-is-machine-learning#split-first).

```python title="california.py"
import pandas as pd
from sklearn.datasets import fetch_california_housing
from sklearn.linear_model import LinearRegression
from sklearn.metrics import mean_absolute_error, r2_score, root_mean_squared_error
from sklearn.model_selection import train_test_split

X, y = fetch_california_housing(return_X_y=True, as_frame=True)
print("shape:", X.shape, " largest target:", y.max(), " rows at it:", (y == y.max()).sum())
X_tr, X_te, y_tr, y_te = train_test_split(X, y, test_size=0.2, random_state=0)

for cols in (["MedInc"], list(X.columns)):
    m = LinearRegression().fit(X_tr[cols], y_tr)
    p = m.predict(X_te[cols])
    print(f"{len(cols)} feature(s): test RMSE {root_mean_squared_error(y_te, p):.4f}, "
          f"MAE {mean_absolute_error(y_te, p):.4f}, R^2 {r2_score(y_te, p):.4f}, "
          f"train R^2 {m.score(X_tr[cols], y_tr):.4f}")
    if len(cols) == 1:
        new = m.predict(pd.DataFrame({"MedInc": [6.0]}))[0]
        print(f"  w = {m.coef_[0]:.4f}, b = {m.intercept_:.4f}, MedInc 6 -> {new:.4f}")
for name, coef in zip(X.columns, m.coef_):
    print(f"  {name:<10} {coef:+.6f}")
```

```text output-of="california.py"
shape: (20640, 8)  largest target: 5.00001  rows at it: 965
1 feature(s): test RMSE 0.8494, MAE 0.6352, R^2 0.4467, train R^2 0.4799
  w = 0.4203, b = 0.4432, MedInc 6 -> 2.9651
8 feature(s): test RMSE 0.7273, MAE 0.5351, R^2 0.5943, train R^2 0.6089
  MedInc     +0.433333
  HouseAge   +0.009293
  AveRooms   -0.098643
  AveBedrms  +0.593215
  Population -0.000008
  AveOccup   -0.004745
  Latitude   -0.421449
  Longitude  -0.434166
```

**Median income alone.** The slope 0.420 says that each extra 10,000 dollars of median income adds about 42,000 dollars to the predicted median house value. A district with median income 6, that is 60,000 dollars, gets $0.4432 + 0.4203 \times 6 = 2.965$, about 296,500 dollars. The test RMSE of 0.849 means typical errors of about 85,000 dollars, and the test $R^2$ is 0.447.

**All eight features.** The test RMSE falls to 0.727 and $R^2$ rises to 0.594. The training $R^2$, 0.609, is barely higher, so the model is not overfitting; it is too simple for the data, a high-bias model in the language of [the bias-variance chapter](/bias-variance-and-regularization#decomposition).

**Reading the weights.** Each weight is a change per unit with the other features held fixed, and three of them show why that needs care.

- AveRooms gets −0.099 and AveBedrms +0.593. The two columns rise and fall together, so the model can trade weight between them; neither number is the effect of building one more room.
- Population gets −0.000008 per person, which looks negligible only because districts have thousands of people. A weight's size depends on the feature's units, so compare weights only after standardising.
- Latitude and longitude both get about −0.43: predicted value falls towards the north and towards the east. A linear model can only tilt one plane across the map, while house prices form clusters along the coast. [k-nearest neighbours](/k-nearest-neighbours#weighted) and [random forests](/from-branches-to-forests-decision-trees-and-random-forests-in-python#random-forest) capture such shapes.

**The cap.** The largest target, 5.00001, occurs in 965 districts: every value above about 500,000 dollars was recorded as that cap. For these districts the model learns from a number below the true value, and a residual plot shows them as a straight diagonal edge of points. A careful analysis drops the capped rows or uses a model meant for censored targets.

**Problem.** A colleague adds a ninth column, an exact copy of MedInc, and refits the eight-feature model. What happens to the normal equations, to the two MedInc weights and to the test predictions?

> [!SOLUTION] Show solution
>
> 1. Two columns of $\tilde X$ are equal, so $\tilde X$ has rank one less than its number of columns, and $\tilde X^\top\tilde X$ is singular. The normal equations have infinitely many solutions.
>
> 2. Every solution gives the two copies weights $w_a$ and $w_b$ with $w_a + w_b = 0.433333$, since only the sum affects the predictions. The other weights are unchanged.
>
> 3. `LinearRegression` returns the solution of smallest length, which splits the weight equally: 0.2167 for each copy.
>
> 4. The predictions, and so the test RMSE of 0.7273, are unchanged. Only the reading of the weights changes: neither copy's weight is the effect of income.

The same straight line returns throughout the series. [Gradient descent and its descendants](/gradient-descent-and-optimizers) take the update of this chapter to stochastic gradients, momentum and Adam. [Regularisation](/bias-variance-and-regularization#ridge) adds a penalty to the normal equations to handle collinear features and overfitting. And [logistic regression](/logistic-regression-and-linear-classifiers#sigmoid) passes the same weighted sum through a sigmoid to predict a class instead of a number.
