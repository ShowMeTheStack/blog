---
title: "Recurrent Neural Networks: RNNs, LSTMs, GRUs and Forecasting"
slug: "rnns-neural-nets-in-time"
date: "2025-01-30T10:10:50.686Z"
updated: "2026-12-14"
description: "A recurrent network reads a sequence one step at a time and carries a hidden state from step to step. This chapter derives backpropagation through time, shows why its gradients vanish or explode, builds the LSTM and GRU cells that fix it, and forecasts a time series honestly against a naive baseline."
tags: [machine-learning, neural-networks, rnn, lstm, gru, bptt, time-series, forecasting, numpy, scikit-learn, pytorch]
series: "Machine Learning with Python"
series_order: 27
teaches: [sequential-data, rnn-cell-recurrence, unrolling-in-time, bptt, vanishing-exploding-gradients, lstm-gates-cell-state, constant-error-carousel, gru-reset-update-gates, bidirectional-rnn, seq2seq-encoder-decoder, teacher-forcing, sliding-window-dataset, naive-baseline-for-forecasting, echo-state-networks, pytorch-lstm-batch-first]
mentions: [mlp-architecture, activation-functions, backpropagation-chain-rule, backprop-matrix-form, numerical-gradient-check, gradient-clipping, weight-initialization, adam, pytorch-nn-module, pytorch-training-loop, time-based-split, time-series-leakage, fit-on-train-only, standard-minmax-robust-scaling, ridge-regression, svd-intuition, eigenvalues-eigenvectors, attention-mechanism, attention-complexity]
prerequisites: [neural-nets-the-talk-of-the-town, gradient-descent-and-optimizers, training-deep-networks]
merged_from: [rnns-neural-nets-in-time]
---

The networks of the earlier chapters take an input of fixed size and treat every example on its own. Much of the world's data comes as sequences instead: the words of a sentence, the samples of a sound, the readings of a sensor, a year of daily temperatures. In a sequence the order carries meaning, and the length changes from one example to the next. A **recurrent neural network** (RNN) reads a sequence one item at a time and carries a small vector, the **hidden state**, from each step to the next, so that what it computes at step $t$ can depend on everything it has read before.

This chapter builds the plain recurrent cell, trains it with backpropagation through time, and shows why its gradients fade or blow up over long sequences. It then derives the two cells that fix the fading, the LSTM and the GRU, looks at bidirectional and encoder-decoder designs, and ends with a forecasting experiment in scikit-learn and PyTorch that is judged against the simplest possible forecast.

**Prerequisites:** backpropagation and gradient checking from [the neural-network chapter](/neural-nets-the-talk-of-the-town#worked), [Adam](/gradient-descent-and-optimizers#adaptive) from [gradient descent and its descendants](/gradient-descent-and-optimizers), and the [training loop](/training-deep-networks#loop) and [gradient clipping](/training-deep-networks#early-stopping) from [training deep networks](/training-deep-networks).

## Sequences and fixed-size inputs {#sequences}

A sequence is a list $x_1, x_2, \dots, x_T$ whose items arrive in order. Each $x_t$ is a vector of $d$ features: one number for a temperature series, a word vector for text. Two properties make sequences awkward for the networks seen so far.

- **The length varies.** One review has 12 words and the next has 300. A multilayer perceptron has a fixed number of inputs, so it would need padding to some maximum length and could never read anything longer.
- **The same pattern can appear anywhere.** If "not good" signals a bad review, it does so at position 3 and at position 40. A network that sees the positions as separate inputs has separate weights for each and must learn the pattern again at every position.

Throwing the order away does not help either: counting words treats "dog bites man" and "man bites dog" as the same input. What a sequence model needs is one function applied at every position, which handles any length and shares what it learns across positions, together with a memory that carries information forward. A recurrent cell provides both.

Tasks come in a few shapes. **Many-to-one** tasks read a whole sequence and give one answer, such as the sentiment of a review. **Many-to-many** tasks give an answer at every step, such as the part of speech of each word or tomorrow's value of a series. **Sequence-to-sequence** tasks read one sequence and write another of a different length, such as a translation.

## The recurrent cell {#cell}

> [!DEFINITION] Recurrent cell
> With the input $x_t$ as a row of $d$ numbers and the hidden state $h_t$ as a row of $H$ numbers, a plain (Elman) recurrent cell computes
>
> $$
> \begin{aligned}
> h_0 &= 0,\\
> h_t &= \tanh(x_t W_x + h_{t-1} W_h + b),\\
> \hat{y}_t &= h_t W_y + c.
> \end{aligned}
> $$
>
> $W_x$ is $d \times H$, $W_h$ is $H \times H$ and $b$ has $H$ entries. The same $W_x$, $W_h$ and $b$ are used at every step.

The new state mixes the current input with the old state and squashes the result into $(-1, 1)$ with tanh, which keeps the state bounded however long the sequence runs. The output layer $W_y, c$ reads the state wherever the task needs an answer: at every step for a many-to-many task, at the last step only for a many-to-one task. For a batch of $B$ sequences the rows stack, so the inputs at step $t$ form a $B \times d$ matrix and the states a $B \times H$ matrix, and one step is two matrix products, as for a dense layer. Jeffrey Elman studied this form in 1990, and it is still called the Elman network.

A one-number example shows the memory at work. Take $d = H = 1$, $w_x = 1$, $w_h = 0.5$, $b = 0$, and feed the inputs 1, 0, 0:

$$
\begin{aligned}
h_1 &= \tanh(1 \cdot 1) = 0.762,\\
h_2 &= \tanh(0.5 \times 0.762) = 0.363,\\
h_3 &= \tanh(0.5 \times 0.363) = 0.180.
\end{aligned}
$$

The input at step 1 is still visible two steps later, although nothing new arrived. Each step multiplies the old state by $w_h$ and passes it through tanh, so the trace of the first input shrinks a little more at every step. The same shrinking returns in the backward pass, where it is the main weakness of the plain cell.

The cell has $dH$ input weights, $H^2$ recurrent weights and $H$ biases, so

$$
\text{parameters} = dH + H^2 + H,
$$

and the count does not depend on the length $T$. That is the payoff of sharing: a cell that reads 10 steps reads 10,000 with the same weights.

<Quiz id="q1" />

## Unrolling in time {#unrolling}

A recurrent cell is easiest to analyse when it is drawn out once per step, a picture called **unrolling**. Each copy receives $x_t$ from below and $h_{t-1}$ from the left, and passes $h_t$ to the right. The unrolled picture is an ordinary feedforward network that is $T$ layers deep, with the special property that every layer uses the same weights.

![Top: a single box labelled cell, with the input x(t) entering from below, the output y(t) leaving at the top, and a loop on the right that feeds the state h back into the cell for the next step. An arrow labelled unroll points down. Bottom: four copies of the cell side by side, one per step. The state h₀, which is zero, enters the first copy from the left, and the states h₁, h₂ and h₃ pass from each copy to the next, with h₄ leaving on the right. Each copy reads its input x₁ to x₄ from below and writes its output ŷ₁ to ŷ₄ above. A note says that every copy uses the same W_x, W_h and b.](figures/unrolled.svg)

*Figure 1. A recurrent cell folded (top) and unrolled over four steps (bottom).*

Nooral's counting example makes this concrete. A cell with a hidden state of 4 numbers reads a stream of 8 bits, one per step, and after each step reports how many ones it has seen so far, a count from 0 to 8. The cell has $1 \times 4 + 4 \times 4 + 4 = 24$ parameters, and the output layer maps the 4 state numbers to 9 scores, one per possible count, with $4 \times 9 + 9 = 45$ parameters, so the network has 69 in all. Unrolled over the 8 bits it is 8 layers deep, and all of them share those 69 numbers. Nooral runs in the browser and sends nothing anywhere; the replay below steps through the trained cell on the bits 10110110.

<NooralReplay topic="rnn-unrolled" input="verify/nooral/unrolled.json" label="Replay the unrolled counter in Nooral" />

<Quiz id="q2" />

## Backpropagation through time {#bptt}

Training needs the gradient of the loss with respect to $W_x$, $W_h$ and $b$. Because the unrolled network is a feedforward network, ordinary [backpropagation](/neural-nets-the-talk-of-the-town#matrix) applies to it; run on an unrolled recurrent network it is called **backpropagation through time** (BPTT). Two points need care: the weights are shared, and each state influences the loss both directly and through every later state.

Write $a_t = x_t W_x + h_{t-1} W_h + b$, so that $h_t = \tanh(a_t)$, and let the loss be a sum of per-step losses $L = \sum_t L_t$ (for a many-to-one task only $L_T$ is nonzero). Let $g_t = \partial L / \partial h_t$, a row of $H$ numbers. The state $h_t$ reaches the loss in two ways: through the output at step $t$, and through $h_{t+1}$. The chain rule adds the two:

$$
\begin{aligned}
\delta_t &= g_t \odot (1 - h_t^2),\\
g_{t-1} &= \frac{\partial L_{t-1}}{\partial h_{t-1}} + \delta_t W_h^{\top}.
\end{aligned}
$$

Here $\delta_t = \partial L / \partial a_t$ is the gradient after passing back through tanh, whose slope is $1 - h_t^2$, and $\odot$ multiplies entry by entry. The recursion starts at the last step with $g_T = \partial L_T / \partial h_T$ and runs backwards to step 1.

Each copy of a shared weight contributes its own share, and the shares add up, just as the derivative of $f(w, w)$ with respect to $w$ is the sum of the two partial derivatives:

$$
\begin{aligned}
\frac{\partial L}{\partial W_h} &= \sum_{t=1}^{T} h_{t-1}^{\top} \delta_t,\qquad
\frac{\partial L}{\partial W_x} = \sum_{t=1}^{T} x_t^{\top} \delta_t,\\
\frac{\partial L}{\partial b} &= \sum_{t=1}^{T} \delta_t.
\end{aligned}
$$

Unwinding the recursion for a loss read only at the last step shows what happens to the gradient as it travels back from step $T$ to an earlier step $k$. Each step back multiplies it on the right by the slopes of tanh and by $W_h^{\top}$:

$$
\begin{aligned}
\frac{\partial L_T}{\partial h_k} &= \frac{\partial L_T}{\partial h_T} \prod_{t=T}^{k+1} D_t W_h^{\top},\\
D_t &= \operatorname{diag}(1 - h_t^2),
\end{aligned}
$$

where the product runs from $t = T$ down to $t = k + 1$, in that order. Each factor $D_t W_h^{\top}$ is the Jacobian $\partial h_t / \partial h_{t-1}$ written for row vectors. The gradient that teaches $W_h$ about step $k$ is built from this product, so everything depends on what $T - k$ such factors do to a vector.

The program below implements the forward pass and BPTT for a cell with 2 inputs and 3 hidden units over 6 steps, records the size of $g_t$ at each step on the way back, and checks $\partial L/\partial W_h$ against central differences, as in [the gradient check](/neural-nets-the-talk-of-the-town#gradient-check) for feedforward networks.

```python title="rnn_bptt.py"
import numpy as np

rng = np.random.default_rng(0)
T, D, H = 6, 2, 3                          # steps, input size, hidden size
X = rng.normal(size=(T, D))                # one sequence, one row per step
Wx, Wh = 0.5 * rng.normal(size=(D, H)), 0.5 * rng.normal(size=(H, H))
b, v, y = np.zeros(H), rng.normal(size=H), 1.0   # bias, readout, target

def forward(Wh):
    hs = [np.zeros(H)]                     # h_0 = 0
    for x in X:
        hs.append(np.tanh(x @ Wx + hs[-1] @ Wh + b))
    return hs, 0.5 * (hs[-1] @ v - y) ** 2   # loss read at the last step

hs, L = forward(Wh)
g, dWh, sizes = (hs[-1] @ v - y) * v, np.zeros_like(Wh), []
for t in range(T, 0, -1):                  # backward through time
    sizes.append(np.linalg.norm(g))        # size of dL/dh_t
    d = g * (1 - hs[t] ** 2)               # through tanh: dL/da_t
    dWh += np.outer(hs[t - 1], d)          # step t's share of the shared W_h
    g = d @ Wh.T                           # one step back: dL/dh_(t-1)
num, eps = np.zeros_like(Wh), 1e-6
for i, j in np.ndindex(H, H):
    E = np.zeros_like(Wh); E[i, j] = eps
    num[i, j] = (forward(Wh + E)[1] - forward(Wh - E)[1]) / (2 * eps)
print(f"loss {L:.4f}")
print("|dL/dh_t| for t = 6..1:", np.round(sizes, 4))
print(f"largest |BPTT - central difference| = {np.abs(dWh - num).max():.0e}")
```

```text output-of="rnn_bptt.py"
loss 1.7925
|dL/dh_t| for t = 6..1: [1.9927 0.7211 0.3264 0.1601 0.1324 0.0665]
largest |BPTT - central difference| = 4e-10
```

The hand-written backward pass agrees with the numerical derivative to within $4 \times 10^{-10}$, the size of the rounding error in a central difference. The second line already shows the problem of the next section: the gradient reaching step 1 is about 30 times smaller than the one at step 6.

> [!DEEPER] Going deeper
> - **Cost.** BPTT must keep every $h_t$ from the forward pass, so its memory grows linearly with $T$, and the steps cannot run in parallel because step $t$ needs step $t - 1$.
> - **Truncated BPTT.** For very long streams the sequence is cut into chunks of, say, 50 steps. The hidden state is carried from one chunk to the next in the forward pass, but the gradient is stopped at the chunk boundary (`h = h.detach()` in PyTorch). Memory stays bounded, at the price that no dependency longer than a chunk can be learned through the gradient.
> - **History.** Paul Werbos described backpropagation through time in 1990, and Ronald Williams and David Zipser gave a forward-mode alternative, real-time recurrent learning, in 1989, whose cost grows with the fourth power of $H$ for a fully connected cell.

## Vanishing and exploding gradients {#vanishing}

Taking sizes in the product above gives a bound. The slope of tanh is at most 1, so every entry of $D_t$ lies in $(0, 1]$, and a matrix stretches a vector by at most its largest singular value $\sigma_{\max}$ (see [the SVD](/linear-algebra-and-calculus-for-ml#svd)):

$$
\left\lVert \frac{\partial L_T}{\partial h_k} \right\rVert \le
\left\lVert \frac{\partial L_T}{\partial h_T} \right\rVert \, \sigma_{\max}(W_h)^{T-k}.
$$

If $\sigma_{\max} < 1$, the gradient from $T - k$ steps away shrinks at least geometrically: a mistake at the end of a long sequence sends almost no signal to the weights about what happened at the start, so the network learns only short-range patterns. This is the **vanishing gradient** problem, analysed by Sepp Hochreiter in 1991 and by Yoshua Bengio, Patrice Simard and Paolo Frasconi in 1994. If $W_h$ stretches some direction by more than 1 and the units do not saturate, the gradient can grow geometrically instead, which is the **exploding gradient** problem: the loss jumps, and the weights can become infinite or NaN after one bad step.

A clean example isolates the effect of $W_h$. Let the cell have 8 hidden units and no activation, so that $D_t$ is the identity, and let $W_h$ be a rotation scaled by 0.9. A rotation keeps lengths, so each step back multiplies the size of the gradient by exactly 0.9. A loss that is the sum of the last state has the gradient $(1, \dots, 1)$ there, of size $\sqrt{8} = 2.83$, and 29 steps back the size is

$$
2.83 \times 0.9^{29} = 2.83 \times 0.0471 = 0.133.
$$

With the scale 0.8 it ends at 0.0044, with 1 it stays at 2.83, and with 1.2 it reaches 560. On a logarithmic scale each is a straight line (Figure 2).

![A chart with steps back from 0 to 29 on the horizontal axis and the size of the gradient on a logarithmic vertical axis from 0.001 to 1000. Four straight lines start at 2.83 at step 0. The line for scale 1.2 rises to 560, the line for scale 1 stays flat at 2.83, the line for scale 0.9 falls to 0.13, and the line for scale 0.8 falls to 0.0044.](figures/gradient-decay.svg)

*Figure 2. The size of the gradient going back in time when $W_h$ is a rotation scaled by $s$ and the cell has no activation.*

<NooralReplay topic="rnn-gradients" input="verify/nooral/gradients.json" label="Replay the fading gradient in Nooral" />

The replay draws the same experiment; switching its activation to tanh makes the gradient fade faster still, because every slope of tanh is below 1. A real $W_h$ is not a scaled rotation, but the same reasoning applies to its singular values, and a trained cell has no reason to keep them all at exactly 1.

**Clipping** handles explosions. [Training deep networks](/training-deep-networks#early-stopping) introduced clipping by norm: before each update, if the gradient $g$ of all parameters together has a norm above a threshold $\tau$, it is rescaled,

$$
g \leftarrow \tau \, \frac{g}{\lVert g \rVert} \quad \text{if } \lVert g \rVert > \tau,
$$

so it keeps its direction, which clipping each entry separately would not (`torch.nn.utils.clip_grad_norm_`). Razvan Pascanu, Tomas Mikolov and Yoshua Bengio made norm clipping the standard remedy for recurrent networks in 2013.

Clipping cannot help a gradient that vanishes, since there is nothing to rescale. Three remedies are used. An orthogonal or identity [initialisation](/training-deep-networks#init) of $W_h$ starts every singular value at 1. Cells with an additive memory, the LSTM and the GRU below, give the gradient a path that does not pass through $W_h$ at all. And architectures without recurrence, such as the [transformer](/attention-and-transformers#soft-lookup), connect distant steps directly.

<Quiz id="q3" />

> [!NOORAL] Practice in Nooral
> - [A recurrent network, unrolled through time](nooral:lesson/sq-unroll) walks through the counting cell copy by copy.
> - [Gradients through time: fading and exploding](nooral:lesson/sq-bptt) varies the stretch of $W_h$ and the activation and shows the gradient at every step back.
> - [One step of a recurrent cell](nooral:exercise/sq-x-rnn-step) asks for the new hidden state from given weights and checks each entry.
> - [Fifty steps, how many weights?](nooral:exercise/sq-x-share-choice) checks what weight sharing means for a long unrolled network.

## The LSTM cell {#lstm}

The **long short-term memory** cell (LSTM) of Sepp Hochreiter and Jürgen Schmidhuber, published in 1997, adds a second state, the **cell state** $c_t$, that is changed only by multiplying it entry by entry and adding to it. Three **gates** decide how: each is a sigmoid of the input and the previous hidden state, a row of numbers between 0 (closed) and 1 (open), one per memory slot. In PyTorch's order:

$$
\begin{aligned}
i_t &= \sigma(x_t W_{xi} + h_{t-1} W_{hi} + b_i),\\
f_t &= \sigma(x_t W_{xf} + h_{t-1} W_{hf} + b_f),\\
g_t &= \tanh(x_t W_{xg} + h_{t-1} W_{hg} + b_g),\\
o_t &= \sigma(x_t W_{xo} + h_{t-1} W_{ho} + b_o),\\
c_t &= f_t \odot c_{t-1} + i_t \odot g_t,\\
h_t &= o_t \odot \tanh(c_t).
\end{aligned}
$$

The **forget gate** $f_t$ says how much of each slot of the old memory to keep, the **input gate** $i_t$ how much of the **candidate** $g_t$ to write in, and the **output gate** $o_t$ how much of the memory to show as the hidden state $h_t$, which is what the next step and the output layer see.

![An LSTM cell. A horizontal line across the top carries the cell state from c(t−1) on the left to c(t) on the right; on the way it passes a multiply node fed by the forget gate f, then an add node fed by the product of the input gate i and the candidate g. Below, four boxes labelled sigma, sigma, tanh and sigma compute f, i, g and o from h(t−1) and x(t), which enter from the lower left. On the right, c(t) passes through tanh and is multiplied by o to give h(t), which leaves at the lower right.](figures/lstm-cell.svg)

*Figure 3. The LSTM cell. The top line, the cell state, meets only a multiplication and an addition.*

**A step by hand.** Take one slot with old memory $c_{t-1} = 0.5$, forget gate $0.9$, input gate $0.6$, candidate $0.8$ and output gate $0.5$:

$$
\begin{aligned}
c_t &= 0.9 \times 0.5 + 0.6 \times 0.8\\
&= 0.45 + 0.48 = 0.93,\\
h_t &= 0.5 \times \tanh(0.93)\\
&= 0.5 \times 0.731 = 0.365.
\end{aligned}
$$

**The constant error carousel.** Along the top line, the derivative of the new memory with respect to the old is

$$
\frac{\partial c_t}{\partial c_{t-1}} = \operatorname{diag}(f_t),
$$

with no $W_h$ and no tanh slope in it. Going back $T - k$ steps along this path multiplies the gradient by the product of the forget gates, $f_T \odot f_{T-1} \odot \dots \odot f_{k+1}$. When a slot's forget gate stays near 1, the gradient passes back through it almost unchanged; the original 1997 cell had no forget gate at all, in effect $f = 1$, and its authors called the self-loop the **constant error carousel**. With gates near 0.95 the product after 30 steps is about $0.95^{30} = 0.21$, and with gates near 0.5 it is $0.5^{30} = 9.3 \times 10^{-10}$. Long memory therefore depends on the forget gate learning to stay open, which is why practitioners often initialise its bias to 1 or more, as Rafal Jozefowicz, Wojciech Zaremba and Ilya Sutskever recommended in 2015. Felix Gers, Jürgen Schmidhuber and Fred Cummins added the forget gate in 2000 so that a cell could also clear its memory. The gates themselves still depend on $h_{t-1}$, and gradients along those paths can vanish as before; the LSTM adds one path that need not.

The program below checks the carousel. Its gates read only the input ($W_h = 0$), so the top line is the only route from $c_0$ to $c_{30}$, and the derivative measured by central differences must equal the product of the forget gates. It repeats the measurement for three values of the forget-gate bias.

```python title="lstm_memory.py"
import numpy as np

sig = lambda z: 1 / (1 + np.exp(-z))

def lstm_step(x, h, c, Wx, Wh, b):         # gate order i, f, g, o as in PyTorch
    i, f, g, o = np.split(x @ Wx + h @ Wh + b, 4)
    i, f, g, o = sig(i), sig(f), np.tanh(g), sig(o)
    c = f * c + i * g                      # the cell state is updated by adding
    return o * np.tanh(c), c, f

rng = np.random.default_rng(0)
H, T = 4, 30
Wx, Wh = 0.5 * rng.normal(size=(1, 4 * H)), np.zeros((H, 4 * H))  # gates read x only
xs = rng.normal(size=(T, 1))

def run(c0, bf):                            # bf: bias of the forget gate
    b = np.zeros(4 * H); b[H:2 * H] = bf
    h, c, fs = np.zeros(H), c0, []
    for x in xs:
        h, c, f = lstm_step(x, h, c, Wx, Wh, b)
        fs.append(f[0])
    return c[0], np.prod(fs), np.mean(fs)

e = np.eye(H)[0] * 1e-3                     # nudge slot 0 of c_0
for bf in (0.0, 1.0, 3.0):
    dc = (run(e, bf)[0] - run(-e, bf)[0]) / 2e-3
    _, prod, mean = run(0 * e, bf)
    print(f"forget bias {bf}: mean f {mean:.3f}, dc30/dc0 {dc:.2e}, product of f {prod:.2e}")
```

```text output-of="lstm_memory.py"
forget bias 0.0: mean f 0.491, dc30/dc0 4.54e-10, product of f 4.54e-10
forget bias 1.0: mean f 0.722, dc30/dc0 5.40e-05, product of f 5.40e-05
forget bias 3.0: mean f 0.950, dc30/dc0 2.14e-01, product of f 2.14e-01
```

The measured derivative equals the product in every case. With the bias at 0 the gates average about one half and a memory from 30 steps ago is lost; with the bias at 3 they average 0.95 and a fifth of the gradient survives.

**Why sigmoid for gates and tanh for the candidate.** A gate multiplies, so it should be a proportion between 0 and 1, and the sigmoid gives exactly that. The candidate is added, so it must be able to push a slot up or down; tanh gives values in $(-1, 1)$ centred at zero. The tanh on $c_t$ before the output gate keeps $h_t$ in $(-1, 1)$, although $c_t$ itself can grow beyond that by repeated adding.

**Parameters.** Each of the four gates is a small recurrent layer of its own, so an LSTM has $4(dH + H^2 + H)$ parameters, four times a plain cell. PyTorch stores two bias vectors per gate, `bias_ih` and `bias_hh`, which gives $4(dH + H^2 + 2H)$; the extra biases add nothing to what the cell can compute.

In Nooral's trained LSTM, which counts ones in a bit stream with 4 memory slots, slot 2 serves as the counter. At step 8 it holds 4.276, the forget gate is 0.9976, the input gate 0.913 and the candidate 0.960, so the slot becomes $0.9976 \times 4.276 + 0.913 \times 0.960 = 5.142$: the forget gate holds the count and the input gate adds about 0.88 for the new one.

<NooralReplay topic="lstm-gates" input="verify/nooral/lstm.json" label="Replay the LSTM counter in Nooral" />

<Quiz id="q4" />

## The GRU cell {#gru}

The **gated recurrent unit** (GRU) of Kyunghyun Cho and colleagues, introduced in 2014, merges the cell state into the hidden state and uses two gates. In PyTorch's convention:

$$
\begin{aligned}
r_t &= \sigma(x_t W_{xr} + h_{t-1} W_{hr} + b_r),\\
z_t &= \sigma(x_t W_{xz} + h_{t-1} W_{hz} + b_z),\\
n_t &= \tanh\big(x_t W_{xn} + r_t \odot (h_{t-1} W_{hn})\\
&\qquad + b_n\big),\\
h_t &= (1 - z_t) \odot n_t + z_t \odot h_{t-1}.
\end{aligned}
$$

The **reset gate** $r_t$ decides how much of the old state the candidate $n_t$ may look at; with $r_t = 0$ the candidate is computed from the input alone, as at the start of a new phrase. The **update gate** $z_t$ blends: in this convention $z_t$ is the share of the old state that is kept, and $1 - z_t$ the share taken from the candidate. With $z_t = 0.9$, $h_{t-1} = 0.8$ and $n_t = -0.5$,

$$
h_t = 0.1 \times (-0.5) + 0.9 \times 0.8 = 0.67.
$$

Some texts, including the paper that compared GRUs with LSTMs in 2014, write the blend the other way round, $h_t = (1 - z_t) \odot h_{t-1} + z_t \odot n_t$, where $z_t$ is the share of the new candidate. The two conventions describe the same cell with $z$ renamed $1 - z$; what matters is to read a formula with the convention it was written in.

The direct path gives $\partial h_t / \partial h_{t-1} = \operatorname{diag}(z_t)$ plus terms through the gates and the candidate, so an update gate near 1 plays the role of the LSTM's open forget gate. A GRU has $3(dH + H^2 + H)$ parameters, three quarters of an LSTM's, and no output gate.

In Nooral's GRU, trained to report which letter of A, B and C came last in a stream with blanks, state number 2 does the remembering. When B arrives, its update gate is 0.0024, so the old value 0.99 is almost entirely replaced by the candidate $-1.00$, giving $-0.99$. Over blanks the gate averages 0.99 and the value is held; on letters it averages 0.01 and the value is rewritten.

<NooralReplay topic="gru-gates" input="verify/nooral/gru.json" label="Replay the GRU memory in Nooral" />

**LSTM or GRU?** This is a classic interview question, and the answer is that neither cell wins in general. Comparisons by Junyoung Chung and colleagues in 2014 and by Jozefowicz and colleagues in 2015 found results that depend on the task, and a well-tuned LSTM with a forget bias near 1 is a strong default. The GRU is smaller and slightly faster per step; the LSTM's separate memory and output gate give it more freedom.

> [!DEEPER] Going deeper
> - **Where the reset gate sits.** Cho and colleagues applied $r_t$ to the old state before the matrix product, $(r_t \odot h_{t-1}) W_{hn}$. PyTorch, following the cuDNN library, applies it after the product and also keeps a bias inside the brackets, $r_t \odot (h_{t-1} W_{hn} + b_{hn})$, which lets all three matrix products of a step be done at once. The two versions are different functions, so weights cannot be moved from one to the other unchanged.
> - **Peepholes and other variants.** Some LSTMs let the gates read $c_{t-1}$ directly (peephole connections), and some tie the input gate to $1 - f_t$, which makes the cell state update look like the GRU's blend. Klaus Greff and colleagues found in 2017 that removing the forget gate or the output activation hurt most, and that most other variants made little difference.
> - **Stacking.** Recurrent layers stack: the sequence of states $h_1, \dots, h_T$ of one layer is the input sequence of the next (`num_layers` in PyTorch). Two to four layers are typical, often with dropout between layers but not across time steps.

<Quiz id="q5" />

## Bidirectional RNNs {#bidirectional}

To tag the word "bank" in "the bank of the river", it helps to have read "river", which comes later. A **bidirectional RNN**, proposed by Mike Schuster and Kuldip Paliwal in 1997, runs two separate recurrent layers over the sequence, one from step 1 to $T$ and one from $T$ back to 1, and joins their states at every step:

$$
\begin{aligned}
\overrightarrow{h}_t &= \tanh(x_t \overrightarrow{W}_x + \overrightarrow{h}_{t-1} \overrightarrow{W}_h + \overrightarrow{b}),\\
\overleftarrow{h}_t &= \tanh(x_t \overleftarrow{W}_x + \overleftarrow{h}_{t+1} \overleftarrow{W}_h + \overleftarrow{b}),\\
h_t &= [\overrightarrow{h}_t,\ \overleftarrow{h}_t].
\end{aligned}
$$

The two directions have their own input weights, recurrent weights and biases, so the layer has twice the parameters of one direction and gives $2H$ numbers per step. In PyTorch, `bidirectional=True` does this, and the output has the shape (batch, steps, $2H$). A bidirectional model needs the whole sequence before it can answer at step 1, so it suits tagging, offline speech recognition and encoders, and it cannot be used for forecasting or for any task that must answer as the data arrives.

## Sequence to sequence and teacher forcing {#seq2seq}

Translation reads a sentence of one length and writes one of another. The **encoder-decoder** (seq2seq) design of Ilya Sutskever, Oriol Vinyals and Quoc Le, and of Cho and colleagues, both from 2014, uses two recurrent networks. The **encoder** reads the input and its final state becomes the **context**, a fixed-size summary of the whole input. The **decoder** starts from the context and writes the output one token at a time; at each step it reads the token it wrote at the previous step and predicts the next, until it writes an end token.

![Left: three encoder cells read the input tokens A, B and C and pass their state to the right; the last state is labelled context. Right: four decoder cells start from the context. Below them, their inputs are start, W, X and Y; above them, their outputs are W, X, Y and end. A dashed arrow from each output to the next decoder input is labelled "at test time: the model's own output", and the inputs themselves are labelled "in training: the true previous token (teacher forcing)".](figures/seq2seq.svg)

*Figure 4. An encoder-decoder. In training the decoder reads the true previous token; at test time it reads its own previous output.*

**Teacher forcing.** During training the true output sequence is known, so the decoder is fed the true previous token at each step instead of its own guess, a scheme Williams and Zipser described in 1989. One early mistake then cannot derail the rest of the sequence, and training is faster and more stable. The cost is a mismatch called **exposure bias**: in training the decoder only ever sees correct prefixes, while at test time it must continue from its own, possibly wrong, outputs. Scheduled sampling, which feeds the model's own predictions with a probability that rises during training, and beam search at test time reduce the damage.

The fixed-size context is a bottleneck: a long input must squeeze through one vector. Letting the decoder look back at every encoder state, with weights it computes at each step, removes the bottleneck; that idea is [attention](/attention-and-transformers#soft-lookup), the subject of the next chapter.

<Quiz id="q6" />

> [!NOORAL] Practice in Nooral
> - [LSTM: gates that decide what to keep](nooral:lesson/sq-lstm) follows the forget and input gates of the counting cell step by step.
> - [GRU: one gate to keep or rewrite](nooral:lesson/sq-gru) shows the update gate opening for letters and closing over blanks.
> - [Sequence to sequence: encode, then decode](nooral:lesson/sq-seq2seq) runs an encoder and a decoder on a short sequence.
> - [The verdict after the "but"](nooral:challenge/sq-ch-turns) asks you to build a model whose answer depends on word order.

## Forecasting with sliding windows {#forecasting}

A common use of recurrent networks is forecasting the next value of a series from its recent past. Training needs input-target pairs, and a **sliding window** makes them: each window of $w$ consecutive values is an input, and the value right after it is the target. From the series 3, 5, 4, 6, 7, 9 with $w = 3$:

- 3, 5, 4 has the target 6;
- 5, 4, 6 has the target 7;
- 4, 6, 7 has the target 9.

A series of $n$ values gives $n - w$ windows, here $6 - 3 = 3$.

![Top: a row of six cells holding 3, 5, 4, 6, 7, 9, with three brackets below showing three windows: 3 5 4, 5 4 6 and 4 6 7, each with an arrow to its target 6, 7 and 9. Bottom: a time axis split by a vertical line into a long training part on the left and a shorter test part on the right. The scaler and the model are fitted on the left part only. One window near the split reads its inputs from the training part and has its target in the test part, and it belongs to the test set.](figures/windows.svg)

*Figure 5. Windows and targets (top), and a split in time with the scaler fitted on the past only (bottom).*

Three rules keep the evaluation honest, and the program below follows all of them.

1. **Split by time.** The test set must come after the training set. Shuffling windows before splitting puts near-copies of every test window into training, because neighbouring windows share all but one value, and the score becomes far too good. This is the [time-based split](/model-evaluation-and-validation#holdout); a window whose inputs lie in the training part and whose target lies in the test part belongs to the test set.
2. **Fit the scaler on the training part only.** A scaler fitted on the whole series has seen the minimum, maximum or mean of the future, a form of [leakage](/ml-pipelines-leakage-and-imbalance#time-series).
3. **Compare against the naive forecast**, which predicts that the next value equals the last one. For a series that changes slowly this is hard to beat, and a model that seems to follow the series closely may only be repeating it one step late.

The series is a sine wave with period 50 plus noise with standard deviation 0.1, 1000 points long. Windows of 20 values give $1000 - 20 = 980$ windows; the targets before point 800 are the past, which leaves 780 training windows and 200 test windows. The program also scores the perfect forecast, the sine wave itself, whose error is just the noise: no model can do better on average.

```python title="forecast.py"
import numpy as np
from sklearn.linear_model import LinearRegression
from sklearn.neural_network import MLPRegressor
from sklearn.preprocessing import StandardScaler

rng = np.random.default_rng(0)
t = np.arange(1000)
s = np.sin(2 * np.pi * t / 50) + 0.1 * rng.normal(size=t.size)  # period 50, noise sd 0.1
W, cut = 20, 800                       # window length; points before 800 are the past
X = np.lib.stride_tricks.sliding_window_view(s[:-1], W)  # row k holds s[k .. k+19]
y = s[W:]                              # target of row k: the next value s[k+20]
tr = np.arange(len(y)) + W < cut       # windows whose target lies in the past
scaler = StandardScaler().fit(X[tr])   # statistics of the training part only
Xtr, Xte, ytr, yte = scaler.transform(X[tr]), scaler.transform(X[~tr]), y[tr], y[~tr]
mse = lambda p: np.mean((p - yte) ** 2)
print(f"windows {len(y)}: train {tr.sum()}, test {(~tr).sum()}")
print(f"perfect (the sine)   test MSE {mse(np.sin(2 * np.pi * t[W:][~tr] / 50)):.4f}")
print(f"naive (last value)   test MSE {mse(X[~tr, -1]):.4f}")
lin = LinearRegression().fit(Xtr, ytr)
print(f"linear on 20 lags    test MSE {mse(lin.predict(Xte)):.4f}")
mlp = MLPRegressor(hidden_layer_sizes=(32,), solver="lbfgs", max_iter=2000, random_state=0).fit(Xtr, ytr)
print(f"MLP on 20 lags       test MSE {mse(mlp.predict(Xte)):.4f}")
print(f"MLP on 20 lags   training MSE {np.mean((mlp.predict(Xtr) - ytr) ** 2):.4f}")
```

```text output-of="forecast.py"
windows 980: train 780, test 200
perfect (the sine)   test MSE 0.0078
naive (last value)   test MSE 0.0219
linear on 20 lags    test MSE 0.0093
MLP on 20 lags       test MSE 0.0175
MLP on 20 lags   training MSE 0.0021
```

The naive forecast pays for the noise twice, once in the last value and once in the target, and also for the change of the sine over one step, so its error is well above the floor. The linear model on 20 lags, an autoregression, averages the noise away and comes close to the perfect forecast. It has an easy task, because one step of a sine wave is exactly a linear function of the previous two:

$$
\sin(\omega t + \omega) = 2 \cos \omega \, \sin(\omega t) - \sin(\omega t - \omega).
$$

The MLP lands in between. Its training error, 0.0021, is far below the noise variance of 0.01, the error that even the perfect forecast makes on average, so it has learned part of the noise in its 780 training windows, and that costs it on the test part. [Weight decay](/training-deep-networks#weight-decay) (`alpha`), fewer hidden units or [early stopping](/training-deep-networks#early-stopping) would bring it closer to the linear model. On real data the same order of checks applies: first the naive forecast, then a linear model, and a recurrent network only if it beats both on a later stretch of time.

Daily stock prices are a poor first example. They behave much like a random walk, for which the last value is already the best forecast, so a model that tracks a price chart closely is usually just lagging it by a day.

<Quiz id="q7" />

## An LSTM forecaster in PyTorch {#pytorch}

PyTorch's `nn.LSTM` runs the cell of [the LSTM section](#lstm) over whole batches. With `batch_first=True` its input has the shape (batch, steps, features), here (windows, 20, 1). It returns two things: `out`, the hidden state of the top layer at every step, with the shape (batch, steps, $H$), and the pair `(h_n, c_n)`, the final hidden and cell states, with the shape (layers × directions, batch, $H$). The final states keep the batch in the middle even with `batch_first=True`, which is a common source of shape bugs. A many-to-one forecaster reads `out[:, -1]`, the state after the last step, and maps it to one number with a linear layer.

The key part of the program builds the model, scales with the training mean and standard deviation, and trains with [Adam](/gradient-descent-and-optimizers#adaptive) on [shuffled mini-batches](/training-deep-networks#pytorch) of 64 windows; the full program also prints the shapes, the parameter count and a check of the first step against the equations of this chapter.

```python id="torch-core"
lstm = nn.LSTM(input_size=1, hidden_size=16, batch_first=True)
head = nn.Linear(16, 1)
def predict(xb):
    out, (h_n, c_n) = lstm((xb - mu) / sd)     # out: (batch, steps, 16)
    return head(out[:, -1]).squeeze(-1)        # forecast from the last step

opt = torch.optim.Adam([*lstm.parameters(), *head.parameters()], lr=0.01)
for epoch in range(60):
    for idx in torch.randperm(len(Xtr)).split(64):    # mini-batches of 64 windows
        loss = nn.functional.mse_loss(predict(Xtr[idx]), ytr[idx])
        opt.zero_grad(); loss.backward(); opt.step()
```

<details><summary>Full program</summary>

```python title="torch_lstm.py"
import numpy as np
import torch
from torch import nn

torch.manual_seed(0)
torch.use_deterministic_algorithms(True)
torch.set_num_threads(1)
rng = np.random.default_rng(0)                 # the same series as forecast.py
t = np.arange(1000)
s = np.sin(2 * np.pi * t / 50) + 0.1 * rng.normal(size=t.size)
W, cut = 20, 800
X = torch.tensor(np.lib.stride_tricks.sliding_window_view(s[:-1], W), dtype=torch.float32)
X = X.unsqueeze(-1)                            # (windows, steps, features) = (980, 20, 1)
y = torch.tensor(s[W:], dtype=torch.float32)
Xtr, ytr, Xte, yte = X[:cut - W], y[:cut - W], X[cut - W:], y[cut - W:]
mu, sd = Xtr.mean(), Xtr.std()                 # the scaler sees the training part only

lstm = nn.LSTM(input_size=1, hidden_size=16, batch_first=True)
head = nn.Linear(16, 1)
def predict(xb):
    out, (h_n, c_n) = lstm((xb - mu) / sd)     # out: (batch, steps, 16)
    return head(out[:, -1]).squeeze(-1)        # forecast from the last step

out, (h_n, c_n) = lstm(Xtr[:32])
print("input", tuple(Xtr[:32].shape), "out", tuple(out.shape), "h_n", tuple(h_n.shape))
print("parameters:", sum(p.numel() for p in [*lstm.parameters(), *head.parameters()]))
a = Xtr[:32, 0] @ lstm.weight_ih_l0.T + lstm.bias_ih_l0 + lstm.bias_hh_l0
i, f, g, o = a.chunk(4, dim=1)                 # first step by the chapter's equations
h1 = torch.sigmoid(o) * torch.tanh(torch.sigmoid(i) * torch.tanh(g))   # h_0 = c_0 = 0
print(f"first step by hand vs nn.LSTM: max difference {(h1 - out[:, 0]).abs().max():.0e}")

opt = torch.optim.Adam([*lstm.parameters(), *head.parameters()], lr=0.01)
for epoch in range(60):
    for idx in torch.randperm(len(Xtr)).split(64):    # mini-batches of 64 windows
        loss = nn.functional.mse_loss(predict(Xtr[idx]), ytr[idx])
        opt.zero_grad(); loss.backward(); opt.step()
with torch.no_grad():
    print(f"LSTM               test MSE {nn.functional.mse_loss(predict(Xte), yte):.4f}")
print(f"naive (last value) test MSE {nn.functional.mse_loss(Xte[:, -1, 0], yte):.4f}")
```

</details>

```text output-of="torch_lstm.py"
input (32, 20, 1) out (32, 20, 16) h_n (1, 32, 16)
parameters: 1233
first step by hand vs nn.LSTM: max difference 3e-08
LSTM               test MSE 0.0104
naive (last value) test MSE 0.0219
```

The shapes confirm the layout: `out` is batch-first and `h_n` is not. The count matches the formula with PyTorch's two biases, $4(1 \times 16 + 16^2 + 2 \times 16) = 1216$ for the LSTM plus $16 + 1 = 17$ for the head. The first step computed by hand from the chapter's equations, with the gates in the order input, forget, candidate, output, equals PyTorch's up to the rounding of 32-bit floats. After training, the LSTM halves the error of the naive forecast and comes close to the linear autoregression without beating it, which is the honest result on a series this simple.

<Quiz id="q8" />

## Echo state networks {#echo-state}

An **echo state network**, introduced by Herbert Jaeger in 2001, avoids BPTT altogether. Its recurrent layer, the reservoir, is large and random, and it is never trained: $W_h$ is drawn at random, and the usual recipe scales it so that its largest eigenvalue in absolute value, the spectral radius, is below 1. In practice this makes the state forget where it started and depend only on the recent inputs, which is called the echo state property. The input weights are random too. Only the output layer is trained, by [ridge regression](/bias-variance-and-regularization#ridge) of the targets on the collected states, which is a linear least-squares problem solved in one step. Echo state networks train in seconds and work well on low-dimensional signals such as chaotic time series; they are rarely used for language, where trained cells do much better.

## Where recurrent networks stand {#after-rnns}

Recurrent networks, mostly LSTMs, were the standard models for text and speech until transformers replaced them for text. Two properties explain the change. First, step $t$ of a recurrent network cannot start until step $t - 1$ is done, so training cannot use a GPU's parallelism across the positions of a sequence; a transformer processes all positions of a training sequence at once. Second, information between positions $k$ and $T$ in a recurrent network must cross $T - k$ steps and survive the product of Jacobians derived above, while [attention](/attention-and-transformers#cost) connects any two positions in one step. Machine translation and music generation, which LSTMs once did, are now done with transformers.

The trade runs the other way at inference time. A recurrent network carries a fixed-size state, so each new step costs the same however long the sequence has been, while attention must look back over every earlier position. Recurrent networks therefore remain common on small devices and streaming signals, and recent sequence models, such as state-space models and linear recurrent networks, are built to keep this constant cost per step while training in parallel like a transformer.

The weakness of the encoder-decoder, a whole input squeezed into one context vector, is where [attention and transformers](/attention-and-transformers) begin.
