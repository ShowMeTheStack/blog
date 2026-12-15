---
title: "Explaining Models: Permutation Importance, Partial Dependence, SHAP and LIME"
slug: "explaining-models"
date: "2026-12-14"
updated: "2026-12-14"
description: "How to ask a fitted model which features it relies on, how its output follows one feature, and why it gave one row its answer: permutation importance, partial dependence and ICE curves, Shapley values with Kernel SHAP and Tree SHAP, and LIME, with what each can and cannot say."
tags: [machine-learning, interpretability, explainability, permutation-importance, partial-dependence, shap, lime, scikit-learn]
series: "Machine Learning with Python"
series_order: 23
teaches: [global-vs-local-explanations, impurity-importance-bias, permutation-importance, partial-dependence, ice-curves, shapley-values, shap-additivity, kernel-shap, tree-shap-idea, lime-local-surrogate, saliency-maps-pointer, explanation-pitfalls-correlation-causation]
mentions: [random-forest, impurity-vs-permutation-importance, feature-importance, histogram-gradient-boosting, logistic-regression, auc, mse-rmse-r2, kernel-trick, covariance-correlation, target-leakage, saliency-and-grad-cam, proxy-features]
prerequisites: [from-branches-to-forests-decision-trees-and-random-forests-in-python, model-evaluation-and-validation]
merged_from: []
---

A fitted model gives answers without saying how it reached them. Before a model is trusted, someone usually asks which inputs it relies on, how its answer changes when one input changes, and why one particular row got its answer. This chapter builds the standard tools for those questions, works each one out by hand on small numbers, and shows where each one stops being reliable.

**Prerequisites:** [random forests and impurity importance](/from-branches-to-forests-decision-trees-and-random-forests-in-python#importance), and [evaluating models](/model-evaluation-and-validation) for held-out scores such as accuracy, [$R^2$](/introduction-to-linear-and-logistic-regression-in-python#metrics) and AUC.

## What an explanation can tell you {#global-local}

Explanations catch mistakes: a model whose most important feature is a column recorded after the outcome has [target leakage](/ml-pipelines-leakage-and-imbalance#target-leakage), and an importance score finds it at once. They let a person check that a model uses sensible evidence before it is deployed, and they give an applicant who was refused a loan more than "the model said no".

The questions fall into two kinds.

- A **global** explanation describes the model over a whole data set: which features it uses, and how its output moves, on average, as one feature moves.
- A **local** explanation describes one prediction: how the features of this row moved the model's output away from its typical value.

A second distinction is whether a method needs the model's insides. A **model-agnostic** method only calls the model's predict function, so it works for any model. A **model-specific** method uses the structure, such as the splits of a tree or the gradients of a network, and is usually faster or exact.

| Method | Question it answers | Scope |
|---|---|---|
| Impurity importance | How much did each feature's splits purify the training rows? | global |
| Permutation importance | How much does the held-out score fall when a feature is scrambled? | global |
| Partial dependence | How does the average output follow one feature? | global |
| ICE curves | How does this row's output follow one feature? | local |
| Shapley values (SHAP) | How much did each feature move this row's output from the average? | local |
| LIME | Which straight line copies the model near this row? | local |

Impurity importance needs a tree ensemble, and SHAP is exact and fast for trees; every other method needs only the model's predictions (and, for permutation importance, labels and a score), so it is model-agnostic.

Every method in the table describes the fitted function $f$, and none describes the world that produced the data. If a model leans on years in work, the explanation says that the model's output changes with that column; it says nothing about whether keeping someone employed longer would make them repay. [The last section](#pitfalls) returns to this limit.

<Quiz id="q1" />

## Impurity importance and its bias {#impurity}

A random forest reports `feature_importances_` for free: for each feature, the impurity decreases of all splits on that feature, weighted by the share of rows reaching each split, averaged over the trees and normalised to sum to 1. The [forests chapter](/from-branches-to-forests-decision-trees-and-random-forests-in-python#importance) derived it. It has two weaknesses, and they compound.

First, it is computed on the training rows. A fully grown tree keeps splitting until its leaves are pure, so its deepest splits separate a handful of rows on whatever feature happens to do it, and those splits earn impurity credit even though they fit noise. Second, a feature with many distinct values offers many thresholds to choose from, so it is more often the one that happens to separate the last few rows. A continuous column of 700 different training values offers 699 thresholds; a yes/no column offers one. Impurity importance is therefore biased towards features with many distinct values, which Strobl and colleagues showed in 2007.

The program makes a data set in which only one column matters. The label is 1 when `signal` plus noise is positive. Three more columns are pure noise with 1000, 10 and 2 distinct values. It fits a forest and prints the impurity importance and the permutation importance on the training and on the test rows. Permutation importance is defined in [the next section](#permutation); for now it is the fall in accuracy when one column is shuffled.

```python title="impurity_bias.py"
import numpy as np
from sklearn.ensemble import RandomForestClassifier
from sklearn.inspection import permutation_importance
from sklearn.model_selection import train_test_split

rng = np.random.default_rng(0)
n = 1000
signal = rng.normal(size=n)
y = (signal + rng.normal(size=n) > 0).astype(int)    # only signal matters
X = np.column_stack([signal,
                     rng.random(n),                  # noise, 1000 distinct values
                     rng.integers(0, 10, n),         # noise, 10 values
                     rng.integers(0, 2, n)])         # noise, 2 values
names = ["signal", "noise, 1000 values", "noise, 10 values", "noise, 2 values"]
X_tr, X_te, y_tr, y_te = train_test_split(X, y, test_size=0.3, random_state=0)
rf = RandomForestClassifier(n_estimators=200, random_state=0).fit(X_tr, y_tr)
p_tr = permutation_importance(rf, X_tr, y_tr, n_repeats=10, random_state=0)
p_te = permutation_importance(rf, X_te, y_te, n_repeats=10, random_state=0)
print(f"test accuracy {rf.score(X_te, y_te):.3f}")
print("feature             impurity  perm(train)  perm(test)")
for j, name in enumerate(names):
    print(f"{name:18}  {rf.feature_importances_[j]:8.3f}"
          f"  {p_tr.importances_mean[j]:11.3f}  {p_te.importances_mean[j]:10.3f}")
```

```text output-of="impurity_bias.py"
test accuracy 0.707
feature             impurity  perm(train)  perm(test)
signal                 0.568        0.449       0.219
noise, 1000 values     0.285        0.195      -0.021
noise, 10 values       0.112        0.159      -0.022
noise, 2 values        0.035        0.047      -0.015
```

Impurity importance gives the continuous noise column 0.285, half as much as the only useful column, and ranks the three noise columns exactly by their number of distinct values. Permutation importance on the training rows is fooled too: the forest has memorised its training rows, so scrambling even a noise column costs it 0.195 of training accuracy. On the 300 test rows the noise columns score about −0.02. A negative importance only means that, on these test rows, the shuffled column happened to give slightly better predictions than the real one. That happens to a column the model splits on but that carries no information about the label; a column the model never uses scores exactly 0. The signal column keeps 0.219.

Two rules follow. Compute importance on rows the model has not seen, and treat impurity importance as a fast first look that can rank noise above signal.

## Permutation importance {#permutation}

Permutation importance asks a direct question: if this feature stopped carrying information about the row it belongs to, how much worse would the model score? Shuffling the column answers it without retraining. Every row receives some other row's value, so the column's distribution is unchanged and every value is realistic, but its link to the label and to the other columns of its row is broken.

> [!DEFINITION] Permutation importance
> Let $s_0$ be the model's score on held-out rows. For feature $j$ and repeat $r = 1, \dots, R$, shuffle column $j$ of those rows and score again, giving $s_{j,r}$. The permutation importance of feature $j$ is the mean drop
>
> $$
> I_j = s_0 - \frac{1}{R}\sum_{r=1}^{R} s_{j,r},
> $$
>
> reported with the standard deviation of the $R$ drops.

**A small example.** A model has accuracy 0.82 on its test rows. Shuffling the column "hours of use" three times gives accuracies 0.71, 0.75 and 0.73. The drops are 0.11, 0.07 and 0.09, so the importance is their mean, 0.09, and the spread of 0.02 says how much the number moves from one shuffle to the next.

The method needs only predictions, labels and a score, so it works for any model, and it is measured in the score's own unit. It costs $R \cdot d$ extra passes over the held-out rows for $d$ features. scikit-learn's `permutation_importance` takes any fitted model or [pipeline](/ml-pipelines-leakage-and-imbalance#pipelines), a `scoring` argument and `n_repeats`, which defaults to 5.

Shuffling differs from deleting the column and refitting. **Drop-column importance** refits the model without feature $j$ and compares scores. It answers a question about the learning problem, whether some model could do as well without the feature, and it costs $d$ refits. Permutation importance answers a question about this fitted model, how much it relies on the feature.

Nooral's loan data show the method on a random forest. On 180 test rows the forest has an AUC of 0.753. Shuffling the debt ratio once lowers it to 0.675, a drop of 0.078. Over 5 shuffles the drops range from 0.059 to 0.116, with mean 0.080. Across all five features the debt ratio ranks first, then income with 0.069, missed payments with 0.058 and the loan amount with 0.025, while years in work scores 0.000. Nooral runs in the browser and sends nothing anywhere.

<NooralReplay input="verify/nooral/perm-loans.json" label="Replay these shuffles in Nooral" />

**Correlated features share the credit.** When two columns carry the same information, shuffling one costs little, because the model still has the other. The program below makes $y = 2a + b$ plus noise and fits a forest twice: once on $a$ and $b$, and once with a third column that is $a$ plus a little noise. The score is $R^2$. A shuffled column adds its own spread to the predictions as error, so $R^2$ can fall below 0 and a drop can exceed 1.

<details><summary>Full program: a feature and its near-copy</summary>

```python title="near_copy.py"
import numpy as np
from sklearn.ensemble import RandomForestRegressor
from sklearn.inspection import permutation_importance
from sklearn.model_selection import train_test_split

rng = np.random.default_rng(0)
n = 1000
a, b = rng.normal(size=n), rng.normal(size=n)
y = 2 * a + b + 0.5 * rng.normal(size=n)
copy = a + 0.1 * rng.normal(size=n)                  # a near-copy of a
show = lambda v: " ".join(f"{t:.3f}" for t in v)
for label, X in [("a, b      ", np.column_stack([a, b])),
                 ("a, copy, b", np.column_stack([a, copy, b]))]:
    X_tr, X_te, y_tr, y_te = train_test_split(X, y, test_size=0.3, random_state=0)
    rf = RandomForestRegressor(n_estimators=200, random_state=0).fit(X_tr, y_tr)
    p = permutation_importance(rf, X_te, y_te, n_repeats=10, random_state=0)
    s0 = rf.score(X_te, y_te)
    print(f"{label}  R2 {s0:.3f}  importance {show(p.importances_mean)}")
    if X.shape[1] == 3:                              # shuffle a and copy together
        Xs = X_te.copy()
        Xs[:, :2] = X_te[rng.permutation(len(X_te))][:, :2]
        print(f"a and copy shuffled together: drop {s0 - rf.score(Xs, y_te):.3f}")
```

```text output-of="near_copy.py"
a, b        R2 0.945  importance 1.292 0.368
a, copy, b  R2 0.947  importance 0.793 0.098 0.365
a and copy shuffled together: drop 1.385
```

</details>

Alone, $a$ has importance 1.292. Next to its near-copy it falls to 0.793, and the copy gets only 0.098, although the two columns together are as useful as before: shuffling both at once drops $R^2$ by 1.385. Read separately, the two numbers understate a feature the model depends on heavily. The fix is to judge correlated features as a group, by shuffling them together or by keeping one column per group of highly correlated columns before computing importances.

<Quiz id="q2" />

<Quiz id="q3" />

> [!NOORAL] Practice in Nooral
> - [Permutation importance](nooral:lesson/pr-perm) shuffles one column at a time and shows the score falling.
> - [Impurity against permutation importance](nooral:topic/rf-importance) puts both scores side by side on one forest.
> - [One feature's importance](nooral:exercise/pr-x-perm-drop) gives a score and a few shuffled scores and checks your importance.
> - [Two features that share a story](nooral:exercise/pr-x-perm-read) asks what happens to the importance of two near-copies.

## Partial dependence and ICE curves {#pdp-ice}

Importance says how much a model uses a feature, but not in which direction, or whether the effect is a straight line, a threshold or a bump. Partial dependence draws that shape.

The idea is an experiment on the model. Take every row of a data set, set feature $j$ to a value $v$ in all of them while leaving their other features as they are, and average the model's predictions. Repeat for a grid of values $v$. For each row, the predictions along the grid form its **individual conditional expectation (ICE) curve**; the average of the ICE curves is the **partial dependence (PD)** curve:

$$
\begin{aligned}
\mathrm{ICE}_i(v) &= f(v, x_{i,-j}),\\
\mathrm{PD}_j(v) &= \frac{1}{n}\sum_{i=1}^{n} \mathrm{ICE}_i(v),
\end{aligned}
$$

where $x_{i,-j}$ means row $i$ without feature $j$. Friedman introduced partial dependence in 2001 with [gradient boosting](/boosting-adaboost-and-gradient-boosting#gradient-boosting); Goldstein and colleagues proposed ICE curves in 2015, to show what the average hides.

**A small example.** Three rows, A, B and C, have their feature $x_1$ set to 0, 1 and 2 in turn. Row A's predictions are 10, 14 and 18, row B's are 20, 24 and 28, and row C's are 12, 16 and 20. The partial dependence at $x_1 = 0$ is $(10 + 20 + 12)/3 = 14$, and likewise 18 at 1 and 22 at 2. Here the three ICE curves are parallel, each rising by 4 per unit, so the PD curve tells the whole story: the model adds 4 for each unit of $x_1$, whatever the other features are.

ICE curves stop being parallel when a feature **interacts** with another, that is, when its effect depends on the other's value. The program fits [gradient-boosted trees](/boosting-adaboost-and-gradient-boosting#hist-gb) to $y = 3x_1 + 4x_2x_3$ plus a little noise, with all three features uniform between −1 and 1, and asks scikit-learn's `partial_dependence` for both kinds of curve at $x_1$ or $x_2$ equal to −0.8, 0 and 0.8. It averages the ICE curves separately for rows with $x_3$ above and below zero, then repeats one point of the PD curve by hand.

```python title="pdp_ice.py"
import numpy as np
from sklearn.ensemble import HistGradientBoostingRegressor
from sklearn.inspection import partial_dependence

rng = np.random.default_rng(0)
X = rng.uniform(-1, 1, size=(1000, 3))
y = 3 * X[:, 0] + 4 * X[:, 1] * X[:, 2] + 0.1 * rng.normal(size=1000)
model = HistGradientBoostingRegressor(random_state=0).fit(X, y)
grid = np.array([-0.8, 0.0, 0.8])
up = X[:, 2] > 0                                     # rows with x3 above zero
show = lambda v: " ".join(f"{round(t, 2) + 0.0:+.2f}" for t in v)
for j in [0, 1]:
    pd = partial_dependence(model, X, [j], kind="both",
                            custom_values={j: grid})
    ice = pd["individual"][0]                        # 1000 curves, one per row
    print(f"x{j + 1}  PD {show(pd['average'][0])}")
    print(f"    ICE mean, x3 > 0: {show(ice[up].mean(axis=0))}"
          f"   x3 < 0: {show(ice[~up].mean(axis=0))}")
Xv = X.copy()
Xv[:, 1] = 0.8                                       # PD by hand: set x2, average
print(f"by hand, PD of x2 at 0.8: {model.predict(Xv).mean():+.2f}")
```

```text output-of="pdp_ice.py"
x1  PD -2.34 +0.11 +2.28
    ICE mean, x3 > 0: -2.41 +0.15 +2.36   x3 < 0: -2.28 +0.07 +2.19
x2  PD -0.08 -0.05 +0.02
    ICE mean, x3 > 0: -1.46 +0.00 +1.43   x3 < 0: +1.30 -0.10 -1.38
by hand, PD of x2 at 0.8: +0.02
```

For $x_1$ the PD curve follows the true effect $3x_1$, which is ±2.4 at ±0.8, and the two groups of ICE curves agree with it. For $x_2$ the PD curve is flat, which on its own would suggest that the model ignores $x_2$. The ICE curves show the opposite: for rows with $x_3 > 0$ the prediction rises by about 2.9 across the grid, and for rows with $x_3 < 0$ it falls by about 2.7. The average cancels the two. A flat partial dependence therefore means either that the feature is unused or that its effects in different rows cancel, and only the ICE curves can tell which.

![Two panels with a horizontal axis from −0.8 to 0.8. Left, feature x1: two nearly identical rising lines for rows with x3 above and below zero, and the thick partial dependence line on top of them, from about −2.3 to 2.3. Right, feature x2: a rising line for rows with x3 above zero, from −1.46 to 1.43, a falling line for rows with x3 below zero, from 1.30 to −1.38, and a thick flat partial dependence line near zero between them.](figures/ice-pdp.svg)

*Figure 1. Partial dependence (thick) and the average ICE curve of each group of rows. The flat curve for x2 hides two opposite effects.*

**Centred ICE curves** subtract each curve's value at the left end of the grid, so that curves differing only by a constant lie on top of each other and differences in shape stand out. By default scikit-learn uses a grid of 100 values between the 5th and 95th percentiles of the feature, so that the ends of the curve do not rest on a few extreme rows.

Partial dependence has one strong assumption. Setting $x_j = v$ in every row creates rows that may never occur. If floor area and the number of rooms are correlated, the PD curve for area at 120 m² averages predictions for flats with 120 m² and one room. The model never saw such flats, so its answers there are guesses, and they count as much as any other.

On Nooral's flat rents, a forest learns the rent from five features of 250 flats. Nooral draws the ICE curves of floor area for 30 of the flats. They are mostly shifted copies of one shape, so the interaction is weak, and their average, the PD curve, rises from 498 at 37.1 m² to 1293 at 115 m².

<NooralReplay input="verify/nooral/pdp-rent.json" label="Replay these curves in Nooral" />

> [!DEEPER] Going deeper
> For tree models scikit-learn can compute the PD curve without predicting on the modified rows at all. With `method="recursion"` it walks each tree once per grid value: at a split on feature $j$ it follows the branch that $v$ selects, and at any other split it follows both branches, weighted by the share of training rows that went each way. This is fast, but it averages over the training rows that reached each branch instead of the rows passed in, so its numbers can differ a little from the direct average, and it cannot give ICE curves. The program passes `kind="both"`, which makes scikit-learn use the direct method.
>
> **Accumulated local effects** (ALE) plots avoid unrealistic rows. They split the feature's range into intervals, and in each interval they average the change in prediction between the interval's two ends over the rows whose feature value actually falls in that interval, then add up these local changes. Each row is moved only a little, to values close to its own, so correlated features are not pushed into combinations that never occur.

<Quiz id="q4" />

> [!NOORAL] Practice in Nooral
> - [Partial dependence and ICE curves](nooral:lesson/pr-pdp) sweeps one feature for every row and averages the curves.
> - [Partial dependence from ICE values](nooral:exercise/pr-x-pdp-avg) gives a small table of ICE values and checks your average.
> - [Flat average, busy curves](nooral:exercise/pr-x-ice-read) shows a flat PD curve and asks what the ICE curves reveal.

## Shapley values {#shapley}

A local explanation starts from a gap. Over a set of reference rows, called the **background**, the model gives some average output; for the row being explained it gives something else. The features of the row must share the difference between them. Lloyd Shapley solved the same problem for cooperative games in 1953: players form coalitions, each coalition $S$ earns a value $v(S)$, and the question is how to divide the earnings of the full team fairly. For a model, the players are the features, and the value of a coalition is the model's output when the features in $S$ take the row's values and the others are left at the background's:

$$
v(S) = \frac{1}{|B|}\sum_{b \in B} f(x_S,\, b_{\bar S}).
$$

Here $B$ is the set of background rows, $x_S$ is the row's values for the features in $S$, and $b_{\bar S}$ is the background row's values for the rest.

**A toy model with friendly numbers.** Take

$$
f(x_1, x_2, x_3) = 2x_1 + x_2 x_3,
$$

the row $x = (1, 2, 3)$, and a single reference row $r = (0, 1, 1)$ as the background. The model gives $f(r) = 1$ for the reference and $f(x) = 8$ for the row, so the three features must share a gap of 7. Each of the $2^3 = 8$ coalitions gets its value by taking the features in $S$ from $x$ and the rest from $r$. For example, $v(\{2, 3\}) = 2 \cdot 0 + 2 \cdot 3 = 6$ and $v(\{1\}) = 2 \cdot 1 + 1 \cdot 1 = 3$.

![Eight boxes in four rows by coalition size. Bottom: the empty coalition, value 1. Second row: {1} with value 3, {2} with value 2, {3} with value 3. Third row: {1,2} with value 4, {1,3} with value 5, {2,3} with value 6. Top: {1,2,3} with value 8. Four arrows show feature 3 joining a coalition: from the empty set to {3} adds 2, from {1} to {1,3} adds 2, from {2} to {2,3} adds 4, and from {1,2} to {1,2,3} adds 4.](figures/coalitions.svg)

*Figure 2. The values of all 8 coalitions of the toy model. The arrows are feature 3's marginal contributions; its Shapley value is their weighted average.*

Now let the features join one at a time, in some order, and credit each with the change it causes when it joins, its **marginal contribution**. In the order 1, 2, 3, feature 1 adds $v(\{1\}) - v(\varnothing) = 3 - 1 = 2$, feature 2 adds $4 - 3 = 1$ and feature 3 adds $8 - 4 = 4$. A different order gives different credits, because feature 2 is worth more once feature 3 is in. The Shapley value of a feature is its marginal contribution averaged over all $3! = 6$ orders:

| Order | Feature 1 | Feature 2 | Feature 3 |
|---|---|---|---|
| 1, 2, 3 | 2 | 1 | 4 |
| 1, 3, 2 | 2 | 3 | 2 |
| 2, 1, 3 | 2 | 1 | 4 |
| 2, 3, 1 | 2 | 1 | 4 |
| 3, 1, 2 | 2 | 3 | 2 |
| 3, 2, 1 | 2 | 3 | 2 |
| **Average** | **2** | **2** | **3** |

The values 2, 2 and 3 add up to the gap of 7. Feature 1 enters the model through the term $2x_1$ alone, so it adds $2 \cdot (1 - 0) = 2$ in every order. Features 2 and 3 share the interaction term: together they raise $x_2x_3$ from 1 to 6, and the Shapley values split that 5 as 2 and 3.

Listing orders is wasteful, because feature $i$'s contribution depends only on the set $S$ of features that joined before it, whatever their order. Of the $M!$ orders, $|S|!\,(M - |S| - 1)!$ put exactly the features of $S$ before $i$: the features of $S$ in any order, then $i$, then the other $M - |S| - 1$ features in any order. Writing $N$ for the set of all $M$ features, this gives the usual formula

$$
\begin{aligned}
\phi_i = \sum_{S \subseteq N \setminus \{i\}} &\frac{|S|!\,(M-|S|-1)!}{M!}\\
&\times \bigl(v(S \cup \{i\}) - v(S)\bigr).
\end{aligned}
$$

For $M = 3$ the weights are $1/3$ for the empty set, $1/6$ for each set of one other feature and $1/3$ for the set of both. So feature 3's value is

$$
\begin{aligned}
\phi_3 &= \tfrac{1}{3}\cdot 2 + \tfrac{1}{6}\cdot 2 + \tfrac{1}{6}\cdot 4 + \tfrac{1}{3}\cdot 4\\
&= 3.
\end{aligned}
$$

There is a third way to read the formula: for every coalition size the weights add up to $1/M$, so $\phi_i$ is the plain average, over the sizes 0 to $M - 1$, of feature $i$'s mean marginal contribution at that size. The program computes the values both ways.

```python title="shapley.py"
from itertools import combinations, permutations
from math import factorial

x, r = (1, 2, 3), (0, 1, 1)               # the row to explain, the reference row
f = lambda z: 2 * z[0] + z[1] * z[2]      # the model
M = 3

def v(S):                                 # features in S from x, the rest from r
    return f([x[i] if i in S else r[i] for i in range(M)])

for k in range(M + 1):
    print("  ".join(f"v{set(i + 1 for i in S) or '{}'} = {v(S)}"
                    for S in combinations(range(M), k)))
phi = []
for i in range(M):
    others = [j for j in range(M) if j != i]
    phi.append(sum(factorial(k) * factorial(M - k - 1) / factorial(M)
                   * (v(S + (i,)) - v(S))
                   for k in range(M) for S in combinations(others, k)))
orders = list(permutations(range(M)))
by_order = [sum(v(o[:o.index(i) + 1]) - v(o[:o.index(i)]) for o in orders)
            / len(orders) for i in range(M)]
print("phi by coalitions:", phi)
print("phi by orders:    ", by_order)
print("v({}) + sum(phi) =", v(()) + sum(phi), "  f(x) =", f(x))
```

```text output-of="shapley.py"
v{} = 1
v{1} = 3  v{2} = 2  v{3} = 3
v{1, 2} = 4  v{1, 3} = 5  v{2, 3} = 6
v{1, 2, 3} = 8
phi by coalitions: [2.0, 2.0, 3.0]
phi by orders:     [2.0, 2.0, 3.0]
v({}) + sum(phi) = 8.0   f(x) = 8
```

<Quiz id="q5" />

## The properties that make Shapley values useful {#shap-properties}

Shapley proved that his values are the only way of dividing $v(N) - v(\varnothing)$ that satisfies four properties. Read for a model, they are these.

- **Efficiency.** The contributions add up exactly: $v(\varnothing) + \sum_i \phi_i = f(x)$, where $v(\varnothing)$ is the average output over the background, called the **base value**.
- **Symmetry.** Two features that change every coalition's value by the same amount get the same Shapley value.
- **Dummy.** A feature that never changes any coalition's value gets 0.
- **Additivity.** If a model is a sum of two models, its Shapley values are the sums of theirs. A forest's prediction is the mean of its trees' predictions, so its Shapley values are the means of its trees' Shapley values.

Lundberg and Lee named the approach SHAP, for Shapley additive explanations, in 2017, and showed that their properties of local accuracy, missingness and consistency also single out Shapley values. Efficiency is what makes SHAP easy to draw: a **waterfall** starts at the base value and adds one contribution after another until it reaches the model's output.

For a **linear model** the values have a closed form. If $f(x) = w_0 + \sum_k w_k x_k$, then adding feature $i$ to any coalition replaces the background's average of $x_i$, written $\bar b_i$, by $x_i$, whatever else is in, so every marginal contribution is the same and

$$
\phi_i = w_i\,(x_i - \bar b_i).
$$

In the toy model, feature 1 has $w_1 = 2$, so $\phi_1 = 2 \cdot (1 - 0) = 2$, as found above. As soon as the model has interactions or a non-linear output, the contributions depend on the coalition and the full average is needed.

Nooral explains test row 3 of its loan data under a logistic regression. Over 30 background rows the model gives a 0.189 chance of default on average, and for this applicant it gives 0.063, so the five features share a difference of −0.126. The logistic regression is linear in the log-odds, but SHAP here explains the probability, which bends through the sigmoid, so a feature's marginal contribution depends on the coalition. For years in work, adding it to the empty coalition changes the output by −0.0819, and adding it to the coalition of all four others changes it by −0.0546. The mean change at each of the 5 coalition sizes, averaged, gives its Shapley value, −0.0697.

![A waterfall chart with six rows. The base value 0.189 is a bar at the top. Years in work, 10.7, lowers the output by 0.070 to 0.120. Missed payments, 0, lower it by 0.040 to 0.079. Income, 39.9, lowers it by 0.032 to 0.047. The debt ratio, 0.317, raises it by 0.012 to 0.059. The amount, 11.4, raises it by 0.004 to 0.063, the model's output.](figures/waterfall.svg)

*Figure 3. A SHAP waterfall for one loan applicant: from the base value 0.189 to the model's output 0.063.*

Read from top to bottom, Figure 3 says that this applicant's 10.7 years in work and no missed payments are the main reasons the model rates them below average risk; the debt ratio and the amount push the other way, but only slightly. Averaging $|\phi_i|$ over many rows turns these local values into a global importance, which is how SHAP summary plots rank features.

<NooralReplay input="verify/nooral/shap-loans.json" label="Replay this waterfall in Nooral" />

<Quiz id="q6" />

## Kernel SHAP and Tree SHAP {#kernel-tree}

The exact formula needs $v(S)$ for all $2^M$ coalitions, and each $v(S)$ averages the model over the background rows. With 20 features that is $2^{20} = 1048576$ coalitions per explained row. Two ideas make SHAP practical.

**Kernel SHAP** works for any model. Lundberg and Lee showed that the Shapley values are the coefficients of a weighted linear regression. Describe a coalition by a 0/1 vector $z$ with $z_i = 1$ when feature $i$ is in, and fit $g(z) = \phi_0 + \sum_i \phi_i z_i$ to the values $v(z)$ by weighted least squares, with the weight

$$
\pi(z) = \frac{M-1}{\binom{M}{|z|}\,|z|\,(M-|z|)}
$$

and with the empty and the full coalition forced to fit exactly (their weight is infinite). For $M = 3$ every coalition of size 1 or 2 gets the same weight, $2/(3 \cdot 1 \cdot 2) = 1/3$. The program in the box solves this regression for the toy model and gets back 2, 2 and 3. For many features Kernel SHAP fits a sample of coalitions, so its values are estimates; the weight is largest for very small and very large coalitions, so those are sampled most. Nooral's loan model has 5 features, so only 30 coalitions lie between the empty and the full one; Kernel SHAP fits them all and agrees with the exact values to within $5.5 \times 10^{-14}$, rounding error.

<details><summary>Full program: Kernel SHAP for the toy model</summary>

```python title="kernel_shap.py"
import numpy as np
from itertools import combinations
from math import comb

x, r = np.array([1, 2, 3]), np.array([0, 1, 1])
f = lambda z: 2 * z[0] + z[1] * z[2]
M = 3
Z = np.array([[i in S for i in range(M)] for k in range(1, M)
              for S in combinations(range(M), k)], dtype=float)
v = np.array([f(np.where(z == 1, x, r)) for z in Z])
v0, vN = f(r), f(x)
s = Z.sum(axis=1)
w = (M - 1) / (np.array([comb(M, int(k)) for k in s]) * s * (M - s))
print("Shapley kernel weights:", np.round(w, 4))
# the constraint sum(phi) = vN - v0 removes the last feature from the fit
A = Z[:, :-1] - Z[:, [-1]]
t = v - v0 - Z[:, -1] * (vN - v0)
WA = A * w[:, None]
head = np.linalg.solve(A.T @ WA, WA.T @ t)
phi = np.append(head, vN - v0 - head.sum())
print("phi by weighted regression:", np.round(phi, 6))
```

```text output-of="kernel_shap.py"
Shapley kernel weights: [0.3333 0.3333 0.3333 0.3333 0.3333 0.3333]
phi by weighted regression: [2. 2. 3.]
```

</details>

**Tree SHAP** works for trees and tree ensembles, and it is exact. For a tree, $v(S)$ can be read from the tree itself: send the row down, follow the row's own branch at every split on a feature in $S$, and at a split on any other feature follow both branches, weighted by the share of training rows that went each way. Lundberg and colleagues showed in 2020 how to collect the contributions of all subsets in one pass over each root-to-leaf path. The cost per explained row is $O(TLD^2)$ for $T$ trees with at most $L$ leaves and depth $D$, polynomial where the plain formula is exponential in $M$, which makes SHAP routine for large boosted ensembles.

> [!DEEPER] Going deeper
> **Tree SHAP by hand.** A tree splits first on $x_1 < 5$: 60 training rows go left to a leaf predicting 10. The 40 that go right are split on $x_2 < 3$: 10 rows reach a leaf predicting 50 and 30 rows a leaf predicting 20. Explain the row $x = (7, 1)$, which follows the right branch twice and gets 50.
>
> With neither feature known, both splits are averaged by their training shares. The right subtree's average is $(10 \cdot 50 + 30 \cdot 20)/40 = 27.5$, so
>
> $$
> v(\varnothing) = 0.6 \cdot 10 + 0.4 \cdot 27.5 = 17.
> $$
>
> Knowing only $x_1$ sends the row right, so $v(\{1\}) = 27.5$. Knowing only $x_2$ averages the root but takes the 50 leaf on the right: $v(\{2\}) = 0.6 \cdot 10 + 0.4 \cdot 50 = 26$. Knowing both gives $v(\{1, 2\}) = 50$. With two features each order has weight one half:
>
> $$
> \begin{aligned}
> \phi_1 &= \tfrac12\bigl[(27.5 - 17) + (50 - 26)\bigr]\\
> &= 17.25,\\
> \phi_2 &= \tfrac12\bigl[(26 - 17) + (50 - 27.5)\bigr]\\
> &= 15.75,
> \end{aligned}
> $$
>
> and $17 + 17.25 + 15.75 = 50$. This version, which follows the training shares, is called path-dependent Tree SHAP. The interventional version instead averages over a background set, as the definition of $v(S)$ above does. The two can differ when features are correlated, because the training shares at a split already reflect the values of the features above it.
>
> **Which "absent" is right?** The definition of $v(S)$ above fills the absent features from background rows regardless of the present ones, which is called interventional or marginal SHAP. Conditional SHAP fills them from rows that resemble $x$ on the features in $S$. With independent features the two agree. With correlated features, interventional SHAP evaluates the model on unrealistic rows, like partial dependence, while conditional SHAP can give credit to a feature the model never uses, because the feature predicts one that it does use. Neither is wrong; they answer different questions, and a report should say which one it used.

> [!NOORAL] Practice in Nooral
> - [SHAP-style contributions for one prediction](nooral:lesson/pr-shap) builds a waterfall from the base value to one row's answer.
> - [Shapley values for two features](nooral:exercise/pr-x-shap-2) asks for both values of a two-feature game and checks them.
> - [The missing contribution](nooral:exercise/pr-x-shap-missing) uses efficiency to find the one contribution a waterfall leaves out.
> - [Write exact Shapley values for three features](nooral:exercise/pr-x-code-shap3) has you code the formula over all coalitions.

## LIME: a straight line near one row {#lime}

A curved model is hard to describe as a whole, but near any one point almost every smooth model looks straight. **LIME**, local interpretable model-agnostic explanations, from Ribeiro, Singh and Guestrin in 2016, makes this into a method. To explain the prediction at $x$:

1. Draw samples $z_k$ around $x$, jittering each feature by its spread in the data.
2. Ask the model for $f(z_k)$ at every sample.
3. Weight each sample by its closeness, $\pi_k = \exp(-d(x, z_k)^2 / \sigma^2)$, where $d$ is a distance measured in feature spreads and $\sigma$ is the **kernel width**.
4. Fit a simple model $g$, usually linear, by weighted least squares:

$$
g = \arg\min_{g} \sum_k \pi_k \bigl(f(z_k) - g(z_k)\bigr)^2 + \Omega(g),
$$

where $\Omega(g)$ penalises complexity, for example by allowing only a few non-zero slopes. The slopes of $g$ say which way each feature pushes the output near $x$, and its weighted $R^2$, called the **fidelity**, says how well the straight line copies the model there.

![A plane with a curved boundary between two shaded regions. A green point to be explained sits near the boundary. Sample points are scattered around it; those close to the point are drawn large and those far away are small. A dashed straight line through the neighbourhood follows the curved boundary near the point and departs from it further away.](figures/lime.svg)

*Figure 4. LIME weights samples by their distance to the point and fits a straight line that is faithful only nearby.*

The program explains a support vector machine with an [RBF kernel](/introduction-to-support-vector-machines-svms#rbf), fitted to scikit-learn's two moons, at the point $(0.5, 0.3)$ near its boundary. The output is the SVM's decision score, whose sign gives the class. The program also measures the true slope of the score at the point by [central differences](/linear-algebra-and-calculus-for-ml#gradient-check), and then runs LIME with 200 samples for two kernel widths and three random seeds.

```python title="lime_local.py"
import numpy as np
from sklearn.datasets import make_moons
from sklearn.linear_model import LinearRegression
from sklearn.svm import SVC

X, y = make_moons(n_samples=200, noise=0.2, random_state=0)
svm = SVC(kernel="rbf").fit(X, y)
x0, sd = np.array([0.5, 0.3]), X.std(axis=0)
f = svm.decision_function

def lime(width, seed, n=200):
    Z = x0 + np.random.default_rng(seed).normal(size=(n, 2)) * sd
    w = np.exp(-(((Z - x0) / sd) ** 2).sum(axis=1) / width ** 2)
    g = LinearRegression().fit(Z - x0, f(Z), sample_weight=w)
    return g.intercept_, g.coef_, g.score(Z - x0, f(Z), sample_weight=w)

h = 1e-5
grad = [(f([x0 + h * e]) - f([x0 - h * e]))[0] / (2 * h) for e in np.eye(2)]
print(f"score at x0 {f([x0])[0]:+.3f}   gradient {grad[0]:+.2f} {grad[1]:+.2f}")
for width in [0.5, 3.0]:
    for seed in [0, 1, 2]:
        b, c, r2 = lime(width, seed)
        print(f"width {width}  seed {seed}:  {b:+.3f} {c[0]:+.2f}*dx1"
              f" {c[1]:+.2f}*dx2   weighted R2 {r2:.2f}")
```

```text output-of="lime_local.py"
score at x0 -0.318   gradient -2.50 -3.64
width 0.5  seed 0:  -0.253 -1.39*dx1 -3.12*dx2   weighted R2 0.90
width 0.5  seed 1:  -0.233 -1.34*dx1 -3.26*dx2   weighted R2 0.91
width 0.5  seed 2:  -0.242 -1.18*dx1 -3.20*dx2   weighted R2 0.90
width 3.0  seed 0:  +0.021 +0.28*dx1 -1.66*dx2   weighted R2 0.56
width 3.0  seed 1:  -0.099 +0.11*dx1 -1.97*dx2   weighted R2 0.65
width 3.0  seed 2:  -0.063 +0.42*dx1 -1.57*dx2   weighted R2 0.60
```

With the narrow kernel the three seeds agree on the story: near this point, raising either feature lowers the score, $x_2$ more strongly, and the line copies the model with a fidelity of about 0.9. The slopes still move from seed to seed (the first from −1.18 to −1.39), because only a few of the 200 samples fall close enough to carry weight. They are also smaller than the gradient, −2.50 and −3.64, because LIME reports an average slope over the kernel's neighbourhood, where the boundary already bends. With the wide kernel, far samples dominate the fit, the slope of $x_1$ changes sign, and the fidelity drops to about 0.6. The kernel width decides what "near" means, so report the width and the fidelity, and rerun with other seeds before trusting a slope.

On Nooral's moons, with its own SVM, the same point has a score of −0.096. With width 0.5, 12 of the 200 samples weigh more than one half, and the surrogate is $-0.127 - 2.14\,\Delta x_1 - 3.72\,\Delta x_2$, with a weighted $R^2$ of 0.91.

<NooralReplay input="verify/nooral/lime-moons.json" label="Replay this surrogate in Nooral" />

LIME and SHAP are related. Lundberg and Lee showed that Kernel SHAP is LIME with a particular choice: coalition vectors as the samples, the Shapley kernel as the weight, squared loss and no complexity penalty. That choice is what buys the efficiency property. LIME's own choices give a straight line that is faithful near the point but need not add up to the prediction.

> [!DEEPER] Going deeper
> The `lime` package differs from the plain recipe above in ways that change its numbers. For tabular data it by default cuts each continuous feature into quartiles and explains with yes/no features such as "income is in its top quartile", so its slopes are effects of being in a bin. Its default kernel width is $0.75\sqrt{d}$ for $d$ features, measured on standardised features. And it selects a few features before the final weighted ridge fit, which is the $\Omega(g)$ of the formula. Two runs with different seeds can select different features. When a LIME explanation matters, fix the seed, report the width, and check that the explanation is stable across several seeds.

<Quiz id="q7" />

## Saliency maps for images {#saliency}

For an image classifier the features are pixels, and an explanation can be drawn as a heat map over the image. The simplest, a **saliency map**, shows for each pixel the size of the [gradient](/neural-nets-the-talk-of-the-town#graph) of the class score with respect to that pixel. It is what the LIME recipe of this chapter approaches as the kernel width shrinks to zero: the slope of the best straight line at the point itself. Grad-CAM uses the gradients at the last convolutional layer instead and gives a coarser but steadier map. Both, and the sanity checks they need, are worked out in [the chapter on convolutional networks](/cnns-the-eyes-of-ml#saliency).

> [!NOORAL] Practice in Nooral
> - [LIME-style local surrogates](nooral:lesson/pr-lime) changes the kernel width and watches the line and its fidelity.
> - [A surrogate that does not fit](nooral:exercise/pr-x-lime-width) asks what a low fidelity says about the slopes.
> - [Saliency maps: which pixels move the score](nooral:topic/cnn-saliency) draws the gradient of a digit classifier's score over the image.
> - [Practice and interpretability](nooral:course/pr-course) walks through this part of the course in order.

## Where explanations mislead {#pitfalls}

**The model is not the world.** A feature with a large SHAP value or importance is one the model's output depends on. Whether changing that feature in the world would change the outcome is a causal question, and the data a model is trained on usually cannot answer it. A model of lung disease may rely heavily on visits to a chest clinic, because sick people visit clinics; cancelling the visits would not cure anyone. Causal claims need experiments or causal methods that model how the data were generated.

**Correlated features.** Permutation importance, partial dependence and interventional SHAP all move one feature while holding the others fixed, so with correlated features they evaluate the model on combinations that never occur, and the model's answers there are extrapolations. They also split credit among correlated features in ways that depend on the model's arbitrary choices, as the near-copy program showed. Judge correlated features as a group, and say which question an explanation answers.

**A bad model gives confident explanations.** Explanations describe the model as fitted, mistakes included, so explain a model only after checking that it generalises.

**Explanations vary.** Permutation importance depends on the shuffles, LIME on the samples and the kernel width, and SHAP on the background set, which defines the base value every contribution is measured from. Report spreads, seeds and the background, and look at whether the conclusion survives a change of each.

**Dropping a column does not drop its information.** A model trained without a sensitive attribute such as the applicant's group can still reproduce its effect through correlated columns, such as income when one group earns less on average. Explanations can show that the model leans on such [proxies](/responsible-machine-learning#proxies); whether the result is fair is the subject of [responsible machine learning](/responsible-machine-learning).

<Quiz id="q8" />

**A last exercise.** A model has two features. With the reference row it outputs 4. Setting only feature 1 to the row's value gives 10, setting only feature 2 gives 6, and setting both gives 16. Find both Shapley values and check efficiency.

> [!SOLUTION] Show solution
>
> 1. With two features there are two orders, each with weight one half. In the order 1, 2, feature 1 adds $10 - 4 = 6$ and feature 2 adds $16 - 10 = 6$. In the order 2, 1, feature 2 adds $6 - 4 = 2$ and feature 1 adds $16 - 6 = 10$.
>
> 2. Average each feature's two contributions:
>
>    $$
>    \begin{aligned}
>    \phi_1 &= \tfrac12\,(6 + 10) = 8,\\
>    \phi_2 &= \tfrac12\,(6 + 2) = 4.
>    \end{aligned}
>    $$
>
> 3. Efficiency: $4 + 8 + 4 = 16$, the model's output for the row. The two features interact, because together they add 12 while separately they add 6 and 2; the Shapley values give each feature half of the extra 4.

The next chapter, [neural networks](/neural-nets-the-talk-of-the-town), builds models whose gradients the saliency maps above rely on.
