---
title: "Boosting: AdaBoost, Gradient Boosting and Modern Tree Ensembles"
slug: "boosting-adaboost-and-gradient-boosting"
date: "2026-12-14"
updated: "2026-12-14"
description: "Boosting builds an ensemble one small model at a time, each aimed at what the earlier ones got wrong. This chapter derives AdaBoost and gradient boosting, shows how the learning rate, subsampling and early stopping control them, and covers histogram boosting, XGBoost, LightGBM, CatBoost, voting and stacking."
tags: [machine-learning, ensembles, boosting, adaboost, gradient-boosting, xgboost, stacking, scikit-learn]
series: "Machine Learning with Python"
series_order: 19
teaches: [boosting-idea, weak-learners, adaboost-algorithm, adaboost-exponential-loss, gradient-boosting, functional-gradient-descent, residual-fitting, shrinkage-learning-rate, subsampling-stochastic-gb, histogram-gradient-boosting, xgboost-lightgbm-catboost-overview, early-stopping-boosting, stacking-and-voting]
mentions: [decision-tree-learning, regression-trees, bagging-variance-reduction, random-forest, bootstrap-sampling, gradient-descent-update, log-loss-cross-entropy, sigmoid-function, kfold-cross-validation, bias-variance-decomposition, early-stopping-as-regularization, sklearn-pipelines]
prerequisites: [from-branches-to-forests-decision-trees-and-random-forests-in-python, gradient-descent-and-optimizers, model-evaluation-and-validation]
merged_from: []
---

A random forest grows many deep trees independently and averages them, which cancels much of the noise each tree has memorised. Boosting combines trees the other way round. It trains small, weak models one after another, and each new model concentrates on what the ensemble built so far still gets wrong. AdaBoost does this by reweighting the training rows; gradient boosting does it by fitting each new tree to the residuals. Gradient-boosted trees, in scikit-learn or in XGBoost, LightGBM and CatBoost, are among the strongest models for tabular data, and their behaviour is a favourite interview topic.

**Prerequisites:** [decision trees, bagging and random forests](/from-branches-to-forests-decision-trees-and-random-forests-in-python), [gradient descent](/gradient-descent-and-optimizers), and [validation sets and cross-validation](/model-evaluation-and-validation).

## Bagging and boosting {#boosting-idea}

A **weak learner** is a model that does only slightly better than guessing on the rows it is trained on. The standard example is a **decision stump**, a tree with a single split: it asks one question about one feature and predicts one value on each side. A stump has high bias, because one cut cannot follow a curved boundary, and low variance, because a small change in the data rarely moves the cut far.

[Bagging](/from-branches-to-forests-decision-trees-and-random-forests-in-python#bagging) trains its trees in parallel on bootstrap samples and averages them. Each tree is deep, so it has low bias and high variance, and averaging many of them lowers the variance while keeping the bias. Boosting trains its learners in sequence. Learner $m$ is fitted with knowledge of the mistakes of learners $1, \dots, m-1$, and the final model is a weighted sum

$$
F_M(x) = \sum_{m=1}^{M} \alpha_m h_m(x),
$$

where $h_m$ is the $m$-th weak learner and $\alpha_m$ its weight. Because each term corrects the sum before it, boosting mainly lowers bias: a sum of many stumps can follow a boundary that no single stump can. Bagging stumps would not achieve this: stumps fitted to bootstrap samples of the same data make nearly the same cut, and their average keeps the bias of one cut.

![Two diagrams. Top, bagging: three bootstrap samples, each feeding a deep tree, and the three trees feeding one box that averages their votes. Bottom, boosting: three stumps in a row connected by arrows, each passing its mistakes to the next, and all three feeding a weighted vote.](figures/bagging-boosting.svg)

*Figure 1. Bagging trains independent deep trees and averages them; boosting trains small trees in sequence, each on what the previous ones got wrong.*

The two methods also differ in how they fail. Adding trees to a [random forest](/from-branches-to-forests-decision-trees-and-random-forests-in-python#random-forest) cannot make it overfit more, since the average of more trees only gets more stable. Adding stages to a boosted model keeps lowering the training error, and after some point the new learners fit noise. The number of stages is therefore a hyperparameter of boosting that has to be chosen on held-out data.

The idea has a theoretical origin. Kearns and Valiant asked whether a learner that is only slightly better than chance can always be turned into one that is arbitrarily accurate. Schapire showed in 1990 that it can, and Freund and Schapire's AdaBoost, published in 1997, turned the proof into a practical algorithm.

<Quiz id="q1" />

## AdaBoost: weights that grow on mistakes {#adaboost}

AdaBoost is written for two classes with labels $y_i \in \{-1, +1\}$, and its learners output $h(x) \in \{-1, +1\}$. Every training row carries a weight $w_i$, and the weights start equal, $w_i = 1/n$. Each round does the first four steps, and step 5 combines the rounds at the end.

1. Fit a weak learner $h_m$ that makes the **weighted error** small, where the weighted error is the total weight of the rows it gets wrong:

   $$
   \varepsilon_m = \sum_{i:\, h_m(x_i) \ne y_i} w_i .
   $$

2. Give the learner a voting weight, called its **say**,

   $$
   \alpha_m = \tfrac{1}{2} \ln \frac{1 - \varepsilon_m}{\varepsilon_m}.
   $$

3. Multiply the weight of every misclassified row by $e^{\alpha_m}$ and of every correct row by $e^{-\alpha_m}$. Both cases are one formula, $w_i \leftarrow w_i \, e^{-\alpha_m y_i h_m(x_i)}$, because $y_i h_m(x_i)$ is $+1$ for a hit and $-1$ for a miss.
4. Divide all weights by their sum $Z_m$, so that they add up to 1 again.
5. After $M$ rounds, predict the sign of $F_M(x) = \sum_m \alpha_m h_m(x)$.

The say $\alpha$ is 0 for a learner with $\varepsilon = 0.5$, which is no better than a coin, and grows without limit as $\varepsilon$ falls towards 0. A learner with $\varepsilon > 0.5$ gets a negative $\alpha$, so its votes are flipped. The algorithm only needs each learner to beat chance on the current weights.

**A round by hand.** Ten points sit at $x = 1, 2, \dots, 10$ with classes 0, 0, 0, 1, 0, 1, 1, 1, 0, 1, so class 0 is written $-1$. Every weight starts at 0.1. The best stump says class 1 for $x > 3.5$. It misclassifies the points at $x = 5$ and $x = 9$, both of class 0, so

$$
\begin{aligned}
\varepsilon_1 &= 0.1 + 0.1 = 0.2,\\
\alpha_1 &= \tfrac{1}{2} \ln \frac{0.8}{0.2} = \tfrac{1}{2}\ln 4 = \ln 2 \approx 0.693.
\end{aligned}
$$

The two mistakes are multiplied by $e^{\alpha_1} = 2$ and become 0.2; the eight hits are multiplied by $e^{-\alpha_1} = 0.5$ and become 0.05. Their sum is $Z_1 = 2 \times 0.2 + 8 \times 0.05 = 0.8$, so the new weights are $0.2/0.8 = 0.25$ for each mistake and $0.05/0.8 = 0.0625$ for each hit.

![Two bar charts of the weights of ten points at x = 1 to 10, with the class of each point drawn as a filled or hollow dot under its bar. Top, before round 1: every bar has height 0.1 and a dashed line at x = 3.5 marks the cut of the first stump, with class 1 predicted to its right; the points at 5 and 9 are ringed as mistakes. Bottom, after round 1: the bars at 5 and 9 have height 0.25 and the other eight have height 0.0625.](figures/adaboost-weights.svg)

*Figure 2. One AdaBoost round on ten points. The two mistakes of the first stump now carry half of the total weight.*

The two mistakes now hold $2 \times 0.25 = 0.5$ of the weight. That is no accident. In general $Z_m = \varepsilon_m e^{\alpha_m} + (1 - \varepsilon_m) e^{-\alpha_m} = 2\sqrt{\varepsilon_m (1 - \varepsilon_m)}$, and the misclassified rows end up with exactly half the weight:

$$
\frac{\varepsilon_m e^{\alpha_m}}{Z_m} = \frac{\varepsilon_m \sqrt{(1-\varepsilon_m)/\varepsilon_m}}{2\sqrt{\varepsilon_m(1-\varepsilon_m)}} = \frac{1}{2}.
$$

So on the new weights the learner just used is exactly a coin flip, and the next round is forced to find something different. This program runs four rounds, choosing each stump by searching every cut and both directions for the smallest weighted error.

```python title="adaboost_hand.py"
import numpy as np

x = np.arange(1, 11)                          # ten points, x = 1 to 10
y = np.array([-1, -1, -1, 1, -1, 1, 1, 1, -1, 1])   # class 0 is -1
w = np.full(10, 0.1)                          # every weight starts at 1/10
F = np.zeros(10)                              # the weighted vote so far
for m in range(1, 5):
    best = (1.0,)
    for t in np.arange(0.5, 10):              # cut points between the x values
        for s in (1, -1):                     # s = 1: class 1 above the cut
            h = np.where(x > t, s, -s)
            eps = w[h != y].sum()
            if eps < best[0] - 1e-12:
                best = (eps, t, s, h)
    eps, t, s, h = best
    alpha = 0.5 * np.log((1 - eps) / eps)
    w = w * np.exp(-alpha * y * h)            # up on mistakes, down on hits
    w = w / w.sum()
    F = F + alpha * h
    side = "above" if s == 1 else "below"
    print(f"round {m}: class 1 {side} {t}, eps {eps:.4f}, alpha {alpha:.4f}, "
          f"vote right on {np.sum(np.sign(F) == y)} of 10")
    print("  weights", " ".join(f"{v:.4f}" for v in w))
```

```text output-of="adaboost_hand.py"
round 1: class 1 above 3.5, eps 0.2000, alpha 0.6931, vote right on 8 of 10
  weights 0.0625 0.0625 0.0625 0.0625 0.2500 0.0625 0.0625 0.0625 0.2500 0.0625
round 2: class 1 above 9.5, eps 0.2500, alpha 0.5493, vote right on 8 of 10
  weights 0.0417 0.0417 0.0417 0.1250 0.1667 0.1250 0.1250 0.1250 0.1667 0.0417
round 3: class 1 above 5.5, eps 0.2917, alpha 0.4437, vote right on 8 of 10
  weights 0.0294 0.0294 0.0294 0.2143 0.1176 0.0882 0.0882 0.0882 0.2857 0.0294
round 4: class 1 below 8.5, eps 0.2353, alpha 0.5893, vote right on 9 of 10
  weights 0.0625 0.0625 0.0625 0.1401 0.2500 0.0577 0.0577 0.0577 0.1868 0.0625
```

In round 1 the cuts at 3.5 and 5.5 tie with two mistakes each, and the search keeps the first. The heavy points at 5 and 9 then push round 2 to a cut at 9.5, which misses the four class-1 points at 4, 6, 7 and 8 but gets both heavy points right. After four rounds the vote is right on 9 of the 10 points, although no single stump gets more than 8 right.

**Problem.** Check round 2 by hand from the weights after round 1: compute $\varepsilon_2$ and $\alpha_2$ for the cut at 9.5, and the new weights of the points at 1, 4 and 5.

> [!SOLUTION] Show solution
>
> 1. The stump says class 1 only for $x = 10$. It misses the four class-1 points at 4, 6, 7 and 8, each of weight 0.0625:
>
>    $$
>    \varepsilon_2 = 4 \times 0.0625 = 0.25.
>    $$
>
> 2. The say is
>
>    $$
>    \alpha_2 = \tfrac{1}{2} \ln \frac{0.75}{0.25} = \tfrac{1}{2} \ln 3 \approx 0.549.
>    $$
>
> 3. The misses now share half the weight, so each of the four gets $0.5 / 4 = 0.125$.
>
> 4. The hits share the other half in proportion to their old weights. Their old weights add up to $0.75$, so each is scaled by $0.5 / 0.75 = 2/3$:
>
>    $$
>    \begin{aligned}
>    x = 1:&\quad 0.0625 \times \tfrac{2}{3} \approx 0.0417,\\
>    x = 5:&\quad 0.25 \times \tfrac{2}{3} \approx 0.1667.
>    \end{aligned}
>    $$
>
>    The point at 4 is a miss, so its weight is 0.125. All three agree with the program.

In Nooral the same algorithm runs on 40 points of the two half-moons with stumps. Every point starts at $1/40 = 0.025$; after 8 rounds the vote classifies all 40 training points correctly, and the heaviest point carries 0.0814 of the weight, 3.26 times its start. The heavy points are the ones near the boundary. Nooral, like scikit-learn, writes the say without the $\tfrac{1}{2}$, as $\ln((1-\varepsilon)/\varepsilon)$, and then multiplies only the misclassified rows by $e^{\alpha}$, leaving the hits unchanged. In both conventions a miss gains a factor $(1-\varepsilon)/\varepsilon$ relative to a hit, so the weights after normalising are the same, and doubling every $\alpha$ leaves the sign of the vote unchanged.

<NooralReplay input="verify/nooral/adaboost.json" label="Replay these 8 rounds in Nooral" />

> [!DEEPER] Going deeper
> **AdaBoost in scikit-learn.** `AdaBoostClassifier` implements SAMME, a version for $K$ classes whose say is $\ln((1-\varepsilon)/\varepsilon) + \ln(K - 1)$. The extra term means a learner only has to beat the error $1 - 1/K$ of random guessing among $K$ classes, and for two classes it vanishes. Its default learner is a depth-1 decision tree, which is grown by the weighted Gini impurity of the [tree chapter](/from-branches-to-forests-decision-trees-and-random-forests-in-python#impurity) and not by the weighted error, so from round 2 on it can pick a different stump. On the ten points, the Gini criterion picks the same first cut at 3.5, but in round 2 it picks the cut at 5.5, with weighted error 0.3125, where the smallest-error search finds the cut at 9.5 with 0.25. Both are valid weak learners, and AdaBoost's argument only needs $\varepsilon < 0.5$.

<Quiz id="q2" />

> [!NOORAL] Practice in Nooral
> - [AdaBoost: weights grow on mistakes](nooral:lesson/tr-adaboost) walks through the rounds with the dots growing as their weights do.
> - [The weights for round two](nooral:exercise/tr-x-ada-weights) uses the same ten points and asks for the full weight table.
> - [Write the AdaBoost reweighting](nooral:exercise/tr-x-code-ada) asks for the update as a function and tests it.

## AdaBoost minimises the exponential loss {#exp-loss}

The rules for $\alpha$ and the weights look invented, but they follow from one loss. Friedman, Hastie and Tibshirani showed in 2000 that AdaBoost adds one term at a time, keeping the earlier terms fixed, so as to minimise the **exponential loss**

$$
L(F) = \frac{1}{n} \sum_{i=1}^{n} e^{-y_i F(x_i)} .
$$

The product $y_i F(x_i)$ is the **margin** of row $i$: positive when the vote is right, negative when it is wrong. Suppose $F_{m-1}$ is fixed and we add $\alpha h$. Each term splits into a part that is already known and a part that depends on the new learner:

$$
\begin{aligned}
L &= \frac{1}{n} \sum_i e^{-y_i F_{m-1}(x_i)}\, e^{-\alpha y_i h(x_i)}\\
&\propto \sum_i w_i\, e^{-\alpha y_i h(x_i)},
\end{aligned}
$$

with $w_i \propto e^{-y_i F_{m-1}(x_i)}$, normalised to sum to 1. These are AdaBoost's weights: a row's weight is large exactly when the vote so far has a large negative margin on it. Splitting the sum into hits and misses gives

$$
\begin{aligned}
\sum_i w_i e^{-\alpha y_i h(x_i)} &= (1-\varepsilon) e^{-\alpha} + \varepsilon e^{\alpha}\\
&= e^{-\alpha} + \varepsilon\,(e^{\alpha} - e^{-\alpha}).
\end{aligned}
$$

For any $\alpha > 0$ this grows with $\varepsilon$, so the best learner is the one with the smallest weighted error, which is step 1. Setting the derivative with respect to $\alpha$ to zero gives $-(1-\varepsilon)e^{-\alpha} + \varepsilon e^{\alpha} = 0$, so $e^{2\alpha} = (1-\varepsilon)/\varepsilon$, which is step 2. The weights for the next round are $w_i e^{-\alpha y_i h(x_i)}$, which is step 3.

**Why AdaBoost is sensitive to noise.** The exponential loss grows very fast for negative margins. A mislabelled row that the vote gets wrong with margin $-3$ costs $e^{3} \approx 20.1$, while the [log loss](/logistic-regression-and-linear-classifiers#log-loss) of logistic regression charges it $\ln(1 + e^{3}) \approx 3.05$. Under the exponential loss such rows soon carry much of the weight, and later learners bend the boundary to fit them. On data with label noise or outliers, gradient boosting with the log loss is usually the safer choice.

> [!DEEPER] Going deeper
> **The training error falls exponentially.** A misclassified row has margin $y_i F_M(x_i) \le 0$, so $e^{-y_i F_M(x_i)} \ge 1$. The fraction of misclassified training rows is therefore at most the exponential loss, and unrolling the normalisations shows that this loss equals $\prod_m Z_m$:
>
> $$
> \text{training error} \le \prod_{m=1}^{M} 2\sqrt{\varepsilon_m (1 - \varepsilon_m)} .
> $$
>
> For the four rounds of the ten-point example the bound is $0.8 \times 0.866 \times 0.909 \times 0.848 \approx 0.534$, and the actual training error is 0.1. Writing $\varepsilon_m = \tfrac{1}{2} - \gamma_m$, each factor is at most $e^{-2\gamma_m^2}$, so if every learner beats chance by at least $\gamma$ the training error falls at least as fast as $e^{-2M\gamma^2}$.
>
> **What the vote estimates.** The function that minimises the expected exponential loss at each $x$ is $F^*(x) = \tfrac{1}{2} \ln \frac{P(y = 1 \mid x)}{P(y = -1 \mid x)}$, half the log-odds. AdaBoost's vote is therefore an estimate of half the log-odds, and $\sigma(2F(x))$ turns it into a probability, although the estimate is often poorly [calibrated](/model-evaluation-and-validation#calibration).

<Quiz id="q3" />

## Gradient boosting fits the residuals {#gradient-boosting}

Gradient boosting, introduced by Friedman in 2001, replaces the exponential loss by any differentiable loss. The idea is [gradient descent](/gradient-descent-and-optimizers#surface) in which the parameters are the model's predictions $F(x_1), \dots, F(x_n)$ on the training rows. A gradient step would move each prediction against the gradient of its own loss term. That step says how to change the predictions at the training points, but a model must also predict at new points. So gradient boosting fits a small regression tree to the negative gradients and adds the tree. The tree turns the step into a function defined for every $x$, and it moves similar rows together. This view is called **functional gradient descent**.

For the squared loss $\ell(y, F) = \tfrac{1}{2}(y - F)^2$, the negative gradient with respect to the prediction is

$$
-\frac{\partial \ell}{\partial F} = -\tfrac{1}{2} \cdot 2(y - F) \cdot (-1) = y - F,
$$

the **residual**. Each tree is fitted to what the model so far still gets wrong. The algorithm is:

1. Start from the best constant, $F_0 = \arg\min_c \sum_i \ell(y_i, c)$. For the squared loss this is the mean of $y$.
2. For $m = 1, \dots, M$: compute the **pseudo-residuals** $r_i = -\partial \ell(y_i, F)/\partial F$ at $F = F_{m-1}(x_i)$; fit a regression tree to the pairs $(x_i, r_i)$; set each leaf's value to the constant that minimises the loss of the rows in it (for the squared loss, the mean of their residuals); and add the tree scaled by a **learning rate** $\nu$: $F_m(x) = F_{m-1}(x) + \nu\, h_m(x)$.

**Four points by hand.** Take $x = 1, 2, 3, 4$ with $y = 2, 4, 6, 12$, stumps, and $\nu = 0.5$.

- Stage 0 predicts the mean, 6, everywhere. The residuals are $-4, -2, 0, 6$, and the training mean squared error is $(16 + 4 + 0 + 36)/4 = 14$.
- The best stump on these residuals cuts at 3.5. Its leaves are the means $-2$ (left three) and $6$ (right one). Half of each is added, so the predictions become $5, 5, 5, 9$, the residuals $-3, -1, 1, 3$, and the error $(9 + 1 + 1 + 9)/4 = 5$.
- The next stump cuts at 2.5 with leaves $-2$ and $2$. The predictions become $4, 4, 6, 10$, and the error falls to $(4 + 0 + 0 + 4)/4 = 2$.

![A plot of four points at x = 1, 2, 3, 4 with heights 2, 4, 6 and 12, and the predictions of three stages drawn as short horizontal marks at each x: stage 0 at 6 for every point, stage 1 at 5, 5, 5 and 9, stage 2 at 4, 4, 6 and 10. The marks move towards the points stage by stage.](figures/gb-stages.svg)

*Figure 3. Gradient boosting with stumps at learning rate 0.5. Each stage moves the predictions part of the way towards the points.*

The next program does the same on 40 noisy points of a sine curve, with a stump search written in NumPy, and checks that scikit-learn's `GradientBoostingRegressor` with depth-1 trees gives the same predictions.

```python title="gb_stumps.py"
import numpy as np
from sklearn.ensemble import GradientBoostingRegressor

rng = np.random.default_rng(0)
x = np.sort(rng.uniform(-3, 3, 40))           # 40 points on a noisy sine
y = np.sin(x) + rng.normal(0, 0.2, 40)
nu, M = 0.5, 6                                # learning rate, stages

def stump(x, r):                              # the best single cut for squared error
    best = (np.inf,)
    for i in range(1, len(x)):
        L, R = r[:i], r[i:]
        sse = ((L - L.mean()) ** 2).sum() + ((R - R.mean()) ** 2).sum()
        if sse < best[0]:
            best = (sse, (x[i - 1] + x[i]) / 2, L.mean(), R.mean())
    return best[1:]

F = np.full(40, y.mean())                     # stage 0 predicts the mean
print(f"stage 0: mean {y.mean():.4f}, train MSE {np.mean((y - F) ** 2):.4f}")
for m in range(1, M + 1):
    t, a, b = stump(x, y - F)                 # fit a stump to the residuals
    F = F + nu * np.where(x <= t, a, b)
    print(f"stage {m}: cut {t:.3f}, leaves {a:.3f} and {b:.3f}, "
          f"train MSE {np.mean((y - F) ** 2):.4f}")

gb = GradientBoostingRegressor(n_estimators=M, learning_rate=nu, max_depth=1)
gb.fit(x.reshape(-1, 1), y)
print("same as scikit-learn:", np.allclose(gb.predict(x.reshape(-1, 1)), F, atol=1e-12))
```

```text output-of="gb_stumps.py"
stage 0: mean 0.2301, train MSE 0.4478
stage 1: cut 0.034, leaves -0.715 and 0.476, train MSE 0.1925
stage 2: cut 0.451, leaves -0.341 and 0.308, train MSE 0.1137
stage 3: cut 0.852, leaves -0.163 and 0.200, train MSE 0.0892
stage 4: cut -0.274, leaves -0.137 and 0.082, train MSE 0.0808
stage 5: cut 2.407, leaves 0.045 and -0.314, train MSE 0.0702
stage 6: cut -2.776, leaves 0.285 and -0.032, train MSE 0.0635
same as scikit-learn: True
```

Over the first four stages the leaves shrink because the residuals do. Stages 5 and 6 cut off a few points at the ends of the range (above 2.407, then below $-2.776$), where the residuals are still large, so one leaf is large but moves only those few rows. scikit-learn chooses its cut by a variance-reduction criterion, which for a single cut picks the same split as the smallest squared error, so the two models agree to rounding error.

Nooral's version uses depth-2 trees at rate 0.5 on 40 points of a noisy sine. Stage 0 predicts the mean, 0.0917, with a training mean squared error of 0.554, and after 6 stages the error is 0.0151.

<NooralReplay input="verify/nooral/gb-residuals.json" label="Replay the six stages in Nooral" />

<Quiz id="q4" />

## Other losses: classification and robust regression {#other-losses}

Only the pseudo-residuals and the starting constant change with the loss. For classification with $y \in \{0, 1\}$, the model $F$ is a log-odds and $p = \sigma(F)$ is the predicted probability. The per-row [log loss](/logistic-regression-and-linear-classifiers#log-loss) is $\ell = -y \ln p - (1 - y)\ln(1 - p)$, and since $dp/dF = p(1 - p)$,

$$
\begin{aligned}
\frac{\partial \ell}{\partial F} &= \left(-\frac{y}{p} + \frac{1-y}{1-p}\right) p(1-p)\\
&= p - y .
\end{aligned}
$$

The pseudo-residual is $y - p$, the gap between the label and the predicted probability. The best constant is the log-odds of the positive share $\bar y$, so $F_0 = \ln(\bar y / (1 - \bar y))$. If 8 of 10 rows are positive, $F_0 = \ln 4 \approx 1.386$, every row starts at $p = 0.8$, and the first residuals are $0.2$ for the positives and $-0.8$ for the negatives.

| Loss | Pseudo-residual | Start |
|---|---|---|
| squared, $\tfrac{1}{2}(y - F)^2$ | $y - F$ | mean |
| absolute, $\lvert y - F \rvert$ | $\operatorname{sign}(y - F)$ | median |
| log loss | $y - p$ | log-odds of $\bar y$ |
| exponential, $e^{-yF}$, $y = \pm 1$ | $y\, e^{-yF}$ | half the log-odds |

The absolute loss passes only the sign of each residual to the tree, and its leaves take the median of their residuals, so a single huge outlier pulls no harder than any other row; the Huber loss uses the residual for small errors and its sign for large ones. For the log loss there is no closed-form leaf value, and scikit-learn takes one Newton step: it divides the leaf's summed residuals by its summed second derivatives, as the [XGBoost section](#libraries) derives, setting a leaf to $\sum r_i / \sum p_i(1 - p_i)$ over its rows. scikit-learn's `GradientBoostingClassifier` also accepts `loss="exponential"`, which minimises AdaBoost's loss by gradient boosting; its regression trees and Newton-step leaves make it a close relative of AdaBoost rather than the same algorithm.

With $K > 2$ classes, each stage fits $K$ trees, one per class score $F_k$. The scores become probabilities through the [softmax](/logistic-regression-and-linear-classifiers#softmax), and the pseudo-residual of class $k$ is again the label minus the probability, $[y = k] - p_k$, where $[y = k]$ is 1 for rows of class $k$ and 0 otherwise.

<Quiz id="q5" />

## Shrinkage, subsampling and the number of stages {#shrinkage}

With $\nu = 1$ each tree is added in full, and the model fits the training rows, noise included, in very few stages. A smaller learning rate, also called **shrinkage**, adds only a fraction of each tree. More stages are then needed to reach the same training error, because each one moves the predictions less, but the path is smoother: many small corrections average out the noise that any one tree picks up. In practice $\nu$ and the number of stages $M$ are tuned together, and small rates such as 0.1 with many stages usually reach a lower validation error than large rates with few stages.

Nooral's shrinkage topic boosts depth-2 trees on 40 noisy sine points at three rates and scores 200 fresh points. The lowest test error is 0.187 at stage 2 for $\nu = 1$, 0.155 at stage 9 for $\nu = 0.3$ and 0.150 at stage 27 for $\nu = 0.1$. After 60 stages the training error at $\nu = 1$ is zero up to rounding, and its test error has risen to 0.252, against 0.224 and 0.168 for the smaller rates.

<NooralReplay input="verify/nooral/gb-shrinkage.json" label="Replay the three learning rates in Nooral" />

**Subsampling.** Friedman's **stochastic gradient boosting** of 2002 fits each tree on a random fraction of the training rows, drawn without replacement. Like bagging, this makes the trees differ and lowers the variance of their sum, and each tree is cheaper to fit. In scikit-learn it is the `subsample` argument; with a value below 1, the rows left out of each tree also give an out-of-bag estimate of how much the stage improved the loss (`oob_improvement_`).

The program below boosts depth-2 trees on the Breast Cancer data for 500 stages and records the validation log loss after every stage.

```python title="shrink.py"
import numpy as np
from sklearn.datasets import load_breast_cancer
from sklearn.ensemble import GradientBoostingClassifier
from sklearn.metrics import log_loss
from sklearn.model_selection import train_test_split

X, y = load_breast_cancer(return_X_y=True)
X_tr, X_va, y_tr, y_va = train_test_split(X, y, test_size=0.3, stratify=y, random_state=0)
for nu, sub in [(1.0, 1.0), (0.3, 1.0), (0.1, 1.0), (0.1, 0.5)]:
    gb = GradientBoostingClassifier(n_estimators=500, learning_rate=nu, max_depth=2,
                                    subsample=sub, random_state=0).fit(X_tr, y_tr)
    loss = [log_loss(y_va, p) for p in gb.staged_predict_proba(X_va)]
    k = int(np.argmin(loss))
    print(f"rate {nu}, subsample {sub}: best {loss[k]:.4f} at stage {k + 1}, "
          f"at stage 500 {loss[-1]:.4f}")
```

```text output-of="shrink.py"
rate 1.0, subsample 1.0: best 0.2045 at stage 3, at stage 500 0.5966
rate 0.3, subsample 1.0: best 0.1404 at stage 34, at stage 500 0.3418
rate 0.1, subsample 1.0: best 0.1386 at stage 95, at stage 500 0.2253
rate 0.1, subsample 0.5: best 0.1474 at stage 100, at stage 500 0.2189
```

At rate 1 the best model has only 3 stages, and 500 stages almost triple its validation loss. At rate 0.1 the minimum comes after 95 stages, is lower, and the loss rises much more slowly afterwards, so the exact stopping point matters less. Subsampling did not lower the best loss on this split, and it only slowed the late rise a little. Its benefit varies with the data, so it is a setting to tune on validation data.

These curves show the signs of overfitting in boosting: the training loss keeps falling towards zero while the validation loss passes a minimum and climbs. Deeper trees make each stage stronger and let it model interactions between features (a depth-1 tree uses one feature, so a sum of stumps adds up one-feature effects), and they reach that minimum sooner.

The remaining settings limit each tree. scikit-learn's `GradientBoostingClassifier` and `GradientBoostingRegressor` grow trees of depth 3 by default and the histogram models of the next section grow trees of up to 31 leaves; both accept a minimum number of rows per leaf (`min_samples_leaf`) and a fraction of the features to try at each split (`max_features`), and the histogram models add `l2_regularization`, the penalty on leaf values that XGBoost calls $\lambda$. Boosted trees need no feature scaling, because a split only compares one feature with a threshold. Their feature importances carry the same biases as a [forest's](/from-branches-to-forests-decision-trees-and-random-forests-in-python#importance), which [explaining models](/explaining-models#impurity) discusses.

> [!NOORAL] Practice in Nooral
> - [Gradient boosting fits the residuals](nooral:lesson/tr-gboost) shows the residuals and each new tree, stage by stage.
> - [Big steps or small ones](nooral:exercise/tr-x-shrink-choice) gives the errors at three learning rates and asks what they show.
> - [Boost a wiggly curve](nooral:exercise/tr-x-wf-curve) asks you to build a boosting workflow that beats a straight line and a single tree.

<Quiz id="q6" />

## Early stopping and histogram gradient boosting {#hist-gb}

Rather than training a fixed number of stages and choosing afterwards, **early stopping**, the regulariser met in [the regularisation chapter](/bias-variance-and-regularization#search), sets aside a validation fraction of the training rows and stops when the validation loss has not improved for a given number of stages. It chooses $M$ automatically, and it saves the time the extra stages would take. In `GradientBoostingClassifier` it is switched on by setting `n_iter_no_change`, with the held-out share given by `validation_fraction`.

scikit-learn's `HistGradientBoostingClassifier` and `HistGradientBoostingRegressor` are its fast boosting models. Before training they sort each feature's values into at most 255 bins at quantiles. A split search then scans bin counts instead of sorted rows, which makes each split cost proportional to the number of bins, and the histogram of one child node is the parent's histogram minus its sibling's. Missing values are handled natively: they get a bin of their own, and each split learns whether they go left or right. Categorical features can be split directly with `categorical_features`. The design follows LightGBM, and the scikit-learn documentation describes these models as much faster than `GradientBoostingClassifier` for data sets with at least 10,000 rows. Early stopping is on by default above 10,000 rows; this program switches it on for the 426 training rows of Breast Cancer.

```python title="hgb_early.py"
import numpy as np
from sklearn.datasets import load_breast_cancer
from sklearn.ensemble import HistGradientBoostingClassifier
from sklearn.model_selection import train_test_split

X, y = load_breast_cancer(return_X_y=True)
X_tr, X_te, y_tr, y_te = train_test_split(X, y, test_size=0.25, stratify=y, random_state=0)
for stop in (False, True):
    hgb = HistGradientBoostingClassifier(max_iter=1000, early_stopping=stop,
                                         validation_fraction=0.15, n_iter_no_change=20,
                                         random_state=0).fit(X_tr, y_tr)
    print(f"early_stopping={stop}: {hgb.n_iter_} trees, "
          f"train {hgb.score(X_tr, y_tr):.4f}, test {hgb.score(X_te, y_te):.4f}")
print("best validation loss after tree", np.argmax(hgb.validation_score_),
      "of", len(hgb.validation_score_) - 1)
```

```text output-of="hgb_early.py"
early_stopping=False: 1000 trees, train 1.0000, test 0.9371
early_stopping=True: 72 trees, train 0.9953, test 0.9441
best validation loss after tree 52 of 72
```

Without early stopping the model builds all 1000 trees and fits every training row. With it, training stops after 72 trees: the best validation score came after tree 52, and 20 more trees brought no improvement. The model keeps all 72 trees, including the 20 after the best. On the 143 test rows the two accuracies differ by one row, so the main gains here are a model fourteen times smaller and no need to guess the number of trees. With 15% of 426 rows held out, the validation set has only 64 rows, which makes the stopping point itself noisy; on small data, choosing $M$ by cross-validation is steadier.

## XGBoost, LightGBM and CatBoost {#libraries}

Three libraries outside scikit-learn dominate practice. They build the same kind of model, a sum of trees fitted stage by stage, and differ in how each tree is found.

**XGBoost** (Chen and Guestrin, 2016) uses second-order information. For each row it computes the gradient $g_i$ and the second derivative $h_i$ of the loss at the current prediction, and it adds a penalty on the trees, $\gamma T + \tfrac{1}{2}\lambda \sum_j w_j^2$, where $T$ is the number of leaves and $w_j$ the leaf values. The best value of leaf $j$ is then

$$
w_j^* = -\frac{G_j}{H_j + \lambda}, \quad G_j = \sum_{i \in j} g_i,\; H_j = \sum_{i \in j} h_i .
$$

For the squared loss $g_i = F(x_i) - y_i$ and $h_i = 1$, so $w_j^*$ is the sum of the leaf's residuals divided by its row count plus $\lambda$: a mean shrunk towards zero, most strongly in small leaves. In the four-point example the leaf holding only the point at $x = 4$, with residual 6, gets 6 without the penalty and $6/(1 + 1) = 3$ with $\lambda = 1$. XGBoost also learns a default direction for missing values at each split, and it can subsample columns as well as rows.

**LightGBM** (Ke and others, 2017) bins features into histograms, as scikit-learn's histogram models do, and grows each tree **leaf-wise**: it always splits the leaf with the largest gain, wherever it is, up to a limit on the number of leaves, so its trees can be deep and lopsided. It can also sample rows by gradient size (an option: rows with large gradients are kept, the rest sampled), and it bundles sparse features that are rarely nonzero together.

**CatBoost** (Prokhorenkova and others, 2018) is built around categorical features. It encodes a category by the mean target of the rows that come before the current row in a random order, so a row's encoding never uses its own label (the leak that [cross-fitted target encoding](/ml-feature-engineering-and-encoding#target-encoding) also avoids), and it applies the same ordering idea to the boosting itself to avoid a bias in the residuals. By default its trees are symmetric: every node at one depth uses the same split.

> [!DEEPER] Going deeper
> **Where XGBoost's formulas come from.** Expand the loss of each row to second order around the current prediction, $\ell(y_i, F + f) \approx \ell(y_i, F) + g_i f + \tfrac{1}{2} h_i f^2$. A tree that puts the value $w_j$ on the rows of leaf $j$ changes the penalised loss by $\sum_j \big(G_j w_j + \tfrac{1}{2}(H_j + \lambda) w_j^2\big) + \gamma T$. Each leaf is a separate parabola in $w_j$, minimised at $w_j^* = -G_j/(H_j + \lambda)$ with value $-\tfrac{1}{2} G_j^2 / (H_j + \lambda)$. Splitting a leaf into L and R therefore gains
>
> $$
> \begin{aligned}
> \tfrac{1}{2}\Big[&\frac{G_L^2}{H_L + \lambda} + \frac{G_R^2}{H_R + \lambda}\\
> &- \frac{(G_L + G_R)^2}{H_L + H_R + \lambda}\Big] - \gamma ,
> \end{aligned}
> $$
>
> and a split is kept only if the gain is positive, so $\gamma$ acts as a built-in pruning threshold. For the first stump of the four-point example, with $\lambda = \gamma = 0$, the residuals are $-4, -2, 0, 6$, so $G_L = 6$, $H_L = 3$, $G_R = -6$, $H_R = 1$, and the gain is $\tfrac{1}{2}(12 + 36 - 0) = 24$: half the drop in the sum of squared residuals from 56 to 8. With the log loss, $h_i = p_i(1 - p_i)$, and with $\lambda = 0$, $w_j^*$ is the Newton step that scikit-learn uses for its leaves.

<Quiz id="q7" />

## Voting and stacking {#stacking}

Boosting and bagging combine many copies of one kind of model. Voting and stacking combine a few different models, such as a linear model, a forest and a boosted model, whose mistakes differ.

A **hard vote** predicts the class most of the models predict. A **soft vote** averages their predicted probabilities, which lets a confident model outweigh two unsure ones and usually works better when the probabilities are reasonable. **Stacking** (Wolpert, 1992) learns how to combine them: a final model, often a logistic regression, takes the base models' predictions as its features. The final model must be trained on predictions for rows the base models did not see during their training. A deep tree predicts its own training rows perfectly, and a final model trained on those predictions would learn to trust it far too much. So the base predictions are made out of fold, as in [cross-validation](/model-evaluation-and-validation#cross-validation): each fold is predicted by models trained on the other folds.

![A diagram of stacking with five folds. Left: the training rows split into five folds, one of them highlighted as held out. Middle: the base models, trained on the other four folds, predict the held-out fold, and repeating this for every fold fills a table with one out-of-fold prediction per row and base model. Right: the final estimator learns from this table, while the base models are refitted on all rows for later use.](figures/stacking.svg)

*Figure 4. Stacking trains the final model on out-of-fold predictions of the base models.*

scikit-learn's `StackingClassifier` uses five folds by default; the base models are then refitted on all rows to make predictions for new data, and `passthrough=True` also hands the original features to the final model. A program with three base models (a scaled logistic regression, a random forest and a histogram booster), a hard vote, a soft vote and a stack, scored by five-fold cross-validation on Breast Cancer, gives these mean accuracies:

| Model | Mean accuracy | Fold standard deviation |
|---|---|---|
| logistic regression | 0.9789 | 0.0142 |
| random forest | 0.9649 | 0.0146 |
| histogram boosting | 0.9701 | 0.0119 |
| hard vote | 0.9737 | 0.0147 |
| soft vote | 0.9754 | 0.0140 |
| stack | 0.9789 | 0.0119 |

<details><summary>Full program</summary>

```python title="vote_stack.py"
from sklearn.datasets import load_breast_cancer
from sklearn.ensemble import (HistGradientBoostingClassifier, RandomForestClassifier,
                              StackingClassifier, VotingClassifier)
from sklearn.linear_model import LogisticRegression
from sklearn.model_selection import StratifiedKFold, cross_val_score
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import StandardScaler

X, y = load_breast_cancer(return_X_y=True)
base = [("logistic", make_pipeline(StandardScaler(), LogisticRegression())),
        ("forest", RandomForestClassifier(random_state=0)),
        ("hist-gb", HistGradientBoostingClassifier(random_state=0))]
models = dict(base)
models["hard vote"] = VotingClassifier(base, voting="hard")
models["soft vote"] = VotingClassifier(base, voting="soft")
models["stack"] = StackingClassifier(base, final_estimator=LogisticRegression())
cv = StratifiedKFold(n_splits=5, shuffle=True, random_state=0)
for name, model in models.items():
    s = cross_val_score(model, X, y, cv=cv)
    print(f"{name:>9}: mean accuracy {s.mean():.4f}, fold sd {s.std():.4f}")
```

</details>

On this data the scaled logistic regression is already as good as anything else, and the stack matches it without beating it. The largest difference, 0.014 between the logistic regression and the forest, is about one fold standard deviation (eight of 569 rows), so none of these differences is clearly real. Combining models helps most when they are comparably strong and make different mistakes, and a gain should be confirmed by cross-validation before it is trusted.

<Quiz id="q8" />

## Five tree models on the same points {#compare}

Nooral's comparison trains one deep tree, bagging, a random forest, AdaBoost with stumps and gradient boosting on the same 60 noisy half-moon points, with 25 trees per bagged ensemble and 50 smaller ones per booster, and scores 300 fresh points. All five classify every training point correctly. On the fresh points the single tree gets 86%, bagging 89%, the forest 89%, AdaBoost 88% and gradient boosting 88%. Since every model is perfect on the training points, the gap to the test accuracy is large for all of them. The ensembles gain 2 or 3 points over the single tree, the part of its error that comes from the variance of one tree. Most of the remaining gap comes from the noise in the sample, which no ensemble can remove, and on such a small, noisy sample the boosters have little bias left to remove.

<NooralReplay input="verify/nooral/ensemble-compare.json" label="Replay the five models in Nooral" />

**A last exercise.** For each situation, say which ensemble you would try first. (a) Your base model is a depth-1 tree with training and validation accuracy both at 70%. (b) Your base model is a fully grown tree with 100% training and 80% validation accuracy. (c) The labels are known to contain many errors.

> [!SOLUTION] Show solution
>
> 1. Both accuracies are low and close together, so the model has high bias and little variance. Boosting reduces bias, so boost the stumps, and tune the learning rate and number of stages on validation data.
> 2. The large gap between training and validation accuracy is variance. Averaging, by bagging or a random forest, reduces it without changing the bias of the deep trees.
> 3. AdaBoost's exponential loss gives mislabelled rows huge weights. Prefer a random forest or gradient boosting with the log loss, a small learning rate, subsampling and early stopping.

> [!NOORAL] Practice in Nooral
> - [Five tree models on the same points](nooral:lesson/tr-compare) compares the five boundaries side by side.
> - [Forecast the valley harvest](nooral:challenge/tr-ch-harvest) is a regression challenge where boosted trees can reach the target error.
> - [Trees and ensembles](nooral:course/tr-course) runs from a single tree to boosting in one course.

Every model from linear regression to boosting has learned from rows that came with a label. [The next chapter](/unleashing-hidden-patterns-an-introduction-to-unsupervised-learning) drops the labels and asks whether the rows fall into groups of their own, with k-means, hierarchical clustering, DBSCAN and Gaussian mixtures.
