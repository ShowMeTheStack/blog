---
title: "k-Nearest Neighbours and the Curse of Dimensionality"
slug: "k-nearest-neighbours"
date: "2026-12-14"
updated: "2026-12-14"
description: "k-NN predicts from the training examples closest to a query. This chapter covers the vote and its Voronoi picture, choosing k, distance metrics and scaling, weighted votes and regression, k-d and ball trees, and why nearness stops meaning much in many dimensions."
tags: [machine-learning, k-nearest-neighbours, distance-metrics, feature-scaling, kd-tree, curse-of-dimensionality, scikit-learn]
series: "Machine Learning with Python"
series_order: 15
teaches: [knn-classifier, knn-regression, voronoi-cells, choosing-k, distance-metrics-euclidean-manhattan-minkowski-cosine, feature-scaling-for-knn, weighted-knn, kd-tree, ball-tree-idea, knn-complexity, curse-of-dimensionality, lazy-vs-eager-learning]
mentions: [norms-l1-l2, cosine-similarity, vectors-and-dot-product, broadcasting, standard-minmax-robust-scaling, why-distance-models-need-scaling, filter-wrapper-embedded-selection, kfold-cross-validation, precision-recall-f1, bias-variance-decomposition, overfitting-underfitting, hyperparameter-search-grid-random, gridsearchcv, sklearn-pipelines, class-imbalance, threshold-moving, resampling-over-under, top-k-with-min-heap, binary-heap, bst-search, big-o, pca-via-svd]
prerequisites: [linear-algebra-and-calculus-for-ml, ml-feature-engineering-and-encoding, model-evaluation-and-validation, bias-variance-and-regularization]
merged_from: []
---

Most models in this series learn something from the training rows, a line or a set of weights, and could then throw the rows away. The k-nearest-neighbour method, k-NN for short, keeps the rows and learns nothing in advance. To classify a new example it finds the k training examples closest to it and lets them vote; to predict a number it averages theirs. Fix and Hodges described the nearest-neighbour rule in 1951, and it is still a strong baseline. It also raises, in the simplest possible form, the questions every distance-based method has to answer: what "close" means, how the units of each feature change it, how to find close points quickly, and why closeness loses its meaning when there are many features.

**Prerequisites:** distances and norms from [the linear algebra chapter](/linear-algebra-and-calculus-for-ml#vectors), feature scaling from [Data Preprocessing II](/ml-feature-engineering-and-encoding#scaling), cross-validation from [Evaluating Models](/model-evaluation-and-validation#cross-validation), and the bias-variance trade-off from [the regularisation chapter](/bias-variance-and-regularization#decomposition).

## One nearest neighbour and its Voronoi cells {#one-nn}

Start with the simplest version, k = 1. The training set is n labelled points $x_1, \dots, x_n$ with labels $y_1, \dots, y_n$, and training only stores them. To predict the label of a query point q, the 1-nearest-neighbour rule (1-NN) finds the training point closest to q and copies its label:

$$
\hat y(q) = y_{i^*}, \qquad i^* = \arg\min_i \lVert q - x_i \rVert.
$$

Figure 1 has seven training points in the plane, named A to G in order of their distance from a query at q = (3, 3). Four are orange triangles (A, E, F and G) and three are blue circles (B, C and D). The nearest is A = (4, 3), one unit away, so 1-NN predicts orange.

![Seven points in a square, each inside a shaded polygon, its Voronoi cell: blue for the circles B, C and D, orange for the triangles A, E, F and G. Thick black lines separate blue cells from orange ones. The query q, a cross, lies just left of A inside A's orange cell.](figures/voronoi.svg)

*Figure 1. The Voronoi cells of the seven points. The thick walls between cells of different classes form the 1-NN decision boundary.*

Each training point owns a region: the places that are closer to it than to any other training point. This region is the point's **Voronoi cell**, and the cells together tile the plane. The wall between the cells of two neighbouring points lies on the perpendicular bisector of the segment joining them, because that line is exactly the set of places equally far from both. A cell is the intersection of half-planes, one for each other point, so every cell is convex.

The 1-NN prediction at any place is the label of the cell it falls in. The decision boundary is therefore made of the walls between cells of different classes, a chain of straight pieces drawn thick in Figure 1. Inside the square of the figure the seven cells meet along 12 walls, and 7 of them separate the two classes.

Two properties follow at once. Every training point lies in its own cell, so 1-NN classifies its own training set perfectly, unless two copies of the same point carry different labels; its training error therefore says nothing about how it will do on new data. And with enough points the boundary can take any shape, because k-NN assumes no formula for it. Such a method is called **non-parametric**: what it remembers grows with the training set.

**Lazy and eager learning.** k-NN does almost all of its work at prediction time, so it is called a **lazy** learner (also instance-based or memory-based). Linear and logistic regression and decision trees are **eager** learners: they spend effort at training time building a compact model, then predict cheaply and no longer need the data. The [section on cost](#search) returns to this trade-off.

Nooral, the workbench used throughout this series, draws the same picture for 16 points in three classes; it runs entirely in your browser and sends nothing anywhere. Its 16 cells meet along 35 walls, and the 11 walls between different classes form the boundary.

<NooralReplay input="verify/nooral/voronoi.json" label="Replay these Voronoi cells in Nooral" />

> [!DEEPER] Going deeper: how complicated can the cells get?
> In the plane, the Voronoi diagram of $n \ge 3$ points is a planar graph, and Euler's formula limits its size to at most $2n - 5$ vertices and $3n - 6$ edges. Nooral's 16 points could have at most $3 \cdot 16 - 6 = 42$ walls; they have 35. In d dimensions the worst case grows like $n^{\lceil d/2 \rceil}$, which is one reason nearest-neighbour search never builds the diagram itself beyond two or three dimensions. It searches the points directly, as the [section on cost](#search) shows.

## k neighbours and a vote {#k-vote}

One neighbour is a fragile witness: a single mislabelled or unusual training point decides the prediction for its whole cell. The k-nearest-neighbour rule asks the k closest points and takes a majority vote. Write $N_k(q)$ for the set of the k training points nearest q. The share of them in class c estimates the probability of that class near q, and the prediction is the class with the largest share:

$$
\begin{aligned}
\hat P(c \mid q) &= \tfrac{1}{k}\,\bigl|\{ i \in N_k(q) : y_i = c \}\bigr|,\\
\hat y(q) &= \arg\max_c \hat P(c \mid q).
\end{aligned}
$$

In the running example the distances from q to the seven points, nearest first, are:

| point | class | distance from q |
|---|---|---|
| A | orange | 1 |
| B | blue | 2 |
| C | blue | $\sqrt{5} \approx 2.24$ |
| D | blue | $\sqrt{8} \approx 2.83$ |
| E | orange | 3 |
| F | orange | $\sqrt{18} \approx 4.24$ |
| G | orange | 5 |

- With k = 1, A alone votes, and the prediction is orange.
- With k = 3, A, B and C vote, one orange against two blue, so the prediction is blue.
- With k = 5, D and E join. Three blue votes beat two orange ones, so the prediction stays blue, with $\hat P(\text{blue} \mid q) = 3/5 = 0.6$.
- With k = 7, every point votes, four orange against three blue, and the prediction is orange again.

![The same seven points and query q, with three dashed circles centred on q. The smallest, labelled k = 1, passes through A. The middle one, k = 3, passes through C and encloses A, B and C. The largest, k = 5, passes through E and encloses A to E. F and G lie outside all three.](figures/votes.svg)

*Figure 2. Each dashed circle passes through the k-th nearest point, so the points on or inside it are the k voters.*

The prediction depends on k, and once k reaches n the vote is the majority class of the whole training set, whatever the query. How to choose k is the subject of the next section.

**Ties.** With two classes, an odd k rules out a tied vote. With three or more classes a vote can tie for any k above 1, and implementations break it by a fixed rule, such as the class that comes first or the label of the single nearest point. A different tie occurs when the k-th and the next neighbour are equally far away. scikit-learn's documentation warns that the result then depends on the order of the training rows.

**The whole method in NumPy.** Brute-force k-NN takes a few lines with [broadcasting](/pandas-and-numpy-heroes-behind-the-scenes#broadcasting). The function below computes the squared distance from every query to every training row, sorts each row of the result, and counts the labels of the first k. Squared distances rank the points the same way as distances, since the square root is increasing, so the program never takes a root. It is compared with scikit-learn's `KNeighborsClassifier` on the Iris flowers (150 flowers, four measurements each, three species), with 30% of the rows held out.

```python title="knn_numpy.py"
import numpy as np
from sklearn.datasets import load_iris
from sklearn.model_selection import train_test_split
from sklearn.neighbors import KNeighborsClassifier

def knn_predict(X_train, y_train, X_query, k):
    # squared distance from every query row to every training row: shape (m, n)
    d2 = ((X_query[:, None, :] - X_train[None, :, :]) ** 2).sum(axis=2)
    nearest = np.argsort(d2, axis=1, kind="stable")[:, :k]  # the k nearest rows
    votes = y_train[nearest]                                  # their labels, (m, k)
    counts = np.array([np.bincount(v, minlength=3) for v in votes])
    return counts.argmax(axis=1)                              # a tie goes to the lower label

X, y = load_iris(return_X_y=True)
X_tr, X_te, y_tr, y_te = train_test_split(X, y, test_size=0.3, random_state=0, stratify=y)
for k in (1, 5, 15):
    mine = knn_predict(X_tr, y_tr, X_te, k)
    lib = KNeighborsClassifier(n_neighbors=k).fit(X_tr, y_tr).predict(X_te)
    print(f"k={k:2d}  accuracy {np.mean(mine == y_te):.4f}  "
          f"same as scikit-learn on {np.sum(mine == lib)} of {len(y_te)}")
```

```text output-of="knn_numpy.py"
k= 1  accuracy 0.9778  same as scikit-learn on 45 of 45
k= 5  accuracy 1.0000  same as scikit-learn on 45 of 45
k=15  accuracy 0.9778  same as scikit-learn on 45 of 45
```

The two implementations agree on all 45 test flowers for every k. The array `d2` has one entry per pair of query and training row, which is the cost that the [section on cost](#search) is about.

<Quiz id="q1" />

## Choosing k {#choosing-k}

k controls how smooth the decision boundary is. With k = 1 the boundary follows every training point, including the noisy ones, and draws an island around each stray point. As k grows, each prediction pools more neighbours, the islands disappear and the boundary straightens. At k = n the model predicts one class everywhere.

This is the [bias-variance trade-off](/bias-variance-and-regularization#decomposition) in its plainest form, and the regularisation chapter has already worked out the variance half of it: for k-NN regression with fixed training inputs, the variance of a prediction is $\sigma^2/k$. A small k gives low bias, because the prediction uses only points very close to q, and high variance, because it depends on the few labels that happen to lie there. A large k gives low variance and high bias, because it borrows labels from far away, where the class may be different.

Nooral's k-NN on two noisy half-moons, with 80 training points and 80 fresh test points, shows the shape of the trade-off in Figure 3. At k = 1 the training error is 0% and the test error 3.75%, 3 of the 80. The test error is lowest at k = 3, 1.25%. At k = 61 the training error has grown to 21.25% and the test error to 23.75%.

![A line chart against k on a log scale from 1 to 61. The blue training-error line starts at 0% and rises steadily to about 21% at k = 61. The orange test-error line starts near 4%, dips to about 1% at k = 3, and then rises to about 24% at k = 61.](figures/k-error.svg)

*Figure 3. Training and test error of k-NN on Nooral's noisy half-moons. Training error always favours k = 1; test error does not.*

<NooralReplay input="verify/nooral/knn-k.json" label="Replay k against smoothness in Nooral" />

Training error rises with k, so it would always pick k = 1 and cannot be used to choose. In practice k is chosen by cross-validation, with the test set kept out of the choice. The program below does this on scikit-learn's Breast Cancer Wisconsin data (569 tumours, 30 measurements each). It scales the features inside a pipeline, for the reason given in the [section on scaling](#scaling), measures 10-fold cross-validated error for several k, and then lets `GridSearchCV` try every odd k from 1 to 51, the [grid search](/bias-variance-and-regularization#search) of the regularisation chapter.

```python title="choose_k.py"
from sklearn.datasets import load_breast_cancer
from sklearn.model_selection import GridSearchCV, StratifiedKFold, cross_val_score
from sklearn.neighbors import KNeighborsClassifier
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import StandardScaler

X, y = load_breast_cancer(return_X_y=True)
folds = StratifiedKFold(n_splits=10, shuffle=True, random_state=0)
for k in (1, 3, 7, 15, 31, 61, 121, 241):
    model = make_pipeline(StandardScaler(), KNeighborsClassifier(n_neighbors=k))
    train_err = 1 - model.fit(X, y).score(X, y)
    cv_err = 1 - cross_val_score(model, X, y, cv=folds).mean()
    print(f"k={k:3d}  training error {train_err:.4f}  cross-validated error {cv_err:.4f}")
search = GridSearchCV(make_pipeline(StandardScaler(), KNeighborsClassifier()),
                      {"kneighborsclassifier__n_neighbors": list(range(1, 52, 2))}, cv=folds)
search.fit(X, y)
print("best k:", search.best_params_["kneighborsclassifier__n_neighbors"],
      f"with cross-validated accuracy {search.best_score_:.4f}")
```

```text output-of="choose_k.py"
k=  1  training error 0.0000  cross-validated error 0.0474
k=  3  training error 0.0193  cross-validated error 0.0334
k=  7  training error 0.0281  cross-validated error 0.0387
k= 15  training error 0.0281  cross-validated error 0.0404
k= 31  training error 0.0439  cross-validated error 0.0492
k= 61  training error 0.0475  cross-validated error 0.0527
k=121  training error 0.0685  cross-validated error 0.0720
k=241  training error 0.1072  cross-validated error 0.1317
best k: 9 with cross-validated accuracy 0.9684
```

The pattern is the one from the half-moons. Training error grows from 0 at k = 1 to 10.72% at k = 241. The cross-validated error falls from 4.74% at k = 1 to 3.34% at k = 3, stays low up to about k = 15, and then climbs to 13.17%. The grid search, which also tries the odd values the loop skipped, picks k = 9 with a cross-validated accuracy of 96.84%. Differences of a fraction of a percent between nearby k values are within the noise of cross-validation, so a common habit is to prefer the larger k among nearly equal scores, since it gives the smoother model. The rule of thumb $k \approx \sqrt{n}$, about 24 here, is only a starting point for such a search.

> [!DEEPER] Going deeper: how good can 1-NN be?
> Cover and Hart proved in 1967 that as the training set grows without limit, the error rate of 1-NN is at most twice the Bayes error rate $R^*$, the error of the best possible classifier for the problem. For two classes the precise bound is $R^* \le R_{\text{1-NN}} \le 2R^*(1 - R^*)$. If the classes do not overlap, $R^* = 0$ and 1-NN becomes perfect in the limit. If k grows with n while $k/n \to 0$, the k-NN error converges to $R^*$ itself (Stone's theorem), so k-NN is a consistent classifier. Both results are about unlimited data; the [curse of dimensionality](#curse) explains why "enough data" can mean an astronomical number of points.

<Quiz id="q2" />

> [!NOORAL] Practice in Nooral
> - [A model that only remembers](nooral:lesson/nn-voronoi) walks through the Voronoi cells and the boundary made of their walls.
> - [k against smoothness](nooral:lesson/nn-k) raises k step by step while the islands vanish and the test error falls and then rises.
> - [Three voters, then five](nooral:exercise/nn-x-vote) asks for the 3-NN and 5-NN predictions from a ranked list of neighbours.
> - [Leave one out](nooral:exercise/nn-x-loo-matrix) holds out each of ten points in turn, predicts it by 1-NN from the rest, and asks for the resulting matrix.

## Distance metrics {#metrics}

Everything so far used the straight-line distance. k-NN works with any measure of dissimilarity, and the choice changes which points count as near. For two points a and b with d coordinates, the **Minkowski distance** of order $p \ge 1$ is

$$
D_p(a, b) = \Bigl( \sum_{j=1}^{d} |a_j - b_j|^p \Bigr)^{1/p}.
$$

- p = 2 gives the **Euclidean** distance, the length of the straight segment from a to b.
- p = 1 gives the **Manhattan** or city-block distance, the sum of the absolute differences: the length of a path that moves only along the axes.
- As p grows, the largest difference dominates the sum, and $D_p$ tends to the **Chebyshev** distance $\max_j |a_j - b_j|$.

For q = (1, 2) and x = (4, 6) the coordinates differ by 3 and 4. The Euclidean distance is $\sqrt{3^2 + 4^2} = 5$, the Manhattan distance is $3 + 4 = 7$, and the Chebyshev distance is 4. In between, p = 3 gives $(3^3 + 4^3)^{1/3} = 91^{1/3} \approx 4.50$. $D_p$ never increases as p grows, so the values always come in this order.

![Top: a right triangle from q = (1, 2) to x = (4, 6), with legs 3 and 4 drawn in orange and the hypotenuse 5 in blue. Text lists Euclidean 5, Manhattan 3 + 4 = 7 and Chebyshev max(3, 4) = 4. Bottom: around one centre, an orange diamond, a blue circle and a grey square, the points at distance 1 under Manhattan, Euclidean and Chebyshev distance.](figures/metrics.svg)

*Figure 4. One pair of points under three metrics (top) and the unit ball of each metric (bottom).*

The bottom half of Figure 4 shows the **unit ball** of each metric, the set of points at distance at most 1 from the centre: a diamond for Manhattan, a disc for Euclidean, a square for Chebyshev. Because the shapes differ, two metrics can disagree about which of two points is nearer. From the origin, (3, 3) is nearer than (0, 5) by Euclidean distance, $\sqrt{18} \approx 4.24$ against 5, but farther by Manhattan distance, 6 against 5. Manhattan distance does not square the differences, so one large difference dominates it less, which makes it a common choice when single features can be far off. For $p < 1$ the formula breaks the triangle inequality and is no longer a metric.

**Cosine distance.** Sometimes the length of a vector carries no information and only its direction matters. Word-count vectors of documents are the standard case: a document and the same document pasted twice have the same topic, but one vector is twice as long as the other. The [cosine similarity](/linear-algebra-and-calculus-for-ml#vectors) and the cosine distance are

$$
\begin{aligned}
\cos(a, b) &= \frac{a \cdot b}{\lVert a \rVert \, \lVert b \rVert},\\
D_{\cos}(a, b) &= 1 - \cos(a, b).
\end{aligned}
$$

For q = (1, 2) and x = (4, 6), $\cos(q, x) = 16 / \sqrt{5 \cdot 52} \approx 0.9923$, a cosine distance of about 0.0077, although their Euclidean distance is 5. The point (2, 4) has cosine distance 0 from q, since it points the same way. Cosine distance is not a metric either, but on vectors scaled to length 1 it ranks neighbours exactly as Euclidean distance does, because for $\lVert a \rVert = \lVert b \rVert = 1$ the squared distance is $\lVert a - b \rVert^2 = 2 - 2\cos(a, b)$, the identity derived in [the linear algebra chapter](/linear-algebra-and-calculus-for-ml#vectors).

Normalising every row to length 1 and running Euclidean k-NN therefore gives cosine k-NN. For categorical features the usual choice is the **Hamming distance**, the number of positions where two vectors differ; data with both kinds of feature needs a combined measure such as Gower's distance.

<Quiz id="q3" />

## Scaling the features {#scaling}

A distance adds up differences across features as if one unit of each were worth the same. When features are measured in different units, the feature with the largest numbers decides who is near.

The Wine data that scikit-learn ships, 178 wines from three cultivars with 13 chemical measurements each, shows this well. Proline runs from 278 to 1680 and the hue of the wine from 0.48 to 1.71. A difference of 100 in proline, which is unremarkable, counts about 81 times as much as a difference across the whole range of hue. On the raw columns, distance between wines measures little except proline. [Data Preprocessing II](/ml-feature-engineering-and-encoding#distances) showed the effect on these two columns alone; here all 13 take part.

Standardising each feature, subtracting its mean and dividing by its standard deviation as in [Data Preprocessing II](/ml-feature-engineering-and-encoding#three-scalers), gives every feature the same spread. The mean and standard deviation must come from the training rows only, and the simplest way to guarantee that is a pipeline that fits the scaler and the classifier together.

```python title="wine_scaling.py"
from sklearn.datasets import load_wine
from sklearn.model_selection import train_test_split
from sklearn.neighbors import KNeighborsClassifier
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import StandardScaler

X, y = load_wine(return_X_y=True)
print(f"proline: {X[:, 12].min():.0f} to {X[:, 12].max():.0f}, hue: {X[:, 10].min():.2f} to {X[:, 10].max():.2f}")
X_tr, X_te, y_tr, y_te = train_test_split(X, y, test_size=0.3, random_state=0, stratify=y)
print(f"{len(X_tr)} training rows, {len(X_te)} test rows")
d2 = (X_te[:, None, :] - X_tr[None, :, :]) ** 2          # squared differences, per feature
print(f"proline's share of the squared distances: {d2[..., 12].sum() / d2.sum():.4f}")
raw = KNeighborsClassifier(n_neighbors=5).fit(X_tr, y_tr)
scaled = make_pipeline(StandardScaler(), KNeighborsClassifier(n_neighbors=5)).fit(X_tr, y_tr)
print(f"5-NN on raw columns:  {raw.score(X_te, y_te):.4f}")
print(f"5-NN after scaling:   {scaled.score(X_te, y_te):.4f}")
```

```text output-of="wine_scaling.py"
proline: 278 to 1680, hue: 0.48 to 1.71
124 training rows, 54 test rows
proline's share of the squared distances: 0.9976
5-NN on raw columns:  0.7222
5-NN after scaling:   0.9630
```

Before scaling, proline makes up 99.76% of the squared distances between test and training wines, so the raw neighbours of a wine are simply the wines with similar proline. On the 54 test wines, 5-NN is right 72.2% of the time on the raw columns and 96.3% after scaling. Nooral's version of the example uses only proline and hue, with its own split into 124 training and 54 test rows: there 5-NN is right 75.9% of the time on the raw columns and 88.9% after standard scaling.

<NooralReplay input="verify/nooral/scaling.json" label="Replay the Wine scaling example in Nooral" />

Standardising has a cost of its own: it gives every feature an equal say, including features that have nothing to do with the class, and k-NN has no way to learn that a feature is irrelevant: each one adds noise to every distance. This is why [feature selection](/ml-feature-engineering-and-encoding#selection) helps k-NN more than most models, and why a feature known to matter more can deserve a larger scale. Min-max scaling and robust scaling are the common alternatives; robust scaling, which uses the median and the interquartile range, keeps a single extreme value from squeezing all the others together.

<Quiz id="q4" />

## Weighted votes and k-NN regression {#weighted}

In a plain vote the fifth-nearest neighbour counts as much as the nearest. A **distance-weighted** vote gives each neighbour the weight $w_i = 1/D(q, x_i)$, so closer points count more, and predicts the class with the largest total weight:

$$
\text{score}(c) = \sum_{i \in N_k(q),\; y_i = c} \frac{1}{D(q, x_i)}.
$$

In the running example with k = 5, orange scores $1/1 + 1/3 \approx 1.333$ and blue scores $1/2 + 1/\sqrt{5} + 1/\sqrt{8} \approx 1.301$. The weighted vote predicts orange where the plain vote predicted blue, because A is so close that it outweighs three farther blue points. With k = 3 the weighted vote is also orange, 1 against about 0.947.

Weighting makes the prediction less sensitive to k, because far neighbours count for little, so a too-large k does less harm. When the query coincides with a training point its weight would be $1/0$; scikit-learn's `weights="distance"` then lets the points at distance zero decide alone. Other schemes weight by a kernel that falls off smoothly with distance, such as $e^{-D^2/h^2}$ with a width h.

**k-NN regression.** For a numeric target the prediction is the mean of the neighbours' targets, or their weighted mean:

$$
\hat y(q) = \frac{1}{k} \sum_{i \in N_k(q)} y_i
\quad\text{or}\quad
\hat y(q) = \frac{\sum_{i} w_i\, y_i}{\sum_{i} w_i}.
$$

Take one feature and a query at x = 5 whose three nearest training points are at x = 4, 7 and 1, with targets 20, 26 and 14. The plain mean is $(20 + 26 + 14)/3 = 20$. The distances are 1, 2 and 4, so the weights are 1, 0.5 and 0.25, and the weighted mean is $(20 + 13 + 3.5)/1.75 \approx 20.86$, pulled toward the nearest target. With the plain mean, the prediction changes only when the set of neighbours changes, so it is a step function of q; with distance weights it also varies smoothly between those changes. Either way it never leaves the range of the training targets, because it is a weighted average of them: k-NN regression cannot extend a trend beyond the data.

On scikit-learn's diabetes data (442 patients, 10 features, a measure of disease progression a year later), 5-fold cross-validated $R^2$ is −0.1221 at k = 1, worse than predicting the mean for everyone. It rises to 0.4519 at k = 20, or 0.4557 with distance weights, and falls back at k = 50. Linear regression reaches 0.4892 on the same folds: when the relationship is mostly linear and the data are few, the eager model wins.

<details><summary>Full program: k-NN regression on the diabetes data</summary>

```python title="knn_regression.py"
from sklearn.datasets import load_diabetes
from sklearn.linear_model import LinearRegression
from sklearn.model_selection import KFold, cross_val_score
from sklearn.neighbors import KNeighborsRegressor

X, y = load_diabetes(return_X_y=True)
folds = KFold(n_splits=5, shuffle=True, random_state=0)
for k in (1, 5, 20, 50):
    row = []
    for w in ("uniform", "distance"):
        model = KNeighborsRegressor(n_neighbors=k, weights=w)
        row.append(cross_val_score(model, X, y, cv=folds, scoring="r2").mean())
    print(f"k={k:2d}  R2 uniform {row[0]:.4f}  distance-weighted {row[1]:.4f}")
lin = cross_val_score(LinearRegression(), X, y, cv=folds, scoring="r2").mean()
print(f"linear regression R2 {lin:.4f}")
```

```text output-of="knn_regression.py"
k= 1  R2 uniform -0.1221  distance-weighted -0.1221
k= 5  R2 uniform 0.3824  distance-weighted 0.3842
k=20  R2 uniform 0.4519  distance-weighted 0.4557
k=50  R2 uniform 0.4248  distance-weighted 0.4328
linear regression R2 0.4892
```

</details>

The diabetes features come already centred and scaled, so the program needs no scaler. At k = 1 the two weightings agree, as they must with a single neighbour.

**Imbalanced classes.** When one class is rare, a majority vote leans toward the common class: even close to a cluster of rare points, a few common points among the k neighbours can outvote them, and the larger k is, the stronger the pull. The remedies are a smaller k or distance weights, so the closest points dominate; votes weighted by the inverse of each class's frequency; using the vote share $\hat P(c \mid q)$ as a score and choosing a lower threshold with [precision and recall](/model-evaluation-and-validation#pr-curve); or [resampling the training set](/ml-pipelines-leakage-and-imbalance#resampling).

<Quiz id="q5" />

> [!NOORAL] Practice in Nooral
> - [Who counts as near](nooral:lesson/nn-metrics) draws the circle, diamond and square around a query and shows them picking different neighbours.
> - [Weighting the votes](nooral:lesson/nn-weights) compares uniform and distance weights on the same neighbours.
> - [One gap, three distances](nooral:exercise/nn-x-dist-matrix) asks for the distance from a query to several points under each metric, in a table.
> - [A vote weighted by distance](nooral:exercise/nn-x-weighted) asks for the probability a distance-weighted 5-NN gives to one class.

## The cost of a query: k-d trees and ball trees {#search}

Training a brute-force k-NN costs nothing beyond storing the n × d matrix X. Each prediction computes n distances of d terms each, $O(nd)$ in the [notation of algorithm analysis](/performance-of-algorithms#big-o), and then picks the k smallest. Sorting all n distances would take $O(n \log n)$. A selection algorithm such as NumPy's `argpartition` needs $O(n)$ on average, and a max-heap of size k that holds the k nearest so far, as in [the heap chapter](/heaps-priority-queues-and-heapsort#top-k), needs $O(n \log k)$ in one pass. So one query costs $O(nd)$, and the stored data take $O(nd)$ memory for as long as the model is used. Eager models reverse these costs: logistic regression trains for a while, then predicts with one dot product, $O(d)$.

**k-d trees.** A k-d tree (a k-dimensional tree; its k counts dimensions and has nothing to do with the k of k-NN) avoids most of the distances by cutting space into boxes. It works like a [binary search tree](/binary-search-trees#search) on one coordinate at a time: the root splits the points at the median of one coordinate, each half is split at the median of the next coordinate, and so on, until a box holds only a few points. Building the tree takes $O(n \log n)$ time. Bentley introduced the structure in 1975.

To find the nearest neighbour of q, the search descends to the box that contains q and measures the distances to its points; the nearest of them gives a current best distance r. Then it walks back up the tree. A box on the far side of a split can hold a closer point only if some part of it lies within r of q, which takes a cheap test against the box's edges. A box farther away than r is skipped together with all its points.

Figure 5 has eight points in a 10 × 10 square, split at x = 5, then each half at the median of y. The query q = (4, 3) lies in the lower-left box, whose points (1, 2) and (3, 4) are $\sqrt{10} \approx 3.16$ and $\sqrt{2} \approx 1.41$ away. The circle of radius $\sqrt{2}$ around q crosses the line x = 5, and the lower-right box is only 1 away from q, so it must be searched. Its points (8, 1) and (6, 4) are $\sqrt{20}$ and $\sqrt{5}$ away and do not beat (3, 4). The upper-left box is 2 away and the upper-right box $\sqrt{10}$ away, both beyond $\sqrt{2}$, so the search skips them. It computes 4 of the 8 distances.

![A 10 by 10 square with eight blue points, cut by a vertical line at x = 5, a horizontal line at y = 5 on the left and one at y = 6 on the right. The query q = (4, 3) sits in the lower-left box with a dashed circle through its nearest point (3, 4). The circle pokes across x = 5, so the lower-right box is shaded yellow like the lower-left one. The two upper boxes are grey and marked skipped.](figures/kd-tree.svg)

*Figure 5. A k-d tree with two points per box. The search visits the yellow boxes and skips the grey ones.*

For well-spread data in a few dimensions, a query visits only a handful of boxes, and the expected cost falls from $O(nd)$ to about $O(\log n)$ for a fixed small d, but the constant hidden in that bound grows roughly like $2^d$, the number of neighbouring boxes a query may have to inspect. The worst case is still $O(nd)$: pruning works only while the ball around q is small compared with the boxes.

**Ball trees.** A ball tree groups the points into nested balls, each given by a centre and a radius that covers its points. A whole ball can be skipped when the distance from q to its centre, minus its radius, already exceeds the current best. That test needs only the triangle inequality, so ball trees work with any metric, including ones for which axis-aligned boxes make no sense, and they adapt better than boxes to data that lie near a curved surface of lower dimension.

**When trees stop helping.** The program builds both trees on 20,000 uniformly random points in d dimensions and counts the distance computations needed to find the 5 nearest neighbours of 200 random queries. For the ball tree the count includes the distances to ball centres.

```python title="tree_calls.py"
import numpy as np
from sklearn.neighbors import BallTree, KDTree

rng = np.random.default_rng(0)
n, m = 20000, 200                      # training points, queries
for d in (2, 4, 8, 16, 32):
    X, Q = rng.random((n, d)), rng.random((m, d))
    counts = []
    for Tree in (KDTree, BallTree):
        tree = Tree(X, leaf_size=40)
        tree.reset_n_calls()
        tree.query(Q, k=5)
        counts.append(tree.get_n_calls() / m)
    print(f"d={d:2d}  k-d tree {counts[0]:7.0f}  ball tree {counts[1]:7.0f}"
          f"  brute force {n}")
```

```text output-of="tree_calls.py"
d= 2  k-d tree     125  ball tree     291  brute force 20000
d= 4  k-d tree     352  ball tree    1179  brute force 20000
d= 8  k-d tree    2069  ball tree    7003  brute force 20000
d=16  k-d tree   18452  ball tree   20510  brute force 20000
d=32  k-d tree   20000  ball tree   20511  brute force 20000
```

In 2 dimensions the k-d tree computes 125 distances per query instead of 20,000, 160 times fewer. By 16 dimensions it computes 18,452, and by 32 it computes all of them while also paying for the walk through the tree. The ball tree does worse than the k-d tree on uniform data in a cube, and ends above 20,000 because it also measures distances to ball centres. A common rule of thumb says a k-d tree pays off only when n is much larger than $2^d$; at d = 16 already $2^{16} = 65{,}536$ exceeds the 20,000 points. scikit-learn's `algorithm="auto"` switches to brute force when there are more than 15 features, among other conditions.

For large collections of high-dimensional vectors, exact search gives way to **approximate nearest-neighbour** methods, which return a point that is nearly the nearest, much faster. Locality-sensitive hashing puts similar vectors into the same hash bucket, and graph indexes such as HNSW walk a graph of neighbours toward the query; vector databases are built on methods like these.

<Quiz id="q6" />

## The curse of dimensionality {#curse}

The collapse of the k-d tree is one symptom of a general problem. Nearest-neighbour methods assume that the training set has points close to any query. In many dimensions this assumption fails, and three calculations show why.

**Neighbourhoods stop being local.** Spread points uniformly in the unit cube $[0,1]^d$ and ask how large a cube around a query must be to hold a fraction r of them, say r = 0.01, the 10 nearest of 1,000 points. A cube of edge $\ell$ has volume $\ell^d$, so $\ell = r^{1/d}$. In one dimension $\ell = 0.01$. In 10 dimensions $\ell = 0.01^{1/10} \approx 0.63$, and in 100 dimensions $\ell = 0.01^{1/100} \approx 0.955$. To collect 1% of the data, the neighbourhood must span 95.5% of the range of every feature, so the "nearest" neighbours are not near in any useful sense.

**Most of the volume lies near the surface.** The points of the unit cube within $\varepsilon$ of its surface are those outside the inner cube of edge $1 - 2\varepsilon$, so their share of the volume is

$$
1 - (1 - 2\varepsilon)^d.
$$

For $\varepsilon = 0.05$ the share is 0.1 in one dimension, $1 - 0.9^{10} \approx 0.651$ in 10 dimensions and $1 - 0.9^{100} \approx 0.99997$ in 100. Almost every point of a high-dimensional cube is close to its boundary, so almost every query sits near the edge of the data, with its neighbours on one side only.

**Distances concentrate.** Take two independent uniform points x and y in $[0,1]^d$. Each coordinate difference $W = x_j - y_j$ has the triangular density $1 - |w|$ on $[-1, 1]$, from which

$$
\begin{aligned}
\mathbb{E}[W^2] &= 2\int_0^1 w^2 (1 - w)\, dw = \tfrac{1}{6},\\
\mathbb{E}[W^4] &= 2\int_0^1 w^4 (1 - w)\, dw = \tfrac{1}{15}.
\end{aligned}
$$

The squared distance $D^2 = \sum_j W_j^2$ is a sum of d independent terms, each with mean $\tfrac16$ and variance $\tfrac{1}{15} - \tfrac{1}{36} = \tfrac{7}{180}$, so

$$
\mathbb{E}[D^2] = \frac{d}{6}, \qquad \operatorname{sd}(D^2) = \sqrt{\frac{7d}{180}}.
$$

The mean grows like d but the spread only like $\sqrt{d}$. For the distance itself, $D = \sqrt{D^2}$, and a first-order expansion around the mean gives

$$
\frac{\operatorname{sd}(D)}{\mathbb{E}[D]} \approx \frac{\operatorname{sd}(D^2)}{2\,\mathbb{E}[D^2]} = \sqrt{\frac{7}{20}} \, \frac{1}{\sqrt{d}} \approx \frac{0.59}{\sqrt{d}}.
$$

The spread of distances relative to their size shrinks like $1/\sqrt{d}$. In 1,000 dimensions it is about 0.019: nearly every point is at about the same distance from the query, and the nearest is hardly nearer than the farthest. Beyer and colleagues showed that the ratio of the nearest to the farthest distance tends to 1 under much broader conditions than uniform cubes.

A simulation with 1,000 random points and a random query bears this out. The ratio of the nearest to the farthest distance rises from 0.0004 in one dimension to 0.2334 in 10, 0.6985 in 100 and 0.8952 in 1,000, and from 10 dimensions on the relative spread sits a little below $0.59/\sqrt{d}$, because the simulation keeps one query fixed, which removes the part of the spread that comes from where the query lies.

<details><summary>Full program: distances in the unit cube</summary>

```python title="curse.py"
import numpy as np

rng = np.random.default_rng(0)
n = 1000                                        # random points in the unit cube
print("   d   nearest  farthest  near/far  sd/mean  0.59/sqrt(d)")
for d in (1, 2, 10, 100, 1000):
    X, q = rng.random((n, d)), rng.random(d)
    dist = np.sqrt(((X - q) ** 2).sum(axis=1))
    print(f"{d:4d}  {dist.min():8.4f}  {dist.max():8.4f}  {dist.min() / dist.max():8.4f}"
          f"  {dist.std() / dist.mean():7.4f}  {0.5916 / np.sqrt(d):7.4f}")
```

```text output-of="curse.py"
   d   nearest  farthest  near/far  sd/mean  0.59/sqrt(d)
   1    0.0004    0.9865    0.0004   0.5639   0.5916
   2    0.0168    1.1276    0.0149   0.4817   0.4183
  10    0.4531    1.9416    0.2334   0.1801   0.1871
 100    3.3432    4.7864    0.6985   0.0546   0.0592
1000   12.1281   13.5475    0.8952   0.0171   0.0187
```

</details>

Nooral's own draw of 300 points tells the same story: the ratio is 0.0000263 in one dimension and 0.886 in 1,000, where the nearest point is 12.0 away and the farthest 13.5.

<NooralReplay input="verify/nooral/curse.json" label="Replay the curse of dimensionality in Nooral" />

**Why k-NN still works on real data.** Real features are rarely uniform and independent. scikit-learn's handwritten digits have 64 pixels each, yet k-NN classifies them well, because the images lie near a surface of much lower dimension inside the 64-dimensional space. What matters is this **intrinsic dimension**, and the same is true for the speed of k-d and ball trees. The practical responses to the curse are to drop irrelevant features, to reduce the dimension first with [PCA](/pca-and-dimensionality-reduction#greatest-variance), or to learn a representation in which distance means similarity, as neural networks do with embeddings.

**Problem.** Suppose a 1-NN classifier needs, on average, one training point inside a cube of edge 0.1 around any query in $[0,1]^d$, with the points spread uniformly. How many training points does that take in 1, 2 and 10 dimensions?

> [!SOLUTION] Show solution
>
> 1. A cube of edge 0.1 has volume $0.1^d$, so n uniform points put on average $n \cdot 0.1^d$ of them inside it.
> 2. Setting $n \cdot 0.1^d = 1$ gives
>
>    $$
>    n = 10^d.
>    $$
>
> 3. That is 10 points in one dimension, 100 in two, and $10^{10}$, ten billion, in ten. The amount of data needed to keep neighbours equally close grows exponentially with the dimension.

<Quiz id="q7" />

> [!NOORAL] Practice in Nooral
> - [A k-d tree skips whole boxes](nooral:lesson/nn-kd) traces a search like the one in Figure 5, near side first, then the boxes it can skip.
> - [The curse of dimensionality](nooral:lesson/nn-curse) raises the dimension step by step while the distances from a query bunch together.
> - [The pump that hums wrong](nooral:challenge/nn-ch-pumps) is a classification challenge on pump readings: build a model that reaches the target F1 score.

The next chapter, on [naive Bayes](/naive-bayes-have-you-been-spammed), goes the other way: instead of keeping every example, it fits a simple probability model for each class, with an independence assumption strong enough to cope with thousands of features.
