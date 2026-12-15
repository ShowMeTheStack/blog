---
title: "Neural Networks: Neurons, the Forward Pass and Backpropagation"
slug: "neural-nets-the-talk-of-the-town"
date: "2025-01-24T23:35:24.964Z"
updated: "2026-12-14"
description: "A neural network is many simple neurons wired in layers. This chapter builds one from a single neuron upward, computes every gradient of a tiny network by hand with backpropagation, checks them numerically, and then trains networks in NumPy, scikit-learn and PyTorch."
tags: [machine-learning, neural-networks, backpropagation, activation-functions, mlp, numpy, scikit-learn, pytorch, autograd]
series: "Machine Learning with Python"
series_order: 24
teaches: [artificial-neuron, activation-functions, mlp-architecture, universal-approximation-idea, forward-pass-matrix-form, mse-and-cross-entropy-loss, computational-graph, backpropagation-chain-rule, backprop-matrix-form, softmax-cross-entropy-gradient, gradient-checking, numpy-mlp-from-scratch, sklearn-mlpclassifier, pytorch-tensors-autograd, pytorch-mlp-autograd-check]
mentions: [logistic-regression, sigmoid-function, softmax, log-loss-cross-entropy, cross-entropy, perceptron-algorithm, linear-separability, chain-rule-multivariate, numerical-gradient-check, gradient-descent-update, gradient-descent-batch-sgd-minibatch, adam, symmetry-breaking, weight-initialization, weight-decay-l2, ml-history, gradient-boosting]
prerequisites: [linear-algebra-and-calculus-for-ml, logistic-regression-and-linear-classifiers, gradient-descent-and-optimizers]
merged_from: [neural-nets-the-talk-of-the-town]
---

Logistic regression draws one straight line through the data and turns the distance from that line into a probability. Many problems need a curved boundary, and before neural networks someone had to invent the features that made the boundary straight. A neural network learns those features itself. It is built from many copies of one simple unit, the neuron, arranged in layers, and it is trained by gradient descent like the linear models of the earlier chapters. The only new ingredient is an efficient way to get the gradient of the loss with respect to every weight, which is called backpropagation.

This chapter builds a network from one neuron upward, works through backpropagation by hand on a network small enough to fit on a page, checks every gradient numerically, and then trains the same kind of network three ways: from scratch in NumPy, with scikit-learn, and with PyTorch's automatic differentiation.

**Prerequisites:** matrix products and the chain rule from [the linear algebra and calculus chapter](/linear-algebra-and-calculus-for-ml), the sigmoid, softmax and log loss from [logistic regression](/logistic-regression-and-linear-classifiers), and the update rule from [gradient descent](/gradient-descent-and-optimizers).

## One neuron {#neuron}

A neuron takes a vector of inputs $\mathbf{x} = (x_1, \dots, x_d)$, multiplies each input by its own weight, adds a bias $b$, and passes the sum through a fixed function $f$ called the **activation**:

$$
\begin{aligned}
z &= w_1 x_1 + \dots + w_d x_d + b = \mathbf{w}\cdot\mathbf{x} + b,\\
a &= f(z).
\end{aligned}
$$

The sum $z$ is the **pre-activation** and $a$ is the neuron's output. Take two inputs $\mathbf{x} = (0.5, -1.0)$, weights $\mathbf{w} = (1.2, -0.8)$, bias $b = 0.3$ and the sigmoid $\sigma(z) = 1/(1 + e^{-z})$ as the activation. Then

$$
\begin{aligned}
z &= 1.2 \times 0.5 + (-0.8) \times (-1.0) + 0.3\\
  &= 0.6 + 0.8 + 0.3 = 1.7,\\
a &= \sigma(1.7) = 0.8455.
\end{aligned}
$$

![A neuron drawn left to right. Two input circles, x1 = 0.5 and x2 = −1.0, send arrows labelled w1 = 1.2 and w2 = −0.8 into a summing node that also receives the bias b = 0.3. The summing node shows z = 0.6 + 0.8 + 0.3 = 1.7. An arrow leads to a sigmoid box, which outputs a = 0.8455.](figures/neuron.svg)

*Figure 1. One neuron: a weighted sum, a bias, and an activation.*

A sigmoid neuron is exactly [logistic regression](/logistic-regression-and-linear-classifiers): the output is a probability, and the set of points where $z = 0$, and so $a = 0.5$, is a straight line at right angles to $\mathbf{w}$. Its distance from the origin is $|b|/\lVert\mathbf{w}\rVert = 0.3/1.442 = 0.21$. The bias moves the line away from the origin; without it every boundary would pass through $(0, 0)$. One neuron can only split the plane with one line, which is the limitation the rest of the chapter removes.

<NooralReplay topic="p09-neuron" input="verify/nooral/one-neuron.json" label="Replay this neuron in Nooral" />

The model is loosely inspired by biology: a brain cell sums the signals arriving at it and fires if the sum is large enough. Warren McCulloch and Walter Pitts described such a threshold unit in 1943, and Frank Rosenblatt's perceptron of 1958 learned its weights from examples. Marvin Minsky and Seymour Papert's book *Perceptrons* (1969) showed what a single layer of such units cannot compute, XOR among them, and interest faded until multi-layer networks could be trained. The analogy with the brain stops there; what follows is arithmetic and calculus.

<Quiz id="q1" />

## Activation functions and their slopes {#activations}

The activation must be non-linear. If every $f$ were the identity, a layer would compute $\mathbf{x}W_1 + \mathbf{b}_1$, and a second layer applied to that would give

$$
\begin{aligned}
&(\mathbf{x}W_1 + \mathbf{b}_1)W_2 + \mathbf{b}_2\\
&= \mathbf{x}(W_1W_2) + (\mathbf{b}_1W_2 + \mathbf{b}_2),
\end{aligned}
$$

which is again one linear layer. Any stack of linear layers collapses into a single linear model, so depth would add nothing. The common activations are:

| name | $f(z)$ | slope $f'(z)$ |
|---|---|---|
| sigmoid | $1/(1 + e^{-z})$ | $\sigma(1 - \sigma)$, at most $0.25$ |
| tanh | $\tanh z$ | $1 - \tanh^2 z$, at most $1$ |
| ReLU | $\max(0, z)$ | $0$ if $z < 0$, $1$ if $z > 0$ |
| leaky ReLU | $\max(\alpha z, z)$ | $\alpha$ or $1$ |
| ELU | $z$, or $\alpha(e^{z} - 1)$ if $z < 0$ | $1$ or $\alpha e^{z}$ |

Here $\tanh z = (e^{z} - e^{-z})/(e^{z} + e^{-z})$. The sigmoid's outputs lie in $(0, 1)$, tanh's in $(-1, 1)$, ReLU's in $[0, \infty)$, leaky ReLU's over all reals, and ELU's above $-\alpha$.

The slope column matters as much as the function, because backpropagation multiplies gradients by these slopes. Both derivatives in the first two rows are written in terms of the output, which is why a network stores each layer's activations during the forward pass: the backward pass reuses them.

![Two panels stacked vertically. Top: the curves of sigmoid, tanh and ReLU for z from −4 to 4; sigmoid runs from 0 to 1, tanh from −1 to 1, and ReLU is 0 for negative z and rises with slope 1 for positive z. Bottom: their slopes; the sigmoid's slope is a bump of height 0.25 at z = 0, the tanh slope a bump of height 1 at z = 0, and the ReLU slope a step from 0 to 1 at z = 0.](figures/activations.svg)

*Figure 2. Three activations (top) and their slopes (bottom). Both S-shaped curves go flat at the ends, where the slope is almost zero.*

**Sigmoid and tanh saturate.** At $z = 1.5$ the sigmoid gives $0.818$ with slope $0.149$, and tanh gives $0.905$ with slope $0.181$. A gradient that travels back through 10 layers whose neurons all sit at that point is multiplied by the slope 10 times: $0.149^{10} = 5.4 \times 10^{-9}$ for the sigmoid and $0.181^{10} = 3.7 \times 10^{-8}$ for tanh. The first layers then receive almost no gradient and barely learn. This is the **vanishing-gradient problem**. The sigmoid is worse than tanh even at its best point, because its slope never exceeds $0.25$, and tanh is a rescaled sigmoid, $\tanh z = 2\sigma(2z) - 1$, that is centred on zero.

<NooralReplay topic="p09-activations" input="verify/nooral/slopes.json" label="Replay these slopes in Nooral" />

**ReLU** passes positive inputs with slope exactly 1, so a chain of active ReLU units does not shrink the gradient, and it costs one comparison. That is why it became the default for hidden layers. Its weakness is the other half: a unit whose pre-activation is negative for every training example outputs 0 and passes back a zero gradient, so its weights never change again. Such a **dead ReLU** can appear after a large update pushes the bias far negative. **Leaky ReLU** keeps a small slope $\alpha$, often $0.01$, for negative inputs, and **ELU** bends smoothly towards $-\alpha$. Transformers use smooth relatives of ReLU such as GELU, which [the attention chapter](/attention-and-transformers) meets.

For the output layer the choice follows the task: the identity for regression, one sigmoid unit for two classes, and the [softmax](/logistic-regression-and-linear-classifiers) over $K$ units for $K$ classes.

> [!DEEPER] Going deeper
> - **Zero-centred activations.** If every input to a neuron is positive, as sigmoid outputs are, then every component of the gradient of its weight vector has the same sign as the neuron's own error signal. All its weights must then rise together or fall together, and reaching a mix of signs takes a zig-zag path. tanh outputs straddle zero, which avoids this.
> - **The kink at zero.** ReLU has no derivative at $z = 0$. Libraries use the slope 0 there (any value in $[0, 1]$ is a valid subgradient); exact zeros are rare in floating point, so the choice almost never matters.
> - **Vanishing is not only about activations.** The backward pass also multiplies by the weight matrices, so large weights can make gradients explode and small ones make them vanish even with ReLU. Choosing the initial weight scale to prevent this is the subject of [training deep networks](/training-deep-networks).

> [!NOORAL] Practice in Nooral
> - [One neuron: a weighted sum and a squash](nooral:lesson/ne-neuron) moves the weights and shows the boundary line turning and sliding.
> - [Activations and their slopes](nooral:lesson/ne-acts) compares the four curves and their slopes at a point you choose.
> - [A neuron's output](nooral:exercise/ne-x-neuron-out) asks for one forward computation and checks it.
> - [Five tanh layers](nooral:exercise/ne-x-vanish) asks how much gradient survives a deep chain of slopes.

<Quiz id="q2" />

## Layers and the forward pass in matrix form {#forward}

A **layer** is many neurons that read the same inputs. A **multilayer perceptron** (MLP), also called a fully connected feed-forward network, stacks layers so that each one reads the outputs of the one before. The **input layer** is the data itself and does no computation. Each **hidden layer** computes new features from the previous ones. The **output layer** produces the prediction. A network is described by its widths: a 2-8-2 network has 2 inputs, one hidden layer of 8 neurons and 2 outputs.

Following the series convention, rows are examples. A batch of $n$ examples with $d$ features is an $n \times d$ matrix $X$. A hidden layer of $m$ neurons keeps its weights in a $d \times m$ matrix $W_1$, one column per neuron, and its biases in a vector $\mathbf{b}_1$ of length $m$. The whole forward pass of a one-hidden-layer network is two matrix products:

$$
\begin{aligned}
Z_1 &= XW_1 + \mathbf{b}_1, & H &= f(Z_1),\\
Z_2 &= HW_2 + \mathbf{b}_2, & \hat{Y} &= g(Z_2).
\end{aligned}
$$

Here $f$ acts on every entry, the bias row is added to every row (NumPy's broadcasting does this), and $g$ is the output activation. The shapes check themselves: $(n \times d)(d \times m)$ gives $n \times m$, one row of hidden features per example, and with $K$ outputs $W_2$ is $m \times K$. Computing the whole batch with matrix products instead of a loop over examples is what makes networks fast, and it is the operation GPUs are built for, as [the data-level parallelism chapter](/data-level-parallelism) explains.

**Counting parameters.** A layer from $d$ inputs to $m$ neurons has $dm$ weights and $m$ biases. A network for 28 × 28 pixel images, 784 inputs, with one hidden layer of 128 neurons and 10 outputs has

$$
\begin{aligned}
&784 \times 128 + 128 + 128 \times 10 + 10\\
&= 100\,352 + 128 + 1\,280 + 10 = 101\,770
\end{aligned}
$$

parameters, almost all of them in the first layer.

Width and depth both add capacity. Too small a network underfits; a large one fits the training set more easily and needs more data or regularisation to generalise, and it costs more memory and time. The sizes are hyperparameters, chosen by validation like any other ([model evaluation](/model-evaluation-and-validation)).

<Quiz id="q3" />

## Why depth: XOR and universal approximation {#why-depth}

XOR is the smallest problem one neuron cannot solve. Its four points are $(0,0)$ and $(1,1)$ with label 0, and $(0,1)$ and $(1,0)$ with label 1; no single line has both 1s on one side and both 0s on the other. One hidden layer of two ReLU neurons fixes it. Take

$$
\begin{aligned}
W_1 &= \begin{pmatrix} 1 & 1\\ 1 & 1 \end{pmatrix}, & \mathbf{b}_1 &= (0, -1),\\
W_2 &= \begin{pmatrix} 1\\ -2 \end{pmatrix}, & b_2 &= 0.
\end{aligned}
$$

With the four points as the rows of $X$, the forward pass is

$$
\begin{aligned}
X &= \begin{pmatrix} 0 & 0\\ 0 & 1\\ 1 & 0\\ 1 & 1 \end{pmatrix}, &
XW_1 + \mathbf{b}_1 &= \begin{pmatrix} 0 & -1\\ 1 & 0\\ 1 & 0\\ 2 & 1 \end{pmatrix},
\end{aligned}
$$

and ReLU sets the negative entry to zero:

$$
H = \begin{pmatrix} 0 & 0\\ 1 & 0\\ 1 & 0\\ 2 & 1 \end{pmatrix}.
$$

Then $HW_2 = (0, 1, 1, 0)^{\top}$, which is XOR. The hidden layer moved the points: in the coordinates $(h_1, h_2)$ the two 1s land on the same spot $(1, 0)$, and a straight line now separates them from $(0, 0)$ and $(2, 1)$.

![Left panel, the input plane: the points (0,0) and (1,1) are open circles (label 0), and (0,1) and (1,0) are filled (label 1); no line separates them. Right panel, the hidden plane with axes h1 and h2: (0,0) stays at (0,0), both filled points land on (1,0), and (1,1) moves to (2,1). A dashed line h1 − 2 h2 = 0.5 separates the filled point from the open ones.](figures/xor.svg)

*Figure 3. The hidden layer remaps XOR so that the output neuron's straight line can separate it.*

This is what hidden layers do in general: each one re-represents the data so that the next layer's job becomes easier, and the final layer is a linear model on learned features.

**Universal approximation.** How far does this go? The universal approximation theorem says that one hidden layer is already enough in principle. George Cybenko proved in 1989 that a network with one hidden layer of sigmoid units can approximate any continuous function on a bounded region to any accuracy, given enough units, and Moshe Leshno and co-authors showed in 1993 that any activation that is not a polynomial will do, ReLU included. The theorem is about existence. It does not say how many units are needed, which can be enormous, nor that gradient descent will find the weights, nor that the result will generalise from a finite sample. In practice deeper networks reach the same accuracy with far fewer units, because each layer can build on the features of the one below.

Networks are not always the best tool. On tables of a few thousand rows with meaningful columns, [gradient-boosted trees](/boosting-adaboost-and-gradient-boosting) often match or beat them, train faster, and are easier to explain. Networks pull ahead when there is a lot of data and the useful features have to be learned from raw inputs: pixels, sound, text. That is also why deep learning took off only when large labelled datasets, GPUs and better training methods arrived together; in 2012 a deep convolutional network won the ImageNet image-recognition competition by a wide margin. Later chapters cover the architectures built for such data: [convolutional networks](/cnns-the-eyes-of-ml) for images, [recurrent networks](/rnns-neural-nets-in-time) for sequences, and [transformers](/attention-and-transformers) for text.

> [!DEEPER] Going deeper
> - **How a ReLU network bends.** A ReLU network computes a continuous piecewise linear function: each unit adds a fold along one hyperplane. For a single input and one hidden layer, the number of linear pieces is at most one more than the number of units. Composing layers multiplies them: the tent map $t(x) = 2\min(x, 1 - x)$ on $[0, 1]$ needs two ReLU units, and composing it with itself $k$ times gives a sawtooth with $2^k$ pieces from $2k$ units, which one hidden layer can only match with about $2^k$ units. This is the standard example (due to Matus Telgarsky) of depth being exponentially more efficient than width.
> - **The theorem's conditions.** The classical statements approximate continuous functions on a compact (closed and bounded) set, in the maximum error over that set. Outside the set nothing is promised, which is one reason networks extrapolate poorly.

<Quiz id="q4" />

## Loss functions {#losses}

Training needs one number that says how wrong the network is on a batch. As everywhere in this series, losses are means over the $n$ examples of the batch. For regression with a linear output, the **mean squared error** is

$$
L = \frac{1}{n}\sum_{i=1}^{n} (\hat{y}_i - y_i)^2 .
$$

For two classes with a sigmoid output $p_i$, the **binary cross-entropy** is the log loss of logistic regression, and for $K$ classes with softmax outputs $p_{ik}$ and one-hot labels $y_{ik}$ it is the **cross-entropy**:

$$
\begin{aligned}
L &= -\frac{1}{n}\sum_{i=1}^{n}\bigl[y_i \ln p_i + (1 - y_i)\ln(1 - p_i)\bigr],\\
L &= -\frac{1}{n}\sum_{i=1}^{n}\sum_{k=1}^{K} y_{ik}\ln p_{ik}.
\end{aligned}
$$

Both come from maximum likelihood: squared error from Gaussian noise, cross-entropy from Bernoulli or categorical labels ([probability and statistics](/probability-and-statistics-for-ml)). Training often adds a penalty such as $\lambda\sum_j w_j^2$ on the weights; [training deep networks](/training-deep-networks) treats it.

Cross-entropy is the right partner for a sigmoid or softmax output, and the gradient shows why. Take a sigmoid output with $z = -5$ for an example whose label is 1, so $p = \sigma(-5) = 0.0067$, badly wrong. With squared error $(p - 1)^2$ the gradient with respect to $z$ is $2(p - 1)\,p(1 - p) = -0.0132$: the sigmoid's flat tail multiplies it by almost nothing, and the network learns slowly exactly when it is most wrong. With cross-entropy the slope of the sigmoid cancels (the [softmax section](#softmax-ce) proves it), and the gradient is $p - 1 = -0.9933$.

## Computational graphs and the chain rule {#graph}

To train a network by gradient descent we need $\partial L/\partial w$ for every weight. A network can have millions of weights, so the method must be cheap. The idea is to write the computation as a **computational graph**: a chain of small operations, each of which knows its own derivative.

Take a network with two inputs, one tanh hidden neuron and one linear output, trained on one example with squared error:

$$
\begin{aligned}
h &= \tanh(w_1x_1 + w_2x_2 + b),\\
y &= vh + c,\qquad L = (y - t)^2 .
\end{aligned}
$$

Split it into steps: $m_1 = w_1x_1$, $m_2 = w_2x_2$, $s = m_1 + m_2$, $u = s + b$, $h = \tanh u$, $m_3 = vh$, $y = m_3 + c$, $d = y - t$, $L = d^2$. The **forward pass** computes the nodes in this order and stores each value. The **backward pass** visits them in reverse, carrying the gradient of $L$ with respect to the current node. By the [chain rule](/linear-algebra-and-calculus-for-ml), each node turns the gradient it receives into the gradients of its inputs by multiplying by its local derivative:

$$
\frac{\partial L}{\partial \text{input}} = \frac{\partial L}{\partial \text{output}}\cdot\frac{\partial\, \text{output}}{\partial\, \text{input}} .
$$

Three rules cover the whole graph:

- an **addition** $y = a + b$ passes its gradient to both inputs unchanged (both local derivatives are 1);
- a **product** $y = ab$ sends each input the gradient times the *other* input;
- an **activation** $h = f(u)$ multiplies the gradient by the slope $f'(u)$, which for tanh is $1 - h^2$.

When a value feeds several nodes, its gradient is the sum of the gradients coming back along each path. That rule is what produces the sums over examples in the batch form later in the chapter.

This method is called **backpropagation**, or reverse-mode differentiation. One backward pass costs a small multiple of a forward pass and gives the gradient for every weight at once. David Rumelhart, Geoffrey Hinton and Ronald Williams made it the standard way to train multi-layer networks in 1986; the technique itself is older, going back to Seppo Linnainmaa's reverse-mode differentiation of 1970 and Paul Werbos's thesis of 1974.

> [!DEEPER] Going deeper
> - **Why reverse mode.** A network maps millions of weights to one number, the loss. Reverse mode costs a small constant multiple of one forward pass, however many weights there are. Forward-mode differentiation would need one pass per weight, and finite differences two forward passes per weight, which is hopeless for a million weights.
> - **The price is memory.** The backward pass needs every stored activation of the forward pass, so training memory grows with depth and batch size. Gradient checkpointing stores only some layers and recomputes the rest during the backward pass.

## Backpropagation by hand on a tiny network {#worked}

Now give the graph numbers: inputs $x_1 = 0.5$, $x_2 = -1$, target $t = 1$, and starting weights $w_1 = -0.2$, $w_2 = 0.3$, $b = 1.2$, $v = 0.9$, $c = -1.4$.

**Forward.** Each node in order: $m_1 = -0.2 \times 0.5 = -0.1$, $m_2 = 0.3 \times (-1) = -0.3$, $s = -0.4$, $u = -0.4 + 1.2 = 0.8$, $h = \tanh 0.8 = 0.664$, $m_3 = 0.9 \times 0.664 = 0.598$, $y = 0.598 - 1.4 = -0.802$, $d = -0.802 - 1 = -1.802$, and $L = (-1.802)^2 = 3.2485$.

**Backward.** Start with $\partial L/\partial L = 1$ and walk back:

$$
\begin{aligned}
\frac{\partial L}{\partial d} &= 2d = -3.605
= \frac{\partial L}{\partial y} = \frac{\partial L}{\partial c},\\
\frac{\partial L}{\partial v} &= h \times (-3.605) = -2.394,\\
\frac{\partial L}{\partial h} &= v \times (-3.605) = -3.244,\\
\frac{\partial L}{\partial u} &= (1 - h^2)(-3.244)\\
&= 0.559 \times (-3.244) = -1.814 .
\end{aligned}
$$

The additions $u = s + b$ and $s = m_1 + m_2$ pass $-1.814$ on unchanged, so $\partial L/\partial b = -1.814$, and the two products give the input weights:

$$
\begin{aligned}
\frac{\partial L}{\partial w_1} &= x_1 \times (-1.814) = -0.907,\\
\frac{\partial L}{\partial w_2} &= x_2 \times (-1.814) = 1.814 .
\end{aligned}
$$

The inputs and the target are data, so they need no gradients.

![The computational graph drawn top to bottom. Leaves w1 = −0.2, x1 = 0.5, w2 = 0.3, x2 = −1 feed products m1 = −0.100 and m2 = −0.300, which add to s = −0.400. Then u = s + b = 0.800 with b = 1.2 on the side, h = tanh u = 0.664, m3 = v h = 0.598 with v = 0.9, y = m3 + c = −0.802 with c = −1.4, d = y − t = −1.802 with t = 1, and L = d squared = 3.2485. Beside each node its gradient: L 1, d, y and m3 −3.605, h −3.244, u, s, m1 and m2 −1.814; for the weights w1 −0.907, w2 1.814, b −1.814, v −2.394, c −3.605.](figures/graph.svg)

*Figure 4. The worked example. Black: the value of each node in the forward pass. Orange: the gradient of the loss with respect to it, filled in by the backward pass.*

**One step.** Gradient descent with learning rate $\eta = 0.1$ moves each weight against its gradient, $w \leftarrow w - \eta\,\partial L/\partial w$. The biggest move is $c$'s, from $-1.4$ to $-1.4 - 0.1 \times (-3.605) = -1.040$; the others become $v = 1.139$, $b = 1.381$, $w_1 = -0.109$ and $w_2 = 0.119$. Running the forward pass again, the loss falls from $3.2485$ to $1.1813$.

<NooralReplay topic="p09-backprop" input="verify/nooral/backprop-step.json" label="Replay this example in Nooral" />

<Quiz id="q5" />

## Checking gradients numerically {#gradient-check}

A wrong sign or a missing factor in a backward pass does not crash anything. The network still trains, only worse, so backpropagation code must be tested. The test is the [central difference](/linear-algebra-and-calculus-for-ml) from calculus: nudge one weight up and down by a small $\varepsilon$ and see how the loss moves,

$$
\frac{\partial L}{\partial w} \approx \frac{L(w + \varepsilon) - L(w - \varepsilon)}{2\varepsilon},
$$

whose error shrinks like $\varepsilon^2$. The program below computes the five gradients of the worked example with the hand formulas, compares them with central differences at $\varepsilon = 10^{-6}$, and takes the gradient step.

```python title="backprop.py"
import numpy as np

x1, x2, t = 0.5, -1.0, 1.0
p = np.array([-0.2, 0.3, 1.2, 0.9, -1.4])          # w1, w2, b, v, c

def loss(p):
    w1, w2, b, v, c = p
    h = np.tanh(w1 * x1 + w2 * x2 + b)
    return (v * h + c - t) ** 2

def backprop(p):                                    # the hand derivation
    w1, w2, b, v, c = p
    h = np.tanh(w1 * x1 + w2 * x2 + b)
    gy = 2 * (v * h + c - t)                        # dL/dy
    gu = gy * v * (1 - h ** 2)                      # dL/du
    return np.array([gu * x1, gu * x2, gu, gy * h, gy])

eps = 1e-6
numeric = np.array([(loss(p + eps * e) - loss(p - eps * e)) / (2 * eps) for e in np.eye(5)])
g = backprop(p)
print("L =", round(loss(p), 4))
print("backprop:", np.round(g, 4))
print("numeric: ", np.round(numeric, 4))
print(f"largest difference: {np.max(np.abs(g - numeric)):.0e}")
print("after one step with eta = 0.1, L =", round(loss(p - 0.1 * g), 4))
```

```text output-of="backprop.py"
L = 3.2485
backprop: [-0.9069  1.8137 -1.8137 -2.3937 -3.6047]
numeric:  [-0.9069  1.8137 -1.8137 -2.3937 -3.6047]
largest difference: 6e-10
after one step with eta = 0.1, L = 1.1813
```

The two rows agree to every printed digit. The largest difference, $6 \times 10^{-10}$, is the rounding noise of central differences in double precision; a real bug, such as forgetting the factor $v$ in `gu`, shows up as a difference of order 1.

A few rules make gradient checks reliable. Check in double precision on a handful of examples, because the check costs two forward passes per weight. Compare relative differences, $|g - \tilde{g}|/\max(|g|, |\tilde{g}|)$, since gradients range over many orders of magnitude; below about $10^{-7}$ is a pass. Switch off randomness such as dropout during the check, and avoid points where a ReLU sits exactly at its kink.

> [!DEEPER] Going deeper
> **Choosing ε.** The central difference has two errors. Truncation error, from the curvature the formula ignores, is about $\varepsilon^2|L'''|/6$. Rounding error, from subtracting two nearly equal losses, is about $u|L|/\varepsilon$, where $u \approx 1.1 \times 10^{-16}$ is the unit roundoff of double precision. When the loss and its third derivative are of order 1, the sum $\tfrac{1}{6}\varepsilon^2 + u/\varepsilon$ is smallest at $\varepsilon = (3u)^{1/3} \approx 7 \times 10^{-6}$, where it is about $2 \times 10^{-11}$. That is why $\varepsilon$ between $10^{-6}$ and $10^{-5}$ works well in double precision. In single precision $u \approx 6 \times 10^{-8}$, and the same balance leaves an error of about $2 \times 10^{-5}$, too coarse to catch subtle bugs.

## Backpropagation for a batch in matrix form {#matrix}

Real training computes gradients for a whole batch at once, with the same matrix products as the forward pass. Write one layer as $Z = AW + \mathbf{b}$, where $A$ ($n \times d$) holds the layer's inputs, one row per example, and $W$ is $d \times m$. Let $\Delta = \partial L/\partial Z$ be the $n \times m$ matrix of gradients at the pre-activations. In index form $z_{kj} = \sum_i a_{ki}w_{ij} + b_j$, and the weight $w_{ij}$ is used by every example $k$, so by the fan-out rule its gradient is a sum over the batch:

$$
\begin{aligned}
\frac{\partial L}{\partial w_{ij}} &= \sum_{k=1}^{n} a_{ki}\,\delta_{kj},\\
\text{that is}\quad \frac{\partial L}{\partial W} &= A^{\top}\Delta .
\end{aligned}
$$

In the same way the bias gradient is the column sums of $\Delta$, and the gradient passed down to the layer's inputs is $\Delta W^{\top}$. For the one-hidden-layer network of the [forward pass](#forward), the backward pass is

| step | formula | shape |
|---|---|---|
| output layer | $\Delta_2 = \partial L/\partial Z_2$ | $n \times K$ |
| output weights | $\partial L/\partial W_2 = H^{\top}\Delta_2$, $\partial L/\partial \mathbf{b}_2 = \mathbf{1}^{\top}\Delta_2$ | $m \times K$, $1 \times K$ |
| hidden layer | $\Delta_1 = (\Delta_2W_2^{\top}) \odot f'(Z_1)$ | $n \times m$ |
| hidden weights | $\partial L/\partial W_1 = X^{\top}\Delta_1$, $\partial L/\partial \mathbf{b}_1 = \mathbf{1}^{\top}\Delta_1$ | $d \times m$, $1 \times m$ |

where $\odot$ multiplies entry by entry. Each gradient has the shape of the matrix it belongs to, which is a quick check on any derivation.

**Where the 1/n goes.** The loss is a mean, $L = \frac{1}{n}\sum_k \ell_k$, so every per-example gradient is divided by $n$, and the place to do it is $\Delta_2$. For a single example the formulas reduce to the outer products $\mathbf{a}^{\top}\boldsymbol{\delta}$ found in many textbooks. Applying those to a batch without the $1/n$ gives gradients $n$ times too large, so the effective learning rate would grow with the batch size.

## The softmax and cross-entropy gradient {#softmax-ce}

For $K$ classes the output layer applies the softmax $p_k = e^{z_k}/\sum_j e^{z_j}$ to the logits $\mathbf{z}$, and one example's loss is $\ell = -\sum_k y_k \ln p_k$ with a one-hot $\mathbf{y}$. The gradient with respect to the logits has a simple form,

$$
\frac{\partial \ell}{\partial z_j} = p_j - y_j ,
$$

and here is why. Differentiating the softmax gives $\partial p_k/\partial z_j = p_k(\mathbb{1}[k = j] - p_j)$, where $\mathbb{1}[k = j]$ is 1 when $k = j$ and 0 otherwise. Since $\partial \ln p_k/\partial z_j = \mathbb{1}[k = j] - p_j$,

$$
\begin{aligned}
\frac{\partial \ell}{\partial z_j}
&= -\sum_k y_k\bigl(\mathbb{1}[k = j] - p_j\bigr)\\
&= -y_j + p_j\sum_k y_k = p_j - y_j ,
\end{aligned}
$$

because the labels sum to 1. For a batch with a mean loss this gives $\Delta_2 = (\hat{Y} - Y)/n$. The sigmoid with binary cross-entropy gives the same form, $p - y$, as [logistic regression](/logistic-regression-and-linear-classifiers) showed.

For example, logits $(2, 1, 0)$ give probabilities $(0.665, 0.245, 0.090)$. If the true class is the first, the gradient is $(-0.335, 0.245, 0.090)$: it raises the true class's logit and lowers the others in proportion to the probability they took. The loss is $-\ln 0.665 = 0.408$.

Computing the softmax and then its logarithm as two separate steps fails on large logits, because in double precision $e^{z}$ overflows once $z$ exceeds about 709.78. Since the softmax does not change when the same constant is added to every logit, subtract the largest logit $m$ first, which removes the overflow, and compute the logarithm directly in the log-sum-exp form $\ln p_k = (z_k - m) - \ln\sum_j e^{z_j - m}$, which also avoids $\ln 0$ when a small probability underflows. Libraries do this inside one function that takes raw logits: PyTorch's `nn.CrossEntropyLoss` expects raw logits, and applying a softmax before it is a classic bug.

<Quiz id="q6" />

## A network from scratch in NumPy {#numpy-mlp}

Everything so far fits into a short program. It trains a 2-8-2 network with tanh hidden units and a softmax output on scikit-learn's two moons, 400 noisy points in two interleaved half-circles that no straight line separates. The heart of it is the forward and backward pass for a batch, written exactly as the table in the [matrix section](#matrix):

```python id="mlp-core"
def forward(X, W1, b1, W2, b2):
    H = np.tanh(X @ W1 + b1)                        # N x 8 hidden activations
    Z = H @ W2 + b2                                 # N x 2 logits
    E = np.exp(Z - Z.max(axis=1, keepdims=True))    # shift for stability
    return H, E / E.sum(axis=1, keepdims=True)      # softmax probabilities

def backward(X, Y, params):
    W1, b1, W2, b2 = params
    H, P = forward(X, *params)
    D2 = (P - Y) / len(X)                           # dL/dZ2 for the mean loss
    D1 = (D2 @ W2.T) * (1 - H ** 2)                 # dL/dZ1
    return [X.T @ D1, D1.sum(axis=0), H.T @ D2, D2.sum(axis=0)]
```

The full program first checks `backward` against central differences on 10 training rows, entry by entry for all 42 parameters, which tests the softmax-cross-entropy gradient, the $1/n$ and the matrix formulas together. Then it runs full-batch gradient descent with $\eta = 0.5$ for 2000 epochs. An **epoch** is one pass over the training set; here each epoch is one gradient step on all 300 training rows.

<details><summary>Full program</summary>

```python title="mlp_moons.py"
import numpy as np
from sklearn.datasets import make_moons
from sklearn.model_selection import train_test_split

X, y = make_moons(n_samples=400, noise=0.2, random_state=0)
Xtr, Xte, ytr, yte = train_test_split(X, y, test_size=0.25, random_state=0)
Ytr = np.eye(2)[ytr]                                # one-hot labels, N x 2
rng = np.random.default_rng(0)
params = [rng.normal(0, 1, (2, 8)), np.zeros(8), rng.normal(0, 1, (8, 2)), np.zeros(2)]

def forward(X, W1, b1, W2, b2):
    H = np.tanh(X @ W1 + b1)                        # N x 8 hidden activations
    Z = H @ W2 + b2                                 # N x 2 logits
    E = np.exp(Z - Z.max(axis=1, keepdims=True))    # shift for stability
    return H, E / E.sum(axis=1, keepdims=True)      # softmax probabilities

def backward(X, Y, params):
    W1, b1, W2, b2 = params
    H, P = forward(X, *params)
    D2 = (P - Y) / len(X)                           # dL/dZ2 for the mean loss
    D1 = (D2 @ W2.T) * (1 - H ** 2)                 # dL/dZ1
    return [X.T @ D1, D1.sum(axis=0), H.T @ D2, D2.sum(axis=0)]

def loss(X, Y, params):
    return -np.mean(np.sum(Y * np.log(forward(X, *params)[1]), axis=1))

def check(X, Y, eps=1e-6):                          # central differences, entry by entry
    worst = 0.0
    for P, G in zip(params, backward(X, Y, params)):
        for i in np.ndindex(P.shape):
            old = P[i]
            P[i] = old + eps
            up = loss(X, Y, params)
            P[i] = old - eps
            down = loss(X, Y, params)
            P[i] = old
            worst = max(worst, abs((up - down) / (2 * eps) - G[i]))
    return worst

print(f"gradient check on 10 rows: largest difference {check(Xtr[:10], Ytr[:10]):.0e}")
for epoch in range(2001):
    grads = backward(Xtr, Ytr, params)
    if epoch % 500 == 0:
        print(f"epoch {epoch:4d}  loss {loss(Xtr, Ytr, params):.4f}")
    for P, G in zip(params, grads):
        P -= 0.5 * G                                # gradient descent, eta = 0.5
predict = lambda X: forward(X, *params)[1].argmax(axis=1)
print(f"train accuracy {np.mean(predict(Xtr) == ytr):.4f}")
print(f"test accuracy  {np.mean(predict(Xte) == yte):.4f}")
```

</details>

```text output-of="mlp_moons.py"
gradient check on 10 rows: largest difference 1e-10
epoch    0  loss 0.4569
epoch  500  loss 0.1188
epoch 1000  loss 0.0737
epoch 1500  loss 0.0646
epoch 2000  loss 0.0615
train accuracy 0.9700
test accuracy  0.9500
```

The gradient check passes, the loss falls steadily, and the network classifies 95% of the 100 held-out points correctly with a curved boundary that no linear model could draw.

Two choices in the program deserve a comment. The weights start random, drawn from a normal distribution with a fixed seed. If every weight started at the same value, all 8 hidden units would compute the same function, receive the same gradient and stay identical forever, so the layer would behave like one unit; random starting values break this symmetry. How large the random values should be is a question [training deep networks](/training-deep-networks) answers. And each step here uses the full training set. With larger data one estimates the gradient from a random **mini-batch** $B$ of examples,

$$
\nabla L_B = \frac{1}{|B|}\sum_{i \in B}\nabla \ell_i ,
$$

an unbiased but noisy estimate of the full gradient that costs far less per step; [gradient descent and its descendants](/gradient-descent-and-optimizers) compares full-batch, stochastic and mini-batch descent and the optimisers built on them, such as Adam.

> [!NOORAL] Practice in Nooral
> - [Backpropagation on the computational graph](nooral:lesson/ne-backprop) walks the worked example node by node with the gradient on every wire.
> - [A gradient through a switched-off ReLU](nooral:exercise/ne-x-bp-relu) asks what reaches the weights behind a dead unit.
> - [The playground: every neuron's region](nooral:lesson/ne-play) trains a small network on spirals while you watch each hidden unit's region.
> - [Twelve neurons for two spirals](nooral:challenge/ne-ch-spiral) asks you to reach a target accuracy with a budget of twelve neurons.

<Quiz id="q7" />

## scikit-learn's MLPClassifier {#sklearn}

For a network on ordinary tabular data, scikit-learn's `MLPClassifier` does all of the above behind `fit` and `predict`. The program below trains it on the digits set bundled with scikit-learn: 1797 images of handwritten digits, each 8 × 8 pixels flattened to 64 features, with 10 classes. The features are standardised first, because networks train badly when inputs have very different scales.

```python title="digits_mlp.py"
import time
from sklearn.datasets import load_digits
from sklearn.model_selection import train_test_split
from sklearn.neural_network import MLPClassifier
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import StandardScaler

X, y = load_digits(return_X_y=True)                 # 1797 images, 64 pixels each
Xtr, Xte, ytr, yte = train_test_split(X, y, test_size=0.25, random_state=0)
clf = make_pipeline(StandardScaler(), MLPClassifier(random_state=0))
start = time.perf_counter()
clf.fit(Xtr, ytr)
seconds = time.perf_counter() - start
mlp = clf[-1]
print("weight shapes:", [W.shape for W in mlp.coefs_])
print("parameters:", sum(W.size + b.size for W, b in zip(mlp.coefs_, mlp.intercepts_)))
print("output activation:", mlp.out_activation_, "  epochs:", mlp.n_iter_)
print(f"final training loss {mlp.loss_:.4f}, test accuracy {clf.score(Xte, yte):.4f}")
print(f"training took {seconds:.2f} s")
```

The defaults describe a typical modern network: one hidden layer of 100 ReLU units, a softmax output trained on cross-entropy, the Adam optimiser with learning rate 0.001 on mini-batches of 200 examples, and an L2 penalty with strength `alpha` = 0.0001. Training stops when the loss has improved by less than a small tolerance for 10 epochs in a row, or after 200 epochs. The fitted weights are in `coefs_` and `intercepts_`, laid out as in this chapter, inputs by units. `MLPRegressor` is the regression version, with an identity output and squared error.

> [!REALRUN] On a real machine
> On a desktop machine the run printed:
>
> ```text output-of="digits_mlp.py"
> weight shapes: [(64, 100), (100, 10)]
> parameters: 7510
> output activation: softmax   epochs: 143
> final training loss 0.0055, test accuracy 0.9733
> training took 0.33 s
> ```
>
> The network gets 97.3% of the 450 test digits right after 143 epochs. Everything except the time is the same on every run, because the seed fixes the starting weights and the order of the mini-batches.

scikit-learn's networks run on the CPU and have no convolutional or recurrent layers, so for images, text or anything large the tool is a deep-learning library.

## Autograd in PyTorch {#pytorch}

PyTorch is the deep-learning library this series uses; TensorFlow and JAX are the other widely used ones. It began at Facebook AI Research and has been governed since 2022 by the PyTorch Foundation, part of the Linux Foundation. Its basic object is the **tensor**, an n-dimensional array much like a NumPy array, which can also live on a GPU. Its key feature is **automatic differentiation**, or autograd: when a tensor is created with `requires_grad=True`, every operation on it is recorded in a graph as the code runs, and calling `backward()` on a scalar result runs backpropagation over that graph and stores each gradient in the `.grad` field of the leaf tensors that required it, the ones created directly such as the parameters; intermediate results keep no `.grad` unless `retain_grad()` is called on them. Because the graph is recorded afresh on every run, ordinary Python loops and branches work inside a model; this is called a dynamic or define-by-run graph.

The program below builds the worked example as a PyTorch network: `nn.Linear(2, 1)` is the hidden neuron with weights $w_1, w_2$ and bias $b$, `nn.Tanh()` its activation, and `nn.Linear(1, 1)` the output with weight $v$ and bias $c$. It sets the chapter's weights, lets autograd compute the gradients, compares autograd against finite differences with `torch.autograd.gradcheck`, and takes the same step with the SGD optimiser. `gradcheck` needs a plain function of tensors, so the program wraps the network: `torch.func.functional_call` runs `net` with whatever parameter tensors it is handed, and `detach().clone().requires_grad_()` makes fresh copies of the parameters for the check to nudge, so the network's own weights are left alone.

```python title="torch_mlp.py"
import torch
from torch import nn

torch.manual_seed(0)
torch.use_deterministic_algorithms(True)
torch.set_num_threads(1)
torch.set_default_dtype(torch.float64)
net = nn.Sequential(nn.Linear(2, 1), nn.Tanh(), nn.Linear(1, 1))
with torch.no_grad():                                   # the chapter's weights
    net[0].weight.copy_(torch.tensor([[-0.2, 0.3]]))    # w1, w2
    net[0].bias.fill_(1.2)                              # b
    net[2].weight.fill_(0.9)                            # v
    net[2].bias.fill_(-1.4)                             # c
x, t = torch.tensor([[0.5, -1.0]]), torch.tensor([[1.0]])
loss = nn.MSELoss()(net(x), t)                          # (y - t)^2 for one example
loss.backward()                                         # reverse mode over the recorded graph
print("L =", round(loss.item(), 4))
for name, p in net.named_parameters():
    print(f"{name:9}", [round(g, 4) for g in p.grad.flatten().tolist()])
names = [n for n, _ in net.named_parameters()]
f = lambda *ps: nn.MSELoss()(torch.func.functional_call(net, dict(zip(names, ps)), (x,)), t)
leaves = tuple(p.detach().clone().requires_grad_() for p in net.parameters())
print("gradcheck:", torch.autograd.gradcheck(f, leaves))
torch.optim.SGD(net.parameters(), lr=0.1).step()        # w <- w - 0.1 * grad
print("after one step, L =", round(nn.MSELoss()(net(x), t).item(), 4))
```

```text output-of="torch_mlp.py"
L = 3.2485
0.weight  [-0.9069, 1.8137]
0.bias    [-1.8137]
2.weight  [-2.3937]
2.bias    [-3.6047]
gradcheck: True
after one step, L = 1.1813
```

The loss, all five gradients and the loss after one step are the numbers computed by hand and by the NumPy program. A few details of the API are worth knowing:

- `nn.Linear(d, m)` stores its weight as an $m \times d$ matrix and computes $\mathbf{x}W^{\top} + \mathbf{b}$, the transpose of this chapter's layout, which is why `0.weight` is $1 \times 2$.
- `backward()` adds into `.grad` instead of overwriting it, so a training loop must clear the gradients (`optimizer.zero_grad()`) before each backward pass.
- Updates and evaluation run inside `torch.no_grad()`, so that they are not recorded in the graph.
- The program works in double precision (`float64`) so that `gradcheck`'s finite differences are accurate; models are normally trained in single precision, which is PyTorch's default.

The full training loop in PyTorch, with `nn.Module` classes, a `DataLoader` for mini-batches, an optimiser such as AdamW, a validation set and early stopping, is the core of [training deep networks](/training-deep-networks).

<Quiz id="q8" />

## A last exercise: the same network with ReLU {#relu-exercise}

**Problem.** Replace tanh by ReLU in the worked example and keep every other number: $x_1 = 0.5$, $x_2 = -1$, $t = 1$, $w_1 = -0.2$, $w_2 = 0.3$, $b = 1.2$, $v = 0.9$, $c = -1.4$. Compute the loss and the five gradients. Then say what changes if the bias starts at $b = -1.2$ instead.

> [!SOLUTION] Show solution
>
> 1. The forward pass is the same up to $u$: $u = -0.4 + 1.2 = 0.8$. ReLU passes it unchanged, so $h = 0.8$, and
>
>    $$
>    \begin{aligned}
>    y &= 0.9 \times 0.8 - 1.4 = -0.68,\\
>    L &= (-0.68 - 1)^2 = 2.8224 .
>    \end{aligned}
>    $$
>
> 2. Backward through the output: $\partial L/\partial y = 2(y - t) = -3.36$, which is also $\partial L/\partial c$. Then
>
>    $$
>    \begin{aligned}
>    \frac{\partial L}{\partial v} &= h \times (-3.36) = -2.688,\\
>    \frac{\partial L}{\partial h} &= v \times (-3.36) = -3.024 .
>    \end{aligned}
>    $$
>
> 3. ReLU's slope at $u = 0.8 > 0$ is 1, so $\partial L/\partial u = -3.024 = \partial L/\partial b$, and
>
>    $$
>    \begin{aligned}
>    \frac{\partial L}{\partial w_1} &= 0.5 \times (-3.024) = -1.512,\\
>    \frac{\partial L}{\partial w_2} &= -1 \times (-3.024) = 3.024 .
>    \end{aligned}
>    $$
>
> 4. With $b = -1.2$, $u = -0.4 - 1.2 = -1.6 < 0$, so $h = 0$ and ReLU's slope is 0. The output becomes $y = c = -1.4$ and $\partial L/\partial c = 2(-1.4 - 1) = -4.8$, but $\partial L/\partial v = h \times (-4.8) = 0$ and every gradient behind the ReLU, those of $b$, $w_1$ and $w_2$, is 0. Gradient descent can still move $c$, but the hidden unit is dead for this input. If $u$ were negative for every training example, the unit would never learn again.

Those zero gradients are one of several ways a deep network can fail to train even when its backpropagation is correct. The next chapter, [training deep networks](/training-deep-networks), takes the hand-built training loop of this chapter and adds what makes it work at depth: careful initialisation, normalisation, dropout and the standard PyTorch loop.
