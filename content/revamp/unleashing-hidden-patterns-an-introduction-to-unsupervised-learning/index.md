---
title: "Clustering: k-Means, Hierarchical Clustering, DBSCAN and Gaussian Mixtures"
slug: "unleashing-hidden-patterns-an-introduction-to-unsupervised-learning"
date: "2025-01-01T23:41:32.846Z"
updated: "2026-12-14"
description: "How to find groups in data that carries no labels: k-means and why Lloyd's algorithm always stops, k-means++, the elbow and the silhouette, hierarchical clustering and its dendrogram, DBSCAN's core, border and noise points, Gaussian mixtures fitted by EM, and how to score a clustering."
tags: [machine-learning, unsupervised-learning, clustering, k-means, hierarchical-clustering, dbscan, gaussian-mixture, em-algorithm, scikit-learn]
series: "Machine Learning with Python"
series_order: 20
teaches: [unsupervised-vs-supervised, kmeans-objective-lloyd, kmeans-monotone-convergence, kmeans-init-kmeans-plus-plus, elbow-method, silhouette-score, hierarchical-agglomerative-clustering, linkage-single-complete-average-ward, dendrogram, dbscan-core-border-noise, eps-minpts-selection, gaussian-mixture-model, em-algorithm, bic-model-selection, external-cluster-metrics-homogeneity-completeness-v-measure, scaling-before-distance-methods]
mentions: [minimum-spanning-tree, kruskal, multivariate-gaussian, maximum-likelihood-estimation, entropy, standard-minmax-robust-scaling, why-distance-models-need-scaling, np-hard, curse-of-dimensionality, pca-covariance-eigendecomposition, outlier-detection-isolation-forest-dbscan]
prerequisites: [probability-and-statistics-for-ml, ml-feature-engineering-and-encoding, k-nearest-neighbours]
merged_from: [unleashing-hidden-patterns-an-introduction-to-unsupervised-learning]
---

Every model so far learned from examples that came with answers, such as a price for each house or a label for each email. Many data sets have no answers. A shop knows what each customer bought, but no column says what kind of customer each one is. Clustering asks whether the rows fall into groups of similar rows, and which row belongs to which group. This is unsupervised learning: the data has features and no target. Since nobody marks the right grouping in advance, each method decides for itself what "similar" and "group" mean.

k-means describes a group by its centre. Hierarchical clustering merges the closest groups step by step and keeps the history as a tree. DBSCAN calls any crowded region a group and leaves isolated rows out as noise. A Gaussian mixture gives each row a probability of belonging to each of a few bell-shaped clouds. Without a target, a clustering is judged by how compact and separated its groups are, by whether it recovers labels held back on purpose, and finally by whether the groups are useful, as customer segments or as a new feature. Reducing the number of features, the other large unsupervised task, has [its own chapter](/pca-and-dimensionality-reduction).

**Prerequisites:** distances and why features must be on comparable scales ([k-nearest neighbours](/k-nearest-neighbours#metrics), [why distances need scaling](/ml-feature-engineering-and-encoding#distances)); the Gaussian distribution and maximum likelihood ([the multivariate Gaussian](/probability-and-statistics-for-ml#multivariate), [maximum likelihood](/probability-and-statistics-for-ml#mle)).

## k-means and Lloyd's algorithm {#kmeans}

The data are $n$ points $x_1, \dots, x_n$ in $d$ dimensions, the rows of $X$. k-means looks for $k$ centres $\mu_1, \dots, \mu_k$ and puts each point in one cluster $C_j$. Its objective is the **inertia**, the within-cluster sum of squares:

$$
J = \sum_{j=1}^{k} \sum_{x_i \in C_j} \lVert x_i - \mu_j \rVert^2 .
$$

A small $J$ means the points sit close to their own centres. $J$ measures only that spread and does not reward centres for being far apart. It falls as $k$ grows, down to $J = 0$ when every point is its own cluster, so it cannot choose $k$ by itself.

**Lloyd's algorithm** alternates two steps from some starting centres:

1. **Assign:** put every point in the cluster of its nearest centre.
2. **Update:** move every centre to the mean of the points assigned to it.

It stops when an assignment step changes nothing.

**A hand iteration.** Take six points, P1 = (1, 1), P2 = (3, 1), P3 = (2, 4), P4 = (6, 5), P5 = (8, 5) and P6 = (7, 8), and $k = 2$. The eye sees a left group P1, P2, P3 and a right group P4, P5, P6. Start with both centres in the left group: $\mu_1$ = P1 = (1, 1) and $\mu_2$ = P3 = (2, 4).

- **First assignment.** P2 is at squared distance 4 from $\mu_1$ and 10 from $\mu_2$, so it joins cluster 1. P4 is at squared distance 41 from $\mu_1$ and 17 from $\mu_2$, so it joins cluster 2, and so do P5 and P6. The clusters are {P1, P2} and {P3, P4, P5, P6}, and the inertia is $0 + 4 + 0 + 17 + 37 + 41 = 99$.
- **First update.** $\mu_1$ moves to the mean of P1 and P2, (2, 1). $\mu_2$ moves to the mean of its four points, $\left(\tfrac{23}{4}, \tfrac{22}{4}\right) = (5.75, 5.5)$. The inertia falls to 31.75.
- **Second assignment.** P3 is now at squared distance 9 from $\mu_1$ and 16.3125 from $\mu_2$, so it changes to cluster 1. The inertia falls to 24.4375.
- **Second update.** The centres move to (2, 2) and (7, 6), and the inertia falls to 16.
- **Third assignment.** No point changes cluster, so the algorithm stops with inertia 16.

![Three panels of the same six points, one for each assign step. Left: assignment 1 with the start centres (1, 1) and (2, 4), both on the left group; P2 joins the first centre and P3 to P6 join the second; inertia 99. Middle: with the centres from the first update, (2, 1) and (5.75, 5.5), P3 is nearer to the first centre and changes cluster; inertia 24.4375. Right: with the centres (2, 2) and (7, 6) from the second update, which sit in the two groups the eye sees, nothing changes any more; inertia 16.](figures/lloyd-six.svg)

*Figure 1. Lloyd's algorithm on six points from a poor start. Crosses are centres; each point is coloured by its cluster. Each panel shows one assign step, with the inertia after it.*

The program below runs the same iterations with NumPy. The squared distances from every point to every centre form an $n \times k$ array, and `argmin` along each row is the assign step.

```python title="lloyd.py"
import numpy as np

X = np.array([[1, 1], [3, 1], [2, 4], [6, 5], [8, 5], [7, 8]], dtype=float)
C = X[[0, 2]].copy()                 # a poor start: both centres in the left group
labels = None
for step in range(1, 10):
    d2 = ((X[:, None, :] - C[None, :, :]) ** 2).sum(axis=2)   # n x k
    new = d2.argmin(axis=1)
    print(f"assign {step}: clusters {(new + 1).tolist()}, "
          f"inertia {d2.min(axis=1).sum():.4f}")
    if labels is not None and (new == labels).all():
        break
    labels = new
    C = np.array([X[labels == j].mean(axis=0) for j in range(len(C))])
    inertia = ((X - C[labels]) ** 2).sum()
    print(f"update {step}: centres {C.tolist()}, inertia {inertia:.4f}")
```

```text output-of="lloyd.py"
assign 1: clusters [1, 1, 2, 2, 2, 2], inertia 99.0000
update 1: centres [[2.0, 1.0], [5.75, 5.5]], inertia 31.7500
assign 2: clusters [1, 1, 1, 2, 2, 2], inertia 24.4375
update 2: centres [[2.0, 2.0], [7.0, 6.0]], inertia 16.0000
assign 3: clusters [1, 1, 1, 2, 2, 2], inertia 16.0000
```

**Why Lloyd's algorithm always stops.** The inertia fell at every step above, and the theorem below shows that it always does.

> [!THEOREM] Neither step of Lloyd's algorithm raises the inertia
> The assign step cannot raise $J$, and neither can the update step. Lloyd's algorithm therefore stops after finitely many iterations.

> [!PROOF]
> **Assign.** The centres are fixed. Each point's term $\lVert x_i - \mu_{c(i)} \rVert^2$ is replaced by the smallest of its $k$ squared distances, which is never larger than the term it replaces.
>
> **Update.** The clusters are fixed. Take one cluster $C$ with mean $\bar{x}$ and any centre $\mu$. Writing $x_i - \mu = (x_i - \bar{x}) + (\bar{x} - \mu)$ and expanding, the cross term $2(\bar{x} - \mu)^\top \sum_{i}(x_i - \bar{x})$ vanishes because the deviations from the mean add up to zero, so
>
> $$
> \begin{aligned}
> \sum_{x_i \in C} \lVert x_i - \mu \rVert^2
> &= \sum_{x_i \in C} \lVert x_i - \bar{x} \rVert^2\\
> &\quad + |C|\,\lVert \bar{x} - \mu \rVert^2 .
> \end{aligned}
> $$
>
> The last term is never negative and is zero only at $\mu = \bar{x}$. Moving each centre to its cluster's mean therefore gives each cluster its smallest possible sum.
>
> **Stopping.** $J$ never rises. If ties are broken by keeping a point's current cluster, a changed assignment strictly lowers $J$, so no assignment can come back once it has been left. There are at most $k^n$ ways to assign $n$ points, so the changes must end.

The proof shows that Lloyd's algorithm reaches a fixed point, where every centre is the mean of its points and every point is with its nearest centre. A fixed point is a **local minimum**, and it need not be the best clustering: finding the lowest possible inertia is [NP-hard](/p-np-and-intractability) in general. Each iteration computes $n \times k$ distances in $d$ dimensions, so it costs $O(nkd)$ time, and in practice a few dozen iterations are usually enough.

[Nooral](/nooral-the-ml-workbench), the workbench used throughout this series, runs entirely in your browser and sends nothing anywhere. It runs the same two steps on 90 points in three round groups, starting from the three points with the smallest sum of the two coordinates, down in the bottom-left corner. The first assignment gives clusters of 18, 65 and 7 points with inertia 1289.08. After six assignments nothing changes, and the run stops at inertia 91.28 with clusters of 30, 31 and 29 points.

<NooralReplay input="verify/nooral/km-steps.json" label="Replay these k-means steps in Nooral" />

> [!NOORAL] Practice in Nooral
> - [k-means step by step](nooral:lesson/un-km) alternates the two steps on your own points and shows the inertia after each.
> - [The inertia after one round](nooral:exercise/un-x-inertia) gives six customers on a map and checks your inertia.

<Quiz id="q1" />

## Bad starts, k-means++ and feature scales {#kmeans-plus-plus}

The start decides which fixed point Lloyd's algorithm finds. Take six numbers in three obvious pairs, 0, 1, 10, 11, 20 and 21, with $k = 3$, and start the centres at 0, 1 and 15.5. The points 10, 11, 20 and 21 are all nearer to 15.5 than to 1, and their mean is $(10 + 11 + 20 + 21)/4 = 15.5$. Nothing moves, so this start is already a fixed point. Its inertia is $5.5^2 + 4.5^2 + 4.5^2 + 5.5^2 = 101$, while the three pairs with centres 0.5, 10.5 and 20.5 have inertia $6 \times 0.5^2 = 1.5$.

Libraries use two remedies: run Lloyd's algorithm from several starts and keep the lowest inertia, and choose better starts.

**k-means++** picks the first centre uniformly at random from the points. Each further centre is a point drawn with probability proportional to $D(x)^2$, the squared distance from $x$ to the nearest centre chosen so far. Points far from every centre are likely picks, so the centres spread out. Suppose the first centre is 0. The other points have $D(x)^2$ equal to 1, 100, 121, 400 and 441, which add up to 1063. The second centre lands in the pair {20, 21} with probability $841/1063 = 0.791$ and in {10, 11} with probability $221/1063 = 0.208$, while the bad choice 1 has probability $1/1063$.

Arthur and Vassilvitskii proved in 2007 that the expected inertia right after k-means++ seeding is within a factor $8(\ln k + 2)$ of the best possible. scikit-learn's `KMeans` uses a greedy variant that draws a few candidates for each new centre and keeps the best.

**What k-means assumes.** k-means measures similarity by Euclidean distance and summarises a cluster by its mean, so it works best on round groups of similar spread and size. It cuts long or curved groups into pieces, far outliers drag a mean away from its group, and every point lands in some cluster, outliers included.

**Scale features first.** Distances add up squared differences over all features, so a feature measured in large numbers outweighs the rest. The program below makes 200 customers of two kinds that differ only in age, by about 20 years, and gives them an income in rupees that is the same for both kinds. Income varies by thousands, age by tens.

<details><summary>Full program: k-means before and after scaling</summary>

```python title="scaling.py"
import numpy as np
from sklearn.cluster import KMeans
from sklearn.preprocessing import StandardScaler

rng = np.random.default_rng(0)
group = np.repeat([0, 1], 100)                        # two kinds of customer
age = np.where(group == 0, 25.0, 45.0) + rng.normal(0, 3, 200)   # years
income = rng.normal(50_000, 15_000, 200)              # rupees, same for both kinds
X = np.column_stack([age, income])

for name, Z in [("raw", X), ("standardised", StandardScaler().fit_transform(X))]:
    lab = KMeans(n_clusters=2, n_init=10, random_state=0).fit_predict(Z)
    ages = [age[lab == j].mean() for j in (0, 1)]
    hits = max((lab == group).mean(), (lab != group).mean())
    print(f"{name:>12}: mean age per cluster {ages[0]:.1f} and {ages[1]:.1f}, "
          f"share in their own group {hits:.3f}")
```

```text output-of="scaling.py"
         raw: mean age per cluster 36.1 and 34.2, share in their own group 0.555
standardised: mean age per cluster 44.8 and 25.2, share in their own group 1.000
```

</details>

On the raw features k-means splits the customers by income, which carries no group structure: the clusters have mean ages 36.1 and 34.2, and only 55.5% of the customers land with their own kind, barely better than a coin. After [standardising](/ml-feature-engineering-and-encoding#three-scalers) each feature to mean 0 and standard deviation 1, the clusters have mean ages 44.8 and 25.2 and every customer is with its own kind. Every distance-based method in this chapter needs this step, the silhouette included.

> [!DEEPER] Going deeper: relatives of k-means
> **k-medoids** restricts each centre to be one of the data points and can use any distance, which makes it more robust to outliers and usable for data that has no mean (strings, for example); its standard algorithm, PAM, costs far more per iteration. **Mini-batch k-means** updates the centres from small random batches of points and scales to millions of rows at a small cost in inertia. **The pairwise form** of the inertia explains why k-means likes compact clusters: for one cluster, $\sum_{x \in C} \lVert x - \bar{x} \rVert^2 = \frac{1}{2|C|} \sum_{x, y \in C} \lVert x - y \rVert^2$, so k-means minimises the sum of squared distances between points of the same cluster, scaled by the cluster sizes.

> [!NOORAL] Practice in Nooral
> - [k-means++: seeding the centres far apart](nooral:topic/km-plusplus) draws each new centre by the $D^2$ rule and compares ten seeded runs with ten random ones.
> - [The k-means++ draw](nooral:exercise/un-x-kpp-prob) asks for the probability that the next centre lands on a given point.

<Quiz id="q2" />

## Choosing k: the elbow and the silhouette {#choosing-k}

k-means needs $k$ in advance, and two tools are used most to choose it.

**The elbow.** Run k-means for $k = 1, 2, 3, \dots$ and plot the inertia against $k$. The inertia falls steeply while each new centre splits a real group, and slowly once centres start splitting groups that belong together. The $k$ at the bend, the elbow, is a reasonable choice, but many curves bend gradually and show no clear elbow.

**The silhouette** scores how well each point fits its cluster. For a point $i$ in cluster $A$:

- $a(i)$ is the mean distance from $i$ to the other points of $A$;
- $b(i)$ is the smallest, over the other clusters $B$, of the mean distance from $i$ to the points of $B$.

$$
s(i) = \frac{b(i) - a(i)}{\max\{a(i),\, b(i)\}} .
$$

The value lies between −1 and 1. Near 1, the point is much closer to its own cluster than to the next; near 0, it sits on a boundary; below 0, it is closer on average to another cluster and was probably misplaced. A point alone in its cluster gets $s = 0$ by convention. The silhouette of a clustering is the mean of $s(i)$, and the $k$ with the highest mean is a natural choice.

Take P3 = (2, 4) in the final clustering of the six points. Its distances to P1 and P2 are both $\sqrt{10} = 3.1623$, so $a = 3.1623$. Its distances to P4, P5 and P6 are $\sqrt{17}$, $\sqrt{37}$ and $\sqrt{41}$, with mean $b = 5.5363$. So

$$
s = \frac{5.5363 - 3.1623}{5.5363} = 0.4288 .
$$

P3 belongs to the left group, but less clearly than its neighbours.

The program below prints the six silhouettes, then runs k-means for $k = 1$ to 7 on 300 points drawn around four centres.

<details><summary>Full program: silhouettes, the elbow and k</summary>

```python title="choose_k.py"
import numpy as np
from sklearn.cluster import KMeans
from sklearn.datasets import make_blobs
from sklearn.metrics import silhouette_samples, silhouette_score

six = np.array([[1, 1], [3, 1], [2, 4], [6, 5], [8, 5], [7, 8]], dtype=float)
print("six points:", silhouette_samples(six, [0, 0, 0, 1, 1, 1]).round(4).tolist())

X, _ = make_blobs(n_samples=300, centers=4, cluster_std=1.0, random_state=0)
for k in range(1, 8):
    km = KMeans(n_clusters=k, n_init=10, random_state=0).fit(X)
    sil = f"{silhouette_score(X, km.labels_):.4f}" if k > 1 else "  -"
    print(f"k = {k}: inertia {km.inertia_:8.2f}, silhouette {sil}")
```

```text output-of="choose_k.py"
six points: [0.6731, 0.6022, 0.4288, 0.5013, 0.6232, 0.5995]
k = 1: inertia  3192.69, silhouette   -
k = 2: inertia  1515.48, silhouette 0.4485
k = 3: inertia   887.15, silhouette 0.4571
k = 4: inertia   541.07, silhouette 0.5011
k = 5: inertia   478.76, silhouette 0.4534
k = 6: inertia   419.17, silhouette 0.4122
k = 7: inertia   366.49, silhouette 0.3807
```

</details>

On the 300 points the inertia falls by 1677, 628 and 346 on the way from $k = 1$ to 4, and then by only about 60 per extra centre, so the elbow is at $k = 4$. The mean silhouette agrees: it is highest, 0.5011, at $k = 4$.

Nooral computes the silhouette for its 90 points in three round groups: the mean is 0.655 at $k = 3$, above 0.492 at $k = 2$ and 0.552 at $k = 4$, so the silhouette picks the three groups that are there.

<NooralReplay input="verify/nooral/km-silhouette.json" label="Replay the silhouette in Nooral" />

The silhouette compares distances, so it shares k-means' taste for round, well-separated groups; the [DBSCAN section](#dbscan) shows it preferring a wrong clustering of two crescents to the right one. It needs all $n^2$ pairwise distances, so large data sets are scored on a random sample.

> [!NOORAL] Practice in Nooral
> - [Choosing k: the elbow](nooral:topic/km-elbow) plots the inertia against k for several data sets, some with a clear bend and some without.
> - [A negative silhouette](nooral:exercise/un-x-sil-choice) asks what a score below zero says about a point.

<Quiz id="q3" />

## Hierarchical clustering and the dendrogram {#hierarchical}

Hierarchical clustering does not fix $k$. **Agglomerative** clustering starts with every point as a cluster of its own and repeatedly merges the two closest clusters until one cluster is left. The order of the merges and the distance at which each happened are drawn as a tree, the **dendrogram**. Cutting the tree at a height $h$ keeps only the merges below $h$, and the branches the cut crosses are the clusters.

The distance between two clusters $A$ and $B$ is called the **linkage**, and there are four common choices:

- **single:** the smallest distance between a point of $A$ and a point of $B$;
- **complete:** the largest such distance;
- **average:** the mean over all $|A| \cdot |B|$ pairs;
- **Ward:** the rise in the total within-cluster sum of squares that the merge causes, $\frac{|A||B|}{|A| + |B|} \lVert \bar{x}_A - \bar{x}_B \rVert^2$.

**A worked example.** Six points on a line, at 0, 1, 3, 8, 9.5 and 14. With single linkage, the first merge joins 0 and 1 at distance 1, then 8 and 9.5 join at 1.5. The cluster {0, 1} is at distance 2 from the point 3 (the nearest pair is 1 and 3), so 3 joins it at 2. The point 14 joins {8, 9.5} at 4.5, and the last merge joins the two halves at 5, the gap between 3 and 8.

Complete linkage makes the same first two merges, at 1 and 1.5. The point 3 is now at distance 3 from {0, 1}, since the farthest pair is 0 and 3, and 14 is at distance 6 from {8, 9.5}. The final merge happens at 14, the distance between the two end points.

![Two dendrograms over the six points on a line, with the merge heights given in the text. Left, single linkage: a dashed cut at height 3 crosses three branches, giving the clusters {0, 1, 3}, {8, 9.5} and {14}. Right, complete linkage: a dashed cut at height 7 crosses two branches, giving {0, 1, 3} and {8, 9.5, 14}.](figures/dendrogram.svg)

*Figure 2. Single and complete linkage on the same six points. A horizontal cut turns the tree into clusters without clustering again.*

Single linkage follows chains of close points, so it can trace long, curved groups, but a thin trail of points between two groups glues them together, an effect called chaining. Complete linkage looks at the farthest pair, so it prefers compact clusters of similar diameter and is sensitive to outliers. Average linkage sits between the two. Ward linkage merges the pair that raises the inertia least, the k-means objective applied greedily, and gives similar round clusters. The program below builds all four trees with SciPy. Average linkage merges at 1, 1.5, 2.5, 5.25 and 9.1667, and on this easy example all four linkages cut into the same two clusters.

<details><summary>Full program: four linkages in SciPy</summary>

```python title="linkage.py"
import numpy as np
from scipy.cluster.hierarchy import fcluster, linkage

x = np.array([0, 1, 3, 8, 9.5, 14]).reshape(-1, 1)
for method in ["single", "complete", "average", "ward"]:
    Z = linkage(x, method=method)          # one row per merge: a, b, height, size
    two = fcluster(Z, t=2, criterion="maxclust")
    print(f"{method:>8}: heights {Z[:, 2].round(4).tolist()}, two clusters {two.tolist()}")
print("gaps between neighbours, sorted:", sorted(np.diff(x.ravel()).tolist()))
```

```text output-of="linkage.py"
  single: heights [1.0, 1.5, 2.0, 4.5, 5.0], two clusters [1, 1, 1, 2, 2, 2]
complete: heights [1.0, 1.5, 3.0, 6.0, 14.0], two clusters [1, 1, 1, 2, 2, 2]
 average: heights [1.0, 1.5, 2.5, 5.25, 9.1667], two clusters [1, 1, 1, 2, 2, 2]
    ward: heights [1.0, 1.5, 2.8868, 6.0622, 15.8771], two clusters [1, 1, 1, 2, 2, 2]
gaps between neighbours, sorted: [1.0, 1.5, 2.0, 4.5, 5.0]
```

</details>

SciPy reports Ward heights as $\sqrt{2\Delta}$, where $\Delta$ is the rise in the sum of squares. For the first merge, $\Delta = \frac{1 \cdot 1}{2} \cdot 1^2 = 0.5$ and the height is 1.

**Single linkage is a minimum spanning tree.** The last line of the output, the sorted gaps between neighbours, repeats the single-linkage heights. On a line those gaps are exactly the edges of a minimum spanning tree, and in any number of dimensions the single-linkage heights are the edge weights of a minimum spanning tree. Build the complete graph whose edge weights are the distances between points. [Kruskal's algorithm](/minimum-spanning-trees#kruskal) adds edges in increasing order of weight, keeping an edge whenever it joins two different components. Single linkage merges the two clusters with the closest pair of points, which is the same step. Cutting the tree's $k - 1$ heaviest edges therefore gives the single-linkage clustering into $k$ groups, which is also the split into $k$ groups whose closest pair across groups is [as far apart as possible](/minimum-spanning-trees#applications).

**Cost.** The straightforward algorithm keeps an $n \times n$ distance matrix and searches it for each of the $n - 1$ merges: $O(n^2)$ memory and $O(n^3)$ time. A priority queue lowers the time to $O(n^2 \log n)$, and single linkage takes $O(n^2)$ through the spanning tree. For a million points the distance matrix alone would hold $10^{12}$ entries.

> [!NOORAL] Practice in Nooral
> - [Agglomerative clustering and the dendrogram](nooral:topic/hc-build) merges points one pair at a time and lets you slide the cut.
> - [The next merge, single linkage](nooral:exercise/un-x-single-next) gives five weather stations along a road and asks which clusters merge next.

<Quiz id="q4" />

## DBSCAN: clusters as crowded regions {#dbscan}

DBSCAN defines a cluster as a region where points are packed closely, separated from other such regions by sparse space. It needs no $k$, finds groups of any shape and leaves isolated points out. It has two parameters, a radius $\varepsilon$ and a count minPts. The $\varepsilon$-neighbourhood of a point is every point within distance $\varepsilon$ of it, the point itself included.

- A **core point** has at least minPts points in its $\varepsilon$-neighbourhood.
- A **border point** is not a core point but lies within $\varepsilon$ of some core point.
- A **noise point** is neither. scikit-learn labels it −1.

A cluster grows from a core point by taking in every point of its neighbourhood. Whenever a point it takes in is itself a core point, that point's neighbourhood is added too, until nothing new is reached. Border points join a cluster, but their neighbourhoods are never added: **only core points expand a cluster**, which keeps a cluster from leaking along a sparse trail of points.

**A worked example.** Seven points, with $\varepsilon = 1.5$ and minPts = 4: A = (1, 1), B = (2, 1), C = (1, 2), D = (2, 2), E = (3.4, 2), F = (4.6, 2) and G = (6, 5). The square A, B, C, D has side 1 and diagonal $\sqrt{2} = 1.414$, so each of its points has all four in its neighbourhood and is a core point. D also has E, at distance 1.4. E has only D, F and itself, three points, so it is not a core point, but it lies within $\varepsilon$ of the core point D and is a border point. F has only E and itself. F is within $\varepsilon$ of E, but E is a border point and does not expand the cluster, and the nearest core point, D, is 2.6 away. So F is noise, and so is the isolated G. The result is one cluster {A, B, C, D, E}, with 4 core points, 1 border point and 2 noise points.

![The seven points, with the epsilon circles of D (solid) and E (dashed). The four points A, B, C and D of the square are filled, marked core. E is hollow, marked border: it lies inside D's circle. F is grey, marked noise: it lies inside E's circle but inside no core point's circle. G is grey, marked noise, far from everything.](figures/dbscan-kinds.svg)

*Figure 3. DBSCAN with ε = 1.5 and minPts = 4. F is within ε of E, but E is a border point, so F stays noise.*

A border point that lies within $\varepsilon$ of core points from two different clusters joins whichever cluster reaches it first, so its label can depend on the order of the data. Core points and noise points come out the same in every order, which is why DBSCAN's noise also serves as a [detector of outliers](/data-preprocessing-in-machine-learning#model-based).

Nooral runs the same definitions on 110 points, three groups in scattered noise, with $\varepsilon = 0.6$ and minPts = 5. It finds 3 clusters, with 78 core points, 14 border points and 18 noise points.

<NooralReplay input="verify/nooral/dbscan-core.json" label="Replay core, border and noise in Nooral" />

**Choosing ε and minPts.** minPts should be at least $d + 1$, one more than the number of features; $2d$ is a common choice for low-dimensional data, and larger values suit noisy data. For $\varepsilon$, compute for every point the distance to its $(\text{minPts} - 1)$-th nearest neighbour, sort these distances and plot them. Points inside groups have small values and noise points large ones, so the curve bends upward near its right end, and $\varepsilon$ at the bend leaves only the sparse tail as noise. Too small an $\varepsilon$ makes most points noise; too large a one merges separate groups. One $\varepsilon$ serves the whole data set, so groups of very different density are hard for DBSCAN.

**Where k-means fails.** Two interleaved crescents, the "moons", are the classic case. The program below clusters 240 moon points three ways and compares each result with the true crescents using the **adjusted Rand index** (ARI), defined in the [last section](#evaluation): 1 for a perfect match, near 0 for a random labelling. It first prints the 4th-neighbour distances used to choose $\varepsilon$ for minPts = 5.

```python title="moons.py"
import numpy as np
from sklearn.cluster import DBSCAN, AgglomerativeClustering, KMeans
from sklearn.datasets import make_moons
from sklearn.metrics import adjusted_rand_score, silhouette_score
from sklearn.neighbors import NearestNeighbors

X, y = make_moons(n_samples=240, noise=0.07, random_state=0)
dist, _ = NearestNeighbors(n_neighbors=5).fit(X).kneighbors(X)   # itself + 4
q = np.quantile(dist[:, 4], [0.5, 0.9, 0.99])
print("4th-neighbour distance, 50/90/99%:", q.round(3).tolist())
models = {
    "k-means": KMeans(n_clusters=2, n_init=10, random_state=0),
    "DBSCAN": DBSCAN(eps=0.22, min_samples=5),
    "single linkage": AgglomerativeClustering(n_clusters=2, linkage="single"),
}
for name, model in models.items():
    lab = model.fit_predict(X)
    kept = lab != -1                       # leave DBSCAN's noise points out
    sil = silhouette_score(X[kept], lab[kept])
    print(f"{name:>14}: clusters {len(set(lab[kept]))}, noise {np.sum(~kept)}, "
          f"ARI {adjusted_rand_score(y, lab):.4f}, silhouette {sil:.4f}")
```

```text output-of="moons.py"
4th-neighbour distance, 50/90/99%: [0.095, 0.146, 0.208]
       k-means: clusters 2, noise 0, ARI 0.2726, silhouette 0.4805
        DBSCAN: clusters 2, noise 0, ARI 1.0000, silhouette 0.3324
single linkage: clusters 2, noise 0, ARI 1.0000, silhouette 0.3324
```

Half the points have their 4th neighbour within 0.095 and 99% within 0.208, so $\varepsilon = 0.22$ sits just above the bend and no point is left as noise. k-means draws a straight boundary between its two centres and cuts both crescents, ARI 0.2726. DBSCAN and single linkage follow each crescent and match the truth exactly. Yet the silhouette is higher for k-means, 0.4805, than for the correct answer, 0.3324.

![Two copies of the same points forming two interleaved crescents. Left, k-means: a straight boundary cuts across both crescents, so each cluster holds the tip of one crescent and most of the other. Right, DBSCAN: each crescent is one cluster and no point is noise.](figures/moons.svg)

*Figure 4. Nooral's 240 moon points. k-means can only draw a straight boundary between two centres; DBSCAN follows each crescent.*

Nooral's workflow runs the same three methods on its own 240 moon points, drawn in Figure 4, with the same $\varepsilon$ and minPts: k-means scores ARI 0.2386 and silhouette 0.4813, while DBSCAN and single linkage reach ARI 1 with silhouette 0.3221.

<NooralReplay input="verify/nooral/clusters-moons.json" label="Open the moons workflow in Nooral" />

The silhouette ranks the wrong answer first in both runs, because it rewards compact, convex groups and two crescents are neither. An internal score carries the same assumptions as the methods it judges.

> [!DEEPER] Going deeper: cost, and DBSCAN's successors
> Each point needs one neighbourhood query. With a spatial index such as a [k-d tree](/k-nearest-neighbours#search) in low dimensions, a query costs about $O(\log n)$ and DBSCAN about $O(n \log n)$; without one, or when $\varepsilon$ covers most of the data, it is $O(n^2)$. **OPTICS** orders the points so that the clusterings for every $\varepsilon$ up to a maximum can be read off one plot. **HDBSCAN** builds a hierarchy over all densities and keeps the clusters that persist longest, which handles groups of different density and leaves only minPts (as a minimum cluster size) to choose; scikit-learn has both.

> [!NOORAL] Practice in Nooral
> - [Choosing ε and minPts](nooral:topic/dbscan-params) runs DBSCAN over a range of ε and shows where the clusters merge or dissolve into noise.
> - [Label the points](nooral:exercise/un-x-dbscan-labels) asks for core, border or noise for each point of a small set.

<Quiz id="q5" />

## Gaussian mixtures and the EM algorithm {#gmm}

k-means gives each point exactly one cluster and draws every cluster as a circle. A **Gaussian mixture** relaxes both. It supposes each point was made by choosing a component $j$ with probability $\pi_j$ and then drawing from a [multivariate Gaussian](/probability-and-statistics-for-ml#multivariate) $\mathcal{N}(\mu_j, \Sigma_j)$ with its own mean and covariance. The density of a point is

$$
p(x) = \sum_{j=1}^{k} \pi_j\, \mathcal{N}(x \mid \mu_j, \Sigma_j),
$$

with $\pi_j \ge 0$ and $\sum_j \pi_j = 1$. The covariance $\Sigma_j$ lets a component be a tilted, stretched ellipse. The parameters are fitted by maximum likelihood, but the log-likelihood $\sum_i \ln \sum_j \pi_j \mathcal{N}(x_i \mid \mu_j, \Sigma_j)$ has a sum inside the logarithm and no closed-form maximum. The **EM algorithm** (expectation-maximisation) alternates two steps, much as Lloyd's algorithm does.

**E-step.** With the current parameters, compute the **responsibility** of each component for each point, the posterior probability that the point came from it:

$$
r_{ij} = \frac{\pi_j\, \mathcal{N}(x_i \mid \mu_j, \Sigma_j)}{\sum_{l} \pi_l\, \mathcal{N}(x_i \mid \mu_l, \Sigma_l)} .
$$

**M-step.** With the responsibilities fixed, refit each component as if point $i$ counted as $r_{ij}$ of a point. With $N_j = \sum_i r_{ij}$:

$$
\begin{aligned}
\pi_j &= \frac{N_j}{n}, \qquad
\mu_j = \frac{1}{N_j} \sum_i r_{ij}\, x_i,\\
\Sigma_j &= \frac{1}{N_j} \sum_i r_{ij}\,(x_i - \mu_j)(x_i - \mu_j)^\top .
\end{aligned}
$$

No EM iteration lowers the log-likelihood, for a reason much like the one for Lloyd's algorithm (the proof is in the box below). Like Lloyd's algorithm, EM stops at a local optimum that depends on the start, so implementations usually start from a k-means clustering.

**A worked E-step.** In one dimension, take two components with equal weights $\pi_1 = \pi_2 = 0.5$, means 0 and 4, and variance 1. The weights and the factors $1/\sqrt{2\pi}$ cancel in the ratio, and the squared terms leave

$$
r_1(x) = \frac{1}{1 + e^{\left(x^2 - (x - 4)^2\right)/2}} = \frac{1}{1 + e^{4x - 8}} .
$$

At $x = 1$ this is $1/(1 + e^{-4}) = 0.9820$; at the midpoint $x = 2$ it is 0.5; at $x = 3$ it is 0.0180. For the four points 0, 1, 3 and 4 the responsibilities of component 1 are 0.9997, 0.9820, 0.0180 and 0.0003, they add up to $N_1 = 2$, and the M-step moves its mean to

$$
\mu_1 = \frac{1}{2} \sum_i r_{i1} x_i = 0.5187,
$$

a little right of 0.5, the plain mean of 0 and 1, because the points 3 and 4 still pull with a small weight.

**k-means is the hard limit of a mixture.** Give every component the same weight and the same round covariance $\sigma^2 I$. Then $r_{ij}$ is proportional to $e^{-\lVert x_i - \mu_j \rVert^2 / (2\sigma^2)}$, and as $\sigma^2$ shrinks the nearest mean's term dominates, so its responsibility tends to 1 and the others to 0. In the example above with $\sigma^2 = 0.25$, the exponent becomes $(4x - 8)/\sigma^2$, and at $x = 1$ the responsibility is $1/(1 + e^{-16}) = 0.9999999$. With hard responsibilities the E-step is the assign step and the M-step mean is the update step: that is Lloyd's algorithm. A mixture is therefore a soft k-means that can also learn each group's shape, size and weight.

![Top: the two Gaussian bells of the example. Bottom: the responsibility of the left component, falling from one to zero from left to right, as an S-shaped curve through one half at the midpoint when the variance is 1, and as a nearly vertical step there when the variance is 0.25. The value at x = 1 is marked on the S-curve.](figures/gmm-soft.svg)

*Figure 5. Responsibilities of the left component. As the variance shrinks the soft assignment turns into the hard nearest-centre rule of k-means.*

**Choosing the number of components with BIC.** More components always raise the likelihood, so it cannot choose $k$ alone. The **Bayesian information criterion** charges for every free parameter:

$$
\text{BIC} = p \ln n - 2 \ln \hat{L},
$$

where $\hat{L}$ is the maximised likelihood and $p$ the number of free parameters; lower is better. A full-covariance mixture of $k$ components in $d$ dimensions has $kd$ mean entries, $k\,d(d+1)/2$ covariance entries (each covariance matrix is symmetric) and $k - 1$ weights (they must add up to 1). For $d = 2$ and $k = 3$ that is $6 + 9 + 2 = 17$.

Nooral fits three full-covariance components by EM to 90 points in three stretched groups. EM stops after 15 iterations with a mean log-likelihood of −2.3280 per point, so

$$
\begin{aligned}
\text{BIC} &= 17 \ln 90 - 2 \times 90 \times (-2.3280)\\
&= 76.50 + 419.04 = 495.5 .
\end{aligned}
$$

The answer is soft: point 13, where two ellipses overlap, is 67% one component and 33% another.

<NooralReplay input="verify/nooral/gmm-em.json" label="Replay these EM iterations in Nooral" />

The program below makes 300 points in three groups and stretches and tilts them with one linear map, so every group becomes a slanted ellipse. It computes BIC for 1 to 5 components, then compares k-means with a three-component mixture.

```python title="gmm.py"
import numpy as np
from sklearn.cluster import KMeans
from sklearn.datasets import make_blobs
from sklearn.metrics import adjusted_rand_score
from sklearn.mixture import GaussianMixture

X, y = make_blobs(n_samples=300, centers=3, random_state=170)
X = X @ np.array([[0.6, -0.6], [-0.4, 0.8]])          # stretch and tilt the groups
for k in range(1, 6):
    gm = GaussianMixture(n_components=k, random_state=0).fit(X)
    print(f"k = {k}: BIC {gm.bic(X):.1f}")

gm = GaussianMixture(n_components=3, random_state=0).fit(X)
km = KMeans(n_clusters=3, n_init=10, random_state=0).fit(X)
print(f"ARI: k-means {adjusted_rand_score(y, km.labels_):.4f}, "
      f"mixture {adjusted_rand_score(y, gm.predict(X)):.4f}")
```

```text output-of="gmm.py"
k = 1: BIC 2157.9
k = 2: BIC 1834.3
k = 3: BIC 1605.2
k = 4: BIC 1634.9
k = 5: BIC 1665.2
ARI: k-means 0.5566, mixture 1.0000
```

BIC is lowest, 1605.2, at three components, the number of groups the data was made from. k-means can only draw round clusters, so it cuts across the slanted groups and reaches ARI 0.5566, while the mixture recovers every group exactly.

scikit-learn's `covariance_type` trades shape for parameters: `full` gives each component its own ellipse, `tied` makes all components share one covariance matrix, `diag` allows only axis-aligned ellipses, and `spherical` only circles, the shape k-means assumes.

> [!DEEPER] Going deeper: why EM climbs, and how it can fail
> For any distribution $q_i$ over the components of point $i$, [Jensen's inequality](/probability-and-statistics-for-ml#expectation) for the concave logarithm gives
>
> $$
> \begin{aligned}
> \ln p(x_i) &= \ln \sum_j q_{ij} \frac{\pi_j \mathcal{N}(x_i \mid \mu_j, \Sigma_j)}{q_{ij}}\\
> &\ge \sum_j q_{ij} \ln \frac{\pi_j \mathcal{N}(x_i \mid \mu_j, \Sigma_j)}{q_{ij}} .
> \end{aligned}
> $$
>
> The E-step sets $q_{ij} = r_{ij}$, which makes the bound equal to the log-likelihood at the current parameters. The M-step maximises the bound over the parameters with $q$ fixed, which is the weighted fit above. The log-likelihood after the M-step is at least the new bound, which is at least the old bound, which equalled the old log-likelihood. **A failure mode:** if a component sits on a single point and its variance shrinks toward 0, its density at that point and the likelihood grow without limit. Such a maximum is meaningless, so implementations add a small constant to every covariance diagonal (`reg_covar=1e-6` by default in scikit-learn) and can restart from several initialisations (`n_init`).

> [!NOORAL] Practice in Nooral
> - [Gaussian mixtures fitted by EM](nooral:topic/gmm-em) shows the ellipses and the log-likelihood after each iteration.
> - [How many components? BIC](nooral:topic/gmm-bic) fits one to six components and marks the lowest BIC.

<Quiz id="q6" />

<Quiz id="q7" />

## Scoring a clustering against labels {#evaluation}

The internal scores so far need no labels. Inertia only compares runs with the same $k$. The silhouette works across $k$ but favours round groups, and DBSCAN's noise points must be left out first: passed in with label −1, they count as one extra, scattered cluster and pull the score down. If fewer than two clusters remain, the silhouette is not defined.

When true labels exist, for instance when a method is tested on data whose classes are known, a clustering can be compared with them. Accuracy does not work directly, because cluster numbers are arbitrary names: a clustering that calls the first class 1 and the second class 0 is perfect. External scores are built so that renaming the clusters changes nothing.

**The adjusted Rand index** looks at pairs of points. The Rand index is the fraction of the $\binom{n}{2}$ pairs on which the clustering and the labels agree, both putting the pair together or both putting it apart. Even a random clustering agrees on many pairs, so the ARI subtracts the agreement expected by chance:

$$
\text{ARI} = \frac{\text{RI} - \mathbb{E}[\text{RI}]}{\max \text{RI} - \mathbb{E}[\text{RI}]} .
$$

It is 1 for a perfect match, about 0 for a random labelling, and can be negative.

**Homogeneity, completeness and the V-measure** use [entropy](/probability-and-statistics-for-ml#entropy). Write $C$ for the true class of a point and $K$ for its cluster.

- **Homogeneity** $h = 1 - H(C \mid K)/H(C)$ is 1 when each cluster contains points of one class only.
- **Completeness** $c = 1 - H(K \mid C)/H(K)$ is 1 when each class lies in one cluster only.
- **The V-measure** is their harmonic mean, $V = 2hc/(h + c)$.

Putting every point in its own cluster gives $h = 1$, and putting all points in one cluster gives $c = 1$, so neither score means much alone. The program scores four clusterings of six points whose true classes are 0, 0, 0, 1, 1, 1.

```python title="metrics.py"
from sklearn.metrics import adjusted_rand_score, homogeneity_completeness_v_measure

truth = [0, 0, 0, 1, 1, 1]
cases = {
    "perfect, renamed": [1, 1, 1, 0, 0, 0],
    "class 1 split": [0, 0, 0, 1, 1, 2],
    "all in one": [0, 0, 0, 0, 0, 0],
    "one point wrong": [0, 0, 1, 1, 1, 1],
}
for name, pred in cases.items():
    h, c, v = homogeneity_completeness_v_measure(truth, pred)
    ari = adjusted_rand_score(truth, pred)
    print(f"{name:>16}: h {h:.4f}, c {c:.4f}, V {v:.4f}, ARI {ari:.4f}")
```

```text output-of="metrics.py"
perfect, renamed: h 1.0000, c 1.0000, V 1.0000, ARI 1.0000
   class 1 split: h 1.0000, c 0.6853, V 0.8133, ARI 0.7059
      all in one: h 0.0000, c 1.0000, V 0.0000, ARI 0.0000
 one point wrong: h 0.4591, c 0.5000, V 0.4787, ARI 0.3243
```

**Problem.** Derive the homogeneity, completeness and V-measure of the "class 1 split" clustering by hand.

> [!SOLUTION] Show solution
>
> 1. Every cluster is pure: cluster 0 holds three points of class 0, cluster 1 two points of class 1, cluster 2 one point of class 1. Knowing the cluster settles the class, so $H(C \mid K) = 0$ and $h = 1$.
>
> 2. The clusters have sizes 3, 2 and 1 out of 6, so
>
>    $$
>    \begin{aligned}
>    H(K) &= -\tfrac{1}{2}\ln\tfrac{1}{2} - \tfrac{1}{3}\ln\tfrac{1}{3} - \tfrac{1}{6}\ln\tfrac{1}{6}\\
>    &= 1.0114 .
>    \end{aligned}
>    $$
>
> 3. Class 0 lies in one cluster, which contributes nothing to $H(K \mid C)$. Class 1, half of the points, is split 2 : 1 between clusters 1 and 2:
>
>    $$
>    \begin{aligned}
>    H(K \mid C) &= \tfrac{1}{2}\left(-\tfrac{2}{3}\ln\tfrac{2}{3} - \tfrac{1}{3}\ln\tfrac{1}{3}\right)\\
>    &= \tfrac{1}{2} \times 0.6365 = 0.3183 .
>    \end{aligned}
>    $$
>
> 4. So $c = 1 - 0.3183/1.0114 = 0.6853$, and
>
>    $$
>    V = \frac{2 \times 1 \times 0.6853}{1 + 0.6853} = 0.8133 .
>    $$

**Problem.** Compute the ARI of the "one point wrong" clustering by counting pairs.

> [!SOLUTION] Show solution
>
> 1. The table of class against cluster has rows (2, 1) for class 0 and (0, 3) for class 1. Pairs together in both: $\binom{2}{2} + \binom{3}{2} = 1 + 3 = 4$.
>
> 2. Pairs together in the truth: $\binom{3}{2} + \binom{3}{2} = 6$. Pairs together in the clustering, whose clusters have sizes 2 and 4: $\binom{2}{2} + \binom{4}{2} = 1 + 6 = 7$. All pairs: $\binom{6}{2} = 15$.
>
> 3. The pairs on which the two agree are the 4 together in both plus those apart in both, $15 - (6 + 7 - 4) = 6$, so $\text{RI} = 10/15$. A random clustering with the same cluster sizes puts any given pair together with probability $7/15$. It therefore expects $6 \times 7/15 = 2.8$ pairs together in both and $15 - 6 - 7 + 2.8 = 4.8$ apart in both, 7.6 agreements in all. At most all 15 pairs can agree. Every term of the formula carries the same factor $1/15$, which cancels, so
>
>    $$
>    \text{ARI} = \frac{10 - 7.6}{15 - 7.6} = \frac{2.4}{7.4} = 0.3243 .
>    $$
>
>    A single misplaced point out of six costs more than two thirds of the score, because it breaks 5 of the 15 pairs.

<Quiz id="q8" />

**Where distances stop helping.** Every method in this chapter trusts distances. Suppose a data set has 50 features and every pairwise distance lies between 9 and 11. Then "nearest" and "crowded" carry little information, the [curse of dimensionality](/k-nearest-neighbours#curse) at work, and k-means, DBSCAN and the silhouette all struggle. The usual remedy is to cluster in fewer dimensions, found by [PCA and its relatives](/pca-and-dimensionality-reduction) in the next chapter.
