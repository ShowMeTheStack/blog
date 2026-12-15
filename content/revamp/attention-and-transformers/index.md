---
title: "Attention and Transformers: From Dot Products to the Transformer Block"
slug: "attention-and-transformers"
date: "2026-12-14"
updated: "2026-12-14"
description: "Attention lets every position of a sequence look up information from every other position with a few matrix products. This chapter builds scaled dot-product attention by hand, explains the √dₖ scaling, masks, heads and positional encodings, and assembles the transformer block in NumPy and PyTorch."
tags: [machine-learning, deep-learning, attention, transformers, self-attention, positional-encoding, layer-normalization, numpy, pytorch]
series: "Machine Learning with Python"
series_order: 28
teaches: [attention-mechanism, query-key-value, scaled-dot-product-attention, sqrt-dk-scaling, attention-masks-padding-causal, multi-head-attention, positional-encoding-sinusoidal-learned, permutation-equivariance, transformer-block, residual-and-layernorm-pre-post, feed-forward-sublayer, encoder-vs-decoder, cross-attention, attention-complexity, kv-cache, pytorch-transformer-block]
mentions: [seq2seq-encoder-decoder, rnn-cell-recurrence, vanishing-exploding-gradients, softmax, softmax-shift-invariance, dot-product, expectation-variance, layer-normalization, batch-normalization, residual-connections, activation-functions, teacher-forcing, decoder-only-gpt, next-token-prediction, kv-cache-generation, tokenization, pytorch-nn-module]
prerequisites: [rnns-neural-nets-in-time, training-deep-networks, linear-algebra-and-calculus-for-ml]
merged_from: []
---

A [recurrent network](/rnns-neural-nets-in-time) reads a sentence one word at a time and squeezes everything it has read into [a single hidden vector](/rnns-neural-nets-in-time#seq2seq). Two problems follow. Information from early words must survive many steps of repeated multiplication, which is where [vanishing gradients](/rnns-neural-nets-in-time#vanishing) come from, and the steps cannot run in parallel, because step $t$ needs the result of step $t - 1$. Attention removes both problems. Every position looks directly at every other position, scores how relevant each one is, and takes a weighted average of what they offer. All positions do this at once, with a few matrix products.

The transformer is a stack of blocks built around this one operation. This chapter builds attention from a soft dictionary lookup, works a full example by hand, explains each part that turns it into a transformer block (the $\sqrt{d_k}$ scaling, masks, several heads, positional encodings, residual connections, layer normalisation and the feed-forward layer), and ends with the block in PyTorch, checked against NumPy.

**Prerequisites:** matrix products, dot products and variance from [the linear algebra and calculus chapter](/linear-algebra-and-calculus-for-ml) and [the probability chapter](/probability-and-statistics-for-ml#expectation), the softmax from [logistic regression](/logistic-regression-and-linear-classifiers#softmax), layer normalisation and the PyTorch module from [training deep networks](/training-deep-networks), and the encoder-decoder idea from [recurrent networks](/rnns-neural-nets-in-time#seq2seq).

## Attention as a soft lookup {#soft-lookup}

A Python dictionary is a hard lookup. You give it a query, it finds the key that matches exactly, and it returns that key's value. Attention is the same idea with every step made smooth, so that it can be trained by gradient descent:

1. compare the query with every key and give each pair a **score**; the dot product is the usual score, large when the two vectors point the same way;
2. turn the scores into **weights** with the softmax, so that they are positive and add up to 1;
3. return the weighted average of the **values**.

Take two keys $\mathbf{k}_1 = (1, 0)$ and $\mathbf{k}_2 = (0, 1)$ with values $v_1 = 10$ and $v_2 = 20$, and the query $\mathbf{q} = (2, 0)$. The scores are $\mathbf{q}\cdot\mathbf{k}_1 = 2$ and $\mathbf{q}\cdot\mathbf{k}_2 = 0$, so the weights are

$$
\begin{aligned}
w_1 &= \frac{e^2}{e^2 + e^0} = 0.881, \qquad w_2 = 0.119,\\
\text{output} &= 0.881 \times 10 + 0.119 \times 20 = 11.19 .
\end{aligned}
$$

The query matches the first key better, so the output lies close to the first value. A query of $(0, 0)$ scores both keys equally and returns the plain average, 15. A query of $(10, 0)$ gives the first key almost all the weight and returns almost exactly 10, the dictionary's answer. A soft lookup therefore covers everything from averaging to an exact match, and because the output changes smoothly with the query, the keys and the values, gradients flow to all three.

![A query vector q = (2, 0) at the top is compared with two keys, k1 = (1, 0) and k2 = (0, 1). The dot products give scores 2 and 0, the softmax turns them into weights 0.881 and 0.119, and the weights multiply the values 10 and 20. The output at the bottom is 0.881 × 10 + 0.119 × 20 = 11.19.](figures/soft-lookup.svg)

*Figure 1. A soft lookup with two keys. The output is a weighted average of the values, with weights from the softmax of the scores.*

Attention entered deep learning through machine translation. In 2014 Dzmitry Bahdanau, Kyunghyun Cho and Yoshua Bengio let the decoder of an RNN translator attend to all the encoder's hidden states at every output word, instead of reading one fixed summary vector. In 2017 Ashish Vaswani and co-authors showed in "Attention Is All You Need" that a model built from attention and small feed-forward layers alone, with no recurrence, translated better and trained much faster. They called it the **transformer**.

## Queries, keys and values {#qkv}

In **self-attention** the queries, keys and values all come from the same sequence. Following the series convention that rows are examples, a sequence of $n$ tokens is an $n \times d$ matrix $X$, one row per token. In a real model each row is the token's embedding plus a vector for its position. Three learned matrices give each token three roles:

$$
Q = XW_q, \qquad K = XW_k, \qquad V = XW_v .
$$

$W_q$ and $W_k$ are $d \times d_k$ and $W_v$ is $d \times d_v$. The **query** of a token says what it is looking for, its **key** says what it offers to others who search, and its **value** is what it hands over to whoever attends to it. Queries and keys must have the same length $d_k$ because they are compared by dot products. Separate matrices matter: if a token's query and key were the same vector, every token's score with itself would be $|\mathbf{q}|^2$, never negative and often the largest in its row, and the score matrix would be symmetric, so "A looks for B" would always score the same as "B looks for A".

Here is the worked example of this chapter, the sentence "rain fell on roofs" with $n = 4$ tokens of width $d = 4$ and $d_k = d_v = 3$. The rows of $X$ are made-up embeddings:

$$
X = \begin{pmatrix}
-0.2 & 0.3 & 1.2 & 0.7\\
-1.4 & -0.1 & 1.8 & -0.3\\
-0.3 & -0.7 & -0.4 & 0.4\\
0.4 & -0.4 & 0 & -0.9
\end{pmatrix}
\begin{matrix} \text{rain}\\ \text{fell}\\ \text{on}\\ \text{roofs} \end{matrix}
$$

The query matrix is

$$
W_q = \begin{pmatrix}
-1 & 0.1 & 0.6\\
-0.3 & -0.2 & 0\\
0.3 & -1.1 & 0\\
-1.3 & -0.5 & 0.8
\end{pmatrix},
$$

and $W_k$ and $W_v$, which appear in the program of the [masks section](#masks), are of the same kind. The first entry of the query of "fell" is its row times the first column of $W_q$:

$$
\begin{aligned}
&(-1.4)(-1) + (-0.1)(-0.3)\\
&\quad + (1.8)(0.3) + (-0.3)(-1.3)\\
&= 1.4 + 0.03 + 0.54 + 0.39 = 2.36 .
\end{aligned}
$$

All the products together give

$$
\begin{aligned}
Q &= \begin{pmatrix}
-0.44 & -1.75 & 0.44\\
2.36 & -1.95 & -1.08\\
-0.13 & 0.35 & 0.14\\
0.89 & 0.57 & -0.48
\end{pmatrix},\\[4pt]
K &= \begin{pmatrix}
-0.95 & -0.49 & -1.96\\
-2.01 & 0.77 & -0.36\\
-0.12 & -1.06 & -0.02\\
0.75 & 1.10 & 0.69
\end{pmatrix},\\[4pt]
V &= \begin{pmatrix}
0.69 & 1.66 & -2.46\\
2.63 & 2.44 & -2.80\\
0.51 & -0.52 & -0.75\\
-0.28 & -0.50 & 2.30
\end{pmatrix}.
\end{aligned}
$$

## Scaled dot-product attention, worked by hand {#sdpa}

Every query is compared with every key at once by one matrix product, $QK^{\top}$, an $n \times n$ matrix whose entry $(i, j)$ is $\mathbf{q}_i\cdot\mathbf{k}_j$. The scores are divided by $\sqrt{d_k}$, each row goes through the softmax, and the weights multiply the values:

$$
\operatorname{Attention}(Q, K, V) = \operatorname{softmax}\!\left(\frac{QK^{\top}}{\sqrt{d_k}}\right)V .
$$

The softmax acts on each row separately, so row $i$ of the weight matrix $A$ says how query $i$ spreads its attention over the $n$ keys, and row $i$ of the output $AV$ is the weighted average of the value rows. The output has one row of length $d_v$ per token.

Follow "fell", row 1 (rows are numbered from 0). Its query $(2.36, -1.95, -1.08)$ against the four keys gives the scores $(0.83, -5.86, 1.81, -1.12)$. With $d_k = 3$ the scores are divided by $\sqrt{3} = 1.732$:

$$
\begin{aligned}
\text{scaled} &= (0.48, -3.38, 1.04, -0.65),\\
e^{\text{scaled}} &= (1.62, 0.03, 2.84, 0.52),
\end{aligned}
$$

which add up to 5.01. Dividing by that total gives the weights $(0.322, 0.007, 0.566, 0.105)$. "Fell" takes more than half its information from "on" and almost none from itself, because its query and its own key point in roughly opposite directions; attention has no built-in preference for the token itself. Its output is

$$
\begin{aligned}
&0.322\,\mathbf{v}_0 + 0.007\,\mathbf{v}_1 + 0.566\,\mathbf{v}_2 + 0.105\,\mathbf{v}_3\\
&= (0.500, 0.205, -0.996).
\end{aligned}
$$

The other rows are computed the same way. Figure 2 (left) shows the whole weight matrix; the token that keeps the most weight for itself is "roofs", with 0.457. The output of "fell" is a new vector for that token, mixed from the tokens it found relevant. Stacking such layers lets each token gather context from the whole sentence.

<NooralReplay topic="attention-sdpa" input="verify/nooral/rain-sdpa.json" label="Replay this example in Nooral" />

Nooral runs in the browser and sends nothing anywhere. The replay runs the same matrices step by step, from the rows of $X$ to the output of "fell".

<Quiz id="q1" />

## Why divide by √dₖ {#scaling}

Without the division the model still computes something sensible on paper, but it trains badly once $d_k$ is large. The reason is statistical. Suppose the entries of a query and a key are independent with mean 0 and variance 1, which is roughly what initialisation and layer normalisation produce. Then

$$
\begin{aligned}
\mathbf{q}\cdot\mathbf{k} &= \sum_{i=1}^{d_k} q_i k_i,\\
\operatorname{E}[q_i k_i] &= \operatorname{E}[q_i]\operatorname{E}[k_i] = 0,\\
\operatorname{Var}(q_i k_i) &= \operatorname{E}[q_i^2]\operatorname{E}[k_i^2] = 1,
\end{aligned}
$$

and since the $d_k$ products are independent, [their variances add](/probability-and-statistics-for-ml#expectation):

$$
\operatorname{Var}(\mathbf{q}\cdot\mathbf{k}) = d_k .
$$

The scores therefore spread with standard deviation $\sqrt{d_k}$: about 2 for $d_k = 4$ and 16 for $d_k = 256$. Dividing by $\sqrt{d_k}$ brings the spread back to 1 for every size.

Large scores are a problem because of the softmax's slope. With weights $p_j$ from scores $s_j$,

$$
\frac{\partial p_j}{\partial s_l} = p_j\bigl(\mathbb{1}[j = l] - p_l\bigr).
$$

When the scores spread widely, one weight is close to 1 and the rest close to 0, and every one of these derivatives is then close to 0. The softmax is **saturated**: the attention pattern is almost a hard lookup, and the gradient that should tell the queries and keys how to change it nearly vanishes. The program below measures both effects. For three sizes it draws 2000 queries with unit-variance entries, compares each with 8 keys, and reports the variance of the scores, the average largest weight in a row, and the average of $\sum_j p_j(1 - p_j)$, the total slope of each weight with respect to its own score.

```python title="scale.py"
import numpy as np

rng = np.random.default_rng(0)
n, rows = 8, 2000                                   # 8 keys per query, 2000 queries
def softmax(S):
    E = np.exp(S - S.max(axis=-1, keepdims=True))
    return E / E.sum(axis=-1, keepdims=True)

print(" d_k  var(q.k)  max weight     slope sum")
print("                raw  scaled   raw  scaled")
for dk in (4, 64, 256):
    q = rng.standard_normal((rows, 1, dk))
    k = rng.standard_normal((rows, n, dk))
    S = (q * k).sum(axis=-1)                        # rows x n dot products
    stats = []
    for P in (softmax(S), softmax(S / np.sqrt(dk))):
        stats.append((P.max(axis=1).mean(), (P * (1 - P)).sum(axis=1).mean()))
    (m0, g0), (m1, g1) = stats
    print(f"{dk:4d}  {S.var():8.1f}  {m0:.3f}  {m1:.3f}   {g0:.3f}  {g1:.3f}")
```

```text output-of="scale.py"
 d_k  var(q.k)  max weight     slope sum
                raw  scaled   raw  scaled
   4       4.0  0.524  0.342   0.606  0.774
  64      63.3  0.878  0.360   0.174  0.769
 256     259.1  0.936  0.360   0.091  0.769
```

The variance of the scores tracks $d_k$, as derived. Unscaled, the largest weight in a row climbs towards 1 as $d_k$ grows and the total slope falls from 0.606 to 0.091. Scaled, both stay put at every size: the softmax keeps working in its responsive middle range.

<NooralReplay topic="attention-scale" input="verify/nooral/scale-d128.json" label="Replay the scaling experiment in Nooral" />

The replay runs the same kind of experiment over more sizes and then shows one query at $d_k = 128$ whose raw scores give its best key a weight of 0.856, against 0.231 after scaling. Nooral draws its own random vectors, so its averages differ slightly from the program's.

> [!DEEPER] Going deeper
> - **Why not a learned temperature?** Any fixed scale would do if the weights adapted to it, but with unit-variance inputs a model with large unscaled scores starts saturated and may never leave. $1/\sqrt{d_k}$ makes the starting point the same at every width. The softmax temperature that [language models](/language-models-and-tokenization#sampling) use when sampling is the same knob applied at the output.
> - **Additive attention.** Bahdanau's attention scored a query and a key with a small network, $\mathbf{w}^{\top}\tanh(\mathbf{q}W_1 + \mathbf{k}W_2)$. Dot products do about as well and are a single matrix product, which is why the transformer uses them.

<Quiz id="q2" />

## Padding and causal masks {#masks}

Sometimes a query must not see certain keys. Attention handles this by setting those scores to $-\infty$ before the softmax. Since $e^{-\infty} = 0$, those weights come out exactly 0 and the softmax spreads the whole weight over the keys that remain. Setting the score to 0 would not work, because $e^0 = 1$ still gives that key a share.

A **padding mask** is needed because a batch is one rectangular tensor. If one sentence has 5 tokens and another 3, the shorter one gets 2 padding tokens. Without a mask, real tokens would attend to the pads and draw information from nothing. The padding mask sets every score in a pad's column to $-\infty$. The loss also skips the pad positions, so whatever the pads' own rows compute does not matter.

A **causal mask** is what a language model needs. Such a model learns to predict each next token from the ones before it. If position $i$ could attend to position $i + 1$, it would simply read the answer. The causal mask hides every key $j > i$, the entries above the diagonal of the $n \times n$ score matrix. For $n$ tokens that is $n(n - 1)/2$ of the $n^2$ scores, 6 of 16 for our sentence. The first token can attend only to itself, so its weight row is $(1, 0, 0, 0)$, and the last token sees everything, so its row does not change.

The causal mask has a second benefit. With it, the output at position $i$ depends only on tokens $0$ to $i$, so changing a later token leaves every earlier output exactly as it was. One forward pass over a training sequence therefore produces a prediction for every position at once, each of them honest. This is how a transformer trains on a whole text in parallel, while an RNN has to step through it.

Everything so far fits into one short function. The program computes $Q$, $K$ and $V$ for the worked example and runs scaled dot-product attention with and without the causal mask:

```python title="sdpa.py"
import numpy as np

X = np.array([[-0.2, 0.3, 1.2, 0.7],                # rain
              [-1.4, -0.1, 1.8, -0.3],              # fell
              [-0.3, -0.7, -0.4, 0.4],              # on
              [0.4, -0.4, 0.0, -0.9]])              # roofs
Wq = np.array([[-1, 0.1, 0.6], [-0.3, -0.2, 0], [0.3, -1.1, 0], [-1.3, -0.5, 0.8]])
Wk = np.array([[1, 0.1, -0.9], [-0.2, 0.5, 0.3], [-0.4, 0.3, -1.1], [-0.3, -1.4, -1.3]])
Wv = np.array([[-1.2, -0.4, 1.5], [-0.5, 0.4, -0.2], [0.5, 1.1, -0.7], [0, 0.2, -1.8]])

def attention(Q, K, V, causal=False):
    S = Q @ K.T / np.sqrt(K.shape[1])               # n x n scaled scores
    if causal:                                      # hide key j from query i when j > i
        S = np.where(np.triu(np.ones(S.shape, bool), 1), -np.inf, S)
    E = np.exp(S - S.max(axis=1, keepdims=True))    # softmax of each row, shifted for safety
    A = E / E.sum(axis=1, keepdims=True)
    return A, A @ V

Q, K, V = X @ Wq, X @ Wk, X @ Wv
A, out = attention(Q, K, V)
print("weights:\n", A.round(3))
print("output of 'fell':", out[1].round(3))
Ac, outc = attention(Q, K, V, causal=True)
print("causal weights:\n", Ac.round(3))
print("output of 'fell', causal:", outc[1].round(3))
```

```text output-of="sdpa.py"
weights:
 [[0.24  0.132 0.566 0.061]
 [0.322 0.007 0.566 0.105]
 [0.197 0.313 0.193 0.296]
 [0.236 0.133 0.175 0.457]]
output of 'fell': [ 0.5    0.205 -0.996]
causal weights:
 [[1.    0.    0.    0.   ]
 [0.979 0.021 0.    0.   ]
 [0.28  0.445 0.274 0.   ]
 [0.236 0.133 0.175 0.457]]
output of 'fell', causal: [ 0.73   1.676 -2.467]
```

The unmasked row of "fell" is the one worked by hand. Under the causal mask "fell" may look only at "rain" and itself, and its two scaled scores, 0.48 and −3.38, become the weights 0.979 and 0.021. The row of "roofs" is the same in both matrices. Subtracting each row's largest score before the exponential changes nothing mathematically, because [the softmax does not change](/logistic-regression-and-linear-classifiers#softmax) when the same number is added to every score, but it keeps $e^{s}$ from overflowing.

![Two 4 by 4 grids of attention weights with rows and columns labelled rain, fell, on, roofs. Left, no mask: rain 0.24, 0.13, 0.57, 0.06; fell 0.32, 0.01, 0.57, 0.10; on 0.20, 0.31, 0.19, 0.30; roofs 0.24, 0.13, 0.17, 0.46. Right, causal mask: the six cells above the diagonal are grey and hold 0; rain 1.00; fell 0.98, 0.02; on 0.28, 0.45, 0.27; roofs 0.24, 0.13, 0.17, 0.46. Darker cells carry more weight.](figures/weights.svg)

*Figure 2. The attention weights of "rain fell on roofs". Each row is one query and adds up to 1. The causal mask (right) removes the future, and the softmax spreads each row over what is left.*

> [!DEEPER] Going deeper
> - **A row with nothing left.** If every key of a row is masked, the softmax computes $0/0$ and returns NaN, which then spreads through the network. This happens, for example, with left padding under a causal mask: the first position of a padded sequence may see only itself, and it is a pad. Implementations either use a large negative number such as $-10^9$ in place of $-\infty$, so that the row becomes uniform, or detect such rows and set their output to 0.
> - **Masks combine.** A decoder trained on padded batches uses both masks; a score survives only if its key is a real token and not in the future. In code the masks are booleans joined with "or" before the single fill with $-\infty$.

> [!NOORAL] Practice in Nooral
> - [Scaled dot-product attention, matrix by matrix](nooral:lesson/tf-sdpa) builds the four matrices of a small sentence one step at a time.
> - [Why divide by √dₖ?](nooral:lesson/tf-scale) shows the score spread and the largest weight growing with $d_k$.
> - [Causal and padding masks](nooral:lesson/tf-masks) changes a later word and shows that earlier outputs stay fixed under the causal mask.
> - [Weights under a causal mask](nooral:exercise/tf-x-causal-weights) asks for a masked weight matrix and checks it.

<Quiz id="q3" />

## Multi-head attention {#multi-head}

One attention pattern answers one question per token, such as "which earlier noun does this pronoun refer to?". A token often needs several kinds of context at once: its subject, the word just before it, the start of the clause. **Multi-head attention** runs $h$ attentions side by side, each with its own small matrices, and joins their results:

$$
\begin{aligned}
Q_i &= XW_q^{(i)}, \quad K_i = XW_k^{(i)},\\
V_i &= XW_v^{(i)},\\
\text{head}_i &= \operatorname{Attention}(Q_i, K_i, V_i),\\
\operatorname{MHA}(X) &= \bigl[\text{head}_1, \dots, \text{head}_h\bigr]\,W_o .
\end{aligned}
$$

Each head uses $d_k = d_v = d/h$, so the $h$ outputs of width $d/h$ placed side by side have width $d$ again, and the $d \times d$ matrix $W_o$ mixes them. The output has the same shape as the input, $n \times d$. With $d = 512$ and $h = 8$, as in the original transformer, each head works with queries, keys and values of 64 numbers.

Splitting the width costs nothing extra. The query matrices of all heads together are one $d \times d$ matrix, and the same holds for keys and values, so the layer has four $d \times d$ matrices, $4d^2$ weights plus $4d$ biases if it uses biases: $4 \times 512^2 + 4 \times 512 = 1\,050\,624$ for $d = 512$. Computing the scores takes $h$ products of size $n \times (d/h)$ by $(d/h) \times n$, which is $n^2 d$ multiply-adds in total, the same as one head of full width. What the split buys is $h$ separate softmaxes, and so $h$ different attention patterns. In code the heads are not separate objects: the $n \times d$ matrix $Q$ is reshaped to $h \times n \times (d/h)$ and all heads run as one batched product.

Heads do specialise in trained models. In Nooral's tiny transformer that learns to reverse five digits, one head of the first layer puts almost all its weight on the exact digit each answer position must copy, while the other heads spread their weight more loosely. Switching that one head off ruins the answers, and switching off any other head changes almost nothing.

> [!DEEPER] Going deeper
> - **Fewer keys and values.** During generation every head's keys and values are kept in memory (the [key-value cache](#cost)). Multi-query attention gives all heads one shared key and value projection, and grouped-query attention shares one per group of heads. Both shrink the cache by the number of heads per group at a small cost in quality, and many recent language models use grouped-query attention.
> - **Do heads matter one by one?** Studies that remove heads from trained translation models found that many heads can be removed with little loss, while a few carry most of the work, as in the reverse model above.

<Quiz id="q4" />

## Word order: permutation equivariance and positional encodings {#positions}

Attention without a mask ignores word order completely. Shuffle the rows of $X$ with a permutation matrix $P$. Then $Q$, $K$ and $V$ become $PQ$, $PK$ and $PV$, and the scores become $PQK^{\top}P^{\top}$, the old scores with rows and columns shuffled in the same way. The row-wise softmax does not care in which order a row's entries come, so the weights are $PAP^{\top}$, and since $P^{\top}P = I$,

$$
PAP^{\top}\,PV = P\,(AV).
$$

The outputs are the old outputs, shuffled the same way as the inputs. A function with this property is **permutation-equivariant**. It means that "dog bites man" and "man bites dog" give the word "dog" the same output vector in both sentences, which no language model can accept. The causal mask breaks this symmetry partly, because position $i$ sees exactly $i + 1$ tokens, and decoders trained with no position vectors do pick up some sense of position from it. An encoder has no such help, and in practice almost every model adds positions explicitly.

The fix is to add to each token's embedding a vector that depends on its position $p$. The original transformer used fixed **sinusoidal encodings**. For width $d$ and $i = 0, 1, \dots, d/2 - 1$,

$$
\begin{aligned}
\operatorname{PE}(p, 2i) &= \sin\bigl(p / 10000^{2i/d}\bigr),\\
\operatorname{PE}(p, 2i + 1) &= \cos\bigl(p / 10000^{2i/d}\bigr).
\end{aligned}
$$

Each pair of dimensions is a sine and cosine at one frequency, like the hands of a clock turning at different speeds. The first pair turns once every $2\pi \approx 6.28$ positions; the wavelengths grow geometrically up to almost $2\pi \times 10000$ for the last pair, so no two positions within any practical length get the same vector. For $d = 4$, position 1 gets

$$
\begin{aligned}
\operatorname{PE}(1) &= (\sin 1, \cos 1, \sin 0.01, \cos 0.01)\\
&= (0.8415, 0.5403, 0.0100, 1.0000).
\end{aligned}
$$

![Three waves over positions 0 to 40: the sinusoidal encoding's dimension 0 (sine, wavelength 6.28), dimension 4 (wavelength 19.9) and dimension 8 (wavelength 62.8), all for width 32. The first oscillates quickly, the last has not completed one cycle by position 40.](figures/sinusoids.svg)

*Figure 3. Three columns of the sinusoidal encoding for width 32. Read across at one position, the columns form a pattern no other position repeats.*

The sinusoids have a useful property. For each frequency $\omega$, the pair $(\sin\omega(p+k), \cos\omega(p+k))$ is the pair $(\sin\omega p, \cos\omega p)$ rotated by the angle $\omega k$, so $\operatorname{PE}(p + k)$ is a fixed linear function of $\operatorname{PE}(p)$ that does not depend on $p$. The query and key matrices can learn that rotation, which lets a head look a fixed number of tokens back wherever it stands. A consequence is that the dot product of two positions' encodings, $\sum_i \cos\bigl(k/10000^{2i/d}\bigr)$, depends only on their distance $k$ (and not on its sign). The program below checks this, then shows that attention alone is permutation-equivariant and that adding positions breaks the symmetry.

```python title="posenc.py"
import numpy as np

def sinusoids(n, d):                                # n positions, width d (even)
    angle = np.arange(n)[:, None] / 10000 ** (np.arange(0, d, 2) / d)
    PE = np.zeros((n, d))
    PE[:, 0::2], PE[:, 1::2] = np.sin(angle), np.cos(angle)
    return PE

def attend(X, W):                                   # one head with Wq = Wk = Wv = W, to keep it short
    Q = K = V = X @ W
    S = Q @ K.T / np.sqrt(W.shape[1])
    E = np.exp(S - S.max(axis=1, keepdims=True))
    return E / E.sum(axis=1, keepdims=True) @ V

print("PE(1), d = 4:", sinusoids(2, 4)[1].round(4))
PE = sinusoids(40, 32)
print(f"d = 32: PE(2).PE(6) = {PE[2] @ PE[6]:.4f}, PE(14).PE(18) = {PE[14] @ PE[18]:.4f}, "
      f"PE(5).PE(5) = {PE[5] @ PE[5]:.4f}")
rng = np.random.default_rng(0)
X, W = rng.standard_normal((5, 8)), rng.standard_normal((8, 8))
perm = [3, 0, 4, 1, 2]                              # a shuffle of the 5 rows
print("shuffled rows in, same rows shuffled out:", np.allclose(attend(X[perm], W), attend(X, W)[perm]))
P = sinusoids(5, 8)                                 # positions stay in place when the words move
print("the same with positions added:", np.allclose(attend(X[perm] + P, W), attend(X + P, W)[perm]))
```

```text output-of="posenc.py"
PE(1), d = 4: [0.8415 0.5403 0.01   1.    ]
d = 32: PE(2).PE(6) = 11.6615, PE(14).PE(18) = 11.6615, PE(5).PE(5) = 16.0000
shuffled rows in, same rows shuffled out: True
the same with positions added: False
```

Positions 2 and 6 are as similar as positions 14 and 18, both pairs 4 apart, and each position's dot product with itself is $d/2 = 16$, because every sine-cosine pair contributes $\sin^2 + \cos^2 = 1$.

<NooralReplay topic="transformer-positions" input="verify/nooral/positions-d32.json" label="Replay the encodings in Nooral" />

The other common choice is **learned position embeddings**: a table with one trainable row per position, up to a maximum length, added just like the sinusoids. BERT and GPT-2 use them, and the original paper found that the two choices gave nearly the same results. Learned rows can fit whatever the task needs, but there is no row for a position beyond the longest training sequence, while the sinusoids are defined for every position.

> [!DEEPER] Going deeper
> - **Relative positions.** Most recent language models put position information into the scores instead of the embeddings. Rotary position embeddings (RoPE) rotate each pair of query and key dimensions by an angle proportional to the position, so $\mathbf{q}_i\cdot\mathbf{k}_j$ depends on the positions only through $i - j$. ALiBi adds to each score a penalty that grows linearly with the distance. Both tend to cope better than learned rows with sequences longer than those seen in training.
> - **When equivariance is wanted.** For a set of objects with no order, such as the points of a point cloud or the nodes of a graph, permutation equivariance is exactly right, and attention is used without positions. [Graph neural networks](/graph-neural-networks) build on the same idea.

> [!NOORAL] Practice in Nooral
> - [Tokens and positions](nooral:lesson/tf-tokens) looks up embedding rows and adds the position rows of a small trained model.
> - [Multi-head attention: what each head does](nooral:lesson/tf-heads) shows the heads of the reverse model side by side and switches each one off.
> - [A sinusoidal position vector](nooral:exercise/tf-x-sinusoid) asks for the encoding of one position by hand and checks it.
> - [Shuffled words, no positions](nooral:exercise/tf-x-order) asks what attention without positions does with a reordered sentence.

<Quiz id="q5" />

## The transformer block {#block}

Attention mixes information between positions. A transformer block wraps it with three more parts so that many blocks can be stacked and trained: a **residual connection** around each sublayer, **layer normalisation** before each sublayer, and a position-wise **feed-forward** layer. Most current models use the **pre-norm** arrangement:

$$
\begin{aligned}
H &= X + \operatorname{MHA}\bigl(\operatorname{LN}(X)\bigr),\\
Y &= H + \operatorname{FFN}\bigl(\operatorname{LN}(H)\bigr).
\end{aligned}
$$

![A transformer block drawn bottom to top. The input X, n × d, goes up a straight line, the residual stream. A branch leaves it, passes through LayerNorm and multi-head attention (with the causal mask in a decoder), and is added back at a plus node. A second branch passes through LayerNorm and the feed-forward layer, d to 4d to d with GELU, and is added back at a second plus node. The output Y has the same shape n × d, so blocks stack.](figures/block.svg)

*Figure 4. A pre-norm transformer block. Each sublayer reads a normalised copy of the residual stream and adds its result back.*

**Residual connections.** Each sublayer computes a change that is added to its input. The running sum, the **residual stream**, carries information from the embedding to the output, and the gradient of the loss reaches every block directly through the additions, which is the same reason [residual networks](/cnns-the-eyes-of-ml#residual) can be very deep. For the additions to work, every sublayer must return the shape it received, $n \times d$.

**Layer normalisation**, introduced in [training deep networks](/training-deep-networks#normalisation), rescales each token's vector over its own $d$ features:

$$
\operatorname{LN}(\mathbf{x}) = \boldsymbol{\gamma} \odot \frac{\mathbf{x} - \mu}{\sqrt{\sigma^2 + \varepsilon}} + \boldsymbol{\beta},
$$

where $\mu$ and $\sigma^2$ are the mean and variance of the $d$ entries of $\mathbf{x}$, and $\boldsymbol{\gamma}$ and $\boldsymbol{\beta}$ are learned. For $\mathbf{x} = (1, 1, 3, 3)$ the mean is 2 and the variance 1, so with $\boldsymbol{\gamma} = \mathbf{1}$, $\boldsymbol{\beta} = \mathbf{0}$ and a tiny $\varepsilon$ the result is $(-1, -1, 1, 1)$. Transformers use layer normalisation where convolutional networks use [batch normalisation](/training-deep-networks#normalisation), because batch statistics fit sequences badly. During training they would mix tokens from different sequences and from padding and change with each batch's lengths and contents, so the running averages that batch normalisation switches to at inference describe the data poorly. Layer normalisation treats each token on its own, so it behaves identically in training and in use.

**The feed-forward layer** is a small two-layer network applied to every position separately, with the same weights at each position:

$$
\operatorname{FFN}(\mathbf{x}) = \operatorname{GELU}(\mathbf{x}W_1 + \mathbf{b}_1)\,W_2 + \mathbf{b}_2 .
$$

$W_1$ widens the vector from $d$ to $d_{\text{ff}}$, usually $4d$, and $W_2$ narrows it back. The original transformer used ReLU; most later models use GELU, a smooth version of ReLU, or a variant of it. Attention moves information between positions, and the feed-forward layer then works on what each position has gathered. It holds about two thirds of a block's weights.

**Pre-norm against post-norm.** The original transformer put the normalisation after the addition: $H = \operatorname{LN}(X + \operatorname{MHA}(X))$, and the same for the feed-forward layer. In this **post-norm** form every gradient passes through a normalisation at every block, and deep stacks train only with a [learning-rate warm-up](/gradient-descent-and-optimizers#schedules) and care. Pre-norm leaves the residual stream untouched, so a clean path runs from the loss to the first layer and deep models train stably. GPT-2 moved to pre-norm in 2019, and pre-norm models add one final layer normalisation after the last block.

**Problem.** Count the learned numbers of one pre-norm block with $d = 512$, $h = 8$ heads and $d_{\text{ff}} = 2048$, the sizes of the original base transformer. Every linear map has a bias.

> [!SOLUTION] Show solution
>
> 1. Attention has four $d \times d$ matrices ($W_q$, $W_k$, $W_v$ and $W_o$, each covering all heads) and four bias vectors:
>
>    $$
>    4 \times 512^2 + 4 \times 512 = 1\,050\,624 .
>    $$
>
>    The number of heads does not appear, because the heads only split these matrices.
>
> 2. The feed-forward layer has $W_1$ ($512 \times 2048$), $\mathbf{b}_1$ (2048), $W_2$ ($2048 \times 512$) and $\mathbf{b}_2$ (512):
>
>    $$
>    \begin{aligned}
>    &2 \times 512 \times 2048 + 2048 + 512\\
>    &= 2\,099\,712 .
>    \end{aligned}
>    $$
>
> 3. Each of the two layer normalisations has $\boldsymbol{\gamma}$ and $\boldsymbol{\beta}$ of length 512, so together $4 \times 512 = 2048$.
>
> 4. The block holds
>
>    $$
>    \begin{aligned}
>    &1\,050\,624 + 2\,099\,712 + 2048\\
>    &= 3\,152\,384
>    \end{aligned}
>    $$
>
>    numbers, two thirds of them in the feed-forward layer. In general a block has about $12d^2$ weights.

<Quiz id="q6" />

## Encoders, decoders and cross-attention {#encoder-decoder}

The same block makes three kinds of model, which differ in their masks and in where the keys and values come from.

- An **encoder** uses self-attention with no causal mask, so every output depends on the whole input. It suits tasks that read a finished text: classification, tagging, retrieval. BERT (2018) is a stack of encoder blocks trained to fill in hidden words.
- A **decoder** uses the causal mask, so each position sees only the past and the model can generate text one token at a time. The GPT models are stacks of decoder blocks trained to predict the next token. With no encoder to attend to, such a block is exactly the block of the previous section with a causal mask.
- An **encoder-decoder** model, the original transformer, reads the input with an encoder and writes the output with a decoder whose blocks have a third sublayer, **cross-attention**, between self-attention and the feed-forward layer.

In cross-attention the queries come from the decoder and the keys and values from the encoder's final output $E$:

$$
Q = H_{\text{dec}}W_q, \quad K = EW_k, \quad V = EW_v .
$$

If the source sentence has 7 tokens and the decoder has written 5, the weight matrix is $5 \times 7$: each target position spreads its attention over the source positions. It is the alignment that Bahdanau's translator learned, now in every decoder block. Cross-attention needs no causal mask, because the whole source is known before decoding starts; only the decoder's own self-attention is masked.

Training and generation differ. During training the whole target sentence is known, so the decoder receives it shifted by one position and predicts every next token in one pass, the [teacher forcing](/rnns-neural-nets-in-time#seq2seq) of RNNs made parallel by the causal mask. During generation the model has only its own earlier outputs, so it must run once per new token. That loop is where the cost of attention shows, and the next section deals with it.

> [!NOORAL] Practice in Nooral
> - [The feed-forward layer](nooral:lesson/tf-ffn) follows one position through the widening, the GELU and the narrowing.
> - [Residual connections and layer normalisation](nooral:lesson/tf-resnorm) shows the residual stream and the normalised copy each sublayer reads.
> - [The whole block, traced](nooral:lesson/tf-block) runs one position of a trained model through a block, ending with its prediction.
> - [Encoder against decoder](nooral:lesson/tf-encdec) changes the last token and shows which outputs move with and without the causal mask.

<Quiz id="q7" />

## The cost of attention and the key-value cache {#cost}

For a sequence of $n$ tokens and width $d$, one attention layer does three kinds of work. The projections to $Q$, $K$, $V$ and back through $W_o$ cost $4nd^2$ multiply-adds. The scores $QK^{\top}$ cost $n^2 d$, and the weighted sum $AV$ another $n^2 d$. The feed-forward layer with $d_{\text{ff}} = 4d$ adds $8nd^2$. Everything grows linearly with $n$ except the two products with the $n \times n$ weight matrix, which grow with its square; they dominate once $2n^2d > 12nd^2$, that is for $n > 6d$. The weights also take memory: each head of each layer holds $n^2$ of them, a million for $n = 1000$ and a hundred million for $n = 10\,000$. This quadratic cost is why language models have a maximum context length.

An RNN costs only about $nd^2$ per layer, but its $n$ steps run one after another, and information between positions $i$ and $j$ passes through $|i - j|$ steps. In attention every pair of positions is one step apart, and all the work is matrix products that a GPU runs in parallel. For the lengths and hardware of practice that trade wins.

**The key-value cache.** A decoder generates one token at a time and feeds each new token back in. Run naively, it would recompute the whole sequence for every new token. Under the causal mask, however, the keys and values of earlier positions never change when later tokens arrive, because each depends only on its own position and the ones before it. So the model computes them once and keeps them, per layer, in a **key-value cache**. For each new token it computes only that token's query, key and value, appends the key and value to the cache, and attends with the one new query to all cached keys. The work per new token drops from a whole pass over the sequence to one row per layer, whose attention costs about $nd$. [Language models](/language-models-and-tokenization#kv-cache) count this saving for text generation.

In Nooral's reversing transformer the prompt is 6 tokens, five digits and a separator. The model reads them once (the **prefill**), then feeds back four of its five answer digits one by one. With the cache each layer computes $6 + 4 = 10$ rows of queries, keys and values. Recomputing the sequence for every answer digit would cost $6 + 7 + 8 + 9 + 10 = 40$ rows per layer, and the gap grows with the square of the length.

<NooralReplay topic="kv-cache-attention" input="verify/nooral/kv-reverse.json" label="Replay the cache in Nooral" />

The cache costs memory instead: for every layer and every position, one key and one value of width $d$, so $2Ln d$ numbers for $L$ layers and $n$ positions. A model with 12 layers of width 768 holding 1024 positions caches $2 \times 12 \times 1024 \times 768 = 18\,874\,368$ numbers, 72 MiB at 4 bytes each, for every sequence it serves. For large models and long contexts the cache, more than the weights, often limits how many requests a server can handle at once, which is why multi-query and grouped-query attention shrink it.

> [!DEEPER] Going deeper
> - **Memory-aware attention.** FlashAttention (2022) computes exact attention in tiles that fit in a GPU's fast on-chip memory and never stores the full $n \times n$ weight matrix, using a running maximum and sum for the softmax. The arithmetic is still quadratic, but the memory becomes linear in $n$ and the speed is limited far less by memory traffic.
> - **Cheaper patterns.** Sliding-window attention lets each token see only the last $w$ tokens, at cost $nwd$. Sparse and linear-attention variants approximate the full pattern in less than quadratic time, usually with some loss in quality.

> [!NOORAL] Practice in Nooral
> - [The key-value cache](nooral:lesson/tf-kv) generates the reversed digits with the cache filling up row by row.
> - [Training a small transformer](nooral:lesson/tf-train) trains the reversing model and shows the loss and the answers improving.
> - [How big does the cache get?](nooral:exercise/tf-x-kv-memory) asks for the size of a cache from a model's layers, width and context, and checks it.
> - [The workflow canvas](nooral:page/canvas) has a sample workflow that trains a two-head transformer on short messages; compare it with the LSTM sample on the same messages.

<Quiz id="q8" />

## One transformer block in PyTorch {#pytorch}

The final program writes the block of this chapter as a PyTorch module with a causal mask and checks its attention against the NumPy function on the same matrices. The module has width $d = 4$ and one head with $d_k = 3$, so that the chapter's $W_q$, $W_k$ and $W_v$ can be loaded into it; the output matrix $W_o$ maps the head back to width 4 for the residual connection. The heart of the program is the module:

```python id="block-core"
class Block(nn.Module):                   # pre-norm: x + attn(norm(x)), then x + ffn(norm(x))
    def __init__(self, d=4, dk=3):
        super().__init__()
        self.q, self.k, self.v = (nn.Linear(d, dk, bias=False) for _ in range(3))
        self.o = nn.Linear(dk, d)         # back to width d for the residual
        self.norm1, self.norm2 = nn.LayerNorm(d), nn.LayerNorm(d)
        self.ffn = nn.Sequential(nn.Linear(d, 4 * d), nn.GELU(), nn.Linear(4 * d, d))

    def attend(self, h):                  # causal scaled dot-product attention
        S = self.q(h) @ self.k(h).T / self.q.out_features ** 0.5
        future = torch.ones_like(S, dtype=torch.bool).triu(1)
        A = torch.softmax(S.masked_fill(future, float("-inf")), dim=-1)
        return A, A @ self.v(h)

    def forward(self, x):
        x = x + self.o(self.attend(self.norm1(x))[1])
        return x + self.ffn(self.norm2(x))
```

The full program loads the chapter's matrices, compares the causal weights with NumPy's, compares the attention output with PyTorch's built-in fused function `F.scaled_dot_product_attention`, runs the whole block, and checks that a backward pass reaches every weight.

<details><summary>Full program</summary>

```python title="torch_block.py"
import numpy as np
import torch
import torch.nn.functional as F
from torch import nn

torch.manual_seed(0)
torch.use_deterministic_algorithms(True)
torch.set_num_threads(1)
X = [[-0.2, 0.3, 1.2, 0.7], [-1.4, -0.1, 1.8, -0.3], [-0.3, -0.7, -0.4, 0.4], [0.4, -0.4, 0.0, -0.9]]
W = {"q": [[-1, 0.1, 0.6], [-0.3, -0.2, 0], [0.3, -1.1, 0], [-1.3, -0.5, 0.8]],
     "k": [[1, 0.1, -0.9], [-0.2, 0.5, 0.3], [-0.4, 0.3, -1.1], [-0.3, -1.4, -1.3]],
     "v": [[-1.2, -0.4, 1.5], [-0.5, 0.4, -0.2], [0.5, 1.1, -0.7], [0, 0.2, -1.8]]}

class Block(nn.Module):                   # pre-norm: x + attn(norm(x)), then x + ffn(norm(x))
    def __init__(self, d=4, dk=3):
        super().__init__()
        self.q, self.k, self.v = (nn.Linear(d, dk, bias=False) for _ in range(3))
        self.o = nn.Linear(dk, d)         # back to width d for the residual
        self.norm1, self.norm2 = nn.LayerNorm(d), nn.LayerNorm(d)
        self.ffn = nn.Sequential(nn.Linear(d, 4 * d), nn.GELU(), nn.Linear(4 * d, d))

    def attend(self, h):                  # causal scaled dot-product attention
        S = self.q(h) @ self.k(h).T / self.q.out_features ** 0.5
        future = torch.ones_like(S, dtype=torch.bool).triu(1)
        A = torch.softmax(S.masked_fill(future, float("-inf")), dim=-1)
        return A, A @ self.v(h)

    def forward(self, x):
        x = x + self.o(self.attend(self.norm1(x))[1])
        return x + self.ffn(self.norm2(x))

block, x = Block(), torch.tensor(X)
with torch.no_grad():
    for name in "qkv":                    # nn.Linear stores its matrix transposed
        getattr(block, name).weight.copy_(torch.tensor(W[name]).T)
    A, out = block.attend(x)
    q, k, v = block.q(x), block.k(x), block.v(x)
    fused = F.scaled_dot_product_attention(q, k, v, is_causal=True)
Xn = np.array(X)                          # the NumPy reference: softmax(QK^T / sqrt(3)) with the mask
S = (Xn @ np.array(W["q"])) @ (Xn @ np.array(W["k"])).T / np.sqrt(3)
S[np.triu_indices(4, 1)] = -np.inf
An = np.exp(S - S.max(axis=1, keepdims=True))
An /= An.sum(axis=1, keepdims=True)
print("weights of 'fell':", [round(w, 4) for w in A[1].tolist()])
print(f"largest difference from NumPy: {np.abs(A.numpy() - An).max():.0e}")
print("fused kernel agrees:", torch.allclose(out, fused, atol=1e-6))
y = block(x)
y.sum().backward()
print("block output shape:", tuple(y.shape))
print("parameters:", sum(p.numel() for p in block.parameters()))
print("every weight has a gradient:", all(p.grad is not None for p in block.parameters()))
```

</details>

```text output-of="torch_block.py"
weights of 'fell': [0.9794, 0.0206, 0.0, 0.0]
largest difference from NumPy: 6e-08
fused kernel agrees: True
block output shape: (4, 4)
parameters: 216
every weight has a gradient: True
```

The causal weights of "fell" are the 0.979 and 0.021 of the NumPy program, and the largest difference over the whole weight matrix, $6 \times 10^{-8}$, is the rounding of PyTorch's default single precision. The fused function gives the same output; it is the one to use in real models, because it picks a memory-efficient kernel such as FlashAttention when the hardware allows. The block maps a $4 \times 4$ input to a $4 \times 4$ output, so blocks can be stacked, and its 216 parameters are the counts of the [block section](#block) at this small size: $3 \times 12 = 36$ for the three projections, $12 + 4 = 16$ for $W_o$ and its bias, $2 \times 8 = 16$ for the two layer normalisations, and $80 + 68 = 148$ for the feed-forward layer from 4 to 16 and back.

A few details of PyTorch's own modules are worth knowing before using them:

- `nn.MultiheadAttention` expects (sequence, batch, feature) tensors unless it is created with `batch_first=True`, and it returns the attention weights averaged over the heads unless told otherwise.
- The two APIs read boolean masks in opposite ways. In `nn.MultiheadAttention` a `True` entry is a position that may not be attended to; in `F.scaled_dot_product_attention` a `True` entry is one that takes part. Mixing them up silently inverts the mask.
- `nn.TransformerEncoderLayer` is post-norm by default; `norm_first=True` gives the pre-norm block of this chapter.

A decoder-only stack of these blocks, with an embedding table at the bottom and a linear layer and softmax over the vocabulary at the top, is a GPT-style language model. [Language models and tokenisation](/language-models-and-tokenization) builds one: it turns text into tokens, trains the stack to predict the next token, measures it with perplexity, and generates text with the key-value cache and sampling.
