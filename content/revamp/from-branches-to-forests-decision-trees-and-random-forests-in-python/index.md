---
title: "From Branches to Forests: Decision Trees, Bagging and Random Forests"
slug: "from-branches-to-forests-decision-trees-and-random-forests-in-python"
date: "2024-12-19T07:01:47.544Z"
updated: "2026-12-14"
description: "How a decision tree chooses its questions with entropy, information gain and Gini impurity, why a deep tree overfits and how pruning cuts it back, and how bagging and random forests average many trees into a stronger, steadier model."
tags: [machine-learning, decision-tree, random-forest, information-gain, gini-impurity, entropy, bagging, scikit-learn, python]
series: "Machine Learning with Python"
series_order: 18
teaches: [decision-tree-learning, information-gain, gini-impurity, greedy-recursive-splitting, regression-trees, overfitting-and-pruning, cost-complexity-pruning, bootstrap-sampling, bagging-variance-reduction, random-feature-selection, random-forest, out-of-bag-error, impurity-vs-permutation-importance, sklearn-classification-workflow, feature-importance]
mentions: [entropy, bias-variance-decomposition, overfitting-underfitting, kfold-cross-validation, confusion-matrix, permutation-importance, impurity-importance-bias, boosting-idea, gradient-boosting, feature-scaling-for-knn, binary-tree-traversals]
prerequisites: [probability-and-statistics-for-ml, model-evaluation-and-validation, bias-variance-and-regularization]
merged_from: [from-branches-to-forests-decision-trees-and-random-forests-in-python]
---

A decision tree predicts by asking a short series of questions about an example, each about a single feature, until it reaches an answer. Trees are easy to read and need almost no data preparation, but a deep tree memorises its training rows and changes a great deal when the data change a little. A random forest averages hundreds of trees grown on resampled data, which keeps their flexibility and removes much of the instability. This chapter covers how a tree chooses its questions, how it is grown and pruned, why averaging helps and by how much, and how to read a forest.

**Prerequisites:** [entropy and expectation](/probability-and-statistics-for-ml#entropy), [held-out evaluation and cross-validation](/model-evaluation-and-validation#cross-validation), and the [bias-variance trade-off](/bias-variance-and-regularization#decomposition). The tree vocabulary (root, internal node, leaf, depth) is the one from [the introduction to trees](/introduction-to-trees#terminology).

## A tree of yes-or-no questions {#nested-questions}

Figure 1 shows a tree for a classic small problem: given the weather on a day, did a group of friends play tennis? Each **internal node** tests one feature, each branch is one outcome of the test, and each **leaf** holds a prediction. To classify a day, start at the root and follow the matching branches down to a leaf. A sunny day with normal humidity goes left to the humidity test, then down the "normal" branch, and the tree answers yes.

![A decision tree drawn top down. The root asks about Outlook and holds 9 yes and 5 no days. Its Sunny branch leads to a Humidity node with 2 yes and 3 no; High humidity gives a leaf No with 0 yes and 3 no, Normal gives a leaf Yes with 2 yes and 0 no. The Overcast branch leads straight to a leaf Yes with 4 yes and 0 no. The Rain branch leads to a Wind node with 3 yes and 2 no; Strong wind gives a leaf No with 0 yes and 2 no, Weak gives a leaf Yes with 3 yes and 0 no.](figures/weather-tree.svg)

*Figure 1. The tree grown in this chapter from the 14 weather days. Each node shows how many yes and no days reach it.*

A tree can be read as a set of rules, one per leaf: "if the outlook is rain and the wind is strong, predict no." Geometrically, each test on a numeric feature cuts the feature space with a line (a plane, in more dimensions) parallel to an axis, so the leaves are boxes and the model predicts one value per box. For **classification** the leaf predicts its majority class, and the class shares in the leaf serve as probabilities. For **regression** the leaf predicts a number, the mean of its training targets.

Because every test compares one feature with a threshold, the scale of a feature does not matter. Converting Celsius to Fahrenheit, or taking the logarithm of an income, changes the thresholds but not which rows go left. Trees need none of the [feature scaling](/ml-feature-engineering-and-encoding#which-models) that distance-based models require.

## How mixed is a node: entropy and Gini impurity {#impurity}

A good question sends the examples of one class one way and those of the other class the other way. To score a question we need a number that is 0 for a node containing a single class and largest when the classes are evenly mixed. Two such **impurity** measures are used. Let $p_k$ be the share of class $k$ among the examples at a node.

> [!DEFINITION] Entropy and Gini impurity
> The **entropy** of a node, in bits, is
> $$
> H = -\sum_{k} p_k \log_2 p_k,
> $$
> with $0 \log_2 0$ taken as 0. The **Gini impurity** is
> $$
> G = 1 - \sum_{k} p_k^2 = \sum_k p_k (1 - p_k).
> $$

Entropy is the average number of bits needed to tell the class of an example drawn from the node, as in [the chapter on probability](/probability-and-statistics-for-ml#entropy). The Gini impurity is the probability that two examples drawn from the node with replacement belong to different classes.

For a node with 6 positive and 4 negative examples, $p = 0.6$ and $0.4$:

$$
\begin{aligned}
H &= -(0.6 \log_2 0.6 + 0.4 \log_2 0.4) = 0.971,\\
G &= 1 - (0.36 + 0.16) = 0.48.
\end{aligned}
$$

With two classes and $p$ the share of the first, $G = 2p(1-p)$. Both measures are 0 for a pure node and largest at $p = 0.5$, where $H = 1$ bit and $G = 0.5$. With $K$ equally common classes the maxima are $\log_2 K$ and $1 - 1/K$.

![Three curves over the share p of one class, from 0 to 1. Entropy in bits rises from 0 to 1 at p = 0.5 and falls back to 0. Gini impurity is a lower arch that peaks at 0.5. The misclassification error is a tent of two straight lines meeting at 0.5. A marker at p = 0.6 shows entropy 0.971 and Gini 0.48.](figures/impurity.svg)

*Figure 2. Entropy, Gini impurity and misclassification error for two classes. The first two are curved; the error is made of two straight lines.*

Figure 2 also draws a third candidate, the **misclassification error** $1 - \max_k p_k$, the error of predicting the majority class. It looks natural but works badly for growing trees, for a reason the [greedy search](#greedy) makes visible.

In practice the choice between entropy and Gini rarely changes the tree much. For two classes, the entropy and twice the Gini impurity are equal at $p = 0$, $0.5$ and $1$ and never differ by more than 0.11, so the two measures usually rank candidate splits the same way. Gini avoids a logarithm and is scikit-learn's default (`criterion="gini"`); `criterion="entropy"` selects entropy.

<Quiz id="q1" />

## Information gain on the weather table {#information-gain}

The quality of a question is how much it lowers the impurity. Splitting a node $S$ on a feature $A$ produces children $S_v$, one per value $v$ of $A$, and the impurity after the split is the children's impurities weighted by their sizes.

> [!DEFINITION] Information gain
> $$
> \text{IG}(S, A) = H(S) - \sum_{v} \frac{|S_v|}{|S|}\, H(S_v).
> $$
> With the Gini impurity in place of $H$ the same difference is called the Gini decrease.

Here is the table behind Figure 1, the 14 days of J. R. Quinlan's tennis example, with three of its four features (the fourth, temperature, does not change the result).

| Day | Outlook | Humidity | Wind | Play |
|---|---|---|---|---|
| 1 | sunny | high | weak | no |
| 2 | sunny | high | strong | no |
| 3 | overcast | high | weak | yes |
| 4 | rain | high | weak | yes |
| 5 | rain | normal | weak | yes |
| 6 | rain | normal | strong | no |
| 7 | overcast | normal | strong | yes |
| 8 | sunny | high | weak | no |
| 9 | sunny | normal | weak | yes |
| 10 | rain | normal | weak | yes |
| 11 | sunny | normal | strong | yes |
| 12 | overcast | high | strong | yes |
| 13 | overcast | normal | weak | yes |
| 14 | rain | high | strong | no |

There are 9 yes and 5 no days, so the root's entropy is

$$
H(S) = -\left(\tfrac{9}{14}\log_2\tfrac{9}{14} + \tfrac{5}{14}\log_2\tfrac{5}{14}\right) = 0.940.
$$

Splitting on Outlook gives three children. Sunny has 2 yes and 3 no, so its entropy is 0.971; overcast has 4 yes and 0 no, entropy 0; rain has 3 yes and 2 no, entropy 0.971. Then

$$
\begin{aligned}
&\text{IG}(S, \text{Outlook})\\
&= 0.940 - \tfrac{5}{14}\,0.971 - \tfrac{4}{14}\cdot 0 - \tfrac{5}{14}\,0.971\\
&= 0.940 - 0.694 = 0.247.
\end{aligned}
$$

The same computation gives 0.152 for Humidity (high: 3 yes and 4 no; normal: 6 yes and 1 no) and 0.048 for Wind (weak: 6 yes and 2 no; strong: 3 and 3). Outlook has the largest gain and becomes the root.

The tree is then grown by doing the same thing again inside each child. The overcast child is pure and becomes a leaf. Among the 5 sunny days, Humidity separates the classes perfectly (high: 3 no; normal: 2 yes), a gain of the whole 0.971. Among the 5 rainy days Wind does the same (weak: 3 yes; strong: 2 no). The result is the tree of Figure 1, which fits all 14 days with 5 leaves.

<details><summary>Full program: entropy and information gain for the weather table</summary>

```python title="weather_gain.py"
from collections import Counter
from math import log2

# Quinlan's 14 days: outlook, humidity, wind and whether tennis was played
days = """sunny high weak no;sunny high strong no;overcast high weak yes
rain high weak yes;rain normal weak yes;rain normal strong no
overcast normal strong yes;sunny high weak no;sunny normal weak yes
rain normal weak yes;sunny normal strong yes;overcast high strong yes
overcast normal weak yes;rain high strong no"""
rows = [[str(i + 1)] + d.split() for i, d in enumerate(days.replace("\n", ";").split(";"))]
play = [r[-1] for r in rows]

def entropy(labels):
    n = len(labels)
    return -sum(c / n * log2(c / n) for c in Counter(labels).values())

def gain(col):
    groups = {}
    for r in rows:
        groups.setdefault(r[col], []).append(r[-1])
    rest = sum(len(g) / len(rows) * entropy(g) for g in groups.values())
    return entropy(play) - rest

print(f"H(S) = {entropy(play):.4f}")
for col, name in enumerate(["day", "outlook", "humidity", "wind"]):
    print(f"IG({name}) = {gain(col):.4f}")
```

```text output-of="weather_gain.py"
H(S) = 0.9403
IG(day) = 0.9403
IG(outlook) = 0.2467
IG(humidity) = 0.1518
IG(wind) = 0.0481
```

</details>

The program also scores the day number as if it were a feature, and that "feature" wins with a gain of 0.9403, the entire entropy of the root: each of its 14 children holds one day and is pure. The split is useless, since a new day has a number the tree has never seen. Information gain favours features with many distinct values, because more children can each be purer by chance. Identifiers, timestamps and free-text codes should be removed before a tree is grown.

> [!DEEPER] Going deeper
> Quinlan's C4.5 algorithm divides the gain by the **split information** $-\sum_v \frac{|S_v|}{|S|} \log_2 \frac{|S_v|}{|S|}$, the entropy of the partition itself, giving the **gain ratio**. For the day number the split information is $\log_2 14 = 3.807$ and the gain ratio $0.940/3.807 = 0.247$; for Outlook it is $1.577$ and $0.2467/1.577 = 0.156$. The penalty is real but here not large enough: the identifier still wins. C4.5 also keeps only tests whose gain is at least the average gain, but that rule stops a tiny split information from inflating the ratio, and here the day number is the only feature that passes it. CART, the algorithm scikit-learn implements, avoids many-way splits altogether by asking only binary questions, but an identifier with enough values can still isolate rows one group at a time. Removing such columns is the dependable fix.

**Problem.** Five days are recorded: sunny/yes, sunny/no, overcast/yes, rainy/yes, rainy/no. What is the information gain of splitting them on the weather?

> [!SOLUTION] Show solution
>
> 1. The root has 3 yes and 2 no:
>
>    $$
>    \begin{aligned}
>    H(S) &= -(0.6 \log_2 0.6\\
>    &\quad + 0.4 \log_2 0.4)\\
>    &= 0.971.
>    \end{aligned}
>    $$
>
> 2. Sunny holds one yes and one no, entropy 1. Overcast holds one yes, entropy 0. Rainy holds one yes and one no, entropy 1.
>
> 3. The weighted entropy after the split and the gain are
>
>    $$
>    \begin{aligned}
>    \tfrac{2}{5}\cdot 1 + \tfrac{1}{5}\cdot 0 + \tfrac{2}{5}\cdot 1 &= 0.8,\\
>    \text{IG} = 0.971 - 0.8 &= 0.171.
>    \end{aligned}
>    $$

<Quiz id="q2" />

## Growing the tree greedily {#greedy}

The weather features are categories. Most features are numbers, and a numeric feature offers a whole range of questions of the form $x_j \le t$, one for each threshold $t$. Only finitely many of them differ: sort the $n$ values of the feature, and any threshold between two neighbouring distinct values sends the same rows left. So each feature has at most $n - 1$ candidate thresholds, conventionally the midpoints between neighbours, and a node with $d$ features has at most $d(n-1)$ candidate questions.

The algorithm used by CART and scikit-learn grows the tree by **greedy recursive splitting**:

1. At a node, try every candidate question on every feature and compute the weighted impurity of the two children.
2. Choose the question with the lowest weighted impurity (the largest decrease) and split the node.
3. Repeat inside each child, depth first, until a stopping rule holds: the node is pure, it is at the maximum depth, it has too few rows to split, or no split lowers the impurity enough.

The recursion is a preorder walk, as in [binary tree traversals](/binary-tree-traversals): a node is decided before its children. Sorting makes the scan cheap: stepping along the sorted rows moves one row from the right child to the left, so the class counts and both impurities update in constant time per threshold.

Nooral, which runs in the browser and sends nothing anywhere, has a tree topic that runs this search on 60 points from two half-moons, 30 of each class, with two features $x_1$ and $x_2$. The root's Gini impurity is $1 - 0.5^2 - 0.5^2 = 0.5$, and the search tries 118 thresholds, 59 per feature. The best is $x_2 \le 0.01855$, which sends 22 points left (1 of class 0 and 21 of class 1) and 38 right (29 and 9):

$$
\begin{aligned}
G_L &= 1 - (\tfrac{1}{22})^2 - (\tfrac{21}{22})^2\\
&= 0.0868,\\
G_R &= 1 - (\tfrac{29}{38})^2 - (\tfrac{9}{38})^2\\
&= 0.361,\\
\tfrac{22}{60}\,G_L + \tfrac{38}{60}\,G_R &= 0.261.
\end{aligned}
$$

The finished tree of depth 3 has 4 splits and 5 leaves and puts 56 of the 60 points on the side of their own class.

<NooralReplay topic="cart-grow" input="verify/nooral/cart-grow.json" label="Watch this tree grow in Nooral" />

One of its splits shows why trees are grown with entropy or Gini and not with the error rate. A node with 29 points of class 0 and 4 of class 1 is split into children with 15 and 4 and with 14 and 0. Both children still predict class 0, so the error stays at 4 points, yet the Gini impurity falls from 0.213 to 0.191. The error rate scores this split as worthless, although it has set 14 points aside in a pure leaf and left the 4 class-1 points in a smaller node, where a later split can reach them. The reason is the shape in Figure 2. Entropy and Gini are strictly concave, so the size-weighted average of the children's impurities is below the parent's whenever the children's class shares differ. The error is linear on each side of $p = 0.5$, so a split whose children share the parent's majority class never lowers it.

Greedy search does not find the best tree. Finding the smallest tree consistent with the data is NP-complete, and a split that looks poor now may enable excellent splits below it. The XOR pattern is the standard example: neither feature alone lowers the impurity at the root, yet two levels of splits classify it perfectly.

The program below runs the scan in NumPy on scikit-learn's Breast Cancer Wisconsin data (569 tumours, 30 measurements each, 212 malignant and 357 benign) and compares its best root split with the one scikit-learn chooses.

<details><summary>Full program: the best root split by a vectorised scan</summary>

```python title="split_scan.py"
import numpy as np
from sklearn.datasets import load_breast_cancer
from sklearn.tree import DecisionTreeClassifier

data = load_breast_cancer()
X, y = data.data, data.target
n = len(y)

def best_cut(x):
    xs, ys = x[np.argsort(x)], y[np.argsort(x)]
    nl = np.arange(1, n)                      # rows left of each cut
    pl = np.cumsum(ys)[:-1] / nl              # share of class 1 on the left
    pr = (ys.sum() - pl * nl) / (n - nl)      # and on the right
    w = (nl * 2 * pl * (1 - pl) + (n - nl) * 2 * pr * (1 - pr)) / n
    w[xs[1:] == xs[:-1]] = np.inf             # no cut between equal values
    i = np.argmin(w)
    return w[i], (xs[i] + xs[i + 1]) / 2

cuts = [best_cut(X[:, j]) for j in range(X.shape[1])]
j = int(np.argmin([c[0] for c in cuts]))
print(f"{X.shape[1]} features, {X.shape[1] * (n - 1)} candidate cuts at most")
print(f"scan:    {data.feature_names[j]} <= {cuts[j][1]:.4f}, Gini {cuts[j][0]:.4f}")
t = DecisionTreeClassifier(max_depth=1).fit(X, y).tree_
w = (t.n_node_samples[1:] * t.impurity[1:]).sum() / n
print(f"sklearn: {data.feature_names[t.feature[0]]} <= {t.threshold[0]:.4f}, Gini {w:.4f}")
```

```text output-of="split_scan.py"
30 features, 17040 candidate cuts at most
scan:    worst radius <= 16.7950, Gini 0.1423
sklearn: worst radius <= 16.7950, Gini 0.1423
```

</details>

Both choose the worst (largest) tumour radius, with the same threshold of 16.795, and both lower the Gini impurity from 0.468 at the root to 0.1423.

> [!DEEPER] Going deeper
> Sorting costs $O(n \log n)$ per feature, so choosing one split costs $O(d\, n \log n)$, and since each level of the tree partitions the rows, a tree of depth $D$ costs about $O(D\, d\, n \log n)$ to grow. Hyafil and Rivest proved in 1976 that building an optimal decision tree is NP-complete, which is why the standard learners, CART and C4.5 among them, are greedy. A categorical feature with $q$ values has $2^{q-1} - 1$ binary partitions; for two classes, sorting the categories by their share of class 1 and scanning them like a number finds the best one, a result due to Breiman and colleagues. scikit-learn's trees take numeric input only, so categories are encoded first, and since version 1.3 its trees accept missing values, sending them to whichever side gives the better split. When two features tie for the best split, scikit-learn picks one by its random feature order, so `random_state` can change a tree even when no subsampling is asked for.

<Quiz id="q3" />

## A tree in scikit-learn {#sklearn-tree}

The usual classification workflow in scikit-learn is: load the data, hold out a test set, fit on the training rows, and evaluate on the test rows. The program below does this for the Iris data (150 flowers, 4 measurements, 3 species, 50 each) with a tree of depth at most 3, prints the tree as text, and classifies two new flowers.

```python title="iris_tree.py"
from sklearn.datasets import load_iris
from sklearn.metrics import confusion_matrix
from sklearn.model_selection import train_test_split
from sklearn.tree import DecisionTreeClassifier, export_text

iris = load_iris()
X_tr, X_te, y_tr, y_te = train_test_split(
    iris.data, iris.target, test_size=0.3, stratify=iris.target, random_state=0)
tree = DecisionTreeClassifier(max_depth=3, random_state=0).fit(X_tr, y_tr)

names = [f.replace(" (cm)", "") for f in iris.feature_names]
print(export_text(tree, feature_names=names))
print(f"train accuracy {tree.score(X_tr, y_tr):.4f}")
print(f"test accuracy  {tree.score(X_te, y_te):.4f}")
print(confusion_matrix(y_te, tree.predict(X_te)))

new = [[5.1, 3.5, 1.4, 0.2], [5.8, 2.7, 4.1, 1.0]]
print(iris.target_names[tree.predict(new)])
print(tree.predict_proba(new).round(4))
```

```text output-of="iris_tree.py"
|--- petal width <= 0.80
|   |--- class: 0
|--- petal width >  0.80
|   |--- petal width <= 1.75
|   |   |--- petal length <= 4.95
|   |   |   |--- class: 1
|   |   |--- petal length >  4.95
|   |   |   |--- class: 1
|   |--- petal width >  1.75
|   |   |--- petal length <= 4.85
|   |   |   |--- class: 2
|   |   |--- petal length >  4.85
|   |   |   |--- class: 2

train accuracy 0.9619
test accuracy  0.9556
[[15  0  0]
 [ 0 15  0]
 [ 0  2 13]]
['setosa' 'versicolor']
[[1.     0.     0.    ]
 [0.     0.9697 0.0303]]
```

The stratified split keeps 15 flowers of each species among the 45 test rows. The root question, petal width at most 0.80 cm, separates setosa (class 0) completely. Below it, petal width at 1.75 cm separates most versicolor from virginica. The last level shows the effect described in the previous section: both of its splits leave the same class on each side, so they change no prediction, but they lower the impurity and change the probabilities. The second new flower lands in a leaf where 0.9697 of the training flowers are versicolor.

The tree gets 43 of the 45 test flowers right; the confusion matrix shows the two misses, virginica flowers predicted as versicolor.

## Regression trees {#regression-trees}

A regression tree uses the same search with a different impurity: the squared error of the node around its mean. A leaf predicts the mean of its training targets, which is the constant with the smallest squared error, and a split is scored by how much it lowers the total squared error, which is the same as how much it lowers the size-weighted variance.

Take six points with $x = 1, 2, \dots, 6$ and targets $y = 2, 4, 3, 10, 12, 11$. At the root the mean is 7 and the squared error is $25 + 9 + 16 + 9 + 25 + 16 = 100$. The five candidate cuts give these totals:

| Cut | Left leaf | Right leaf | Squared error |
|---|---|---|---|
| $x \le 1.5$ | 2 | 4, 3, 10, 12, 11 | 70 |
| $x \le 2.5$ | 2, 4 | 3, 10, 12, 11 | 52 |
| $x \le 3.5$ | 2, 4, 3 | 10, 12, 11 | 4 |
| $x \le 4.5$ | 2, 4, 3, 10 | 12, 11 | 39.25 |
| $x \le 5.5$ | 2, 4, 3, 10, 12 | 11 | 80.8 |

The cut at 3.5 wins: the left leaf predicts 3 and the right leaf 11, each with squared error 2. A deeper tree would keep cutting, and with one point per leaf it would reproduce every training target exactly.

The prediction of a regression tree is a step function, constant inside each box. It also never leaves the range of the training targets: asked about $x = 100$, this tree answers 11, the mean of the last leaf. A tree cannot extrapolate a trend, which matters for data such as prices that grow over time.

<details><summary>Full program: the same split found by scikit-learn</summary>

```python title="regression_stump.py"
import numpy as np
from sklearn.tree import DecisionTreeRegressor

x = np.array([[1], [2], [3], [4], [5], [6]])
y = np.array([2, 4, 3, 10, 12, 11])
stump = DecisionTreeRegressor(max_depth=1).fit(x, y)
t = stump.tree_

sse = t.impurity * t.n_node_samples           # impurity is the mean squared error
print(f"cut at x <= {t.threshold[0]}")
print(f"leaf means {t.value[1, 0, 0]:.4f} and {t.value[2, 0, 0]:.4f}")
print(f"squared error: {sse[0]:.4f} at the root, {sse[1] + sse[2]:.4f} after the cut")
print(f"prediction at x = 100: {stump.predict([[100]])[0]:.4f}")
```

```text output-of="regression_stump.py"
cut at x <= 3.5
leaf means 3.0000 and 11.0000
squared error: 100.0000 at the root, 4.0000 after the cut
prediction at x = 100: 11.0000
```

</details>

With `criterion="absolute_error"` a leaf predicts the median of its targets instead, which is less sensitive to outliers.

<Quiz id="q4" />

> [!NOORAL] Practice in Nooral
> - [How mixed is a node?](nooral:lesson/tr-impurity) compares entropy and Gini on nodes you build.
> - [Every threshold weighed, split by split](nooral:lesson/tr-greedy) walks the greedy search through every candidate threshold.
> - [Score one split](nooral:exercise/tr-x-split-table) asks for the weighted impurity of each cut in a table and checks it.
> - [Regression trees: a mean in every leaf](nooral:lesson/tr-regtree) grows a regression tree and shows its step function.

## Overfitting and cost-complexity pruning {#pruning}

Left alone, the greedy search keeps splitting until every leaf is pure, and a pure leaf can hold a single training row. Such a tree scores perfectly on its training data and has learned the noise along with the signal: in the language of [the bias-variance chapter](/bias-variance-and-regularization#decomposition), it has low bias and high variance. There are two ways to stop it.

**Pre-pruning** stops growth early with hyperparameters: `max_depth`, `min_samples_split` (the fewest rows a node needs to be split), `min_samples_leaf` (the fewest rows each child must keep) and `min_impurity_decrease`. They are simple, but a stopping rule cannot see that a weak split now may enable strong splits later, the XOR problem again.

**Post-pruning** grows the full tree and then cuts back branches that do not pay for themselves. The standard method is the cost-complexity pruning of CART. Let $R(T)$ be the total impurity of a tree's leaves, each weighted by its share of the training rows, and $|T|$ its number of leaves. For a penalty $\alpha \ge 0$ the cost is

$$
R_\alpha(T) = R(T) + \alpha\,|T|.
$$

Each leaf costs $\alpha$, so a branch survives only if it lowers the impurity by more than $\alpha$ per extra leaf. Take an internal node $t$ with subtree $T_t$. Collapsing the subtree into a single leaf changes the cost from $R(T_t) + \alpha|T_t|$ to $R(t) + \alpha$, and the two are equal when

$$
g(t) = \frac{R(t) - R(T_t)}{|T_t| - 1}.
$$

For $\alpha < g(t)$ the branch is worth keeping and for $\alpha > g(t)$ it is not. The node with the smallest $g$ is the **weakest link**. Pruning it, recomputing $g$ and repeating gives a nested sequence of trees, from the full tree at $\alpha = 0$ down to the root alone, and the $\alpha$ values at which the tree changes are the only ones worth trying. The best $\alpha$ is chosen by [cross-validation](/model-evaluation-and-validation#cross-validation).

Nooral's pruning topic grows a full tree on 40 noisy half-moon points: 9 pure leaves, so $R(T) = 0$, and 81% accuracy on 300 test points. Its weakest link is a node holding 11 of the 40 points, 10 of one class and 1 of the other, whose subtree has 3 pure leaves. As a single leaf its weighted impurity would be

$$
\begin{aligned}
R(t) &= \tfrac{11}{40}\left(1 - \left(\tfrac{10}{11}\right)^2 - \left(\tfrac{1}{11}\right)^2\right) = 0.0455,\\
g(t) &= \frac{0.0455 - 0}{3 - 1} = 0.0227.
\end{aligned}
$$

![A bar chart with one bar per tree on the pruning path, ordered by the penalty alpha. Under the bars, the number of leaves falls from 9 at alpha 0 to 7 at 0.0227, 5 at 0.0234, 3 at 0.042, 2 at 0.0684 and 1 at 0.255. The bars give the test accuracy of each tree: 81%, 82%, 81%, 85%, 78% and 50%. The 3-leaf tree at alpha 0.042 is highlighted as the best.](figures/pruning-path.svg)

*Figure 3. The pruning path of the 40-point tree. Each step removes the weakest link; test accuracy peaks at 3 leaves.*

Figure 3 shows the whole path. Test accuracy is best, 85%, for the 3-leaf tree at $\alpha = 0.042$, and falls to 50% when only the root is left.

<NooralReplay topic="ccp-prune" input="verify/nooral/ccp-prune.json" label="Replay this pruning path in Nooral" />

The program below does the same on the Breast Cancer data. It grows a full tree on 70% of the rows, takes the $\alpha$ values of its pruning path, chooses one by 5-fold cross-validation on the training rows, and compares the result with the full tree and with a tree limited to depth 3.

```python title="pruning.py"
import numpy as np
from sklearn.datasets import load_breast_cancer
from sklearn.model_selection import cross_val_score, train_test_split
from sklearn.tree import DecisionTreeClassifier

X, y = load_breast_cancer(return_X_y=True)
X_tr, X_te, y_tr, y_te = train_test_split(X, y, test_size=0.3, stratify=y, random_state=0)

def report(name, m):
    print(f"{name}: {m.get_n_leaves()} leaves, depth {m.get_depth()}, "
          f"train {m.score(X_tr, y_tr):.4f}, test {m.score(X_te, y_te):.4f}")

full = DecisionTreeClassifier(random_state=0).fit(X_tr, y_tr)
report("full tree  ", full)
alphas = full.cost_complexity_pruning_path(X_tr, y_tr).ccp_alphas[:-1]
cv = [cross_val_score(DecisionTreeClassifier(ccp_alpha=a, random_state=0),
                      X_tr, y_tr, cv=5).mean() for a in alphas]
best = alphas[int(np.argmax(cv))]
print(f"{len(alphas)} alphas on the path; best by 5-fold CV: {best:.4f} ({max(cv):.4f})")
report("pruned tree", DecisionTreeClassifier(ccp_alpha=best, random_state=0).fit(X_tr, y_tr))
report("depth 3    ", DecisionTreeClassifier(max_depth=3, random_state=0).fit(X_tr, y_tr))
```

```text output-of="pruning.py"
full tree  : 16 leaves, depth 6, train 1.0000, test 0.9064
11 alphas on the path; best by 5-fold CV: 0.0088 (0.9323)
pruned tree: 6 leaves, depth 4, train 0.9774, test 0.9181
depth 3    : 8 leaves, depth 3, train 0.9799, test 0.9006
```

The full tree is perfect on its training rows and scores 0.9064 on the 171 test rows. Pruning keeps 6 of its 16 leaves and scores 0.9181, which is 2 more test rows right. The gain in accuracy is small and within the noise of one 171-row test set, but the pruned tree is far simpler; the next sections show that a single tree's real weakness is its variance. The last entry of the path is dropped because it prunes the tree down to the root.

<Quiz id="q5" />

> [!NOORAL] Practice in Nooral
> - [Depth and the smallest leaf](nooral:topic/tree-size) moves the two pre-pruning settings and shows the boundary and the test score change.
> - [Cost-complexity pruning](nooral:lesson/tr-prune) steps along a pruning path with the weakest link marked.
> - [The weakest link](nooral:exercise/tr-x-ccp-g) asks for $g(t)$ of a node and checks it.

## Bootstrap samples and bagging {#bagging}

Two full trees grown on two random halves of the same data often disagree at the root and almost everywhere below it, because a small change in the rows changes the first split and every later split depends on it. This instability is variance, and averaging reduces variance. Given many independent training sets we could average one tree from each; with one set, we simulate many.

A **bootstrap sample** draws $n$ rows from the $n$ training rows uniformly *with replacement*. Some rows appear twice or more, and others not at all. A given row is missed by one draw with probability $1 - 1/n$, so it is missing from the whole sample with probability

$$
\left(1 - \frac{1}{n}\right)^n \longrightarrow e^{-1} = 0.368 \quad (n \to \infty).
$$

The limit is close even for small $n$: with 40 rows the probability is 0.363, about 15 rows left out of each sample. So each bootstrap sample contains about 63.2% of the distinct rows, and the other 36.8% are its **out-of-bag** rows.

**Bagging** (bootstrap aggregating, Breiman 1996) grows one model on each of $B$ bootstrap samples and combines them: the average for regression, a vote for classification. scikit-learn's forests average the trees' class probabilities and predict the class with the largest average, which uses more information than counting votes.

How much does averaging help? Suppose each tree's prediction at a point has variance $\sigma^2$, and any two trees' predictions have correlation $\rho$, since they were grown from overlapping samples of the same data. The variance of the average of $B$ predictions $X_1, \dots, X_B$ is

$$
\begin{aligned}
&\operatorname{Var}\Bigl(\tfrac{1}{B}\textstyle\sum_b X_b\Bigr)\\
&= \tfrac{1}{B^2}\Bigl(\textstyle\sum_b \operatorname{Var} X_b\\
&\qquad + \textstyle\sum_{b \ne c} \operatorname{Cov}(X_b, X_c)\Bigr)\\
&= \tfrac{1}{B^2}\bigl(B\sigma^2 + B(B-1)\rho\sigma^2\bigr)\\
&= \rho\sigma^2 + \frac{1-\rho}{B}\,\sigma^2.
\end{aligned}
$$

The second term shrinks as trees are added; the first does not. With $\sigma^2 = 1$, $\rho = 0.5$ and $B = 10$ trees the variance is $0.5 + 0.05 = 0.55$, and no number of trees takes it below $\rho\sigma^2 = 0.5$. Averaging leaves the expected prediction, and therefore the bias, unchanged. Bagging helps unstable, low-bias models such as deep trees a great deal, and stable models such as linear regression or [k-nearest neighbours](/k-nearest-neighbours#k-vote) very little.

![Three curves of the variance of an average against the number of trees B, from 1 to 50, with each tree's variance equal to 1. For correlation 0 the curve falls as 1 over B towards 0. For correlation 0.3 it falls towards a floor at 0.3, and for correlation 0.6 towards a floor at 0.6. Dashed lines mark the floors.](figures/variance.svg)

*Figure 4. The variance of an average of B equally correlated predictions. Adding trees removes the second term; only lower correlation lowers the floor.*

The program below checks both results by simulation: the share of rows a bootstrap sample leaves out, and the variance of an average of 10 predictions with correlation 0.5, built as a shared random part plus an independent part for each.

<details><summary>Full program: the out-of-bag share and the variance of an average</summary>

```python title="bootstrap.py"
import numpy as np

rng = np.random.default_rng(0)
n = 1000
out = [1 - len(np.unique(rng.integers(0, n, n))) / n for _ in range(2000)]
print(f"share of rows left out: {np.mean(out):.4f}")
print(f"(1 - 1/n)^n = {(1 - 1 / n) ** n:.4f}, 1/e = {np.exp(-1):.4f}")

B, rho, reps = 10, 0.5, 200_000
shared = rng.standard_normal((reps, 1))       # the part all B estimators share
own = rng.standard_normal((reps, B))          # each estimator's own part
est = np.sqrt(rho) * shared + np.sqrt(1 - rho) * own   # variance 1, correlation rho
print(f"variance of one estimator:   {est[:, 0].var():.4f}")
print(f"variance of their average:   {est.mean(axis=1).var():.4f}")
print(f"rho + (1 - rho) / B:         {rho + (1 - rho) / B:.4f}")
```

```text output-of="bootstrap.py"
share of rows left out: 0.3679
(1 - 1/n)^n = 0.3677, 1/e = 0.3679
variance of one estimator:   0.9913
variance of their average:   0.5479
rho + (1 - rho) / B:         0.5500
```

</details>

Over 2000 bootstrap samples of 1000 rows the share left out averages 0.3679, and the simulated variance of the average, 0.5479, matches the formula's 0.55 to within sampling error.

<Quiz id="q6" />

## Random forests: decorrelating the trees {#random-forest}

The formula says that once there are enough trees, only a lower correlation $\rho$ helps further. Bagged trees are strongly correlated for a simple reason: if one feature is much stronger than the rest, nearly every bootstrap tree splits on it at the root, and the trees look alike from the top down.

A **random forest** (Breiman 2001) breaks this up. At every split of every tree it draws a random subset of $m$ of the $d$ features and searches only those. A strong feature is unavailable at many nodes, so other features get their turn and the trees become more different. Each tree is a little worse on its own, since it sometimes misses the best split, but the average improves when the drop in $\rho$ outweighs the rise in $\sigma^2$.

The recommended values for $m$ are $\sqrt{d}$ for classification and $d/3$ for regression, as given by Breiman and standard textbooks, but libraries differ. In scikit-learn, `RandomForestClassifier` uses `max_features="sqrt"`, but `RandomForestRegressor` uses `max_features=1.0`, all the features, so by default it is bagging; ask for `max_features=1/3` to get the textbook forest. With $m = d$ a random forest is exactly bagging, and with $m = 1$ each split uses a random feature. For the 30 Breast Cancer features, `"sqrt"` gives $m = 5$.

The program compares one full tree, bagging ($m = d$) and a random forest ($m = 5$), each with 300 trees. For both ensembles it also prints the accuracy of the individual trees, averaged over the 300, and how alike the trees are: the average correlation of their predicted probabilities across the test rows.

```python title="forest.py"
import numpy as np
from sklearn.datasets import load_breast_cancer
from sklearn.ensemble import RandomForestClassifier
from sklearn.model_selection import train_test_split
from sklearn.tree import DecisionTreeClassifier

X, y = load_breast_cancer(return_X_y=True)
X_tr, X_te, y_tr, y_te = train_test_split(X, y, test_size=0.3, stratify=y, random_state=0)
tree = DecisionTreeClassifier(random_state=0).fit(X_tr, y_tr)
print(f"one tree       test {tree.score(X_te, y_te):.4f}")

for name, m in [("bagged trees", None), ("random forest", "sqrt")]:
    rf = RandomForestClassifier(n_estimators=300, max_features=m, oob_score=True,
                                random_state=0).fit(X_tr, y_tr)
    P = np.array([t.predict_proba(X_te)[:, 1] for t in rf.estimators_])
    alone = ((P > 0.5) == y_te).mean()                # trees on their own
    rho = np.corrcoef(P)[np.triu_indices(len(P), 1)].mean()
    print(f"{name:14} test {rf.score(X_te, y_te):.4f}  OOB {rf.oob_score_:.4f}  "
          f"one tree {alone:.4f}  correlation {rho:.3f}")
```

```text output-of="forest.py"
one tree       test 0.9064
bagged trees   test 0.9298  OOB 0.9598  one tree 0.9145  correlation 0.830
random forest  test 0.9532  OOB 0.9673  one tree 0.9120  correlation 0.796
```

The numbers fit the picture the formula gives. Feature sampling makes the average tree slightly worse (0.9120 against 0.9145) and the trees less alike (0.796 against 0.830 across the test rows), and the forest beats bagging on the test rows, 0.9532 against 0.9298. Both ensembles beat the single tree's 0.9064 although their individual trees are about as good as it is. That across-row correlation is only a sign of a lower $\rho$: the $\rho$ of the formula is the correlation of two trees at one point over random training sets, which one data set cannot measure.

Adding trees does not make a forest overfit: the second term of the variance only shrinks, and the test error settles to a limit as $B$ grows, at a cost in time and memory. A forest can still overfit through its trees, though. Every tree is grown to pure leaves by default, so a mislabelled training row is memorised by most of the trees that see it, and averaging does not remove what the trees have learned in common. Forests resist noise better than single trees, but `min_samples_leaf`, `max_depth` and `max_features` remain the controls for noisy labels.

> [!DEEPER] Going deeper
> **Extremely randomised trees** (`ExtraTreesClassifier`, Geurts, Ernst and Wehenkel 2006) go one step further: at each split they draw one random threshold per candidate feature instead of searching for the best, and by default grow each tree on the full training set. The trees are weaker and less correlated, and training is faster because no sorting is needed. Breiman's analysis bounds a forest's generalisation error by $\bar\rho\,(1 - s^2)/s^2$, where $s$ is the strength of the individual trees and $\bar\rho$ their mean correlation, the classification counterpart of $\rho\sigma^2 + (1-\rho)\sigma^2/B$: strong trees that disagree make a good forest.

<Quiz id="q7" />

## The out-of-bag score {#oob}

Every tree in a bagged ensemble leaves out about a third of the rows, and those rows are honest test data for that tree. The **out-of-bag (OOB)** prediction for a row averages only the trees that did not see it, and the OOB score is the accuracy of these predictions over all training rows. It estimates the test accuracy without a separate validation set and without extra fits, which is why `oob_score=True` costs almost nothing.

Nooral's out-of-bag topic follows a forest on 40 half-moon rows as its trees are added. The first tree leaves 16 rows out of its sample, a little above the expected $40 \times 0.363 = 14.5$, and votes on those 16 only. After 10 trees every row has at least one out-of-bag vote, and the votes are right for 34 of the 40 rows, an OOB score of 85%. The same forest scores 90% on 300 fresh test points.

<NooralReplay topic="rf-oob" input="verify/nooral/rf-oob.json" label="Follow the out-of-bag votes in Nooral" />

In the program of the previous section the OOB scores (0.9598 and 0.9673) are close to the test scores (0.9298 and 0.9532), though higher here; the larger gap, 3 percentage points, is about 5 of the 171 test rows. Two caveats apply. Each OOB prediction comes from only about 36.8% of the trees, a smaller forest than the deployed one, which biases the estimate slightly downward when $B$ is small. And an OOB score used to choose hyperparameters is, like any validation score, no longer an unbiased estimate for the chosen model.

## Which features mattered? {#importance}

A single tree can be read; a forest of 300 trees cannot. The usual summary is a **feature importance** score per feature, and two common kinds answer different questions.

**Impurity importance**, also called mean decrease in impurity (MDI), is scikit-learn's `feature_importances_`. For each feature it adds up the impurity decreases of all the splits that use it, each weighted by the share of rows reaching the split,

$$
\text{MDI}(j) = \frac{1}{B}\sum_{\text{trees}} \sum_{t\,:\,\text{splits on } j} \frac{n_t}{n}\,\Delta i(t),
$$

and normalises the scores to sum to 1. It comes free with training, but it is measured on the training rows, so a feature earns credit for splits that only fit noise. Continuous features and features with many distinct values offer many thresholds, and deep trees use them to separate the last few rows of their leaves. Impurity importance is therefore biased towards such features.

**Permutation importance** measures how much a fitted model's score on held-out data drops when one feature's column is randomly shuffled, which breaks its link with the target while keeping its distribution. A feature the model does not use for anything that generalises scores about 0.

The program adds a column of pure random noise to the Breast Cancer data, fits a forest, and prints both importances for the four features with the largest impurity importance and for the noise column.

```python title="importance.py"
import numpy as np
from sklearn.datasets import load_breast_cancer
from sklearn.ensemble import RandomForestClassifier
from sklearn.inspection import permutation_importance
from sklearn.model_selection import train_test_split

data = load_breast_cancer()
noise = np.random.default_rng(0).random(len(data.target))     # unrelated to y
X = np.column_stack([data.data, noise])
names = list(data.feature_names) + ["noise"]
X_tr, X_te, y_tr, y_te = train_test_split(X, data.target, test_size=0.3,
                                          stratify=data.target, random_state=0)
rf = RandomForestClassifier(n_estimators=300, random_state=0).fit(X_tr, y_tr)
perm = permutation_importance(rf, X_te, y_te, n_repeats=20, random_state=0)

rank = list(np.argsort(-rf.feature_importances_))
for j in rank[:4] + [len(names) - 1]:
    print(f"{names[j]:21} rank {rank.index(j) + 1:2}  impurity "
          f"{rf.feature_importances_[j]:.4f}  permutation {perm.importances_mean[j]:+.4f}")
```

```text output-of="importance.py"
worst radius          rank  1  impurity 0.1354  permutation +0.0091
worst perimeter       rank  2  impurity 0.1216  permutation -0.0029
worst area            rank  3  impurity 0.1141  permutation +0.0056
worst concave points  rank  4  impurity 0.1125  permutation +0.0064
noise                 rank 28  impurity 0.0027  permutation +0.0000
```

The noise column receives a small but nonzero impurity importance and ranks above 3 of the real measurements, while its permutation importance is exactly 0: shuffling it changes no test prediction. The top features show the second pitfall. The largest radius, perimeter and area of a tumour are nearly the same measurement in different units, and the forest uses them interchangeably. Impurity importance splits the credit among them, and permutation importance gives each almost nothing, because when one is shuffled the model still has the other two. Neither number says that tumour size is unimportant. Correlated features have to be judged as a group, for example by permuting them together.

Both scores describe the model; neither shows that a feature causes the outcome. [The chapter on explaining models](/explaining-models#permutation) develops these tools further.

<Quiz id="q8" />

> [!NOORAL] Practice in Nooral
> - [Bagging: many trees, one vote](nooral:lesson/tr-bagging) grows trees on bootstrap samples and shows the vote smoothing the boundary.
> - [Random forests: a few features per split](nooral:topic/rf-features) changes $m$ and shows the trees becoming different.
> - [Impurity against permutation importance](nooral:topic/rf-importance) puts the two scores side by side on the same forest.
> - [A fault checklist for the night shift](nooral:challenge/tr-ch-pumps) asks for a tree-based model that reaches a target F1 score on pump readings.

## Trees and forests in practice {#in-practice}

| | One tree | Random forest |
|---|---|---|
| Reading the model | A short tree reads as rules | Through importances and [explanation tools](/explaining-models) |
| Variance | High | Much lower |
| Overfitting | Needs pruning or depth limits | More trees do not overfit; label noise still fits |
| Data preparation | No scaling; encode categories | The same |
| Boundary | Axis-parallel steps | Smoother average of steps |
| Extrapolation | None beyond the training targets | None |
| Cost | Fast | Grows with $B$; trees train in parallel (`n_jobs`) |

A single tree is the right choice when the model itself must be explained, for example as a short checklist, and a shallow tree is accurate enough. A random forest is a strong default for tabular data: it needs little tuning and gives an OOB estimate for free.

Forests reduce variance and leave bias alone, because every tree aims at the same target independently. [Boosting](/boosting-adaboost-and-gradient-boosting#gradient-boosting) attacks the bias instead: it grows small trees one after another, each fitted to the errors the ensemble still makes, and with care it is often the most accurate model on tabular data.
