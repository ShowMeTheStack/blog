---
title: "Graph Neural Networks: Message Passing and the GCN Layer"
slug: "graph-neural-networks"
date: "2026-12-14"
updated: "2026-12-14"
description: "Some data comes as a network of links: friendships, molecules, citations. This chapter writes a graph as a matrix, builds message passing and the graph convolutional layer from it step by step, trains a GCN from a handful of labels, and shows why deep GCNs blur every node into the same vector."
tags: [machine-learning, deep-learning, graph-neural-networks, gcn, message-passing, numpy, pytorch]
series: "Machine Learning with Python"
series_order: 31
teaches: [graphs-adjacency-matrix, powers-of-adjacency-walks, gnn-message-passing, gcn-normalization, gcn-layer-matrix-form, node-classification-semi-supervised, over-smoothing, graph-readout, permutation-invariance, pytorch-gcn-layer]
mentions: [adjacency-matrix, handshake-lemma, graph-definitions, adjacency-list, matrix-multiplication-shapes, eigenvalues-eigenvectors, symmetric-eigendecomposition, cosine-similarity, weight-sharing, translation-equivariance-vs-invariance, residual-connections, softmax, log-loss-cross-entropy, adam, pytorch-nn-module, permutation-equivariance, attention-mechanism]
prerequisites: [neural-nets-the-talk-of-the-town, linear-algebra-and-calculus-for-ml]
merged_from: []
---

A table of examples treats every row on its own. Much data is not like that. People are linked by friendships, atoms by chemical bonds, papers by citations, and road junctions by roads. What a person likes says something about their friends, and whether a molecule is toxic depends on how its atoms are bonded, so a model that looks at one row at a time throws away the most useful information. A [convolutional network](/cnns-the-eyes-of-ml) uses the links between pixels, but it relies on every pixel having the same neighbours in the same places. In a social network one person has two friends and another has two hundred, and the friends come in no particular order.

A graph neural network (GNN) handles this with one idea, called message passing: every node collects the numbers of its neighbours, mixes them into its own numbers, and passes the result through a small neural layer. This chapter starts from the adjacency matrix and its powers, builds message passing by hand on a graph of seven friends, writes the graph convolutional network (GCN) layer as three matrix products, trains a two-layer GCN in PyTorch from three labels per class, and then shows two limits: deep GCNs blur every node into the same vector, and some different graphs look identical to any message-passing network.

**Prerequisites:** matrix products, eigenvalues and cosine similarity from [the linear algebra chapter](/linear-algebra-and-calculus-for-ml), and dense layers, ReLU and training with a loss from [the neural network chapter](/neural-nets-the-talk-of-the-town). Graph words (node, edge, degree) are defined in [the introduction to graphs](/introduction-to-graphs#definitions); this chapter repeats the few it needs.

## A graph as an adjacency matrix {#adjacency}

A **graph** has $n$ nodes and a set of edges (links), each joining two nodes. The running example has 7 friends, and each node is one person, numbered 0 to 6. There are 8 friendships: two triangles of close friends, $\{0, 1, 2\}$ and $\{4, 5, 6\}$, joined by the path 2, 3, 4. Every person also carries two numbers, the hours of sport and of music they do in a week, in tens of hours. Person 0 is $(0.9, 0.1)$, mostly sport, and person 5 is $(0.1, 0.9)$, mostly music.

The **adjacency matrix** $A$, met in [the introduction to graphs](/introduction-to-graphs#matrix), is the $n \times n$ table with $A_{ij} = 1$ when nodes $i$ and $j$ are linked and $0$ otherwise. Friendship goes both ways, so each link is written twice, at $(i, j)$ and at $(j, i)$, and $A$ equals its transpose. The **degree** $d_i$ of node $i$, its number of neighbours, is the sum of row $i$. Because every link puts a one in two rows, the ones in $A$ add up to twice the number of links, the [handshake lemma](/introduction-to-graphs#degree):

$$
\sum_i d_i = 2|E| = 2 \times 8 = 16.
$$

The numbers of all the people sit in a **feature matrix** $H$ with one row per node, the same layout as the data matrix $X$ of the earlier chapters. Here $H$ is $7 \times 2$.

![Top: seven circles numbered 0 to 6. Nodes 0, 1 and 2 form a triangle on the left, nodes 4, 5 and 6 form a triangle on the right, and person 3 sits between 2 and 4 on a path. Each circle has its two features next to it: 0 has 0.9 and 0.1, 1 has 0.8 and 0.3, 2 has 0.6 and 0.2, 3 has 0.4 and 0.5, 4 has 0.2 and 0.7, 5 has 0.1 and 0.9, 6 has 0.3 and 0.8. Below: the 7 by 7 adjacency matrix, a grid with rows and columns numbered 0 to 6 and a one in every cell whose nodes are linked; the grid is mirror-symmetric about its diagonal, and the diagonal is empty.](figures/friends.svg)

*Figure 1. The friends graph with its features (sport, music), and its adjacency matrix. Each link appears twice, so the matrix is symmetric.*

Some graphs need small changes to this picture. In a citation graph a link has a direction (paper 3 cites paper 1, not the other way round), so $A_{31} = 1$ while $A_{13} = 0$ and $A$ is no longer symmetric. A road network has a length on each road, and the ones become those weights. A node linked to itself has a **self loop**, a one on the diagonal; the GCN layer below adds one to every node on purpose.

A stored $n \times n$ matrix costs $n^2$ numbers, which is fine for 7 friends and impossible for a social network with a billion members, almost all of whose entries are zero. Real libraries therefore keep the [list of edges](/introduction-to-graphs#edge-list) (a sparse matrix) and only ever multiply by it. The algebra in this chapter is written with the full matrix because it is easier to read; the edge list computes the same products.

The program below builds $A$ from the list of links and checks the facts above. It also computes $A^2$ and $A^3$, which the next section explains.

```python title="graph.py"
import numpy as np

edges = [(0, 1), (0, 2), (1, 2), (2, 3), (3, 4), (4, 5), (4, 6), (5, 6)]
n = 7
A = np.zeros((n, n), dtype=int)
for i, j in edges:
    A[i, j] = A[j, i] = 1            # a two-way link is written twice
print("degrees:", A.sum(axis=1))
print("ones in A:", A.sum(), " symmetric:", np.array_equal(A, A.T))
A2 = A @ A                           # (A^2)[i, j] = walks of two steps
print(A2)
A3 = A2 @ A
print("closed 3-walks at node 0:", A3[0, 0], " triangles:", np.trace(A3) // 6)
```

```text output-of="graph.py"
degrees: [2 2 3 2 3 2 2]
ones in A: 16  symmetric: True
[[2 1 1 1 0 0 0]
 [1 2 1 1 0 0 0]
 [1 1 3 0 1 0 0]
 [1 1 0 2 0 1 1]
 [0 0 1 0 3 1 1]
 [0 0 0 1 1 2 1]
 [0 0 0 1 1 1 2]]
closed 3-walks at node 0: 2  triangles: 2
```

<Quiz id="q1" />

## Powers of A count walks {#walks}

A **walk** of $k$ steps, as in [the graphs chapter](/introduction-to-graphs#walks), is a sequence of nodes in which each consecutive pair is linked; nodes may repeat. Entry $(i, j)$ of $A^2$ is

$$
(A^2)_{ij} = \sum_{m} A_{im} A_{mj}.
$$

The product $A_{im} A_{mj}$ is 1 exactly when $i$ is linked to $m$ and $m$ is linked to $j$, that is, when $i \to m \to j$ is a walk of two steps. The sum counts every middle node $m$, so $(A^2)_{ij}$ is the number of two-step walks from $i$ to $j$, which is also the number of neighbours that $i$ and $j$ share.

Read three entries of the printed $A^2$. Nodes 0 and 1 share one neighbour, person 2, so $(A^2)_{01} = 1$. Nodes 2 and 4 are not linked, yet $(A^2)_{24} = 1$ through person 3. On the diagonal, a two-step walk from $i$ back to $i$ goes out to a neighbour and returns, so $(A^2)_{ii} = d_i$, and $(A^2)_{22} = 3$.

The same argument repeated gives the general rule: $(A^k)_{ij}$ counts the walks of $k$ steps from $i$ to $j$. Write $A^k = A^{k-1} A$; a $k$-step walk to $j$ is a $(k-1)$-step walk to some neighbour $m$ of $j$ followed by the step $m \to j$, and the matrix product adds these up over $m$. One classic consequence: a closed walk of three steps is a triangle, and each triangle is counted 6 times (3 starting nodes, 2 directions), so the number of triangles in a graph is $\operatorname{trace}(A^3)/6$. The program prints 2 for the friends graph.

The reason this matters for neural networks is reach. Entry $(i, j)$ of $(A + I)^k$ is nonzero exactly when $j$ is at most $k$ links away from $i$, since the identity lets a walk pause at a node. A layer that multiplies by (a scaled) $A + I$ therefore spreads information one link, and $k$ such layers spread it $k$ links.

Nooral, the workbench used throughout this series, runs entirely in your browser and sends nothing anywhere; its replay draws the friends graph beside $A$ and $A^2$.

<NooralReplay topic="graph-adjacency" input="verify/nooral/graph-adjacency.json" label="Replay the friends graph and A² in Nooral" />

> [!NOORAL] Practice in Nooral
> - [A graph and its adjacency matrix](nooral:lesson/gn-graphs) builds $A$ row by row from a list of links.
> - [Two steps away: the square of A](nooral:lesson/gn-walks) reads walks off the entries of $A^2$.
> - [Links from the ones](nooral:exercise/gn-x-links) asks how many links a matrix with a given number of ones holds.

<Quiz id="q2" />

## Message passing {#message-passing}

A dense layer turns each row of features into new features by multiplying with a weight matrix. A graph layer does the same, after first letting each node hear from its neighbours. In one **round of message passing**, every node $v$

1. receives a message from each neighbour $u$, usually $u$'s feature vector $h_u$ scaled by a weight;
2. aggregates the messages into one vector $m_v$ with an operation that ignores their order, such as a sum, a mean or a maximum;
3. updates its own vector from $h_v$ and $m_v$, often by a weight matrix and a nonlinearity.

All nodes do this at the same moment, each from the old vectors of its neighbours. The aggregation has to ignore order because a node's neighbours have no natural order; listing person 2's friends as 0, 1, 3 or as 3, 0, 1 must give the same result. Sum, mean and maximum all have this property, which is why they are the usual choices.

**Three ways to weigh the messages.** With a plain **sum**, every message counts fully, so a node with 200 friends ends up with numbers about 100 times larger than a node with 2, and those sizes grow with every layer. With a **mean**, node $v$ divides by its own degree, which keeps sizes steady but treats a message from a friend with 200 friends the same as one from a friend with one. The **GCN rule** of Kipf and Welling (2017) sits between the two. It first gives every node a self loop, so a node also hears its own vector, and counts degrees with the loop, $\hat d_v = d_v + 1$. Then the message from $u$ to $v$ gets the weight

$$
\frac{1}{\sqrt{\hat d_u \, \hat d_v}}.
$$

Both ends of the link share the scaling: a message is damped when it comes from a busy node and when it arrives at a busy node.

**Person 2 by hand.** Person 2 has 3 neighbours, 0, 1 and 3, so $\hat d_2 = 4$. Nodes 0, 1 and 3 each have 2 neighbours, so $\hat d = 3$. The weights are $1/\sqrt{3 \times 4} = 0.289$ for each neighbour and $1/\sqrt{4 \times 4} = 0.25$ for the self loop:

$$
\begin{aligned}
\text{from } 0:&\ 0.289 \times (0.9, 0.1) = (0.260, 0.029)\\
\text{from } 1:&\ 0.289 \times (0.8, 0.3) = (0.231, 0.087)\\
\text{from } 2:&\ 0.25 \times (0.6, 0.2) = (0.150, 0.050)\\
\text{from } 3:&\ 0.289 \times (0.4, 0.5) = (0.115, 0.144)
\end{aligned}
$$

They add up to $m_2 = (0.756, 0.310)$. Person 2 started at $(0.6, 0.2)$. Both numbers grew, because the four weights in person 2's row add up to 1.116, a little more than 1 (the next section returns to these row sums). The music part grew faster in proportion, so sport fell from 75% of the vector to 71%, mostly because of person 3, who does more music than sport.

![The friends graph with person 2 highlighted. Arrows run into person 2 from nodes 0, 1 and 3 and from person 2 itself (a loop), labelled with the weights 0.289, 0.289, 0.289 and 0.25. Text below the graph gives the sum of the four messages, (0.756, 0.310), and the result after two rounds, (0.721, 0.311). A shaded region marks the nodes that one round reaches (0, 1, 2 and 3) and a larger region adds person 4 for two rounds, so two rounds reach 5 nodes.](figures/message-passing.svg)

*Figure 2. One round of GCN message passing at person 2. A second round also brings in person 4, two links away.*

**Two rounds.** A second round repeats the step on the new vectors. Person 3's new vector already contains some of person 4, so person 2's vector after two rounds, $(0.721, 0.311)$, depends on 5 nodes: itself, its 3 neighbours and person 4. In general, after $k$ rounds a node's vector depends on every node within $k$ links, its **receptive field**, which is the walk-counting fact of the previous section put to work.

<NooralReplay topic="message-passing" input="verify/nooral/message-passing.json" label="Replay person 2's two rounds in Nooral" />

<Quiz id="q3" />

<Quiz id="q4" />

## The GCN layer in matrix form {#gcn-layer}

Doing message passing node by node is slow and hard to read. Every round is a matrix product, and writing it that way gives the whole layer in one line.

Put the self loops into the matrix, $\tilde A = A + I$, and let $\hat D$ be the diagonal matrix of the degrees $\hat d_i$ counted with the loop. Dividing row $i$ by $\sqrt{\hat d_i}$ and column $j$ by $\sqrt{\hat d_j}$ is multiplication by $\hat D^{-1/2}$ on both sides:

$$
\hat A = \hat D^{-1/2} (A + I)\, \hat D^{-1/2}, \qquad \hat A_{ij} = \frac{\tilde A_{ij}}{\sqrt{\hat d_i \hat d_j}}.
$$

Row $v$ of $\hat A H$ is $\sum_u \hat A_{vu} h_u$, which is exactly the message sum $m_v$ of the GCN rule. One round of message passing is therefore the product $\hat A H$. A GCN layer adds a weight matrix $W$ and an activation:

$$
H' = \operatorname{ReLU}\big(\hat A \, H \, W\big).
$$

The shapes are $\hat A$: $n \times n$, $H$: $n \times d$, $W$: $d \times d'$, and $H'$: $n \times d'$. Matrix products can be grouped either way, so $(\hat A H) W = \hat A (H W)$: mixing the neighbours first and then applying the weights gives the same answer as applying the weights to every node and then mixing. Libraries compute $HW$ first when $d' < d$, because the expensive product with the graph then works on narrower vectors.

**Weight sharing.** $W$ is the same for every node, as a [convolution kernel](/cnns-the-eyes-of-ml#sharing) is the same at every pixel. The layer has $d \times d'$ weights (plus $d'$ biases if it has them) however many nodes the graph has, and the same trained layer can run on a graph of a different size.

**Why normalise at all.** Without $\hat D^{-1/2}$, row $v$ of $(A + I)H$ adds up $\hat d_v$ vectors at full weight, so busy nodes get large outputs and every further layer multiplies the effect. With the symmetric scaling the row sums of $\hat A$ stay near 1; for the friends graph they run from 0.91 to 1.12. A deeper reason is that every eigenvalue of $\hat A$ lies between $-1$ and $1$, so multiplying by $\hat A$ again and again cannot blow up. The self loop matters too: without it, $h_v$ would be replaced by its neighbours' vectors and the node would forget its own features.

**One layer on the friends graph.** Take a layer from 2 features to 2, with weights drawn at random when the layer was created; to three decimals,

$$
W = \begin{pmatrix} 0.311 & -1.218 \\ 0.067 & 1.178 \end{pmatrix}.
$$

First every node goes through $W$. For person 2,

$$
\begin{aligned}
z_2 &= 0.6 \times (0.311, -1.218)\\
&\quad + 0.2 \times (0.067, 1.178)\\
&= (0.200, -0.495).
\end{aligned}
$$

Then row 2 of $\hat A$ mixes $z_2$ with the rows $z_0$, $z_1$, $z_3$ of its neighbours, using the weights 0.289 and 0.25 from the previous section, which gives $(0.256, -0.556)$. Last, the ReLU sets the negative number to zero, so person 2 leaves the layer with $(0.256, 0)$. Over the whole graph, 3 of the 14 numbers are negative and become zero. The program does all of it with matrices, and it also checks the two rounds of message passing from the previous section, since they are $\hat A H$ and $\hat A (\hat A H)$.

```python title="gcn_layer.py"
import numpy as np

np.set_printoptions(precision=3, floatmode="fixed", suppress=True)
edges = [(0, 1), (0, 2), (1, 2), (2, 3), (3, 4), (4, 5), (4, 6), (5, 6)]
H = np.array([[0.9, 0.1], [0.8, 0.3], [0.6, 0.2], [0.4, 0.5],
              [0.2, 0.7], [0.1, 0.9], [0.3, 0.8]])
W = np.array([[0.3112663, -1.2180438],
              [0.06723125, 1.1783295]])
A = np.zeros((7, 7))
for i, j in edges:
    A[i, j] = A[j, i] = 1
At = A + np.eye(7)                       # self loops
d = At.sum(axis=1)                       # degrees counting the loop
Ahat = At / np.sqrt(np.outer(d, d))      # entry (i, j) over sqrt(d_i d_j)
M1 = Ahat @ H                            # one round of message passing
print("d-hat:", d.astype(int), " row 2 of Ahat:", Ahat[2])
print("node 2 after one round:", M1[2], " two rounds:", (Ahat @ M1)[2])
print("row sums of Ahat:", Ahat.sum(axis=1))
Z = H @ W                                # the same W for every node
Hout = np.maximum(Ahat @ Z, 0)           # ReLU(Ahat H W)
print("z_2 =", Z[2], " (Ahat Z)_2 =", (Ahat @ Z)[2])
print("node 2 leaves with", Hout[2], " zeros:", (Hout == 0).sum(), "of", Hout.size)
print("Ahat (H W) equals (Ahat H) W:", np.allclose(Ahat @ Z, (Ahat @ H) @ W))
```

```text output-of="gcn_layer.py"
d-hat: [3 3 4 3 4 3 3]  row 2 of Ahat: [0.289 0.289 0.250 0.289 0.000 0.000 0.000]
node 2 after one round: [0.756 0.310]  two rounds: [0.721 0.311]
row sums of Ahat: [0.955 0.955 1.116 0.911 1.116 0.955 0.955]
z_2 = [ 0.200 -0.495]  (Ahat Z)_2 = [ 0.256 -0.556]
node 2 leaves with [0.256 0.000]  zeros: 3 of 14
Ahat (H W) equals (Ahat H) W: True
```

The weights in the program are the ones Nooral draws for this layer, so its replay shows the same matrices and the same numbers, step by step.

<NooralReplay topic="gcn-layer" input="verify/nooral/gcn-layer.json" label="Replay this GCN layer in Nooral" />

**A GCN on a pixel grid.** An image is a graph too: link every pixel to its 8 surrounding pixels. An interior pixel then has $\hat d = 9$ counting its loop, as do its neighbours, so every weight in its row of $\hat A$ is $1/\sqrt{9 \times 9} = 1/9$, and $\hat A$ is a 3 × 3 box blur. A GCN layer on the grid is a blur followed by the same $W$ at every pixel. A 3 × 3 convolution instead has a separate weight matrix for each of the 9 positions, $9 \, d \, d'$ weights against $d \, d'$, so it can tell "the pixel above" from "the pixel to the left" and detect an edge. The GCN cannot, because a general graph has no "above"; it gives up positions so that the same layer can handle neighbours that come in no order.

> [!DEEPER] Going deeper
> **Where the name comes from.** On a graph, a "convolution" is defined through the eigenvectors of a Laplacian matrix, which play the role of the Fourier basis. Kipf and Welling approximated such spectral filters by a polynomial of degree one in the normalised Laplacian, and the self-loop "renormalisation" $\hat D^{-1/2}(A + I)\hat D^{-1/2}$ keeps the eigenvalues in $(-1, 1]$ so stacked layers stay stable. The largest eigenvalue is exactly 1, with eigenvector $\hat D^{1/2}\mathbf{1}$ (the vector of $\sqrt{\hat d_i}$), which the over-smoothing section uses.
>
> **Other aggregations.** GraphSAGE concatenates a node's own vector with the mean of a sample of its neighbours, so a trained model can run on nodes and graphs it never saw (inductive learning). A graph attention network (GAT) learns the weight of each message from the two feature vectors with an [attention](/attention-and-transformers#sdpa) score, normalised by a softmax over the neighbours. A transformer layer is message passing on the complete graph with attention weights. All of these fit the message-passing framework that Gilmer and co-authors (2017) used to unify the graph networks known at the time.
>
> **Cost.** With an edge list, $\hat A (HW)$ costs $O(n \, d \, d')$ for $HW$ plus $O(|E| \, d')$ for the mixing, linear in the number of edges.

> [!NOORAL] Practice in Nooral
> - [Message passing: a node listens](nooral:lesson/gn-message) follows one node through a round on its own numbers.
> - [Three ways to weigh the messages](nooral:lesson/gn-rules) compares the sum, the mean and the GCN rule at a busy node.
> - [A GCN layer as matrices](nooral:lesson/gn-layer) multiplies $\hat A$, $H$ and $W$ one product at a time.
> - [Write the GCN aggregation](nooral:exercise/gn-x-code-gcn) asks for the message sum as code and tests it.

<Quiz id="q5" />

## Node classification from a few labels {#node-classification}

The most common task for a GCN is to label the nodes of one graph when only a few labels are known: the topic of every paper in a library from the few that a librarian tagged, or the interests of every member of a network from a few profiles. Kipf and Welling's experiments used a citation graph of 2,708 papers in 7 fields with only 20 labelled papers per field.

The model is two GCN layers followed by a softmax over the classes:

$$
\hat Y = \operatorname{softmax}\Big(\hat A \,\operatorname{ReLU}\big(\hat A X W_1\big)\, W_2\Big).
$$

The forward pass runs over **every** node, labelled or not, so every node's prediction depends on the features of all nodes within two links. The [cross-entropy](/logistic-regression-and-linear-classifiers#softmax) loss, however, is computed on the labelled nodes only, since only they have targets. The gradient then flows back through $\hat A$ into the shared weights $W_1$ and $W_2$. This setting is called **semi-supervised** (a few labels, many unlabelled examples that still shape the model) and **transductive** (the test nodes are in the graph during training; only their labels are hidden).

Why would the links help? In many networks, linked nodes tend to share a class, a property called **homophily**: friends share hobbies, and papers cite papers in their own field. If a node's own features are noisy, the average over its neighbourhood is a cleaner estimate of its class, much as averaging several noisy measurements reduces the noise.

The PyTorch program tests this on a graph of three clubs of 20 people each. Two people in the same club are friends with probability 0.2, and two people in different clubs with probability 0.02. Each person has 6 features: a one in the two positions that belong to their club, plus Gaussian noise with standard deviation 1, which is enough noise to make a single person's features unreliable. Only 3 people per club are labelled. The same two-layer network is trained twice: once with the graph's $\hat A$, and once with $\hat A = I$, which removes the links and turns the GCN into an ordinary two-layer network that sees each person alone. The key part of the program is the layer, the model and the training loop.

```python id="torch-core"
class GCNLayer(nn.Module):
    def __init__(self, d_in, d_out):
        super().__init__()
        self.lin = nn.Linear(d_in, d_out, bias=False)  # W, shared by every node
    def forward(self, Ahat, H):
        return Ahat @ self.lin(H)                      # Ahat H W

class GCN(nn.Module):
    def __init__(self, d_in, d_hid, n_cls):
        super().__init__()
        self.g1, self.g2 = GCNLayer(d_in, d_hid), GCNLayer(d_hid, n_cls)
    def forward(self, Ahat, X):
        return self.g2(Ahat, torch.relu(self.g1(Ahat, X)))  # class scores

def fit(Ahat, X, y, train, test):
    model = GCN(X.shape[1], 16, 3)
    opt = torch.optim.Adam(model.parameters(), lr=0.01, weight_decay=5e-4)
    for epoch in range(200):
        opt.zero_grad()
        scores = model(Ahat, X)                        # every node goes through
        loss = nn.functional.cross_entropy(scores[train], y[train])  # labelled only
        loss.backward()
        opt.step()
    pred = model(Ahat, X).argmax(1)
    return loss.item(), (pred[test] == y[test]).double().mean().item()
```

<details><summary>Full program</summary>

```python title="torch_gcn.py"
import numpy as np
import torch
from torch import nn

np.set_printoptions(precision=3, floatmode="fixed")
torch.manual_seed(0)
torch.use_deterministic_algorithms(True)
torch.set_num_threads(1)
torch.set_default_dtype(torch.float64)

def norm_adj(edges, n):                   # D^-1/2 (A + I) D^-1/2
    A = torch.eye(n)
    for i, j in edges:
        A[i, j] = A[j, i] = 1.0
    d = A.sum(1) ** -0.5
    return d[:, None] * A * d[None, :]

class GCNLayer(nn.Module):
    def __init__(self, d_in, d_out):
        super().__init__()
        self.lin = nn.Linear(d_in, d_out, bias=False)  # W, shared by every node
    def forward(self, Ahat, H):
        return Ahat @ self.lin(H)                      # Ahat H W

class GCN(nn.Module):
    def __init__(self, d_in, d_hid, n_cls):
        super().__init__()
        self.g1, self.g2 = GCNLayer(d_in, d_hid), GCNLayer(d_hid, n_cls)
    def forward(self, Ahat, X):
        return self.g2(Ahat, torch.relu(self.g1(Ahat, X)))  # class scores

def fit(Ahat, X, y, train, test):
    model = GCN(X.shape[1], 16, 3)
    opt = torch.optim.Adam(model.parameters(), lr=0.01, weight_decay=5e-4)
    for epoch in range(200):
        opt.zero_grad()
        scores = model(Ahat, X)                        # every node goes through
        loss = nn.functional.cross_entropy(scores[train], y[train])  # labelled only
        loss.backward()
        opt.step()
    pred = model(Ahat, X).argmax(1)
    return loss.item(), (pred[test] == y[test]).double().mean().item()

# 1. the friends graph: one layer as a module, against the NumPy computation
edges = [(0, 1), (0, 2), (1, 2), (2, 3), (3, 4), (4, 5), (4, 6), (5, 6)]
H = np.array([[0.9, 0.1], [0.8, 0.3], [0.6, 0.2], [0.4, 0.5],
              [0.2, 0.7], [0.1, 0.9], [0.3, 0.8]])
W = np.array([[0.3112663, -1.2180438], [0.06723125, 1.1783295]])
layer = GCNLayer(2, 2)
with torch.no_grad():
    layer.lin.weight.copy_(torch.tensor(W.T))          # nn.Linear stores W transposed
Ahat = norm_adj(edges, 7)
out = torch.relu(layer(Ahat, torch.tensor(H))).detach().numpy()
print("node 2 after the layer:", out[2])
print(f"largest difference from NumPy: {np.abs(out - np.maximum(Ahat.numpy() @ H @ W, 0)).max():.1e}")

# 2. three clubs of 20 people, 3 labelled people per club
rng = np.random.default_rng(0)
n, k = 60, 3
club = np.repeat(np.arange(k), n // k)
p = np.where(club[:, None] == club[None, :], 0.2, 0.02)  # links mostly inside a club
links = [(i, j) for i in range(n) for j in range(i + 1, n) if rng.random() < p[i, j]]
X = torch.tensor(np.tile(np.eye(k)[club], 2) + rng.normal(0, 1.0, (n, 2 * k)))
train = np.concatenate([rng.choice(np.flatnonzero(club == c), 3, replace=False) for c in range(k)])
test = np.setdiff1d(np.arange(n), train)
y, train, test = torch.tensor(club), torch.tensor(train), torch.tensor(test)
print("links:", len(links), " inside a club:", sum(club[i] == club[j] for i, j in links),
      " labelled:", len(train), " test:", len(test))
for name, A in (("GCN, links used", norm_adj(links, n)), ("MLP, links ignored", torch.eye(n))):
    loss, acc = fit(A, X, y, train, test)
    print(f"{name:18}  training loss {loss:.4f}  test accuracy {acc:.3f}")
```

</details>

```text output-of="torch_gcn.py"
node 2 after the layer: [0.256 0.000]
largest difference from NumPy: 1.1e-16
links: 144  inside a club: 114  labelled: 9  test: 51
GCN, links used     training loss 0.0031  test accuracy 1.000
MLP, links ignored  training loss 0.0034  test accuracy 0.667
```

The first two lines check the module against the NumPy layer of the previous section on the friends graph: the same person 2 and no difference beyond rounding. Then both networks fit their 9 labelled people almost perfectly, but on the 51 people they never saw a label for, the GCN gets every club right (accuracy 1.000) and the network that ignores the links only two in three (0.667). The GCN's predictions average each person with their friends, most of whom are in the same club.

The links do not always help. If linked nodes tend to belong to *different* classes (heterophily, as in a network of buyers and sellers), averaging over neighbours mixes in the wrong signal, and a network that ignores the links, or one that keeps a node's own vector apart from its neighbours' as GraphSAGE does, can do better.

> [!NOORAL] Practice in Nooral
> - [Node classification from a few labels](nooral:topic/node-classify) trains a GCN on three clubs and compares it with a network that ignores the links.
> - [When do the links help?](nooral:lesson/gn-links-help) varies how often links join people of the same club.

<Quiz id="q6" />

## Over-smoothing {#over-smoothing}

If two layers see two links away, it is tempting to stack 16 layers and see the whole graph. In practice the model gets worse. Each layer averages every node with its neighbours, and averaging many times makes everything equal, the way stirring a drop of ink into water eventually gives a uniform grey. This is called **over-smoothing**.

The program propagates the friends' features $k$ times, $\hat A^k H$, with no weights and no ReLU, so only the averaging acts. It follows person 0, the sport fan, and person 5, the music fan, prints the distance between their vectors (the gap), and the mean cosine similarity over all 21 pairs of nodes, which is 1 when every vector points the same way.

<details><summary>Full program</summary>

```python title="oversmooth.py"
import numpy as np

np.set_printoptions(precision=3, floatmode="fixed")
edges = [(0, 1), (0, 2), (1, 2), (2, 3), (3, 4), (4, 5), (4, 6), (5, 6)]
H = np.array([[0.9, 0.1], [0.8, 0.3], [0.6, 0.2], [0.4, 0.5],
              [0.2, 0.7], [0.1, 0.9], [0.3, 0.8]])
At = np.eye(7)
for i, j in edges:
    At[i, j] = At[j, i] = 1
d = At.sum(axis=1)
Ahat = At / np.sqrt(np.outer(d, d))

def mean_cosine(X):                      # over all 21 pairs of nodes
    U = X / np.linalg.norm(X, axis=1, keepdims=True)
    return (U @ U.T)[np.triu_indices(7, 1)].mean()

X = H.copy()
for k in range(65):
    if k in (0, 1, 2, 4, 8, 16, 32, 64):
        gap = np.linalg.norm(X[0] - X[5])
        print(f"k={k:2d}  h0={X[0]}  h5={X[5]}  gap={gap:.4f}  cos={mean_cosine(X):.4f}")
    X = Ahat @ X
print("two largest eigenvalues of Ahat:", np.linalg.eigvalsh(Ahat)[::-1][:2])
```

</details>

```text output-of="oversmooth.py"
k= 0  h0=[0.900 0.100]  h5=[0.100 0.900]  gap=1.1314  cos=0.7329
k= 1  h0=[0.740 0.191]  h5=[0.191 0.769]  gap=0.7968  cos=0.7655
k= 2  h0=[0.712 0.217]  h5=[0.208 0.746]  gap=0.7304  cos=0.7922
k= 4  h0=[0.661 0.254]  h5=[0.238 0.699]  gap=0.6137  cos=0.8417
k= 8  h0=[0.596 0.318]  h5=[0.297 0.632]  gap=0.4333  cos=0.9140
k=16  h0=[0.521 0.396]  h5=[0.372 0.553]  gap=0.2160  cos=0.9771
k=32  h0=[0.465 0.455]  h5=[0.428 0.494]  gap=0.0537  cos=0.9986
k=64  h0=[0.448 0.473]  h5=[0.445 0.476]  gap=0.0033  cos=1.0000
two largest eigenvalues of Ahat: [1.000 0.917]
```

The sport fan and the music fan drift towards each other until, after 64 rounds, they hold almost the same vector. The eigenvalues explain both the destination and the speed. $\hat A$ is symmetric, so it has an orthonormal basis of eigenvectors $u_1, \dots, u_n$ with eigenvalues $\lambda_1, \dots, \lambda_n$ (the [eigendecomposition](/linear-algebra-and-calculus-for-ml#eigen)), and

$$
\hat A^k H = \sum_{i=1}^{n} \lambda_i^k \, u_i \big(u_i^\top H\big).
$$

For a connected graph with self loops, the largest eigenvalue is $\lambda_1 = 1$, with $u_1$ proportional to the vector of $\sqrt{\hat d_i}$, and every other eigenvalue has $|\lambda_i| < 1$. As $k$ grows, every term but the first shrinks like $\lambda_i^k$, so

$$
\hat A^k H \;\to\; u_1 \big(u_1^\top H\big).
$$

Every row of the limit is the same vector $u_1^\top H$ scaled by $\sqrt{\hat d_i}$ (up to a common constant). All the nodes point the same way, which is why the mean cosine goes to 1, and nodes with equal degree, such as 0 and 5 (both $\hat d = 3$), end up with identical vectors. The second-largest eigenvalue, about 0.917 here, sets the speed: the gap shrinks by about that factor per round, so 16 more rounds shrink it by $0.917^{16} \approx 0.25$, which is what happens between rounds 16 and 32.

A trained GCN has weights and ReLUs between the propagations, but the averaging still dominates when there are many layers. Nooral trains GCNs of different depths on a graph of 30 people in three clubs with noisy features, 3 labelled per club, and tests them on the other 21. One, two and four layers all reach 81%, eight layers 62%, and sixteen layers 24%, worse than guessing one of the three clubs at random.

![Top: a line chart of the gap between the vectors of person 0 and person 5 against the number of propagations k, on a doubling scale 0, 1, 2, 4, 8, 16, 32, 64. The gap falls from 1.13 at k = 0 to 0.80, 0.73, 0.61, 0.43, 0.22, 0.05 and 0.00. Bottom: a bar chart of test accuracy of a GCN against its number of layers on Nooral's three clubs: 81% for 1, 2 and 4 layers, 62% for 8 layers and 24% for 16 layers, with a dashed line at the 33% of random guessing.](figures/over-smoothing.svg)

*Figure 3. Over-smoothing. Top: repeated averaging closes the gap between the sport fan and the music fan. Bottom: in Nooral's run, deeper GCNs classify worse, and 16 layers fall below chance.*

<NooralReplay topic="over-smoothing" input="verify/nooral/over-smoothing.json" label="Replay over-smoothing on three clubs in Nooral" />

The remedies all keep part of each node's own signal alive: use few layers (two or three is typical for GCNs, unlike the dozens of a CNN), add [residual connections](/cnns-the-eyes-of-ml#residual) that add a node's earlier vector back after each layer, mix in the input features at every layer, or normalise the features so that nodes are pushed apart again (PairNorm is one such method). A related problem, over-squashing, appears when information from many distant nodes has to pass through a single bridge node, such as person 3 here, and gets compressed into one fixed-size vector.

> [!NOORAL] Practice in Nooral
> - [Over-smoothing: too many layers](nooral:lesson/gn-smooth) shows the similarity map of the three clubs merging layer by layer.
> - [Self loops and scaling](nooral:lesson/gn-norm) explains what the self loop and the square roots do to $\hat A$.

<Quiz id="q7" />

## Whole graphs: readout and permutation invariance {#readout}

Some tasks have one label per graph: is this molecule toxic, is this program's call graph malware. The graphs come in different sizes, but a classifier needs a vector of fixed length. A **readout** (also called graph pooling) turns the $n \times d'$ matrix of node vectors after the GCN layers into one vector of length $d'$ by a sum, a mean or a maximum over the nodes, and an ordinary dense network classifies that vector.

**Numbering the nodes must not matter.** The node numbers are arbitrary labels; renumbering the friends must describe the same graph and give the same prediction. Renumbering is a permutation matrix $P$ (each row and column holds a single one, and $P^\top P = I$). The renumbered graph has adjacency $PAP^\top$ and features $PH$. Its degrees are the old degrees permuted, so $\hat D$ becomes $P\hat D P^\top$ and $\hat A$ becomes $P \hat A P^\top$, and the GCN layer gives

$$
\begin{aligned}
\operatorname{ReLU}\big(P\hat A P^\top \, P H \, W\big)
&= \operatorname{ReLU}\big(P \hat A H W\big)\\
&= P \operatorname{ReLU}\big(\hat A H W\big).
\end{aligned}
$$

The ReLU acts on each number separately, so it commutes with reordering rows. The node outputs come out in the new order but are otherwise the same: the layer is **permutation equivariant**, as self-attention is [without positional encodings](/attention-and-transformers#positions). A sum over the nodes does not care about their order, $\mathbf 1^\top P H' = \mathbf 1^\top H'$, so the readout is **permutation invariant**, and so is the whole model. The same holds for mean and max. A plain dense network on the flattened adjacency matrix has neither property, which is one reason it is a poor model for graphs.

The choice of readout matters. Take a triangle and a ring of six nodes, every node with the same features. Every node in both graphs has two neighbours, so a GCN layer gives every node the same output vector, and the mean and the max readouts are identical for the two graphs. The sum is twice as large for the ring, so only the sum can tell them apart: it keeps the number of nodes, which the mean and the maximum lose. The program below checks the equivariance and the invariance on the friends graph with a random renumbering, and its last line compares two separate triangles with a ring of six, a pair the next section explains.

<details><summary>Full program</summary>

```python title="readout.py"
import numpy as np

def adj(edges, n):
    A = np.zeros((n, n))
    for i, j in edges:
        A[i, j] = A[j, i] = 1
    return A

def gcn(A, H, W):                        # one layer: ReLU(Ahat H W)
    At = A + np.eye(len(A))
    d = At.sum(axis=1)
    return np.maximum(At / np.sqrt(np.outer(d, d)) @ H @ W, 0)

rng = np.random.default_rng(1)
A = adj([(0, 1), (0, 2), (1, 2), (2, 3), (3, 4), (4, 5), (4, 6), (5, 6)], 7)
H = np.array([[0.9, 0.1], [0.8, 0.3], [0.6, 0.2], [0.4, 0.5],
              [0.2, 0.7], [0.1, 0.9], [0.3, 0.8]])
W = rng.normal(size=(2, 3))
P = np.eye(7)[rng.permutation(7)]        # renumber the nodes
out, out_p = gcn(A, H, W), gcn(P @ A @ P.T, P @ H, W)
print("layer output permuted the same way:", np.allclose(out_p, P @ out))
for name, f in (("sum", np.sum), ("mean", np.mean), ("max", np.max)):
    print(f"{name:4} readout", f(out, axis=0).round(3), "unchanged:", np.allclose(f(out, axis=0), f(out_p, axis=0)))
two_triangles = adj([(0, 1), (1, 2), (2, 0), (3, 4), (4, 5), (5, 3)], 6)
hexagon = adj([(i, (i + 1) % 6) for i in range(6)], 6)
X1 = np.ones((6, 2))
print("two triangles vs hexagon, same sum readout:",
      np.allclose(gcn(two_triangles, X1, W).sum(0), gcn(hexagon, X1, W).sum(0)))
```

</details>

```text output-of="readout.py"
layer output permuted the same way: True
sum  readout [0.013 5.819 2.625] unchanged: True
mean readout [0.002 0.831 0.375] unchanged: True
max  readout [0.007 0.964 0.454] unchanged: True
two triangles vs hexagon, same sum readout: True
```

> [!NOORAL] Practice in Nooral
> - [Readout: one vector per graph](nooral:lesson/gn-readout) pools rings, stars and clusters into vectors and classifies them.
> - [Numbering the nodes must not matter](nooral:lesson/gn-invariance) renumbers a graph and watches the readout stay put.
> - [Graph-level readout](nooral:topic/graph-readout) compares the sum, the mean and the maximum on the same graphs.

<Quiz id="q8" />

## Where message passing falls short {#limits}

The triangle and the ring differed only in size. A harder pair has the same size: two separate triangles against one ring of six nodes. Both have 6 nodes and 6 links, and every node has exactly 2 neighbours. Give every node the same features, as in a molecule where only the bonds differ. In the first round every node receives the same messages, so every node gets the same vector; in the next round the same happens again, and so on. Every node in both graphs carries the same vector after any number of layers, and every readout is the same, so no GCN can tell one ring from two triangles. The last line of the program above confirms it for the sum readout.

![Two graphs side by side. Left: two separate triangles, nodes 0, 1, 2 and nodes 3, 4, 5. Right: a single ring of six nodes, 0 to 5. Every node in both is labelled with its degree, 2, and filled with the same colour, to show that a message-passing network sees the same thing at every node of both graphs.](figures/triangles-hexagon.svg)

*Figure 4. Two triangles and a ring of six: every node has two neighbours, so message passing gives every node the same vector in both graphs.*

This is not a quirk of the GCN rule. Xu and co-authors (2019) proved that no message-passing network can separate two graphs that the Weisfeiler-Lehman test, a classic colour-refinement method for checking whether two graphs might be the same, cannot separate, and this pair is the textbook example. They also showed that a sum aggregator with an MLP update (the GIN layer) reaches that limit, while mean and max fall short of it. The usual fixes give the network more to work with: node features that count triangles or cycles, random or positional features (the role [positional encodings](/attention-and-transformers#positions) play for transformers), or layers that pass messages between groups of nodes.

**Problem.** Show that counting [triangles](/introduction-to-graphs#walks) separates the two graphs: compute the number of closed walks of three steps at one node of each graph, and the number of triangles, $\operatorname{trace}(A^3)/6$, for each graph.

> [!SOLUTION] Show solution
>
> 1. A closed walk of three steps from a node $v$ goes $v \to a \to b \to v$, so $a$ and $b$ are two linked neighbours of $v$. Every node has exactly two neighbours, so there are at most 2 such walks (the two orders of the pair).
> 2. In a triangle the two neighbours of $v$ are linked to each other, so both walks exist and $(A^3)_{vv} = 2$ for all 6 nodes. In the ring of six the two neighbours of $v$ are two steps apart and not linked, so $(A^3)_{vv} = 0$.
> 3. The traces are therefore $6 \times 2 = 12$ and $0$, and the triangle counts
>
>    $$
>    \frac{12}{6} = 2, \qquad \frac{0}{6} = 0.
>    $$
>
> 4. Adding $(A^3)_{vv}$ to every node's features gives 2 in the triangles and 0 in the ring, and the very first message-passing round then tells the graphs apart.

[Reinforcement learning](/reinforcement-learning-bandits-and-mdps#loop) comes next, where the data is no longer a fixed graph or table but the consequences of the model's own actions.
