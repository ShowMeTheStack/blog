---
title: "The Probability and Statistics Machine Learning Uses"
slug: "probability-and-statistics-for-ml"
date: "2026-12-14"
updated: "2026-12-14"
description: "Random variables, expectation and variance, correlation, quantiles and skew, the Bernoulli and Gaussian distributions, Bayes' theorem, maximum likelihood and MAP, and entropy, cross-entropy and KL divergence, each checked with a short NumPy program."
tags: [machine-learning, probability, statistics, bayes-theorem, maximum-likelihood, entropy, cross-entropy, kl-divergence, gaussian, numpy]
series: "Machine Learning with Python"
series_order: 7
teaches: [random-variables, expectation-variance, covariance-correlation, bernoulli-binomial, gaussian-distribution, multivariate-gaussian, conditional-probability, bayes-theorem, independence-and-conditional-independence, likelihood, maximum-likelihood-estimation, map-estimation, entropy, cross-entropy, kl-divergence, sampling-and-the-law-of-large-numbers, central-limit-theorem-idea, descriptive-statistics-skew-quantiles]
mentions: [eigenvalues-eigenvectors, symmetric-eigendecomposition, random-generator-api, outlier-detection-iqr-z, robust-statistics, mle-gaussian-noise-equals-least-squares, log-loss-cross-entropy, ridge-as-map-gaussian-prior, laplace-smoothing, gaussian-nb, conditional-independence-assumption, log-probabilities-underflow, cross-entropy-perplexity, gaussian-kl-closed-form]
prerequisites: [pandas-and-numpy-heroes-behind-the-scenes, linear-algebra-and-calculus-for-ml]
merged_from: []
---

A dataset is a sample from some process, and a model trained on it is a guess about that process. The next row will come from the same place as the training rows, and many models answer with a probability rather than a single label. Probability and statistics give the words and the tools for all of this. This chapter covers the parts the rest of the series uses: random variables and their averages, how two columns move together, how to summarise a skewed column, the Bernoulli and Gaussian distributions, Bayes' theorem, maximum likelihood (the principle behind most loss functions), and entropy and cross-entropy (the usual training loss of classifiers that output probabilities).

**Prerequisites:** [NumPy](/pandas-and-numpy-heroes-behind-the-scenes) for the programs, and [linear algebra](/linear-algebra-and-calculus-for-ml) for vectors, symmetric matrices and their eigenvectors. Every program uses NumPy alone and fixes its random seed, so the output shown is what it prints on every run.

## Random variables, expectation and variance {#expectation}

A **random variable** is a number decided by the outcome of a random experiment. A data column is one: pick a row at random and read its value. So is the loss on a randomly drawn batch, and so is the label of the next email to arrive. What we usually report about a random variable is its average and its spread.

Roll a fair die and let $X$ be the number shown. $X$ is a **discrete** random variable: it takes the values 1 to 6, each with probability $1/6$. A discrete random variable is described by its probability mass function $P(X = x)$, whose values are never negative and add up to 1.

The **expectation** (or mean) is the probability-weighted average of the values:

$$
\begin{aligned}
\mathbb{E}[X] &= \sum_x x\, P(X = x)\\
&= \frac{1 + 2 + \dots + 6}{6} = \frac{21}{6} = 3.5.
\end{aligned}
$$

It is the long-run average over many rolls, and it need not be a value that $X$ can take. The **variance** measures the spread as the expected squared distance from the mean $\mu = \mathbb{E}[X]$:

$$
\operatorname{Var}(X) = \mathbb{E}\big[(X - \mu)^2\big] = \mathbb{E}[X^2] - \mu^2.
$$

For the die, $\mathbb{E}[X^2] = (1 + 4 + 9 + 16 + 25 + 36)/6 = 91/6$, so

$$
\operatorname{Var}(X) = \frac{91}{6} - \frac{49}{4} = \frac{35}{12} \approx 2.917.
$$

Its square root, the **standard deviation** $\sigma \approx 1.708$, has the same unit as $X$.

A few rules do most of the work. For constants $a$ and $b$, and any random variables $X$ and $Y$:

$$
\begin{aligned}
\mathbb{E}[aX + b] &= a\,\mathbb{E}[X] + b,\\
\operatorname{Var}(aX + b) &= a^2 \operatorname{Var}(X),\\
\mathbb{E}[X + Y] &= \mathbb{E}[X] + \mathbb{E}[Y].
\end{aligned}
$$

Adding a constant shifts the values but leaves the spread alone, and the third rule, **linearity of expectation**, holds even when $X$ and $Y$ depend on each other. Variances do not add in general: $\operatorname{Var}(X + Y) = \operatorname{Var}(X) + \operatorname{Var}(Y) + 2\operatorname{Cov}(X, Y)$, with the covariance of the [next section](#correlation). They add when the covariance is 0, and in particular when the variables are independent (defined [below](#independence)): the sum of two independent dice has mean 7 and variance $2 \times 35/12 = 35/6 \approx 5.833$.

A **continuous** random variable, such as a height, is described by a **density** $p(x)$. A density is never negative, its total area is 1, and probabilities are areas under it:

$$
\begin{aligned}
P(a \le X \le b) &= \int_a^b p(x)\,dx,\\
\mathbb{E}[X] &= \int x\, p(x)\,dx.
\end{aligned}
$$

A density is not a probability, and it can exceed 1: a number drawn uniformly between 0 and 0.5 has density 2 on that interval, so that the area is $2 \times 0.5 = 1$. This series writes probabilities as $P(\cdot)$ and densities as $p(\cdot)$.

> [!DEEPER] Going deeper
> The shortcut formula follows from linearity: $\mathbb{E}[(X-\mu)^2] = \mathbb{E}[X^2] - 2\mu\,\mathbb{E}[X] + \mu^2 = \mathbb{E}[X^2] - \mu^2$. It also shows that the mean of a function is usually not the function of the mean. For the die, $\mathbb{E}[X^2] = 91/6 \approx 15.17$ while $(\mathbb{E}[X])^2 = 12.25$; the gap is exactly the variance. For a convex function $f$, **Jensen's inequality** says $\mathbb{E}[f(X)] \ge f(\mathbb{E}[X])$, and the logarithm, which is concave, satisfies the reverse, $\mathbb{E}[\ln Y] \le \ln \mathbb{E}[Y]$; applied to $Y = q(X)/p(X)$ it gives a second proof that the KL divergence of the [entropy section](#entropy) is never negative. In floating point, the shortcut $\mathbb{E}[X^2] - \mu^2$ subtracts two large, nearly equal numbers when the mean is large compared with the spread, so libraries compute the variance from the deviations $x_i - \bar{x}$ instead.

<Quiz id="q1" />

## Covariance and correlation {#correlation}

Two features that rise and fall together carry overlapping information, and many methods (the multivariate Gaussian below, [PCA later in the series](/pca-and-dimensionality-reduction#greatest-variance)) are built on how columns move together. The **covariance** of $X$ and $Y$ is the expected product of their deviations from their means:

$$
\operatorname{Cov}(X, Y) = \mathbb{E}\big[(X - \mu_X)(Y - \mu_Y)\big].
$$

A point where both values are above their means, or both below, adds a positive product; a point where one is above and the other below adds a negative one. The sign of the total tells which way the cloud leans. Its size depends on the units, so it is rescaled into **Pearson's correlation coefficient**:

$$
\begin{aligned}
r &= \frac{S_{xy}}{\sqrt{S_{xx}\, S_{yy}}},\\
S_{xy} &= \sum_i (x_i - \bar{x})(y_i - \bar{y}),
\end{aligned}
$$

with $S_{xx}$ and $S_{yy}$ the sums of squared deviations. $r$ lies between −1 and 1 and reaches ±1 only when the points lie exactly on a line.

**A small example.** Take $x = (1, 2, 3, 4, 5)$ and $y = (2, 4, 5, 4, 5)$. The means are 3 and 4, the deviations are $(-2, -1, 0, 1, 2)$ and $(-2, 0, 1, 0, 1)$, and

$$
\begin{aligned}
S_{xy} &= 4 + 0 + 0 + 0 + 2 = 6,\\
S_{xx} &= 10, \quad S_{yy} = 6,\\
r &= 6/\sqrt{60} \approx 0.775.
\end{aligned}
$$

The sample covariance divides $S_{xy}$ by $n - 1$, giving $6/4 = 1.5$; the [maximum likelihood section](#mle) explains why $n - 1$ rather than $n$.

**One point can flip the sign.** Figure 1 shows 20 points that fall from left to right, plus one far point at $(30, 14)$. With all 21 points, $r = 0.741$, a clear positive correlation. Without the far point, $r = -0.846$. The far point is so distant from both means that its product outweighs the other twenty. **Spearman's correlation**, which is Pearson's formula applied to the ranks of the values, gives −0.581 with the far point included: the outlier only takes the top rank, however far away it is.

![A scatter plot of 21 points. Twenty points lie in the lower left, between x = 0 and 9, falling gently from left to right. One point sits far away at the upper right, at x = 30 and y = 14, circled. A label says that with the far point r = 0.741, and without it r = −0.846.](figures/correlation.svg)

*Figure 1. Twenty points with a negative trend and one far point. The single point turns r from strongly negative to positive.*

The lesson is to look at the scatter before trusting the number. Nooral draws this example step by step, with the quarters around the means, the sum of products and both values of $r$; it runs in the browser and sends nothing anywhere.

<NooralReplay input="verify/nooral/correlation.json" label="Replay this in Nooral" />

**What $r$ does not measure.** Pearson's $r$ measures linear association only. With $x = (-2, -1, 0, 1, 2)$ and $y = x^2 = (4, 1, 0, 1, 4)$, the products of deviations cancel and $r = 0$, although $y$ is completely determined by $x$. A correlation of zero therefore does not mean that two variables are unrelated.

Correlation also says nothing about cause. Ice-cream sales and drownings rise together because both rise in hot weather; a third variable that drives both is called a **confounder**. A model can use a correlated feature to predict well, but changing that feature in the world need not change the outcome.

**The covariance matrix.** For $d$ columns, the covariances of every pair form a $d \times d$ matrix $\Sigma$ with $\Sigma_{jk} = \operatorname{Cov}(X_j, X_k)$. Its diagonal holds the variances, and it is symmetric, so it has real eigenvalues and orthogonal eigenvectors, as in [the linear algebra chapter](/linear-algebra-and-calculus-for-ml). In NumPy, `np.cov(X, rowvar=False)` computes it for a data matrix whose rows are examples.

<Quiz id="q2" />

## Describing a column: quantiles, skew and outliers {#describe}

Before modelling, each column deserves a summary. The mean and standard deviation are one summary; quantiles are another, and they behave better when the column is lopsided.

The **q-quantile** is a value with a share $q$ of the data below it. The **median** is the 0.5-quantile, and the **quartiles** $Q_1$ and $Q_3$ are the 0.25- and 0.75-quantiles, so the middle half of the data lies between them. Their distance $\text{IQR} = Q_3 - Q_1$ is the **interquartile range**. NumPy's default places the q-quantile at position $(n-1)q$ in the sorted data and interpolates between neighbours when that position is not a whole number; other conventions give slightly different values on small samples.

The **box plot** draws a box from $Q_1$ to $Q_3$ with a line at the median. The common **1.5 × IQR rule** puts fences at $Q_1 - 1.5\,\text{IQR}$ and $Q_3 + 1.5\,\text{IQR}$ and flags values outside them. A flag is a reason to look at a value. Many flagged values are real. [Data preprocessing](/data-preprocessing-in-machine-learning#outliers) applies the rule to real tables, with the z-score rule beside it.

**Skew** describes a lopsided shape. A column with a long tail of large values is **right-skewed**: the tail pulls the mean above the median. A standard measure is the third standardised moment, $\mathbb{E}\big[((X - \mu)/\sigma)^3\big]$, which is positive for a right skew, negative for a left skew and 0 for a symmetric shape.

The program below summarises the years of employment of 600 loan applicants, a column from Nooral's small-loans table saved as a CSV file.

```python title="describe.py"
import numpy as np

# years employed: the third column of the loans table (600 applicants)
x = np.loadtxt("data/loans.csv", delimiter=",", skiprows=1, usecols=2)
print(f"n = {x.size}, min {x.min():.1f}, max {x.max():.1f}")

q1, med, q3 = np.percentile(x, [25, 50, 75])
iqr = q3 - q1
lo, hi = q1 - 1.5 * iqr, q3 + 1.5 * iqr
print(f"Q1 {q1:.2f}, median {med:.2f}, Q3 {q3:.2f}, IQR {iqr:.2f}")
print(f"fences {lo:.2f} and {hi:.2f}; outside: {np.sum((x < lo) | (x > hi))}")

mean, sd = x.mean(), x.std()           # std divides by n by default
print(f"mean {mean:.4f}, sd {sd:.4f}, sd with n - 1 {x.std(ddof=1):.4f}")
print(f"skewness {np.mean(((x - mean) / sd) ** 3):.3f}")
```

```text output-of="describe.py"
n = 600, min 0.0, max 35.8
Q1 1.60, median 4.05, Q3 8.20, IQR 6.60
fences -8.30 and 18.10; outside: 32
mean 5.9427, sd 6.0460, sd with n - 1 6.0511
skewness 1.838
```

Half the applicants have worked less than 4.05 years, but the mean is 5.94: a long tail of long careers, up to 35.8 years, pulls it up, and the skewness of 1.838 confirms the right skew. The lower fence is negative, so nothing is flagged at the bottom, and all 32 flagged values are long careers above 18.1 years. They are plausible values, and deleting them would only hide the tail. The median and the IQR barely move when a few extreme values change, which is why they are called **robust** statistics; the mean and the standard deviation move with every value.

![A horizontal box plot of years employed on an axis from 0 to 36 years. The box runs from Q1 = 1.6 to Q3 = 8.2 with the median line at 4.05. A dashed line marks the mean at 5.94. The whisker on the left starts at 0 and the one on the right ends at 17.9, just inside the fence at 18.1. Beyond the fence, 32 dots spread out to 35.8.](figures/boxplot.svg)

*Figure 2. Years employed for 600 loan applicants. The long right tail pulls the mean above the median.*

The program also prints two standard deviations. NumPy's `std` divides by $n$ unless told otherwise, while pandas' `std` divides by $n - 1$; with 600 rows they differ only in the third decimal (6.0460 against 6.0511), but on small samples the difference matters. Nooral's describe view uses the version that divides by $n$, and reports the same quartiles, mean and 32 flagged values.

<NooralReplay input="verify/nooral/describe.json" label="Replay this in Nooral" />

> [!NOORAL] Practice in Nooral
> - [One column at a glance](nooral:lesson/da-describe) builds the box, the mean and the histogram for other columns.
> - [Quartiles by hand](nooral:exercise/da-x-five) asks for the five-number summary of a short list and checks it.
> - [Columns in pairs](nooral:lesson/da-relations) draws a scatter matrix and computes Pearson's r for each pair.
> - [Pearson's r by hand](nooral:exercise/da-x-corr) has you compute r from a small table.

<Quiz id="q3" />

## Bernoulli, binomial and Gaussian {#distributions}

A handful of distributions cover most of what machine learning models assume.

**Bernoulli.** A variable that is 1 with probability $p$ and 0 otherwise is a Bernoulli($p$) variable. Every yes-or-no label is one, and a binary classifier that outputs probabilities is estimating $p$ for each row. Its mean and variance are

$$
\mathbb{E}[X] = p, \qquad \operatorname{Var}(X) = p(1 - p).
$$

The variance is largest, 0.25, at $p = 0.5$, the most uncertain coin.

**Binomial.** The number $K$ of ones in $n$ independent Bernoulli($p$) trials is Binomial($n$, $p$):

$$
P(K = k) = \binom{n}{k} p^k (1-p)^{n-k}
$$

for $k = 0, 1, \dots, n$.

Since $K$ is a sum of $n$ independent Bernoulli variables, the rules of the [first section](#expectation) give mean $np$ and variance $np(1-p)$. For 10 flips of a fair coin the mean is 5, the variance 2.5, and the probability of exactly 7 heads is $\binom{10}{7}/2^{10} = 120/1024 \approx 0.117$.

**Gaussian.** The Gaussian, or normal, distribution $\mathcal{N}(\mu, \sigma^2)$ has the bell-shaped density

$$
p(x) = \frac{1}{\sigma\sqrt{2\pi}} \exp\!\Big(-\frac{(x-\mu)^2}{2\sigma^2}\Big).
$$

It is symmetric about its mean $\mu$, and $\sigma$ sets its width. Subtracting the mean and dividing by $\sigma$ gives the **z-score** $z = (x - \mu)/\sigma$, which follows the standard normal $\mathcal{N}(0, 1)$, so one table serves every Gaussian. About 68.3% of the mass lies within one standard deviation of the mean, 95.4% within two and 99.7% within three; the central 95% lies within 1.96 standard deviations (Figure 3).

For example, if adult heights are roughly $\mathcal{N}(170, 10^2)$ in centimetres, a height of 190 cm has $z = 2$, and about 2.3% of adults are taller.

![A bell curve centred at mu with three nested shaded bands. A key says that 68.3% of the probability lies within mu ± 1 sigma (the darkest band), 95.4% within mu ± 2 sigma and 99.7% within mu ± 3 sigma (the lightest band). Tick marks below the axis run from mu − 2 sigma to mu + 2 sigma.](figures/gaussian.svg)

*Figure 3. The Gaussian density. The shares within one, two and three standard deviations are the same for every mean and width.*

The Gaussian appears everywhere for two reasons. Sums and averages of many small independent effects are close to Gaussian, which is the central limit theorem of the next section. And it is a convenient model: sums of independent Gaussians are Gaussian, and its logarithm is a quadratic, which is why Gaussian assumptions lead to squared-error losses.

## Sampling, the law of large numbers and the central limit theorem {#sampling}

A dataset is usually treated as a **sample** of $n$ independent draws from one distribution, called **i.i.d.** (independent and identically distributed). The **sample mean** $\bar{x} = \frac{1}{n}\sum_i x_i$ estimates the true mean $\mu$, and two facts describe how well.

The **law of large numbers** says that $\bar{x}$ approaches $\mu$ as $n$ grows. How fast follows from the variance rules: for independent draws with variance $\sigma^2$,

$$
\mathbb{E}[\bar{x}] = \mu, \qquad \operatorname{Var}(\bar{x}) = \frac{\sigma^2}{n},
$$

so the typical error of the mean, the **standard error**, is $\sigma/\sqrt{n}$. Halving it takes four times as much data.

The **central limit theorem** says more: for large $n$ the distribution of $\bar{x}$ is close to $\mathcal{N}(\mu, \sigma^2/n)$, whatever the shape of the individual draws, as long as their variance is finite. The program rolls dice to see both facts.

```python title="sampling.py"
import numpy as np

rng = np.random.default_rng(0)
print(f"one die: mean 3.5, variance {35 / 12:.4f}")
for n in [10, 1000, 100_000]:
    rolls = rng.integers(1, 7, size=n)          # n rolls, each 1 to 6
    print(f"n = {n:>6}: mean {rolls.mean():.4f}, variance {rolls.var():.4f}")

# 10,000 experiments, each the mean of 30 rolls
means = rng.integers(1, 7, size=(10_000, 30)).mean(axis=1)
se = np.sqrt(35 / 12 / 30)
print(f"sd of the means {means.std():.4f}, sigma / sqrt(30) {se:.4f}")
inside = np.mean(np.abs(means - 3.5) <= 1.96 * se)
print(f"share within 1.96 standard errors: {inside:.4f}")
```

```text output-of="sampling.py"
one die: mean 3.5, variance 2.9167
n =     10: mean 2.8000, variance 2.9600
n =   1000: mean 3.6020, variance 2.8816
n = 100000: mean 3.4981, variance 2.9103
sd of the means 0.3112, sigma / sqrt(30) 0.3118
share within 1.96 standard errors: 0.9536
```

Ten rolls give a mean of 2.8, far from 3.5; a hundred thousand give 3.4981. Each mean of 30 rolls is a single number, and over 10,000 such experiments those means have a standard deviation of 0.3112, matching $\sigma/\sqrt{30} \approx 0.3118$. A single die is flat, with no bell in sight, yet 95.36% of the means fall within 1.96 standard errors of 3.5, close to the 95% that a Gaussian predicts.

The same arithmetic tells you how much to trust a test score. Accuracy on a test set is the mean of a Bernoulli variable (1 for a correct prediction, 0 for a wrong one), so its standard error is $\sqrt{p(1-p)/n}$. An accuracy of 0.9 on 1,000 test rows has a standard error of about 0.0095, so a rival model at 0.91 on the same rows may be no better.

> [!DEEPER] Going deeper
> Both theorems need assumptions, and heavy-tailed data can break them. The Cauchy distribution (the ratio of two independent standard normals) has no mean at all: the average of a million Cauchy draws is exactly as spread out as a single draw, so collecting more data does not help. Real data with rare enormous values, such as incomes or file sizes, behave in between: the mean converges, but slowly and erratically, which is another reason to report medians for such columns. The i.i.d. assumption also fails for time series, where neighbouring rows are correlated; there the effective sample size is smaller than $n$, and standard errors computed as if the rows were independent are too small.

<Quiz id="q4" />

## The multivariate Gaussian {#multivariate}

A row of $d$ features is a random vector $\mathbf{x}$. The **multivariate Gaussian** $\mathcal{N}(\boldsymbol{\mu}, \Sigma)$ describes such a vector with a mean vector $\boldsymbol{\mu}$ and a covariance matrix $\Sigma$, which must be symmetric and positive semidefinite (positive definite for a density to exist). Its density is

$$
p(\mathbf{x}) = \frac{\exp\!\big(-\tfrac{1}{2}\Delta^2\big)}{(2\pi)^{d/2} \det(\Sigma)^{1/2}},
$$

where $\Delta^2 = (\mathbf{x}-\boldsymbol{\mu})^\top \Sigma^{-1} (\mathbf{x}-\boldsymbol{\mu})$ is the squared **Mahalanobis distance**: the distance from the mean measured in units of the spread along each direction.

The points of equal density are ellipses (ellipsoids in more dimensions). Their axes point along the eigenvectors of $\Sigma$, and the half-length along an axis is proportional to the square root of its eigenvalue. Take

$$
\boldsymbol{\mu} = \begin{pmatrix} 1 \\ 2 \end{pmatrix}, \qquad \Sigma = \begin{pmatrix} 2 & 1 \\ 1 & 2 \end{pmatrix}.
$$

Each coordinate has variance 2, their covariance is 1, and their correlation is $1/\sqrt{2 \cdot 2} = 0.5$. The eigenvalues of $\Sigma$ are 3 and 1, with eigenvectors along $(1, 1)$ and $(1, -1)$. So the cloud is stretched along the diagonal, with $\sqrt{3}$ times the spread along it that it has across it (Figure 4). The density at the mean is $1/(2\pi\sqrt{3}) \approx 0.0919$, since $\det \Sigma = 3$.

![Three nested ellipses centred at the point (1, 2), tilted at 45 degrees. A long arrow from the centre along the direction (1, 1) is labelled lambda = 3, and a short arrow along (1, −1) is labelled lambda = 1. Sample points are scattered mostly along the long axis.](figures/ellipse.svg)

*Figure 4. Contours of the two-dimensional Gaussian with mean (1, 2) and covariance [[2, 1], [1, 2]]. The axes of the ellipses are the eigenvectors of the covariance.*

Sampling 100,000 points and estimating the mean, the covariance and the correlation recovers the parameters to about two decimals:

<details><summary>Full program</summary>

```python title="mvn.py"
import numpy as np

mu = np.array([1.0, 2.0])
S = np.array([[2.0, 1.0], [1.0, 2.0]])
rng = np.random.default_rng(0)
X = rng.multivariate_normal(mu, S, size=100_000, method="cholesky")

print("sample mean", np.round(X.mean(axis=0), 3))
print("sample covariance\n", np.round(np.cov(X, rowvar=False), 3))
print(f"correlation {np.corrcoef(X, rowvar=False)[0, 1]:.3f}")
vals, vecs = np.linalg.eigh(S)
v = vecs[:, 1] * np.sign(vecs[0, 1])            # fix the sign of the eigenvector
print("eigenvalues", np.round(vals, 4), "top eigenvector", np.round(v, 4))

def density(x):
    d = x - mu
    q = d @ np.linalg.solve(S, d)               # squared Mahalanobis distance
    return np.exp(-q / 2) / (2 * np.pi * np.sqrt(np.linalg.det(S)))

print(f"density at the mean {density(mu):.4f}, at (2, 3) {density(np.array([2.0, 3.0])):.4f}")
```

```text output-of="mvn.py"
sample mean [1.003 1.999]
sample covariance
 [[2.009 0.994]
 [0.994 1.993]]
correlation 0.497
eigenvalues [1. 3.] top eigenvector [0.7071 0.7071]
density at the mean 0.0919, at (2, 3) 0.0658
```

</details>

Two properties are used again and again. Every marginal of a multivariate Gaussian is Gaussian: dropping coordinates just drops the matching entries of $\boldsymbol{\mu}$ and $\Sigma$. And for a Gaussian, uncorrelated coordinates are independent: when $\Sigma$ is diagonal, the quadratic form splits into a sum and the density into a product of one-dimensional Gaussians. That product is exactly what [Gaussian naive Bayes](/naive-bayes-have-you-been-spammed#gaussian) assumes within each class.

## Conditional probability and Bayes' theorem {#bayes}

A classifier's output is a conditional probability: the probability of a class given the features. The **conditional probability** of $A$ given $B$ is the share of $B$'s probability in which $A$ also happens:

$$
P(A \mid B) = \frac{P(A \cap B)}{P(B)}, \qquad P(B) > 0.
$$

Rearranged, this is the **product rule** $P(A \cap B) = P(A \mid B)\,P(B)$. Writing the joint probability both ways round and dividing gives **Bayes' theorem**:

$$
P(A \mid B) = \frac{P(B \mid A)\, P(A)}{P(B)}.
$$

The denominator comes from the **law of total probability**, $P(B) = P(B \mid A)P(A) + P(B \mid \bar{A})P(\bar{A})$, where $\bar{A}$ is "not $A$". In the language of models, $P(A)$ is the **prior**, $P(B \mid A)$ the **likelihood**, $P(B)$ the **evidence** and $P(A \mid B)$ the **posterior**.

**A test for a rare disease.** A disease affects 1% of people. A test detects it in 99% of the people who have it (its **sensitivity**) and correctly clears 99% of the people who do not (its **specificity**). You test positive. How likely is it that you have the disease?

Counting is easier than formulas. Picture 10,000 people (Figure 5): 100 have the disease and 9,900 do not. Of the 100, the test catches 99. Of the 9,900 healthy people, 1% test positive by mistake, which is another 99. So 198 people test positive, and only 99 of them are ill:

$$
\begin{aligned}
P(D \mid +) &= \frac{0.99 \times 0.01}{0.99 \times 0.01 + 0.01 \times 0.99}\\
&= \frac{99}{198} = 0.5.
\end{aligned}
$$

A test that is right 99% of the time gives a positive result that is right only half the time. The disease is so rare that the 1% error rate, applied to the large healthy group, produces as many false alarms as there are true cases. Ignoring the prior in this way is called **base-rate neglect**, and it is the reason why [accuracy alone misleads on rare classes](/model-evaluation-and-validation#imbalance).

![A tree of 10,000 people. The first split gives 100 with the disease and 9,900 without. The 100 split into 99 who test positive and 1 who tests negative; the 9,900 split into 99 who test positive and 9,801 who test negative. A box at the bottom adds the two positive groups: 99 + 99 = 198 positives, of whom 99, or 50%, have the disease.](figures/bayes.svg)

*Figure 5. The rare-disease test as counts. Half of the 198 positive results are false alarms.*

**The odds form.** Bayes' theorem is shortest with odds, $P/(1-P)$. The posterior odds are the prior odds times the **likelihood ratio** $P(+ \mid D)/P(+ \mid \bar{D})$:

$$
\frac{1}{99} \times \frac{0.99}{0.01} = \frac{1}{99} \times 99 = 1,
$$

which is odds of 1 to 1, a probability of 0.5. A second positive result from an independent test multiplies the odds by 99 again, to 99 to 1, a probability of 0.99. That step assumes the two tests make their errors independently, which is the subject of the next section.

**Problem.** The same test (99% sensitivity, 99% specificity) is used on a population where only 0.1% have the disease. What is the probability of disease after one positive result?

> [!SOLUTION] Show solution
>
> 1. Picture 100,000 people: 100 have the disease and 99,900 do not.
> 2. True positives: $0.99 \times 100 = 99$. False positives: $0.01 \times 99{,}900 = 999$.
> 3. The posterior is the share of the positives who are ill:
>
>    $$
>    \begin{aligned}
>    P(D \mid +) &= \frac{99}{99 + 999}\\
>    &= \frac{99}{1098} \approx 0.0902.
>    \end{aligned}
>    $$
>
> 4. About 9%: with a rarer disease the same test is far less convincing. In odds, the prior odds are 1 to 999, and a likelihood ratio of 99 gives posterior odds of 99 to 999.

<Quiz id="q5" />

## Independence and conditional independence {#independence}

Events $A$ and $B$ are **independent** when knowing one does not change the probability of the other: $P(A \mid B) = P(A)$, or equivalently $P(A \cap B) = P(A)\,P(B)$. Two random variables are independent when their joint distribution is the product of the two marginals, and then their covariance is 0. The converse fails: the pair $x$ and $y = x^2$ from the [correlation section](#correlation) has zero correlation but is completely dependent.

$A$ and $B$ are **conditionally independent** given $C$ when they are independent once $C$ is known:

$$
P(A \cap B \mid C) = P(A \mid C)\, P(B \mid C).
$$

The two disease tests show that this differs from plain independence. Given the disease status, the tests make their errors independently. Without knowing it, they are strongly dependent: a first positive result raises the probability of disease to 0.5, so it raises the probability that a second test is positive from

$$
\begin{aligned}
P(T_2^+) &= 0.99 \times 0.01 + 0.01 \times 0.99\\
&= 0.0198
\end{aligned}
$$

to

$$
\begin{aligned}
P(T_2^+ \mid T_1^+) &= 0.99 \times 0.5 + 0.01 \times 0.5\\
&= 0.5.
\end{aligned}
$$

Machine learning uses both kinds. The training rows are assumed independent of each other (the i.i.d. assumption). [Naive Bayes](/naive-bayes-have-you-been-spammed#naive) assumes that the features are conditionally independent given the class, which turns one hard joint distribution into a product of easy one-feature distributions, much as a diagonal covariance does for the Gaussian.

> [!DEEPER] Going deeper
> Conditioning can also create dependence. Toss two fair coins independently, and suppose you are told that at least one shows heads. The probability that the first coin shows heads is now $2/3$. If you are also told that the second coin shows tails, it becomes 1. The coins were independent, but given their common effect ("at least one head") they are not. This is called **explaining away**, and it is why adding a variable to a model can create a spurious association: in a dataset of admitted students, selected on the sum of two scores, the two scores are negatively correlated even if they are independent among applicants.

## Likelihood and maximum likelihood {#mle}

Most loss functions in this series are negative log-likelihoods. A model with parameters $\theta$ assigns a probability (or density) to the data. Read as a function of $\theta$ with the data fixed, that probability is the **likelihood** $L(\theta) = p(\text{data} \mid \theta)$. It is not a distribution over $\theta$ and need not integrate to 1. **Maximum likelihood estimation** (MLE) picks the $\theta$ under which the observed data are most probable.

**The coin.** A coin lands heads 7 times in 10 independent flips. With $p$ the probability of heads, the likelihood of this sequence is $L(p) = p^7 (1-p)^3$. Its logarithm, the **log-likelihood**, is easier to handle:

$$
\begin{aligned}
\ell(p) &= 7 \ln p + 3 \ln(1 - p),\\
\ell'(p) &= \frac{7}{p} - \frac{3}{1 - p}.
\end{aligned}
$$

Setting $\ell'(p) = 0$ gives $7(1 - p) = 3p$, so $\hat{p} = 0.7$. In general, $k$ heads in $n$ flips give $\hat{p} = k/n$, the observed share.

Logarithms are used for three reasons. The logarithm is increasing, so it does not move the maximum. It turns the product over independent rows into a sum, which is easier to differentiate and to average. And it avoids underflow: a product of 1,100 probabilities of 0.5 is smaller than the smallest positive double and becomes 0, while its logarithm is an ordinary number near −762. Minimising the negative log-likelihood is the same as maximising the likelihood, and that negative log-likelihood is the loss.

**The Gaussian.** For $n$ independent values from $\mathcal{N}(\mu, \sigma^2)$, the log-likelihood is

$$
\ell(\mu, \sigma^2) = -\frac{n}{2}\ln(2\pi\sigma^2) - \frac{1}{2\sigma^2}\sum_{i=1}^n (x_i - \mu)^2.
$$

Setting both partial derivatives to zero gives

$$
\hat{\mu} = \bar{x} = \frac{1}{n}\sum_i x_i, \qquad \hat{\sigma}^2 = \frac{1}{n}\sum_i (x_i - \bar{x})^2.
$$

For the values $(2, 4, 4, 5, 9)$, $\hat{\mu} = 4.8$, the squared deviations add up to 26.8 and $\hat{\sigma}^2 = 26.8/5 = 5.36$. The variance estimate that divides by $n - 1$ is $26.8/4 = 6.7$. The program below finds both maxima by searching a grid, confirms the closed forms, and shows why $n - 1$ is used.

```python title="mle.py"
import numpy as np

# a coin: 7 heads in 10 flips
k, n = 7, 10
p = np.linspace(0.001, 0.999, 999)
loglik = k * np.log(p) + (n - k) * np.log(1 - p)
print(f"coin: grid maximum p = {p[np.argmax(loglik)]:.3f}, k/n = {k / n}")

# a Gaussian: five values, log-likelihood on a grid of (mu, var)
x = np.array([2.0, 4.0, 4.0, 5.0, 9.0])
mu, var = np.meshgrid(np.arange(0, 10, 0.01), np.arange(1, 12, 0.01))
ll = sum(-0.5 * np.log(2 * np.pi * var) - (xi - mu) ** 2 / (2 * var) for xi in x)
i = np.unravel_index(np.argmax(ll), ll.shape)
print(f"Gaussian: grid maximum mu = {mu[i]:.2f}, var = {var[i]:.2f}")
print(f"closed form: mean {x.mean():.2f}, var (1/n) {x.var():.2f}")

# the 1/n variance is too small on average: 100,000 samples of size 5
rng = np.random.default_rng(0)
s = rng.normal(0, 1, size=(100_000, 5))
print(f"average var, 1/n: {s.var(axis=1).mean():.4f}, "
      f"1/(n-1): {s.var(axis=1, ddof=1).mean():.4f}")

# why logs: a product of 1,100 probabilities of 0.5
print(f"product {np.prod(np.full(1100, 0.5))}, sum of logs {1100 * np.log(0.5):.4f}")
```

```text output-of="mle.py"
coin: grid maximum p = 0.700, k/n = 0.7
Gaussian: grid maximum mu = 4.80, var = 5.36
closed form: mean 4.80, var (1/n) 5.36
average var, 1/n: 0.8024, 1/(n-1): 1.0030
product 0.0, sum of logs -762.4619
```

Samples of size 5 from a distribution with variance 1 give an average maximum likelihood estimate of 0.8024, close to $(n-1)/n = 0.8$, while dividing by $n - 1$ gives 1.0030. The maximum likelihood estimate is **biased** downward, because the deviations are measured from $\bar{x}$, which is fitted to the same values and so lies closer to them than the true mean does. Dividing by $n - 1$ (**Bessel's correction**) removes the bias. For large $n$ the two hardly differ.

Two later chapters rest on this section. Fitting a line by least squares is maximum likelihood when the noise is Gaussian, because the log-likelihood above is, up to constants, minus the sum of squared errors ([linear regression](/introduction-to-linear-and-logistic-regression-in-python#mle)). And the log loss of a binary classifier is the negative log-likelihood of Bernoulli labels ([logistic regression](/logistic-regression-and-linear-classifiers#log-loss)).

> [!DEEPER] Going deeper
> The bias follows from one identity. Since $\sum_i (x_i - \bar{x})^2 = \sum_i (x_i - \mu)^2 - n(\bar{x} - \mu)^2$, taking expectations gives $n\sigma^2 - n \cdot \sigma^2/n = (n-1)\sigma^2$, so $\mathbb{E}[\hat{\sigma}^2] = \frac{n-1}{n}\sigma^2$. Unbiasedness is not everything: among estimates of the form $c\sum_i(x_i - \bar{x})^2$ for Gaussian data, dividing by $n + 1$ gives the smallest mean squared error, trading a little bias for less variance, the same trade that regularisation makes. Maximum likelihood estimates are consistent (they converge to the true value as $n$ grows) under mild conditions, but on small samples they can be extreme: three heads in three flips give $\hat{p} = 1$, a model that calls tails impossible.

<Quiz id="q6" />

## MAP estimation and priors {#map}

**Maximum a posteriori** (MAP) estimation fixes the extreme answers of maximum likelihood by adding a prior belief about the parameters. By Bayes' theorem the posterior is proportional to likelihood times prior, $p(\theta \mid \text{data}) \propto p(\text{data} \mid \theta)\,p(\theta)$, and MAP picks its maximum:

$$
\hat{\theta}_{\text{MAP}} = \arg\max_\theta \big[\ell(\theta) + \ln p(\theta)\big].
$$

For a coin, a convenient prior is the **Beta**($a$, $b$) distribution, with density proportional to $p^{a-1}(1-p)^{b-1}$. It acts like $a - 1$ imagined heads and $b - 1$ imagined tails added to the data, so with $k$ heads in $n$ flips

$$
\hat{p}_{\text{MAP}} = \frac{k + a - 1}{n + a + b - 2}.
$$

With the prior Beta(2, 2), which mildly favours fair coins, three heads in three flips give $\hat{p}_{\text{MAP}} = 4/5 = 0.8$ instead of 1. With 70 heads in 100 flips the same prior gives $71/102 \approx 0.696$, close to the maximum likelihood value of 0.7: as the data grow, the prior matters less. The formula $(k + 1)/(n + 2)$ that this prior produces is **Laplace smoothing**, which [naive Bayes](/naive-bayes-have-you-been-spammed#smoothing) uses to keep an unseen word from getting probability 0.

The same idea gives the penalties of regularised regression. A Gaussian prior $w_j \sim \mathcal{N}(0, \tau^2)$ on each weight contributes $\ln p(\mathbf{w}) = -\|\mathbf{w}\|^2/(2\tau^2) + \text{const}$, so MAP minimises the negative log-likelihood plus $\lambda\|\mathbf{w}\|^2$: ridge regression, derived in [the regularisation chapter](/bias-variance-and-regularization#ridge). A Laplace prior gives the L1 penalty of the lasso. With a flat prior, MAP and maximum likelihood coincide.

> [!DEEPER] Going deeper
> MLE against MAP is a favourite interview question. Both return a single best value. MAP is MLE plus a regulariser, and the regulariser's strength is the prior's confidence: a narrow prior (small $\tau$) is a large $\lambda$. A fully Bayesian method keeps the whole posterior instead and averages predictions over it; for the coin with a Beta($a$, $b$) prior, the posterior is Beta($a + k$, $b + n - k$), and its mean $(k + a)/(n + a + b)$ differs from its mode, the MAP value. MAP also depends on how the parameter is written: the mode of a density moves when $p$ is replaced by its log-odds, while the maximum likelihood estimate does not.

## Entropy, cross-entropy and KL divergence {#entropy}

Information theory measures uncertainty, and it supplies the loss that trains logistic regression, neural-network classifiers and language models. An outcome that had probability $p$ carries a **surprise** of $-\log p$: a certain outcome surprises nobody, and a rare one surprises a lot. The **entropy** of a distribution is its expected surprise:

$$
H(p) = -\sum_x p(x) \log p(x).
$$

With base-2 logarithms the unit is the **bit**; with natural logarithms it is the **nat**, and one nat is $1/\ln 2 \approx 1.443$ bits. A fair coin has entropy 1 bit. A fair die has $\log_2 6 \approx 2.585$ bits. A uniform choice among $K$ outcomes has entropy $\log K$, the largest possible for $K$ outcomes, and a certain outcome has entropy 0 (with $0 \log 0$ counted as 0).

Entropy is also a limit on coding: no code can use fewer than $H(p)$ bits per outcome on average. If the weather is sunny half the time and cloudy or rainy a quarter of the time each, $p = (1/2, 1/4, 1/4)$ and $H(p) = 1.5$ bits. The codes 0 for sunny, 10 for cloudy and 11 for rainy average exactly 1.5 bits a day. Every probability here is a power of 1/2, which is why a simple code reaches the limit; otherwise the best code for one outcome at a time can need almost 1 bit more.

**Cross-entropy** measures the average surprise when outcomes come from $p$ but you predict them with a model $q$:

$$
H(p, q) = -\sum_x p(x) \log q(x).
$$

It is the average code length when each outcome gets the length $-\log q(x)$ that a code built for $q$ would give it. The **Kullback-Leibler divergence** is the extra cost of using $q$ instead of $p$:

$$
\begin{aligned}
\mathrm{KL}(p \,\|\, q) &= \sum_x p(x) \log\frac{p(x)}{q(x)}\\
&= H(p, q) - H(p).
\end{aligned}
$$

KL is never negative, and it is 0 only when $q = p$. It is not symmetric, so it is not a distance. The program computes all three for the weather and for a pair of coins.

```python title="entropy.py"
import numpy as np

def H(p, q=None):
    """Cross-entropy H(p, q) in bits; entropy H(p) when q is left out."""
    p = np.asarray(p, float)
    q = p if q is None else np.asarray(q, float)
    m = p > 0                               # 0 log 0 counts as 0
    return -np.sum(p[m] * np.log2(q[m]))

def KL(p, q):
    return H(p, q) - H(p)

p = [0.5, 0.25, 0.25]                       # sunny, cloudy, rain
q1, q2 = [1/3, 1/3, 1/3], [0.25, 0.5, 0.25]
print(f"H(p) = {H(p):.4f} bits")
for name, q in [("q1", q1), ("q2", q2)]:
    print(f"{name}: H(p,{name}) = {H(p, q):.4f}, KL(p||{name}) = {KL(p, q):.4f}")

a, b = [0.9, 0.1], [0.5, 0.5]
print(f"KL(a||b) = {KL(a, b):.4f}, KL(b||a) = {KL(b, a):.4f}")
print(f"fair die {H([1/6] * 6):.4f} bits, ln 26 = {np.log(26):.4f} nats")
```

```text output-of="entropy.py"
H(p) = 1.5000 bits
q1: H(p,q1) = 1.5850, KL(p||q1) = 0.0850
q2: H(p,q2) = 1.7500, KL(p||q2) = 0.2500
KL(a||b) = 0.5310, KL(b||a) = 0.7370
fair die 2.5850 bits, ln 26 = 3.2581 nats
```

The uniform forecast $q_1$ costs 1.585 bits a day, 0.085 more than the 1.5 bits that $p$ itself needs; $q_2$, which swaps the sunny and cloudy probabilities, costs 1.75 bits, a KL divergence of 0.25. For the coins, KL(a‖b) is 0.531 bits and KL(b‖a) is 0.737 bits: the order of the arguments matters.

**Cross-entropy as a loss.** In training, $p$ is the data and $q$ the model. $H(p)$ does not depend on the model, so minimising the cross-entropy is the same as minimising the KL divergence from the data to the model, and the same as maximising the likelihood. For one example with a known label, $p$ puts all its mass on the true class, and the cross-entropy is simply $-\ln q(\text{true class})$: a model that gives the true class probability 0.7 pays $-\ln 0.7 \approx 0.357$ nats. Averaged over a dataset, this is the log loss of [logistic regression](/logistic-regression-and-linear-classifiers).

A language model is scored the same way, one character at a time. Nooral's small trained character model, run along the text "the sailor coils the ropes.", scores the 26 characters after the first and pays a mean cost of 1.118 nats per character. The **perplexity** $e^{1.118} \approx 3.06$ says that the model is as unsure as a uniform choice among about 3 characters. Guessing uniformly among the model's 26 characters (23 letters, the space, the comma and the full stop) would cost $\ln 26 \approx 3.258$ nats, a perplexity of 26. [The language-model chapter](/language-models-and-tokenization#perplexity) returns to this example.

<NooralReplay input="verify/nooral/cross-entropy.json" label="Replay this in Nooral" />

> [!DEEPER] Going deeper
> **Why KL is never negative.** Since $\ln t \le t - 1$ for every $t > 0$, with equality only at $t = 1$,
>
> $$
> \begin{aligned}
> -\mathrm{KL}(p \,\|\, q) &= \sum_x p(x) \ln\frac{q(x)}{p(x)}\\
> &\le \sum_x p(x)\Big(\frac{q(x)}{p(x)} - 1\Big) \le 0,
> \end{aligned}
> $$
>
> where the sums run over the outcomes with $p(x) > 0$. This is Gibbs' inequality.
>
> **Which direction to minimise.** Fitting $q$ by minimising $\mathrm{KL}(p \,\|\, q)$ punishes a $q$ that is near zero where $p$ has mass, so $q$ spreads out to cover everything $p$ does. Minimising $\mathrm{KL}(q \,\|\, p)$ punishes a $q$ that puts mass where $p$ has little, so $q$ tends to settle on one peak of $p$. Maximum likelihood is the first kind; the variational autoencoders of [the generative-models chapter](/generative-models#kl) use the second, with a closed form when both are Gaussian. Among all distributions on the real line with a given mean and variance, the Gaussian has the largest entropy, which is one more reason it is the default assumption when only those two numbers are known.

> [!NOORAL] Practice in Nooral
> - [Scoring guesses: cross-entropy and perplexity](nooral:lesson/ll-ce) works through the per-character costs on other texts.
> - [Log loss](nooral:topic/eval-logloss) scores a classifier's probabilities and shows which rows cost the most.
> - [The entropy of the same node](nooral:exercise/tr-x-entropy-node) asks for the entropy of a class mix in bits.
> - [Gaussian naive Bayes](nooral:topic/nb-gauss) combines a prior with Gaussian densities through Bayes' theorem.

<Quiz id="q7" />

<Quiz id="q8" />

**A last exercise.** A classifier gives the true class of four test examples the probabilities 0.8, 0.5, 0.9 and 0.4. What is its mean cross-entropy in nats, and what is its perplexity?

> [!SOLUTION] Show solution
>
> 1. Each example costs $-\ln q$ of its true class:
>
>    $$
>    \begin{aligned}
>    -\ln 0.8 &\approx 0.2231,\\
>    -\ln 0.5 &\approx 0.6931,\\
>    -\ln 0.9 &\approx 0.1054,\\
>    -\ln 0.4 &\approx 0.9163.
>    \end{aligned}
>    $$
>
> 2. The sum is about 1.9379, so the mean cross-entropy is $1.9379/4 \approx 0.4845$ nats.
> 3. The perplexity is $e^{0.4845} \approx 1.623$: on these four examples the classifier is about as unsure as a choice between 1.6 equally likely classes. The example at 0.4 alone contributes almost half of the total.

The next chapter, [data preprocessing](/data-preprocessing-in-machine-learning), puts the quantiles, the IQR fences and the robust statistics of this chapter to work on real tables with gaps and outliers.
