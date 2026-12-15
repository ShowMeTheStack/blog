---
title: "Data Preprocessing III: Pipelines, Leakage and Imbalanced Classes"
slug: "ml-pipelines-leakage-and-imbalance"
date: "2026-12-14"
updated: "2026-12-14"
description: "How to keep test rows out of everything a model learns, with scikit-learn pipelines and column transformers, how leakage inflates scores and how to spot it, and what class weights, resampling and thresholds do when one class is rare."
tags: [machine-learning, scikit-learn, pipelines, data-leakage, class-imbalance, smote, preprocessing]
series: "Machine Learning with Python"
series_order: 22
teaches: [sklearn-pipelines, column-transformer, custom-transformers, fit-on-train-only, data-leakage, target-leakage, train-test-contamination, cv-inside-pipeline, hyperparameter-search-over-pipeline, class-imbalance, class-weights, resampling-over-under, smote-adasyn, threshold-moving, time-series-leakage, data-drift, pipeline-versioning]
mentions: [standard-minmax-robust-scaling, one-hot-encoding, target-encoding-cross-fitting, simple-imputation, kfold-cross-validation, stratified-kfold, group-split, timeseries-cv, nested-cv, balanced-accuracy, average-precision, precision-recall-f1, calibration-reliability-diagram, logistic-regression, knn-classifier, random-forest, hyperparameter-search-grid-random, distribution-shift-covariate-label-concept, drift-monitoring, model-cards-and-documentation]
prerequisites: [model-evaluation-and-validation, ml-feature-engineering-and-encoding]
merged_from: []
---

A model's test score is supposed to predict how it will do on rows it has never seen. That promise breaks quietly when the test rows help build the model, or when a column carries information that will not exist at prediction time. The model then looks better in evaluation than it will be in use, and nothing in the score warns you. This chapter shows how that happens, how large the effect can be, and how scikit-learn's pipelines prevent most of it by construction. The second half deals with a different way a score misleads: when the class you care about is rare, and the usual fixes (class weights, resampling, SMOTE and a moved threshold) turn out to be closely related.

**Prerequisites:** [Evaluating models](/model-evaluation-and-validation) for cross-validation, balanced accuracy and average precision, and [scaling](/ml-feature-engineering-and-encoding#scaling) and [encoding](/ml-feature-engineering-and-encoding#encoding) for the transformers that pipelines chain together.

## Everything that learns is part of the model {#fit-on-train}

A scaler learns a mean and a standard deviation for each column. An [imputer](/data-preprocessing-in-machine-learning#imputation) learns a median, a one-hot encoder learns the list of categories, a feature selector learns which columns to keep, and a target encoder learns an average label per category. These numbers are fitted from data, exactly like a model's weights. So the rule for weights applies to them too: fit them on the training rows only, then apply the fitted step unchanged to validation and test rows.

A small example shows what goes wrong otherwise. Suppose the training rows of one column hold 2, 4 and 6, and a test row holds 10. A scaler fitted on the training rows learns mean 4 and standard deviation

$$
\sigma = \sqrt{\tfrac{(2-4)^2 + (4-4)^2 + (6-4)^2}{3}} = \sqrt{8/3} \approx 1.633,
$$

so the test row becomes $(10 - 4)/1.633 \approx 3.67$, far outside anything seen in training. That is the truth about this row. If the scaler is fitted on all four values instead, it learns mean 5.5 and standard deviation $\sqrt{35/4} \approx 2.958$, and the same row becomes $(10 - 5.5)/2.958 \approx 1.52$, an ordinary-looking value. The test row has helped define what counts as ordinary.

![A number line with training values 2, 4 and 6 as filled dots and the test value 10 as a hollow dot. Above the line, a bracket marks the scaler fitted on training rows: mean 4, standard deviation 1.633, and the test row at z = 3.67. Below the line, a second bracket marks the scaler fitted on all four rows: mean 5.5, standard deviation 2.958, and the test row at z = 1.52.](figures/fit-on-train.svg)

*Figure 1. The same test row, scaled by a scaler that never saw it (top) and by one that included it (bottom).*

> [!DEFINITION] Data leakage
> Data leakage is any route by which information that will not be available when the model makes a real prediction reaches the model or its evaluation during training. **Train-test contamination** is the case where test or validation rows influence a fitted step. **Target leakage** is the case where a feature encodes the label itself, usually because it was recorded after the label was decided.

How much contamination costs depends on the step. For a scaler it is usually small, because a mean and a standard deviation over many rows barely move when a fifth of them is added. [Nooral](/nooral-the-ml-workbench), the series' workbench, runs entirely in your browser and sends nothing anywhere. It runs this experiment on 178 wines with three columns and a 5-nearest-neighbour model: scaling on all rows before 5-fold cross-validation gives 94.35% accuracy, and scaling inside each training fold gives 93.79%, a difference of 0.56 points: one wine in one fold changes its label. The rule still matters, because the next step on the list can cost far more.

<NooralReplay input="verify/nooral/leak-scale.json" label="Replay the scaling leak in Nooral" />

<Quiz id="q1" />

## A leak that invents a signal {#selection-leak}

Feature selection is the step where leakage does the most damage. The feature-engineering chapter [showed the mistake once](/ml-feature-engineering-and-encoding#selection-in-cv); this section measures it against new rows and explains where the false signal comes from. To see it at full strength, take data with no signal at all: 100 rows, 400 columns of random noise, and labels shuffled at random, 50 of each class. No method can beat 50% on new rows of this kind.

The leaky procedure picks the 10 columns most correlated with the label, using all 100 rows, and then cross-validates a logistic regression on those 10 columns. The honest procedure makes the selection a step of a pipeline, so that every training fold chooses its own 10 columns without seeing its test fold.

```python title="leak_select.py"
import numpy as np
from sklearn.feature_selection import SelectKBest, f_classif
from sklearn.linear_model import LogisticRegression
from sklearn.model_selection import StratifiedKFold, cross_val_score
from sklearn.pipeline import make_pipeline

rng = np.random.default_rng(0)
X = rng.normal(size=(100, 400))            # 400 columns of pure noise
y = rng.permutation([0] * 50 + [1] * 50)   # labels unrelated to every column
X_new = rng.normal(size=(1000, 400))       # fresh rows from the same noise
y_new = rng.integers(0, 2, size=1000)
cv = StratifiedKFold(n_splits=5, shuffle=True, random_state=0)

# leaky: pick the 10 best columns using all 100 rows, then cross-validate
X10 = SelectKBest(f_classif, k=10).fit_transform(X, y)
leaky = cross_val_score(LogisticRegression(), X10, y, cv=cv)

# honest: selection is a pipeline step, so each fold picks its own columns
pipe = make_pipeline(SelectKBest(f_classif, k=10), LogisticRegression())
honest = cross_val_score(pipe, X, y, cv=cv)

print(f"leaky CV accuracy:   {leaky.mean():.2f}")
print(f"honest CV accuracy:  {honest.mean():.2f}")
print(f"accuracy on new rows: {pipe.fit(X, y).score(X_new, y_new):.2f}")
```

```text output-of="leak_select.py"
leaky CV accuracy:   0.77
honest CV accuracy:  0.49
accuracy on new rows: 0.49
```

The leaky estimate claims 77% accuracy on pure noise. The honest one says 49%, which is what the model really achieves on 1000 new rows.

The reason is a search over many chances. For two unrelated columns and $n$ rows, the sample correlation is roughly normal with mean 0 and standard deviation $1/\sqrt{n-1}$, about 0.1 for 100 rows. The largest of 400 such correlations lies about 3 standard deviations out, near 0.3. Nooral's run of the same experiment finds its 10 best columns at absolute correlations between 0.224 and 0.311. Those correlations are real in these 100 rows, including the rows that later serve as test folds, so the leaky cross-validation rewards the model for patterns that the test rows themselves helped select. Inside a pipeline, each fold's selection sees only its training rows, the chance correlations do not carry over to the test fold, and the score falls back to a coin toss.

![Bar chart of accuracy on pure-noise data. Leaky cross-validation reaches 0.77. Honest cross-validation reaches 0.49 and the model scores 0.49 on new rows. A dashed line marks chance at 0.5.](figures/leak-select.svg)

*Figure 2. Selecting columns before cross-validation turns noise into an apparent 77% accuracy.*

Nooral's version uses different random numbers and lands at 73% for the leaky pipeline, 54% for the honest one and 41% on 100 new rows. Any step that looks at the labels to decide something, such as selecting columns, tuning a target encoder or choosing a threshold, can leak this way.

<NooralReplay input="verify/nooral/leak-select.json" label="Replay the selection leak in Nooral" />

<Quiz id="q2" />

## Pipelines {#pipelines}

A scikit-learn `Pipeline` chains steps into one estimator. Every step but the last must be a transformer, with `fit` and `transform`; the last step can be any estimator.

- `pipe.fit(X, y)` runs `fit_transform` on the first step with the training rows, passes the transformed rows to the second step, and so on, and finally fits the last step on the fully transformed rows.
- `pipe.predict(X_new)` runs only `transform` through the fitted steps, so the new rows are scaled with the training mean, imputed with the training median and encoded with the training categories, and then the last step predicts.

![Two lanes through the same three boxes, Impute, Scale and Model. The upper lane, fit, carries training rows: each transformer calls fit_transform and stores what it learned (median, mean and standard deviation), and the model calls fit. The lower lane, predict, carries new rows: each transformer calls transform with the stored numbers, and the model calls predict.](figures/pipeline.svg)

*Figure 3. A pipeline learns from training rows on the way in and only applies what it learned to new rows.*

Because the whole chain is one estimator, `cross_val_score(pipe, X, y)` clones it and refits every step on each training fold. This is cross-validation inside the pipeline, as in the [cross-validation section](/model-evaluation-and-validation#cross-validation) of the evaluation chapter, and it is the honest procedure of the previous section. The same holds for `GridSearchCV`, `cross_validate` and every other tool that takes an estimator.

Steps have names. A `Pipeline` takes a list of (name, step) pairs, such as `("clf", LogisticRegression())`, and so names its steps explicitly, while `make_pipeline` names each step after its class in lower case (`standardscaler`, `logisticregression`). A parameter of a step is addressed as the step name, two underscores and the parameter name, so `pipe.set_params(clf__C=0.1)` changes the regularisation of the model. Names nest: inside a column transformer called `prep`, the imputer of a sub-pipeline called `num` has its strategy at `prep__num__simpleimputer__strategy`. A fitted step is reached with `pipe["clf"]` or `pipe[-1]`.

> [!DEEPER] Going deeper: when fit_transform differs from fit then transform
> For most transformers, `fit_transform(X)` equals `fit(X).transform(X)`. scikit-learn's `TargetEncoder` is an exception on purpose. During `fit_transform` it encodes each training row with category means computed from the other folds of the training data (cross-fitting), so that a row's own label never shapes its own feature; `transform` on new rows uses means from all training rows. A pipeline calls `fit_transform` during fitting, so it gets the cross-fitted encoding automatically. Calling `fit` and then `transform` on the training rows by hand would bring back the leak that cross-fitting removes. Pipelines also accept `memory=`, a cache folder: during a grid search that varies only the model's parameters, the fitted transformers are then reused instead of being refitted for every candidate.

<Quiz id="q3" />

## Different columns, different steps {#column-transformer}

Real tables mix kinds of columns. A scaler cannot fit a column of strings, and one-hot encoding a column of body masses would create a column for every distinct mass. A `ColumnTransformer`, first met on the harvest table in [the feature-engineering chapter](/ml-feature-engineering-and-encoding#column-transformer), applies a separate transformer to each group of columns and places the outputs side by side. Each entry is a triple (name, transformer, columns), and the transformer can itself be a pipeline. Any column that no entry lists is dropped, because `remainder="drop"` is the default; `remainder="passthrough"` keeps such columns unchanged.

Order matters in a plain pipeline. A `Pipeline` of a scaler, a one-hot encoder and a model, given a table with a text column such as `island = "Biscoe"`, fails at once: the scaler comes first, it receives the text column before the encoder has turned it into numbers, and `fit` raises an error. Moving the encoder first does not help, because it would then one-hot encode the measurements too. When the categories are stored as numeric codes, the scaler-first pipeline runs without complaint but the encoder still one-hot encodes every column, which is wrong in a quieter way. A column transformer sends each column only to the steps meant for it.

The Palmer penguins table has 344 birds of three species. Four columns are measurements (bill length, bill depth, flipper length, body mass), with 2 birds missing all four. Two are categories stored as codes: the island (three islands) and the sex, which is missing for 11 birds. The codes are still categories. Island 2 is not twice island 1, so these columns are one-hot encoded rather than scaled. The column transformer below imputes and scales the measurements, and imputes and one-hot encodes the two categories. With `handle_unknown="ignore"`, a category never seen in training becomes a row of zeros at prediction time instead of an error.

```python title="penguins_grid.py"
import pandas as pd
from sklearn.compose import ColumnTransformer
from sklearn.impute import SimpleImputer
from sklearn.linear_model import LogisticRegression
from sklearn.model_selection import GridSearchCV, train_test_split
from sklearn.pipeline import Pipeline, make_pipeline
from sklearn.preprocessing import OneHotEncoder, StandardScaler

df = pd.read_csv("data/penguins.csv")         # island and sex arrive as codes 0, 1, 2
X, y = df.drop(columns=["species", "year"]), df["species"]
num = ["bill_length", "bill_depth", "flipper_length", "body_mass"]
cat = make_pipeline(SimpleImputer(strategy="most_frequent"), OneHotEncoder(handle_unknown="ignore"))
prep = ColumnTransformer([("num", make_pipeline(SimpleImputer(), StandardScaler()), num),
                          ("cat", cat, ["island", "sex"])])
model = Pipeline([("prep", prep), ("clf", LogisticRegression())])
X_tr, X_te, y_tr, y_te = train_test_split(X, y, test_size=0.25, stratify=y, random_state=0)

grid = {"clf__C": [0.01, 0.1, 1, 10, 100], "prep__cat": [cat, "drop"]}
search = GridSearchCV(model, grid, cv=5).fit(X_tr, y_tr)
for p, s in zip(search.cv_results_["params"], search.cv_results_["mean_test_score"]):
    used = "dropped" if isinstance(p["prep__cat"], str) else "used"
    print(f"C = {p['clf__C']:<5} island and sex {used:8s} CV accuracy {s:.4f}")
best = search.best_params_["clf__C"]
print(f"best C = {best}, test accuracy {search.score(X_te, y_te):.4f}")
```

The prepared table has 9 columns: the 4 scaled measurements, 3 island indicators and 2 sex indicators. The program drops `year`, which records when a bird was measured and says nothing about its species.

### Searching over the whole pipeline {#grid-search}

The grid has two parameters. `clf__C` is the model's inverse regularisation strength. `prep__cat` replaces the whole categorical branch, either keeping it or setting it to `"drop"`, so the search also decides whether island and sex are worth using. Preprocessing choices are [hyperparameters](/bias-variance-and-regularization#search) like any other, and searching them inside the pipeline means each candidate is cross-validated with its imputer and encoder refitted on every training fold.

```text output-of="penguins_grid.py"
C = 0.01  island and sex used     CV accuracy 0.9225
C = 0.01  island and sex dropped  CV accuracy 0.9069
C = 0.1   island and sex used     CV accuracy 0.9845
C = 0.1   island and sex dropped  CV accuracy 0.9767
C = 1     island and sex used     CV accuracy 0.9883
C = 1     island and sex dropped  CV accuracy 0.9844
C = 10    island and sex used     CV accuracy 0.9922
C = 10    island and sex dropped  CV accuracy 0.9882
C = 100   island and sex used     CV accuracy 0.9922
C = 100   island and sex dropped  CV accuracy 0.9765
best C = 10, test accuracy 1.0000
```

The categories help at every C. C = 10 and C = 100 both score 0.9922 to four decimals, and the search reports C = 10. The best cross-validated score is the largest of 10 noisy estimates, so it is biased upwards a little, just as the leaky selection was biased upwards a lot. The test set, used once at the end, gives the unbiased number: 86 of 86 test birds right. When there is no separate test set, nested cross-validation (see [choosing a model by cross-validation](/model-evaluation-and-validation#model-selection)) estimates the whole search procedure. Setting `n_jobs=-1` on the search runs its candidate and fold fits in parallel on all processor cores. AutoML tools automate the same search over many pipeline shapes and models; the rules of this chapter apply to them unchanged, because they too choose among candidates by validation scores.

<Quiz id="q4" />

## Custom transformers {#custom-transformers}

When no built-in step does what you need, you can write one. A custom transformer follows three rules.

1. It inherits from `BaseEstimator` and `TransformerMixin`. The first supplies `get_params` and `set_params`, read from the argument names of `__init__`; the second supplies `fit_transform`.
2. `__init__` only stores its arguments, unchanged. Cross-validation and grid search build fresh copies with `clone`, which calls `__init__` with the stored parameters, so any work done there is repeated or lost.
3. `fit` learns from the training rows, stores what it learned in attributes whose names end in an underscore, and returns `self`. `transform` uses only those attributes.

The transformer below bins each column into quartiles. It learns the bin edges in `fit`, so every later batch is binned by the edges of the training rows.

```python title="binner.py"
import numpy as np
import pandas as pd
from sklearn.base import BaseEstimator, TransformerMixin

class QuantileBinner(BaseEstimator, TransformerMixin):
    def __init__(self, n_bins=4):
        self.n_bins = n_bins                 # store parameters unchanged

    def fit(self, X, y=None):
        qs = np.linspace(0, 1, self.n_bins + 1)[1:-1]
        self.edges_ = np.quantile(np.asarray(X, float), qs, axis=0)
        return self                          # learned: one set of edges per column

    def transform(self, X):
        X = np.asarray(X, float)
        return np.column_stack([np.searchsorted(self.edges_[:, j], X[:, j], side="right")
                                for j in range(X.shape[1])])

train = np.array([[10], [20], [30], [40], [50], [60], [70], [80]])
test = np.array([[15], [85], [500]])
binner = QuantileBinner().fit(train)
print("edges from training rows:", binner.edges_.ravel())
print("test bins:               ", binner.transform(test).ravel())
print("qcut on the test rows:   ", pd.qcut(test.ravel(), 4, labels=False))
```

```text output-of="binner.py"
edges from training rows: [27.5 45.  62.5]
test bins:                [0 3 3]
qcut on the test rows:    [0 1 3]
```

The training values 10 to 80 give quartile edges 27.5, 45 and 62.5, so the test value 85 falls in the top bin. A transformer that called `pd.qcut` inside `transform` would compute fresh quartiles from each batch it receives. On the three test rows, 85 then lands in bin 1, because it is the middle of the three values, so it sits at the batch's own median, whatever the other two are, and a batch of one row cannot be cut into four bins at all. The same value would get different codes on different days, and the test rows would shape their own encoding. For a step that learns nothing, such as taking a logarithm, `FunctionTransformer(np.log1p)` is enough and no class is needed.

## Target leakage and duplicated rows {#target-leakage}

Target leakage comes from the columns themselves. The usual cause is a column recorded after the label was decided. To predict at application time whether a loan will default, "days late on the first repayment" is useless, because it does not exist yet when the loan is approved; but in a historical table it sits next to the label and predicts it almost perfectly. Other examples are "received antibiotics" when predicting a diagnosis made at admission, or "reason for closing the account" when predicting churn. The question to ask of every column is whether its value would be known at the moment the prediction is made.

A synthetic loan table shows the size of the effect. It has 1000 loans, five honest columns that predict default only moderately, and a sixth column for days late, which is large for loans that defaulted and small for the others. The program cross-validates a logistic regression with and without the sixth column, and screens each column on its own by its [AUC](/model-evaluation-and-validation#roc), the probability that it ranks a random defaulter above a random non-defaulter.

<details><summary>Full program: a leaked column and a one-column screen</summary>

```python title="target_leak.py"
import numpy as np
from sklearn.datasets import make_classification
from sklearn.linear_model import LogisticRegression
from sklearn.metrics import roc_auc_score
from sklearn.model_selection import cross_val_score

X, y = make_classification(n_samples=1000, n_features=5, n_informative=3,
                           flip_y=0.2, random_state=0)
rng = np.random.default_rng(0)
# days late on the first repayment: recorded after the loan has defaulted or not
late = np.where(y == 1, rng.integers(5, 90, 1000), rng.integers(0, 10, 1000))
X_leak = np.column_stack([X, late])

for name, data in [("five honest columns", X), ("plus days_late", X_leak)]:
    auc = cross_val_score(LogisticRegression(), data, y, cv=5, scoring="roc_auc")
    print(f"{name:20s} CV AUC {auc.mean():.3f}")

# a one-column screen: how well does each column rank the rows on its own?
for j in range(X_leak.shape[1]):
    a = roc_auc_score(y, X_leak[:, j])
    print(f"column {j}: AUC alone {max(a, 1 - a):.3f}")
```

```text output-of="target_leak.py"
five honest columns  CV AUC 0.737
plus days_late       CV AUC 0.994
column 0: AUC alone 0.504
column 1: AUC alone 0.729
column 2: AUC alone 0.718
column 3: AUC alone 0.632
column 4: AUC alone 0.530
column 5: AUC alone 0.991
```

</details>

No pipeline can catch this, because the leak is in the data and every fold sees it. The cross-validated AUC jumps from 0.737 to 0.994, and the screen points at the culprit: the days-late column alone reaches an AUC of 0.991, while the best honest column reaches 0.729 and the five together 0.737. A single feature that is suspiciously good deserves a check of when and how it was recorded. Target encoding without cross-fitting is a milder form of the same problem, since each training row's encoded value then contains its own label; [cross-fitting](/ml-feature-engineering-and-encoding#target-encoding) removes it, and fitting the encoder inside the pipeline keeps the test rows' labels out.

Duplicated rows leak in a different way. If the same row was entered twice, or one patient contributes several near-identical visits, a random split can put one copy in training and the other in test. A model that memorises then looks right on that test row for free.

<details><summary>Full program: duplicated rows under KFold and GroupKFold</summary>

```python title="duplicates.py"
import numpy as np
from sklearn.datasets import make_classification
from sklearn.model_selection import GroupKFold, KFold, cross_val_score
from sklearn.neighbors import KNeighborsClassifier

X, y = make_classification(n_samples=1000, n_features=5, n_informative=3,
                           flip_y=0.2, random_state=0)
copies = np.arange(300)                       # the first 300 rows were entered twice
X_dup = np.vstack([X, X[copies]])
y_dup = np.concatenate([y, y[copies]])
groups = np.concatenate([np.arange(1000), copies])   # a copy shares its row's id
knn = KNeighborsClassifier(n_neighbors=1)

plain = cross_val_score(knn, X, y, cv=KFold(5, shuffle=True, random_state=0))
dup = cross_val_score(knn, X_dup, y_dup, cv=KFold(5, shuffle=True, random_state=0))
grouped = cross_val_score(knn, X_dup, y_dup, cv=GroupKFold(5), groups=groups)
print(f"no duplicates:            {plain.mean():.3f}")
print(f"duplicates, KFold:        {dup.mean():.3f}")
print(f"duplicates, GroupKFold:   {grouped.mean():.3f}")
```

```text output-of="duplicates.py"
no duplicates:            0.764
duplicates, KFold:        0.854
duplicates, GroupKFold:   0.762
```

</details>

The program duplicates 300 of 1000 synthetic rows and cross-validates a 1-nearest-neighbour classifier, which predicts the label of the closest training row. Without duplicates it scores 0.764. With them, shuffled 5-fold cross-validation reports 0.854, and `GroupKFold`, which keeps both copies of a row in the same fold, reports 0.762.

The inflation can be predicted. Of the 1300 rows, 600 belong to a pair. Take a test row that belongs to a pair. Its twin is one of the other 1299 rows. The test fold holds 260 rows, so 1040 rows sit in the training folds, and the twin is in training with probability $1040/1299 \approx 0.80$. In that case 1-nearest-neighbour copies the twin's label and is right. The other test rows score about 0.764 as before, so the expected accuracy is

$$
\begin{aligned}
p &= \tfrac{600}{1300} \cdot \tfrac{1040}{1299} \approx 0.370,\\
\text{acc} &\approx p + (1 - p) \cdot 0.764 \approx 0.851,
\end{aligned}
$$

close to the 0.854 measured. Removing exact duplicates before the split, or splitting by group so that all rows of one entity land on the same side (see [grouped splits](/model-evaluation-and-validation#holdout)), gives the honest score.

> [!NOORAL] Practice in Nooral
> - [Leakage, shown happening](nooral:lesson/da-leakage) walks through both leaks of this chapter's first half with the folds drawn step by step.
> - [Leakage, shown happening](nooral:topic/data-leakage) lets you switch between the scaling leak and the selection leak and compare the honest and leaky scores.

<Quiz id="q5" />

## Time series: the future stays in the future {#time-series}

Rows that come in time order add one more rule: a model used in March can only know what happened before March. A shuffled split breaks it, as the [time-based splits](/model-evaluation-and-validation#holdout) of the evaluation chapter warned. Later months land in training and earlier ones in test, and a flexible model can then fill each test month from its neighbours on both sides. That is interpolation, which is much easier than forecasting.

The program builds 20 years of monthly sales with an upward trend, a yearly cycle and noise, and fits a random forest on the month number and the month of the year. It scores the forest with shuffled 5-fold cross-validation and with `TimeSeriesSplit` (met in [cross-validation](/model-evaluation-and-validation#cross-validation)), which always trains on the past and tests on the block that follows.

<details><summary>Full program: shuffled and forward-in-time cross-validation</summary>

```python title="time_leak.py"
import numpy as np
from sklearn.ensemble import RandomForestRegressor
from sklearn.model_selection import KFold, TimeSeriesSplit, cross_val_score

rng = np.random.default_rng(0)
t = np.arange(240)                                   # 20 years of monthly sales
sales = 100 + 0.5 * t + 10 * np.sin(2 * np.pi * t / 12) + rng.normal(0, 3, 240)
X = np.column_stack([t, t % 12])                     # month number and month of year
forest = RandomForestRegressor(n_estimators=100, random_state=0)

for name, cv in [("shuffled KFold", KFold(5, shuffle=True, random_state=0)),
                 ("TimeSeriesSplit", TimeSeriesSplit(n_splits=5))]:
    mae = -cross_val_score(forest, X, sales, cv=cv, scoring="neg_mean_absolute_error")
    print(f"{name:16s} mean absolute error {mae.mean():6.2f}")
for train, test in TimeSeriesSplit(n_splits=5).split(X):
    print(f"train months 0-{train[-1]}, test months {test[0]}-{test[-1]}")
```

```text output-of="time_leak.py"
shuffled KFold   mean absolute error   3.26
TimeSeriesSplit  mean absolute error  11.24
train months 0-39, test months 40-79
train months 0-79, test months 80-119
train months 0-119, test months 120-159
train months 0-159, test months 160-199
train months 0-199, test months 200-239
```

</details>

Shuffled folds report a mean absolute error of 3.26, close to the noise level, while forward-in-time folds report 11.24. The first forward split trains on months 0 to 39 and tests on months 40 to 79, and each later split adds 40 months to the training block. The second number is the one a forecaster would see. A forest predicts by averaging training months, so it cannot follow the trend past the last month it saw. The test months lie 1 to 40 months past the last training month, 20.5 months on average, and the sales rise by 0.5 a month, so the forecast falls behind by about $0.5 \cdot 20.5 = 10.25$, which explains most of the 11.24.

![Two rows of 240 months drawn as a strip. In the top row, shuffled 5-fold cross-validation, the test months of one fold are scattered across the whole strip between training months. In the bottom row, five forward-chaining splits: each split trains on a growing block from month 0 and tests on the next 40 months, so every test block lies after its training block.](figures/time-split.svg)

*Figure 4. Shuffled folds surround each test month with training months; forward-chaining folds keep every test block in the training block's future.*

Time also leaks through features. A rolling mean centred on each row, or any feature built with `shift(-1)`, uses values from the future. A store's average sales over the whole history includes the months being predicted. Scalers and imputers fitted on the full series leak the same way as before. When a label takes time to become known, such as whether a loan defaults within 90 days, the last rows before the test block do not yet have their true labels at forecast time; `TimeSeriesSplit(gap=...)` leaves that many rows out between each training block and its test block.

<Quiz id="q6" />

## Imbalanced classes {#imbalance}

When one class is rare, a model can score high accuracy by ignoring it, and the [metrics for imbalance](/model-evaluation-and-validation#imbalance) (balanced accuracy, recall of the rare class, average precision) are the first defence. This section is about changing the model.

Nooral's imbalanced example has 300 rows, 15 of them rare. A stratified split leaves 209 rows for training (10 rare) and 91 for testing (5 rare). A model that always says "common" scores $86/91 \approx 0.945$. A plain logistic regression scores 0.956 but finds only 1 of the 5 rare test rows.

**Class weights** make each row of class $c$ count $w_c$ times in the loss. scikit-learn's `class_weight="balanced"` sets

$$
w_c = \frac{n}{k\, n_c},
$$

for $n$ rows, $k$ classes and $n_c$ rows of class $c$. In Nooral's training rows each rare row counts $209/(2 \cdot 10) = 10.45$ and each common row $209/(2 \cdot 199) \approx 0.525$, so both classes weigh 104.5 in total. The weighted model finds all 5 rare test rows, at the price of 16 false alarms: precision $5/21 \approx 0.238$ and accuracy $75/91 \approx 0.824$. Balanced accuracy rises from 0.50 for the baseline to 0.91, while average precision stays at 0.62 against 0.63 for the plain model.

<NooralReplay input="verify/nooral/imbalance.json" label="Replay the class weights in Nooral" />

That last pair of numbers says the weights changed the threshold much more than the ranking, and a short derivation shows why. Write $q = P(y = 1 \mid x)$ for the true probability at some point $x$, with weights $w_+$ for positives and $w_-$ for negatives. A flexible model trained on weighted log loss chooses its output $p$ at $x$ to maximise

$$
w_+ q \ln p + w_- (1 - q) \ln (1 - p),
$$

and setting the derivative to zero gives

$$
p_w = \frac{w_+ q}{w_+ q + w_- (1 - q)}.
$$

So $p_w \ge 0.5$ exactly when $q \ge w_- / (w_+ + w_-)$. With balanced weights, $w_+ / w_- = n_- / n_+$, and the threshold becomes

$$
\frac{w_-}{w_+ + w_-} = \frac{n_+}{n_+ + n_-} = \pi,
$$

the share of positives in the training data. **Balanced class weights act like moving the threshold from 0.5 to the base rate.** They also inflate the predicted probabilities of the rare class, so a weighted model's probabilities are no longer [calibrated](/model-evaluation-and-validation#calibration).

The program checks this on 4000 rows with 5% positives, comparing a plain model at threshold 0.5, a weighted model at 0.5, and the plain model at the training share of positives.

```python title="imbalance.py"
from sklearn.datasets import make_classification
from sklearn.linear_model import LogisticRegression
from sklearn.metrics import (average_precision_score, balanced_accuracy_score,
                             precision_score, recall_score)
from sklearn.model_selection import train_test_split

X, y = make_classification(n_samples=4000, n_features=8, n_informative=4, weights=[0.95],
                           n_clusters_per_class=1, class_sep=0.8, random_state=1)
X_tr, X_te, y_tr, y_te = train_test_split(X, y, test_size=0.5, stratify=y, random_state=0)
prior = y_tr.mean()
p_plain = LogisticRegression().fit(X_tr, y_tr).predict_proba(X_te)[:, 1]
p_w = LogisticRegression(class_weight="balanced").fit(X_tr, y_tr).predict_proba(X_te)[:, 1]
print(f"rare share in training: {prior:.4f}")
for name, p, t in [("plain, t = 0.5", p_plain, 0.5),
                   ("weighted, t = 0.5", p_w, 0.5),
                   ("plain, t = share", p_plain, prior)]:
    pred = p >= t
    print(f"{name:18s} recall {recall_score(y_te, pred):.3f}  precision "
          f"{precision_score(y_te, pred):.3f}  balanced acc {balanced_accuracy_score(y_te, pred):.3f}"
          f"  AP {average_precision_score(y_te, p):.3f}")
```

```text output-of="imbalance.py"
rare share in training: 0.0555
plain, t = 0.5     recall 0.745  precision 0.882  balanced acc 0.870  AP 0.855
weighted, t = 0.5  recall 0.936  precision 0.384  balanced acc 0.925  AP 0.844
plain, t = share   recall 0.936  precision 0.376  balanced acc 0.923  AP 0.855
```

The weighted model and the plain model with its threshold lowered to 0.0555 make nearly the same decisions: the same recall of 0.936 and almost the same precision. Average precision, which does not depend on a threshold, barely changes. The derivation is exact only for a model flexible enough to reach the best $p$ at every $x$, which is why the two rows differ slightly for logistic regression.

### Choosing the threshold {#thresholds}

Moving the threshold is therefore a fix in its own right, and often the simplest one. If the probabilities are calibrated and the costs of a false positive and a false negative are $C_{FP}$ and $C_{FN}$, predicting positive has the lower expected cost when $p\, C_{FN} \ge (1 - p)\, C_{FP}$, that is when $p \ge C_{FP}/(C_{FP} + C_{FN})$, as derived in [choosing a threshold from costs](/model-evaluation-and-validation#roc); a missed fraud that costs 10 times as much as a false alarm gives the threshold $1/11 \approx 0.091$.

When costs are unknown, choose the threshold on validation data to reach a target, such as the highest F1 or a required recall, and never on the test set, which would leak in the same way as selection did. scikit-learn's `TunedThresholdClassifierCV` searches for the threshold by cross-validation, and `FixedThresholdClassifier` wraps a model with a threshold you chose.

<Quiz id="q7" />

## Resampling and SMOTE {#resampling}

Resampling changes the training rows instead of the loss. **Random oversampling** copies rare rows until the classes balance. For a loss that sums over rows, a row copied $c$ times counts exactly as a row with weight $c$, so oversampling that copies every rare row the same number of times is class weighting done with extra rows; random oversampling, which draws rows with replacement, matches it on average. **Random undersampling** drops common rows. It trains faster and discards information, so the model's variance grows. Both change the class mix the model learns from, so its probabilities describe the resampled mix rather than the real one.

**SMOTE** (synthetic minority oversampling) creates new rare rows instead of copies. For a rare row $x_i$ it picks one of its $k$ nearest rare neighbours $x_j$ (5 by default) and a random $\lambda$ between 0 and 1, and adds

$$
x_{\text{new}} = x_i + \lambda\,(x_j - x_i),
$$

a point on the segment between them. **ADASYN** uses the same interpolation but creates more points around rare rows whose neighbourhoods are dominated by the common class, the rows near the boundary that are hardest to classify.

![Four rare rows x0 at (1, 1), x1 at (2, 1), x2 at (1, 3) and x3 at (4, 3) drawn as filled circles on a grid, with dashed links from each row to its two nearest rare neighbours. Four synthetic rows, drawn as hollow diamonds, lie on these links: one between x3 and x1 at (3.526, 2.526), two between x0 and x2 at (1, 2.164) and (1, 2.681), and one between x0 and x1 at (1.433, 1).](figures/smote.svg)

*Figure 5. SMOTE places each new rare point on a segment between a rare row and one of its rare neighbours.*

Three pitfalls come up in practice and in interviews.

- **Resample inside the training folds only.** If SMOTE runs before the split, synthetic points built from a test row's neighbourhood, and plain copies of test rows in the case of oversampling, sit in the training data, and cross-validated recall is inflated. A scikit-learn `Pipeline` accepts only transformers before its last step, and a transformer cannot add or drop rows. The `imbalanced-learn` package provides a `Pipeline` that applies its samplers during `fit` only, which keeps the resampling inside each training fold.
- **Never resample the test set.** The evaluation must see the real class mix, or precision and accuracy describe a world that does not exist.
- **Synthetic points can be wrong.** Where the classes overlap, or in many dimensions, a segment between two rare rows can cross a region full of common rows, and SMOTE labels points there as rare. It also adds no new information. With a strong model, class weights or a moved threshold often do as well, and they are simpler to get right.

Resampling also combines with ensembles. A balanced random forest, for example, undersamples the common class separately for each tree, so every tree sees a balanced sample while the forest as a whole still uses all the common rows.

> [!DEEPER] Going deeper: SMOTE in a few lines, and undoing a resampled prior
> The program builds four synthetic rows from the four rare rows of Figure 5, with $k = 2$ neighbours.
>
> <details><summary>Full program: SMOTE by hand</summary>
>
> ```python title="smote.py"
> import numpy as np
>
> rng = np.random.default_rng(3)
> rare = np.array([[1.0, 1.0], [2.0, 1.0], [1.0, 3.0], [4.0, 3.0]])   # the minority rows
> k = 2
> d = np.linalg.norm(rare[:, None, :] - rare[None, :, :], axis=2)
> np.fill_diagonal(d, np.inf)                  # a row is not its own neighbour
> nbrs = np.argsort(d, axis=1)[:, :k]          # its k nearest minority rows
>
> for _ in range(4):
>     i = rng.integers(len(rare))
>     j = nbrs[i, rng.integers(k)]
>     lam = rng.random()                        # a point on the segment from x_i to x_j
>     new = rare[i] + lam * (rare[j] - rare[i])
>     print(f"x{i} + {lam:.3f} * (x{j} - x{i}) = {np.round(new, 3)}")
> ```
>
> ```text output-of="smote.py"
> x3 + 0.237 * (x1 - x3) = [3.526 2.526]
> x0 + 0.582 * (x2 - x0) = [1.    2.164]
> x0 + 0.433 * (x1 - x0) = [1.433 1.   ]
> x2 + 0.160 * (x0 - x2) = [1.    2.681]
> ```
>
> </details>
>
> ADASYN's rule: if $\Delta_i$ of the $k$ nearest neighbours of rare row $i$ (among all rows) are common, it gets the share $r_i = \Delta_i / k$, normalised to sum to 1 over the rare rows, of the $G$ new points to create.
>
> Undersampling shifts the probabilities in a way that can be undone. If only a fraction $\beta$ of the negatives is kept, every positive-to-negative odds ratio is multiplied by $1/\beta$, so a model's resampled probability $p_s$ converts back to
>
> $$
> p = \frac{\beta\, p_s}{\beta\, p_s + 1 - p_s}.
> $$
>
> Keeping 1 negative in 10 ($\beta = 0.1$), a resampled probability of 0.5 becomes $0.05/0.55 \approx 0.091$.

> [!NOORAL] Practice in Nooral
> - [The model that does nothing and scores 95%](nooral:lesson/pr-baseline) shows the accuracy trap on rare faults.
> - [Class weights and resampling](nooral:lesson/pr-weights) compares the weighted model with copied and dropped rows on the same data.
> - [Write balanced class weights](nooral:exercise/pr-x-code-weights) asks for the formula of this section as code, for any number of classes.
> - [Balanced accuracy on the loans](nooral:exercise/pr-x-wf-balanced) asks for a workflow that reaches a target balanced accuracy on loans where about a quarter default.

<Quiz id="q8" />

## After deployment: drift and versioning {#drift}

A fitted pipeline is a snapshot of the data it was trained on. Its medians, categories, bin edges and weights all describe that snapshot, and the world keeps moving. Three kinds of change are worth naming. **Covariate drift** changes the distribution of the inputs, $P(x)$, as when a new product line brings larger transaction amounts. **Label shift** changes the class mix, $P(y)$, as when fraud becomes more common; a threshold set at the old base rate is then in the wrong place. **Concept drift** changes the relation $P(y \mid x)$ itself, as when fraudsters change tactics. [Responsible machine learning](/responsible-machine-learning#shift) treats shift and [its detection](/responsible-machine-learning#drift-monitoring) in depth.

The simplest monitor compares each input column's distribution in recent data with its distribution in training. One common score is the population stability index. Bin the column by edges learned on the training rows, as the quantile binner does, and let $e_i$ and $a_i$ be the share of training rows and of recent rows in bin $i$. Then

$$
\text{PSI} = \sum_i (a_i - e_i) \ln \frac{a_i}{e_i},
$$

which is 0 when the shares agree and grows with the shift. A widely used rule of thumb reads a PSI below 0.1 as stable and above 0.25 as a large shift. The Kolmogorov-Smirnov statistic, the largest gap between the two empirical distribution functions, is another common choice.

**Versioning** keeps a deployed model reproducible. Because every preprocessing step lives inside the pipeline, saving the fitted pipeline with `joblib.dump` saves the training medians, categories and edges together with the model, and the serving code only calls `predict`. That removes a classic bug, preprocessing code at serving time that differs slightly from the code used in training. The same file serves a nightly batch of rows and a single request in real time, since `predict` needs nothing but the stored numbers. Three cautions apply. A saved scikit-learn object should be loaded with the same scikit-learn version that saved it; a different version warns, and may misbehave. A joblib or pickle file runs code when it is loaded, so load only files you trust. And the file alone is not enough to reproduce the model: record the code version, a hash of the training data, the library versions, the hyperparameters and the validation and test scores next to it. Experiment trackers such as MLflow and data versioning tools such as DVC keep these records together, and a [model card](/responsible-machine-learning#documentation) presents them to the people who deploy and audit the model.

**Problem.** A feature was split into quartile bins on the training rows, so each bin held a share of 0.25. In last week's data the four bins hold shares 0.1, 0.2, 0.3 and 0.4. Compute the PSI and say whether the feature has drifted.

> [!SOLUTION] Show solution
>
> 1. Each term is $(a_i - 0.25) \ln(a_i / 0.25)$:
>
>    $$
>    \begin{aligned}
>    (0.1 - 0.25) \ln 0.4 &\approx 0.1374,\\
>    (0.2 - 0.25) \ln 0.8 &\approx 0.0112,\\
>    (0.3 - 0.25) \ln 1.2 &\approx 0.0091,\\
>    (0.4 - 0.25) \ln 1.6 &\approx 0.0705.
>    \end{aligned}
>    $$
>
> 2. Every term is positive, because $a_i - e_i$ and $\ln(a_i/e_i)$ always have the same sign. The sum is
>
>    $$
>    \text{PSI} \approx 0.228.
>    $$
>
> 3. That lies between 0.1 and 0.25: a moderate shift. It is worth checking whether the model's error on recent labelled rows has grown, and the outer bins contribute most, so the change is mainly at the low and high ends of the feature.

The next chapter, [Explaining models](/explaining-models), asks what a fitted pipeline has learned: [which columns drive its predictions](/explaining-models#permutation), and how far those explanations can be trusted.
