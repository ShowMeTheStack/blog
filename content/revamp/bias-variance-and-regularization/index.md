---
title: "Overfitting, the Bias-Variance Trade-off and Regularisation"
slug: "bias-variance-and-regularization"
date: "2026-12-14"
updated: "2026-12-14"
description: "Why a model that fits its training data perfectly can predict badly, how the expected error splits into bias, variance and noise, and how ridge, the lasso and the elastic net trade a little bias for much less variance, with the penalty strength chosen by cross-validation."
tags: [machine-learning, overfitting, bias-variance, learning-curves, ridge-regression, lasso, elastic-net, regularization, hyperparameter-search, scikit-learn]
series: "Machine Learning with Python"
series_order: 14
teaches: [overfitting-underfitting, polynomial-regression-overfit, bias-variance-decomposition, learning-curves, validation-curves, ridge-regression, ridge-closed-form, ridge-as-map-gaussian-prior, lasso, lasso-sparsity-geometry, soft-thresholding, elastic-net, regularization-path, lasso-selection, hyperparameter-search-grid-random, early-stopping-as-regularization]
mentions: [polynomial-regression-as-linear-model, normal-equation, least-squares-derivation, mse-rmse-r2, maximum-likelihood-estimation, map-estimation, gaussian-distribution, kfold-cross-validation, nested-cv, model-selection-by-cv, standard-minmax-robust-scaling, sklearn-pipelines, gradient-descent-update, eigenvalues-eigenvectors, svd-intuition, knn-regression, choosing-k, overfitting-and-pruning, bagging-variance-reduction, early-stopping, weight-decay-l2, adamw-decoupled-weight-decay]
prerequisites: [introduction-to-linear-and-logistic-regression-in-python, model-evaluation-and-validation, probability-and-statistics-for-ml]
merged_from: []
---

A model is trained on one sample of data and then used on new data. If it is too rigid, it misses the pattern in both. If it is too flexible, it also learns the accidents of its own sample, scores very well on the rows it has seen and badly on new ones. This chapter measures both failures on one small example, splits the expected test error into three parts that explain them, shows how to read the two failures from learning curves, and then turns to regularisation: penalties on the weights (ridge, the lasso and the elastic net) that make a flexible model behave like a simpler one, with the penalty strength chosen by cross-validation.

**Prerequisites:** [linear regression](/introduction-to-linear-and-logistic-regression-in-python), including polynomial features and the normal equations; [cross-validation](/model-evaluation-and-validation#cross-validation); and the Gaussian distribution and maximum likelihood from [probability and statistics](/probability-and-statistics-for-ml).

## Underfitting and overfitting {#overfitting}

Twelve training points lie on the curve $y = \sin x$ for $x$ between −3 and 3, each pushed up or down by Gaussian noise with standard deviation 0.25. Sixty more points from the same curve, with their own noise, are kept aside as a test set. We fit polynomials of degree 1 to 11 by least squares. A polynomial is still a linear model: the features are $u, u^2, \dots, u^d$, and least squares finds their weights exactly as it does for any other features, as in [the regression chapter](/introduction-to-linear-and-logistic-regression-in-python#polynomial). Here $u = x/3$, which keeps every power between −1 and 1.

The noise sets a floor. Even the true curve has a mean squared error of $0.25^2 = 0.0625$ on fresh points, on average, because no model can predict the noise. A test error near 0.0625 is as good as it gets; a training error far below it means the model has learned some of the noise. The program reads the twelve training points and the sixty test points from two small CSV files and prints both errors for every degree.

```python title="poly.py"
import numpy as np

tr = np.loadtxt("data/sine-train.csv", delimiter=",", skiprows=1)
te = np.loadtxt("data/sine-test.csv", delimiter=",", skiprows=1)

def powers(x, d):                  # columns 1, u, u^2, ..., u^d with u = x/3
    return np.vander(x / 3, d + 1, increasing=True)

print("degree  train MSE    test MSE  largest |w|")
for d in range(1, 12):
    w = np.linalg.lstsq(powers(tr[:, 0], d), tr[:, 1], rcond=None)[0]
    mse_tr = np.mean((powers(tr[:, 0], d) @ w - tr[:, 1]) ** 2)
    mse_te = np.mean((powers(te[:, 0], d) @ w - te[:, 1]) ** 2)
    print(f"{d:6d} {mse_tr:10.4f} {mse_te:11.4f} {np.abs(w[1:]).max():12.1f}")
```

```text output-of="poly.py"
degree  train MSE    test MSE  largest |w|
     1     0.0795      0.2804          1.7
     2     0.0717      0.2566          1.7
     3     0.0210      0.0782          2.8
     4     0.0141      0.1683          2.8
     5     0.0134      0.2546          2.6
     6     0.0115      1.0252         11.3
     7     0.0084      9.7099         58.8
     8     0.0042     95.3065        200.8
     9     0.0042    169.9553        199.4
    10     0.0000  35626.4995       8991.2
    11     0.0000  38643.2104       8926.0
```

The table shows both failures.

- **Underfitting.** The straight line (degree 1) cannot bend, so it misses the shape of the sine. Its test error, 0.2804, is about 4.5 times the noise floor. Its training error, 0.0795, is low partly by luck: the twelve training inputs happen to lie between −2.32 and 2.25, away from the ends of the interval where the sine bends back, while some test points lie near those ends. On the 300 points of the [learning curves](#curves), a straight line has training and validation errors near 0.25. The model is too simple for the pattern, and more data would not fix that.
- **A good fit.** Degree 3 has the lowest test error, 0.0782, close to the floor of 0.0625.
- **Overfitting.** From degree 4 on, the training error keeps falling while the test error climbs. Degree 11 has 12 weights for 12 points, so it passes through every training point: its training error is 0 and its test error is 38643. Most of that number comes from the 13 test points that lie outside the range of the training inputs, where nothing holds the polynomial down; on the 47 test points between −2.32 and 2.25 its error is 3.8, still about sixty times the noise floor. Between the points the curve swings wildly to reach each noisy value.

Two facts in the table hold in general. First, the training error never rises with the degree: a degree-$(d+1)$ polynomial can copy any degree-$d$ one by setting its last weight to 0, so its best fit is at least as good on the training points. The training error is therefore useless for choosing the degree. Second, the largest weight grows from 2.8 at degree 3 to 8926 at degree 11. Overfitted polynomials balance huge positive and negative weights against each other, and a small change in $x$ or in the data moves the prediction a long way. Regularisation, later in this chapter, attacks exactly these large weights.

![Twelve orange training points and sixty small grey test points scattered around a dashed sine curve between x = −3 and x = 3. A straight blue line, the degree 1 fit, cuts through them and misses both bends. A green curve, the degree 3 fit, follows the sine closely. A red curve, the degree 11 fit, passes through every orange point but shoots off the top and bottom of the plot between them. The legend gives the test errors: 0.280, 0.078 and 38643.](figures/poly-fits.svg)

*Figure 1. Fits of degree 1, 3 and 11 to the same twelve points. Only degree 3 follows the curve the points came from.*

Nooral, which runs in the browser and sends nothing anywhere, draws these twelve points and steps through the degrees one at a time, with the same errors.

<NooralReplay input="verify/nooral/poly-overfit.json" label="Replay the degrees in Nooral" />

<Quiz id="q1" />

## The bias-variance decomposition {#decomposition}

The training points were one random sample. A different sample of twelve points would give a different degree-11 curve, wild in different places, while the straight line would barely move. The error of a model on new data therefore has two sources besides the noise: how far its predictions are from the truth on average over training samples, and how much they change from one sample to the next. The decomposition below makes that exact for squared error.

**Setting.** The data come from $y = f(x) + \varepsilon$, where $f$ is the true function and the noise $\varepsilon$ has mean 0 and variance $\sigma^2$. A training set $D$ is drawn at random and gives a fitted model $\hat f_D$. Fix one test input $x_0$ and write $f = f(x_0)$, $\hat f = \hat f_D(x_0)$ and $\bar f = \mathbb{E}_D[\hat f]$, the average prediction over training sets. The test target is $y_0 = f + \varepsilon$, with fresh noise that is independent of $D$.

> [!THEOREM] Bias-variance decomposition
> $$
> \begin{aligned}
> \mathbb{E}\big[(y_0 - \hat f)^2\big] &= \underbrace{(f - \bar f)^2}_{\text{bias}^2}\\
> &\quad + \underbrace{\mathbb{E}\big[(\hat f - \bar f)^2\big]}_{\text{variance}} + \underbrace{\sigma^2}_{\text{noise}}
> \end{aligned}
> $$
> where the expectation is over the training set and the test noise.

> [!PROOF]
> Write $y_0 - \hat f = (f - \hat f) + \varepsilon$ and expand the square:
>
> $$
> \begin{aligned}
> \mathbb{E}[(y_0 - \hat f)^2] &= \mathbb{E}[(f - \hat f)^2]\\
> &\quad + 2\,\mathbb{E}[\varepsilon]\,\mathbb{E}[f - \hat f]\\
> &\quad + \mathbb{E}[\varepsilon^2]\\
> &= \mathbb{E}[(f - \hat f)^2] + \sigma^2.
> \end{aligned}
> $$
>
> The middle term splits into a product because $\varepsilon$ is independent of $D$, and it vanishes because $\mathbb{E}[\varepsilon] = 0$. Now add and subtract $\bar f$:
>
> $$
> \begin{aligned}
> &\mathbb{E}[(f - \hat f)^2]\\
> &= \mathbb{E}[(f - \bar f + \bar f - \hat f)^2]\\
> &= (f - \bar f)^2\\
> &\quad + 2(f - \bar f)\,\mathbb{E}[\bar f - \hat f]\\
> &\quad + \mathbb{E}[(\bar f - \hat f)^2].
> \end{aligned}
> $$
>
> $f - \bar f$ is a constant, and $\mathbb{E}[\bar f - \hat f] = 0$ by the definition of $\bar f$, so the cross term is 0. What remains is bias² plus variance.

**Bias** is the error of the average model: the systematic part that remains whatever the sample, such as a shape the model family cannot represent. **Variance** measures how much the fitted model depends on the particular sample. **Noise** is the part no model can remove. Averaging the identity over test inputs gives the same split for the expected test mean squared error.

**A small example.** At some $x_0$ the true value is $f = 1.0$ and $\sigma^2 = 0.0625$. Suppose there are only five possible training sets, all equally likely, and they give the predictions 0.8, 1.2, 1.0, 1.4 and 1.1. Their mean is $\bar f = 1.1$, so the bias is $1.0 - 1.1 = -0.1$ and bias² is 0.01. The deviations from the mean are −0.3, 0.1, −0.1, 0.3 and 0, so the variance is $(0.09 + 0.01 + 0.01 + 0.09 + 0)/5 = 0.04$. The expected squared error at $x_0$ is $0.01 + 0.04 + 0.0625 = 0.1125$.

**A simulation.** The program keeps the twelve training inputs fixed (evenly spaced from −3 to 3) and draws 5000 training sets that differ only in their noise. For each degree it fits all of them, predicts at 61 test inputs, and measures bias² and variance across the 5000 fits. As a check of the theorem it also measures the error directly against fresh noisy targets.

```python title="biasvar.py"
import numpy as np

rng = np.random.default_rng(0)
sigma, R = 0.25, 5000                   # noise sd, number of training sets
x = np.linspace(-3, 3, 12)              # the 12 training inputs stay fixed
x0 = np.linspace(-3, 3, 61)             # test inputs
f0 = np.sin(x0)                         # the true curve there

def powers(x, d):
    return np.vander(x / 3, d + 1, increasing=True)

print("degree  bias^2  variance  noise    sum  measured")
for d in (1, 3, 5, 7, 9, 11):
    Y = np.sin(x) + rng.normal(0, sigma, (R, x.size))  # R noisy training sets
    W = np.linalg.lstsq(powers(x, d), Y.T, rcond=None)[0]
    pred = (powers(x0, d) @ W).T                       # R rows of predictions
    bias2 = np.mean((pred.mean(axis=0) - f0) ** 2)
    var = np.mean(pred.var(axis=0))
    y0 = f0 + rng.normal(0, sigma, pred.shape)         # fresh noisy targets
    mse = np.mean((y0 - pred) ** 2)
    print(f"{d:6d} {bias2:7.4f} {var:9.4f} {sigma**2:6.4f} "
          f"{bias2 + var + sigma**2:6.4f} {mse:9.4f}")
```

```text output-of="biasvar.py"
degree  bias^2  variance  noise    sum  measured
     1  0.1863    0.0096 0.0625 0.2584    0.2585
     3  0.0042    0.0182 0.0625 0.0849    0.0848
     5  0.0000    0.0272 0.0625 0.0898    0.0899
     7  0.0000    0.0402 0.0625 0.1027    0.1024
     9  0.0000    0.0828 0.0625 0.1453    0.1449
    11  0.0005    2.0754 0.0625 2.1384    2.1405
```

In every row the sum of the three parts agrees with the measured error to within the simulation's sampling error. Almost all of the straight line's reducible error is bias (0.1863), with a small variance (0.0096). By degree 5 the bias is gone, since a degree-5 polynomial follows a sine closely on this interval, but the variance keeps growing with every weight added, to 2.0754 at degree 11. (The 0.0005 bias at degree 11 is sampling error. The exact bias² is about $10^{-13}$, since the average of the fits is the polynomial through the twelve noiseless points, but the mean of 5000 very noisy fits is not exactly that average, and the squared gap is expected to be about the variance divided by 5000, here 0.0004.) The total is smallest at degree 3, where the falling bias and the rising variance balance. This is the **bias-variance trade-off**: making a model more flexible lowers its bias and raises its variance, and the best test error lies in between.

![Error against polynomial degree 1, 3, 5, 7 and 9. The bias-squared curve starts high at degree 1 and drops to zero by degree 5. The variance curve starts low and rises steadily. A dashed horizontal line marks the noise. The expected test error, their sum, is U-shaped with its lowest point at degree 3.](figures/bias-variance.svg)

*Figure 2. The three parts of the expected test error for the twelve-point sine at the degrees of the simulation, computed exactly from the least-squares formulas.*

The same trade-off appears with other knobs. In k-nearest-neighbour regression, which predicts the mean of the $k$ nearest training targets, the variance of the prediction is exactly $\sigma^2/k$ when the training inputs are fixed. One neighbour copies the noise of a single point (variance $\sigma^2$); 25 neighbours average it away (variance $\sigma^2/25$) but reach out to points where $f$ is different, which adds bias. Small $k$ is the flexible end, as the [k-nearest-neighbours chapter](/k-nearest-neighbours#choosing-k) shows. A decision tree grown to full depth has low bias and high variance, and limiting its depth moves it the other way; averaging many trees, as [random forests](/from-branches-to-forests-decision-trees-and-random-forests-in-python#bagging) do, removes much of the variance while keeping roughly the low bias of a single deep tree.

> [!DEEPER] Going deeper: exact variance, classification and double descent
>
> - **Variance grows by $\sigma^2/n$ per weight.** For least squares with $p$ weights and fixed inputs, the predictions at the training inputs are $H\mathbf y$ with the hat matrix $H = X(X^\top X)^{-1}X^\top$, so their covariance is $\sigma^2 H H^\top = \sigma^2 H$. The average variance over the $n$ training inputs is $\sigma^2 \operatorname{tr}(H)/n = \sigma^2 p/n$, because the trace of a projection is its rank. For degree 3 with 12 points this is $0.0625 \cdot 4/12 = 0.0208$; every extra weight adds $0.0625/12 = 0.0052$. The simulation averages over test inputs instead, which gives slightly different values.
> - **Classification.** For the zero-one loss of classification there is no additive split of this form: a high-variance classifier can be right more often than its average model when that average is on the wrong side of the boundary. Several definitions of bias and variance for this loss exist, and none adds up as neatly. The intuition (rigid models underfit, flexible ones vary) still holds.
> - **Double descent.** Very large models, such as neural networks with more weights than training rows, can show a second descent: the test error peaks near the point where the model can just interpolate the training data ($p \approx n$, degree 11 here) and falls again as the number of weights grows far beyond it. A common explanation is that among all the interpolating solutions the training method finds one with a small norm. The decomposition above still holds; what changes is that variance need not keep growing with size.

<Quiz id="q2" />

## Learning curves and validation curves {#curves}

On real data the true function is unknown, so bias and variance cannot be computed. Two plots diagnose them from training and validation errors alone.

A **learning curve** plots the training error and the cross-validated validation error against the number of training rows. A **validation curve** plots the same two errors against a setting that controls flexibility, such as the degree, with the training size fixed.

![Two learning curves, error against the number of training rows. Top, high bias: the training error rises and the validation error falls, and the two meet at a level well above the dashed noise floor; the gap between them is small. Bottom, high variance: the training error stays below the noise floor and the validation error starts very high; a wide gap between them narrows slowly as rows are added.](figures/learning-curves.svg)

*Figure 3. The two shapes of a learning curve. With high bias both errors settle high; with high variance a wide gap closes slowly.*

The training error usually rises with more rows, since a few rows are easy to fit exactly, and the validation error falls. How they end tells you what is wrong.

| Symptom | Diagnosis | What helps | What does not help |
|---|---|---|---|
| both errors high and close, well above the noise floor | high bias | more flexible model, better features, weaker regularisation | more rows |
| training error low, validation error much higher | high variance | more rows, simpler model, stronger regularisation, fewer features | a more flexible model |

The program behind the next numbers draws 300 points from the noisy sine with noise standard deviation 0.3, so the floor is $0.3^2 = 0.09$, and uses 5-fold cross-validation. For a straight line, the training and validation errors end at 0.2477 and 0.2492 with 240 training rows: almost no gap, but far above 0.09. That is high bias, and more rows would not help. For a degree-15 polynomial with 20 training rows, the training error is 0.0380, already below the floor, while the validation error is 6821. With 240 rows the two errors are 0.0815 and 0.0929. That is high variance, and the shrinking gap shows that more rows cure it.

The validation curve over the degree has its lowest validation error, 0.0888, at degree 5. Degrees 7 and 3 are close behind at 0.0897 and 0.0903, while degree 1 has 0.2492 and degree 15 has 0.0929. With 240 rows per fit the flexible end does far less damage than with 12, which is the learning curve's lesson again.

<details><summary>Full program: learning and validation curves</summary>

```python title="curves.py"
import numpy as np
from sklearn.linear_model import LinearRegression
from sklearn.model_selection import KFold, learning_curve, validation_curve
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import PolynomialFeatures, StandardScaler

rng = np.random.default_rng(0)
X = rng.uniform(-3, 3, (300, 1))
y = np.sin(X[:, 0]) + rng.normal(0, 0.3, 300)       # noise variance 0.09
folds = KFold(5, shuffle=True, random_state=0)
poly = lambda d: make_pipeline(PolynomialFeatures(d, include_bias=False),
                               StandardScaler(), LinearRegression())
mse = "neg_mean_squared_error"

for d in (1, 15):
    sizes, tr, va = learning_curve(poly(d), X, y, cv=folds, scoring=mse,
                                   train_sizes=[20, 40, 80, 160, 240])
    for m, a, b in zip(sizes, -tr.mean(axis=1), -va.mean(axis=1)):
        print(f"degree {d:2d}, {m:3d} rows: train {a:.4f}  validation {b:.4f}")

degrees = [1, 2, 3, 4, 5, 7, 10, 15]
tr, va = validation_curve(poly(1), X, y, cv=folds, scoring=mse,
                          param_name="polynomialfeatures__degree", param_range=degrees)
for d, a, b in zip(degrees, -tr.mean(axis=1), -va.mean(axis=1)):
    print(f"degree {d:2d}: train {a:.4f}  validation {b:.4f}")
```

```text output-of="curves.py"
degree  1,  20 rows: train 0.2671  validation 0.2817
degree  1,  40 rows: train 0.2763  validation 0.2542
degree  1,  80 rows: train 0.2285  validation 0.2515
degree  1, 160 rows: train 0.2487  validation 0.2500
degree  1, 240 rows: train 0.2477  validation 0.2492
degree 15,  20 rows: train 0.0380  validation 6821.0482
degree 15,  40 rows: train 0.0521  validation 0.3366
degree 15,  80 rows: train 0.0625  validation 0.1014
degree 15, 160 rows: train 0.0835  validation 0.0991
degree 15, 240 rows: train 0.0815  validation 0.0929
degree  1: train 0.2477  validation 0.2492
degree  2: train 0.2461  validation 0.2495
degree  3: train 0.0868  validation 0.0903
degree  4: train 0.0863  validation 0.0908
degree  5: train 0.0838  validation 0.0888
degree  7: train 0.0829  validation 0.0897
degree 10: train 0.0826  validation 0.0916
degree 15: train 0.0815  validation 0.0929
```

</details>

> [!NOORAL] Practice in Nooral
> - [Bias, variance and learning curves](nooral:topic/eval-learning-curve) draws the curves for a line, a depth-4 tree and a full tree on a noisy sine; predict the diagnosis before the last step.
> - [Validation curves](nooral:topic/eval-validation-curve) sweeps a tree's depth or the k of k-NN and marks where the validation score turns down.
> - [Bias, variance and the curves that show them](nooral:lesson/ev-bias-variance) is a short lesson with checks along the way.

<Quiz id="q3" />

## Ridge regression {#ridge}

The degree-11 fit had weights in the thousands. **Ridge regression** adds a penalty on the squared size of the weights to the least-squares cost:

$$
J(\mathbf w) = \lVert \mathbf y - X\mathbf w \rVert^2 + \lambda \lVert \mathbf w \rVert^2,
$$

where $\lambda \ge 0$ sets the strength. A large weight now has to earn its place by reducing the squared error by more than it adds to the penalty. The intercept is left out of the penalty: shifting all targets by a constant should shift the predictions by the same constant. In practice the features and targets are centred, the weights are fitted without an intercept, and the intercept is recovered as $b = \bar y - \bar{\mathbf x}^\top \mathbf w$. Here the squared errors are summed, as in scikit-learn's `Ridge`, whose `alpha` is this $\lambda$; with a mean instead of a sum, $\lambda$ would be divided by $n$.

**The closed form.** The gradient of $J$ is $-2X^\top(\mathbf y - X\mathbf w) + 2\lambda \mathbf w$. Setting it to zero gives

$$
\begin{aligned}
(X^\top X + \lambda I)\,\mathbf w &= X^\top \mathbf y,\\
\mathbf w &= (X^\top X + \lambda I)^{-1} X^\top \mathbf y.
\end{aligned}
$$

For $\lambda > 0$ this matrix is always invertible: for any $\mathbf v \ne \mathbf 0$, $\mathbf v^\top (X^\top X + \lambda I)\mathbf v = \lVert X\mathbf v\rVert^2 + \lambda \lVert \mathbf v\rVert^2 > 0$. The [normal equations](/introduction-to-linear-and-logistic-regression-in-python#normal-equations) fail when $X^\top X$ is singular, that is, when there are more features than rows or when one feature is a combination of others. Ridge has a unique solution in both cases. Hoerl and Kennard introduced it in 1970 for the nearly singular case, where $X^\top X$ is ill-conditioned and the least-squares weights are huge and unstable.

**A tiny example.** Fit a line through the origin, $\hat y = wx$, to $x = (1, 2, 3)$ and $y = (1, 3, 5)$. With one weight the closed form reads $w = \sum x_i y_i / (\sum x_i^2 + \lambda)$. Here $\sum x_i y_i = 22$ and $\sum x_i^2 = 14$, so least squares gives $w = 22/14 = 1.571$, and ridge with $\lambda = 8$ gives $w = 22/22 = 1$.

**The two limits.** As $\lambda \to 0$ ridge becomes least squares. As $\lambda \to \infty$ every weight goes to 0 and the model predicts $\bar y$ everywhere. In between, the training error never falls as $\lambda$ grows, since a larger penalty buys smaller weights at the cost of fit; the test error typically falls first and rises later. The program fits ridge to the degree-11 features of the twelve sine points, solves the closed form with NumPy and compares it with scikit-learn.

```python title="ridge.py"
import numpy as np
from sklearn.linear_model import Ridge

tr = np.loadtxt("data/sine-train.csv", delimiter=",", skiprows=1)
te = np.loadtxt("data/sine-test.csv", delimiter=",", skiprows=1)
feats = lambda x: np.vander(x / 3, 12, increasing=True)[:, 1:]   # u .. u^11
X, y, Xt, yt = feats(tr[:, 0]), tr[:, 1], feats(te[:, 0]), te[:, 1]

xm, ym = X.mean(axis=0), y.mean()        # centre: the intercept is not penalised
Xc, yc = X - xm, y - ym
print("lambda  train MSE  test MSE  largest |w|  same as Ridge")
for lam in (0.0001, 0.01, 0.1, 1, 10):
    w = np.linalg.solve(Xc.T @ Xc + lam * np.eye(11), Xc.T @ yc)
    b = ym - xm @ w
    sk = Ridge(alpha=lam).fit(X, y)
    same = np.allclose(np.r_[w, b], np.r_[sk.coef_, sk.intercept_])
    mse_tr = np.mean((X @ w + b - y) ** 2)
    mse_te = np.mean((Xt @ w + b - yt) ** 2)
    print(f"{lam:6g} {mse_tr:10.4f} {mse_te:9.4f} {np.abs(w).max():12.2f}  {same}")
```

```text output-of="ridge.py"
lambda  train MSE  test MSE  largest |w|  same as Ridge
0.0001     0.0104    3.5979         4.50  True
  0.01     0.0135    0.4311         2.46  True
   0.1     0.0336    0.1227         2.00  True
     1     0.1250    0.2048         1.21  True
    10     0.4843    0.4215         0.37  True
```

All eleven weights are still in the model, yet with $\lambda = 0.1$ the test error drops from 38643 to 0.1227 and the largest weight from 8926 to 2.00. The training error rises steadily with $\lambda$, from 0.0104 to 0.4843, while the test error is lowest in the middle. With ridge, controlling the variance comes down to choosing $\lambda$. Strong penalties ($\lambda = 10$) underfit: the weights are so small that the curve is nearly flat.

**Scale the features first.** The penalty treats all weights alike, but a weight's size depends on its feature's units. A distance in kilometres needs a weight 1000 times larger than the same distance in metres, so its penalty is $10^6$ times larger and ridge shrinks it far harder. Standardise the features before ridge, the lasso or the elastic net (penalties are one of the [reasons models care about scaling](/ml-feature-engineering-and-encoding#which-models)), and do it inside a pipeline so that the means and standard deviations come from the training folds only. (The powers of $u$ above all lie between −1 and 1, and the program uses them as they are. Standardising them first would change which curves ridge prefers, because it changes what counts as a large weight.)

**Ridge as a MAP estimate.** Suppose the noise is Gaussian, $\mathbf y \mid \mathbf w \sim \mathcal N(X\mathbf w, \sigma^2 I)$, and before seeing data we believe the weights are small: $\mathbf w \sim \mathcal N(\mathbf 0, \tau^2 I)$. The [maximum a posteriori (MAP) estimate](/probability-and-statistics-for-ml#map) maximises the posterior $p(\mathbf w \mid \mathbf y) \propto p(\mathbf y \mid \mathbf w)\,p(\mathbf w)$, so it minimises the negative log:

$$
\begin{aligned}
-\ln p(\mathbf w \mid \mathbf y) &= \frac{\lVert \mathbf y - X\mathbf w\rVert^2}{2\sigma^2}\\
&\quad + \frac{\lVert \mathbf w\rVert^2}{2\tau^2} + \text{const}.
\end{aligned}
$$

Multiplying by $2\sigma^2$ gives the ridge cost with $\lambda = \sigma^2/\tau^2$. Noisy data (large $\sigma^2$) or a tight prior (small $\tau^2$) both call for a stronger penalty. With a prior variance ten times the noise variance, $\lambda = 0.1$. Least squares is the maximum-likelihood estimate; ridge adds the prior.

> [!DEEPER] Going deeper: what ridge does in the directions of the data
>
> Write the centred feature matrix as $X = U S V^\top$ (its singular value decomposition, with singular values $s_j$). Then the ridge predictions are
>
> $$
> X\mathbf w = \sum_j \mathbf u_j \,\frac{s_j^2}{s_j^2 + \lambda}\,\mathbf u_j^\top \mathbf y.
> $$
>
> Least squares has factor 1 in every direction. Ridge keeps directions in which the data vary a lot ($s_j^2 \gg \lambda$) and shrinks directions in which they barely vary ($s_j^2 \ll \lambda$), which are exactly the directions where least-squares weights are poorly determined and swing from sample to sample. The sum of the factors, $\sum_j s_j^2/(s_j^2 + \lambda)$, is the **effective number of parameters**: it equals the number of features at $\lambda = 0$ and falls toward 0 as $\lambda$ grows. A direction with $s_j^2 = \lambda$ is shrunk by half.
>
> In gradient descent the ridge penalty appears as **weight decay**: the gradient step on $\frac{1}{2}\lambda\lVert\mathbf w\rVert^2$ multiplies the weights by $1 - \eta\lambda$ before the data gradient is applied. For plain gradient descent the two are the same thing; for adaptive optimisers such as Adam they are not, which is why AdamW applies the decay separately ([training deep networks](/training-deep-networks#weight-decay); the optimiser itself is in [the optimisers chapter](/gradient-descent-and-optimizers#adamw)).

<Quiz id="q4" />

## The lasso {#lasso}

Ridge makes weights small but leaves every one of them non-zero. Often we would like the model to drop features altogether, both to simplify it and to learn which features matter. The **lasso** (least absolute shrinkage and selection operator) penalises the sum of absolute values instead:

$$
\begin{aligned}
J(\mathbf w) &= \frac{1}{2n}\lVert \mathbf y - X\mathbf w \rVert^2 + \lambda \lVert \mathbf w \rVert_1,\\
\lVert \mathbf w\rVert_1 &= \sum_j |w_j|.
\end{aligned}
$$

This is scikit-learn's scaling, with `alpha` equal to $\lambda$. The absolute value has a corner at 0, so the cost is not differentiable there and there is no closed form. Solvers such as coordinate descent update one weight at a time, and each update has a closed form, derived next.

**Soft thresholding.** Take one weight with the cost $g(w) = \frac12 (w - z)^2 + t\,|w|$, where $z$ is the value the weight would take without the penalty and $t \ge 0$.

- If the minimum is at some $w > 0$, then $g'(w) = w - z + t = 0$ gives $w = z - t$, which is positive only when $z > t$.
- If it is at some $w < 0$, then $w - z - t = 0$ gives $w = z + t$, which is negative only when $z < -t$.
- If $|z| \le t$, neither case applies and the minimum is at $w = 0$, the corner.

Together:

$$
S(z, t) = \operatorname{sign}(z)\,\max(|z| - t,\ 0).
$$

The soft-threshold operator moves $z$ toward 0 by $t$ and stops at 0. With $t = 1$, $z = 3.03$ becomes 2.03 and $z = 0.64$ becomes exactly 0.

**Orthonormal features.** When the columns of $X$ are orthonormal ($X^\top X = I$), the least-squares weights are $\mathbf z = X^\top \mathbf y$ and $\frac12\lVert \mathbf y - X\mathbf w\rVert^2 = \frac12 \lVert \mathbf w - \mathbf z\rVert^2 + \text{const}$. The lasso cost (multiplied by $n$, so the penalty is $n\lambda\lVert\mathbf w\rVert_1$) then splits into one soft-thresholding problem per weight: $w_j = S(z_j, n\lambda)$. Ridge in the same setting gives $(1 + \lambda)\mathbf w = \mathbf z$, so $w_j = z_j/(1 + \lambda)$: every weight shrinks by the same factor and none reaches 0. With four orthonormal features and least-squares weights 3.0252, −1.5235, 0.6402 and −0.0319, a lasso with threshold 1 keeps 2.0252 and −0.5235 and sets the other two to exactly 0, while ridge with $\lambda = 1$ halves all four.

![Fitted weight against the least-squares weight z. The dashed diagonal is least squares. The ridge line passes through the origin with half the slope. The soft-threshold curve is zero on the interval from −t to t and then rises parallel to the diagonal, a distance t below it on the right and above it on the left.](figures/shrink.svg)

*Figure 4. Ridge scales every weight down by 1/(1 + λ); the lasso subtracts the threshold t and sets weights with |z| ≤ t to exactly zero. Drawn with λ = t = 1, as in the example above.*

<details><summary>Full program: soft thresholding against scikit-learn</summary>

```python title="soft.py"
import numpy as np
from sklearn.linear_model import Lasso, Ridge

rng = np.random.default_rng(0)
n, lam = 50, 1.0
X = np.linalg.qr(rng.normal(size=(n, 4)))[0]      # 4 orthonormal columns
y = X @ np.array([3.0, -1.5, 0.6, -0.2]) + rng.normal(0, 0.1, n)
z = X.T @ y                                        # least-squares weights
show = lambda name, w: print(f"{name:>15}:", " ".join(f"{v + 0.0:7.4f}" for v in w))

show("least squares", z)
show("soft threshold", np.sign(z) * np.maximum(np.abs(z) - lam, 0))
show("Lasso", Lasso(alpha=lam / n, fit_intercept=False, tol=1e-12).fit(X, y).coef_)
show("z / (1 + lam)", z / (1 + lam))
show("Ridge", Ridge(alpha=lam, fit_intercept=False).fit(X, y).coef_)
```

```text output-of="soft.py"
  least squares:  3.0252 -1.5235  0.6402 -0.0319
 soft threshold:  2.0252 -0.5235  0.0000  0.0000
          Lasso:  2.0252 -0.5235  0.0000  0.0000
  z / (1 + lam):  1.5126 -0.7617  0.3201 -0.0159
          Ridge:  1.5126 -0.7617  0.3201 -0.0159
```

</details>

**The geometry.** Each penalised problem has a constrained twin: minimise the squared error subject to $\lVert\mathbf w\rVert_1 \le t$ for the lasso, or $\lVert\mathbf w\rVert_2^2 \le t$ for ridge, with one budget $t$ for each $\lambda$. In two dimensions the contours of the squared error are ellipses around the least-squares weights $\hat{\mathbf w}$. The solution is the point where the smallest ellipse touches the allowed region. The ridge region is a disc, which has no corners, so the touching point generally has both weights non-zero. The lasso region is a diamond with corners on the axes, and an ellipse coming from outside very often touches a corner first, where one weight is exactly 0. In more dimensions the L1 ball has many corners and edges, and sparse solutions become common.

![Two panels with axes w1 and w2. In each, a green point marks the least-squares weights in the upper right, surrounded by tilted elliptical contours. Left, ridge: a shaded disc centred at the origin; the smallest ellipse touching it meets the disc at a point where both weights are positive. Right, lasso: a shaded diamond with corners on the axes; the smallest ellipse touching it meets it at the corner on the w1 axis, where w2 is exactly zero.](figures/l1-l2.svg)

*Figure 5. The same error contours meet the L2 disc at a point with two non-zero weights and the L1 diamond at a corner, where one weight is zero.*

The lasso is also a MAP estimate: a Laplace prior, $p(w_j) \propto e^{-|w_j|/b}$, puts a sharp peak at 0, and its negative log is the L1 penalty.

**The regularisation path and feature selection.** The program below standardises the 10 features of scikit-learn's diabetes data (442 patients; the target measures disease progression a year later), chooses $\lambda$ by 5-fold cross-validation with `LassoCV`, and then follows the **regularisation path**: the set of non-zero weights as $\lambda$ falls. Here the scaler sees all 442 rows before cross-validation, a small leak that does not matter for reading the path; for an honest error estimate, put `StandardScaler` and `Lasso` in one pipeline and tune `alpha` with `GridSearchCV`.

```python title="lasso.py"
import numpy as np
from sklearn.datasets import load_diabetes
from sklearn.linear_model import LassoCV, LinearRegression, lasso_path
from sklearn.model_selection import KFold
from sklearn.preprocessing import StandardScaler

data = load_diabetes()
X = StandardScaler().fit_transform(data.data)     # every feature in the same units
y = data.target
cv = LassoCV(cv=KFold(5, shuffle=True, random_state=0)).fit(X, y)
ols = LinearRegression().fit(X, y)
print(f"chosen alpha {cv.alpha_:.4f}, {np.sum(cv.coef_ != 0)} of 10 weights kept")
for name, a, b in zip(data.feature_names, ols.coef_, cv.coef_ + 0.0):
    print(f"{name:>4} {a:8.2f} {b:8.2f}")

alphas, coefs, _ = lasso_path(X, y, alphas=[20, 10, 5, 1, 0.1])
for a, c in zip(alphas, coefs.T):
    kept = [n for n, v in zip(data.feature_names, c) if v != 0]
    print(f"alpha {a:4g}: {len(kept)} kept", " ".join(kept))
```

```text output-of="lasso.py"
chosen alpha 0.8462, 8 of 10 weights kept
 age    -0.48     0.00
 sex   -11.41    -9.61
 bmi    24.73    24.87
  bp    15.43    14.26
  s1   -37.68    -5.58
  s2    22.68     0.00
  s3     4.81   -10.16
  s4     8.42     0.74
  s5    35.73    24.59
  s6     3.22     2.68
alpha   20: 3 kept bmi bp s5
alpha   10: 4 kept bmi bp s3 s5
alpha    5: 5 kept sex bmi bp s3 s5
alpha    1: 7 kept sex bmi bp s1 s3 s5 s6
alpha  0.1: 9 kept age sex bmi bp s1 s2 s4 s5 s6
```

Cross-validation picks $\lambda = 0.8462$, and the lasso drops age and s2. Least squares gives the blood-serum measurements s1 and s2 large weights of opposite sign, −37.68 and 22.68: the two are strongly correlated, and least squares lets them cancel. The lasso keeps one of the pair with a small weight (−5.58) and drops the other. Along the path, body-mass index, blood pressure and s5 enter first and stay; at $\lambda = 20$ they are the only three. A feature can also leave as $\lambda$ falls: s3 is in the model at $\lambda = 1$ but out at 0.1, where s2 has come in to share its work.

That last observation is the main caution about **lasso selection**. When features are correlated, which of them the lasso keeps can change with small changes in the data or in $\lambda$, so a zero weight does not prove that a feature is useless. The kept set is a good predictive model, but it is weak evidence about which variables matter. When there are more features than rows, the lasso also keeps at most $n$ of them.

> [!NOORAL] Practice in Nooral
> - [Why lasso gives zeros: L1 and L2 balls](nooral:topic/reg-geometry) shrinks the budget step by step and shows the ellipse reaching the diamond's corner while ridge never zeroes a weight.
> - [Ridge and lasso coefficient paths](nooral:topic/reg-paths) draws both paths on the same eight features; switch the method to compare them.
> - [Write the soft threshold](nooral:exercise/li-x-reg-softcode) asks for the operator in code and tests it.

<Quiz id="q5" />

## The elastic net {#elastic-net}

The lasso struggles with groups of correlated features: from a pair of near-twins it tends to keep one and drop the other, and which one is somewhat arbitrary. Ridge does the opposite and splits the weight evenly between them, but never drops anything. The **elastic net** adds both penalties. In scikit-learn's form,

$$
\begin{aligned}
J(\mathbf w) = {}&\frac{1}{2n}\lVert \mathbf y - X\mathbf w\rVert^2 + \alpha\rho\,\lVert\mathbf w\rVert_1\\
&+ \frac{\alpha(1 - \rho)}{2}\lVert\mathbf w\rVert_2^2,
\end{aligned}
$$

where $\rho$, `l1_ratio`, mixes the two: $\rho = 1$ is the lasso and $\rho = 0$ is ridge. The squared part makes the cost strictly convex, so twins get nearly equal weights, and the L1 part still sets unhelpful features to exactly 0.

In the program below, two features are near-copies of one hidden variable $z$ (correlation 0.9996) and a third is unrelated; the target is $3z$ plus noise. Ridge splits the weight between the twins (1.4891 and 1.4729) and gives the unrelated feature a small non-zero weight, −0.0170. The lasso puts the whole effect on the second twin (1.9568) and sets the first to 0. The elastic net splits it evenly (0.9822 and 0.9854) and sets the unrelated feature to exactly 0.

<details><summary>Full program: twins under ridge, lasso and elastic net</summary>

```python title="enet.py"
import numpy as np
from sklearn.linear_model import ElasticNet, Lasso, Ridge

rng = np.random.default_rng(0)
n = 200
z = rng.normal(size=n)
X = np.column_stack([z + rng.normal(0, 0.02, n),   # two near-copies of z
                     z + rng.normal(0, 0.02, n),
                     rng.normal(size=n)])           # and one unrelated feature
y = 3 * z + rng.normal(0, 1, n)
print(f"correlation of the twins: {np.corrcoef(X[:, 0], X[:, 1])[0, 1]:.4f}")
models = {"ridge": Ridge(alpha=10),
          "lasso": Lasso(alpha=1.0, max_iter=100_000),
          "elastic net": ElasticNet(alpha=1.0, l1_ratio=0.5, max_iter=100_000)}
for name, m in models.items():
    w = m.fit(X, y).coef_ + 0.0
    print(f"{name:>11}: " + " ".join(f"{v:7.4f}" for v in w))
```

```text output-of="enet.py"
correlation of the twins: 0.9996
      ridge:  1.4891  1.4729 -0.0170
      lasso:  0.0000  1.9568  0.0000
elastic net:  0.9822  0.9854  0.0000
```

</details>

## Choosing λ: grid search, random search and early stopping {#search}

The penalty strength is a **hyperparameter**: it is fixed before training, and the training error cannot choose it, because the training error is always smallest at $\lambda = 0$. It is chosen like any other model setting, by [cross-validation on the training data](/model-evaluation-and-validation#model-selection), with the test set kept for the end.

**Grid search** tries every combination of a few values per hyperparameter. Penalty strengths are spread on a log scale, such as 0.001, 0.01, 0.1, 1 and 10, since what matters is their order of magnitude. Each combination costs one fit per fold: a grid of 4 degrees and 5 values of $\lambda$ with 5 folds is $4 \cdot 5 \cdot 5 = 100$ fits, plus one refit of the winner on all the training rows. When several settings score within about one standard error of the best, a common rule takes the most strongly regularised of them, the simplest model the data cannot tell apart from the best.

**Random search** draws each setting at random from a distribution, for example $\lambda$ log-uniform between $10^{-4}$ and $10^{2}$. With the same budget it tries many more distinct values of each hyperparameter, which pays off when only one or two of several hyperparameters really matter: a grid of $5 \times 5$ tries only 5 values of the important one, while 25 random draws try 25. There is also a simple guarantee. If the best 5% of the search space is good enough, each random draw lands there with probability 0.05, so 60 draws miss it with probability $0.95^{60}$ and hit it at least once with probability $1 - 0.95^{60} = 0.954$.

On the 300-point sine, a pipeline of polynomial features, scaling and ridge gives the two searches 20 settings each. The grid chooses degree 6 with $\lambda = 0.01$ and a cross-validated error of 0.0884; random search chooses degree 8 with $\lambda = 0.1491$ and 0.0887. Both are close to each other and to the noise floor of 0.09; they are slightly below it because the floor is an average over samples, and the noise in this sample of 300 points has a mean square of only 0.0847. The best cross-validated score of a search is slightly optimistic, because it is the best of many noisy scores; [nested cross-validation](/model-evaluation-and-validation#model-selection) measures by how much. Searching over the whole pipeline, as here, refits the scaler inside every fold; [Data Preprocessing III](/ml-pipelines-leakage-and-imbalance#grid-search) shows why that matters.

<details><summary>Full program: grid search and random search</summary>

```python title="search.py"
import numpy as np
from scipy.stats import loguniform, randint
from sklearn.linear_model import Ridge
from sklearn.model_selection import GridSearchCV, KFold, RandomizedSearchCV
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import PolynomialFeatures, StandardScaler

rng = np.random.default_rng(0)
X = rng.uniform(-3, 3, (300, 1))
y = np.sin(X[:, 0]) + rng.normal(0, 0.3, 300)
pipe = make_pipeline(PolynomialFeatures(include_bias=False), StandardScaler(), Ridge())
folds = KFold(5, shuffle=True, random_state=0)
grid = {"polynomialfeatures__degree": [3, 6, 9, 12],
        "ridge__alpha": [0.001, 0.01, 0.1, 1, 10]}
rand = {"polynomialfeatures__degree": randint(1, 16),
        "ridge__alpha": loguniform(1e-4, 1e2)}
for s in (GridSearchCV(pipe, grid, cv=folds, scoring="neg_mean_squared_error"),
          RandomizedSearchCV(pipe, rand, n_iter=20, cv=folds, random_state=0,
                             scoring="neg_mean_squared_error")):
    s.fit(X, y)
    p = s.best_params_
    print(f"{type(s).__name__}: {len(s.cv_results_['params'])} settings, "
          f"degree {p['polynomialfeatures__degree']}, alpha {p['ridge__alpha']:.4g}, "
          f"CV MSE {-s.best_score_:.4f}")
```

```text output-of="search.py"
GridSearchCV: 20 settings, degree 6, alpha 0.01, CV MSE 0.0884
RandomizedSearchCV: 20 settings, degree 8, alpha 0.1491, CV MSE 0.0887
```

</details>

**Early stopping.** A model trained by gradient descent can also be regularised by stopping early. Started from $\mathbf w = \mathbf 0$, gradient descent on a least-squares cost fits the directions in which the data vary most within a few steps and the poorly determined directions only slowly, so stopping after $t$ steps leaves the latter small, much as ridge does. The number of steps plays the role of $1/\lambda$. One watches the validation error during training and keeps the weights from the step where it was lowest. It is a standard regulariser for neural networks and boosted trees, taken up in [training deep networks](/training-deep-networks#early-stopping) and [boosting](/boosting-adaboost-and-gradient-boosting#hist-gb).

> [!DEEPER] Going deeper: early stopping and ridge side by side
>
> The per-direction factor below is the one from [the stability bound for gradient descent](/gradient-descent-and-optimizers#stability). Take the cost $\frac12\lVert\mathbf y - X\mathbf w\rVert^2$ with least-squares weights $\hat{\mathbf w}$. Let $s$ be an eigenvalue of $X^\top X$ (the square of a singular value of $X$) and $\hat w$ the component of $\hat{\mathbf w}$ along its eigenvector. Gradient descent with step $\eta$ from $\mathbf w_0 = \mathbf 0$ shrinks the error $\mathbf w_t - \hat{\mathbf w}$ along that eigenvector by the factor $1 - \eta s$ per step, so after $t$ steps the weight along it is the first line below; ridge gives the second, the factor of the singular-value box in the ridge section:
>
> $$
> \begin{aligned}
> \text{gradient descent: }&\big(1 - (1 - \eta s)^t\big)\,\hat w,\\
> \text{ridge: }&\frac{s}{s + \lambda}\,\hat w.
> \end{aligned}
> $$
>
> With $\eta = 0.1$ and $t = 10$, compare ridge with $\lambda = 1/(\eta t) = 1$. A strong direction with $s = 10$ gets factors 1 and 0.909; a middle one with $s = 1$ gets 0.651 and 0.5; a weak one with $s = 0.1$ gets 0.0956 and 0.0909. Both methods keep strong directions and suppress weak ones, and they agree most closely where it matters, in the weak directions.

<Quiz id="q6" />

<Quiz id="q7" />

<Quiz id="q8" />

> [!NOORAL] Practice in Nooral
> - [Grid and random search](nooral:topic/eval-search) drops random settings onto the cross-validated heat map of an RBF SVM; count how many land in the best region.
> - [Elastic net: lasso and ridge mixed](nooral:topic/elastic-net) moves the mix from lasso to ridge on twin features.
> - [The cost of a grid](nooral:exercise/ev-x-grid-count) asks how many fits a grid search makes.

The penalties in this chapter all assume a model with weights. The [next chapter](/k-nearest-neighbours) studies a model with none: k-nearest neighbours, where the only knob is $k$ and the bias-variance trade-off is visible in a single picture of the decision boundary. As an exercise before reading it, predict which end of the range of $k$ gives a training error of exactly 0, and why that error says nothing about the test error.
