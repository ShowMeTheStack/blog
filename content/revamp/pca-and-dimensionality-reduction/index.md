---
title: "PCA and Dimensionality Reduction: SVD, t-SNE, UMAP and Anomaly Detection"
slug: "pca-and-dimensionality-reduction"
date: "2026-12-14"
updated: "2026-12-14"
description: "How to describe many features with a few: principal component analysis derived from the covariance matrix and computed by the SVD, how many components to keep, whitening, LDA and factor analysis, t-SNE and UMAP maps, autoencoders, and anomaly detection by reconstruction error and isolation forests."
tags: [machine-learning, pca, svd, dimensionality-reduction, tsne, umap, anomaly-detection, isolation-forest, scikit-learn]
series: "Machine Learning with Python"
series_order: 21
teaches: [pca-covariance-eigendecomposition, pca-variance-maximisation-derivation, pca-via-svd, explained-variance-ratio, choosing-number-of-components, pca-reconstruction-error, standardize-before-pca, whitening, factor-analysis-and-lda, tsne, tsne-perplexity, umap, autoencoder-as-nonlinear-pca, anomaly-detection, isolation-forest, reconstruction-error-anomaly]
mentions: [eigenvalues-eigenvectors, symmetric-eigendecomposition, svd-intuition, covariance-correlation, standard-minmax-robust-scaling, curse-of-dimensionality, lda-classifier, kl-divergence, entropy, autoencoder, mlp-architecture, sklearn-pipelines, auc, one-class-svm, dbscan-core-border-noise, outlier-detection-iqr-z]
prerequisites: [linear-algebra-and-calculus-for-ml, probability-and-statistics-for-ml, unleashing-hidden-patterns-an-introduction-to-unsupervised-learning]
merged_from: []
---

A table with 13 measurements per wine, 64 pixels per digit image or thousands of gene readings per sample is hard to look at and can be slow and noisy to model. Often the features are strongly related: in the Wine data, phenols and flavanoids rise and fall together, so two columns carry much the same information. Dimensionality reduction replaces the many features with a few new ones that keep what matters. Fewer features can be plotted, stored and fitted faster, and dropping the directions that carry mostly noise can help a model generalise. Distance-based methods also suffer as the number of features grows, the [curse of dimensionality](/k-nearest-neighbours#curse).

The chapter derives principal component analysis (PCA) from the covariance matrix, computes it with the singular value decomposition and shows how many components to keep. Then come whitening, LDA, which uses class labels, and factor analysis, which models noise; t-SNE and UMAP, which draw nonlinear maps; and autoencoders. The last section finds anomalies with PCA's reconstruction error and with the isolation forest.

**Prerequisites:** [eigenvalues, eigenvectors](/linear-algebra-and-calculus-for-ml#eigen) and [the SVD](/linear-algebra-and-calculus-for-ml#svd), [covariance](/probability-and-statistics-for-ml#correlation), and [clustering](/unleashing-hidden-patterns-an-introduction-to-unsupervised-learning), the other half of unsupervised learning. As everywhere in this series, the data matrix $X$ is $n \times d$, one row per example.

## The direction of greatest variance {#greatest-variance}

Take 60 points in the plane that form one tilted cloud. To describe each point by one number instead of two, choose a line through the middle of the cloud and record where each point's shadow falls on it. The shadows keep the most information when they are spread out as much as possible, because points that were far apart then stay far apart. PCA chooses that line.

![A tilted cloud of 60 points with its mean marked. A long arrow along the cloud is PC1, with variance 3.013 along it; a short arrow at right angles is PC2, with variance 0.306.](figures/pca-directions.svg)

*Figure 1. The 60-point cloud and its two principal components, drawn from the mean. The arrows are as long as two standard deviations along each direction.*

**The variance along a direction.** First centre the data: subtract the mean $\mu$ from every row, so $z_i = x_i - \mu$. For a unit vector $u$ (one with $u^\top u = 1$), the shadow of point $i$ is the number $t_i = u^\top z_i$. The shadows have mean zero, so their variance is

$$
\begin{aligned}
\operatorname{Var}(t) &= \frac{1}{n-1}\sum_{i=1}^{n} (u^\top z_i)^2 \\
&= u^\top C\, u,
\end{aligned}
$$

where $C = \frac{1}{n-1} Z^\top Z$ is the sample covariance matrix and $Z$ holds the centred rows. The whole question has become: which unit vector $u$ makes $u^\top C u$ largest?

**The derivation.** Maximise $u^\top C u$ subject to $u^\top u = 1$ with a [Lagrange multiplier](/introduction-to-support-vector-machines-svms#dual) $\lambda$:

$$
L(u, \lambda) = u^\top C u - \lambda\,(u^\top u - 1).
$$

Setting the gradient with respect to $u$ to zero gives $2Cu - 2\lambda u = 0$, that is,

$$
C u = \lambda u .
$$

So the best direction is an eigenvector of the covariance matrix. Multiplying both sides by $u^\top$ shows what the eigenvalue means: $u^\top C u = \lambda\, u^\top u = \lambda$. The variance along an eigenvector is its eigenvalue, so the maximum is reached at the eigenvector with the **largest** eigenvalue. That eigenvector is the first principal component, PC1.

The second component maximises the same variance among unit vectors at right angles to PC1. Adding a second multiplier for the constraint $u^\top u_1 = 0$ and repeating the argument shows that the new multiplier is zero, so the answer is again an eigenvector: the one with the second largest eigenvalue. In general:

> [!THEOREM] Principal components
> For centred data with covariance matrix $C$, the principal components are the eigenvectors $u_1, u_2, \dots, u_d$ of $C$, ordered by their eigenvalues $\lambda_1 \ge \lambda_2 \ge \dots \ge \lambda_d \ge 0$. The variance of the data along $u_j$ is $\lambda_j$, and the $u_j$ are orthonormal.

Because $C$ is symmetric, its eigenvectors can be chosen orthonormal, and because $u^\top C u$ is a variance, no eigenvalue is negative. The total variance, the sum of the diagonal of $C$, equals $\lambda_1 + \dots + \lambda_d$: PCA rotates the axes and keeps all of the spread.

**The 60 points.** Their mean is (2.11, 0.93) and their covariance matrix is

$$
C = \begin{pmatrix} 1.989 & 1.313 \\ 1.313 & 1.330 \end{pmatrix}.
$$

For a symmetric $2 \times 2$ matrix with diagonal $a$, $c$ and off-diagonal $b$, the eigenvalues are

$$
\lambda = \frac{a+c}{2} \pm \sqrt{\Big(\frac{a-c}{2}\Big)^2 + b^2}.
$$

Here $(a+c)/2 = 1.6593$ and the square root is 1.3533, so $\lambda_1 = 3.013$ and $\lambda_2 = 0.306$. The eigenvector for $\lambda_1$ is proportional to $(b,\ \lambda_1 - a)$, which normalises to $u_1 = (0.788,\ 0.615)$, a line about 38° above the horizontal. PC1 carries $3.013 / 3.319$, or 91%, of the variance.

Any other direction does worse. A unit vector at angle $\theta$ from PC1 is $\cos\theta\, u_1 + \sin\theta\, u_2$, and the variance along it is $\lambda_1 \cos^2\theta + \lambda_2 \sin^2\theta$. At 25° from PC1 that is 2.529, at 55° it is 1.196, and at 90° it is 0.306.

<NooralReplay input="verify/nooral/pca-project.json" label="Replay this in Nooral" />

The replay draws the shadows on each trial direction and then on PC1. Nooral runs in the browser and sends nothing anywhere.

**Problem.** A data set has covariance matrix $\begin{pmatrix} 5 & 2 \\ 2 & 2 \end{pmatrix}$. Find the variance along each principal component, the direction of PC1 and the share of the variance PC1 explains.

> [!SOLUTION] Show solution
>
> 1. Here $a = 5$, $b = 2$, $c = 2$, so
>
>    $$
>    \begin{aligned}
>    \lambda &= \frac{7}{2} \pm \sqrt{\Big(\frac{3}{2}\Big)^2 + 2^2}\\
>    &= 3.5 \pm 2.5.
>    \end{aligned}
>    $$
>
>    The variances are $\lambda_1 = 6$ and $\lambda_2 = 1$.
>
> 2. PC1 is proportional to $(b,\ \lambda_1 - a) = (2, 1)$. Dividing by its length $\sqrt{5}$ gives $u_1 = (0.894,\ 0.447)$.
>
> 3. Check: $C u_1 = (5 \cdot 2 + 2 \cdot 1,\ 2 \cdot 2 + 2 \cdot 1)/\sqrt5 = (12, 6)/\sqrt5 = 6\, u_1$.
>
> 4. The share is $6 / (6 + 1) = 0.857$, about 86%.

<Quiz id="q1" />

## Projection and reconstruction error {#reconstruction}

Keeping $k$ of the $d$ components describes each example by $k$ numbers, its **scores**:

$$
t_{ij} = u_j^\top (x_i - \mu), \qquad j = 1, \dots, k.
$$

The scores can be turned back into a point in the original space. The **reconstruction** of $x_i$ is the mean plus the kept components, each scaled by its score:

$$
\hat{x}_i = \mu + \sum_{j=1}^{k} t_{ij}\, u_j .
$$

With $k = 1$ on the 60 points, each point slides at right angles onto the PC1 line. What is lost is the part of each point along the dropped directions.

![The same 60 points with the PC1 line through their mean. Each point is joined by a short segment, at right angles to the line, to its reconstruction on the line. The squared lengths of the segments add up to 18.053, which is 59 times 0.30599.](figures/pca-reconstruction.svg)

*Figure 2. Keeping only PC1. Each segment joins a point to its reconstruction; the segments are at right angles to PC1.*

**The error is the dropped variance.** Since the $u_j$ form an orthonormal basis, every centred point is the sum of its parts along all $d$ components, $z_i = \sum_j t_{ij} u_j$. The reconstruction keeps the first $k$ parts, so the residual is the rest:

$$
x_i - \hat{x}_i = \sum_{j > k} t_{ij}\, u_j .
$$

The $u_j$ are orthonormal, so the squared length of the residual is $\sum_{j>k} t_{ij}^2$. Summing over all points and using $\sum_i t_{ij}^2 = (n-1)\lambda_j$, the definition of the variance along $u_j$:

$$
\sum_{i=1}^{n} \lVert x_i - \hat{x}_i \rVert^2 = (n-1) \sum_{j>k} \lambda_j .
$$

For the 60 points with $k = 1$, the squared error is $59 \times 0.30599 = 18.053$, which is also what adding up the squared segments in Figure 2 gives.

The same identity gives a second view of PCA. The total squared distance of the points from their mean is $(n-1)(\lambda_1 + \dots + \lambda_d)$, and it splits into the part the reconstruction keeps and the part it loses, as the two legs of a right triangle split a squared hypotenuse. Maximising the variance kept is therefore the same as minimising the squared reconstruction error: no other $k$-dimensional plane through the data gives a smaller error.

**Problem.** Eleven points have the covariance matrix of the previous problem, with eigenvalues 6 and 1. What is the total squared reconstruction error when only PC1 is kept, and what is it when both components are kept?

> [!SOLUTION] Show solution
>
> 1. With $n = 11$, the factor is $n - 1 = 10$.
> 2. Keeping PC1 drops $\lambda_2 = 1$, so the error is
>
>    $$
>    10 \times 1 = 10.
>    $$
>
> 3. Keeping both components drops nothing, so the error is 0: two components in two dimensions reproduce every point exactly.

<Quiz id="q2" />

## PCA by the singular value decomposition {#svd}

Forming $C$ and finding its eigenvectors works. The [singular value decomposition](/linear-algebra-and-calculus-for-ml#svd) of the centred data matrix gives the same components without forming $C$. Write

$$
Z = U S V^\top,
$$

where $U$ ($n \times r$) and $V$ ($d \times r$) have orthonormal columns and $S$ is diagonal with the singular values $s_1 \ge s_2 \ge \dots \ge 0$. Then

$$
\begin{aligned}
Z^\top Z &= V S U^\top U S V^\top \\
&= V S^2 V^\top ,
\end{aligned}
$$

which is an eigendecomposition. So the columns of $V$ are the principal components, the eigenvalues are $\lambda_j = s_j^2/(n-1)$, and the scores of all points are $T = ZV = US$.

The SVD route has two advantages. It never forms $Z^\top Z$, which squares the condition number of the problem and can wipe out the small eigenvalues in rounding. And when only the top $k$ components are needed from a large matrix, randomised SVD finds them without computing the rest. scikit-learn's `PCA` chooses by the shape of the data: randomised SVD for large inputs, and for tall, narrow data such as Wine an eigendecomposition of $C$, which is faster there.

The program below runs PCA three ways on the Wine data, 178 wines with 13 chemical measurements each, standardised (the reason comes [later](#standardize)).

```python title="pca_two_ways.py"
import numpy as np
from sklearn.datasets import load_wine
from sklearn.decomposition import PCA
from sklearn.preprocessing import StandardScaler

Z = StandardScaler().fit_transform(load_wine().data)  # 178 x 13, centred
n = Z.shape[0]

lam, V = np.linalg.eigh(Z.T @ Z / (n - 1))  # covariance, ascending
lam, V = lam[::-1], V[:, ::-1]              # largest first

U, s, Vt = np.linalg.svd(Z, full_matrices=False)
pca = PCA().fit(Z)

print("eigh:   ", np.round(lam[:4], 4))
print("SVD:    ", np.round(s[:4] ** 2 / (n - 1), 4))
print("sklearn:", np.round(pca.explained_variance_[:4], 4))
print("same directions up to sign:",
      np.allclose(np.abs(V.T), np.abs(Vt)),
      np.allclose(np.abs(V.T), np.abs(pca.components_)))
print("PC1 signs, eigh vs sklearn:", np.sign(V[0, 0]), np.sign(pca.components_[0, 0]))
ratio = pca.explained_variance_ratio_
print("ratios:", np.round(ratio[:3], 4), "cumulative at 8:", round(ratio[:8].sum(), 4))
print("components for 90%:", PCA(n_components=0.90).fit(Z).n_components_)
```

```text output-of="pca_two_ways.py"
eigh:    [4.7324 2.5111 1.4542 0.9242]
SVD:     [4.7324 2.5111 1.4542 0.9242]
sklearn: [4.7324 2.5111 1.4542 0.9242]
same directions up to sign: True True
PC1 signs, eigh vs sklearn: -1.0 1.0
ratios: [0.362  0.1921 0.1112] cumulative at 8: 0.9202
components for 90%: 8
```

All three agree on the eigenvalues and on the directions, except for one sign. If $u$ is an eigenvector, so is $-u$, and nothing in the data prefers one of them. scikit-learn fixes the sign by its own rule so that repeated runs agree, but a component that points the other way in another library is the same component, and the sign of a single weight on its own means nothing.

> [!DEEPER] Going deeper
> **Low-rank approximation.** Keeping $k$ terms of the SVD gives $Z_k = U_k S_k V_k^\top$. By the Eckart-Young theorem, no matrix of rank $k$ is closer to $Z$ in squared error, and the error is $s_{k+1}^2 + \dots + s_r^2 = (n-1)\sum_{j>k}\lambda_j$, the identity of the previous section. This is PCA as compression: for Wine with $k = 2$, the $178 \times 13 = 2314$ numbers are replaced by $178 \times 2$ scores, $2 \times 13$ weights and the 13 means, 395 numbers in all.
>
> **Matrix factorisation for recommenders.** A ratings matrix (users by items) is approximated by a product of two thin matrices, a vector per user and a vector per item, so that a predicted rating is a dot product. It is the same low-rank idea, with two changes: most entries are missing, so the fit uses only the observed ratings (by alternating least squares or gradient descent) instead of an SVD of a full matrix, and a penalty on the vectors keeps them small.

## Explained variance and how many components to keep {#explained-variance}

The **explained variance ratio** of component $j$ is its share of the total variance,

$$
r_j = \frac{\lambda_j}{\lambda_1 + \lambda_2 + \dots + \lambda_d}.
$$

For the standardised Wine data the first three components explain 36%, 19% and 11%. Their running total passes 90% at 8 components, so the last 5 of the 13 directions together hold under a tenth of the spread.

![Bar chart of the explained variance ratio of the 13 principal components of the standardised Wine data, falling from 36% for PC1 through 19% and 11% to under 1% for PC13. A rising line shows the running total, which crosses a dashed 90% line at component 8.](figures/scree-wine.svg)

*Figure 3. A scree plot for Wine: the share of each component (bars) and the running total (line).*

<NooralReplay input="verify/nooral/pca-variance.json" label="Replay this in Nooral" />

There is no single correct number of components. The usual rules are:

- **A variance threshold.** Keep the fewest components whose running total reaches 90% or 95%. `PCA(n_components=0.90)` does this directly and picks 8 for Wine; 95% would need 10.
- **The elbow of the scree plot.** Keep the components before the bars flatten out. For Wine the drop slows after about 3.
- **Kaiser's rule.** On standardised data each original feature has variance about 1, so keep the components with $\lambda_j > 1$, the ones that carry more than a single feature's worth. Wine's eigenvalues are 4.73, 2.51, 1.45 and then 0.92, so the rule keeps 3.
- **The task.** When PCA feeds a model, treat $k$ as a hyperparameter and choose it by [cross-validation of the whole pipeline](/ml-pipelines-leakage-and-imbalance#grid-search). For a picture, $k$ is 2 or 3, and the explained variance says how much the picture leaves out: two components show 55% of Wine's variance.

> [!NOORAL] Practice in Nooral
> - [PCA: the direction of greatest spread](nooral:lesson/un-pca) builds the components from the covariance step by step.
> - [How many components to keep](nooral:lesson/un-pcavar) reads scree plots and running totals.
> - [Rebuilding images from a few components](nooral:topic/pca-recon) shows the reconstruction improve as components are added.
> - [Components for 90%](nooral:exercise/un-x-pca-k) asks for the number of components from a list of eigenvalues and checks it.

<Quiz id="q3" />

## Standardise before PCA {#standardize}

PCA looks for variance, and variance depends on units. In the raw Wine data, proline is measured in milligrams per litre and has variance about 99167, while hue has variance 0.0522. The largest variance in the table is then simply the proline column, and PC1 points almost exactly along it.

<details><summary>The program and its output</summary>

```python title="scale_matters.py"
import numpy as np
from sklearn.datasets import load_iris, load_wine
from sklearn.decomposition import PCA
from sklearn.preprocessing import StandardScaler

wine = load_wine()
raw = PCA(2).fit(wine.data)
top = np.argmax(np.abs(raw.components_[0]))
print("wine, raw ratios:", np.round(raw.explained_variance_ratio_, 4))
print("  PC1 is mostly", wine.feature_names[top],
      "with weight", round(abs(raw.components_[0, top]), 4))
print("  variance of proline:", round(wine.data[:, 12].var(ddof=1), 1),
      "of hue:", round(wine.data[:, 10].var(ddof=1), 4))

X = load_iris().data
for name, data in [("raw", X), ("standardised", StandardScaler().fit_transform(X))]:
    r = PCA(2).fit(data).explained_variance_ratio_
    print(f"iris, {name}: {np.round(r, 4)}, together {r.sum():.4f}")
```

```text output-of="scale_matters.py"
wine, raw ratios: [0.9981 0.0017]
  PC1 is mostly proline with weight 0.9998
  variance of proline: 99166.7 of hue: 0.0522
iris, raw: [0.9246 0.0531], together 0.9777
iris, standardised: [0.7296 0.2285], together 0.9581
```

</details>

On raw Wine, PC1 "explains" 99.8% of the variance, but all it has found is the unit of one column. After standardising, each feature has variance 1 and PC1 explains 36%, shared among many features.

The Iris flowers are measured in centimetres throughout, yet petal length varies far more than the other three, so the raw ratios are 0.925 and 0.053. Standardised, they become 0.730 and 0.229. Both answers are correct for their own question, which is why a reported explained variance means little without saying whether the data were scaled.

The rule: standardise when the features are in different units or on very different scales. PCA of standardised data is the eigendecomposition of the [correlation matrix](/probability-and-statistics-for-ml#correlation). Leave the data unscaled when all features share a unit and their variances are meaningful, as with the pixels of an image, where scaling would give the nearly constant border pixels as much weight as the strokes. The scaler, like PCA itself, must be fitted on the [training rows only](/ml-pipelines-leakage-and-imbalance#fit-on-train), which a [pipeline](/ml-pipelines-leakage-and-imbalance#pipelines) does automatically.

<Quiz id="q4" />

## Whitening {#whitening}

The scores of PCA are uncorrelated, but their variances are the eigenvalues, so PC1 still dominates every distance. **Whitening** divides each score by its standard deviation:

$$
w_{ij} = \frac{t_{ij}}{\sqrt{\lambda_j}} .
$$

The whitened features are uncorrelated and all have variance 1: their covariance matrix is the identity. Some methods want exactly this, such as independent component analysis, which looks for a further rotation of whitened data, and models that use a single length scale for every input. The cost is that whitening throws away the information that PC1 mattered more than PC8, and it inflates the small components, which often carry mostly noise, to the same size as the large ones.

The program also checks, on Wine, the error identity from [projection and reconstruction](#reconstruction).

```python title="whiten.py"
import numpy as np
from sklearn.datasets import load_wine
from sklearn.decomposition import PCA
from sklearn.preprocessing import StandardScaler

Z = StandardScaler().fit_transform(load_wine().data)
n = Z.shape[0]
lam = PCA().fit(Z).explained_variance_
for k in (1, 2, 8):
    p = PCA(k).fit(Z)
    err = ((Z - p.inverse_transform(p.transform(Z))) ** 2).sum()
    print(f"k={k}: squared error {err:.3f}, (n-1) x dropped {(n - 1) * lam[k:].sum():.3f}")

plain, white = PCA(2).fit(Z), PCA(2, whiten=True).fit(Z)
T, W = plain.transform(Z), white.transform(Z)
print("variances of the scores:", np.round(T.var(axis=0, ddof=1), 4))
print("covariance after whitening:", (np.round(np.cov(W.T), 4) + 0.0).tolist())
print("whitened inverse = plain inverse:",
      np.allclose(white.inverse_transform(W), plain.inverse_transform(T)))
```

```text output-of="whiten.py"
k=1: squared error 1476.359, (n-1) x dropped 1476.359
k=2: squared error 1031.897, (n-1) x dropped 1031.897
k=8: squared error 184.714, (n-1) x dropped 184.714
variances of the scores: [4.7324 2.5111]
covariance after whitening: [[1.0, 0.0], [0.0, 1.0]]
whitened inverse = plain inverse: True
```

The squared error equals $(n-1)$ times the dropped eigenvalues for every $k$. The plain scores have the eigenvalues 4.7324 and 2.5111 as variances, the whitened ones have variance 1. Whitening is reversible: `inverse_transform` multiplies by $\sqrt{\lambda_j}$ again, so a whitened PCA rebuilds the data exactly as well as a plain one with the same $k$.

## LDA and factor analysis {#lda-fa}

PCA never looks at labels, and it has no model of noise. Two older linear methods add one of these each.

**Linear discriminant analysis** uses the class labels to find directions that separate the classes. With class means $\mu_c$, class sizes $n_c$ and overall mean $\mu$, define the within-class and between-class scatter matrices

$$
\begin{aligned}
S_W &= \sum_c \sum_{i \in c} (x_i - \mu_c)(x_i - \mu_c)^\top ,\\
S_B &= \sum_c n_c\, (\mu_c - \mu)(\mu_c - \mu)^\top .
\end{aligned}
$$

LDA maximises Fisher's ratio $J(w) = \dfrac{w^\top S_B w}{w^\top S_W w}$: the class means should be far apart along $w$ while each class stays tight. The Lagrangian argument of PCA, with the constraint $w^\top S_W w = 1$, gives the generalised eigenproblem $S_B w = \lambda S_W w$. $S_B$ is built from $c$ deviations $\mu_c - \mu$ whose weighted sum is zero, so its rank is at most $c - 1$, and LDA finds at most $c - 1$ useful directions: 2 for the three Wine cultivars, 9 for ten digits. With two classes the single direction is $w \propto S_W^{-1}(\mu_1 - \mu_0)$.

The same model, with Gaussian classes sharing one covariance matrix, gives the LDA classifier of the [generative-classifiers chapter](/naive-bayes-have-you-been-spammed#lda-qda).

<details><summary>The program and its output</summary>

```python title="lda_vs_pca.py"
import numpy as np
from sklearn.datasets import load_wine
from sklearn.decomposition import PCA, FactorAnalysis
from sklearn.discriminant_analysis import LinearDiscriminantAnalysis as LDA
from sklearn.model_selection import cross_val_score
from sklearn.neighbors import KNeighborsClassifier
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import StandardScaler

wine = load_wine()
X, y = wine.data, wine.target
Z = StandardScaler().fit_transform(X)
print("LDA ratios:", np.round(LDA(n_components=2).fit(Z, y).explained_variance_ratio_, 4))

for name, reduce in [("PCA", PCA(2)), ("LDA", LDA(n_components=2))]:
    model = make_pipeline(StandardScaler(), reduce, KNeighborsClassifier(5))
    acc = cross_val_score(model, X, y, cv=5).mean()
    print(f"5-NN on 2 {name} components: accuracy {acc:.4f}")

fa = FactorAnalysis(n_components=2, random_state=0).fit(Z)
for j in (6, 2):
    print(f"noise variance of {wine.feature_names[j]}: {fa.noise_variance_[j]:.3f}")
```

```text output-of="lda_vs_pca.py"
LDA ratios: [0.6875 0.3125]
5-NN on 2 PCA components: accuracy 0.9663
5-NN on 2 LDA components: accuracy 0.9889
noise variance of flavanoids: 0.080
noise variance of ash: 0.894
```

</details>

For LDA the ratios are shares of the between-class separation, not of the variance: the first direction does 69% of the separating. A 5-nearest-neighbour classifier on the two LDA features reaches 0.9889 accuracy in five-fold cross-validation, against 0.9663 on the two PCA features. LDA is fitted inside each fold here, because a method that has seen the labels of the test rows would make the score [look better than it is](/ml-pipelines-leakage-and-imbalance#selection-leak). With many features and few rows per class, $S_W$ is poorly estimated and LDA overfits; PCA first, or a shrinkage estimate of $S_W$, helps.

**Factor analysis** is a model of how the data arise. Each example comes from $k$ hidden factors $f \sim \mathcal{N}(0, I)$ mixed by a $d \times k$ loading matrix $\Lambda$, plus noise that is independent for each feature:

$$
\begin{aligned}
x &= \mu + \Lambda f + \varepsilon,\\
\varepsilon &\sim \mathcal{N}(0, \Psi),\ \Psi \text{ diagonal}.
\end{aligned}
$$

The covariance it implies is $\Lambda\Lambda^\top + \Psi$. The shared part $\Lambda\Lambda^\top$ explains the correlations between features, and each feature gets its own noise variance in $\Psi$. On standardised Wine with two factors, flavanoids has noise variance 0.080, so almost all of its variation is shared with other features, while ash has 0.894 and is mostly its own. PCA has no such split: it explains variance, including each feature's private noise. When all noise variances are equal, $\Psi = \sigma^2 I$, the model is probabilistic PCA, and as $\sigma^2 \to 0$ its solution becomes ordinary PCA. The factors are fitted by maximum likelihood and are determined only up to a rotation, which is why factor analysts rotate them (varimax) to make them easier to name.

<Quiz id="q5" />

## t-SNE: a map that keeps neighbours together {#tsne}

PCA projects onto a flat plane. When the data lie on a curved surface, or form groups that no plane separates, a projection piles them on top of one another. t-SNE (t-distributed stochastic neighbour embedding) gives up on preserving distances and keeps only who is whose neighbour, which is what a person looking at a scatter plot mostly wants.

**Probabilities in the data.** For each point $i$, t-SNE turns distances into a probability that $i$ would pick $j$ as its neighbour, with a Gaussian of width $\sigma_i$:

$$
p_{j|i} = \frac{\exp(-\lVert x_i - x_j\rVert^2 / 2\sigma_i^2)}{\sum_{m \ne i} \exp(-\lVert x_i - x_m\rVert^2 / 2\sigma_i^2)} .
$$

The width is chosen separately for each point so that its neighbour distribution has a given **perplexity**,

$$
\begin{aligned}
\operatorname{Perp}(P_i) &= 2^{H(P_i)},\\
H(P_i) &= -\sum_j p_{j|i} \log_2 p_{j|i}.
\end{aligned}
$$

Perplexity is the effective number of neighbours. If point $i$ spread its probability equally over 4 neighbours, the entropy would be 2 bits and the perplexity 4. A point in a dense region gets a small $\sigma_i$ and a point in a sparse region a large one, so every point has about the same number of effective neighbours. The two directions are then averaged, $p_{ij} = (p_{j|i} + p_{i|j})/2n$, so that the $p_{ij}$ add up to 1.

**Probabilities on the map.** The map positions $y_i$ get similarities from a Student t distribution with one degree of freedom:

$$
q_{ij} = \frac{(1 + \lVert y_i - y_j\rVert^2)^{-1}}{\sum_{m \ne l} (1 + \lVert y_m - y_l\rVert^2)^{-1}} .
$$

t-SNE moves the $y_i$ by [gradient descent](/gradient-descent-and-optimizers#surface) to make $Q$ match $P$, minimising the [KL divergence](/probability-and-statistics-for-ml#entropy) $\mathrm{KL}(P\,\|\,Q) = \sum_{i \ne j} p_{ij} \log (p_{ij}/q_{ij})$. The divergence punishes most heavily a pair with large $p_{ij}$ and small $q_{ij}$, neighbours drawn far apart, so neighbourhoods are kept, while the placement of far-apart points matters little.

**Why a heavy tail.** Many points can sit at a moderate distance from one point in 64 dimensions, but there is far less room at that distance on a plane. If the map used a Gaussian too, moderately distant points would have to be squeezed together, the crowding problem. The t kernel falls off much more slowly, so the same small similarity is reached at a larger distance, and groups can sit apart from each other.

![Two curves of similarity against distance, both starting at 1 at distance 0. The Gaussian kernel exp(−d²/2) falls to 0.011 at distance 3; the Student t curve, 1/(1 + d²), is still 0.1 there.](figures/tsne-kernels.svg)

*Figure 4. The Gaussian kernel used in the data and the heavy-tailed t kernel used on the map. At distance 3 the t kernel is about nine times larger.*

For the first iterations the $p_{ij}$ are multiplied by 12 (early exaggeration), which pulls each group into a tight clump while the map is still forming; then the true values take over. The gradient for point $i$ is

$$
\frac{\partial\, \mathrm{KL}}{\partial y_i} = 4 \sum_j (p_{ij} - q_{ij}) \frac{y_i - y_j}{1 + \lVert y_i - y_j\rVert^2},
$$

a pull towards $j$ when the pair is closer in the data than on the map and a push away otherwise.

<NooralReplay input="verify/nooral/tsne-run.json" label="Replay this in Nooral" />

The replay runs t-SNE on 48 points in 8 dimensions, four groups, with perplexity 12. Its final map keeps the groups, and its trustworthiness is 0.984. Trustworthiness compares each point's 5 nearest neighbours on the map with its neighbours in the data; it is 1 when every map neighbour is also a near neighbour in the data, and it falls as map neighbours that are far in the data appear.

The next program maps the 1797 digit images of scikit-learn, 64 pixels each, with PCA and with t-SNE at three perplexities. It runs t-SNE on one thread, because the Barnes-Hut approximation described below adds up forces in an order that depends on the threads, which can change the last digits of the result.

```python title="tsne_digits.py"
import os
os.environ["OMP_NUM_THREADS"] = "1"  # one thread: the same map on every run

import numpy as np
from sklearn.datasets import load_digits
from sklearn.decomposition import PCA
from sklearn.manifold import TSNE, trustworthiness

X, y = load_digits(return_X_y=True)  # 1797 images, 64 pixels each
pca_map = PCA(2).fit_transform(X)
print(f"PCA map: trustworthiness {trustworthiness(X, pca_map, n_neighbors=5):.3f}")

for perp in (5, 30, 50):
    tsne = TSNE(perplexity=perp, init="pca", random_state=0)
    Y = tsne.fit_transform(X)
    zeros = Y[y == 0]
    spread = np.sqrt(((zeros - zeros.mean(axis=0)) ** 2).sum(axis=1).mean())
    trust = trustworthiness(X, Y, n_neighbors=5)
    print(f"perplexity {perp}: KL {tsne.kl_divergence_:.2f}, "
          f"trustworthiness {trust:.3f}, spread of the 0s {spread:.0f}")
```

```text output-of="tsne_digits.py"
PCA map: trustworthiness 0.830
perplexity 5: KL 0.94, trustworthiness 0.996, spread of the 0s 14
perplexity 30: KL 0.75, trustworthiness 0.995, spread of the 0s 6
perplexity 50: KL 0.68, trustworthiness 0.994, spread of the 0s 4
```

The t-SNE maps keep neighbourhoods far better than the PCA plane (trustworthiness about 0.995 against 0.830). They also show how a t-SNE map must be read:

- **Cluster sizes mean nothing.** The cluster of zeros has spread 14 at perplexity 5 and 4 at perplexity 50, with the same data. t-SNE equalises density, so a tight group and a loose group in the data can come out the same size.
- **Distances between clusters mean little.** Only neighbourhoods are matched; two clusters drawn far apart need not be far apart in the data.
- **The KL values cannot be compared across perplexities**, because each perplexity defines a different $P$. The falling KL from 0.94 to 0.68 does not say that perplexity 50 is better.
- **Different seeds and perplexities give different pictures**, so compare several runs before trusting a pattern. Keep the perplexity well below the number of points (5 to 50 is the usual range; scikit-learn's default is 30).
- **There is no transform for new points.** scikit-learn's `TSNE` has no `transform` method, so t-SNE features cannot be computed for test rows. Use it to look at data and avoid clustering or training models on its output.

Exact t-SNE costs $O(n^2)$ per iteration; scikit-learn's default Barnes-Hut approximation lowers that to about $O(n \log n)$ by treating distant groups of points as one.

<Quiz id="q6" />

## UMAP in brief {#umap}

UMAP (uniform manifold approximation and projection) builds the same kind of map with a different recipe. It connects each point to its `n_neighbors` nearest neighbours (default 15) with weights that fall off with distance, measured from the nearest neighbour so that every point is connected to at least one other. The two directed weights of a pair are combined as $a + b - ab$, the probability that at least one of two independent edges exists. A 2-D layout, started from a spectral embedding of this graph, is then moved by stochastic gradient descent on a cross-entropy between the graph and the layout's own weights, with attraction along edges and repulsion from randomly sampled non-neighbours. The parameter `min_dist` (default 0.1) sets how tightly points may pack.

Compared with t-SNE, UMAP is usually faster on large data, often keeps more of the arrangement between groups, and can place new points into an existing map with `transform`. Its maps carry the same warnings: sizes and gaps are not reliable distances, and the picture changes with `n_neighbors` and the seed. UMAP is not part of scikit-learn; it comes in the separate `umap-learn` package.

> [!NOORAL] Practice in Nooral
> - [Maps that keep neighbours together](nooral:lesson/un-maps) compares PCA, t-SNE and UMAP-style maps of the same data.
> - [A UMAP-style map](nooral:topic/umap-run) builds the neighbour graph and pulls it into shape; try the preset with few neighbours.
> - [Reading a t-SNE map](nooral:exercise/un-x-map-choice) asks what a map can and cannot tell you.
> - [A tiny perplexity](nooral:exercise/un-x-perplexity) asks what happens when each point keeps only one or two neighbours.

## Autoencoders as nonlinear PCA {#autoencoder}

An **autoencoder** is a neural network trained to give back its own input through a narrow middle layer. An encoder maps $x$ to a short code $h = f(x)$, a decoder maps the code back to $\hat{x} = g(h)$, and training minimises the squared reconstruction error $\sum_i \lVert x_i - g(f(x_i)) \rVert^2$. The code is the reduced representation, like the PCA scores.

When both $f$ and $g$ are linear, the best possible autoencoder with $k$ code units reconstructs from the same subspace as PCA with $k$ components, a result of Baldi and Hornik. The code units span the PCA plane, though they need not be orthonormal or ordered by variance. The program trains a 13-2-13 network on standardised Wine.

<details><summary>The program and its output</summary>

```python title="autoencoder.py"
from sklearn.datasets import load_wine
from sklearn.decomposition import PCA
from sklearn.neural_network import MLPRegressor
from sklearn.preprocessing import StandardScaler

Z = StandardScaler().fit_transform(load_wine().data)

pca = PCA(2).fit(Z)
pca_err = ((Z - pca.inverse_transform(pca.transform(Z))) ** 2).mean()
print(f"PCA, 2 components:          mean squared error {pca_err:.4f}")

for act in ("identity", "tanh"):
    # 13 inputs -> 2 hidden units -> 13 outputs, trained to give back its input
    ae = MLPRegressor(hidden_layer_sizes=(2,), activation=act, alpha=0.0,
                      solver="lbfgs", max_iter=5000, random_state=0).fit(Z, Z)
    err = ((Z - ae.predict(Z)) ** 2).mean()
    print(f"autoencoder, 2 {act:8} units: mean squared error {err:.4f}")
```

```text output-of="autoencoder.py"
PCA, 2 components:          mean squared error 0.4459
autoencoder, 2 identity units: mean squared error 0.4459
autoencoder, 2 tanh     units: mean squared error 0.4460
```

</details>

The error per entry 0.4459 is the $k = 2$ error from the whitening program, 1031.897, divided by the $178 \times 13$ entries. The linear autoencoder finds the same error by gradient-based training. The tanh version does no better, and it could not: its decoder is still linear, so every reconstruction lies in a 2-dimensional flat plane, and PCA already has the best such plane. To bend the plane into a curved surface, the decoder itself needs hidden layers with nonlinear activations, and so does the encoder to find the code. Such deep autoencoders, and the variational autoencoders built on them, are the subject of the [generative models chapter](/generative-models#autoencoder); the networks themselves are introduced in [neural networks](/neural-nets-the-talk-of-the-town).

## Anomaly detection {#anomalies}

An anomaly is a row that does not look like the rest: a fraudulent payment, a failing machine, a mistyped measurement. Labels for anomalies are rare and each new kind of fault looks different, so detectors are usually unsupervised. They give each row a score, and the rows with the highest scores are inspected. When some labels exist, they are used only to evaluate the scores, for example with the [AUC](/model-evaluation-and-validation#roc). Two settings are distinguished: **outlier detection** fits on data that already contains some anomalies, while **novelty detection** fits on clean data and scores new rows.

The example uses Nooral's pump readings: 1000 minutes of temperature, vibration, pressure and motor current, of which 5% are faults of three kinds (overheating, strong vibration, a pressure drop). The program keeps the 918 complete rows, 44 of them faults, and standardises the four readings.

### Reconstruction error {#reconstruction-anomaly}

PCA's dropped part becomes a detector. Fit PCA with a few components to all the rows and score each row by its squared reconstruction error $\lVert x_i - \hat{x}_i\rVert^2$. A normal row follows the correlations that most rows share, which the kept components capture, so its error is small. An anomaly that breaks those correlations has a large part along the dropped directions.

For the pumps, all four readings rise with the pump's load, so PC1 is the load direction and explains 66% of the variance. A pressure drop at normal temperature, or a hot motor at a normal load, moves a row off this line. With $k = 1$ the error ranks every one of the 44 faults above every normal minute. With $k = 2$ it does worse: PC2 is almost pure vibration (weight 0.92 in size), a direction that the vibration faults themselves create, and a model that keeps it rebuilds those faults well. Keeping too many components lets the anomalies into the model.

### The isolation forest {#isolation-forest}

An [isolation forest](/data-preprocessing-in-machine-learning#model-based) scores a row by how easy it is to cut off from the rest. One isolation tree is built on a random subsample of $\psi$ rows: pick a feature at random and a split value uniformly between that feature's minimum and maximum in the current cell, and repeat on both sides until each cell holds one row or a depth limit of $\lceil \log_2 \psi \rceil$ is reached. An odd point, alone in an empty region, tends to land in a cell of its own after a few cuts; a point inside a crowd needs many.

![A square region with a dense cloud of points in the middle and one point far to the upper right. Cut 1, a vertical line, separates the far point and two edge points from the cloud; cut 2, a horizontal line, leaves the far point alone. A point in the middle of the cloud is still with many others after both cuts.](figures/iforest-cuts.svg)

*Figure 5. Random cuts isolate an outlying point quickly. The point in the crowd shares its cell with many others after the same two cuts.*

The **path length** $h(x)$ is the number of cuts until $x$ is alone. A cell that still holds $m$ points at the depth limit adds $c(m)$, the average path length of an unsuccessful search in a binary search tree of $m$ points:

$$
\begin{aligned}
c(m) &= 2H(m-1) - \frac{2(m-1)}{m},\\
H(i) &\approx \ln i + 0.5772 .
\end{aligned}
$$

The anomaly score averages the path length over all trees and divides by $c(\psi)$ to put trees of any size on one scale:

$$
s(x) = 2^{-\,\mathbb{E}[h(x)]/c(\psi)} .
$$

A score near 1 marks an anomaly. A path of average length gives $s = 2^{-1} = 0.5$, and longer paths give lower scores, down towards 0 for points deep inside the crowd.

**A worked example.** Nooral grows 100 trees on a cloud of 60 points, each on all 60, so $\psi = 60$ and the depth limit is 6. Follow point 55, off on its own, and point 1, in the middle. In the first tree, a single cut leaves point 55 alone, so its path is 1. Point 1 is still in a cell of 32 points when the depth limit stops the tree, so its path is

$$
\begin{aligned}
h &= 6 + c(32) \\
&= 6 + 6.085 = 12.085 .
\end{aligned}
$$

Averaged over the 100 trees, point 55 needs 4.20 cuts and point 1 needs 10.33. With

$$
\begin{aligned}
c(60) &= 2(\ln 59 + 0.5772) - \tfrac{118}{60}\\
&= 7.343,
\end{aligned}
$$

the scores are $2^{-4.20/7.343} = 0.673$ for point 55 and $2^{-10.33/7.343} = 0.377$ for point 1.

<NooralReplay input="verify/nooral/iforest-cuts.json" label="Replay this in Nooral" />

The program runs both detectors on the pumps. scikit-learn's `score_samples` returns $-s(x)$, so the program flips its sign; its defaults are 100 trees and $\psi = \min(256, n)$.

```python title="anomalies.py"
import numpy as np
from sklearn.decomposition import PCA
from sklearn.ensemble import IsolationForest
from sklearn.metrics import roc_auc_score
from sklearn.preprocessing import StandardScaler

D = np.genfromtxt("data/pumps.csv", delimiter=",", skip_header=1)
D = D[~np.isnan(D).any(axis=1)]          # keep complete rows
X, y = StandardScaler().fit_transform(D[:, :4]), D[:, 4]
print(f"{len(y)} minutes, {int(y.sum())} faults")

def report(name, score):                 # higher score = more anomalous
    top = np.argsort(-score)[: int(y.sum())]
    print(f"{name}: AUC {roc_auc_score(y, score):.3f}, "
          f"faults among the top {len(top)}: {int(y[top].sum())}")

forest = IsolationForest(n_estimators=100, random_state=0).fit(X)
report("isolation forest", -forest.score_samples(X))
print("  flagged by predict():", int((forest.predict(X) == -1).sum()))

for k in (1, 2):
    pca = PCA(k).fit(X)
    err = ((X - pca.inverse_transform(pca.transform(X))) ** 2).sum(axis=1)
    report(f"PCA error, k={k}", err)
```

```text output-of="anomalies.py"
918 minutes, 44 faults
isolation forest: AUC 0.998, faults among the top 44: 40
  flagged by predict(): 82
PCA error, k=1: AUC 1.000, faults among the top 44: 44
PCA error, k=2: AUC 0.939, faults among the top 44: 33
```

The isolation forest ranks the faults almost perfectly (AUC 0.998) and puts 40 of them among its 44 highest scores. PCA with one component does even better here because these faults are breaks of a linear relationship; the forest assumes no such structure and also catches points that are merely far out. `predict()` turns scores into labels with a threshold: by default it flags every row with $s(x) > 0.5$, 82 rows here, and `contamination=0.05` would flag the top 5% instead. The threshold is a business decision about how many alarms someone can check, separate from how well the score ranks.

Isolation forests need no distances and cope with features of mixed scale, since each cut uses one feature. They are weaker when the anomalies are only unusual in a combination of features, as with the pressure drop at normal load, because every cut is parallel to an axis. Other detectors in this series are the [one-class SVM](/introduction-to-support-vector-machines-svms#svr-one-class), DBSCAN's [noise points](/unleashing-hidden-patterns-an-introduction-to-unsupervised-learning#dbscan) and the [IQR and z-score rules](/data-preprocessing-in-machine-learning#outliers) for single features.

> [!NOORAL] Practice in Nooral
> - [Isolation forests: odd points are easy to cut off](nooral:lesson/un-iforest) follows the cuts tree by tree.
> - [Anomaly scores over the plane](nooral:topic/iforest-scores) colours every location by its score; switch to the pump readings.
> - [The one-class SVM](nooral:topic/svm-one-class) draws a border round normal data for comparison.
> - [An anomaly score](nooral:exercise/un-x-iforest-score) asks for $s(x)$ from a path length and checks it.

<Quiz id="q7" />

**A last problem.** A monitoring team fits PCA with 3 components to readings from 20 sensors, all standardised, and alarms on the reconstruction error. After a firmware update one sensor reports every value twice as large. Which detector notices, and what should the team change?

> [!SOLUTION] Show solution
>
> 1. The doubled sensor no longer follows its usual relation to the other sensors, so each row now has a large part along the dropped directions. The reconstruction error rises on every row, and the PCA detector alarms constantly.
> 2. An isolation forest fitted before the update would also score the rows higher, because the doubled values fall outside the old ranges and are cut off quickly.
> 3. Both alarms are correct: the data changed. The team should treat it as a [change in the input](/ml-pipelines-leakage-and-imbalance#drift), fix the scale or refit the scaler and the detector on data recorded after the update, and keep the fitted steps together in one [pipeline](/ml-pipelines-leakage-and-imbalance#pipelines) so that they are always refitted together.
