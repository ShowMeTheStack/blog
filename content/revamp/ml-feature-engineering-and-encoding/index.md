---
title: "Data Preprocessing II: Scaling, Encoding and Feature Engineering"
slug: "ml-feature-engineering-and-encoding"
date: "2026-12-14"
updated: "2026-12-14"
description: "How to turn cleaned columns into numbers a model can use well: scalers, one-hot, ordinal and target encodings, hashing and embeddings, power and quantile transforms, binning, new features, and feature selection done without leaking."
tags: [machine-learning, preprocessing, feature-engineering, scaling, encoding, target-encoding, feature-selection, scikit-learn]
series: "Machine Learning with Python"
series_order: 9
teaches: [standard-minmax-robust-scaling, why-distance-models-need-scaling, one-hot-encoding, ordinal-encoding, target-encoding-cross-fitting, feature-hashing, binning, log-boxcox-yeojohnson, quantile-transform, polynomial-and-interaction-features, feature-creation, filter-wrapper-embedded-selection, rfe, interaction-features, entity-embeddings]
mentions: [knn-classifier, curse-of-dimensionality, data-leakage, kfold-cross-validation, column-transformer, sklearn-pipelines, lasso-selection, feature-importance, decision-tree-learning, shapley-values, one-hot-vs-embeddings]
prerequisites: [preprocessing-workflow, robust-statistics, descriptive-statistics-skew-quantiles, maximum-likelihood-estimation, pandas-dataframe]
merged_from: []
---

[The previous chapter](/data-preprocessing-in-machine-learning) left us with a clean table. A model cannot use every column of it as it stands: some columns are names such as "clay" or "sand", some run into the thousands while others stay below 2, some are badly skewed, and some carry no information at all. This chapter turns such columns into numbers a model can use well, and then asks which columns to keep.

[One rule](/data-preprocessing-in-machine-learning#workflow) runs through every section. Each step here learns something from data (a mean, a range, a category's average label, a list of chosen columns), and it must learn it from the training rows only and then apply the same numbers to the test rows. A step fitted on all the rows lets the test rows influence the model, and the test score becomes too optimistic. The chapter on [pipelines and leakage](/ml-pipelines-leakage-and-imbalance#fit-on-train) builds the machinery that enforces this rule.

**Prerequisites:** [Data Preprocessing I](/data-preprocessing-in-machine-learning) for cleaning and robust statistics, and [the probability chapter](/probability-and-statistics-for-ml) for quantiles, skew and maximum likelihood.

## Scaling numeric columns {#scaling}

Weight in grams and weight in kilograms carry the same information, but a model that adds up raw differences sees one as a thousand times larger than the other. Scaling puts every numeric column on a comparable footing.

### Three scalers on five numbers {#three-scalers}

Each scaler subtracts a centre and divides by a spread, both learned per column from the training rows. They differ in which centre and spread they use.

- **Standard scaling** (the [z-score](/probability-and-statistics-for-ml#distributions)) uses the mean $\mu$ and the standard deviation $\sigma$: $z = (x - \mu)/\sigma$. The training column then has mean 0 and standard deviation 1.
- **Min-max scaling** uses the minimum and the range: $z = (x - \min)/(\max - \min)$. The training column then runs from 0 to 1.
- **Robust scaling** uses the median and the interquartile range: $z = (x - \text{median})/\text{IQR}$, with $\text{IQR} = Q_3 - Q_1$.

Take the training values 2, 4, 6, 8 and 10. Their mean is 6 and, dividing by $n$ as the scalers do, their standard deviation is

$$
\sigma = \sqrt{\tfrac{16 + 4 + 0 + 4 + 16}{5}} = \sqrt{8} \approx 2.83 .
$$

Their minimum is 2 and their range 8. Their median is 6, and with the usual [linear-interpolation quartiles](/probability-and-statistics-for-ml#describe) $Q_1 = 4$ and $Q_3 = 8$, so the IQR is 4. A new value 11 becomes

$$
\begin{aligned}
\text{standard: } & (11 - 6)/2.83 \approx 1.77,\\
\text{min-max: } & (11 - 2)/8 = 1.125,\\
\text{robust: } & (11 - 6)/4 = 1.25.
\end{aligned}
$$

The min-max value is above 1. A scaler is fitted once and then applied as a fixed formula, so test values outside the training range land outside $[0, 1]$, and code that assumes the bound will break.

Now replace the 10 by a wild 100. The mean jumps to 24 and the standard deviation to about 38.05, so the four ordinary values all land between −0.58 and −0.42 while the wild one sits at 2. Min-max is worse: the range becomes 98, and 2, 4, 6 and 8 are squeezed into $[0, 0.0612]$. The median and the quartiles do not move, so robust scaling still maps 2, 4, 6 and 8 to −1, −0.5, 0 and 0.5, and the wild value goes alone to 23.5. Figure 1 draws the three cases.

![Three horizontal number lines, one per scaler. Above each line, blue dots show the clean training values 2, 4, 6, 8, 10 after scaling; below it, orange dots show 2, 4, 6, 8, 100 after scaling. Standard: the blue dots spread from about -1.41 to 1.41, while four orange dots bunch between -0.58 and -0.42 and one sits at 2. Min-max: blue dots at 0, 0.25, 0.5, 0.75, 1; orange dots bunched at 0 to 0.06 and one at 1. Robust: blue dots at -1, -0.5, 0, 0.5, 1; the first four orange dots sit exactly under them and the fifth is off the scale at 23.5.](figures/scalers.svg)

*Figure 1. One wild value squeezes the other values under standard and min-max scaling. Robust scaling keeps them where they were.*

A scaler is a linear map that changes only the units of a column, so a skewed column stays exactly as skewed after scaling and does not become normal. Changing the shape of a distribution is the job of the [transforms](#transforms) later in the chapter.

> [!DEEPER] Going deeper: "normalise" means three different things
>
> Interviewers often ask for the difference between standardising and normalising. Standardising is the z-score. "Normalising" usually means min-max scaling, but in scikit-learn the class `Normalizer` does something else entirely: it rescales each row, not each column, to unit length, which suits text vectors compared by cosine similarity. A third meaning, quantile normalisation, maps a column onto a chosen distribution (see [the quantile transform](#quantile)). Ask which one is meant.
>
> Two more details come up. `StandardScaler` divides by the population standard deviation (by $n$), the same as `np.std` with its default, while pandas' `Series.std()` divides by $n - 1$; on 5 values that turns $\sqrt{8} \approx 2.83$ into $\sqrt{10} \approx 3.16$. And a constant column has zero spread, which scikit-learn's scalers handle by dividing by 1 instead.

<Quiz id="q1" />

### Why distances need scaling {#distances}

Models that measure distances between rows, such as [k-nearest neighbours](/k-nearest-neighbours#scaling), add up the differences in every column in whatever units the columns have. In the Wine data, proline runs from hundreds to well over a thousand, while the hue of the wine stays between about 0.5 and 1.7.

Take three wines. A has proline 700 and hue 1.0, B has proline 720 and hue 0.6, and C has proline 760 and hue 1.0. On the raw columns B is nearer to A, at distance $\sqrt{20^2 + 0.4^2} \approx 20.004$, than C is, at 60. The hue difference of 0.4, which is large for hue, adds almost nothing. In the Wine data proline has a standard deviation of about 300 and hue about 0.2. Measured in those units, A and B are $\sqrt{(20/300)^2 + (0.4/0.2)^2} \approx 2.001$ apart while A and C are only $60/300 = 0.2$ apart, and C becomes the nearest neighbour.

The program below runs 5-NN on the proline and hue columns of the real Wine data, with one training value of proline made wild as in Figure 1, and compares the raw columns with the three scalers.

```python title="scaling.py"
from sklearn.datasets import load_wine
from sklearn.model_selection import train_test_split
from sklearn.neighbors import KNeighborsClassifier
from sklearn.preprocessing import MinMaxScaler, RobustScaler, StandardScaler

wine = load_wine()
X = wine.data[:, [12, 10]].copy()      # proline and hue
y = wine.target
X[5, 0] *= 6                           # one wild training value: 1450 becomes 8700
X_tr, X_te, y_tr, y_te = train_test_split(
    X, y, test_size=0.3, stratify=y, random_state=0)

scalers = [("raw", None), ("standard", StandardScaler()),
           ("min-max", MinMaxScaler()), ("robust", RobustScaler())]
for name, scaler in scalers:
    A, B = X_tr, X_te
    if scaler is not None:
        A = scaler.fit_transform(X_tr)   # learn the numbers on the training rows
        B = scaler.transform(X_te)       # and reuse them on the test rows
    knn = KNeighborsClassifier(n_neighbors=5).fit(A, y_tr)
    print(f"{name:8s} 5-NN test accuracy {knn.score(B, y_te):.3f}")
```

```text output-of="scaling.py"
raw      5-NN test accuracy 0.685
standard 5-NN test accuracy 0.852
min-max  5-NN test accuracy 0.796
robust   5-NN test accuracy 0.852
```

Standard and robust scaling lift the accuracy from 0.685 to 0.852. Min-max scaling reaches only 0.796: the wild proline of 8700 stretches the training range, so the ordinary proline values are squeezed together near 0, as in Figure 1. Each scaler is fitted with `fit_transform` on the training rows and applied with `transform` to the test rows.

Nooral, the workbench of this course, runs entirely in the browser and sends nothing anywhere. It runs the same experiment on the same Wine rows with its own split of 124 training and 54 test rows and its own wild value (proline 1480 made 8880), where 5-NN gets 75.9% right on the raw columns, 90.7% after standard scaling and 88.9% after either min-max or robust scaling, and draws the points before and after scaling.

<NooralReplay input="verify/nooral/scaling.json" label="Replay the Wine scaling in Nooral" />

### Which models care about scaling {#which-models}

Scaling matters wherever the size of a number enters the model.

- **Distances and kernels:** k-nearest neighbours, k-means, support vector machines with an RBF kernel, and PCA, which looks for directions of large variance and would otherwise just find the column with the largest units.
- **Penalties:** ridge, lasso and regularised logistic regression penalise the size of the weights. A column measured in small units needs a large weight and is penalised more, so the penalty treats columns unequally unless they are scaled.
- **Gradient descent:** neural networks and other models trained by gradient steps converge much faster when the columns have similar spreads, as [the regression chapter](/introduction-to-linear-and-logistic-regression-in-python#scaling) shows.

Decision trees and the forests and boosted ensembles built from them do not care. A tree asks "is $x_j \le t$?" about one column at a time, and stretching the column moves the threshold $t$ with it. Least squares without a penalty also gives the same predictions after scaling, because each weight absorbs the change of units.

<Quiz id="q2" />

> [!NOORAL] Practice in Nooral
> - [Scaling, and why distances need it](nooral:lesson/da-scaling) is a short lesson with the three scalers on k-NN.
> - [One value, standardised](nooral:exercise/da-x-zscore) asks for a z-score by hand and checks it.
> - [The scaler for a column with outliers](nooral:exercise/da-x-scaler-outliers) asks which scaler suits a column of incomes with a few enormous values.

## Encoding categories {#encoding}

A category such as soil type, day of the week or shop id is a name, and how names become numbers decides what a model can learn from them.

### Ordinal codes and one-hot columns {#one-hot}

**Ordinal encoding** gives each category one integer code. **One-hot encoding** gives each category its own column, which holds 1 in the rows of that category and 0 elsewhere.

The harvest table of the [previous chapter](/data-preprocessing-in-machine-learning#imputation) has a soil column with three values. Loam has 121 rows with a mean yield of 6.16, clay 100 rows with 5.46, and sand 79 rows with 4.74. An encoder that knows nothing about soil sorts the names and codes clay 0, loam 1 and sand 2. A linear model on that one code column can only draw a straight line through the codes, so it must predict equal steps from clay to loam to sand. The true means go up and then down, and the best line it finds is nearly flat:

$$
\widehat{\text{yield}} = 5.84 - 0.308 \times \text{code}.
$$

With one-hot columns the model gives each soil its own level, and least squares sets that level to the soil's mean yield. Figure 2 shows both fits.

![Yield on the vertical axis against the three soils in code order clay, loam, sand. Green horizontal bars mark the one-hot fit at each soil's mean: clay 5.46, loam 6.16, sand 4.74. A red straight line, the ordinal fit, falls gently from 5.84 at clay through 5.53 at loam to 5.23 at sand, missing loam and sand by a wide margin. The mean squared errors are 0.466 for one-hot and 0.735 for ordinal.](figures/soil-fits.svg)

*Figure 2. Ordinal codes force a line through the categories in code order. One-hot columns let each category have its own level.*

```python title="encoding.py"
import pandas as pd
from sklearn.linear_model import LinearRegression
from sklearn.metrics import mean_squared_error
from sklearn.preprocessing import OneHotEncoder, OrdinalEncoder

df = pd.read_csv("data/harvest.csv")
df["soil"] = df["soil"].map({0: "loam", 1: "clay", 2: "sand"})
soil, y = df[["soil"]], df["yield"]
for s, g in df.groupby("soil")["yield"]:
    print(f"{s}: {len(g)} rows, mean yield {g.mean():.2f}")

encoders = [("ordinal", OrdinalEncoder()),          # clay 0, loam 1, sand 2
            ("one-hot", OneHotEncoder(drop="first", sparse_output=False))]
for name, enc in encoders:
    Z = enc.fit_transform(soil)
    model = LinearRegression().fit(Z, y)
    mse = mean_squared_error(y, model.predict(Z))
    print(f"{name}: {Z.shape[1]} column(s), MSE {mse:.3f}, "
          f"intercept {model.intercept_:.3f}, weights {model.coef_.round(3)}")
```

```text output-of="encoding.py"
clay: 100 rows, mean yield 5.46
loam: 121 rows, mean yield 6.16
sand: 79 rows, mean yield 4.74
ordinal: 1 column(s), MSE 0.735, intercept 5.841, weights [-0.308]
one-hot: 2 column(s), MSE 0.466, intercept 5.460, weights [ 0.701 -0.717]
```

The one-hot model's mean squared error is 0.466 against 0.735 for the ordinal line, and its intercept is the clay mean, 5.460. The two weights say that loam yields 0.701 more than clay and sand 0.717 less.

<NooralReplay input="verify/nooral/encoding.json" label="Replay the soil encodings in Nooral" />

The encoder made two columns for three soils because of `drop="first"`. The three full one-hot columns add up to 1 in every row, exactly like the intercept's column of ones, so a linear model with an intercept has no unique weights. This is the **dummy-variable trap**, and dropping one category, which becomes the baseline, removes it. Penalised models and trees do not need the drop.

When to use which:

- **Ordinal codes** suit categories with a real order and roughly even steps, such as sizes S, M and L. Trees can use arbitrary codes too, since they split anywhere, though they may need extra splits.
- **One-hot columns** suit names with no order. A column with $k$ categories becomes $k$ columns, fine for a few dozen categories and wasteful for thousands. scikit-learn stores them as a sparse matrix, can lump rare categories together (`min_frequency`), and with `handle_unknown="ignore"` turns a category never seen in training into a row of zeros.

<Quiz id="q3" />

### Target encoding and cross-fitting {#target-encoding}

A column of 10,000 shop ids would need 10,000 one-hot columns. **Target encoding** replaces each category by one number instead: the mean of the label over the training rows of that category. A category with few rows has a noisy mean, so the mean is shrunk towards the overall mean $\bar{y}$:

$$
\text{enc}(c) = \frac{n_c\, \bar{y}_c + m\, \bar{y}}{n_c + m},
$$

where $n_c$ is the number of rows of category $c$, $\bar{y}_c$ their mean label, and $m$ the smoothing strength. Suppose the overall mean is 8 and $m = 2$. A shop with two rows, labels 10 and 14, has mean 12 and encoding $(2 \cdot 12 + 2 \cdot 8)/4 = 10$. A shop with a single row with label 30 would be encoded as 30 by the raw mean and as $(30 + 16)/3 \approx 15.33$ with smoothing. scikit-learn's `TargetEncoder` chooses $m$ per category from the spread of the labels within it and overall, an empirical Bayes estimate; a category with one row has no spread, so it is not shrunk at all.

The danger is in that single-row shop. Fitted on the rows the model trains on, its encoding is built from its own label, so the column partly contains the answer. The model learns to trust it and is misled on new rows, whose encodings do not contain their labels. This is [**target leakage**](/ml-pipelines-leakage-and-imbalance#target-leakage), worst for categories with few rows.

**Cross-fitting** removes it. The training rows are split into $k$ folds, and each fold is encoded with means computed from the other $k - 1$ folds only, as Figure 3 shows, so no training row's encoding sees its own label. The test rows are encoded with means from all the training rows.

![The training rows drawn as a bar cut into five folds, with a separate bar for the test rows. In each of the first five rows one fold is highlighted: its rows are encoded with category means computed from the other four folds. The test bar is encoded with means computed from all five training folds.](figures/cross-fitting.svg)

*Figure 3. Cross-fitting: each fold is encoded from the other folds, and the test rows from all the training rows.*

The program below gives a model a real feature $x$, with $y = 2x$ plus noise, and a column of 1,000 shop ids that has nothing to do with $y$. It encodes the shop ids twice with the same fitted `TargetEncoder` and reports $R^2$, the share of the label's variance a model explains: 1 is a perfect fit and 0 is no better than always predicting the mean. [The regression chapter](/introduction-to-linear-and-logistic-regression-in-python#metrics) defines it properly.

```python title="target_encoding.py"
import numpy as np
from sklearn.linear_model import LinearRegression
from sklearn.model_selection import KFold, train_test_split
from sklearn.preprocessing import TargetEncoder

rng = np.random.default_rng(0)
n = 2000
x = rng.normal(size=n)                      # a real feature
shop = rng.integers(0, 1000, size=n)        # 1000 shop ids, unrelated to y
y = 2 * x + rng.normal(size=n)
x_tr, x_te, s_tr, s_te, y_tr, y_te = train_test_split(
    x, shop.reshape(-1, 1), y, test_size=0.25, random_state=0)

te = TargetEncoder(cv=KFold(5, shuffle=True, random_state=0))
cross = te.fit_transform(s_tr, y_tr)        # each row encoded without its own fold
naive = te.transform(s_tr)                  # each row's own y is inside its mean
test = te.transform(s_te)
for name, enc in [("naive", naive), ("cross-fitted", cross)]:
    A = np.column_stack([x_tr, enc])
    m = LinearRegression().fit(A, y_tr)
    B = np.column_stack([x_te, test])
    print(f"{name:12s} shop weight {m.coef_[1]:.2f}  "
          f"train R2 {m.score(A, y_tr):.3f}  test R2 {m.score(B, y_te):.3f}")
```

```text output-of="target_encoding.py"
naive        shop weight 0.36  train R2 0.831  test R2 0.753
cross-fitted shop weight -0.01  train R2 0.798  test R2 0.820
```

With the naive encoding the useless shop column gets a weight of 0.36, the training $R^2$ rises to 0.831 and the test $R^2$ falls to 0.753. With cross-fitting the weight is about zero and the test $R^2$ is 0.820. On the same rows, `fit(X, y).transform(X)` is the leaky version and `fit_transform(X, y)` is the cross-fitted one.

**Leave-one-out encoding** encodes each row with the mean of the other rows of its category, which sounds like a fix but leaks in a subtler way. If a category's labels add up to $S$ over $n$ rows, row $i$ gets $(S - y_i)/(n - 1)$, which goes down exactly when $y_i$ goes up. Take a category with labels 0, 1 and 1, so $S = 2$. The row with label 0 is encoded as $2/2 = 1$, and both rows with label 1 as $1/2 = 0.5$. Inside the category a threshold at 0.75 separates the labels perfectly, and a flexible model such as a tree will find such thresholds. Cross-fitting with a few folds avoids this, because a fold holds many rows and one row's label barely moves its encoding.

<Quiz id="q4" />

### Feature hashing {#hashing}

**Feature hashing**, the hashing trick, skips the table of categories. A [hash function](/hashing#hash-functions) maps each category name to one of $D$ columns, $j = h(c) \bmod D$, and the row gets a 1 there. Nothing is stored or fitted, the width is fixed, and a category first seen in production simply hashes to some column, which suits huge or growing vocabularies such as words or user ids.

The price is [collisions](/hashing#collisions): different categories can share a column, and the model cannot tell them apart. They are more common than one expects. With 1,000 categories in $D = 1024$ columns, a given category shares its column with at least one other with probability

$$
1 - \left(1 - \tfrac{1}{1024}\right)^{999} \approx 0.623 .
$$

With $D = 2^{20}$ columns it is about 0.00095, so hashing uses a $D$ much larger than the number of categories, stored sparsely. scikit-learn's `FeatureHasher` also gives each category a sign taken from its hash value, so colliding categories cancel on average instead of piling up.

### Entity embeddings {#embeddings}

A neural network can learn its own encoding. An **entity embedding** gives each category a short dense vector of learned numbers, stored as one row of a table $E$ with one row per category, and the vectors are trained together with the rest of the network. Looking up a row is the same as multiplying the one-hot vector by $E$. With three categories and two dimensions,

$$
\begin{aligned}
E &= \begin{bmatrix} 0.2 & -0.1\\ 0.5 & 0.3\\ -0.4 & 0.8 \end{bmatrix},\\
(0, 1, 0)\,E &= (0.5,\ 0.3).
\end{aligned}
$$

So an embedding layer is a linear layer on one-hot input, implemented as a lookup. Categories that behave alike end up with nearby vectors, so a rare shop borrows strength from similar shops, and the vectors can be reused as features by other models. Embeddings need a neural network and enough data; [the neural network chapter](/neural-nets-the-talk-of-the-town) builds such networks, and [the language model chapter](/language-models-and-tokenization#embeddings) uses the same idea for words.

> [!NOORAL] Practice in Nooral
> - [Categories as numbers](nooral:lesson/da-encoding) is a short lesson on ordinal and one-hot codes.
> - [One-hot and ordinal encoding](nooral:topic/data-encoding) has presets for the soil column, the days of the week and a column of room counts with a real order.
> - [One-hot by hand](nooral:exercise/da-x-onehot) asks for the one-hot matrix of five flats and checks it.

## Reshaping skewed columns {#transforms}

Incomes, house prices and waiting times are right-skewed: most values are modest and a few are enormous. A linear model on such a column is pulled around by the few large rows. A transform that compresses large values changes the shape of the column, which scaling cannot do.

### Log, Box-Cox and Yeo-Johnson {#power}

The **log transform** $x \mapsto \ln x$ turns ratios into differences: 1, 10, 100 and 1000 become equally spaced in $\log_{10}$, at 0, 1, 2 and 3. It suits quantities that grow by multiplication, and a small change $\Delta$ in $\ln x$ is a change of about $100\Delta$ percent in $x$. Zeros have no logarithm, so counts are usually transformed with $\ln(1 + x)$, `np.log1p`.

The **Box-Cox transform** is a family of power transforms with a parameter $\lambda$, for $x > 0$:

$$
x^{(\lambda)} =
\begin{cases}
\dfrac{x^\lambda - 1}{\lambda}, & \lambda \ne 0,\\[1.2ex]
\ln x, & \lambda = 0.
\end{cases}
$$

At $\lambda = 1$ it only shifts $x$ by 1, at $\lambda = 0.5$ it is a shifted and scaled square root, and at $\lambda = 0$ the log. The value $\lambda$ is chosen by [**maximum likelihood**](/probability-and-statistics-for-ml#mle): the one that makes the transformed column most probable under a normal distribution. The **Yeo-Johnson transform** extends the same idea to zero and negative values by applying a Box-Cox-like power to $x + 1$ for $x \ge 0$ and a mirrored one to $1 - x$ for $x < 0$, so it works on any column.

The program in the box below draws 1,000 values whose log is normal, so the log is exactly right, and lets `PowerTransformer` estimate $\lambda$. The raw skew is 3.87 and the log brings it to −0.07. Box-Cox estimates $\lambda = 0.023$, close to the log's 0, and a brute-force search over a grid of $\lambda$ values finds the likelihood's maximum at the same 0.023. Yeo-Johnson estimates $\lambda = -0.064$, slightly different because it transforms $x + 1$.

<details><summary>Full program</summary>

```python title="transforms.py"
import numpy as np
from scipy import stats
from sklearn.preprocessing import PowerTransformer, QuantileTransformer

rng = np.random.default_rng(0)
x = rng.lognormal(mean=3, sigma=1, size=1000).reshape(-1, 1)  # right-skewed, positive
skew = lambda z: stats.skew(np.ravel(z))

bc = PowerTransformer(method="box-cox", standardize=False).fit(x)
yj = PowerTransformer(method="yeo-johnson", standardize=False).fit(x)
qt = QuantileTransformer(n_quantiles=1000, output_distribution="normal").fit(x)
grid = np.linspace(-1, 1, 2001)                               # lambda by brute force
llf = [stats.boxcox_llf(lam, x.ravel()) for lam in grid]

print(f"raw          skew {skew(x):.2f}")
print(f"log          skew {skew(np.log(x)):.2f}")
print(f"box-cox      skew {skew(bc.transform(x)):.2f}  lambda {bc.lambdas_[0]:.3f}")
print(f"yeo-johnson  skew {skew(yj.transform(x)):.2f}  lambda {yj.lambdas_[0]:.3f}")
print(f"quantile     skew {skew(qt.transform(x)):.2f}")
print(f"grid maximum of the log-likelihood at lambda {grid[np.argmax(llf)]:.3f}")
```

```text output-of="transforms.py"
raw          skew 3.87
log          skew -0.07
box-cox      skew 0.00  lambda 0.023
yeo-johnson  skew 0.00  lambda -0.064
quantile     skew 0.00
grid maximum of the log-likelihood at lambda 0.023
```

</details>

> [!DEEPER] Going deeper: the likelihood behind λ
>
> If the transformed values $x_i^{(\lambda)}$ are normal with mean $\mu$ and variance $\sigma^2$, the density of the original $x_i$ picks up the derivative of the transform, $x_i^{\lambda - 1}$ (the change-of-variables rule). Maximising over $\mu$ and $\sigma^2$ first leaves the profile log-likelihood
>
> $$
> \begin{aligned}
> \ell(\lambda) ={}& -\tfrac{n}{2} \ln \hat{\sigma}^2(\lambda)\\
> &+ (\lambda - 1) \textstyle\sum_i \ln x_i ,
> \end{aligned}
> $$
>
> where $\hat{\sigma}^2(\lambda)$ is the variance of the transformed values. The first term rewards a small spread and the second stops $\lambda$ from shrinking everything towards zero. This is what `scipy.stats.boxcox` and `PowerTransformer` maximise. The criterion is normality in this likelihood sense, and on a skewed sample it usually brings the skew close to zero as a side effect.
>
> Yeo-Johnson in full, with $\psi$ for the transform:
>
> $$
> \psi(\lambda, x) =
> \begin{cases}
> \frac{(x+1)^\lambda - 1}{\lambda}, & x \ge 0,\ \lambda \ne 0,\\[0.6ex]
> \ln(x + 1), & x \ge 0,\ \lambda = 0,\\[0.6ex]
> -\frac{(1-x)^{2-\lambda} - 1}{2-\lambda}, & x < 0,\ \lambda \ne 2,\\[0.6ex]
> -\ln(1 - x), & x < 0,\ \lambda = 2.
> \end{cases}
> $$

<Quiz id="q5" />

### The quantile transform {#quantile}

The **quantile transform** ignores the values and keeps only their order. Each training value is replaced by its position in the sorted column, a number between 0 and 1, and that position can be mapped on to a normal distribution through the inverse normal CDF $\Phi^{-1}$. Take the training values 1, 3, 5, 7 and 200. Sorted, they sit at positions 0, 0.25, 0.5, 0.75 and 1, so 200 lands at 1 exactly as an 8 would have. A new value 6 lies halfway between 5 and 7 and gets position 0.625, which is $\Phi^{-1}(0.625) \approx 0.319$ on the normal scale. (The extreme positions 0 and 1 would map to $\mp\infty$, so scikit-learn clips them.)

Outliers lose all their pull. The cost is that distances inside the column are distorted: two values far apart in the tail can end up as close as two neighbours in the middle. The program in the previous box applies `QuantileTransformer` too and gets a skew of 0.00.

### Monotone transforms and trees {#trees-invariant}

Log, Box-Cox, Yeo-Johnson and quantile transforms are all increasing functions: they never change the order of two values. A decision tree only ever asks whether a value is above or below a threshold, so a strictly increasing $g$ turns the question "$x \le t$?" into the equivalent "$g(x) \le g(t)$?". Every split available before is available after, with the same impurity, so the tree divides the training rows the same way. These transforms therefore cannot improve a tree, a random forest or a boosted tree ensemble. They help linear models, distance-based models and neural networks.

> [!DEEPER] Going deeper: where "the same tree" is not quite exact
>
> The partitions of the training rows are identical, but scikit-learn places a threshold halfway between two neighbouring values. Halfway on the log scale is the geometric mean on the original scale, so a new value that falls between two training values can go left in one tree and right in the other. Predictions on training rows agree; predictions on unseen values can differ slightly.

<Quiz id="q6" />

## Binning {#binning}

**Binning**, or discretisation, cuts a numeric column into intervals and replaces each value by its interval, usually one-hot encoded. A linear model then fits one level per bin, a step function, which can follow a curved relationship that a straight line cannot.

- **Equal-width bins** cut the range into intervals of the same length. The ten values 1, 2, 2, 3, 4, 7, 8, 9, 13 and 16 have range 15, so three bins have width 5, with edges at 1, 6, 11 and 16. They hold 5, 3 and 2 values.
- **Equal-frequency bins** put the edges at quantiles, so that each bin holds about the same number of values. With linear-interpolation quantiles the edges for three bins are 1, 3, 8 and 16.

Bin edges are learned from the training rows. Binning throws away differences within a bin and creates jumps at the edges, so it is useful mostly for linear models that need a curve, for rules people must read ("ages 18 to 25"), and for extreme values that should simply land in the top bin. scikit-learn's `KBinsDiscretizer` does both kinds; trees choose their own thresholds and need none.

> [!NOORAL] Practice in Nooral
> - [Binning a number](nooral:lesson/da-binning) is a short lesson on equal widths, equal counts and the step-shaped fit.
> - [Binning](nooral:topic/data-binning) fits bin means to a curve; compare 6 bins with 24 and watch the steps start to chase noise.
> - [Three equal-width bins](nooral:exercise/da-x-bins) asks for the bin counts of the ten values above and checks them.

## Creating features {#creation}

The most useful columns are often ones the table does not have yet.

### Features from knowledge of the problem {#domain}

- **Ratios and differences.** Price per square metre, debt divided by income and the time between two events often carry the signal more directly than the raw columns.
- **Parts of dates and text.** The day of the week, the hour, a holiday flag, the length of a message.
- **Counts and group statistics.** How many orders a customer placed, or the mean price in their town, computed on the training rows.

Cyclical quantities need care. Hours run from 0 to 23, and as plain numbers hour 23 and hour 0 are 23 apart although they are one hour apart. Mapping hour $h$ to the point $(\sin(2\pi h/24), \cos(2\pi h/24))$ on a circle fixes this. Hours 23 and 0 are then $2\sin(\pi/24) \approx 0.261$ apart, the same as any two neighbouring hours, and hours 0 and 12 are 2 apart, on opposite sides of the circle.

A created feature should have a plausible reason to help, add information the other columns lack, and be computable at prediction time. A feature known only after the outcome (the refund that follows a fraud) is target leakage again.

### Polynomial and interaction features {#interactions}

A linear model adds up weighted columns, so the effect of one column cannot depend on another. An **interaction feature** such as the product $x_1 x_2$ allows exactly that: in $w_1 x_1 + w_2 x_2 + w_3 x_1 x_2$ the effect of $x_1$ is $w_1 + w_3 x_2$, which changes with $x_2$. **Polynomial features** add all products of the inputs up to a chosen degree. For two inputs and degree 2 they are

$$
1,\ x_1,\ x_2,\ x_1^2,\ x_1 x_2,\ x_2^2 .
$$

The model is still linear in its weights and is fitted as before, while its curve or boundary bends in the original columns. The number of columns grows fast: $p$ inputs at degree $d$ give $\binom{p + d}{d}$ columns including the constant, 286 for 10 inputs at degree 3. Scale the inputs first, because high powers of unscaled columns differ by many orders of magnitude.

The XOR pattern shows an interaction in its purest form. Points fill the square from −1 to 1, and the class is 1 when $x_1$ and $x_2$ have the same sign, exactly when $x_1 x_2 > 0$. Neither column alone says anything about the class, and no straight line separates the classes. In the product column a single threshold at 0 does, as Figure 4 shows.

![Left: a square with axes x1 and x2 from -1 to 1, split into four quadrants. The top-right and bottom-left quadrants hold blue points (class 1, same sign); the other two hold orange points (class 0). No straight line separates the colours. Right: the same points placed along one axis, the product x1 times x2, from -1 to 1. All orange points lie left of 0 and all blue points right of it, so one threshold at 0 separates them.](figures/xor-product.svg)

*Figure 4. XOR: no straight line separates the classes in the plane, but one threshold on the product $x_1 x_2$ does.*

The program in the box below generates 400 such points. Their correlations with the class are −0.014 for $x_1$ and 0.078 for $x_2$. [Logistic regression](/logistic-regression-and-linear-classifiers#decision-boundary) on $x_1$ and $x_2$ gets a test accuracy of 0.570, barely above guessing; with the product column added it gets 0.990, and almost all of its weight, 43.3, sits on the product.

<details><summary>Full program</summary>

```python title="interaction.py"
import numpy as np
from sklearn.linear_model import LogisticRegression
from sklearn.model_selection import train_test_split
from sklearn.preprocessing import PolynomialFeatures

rng = np.random.default_rng(0)
X = rng.uniform(-1, 1, size=(400, 2))
y = (X[:, 0] * X[:, 1] > 0).astype(int)        # 1 when x1 and x2 share a sign
r = [np.corrcoef(X[:, j], y)[0, 1] for j in (0, 1)]
print(f"correlation with y: x1 {r[0]:.3f}, x2 {r[1]:.3f}")

X3 = np.column_stack([X, X[:, 0] * X[:, 1]])   # add the interaction column x1*x2
for name, A in [("x1, x2", X), ("x1, x2, x1*x2", X3)]:
    A_tr, A_te, y_tr, y_te = train_test_split(A, y, test_size=0.25, random_state=0)
    m = LogisticRegression(C=100).fit(A_tr, y_tr)
    print(f"{name:14s} test accuracy {m.score(A_te, y_te):.3f}  weights {m.coef_[0].round(1)}")

poly = PolynomialFeatures(degree=2).fit(X)
print(poly.get_feature_names_out(["x1", "x2"]))
```

```text output-of="interaction.py"
correlation with y: x1 -0.014, x2 0.078
x1, x2         test accuracy 0.570  weights [0.2 0.3]
x1, x2, x1*x2  test accuracy 0.990  weights [-0.5  0.1 43.3]
['1' 'x1' 'x2' 'x1^2' 'x1 x2' 'x2^2']
```

</details>

<Quiz id="q7" />

> [!NOORAL] Practice in Nooral
> - [New columns from old](nooral:lesson/da-new-features) is a short lesson on polynomial terms and products.
> - [Interaction features](nooral:topic/data-interactions) fits logistic regression to XOR and to circles; try the squares $x_1^2$ and $x_2^2$ on XOR and see why they do not help there.
> - [Polynomial features](nooral:topic/data-poly) raises the degree of a curve fit step by step and shows where the test error starts to rise.

## Selecting features {#selection}

Columns of noise give a model chances to fit accidents of the training rows, every column costs time, and a model with ten inputs is easier to explain than one with a thousand. Distances also lose contrast as columns are added, the [curse of dimensionality](/k-nearest-neighbours#curse). Feature selection keeps a subset of the columns.

### Filters, wrappers and embedded methods {#three-families}

**Filter methods** score each column on its own, without fitting the final model: its correlation with the label, an ANOVA F statistic, a chi-squared statistic for counts, or the mutual information. They are fast, but they judge each column alone. In XOR each column scores about zero with a filter although the two together decide the class.

**Wrapper methods** score subsets of columns by [cross-validating](/model-evaluation-and-validation#cross-validation) the model itself. **Forward selection** starts from no columns and repeatedly adds the one that improves the score most; backward elimination starts from all and removes. Choosing $k$ of $p$ columns forward tries $p + (p - 1) + \dots + (p - k + 1)$ subsets, each once per fold. Wrappers see how a column works with those already chosen, but they are slow and greedy.

**Recursive feature elimination** (RFE) is a cheaper backward search. It fits the model on all columns, drops the column with the smallest importance (the smallest absolute weight, for a linear model on standardised columns), refits, and repeats until $k$ columns remain.

**Embedded methods** select while fitting. The lasso's penalty sets some weights exactly to zero, and trees report how much each column reduced impurity; [the regularisation chapter](/bias-variance-and-regularization#lasso) and [the tree chapter](/from-branches-to-forests-decision-trees-and-random-forests-in-python#importance) explain both. For a classification label the embedded linear choice is L1-penalised logistic regression.

The program in the box below asks each method for 3 of the 10 columns of scikit-learn's diabetes data, whose columns are already scaled. With all 10 columns the cross-validated $R^2$ is 0.482. The filter and forward selection both choose bmi, bp and s5, with $R^2$ 0.463. RFE chooses bmi, s1 and s5, with 0.450: in the full model the correlated cholesterol columns s1 and s2 get large weights of opposite sign, −792 and 477, that partly cancel, and RFE keeps s1 for its size. Weights of correlated columns are a poor guide to importance, as [the explanations chapter](/explaining-models#pitfalls) discusses.

<details><summary>Full program</summary>

```python title="select.py"
from sklearn.datasets import load_diabetes
from sklearn.feature_selection import RFE, SelectKBest, SequentialFeatureSelector, f_regression
from sklearn.linear_model import LinearRegression
from sklearn.model_selection import cross_val_score

X, y = load_diabetes(return_X_y=True, as_frame=True)   # 10 columns, already scaled
lin = LinearRegression()
selectors = [
    ("filter", SelectKBest(f_regression, k=3)),
    ("forward", SequentialFeatureSelector(lin, n_features_to_select=3, cv=5)),
    ("RFE", RFE(lin, n_features_to_select=3)),
]
print(f"all 10   CV R2 {cross_val_score(lin, X, y, cv=5).mean():.3f}")
w = dict(zip(X.columns, lin.fit(X, y).coef_))
print(f"full-model weights: s1 {w['s1']:.0f}, s2 {w['s2']:.0f}")
for name, sel in selectors:
    cols = list(X.columns[sel.fit(X, y).get_support()])
    r2 = cross_val_score(lin, X[cols], y, cv=5).mean()
    print(f"{name:8s} {cols}  CV R2 {r2:.3f}")
```

```text output-of="select.py"
all 10   CV R2 0.482
full-model weights: s1 -792, s2 477
filter   ['bmi', 'bp', 's5']  CV R2 0.463
forward  ['bmi', 'bp', 's5']  CV R2 0.463
RFE      ['bmi', 's1', 's5']  CV R2 0.450
```

</details>

These scores are slightly optimistic, because the columns were chosen using all the rows that the cross-validation then scores. The next section shows how far that can go.

### Selection belongs inside cross-validation {#selection-in-cv}

The classic mistake is to select columns on the whole data set and only then [cross-validate](/model-evaluation-and-validation#cross-validation) the model on the chosen columns. The program below makes it on purpose. Its 50 rows have 2,000 columns of pure noise and labels that have nothing to do with them, so no method can honestly beat 50%.

```python title="selection_leak.py"
import numpy as np
from sklearn.feature_selection import SelectKBest, f_classif
from sklearn.linear_model import LogisticRegression
from sklearn.model_selection import cross_val_score
from sklearn.pipeline import make_pipeline

rng = np.random.default_rng(0)
X = rng.normal(size=(50, 2000))      # 50 rows, 2000 columns of pure noise
y = np.repeat([0, 1], 25)            # labels unrelated to X: 50% is the truth
model = LogisticRegression()

# Wrong: pick the 20 best columns using all 50 rows, then cross-validate.
X20 = SelectKBest(f_classif, k=20).fit_transform(X, y)
wrong = cross_val_score(model, X20, y, cv=5).mean()

# Right: the selection is a step of the model, refitted inside every fold.
pipe = make_pipeline(SelectKBest(f_classif, k=20), model)
right = cross_val_score(pipe, X, y, cv=5).mean()
print(f"selected before CV: {wrong:.2f}   selected inside CV: {right:.2f}")
```

```text output-of="selection_leak.py"
selected before CV: 0.98   selected inside CV: 0.46
```

Selected before cross-validation, the noise looks 98% predictive: among 2,000 random columns some agree with the 50 labels by chance, and the selection found them using the very rows the folds later test on. Inside a pipeline the selection is redone on each fold's training rows, and the accuracy falls to 0.46, about chance. Every fitted step of this chapter belongs inside the folds in the same way.

<Quiz id="q8" />

> [!NOORAL] Practice in Nooral
> - [Keeping the columns that help](nooral:lesson/da-select) is a short lesson on filters, forward selection and the lasso.
> - [Feature selection](nooral:topic/data-select) runs all three on rents with columns of noise added; raise the number of noise columns and watch the filter's scores.
> - [Data and features](nooral:course/da-course) is the course for this part, from describing a column to selecting features.

## The steps together, and where they go next {#column-transformer}

scikit-learn's `ColumnTransformer` applies a treatment per column side by side, and wrapped in a pipeline with the model it learns every fitted number from the training rows in one `fit` call. On the harvest table, standard scaling of rain, fertiliser and sun with one-hot soil (clay as the baseline) gives a linear model with a test $R^2$ of 0.807.

<details><summary>Full program</summary>

```python title="columns.py"
import pandas as pd
from sklearn.compose import ColumnTransformer
from sklearn.linear_model import LinearRegression
from sklearn.model_selection import train_test_split
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import OneHotEncoder, StandardScaler

df = pd.read_csv("data/harvest.csv")
df["soil"] = df["soil"].map({0: "loam", 1: "clay", 2: "sand"})
X, y = df.drop(columns="yield"), df["yield"]
X_tr, X_te, y_tr, y_te = train_test_split(X, y, test_size=0.25, random_state=0)

prep = ColumnTransformer([
    ("num", StandardScaler(), ["rain", "fertiliser", "sun"]),
    ("cat", OneHotEncoder(drop="first", handle_unknown="ignore"), ["soil"]),
])
model = make_pipeline(prep, LinearRegression()).fit(X_tr, y_tr)   # fitted on training rows only
print(prep.get_feature_names_out())
print(f"test R2 {model.score(X_te, y_te):.3f}")
```

```text output-of="columns.py"
['num__rain' 'num__fertiliser' 'num__sun' 'cat__soil_loam'
 'cat__soil_sand']
test R2 0.807
```

</details>

[Data Preprocessing III](/ml-pipelines-leakage-and-imbalance) builds on this with custom transformers, searches over preprocessing choices, and the leaks no pipeline can catch. Before reading it, try this: a column of 30 city names feeds a k-NN model, and a column of 50,000 product ids feeds a gradient-boosted tree. Decide for each which encoding you would use and whether it needs cross-fitting or scaling.

## Sources {#sources}

- G. E. P. Box and D. R. Cox, "An Analysis of Transformations", Journal of the Royal Statistical Society, Series B, 1964.
- I.-K. Yeo and R. A. Johnson, "A new family of power transformations to improve normality or symmetry", Biometrika, 2000.
- D. Micci-Barreca, "A preprocessing scheme for high-cardinality categorical attributes in classification and prediction problems", SIGKDD Explorations, 2001.
- K. Weinberger, A. Dasgupta, J. Langford, A. Smola and J. Attenberg, "Feature Hashing for Large Scale Multitask Learning", ICML 2009.
- C. Guo and F. Berkhahn, "Entity Embeddings of Categorical Variables", arXiv, 2016.
- I. Guyon, J. Weston, S. Barnhill and V. Vapnik, "Gene Selection for Cancer Classification using Support Vector Machines", Machine Learning, 2002 (recursive feature elimination).
- C. Ambroise and G. J. McLachlan, "Selection bias in gene extraction on the basis of microarray gene-expression data", PNAS, 2002 (selection outside cross-validation).
