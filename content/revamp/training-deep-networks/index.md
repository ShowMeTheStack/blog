---
title: "Training Deep Networks: Initialisation, Normalisation, Dropout and the Training Loop"
slug: "training-deep-networks"
date: "2026-12-14"
updated: "2026-12-14"
description: "A deep network can have correct backpropagation and still refuse to learn. This chapter derives how to scale the first weights, normalises activations with batch and layer norm, regularises with weight decay, dropout and early stopping, and assembles the standard training loop in NumPy and PyTorch."
tags: [machine-learning, deep-learning, neural-networks, initialisation, batch-normalisation, dropout, weight-decay, adamw, early-stopping, pytorch]
series: "Machine Learning with Python"
series_order: 25
teaches: [weight-initialization, vanishing-exploding-activations, symmetry-breaking, batch-normalization, layer-normalization, inverted-dropout, weight-decay-l2, adamw, early-stopping, data-augmentation-idea, training-loop-structure, pytorch-dataset-dataloader, overfitting-diagnosis-deep, pytorch-nn-module, pytorch-training-loop, gradient-clipping, train-vs-eval-mode]
mentions: [backpropagation-chain-rule, activation-functions, softmax-cross-entropy-gradient, gradient-checking, gradient-descent-batch-sgd-minibatch, adam, ridge-regression, early-stopping-as-regularization, learning-curves, overfitting-underfitting, train-validation-test-split, vanishing-exploding-gradients, data-augmentation, transformer-block, pytorch-tensors-autograd]
prerequisites: [neural-nets-the-talk-of-the-town, gradient-descent-and-optimizers, bias-variance-and-regularization]
merged_from: []
---

The [previous chapter](/neural-nets-the-talk-of-the-town) trained a network with one hidden layer, and once its gradients were correct it learned. Stack ten layers instead of one and the same code often stops learning, although every gradient is still computed correctly. The signal can shrink to nothing or blow up on its way through the layers, the network can memorise its training set, and the measured loss can depend on which examples happen to share a batch. This chapter takes these problems in turn. It derives how large the first weights should be, normalises the activations inside the network, regularises with weight decay, dropout and early stopping, and then puts everything into the training loop that almost every deep-learning program follows, first in NumPy and then in PyTorch.

**Prerequisites:** backpropagation and the NumPy network from [the neural-network chapter](/neural-nets-the-talk-of-the-town), mini-batch gradient descent and [Adam](/gradient-descent-and-optimizers#adaptive) from [gradient descent and its descendants](/gradient-descent-and-optimizers#sgd), and the [L2 penalty](/bias-variance-and-regularization#ridge) and overfitting from [overfitting and regularisation](/bias-variance-and-regularization#overfitting).

## Initialisation: how large the first weights should be {#init}

Before training, every weight is a random number. That number cannot be the same for every weight. If all the weights into and out of a hidden layer start equal (all zero, for example), every unit in the layer computes the same output, receives the same gradient and takes the same step, so after any number of steps the units are still copies of one another and the layer behaves like a single unit. Random starting values break this **symmetry**. The biases may start at zero, because the random weights already make the units differ.

How large should the random values be? Each layer multiplies the signal by a weight matrix, and a deep network does this many times in a row. If each layer shrinks the spread of its outputs by a factor of 0.4, six layers shrink it by $0.4^6 \approx 0.004$; if each layer multiplies it by 8, the numbers explode, or, with tanh, every unit saturates at ±1 where its slope is nearly 0. Either way the gradients that come back through the same layers vanish or explode too, and the first layers barely learn.

**The variance of one layer.** Take one unit with $n$ inputs, $z = \sum_{i=1}^{n} w_i x_i$. Assume the weights are independent of the inputs and of each other, and have mean 0. Then each term has mean 0 and the variances add:

$$
\begin{aligned}
\operatorname{Var}(w_i x_i) &= \operatorname{Var}(w)\,\mathrm{E}[x^2],\\
\operatorname{Var}(z) &= n \operatorname{Var}(w)\,\mathrm{E}[x^2].
\end{aligned}
$$

Here $\mathrm{E}[x^2]$, the mean of the squared input, is called the second moment of $x$; the first line holds because $w$ has mean 0 and is independent of $x$, so $\operatorname{Var}(wx) = \mathrm{E}[w^2x^2] = \mathrm{E}[w^2]\,\mathrm{E}[x^2]$. When the inputs have mean 0 as well, $\mathrm{E}[x^2] = \operatorname{Var}(x)$ and the rule reads $\operatorname{Var}(z) = n\operatorname{Var}(w)\operatorname{Var}(x)$. The factor $n\operatorname{Var}(w)$ is what one layer does to the variance.

With 64 inputs and weights of standard deviation 0.05, $\operatorname{Var}(w) = 0.0025$ and $n\operatorname{Var}(w) = 0.16$, so the variance falls to 0.16 of its size and the standard deviation to $\sqrt{0.16} = 0.4$. That is the 0.4 above. With weights of standard deviation 1 the factor is 64 and the standard deviation grows eightfold.

**Xavier and He.** To keep the variance going forward, choose $\operatorname{Var}(w) = 1/n_{\text{in}}$. Backpropagation sends the gradient through the transposed matrix, where the same argument counts the $n_{\text{out}}$ units the gradient comes from, so keeping the gradient's variance needs $\operatorname{Var}(w) = 1/n_{\text{out}}$. Glorot and Bengio (2010) proposed the compromise known as **Xavier** or Glorot initialisation:

$$
\operatorname{Var}(w) = \frac{2}{n_{\text{in}} + n_{\text{out}}}.
$$

It assumes an activation that behaves like the identity near 0, which tanh does. ReLU sets every negative input to 0, so for a symmetric $z$ with mean 0 it keeps half of the second moment: $\mathrm{E}[\max(0,z)^2] = \tfrac{1}{2}\operatorname{Var}(z)$. To make up for the lost half, He and colleagues (2015) doubled the variance, giving **He** or Kaiming initialisation:

$$
\operatorname{Var}(w) = \frac{2}{n_{\text{in}}}.
$$

For a layer of 64 units feeding 64, Xavier gives a standard deviation of $\sqrt{2/128} = 0.125$ and He gives $\sqrt{2/64} = 0.177$.

The program below checks the one-layer rule on a batch of 128 random inputs, then sends the batch through six layers of 64 units with each of the four choices of weights, once with tanh and once with ReLU, and prints the standard deviation of the activations after every layer.

```python title="init.py"
import numpy as np

rng = np.random.default_rng(0)
n, depth = 64, 6                                   # 6 layers of 64 units
x = rng.standard_normal((128, n))                  # a batch of 128 inputs, sd about 1

W = rng.normal(0, 0.05, (n, n))                    # one layer, weights with sd 0.05
print(f"one layer: Var(z) = {np.var(x @ W):.4f}, n Var(w) Var(x) = {n * 0.05**2 * np.var(x):.4f}")

relu = lambda z: np.maximum(z, 0)
schemes = {"sd 0.05": 0.05, "sd 1": 1.0, "Xavier": np.sqrt(2 / (n + n)), "He": np.sqrt(2 / n)}
for name, f in (("tanh", np.tanh), ("ReLU", relu)):
    print(f"{name}: sd of the activations, layers 1 to {depth}")
    for label, sd in schemes.items():
        h, sds = x, []
        for _ in range(depth):
            h = f(h @ rng.normal(0, sd, (n, n)))
            sds.append(h.std())
        print(f"  {label:8}" + "".join(f"{s:9.3g}" for s in sds))
```

```text output-of="init.py"
one layer: Var(z) = 0.1580, n Var(w) Var(x) = 0.1603
tanh: sd of the activations, layers 1 to 6
  sd 0.05      0.35    0.136   0.0551   0.0219  0.00872  0.00362
  sd 1        0.951    0.949    0.945    0.948    0.946    0.944
  Xavier      0.622    0.486    0.403     0.35    0.304    0.285
  He          0.724    0.628    0.589    0.578    0.554    0.556
ReLU: sd of the activations, layers 1 to 6
  sd 0.05     0.239   0.0716   0.0207  0.00539  0.00147 0.000368
  sd 1         4.65     27.1      151      900 5.06e+03 2.45e+04
  Xavier      0.606    0.417    0.276    0.192    0.131   0.0888
  He          0.829    0.843    0.869     0.91      1.1      1.3
```

The measured variance after one layer, 0.1580, is close to the predicted 0.1603; the two differ because one matrix of 4096 random weights does not have exactly the variance it was drawn with. With weights of standard deviation 0.05 the spread falls by about 0.4 per layer, as derived. With standard deviation 1, tanh pins almost every unit near ±1, which is why the spread sits at 0.95: the units are saturated, and their slopes $1 - h^2$ are close to 0. ReLU has no ceiling, so the same weights make the spread explode to $2.45 \times 10^{4}$. Xavier suits tanh well; its spread still drifts down slowly because tanh's slope is below 1 away from 0. With ReLU, Xavier loses half of the variance at every layer and the spread falls by about $\sqrt{1/2} \approx 0.71$ per layer, while He keeps it roughly level. He's spread wanders between 0.83 and 1.3 because each layer multiplies it by a random factor near 1; only its expected size is constant.

![A plot with the layer number 1 to 6 across and the standard deviation of the activations up the side on a logarithmic scale from 0.001 to 1. Four lines: weights with standard deviation 1 stay flat near 0.95; He falls gently to 0.58; Xavier falls to 0.32; weights with standard deviation 0.05 fall steeply to 0.004 at layer 6.](figures/init-spread.svg)

*Figure 1. Spread of the activations through six tanh layers of 64 units in Nooral's run of the same experiment.*

Nooral runs this experiment in the browser (it sends nothing anywhere) with its own random numbers. Its last-layer spreads for tanh are 0.004, 0.95, 0.32 and 0.58, close to the program's, and it also measures the gradient coming back to the first layer: $1.1 \times 10^{-4}$ for the small weights, so the first layer would hardly learn, 19 for standard deviation 1, where the gradient grows on its way back, and 0.22 and 0.46 for Xavier and He.

<NooralReplay topic="p09-init" input="verify/nooral/init-tanh.json" label="Replay the four initialisations in Nooral" />

> [!DEEPER] Going deeper
> - **Uniform versions.** A uniform distribution on $[-a, a]$ has variance $a^2/3$, so Xavier with uniform weights uses $a = \sqrt{6/(n_{\text{in}} + n_{\text{out}})}$ and He uses $a = \sqrt{6/n_{\text{in}}}$.
> - **PyTorch's default is neither.** `nn.Linear` draws its weights uniformly from $[-1/\sqrt{n_{\text{in}}}, 1/\sqrt{n_{\text{in}}}]$, a variance of $1/(3n_{\text{in}})$, a third of the $1/n_{\text{in}}$ rule. Batch normalisation hides the difference in many models; in a deep plain ReLU stack, set He initialisation explicitly with `nn.init.kaiming_normal_`, as the PyTorch program at the end of this chapter does.
> - **Convolutions** count fan-in as kernel height × kernel width × input channels, the $k \cdot k \cdot C_{in}$ of a convolution's [parameter count](/cnns-the-eyes-of-ml#channels), which is how the same rules carry over to [convolutional networks](/cnns-the-eyes-of-ml).
> - **Activation, then initialisation.** He initialisation was derived for ReLU, Xavier for tanh and the identity. Many libraries express both through a gain: the standard deviation is gain × $\sqrt{1/n_{\text{in}}}$ (or the Xavier fan average), with gain $\sqrt{2}$ for ReLU and $5/3$ for tanh in PyTorch.

> [!NOORAL] Practice in Nooral
> - [Initialisation: why the first weights matter](nooral:lesson/ne-init) runs the six-layer stack with every scheme and both activations.
> - [The Xavier standard deviation](nooral:exercise/ne-x-xavier-std) asks for the standard deviation of a layer of given size and checks it.
> - [All weights zero](nooral:exercise/ne-x-zero-init) asks what training does to a layer that starts symmetric.

<Quiz id="q1" />

<Quiz id="q2" />

## Batch normalisation and layer normalisation {#normalisation}

Good initialisation gives the layers a healthy start, but training moves the weights, and the spread of each layer's inputs moves with them. **Normalisation** layers reset the scale inside the network, at every step. The two common ones differ only in which numbers they average over.

Take a batch of 4 examples with 3 features each, as it might arrive at a layer. Feature $f_1$ runs from 47 to 70, feature $f_2$ from 0.6 to 2.2:

$$
X = \begin{pmatrix} 52 & 0.8 & -3\\ 61 & 1.4 & 2\\ 47 & 0.6 & 5\\ 70 & 2.2 & -1 \end{pmatrix}.
$$

**Batch normalisation** (Ioffe and Szegedy, 2015) works on each feature, a column, over the examples of the batch. Feature $f_1$ has mean $\mu = 57.5$ and standard deviation $\sigma = 8.789$. Each value has the column mean subtracted and is divided by the column's standard deviation, with a small $\epsilon$ (typically $10^{-5}$) added to the variance so that a constant column cannot cause a division by zero. Then a learned scale $\gamma$ and shift $\beta$ are applied:

$$
\begin{aligned}
\hat{x}_{ij} &= \frac{x_{ij} - \mu_j}{\sqrt{\sigma_j^2 + \epsilon}},\\
y_{ij} &= \gamma_j\,\hat{x}_{ij} + \beta_j.
\end{aligned}
$$

For the first example, $(52 - 57.5)/8.789 = -0.626$. After this step every column has mean $\beta_j$ and standard deviation $\gamma_j$, whatever its scale was. The learned $\gamma$ and $\beta$ let the network choose another scale where that helps; with $\gamma_j = \sigma_j$ and $\beta_j = \mu_j$ the layer would undo the normalisation entirely. Because $\beta$ already adds a shift, the linear layer before a batch norm needs no bias of its own.

**Layer normalisation** (Ba, Kiros and Hinton, 2016) works on each example, a row, over its own features. The first example, $(52, 0.8, -3)$, has mean 16.6 and standard deviation 25.08 and becomes $(1.412, -0.63, -0.782)$. On this batch it looks odd, because the three features have such different scales; inside a network it is applied to the outputs of one layer, whose units are on comparable scales.

![The 4 by 3 batch drawn twice. Left, batch norm: one column, feature f1 with values 52, 61, 47 and 70, is outlined, with its mean 57.5 and standard deviation 8.789 written below it. Right, layer norm: one row, example x1 with values 52, 0.8 and −3, is outlined, with its mean 16.6 and standard deviation 25.08 written beside it.](figures/bn-ln.svg)

*Figure 2. Batch norm averages down a column, over the examples; layer norm averages along a row, over one example's features.*

The difference matters as soon as the batch changes. The program below normalises the batch both ways, then replaces only the last example with $(55, 3.9, 0)$ and normalises again.

```python title="norm.py"
import numpy as np

X = np.array([[52, 0.8, -3], [61, 1.4, 2], [47, 0.6, 5], [70, 2.2, -1]])
eps = 1e-5

def batch_norm(X, gamma=1.0, beta=0.0):            # per feature (column), over the batch
    mu, var = X.mean(axis=0), X.var(axis=0)
    return gamma * (X - mu) / np.sqrt(var + eps) + beta, mu

def layer_norm(X):                                 # per example (row), over its features
    mu, var = X.mean(axis=1, keepdims=True), X.var(axis=1, keepdims=True)
    return (X - mu) / np.sqrt(var + eps)

Y, mu = batch_norm(X)
print("feature means:", mu, " sds:", X.std(axis=0).round(3))
print("batch norm of x1:", Y[0].round(3), " column sds after:", Y.std(axis=0).round(3))
print("layer norm of x1:", layer_norm(X)[0].round(3))
X2 = np.vstack([X[:3], [55, 3.9, 0]])              # replace only the last example
print("after the swap:  BN of x1", batch_norm(X2)[0][0].round(3), " LN of x1", layer_norm(X2)[0].round(3))

run_mu = np.zeros(3)                               # running mean, starts at 0
for k in range(1, 51):
    run_mu = 0.9 * run_mu + 0.1 * mu               # momentum 0.1
    if k in (1, 10, 50):
        print(f"running mean of f1 after {k:2} batches: {run_mu[0]:.2f}")
```

```text output-of="norm.py"
feature means: [57.5   1.25  0.75]  sds: [8.789 0.622 3.031]
batch norm of x1: [-0.626 -0.723 -1.237]  column sds after: [1. 1. 1.]
layer norm of x1: [ 1.412 -0.63  -0.782]
after the swap:  BN of x1 [-0.345 -0.664 -1.372]  LN of x1 [ 1.412 -0.63  -0.782]
running mean of f1 after  1 batches: 5.75
running mean of f1 after 10 batches: 37.45
running mean of f1 after 50 batches: 57.20
```

The first example did not change, yet its batch-norm output moved from $(-0.626, -0.723, -1.237)$ to $(-0.345, -0.664, -1.372)$, because the column statistics moved. Its layer-norm output stayed the same. During training this dependence on the batch is harmless, and the noise it adds even regularises a little. At prediction time it is unacceptable: the prediction for one image must not depend on which other images were sent with it, and a single example has no batch statistics at all.

**Training mode and evaluation mode.** Batch norm therefore keeps a **running mean** and **running variance** of each feature, updated at every training step with a momentum of 0.1:

$$
\mu_{\text{run}} \leftarrow 0.9\,\mu_{\text{run}} + 0.1\,\mu_{\text{batch}}.
$$

In evaluation mode it normalises with these stored values and the output of each example depends only on that example. The running mean starts at 0, so after one batch with mean 57.5 it is only $0.1 \times 57.5 = 5.75$, after 10 such batches $(1 - 0.9^{10}) \times 57.5 = 37.45$, and only after about 50 does it reach the batch mean. A model evaluated after very few training steps, or trained on data whose statistics drift, therefore behaves differently in the two modes. Layer norm has no running statistics and computes the same thing in both modes, which is one reason [transformers](/attention-and-transformers#block) and recurrent networks use it: it works with a batch of one and with sequences of any length.

**Why normalisation helps.** In Nooral's experiment 10 tanh layers of 32 units start with weights that are too small (standard deviation 0.06). Without normalisation the spread of the activations falls from 0.30 after the first layer to $2.2 \times 10^{-5}$ after the last. With batch norm before each tanh it is reset at every layer and ends at 0.64. The network can then use larger learning rates, depends much less on its initial weights, and trains in fewer steps. Why exactly this works is still discussed. The original paper explained it as a reduction of the shift in each layer's input distribution during training; Santurkar and colleagues (2018) found that batch norm helps even when that shift is not reduced, and a smoother loss surface is the more common explanation today.

<NooralReplay topic="p09-norm" input="verify/nooral/norm-scales.json" label="Replay batch and layer norm in Nooral" />

> [!DEEPER] Going deeper
> - **The backward pass.** Every $\hat{x}_i$ depends on every $x_j$ of the batch through $\mu$ and $\sigma$. For one feature over a batch of $N$, with upstream gradients $g_i = \partial L/\partial y_i$ and $s = \sqrt{\sigma^2 + \epsilon}$, the chain rule gives $\partial L/\partial \gamma = \sum_i g_i \hat{x}_i$, $\partial L/\partial \beta = \sum_i g_i$ and
>
>   $$
>   \begin{aligned}
>   \frac{\partial L}{\partial x_i} &= \frac{\gamma}{Ns}\Big(N g_i - \sum_j g_j\\
>   &\qquad - \hat{x}_i \sum_j g_j \hat{x}_j\Big).
>   \end{aligned}
>   $$
>
>   These gradients sum to 0 over the batch, because a shift of every input by the same amount changes nothing after normalisation. The program below checks the formula against central differences.
> - **Biased and unbiased variance.** Training mode divides by $N$. PyTorch's running variance is updated with the unbiased estimate, which divides by $N - 1$: for $f_1$ the squared deviations sum to 309, so the batch uses $309/4 = 77.25$, while the running variance, which starts at 1, becomes $0.9 \times 1 + 0.1 \times 309/3 = 11.2$ after one step.
> - **Small batches.** With 2 or 4 examples per batch the batch statistics are noisy and batch norm hurts. Group normalisation and layer normalisation avoid the batch dimension; RMSNorm, used in many recent language models, drops the mean and divides by the root mean square only.
> - **Where to put it.** The original paper normalises the linear layer's output before the activation; many networks normalise after it. Both train well; what matters is to use it consistently.

<details><summary>Full program: the batch-norm gradient</summary>

```python title="bn_backward.py"
import numpy as np

rng = np.random.default_rng(0)
x, g = rng.normal(5, 2, 8), rng.normal(0, 1, 8)    # one feature over a batch of 8; upstream dL/dy
gamma, beta, eps = 1.5, 0.2, 1e-5

def bn(x):
    return gamma * (x - x.mean()) / np.sqrt(x.var() + eps) + beta

def loss(x):                                       # any L with dL/dy = g
    return g @ bn(x)

N, s = len(x), np.sqrt(x.var() + eps)
xhat = (x - x.mean()) / s
dx = gamma / (N * s) * (N * g - g.sum() - xhat * (g @ xhat))   # the formula
h = 1e-6
num = np.array([(loss(x + h * e) - loss(x - h * e)) / (2 * h) for e in np.eye(N)])
print(f"largest difference from central differences: {np.abs(dx - num).max():.1e}")
print(f"sum of dL/dx over the batch is zero: {bool(np.isclose(dx.sum(), 0))}")
print(f"dL/dgamma = {g @ xhat:.4f}, dL/dbeta = {g.sum():.4f}")
```

```text output-of="bn_backward.py"
largest difference from central differences: 1.6e-09
sum of dL/dx over the batch is zero: True
dL/dgamma = 1.8357, dL/dbeta = -7.0731
```

</details>

> [!NOORAL] Practice in Nooral
> - [Batch normalisation and layer normalisation](nooral:lesson/ne-norm) walks through the same batch column by column and row by row.
> - [Batch norm by hand](nooral:exercise/ne-x-bn) asks for the normalised value of one entry and checks it.
> - [Which normalisation?](nooral:exercise/ne-x-norm-choice) gives situations, such as a batch of one, and asks which layer fits.

<Quiz id="q3" />

<Quiz id="q4" />

## Overfitting, weight decay and AdamW {#weight-decay}

A deep network has enough parameters to memorise its training set. The sign is in the two loss curves, measured on the training set and on a held-out validation set after every epoch. They are read like the [learning curves](/bias-variance-and-regularization#curves) of classical models, with epochs in place of training rows. Both falling together means the network is still learning things that generalise. Both high and flat means it is **underfitting**: it is too small, trained too briefly, or held back by a learning rate that is too low or too high. Training loss still falling while the validation loss stops falling and starts to rise means it is **overfitting**: it now learns details of the training examples that do not carry over. The PyTorch program later in this chapter shows the pattern: by its last epoch the training loss is 0.0069 and the validation loss 0.0887, more than ten times larger.

The remedies either give the network more data, real or synthetic, or restrict what it can do with the data it has. **Data augmentation** creates new training examples by changes that keep the label: a digit shifted by one pixel or slightly rotated is still the same digit, and a photograph flipped left to right still shows a cat. It is applied only to training data, freshly at every epoch, and it is the main regulariser for images ([the CNN chapter](/cnns-the-eyes-of-ml#augmentation) uses it). The rest of this chapter covers the restrictions.

**Weight decay as an L2 penalty.** The L2 penalty of [ridge regression](/bias-variance-and-regularization#ridge) works for networks too. Add $\tfrac{\lambda}{2}\lVert\mathbf{w}\rVert^2$ to the loss; its gradient is $\lambda\mathbf{w}$, and a gradient step becomes

$$
\begin{aligned}
\mathbf{w} &\leftarrow \mathbf{w} - \eta(\nabla L + \lambda\mathbf{w})\\
&= (1 - \eta\lambda)\,\mathbf{w} - \eta\nabla L.
\end{aligned}
$$

Before every step each weight shrinks by the factor $1 - \eta\lambda$, which is why the penalty is called **weight decay**. With $\eta = 0.1$ and $\lambda = 0.001$, as in the NumPy program below, the factor is 0.9999 per step. Weights that the loss gradient does not hold in place decay towards 0, which favours small weights and smoother functions. The biases and the $\gamma$ and $\beta$ of normalisation layers are usually left out of the decay, since shrinking them does not make the function simpler.

**Adam with L2 is not weight decay.** For plain gradient descent the two descriptions above are the same algorithm. For Adam they are not, because Adam divides each component of the gradient by a running estimate of its root mean square before taking the step. If the penalty is added to the gradient, it is divided as well. [The optimiser chapter](/gradient-descent-and-optimizers#adamw) showed the effect on a weight with no loss gradient; here is a second example. Take a weight $w = 2$ with loss gradient $g = 0.5$, $\lambda = 0.01$ and $\eta = 0.1$, and look at Adam's first step, where the [bias-corrected averages](/gradient-descent-and-optimizers#adaptive) are $\hat{m} = g$ and $\hat{v} = g^2$, so the step is $\eta\,g/|g|$ (ignoring Adam's tiny $\epsilon$). With L2 the gradient Adam sees is $g + \lambda w = 0.5 + 0.01 \times 2 = 0.52$; AdamW keeps $g = 0.5$ and subtracts $\eta\lambda w = 0.002$ separately:

$$
\begin{aligned}
\text{Adam + L2: } &0.1 \times \frac{0.52}{0.52} = 0.1,\\
\text{no penalty: } &0.1 \times \frac{0.5}{0.5} = 0.1,\\
\text{AdamW: } &0.1 + 0.1 \times 0.01 \times 2 = 0.102.
\end{aligned}
$$

Here the penalty inside the gradient changes nothing: Adam's first step is $\eta$ times the sign of each gradient component, so the penalty can at most flip that sign, when $\lambda w$ outweighs $g$. In later steps the penalty survives only in proportion to the weight's gradient history: weights with large gradients are barely decayed and weights with small gradients are decayed strongly, which is not what the penalty was meant to do. **AdamW** (Loshchilov and Hutter, 2019) decouples the two: it takes the Adam step on the loss gradient alone and shrinks the weight by $\eta\lambda\mathbf{w}$ separately. That is the 0.102. In PyTorch, `torch.optim.Adam(..., weight_decay=λ)` is the L2 version, and `torch.optim.AdamW`, whose default `weight_decay` is 0.01, is the decoupled one used to train most large models today.

> [!NOORAL] Practice in Nooral
> - [Overfitting: memorising the training set](nooral:lesson/ne-overfit) trains a network too large for its data and reads the two curves.
> - [Reading a gap](nooral:exercise/ne-x-gap-choice) gives a pair of curves and asks for the diagnosis.
> - [Weight decay: keeping the weights small](nooral:topic/p09-weight-decay) shows the decision boundary as λ grows.

<Quiz id="q5" />

## Dropout {#dropout}

**Dropout** (Srivastava and colleagues, 2014) switches off each hidden unit with probability $p$ at every training step, a fresh random choice each time. A unit cannot rely on one particular partner being present, so the network learns features that work in many combinations. Each step trains a different thinned network; a layer of 128 units has $2^{128}$ ways to be thinned, and the full network at test time approximates an average of all of them.

Switching units off lowers the layer's total output. **Inverted dropout**, the form every current library uses, makes up for it during training by multiplying each surviving output by $1/(1 - p)$. With a mask entry $m$ that is 0 with probability $p$ and 1 otherwise, the expected output equals the unit's output $h$:

$$
\begin{aligned}
\mathrm{E}\Big[\frac{m\,h}{1-p}\Big] &= \frac{(1-p)\,h}{1-p} = h.
\end{aligned}
$$

With $p = 0.5$ and $h = 3$ the unit outputs 0 or 6 with equal probability, on average 3. With $p = 0.2$, as in this chapter's programs, the survivors are multiplied by 1.25. At test time dropout is switched off and the layer is the identity, with no scaling, because the training-time scaling already made each output's expected value match. The original paper scaled differently: it left the survivors alone during training and multiplied the weights by $1 - p$ at test time, which gives the same expected values.

In the backward pass the same mask multiplies the gradient, so a unit that was switched off receives no gradient in that step. The NumPy program in the [training-loop section](#loop) checks this gradient against central differences with a fixed mask, and the two agree to $4.3 \times 10^{-11}$.

![A network with 2 inputs, two hidden layers of 5 units and 2 outputs, drawn twice. Left, a training step with p = 0.5: some hidden units are crossed out and their connections removed, and the surviving units are marked ×2. Right, test time: every unit is present and nothing is scaled.](figures/dropout.svg)

*Figure 3. Inverted dropout. During training a random set of hidden units is switched off and the survivors are scaled by 1/(1 − p); at test time the full network runs unchanged.*

Nooral draws the masks of three training steps for $p = 0.5$ and then trains the same small network with and without dropout, so the smoother boundary can be seen directly. Trained for 500 steps on 30 points with hidden layers of 32 and 32, the network without dropout drives its training loss to $1.9 \times 10^{-4}$ but has a loss of 1.409 on fresh points and gets 82.5% of them right; with dropout the training loss stays at 0.14, the fresh loss falls to 0.880, and 88.5% are right.

<NooralReplay topic="p09-dropout" input="verify/nooral/dropout-half.json" label="Replay dropout in Nooral" />

> [!DEEPER] Going deeper
> - **The rate means "drop".** In PyTorch's `nn.Dropout(p)` and Keras's `Dropout(rate)` the argument is the probability of switching a unit off. Old TensorFlow code passed `keep_prob`, the probability of keeping it, so a value of 0.8 there means $p = 0.2$ here.
> - **The variance.** Inverted dropout keeps the mean but adds variance: the output's variance is $h^2 p/(1-p)$, which is 9 for $h = 3$ and $p = 0.5$. When dropout feeds a batch-norm layer, directly or through a linear layer, the running variance collected in training does not match the test-time inputs. The usual remedies are to put dropout only after the last batch-norm layer, near the output, or to keep its rate small. The PyTorch network at the end of this chapter has dropout in front of its second batch norm; with $p = 0.2$ the mismatch is small.
> - **Forgetting evaluation mode** leaves dropout active at prediction time, and predictions then change from call to call. The fix is `model.eval()`, which is also what switches batch norm to its running statistics.

> [!NOORAL] Practice in Nooral
> - [The survivors' factor](nooral:exercise/ne-x-dropout-scale) asks for the scaling factor of a given rate.
> - [Dropout at test time](nooral:exercise/ne-x-dropout-test) asks what the layer does once training is over.

<Quiz id="q6" />

## Early stopping and gradient clipping {#early-stopping}

**Early stopping** uses the validation curve directly. After every epoch (or every few hundred steps) the training loop measures the validation loss. Whenever it is the lowest so far, the loop saves a copy of the weights. If it has not improved for a fixed number of checks, called the **patience**, training stops and the saved weights are restored. The patience keeps one noisy check from ending training too early, and restoring the best weights undoes the epochs spent waiting.

Nooral's example checks the loss on 400 held-out points every 10 steps of a network that overfits, with patience 5. The held-out loss starts at 1.011 and then reads:

| check | step | held-out loss |
|---|---|---|
| 1 | 10 | 0.351 |
| 2 | 20 | 0.354 |
| 3 | 30 | 0.373 |
| 4 | 40 | 0.430 |
| 5 | 50 | 0.509 |
| 6 | 60 | 0.612 |

Check 1 sets the best value, 0.351, and saves the weights of step 10. Checks 2 to 6 are all worse, so after check 6 five checks in a row have passed without improvement and training stops at step 60 instead of running to step 500. The weights kept are those of step 10.

<NooralReplay topic="p09-early-stop" input="verify/nooral/early-stop.json" label="Replay early stopping in Nooral" />

Early stopping is a regulariser as well as a saving of time: it limits how far the weights can travel from their small initial values, and for a linear model trained by gradient descent its effect is close to that of an L2 penalty, as the [regularisation chapter](/bias-variance-and-regularization#search) shows. The number of epochs then becomes something the validation set chooses, which also means the validation set is no longer an unbiased estimate of the final error. The test set, used once at the end, is.

**Gradient clipping** protects against the opposite failure, a gradient so large that one step throws the weights far away. This happens with poor initialisation (Nooral's gradient of 19 above), at sharp cliffs in the loss surface, and above all in [recurrent networks](/rnns-neural-nets-in-time#vanishing), where the same weights multiply the gradient at every time step. **Clipping by norm** rescales the whole gradient when its length exceeds a threshold $\tau$:

$$
\mathbf{g} \leftarrow \mathbf{g}\cdot\min\Big(1, \frac{\tau}{\lVert\mathbf{g}\rVert}\Big).
$$

The gradient $(3, 4)$ has length 5; clipped to length 1 it becomes $(0.6, 0.8)$, the same direction with a shorter step. Clipping each component to $[-1, 1]$ instead gives $(1, 1)$, which points somewhere else. In PyTorch, `nn.utils.clip_grad_norm_` computes one norm over all parameters together and sits between `loss.backward()` and `optimizer.step()`.

> [!NOORAL] Practice in Nooral
> - [Weight decay and early stopping](nooral:lesson/ne-decay-early) compares the two regularisers on the same network.
> - [When early stopping stops](nooral:exercise/ne-x-early) gives a table of held-out losses and asks at which check training stops.

<Quiz id="q7" />

## The training loop in NumPy {#loop}

Every piece is now in place, and almost every deep-learning program arranges them the same way.

1. Split the data once into training, validation and test sets; [the evaluation chapter](/model-evaluation-and-validation#holdout) explains why three sets are needed.
2. For each **epoch**, shuffle the training set and cut it into mini-batches.
3. For each mini-batch, in training mode: forward pass, loss, backward pass, optional clipping, one optimiser step.
4. After the epoch, in evaluation mode and without gradients: the validation loss, and the early-stopping bookkeeping.
5. After training: restore the best weights and measure the test set once.

![A flow diagram. The data is split into training, validation and test sets. An outer loop over epochs shuffles the training set; an inner loop over mini-batches runs forward pass, loss, backward pass, clip and step in training mode. After each epoch the validation loss is computed in evaluation mode and either the weights are saved or a patience counter grows; when patience runs out the loop exits, the best weights are restored and the test set is scored once.](figures/loop.svg)

*Figure 4. The standard training loop. The test set is touched only after the loop ends.*

The program below follows these steps on scikit-learn's handwritten digits: 1797 images of 8 × 8 pixels with values 0 to 16, divided by 16 so that they run from 0 to 1. Of them, 360 are held out for the test set, 288 for validation, and 1149 remain for training. The network has one hidden layer of 64 ReLU units with He initialisation, inverted dropout with $p = 0.2$, weight decay on the weights only, mini-batches of 32 and patience 5. The forward and backward passes follow [the previous chapter's](/neural-nets-the-talk-of-the-town#numpy-mlp), with ReLU in place of tanh and the dropout mask added. The heart of the program is the loop:

```python id="loop-core"
best, wait = np.inf, 0
for epoch in range(1, 201):
    order = rng.permutation(len(Xtr))              # shuffle once per epoch
    for start in range(0, len(order), 32):         # mini-batches of 32
        b = order[start:start + 32]
        M = (rng.random((len(b), 64)) >= p_drop) / (1 - p_drop)
        for q, gq in zip(params, gradients(Xtr[b], ytr[b], M)):
            q -= eta * gq
        W1 -= eta * lam * W1                       # weight decay on the weights,
        W2 -= eta * lam * W2                       # not on the biases
    val = loss(forward(Xva)[2], yva)               # eval mode: no dropout
    if epoch % 10 == 0:
        print(f"epoch {epoch:3}  validation loss {val:.4f}")
    if val < best:
        best, best_epoch, saved, wait = val, epoch, [q.copy() for q in params], 0
    else:
        wait += 1
        if wait == patience:
            break
```

Evaluation mode in NumPy is simply a call to `forward` without a mask. The program stops after epoch 48, keeps the weights of epoch 43, whose validation loss is 0.1403, and gets 96.7% of the test digits right.

**Checking a loop before trusting it.** A few cheap tests catch most bugs before a long run. The loss before the first step should match a network that knows nothing: with 10 balanced classes and small initial logits every class gets probability about $1/10$, so the cross-entropy is about $\ln 10 = 2.303$, and a much larger value points to badly scaled weights or inputs. A gradient check on a few examples, as the full program does, tests the backward pass. Training on a single mini-batch for a few hundred steps should drive its loss close to 0; a network that cannot memorise 32 examples has a bug that no regulariser will fix. Finally, a training loss averaged over the batches of an epoch is measured with dropout on and while the weights are still moving, so it can sit above the validation loss early in training without anything being wrong. The PyTorch program below avoids this by measuring the training loss again in evaluation mode after each epoch.

<details><summary>Full program</summary>

```python title="loop.py"
import numpy as np
from sklearn.datasets import load_digits
from sklearn.model_selection import train_test_split

X, y = load_digits(return_X_y=True)
X = X / 16.0                                       # pixel values 0..16 become 0..1
Xtr, Xte, ytr, yte = train_test_split(X, y, test_size=0.2, random_state=0, stratify=y)
Xtr, Xva, ytr, yva = train_test_split(Xtr, ytr, test_size=0.2, random_state=0, stratify=ytr)
rng = np.random.default_rng(0)
W1, b1 = rng.normal(0, np.sqrt(2 / 64), (64, 64)), np.zeros(64)    # He: ReLU layer
W2, b2 = rng.normal(0, np.sqrt(1 / 64), (64, 10)), np.zeros(10)    # output layer
params = [W1, b1, W2, b2]
p_drop, eta, lam, patience = 0.2, 0.1, 1e-3, 5

def forward(X, M=1.0):                             # M: dropout mask, 1.0 in eval mode
    Z1 = X @ W1 + b1
    H = np.maximum(Z1, 0) * M
    S = H @ W2 + b2
    E = np.exp(S - S.max(axis=1, keepdims=True))
    return Z1, H, E / E.sum(axis=1, keepdims=True)

def loss(P, y):
    return -np.log(P[np.arange(len(y)), y]).mean()

def gradients(Xb, yb, M):                          # backprop of the mean cross-entropy
    Z1, H, P = forward(Xb, M)
    D2 = P.copy()
    D2[np.arange(len(yb)), yb] -= 1
    D2 /= len(yb)
    D1 = (D2 @ W2.T) * M * (Z1 > 0)
    return [Xb.T @ D1, D1.sum(axis=0), H.T @ D2, D2.sum(axis=0)]

M = (rng.random((5, 64)) >= p_drop) / (1 - p_drop)   # inverted dropout mask
g = gradients(Xtr[:5], ytr[:5], M)[0][3, 7]
W1[3, 7] += 1e-6; up = loss(forward(Xtr[:5], M)[2], ytr[:5])
W1[3, 7] -= 2e-6; down = loss(forward(Xtr[:5], M)[2], ytr[:5])
W1[3, 7] += 1e-6
print(f"gradient check through dropout: {abs(g - (up - down) / 2e-6):.1e}")

best, wait = np.inf, 0
for epoch in range(1, 201):
    order = rng.permutation(len(Xtr))              # shuffle once per epoch
    for start in range(0, len(order), 32):         # mini-batches of 32
        b = order[start:start + 32]
        M = (rng.random((len(b), 64)) >= p_drop) / (1 - p_drop)
        for q, gq in zip(params, gradients(Xtr[b], ytr[b], M)):
            q -= eta * gq
        W1 -= eta * lam * W1                       # weight decay on the weights,
        W2 -= eta * lam * W2                       # not on the biases
    val = loss(forward(Xva)[2], yva)               # eval mode: no dropout
    if epoch % 10 == 0:
        print(f"epoch {epoch:3}  validation loss {val:.4f}")
    if val < best:
        best, best_epoch, saved, wait = val, epoch, [q.copy() for q in params], 0
    else:
        wait += 1
        if wait == patience:
            break

for q, s in zip(params, saved):
    q[...] = s                                     # restore the best weights
acc = (forward(Xte)[2].argmax(axis=1) == yte).mean()
print(f"stopped after epoch {epoch}, kept epoch {best_epoch} (validation loss {best:.4f})")
print(f"test accuracy {acc:.4f}")
```

```text output-of="loop.py"
gradient check through dropout: 4.3e-11
epoch  10  validation loss 0.2500
epoch  20  validation loss 0.1799
epoch  30  validation loss 0.1621
epoch  40  validation loss 0.1446
stopped after epoch 48, kept epoch 43 (validation loss 0.1403)
test accuracy 0.9667
```

</details>

## The same loop in PyTorch {#pytorch}

PyTorch packages each part of the loop as an object. A **`Dataset`** is anything with a length and an indexed item: `__len__` returns the number of examples and `__getitem__(i)` returns example `i` as a pair of tensors. A **`DataLoader`** wraps a dataset, shuffles the indices every epoch, and stacks the items into mini-batches. A model is a subclass of **`nn.Module`**: its constructor creates the layers, which registers their parameters with the module, and its `forward` method computes the output. Calling `model(x)` runs `forward`; `model.parameters()` hands every registered parameter to the optimiser.

```python id="torch-model"
class Digits(Dataset):                             # a Dataset: a length and an item
    def __init__(self, X, y):
        self.X = torch.tensor(X / 16.0, dtype=torch.float32)
        self.y = torch.tensor(y, dtype=torch.long)
    def __len__(self):
        return len(self.y)
    def __getitem__(self, i):
        return self.X[i], self.y[i]

train, val, test = Digits(Xtr, ytr), Digits(Xva, yva), Digits(Xte, yte)
loader = DataLoader(train, batch_size=32, shuffle=True)

class MLP(nn.Module):
    def __init__(self, d_in=64, hidden=128, d_out=10, p=0.2):
        super().__init__()
        self.net = nn.Sequential(
            nn.Linear(d_in, hidden), nn.BatchNorm1d(hidden), nn.ReLU(), nn.Dropout(p),
            nn.Linear(hidden, hidden), nn.BatchNorm1d(hidden), nn.ReLU(), nn.Dropout(p),
            nn.Linear(hidden, d_out))
        for m in self.net:
            if isinstance(m, nn.Linear):
                nn.init.kaiming_normal_(m.weight, nonlinearity="relu")   # He
                nn.init.zeros_(m.bias)
    def forward(self, x):
        return self.net(x)                         # logits; the loss applies softmax
```

The network has two hidden layers of 128 units, each followed by batch norm, ReLU and dropout with $p = 0.2$, and returns raw scores, the logits: `nn.CrossEntropyLoss` applies the log-softmax itself, which is cheaper and numerically safer than a separate softmax layer. The linear layers in front of the batch norms keep their default biases for brevity; batch norm's $\beta$ makes them redundant, and `bias=False` would remove them. The loop uses AdamW with learning rate $10^{-3}$ and weight decay 0.01, clips the gradient norm at 1, and stops with patience 5:

```python id="torch-loop"
model = MLP()
opt = torch.optim.AdamW(model.parameters(), lr=1e-3, weight_decay=1e-2)
loss_fn = nn.CrossEntropyLoss()
best, wait, patience = float("inf"), 0, 5
for epoch in range(1, 101):
    model.train()                                  # dropout on, batch statistics
    for xb, yb in loader:
        opt.zero_grad()                            # otherwise gradients add up
        loss = loss_fn(model(xb), yb)
        loss.backward()
        nn.utils.clip_grad_norm_(model.parameters(), max_norm=1.0)
        opt.step()
    model.eval()                                   # dropout off, running statistics
    with torch.no_grad():
        tr, v = loss_fn(model(train.X), train.y).item(), loss_fn(model(val.X), val.y).item()
    print(f"epoch {epoch:2}  train {tr:.4f}  validation {v:.4f}")
    if v < best:
        best, best_epoch, wait = v, epoch, 0
        best_state = copy.deepcopy(model.state_dict())
    else:
        wait += 1
        if wait == patience:
            break
```

```text output-of="torch_loop.py"
epoch  1  train 0.6719  validation 0.7116
epoch  2  train 0.2824  validation 0.3277
epoch  3  train 0.1741  validation 0.2270
epoch  4  train 0.1170  validation 0.1720
epoch  5  train 0.0845  validation 0.1414
epoch  6  train 0.0653  validation 0.1250
epoch  7  train 0.0503  validation 0.1139
epoch  8  train 0.0398  validation 0.1003
epoch  9  train 0.0320  validation 0.1014
epoch 10  train 0.0272  validation 0.0977
epoch 11  train 0.0225  validation 0.0977
epoch 12  train 0.0195  validation 0.0994
epoch 13  train 0.0160  validation 0.0947
epoch 14  train 0.0136  validation 0.0863
epoch 15  train 0.0108  validation 0.0903
epoch 16  train 0.0093  validation 0.0888
epoch 17  train 0.0083  validation 0.0874
epoch 18  train 0.0073  validation 0.0921
epoch 19  train 0.0069  validation 0.0887
stopped after epoch 19, kept epoch 14; test accuracy 0.9750
BatchNorm1d, x1: [-0.626, -0.723, -1.237]  running mean and variance of f1: 5.75 11.2
```

The training loss keeps falling while the validation loss levels off after about ten epochs, and the best value, 0.0863 at epoch 14, is not beaten in the next 5 epochs. The restored model classifies 97.5% of the test digits correctly. The last line of output comes from a separate check at the end of the program: PyTorch's `nn.BatchNorm1d` applied to the 4 × 3 batch of the [normalisation section](#normalisation) gives the same $-0.626, -0.723, -1.237$ as the NumPy code, and its running mean after one batch is the 5.75 computed there.

Four lines of the loop are easy to get wrong.

- `opt.zero_grad()`: `backward()` adds into each parameter's `.grad`, so without it every step would use the sum of all gradients so far.
- `model.train()` and `model.eval()`: they switch dropout and batch norm between their two behaviours. They do not turn off gradient tracking.
- `torch.no_grad()`: it turns off gradient tracking during evaluation, which saves memory and time.
- `copy.deepcopy(model.state_dict())`: `state_dict()` returns references to the live tensors, so without the copy the "best" weights would keep changing with the model.

<details><summary>Full program</summary>

```python title="torch_loop.py"
import copy
import torch
from torch import nn
from torch.utils.data import DataLoader, Dataset
from sklearn.datasets import load_digits
from sklearn.model_selection import train_test_split

torch.manual_seed(0)
torch.use_deterministic_algorithms(True)
torch.set_num_threads(1)
X, y = load_digits(return_X_y=True)
Xtr, Xte, ytr, yte = train_test_split(X, y, test_size=0.2, random_state=0, stratify=y)
Xtr, Xva, ytr, yva = train_test_split(Xtr, ytr, test_size=0.2, random_state=0, stratify=ytr)

class Digits(Dataset):                             # a Dataset: a length and an item
    def __init__(self, X, y):
        self.X = torch.tensor(X / 16.0, dtype=torch.float32)
        self.y = torch.tensor(y, dtype=torch.long)
    def __len__(self):
        return len(self.y)
    def __getitem__(self, i):
        return self.X[i], self.y[i]

train, val, test = Digits(Xtr, ytr), Digits(Xva, yva), Digits(Xte, yte)
loader = DataLoader(train, batch_size=32, shuffle=True)

class MLP(nn.Module):
    def __init__(self, d_in=64, hidden=128, d_out=10, p=0.2):
        super().__init__()
        self.net = nn.Sequential(
            nn.Linear(d_in, hidden), nn.BatchNorm1d(hidden), nn.ReLU(), nn.Dropout(p),
            nn.Linear(hidden, hidden), nn.BatchNorm1d(hidden), nn.ReLU(), nn.Dropout(p),
            nn.Linear(hidden, d_out))
        for m in self.net:
            if isinstance(m, nn.Linear):
                nn.init.kaiming_normal_(m.weight, nonlinearity="relu")   # He
                nn.init.zeros_(m.bias)
    def forward(self, x):
        return self.net(x)                         # logits; the loss applies softmax

model = MLP()
opt = torch.optim.AdamW(model.parameters(), lr=1e-3, weight_decay=1e-2)
loss_fn = nn.CrossEntropyLoss()
best, wait, patience = float("inf"), 0, 5
for epoch in range(1, 101):
    model.train()                                  # dropout on, batch statistics
    for xb, yb in loader:
        opt.zero_grad()                            # otherwise gradients add up
        loss = loss_fn(model(xb), yb)
        loss.backward()
        nn.utils.clip_grad_norm_(model.parameters(), max_norm=1.0)
        opt.step()
    model.eval()                                   # dropout off, running statistics
    with torch.no_grad():
        tr, v = loss_fn(model(train.X), train.y).item(), loss_fn(model(val.X), val.y).item()
    print(f"epoch {epoch:2}  train {tr:.4f}  validation {v:.4f}")
    if v < best:
        best, best_epoch, wait = v, epoch, 0
        best_state = copy.deepcopy(model.state_dict())
    else:
        wait += 1
        if wait == patience:
            break

model.load_state_dict(best_state)
model.eval()
with torch.no_grad():
    acc = (model(test.X).argmax(dim=1) == test.y).float().mean().item()
print(f"stopped after epoch {epoch}, kept epoch {best_epoch}; test accuracy {acc:.4f}")

bn = nn.BatchNorm1d(3)                             # the 4 x 3 batch of the normalisation section
x4 = torch.tensor([[52, 0.8, -3], [61, 1.4, 2], [47, 0.6, 5], [70, 2.2, -1]])
print("BatchNorm1d, x1:", [round(a, 3) for a in bn(x4)[0].tolist()],
      " running mean and variance of f1:", round(bn.running_mean[0].item(), 2), round(bn.running_var[0].item(), 2))
```

</details>

<Quiz id="q8" />

## A last exercise: Xavier in a deep ReLU network {#exercise}

A network has 10 hidden layers of 256 ReLU units, and every weight matrix is $256 \times 256$. Its inputs have second moment 1. By what factor does the second moment of the activations change from the input to the last layer if the weights use Xavier initialisation, and what standard deviation would He initialisation use instead?

> [!SOLUTION] Show solution
>
> 1. Xavier gives $\operatorname{Var}(w) = 2/(256 + 256) = 1/256$, a standard deviation of $1/16 = 0.0625$.
> 2. One layer: $\operatorname{Var}(z) = n\operatorname{Var}(w)\,\mathrm{E}[h^2] = 256 \times \tfrac{1}{256} \times \mathrm{E}[h^2] = \mathrm{E}[h^2]$, and ReLU keeps half of it:
>
>    $$
>    \mathrm{E}[h_{\text{next}}^2] = \tfrac{1}{2}\,\mathrm{E}[h^2].
>    $$
>
> 3. Ten layers multiply the second moment by
>
>    $$
>    \big(\tfrac{1}{2}\big)^{10} = \frac{1}{1024} \approx 0.00098,
>    $$
>
>    so the root mean square of the activations shrinks by $\sqrt{1/1024} = 1/32 \approx 0.031$. The gradients shrink in the same way on the way back.
> 4. He initialisation uses $\operatorname{Var}(w) = 2/256$, a standard deviation of $\sqrt{2/256} = 0.0884$; then each layer's factor is $256 \times \tfrac{2}{256} \times \tfrac{1}{2} = 1$ and the second moment stays level.

Batch normalisation after each layer would also rescue the Xavier network, since it resets the spread at every layer whatever the weights. The next chapter, on [convolutional networks](/cnns-the-eyes-of-ml), carries these tools over to images: a convolution's fan-in is its kernel area times its input channels, [residual networks](/cnns-the-eyes-of-ml#residual) rely on batch norm, and [data augmentation](/cnns-the-eyes-of-ml#augmentation) is the main regulariser.
