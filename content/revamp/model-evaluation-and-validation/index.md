---
title: "Evaluating Models: Splits, Cross-Validation, the Confusion Matrix and ROC"
slug: "model-evaluation-and-validation"
date: "2026-12-14"
updated: "2026-12-14"
description: "How to measure a model honestly: which rows to hold back, how cross-validation reuses them, and what to compute from the predictions, from the confusion matrix and its rates to ROC and precision-recall curves, calibration and log loss."
tags: [machine-learning, model-evaluation, cross-validation, confusion-matrix, precision-recall, roc-auc, calibration, scikit-learn]
series: "Machine Learning with Python"
series_order: 13
teaches: [train-validation-test-split, stratified-split, time-based-split, group-split, kfold-cross-validation, stratified-kfold, leave-one-out, timeseries-cv, nested-cv, confusion-matrix, accuracy-on-imbalanced-data, precision-recall-f1, specificity-and-fpr, balanced-accuracy, mcc, macro-micro-weighted-averages, classification-report, threshold-choice, roc-curve, auc, auc-as-ranking-probability, precision-recall-curve, average-precision, calibration-reliability-diagram, log-loss-as-metric, model-selection-by-cv, kfold-loo-timeseries-group-cv]
mentions: [logistic-regression, log-loss-cross-entropy, knn-classifier, gaussian-nb, sklearn-pipelines, data-leakage, cv-inside-pipeline, class-imbalance, threshold-moving, hyperparameter-search-grid-random, entropy]
prerequisites: [logistic-regression-and-linear-classifiers, probability-and-statistics-for-ml]
merged_from: []
---

A model is useful only if it does well on examples it has not seen. Its score on the rows it was trained on cannot show that: a model that memorises its training rows scores perfectly on them and may do no better than a guess on new ones. Honest evaluation has two parts. The first decides which rows to score on: a held-out test set, a validation set, or cross-validation. The second decides what to compute from the predictions: the confusion matrix and the rates read from it, scores that still work when one class is rare, the ROC and precision-recall curves, and whether the predicted probabilities can be trusted. The last section uses both parts to choose a model.

**Prerequisites:** [logistic regression](/logistic-regression-and-linear-classifiers), which supplies the probabilities and the log loss used here, and [probability and statistics](/probability-and-statistics-for-ml) for means, variances and entropy. The programs use scikit-learn's copy of the Breast Cancer Wisconsin data: 569 tumours, each described by 30 measurements, of which 212 are malignant. Malignant is the positive class throughout. scikit-learn stores it as 0, so the programs flip the labels with `y = 1 - y`.

## Training, validation and test sets {#holdout}

The simplest honest scheme holds back part of the data. The rows are split into three sets with three jobs.

- The **training set** fits the model's parameters, such as the weights of a logistic regression.
- The **validation set** is used to make choices: which model, which hyperparameters (settings fixed before training, such as the regularisation strength), which threshold.
- The **test set** is used once, at the end, to report how well the final model does.

A common split is 60/20/20, so 1000 rows give 600 training, 200 validation and 200 test rows. With less data, 70/15/15 or a single 80/20 split with cross-validation inside the 80% (next section) are common.

The test set must stay out of every decision. Each time a decision changes because of a test score, information about the test rows flows into the model, and the test score stops estimating performance on new data. Comparing ten models on the test set and keeping the best turns the test set into a validation set, and the winning score is biased upward: the largest of ten noisy scores tends to exceed the true score of the model that produced it.

**Stratified splits.** A random split can leave a small set with an unusual share of a rare class. A stratified split gives every part the class shares of the whole. With 300 pump readings of which 30 are faults, a stratified 60/20/20 split puts 18 faults into the 180 training rows and 6 into each 60-row set. On the tumour data, a stratified 60/20/20 split keeps the malignant share of 0.373 in all three parts (0.372, 0.377 and 0.368), while 100 unstratified 20% test sets range from 0.263 to 0.491.

<details><summary>Full program: a stratified three-way split</summary>

```python title="split.py"
from sklearn.datasets import load_breast_cancer
from sklearn.model_selection import train_test_split

X, y = load_breast_cancer(return_X_y=True)
y = 1 - y                      # 1 = malignant, the positive class
print(f"all rows: {len(y)}, features {X.shape[1]}, malignant {y.sum()} ({y.mean():.3f})")

# 60% training, 20% validation, 20% test, each keeping the class shares
X_tr, X_rest, y_tr, y_rest = train_test_split(
    X, y, test_size=0.4, stratify=y, random_state=0)
X_va, X_te, y_va, y_te = train_test_split(
    X_rest, y_rest, test_size=0.5, stratify=y_rest, random_state=0)
for name, part in [("train", y_tr), ("validation", y_va), ("test", y_te)]:
    print(f"{name:>10}: {len(part)} rows, malignant share {part.mean():.3f}")

# without stratify the share in a 20% test set drifts from seed to seed
shares = [train_test_split(y, test_size=0.2, random_state=s)[1].mean()
          for s in range(100)]
print(f"100 plain test sets: malignant share {min(shares):.3f} to {max(shares):.3f}")
```

```text output-of="split"
all rows: 569, features 30, malignant 212 (0.373)
     train: 341 rows, malignant share 0.372
validation: 114 rows, malignant share 0.377
      test: 114 rows, malignant share 0.368
100 plain test sets: malignant share 0.263 to 0.491
```

</details>

**Time-based splits.** When the rows are ordered in time and the model will predict the future, the split must follow time: train on the earlier rows and test on the later ones. A shuffled split puts later days into training, so the model is tested on days whose neighbours, before and after, it has already seen. The test score then measures filling gaps, while the deployed model has to look ahead.

**Group splits.** Sometimes several rows come from one unit: several scans of one patient, several sessions of one user, several photos of one object. Rows of one group resemble each other more than rows of different groups. If a patient's scans fall on both sides of the split, the model can score well by recognising the patient, and the test score overstates how it will do on new patients. A group split keeps every row of a group on the same side.

![Four strips of 12 rows each, three of them test rows. Random: the three test rows happen to be three of the four positive rows. Stratified: the test rows hold one of the four positives, a third, as the training rows do. Time-based: the last three rows in time are the test rows. Group: the rows belong to patients A to D, and the test rows are all three rows of patient D.](figures/splits.svg)

*Figure 1. Four ways to choose test rows. Stratification fixes the class shares, a time-based split keeps the future out of training, and a group split keeps each patient on one side.*

<Quiz id="q1" />

## Cross-validation {#cross-validation}

One held-out set gives one number, and another random split would give another. With little data this hurts twice: the held-out rows are lost to training, and the estimate is noisy. **k-fold cross-validation** reuses every row. The data are cut into k folds of nearly equal size. The model is trained k times, each time on k − 1 folds, and scored on the fold that was left out. Every row is tested exactly once. The mean of the k scores is the estimate, and their standard deviation shows how much a single split could have moved it.

With 150 rows and k = 5, each fold has 30 rows and each model trains on 120. Nooral, which runs entirely in the browser and sends nothing anywhere, does exactly this on its 150 wildflowers of three kinds with a 5-nearest-neighbour classifier (explained in [its own chapter](/k-nearest-neighbours)). The five folds get 28, 29, 25, 27 and 27 of their 30 rows right, which are accuracies of 93.3%, 96.7%, 83.3%, 90% and 90%. Their mean is 90.7% and their standard deviation 4.4 points. Used alone, one of these splits could have reported anything from 83.3% to 96.7%.

![Five rows, one per fold. Each row is a bar of 150 rows split into five blocks of 30; one block, a different one in each row, is the test fold and the other four are training folds. The accuracy of each fold is written at the right: 93.3%, 96.7%, 83.3%, 90% and 90%. Below, the mean of 90.7%.](figures/kfold.svg)

*Figure 2. Five-fold cross-validation. Each fold is the test set once, and the five scores are averaged.*

<NooralReplay input="verify/nooral/kfold.json" label="Replay these five folds in Nooral" />

**Stratified k-fold** builds each fold with the class shares of the whole data. For a classifier, scikit-learn's `cross_val_score(model, X, y, cv=5)` uses stratified folds without shuffling. A `StratifiedKFold` made with `shuffle=True` and a fixed `random_state` shuffles the rows first, which matters whenever the rows are stored in some order. The Iris data, for example, are stored sorted by class, so three plain folds without shuffling make each test fold a class that its training folds do not contain, and every prediction is wrong.

**Leave-one-out** (LOO) is k-fold with k = n: n models, each tested on a single row. Each model trains on n − 1 rows, so the estimate is close to what a model trained on all the data would score. It costs n fits, and its per-fold scores are 0 or 1, so their spread is useless as a measure of uncertainty. For most models 5 or 10 folds give nearly the same estimate for far less work.

```python title="cv.py"
from sklearn.datasets import load_breast_cancer
from sklearn.linear_model import LogisticRegression
from sklearn.model_selection import (LeaveOneOut, StratifiedKFold,
                                     cross_val_score)
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import StandardScaler

X, y = load_breast_cancer(return_X_y=True)
# the scaler sits inside the pipeline, so each fit sees only its training folds
model = make_pipeline(StandardScaler(), LogisticRegression())

folds = StratifiedKFold(n_splits=5, shuffle=True, random_state=0)
scores = cross_val_score(model, X, y, cv=folds)
print("fold accuracies:", " ".join(f"{s:.4f}" for s in scores))
print(f"mean {scores.mean():.4f}, sd {scores.std():.4f}")

loo = cross_val_score(model, X, y, cv=LeaveOneOut())
print(f"leave-one-out: {len(loo)} fits, {int(len(loo) - loo.sum())} wrong, "
      f"accuracy {loo.mean():.4f}")
```

```text output-of="cv"
fold accuracies: 0.9561 0.9737 0.9825 1.0000 0.9823
mean 0.9789, sd 0.0142
leave-one-out: 569 fits, 12 wrong, accuracy 0.9789
```

The five folds score between 0.9561 and 1.0000, with mean 0.9789 and standard deviation 0.0142. Leave-one-out fits 569 models, gets 12 rows wrong and lands on the same 0.9789. The scaler sits inside the pipeline on purpose. If the whole data set were standardised once before cross-validation, every training fold would carry the mean and standard deviation of its test fold. For scaling the effect is small, but the same mistake with feature selection or target encoding can inflate a score a great deal, as [the chapter on pipelines and leakage](/ml-pipelines-leakage-and-imbalance) measures. Any step that learns from data belongs inside the loop.

**Time-series cross-validation** keeps time order: every split trains on the rows up to some point and tests on the block that follows, so the training window grows. **Group k-fold** keeps each group inside a single fold. The program shows both on 8 rows, then the sorted-Iris failure.

```python title="splitters.py"
import numpy as np
from sklearn.datasets import load_iris
from sklearn.model_selection import (GroupKFold, KFold, TimeSeriesSplit,
                                     cross_val_score)
from sklearn.neighbors import KNeighborsClassifier

rows = np.arange(8)                           # 8 rows in time order
for tr, te in TimeSeriesSplit(n_splits=3).split(rows):
    print("time series: train", tr, "test", te)

patient = np.array([0, 0, 1, 1, 1, 2, 3, 3])  # which patient each row is from
for tr, te in GroupKFold(n_splits=3).split(rows, groups=patient):
    print("group k-fold: test rows", te, "patients", np.unique(patient[te]))

X, y = load_iris(return_X_y=True)             # stored sorted by class
knn = KNeighborsClassifier(n_neighbors=5)
print("KFold(3), no shuffle:", cross_val_score(knn, X, y, cv=KFold(3)))
print("stratified, 3 folds: ", cross_val_score(knn, X, y, cv=3).round(4))
```

```text output-of="splitters"
time series: train [0 1] test [2 3]
time series: train [0 1 2 3] test [4 5]
time series: train [0 1 2 3 4 5] test [6 7]
group k-fold: test rows [2 3 4] patients [1]
group k-fold: test rows [5 6 7] patients [2 3]
group k-fold: test rows [0 1] patients [0]
KFold(3), no shuffle: [0. 0. 0.]
stratified, 3 folds:  [0.98 0.98 0.98]
```

Every time-series test block lies after its training rows. Patient 1, with three rows, is tested in one fold and never appears in its training rows. On the sorted Iris rows, plain `KFold(3)` scores 0 in every fold, while stratified folds score 0.98.

**Nested cross-validation.** When cross-validation also chooses hyperparameters, the best of the cross-validated scores is optimistic for the same reason as a reused test set. Nested cross-validation wraps the whole search in an outer loop. On each outer split, an inner cross-validation on the outer training folds picks the hyperparameters, and the model it picks is scored on the outer test fold. The mean outer score estimates how well the whole procedure, search followed by a fit, does on new data. [The last section](#model-selection) runs it.

> [!DEEPER] Going deeper: how uncertain is a cross-validated mean?
>
> It is tempting to report the standard error $s/\sqrt{k}$ of the $k$ fold scores. That treats the folds as independent, and they are not: any two training sets share most of their rows, so the fold scores are positively correlated and $s/\sqrt{k}$ understates the uncertainty. Bengio and Grandvalet proved that no unbiased estimator of the variance of the k-fold estimate exists. In practice, repeat the cross-validation with different shuffles (scikit-learn's `RepeatedStratifiedKFold`) to see how much the mean moves, and compare two models on the same folds, fold by fold, since their errors are correlated in the same way.

> [!NOORAL] Practice in Nooral
> - [Training, validation and test](nooral:lesson/ev-split) walks through the three sets and why the test set is used once.
> - [k-fold cross-validation](nooral:lesson/ev-kfold) builds the folds and averages the scores.
> - [A stratified 60/20/20 split](nooral:exercise/ev-x-strat-counts) asks for the class counts in each part and checks them.

<Quiz id="q2" />

## The confusion matrix {#confusion-matrix}

A binary classifier makes two kinds of mistake, and they rarely cost the same. Missing a malignant tumour is worse than sending a benign one for a second look. The confusion matrix counts every outcome separately. Each test example lands in one of four cells:

- **true positive** (TP): positive, predicted positive;
- **false negative** (FN): positive, predicted negative, a miss (type II error);
- **false positive** (FP): negative, predicted positive, a false alarm (type I error);
- **true negative** (TN): negative, predicted negative.

scikit-learn's `confusion_matrix(y_true, y_pred)` puts the true class in rows and the predicted class in columns, both in sorted label order. With labels 0 and 1, and 1 the positive class, the layout is

$$
\begin{bmatrix} \text{TN} & \text{FP} \\ \text{FN} & \text{TP} \end{bmatrix},
$$

with the positive class in the second row and column. Many textbooks, and Nooral, draw the positive class first, so read the labels before reading the cells.

Nooral's worked example fits a logistic regression to two interleaved half-moons of points and scores 64 test points at threshold 0.5: 25 true positives, 7 false negatives, 3 false positives and 29 true negatives. In scikit-learn's layout the matrix is $\begin{bmatrix} 29 & 3 \\ 7 & 25 \end{bmatrix}$. Each common score is a ratio of these cells:

$$
\begin{aligned}
\text{accuracy} &= \frac{TP + TN}{n} = \frac{54}{64} = 0.844,\\
\text{precision} &= \frac{TP}{TP + FP} = \frac{25}{28} = 0.893,\\
\text{recall} &= \frac{TP}{TP + FN} = \frac{25}{32} = 0.781,\\
\text{specificity} &= \frac{TN}{TN + FP} = \frac{29}{32} = 0.906.
\end{aligned}
$$

**Precision** answers: of the examples flagged positive, how many are positive? **Recall**, also called sensitivity or the true-positive rate (TPR), answers: of the positives, how many were caught? **Specificity**, the true-negative rate, is recall for the negative class, and the **false-positive rate** is $\text{FPR} = FP/(FP + TN) = 1 - \text{specificity} = 3/32 = 0.094$, the share of negatives that raise a false alarm.

![A two-by-two confusion matrix in scikit-learn's layout, true class in rows and predicted class in columns, negative first: TN 29 and FP 3 in the first row, FN 7 and TP 25 in the second. The predicted-positive column is outlined for precision, 25 of 28, and the true-positive row for recall, 25 of 32.](figures/confusion.svg)

*Figure 3. The moons matrix in scikit-learn's layout. Precision reads down the predicted-positive column, recall across the true-positive row.*

<NooralReplay input="verify/nooral/confusion.json" label="Replay this confusion matrix in Nooral" />

Precision and recall pull against each other, and the costs decide which matters more. A spam filter needs high precision, because a real email lost in the spam folder is expensive. Cancer screening needs high recall, because a missed tumour costs the most. Fraud detection needs enough recall to catch most fraud at a precision the investigators can keep up with.

**F1** combines the two as their harmonic mean:

$$
F_1 = \frac{2PR}{P + R} = \frac{2\,TP}{2\,TP + FP + FN}.
$$

For the moons matrix, $F_1 = 50/60 = 0.833$. A harmonic mean stays close to the smaller of its inputs: with precision 1 and recall 0.1 the arithmetic mean is 0.55, but $F_1 = 0.2/1.1 = 0.182$. A model cannot reach a high F1 by doing well on one of the two alone. F1 never looks at TN, which suits problems where negatives are plentiful and uninteresting.

> [!DEEPER] Going deeper: weighting recall with F-beta
>
> When recall matters $\beta$ times as much as precision, use
>
> $$
> F_\beta = \frac{(1 + \beta^2)\,P R}{\beta^2 P + R}.
> $$
>
> $F_2$ leans toward recall and $F_{0.5}$ toward precision; $F_1$ is the case $\beta = 1$. For the moons matrix, $F_2 = 0.801$ and $F_{0.5} = 0.868$, either side of $F_1 = 0.833$, because recall (0.781) is the weaker of the two. scikit-learn computes it with `fbeta_score`.

<Quiz id="q3" />

## Imbalanced classes and many classes {#imbalance}

Accuracy counts every correct prediction equally, so when one class dominates, a model can score well by ignoring the other. Take 400 pump readings with 20 faults. A model that always answers "normal" is right on all 380 normal readings, so its accuracy is $380/400 = 0.95$, and it finds none of the faults.

**Balanced accuracy** is the mean of the recalls of the classes. For two classes it is $(\text{TPR} + \text{TNR})/2$. The always-normal model gets $(0 + 1)/2 = 0.5$. Any constant prediction gets exactly this on two classes, and random guessing gets it on average, whatever the class shares. With $k$ classes the chance level is $1/k$.

The **Matthews correlation coefficient** (MCC) is the correlation between the true and predicted labels coded as 0 and 1:

$$
\begin{aligned}
\text{MCC} &= \frac{TP \cdot TN - FP \cdot FN}{\sqrt{D}},\\
D &= (TP{+}FP)(TP{+}FN)\\
&\quad \times (TN{+}FP)(TN{+}FN).
\end{aligned}
$$

It is 1 for perfect predictions, 0 for predictions no better than chance, and −1 for predictions that are always wrong, and it is high only when both classes are predicted well. For the moons matrix,

$$
\begin{aligned}
\text{MCC} &= \frac{25 \cdot 29 - 3 \cdot 7}{\sqrt{28 \cdot 32 \cdot 32 \cdot 36}}\\
&= \frac{704}{1016.0} = 0.693.
\end{aligned}
$$

For the always-normal model, $TP + FP = 0$, so the formula is $0/0$; scikit-learn returns 0, the chance value.

**Many classes.** With $k$ classes the confusion matrix is $k \times k$, and precision, recall and F1 are computed for each class against the rest. Here are 100 test rows of three classes with very different sizes (rows true, columns predicted):

| true \ pred | A | B | C |
|---|---|---|---|
| A | 45 | 3 | 2 |
| B | 4 | 22 | 4 |
| C | 6 | 4 | 10 |

The row sums, 50, 30 and 20, are the class sizes, called the **support** of each class. Precision for A is $45/55$, its diagonal cell over its column sum, and recall is $45/50$, the diagonal cell over the row sum. The same rule gives every class its scores:

| class | precision | recall | F1 |
|---|---|---|---|
| A | 0.818 | 0.900 | 0.857 |
| B | 0.759 | 0.733 | 0.746 |
| C | 0.625 | 0.500 | 0.556 |

Three averages turn the per-class scores into one number.

- The **macro** average is the plain mean over classes: macro F1 $= (0.857 + 0.746 + 0.556)/3 = 0.72$. Every class counts equally, so the weak small class C pulls it down.
- The **weighted** average weights each class by its support: weighted F1 $= 0.76$. It follows the big classes.
- The **micro** average pools the counts of all classes before dividing. With one label per row, every wrong prediction is a false positive for one class and a false negative for another, so micro precision, micro recall and micro F1 all equal the accuracy, $77/100 = 0.77$.

scikit-learn's `classification_report` prints the per-class rows and these averages. On the tumour data with a 25% stratified test set:

```python title="report.py"
from sklearn.datasets import load_breast_cancer
from sklearn.linear_model import LogisticRegression
from sklearn.metrics import (balanced_accuracy_score, classification_report,
                             confusion_matrix, matthews_corrcoef)
from sklearn.model_selection import train_test_split
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import StandardScaler

X, y = load_breast_cancer(return_X_y=True)
y = 1 - y                                     # 1 = malignant, the positive class
X_tr, X_te, y_tr, y_te = train_test_split(X, y, test_size=0.25,
                                          stratify=y, random_state=0)
model = make_pipeline(StandardScaler(), LogisticRegression())
y_hat = model.fit(X_tr, y_tr).predict(X_te)

print(confusion_matrix(y_te, y_hat))          # [[TN, FP], [FN, TP]]
print(classification_report(y_te, y_hat, digits=3,
                            target_names=["benign", "malignant"]))
print(f"balanced accuracy {balanced_accuracy_score(y_te, y_hat):.4f}")
print(f"MCC {matthews_corrcoef(y_te, y_hat):.4f}")
```

```text output-of="report"
[[90  0]
 [ 2 51]]
              precision    recall  f1-score   support

      benign      0.978     1.000     0.989        90
   malignant      1.000     0.962     0.981        53

    accuracy                          0.986       143
   macro avg      0.989     0.981     0.985       143
weighted avg      0.986     0.986     0.986       143

balanced accuracy 0.9811
MCC 0.9702
```

The matrix says no benign tumour was flagged and 2 of the 53 malignant ones were missed. That gives malignant precision 1.000 and recall $51/53 = 0.962$. The support column counts the true examples of each class, 90 and 53, which add up to the 143 test rows. Balanced accuracy is $(1 + 51/53)/2 = 0.9811$. With two classes the report's micro average is the accuracy row.

> [!NOORAL] Practice in Nooral
> - [Five scores from four counts](nooral:exercise/ev-x-scores) asks for accuracy, precision, recall, specificity and F1 from one matrix.
> - [Macro, micro and weighted averages; MCC](nooral:topic/eval-averages) recomputes every average as you change the counts.
> - [The Matthews correlation](nooral:exercise/ev-x-mcc) checks your MCC for a lopsided matrix.

<Quiz id="q4" />

## Thresholds, the ROC curve and AUC {#roc}

Logistic regression, and most classifiers, output a score, and a label comes from comparing the score with a threshold $t$: predict positive when the score is at least $t$. For logistic regression, scikit-learn's `predict` amounts to the threshold 0.5 on the probability. Each threshold gives its own confusion matrix, so the threshold is a choice, and it should come from the costs.

**Choosing a threshold from costs.** Suppose a miss costs $C_{FN}$, a false alarm costs $C_{FP}$, and the predicted probability $p$ is calibrated (the last section defines this). Flagging an example costs $(1 - p)\,C_{FP}$ on average and not flagging it costs $p\,C_{FN}$, so flag it when

$$
\begin{aligned}
p\,C_{FN} &\ge (1 - p)\,C_{FP}\\
\iff p &\ge \frac{C_{FP}}{C_{FP} + C_{FN}}.
\end{aligned}
$$

If a miss costs 10 times as much as a false alarm, flag at $p \ge 1/11 = 0.091$. When the probabilities are not calibrated, choose the threshold that minimises the cost on the validation set, or on out-of-fold predictions from cross-validation, and never on the test set.

**A small example.** Nine test examples, sorted by score:

| rank | score | class |
|---|---|---|
| 1 | 0.9 | P |
| 2 | 0.8 | P |
| 3 | 0.7 | N |
| 4 | 0.6 | P |
| 5 | 0.5 | N |
| 6 | 0.4 | N |
| 7 | 0.3 | P |
| 8 | 0.2 | N |
| 9 | 0.1 | N |

There are $n_+ = 4$ positives and $n_- = 5$ negatives. At $t = 0.5$ the top five are flagged: TP = 3 and FP = 2, so TPR $= 3/4 = 0.75$ and FPR $= 2/5 = 0.4$.

**The ROC curve** plots TPR against FPR for every threshold. Lower $t$ from above the top score to below the bottom one. Nothing is flagged at first, the point $(0, 0)$. Each positive passed moves the curve up by $1/n_+$, each negative passed moves it right by $1/n_-$, and at the end everything is flagged, the point $(1, 1)$. A model that scores at random follows the diagonal on average, and a perfect ranking climbs straight to $(0, 1)$ before moving right.

The **area under the curve** (AUC) summarises the whole curve. For the nine examples the curve moves right five times, by $1/5 = 0.2$ each, at heights 0.5, 0.75, 0.75, 1 and 1, so

$$
\begin{aligned}
\text{AUC} &= 0.2\,(0.5 + 0.75 + 0.75 + 1 + 1)\\
&= 0.8.
\end{aligned}
$$

![Top: the ROC curve of the nine examples, a staircase from (0, 0) to (1, 1) through (0, 0.5), (0.2, 0.75) and (0.6, 1), with the area under it shaded and the diagonal dashed; the threshold 0.5 is marked at (0.4, 0.75). Bottom: the precision-recall curve of the same examples, with precision 1 at recall 0.25 and 0.5, 0.75 at recall 0.75, and 4/7 at recall 1; a dashed line at 4/9 marks the share of positives.](figures/roc-pr.svg)

*Figure 4. The nine examples as an ROC curve (top, AUC 0.8) and as a precision-recall curve (bottom).*

The same sweep in Nooral runs over 240 loan applicants, 59 of whom defaulted. At threshold 0.4 the model flags 64 of them: 37 of the 59 defaults (TPR 0.627) and 27 of the 181 who repaid (FPR 0.149).

<NooralReplay input="verify/nooral/roc.json" label="Replay the loan ROC curve in Nooral" />

**AUC as a ranking probability.** AUC has a second meaning that needs no curve.

> [!THEOREM] AUC counts correctly ordered pairs
> Pick a positive and a negative test example at random. Then
>
> $$
> \text{AUC} = P(s_+ > s_-) + \tfrac{1}{2}\,P(s_+ = s_-),
> $$
>
> where $s_+$ and $s_-$ are their scores: the share of positive-negative pairs that the model orders correctly, with ties counted as half.

> [!PROOF]
> Sweep the threshold down as above. The curve moves right only when it passes a negative, by $1/n_-$. At that moment its height is the share of positives already passed, which is $a/n_+$, where $a$ is the number of positives scored above that negative. That step therefore adds a strip of area $(1/n_-)(a/n_+)$. Summing over the negatives, the area is the number of pairs with the positive above the negative, divided by the $n_+ n_-$ pairs. If a positive and a negative share a score, the curve moves diagonally across their step, and the triangle under the diagonal adds half a pair.

In the nine examples the four positives are above 5, 5, 4 and 2 negatives, so $16/20 = 0.8$ of the pairs are ordered correctly, the same as the area. In Nooral's loan data, 10 defaults against 10 repaid loans give 100 pairs, 85 of them in the right order, and AUC 0.85 both ways.

<NooralReplay input="verify/nooral/auc-rank.json" label="Count the 100 pairs in Nooral" />

Three consequences follow. An AUC of 0.5 means the scores rank positives above negatives no better than a coin. An AUC below 0.5 means the ranking is reversed, and flipping the scores gives $1 - \text{AUC}$. And since only the order of the scores matters, any increasing transformation of the scores leaves AUC unchanged, so AUC says nothing about whether the probabilities are calibrated or which threshold to use.

Counting every pair takes $n_+ n_-$ comparisons. Sorting the scores once does it in $O(n \log n)$ time (sorting is covered in [merge sort](/merge-sort)): rank all scores from lowest to highest, giving tied scores their average rank, and add up the ranks $R_+$ of the positives. Then

$$
\text{AUC} = \frac{R_+ - n_+(n_+ + 1)/2}{n_+ n_-},
$$

which is the Mann-Whitney U statistic divided by $n_+ n_-$. In the nine examples the positives have ranks 9, 8, 6 and 3, so $R_+ = 26$ and $\text{AUC} = (26 - 10)/20 = 0.8$. The program checks the pair count against scikit-learn on the tumour test set.

```python title="auc_pairs.py"
from sklearn.datasets import load_breast_cancer
from sklearn.linear_model import LogisticRegression
from sklearn.metrics import average_precision_score, roc_auc_score
from sklearn.model_selection import train_test_split
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import StandardScaler

X, y = load_breast_cancer(return_X_y=True)
y = 1 - y                                     # 1 = malignant, the positive class
X_tr, X_te, y_tr, y_te = train_test_split(X, y, test_size=0.25,
                                          stratify=y, random_state=0)
model = make_pipeline(StandardScaler(), LogisticRegression()).fit(X_tr, y_tr)
s = model.predict_proba(X_te)[:, 1]           # the score: P(malignant)

pos, neg = s[y_te == 1], s[y_te == 0]
diff = pos[:, None] - neg[None, :]            # every positive against every negative
auc = ((diff > 0).sum() + 0.5 * (diff == 0).sum()) / diff.size
print(f"{len(pos)} positives x {len(neg)} negatives = {diff.size} pairs")
print(f"wrongly ordered pairs: {(diff < 0).sum()}, ties: {(diff == 0).sum()}")
print(f"AUC by counting pairs {auc:.6f}")
print(f"roc_auc_score         {roc_auc_score(y_te, s):.6f}")
print(f"average precision     {average_precision_score(y_te, s):.4f}")
```

```text output-of="auc_pairs"
53 positives x 90 negatives = 4770 pairs
wrongly ordered pairs: 20, ties: 0
AUC by counting pairs 0.995807
roc_auc_score         0.995807
average precision     0.9940
```

Only 20 of the 4770 pairs are out of order, so the AUC is $1 - 20/4770 = 0.995807$, and `roc_auc_score` agrees to every printed digit.

<Quiz id="q5" />

## Precision-recall curves and average precision {#pr-curve}

When positives are rare, the ROC curve can look better than the model is. FPR divides by the number of negatives, so even many false alarms make a small FPR. Take 100 positives among 10000 negatives and a threshold with TPR 0.8 and FPR 0.05. It flags 80 positives and 500 negatives, so its precision is $80/580 = 0.138$. The ROC point $(0.05, 0.8)$ looks strong, yet about six of every seven alarms are false.

The **precision-recall curve** plots precision against recall as the threshold moves. Its baseline is the share of positives, because a random scorer's precision equals that share: $100/10100 = 0.0099$ in this example, and $4/9 = 0.444$ for the nine examples. The ROC diagonal does not move with the class shares, and the PR baseline does. Precision is also not monotone in the threshold. For the nine examples it is $2/3$ at $t = 0.7$ and rises to $3/4$ at $t = 0.6$.

**Average precision** (AP) summarises the curve as a sum over thresholds, with each gain in recall weighted by the precision at which it happens:

$$
\text{AP} = \sum_n (R_n - R_{n-1})\,P_n.
$$

In the nine examples recall rises by 0.25 at the 1st, 2nd, 4th and 7th score, where precision is 1, 1, $3/4$ and $4/7$, so

$$
\text{AP} = 0.25\,(1 + 1 + 0.75 + 0.571) = 0.830.
$$

This is the number scikit-learn's `average_precision_score` returns. The trapezoidal area under the PR curve is a different number. It joins the points with straight lines, but precision does not change linearly between them, so the trapezoids can be too optimistic. On the tumour test set average precision is 0.9940, close to 1 because malignant tumours are 37% of the data and the model ranks them well.

Use ROC AUC to compare how well models rank when both classes matter. Use the PR curve and average precision when the positives are rare and false alarms have a cost, as in fraud, rare diseases and search results.

> [!NOORAL] Practice in Nooral
> - [AUC by counting pairs](nooral:exercise/ev-x-auc-pairs) gives a short ranked list and checks your pair count.
> - [Average precision by hand](nooral:exercise/ev-x-ap) adds up the rectangles of a small PR curve.
> - [Which curve for rare positives](nooral:exercise/ev-x-roc-or-pr) asks you to choose between ROC and PR for a rare-fault task.

<Quiz id="q6" />

## Calibration and log loss {#calibration}

A predicted probability is **calibrated** if, among all the examples given a probability near 0.8, about 80% are positive. Calibration matters whenever the number itself is used: to price a loan, to compute an expected cost, or to set the cost-based threshold above. AUC cannot see it, since it depends only on the order of the scores.

A **reliability diagram** checks calibration. Sort the predictions into bins by predicted probability, and plot each bin's mean predicted probability against the share of positives in it. Calibrated predictions lie on the diagonal. For example, 500 predictions fall into five bins of 100, with mean predicted probabilities 0.1, 0.3, 0.5, 0.7 and 0.9. The observed shares of positives are 0.2, 0.35, 0.5, 0.65 and 0.8. The low bins are above the diagonal and the high bins below it, so the model is overconfident: its probabilities are more extreme than the truth. The **expected calibration error** (ECE) is the support-weighted mean gap,

$$
\begin{aligned}
\text{ECE} &= \sum_b \frac{n_b}{n}\,\lvert o_b - p_b \rvert\\
&= \frac{0.1 + 0.05 + 0 + 0.05 + 0.1}{5}\\
&= 0.06.
\end{aligned}
$$

![A reliability diagram: mean predicted probability on the horizontal axis and the observed share of positives on the vertical axis, both from 0 to 1. A dashed diagonal marks perfect calibration. Five points at predicted 0.1, 0.3, 0.5, 0.7 and 0.9 sit at observed 0.2, 0.35, 0.5, 0.65 and 0.8, so the curve is flatter than the diagonal; vertical bars show the gaps.](figures/reliability.svg)

*Figure 5. An overconfident model: low probabilities are too low and high probabilities too high.*

**Log loss** is the loss that logistic regression minimises, now used as a metric on test data:

$$
\begin{aligned}
\text{log loss} &= -\frac{1}{n}\sum_{i=1}^{n}\big[y_i \ln p_i\\
&\qquad + (1 - y_i)\ln(1 - p_i)\big].
\end{aligned}
$$

A positive predicted with $p = 0.9$ costs $-\ln 0.9 = 0.105$, with $p = 0.5$ it costs $\ln 2 = 0.693$, and with $p = 0.1$ it costs $-\ln 0.1 = 2.303$. The loss grows without bound as a confident prediction turns out wrong, so log loss rewards confident correct answers a little and punishes confident mistakes heavily. A model that always predicts the share of positives $\pi$ scores the entropy $-\pi \ln \pi - (1 - \pi)\ln(1 - \pi)$, the baseline to beat.

Log loss is a **proper scoring rule**: in expectation, reporting the true probability gives the lowest loss. If an example is positive with probability $q$ and the model reports $p$, the expected loss and its derivative are

$$
\begin{aligned}
L(p) &= -q \ln p - (1 - q)\ln(1 - p),\\
L'(p) &= -\frac{q}{p} + \frac{1 - q}{1 - p},
\end{aligned}
$$

and $L'(p) = 0$ exactly at $p = q$. The Brier score, the mean of $(p_i - y_i)^2$, is proper as well and punishes confident mistakes less.

On the tumour data, logistic regression and Gaussian naive Bayes rank almost equally well, but their log losses differ by a factor of ten. Naive Bayes multiplies one likelihood per feature as if the 30 measurements were independent, and that pushes its probabilities toward 0 and 1 ([the naive Bayes chapter](/naive-bayes-have-you-been-spammed) explains why).

<details><summary>Full program: two models, one ranking, two log losses</summary>

```python title="calibration.py"
from sklearn.datasets import load_breast_cancer
from sklearn.linear_model import LogisticRegression
from sklearn.metrics import accuracy_score, brier_score_loss, log_loss, roc_auc_score
from sklearn.model_selection import train_test_split
from sklearn.naive_bayes import GaussianNB
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import StandardScaler

X, y = load_breast_cancer(return_X_y=True)
y = 1 - y                                     # 1 = malignant, the positive class
X_tr, X_te, y_tr, y_te = train_test_split(X, y, test_size=0.25,
                                          stratify=y, random_state=0)
models = {"logistic": make_pipeline(StandardScaler(), LogisticRegression()),
          "naive Bayes": GaussianNB()}
for name, m in models.items():
    p = m.fit(X_tr, y_tr).predict_proba(X_te)[:, 1]
    sure = (p < 0.01) | (p > 0.99)            # scores that claim near certainty
    wrong = sure & ((p > 0.5) != (y_te == 1))
    print(f"{name}: accuracy {accuracy_score(y_te, p > 0.5):.4f}, "
          f"AUC {roc_auc_score(y_te, p):.4f}")
    print(f"  log loss {log_loss(y_te, p):.4f}, Brier {brier_score_loss(y_te, p):.4f}, "
          f"{sure.sum()} near-certain scores, {wrong.sum()} of them wrong")
```

```text output-of="calibration"
logistic: accuracy 0.9860, AUC 0.9958
  log loss 0.0760, Brier 0.0227, 100 near-certain scores, 0 of them wrong
naive Bayes: accuracy 0.9161, AUC 0.9777
  log loss 0.7709, Brier 0.0714, 134 near-certain scores, 6 of them wrong
```

</details>

Logistic regression gives 100 of its 143 test scores below 0.01 or above 0.99 and is wrong on none of them. Naive Bayes gives 134 such scores and is wrong on 6. Each of those six mistakes costs at least $-\ln 0.01 = 4.6$ in log loss, which is why its log loss is 0.7709 against 0.0760, although its AUC of 0.9777 is close to the 0.9958 of logistic regression.

A model with good ranking but poor calibration can be recalibrated: scikit-learn's `CalibratedClassifierCV` fits a sigmoid (Platt scaling) or an isotonic step function from the scores to the probabilities, using held-out predictions.

> [!NOORAL] Practice in Nooral
> - [Calibration and reliability diagrams](nooral:topic/eval-calibration) draws the diagram for a model and measures its calibration error.
> - [Expected calibration error](nooral:exercise/ev-x-ece) asks for the ECE of a small table of bins.
> - [Odds the lender can price](nooral:challenge/ev-ch-odds) asks for a loan model whose log loss beats a target.

<Quiz id="q7" />

## Choosing a model by cross-validation {#model-selection}

Everything in this chapter comes together when you choose between models.

1. Split off a test set, stratified, time-based or grouped as the data require, and do not touch it.
2. For each candidate, a model family with its hyperparameter values, compute the cross-validated score on the training part, with every preprocessing step inside a pipeline. Use the same folds for every candidate, so the comparison is paired.
3. Choose the best mean score. When several candidates are within about one standard error of the best, a common rule takes the simplest of them.
4. Refit the chosen candidate on all the training rows and score it once on the test set.

A difference smaller than the spread of the fold scores is weak evidence that one candidate is better. The score of the winner on the folds that chose it is optimistic, and nested cross-validation measures how much. The program searches four values of the regularisation strength C of a logistic regression with an inner 5-fold loop, inside an outer 5-fold loop.

<details><summary>Full program: nested cross-validation</summary>

```python title="nested.py"
from sklearn.datasets import load_breast_cancer
from sklearn.linear_model import LogisticRegression
from sklearn.model_selection import GridSearchCV, StratifiedKFold, cross_validate
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import StandardScaler

X, y = load_breast_cancer(return_X_y=True)
pipe = make_pipeline(StandardScaler(), LogisticRegression(max_iter=1000))
grid = {"logisticregression__C": [0.01, 0.1, 1, 10]}
inner = StratifiedKFold(n_splits=5, shuffle=True, random_state=1)
outer = StratifiedKFold(n_splits=5, shuffle=True, random_state=2)
search = GridSearchCV(pipe, grid, cv=inner)   # picks C using the training folds only

res = cross_validate(search, X, y, cv=outer, return_estimator=True)
for est, score in zip(res["estimator"], res["test_score"]):
    c = est.best_params_["logisticregression__C"]
    print(f"best C {c:>5}: inner best {est.best_score_:.4f}, outer fold {score:.4f}")
print(f"nested estimate {res['test_score'].mean():.4f}")
```

```text output-of="nested"
best C   0.1: inner best 0.9758, outer fold 0.9649
best C     1: inner best 0.9714, outer fold 0.9737
best C     1: inner best 0.9824, outer fold 0.9561
best C     1: inner best 0.9780, outer fold 0.9912
best C     1: inner best 0.9737, outer fold 0.9912
nested estimate 0.9754
```

</details>

C = 1 wins in four of the five outer folds and C = 0.1 in one, which is why nested cross-validation is said to evaluate the search procedure as a whole. The five best inner scores average about 0.976, slightly above the nested estimate of 0.9754. The optimism is small here because only four candidates are compared and they score alike; it grows with the number of candidates.

<Quiz id="q8" />

The fold scores in this chapter vary because the training and test rows vary. [The next chapter](/bias-variance-and-regularization) splits a model's error into bias and variance, explains why more flexible models vary more from one training set to another, and uses cross-validation to choose how strongly to regularise them.
