---
title: "Responsible Machine Learning: Fairness, Shift, Robustness and Privacy"
slug: "responsible-machine-learning"
date: "2026-12-14"
updated: "2026-12-14"
description: "How to measure and reduce the harm a trained model can do: unequal treatment of groups, data that drift after deployment, small input changes that flip answers, training records that leak, poisoned labels, and the documents that keep all of it visible."
tags: [machine-learning, fairness, distribution-shift, drift, adversarial-examples, differential-privacy, membership-inference, model-cards]
series: "Machine Learning with Python"
series_order: 34
teaches: [fairness-metrics-demographic-parity-equalized-odds, fairness-impossibility, proxy-features, bias-mitigation-reweighing-thresholds, distribution-shift-covariate-label-concept, drift-monitoring, adversarial-examples, adversarial-training-and-smoothing, membership-inference, differential-privacy-dp-sgd, data-poisoning-and-cleaning, model-cards-and-documentation]
mentions: [confusion-matrix, precision-recall-f1, specificity-and-fpr, threshold-choice, calibration-reliability-diagram, data-drift, logistic-regression, decision-tree-learning, overfitting-underfitting, knn-classifier, stochastic-gradient-descent, gaussian-distribution, ml-ethics-bias-privacy, hallucination-and-bias, permutation-importance]
prerequisites: [model-evaluation-and-validation, ml-pipelines-leakage-and-imbalance]
merged_from: []
---

A model that scores well on its test set can still do harm once it is used. It may approve loans for one group more readily than for another. The data it meets after deployment may drift away from the data it learned from. A small, deliberate change to an input may flip its answer. It may reveal whose records it was trained on, and if someone tampered with its training data, it learns what that person wanted. This chapter measures each problem on a small classifier and shows the standard defence. Every attack appears only as a way to test and harden your own model.

**Prerequisites:** [the confusion matrix and its rates](/model-evaluation-and-validation#confusion-matrix), [logistic regression](/logistic-regression-and-linear-classifiers), and [pipelines and drift scores](/ml-pipelines-leakage-and-imbalance#drift). Several examples come from Nooral, the series workbench, which runs in the browser and sends nothing anywhere.

## Measuring fairness between groups {#fairness-metrics}

A lender's model approves the applicants it expects to repay. The applicants belong to two groups, A and B, defined by a sensitive attribute such as sex, age band or ethnicity, which law or policy says should not decide the outcome. Whether it treats both groups fairly has several honest answers, each computed from one confusion matrix per group.

The test set holds 108 applicants of group A and 72 of group B. The positive class is "repaid" and the positive decision is "approve". In the usual layout, rows are the truth (defaulted, repaid) and columns the decision (denied, approved):

$$
C_A = \begin{bmatrix} 9 & 13 \\ 4 & 82 \end{bmatrix},
\qquad
C_B = \begin{bmatrix} 8 & 14 \\ 7 & 43 \end{bmatrix}.
$$

In group A, 86 applicants repaid and 82 of them were approved, while 22 defaulted and 13 of those were approved anyway. Group B's 72 applicants split into 50 who repaid and 22 who defaulted. The model is right on 142 of the 180 applicants, 79%.

![Two confusion matrices with rows defaulted and repaid and columns denied and approved. Group A: 9, 13, 4, 82, with selection 95/108 = 0.880, TPR 82/86 = 0.953 and FPR 13/22 = 0.591. Group B: 8, 14, 7, 43, with selection 57/72 = 0.792, TPR 43/50 = 0.860 and FPR 14/22 = 0.636.](figures/fairness.svg)

*Figure 1. One confusion matrix per group. Every fairness measure in this section is read from these eight counts.*

Write $\hat Y$ for the decision, $Y$ for the truth and $G$ for the group. Three families of criteria compare the groups.

- **Demographic parity** (independence) asks for equal **selection rates** $P(\hat Y = 1 \mid G = g)$, whatever the truth. Group A is approved at $95/108 = 0.880$ and group B at $57/72 = 0.792$, so the **parity difference** is $0.088$.
- **Equalised odds** (separation) asks for equal true-positive rates and equal false-positive rates: repayers should be approved equally often in both groups, and so should defaulters. The TPRs are $0.953$ and $0.860$, a gap of $0.093$, and the FPRs are $0.591$ and $0.636$, a gap of $0.045$. The **equalised-odds difference** is the larger gap, $0.093$. **Equal opportunity** is the weaker criterion that asks only for equal TPRs.
- **Predictive parity** (sufficiency) asks that an approval mean the same in both groups, that is, equal precision $P(Y = 1 \mid \hat Y = 1)$. Here it is $82/95 = 0.863$ against $43/57 = 0.754$. For a model that outputs scores, the stronger form is **calibration within groups**: among the applicants given a score of 0.7, 70% repay, in each group separately.

The **disparate-impact ratio** divides the lower selection rate by the higher, $0.792/0.880 = 0.900$. The four-fifths rule of the US employment guidelines of 1978 reads a ratio below 0.8 as evidence of adverse impact, so this model passes that rule while it fails equalised odds by $0.093$. The measures answer different questions, and a report should state which ones it uses. The program computes them all.

```python title="fairness.py"
import numpy as np

# rows: truly defaulted, truly repaid; columns: denied, approved
cm = {"A": np.array([[9, 13], [4, 82]]),
      "B": np.array([[8, 14], [7, 43]])}

r = {}
for g, m in cm.items():
    (tn, fp), (fn, tp) = m
    r[g] = {"base": (fn + tp) / m.sum(), "sel": (fp + tp) / m.sum(),
            "tpr": tp / (tp + fn), "fpr": fp / (fp + tn),
            "ppv": tp / (tp + fp)}
    print(g, m.sum(), "  ".join(f"{k} {v:.3f}" for k, v in r[g].items()))

gap = {k: abs(r["A"][k] - r["B"][k]) for k in r["A"]}
print(f"parity difference            {gap['sel']:.3f}")
print(f"equal-opportunity difference {gap['tpr']:.3f}")
print(f"equalised-odds difference    {max(gap['tpr'], gap['fpr']):.3f}")
print(f"predictive-parity difference {gap['ppv']:.3f}")
print(f"disparate-impact ratio       {r['B']['sel'] / r['A']['sel']:.3f}")
```

```text output-of="fairness.py"
A 108 base 0.796  sel 0.880  tpr 0.953  fpr 0.591  ppv 0.863
B 72 base 0.694  sel 0.792  tpr 0.860  fpr 0.636  ppv 0.754
parity difference            0.088
equal-opportunity difference 0.093
equalised-odds difference    0.093
predictive-parity difference 0.109
disparate-impact ratio       0.900
```

The `base` column is each group's base rate, the share who truly repaid: 0.796 in group A and 0.694 in group B. It plays the central part two sections below.

<NooralReplay input="verify/nooral/fair-metrics.json" label="Replay the two groups in Nooral" />

<Quiz id="q1" />

## Removing the group column {#proxies}

The obvious repair is to delete the group column so that the model cannot use it. This is called fairness through unawareness, and it rarely works, because other features are correlated with the group and carry its signal. In the lender's data, group B has lower incomes on average, and income predicts repayment. Retraining Nooral's model without the group column leaves the parity difference at 0.088 and the equalised-odds difference at 0.093, the same to three decimals. A feature that stands in for a sensitive attribute is a **proxy**. Postcodes, first names and shopping habits are typical proxies, and a flexible model can combine many weak ones into a strong one.

The program in the box makes the point on synthetic data. Group B's incomes are 8 lower on average, and repayment depends only on income and debt. A logistic regression trained with the group column has a parity difference of 0.267, and trained without it, 0.279. Income alone tells the two groups apart with an [AUC](/model-evaluation-and-validation#roc) of 0.699.

<details><summary>Full program: the same gap without the group column</summary>

```python title="proxy.py"
import numpy as np
from sklearn.linear_model import LogisticRegression
from sklearn.metrics import roc_auc_score

rng = np.random.default_rng(0)
n = 4000
g = rng.integers(0, 2, n)                     # group: 0 = A, 1 = B
income = rng.normal(50 - 8 * g, 10)           # group B earns less on average
debt = rng.normal(20, 5, n)
p = 1 / (1 + np.exp(-(0.15 * (income - 45) - 0.1 * (debt - 20))))
y = (rng.random(n) < p).astype(int)           # repaid; no direct effect of group
tr, te = slice(0, 3000), slice(3000, n)

def parity(X):
    a = LogisticRegression().fit(X[tr], y[tr]).predict(X[te])
    return abs(a[g[te] == 0].mean() - a[g[te] == 1].mean())

X = np.column_stack([income, debt, g])
print(f"with the group column:    parity difference {parity(X):.3f}")
print(f"without the group column: parity difference {parity(X[:, :2]):.3f}")
print(f"income alone tells the groups apart with AUC {roc_auc_score(g, -income):.3f}")
```

```text output-of="proxy.py"
with the group column:    parity difference 0.267
without the group column: parity difference 0.279
income alone tells the groups apart with AUC 0.699
```

</details>

Deleting the column also deletes the means of measuring the problem, since none of the rates above can be computed without group labels. Audits therefore keep the sensitive attribute for evaluation even when the model does not see it. A quick proxy test trains a classifier to predict the group from the other features. An AUC well above 0.5 says the group can be recovered, and [permutation importance](/explaining-models#permutation) on that classifier shows which features carry it.

## Why no model satisfies every criterion {#impossibility}

When the groups' base rates differ, the criteria pull against each other. The simplest case is a perfect lender that approves exactly the applicants who will repay. Its TPRs are 1 and its FPRs are 0 in both groups, so equalised odds holds exactly. Its selection rates, however, equal the base rates, $0.796$ and $0.694$, so its parity difference is $0.102$. The only way to reach parity from there is to deny some repayers in group A or approve some defaulters in group B.

Separation and sufficiency conflict as well. Let $p$ be a group's base rate and $n$ its size. The approved repayers number $\text{TP} = \text{TPR} \cdot pn$. Precision says $\text{TP} = \text{PPV} \cdot (\text{TP} + \text{FP})$, so $\text{FP} = \text{TP}\,(1 - \text{PPV})/\text{PPV}$. Dividing by the $(1-p)n$ defaulters gives an identity that holds in every group:

$$
\text{FPR} = \frac{p}{1-p} \cdot \frac{1 - \text{PPV}}{\text{PPV}} \cdot \text{TPR}.
$$

For group A, $p = 86/108$, $\text{PPV} = 82/95$ and $\text{TPR} = 82/86$, and the right side is

$$
\frac{86}{22} \cdot \frac{13}{82} \cdot \frac{82}{86} = \frac{13}{22},
$$

exactly the FPR in the table. Now suppose group B had the same precision and TPR as group A. Its base rate of $50/72$ changes the first factor from $86/22$ to $50/22$, so the identity forces

$$
\text{FPR}_B = \frac{50}{22} \cdot \frac{13}{82} \cdot \frac{82}{86} = 0.344
$$

against group A's $0.591$. With different base rates, equal precision below 1 and equal TPR force unequal FPRs, so predictive parity and equalised odds cannot both hold unless the classifier makes no false positives, as a perfect one does. Chouldechova (2017) derived this identity. Kleinberg, Mullainathan and Raghavan (2016) proved the matching result for scores: calibration within groups and balance for both classes (equal average scores for the repayers of both groups, and for the defaulters) hold together only when the base rates are equal or prediction is perfect.

The conflict is in the arithmetic, so no better algorithm removes it. Choosing a criterion is a decision about which errors matter for whom. A lender worried about refusing creditworthy applicants looks at TPRs; a court worried about people wrongly labelled high-risk looks at FPRs. The people responsible for the decision should make that choice with those affected, and the model card (last section) should record it.

<Quiz id="q2" />

## Reweighing and per-group thresholds {#mitigation}

Mitigations act at three points: **pre-processing** changes the training data, **in-processing** adds a fairness penalty or constraint to the training objective, and **post-processing** changes a trained model's decisions.

**Reweighing** (Kamiran and Calders, 2012) is the classic pre-processing method. Each training row in the cell (group $g$, label $y$) gets the weight

$$
w(g, y) = \frac{P(G = g)\,P(Y = y)}{P(G = g,\ Y = y)},
$$

which is exactly the weight that makes group and label independent in the weighted data. A cell rarer than independence predicts is weighted up. On the 180 applicants of the table, $P(A) = 108/180 = 0.6$, 136 repaid and 44 defaulted, so

$$
\begin{aligned}
w(A, \text{repaid}) &= 0.6 \cdot 136/86 = 0.949,\\
w(A, \text{defaulted}) &= 0.6 \cdot 44/22 = 1.2,\\
w(B, \text{repaid}) &= 0.4 \cdot 136/50 = 1.088,\\
w(B, \text{defaulted}) &= 0.4 \cdot 44/22 = 0.8.
\end{aligned}
$$

As a check, group A's weighted repayers come to $86 \times 0.949 = 81.6$ of its weighted 108, a share of $0.756 = 136/180$, which is the overall repayment share, and group B's weighted share is the same. Any scikit-learn estimator takes these weights through the `sample_weight` argument of `fit`.

**Per-group thresholds** (Hardt, Price and Srebro, 2016) are the classic post-processing method. The model's scores stay as they are, but each group gets its own cut-off, chosen on validation data so that the TPRs match (equal opportunity), or so that the selection rates match (parity). Matching TPR and FPR together generally needs a randomised choice between two cut-offs for one group. The method uses the group at decision time, which some laws forbid for some decisions, so the legal setting decides which tools are available.

Every mitigation trades something: closing the parity gap usually costs some accuracy or widens the equalised-odds gap.

> [!NOORAL] Practice in Nooral
> - [Narrowing the gaps: reweighing and per-group cut-offs](nooral:topic/fair-mitigate) applies both mitigations to the lender's model; compare the gaps each one closes.
> - [Blind is not fair, and not every measure can hold](nooral:lesson/rb-fair-limits) walks through proxies and the impossibility result.
> - [Reweighing by hand](nooral:exercise/rb-x-reweigh) asks for the four weights of a table and checks them.
> - [Fair alarms on small loans](nooral:challenge/rb-ch-fair-loans) asks for a model that meets an F1 target on small loans.

<Quiz id="q3" />

## Distribution shift: covariate, label and concept {#shift}

Training assumes that deployment data come from the same joint distribution $p(x, y)$ as the training data. When they do not, the test score stops predicting how the model performs. Splitting the joint distribution in its two ways, $p(x)\,p(y \mid x)$ and $p(y)\,p(x \mid y)$, names three kinds of shift.

- **Covariate shift**: $p(x)$ changes and $p(y \mid x)$ stays. Applicants arrive from a new region, so the inputs move into territory the model rarely saw, while the rule linking inputs to repayment is the same.
- **Label shift**, or prior shift: $p(y)$ changes and $p(x \mid y)$ stays. In flu season the share of flu patients rises, but a flu patient's symptoms look as they always did.
- **Concept shift**, or concept drift: $p(y \mid x)$ changes. Fraudsters change tactics, so the same transaction now means something else.

![Three panels. Covariate shift: the training inputs and the later inputs lie on different sides of an unchanged boundary. Label shift: the share of spam grows from a small part of the mail to half. Concept shift: the inputs overlap, but the boundary has turned.](figures/shift.svg)

*Figure 2. The three kinds of shift. Each changes a different factor of the joint distribution of inputs and labels.*

Nooral's shift experiment trains a logistic regression on 400 points whose $x_1$ averages −1.28, where the true boundary, a wave, is nearly flat; the model gets 97.5% of them right. Moving the test inputs to an average $x_1$ of 0.24, onto the crest of the wave, lowers test accuracy from 96% to 78%. Across shift amounts from none to full, the worst drop in accuracy is 28.5 points for covariate shift, 3.5 points for label shift and 51 points for concept shift. Label shift did the least harm here because each class still looks the same, and only the threshold sits in the wrong place.

<NooralReplay input="verify/nooral/shift-kinds.json" label="Replay the covariate shift in Nooral" />

Covariate shift has a remedy when the new inputs overlap the old ones. The expected loss on the new distribution can be written as an expectation over the training distribution,

$$
E_{\text{new}}[\ell] = E_{\text{train}}\!\left[\frac{p_{\text{new}}(x)}{p_{\text{train}}(x)}\,\ell\right],
$$

so training rows weighted by the density ratio estimate the new loss. This is **importance weighting** (Shimodaira, 2000). The ratio needs no new labels: a **domain classifier** trained to tell training inputs (label 0) from new inputs (label 1), with equal numbers of each, gives $p_{\text{new}}(x)/p_{\text{train}}(x) = q(x)/(1 - q(x))$ by [Bayes' rule](/probability-and-statistics-for-ml#bayes), where $q(x)$ is its probability for "new".

```python title="shift.py"
import numpy as np
from sklearn.linear_model import LogisticRegression

rng = np.random.default_rng(0)
def sample(n, mean):                          # the same rule, inputs centred at mean
    X = np.column_stack([rng.normal(mean, 1, n), rng.normal(0, 1.5, n)])
    y = (X[:, 1] > np.abs(X[:, 0]) - 1).astype(int)
    return X, y

X_tr, y_tr = sample(2000, -1.0)               # training inputs sit on the left
X_old, y_old = sample(2000, -1.0)             # later inputs like the training ones
X_new, y_new = sample(2000, 1.0)              # later inputs that moved right

model = LogisticRegression().fit(X_tr, y_tr)
print(f"accuracy, inputs as in training: {model.score(X_old, y_old):.3f}")
print(f"accuracy, inputs shifted:        {model.score(X_new, y_new):.3f}")

# a domain classifier tells training inputs (0) from new inputs (1)
D, d = np.vstack([X_tr, X_new]), np.r_[np.zeros(2000), np.ones(2000)]
q = LogisticRegression().fit(D, d).predict_proba(X_tr)
w = q[:, 1] / q[:, 0]                         # estimated p_new(x) / p_train(x)
fixed = LogisticRegression().fit(X_tr, y_tr, sample_weight=w)
print(f"accuracy, shifted, reweighted:   {fixed.score(X_new, y_new):.3f}")
```

```text output-of="shift.py"
accuracy, inputs as in training: 0.939
accuracy, inputs shifted:        0.657
accuracy, shifted, reweighted:   0.914
```

The true rule is $x_2 > |x_1| - 1$, a V shape. The training inputs sit mostly on its left arm, where a straight line fits well, and on the right arm the same line is right only 65.7% of the time. Weighting lets the few right-side training points count for more, and accuracy on the shifted inputs comes back to 91.4% without a single new label. The method fails when the new inputs fall where there was no training data at all, since the ratio of something to nothing cannot be estimated. Then the only cure is new labelled data.

For label shift, if the new class shares $\pi'(y)$ are known or estimated, the posterior can be corrected directly (Saerens, Latinne and Decaestecker, 2002):

$$
p'(y \mid x) \propto p(y \mid x)\,\frac{\pi'(y)}{\pi(y)}.
$$

A spam filter trained when 20% of mail was spam gives an email a spam probability of 0.6. If spam is now 50% of mail, the odds $0.6/0.4 = 1.5$ are multiplied by $(0.5/0.2)/(0.5/0.8) = 4$, which gives odds of 6 and a corrected probability of $6/7 = 0.857$.

<Quiz id="q4" />

## Monitoring a deployed model {#drift-monitoring}

Labels often arrive late, since whether a loan is repaid takes months to learn, so monitoring watches what is available at once: the inputs and the model's outputs. The [population stability index](/ml-pipelines-leakage-and-imbalance#drift) compares a feature's bin shares in a recent batch with those at training time, and the usual rule of thumb reads a PSI below 0.1 as stable and above 0.25 as a large shift. The Kolmogorov-Smirnov (KS) statistic comes with a test and a p-value. A domain classifier, as in the previous section, watches all features at once, and an AUC near 0.5 means the batches look alike.

The program in the box moves the mean of a standard normal feature and scores batches of 1000 values against 5000 training values. A mean moved by 0.1 standard deviations gives a PSI of 0.019, far below any alarm, yet the KS p-value is 0.0006. With large batches a test detects differences too small to matter, so monitors set thresholds on effect sizes such as the PSI or the KS statistic itself and treat a p-value alone with care. A move of 0.5 gives a PSI of 0.331, and a move of 1 gives 0.984.

<details><summary>Full program: PSI and the KS test on a drifting feature</summary>

```python title="drift.py"
import numpy as np
from scipy.stats import ks_2samp

rng = np.random.default_rng(0)
ref = rng.normal(0, 1, 5000)                      # a feature at training time
edges = np.quantile(ref, np.linspace(0, 1, 11))   # ten bins of equal share
edges[0], edges[-1] = -np.inf, np.inf

def psi(ref, now):
    a = np.histogram(ref, edges)[0] / len(ref)
    b = np.histogram(now, edges)[0] / len(now)
    b = np.clip(b, 1e-4, None)                    # an empty bin would give log 0
    return np.sum((b - a) * np.log(b / a))

for shift in [0.0, 0.1, 0.25, 0.5, 1.0]:
    now = rng.normal(shift, 1, 1000)              # a later batch, mean moved
    ks = ks_2samp(ref, now)
    print(f"mean moved {shift:.2f}: PSI {psi(ref, now):.3f}, "
          f"KS {ks.statistic:.3f}, p-value {ks.pvalue:.2g}")
```

```text output-of="drift.py"
mean moved 0.00: PSI 0.010, KS 0.031, p-value 0.38
mean moved 0.10: PSI 0.019, KS 0.070, p-value 0.0006
mean moved 0.25: PSI 0.072, KS 0.113, p-value 1.1e-09
mean moved 0.50: PSI 0.331, KS 0.231, p-value 2.4e-39
mean moved 1.00: PSI 0.984, KS 0.401, p-value 9.8e-121
```

</details>

Under pure concept shift the inputs keep their distribution, so every drift score stays quiet while accuracy falls, and only the outcomes reveal the change. A complete monitor therefore tracks four things: drift in each input feature; the distribution of the model's scores and its approval rate; performance on labels as they arrive, including [calibration](/model-evaluation-and-validation#calibration) and the per-group rates of the first section; and data quality, such as missing values and categories never seen in training. An alarm starts an investigation, and retraining on recent labelled data, once those labels are checked, is the usual fix.

> [!NOORAL] Practice in Nooral
> - [Watching a deployed model for drift](nooral:topic/shift-monitor) scores eight batches with the PSI; choose "the rule drifts" and watch accuracy fall with no alarm.
> - [Three kinds of distribution shift](nooral:lesson/rb-shift-kinds) compares the three kinds on the same data.
> - [Spot the shift in a summary](nooral:exercise/rb-x-shift-spot) gives feature means for a new month and asks which ones moved.
> - [Write the drift score](nooral:exercise/rb-x-code-psi) asks for a PSI function and tests it.

## Adversarial examples {#adversarial}

An **adversarial example** is an input changed slightly, often imperceptibly, so that the model's answer changes (Szegedy et al., 2014). It matters wherever someone gains from a wrong answer, such as spam written to slip past a filter. The size of a change is measured by a norm, most often the $L_\infty$ norm, under which every feature may move by at most $\varepsilon$.

**The linear case, exactly.** A linear classifier with score $s(x) = w^\top x + b$ says class 1 when $s > 0$. A change $\delta$ changes the score by $w^\top \delta$, and under $\|\delta\|_\infty \le \varepsilon$ the largest possible change is

$$
\max_{\|\delta\|_\infty \le \varepsilon} w^\top \delta
= \varepsilon \sum_j |w_j| = \varepsilon\,\|w\|_1,
$$

reached at $\delta = \varepsilon\,\text{sign}(w)$: every feature moves the full $\varepsilon$ in the direction its weight favours. The smallest step that flips the answer at $x$ is therefore

$$
\varepsilon^* = \frac{|s(x)|}{\|w\|_1}.
$$

With $w = (2, -1)$, $b = -0.5$ and $x = (1, 0.5)$, the score is $s = 2 - 0.5 - 0.5 = 1$ and $\|w\|_1 = 3$, so a change of $1/3 \approx 0.333$ in each coordinate, to $(0.667, 0.833)$, reaches the boundary. The straight-line distance to the boundary, $|s|/\|w\|_2 = 1/\sqrt{5} = 0.447$, is longer, because the $L_\infty$ step moves both coordinates at once.

![Axes x1 and x2 with the boundary 2 x1 minus x2 minus 0.5 = 0. The point x = (1, 0.5) has score s = 1. A square of half-width 0.333 around it touches the boundary at its corner (0.667, 0.833), which a step of 0.333 in each coordinate reaches; a shorter step of length 0.447 meets the boundary at a right angle.](figures/adversarial.svg)

*Figure 3. The smallest flipping step for a linear model. The square holds every point within $\varepsilon$ in each coordinate, and the corner in the direction of $-\text{sign}(w)$ reaches the boundary first.*

The formula explains why models with many features are easy to fool (Goodfellow, Shlens and Szegedy, 2015). The norm $\|w\|_1$ adds up one term per feature, so it grows with the number of features, while a typical score does not. Many tiny changes, each aligned with its weight, add up to a large change in the score.

```python title="adversarial.py"
import numpy as np
from sklearn.datasets import load_breast_cancer
from sklearn.linear_model import LogisticRegression
from sklearn.model_selection import train_test_split
from sklearn.preprocessing import StandardScaler

X, y = load_breast_cancer(return_X_y=True)
X_tr, X_te, y_tr, y_te = train_test_split(X, y, test_size=0.3, stratify=y, random_state=0)
sc = StandardScaler().fit(X_tr)
X_tr, X_te = sc.transform(X_tr), sc.transform(X_te)   # every feature has sd 1
m = LogisticRegression(max_iter=1000).fit(X_tr, y_tr)
w = m.coef_[0]
s = m.decision_function(X_te)                 # the score w.x + b of each test point
eps = np.abs(s) / np.abs(w).sum()             # smallest step per feature that flips it
print(f"test accuracy {m.score(X_te, y_te):.3f}, sum of |w| {np.abs(w).sum():.2f}")
print(f"smallest flipping step: median {np.median(eps):.3f}, largest {eps.max():.3f}")

i = int(np.argmax(np.abs(s)))                 # the point the model is surest about
x_adv = X_te[i] - 1.001 * eps[i] * np.sign(s[i]) * np.sign(w)
p0, p1 = m.predict_proba(X_te[[i]])[0, 1], m.predict_proba(x_adv[None])[0, 1]
print(f"surest point: score {s[i]:.2f}, step {eps[i]:.3f}, "
      f"P(benign) {p0:.4f} -> {p1:.4f}")
```

```text output-of="adversarial.py"
test accuracy 0.959, sum of |w| 16.66
smallest flipping step: median 0.409, largest 1.705
surest point: score -28.40, step 1.705, P(benign) 0.0000 -> 0.5071
```

The tumour classifier uses 30 standardised features and is right on 95.9% of the test tumours. Its $\|w\|_1$ is 16.66, so the median test tumour flips when every feature moves by 0.409 standard deviations, and even the tumour it is surest about, with a score of −28.40, flips at 1.705.

For a nonlinear model the gradient gives the same local picture. The **fast gradient sign method** (FGSM), from the same paper, takes one step $x' = x + \varepsilon\,\text{sign}(\nabla_x L(x, y))$, using the gradient of the loss with respect to the input this time. In Nooral, a small network on two moons is right on 99.5% of its test points. At the test point closest to its boundary, $(1.10, -0.01)$, it says class 0 with probability 0.816. The input gradient is $(2.020, -2.236)$, of length 3.014, so FGSM with $\varepsilon = 0.15$ moves the point to $(1.25, -0.16)$, where the network says class 1 with probability 0.889. The smallest step along that direction that flips the answer is 0.063, while the data span 3.39 along $x_1$.

<NooralReplay input="verify/nooral/robust-brittle.json" label="Replay the nudge in Nooral" />

<Quiz id="q5" />

## Adversarial training and randomised smoothing {#defences}

**Adversarial training** (Madry et al., 2018) trains on the worst case near each training point:

$$
\min_\theta\ \frac{1}{n}\sum_{i=1}^{n}\ \max_{\|\delta_i\|_\infty \le \varepsilon} L\big(f_\theta(x_i + \delta_i),\, y_i\big).
$$

The inner maximum is found approximately by a few signed gradient steps, each projected back into the $\varepsilon$-box (projected gradient descent), and the outer minimum by ordinary [stochastic gradient descent](/gradient-descent-and-optimizers#sgd) on the perturbed points. Batches often mix clean and perturbed copies. The boundary moves away from the training points, so accuracy under attack at that $\varepsilon$ rises and clean accuracy usually falls a little.

**Randomised smoothing** (Cohen, Rosenfeld and Kolter, 2019) wraps any classifier $f$ in a vote. The smoothed classifier returns the class that $f$ gives most often for $x + \xi$, where $\xi$ is Gaussian noise with standard deviation $\sigma$ in every coordinate. If the top class wins the vote with probability $p_A > 1/2$, the smoothed answer provably stays the same for every change of $L_2$ length below

$$
R = \sigma\,\Phi^{-1}(p_A),
$$

where $\Phi^{-1}$ is the inverse of the standard normal distribution function. With $\sigma = 0.3$ and $p_A = 0.9$, $R = 0.3 \times 1.2816 = 0.384$. In practice $p_A$ is estimated from samples with a confidence bound, so the guarantee holds with high probability. A larger $\sigma$ gives larger radii and a blurrier, less accurate classifier.

Both defences buy steadier answers with some clean accuracy, and neither covers changes beyond its $\varepsilon$ or radius. A defence must be tested against an attacker who knows it. Defences that merely hide or flatten the gradient, known as gradient masking, look strong against FGSM and fail against attacks that do not use the gradient.

> [!NOORAL] Practice in Nooral
> - [Hardening a model: adversarial training and smoothing](nooral:topic/robust-defend) trains both defences on the moons and compares clean and nudged accuracy.
> - [Why a small nudge can flip the answer](nooral:lesson/rb-brittle) builds the gradient-sign step one move at a time.
> - [How far from the boundary?](nooral:exercise/rb-x-margin) asks for the smallest flipping step of a linear classifier.

## Membership inference {#membership}

A **membership inference** attack (Shokri et al., 2017) guesses from a model's output whether a given record was in its training set. The simplest version thresholds the model's confidence in the record's true label and calls the record a member if the confidence is at least $t$. Its success is measured by the **membership advantage** (Yeom et al., 2018), the attack's true-positive rate on members minus its false-positive rate on non-members. An advantage of 0 means the output reveals nothing about membership, and 1 means it reveals everything.

Memorisation is the source of the leak. A fully grown decision tree puts every training row in a pure leaf, so its confidence in a member's true label is 1. With $t = 1$ the attack flags every member, and among non-members it flags those that land, correctly, in a pure leaf, which is about the share of new rows the tree gets right. The advantage is then close to the gap between training and test accuracy, which is why Yeom et al. describe [overfitting](/bias-variance-and-regularization#overfitting) as sufficient for membership inference.

The program in the box measures the best threshold's advantage for three models on 1000 synthetic rows with 20% noisy labels, 500 of them members and 500 not. The fully grown tree is right on all its members and on 76.2% of the others, an advantage of 0.238. A tree of depth 4 reaches 0.072 and logistic regression 0.028, and both are more accurate on new rows, at 85.2% and 85.8%.

<details><summary>Full program: the advantage of a confidence threshold</summary>

```python title="membership.py"
import numpy as np
from sklearn.datasets import make_classification
from sklearn.linear_model import LogisticRegression
from sklearn.tree import DecisionTreeClassifier

X, y = make_classification(n_samples=1000, n_features=10, flip_y=0.2, random_state=0)
X_in, y_in, X_out, y_out = X[:500], y[:500], X[500:], y[500:]   # members, non-members
rows = np.arange(500)

def attack(model):
    model.fit(X_in, y_in)
    c_in = model.predict_proba(X_in)[rows, y_in]     # confidence in the true label
    c_out = model.predict_proba(X_out)[rows, y_out]
    adv = max((c_in >= t).mean() - (c_out >= t).mean() for t in np.r_[c_in, c_out])
    return model.score(X_in, y_in), model.score(X_out, y_out), adv

for name, model in [("full tree", DecisionTreeClassifier(random_state=0)),
                    ("depth-4 tree", DecisionTreeClassifier(max_depth=4, random_state=0)),
                    ("logistic", LogisticRegression())]:
    tr, te, adv = attack(model)
    print(f"{name:12s} train {tr:.3f}  test {te:.3f}  advantage {adv:.3f}")
```

```text output-of="membership.py"
full tree    train 1.000  test 0.762  advantage 0.238
depth-4 tree train 0.882  test 0.852  advantage 0.072
logistic     train 0.844  test 0.858  advantage 0.028
```

</details>

Anything that limits memorisation helps: [regularisation](/bias-variance-and-regularization#ridge), early stopping, shallower trees and larger leaves. Returning only labels instead of probabilities makes the attack harder, though attacks that use labels alone exist. Differential privacy, the next section, bounds the advantage for every attacker at once. Large language models can memorise and repeat rare training text, a risk [the language-model chapter's](/language-models-and-tokenization#tiny-gpt) tiny GPT already shows.

<Quiz id="q6" />

## Differential privacy and DP-SGD {#differential-privacy}

Differential privacy turns "the output depends little on any one person" into a definition (Dwork, McSherry, Nissim and Smith, 2006); the slack $\delta$ below was added by Dwork, Kenthapadi, McSherry, Mironov and Naor the same year. Two datasets are **neighbours** if one is the other with one person's record added or removed. A randomised algorithm $M$ is $(\varepsilon, \delta)$-**differentially private** if for all neighbours $D$ and $D'$ and every set $S$ of outputs,

$$
P(M(D) \in S) \le e^{\varepsilon}\,P(M(D') \in S) + \delta.
$$

Whatever an observer computes from the output changes by at most a factor $e^\varepsilon$, plus the small slack $\delta$, whether or not any one person took part. A smaller $\varepsilon$ means stronger privacy, and $\delta$ should be much smaller than $1/n$. Learning about the population is still allowed. If the data show that smokers get lung cancer more often, a private model reveals that too, and so says something about every smoker; what it limits is what the output reveals about whether one particular person was in the data.

**The Laplace mechanism.** A count, such as the number of patients with a condition, changes by at most 1 when one person is added or removed; this bound is its **sensitivity** $\Delta$. Releasing the count plus noise from a Laplace distribution of scale $b = \Delta/\varepsilon$ is $\varepsilon$-differentially private, because the noise density $e^{-|z|/b}/(2b)$ changes by at most a factor $e^{\Delta/b} = e^\varepsilon$ when its centre moves by $\Delta$. With $\varepsilon = 0.5$ the scale is 2, the noise has a standard deviation of $\sqrt{2}\,b = 2.83$, and at any output the two neighbours' densities differ by at most a factor $e^{0.5} = 1.65$.

**DP-SGD** (Abadi et al., 2016) makes gradient descent private with two changes at every step.

1. Clip each example's gradient to length at most $C$: $\bar g_i = g_i \min(1, C/\|g_i\|)$. Now no single person can move the sum by more than $C$, which is the sum's sensitivity.
2. Add Gaussian noise with standard deviation $\sigma C$ to every coordinate of the sum, then divide by the batch size $B$: $\tilde g = \big(\sum_i \bar g_i + \text{noise}\big)/B$.

The noise multiplier $\sigma$ sets the privacy cost of one step. Over many steps the costs add up, and a **privacy accountant**, such as the moments accountant of the same paper, bounds the total $\varepsilon$ of the whole training run, using the fact that each batch is a random sample of the data.

![Left: four gradient arrows from one point and a circle of radius C. The two short arrows are unchanged and the two long ones are cut at the circle. Right: the clipped gradients are added, Gaussian noise with standard deviation sigma times C is added, and the sum is divided by the batch size.](figures/dpsgd.svg)

*Figure 4. One DP-SGD step. Clipping bounds what any one person can contribute, and the noise hides whether that person was in the batch.*

```python title="dpsgd.py"
import numpy as np

rng = np.random.default_rng(0)
X = rng.normal(0, 1, (8, 3))                  # a batch of 8 people, 3 features
y = (X[:, 0] > 0).astype(float)
X[7] *= 6                                     # person 7 is unusual
w = np.zeros(3)                               # logistic model, current weights
C, sigma = 1.0, 1.0                           # clip length, noise multiplier

G = (1 / (1 + np.exp(-X @ w)) - y)[:, None] * X     # one gradient per person
norms = np.linalg.norm(G, axis=1)
G_clip = G * np.minimum(1, C / norms)[:, None]      # long ones scaled down to C
noisy = G_clip.sum(axis=0) + rng.normal(0, sigma * C, 3)

print("lengths before clipping:", np.round(norms, 2))
print("lengths after clipping: ", np.round(np.linalg.norm(G_clip, axis=1), 2))
print("plain mean gradient:    ", np.round(G.mean(axis=0), 3))
print("DP-SGD gradient:        ", np.round(noisy / len(X), 3))
print(f"person 7 moves the plain sum by {norms[7]:.2f}, the clipped sum by "
      f"{np.linalg.norm(G_clip[7]):.2f}")
```

```text output-of="dpsgd.py"
lengths before clipping: [0.33 0.33 0.88 0.71 1.32 0.48 0.56 4.68]
lengths after clipping:  [0.33 0.33 0.88 0.71 1.   0.48 0.56 1.  ]
plain mean gradient:     [-0.904  0.08  -0.237]
DP-SGD gradient:         [-0.353 -0.101 -0.208]
person 7 moves the plain sum by 4.68, the clipped sum by 1.00
```

Person 7's gradient, of length 4.68, dominates the plain mean. Clipping cuts it to 1, the bound every person has, and the noise changes every component of the step, which is the price of privacy. Per-example gradients also make DP-SGD slower than ordinary SGD, which needs only the batch sum.

In Nooral, DP-SGD trains a logistic model on the loans data with batches of 16 applicants, whose gradients have lengths from 0.86 to 2.04; with $C = 1$, 14 of them are clipped. With $\sigma = 1$ one run reaches 82% after 79 steps, at an estimated $\varepsilon \approx 3.48$ for $\delta = 10^{-5}$. One run is noisy evidence, so Nooral also averages three runs per noise level: with no noise, and no privacy, the model reaches 81%, about what $\sigma = 1$ gave, so this much privacy costs almost no accuracy; at $\sigma = 8$, where the estimate is $\varepsilon \approx 0.41$, it falls to 69%. These $\varepsilon$ values are rough teaching estimates; real systems use a tested accountant library.

<NooralReplay input="verify/nooral/dp-sgd.json" label="Replay one private training step in Nooral" />

> [!NOORAL] Practice in Nooral
> - [What a model leaks about its training rows](nooral:topic/membership-inference) compares the membership advantage of five models on the loans data.
> - [The privacy-accuracy trade-off](nooral:lesson/rb-dp-tradeoff) reads the curve of accuracy against $\varepsilon$ and picks a setting.
> - [Differential privacy in training: clip, then add noise](nooral:lesson/rb-dp) explains each step of DP-SGD.

<Quiz id="q7" />

<Quiz id="q8" />

## Poisoned labels and cleaning {#poisoning}

In **data poisoning**, someone who can contribute training data, through user reports, crowd-sourced labels or scraped web pages, adds or alters rows so that the model learns the wrong lesson. Label flipping changes the labels in one region. A **backdoor** plants a trigger pattern labelled with a chosen class, so the model behaves normally until the trigger appears. Honest label noise from tired annotators acts like a weaker form of the same thing.

The program in the box flips 40 labels, 10% of 400 training rows, all of them class 0 points in the upper half of the plane, to class 1. A logistic regression's test accuracy falls from 95.5% to 84.5%. A simple cleaning step asks each training row's 7 nearest neighbours, the row itself included, whether its label fits, and sets aside the rows whose label a majority disagrees with: 50 rows, 24 of them flipped. Retrained on the remaining rows, the model reaches 90.5%. The vote also removed 26 honest rows near the class boundary, so cleaning has a cost of its own.

<details><summary>Full program: flipped labels and a neighbour vote</summary>

```python title="poison.py"
import numpy as np
from sklearn.datasets import make_blobs
from sklearn.linear_model import LogisticRegression
from sklearn.neighbors import KNeighborsClassifier

X, y = make_blobs(n_samples=600, centers=[[-1.5, 0], [1.5, 0]], random_state=0)
X_tr, y_tr, X_te, y_te = X[:400], y[:400], X[400:], y[400:]
rng = np.random.default_rng(0)
pool = np.flatnonzero((y_tr == 0) & (X_tr[:, 1] > 0))    # class 0, upper half
flip = rng.choice(pool, 40, replace=False)               # 10% of the training rows
y_bad = y_tr.copy()
y_bad[flip] = 1

for name, labels in [("clean", y_tr), ("poisoned", y_bad)]:
    acc = LogisticRegression().fit(X_tr, labels).score(X_te, y_te)
    print(f"{name:8s} labels: test accuracy {acc:.3f}")

knn = KNeighborsClassifier(n_neighbors=7).fit(X_tr, y_bad)
agree = knn.predict_proba(X_tr)[np.arange(400), y_bad]   # neighbours (self included) agreeing
keep = agree > 0.5
caught = np.isin(np.flatnonzero(~keep), flip).sum()
acc = LogisticRegression().fit(X_tr[keep], y_bad[keep]).score(X_te, y_te)
print(f"set aside {(~keep).sum()} rows, {caught} of them flipped: test accuracy {acc:.3f}")
```

```text output-of="poison.py"
clean    labels: test accuracy 0.955
poisoned labels: test accuracy 0.845
set aside 50 rows, 24 of them flipped: test accuracy 0.905
```

</details>

Provenance records where each row came from and who can change it. Cross-validated disagreement flags rows whose out-of-fold prediction confidently contradicts the label. Losses that cap the influence of any single row limit the damage, and a small, carefully labelled test set that nobody else can touch catches a drop in accuracy. [Explaining models](/explaining-models#global-local) helps here too, since a feature with surprising importance can reveal a backdoor or a leak. Poisoning is one case of a wider security question, how an attacker reaches a system through the inputs it trusts, which [the security chapter](/the-security-problem-and-program-threats) treats for programs.

## Model cards and datasheets {#documentation}

The measurements above help only if they are written down where the people who deploy and audit the model will read them. Two short documents have become standard.

A **model card** (Mitchell et al., 2019) travels with a trained model. Its sections cover the model's details (type, version, date and owner); its intended uses and the uses it is not suited for; the factors evaluated, such as groups, conditions and instruments; the metrics and the decision threshold; the evaluation data and the training data; quantitative results broken down by group as well as overall; ethical considerations; and caveats and recommendations.

A **datasheet for a dataset** (Gebru et al., 2021) records why the dataset was created, what it contains and what it leaves out, how it was collected and labelled, what preprocessing was done, how it may be used and shared, and who maintains it. A datasheet is where a reader would learn that a loans dataset holds few applicants over 60, or that its labels came from past decisions that were themselves biased.

With the monitoring plan and the version record of [the pipeline](/ml-pipelines-leakage-and-imbalance#drift), they let someone else check a model's claims later.

**Exercise.** Write the quantitative part of a model card for the lender's model of the first section: what to report, for which groups, and which caveats follow from this chapter.

> [!SOLUTION] Show solution
>
> 1. Overall results: accuracy 79% on 180 test applicants, with the confusion matrix and the decision threshold.
> 2. Results per group: group A (108 applicants, base rate 0.796) and group B (72 applicants, base rate 0.694), each with selection rate, TPR, FPR and precision: 0.880, 0.953, 0.591, 0.863 for A and 0.792, 0.860, 0.636, 0.754 for B.
> 3. Fairness summary: parity difference 0.088, equalised-odds difference 0.093, disparate-impact ratio 0.900, and a sentence saying which criterion the lender chose and why.
> 4. Caveats: removing the group column does not change these gaps, because income carries the group's signal; with different base rates, equalised odds and predictive parity cannot both hold for a model that approves some defaulters; the test set is small, so each group's rates are uncertain by several points; performance after deployment depends on monitoring for drift, with labels arriving months late.

The [practice workbook](/ml-practice-workbook) that closes the series has graded problems on fairness, shift, robustness and privacy next to those of every earlier chapter.
