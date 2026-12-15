---
title: "Machine Learning Practice Workbook: Interview Questions and Graded Problems"
slug: "ml-practice-workbook"
date: "2026-12-14"
updated: "2026-12-14"
description: "Graded problems for the whole machine-learning series: hand calculations with small numbers, short derivations and model-choice questions of the kind interviewers ask, each with a worked solution, ending with a checklist for a real project and an exercise on the no-free-lunch idea."
tags: [machine-learning, practice, interview-questions, problems, model-selection, no-free-lunch, scikit-learn, numpy]
series: "Machine Learning with Python"
series_order: 35
teaches: [ml-interview-review, graded-ml-problems, model-choice-reasoning, end-to-end-project-checklist, no-free-lunch-in-practice]
mentions: [standardization, missing-data-mcar-mar-mnar, one-hot-encoding, data-leakage, least-squares-derivation, ridge-regression, gradient-descent-for-regression, logistic-regression, confusion-matrix, roc-auc, bias-variance-tradeoff, knn, laplace-smoothing, gini-impurity, information-gain, hinge-loss, random-forest, out-of-bag-error, adaboost, kmeans-objective-lloyd, silhouette-score, dbscan-core-border-noise, pca, parameter-counting, softmax-cross-entropy-gradient, he-initialization, dropout, scaled-dot-product-attention, vanishing-exploding-gradients, perplexity, return-and-discount, q-learning-off-policy, sarsa-on-policy, epsilon-greedy, fairness-metrics-demographic-parity-equalized-odds, distribution-shift-covariate-label-concept, drift-monitoring]
prerequisites: [model-evaluation-and-validation, ml-pipelines-leakage-and-imbalance, neural-nets-the-talk-of-the-town, reinforcement-learning-q-learning-and-policy-gradients]
merged_from: []
---

This chapter is a workbook for the whole series and teaches no new theory. Each section collects problems on one part of the course. Some are numeric, with small numbers you can handle on paper; some ask for a short derivation; and some describe a situation and ask which model or which step you would choose, and why. Interviewers use all three kinds, and the numeric ones are the quickest way to find out whether a formula is really understood.

Try each problem before you open its solution. Every solution names the chapter that teaches the idea, so a wrong answer points to what to reread. A *warm-up* problem checks one definition, a *standard* problem combines two or three steps, and an *interview* problem asks you to explain a choice or a trap as well as compute. Four short programs check the hand answers with NumPy and scikit-learn. The chapter ends with a checklist for a whole project and an exercise on the no-free-lunch idea, which says that no learning method is best on every data set.

**Prerequisites:** the whole series; each problem links to the chapter it comes from.

## Data and features {#data}

Most of the work in a real project happens before the first model is fitted. These problems cover scaling, missing values, encoding and the order of the steps, from [data preprocessing](/data-preprocessing-in-machine-learning), [feature engineering](/ml-feature-engineering-and-encoding) and [pipelines and leakage](/ml-pipelines-leakage-and-imbalance).

**Problem 1 (warm-up).** A training column holds the eight values 2, 4, 4, 4, 5, 5, 7 and 9. Standardise the values 2 and 9 the way scikit-learn's `StandardScaler` does, and min-max scale the values 4 and 9 to the range from 0 to 1. A test row then arrives with the value 11. What do the two fitted scalers give for it?

> [!SOLUTION] Show solution
>
> 1. The mean is $40/8 = 5$. The squared deviations from 5 are 9, 1, 1, 1, 0, 0, 4 and 16, which add up to 32. `StandardScaler` divides this sum by $n$, so it uses the population standard deviation:
>
>    $$
>    \begin{aligned}
>    \sigma^2 &= 32/8 = 4,\\
>    \sigma &= 2.
>    \end{aligned}
>    $$
>
> 2. With $z = (x - 5)/2$, the value 2 becomes $-1.5$ and the value 9 becomes $2$.
> 3. Min-max scaling computes $(x - 2)/(9 - 2)$, so 4 becomes $2/7 \approx 0.2857$ and 9 becomes 1.
> 4. Both scalers keep the statistics of the training rows. The test value 11 becomes $z = 3$ and $9/7 \approx 1.2857$. A min-max scaled test value outside the range from 0 to 1 is correct behaviour; refitting the scaler on test rows would leak them into the model.
> 5. pandas' `.std()` divides by $n - 1$ by default and gives $\sqrt{32/7} \approx 2.138$ here. NumPy's `np.std` divides by $n$, like the scaler. [The feature-engineering chapter](/ml-feature-engineering-and-encoding#scaling) covers both scalers.

**Problem 2 (standard).** Name the missing-data mechanism (MCAR, MAR or MNAR) in each case, and say whether dropping the incomplete rows biases the estimate. (a) A weather station loses readings whenever its radio link fails, which happens at random times; the estimate is the mean temperature. (b) In a health survey, older people skip the exercise question more often, and everyone's age is recorded; the estimate is mean weekly exercise. (c) People with high incomes leave the income field empty more often; the estimate is mean income.

> [!SOLUTION] Show solution
>
> 1. (a) is missing completely at random (MCAR): whether a value is missing has nothing to do with any value. Dropping rows loses data but does not bias the mean.
> 2. (b) is missing at random (MAR): missingness depends on age, which is observed. The complete rows over-represent younger people, so if exercise depends on age, their mean is biased. Imputation that uses age, such as iterative imputation, or weighting by age group, removes most of the bias.
> 3. (c) is missing not at random (MNAR): missingness depends on the missing value itself. The complete rows understate the mean income, and no method that sees only the observed values can fully correct this; it needs an assumption about the missing incomes or outside data. A missing-indicator column at least lets a model use the fact that the value is absent.
> 4. The mechanisms are defined in [data preprocessing](/data-preprocessing-in-machine-learning#mechanisms).

**Problem 3 (standard).** A table has three numeric columns, a `city` column with 5 distinct values and a `plan` column with 3. How many columns does one-hot encoding produce in total, and how many with `drop='first'`? For which model does dropping a column matter? What would you do with a further column, `zip_code`, that has 2,000 distinct values?

> [!SOLUTION] Show solution
>
> 1. One-hot encoding gives one column per category: $3 + 5 + 3 = 11$ columns. Dropping the first category of each feature gives $3 + 4 + 2 = 9$.
> 2. The full set of one-hot columns of a feature adds up to 1 in every row, which equals the intercept column. For an unregularised linear regression with an intercept, $X^\top X$ is then singular and the coefficients are not unique. Regularised linear models and tree models handle the full set without trouble.
> 3. One-hot encoding `zip_code` would add 2,000 mostly empty columns, many of them seen only a few times. Better options are grouping rare values, a coarser region column, hashing, or target encoding. Target encoding uses the label, so it must be computed out of fold inside cross-validation, or it leaks. See [encoding categories](/ml-feature-engineering-and-encoding#encoding).

**Problem 4 (interview).** A data set of 600 loan applications has missing incomes. An analyst fills every gap with the median income of all 600 rows and then splits off 150 rows for testing. What is wrong, and what is the correct order? Why does the same mistake do far more damage when the step is feature selection?

> [!SOLUTION] Show solution
>
> 1. The median was computed from all rows, including the 150 that later serve as the test set, so information from the test rows reached the training data. The test score no longer measures performance on unseen rows.
> 2. The correct order is to split first (stratified by the label), fit the imputer on the 450 training rows only, and apply it unchanged to the test rows. In Nooral's run of this example, the training median income is 38.2. During cross-validation the imputer is a step of the pipeline, refitted inside each training fold.
> 3. A median moves little when 150 rows are added, so this leak is small. Feature selection looks at the labels: choosing the columns most correlated with the label on all rows can make pure noise look like a good classifier in cross-validation, as [the pipelines chapter](/ml-pipelines-leakage-and-imbalance#selection-leak) shows. The rule is the same for both steps: everything that learns from data is part of the model and sees only training rows.

> [!NOORAL] Practice in Nooral
> - [Rents from half-filled listings](nooral:challenge/da-ch-rents) is a regression challenge on listings with gaps; build a workflow that fills them inside the pipeline and try to reach the target score on the hidden rows.
> - [Filling gaps before the split](nooral:exercise/pr-x-leak-impute) puts the analyst of Problem 4 in front of you and checks your diagnosis.
> - [Data and features](nooral:course/da-course) is the course for this part of the series, for revision.

<Quiz id="q1" />

## Linear models and evaluation {#linear}

These problems come from [linear regression](/introduction-to-linear-and-logistic-regression-in-python), [gradient descent](/gradient-descent-and-optimizers), [logistic regression](/logistic-regression-and-linear-classifiers), [model evaluation](/model-evaluation-and-validation) and [bias, variance and regularisation](/bias-variance-and-regularization).

**Problem 5 (warm-up).** Fit $\hat y = wx + b$ by least squares to the four points (1, 1), (2, 3), (3, 4) and (4, 6). Give $w$, $b$, the sum of squared residuals and $R^2$.

> [!SOLUTION] Show solution
>
> 1. The means are $\bar x = 2.5$ and $\bar y = 3.5$. The deviations of $x$ are $-1.5, -0.5, 0.5, 1.5$ and those of $y$ are $-2.5, -0.5, 0.5, 2.5$.
> 2. The products of the deviations are 3.75, 0.25, 0.25 and 3.75, which add up to $S_{xy} = 8$. The squared deviations of $x$ are 2.25, 0.25, 0.25 and 2.25, which add up to $S_{xx} = 5$. So
>
>    $$
>    \begin{aligned}
>    w &= S_{xy}/S_{xx} = 1.6,\\
>    b &= \bar y - w\bar x = 3.5 - 4 = -0.5.
>    \end{aligned}
>    $$
>
> 3. The predictions are 1.1, 2.7, 4.3 and 5.9, the residuals $-0.1, 0.3, -0.3, 0.1$, and their squares add up to $0.2$.
> 4. The total sum of squares is $\sum (y_i - \bar y)^2 = 6.25 + 0.25 + 0.25 + 6.25 = 13$, so $R^2 = 1 - 0.2/13 \approx 0.9846$. See [deriving the best line](/introduction-to-linear-and-logistic-regression-in-python#derivation) and [R²](/introduction-to-linear-and-logistic-regression-in-python#metrics).

**Problem 6 (standard).** Fit the same four points by ridge regression with $\lambda = 3$, penalising the slope but not the intercept: minimise $\sum_i (y_i - b - wx_i)^2 + \lambda w^2$. Find $w$ and $b$. What happens to them as $\lambda$ grows without bound, and why is the intercept left out of the penalty?

> [!SOLUTION] Show solution
>
> 1. Setting the derivative with respect to $b$ to zero gives $b = \bar y - w\bar x$, as for least squares. Substituting it leaves a problem in the centred values $\tilde x_i = x_i - \bar x$ and $\tilde y_i = y_i - \bar y$:
>
>    $$
>    \begin{aligned}
>    J(w) &= \textstyle\sum_i (\tilde y_i - w\tilde x_i)^2 + \lambda w^2,\\
>    J'(w) &= -2S_{xy} + 2wS_{xx} + 2\lambda w\\
>    &= 0.
>    \end{aligned}
>    $$
>
> 2. So $w = S_{xy}/(S_{xx} + \lambda) = 8/(5 + 3) = 1$ and $b = 3.5 - 1 \times 2.5 = 1$.
> 3. As $\lambda$ grows, $w$ shrinks towards 0 and $b$ tends to $\bar y = 3.5$: the model predicts the mean.
> 4. A penalty on $b$ would pull every prediction towards 0, and the answer would change if a constant were added to all $y$ values. scikit-learn's `Ridge` also leaves the intercept unpenalised; its `alpha` is the $\lambda$ here. See [ridge regression](/bias-variance-and-regularization#ridge).

**Problem 7 (standard).** Gradient descent minimises $f(w) = 3w^2$ starting from $w_0 = 1$. Write the update, take two steps with $\eta = 0.25$, and find every $\eta$ for which the iteration converges. What does the answer say about a loss whose Hessian has largest eigenvalue $L$?

> [!SOLUTION] Show solution
>
> 1. The gradient is $f'(w) = 6w$, so the update is $w \leftarrow w - 6\eta w = (1 - 6\eta)\,w$.
> 2. With $\eta = 0.25$ the factor is $-0.5$: $w_1 = -0.5$ and $w_2 = 0.25$. The iterate overshoots the minimum and changes sign, but it shrinks.
> 3. The iteration converges exactly when $|1 - 6\eta| < 1$, that is $0 < \eta < 1/3$. With $\eta = 0.4$ the factor is $-1.4$ and the iterates grow.
> 4. On a quadratic loss, each eigendirection of the Hessian is multiplied by $1 - \eta\lambda_i$ per step, so gradient descent converges when $\eta < 2/L$. Here $L = 6$ and $2/6 = 1/3$. Badly scaled features make $L$ large compared with the smallest eigenvalue, which forces a small step and slow progress along the flat directions; standardising the features helps. See [the stability bound](/gradient-descent-and-optimizers#stability).

**Problem 8 (standard).** A logistic regression has weights $\mathbf w = (2, -1)$ and bias $b = 0.5$. For the example $\mathbf x = (1, 3)$ with label $y = 1$, compute the predicted probability, the log loss, and the gradient of the loss with respect to $\mathbf w$ and $b$. Why is the squared error a poor loss for this model?

> [!SOLUTION] Show solution
>
> 1. The score is $z = 0.5 + 2 \times 1 + (-1) \times 3 = -0.5$, and $p = \sigma(-0.5) \approx 0.3775$.
> 2. The log loss for a positive example is $-\ln p \approx 0.9741$.
> 3. The derivative of the log loss with respect to $z$ is $p - y \approx -0.6225$. So
>
>    $$
>    \begin{aligned}
>    \nabla_{\mathbf w} L &= (p - y)\,\mathbf x\\
>    &\approx (-0.6225, -1.8674),\\
>    \partial L/\partial b &= p - y \approx -0.6225.
>    \end{aligned}
>    $$
>
>    A step against the gradient raises $z$, and with it the probability of the true class.
> 4. With the squared error on $\sigma(z)$, the loss is not convex in $\mathbf w$, and its gradient carries the factor $\sigma'(z) = p(1 - p)$, which is close to 0 when the model is confidently wrong. The log loss is convex, and its gradient $p - y$ stays large exactly when the prediction is wrong. See [the log loss](/logistic-regression-and-linear-classifiers#log-loss) and [its gradient](/logistic-regression-and-linear-classifiers#gradient).

**Problem 9 (interview).** A disease affects 1% of a population of 10,000. A test detects 90% of sick people (its sensitivity) and clears 95% of healthy people (its specificity). Fill in the confusion matrix. What fraction of positive results are correct? What is the accuracy, and how does it compare with a rule that calls everyone healthy?

> [!SOLUTION] Show solution
>
> 1. There are 100 sick and 9,900 healthy people. The test finds 90 of the sick, misses 10, clears 9,405 of the healthy and flags 495 of them. In scikit-learn's layout $[[\text{TN}, \text{FP}], [\text{FN}, \text{TP}]]$ the matrix is $[[9405, 495], [10, 90]]$.
> 2. The precision is $90/(90 + 495) = 90/585 \approx 0.1538$: fewer than one positive result in six comes from a sick person.
> 3. The accuracy is $(90 + 9405)/10000 = 0.9495$. The rule that calls everyone healthy scores $9900/10000 = 0.99$ and finds nobody. With rare positives, accuracy rewards ignoring them; precision depends on the prevalence, and recall does not. See [imbalanced classes](/model-evaluation-and-validation#imbalance).

**Problem 10 (standard).** A classifier gives three positive examples the scores 0.9, 0.7 and 0.4, and three negative examples the scores 0.8, 0.3 and 0.2. Compute the ROC AUC by counting pairs, and sketch the ROC curve.

> [!SOLUTION] Show solution
>
> 1. The AUC is the probability that a randomly chosen positive scores higher than a randomly chosen negative. There are $3 \times 3 = 9$ pairs.
> 2. The positive 0.9 beats all three negatives, 0.7 beats 0.3 and 0.2, and 0.4 beats 0.3 and 0.2. That is $3 + 2 + 2 = 7$ pairs, so $\text{AUC} = 7/9 \approx 0.778$.
> 3. Lowering the threshold through the sorted scores 0.9, 0.8, 0.7, 0.4, 0.3, 0.2 moves the curve up by $1/3$ for a positive and right by $1/3$ for a negative (Figure 1). The area under the staircase is $1/9 + 2/3 = 7/9$, the same number. See [the ROC curve](/model-evaluation-and-validation#roc).

![A unit square with the false positive rate on the horizontal axis and the true positive rate on the vertical axis, both marked at 0, 1/3, 2/3 and 1. The ROC curve starts at the origin, goes up to (0, 1/3) for the positive scored 0.9, right to (1/3, 1/3) for the negative scored 0.8, up to (1/3, 2/3) and (1/3, 1) for the positives scored 0.7 and 0.4, then right to (2/3, 1) and (1, 1) for the negatives scored 0.3 and 0.2. The shaded area under the staircase is 7/9; a dashed diagonal marks chance.](figures/roc-pairs.svg)

*Figure 1. The ROC curve of six scores. Each positive moves the curve up, each negative moves it right, and the area is the share of correctly ordered pairs.*

**Problem 11 (interview).** Two models are trained for the same task. Model A reaches 0.99 accuracy on its training rows and 0.81 in cross-validation. Model B reaches 0.72 and 0.71. The goal is 0.90. Diagnose each model and name two remedies for each.

> [!SOLUTION] Show solution
>
> 1. Model A fits its training rows far better than new rows: high variance, or overfitting. Remedies are more training data, stronger regularisation (a larger $\lambda$, a smaller $C$, shallower trees, dropout), fewer features, bagging and early stopping.
> 2. Model B does about as well on new rows as on its training rows, and both are far from the goal: high bias, or underfitting. Remedies are a more flexible model (polynomial features, a kernel, boosted trees, a larger network), weaker regularisation and better features. More data alone will not help B.
> 3. A learning curve, the training and validation scores as the training set grows, shows which case you are in. See [learning curves](/bias-variance-and-regularization#curves).

The program below checks the hand answers of Problems 5, 6, 8 and 10 with scikit-learn.

```python title="linear_check.py"
import numpy as np
from sklearn.linear_model import LinearRegression, Ridge
from sklearn.metrics import r2_score, roc_auc_score

X = np.array([[1], [2], [3], [4]])
y = np.array([1, 3, 4, 6])
ols = LinearRegression().fit(X, y)
print(f"least squares: w = {ols.coef_[0]:.4f}, b = {ols.intercept_:.4f}")
print(f"R^2 = {r2_score(y, ols.predict(X)):.4f}")
ridge = Ridge(alpha=3).fit(X, y)              # alpha is the lambda of Problem 6
print(f"ridge: w = {ridge.coef_[0]:.4f}, b = {ridge.intercept_:.4f}")

w, b, x = np.array([2.0, -1.0]), 0.5, np.array([1.0, 3.0])
p = 1 / (1 + np.exp(-(w @ x + b)))
print(f"logistic: p = {p:.4f}, loss = {-np.log(p):.4f}")
print("gradient for w:", np.round((p - 1) * x, 4))

scores = [0.9, 0.7, 0.4, 0.8, 0.3, 0.2]
labels = [1, 1, 1, 0, 0, 0]
print(f"AUC = {roc_auc_score(labels, scores):.4f}")
```

```text output-of="linear_check.py"
least squares: w = 1.6000, b = -0.5000
R^2 = 0.9846
ridge: w = 1.0000, b = 1.0000
logistic: p = 0.3775, loss = 0.9741
gradient for w: [-0.6225 -1.8674]
AUC = 0.7778
```

> [!NOORAL] Practice in Nooral
> - [A forecast for the valley farms](nooral:challenge/li-ch-harvest) is a regression challenge scored by RMSE on hidden farms; start from a linear model and add features until you reach the target.
> - [Odds the lender can price](nooral:challenge/ev-ch-odds) is scored by log loss, so a confident wrong answer costs a lot; aim for calibrated probabilities.
> - [Splitting and evaluation](nooral:course/ev-course) revises splits, cross-validation and every metric used above.

<Quiz id="q2" />

## Classical models {#classical}

These problems come from [nearest neighbours](/k-nearest-neighbours), [naive Bayes](/naive-bayes-have-you-been-spammed), [support vector machines](/introduction-to-support-vector-machines-svms), [trees and forests](/from-branches-to-forests-decision-trees-and-random-forests-in-python) and [boosting](/boosting-adaboost-and-gradient-boosting).

**Problem 12 (standard).** Four training points have two features. Feature 1 ranges from 0 to 1 and feature 2 from 0 to 100. The points A = (0.1, 50) and D = (0.2, 40) are red, and B = (0.9, 52) and C = (0.85, 58) are blue. Classify the query q = (0.15, 53) by 1-NN and 3-NN with Euclidean distance, first on the raw features and then after dividing each feature by its range.

> [!SOLUTION] Show solution
>
> 1. Raw distances from q: A is $\sqrt{0.05^2 + 3^2} \approx 3.0004$ away, B $1.25$, C $\approx 5.0488$ and D $\approx 13.0001$. The nearest point is B, so 1-NN says blue; the three nearest are B, A and C, so 3-NN also says blue.
> 2. After dividing feature 2 by 100, the distances are A $\approx 0.0583$, B $\approx 0.7501$, C $\approx 0.7018$ and D $\approx 0.1393$. Now 1-NN picks A and says red, and the three nearest, A, D and C, vote red.
> 3. On the raw features, feature 2 decides almost every distance, because its differences are a hundred times larger. The query is very close to the red points in feature 1, and that only shows after scaling. Every distance-based method needs its features scaled first; see [scaling for k-NN](/k-nearest-neighbours#scaling).

**Problem 13 (standard).** In a spam filter, 40% of the training emails are spam. The word "free" appears in 50% of spam and 10% of ham; the word "meeting" in 10% of spam and 40% of ham. Under the naive assumption, classify an email that contains both words, ignoring all other words. What goes wrong if "meeting" had never appeared in a spam email, and how is it fixed?

> [!SOLUTION] Show solution
>
> 1. The unnormalised posterior scores are
>
>    $$
>    \begin{aligned}
>    \text{spam}: \; 0.4 \times 0.5 \times 0.1 &= 0.02,\\
>    \text{ham}: \; 0.6 \times 0.1 \times 0.4 &= 0.024.
>    \end{aligned}
>    $$
>
> 2. So $P(\text{spam} \mid \text{words}) = 0.02/(0.02 + 0.024) \approx 0.4545$, and the email is classified as ham.
> 3. A word never seen in spam gets the estimate $P(\text{meeting} \mid \text{spam}) = 0$, which makes the whole spam product 0, whatever the other words say. Laplace smoothing adds 1 to every count, so no estimate is ever 0. Real filters also add logarithms instead of multiplying many small probabilities, which would underflow. See [Laplace smoothing](/naive-bayes-have-you-been-spammed#smoothing).

**Problem 14 (standard).** A tree node holds 10 examples, 5 positive and 5 negative. Split 1 sends 4 positives and 1 negative left and the rest right. Split 2 sends 5 positives and 3 negatives left and 2 negatives right. For both splits, compute the decrease in Gini impurity and the information gain in bits. Which split does each criterion choose?

> [!SOLUTION] Show solution
>
> 1. A node whose share of positives is $p$ has Gini impurity $2p(1 - p)$ and entropy $H(p) = -p\log_2 p - (1 - p)\log_2(1 - p)$. The parent has Gini 0.5 and entropy 1 bit.
> 2. Split 1: both children have $p = 0.8$ or $0.2$, Gini $0.32$ and entropy $\approx 0.7219$. The Gini decrease is $0.5 - 0.32 = 0.18$ and the information gain $\approx 0.2781$ bits.
> 3. Split 2: the left child (8 examples, $p = 5/8$) has Gini $0.46875$ and entropy $\approx 0.9544$, and the right child is pure. Weighting by size, $8/10$ of each:
>
>    $$
>    \begin{aligned}
>    \Delta G &= 0.5 - 0.8 \times 0.46875\\
>    &= 0.125,\\
>    \text{IG} &\approx 1 - 0.8 \times 0.9544\\
>    &\approx 0.2365.
>    \end{aligned}
>    $$
>
> 4. Both criteria prefer split 1. Split 2 makes one pure node, but it is small, and the large node left behind is still mixed. See [entropy and Gini impurity](/from-branches-to-forests-decision-trees-and-random-forests-in-python#impurity).

**Problem 15 (standard).** A linear SVM has $\mathbf w = (3, 4)$ and $b = -5$. How wide is its margin? For each of these positive points, compute $y f(\mathbf x)$ with $f(\mathbf x) = \mathbf w^\top \mathbf x + b$, and its hinge loss $\max(0, 1 - y f(\mathbf x))$: (1, 1), (1, 0) and (1, 0.5).

> [!SOLUTION] Show solution
>
> 1. $\lVert \mathbf w \rVert = 5$, so the margin, the gap between $f = 1$ and $f = -1$, is $2/\lVert \mathbf w \rVert = 0.4$ wide.
> 2. (1, 1): $f = 3 + 4 - 5 = 2$, so $yf = 2$ and the hinge loss is 0. The point is correctly classified and outside the margin, at distance $2/5 = 0.4$ from the boundary.
> 3. (1, 0): $f = 3 - 5 = -2$. The point is on the wrong side, and its hinge loss is $1 - (-2) = 3$.
> 4. (1, 0.5): $f = 3 + 2 - 5 = 0$. The point lies on the boundary itself, and its hinge loss is 1.
> 5. Points with $yf < 1$ pay a loss and become support vectors of the soft-margin solution; a point with $yf > 1$ could be moved or removed without changing it. See [the hinge loss](/introduction-to-support-vector-machines-svms#hinge).

**Problem 16 (interview).** Each tree of a forest has prediction variance $\sigma^2 = 4$ at some point, and any two trees are correlated with $\rho = 0.25$. What is the variance of the average of $B = 100$ trees, and its limit as $B$ grows? In a bootstrap sample of $n = 100$ rows, what fraction of the rows is left out on average, and what are those rows used for?

> [!SOLUTION] Show solution
>
> 1. The variance of an average of $B$ equally correlated estimators is
>
>    $$
>    \begin{aligned}
>    \rho\sigma^2 + \frac{(1 - \rho)\sigma^2}{B} &= 1 + \frac{3}{100}\\
>    &= 1.03.
>    \end{aligned}
>    $$
>
> 2. As $B$ grows, the second term vanishes and the variance falls to $\rho\sigma^2 = 1$. More trees cannot remove the correlated part, so random forests lower $\rho$ by letting each split choose among a random subset of the features.
> 3. One draw misses a given row with probability $1 - 1/n$, so all $n$ draws miss it with probability $(1 - 1/n)^n = 0.99^{100} \approx 0.366$, close to the limit $e^{-1} \approx 0.368$.
> 4. These out-of-bag rows give every tree a validation set it never trained on, and averaging their predictions gives the out-of-bag score. See [bagging](/from-branches-to-forests-decision-trees-and-random-forests-in-python#bagging) and [the out-of-bag score](/from-branches-to-forests-decision-trees-and-random-forests-in-python#oob).

**Problem 17 (standard).** In AdaBoost, the current weak learner has weighted error $\varepsilon = 0.2$. Compute its vote $\alpha = \tfrac12 \ln\big((1 - \varepsilon)/\varepsilon\big)$. By what factors are the weights of the misclassified and of the correctly classified examples multiplied, and what share of the total weight do the misclassified examples hold after normalising?

> [!SOLUTION] Show solution
>
> 1. $\alpha = \tfrac12 \ln(0.8/0.2) = \tfrac12 \ln 4 = \ln 2 \approx 0.6931$.
> 2. Misclassified weights are multiplied by $e^{\alpha} = 2$ and correct ones by $e^{-\alpha} = 0.5$.
> 3. The misclassified examples then hold $0.2 \times 2 = 0.4$ and the others $0.8 \times 0.5 = 0.4$, so after normalising the misclassified share is $0.4/0.8 = 0.5$.
> 4. The share is one half for every $\varepsilon$, because $\varepsilon e^{\alpha} = (1 - \varepsilon)e^{-\alpha} = \sqrt{\varepsilon(1 - \varepsilon)}$. On the new weights the last learner is no better than a coin toss, so the next learner has to find something new. See [AdaBoost](/boosting-adaboost-and-gradient-boosting#adaboost).

<details><summary>Check Problems 12 and 14 in scikit-learn</summary>

```python title="classical_check.py"
import numpy as np
from sklearn.neighbors import KNeighborsClassifier
from sklearn.tree import DecisionTreeClassifier

X = np.array([[0.1, 50], [0.9, 52], [0.85, 58], [0.2, 40]])   # A, B, C, D
y = np.array(["red", "blue", "blue", "red"])
q = np.array([[0.15, 53]])
rng = np.array([1, 100])                       # the ranges of the two features
for k in (1, 3):
    raw = KNeighborsClassifier(n_neighbors=k).fit(X, y).predict(q)[0]
    scaled = KNeighborsClassifier(n_neighbors=k).fit(X / rng, y).predict(q / rng)[0]
    print(f"{k}-NN: raw features {raw}, scaled features {scaled}")

# column a makes split 1 of Problem 14, column b makes split 2
Xs = np.array([[1, 1]] * 4 + [[0, 1], [1, 1], [0, 1], [0, 1], [0, 0], [0, 0]])
ys = np.array([1] * 5 + [0] * 5)               # five positives, then five negatives
for crit in ("gini", "entropy"):
    stump = DecisionTreeClassifier(max_depth=1, criterion=crit, random_state=0)
    t = stump.fit(Xs, ys).tree_
    n, imp = t.n_node_samples, t.impurity
    drop = imp[0] - (n[1] * imp[1] + n[2] * imp[2]) / n[0]
    print(f"{crit}: splits on column {'ab'[t.feature[0]]}, impurity falls by {drop:.4f}")
```

```text output-of="classical_check.py"
1-NN: raw features blue, scaled features red
3-NN: raw features blue, scaled features red
gini: splits on column a, impurity falls by 0.1800
entropy: splits on column a, impurity falls by 0.2781
```

</details>

> [!NOORAL] Practice in Nooral
> - [The pump that hums wrong](nooral:challenge/nn-ch-pumps) asks for a nearest-neighbour or naive Bayes model on pump sensors, scored by F1 on hidden pumps.
> - [A fault checklist for the night shift](nooral:challenge/tr-ch-pumps) wants a tree small enough to print as a checklist and still accurate.
> - [The chequered trial field](nooral:challenge/sv-ch-plots) needs a kernel; pick the kernel and its parameters by cross-validation.
> - [Trees and ensembles](nooral:course/tr-course) revises trees, bagging, forests and boosting in order.

<Quiz id="q3" />

## Unsupervised learning {#unsupervised}

These problems come from [clustering](/unleashing-hidden-patterns-an-introduction-to-unsupervised-learning) and [PCA](/pca-and-dimensionality-reduction).

**Problem 18 (standard).** Run k-means with $k = 2$ on the six numbers 1, 2, 3, 8, 9 and 10, starting from the centroids 1 and 2. After each assignment step and each update step, compute the inertia, the sum of squared distances from each point to its assigned centroid. Why can the inertia never go up?

> [!SOLUTION] Show solution
>
> 1. Assignment: 1 goes to the centroid 1, and 2, 3, 8, 9, 10 go to the centroid 2. The inertia is $0 + (0 + 1 + 36 + 49 + 64) = 150$.
> 2. Update: the centroids move to the means, 1 and $32/5 = 6.4$. The inertia becomes $19.36 + 11.56 + 2.56 + 6.76 + 12.96 = 53.2$.
> 3. Assignment: 2 and 3 are now closer to 1 than to 6.4. The clusters are {1, 2, 3} and {8, 9, 10}, and the inertia is $(0 + 1 + 4) + (2.56 + 6.76 + 12.96) = 27.28$.
> 4. Update: the centroids move to 2 and 9 and the inertia falls to $2 + 2 = 4$. The next assignment changes nothing, so the algorithm has converged (Figure 2).
> 5. In the assignment step each point moves to its nearest centroid, so its term cannot grow. In the update step the mean is the point that minimises the sum of squared distances to a fixed group of points, so no cluster's term can grow. Since there are finitely many ways to split the points, the algorithm stops. It stops at a local minimum, which is why the starting centroids matter and why k-means++ spreads them out. See [Lloyd's algorithm](/unleashing-hidden-patterns-an-introduction-to-unsupervised-learning#kmeans).

![Four number lines from 0 to 11, one per step of k-means on the points 1, 2, 3, 8, 9 and 10. Step 1, assign with centroids 1 and 2: point 1 is blue and the other five are orange, inertia 150. Step 2, update: the orange centroid moves to 6.4, inertia 53.2. Step 3, assign: points 2 and 3 turn blue, inertia 27.28. Step 4, update: the centroids move to 2 and 9, inertia 4.](figures/kmeans-steps.svg)

*Figure 2. Lloyd's algorithm on six numbers. The inertia falls at every step: 150, 53.2, 27.28 and 4.*

**Problem 19 (standard).** For the final clustering {1, 2, 3} and {8, 9, 10}, compute the silhouette of the point 3.

> [!SOLUTION] Show solution
>
> 1. The mean distance from 3 to the other points of its own cluster is $a = (2 + 1)/2 = 1.5$.
> 2. The mean distance from 3 to the points of the other cluster is $b = (5 + 6 + 7)/3 = 6$.
> 3. The silhouette is $s = (b - a)/\max(a, b) = 4.5/6 = 0.75$. Values near 1 mean a point sits well inside its cluster, values near 0 mean it is on a border, and negative values suggest the wrong cluster. See [the silhouette](/unleashing-hidden-patterns-an-introduction-to-unsupervised-learning#choosing-k).

**Problem 20 (standard).** Run DBSCAN with $\varepsilon = 1.5$ and minPts = 3, where a point counts itself, on the six points 1, 2, 3, 4, 7 and 12. Label each point as core, border or noise, and give the clusters.

> [!SOLUTION] Show solution
>
> 1. The neighbourhoods within 1.5 are: 1 has {1, 2}, 2 has {1, 2, 3}, 3 has {2, 3, 4}, 4 has {3, 4}, 7 has {7} and 12 has {12}.
> 2. Only 2 and 3 have at least three points in their neighbourhood, so they are the core points.
> 3. The points 1 and 4 are not core, but each lies in a core point's neighbourhood, so they are border points. The points 7 and 12 are noise.
> 4. There is one cluster, {1, 2, 3, 4}. Only core points extend a cluster; a border point joins one but does not pass the membership on. See [DBSCAN](/unleashing-hidden-patterns-an-introduction-to-unsupervised-learning#dbscan).

**Problem 21 (standard).** Two features measured in the same units have the covariance matrix $\Sigma = \begin{pmatrix} 2 & 1 \\ 1 & 2 \end{pmatrix}$. Find the principal components, their variances, and the share of the variance that the first component explains.

> [!SOLUTION] Show solution
>
> 1. The eigenvalues solve $(2 - \lambda)^2 - 1 = 0$, so they are 3 and 1.
> 2. The first principal component is $(1, 1)/\sqrt 2$ with variance 3, and the second is $(1, -1)/\sqrt 2$ with variance 1.
> 3. The first component explains $3/(3 + 1) = 0.75$ of the variance.
> 4. If the two features were in different units, the one with the larger numbers would dominate the first component, so standardise them first. See [explained variance](/pca-and-dimensionality-reduction#explained-variance).

**Problem 22 (interview).** Which clustering method would you choose, and why? (a) Two interleaved crescent shapes with scattered noise points. (b) Customer groups that overlap, where you want each customer's probability of belonging to each group. (c) A few hundred points, where you want to see the groupings at every scale before you choose how many clusters there are.

> [!SOLUTION] Show solution
>
> 1. (a) DBSCAN. It finds clusters of any shape as dense regions and labels scattered points as noise. k-means cuts the plane into convex cells around centroids and splits each crescent.
> 2. (b) A Gaussian mixture fitted by EM. It gives soft memberships and elliptical clusters, and the BIC helps choose the number of components.
> 3. (c) Agglomerative hierarchical clustering with a dendrogram, cut at the height you choose. The linkage matters: single linkage follows chains, and Ward's linkage makes compact groups. See [hierarchical clustering](/unleashing-hidden-patterns-an-introduction-to-unsupervised-learning#hierarchical).

The program below repeats Problems 18, 19 and 20 by hand in NumPy and with scikit-learn.

```python title="lloyd.py"
import numpy as np
from sklearn.cluster import DBSCAN, KMeans
from sklearn.metrics import silhouette_samples

x = np.array([1.0, 2, 3, 8, 9, 10])
c = np.array([1.0, 2.0])                                # the two starting centroids
for _ in range(2):
    a = np.argmin(np.abs(x[:, None] - c), axis=1)       # assign: nearest centroid
    print(f"assign: inertia {np.sum((x - c[a]) ** 2):.2f}")
    c = np.array([x[a == j].mean() for j in range(2)])  # update: mean of each cluster
    J = np.sum((x - c[a]) ** 2)
    print(f"update: centroids {c[0]:.1f} and {c[1]:.1f}, inertia {J:.2f}")

km = KMeans(n_clusters=2, init=np.array([[1.0], [2.0]]), n_init=1).fit(x[:, None])
print("scikit-learn centroids:", km.cluster_centers_.ravel(), f"inertia {km.inertia_:.2f}")
print(f"silhouette of 3: {silhouette_samples(x[:, None], km.labels_)[2]:.4f}")

pts = np.array([[1.0], [2], [3], [4], [7], [12]])
db = DBSCAN(eps=1.5, min_samples=3).fit(pts)
print("DBSCAN labels:", db.labels_, "core points:", pts[db.core_sample_indices_].ravel())
```

```text output-of="lloyd.py"
assign: inertia 150.00
update: centroids 1.0 and 6.4, inertia 53.20
assign: inertia 27.28
update: centroids 2.0 and 9.0, inertia 4.00
scikit-learn centroids: [2. 9.] inertia 4.00
silhouette of 3: 0.7500
DBSCAN labels: [ 0  0  0  0 -1 -1] core points: [2. 3.]
```

> [!NOORAL] Practice in Nooral
> - [Three dials for the control room](nooral:challenge/un-ch-dials) gives you many correlated sensor columns; reduce them with PCA before the classifier and see whether the score holds.
> - [Unsupervised learning](nooral:course/un-course) revises k-means, hierarchical clustering, DBSCAN, mixtures and PCA.

<Quiz id="q4" />

## Deep learning {#deep}

These problems come from [neural networks](/neural-nets-the-talk-of-the-town), [training deep networks](/training-deep-networks), [CNNs](/cnns-the-eyes-of-ml), [RNNs](/rnns-neural-nets-in-time), [attention](/attention-and-transformers) and [language models](/language-models-and-tokenization).

**Problem 23 (warm-up).** Count the trainable parameters of (a) a fully connected 64-32-10 network and (b) a convolution layer with 3 × 3 kernels, 3 input channels and 16 output channels, biases included. Then give the output width when a 28 × 28 image passes through a 5 × 5 convolution with stride 1 and no padding, and through one with stride 2 and padding 2.

> [!SOLUTION] Show solution
>
> 1. (a) The first layer has $64 \times 32 + 32 = 2080$ parameters and the second $32 \times 10 + 10 = 330$, so the network has 2410.
> 2. (b) Each of the 16 filters has $3 \times 3 \times 3 = 27$ weights and one bias, so the layer has $16 \times 28 = 448$ parameters, whatever the size of the image. Weight sharing is the reason.
> 3. The output width is $\lfloor (n + 2p - k)/s \rfloor + 1$. With stride 1 and no padding it is $28 - 5 + 1 = 24$; with stride 2 and padding 2 it is $\lfloor 27/2 \rfloor + 1 = 14$. See [the output size](/cnns-the-eyes-of-ml#output-size).

**Problem 24 (standard).** A softmax layer gives the logits $\mathbf z = (2, 1, 0)$, and the true class is the first. Compute the probabilities, the cross-entropy loss and its gradient with respect to $\mathbf z$. Then derive the general result $\partial L/\partial z_j = p_j - y_j$.

> [!SOLUTION] Show solution
>
> 1. $e^2 \approx 7.389$, $e^1 \approx 2.718$ and $e^0 = 1$ add up to about $11.107$, so $\mathbf p \approx (0.6652, 0.2447, 0.0900)$.
> 2. The loss is $-\ln 0.6652 \approx 0.4076$.
> 3. For the true class $k$, $L = -\ln p_k$, and
>
>    $$
>    \begin{aligned}
>    L &= -z_k + \ln \textstyle\sum_i e^{z_i},\\
>    \frac{\partial L}{\partial z_j} &= -y_j + \frac{e^{z_j}}{\sum_i e^{z_i}} = p_j - y_j,
>    \end{aligned}
>    $$
>
>    where $y_j$ is 1 for $j = k$ and 0 otherwise.
> 4. Here the gradient is $(-0.3348, 0.2447, 0.0900)$. Its entries add up to 0, because the probabilities and the one-hot label both add up to 1. See [the softmax and cross-entropy gradient](/neural-nets-the-talk-of-the-town#softmax-ce).

**Problem 25 (standard).** A ReLU layer has 256 inputs. What standard deviation does He initialisation give its weights? With dropout probability 0.2 and inverted dropout, by what factor are the surviving activations scaled during training, and what happens at test time?

> [!SOLUTION] Show solution
>
> 1. He initialisation draws weights with variance $2/n_{\text{in}} = 2/256$, so the standard deviation is $\sqrt{1/128} \approx 0.0884$. The factor 2 makes up for ReLU setting about half of its inputs to zero, which halves the variance passed on.
> 2. Inverted dropout keeps each unit with probability $0.8$ and divides the survivors by it, a factor of $1/0.8 = 1.25$, so the expected activation does not change.
> 3. At test time nothing is dropped and nothing is scaled; in PyTorch, `model.eval()` switches dropout off. See [initialisation](/training-deep-networks#init) and [dropout](/training-deep-networks#dropout).

**Problem 26 (standard).** Compute scaled dot-product attention for one query $\mathbf q = (1, 0, 1, 0)$ over two keys $\mathbf k_1 = (1, 0, 1, 0)$ and $\mathbf k_2 = (0, 1, 0, 1)$ with values $\mathbf v_1 = (10, 0)$ and $\mathbf v_2 = (0, 10)$. Why divide by $\sqrt{d_k}$?

> [!SOLUTION] Show solution
>
> 1. Here $d_k = 4$ and $\sqrt{d_k} = 2$. The dot products are $\mathbf q \cdot \mathbf k_1 = 2$ and $\mathbf q \cdot \mathbf k_2 = 0$, so the scaled scores are 1 and 0.
> 2. The softmax gives the weights $e/(e + 1) \approx 0.7311$ and $1/(e + 1) \approx 0.2689$.
> 3. The output is $0.7311\,\mathbf v_1 + 0.2689\,\mathbf v_2 \approx (7.311, 2.689)$.
> 4. If the entries of $\mathbf q$ and $\mathbf k$ are independent with mean 0 and variance 1, their dot product has variance $d_k$. Large scores push the softmax towards a one-hot output, where its gradients are close to zero. Dividing by $\sqrt{d_k}$ brings the variance back to 1. See [why divide by √dₖ](/attention-and-transformers#scaling).

**Problem 27 (interview).** In a recurrent network, suppose the gradient flowing back one time step is multiplied by a constant factor of 0.9, or of 1.1. By how much is the gradient from 20 steps back scaled in each case? How do LSTMs and gradient clipping each deal with the problem?

> [!SOLUTION] Show solution
>
> 1. $0.9^{20} \approx 0.1216$ and $1.1^{20} \approx 6.7275$. The effect grows exponentially with the distance, so over long sequences gradients vanish or explode.
> 2. An LSTM updates its cell state by addition, $c_t = f_t \odot c_{t-1} + i_t \odot g_t$. Along the cell path the gradient is multiplied by the forget activations $f_t$, which the network can keep close to 1, so information and gradients survive many steps.
> 3. Gradient clipping rescales the gradient whenever its norm exceeds a threshold. It stops exploding gradients but does nothing for vanishing ones. See [vanishing and exploding gradients](/rnns-neural-nets-in-time#vanishing).

**Problem 28 (standard).** A language model assigns the probabilities 0.5, 0.25, 0.125 and 0.5 to the four tokens of a test sentence. What are its cross-entropy in bits per token and its perplexity? What perplexity does a model get if it spreads probability evenly over a vocabulary of 50,000 tokens?

> [!SOLUTION] Show solution
>
> 1. The negative base-2 logarithms are 1, 2, 3 and 1 bits, so the cross-entropy is $7/4 = 1.75$ bits per token.
> 2. The perplexity is $2^{1.75} \approx 3.364$. In natural units the cross-entropy is $1.75 \ln 2 \approx 1.2130$ nats, and $e^{1.2130}$ is the same 3.364.
> 3. A uniform model gives every token probability $1/50000$, so its perplexity is exactly 50,000. Perplexity is the number of equally likely choices that would cause the same surprise. See [perplexity](/language-models-and-tokenization#perplexity).

The program below checks Problem 24 by central differences, as [the neural-networks chapter](/neural-nets-the-talk-of-the-town#gradient-check) does for every derived gradient.

```python title="softmax_check.py"
import numpy as np

def loss(z, y):                        # cross-entropy of softmax(z) for the true class y
    z = z - z.max()                    # a shift for safety; the softmax does not change
    return -(z[y] - np.log(np.exp(z).sum()))

z, y = np.array([2.0, 1.0, 0.0]), 0
p = np.exp(z) / np.exp(z).sum()
grad = p - np.eye(3)[y]                # the derived gradient p - y
h = 1e-5
num = np.array([(loss(z + h * e, y) - loss(z - h * e, y)) / (2 * h) for e in np.eye(3)])
print("softmax  :", np.round(p, 4))
print(f"loss     : {loss(z, y):.4f}")
print("p - y    :", np.round(grad, 4))
print("numerical:", np.round(num, 4))
print(f"largest difference: {np.abs(grad - num).max():.1e}")
```

```text output-of="softmax_check.py"
softmax  : [0.6652 0.2447 0.09  ]
loss     : 0.4076
p - y    : [-0.3348  0.2447  0.09  ]
numerical: [-0.3348  0.2447  0.09  ]
largest difference: 1.4e-12
```

> [!NOORAL] Practice in Nooral
> - [Twelve neurons for two spirals](nooral:challenge/ne-ch-spiral) limits the network's size, so the activation, the depth and the learning rate have to be chosen with care.
> - [Five thousand numbers to read a digit](nooral:challenge/cn-ch-digits) caps the parameter count, which is where weight sharing in a CNN pays off.
> - [Neural networks](nooral:course/ne-course) revises the neuron, backpropagation and the training loop.

<Quiz id="q5" />

## Reinforcement learning and responsible ML {#rl-responsible}

These problems come from [bandits and MDPs](/reinforcement-learning-bandits-and-mdps), [Q-learning and policy gradients](/reinforcement-learning-q-learning-and-policy-gradients) and [responsible machine learning](/responsible-machine-learning).

**Problem 29 (warm-up).** An agent receives the rewards 1, 0, 0 and 10 on four steps, and then the episode ends. With discount $\gamma = 0.9$, what is the return from the first step, and from the second?

> [!SOLUTION] Show solution
>
> 1. $G_0 = 1 + 0.9 \times 0 + 0.81 \times 0 + 0.729 \times 10 = 8.29$.
> 2. $G_1 = 0 + 0.9 \times 0 + 0.81 \times 10 = 8.1$.
> 3. The recursion $G_0 = r_1 + \gamma G_1 = 1 + 0.9 \times 8.1 = 8.29$ agrees. See [returns and discounting](/reinforcement-learning-bandits-and-mdps#returns).

**Problem 30 (standard).** An agent in state $s$ takes action $a$, receives $r = 1$ and lands in $s'$. The current estimates are $Q(s, a) = 2$, the largest $Q(s', \cdot)$ is 5, and the action that the ε-greedy policy actually takes next in $s'$ has $Q(s', a') = 3$. With $\alpha = 0.5$ and $\gamma = 0.9$, compute the Q-learning update and the SARSA update of $Q(s, a)$.

> [!SOLUTION] Show solution
>
> 1. Q-learning uses the best next action: the target is $1 + 0.9 \times 5 = 5.5$, the TD error $5.5 - 2 = 3.5$, and the new estimate $2 + 0.5 \times 3.5 = 3.75$.
> 2. SARSA uses the action actually taken: the target is $1 + 0.9 \times 3 = 3.7$, the TD error $1.7$, and the new estimate $2 + 0.5 \times 1.7 = 2.85$.
> 3. Q-learning learns the values of the greedy policy while it explores (off-policy). SARSA learns the values of the policy it follows, exploration included (on-policy), which is why it keeps away from [the cliff edge](/reinforcement-learning-q-learning-and-policy-gradients#cliff). See [SARSA and Q-learning](/reinforcement-learning-q-learning-and-policy-gradients#sarsa-q).

**Problem 31 (warm-up).** An ε-greedy agent with $\varepsilon = 0.1$ plays a bandit with 4 arms. When it explores, it picks an arm uniformly at random, possibly the greedy one. How often does it pull the current greedy arm, and how often each of the others?

> [!SOLUTION] Show solution
>
> 1. The greedy arm is pulled with probability $0.9 + 0.1/4 = 0.925$, and each other arm with $0.1/4 = 0.025$.
> 2. With a fixed $\varepsilon$ the agent keeps pulling the other arms $3 \times 0.025 = 0.075$ of the time forever, so its regret grows linearly. Letting $\varepsilon$ decay, or using [UCB1](/reinforcement-learning-bandits-and-mdps#ucb) or [Thompson sampling](/reinforcement-learning-bandits-and-mdps#thompson), does better. See [ε-greedy exploration](/reinforcement-learning-bandits-and-mdps#epsilon-greedy).

**Problem 32 (standard).** A loan model approves 60 of 200 applicants in group A and 20 of 100 in group B. In group A, 80 applicants would repay, and the model approves 56 of them; in group B, 30 would repay, and the model approves 15 of them. Compute the demographic-parity difference and the equal-opportunity difference, the gap in true positive rates. Could a perfect classifier have a parity difference of zero here?

> [!SOLUTION] Show solution
>
> 1. The approval rates are $60/200 = 0.3$ and $20/100 = 0.2$, so the demographic-parity difference is $0.1$.
> 2. The true positive rates are $56/80 = 0.7$ and $15/30 = 0.5$, so the equal-opportunity difference is $0.2$.
> 3. A perfect classifier approves exactly the applicants who would repay, so its approval rates equal the base rates, $80/200 = 0.4$ and $30/100 = 0.3$. Its parity difference is $0.1$ although both true positive rates are 1. When base rates differ, no classifier that does better than chance can satisfy demographic parity and equal error rates (equal true and false positive rates) at once, and choosing among them is a decision about the application. See [measuring fairness](/responsible-machine-learning#fairness-metrics) and [why no model satisfies every criterion](/responsible-machine-learning#impossibility).

**Problem 33 (interview).** Name the kind of distribution shift in each case and say how you would detect it. (a) A spam filter trained on last year's mail meets new scam styles whose wording differs, though what counts as spam has not changed. (b) During an epidemic, the share of sick patients arriving at a clinic jumps from 1% to 10%, but each disease still shows the same symptoms. (c) After a rule change, transactions that used to be legitimate now count as fraud.

> [!SOLUTION] Show solution
>
> 1. (a) is covariate shift: the inputs' distribution $p(\mathbf x)$ changes while $P(y \mid \mathbf x)$ stays. It can be detected without labels, by comparing input distributions column by column or by training a classifier to tell old inputs from new ones.
> 2. (b) is label shift: $P(y)$ changes while $p(\mathbf x \mid y)$ stays. The share of positive predictions rises, and the precision of a fixed threshold changes; the new prior can be estimated and the threshold adjusted.
> 3. (c) is concept shift: $P(y \mid \mathbf x)$ itself changes. The inputs look the same, so only fresh labels reveal it; monitor performance on newly labelled rows and retrain. See [the three kinds of shift](/responsible-machine-learning#shift) and [drift and versioning](/ml-pipelines-leakage-and-imbalance#drift).

> [!NOORAL] Practice in Nooral
> - [Fair alarms on small loans](nooral:challenge/rb-ch-fair-loans) scores your model by F1 and also checks the gap between groups.
> - [Reinforcement learning](nooral:course/re-course) revises bandits, value iteration, Q-learning and policy gradients.
> - [Robustness, fairness and privacy](nooral:course/rb-course) revises fairness metrics, shift and attacks with their defences.

<Quiz id="q6" />

## Choosing a model and saying why {#model-choice}

Interviewers often describe a situation instead of handing over data and ask what you would try first. A good answer names a baseline, a first serious model and the reason for it, and says what result would make you change your mind. The size of the data, the type of the columns, the need to explain decisions and the cost of a prediction usually settle the first choice.

**Problem 34 (interview).** For each situation, name a first model to try and give the reason. (a) 300 labelled support tickets, each a bag of words from a vocabulary of 20,000, to be routed to 5 queues. (b) Two million rows of tabular data with numeric and categorical columns and missing values, predicting which customers leave. (c) A credit decision that must be explained to every refused applicant. (d) 5,000 labelled photographs of plant leaves in 10 disease classes. (e) A machine's temperature, recorded every minute, to be predicted an hour ahead.

> [!SOLUTION] Show solution
>
> 1. (a) A regularised linear model on TF-IDF features, such as logistic regression or a linear SVM, with multinomial naive Bayes as the baseline. With few rows and many sparse columns, a flexible model would overfit, and linear models do well in high dimensions. See [naive Bayes for text](/naive-bayes-have-you-been-spammed#multinomial).
> 2. (b) Gradient-boosted trees, such as scikit-learn's histogram gradient boosting or LightGBM, after a logistic-regression baseline. They handle mixed column types and missing values, need no scaling and are usually the strongest choice on large tables. See [histogram gradient boosting](/boosting-adaboost-and-gradient-boosting#hist-gb).
> 3. (c) A logistic regression on a few understandable features, or a shallow tree, whose reasons can be read off the model. An explanation computed afterwards for a complex model describes the model only approximately. See [what an explanation can tell you](/explaining-models#global-local).
> 4. (d) A pretrained CNN, fine-tuned, with data augmentation. Five thousand images are too few to train a large network from scratch. See [data augmentation](/cnns-the-eyes-of-ml#augmentation).
> 5. (e) First the naive forecast (the last value), then a linear model or gradient boosting on lagged values from a sliding window, and an LSTM only if those fall short. Splits must keep the future after the past. See [forecasting with sliding windows](/rnns-neural-nets-in-time#forecasting).

These are starting points. Which model wins is settled on the data, by honest validation, and the last section shows how much the winner changes from one data set to another.

## A project from question to monitoring {#checklist}

A model is one step of a project. The steps before it decide whether the score means anything, and the steps after it decide whether the model keeps working. The following checklist collects the practice of the whole series in order (Figure 3).

1. Write the question down, choose the metric, and state what each kind of error costs.
2. Audit the data: types, missing cells, duplicates, and protected attributes that must stay out of the model but are kept for checks.
3. Split first, stratified, and lock the test rows away; fit every preprocessing step on training rows, inside a pipeline.
4. Score a baseline: the majority class, the mean, or the last value.
5. Fit a simple, readable model first.
6. Validate it by cross-validation on the training rows, and look at the spread as well as the mean.
7. Read the errors: the confusion matrix and the misclassified rows themselves.
8. Check fairness across groups and robustness to shifted inputs.
9. Explain which features the model relies on, for example with [permutation importance](/explaining-models#permutation).
10. Monitor the model in use: the inputs, the share of positive predictions and, when labels arrive, the performance; retrain when they drift.

![Ten boxes in a column, joined by arrows from top to bottom. Four blue boxes come before the model: question, metric and costs; audit the data; split first, fit on training rows; score a baseline. One green box is the model: a simple, readable model. Five orange boxes come after it: cross-validate, mean and spread; read the errors; fairness and robustness; explain the model; monitor in use. A dashed arrow leads from monitor in use back to audit the data, labelled retrain when the inputs drift.](figures/checklist.svg)

*Figure 3. The project checklist. The steps before the model make its score trustworthy, and the steps after it test the model and watch it in use.*

Nooral walks through these steps on a set of 600 loan applications, about a quarter of which defaulted, with 3% of the cells missing. It runs in the browser and sends nothing anywhere. The next three problems use its numbers.

<NooralReplay input="verify/nooral/checklist.json" label="Replay the project in Nooral" />

**Problem 35 (standard).** The 150 locked test rows contain 37 defaults, the positive class. A logistic regression misses 22 defaults and raises 7 false alarms. Write the confusion matrix and compute the accuracy, the precision and recall for defaults, and the accuracy of the rule "always predict repaid".

> [!SOLUTION] Show solution
>
> 1. The model catches $37 - 22 = 15$ defaults. Of the $150 - 37 = 113$ good applicants, $113 - 7 = 106$ are correctly accepted. In scikit-learn's layout the matrix is $[[106, 7], [22, 15]]$.
> 2. The accuracy is $(106 + 15)/150 = 121/150 \approx 0.807$.
> 3. The precision is $15/22 \approx 0.682$ and the recall $15/37 \approx 0.405$.
> 4. Always predicting "repaid" scores $113/150 \approx 0.753$ and catches no defaults. The model beats this baseline by about five points of accuracy but still misses most defaults. Since a missed default is the costly error, the next step is a lower threshold or class weights, chosen on validation folds, trading precision for recall. See [thresholds and the ROC curve](/model-evaluation-and-validation#roc).

**Problem 36 (standard).** Five-fold cross-validation on the 450 training rows gave the fold accuracies 0.822, 0.778, 0.789, 0.756 and 0.844. Compute the mean and the standard deviation, dividing by 5. Is the test accuracy of Problem 35 consistent with them?

> [!SOLUTION] Show solution
>
> 1. Each fold has 90 rows, and the folds got 74, 70, 71, 68 and 76 right. The mean is $359/450 \approx 0.798$.
> 2. The deviations from the mean are about $0.024, -0.020, -0.009, -0.042$ and $0.047$; the mean of their squares is about $0.001007$, so the standard deviation is about $0.0317$.
> 3. The test accuracy 0.807 lies $0.009$ above the mean, well inside one standard deviation, so it is consistent.
> 4. An accuracy measured on 150 rows has a standard error of about $\sqrt{0.807 \times 0.193/150} \approx 0.032$. Differences of a point or two between models on this test set mean little. See [cross-validation](/model-evaluation-and-validation#cross-validation).

**Problem 37 (interview).** In use, the model flags 14.7% of the test rows as likely defaults, 15.3% of a fresh batch of applicants, and 23.3% of a batch in which incomes are a fifth lower. Nobody knows yet which of the new applicants will default. What do these numbers tell you, and what do you do next?

> [!SOLUTION] Show solution
>
> 1. The share of positive predictions needs no labels, so it can be watched from the first day. It moves when the inputs move or when the mix of classes changes.
> 2. The fresh batch matches the test rows, so nothing has changed there. The poorer batch is flagged about nine percentage points more often. Income is the feature the model relies on most (shuffling it costs 0.089 of AUC in Nooral's run), so this is input drift on the most important column.
> 3. Compare the income distributions of the old and new rows to find the cause, which may be a fault in the data pipeline or a real change. Then gather labels for the new applicants, evaluate the model on them and retrain on recent data if it has degraded.
> 4. Drift is a reason to check, and it does not by itself mean the model got worse: in Nooral's run, the accuracy on the shifted rows, measured with labels, is 0.820, slightly higher than before. See [drift and versioning](/ml-pipelines-leakage-and-imbalance#drift) and [monitoring a deployed model](/responsible-machine-learning#drift-monitoring).

> [!NOORAL] Practice in Nooral
> - [Before the first model](nooral:lesson/pr-checklist-a) goes through the question, the audit, the split and the baseline on the loans.
> - [From the first model to the first month in use](nooral:lesson/pr-checklist-b) continues with validation, errors, fairness, explanation and monitoring.
> - [Put the checklist in order](nooral:exercise/pr-x-checklist-order) shuffles the steps and asks you to number them.
> - [The baseline to beat](nooral:exercise/pr-x-baseline) asks for the accuracy of always predicting "repaid".

<Quiz id="q7" />

## A last exercise: no free lunch {#no-free-lunch}

Wolpert's [no-free-lunch theorem](/what-is-machine-learning#model-map) says that, averaged over every possible problem, all learning algorithms have the same performance on examples they have not seen. Its practical meaning is that each method's built-in assumption, such as a straight boundary, independent features, similar neighbours or axis-aligned cuts, suits some data and fails on other data. The only way to choose is to compare candidates on your own data with honest validation.

Nooral's no-free-lunch topic scores six models (naive Bayes, logistic regression, a decision tree, k-NN, an RBF SVM and a random forest) on six data sets (a noisy line, two moons, a ring around a disc, XOR, a checkerboard and the loans table) with 3-fold cross-validation. Figure 4 shows the mean accuracies.

![A table of mean cross-validated accuracies, six data sets as rows and six models as columns (naive Bayes, logistic regression, tree, k-NN, RBF SVM, random forest), with the best in each row highlighted. Noisy line: 0.800, 0.813, 0.807, 0.773, 0.787, 0.793, best logistic regression. Two moons: 0.853, 0.860, 0.887, 0.913, 0.900, 0.900, best k-NN. Ring and disc: 0.953, 0.447, 0.900, 0.973, 0.967, 0.953, best k-NN. XOR: 0.507, 0.467, 0.933, 0.927, 0.900, 0.907, best the tree. Checkerboard: 0.607, 0.500, 0.920, 0.827, 0.680, 0.860, best the tree. Loans: 0.797, 0.800, 0.720, 0.790, 0.803, 0.787, best the RBF SVM.](figures/nfl-table.svg)

*Figure 4. Six models on six data sets. Four different models top at least one row, most by one or two rows.*

<NooralReplay input="verify/nooral/no-free-lunch.json" label="Replay the comparison in Nooral" />

**Problem 38 (interview).** Using the scores in Figure 4, rank the six models on each data set, with 1 for the best. Compute the average ranks of k-NN, the decision tree and logistic regression. How many different models win at least one set? Does the model with the best average rank win everywhere? Explain logistic regression's best and worst scores.

> [!SOLUTION] Show solution
>
> 1. k-NN ranks 6, 1, 1, 2, 3 and 4 on the six sets, an average of $17/6 \approx 2.83$, the best of the six models.
> 2. The tree ranks 2, 4, 5, 1, 1 and 6, an average of $19/6 \approx 3.17$. Logistic regression ranks 1, 5, 6, 6, 6 and 2, an average of $26/6 \approx 4.33$.
> 3. Four models win a set: logistic regression the noisy line, k-NN the moons and the ring, the tree XOR and the checkerboard, and the RBF SVM the loans. Most of these wins are by one or two rows; only the tree's lead of 0.06 on the checkerboard is large. The table shows more clearly which models fail on a set (logistic regression on the ring, XOR and the checkerboard) than which one wins. k-NN has the best average rank and is still last on the noisy line, where it follows the noise.
> 4. Logistic regression draws one straight boundary. That is the right shape for the noisy line, where it scores 0.81, and the wrong one for XOR, where every straight line gets about half the points right and it scores 0.47.

The same experiment in scikit-learn, on its own generated sets and the breast-cancer table, with 5-fold cross-validation and every model behind a scaler:

```python title="nfl.py"
import numpy as np
from sklearn import datasets as ds, ensemble, linear_model, naive_bayes
from sklearn import neighbors, svm, tree
from sklearn.model_selection import cross_val_score
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import StandardScaler

U = np.random.default_rng(0).uniform(-1, 1, size=(300, 2))
sets = {"line": ds.make_classification(300, 2, n_redundant=0, n_clusters_per_class=1,
                                       flip_y=0.15, random_state=0),
        "moons": ds.make_moons(300, noise=0.3, random_state=0),
        "circles": ds.make_circles(300, noise=0.1, factor=0.5, random_state=0),
        "xor": (U, (U[:, 0] * U[:, 1] > 0).astype(int)),
        "cancer": ds.load_breast_cancer(return_X_y=True)}
models = {"NB": naive_bayes.GaussianNB(), "LR": linear_model.LogisticRegression(),
          "tree": tree.DecisionTreeClassifier(random_state=0),
          "kNN": neighbors.KNeighborsClassifier(), "SVM": svm.SVC(),
          "RF": ensemble.RandomForestClassifier(random_state=0)}
print(" " * 8 + " ".join(f"{m:>5}" for m in models))
for name, (X, y) in sets.items():
    acc = [cross_val_score(make_pipeline(StandardScaler(), m), X, y, cv=5).mean()
           for m in models.values()]
    best = list(models)[int(np.argmax(acc))]
    print(f"{name:8}" + " ".join(f"{a:5.2f}" for a in acc) + f"   best: {best}")
```

```text output-of="nfl.py"
           NB    LR  tree   kNN   SVM    RF
line     0.83  0.86  0.77  0.87  0.86  0.83   best: kNN
moons    0.82  0.83  0.90  0.91  0.92  0.92   best: RF
circles  0.98  0.46  0.96  0.99  0.99  0.97   best: SVM
xor      0.66  0.63  0.98  0.96  0.96  0.98   best: tree
cancer   0.93  0.98  0.92  0.96  0.97  0.96   best: LR
```

The best column names five different models, but on the moons, the circles and XOR the winner ties the runner-up at two decimals, and on the noisy line k-NN leads logistic regression and the SVM by 0.01. These gaps are all smaller than the standard error of an accuracy measured on 300 rows, about 0.02, so those wins mean little. Logistic regression comes first on the breast-cancer table, whose 30 columns separate the two classes almost linearly, and scores 0.46 on the circles, where no straight line helps. Gaussian naive Bayes wins nothing, but it fits each class with its own variances, which gives a round boundary, and it scores 0.98 on the circles. The large gaps, such as 0.46 against 0.99 on the circles, are the ones that show a model whose assumption does not fit the data.

**Problem 39 (open).** Change the seeds of the data, every `random_state` in the generators and the seed of `default_rng`, to 1, and the noise of the moons to 0.1. Before you run the program again, predict which winners will change and which models will stay near the bottom of each row. A model whose assumption fits the data should stay near the top whatever the seed, while the narrow wins are the likeliest to move.

> [!NOORAL] Practice in Nooral
> - [No free lunch](nooral:lesson/pr-nfl) explains the theorem and what it does and does not say about real data.
> - [No free lunch: the winner depends on the data](nooral:topic/no-free-lunch) lets you change the number of points, the folds and the seed and watch the winners move.
> - [Practice and interpretability](nooral:course/pr-course) is the course for this last part, a revision path through the project steps.

<Quiz id="q8" />
