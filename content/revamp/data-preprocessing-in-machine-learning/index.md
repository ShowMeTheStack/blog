---
title: "Data Preprocessing I: Assessment, Exploration and Cleaning"
slug: "data-preprocessing-in-machine-learning"
date: "2025-03-25T03:42:16.232Z"
updated: "2026-12-14"
description: "Before a model sees a table, someone has to check what the table holds, look at its columns, and repair its gaps, wild values and duplicates. This chapter does that on real penguin measurements and a harvest table with holes, and shows what each repair does to the numbers."
tags: [machine-learning, data-preprocessing, eda, missing-data, imputation, outliers, pandas, scikit-learn]
series: "Machine Learning with Python"
series_order: 8
teaches: [preprocessing-workflow, initial-data-assessment, univariate-eda, multivariate-eda, missing-data-mcar-mar-mnar, simple-imputation, knn-imputation, iterative-imputation-mice, missing-indicator-features, outlier-detection-iqr-z, robust-statistics, winsorization, duplicates-and-inconsistent-values, outlier-detection-isolation-forest-dbscan]
mentions: [pandas-dataframe, missing-data-handling, descriptive-statistics-skew-quantiles, covariance-correlation, fit-on-train-only, data-leakage, standard-minmax-robust-scaling, log-boxcox-yeojohnson, isolation-forest, dbscan-core-border-noise, sklearn-pipelines]
prerequisites: [pandas-and-numpy-heroes-behind-the-scenes, probability-and-statistics-for-ml]
merged_from: [data-preprocessing-in-machine-learning]
---

A model learns only from the table it is given. If a column holds a typing error, the model learns from the error; if a fifth of a column is blank, most models refuse to train at all. Preprocessing is the work between receiving a table and fitting a model: checking what the table holds, looking at its columns one at a time and in pairs, and repairing gaps, wild values and duplicates. [The next chapter](/ml-feature-engineering-and-encoding) turns the clean table into features by scaling, encoding and transforming them.

Two tables run through the chapter. The first is the Palmer Penguins table: one row per penguin, with species, island, bill and flipper measurements, body mass, sex and year, and a few real gaps. The second is a valley harvest table from Nooral, the machine-learning workbench used throughout this series: one row per farm plot, with rain, soil type, fertiliser, hours of sunshine and the wheat it yielded, and about a tenth of its cells blanked out. Nooral runs in the browser and sends nothing anywhere; its replay links below open the same tables.

**Prerequisites:** [NumPy and pandas](/pandas-and-numpy-heroes-behind-the-scenes) for DataFrames, and [probability and statistics](/probability-and-statistics-for-ml) for means, standard deviations, quantiles and correlation.

## The order of the work {#workflow}

Some steps learn numbers from the data and others do not. Fixing a misspelled island name learns nothing; filling a gap with the column's mean learns the mean. A step that learns a number is part of the model and must be learned from the training rows alone. If the test rows help compute the mean that fills the gaps, the test score has seen them and no longer measures how the model does on new data. This mistake is called leakage, and [the chapter on pipelines and leakage](/ml-pipelines-leakage-and-imbalance#fit-on-train) is devoted to it.

![Seven boxes joined by arrows. Receive the table, then assess it (shape, types, gaps), then fix what learns nothing (types, spellings, duplicates), then split off the test rows. The training rows are explored and the repairs (fill values, fences) are fitted on them, while the test rows are set aside. The last box trains the model on the repaired training rows, applies the same repairs to the test rows and scores the model on them.](figures/workflow.svg)

*Figure 1. The order of preprocessing. Repairs that learn numbers are fitted after the split, on the training rows only.*

The steps are:

1. **Assess** the table: how many rows and columns, what each column holds, how many cells are missing.
2. **Fix what learns nothing**: wrong types, inconsistent spellings, impossible values, exact duplicates. Duplicates go before the split, or copies of one row can land on both sides of it.
3. **Split** off the test rows, as [the chapter on evaluation](/model-evaluation-and-validation#holdout) explains.
4. **Explore** the training rows: one column at a time, then columns together.
5. **Fit the repairs** on the training rows (fill values for gaps, fences for outliers) and apply them, unchanged, to every other row.

For brevity the programs below look at whole tables; each section says where a real project fits on the training rows only.

## Assessing a table {#assessment}

The first look at a table answers plain questions. What is one row? How many rows and columns are there? Which columns are numbers, and which are categories stored as numbers? Which column is the target? How many cells are missing, and where? Are any rows repeated?

This program answers them for the penguin table. The table stores categories as codes: island 0, 1, 2 for Biscoe, Dream and Torgersen, sex 0 and 1 for female and male, and species 0, 1, 2 for Adelie, Chinstrap and Gentoo. Blank cells are read as missing.

```python title="assess.py"
import pandas as pd

df = pd.read_csv("data/penguins.csv")
print("shape:", df.shape)
summary = pd.DataFrame({
    "dtype": df.dtypes.astype(str),
    "missing": df.isna().sum(),
    "distinct": df.nunique(),
})
print(summary.to_string())
print("rows with a gap:", df.isna().any(axis=1).sum())
print("duplicate rows:", df.duplicated().sum())
```

```text output-of="assess"
shape: (344, 8)
                  dtype  missing  distinct
island            int64        0         3
bill_length     float64        2       164
bill_depth      float64        2        80
flipper_length  float64        2        55
body_mass       float64        2        94
sex             float64       11         2
year              int64        0         3
species           int64        0         3
rows with a gap: 11
duplicate rows: 0
```

- **Types can mislead.** Island, sex, year and species are all stored as numbers, but only the measurements are quantities. A model given island codes as a number would treat Torgersen as "twice Dream". The distinct counts give them away: a column with 3 distinct values in 344 rows is almost certainly a category. Year is a borderline case: it has an order, but with only 3 values it is better treated as a category or left out.
- **Sex is `float64` although its values are 0 and 1.** A NumPy integer column cannot hold a missing value, so pandas stores any number column with a gap as floating point, where the gap is NaN. A float column of codes is a hint that the column has gaps.
- **The gaps are not spread evenly.** Each measurement column misses 2 values and sex misses 11, yet only 11 rows have a gap. The 2 birds with no measurements also have no sex recorded, so the gaps sit in the same rows. A table with the same number of gaps scattered at random would lose more rows to them.
- **No row is repeated exactly.** That does not rule out the same bird entered twice with a typo; [a later section](#duplicates) looks for those.

`df.info()` and `df.describe()` give the same picture in another layout, and `df.memory_usage(deep=True)` reports each column's memory, which matters for large tables.

<Quiz id="q1" />

## One column at a time {#univariate}

Univariate exploration looks at each column on its own. For a number column: where is it centred, how spread out is it, what shape does it have, and do some values sit far from the rest? For a category column: how often does each level occur, and are some levels too rare to learn from?

**Centre.** The mean is the sum divided by the count; the median is the middle value after sorting. One huge value drags the mean towards it and leaves the median almost where it was.

**Spread.** The standard deviation measures the typical distance from the mean. The [quartiles](/probability-and-statistics-for-ml#describe) split the sorted values into four equal parts: $Q_1$ has a quarter of the values below it, the median $Q_2$ half, and $Q_3$ three quarters. The interquartile range $\text{IQR} = Q_3 - Q_1$ is the width of the middle half.

**Shape.** [Skewness](/probability-and-statistics-for-ml#describe) measures lopsidedness: positive when a long tail stretches to the right, which usually puts the mean above the median. Kurtosis measures how heavy the tails are compared with a normal distribution.

A small example fixes the quartiles. Nine parcel deliveries took 5, 3, 7, 4, 40, 5, 6, 4 and 5 minutes. Sorted, they are 3, 4, 4, 5, 5, 5, 6, 7, 40. The median is the fifth value, 5. NumPy and pandas compute quantiles by linear interpolation: the $q$-quantile of $n$ sorted values sits at position $(n-1)q$, counting from 0. Here $(n-1)q = 8 \times 0.25 = 2$ for $Q_1$ and $8 \times 0.75 = 6$ for $Q_3$, so

$$
\begin{aligned}
Q_1 &= x_{(2)} = 4,\quad Q_3 = x_{(6)} = 6,\\
\text{IQR} &= 6 - 4 = 2.
\end{aligned}
$$

The mean is $79/9 \approx 8.78$, far above the median 5, because of the single 40. Other quartile conventions (the medians of the lower and upper halves, for example) can differ slightly on small samples.

On the penguins, body mass has mean 4201.8 g, median 4050.0 g and skewness 0.470: a mild tail of heavy birds. The species counts are 152 Adelie, 124 Gentoo and 68 Chinstrap, so the classes are uneven but none is rare. A histogram of body mass shows two humps, one for the heavy Gentoos (5076.0 g on average) and one for the other two species (Adelies average 3700.7 g), which no single mean and standard deviation describes.

<details><summary>Full program: penguin columns alone and in pairs</summary>

```python title="eda.py"
import pandas as pd

df = pd.read_csv("data/penguins.csv")
df["species"] = df["species"].map({0: "Adelie", 1: "Chinstrap", 2: "Gentoo"})
mass = df["body_mass"]
print(f"body mass: mean {mass.mean():.1f} g, median {mass.median():.1f} g, "
      f"sd {mass.std():.1f} g, skew {mass.skew():.3f}")
print(df["species"].value_counts().to_string())
print(df.groupby("species")["body_mass"].agg(["mean", "median", "std"]).round(1).to_string())
pair = ["bill_length", "bill_depth"]
r_all = df[pair].corr().iloc[0, 1]
print(f"bill length vs bill depth, all birds: r = {r_all:.3f}")
for name, g in df.groupby("species"):
    print(f"  {name:9s} r = {g[pair].corr().iloc[0, 1]:.3f}")
rho = df[pair].corr(method="spearman").iloc[0, 1]
print(f"Spearman, all birds: {rho:.3f}")
```

```text output-of="eda"
body mass: mean 4201.8 g, median 4050.0 g, sd 802.0 g, skew 0.470
species
Adelie       152
Gentoo       124
Chinstrap     68
             mean  median    std
species                         
Adelie     3700.7  3700.0  458.6
Chinstrap  3733.1  3700.0  384.3
Gentoo     5076.0  5000.0  504.1
bill length vs bill depth, all birds: r = -0.235
  Adelie    r = 0.391
  Chinstrap r = 0.654
  Gentoo    r = 0.643
Spearman, all birds: -0.222
```

</details>

## Columns together {#multivariate}

Multivariate exploration looks at how columns relate to each other and to the target: a scatter plot for two number columns, a correlation matrix for many, a crosstab of counts for two categories, and a grouped summary (`groupby`) for a number column split by a category.

**Correlation** measures how close two columns come to a straight-line relation. Pearson's $r$ runs from $-1$ to $1$ and is sensitive to outliers, as the [statistics chapter](/probability-and-statistics-for-ml#correlation) shows. Spearman's correlation is Pearson's $r$ on the ranks, so it measures any relation that only goes up (or only down) and shrugs off extreme values. Two warnings apply: a strong pattern can have $r$ near 0 if it is curved, and correlation does not say which column causes the other, or whether a third one drives both.

The penguins give a striking example of a third column at work. Across all birds, bill length and bill depth have $r = -0.235$: longer bills seem to be shallower. Within each species the relation reverses: $r = 0.391$ for Adelie, $0.654$ for Chinstrap and $0.643$ for Gentoo. Gentoos have long, shallow bills and Adelies short, deep ones, so pooling the species creates a downward trend that no species has. This reversal is **Simpson's paradox**, and it is why a relation is split by the obvious categories before it is trusted.

![A scatter plot of bill depth against bill length for the penguins, with the three species in different colours and markers. Within each species cloud a short line rises from left to right. One long dashed line across all the birds falls from left to right.](figures/simpson.svg)

*Figure 2. Bill length against bill depth. Each species has a rising trend; all birds together have a falling one.*

For a target column, the same tools show which features carry information. A grouped summary of body mass by species shows that mass alone separates Gentoos from the rest, but hardly separates Adelies from Chinstraps (3700.7 g against 3733.1 g on average).

> [!NOORAL] Practice in Nooral
> - [One column at a glance](nooral:lesson/da-describe) builds the box plot and histogram of one column step by step.
> - [Columns in pairs](nooral:lesson/da-relations) moves from scatter plots to correlation and its traps.
> - [A weak r, a strong pattern](nooral:exercise/da-x-corr-trap) asks you to judge a curved relation whose $r$ is small.

## Why values go missing {#mechanisms}

Before filling a gap, ask why it is there: the answer decides whether dropping or filling can be trusted. Rubin's classification has three cases. Write $M$ for the indicator that a value is missing, $X_{\text{obs}}$ for everything observed and $X_{\text{mis}}$ for the values that are missing.

> [!DEFINITION] Missingness mechanisms
> - **Missing completely at random (MCAR):** the chance of a gap depends on nothing in the data, $P(M \mid X_{\text{obs}}, X_{\text{mis}}) = P(M)$. A test tube dropped on the floor is MCAR.
> - **Missing at random (MAR):** the chance depends only on values that were observed, $P(M \mid X_{\text{obs}}, X_{\text{mis}}) = P(M \mid X_{\text{obs}})$. If a field team skips weighing birds on one island, and the island is recorded, mass is MAR.
> - **Missing not at random (MNAR):** the chance depends on the missing value itself, or on something never recorded that is related to it. People with high incomes leave the income question blank more often; a temperature sensor fails when it overheats.

The three cases differ in what dropping the incomplete rows does. Under MCAR, the complete rows are a random sample of all rows, so their statistics are unbiased, only noisier. Under MAR they can be biased, but the bias can be repaired from the observed columns, because those columns explain who is missing. Under MNAR, the observed columns can repair at most part of it; the rest needs knowledge of why the values are missing.

The program below makes this concrete. Students record study hours (always) and an exam score of $40 + 6 \times \text{hours}$ plus noise, so the average score is 70. A third of the scores then go missing in three ways: at random (MCAR), mostly for students who studied under 5 hours (MAR), or mostly for students who scored under 70 (MNAR). The program reports the mean of the complete rows, and the mean after filling each gap with a straight-line prediction from hours fitted on the complete rows.

```python title="mechanisms.py"
import numpy as np

rng = np.random.default_rng(0)
n = 100_000
hours = rng.normal(5, 2, n)                        # always recorded
score = 40 + 6 * hours + rng.normal(0, 8, n)       # gets gaps
gaps = {
    "MCAR": rng.random(n) < 0.35,
    "MAR": rng.random(n) < np.where(hours < 5, 0.6, 0.1),
    "MNAR": rng.random(n) < np.where(score < 70, 0.6, 0.1),
}
print(f"true mean score {score.mean():.2f}")
for name, miss in gaps.items():
    seen = ~miss
    slope, icept = np.polyfit(hours[seen], score[seen], 1)
    filled = np.where(miss, icept + slope * hours, score)
    print(f"{name:4s} missing {miss.mean():.1%}  complete rows {score[seen].mean():.2f}"
          f"  filled from hours {filled.mean():.2f}")
```

```text output-of="mechanisms"
true mean score 70.00
MCAR missing 35.1%  complete rows 70.02  filled from hours 70.00
MAR  missing 35.1%  complete rows 73.65  filled from hours 69.99
MNAR missing 34.9%  complete rows 74.39  filled from hours 71.45
```

Under MCAR both estimates are right. Under MAR the complete rows overstate the mean by more than 3 points, because students who studied little are missing more often, but filling from hours brings it back to 69.99: hours explains who is missing. Under MNAR the gaps depend on the score itself. Filling from hours repairs part of the bias, since low scores go with few hours, but the estimate stays at 71.45, too high.

![Three scatter plots side by side of exam score against study hours, each with a similar cloud of students. Filled dots are recorded scores and hollow dots are missing ones. In the MCAR panel the hollow dots are scattered everywhere. In the MAR panel they crowd the shaded left half, where hours are low. In the MNAR panel they crowd the shaded lower part, where scores are low.](figures/mechanisms.svg)

*Figure 3. Which scores go missing under each mechanism. Under MAR the gaps follow a recorded column; under MNAR they follow the missing score itself.*

The data cannot tell MAR from MNAR, because the evidence is in the missing values; telling them apart takes knowledge of how the data were collected. They can sometimes rule out MCAR: compare the rows with a gap against the rows without one, column by column (Little's test formalises this). If the birds without a mass come mostly from one island, the gaps are not completely random.

<Quiz id="q2" />

## Filling the gaps {#imputation}

Most scikit-learn models refuse a table with NaN in it, so every gap must go: either the row goes, or the gap is filled. Filling is called **imputation**.

**Dropping rows** (complete-case analysis) is safe under MCAR when few rows are affected, but it wastes data quickly. If each of $d$ columns misses a fraction $p$ of its cells independently, a row is complete with probability $(1-p)^d$. The harvest table blanks 10% of the cells in its 4 feature columns, so only $0.9^4 \approx 0.656$ of the rows are expected to be complete: about 131 of 200. The real table keeps 129. **Dropping a column** is reasonable when most of it is missing and it carries little information.

**Simple imputation** fills every gap in a column with one number learned from the present values: the mean, the median (better for skewed columns), the most frequent value (for categories), or a constant chosen by hand.

Filling with the mean keeps the column's mean but shrinks its spread, because every filled value sits exactly at the centre. Suppose $n_o$ values are present, with mean $\bar{x}$ and variance $s^2 = \frac{1}{n_o}\sum (x_i - \bar{x})^2$, and the other $n - n_o$ cells are filled with $\bar{x}$. The mean stays $\bar{x}$, the filled cells add nothing to the sum of squares, and the variance becomes

$$
\begin{aligned}
s_{\text{new}}^2 &= \frac{n_o\, s^2}{n},\\
s_{\text{new}} &= s\sqrt{\frac{n_o}{n}} .
\end{aligned}
$$

The column then looks more certain than it is, and its correlations with other columns are pulled towards 0.

**k-nearest-neighbour imputation** fills a gap with the average of that column over the $k$ rows most similar to this one. Similarity is measured on the columns both rows have: scikit-learn's `KNNImputer` uses the Euclidean distance over the shared columns, scaled up by (number of columns) / (number of shared columns). Since the distance adds raw differences, a column in hundreds of millimetres outweighs one in single units, so scale the columns first ([the next chapter](/ml-feature-engineering-and-encoding#scaling) shows how).

**Iterative imputation** models each column with gaps as a regression on the other columns. It starts from simple fills, then goes round the columns: fit a regression for column 1 on the rest using the rows where column 1 is present, predict its gaps, move to column 2, and so on, repeating until the fills stop changing. In statistics this is called MICE, multiple imputation by chained equations, and the "multiple" matters: the full method draws each fill from the regression's predictive distribution rather than taking the prediction, repeats the whole process several times, and combines the analyses, so that the uncertainty of the fills shows up in the final answer. scikit-learn's `IterativeImputer` returns a single deterministic fill unless asked otherwise.

The program compares these strategies on the sun column of the harvest table.

```python title="impute.py"
import pandas as pd
from sklearn.experimental import enable_iterative_imputer  # noqa: F401
from sklearn.impute import IterativeImputer, KNNImputer, SimpleImputer

X = pd.read_csv("data/harvest-gaps.csv").drop(columns="yield")
print(f"missing cells {X.isna().sum().sum()} of {X.size}:", X.isna().sum().to_dict())
sun = X["sun"]
print(f"sun, {sun.count()} present values: mean {sun.mean():.2f}, sd {sun.std(ddof=0):.2f}")
kept = X.dropna()
print(f"drop rows:  {len(kept)} rows left, sd {kept['sun'].std(ddof=0):.2f}")
imputers = {
    "mean": SimpleImputer(strategy="mean"),
    "median": SimpleImputer(strategy="median"),
    "5 nearest": KNNImputer(n_neighbors=5),
    "iterative": IterativeImputer(random_state=0),
}
j = X.columns.get_loc("sun")
for name, imp in imputers.items():
    filled = imp.fit_transform(X)[:, j]
    print(f"{name:10s}  mean {filled.mean():.2f}, sd {filled.std():.2f}")
```

```text output-of="impute"
missing cells 83 of 800: {'rain': 18, 'soil': 17, 'fertiliser': 19, 'sun': 29}
sun, 171 present values: mean 502.26, sd 116.97
drop rows:  129 rows left, sd 116.73
mean        mean 502.26, sd 108.16
median      mean 500.05, sd 108.30
5 nearest   mean 510.58, sd 111.12
iterative   mean 502.25, sd 108.16
```

The standard deviations are population ones (`ddof=0`), as in the formula. Mean filling shrinks the sd of sun from 116.97 to $116.97 \times \sqrt{171/200} \approx 108.16$, as predicted, and the median fill does much the same. The nearest-neighbour fills follow the rows they came from and keep more of the spread (111.12). Iterative imputation does no better than the mean here, because in this table sun is independent of rain, soil and fertiliser, so a regression on them can only predict the average. Imputing from other columns helps only as far as they predict the missing one. Yield does depend on sun, but it is the target and is unknown for new plots, so it cannot be used to fill their gaps. (Soil is a category code; a real pipeline would fill it with its most frequent value, as [the pipelines chapter](/ml-pipelines-leakage-and-imbalance#column-transformer) does with a `ColumnTransformer`.)

<NooralReplay input="verify/nooral/harvest-mean.json" label="Replay this imputation in Nooral" />

Nooral's replay of the same table agrees: 83 of 800 cells missing over 71 rows, and sun's sd 117 after dropping rows, 108 after mean or median filling and 111 after filling from 5 similar rows. Its nearest-neighbour fill gives 111.10 where scikit-learn gives 111.12. The difference comes from one plot with only rain and soil recorded: six plots with rain missing and the same soil are all at distance 0 from it, and the two programs keep a different five of the six.

> [!DEEPER] Going deeper: when a neighbour is a twin by accident
>
> The scaled distance over shared columns treats two rows that share one column, and agree on it, as identical. In the harvest table the plot that ties has rain and soil recorded; the six plots at distance 0 lack rain, so the only column compared is soil, a category with three levels. Any fill computed from them is closer to a guess from the soil type alone. `KNNImputer` has no setting that requires a minimum number of shared columns, so rows with most cells missing are better checked by hand or given a missing indicator. Scaling the columns first changes which rows are near, but not this tie.

**Problem.** A column of 20 plot areas has 15 values present, with mean 50 m² and population standard deviation 8 m². The 5 gaps are filled with the mean. What are the new mean and standard deviation? If the 5 areas were missing because their owners did not want to report large plots, which of the two numbers is wrong, and in which direction?

> [!SOLUTION] Show solution
>
> 1. The filled values equal the mean, so the mean stays 50 m².
> 2. The filled values add nothing to the sum of squared deviations, so with $n_o = 15$ and $n = 20$,
>
>    $$
>    s_{\text{new}} = 8 \sqrt{\frac{15}{20}} \approx 6.93 \text{ m}^2 .
>    $$
>
> 3. If large plots are the ones missing, the gaps are MNAR. The mean of all 20 areas is then above 50 m², so the filled mean is too low. The 8 m² of the present areas probably understates the true spread already, since the largest plots are absent, and 6.93 m² understates it further. No fill computed from the 15 present areas can correct either number.

**Fit on the training rows.** In a real project, every imputer is fitted with `imp.fit(X_train)` and then applied with `imp.transform(X_test)`, so the fill values come from the training rows alone. [The pipelines chapter](/ml-pipelines-leakage-and-imbalance#pipelines) wraps this into a pipeline so that it cannot be forgotten.

<Quiz id="q3" />

## Missing-indicator features {#indicators}

A gap can carry information. A loan applicant who leaves income blank, a patient whose test was never ordered, a sensor that went silent when it overheated: in each case the gap itself says something about the row. Once the gap is filled, that is lost unless it is kept in a separate column.

A **missing indicator** is a 0/1 column that is 1 where the original value was missing. scikit-learn adds one per column with gaps when an imputer is created with `add_indicator=True`, or separately with `MissingIndicator`. The model can then learn its own correction for rows that were filled, which is the simplest way to help a predictive model when the gaps are MNAR, provided the reason for missingness stays the same when the model is used.

<details><summary>Full program: a median fill with indicators</summary>

```python title="indicator.py"
import numpy as np
from sklearn.impute import SimpleImputer

train = np.array([[1.0, 20.0],
                  [np.nan, 30.0],
                  [3.0, np.nan],
                  [5.0, 50.0]])
imp = SimpleImputer(strategy="median", add_indicator=True)
print(imp.fit_transform(train))
print("learned medians:", imp.statistics_)
test = np.array([[np.nan, np.nan]])
print("test row:", imp.transform(test))
```

```text output-of="indicator"
[[ 1. 20.  0.  0.]
 [ 3. 30.  1.  0.]
 [ 3. 30.  0.  1.]
 [ 5. 50.  0.  0.]]
learned medians: [ 3. 30.]
test row: [[ 3. 30.  1.  1.]]
```

</details>

In this small example the training table has two columns, each with one gap. The imputer learns the medians 3 and 30, fills the gaps with them and appends two indicator columns; a test row with both values missing becomes 3, 30, 1, 1. Some models need no imputation: scikit-learn's `HistGradientBoostingClassifier` and its [decision trees and forests](/from-branches-to-forests-decision-trees-and-random-forests-in-python#greedy) learn during training which side of each split the missing values should go to, which has much the same effect as an indicator.

<Quiz id="q4" />

> [!NOORAL] Practice in Nooral
> - [Missing values](nooral:lesson/da-missing) shows the gaps in red, then drops or fills them.
> - [What filling does to a spread](nooral:exercise/da-x-impute-sd) asks for the sd after a mean fill and checks it.
> - [What dropping costs](nooral:exercise/da-x-drop-count) asks how many rows survive when every column has a few gaps.
> - [A harvest table with holes](nooral:exercise/da-x-wf-gaps) has you build an imputing workflow on the canvas.

## Outliers {#outliers}

An outlier is a value far from the rest of its column. It can be one of three things, each calling for a different response.

- **An error**: a lost decimal point, a value in the wrong unit, a sentinel such as $-1$ or 9999 meaning "not recorded". Fix it if the right value is known, otherwise treat it as missing.
- **A real but extreme value**: a very long career, a very large house. Keep it; it is part of what the model must learn, though a transformation such as a logarithm ([next chapter](/ml-feature-engineering-and-encoding#power)) may tame it.
- **The thing being looked for**: a fraudulent payment, a failing pump. Removing it removes the signal. This is anomaly detection, where the outliers are the point.

Only knowledge of the data decides which case applies: the rules below find candidates, and a person decides what they are.

**The box-plot rule** ([Tukey's fences](/probability-and-statistics-for-ml#describe)) flags values more than $k$ interquartile ranges outside the box:

$$
\begin{aligned}
\text{lower fence} &= Q_1 - k\,\text{IQR},\\
\text{upper fence} &= Q_3 + k\,\text{IQR},
\end{aligned}
$$

with $k = 1.5$ by convention. For the deliveries, $Q_1 = 4$, $Q_3 = 6$ and $\text{IQR} = 2$, so the fences are $4 - 1.5 \times 2 = 1$ and $6 + 1.5 \times 2 = 9$, and 40 is flagged.

![A box plot of delivery times. The box runs from Q1 = 4 to Q3 = 6 with the median at 5. Whiskers reach the smallest and largest values inside the fences, 3 and 7. Dashed fences stand at 1 and 9. After a break in the axis, the value 40 is marked as an outlier.](figures/boxplot.svg)

*Figure 4. The box plot of the nine deliveries. Whiskers end at the last values inside the fences, and 40 lies far beyond the upper fence.*

**The [z-score](/probability-and-statistics-for-ml#distributions) rule** flags values more than 3 standard deviations from the mean, $|z| = |x - \bar{x}|/s > 3$. It assumes a roughly normal column, and the outlier inflates the very mean and standard deviation it is measured with. For the deliveries, $\bar{x} \approx 8.78$ and the population standard deviation is about 11.09, so 40 has $z \approx 2.81$ and is not flagged. In a sample this small it never could be, since no value can be more than $\sqrt{n-1}$ standard deviations from the mean, and $\sqrt{8} \approx 2.83$.

**The robust z-score** replaces the mean by the median and the standard deviation by the median absolute deviation, $\text{MAD} = \text{median}(|x_i - \text{median}|)$. Iglewicz and Hoaglin's modified z-score is $0.6745\,(x - \text{median})/\text{MAD}$, and a common cutoff is 3.5. (The factor 0.6745 makes the MAD comparable with a standard deviation for normal data.) For the deliveries the distances from the median 5 are 2, 1, 1, 0, 0, 0, 1, 2 and 35, so the MAD is 1 and 40 scores $0.6745 \times 35 \approx 23.6$, flagged clearly.

> [!DEEPER] Going deeper: why the 3-sd rule needs at least 11 values
>
> Shift the data so that $\bar{x} = 0$ and look at one value, $x_1$. The others sum to $-x_1$, so by the Cauchy-Schwarz inequality their squares sum to at least $x_1^2/(n-1)$. With the population variance $s^2 = \frac{1}{n}\sum x_i^2$,
>
> $$
> \begin{aligned}
> n s^2 &\ge x_1^2 + \frac{x_1^2}{n-1}
> = \frac{n\,x_1^2}{n-1},\\
> |z_1| &= \frac{|x_1|}{s} \le \sqrt{n-1}.
> \end{aligned}
> $$
>
> This is Samuelson's inequality. A $z$ above 3 needs $\sqrt{n-1} > 3$, so at least 11 values. With the sample standard deviation (dividing by $n-1$) the bound is $(n-1)/\sqrt{n}$, which also passes 3 first at $n = 11$. Interviewers like this one: the 3-sd rule cannot find a single wild value among 10.

The program applies all three rules to the wildflower table from Nooral: 150 flowers with stem heights from 10.1 to 39.2 cm, except that one height of 16.00 cm was typed as 1600.

```python title="outliers.py"
import numpy as np
import pandas as pd

h = pd.read_csv("data/wildflowers.csv")["stem_height"].to_numpy(copy=True)
h[7] = h[7] * 100                       # 16.00 cm typed as 1600
q1, med, q3 = np.percentile(h, [25, 50, 75])
iqr = q3 - q1
lo, hi = q1 - 1.5 * iqr, q3 + 1.5 * iqr
print(f"Q1 {q1:.3f}, median {med:.1f}, Q3 {q3:.3f}, IQR {iqr:.1f}")
print(f"fences {lo:.3f} and {hi:.3f}, flagged {h[(h < lo) | (h > hi)]}")
z = (h - h.mean()) / h.std()
print(f"z of the typo {z[7]:.2f}, values with |z| > 3: {np.sum(np.abs(z) > 3)}")
mad = np.median(np.abs(h - med))
print(f"MAD {mad:.2f}, robust z of the typo {0.6745 * (h[7] - med) / mad:.1f}")
versions = {"all 150": h, "typo dropped": h[(h >= lo) & (h <= hi)],
            "clipped": np.clip(h, lo, hi)}
for name, v in versions.items():
    print(f"{name:12s}  mean {v.mean():6.2f}  sd {v.std():6.2f}  median {np.median(v):.1f}")
```

```text output-of="outliers"
Q1 20.675, median 25.0, Q3 29.275, IQR 8.6
fences 7.775 and 42.175, flagged [1600.]
z of the typo 12.19, values with |z| > 3: 1
MAD 4.40, robust z of the typo 241.4
all 150       mean  35.34  sd 128.33  median 25.0
typo dropped  mean  24.84  sd   6.16  median 25.0
clipped       mean  24.96  sd   6.29  median 25.0
```

With 150 values all three rules flag the typo. Its effect on the summaries matters more: one bad value in 150 raises the mean from 24.84 to 35.34 cm and the standard deviation from 6.16 to 128.33 cm, a factor of about 21, while the median stays at 25.0. (pandas 3 hands out read-only arrays from `to_numpy()` by default, so the program asks for a copy before changing a value.)

<NooralReplay input="verify/nooral/typo-drop.json" label="Replay the typo in Nooral" />

A right-skewed column such as income or years employed has a long upper tail of real values, and the box-plot rule flags many of them although nothing is wrong. [Transform the column first](/ml-feature-engineering-and-encoding#power) (a logarithm often makes it nearly symmetric) or raise $k$, and check what the flagged values are before acting.

<Quiz id="q5" />

<Quiz id="q6" />

## Robust statistics and winsorising {#robust}

A statistic is **robust** if a few bad values cannot move it far. The **breakdown point** makes this precise: the smallest fraction of the data that, replaced by arbitrarily wild values, can move the statistic arbitrarily far. The mean has breakdown point $1/n$, since one value is enough, as the typo showed. The median has breakdown point $1/2$: about half the values must be corrupted before it can be dragged anywhere. The MAD also has breakdown point $1/2$, and the IQR has $1/4$, since a quarter of the values is enough to drag $Q_3$ away. The standard deviation, like the mean, has $1/n$. A **trimmed mean** drops a fixed fraction of the smallest and largest values before averaging, and sits between the mean and the median.

Two repairs follow from this.

- **Trimming** drops the flagged rows. It is right for errors that cannot be fixed, and wrong for real extremes, which then disappear from the training data.
- **Winsorising** (or clipping) keeps every row but moves each value beyond a limit to the limit. The limits are either the fences of the box-plot rule, as in the program above, or percentiles of the column, for example the 1st and 99th. In the wildflower table clipping moves 1600 down to the upper fence 42.175, which gives a mean of 24.96 and a standard deviation of 6.29, close to the values without the typo.

Winsorising suits models sensitive to extreme values, such as linear regression, when the extremes are real but rare. Its limits are learned numbers, so they are computed on the training rows and applied unchanged to the test rows: `lo, hi = np.percentile(x_train, [1, 99])`, then `np.clip(x_test, lo, hi)`. SciPy's `scipy.stats.mstats.winsorize` does the same for one array, but it computes the limits from the array it is given, which is wrong for a test set.

<NooralReplay input="verify/nooral/typo-clip.json" label="Replay the clipping in Nooral" />

<Quiz id="q7" />

> [!NOORAL] Practice in Nooral
> - [Outliers](nooral:lesson/da-outliers) compares the box-plot and 3-sd rules and what clipping does.
> - [The box-plot fences](nooral:exercise/da-x-fences) asks for both fences from a five-number summary.
> - [An outlier hiding behind its own spread](nooral:exercise/da-x-zfence) is the small-sample trap of the 3-sd rule.
> - [Outliers that matter](nooral:exercise/da-x-outlier-act) asks which flagged values to keep.

## Duplicates and inconsistent values {#duplicates}

Tables typed by people carry inconsistencies that a model takes literally. "Dream", "dream " and "DREAM" are three different categories to a computer. A mass typed in kilograms sits among masses in grams. A number stored as text, such as "5,200", is not a number at all until it is parsed. A sentinel such as $-1$ for "not weighed" looks like a valid measurement. And the same record entered twice gets twice the weight in training, or worse, one copy lands in the training rows and the other in the test rows, so the test score rewards memorising.

Exact duplicates often appear only after the inconsistencies are fixed. This small table has a bird entered twice, once as "dream " with mass "3.8" (kilograms) and once as "Dream" with "3800".

<details><summary>Full program: cleaning a small table</summary>

```python title="clean.py"
import pandas as pd

df = pd.DataFrame({
    "bird": ["N1", "N2", "N3", "N4", "N2", "N5"],
    "island": ["Dream", "dream ", "Biscoe", "DREAM", "Dream", "Torgersen"],
    "body_mass": ["3750", "3.8", "5,200", "3450", "3800", "-1"],
})
print("duplicates before cleaning:", df.duplicated().sum())
df["island"] = df["island"].str.strip().str.title()
mass = pd.to_numeric(df["body_mass"].str.replace(",", ""))
mass = mass.where(mass >= 100, mass * 1000)        # kilograms to grams
df["body_mass"] = mass.mask(mass < 0)              # -1 meant "not weighed"
print(df.to_string(index=False))
print("duplicates after cleaning:", df.duplicated().sum())
df = df.drop_duplicates()
print(df["island"].value_counts().to_string())
```

```text output-of="clean"
duplicates before cleaning: 0
bird    island  body_mass
  N1     Dream     3750.0
  N2     Dream     3800.0
  N3    Biscoe     5200.0
  N4     Dream     3450.0
  N2     Dream     3800.0
  N5 Torgersen        NaN
duplicates after cleaning: 1
island
Dream        3
Biscoe       1
Torgersen    1
```

</details>

Before cleaning, no two rows are equal; after trimming spaces, fixing capitals, parsing the text and converting kilograms, the two N2 rows match and one is dropped. The steps generalise: normalise text (strip, case), parse numbers (`pd.to_numeric`, with `errors="coerce"` to turn unparseable text into NaN for inspection), check units against the plausible range, replace sentinels with NaN, and then look for duplicates, both exact rows and repeated identifiers. Rules about possible values (no negative mass, a flipper between 150 and 250 mm) are cheap to write as assertions. None of these steps learns a number from the data, so they can run before the split.

## Outliers in several columns at once {#model-based}

A value can be ordinary in every column and still be strange as a combination. A flipper of 230 mm is long but normal for a Gentoo, and 3000 g is light but normal for an Adelie, yet no penguin in the table comes close to having both. One-column rules miss such a row. Two methods look at whole rows.

**Isolation Forest** builds many random trees. Each tree picks a column at random and a split value at random between the smallest and largest values of that column in the current node, and keeps splitting until every point sits alone in a leaf or a depth limit is reached. A point far from the others is isolated after few splits; a point in a crowd needs many. The average depth at which a point is isolated, over all trees, becomes its anomaly score. Given a number, the parameter `contamination` sets the cutoff so that this fraction of the training rows is flagged, so it is a threshold chosen in advance; its default, `"auto"`, uses the paper's fixed cutoff instead and flags rows whose score is above 0.5. [The chapter on PCA and anomaly detection](/pca-and-dimensionality-reduction#isolation-forest) returns to it with other anomaly detectors.

**DBSCAN** is a clustering method that labels points in sparse regions as noise. A point with at least `min_samples` points within distance `eps` (itself included) is a core point; points within `eps` of a core point join its cluster; everything else is noise, labelled $-1$. Since it measures distances, the columns must be on comparable scales. [The clustering chapter](/unleashing-hidden-patterns-an-introduction-to-unsupervised-learning#dbscan) teaches it in full.

<details><summary>Full program: one odd bird among the penguins</summary>

```python title="detect.py"
import numpy as np
import pandas as pd
from sklearn.cluster import DBSCAN
from sklearn.ensemble import IsolationForest
from sklearn.preprocessing import StandardScaler

df = pd.read_csv("data/penguins.csv").dropna(subset=["flipper_length", "body_mass"])
odd = [[230.0, 3000.0]]                # a Gentoo's flipper with an Adelie's mass
X = np.vstack([df[["flipper_length", "body_mass"]].to_numpy(), odd])
print("birds:", len(X))
for j, name in enumerate(["flipper", "mass"]):
    q1, q3 = np.percentile(X[:, j], [25, 75])
    inside = q1 - 1.5 * (q3 - q1) <= X[-1, j] <= q3 + 1.5 * (q3 - q1)
    print(f"{name}: odd bird inside the IQR fences? {inside}")
Z = StandardScaler().fit_transform(X)
iso = IsolationForest(contamination=0.01, random_state=0).fit(Z)
flag = iso.predict(Z) == -1
print(f"Isolation Forest flags {flag.sum()} birds; odd bird flagged: {flag[-1]}")
labels = DBSCAN(eps=0.3, min_samples=5).fit_predict(Z)
print(f"DBSCAN: {labels.max() + 1} cluster(s), {np.sum(labels == -1)} noise points; "
      f"odd bird is noise: {labels[-1] == -1}")
```

```text output-of="detect"
birds: 343
flipper: odd bird inside the IQR fences? True
mass: odd bird inside the IQR fences? True
Isolation Forest flags 4 birds; odd bird flagged: True
DBSCAN: 1 cluster(s), 12 noise points; odd bird is noise: True
```

</details>

The program adds that bird to the 342 penguins with flipper and mass recorded. Its flipper and its mass each lie inside the box-plot fences of their columns, so the one-column rules pass it. Isolation Forest with `contamination=0.01` flags 4 of the 343 birds, the odd one among them; DBSCAN on the standardised columns marks it as noise, together with 11 real birds at the edges of the cloud. Both methods find the impossible combination and also flag some real birds, as many as their thresholds allow; the flags are candidates for a person to inspect.

> [!DEEPER] Going deeper: the Isolation Forest score
>
> Liu, Ting and Zhou define the score of a point $x$ among $n$ training points as
>
> $$
> s(x, n) = 2^{-E[h(x)]/c(n)},
> $$
>
> where $E[h(x)]$ is the average path length to isolate $x$ over the trees, and $c(n) = 2H(n-1) - 2(n-1)/n$ is the average path length of an unsuccessful search in a binary search tree of $n$ points, with $H(i) \approx \ln i + 0.5772$ the harmonic number. Dividing by $c(n)$ makes scores comparable across sample sizes. A score near 1 means the point is isolated much faster than average; scores well below 0.5 mean it is not. Each tree is grown on a small random subsample (scikit-learn's default is 256 rows), which keeps the trees shallow and makes isolated points stand out. scikit-learn reports the negative of $s$ in `score_samples`, and `contamination` sets the cutoff so that that fraction of the training rows falls beyond it (with the default `contamination="auto"`, the cutoff is $s = 0.5$).

<Quiz id="q8" />

With the table assessed, explored and cleaned, every column is either a number or a category, without gaps or impossible values. Many models still cannot use it well: k-nearest neighbours is dominated by the column with the largest units, and a linear model cannot use a category code. [The next chapter](/ml-feature-engineering-and-encoding) scales, encodes and transforms the columns into features.
