---
title: "Language Models: Embeddings, Tokenisation, Next-Token Prediction and Sampling"
slug: "language-models-and-tokenization"
date: "2026-12-14"
updated: "2026-12-14"
description: "A language model gives every possible next token a probability. This chapter builds one from the ground up: word vectors, byte-pair encoding, counting models, cross-entropy and perplexity, a tiny GPT trained in PyTorch, the ways text is sampled from it, and how a predictor is turned into an assistant."
tags: [machine-learning, language-models, embeddings, word2vec, tokenization, bpe, gpt, perplexity, sampling, rlhf, pytorch]
series: "Machine Learning with Python"
series_order: 29
teaches: [one-hot-vs-embeddings, word2vec-skipgram-negative-sampling, embedding-analogies, byte-pair-encoding, tokenization, ngram-language-model, next-token-prediction, cross-entropy-perplexity, decoder-only-gpt, training-a-tiny-gpt, scaling-laws-idea, greedy-temperature-sampling, top-k-top-p, kv-cache-generation, pretraining-finetuning, instruction-tuning, preference-tuning-rlhf-dpo, in-context-learning, hallucination-and-bias, pytorch-char-language-model]
mentions: [cross-entropy, entropy, kl-divergence, maximum-likelihood-estimation, softmax, sigmoid-function, cosine-similarity, bag-of-words, laplace-smoothing, gradient-checking, attention-mechanism, scaled-dot-product-attention, attention-masks-padding-causal, transformer-block, positional-encoding-sinusoidal-learned, kv-cache, teacher-forcing, layer-normalization, adamw, early-stopping, overfitting-underfitting, policy-gradient-theorem, pca-covariance-eigendecomposition]
prerequisites: [attention-and-transformers, probability-and-statistics-for-ml, neural-nets-the-talk-of-the-town, training-deep-networks]
merged_from: []
---

A language model does one thing: given the text so far, it gives every token in its vocabulary a probability of coming next. Generating text is a loop around that single step. Pick a token from the distribution, append it, and ask again. This chapter builds the parts of that loop in order: tokens, vectors for them, a network trained to put high probability on what really comes next, and a rule for picking. It ends with how such a predictor is tuned into an assistant, and where it fails.

**Prerequisites:** the transformer block and its causal mask from [attention and transformers](/attention-and-transformers), entropy and cross-entropy from [probability and statistics](/probability-and-statistics-for-ml#entropy), and the gradient check from [neural networks](/neural-nets-the-talk-of-the-town#gradient-check) and the [training loop](/training-deep-networks#pytorch).

## Words as vectors {#embeddings}

A network computes with numbers, so every word or token must first become a vector. The simplest choice is the **one-hot** vector. Number the words of a vocabulary of size $V$ from $0$ to $V-1$, and code word $i$ as a vector of $V$ zeros with a single 1 at position $i$. With five words, word 2 is $(0, 0, 1, 0, 0)$.

One-hot vectors carry no meaning. Every word is at the same distance from every other word, because two different one-hot vectors differ in exactly two places:

$$
\lVert e_i - e_j \rVert = \sqrt{1^2 + 1^2} = \sqrt{2} \approx 1.414.
$$

Their dot product is 0, so "cat" is as far from "dog" as from "the". They are also long: a vocabulary of 50,000 words needs vectors of 50,000 numbers.

An **embedding** replaces the one-hot vector by a short dense vector learned from data. The vectors sit in a table $E$ with one row per word, of shape $V \times d$, where $d$ is a few dozen to a few thousand. Looking up word $i$ means taking row $i$ of $E$, which is the same as multiplying the one-hot vector by the table, $e_i^\top E = E_{i,:}$. With $V = 5$, $d = 3$ and row 2 of $E$ equal to $(0.2, -0.5, 0.9)$, the lookup of word 2 returns $(0.2, -0.5, 0.9)$. In practice no multiplication is done: an embedding layer indexes a table, and its gradient touches only the rows of words in the batch.

The table is trained like any other weight. Words used in similar places end up with similar rows, so "cat" and "dog" can be close while "cat" and "the" are far apart. Similarity is measured by the [cosine](/linear-algebra-and-calculus-for-ml#vectors) of the angle between two vectors, $\cos(a, b) = a \cdot b / (\lVert a \rVert \lVert b \rVert)$, which ignores their lengths.

<Quiz id="q1" />

## word2vec: learning vectors from neighbouring words {#word2vec}

The distributional idea says that a word is characterised by the company it keeps: words that appear between the same neighbours tend to mean similar things. **word2vec** turns that idea into a prediction task. Its **skip-gram** form slides over a text, takes each word as a centre and asks the model to predict the words within a window around it.

In "the cat sat on the mat" with a window of 2, the centre "sat" has the context words "the", "cat", "on" and "the". Each word gives one (centre, context) pair per neighbour in the window, 18 pairs in all.

The model keeps two tables: an input vector $v_w$ for each word as a centre, and an output vector $u_w$ for each word as a context. A full softmax over all $V$ words for every pair would cost $V$ dot products. **Negative sampling** replaces it by a cheaper question: is this pair real, or was the context word drawn at random? For a real pair $(c, o)$ and $k$ random "negative" words $n_1, \dots, n_k$, the loss is

$$
\begin{aligned}
L = &-\ln \sigma(u_o \cdot v_c)\\
&- \textstyle\sum_{j=1}^{k} \ln \sigma(-u_{n_j} \cdot v_c),
\end{aligned}
$$

where $\sigma$ is the sigmoid. The first term pushes the real context's vector towards the centre's, and the second pushes the random ones away. Each pair now costs $1 + k$ dot products, and $k$ is between 2 and 20 in practice.

**The gradient.** Using $\frac{d}{dx} \ln \sigma(x) = 1 - \sigma(x)$ and $\sigma(-x) = 1 - \sigma(x)$, the gradient with respect to the centre vector is

$$
\begin{aligned}
\frac{\partial L}{\partial v_c} = {}&(\sigma(u_o \cdot v_c) - 1)\, u_o\\
&+ \textstyle\sum_{j} \sigma(u_{n_j} \cdot v_c)\, u_{n_j},
\end{aligned}
$$

and by the same steps $\partial L / \partial u_o = (\sigma(u_o \cdot v_c) - 1)\, v_c$ and $\partial L / \partial u_{n_j} = \sigma(u_{n_j} \cdot v_c)\, v_c$. A real pair the model already scores high, with $\sigma(u_o \cdot v_c)$ near 1, contributes almost nothing; a negative the model wrongly scores high is pushed away hardest. The program below checks the gradient of $v_c$ against central differences, with $d = 4$ and $k = 3$ random vectors: the two differ by at most about $2 \times 10^{-11}$.

<details><summary>Full program: the gradient check</summary>

```python title="sgns_grad.py"
import numpy as np

rng = np.random.default_rng(0)
d, k = 4, 3
v = rng.normal(size=d)            # centre word (input table)
u = rng.normal(size=d)            # the true context word (output table)
U = rng.normal(size=(k, d))       # k sampled negative words (output table)
sig = lambda x: 1 / (1 + np.exp(-x))

def loss(v):
    return -np.log(sig(u @ v)) - np.sum(np.log(sig(-U @ v)))

grad = (sig(u @ v) - 1) * u + sig(U @ v) @ U      # the derived gradient
h = 1e-5
num = np.array([(loss(v + h * e) - loss(v - h * e)) / (2 * h) for e in np.eye(d)])
print(f"loss {loss(v):.4f}")
print("analytic ", np.round(grad, 6))
print("numerical", np.round(num, 6))
print(f"largest difference {np.max(np.abs(grad - num)):.1e}")
```

```text output-of="sgns_grad.py"
loss 2.0718
analytic  [-1.015825 -0.882495 -0.722912  0.160645]
numerical [-1.015825 -0.882495 -0.722912  0.160645]
largest difference 2.0e-11
```

</details>

The negatives are drawn from the word frequencies raised to the power $3/4$ and renormalised. The power flattens the distribution so that rare words are drawn more often than their share. With two words of frequencies 0.9 and 0.1, the powers are $0.9^{3/4} = 0.924$ and $0.1^{3/4} = 0.178$, so the rare word is drawn with probability 0.161 instead of 0.1.

> [!DEEPER] Going deeper
> word2vec has a second form, CBOW (continuous bag of words), which predicts the centre from the average of its context vectors; it trains faster and does slightly worse on rare words. Skip-gram with negative sampling has a neat interpretation: at its optimum, $u_o \cdot v_c$ equals the pointwise mutual information $\ln \frac{P(c, o)}{P(c)P(o)}$ minus $\ln k$, so the method implicitly factorises a shifted PMI matrix of word co-occurrences, which ties it to the matrix factorisations of [PCA and SVD](/pca-and-dimensionality-reduction#svd). GloVe fits co-occurrence counts directly. All of these give one vector per word type, so "bank" gets the same vector beside a river and in a city; the vectors inside a transformer are contextual and solve that problem.

### Analogies and nearest neighbours {#analogies}

Trained vectors show structure. A word's nearest neighbours by cosine are words used in the same way, and differences between vectors can carry a relation. In the classic example, the step from "man" to "woman" is roughly the same as the step from "king" to "queen", so

$$
\text{king} - \text{man} + \text{woman} \approx \text{queen}.
$$

To answer "man is to woman as king is to what?", compute $b - a + c$ and return the word whose vector has the largest cosine with it, leaving out $a$, $b$ and $c$ themselves (otherwise "king" usually wins).

![Four points on a plane: man at the lower left, woman above it, king at the lower right and queen above king. Two equal arrows labelled woman − man run upward, one from man to woman and one from king to a ring that lands on queen. A dashed arrow joins man to king, and another joins woman to queen, so the four points form a parallelogram.](figures/analogy.svg)

*Figure 1. An analogy as vector arithmetic. The same step that leads from "man" to "woman" leads from "king" to the point nearest "queen".*

Nooral trains word2vec on its own text, with 88 words and 16 numbers per word, and draws the result as a map. The nearest words to king + woman − man are queen (0.94), princess (0.78) and prince (0.78). Nooral runs in the browser and sends nothing anywhere.

<NooralReplay topic="word2vec-map" input="verify/nooral/word2vec-map.json" label="Replay this analogy in Nooral" />

Analogies are fragile. They work for a few frequent relations (gender, country and capital, verb tense) and fail often for others, and the winner often wins by a small margin. They also expose what the text taught: vectors trained on news articles complete "man is to computer programmer as woman is to ..." with "homemaker". The vectors copy the associations of their data, and any system using them inherits them.

> [!NOORAL] Practice in Nooral
> - [One-hot vectors and embedding tables](nooral:lesson/sq-onehot) compares the two codings and looks up rows of a table.
> - [word2vec: learning from neighbouring words](nooral:lesson/sq-w2v) trains the vectors and shows the pairs each centre word makes.
> - [Reading an analogy](nooral:exercise/sq-x-analogy) gives the cosines of an analogy query and asks which word answers it.

## Tokenisation and byte-pair encoding {#tokenization}

Before any vector is looked up, text must be cut into **tokens**. Whole words are a poor choice. The vocabulary becomes huge, every new name or misspelling is unknown, and "run", "runs" and "running" share nothing. Single characters solve those problems but make sequences long, and the cost of attention grows with the square of the length. Modern models use **subwords**: common words are single tokens, rarer words are split into a few common pieces.

**Byte-pair encoding** (BPE) learns the pieces from a text. It starts with single characters as tokens and repeats one step: count every pair of neighbouring tokens in the text, and merge the commonest pair into a new token everywhere it occurs. Each merge adds one token to the vocabulary and shortens the text. Pairs are counted inside words only, and a word keeps the space before it, so " the" and "the" are different pieces. When two pairs are equally common, the one that sorts first wins, which makes training deterministic.

```python title="bpe.py"
import re
from collections import Counter

text = "the pot, the pan, the pen and ten hens."
chunks = re.findall(r" ?[a-z]+| ?[^a-z ]+", text)   # words keep their leading space
split = {w: list(w) for w in chunks}                # each chunk starts as characters

def merge(symbols, a, b):
    out = []
    for s in symbols:
        if out and out[-1] == a and s == b:
            out[-1] = a + b
        else:
            out.append(s)
    return out

print("start:", len(text), "tokens")
for step in range(1, 5):
    pairs = Counter(p for w in chunks for p in zip(split[w], split[w][1:]))
    (a, b), n = min(pairs.items(), key=lambda kv: (-kv[1], kv[0]))  # commonest; ties by order
    split = {w: merge(s, a, b) for w, s in split.items()}
    print(f"merge {step}: {a!r} + {b!r} seen {n} times -> {sum(len(split[w]) for w in chunks)} tokens")
print([t for w in chunks for t in split[w]])
```

```text output-of="bpe.py"
start: 39 tokens
merge 1: 'h' + 'e' seen 4 times -> 35 tokens
merge 2: ' ' + 'p' seen 3 times -> 32 tokens
merge 3: ' ' + 't' seen 3 times -> 29 tokens
merge 4: ' t' + 'he' seen 2 times -> 27 tokens
['t', 'he', ' p', 'o', 't', ',', ' the', ' p', 'a', 'n', ',', ' the', ' p', 'e', 'n', ' ', 'a', 'n', 'd', ' t', 'e', 'n', ' ', 'he', 'n', 's', '.']
```

The sentence has 39 characters drawn from 12 different ones. "he" is the commonest pair, inside "the" three times and "hens" once. After it, " p" and " t" are tied at 3, and " p" sorts first. The fourth merge joins two earlier merges into " the". Here each merge removes as many tokens as the pair had occurrences, so the count goes from 39 to 27. (A pair of two equal symbols can overlap itself: "aaa" counts (a, a) twice, but merging gives "aa", "a" and removes one token.) The first word "the" has no space before it and stays two tokens, a quirk of real tokenisers too.

![A table of four merges learned from the sentence "the pot, the pan, the pen and ten hens." Each row gives the merge number, the pair, the new token, how often the pair occurred and the length of the text afterwards: h plus e makes he, 4 times, 35 tokens; space plus p, 3 times, 32 tokens; space plus t, 3 times, 29 tokens; space-t plus he makes space-the, 2 times, 27 tokens. Below, the sentence is drawn as its 27 final tokens in boxes, with spaces shown as dots.](figures/bpe-merges.svg)

*Figure 2. Four BPE merges on one sentence. Each row of the table is one merge, and the boxes show the sentence cut into its final tokens.*

To cut a new text, a trained tokeniser applies the learned merges in the order they were learned. The word " then" starts as five symbols, becomes " ", "t", "he", "n" after the first merge, " t", "he", "n" after the third and " the", "n" after the fourth: two tokens. A word made of pieces never seen together still gets tokens, as long as each of its characters appeared in the training text and so is in the vocabulary.

On a whole text the effect is larger. Nooral's harbour text has 7008 characters from 26 different ones. Its commonest pair is a space followed by "t", seen 390 times, and after 12 merges the vocabulary holds 38 tokens and the text needs 5093 of them, 1.38 characters per token.

<NooralReplay topic="bpe-build" input="verify/nooral/bpe-build.json" label="Replay these merges in Nooral" />

Production tokenisers run tens of thousands of merges. GPT-2 works on bytes, so its base vocabulary is the 256 possible byte values and no text is ever unknown, and it adds 50,000 merges and one end-of-text token, a vocabulary of 50,257. Because the model sees tokens and never letters, questions about spelling ("how many r's in strawberry?") are hard for it, numbers are cut into irregular chunks, and languages that were rare in the tokeniser's training text need more tokens for the same sentence, which makes them slower and costlier to process.

> [!DEEPER] Going deeper
> WordPiece (used by BERT) picks the merge that most increases the likelihood of the training text, which favours pairs whose parts are rare on their own. The unigram tokeniser of SentencePiece goes the other way: it starts from a large vocabulary and removes the pieces whose loss hurts the likelihood least, and it can sample different cuts of the same word during training. SentencePiece also treats the space as an ordinary symbol, so it needs no word splitting and works for languages written without spaces. The split rule before BPE matters as much as the merges: GPT-2's pattern keeps letters, digits and punctuation in separate chunks, so a merge can never glue a word to the full stop after it.

> [!NOORAL] Practice in Nooral
> - [Learning merges from a text](nooral:lesson/ll-bpe) runs BPE merge by merge on the harbour text.
> - [Cutting a sentence into tokens](nooral:topic/bpe-tokenise) applies the learned merges to a sentence you type.
> - [Three merges by hand](nooral:exercise/ll-x-bpe-table) asks for the first three merges of the sentence above and checks your table.
> - [Write one merge](nooral:exercise/ll-x-code-merge) asks for the merge function in code and tests it.

<Quiz id="q2" />

## The n-gram model {#ngram}

Once text is a sequence of tokens $x_1, \dots, x_N$, the chain rule of probability writes the probability of the whole sequence as a product of next-token probabilities:

$$
P(x_1, \dots, x_N) = \prod_{t=1}^{N} P(x_t \mid x_1, \dots, x_{t-1}).
$$

Nothing is assumed yet: a model that gets every factor right gets the text right. The oldest language model simplifies each factor by looking back only $n - 1$ tokens. This is the **n-gram model**, and for $n = 2$, the **bigram model**, each probability is estimated by counting:

$$
P(b \mid a) = \frac{\text{count}(a\,b)}{\text{count}(a)}.
$$

A pair never seen in training would get probability 0, and one zero factor makes the probability of a whole text 0. **Add-one smoothing** adds 1 to every count, the same Laplace smoothing that [naive Bayes](/naive-bayes-have-you-been-spammed#smoothing) uses for word counts:

$$
P(b \mid a) = \frac{\text{count}(a\,b) + 1}{\text{count}(a) + V}.
$$

The program below fits a character bigram model to the first 90% of the harbour text and scores both parts. It needs the scoring rule of the next section, cross-entropy, which is the mean of $-\ln p$ over the characters.

```python title="bigram.py"
import numpy as np

text = open("data/harbour.txt").read()
chars = sorted(set(text))
ix = {c: i for i, c in enumerate(chars)}
ids = np.array([ix[c] for c in text])
cut = int(0.9 * len(ids))
train, val = ids[:cut], ids[cut:]
V = len(chars)

counts = np.zeros((V, V))
np.add.at(counts, (train[:-1], train[1:]), 1)     # counts[a, b]: how often b follows a
P = (counts + 1) / (counts + 1).sum(axis=1, keepdims=True)   # add-one smoothing

def cross_entropy(seq):
    return -np.mean(np.log(P[seq[:-1], seq[1:]]))

print(f"{len(text)} characters, vocabulary {V}, train {len(train)}, validation {len(val)}")
for name, seq in [("train", train), ("validation", val)]:
    ce = cross_entropy(seq)
    print(f"{name}: cross-entropy {ce:.4f} nats, perplexity {np.exp(ce):.2f}")
print(f"uniform: {np.log(V):.4f} nats, perplexity {V}")
row = P[ix["t"]]
print("after t:", [(chars[j], round(float(row[j]), 3)) for j in np.argsort(-row)[:3]])
```

```text output-of="bigram.py"
7008 characters, vocabulary 26, train 6307, validation 701
train: cross-entropy 2.0243 nats, perplexity 7.57
validation: cross-entropy 2.0834 nats, perplexity 8.03
uniform: 3.2581 nats, perplexity 26
after t: [('h', 0.502), (' ', 0.146), ('s', 0.074)]
```

After "t" the model expects "h" half the time, which is what a text full of "the" teaches. It is the baseline every neural model must beat. Its weaknesses are built in. It sees only one character back, so it cannot know that "the sail" is probably followed by "or". A longer context needs a table of $V^n$ counts, $26^3 = 17{,}576$ for character trigrams and $2.5 \times 10^9$ for the word pairs of a 50,000-word vocabulary, and most of those counts are zero. And the counts share nothing between similar contexts: what the model learns after "cat" tells it nothing about "dog". Embeddings and a network that reads the whole context fix all three.

## Cross-entropy and perplexity {#perplexity}

A language model is scored by how much probability it gave to the text that really came. At each position it pays $-\ln p$, where $p$ is the probability it gave to the true next token, and the **[cross-entropy](/probability-and-statistics-for-ml#entropy)** is the mean cost over the $N$ scored positions:

$$
H = -\frac{1}{N} \sum_{t=1}^{N} \ln P(x_t \mid x_{<t}).
$$

A confident right guess costs almost nothing, and a confident wrong guess costs a lot. Minimising $H$ on training text is [maximum likelihood](/probability-and-statistics-for-ml#mle), and it is the loss every model in this chapter is trained with. **Perplexity** is $e^{H}$. Because $e^{H} = \left(\prod_t P(x_t \mid x_{<t})\right)^{-1/N}$, perplexity is the inverse of the geometric mean probability, and it reads as "the model is as unsure as if it chose uniformly among this many tokens".

**A worked example.** A model gives the four true tokens of a text the probabilities $1/2$, $1/4$, $1/2$ and $1/8$. Then

$$
\begin{aligned}
H &= \tfrac{1}{4}(\ln 2 + \ln 4 + \ln 2 + \ln 8)\\
&= \tfrac{7}{4} \ln 2 = 1.213 \text{ nats},\\
e^{H} &= 2^{7/4} = 3.364.
\end{aligned}
$$

Divided by $\ln 2$ the same cross-entropy is 1.75 bits per token. A model that spreads its probability uniformly over $V$ tokens pays $\ln V$ at every position, so its perplexity is exactly $V$; the bigram model above has perplexity 8.03 on the validation text, against 26 for guessing.

Nooral's tiny GPT, trained on the harbour text, scores the sentence "the sailor coils the ropes." It predicts the 26 characters after the first; the costs add up to 29.06, so the cross-entropy is $29.06/26 = 1.118$ nats per character and the perplexity is $e^{1.118} = 3.06$. Guessing uniformly among the 26 characters would cost $\ln 26 = 3.258$.

<NooralReplay topic="lm-cross-entropy" input="verify/nooral/lm-cross-entropy.json" label="Replay this scoring in Nooral" />

Perplexities are comparable only between models with the same tokeniser on the same text. A model with bigger tokens makes fewer, harder predictions, so its per-token perplexity is higher although it may describe the text just as well. To compare across tokenisers, divide the total cost by the number of characters or bytes instead of tokens (bits per byte).

<Quiz id="q3" />

## Next-token prediction with a decoder-only transformer {#gpt}

A **decoder-only transformer**, the architecture of the GPT family, replaces the counts by a network that reads the whole context. Token ids go through the embedding table, a learned [position vector](/attention-and-transformers#positions) is added to each, and the result passes through a stack of transformer blocks. Each block has [causal self-attention](/attention-and-transformers#masks), in which a position may attend only to itself and earlier positions, followed by a small feed-forward network, each wrapped in a residual connection with layer normalisation. A final linear layer, the **head**, turns the vector at each position into $V$ scores, and a softmax turns the scores into the next-token distribution. Many models reuse the embedding table as the head's weights.

![A decoder-only transformer drawn bottom to top. Four input characters t, h, e and a space enter at the bottom and become embeddings plus positions. They pass through a box of transformer blocks with causal self-attention, beside which a 4 by 4 mask grid shows that each row may look only at its own column and the columns to its left. Above, a linear head and a softmax give a distribution at each position, and the targets at the top are the inputs shifted left by one: h, e, a space and s.](figures/gpt.svg)

*Figure 3. Training a decoder-only transformer. Every position predicts the token after it, and the causal mask keeps each prediction from seeing its own answer.*

**Training is parallel.** For a window of $T$ tokens the input is $x_1, \dots, x_T$ and the target is the same window shifted by one, $x_2, \dots, x_{T+1}$. Thanks to the causal mask, the output at position $t$ depends only on $x_1, \dots, x_t$, so one forward pass gives all $T$ predictions at once, and the loss is their mean cross-entropy. During training the model always sees the true previous tokens; this is teacher forcing, as in [recurrent networks](/rnns-neural-nets-in-time#seq2seq). **Generation is sequential**: the next token depends on the token chosen just before it, so a model writes one token per forward pass.

> [!DEEPER] Going deeper
> Most of a GPT's parameters sit in its blocks. Each block has about $4d^2$ weights in attention (queries, keys, values and the output projection) and $8d^2$ in a feed-forward layer of width $4d$, so $L$ blocks hold about $12Ld^2$. GPT-2's smallest model has $L = 12$ and $d = 768$, which gives $84{,}934{,}656$ block weights; its token table adds $50{,}257 \times 768 = 38{,}597{,}376$ and its 1,024 positions $786{,}432$, about 124 million in all, with the head sharing the token table. Teacher forcing has a known side effect, exposure bias: in training the model never sees its own mistakes, so at generation time one odd token can lead it into contexts unlike anything it was trained on.

## A tiny GPT in PyTorch {#tiny-gpt}

The model below is a complete GPT at toy scale: characters as tokens, a table of 26 token vectors and 32 position vectors of width 64, one block with a single causal attention head, and a linear head. Its forward pass is the transformer block of [the previous chapter](/attention-and-transformers#block), written out.

```python id="gpt-model"
class TinyGPT(nn.Module):
    def __init__(self):
        super().__init__()
        self.tok, self.pos = nn.Embedding(V, D), nn.Embedding(T, D)
        self.ln1, self.ln2 = nn.LayerNorm(D), nn.LayerNorm(D)
        self.qkv, self.proj = nn.Linear(D, 3 * D), nn.Linear(D, D)
        self.mlp = nn.Sequential(nn.Linear(D, 4 * D), nn.GELU(), nn.Linear(4 * D, D))
        self.head = nn.Linear(D, V)

    def forward(self, x):                    # x: (batch, n) token ids
        n = x.shape[1]
        h = self.tok(x) + self.pos(torch.arange(n))
        q, k, v = self.qkv(self.ln1(h)).split(D, dim=-1)
        s = q @ k.transpose(1, 2) / math.sqrt(D)
        s = s.masked_fill(torch.ones(n, n).triu(1).bool(), float("-inf"))  # causal
        h = h + self.proj(F.softmax(s, dim=-1) @ v)
        h = h + self.mlp(self.ln2(h))
        return self.head(h)                  # (batch, n, V) logits
```

The full program trains it on the same 90% of the harbour text as the bigram model, with random windows of 32 characters, batches of 32 and [AdamW](/training-deep-networks#weight-decay), and scores both parts every 250 steps. It keeps the weights with the lowest validation loss and then writes 60 characters after "the sailor ", greedily and at temperature 0.8.

<details><summary>Full program</summary>

```python title="tiny_gpt.py"
import copy
import math
import torch
import torch.nn as nn
import torch.nn.functional as F

torch.manual_seed(0)
torch.use_deterministic_algorithms(True)
torch.set_num_threads(1)

text = open("data/harbour.txt").read()
chars = sorted(set(text))
V, T, D = len(chars), 32, 64                 # vocabulary, context length, width
stoi = {c: i for i, c in enumerate(chars)}
data = torch.tensor([stoi[c] for c in text])
cut = int(0.9 * len(data))
train, val = data[:cut], data[cut:]          # the same split as the bigram model


class TinyGPT(nn.Module):
    def __init__(self):
        super().__init__()
        self.tok, self.pos = nn.Embedding(V, D), nn.Embedding(T, D)
        self.ln1, self.ln2 = nn.LayerNorm(D), nn.LayerNorm(D)
        self.qkv, self.proj = nn.Linear(D, 3 * D), nn.Linear(D, D)
        self.mlp = nn.Sequential(nn.Linear(D, 4 * D), nn.GELU(), nn.Linear(4 * D, D))
        self.head = nn.Linear(D, V)

    def forward(self, x):                    # x: (batch, n) token ids
        n = x.shape[1]
        h = self.tok(x) + self.pos(torch.arange(n))
        q, k, v = self.qkv(self.ln1(h)).split(D, dim=-1)
        s = q @ k.transpose(1, 2) / math.sqrt(D)
        s = s.masked_fill(torch.ones(n, n).triu(1).bool(), float("-inf"))  # causal
        h = h + self.proj(F.softmax(s, dim=-1) @ v)
        h = h + self.mlp(self.ln2(h))
        return self.head(h)                  # (batch, n, V) logits


def loss_on(model, x, y):
    return F.cross_entropy(model(x).reshape(-1, V), y.reshape(-1))


def windows(src):                            # every full window, inputs and shifted targets
    n = (len(src) - 1) // T
    return src[:n * T].view(n, T), src[1:n * T + 1].view(n, T)


def batch(src, B=32):
    i = torch.randint(len(src) - T - 1, (B,))
    return (torch.stack([src[j:j + T] for j in i]), torch.stack([src[j + 1:j + T + 1] for j in i]))


@torch.no_grad()
def evaluate(model, src):
    return loss_on(model, *windows(src)).item()


model = TinyGPT()
opt = torch.optim.AdamW(model.parameters(), lr=3e-3)
print(f"{sum(p.numel() for p in model.parameters())} parameters")
print(f"step 0: validation {evaluate(model, val):.3f}, ln V = {math.log(V):.3f}")
best = (float("inf"), 0, None)
for step in range(1, 1501):
    loss = loss_on(model, *batch(train))
    opt.zero_grad()
    loss.backward()
    opt.step()
    if step % 250 == 0:
        tr, va = evaluate(model, train), evaluate(model, val)
        print(f"step {step}: train {tr:.3f}, validation {va:.3f}, perplexity {math.exp(va):.2f}")
        if va < best[0]:
            best = (va, step, copy.deepcopy(model.state_dict()))
model.load_state_dict(best[2])               # early stopping: keep the best validation loss
print(f"kept step {best[1]}: validation {best[0]:.3f}")


@torch.no_grad()
def generate(prompt, n, temperature=0.0):
    ids = [stoi[c] for c in prompt]
    for _ in range(n):
        logits = model(torch.tensor([ids[-T:]]))[0, -1]
        if temperature == 0:
            nxt = int(logits.argmax())
        else:
            nxt = int(torch.multinomial(F.softmax(logits / temperature, dim=-1), 1))
        ids.append(nxt)
    return "".join(chars[i] for i in ids)


print("greedy: ", generate("the sailor ", 60))
print("T = 0.8:", generate("the sailor ", 60, 0.8))
```

</details>

```text output-of="tiny_gpt.py"
55386 parameters
step 0: validation 3.467, ln V = 3.258
step 250: train 1.474, validation 1.763, perplexity 5.83
step 500: train 1.271, validation 1.743, perplexity 5.71
step 750: train 1.085, validation 1.775, perplexity 5.90
step 1000: train 0.955, validation 1.790, perplexity 5.99
step 1250: train 0.839, validation 1.944, perplexity 6.99
step 1500: train 0.751, validation 2.082, perplexity 8.02
kept step 500: validation 1.743
greedy:  the sailor the water sailor said the water sail the water sail the wate
T = 0.8: the sailor the chis staht. shell. she small and the the loot. the nis s
```

- Before training, the loss is 3.467, close to $\ln 26 = 3.258$: random weights give nearly uniform predictions. A starting loss far above $\ln V$ is a sign of a bug or a bad initialisation.
- After 500 steps the validation perplexity is 5.71, well below the bigram model's 8.03 on the same characters. Reading 32 characters back helps.
- After that the training loss keeps falling while the validation loss rises, and by step 1500 the model scores about the same as the bigram model on new text. With 55,386 parameters and only 6,307 training characters, the model memorises its text. Keeping the step with the best validation loss is [early stopping](/training-deep-networks#early-stopping), and the honest fix is more data.
- The greedy sample falls into a loop, "the water sail the water sail", a typical failure of always taking the most likely token. The sample at temperature 0.8 does not loop, but it makes up words. The [section on sampling](#sampling) explains both.

> [!NOORAL] Practice in Nooral
> - [Counting: the n-gram model](nooral:lesson/ll-ngram) builds the bigram table from the harbour text and generates from it.
> - [Scoring guesses: cross-entropy and perplexity](nooral:lesson/ll-ce) scores a familiar sentence, a scrambled one and random letters with the same model.
> - [Training a tiny GPT](nooral:lesson/ll-train) explains each part of the model you then train.
> - [The text lab's GPT](nooral:page/textlab-gpt) trains a bigger character GPT in your browser on Nooral's stories and writes a sample every so often as it learns.

<Quiz id="q4" />

## Scaling laws {#scaling}

The tiny GPT overfits because it has too little data for its size. At the other end of the scale, the loss of large language models follows remarkably regular laws. Kaplan and colleagues found in 2020 that the test loss falls as a power of the number of parameters $N$ when data and compute are not the bottleneck, $L(N) \propto N^{-\alpha}$ with $\alpha \approx 0.076$, and similarly in the amount of data and compute. A power law means steady but diminishing returns: doubling $N$ multiplies the loss by $2^{-0.076} = 0.949$, about 5% lower.

Training a transformer costs about $C \approx 6ND$ floating-point operations for $N$ parameters and $D$ training tokens (two for the forward pass and four for the backward pass, per parameter and token). For a fixed compute budget, Hoffmann and colleagues found in 2022 that parameters and tokens should grow together, at about 20 tokens per parameter. Their model Chinchilla, with 70 billion parameters trained on 1.4 trillion tokens, used

$$
6 \times (7 \times 10^{10}) \times (1.4 \times 10^{12}) = 5.88 \times 10^{23}
$$

operations, the same budget as their earlier 280-billion-parameter model Gopher, and beat it. Many earlier models had been too large for their data. Scaling laws predict the loss. They do not say which abilities appear at which size, and they hold only while the data keeps its quality.

## Sampling: greedy, temperature, top-k and top-p {#sampling}

At every step the model gives a distribution, and a **decoding rule** picks the next token. **Greedy decoding** takes the most likely token. It is deterministic and good for short answers with one right reply, but, as the tiny GPT showed, it tends to repeat itself: once a loop becomes likely, each step makes it likelier. Sampling from the distribution avoids loops, but a long tail of unlikely tokens means that over many steps some nonsense will be drawn. The three standard controls reshape or cut the distribution before the draw.

**Temperature.** The model produces scores (logits) $z_i$ and the softmax turns them into probabilities. Dividing the logits by a temperature $T > 0$ first gives

$$
p_i(T) = \frac{e^{z_i/T}}{\sum_j e^{z_j/T}}.
$$

Since $z_i = \ln p_i + c$ for the probabilities $p_i$ at $T = 1$ and some constant $c$, which cancels, this is $p_i(T) = p_i^{1/T} / \sum_j p_j^{1/T}$. The ratio of two probabilities becomes $(p_i / p_j)^{1/T}$. Below 1 the temperature widens every gap, and as $T \to 0$ all probability goes to the most likely token, which is greedy decoding. Above 1 it narrows the gaps, and as $T \to \infty$ the distribution becomes uniform.

**Top-k** keeps the $k$ most likely tokens and renormalises. **Top-p** (nucleus sampling) keeps the smallest set of most likely tokens whose probabilities add up to at least $p$, and renormalises. Top-p adapts to the model's certainty: when one token holds 0.95 of the probability, top-p with $p = 0.9$ keeps only that token, and when the model is unsure it keeps many. Top-k keeps $k$ tokens either way. Libraries usually apply temperature first, then top-k, then top-p.

The program applies all three to a distribution over six possible next words.

```python title="sampling.py"
import numpy as np

words = ["the", "a", "his", "her", "my", "one"]
p = np.array([0.42, 0.25, 0.15, 0.09, 0.05, 0.04])
z = np.log(p)                                   # logits whose softmax is p

def softmax(z, T=1.0):
    e = np.exp((z - z.max()) / T)
    return e / e.sum()

def top_k(p, k):
    keep = np.argsort(-p)[:k]
    q = np.zeros_like(p); q[keep] = p[keep]
    return q / q.sum()

def top_p(p, top):
    order = np.argsort(-p)
    m = np.searchsorted(np.cumsum(p[order]), top) + 1   # shortest prefix reaching top
    q = np.zeros_like(p); q[order[:m]] = p[order[:m]]
    return q / q.sum()

for T in (0.5, 1.0, 2.0):
    print(f"T = {T}:", np.round(softmax(z, T), 3))
print("top-k, k = 2:  ", np.round(top_k(p, 2), 3))
print("top-p, p = 0.8:", np.round(top_p(p, 0.8), 3))
rng = np.random.default_rng(0)
print("ten draws:", [words[i] for i in rng.choice(6, size=10, p=top_p(p, 0.8))])
```

```text output-of="sampling.py"
T = 0.5: [0.645 0.228 0.082 0.03  0.009 0.006]
T = 1.0: [0.42 0.25 0.15 0.09 0.05 0.04]
T = 2.0: [0.287 0.221 0.171 0.133 0.099 0.089]
top-k, k = 2:   [0.627 0.373 0.    0.    0.    0.   ]
top-p, p = 0.8: [0.512 0.305 0.183 0.    0.    0.   ]
ten draws: ['a', 'the', 'the', 'the', 'a', 'his', 'a', 'a', 'a', 'his']
```

At $T = 0.5$ every probability is squared and renormalised. The squares add up to 0.2736, so "the" gets $0.42^2 / 0.2736 = 0.645$. For top-p with $p = 0.8$ the running totals are 0.42, 0.67 and 0.82, so three words survive, each divided by 0.82. The ten draws use only those three.

![Three bar charts of the same six words, the, a, his, her, my and one. At temperature 0.5 the first bar is tall at 0.645 and the last bars almost vanish. At temperature 1 the bars are 0.42, 0.25, 0.15, 0.09, 0.05 and 0.04. At temperature 2 the bars are much more even, from 0.287 down to 0.089.](figures/temperature.svg)

*Figure 4. Temperature reshapes one distribution. Low temperatures sharpen it towards greedy decoding, and high temperatures flatten it towards uniform.*

> [!DEEPER] Going deeper
> Beam search keeps the $b$ most probable partial sequences instead of one and suits tasks with a single correct output such as translation, but for open-ended text it makes the repetition of greedy decoding worse, because high-probability text is often bland and repetitive. Production systems add a repetition penalty, which lowers the logits of tokens already generated, and min-p sampling, which keeps the tokens whose probability is at least a fixed fraction of the top token's. Temperature 0 in an interface usually means greedy decoding, and even then the output can vary between runs, because floating-point sums on parallel hardware are not always computed in the same order.

<Quiz id="q5" />

<Quiz id="q6" />

## The KV cache {#kv-cache}

Generation runs one forward pass per new token. Done naively, each pass processes the whole sequence again: with a prompt of $m$ tokens and $n$ new ones, the passes process $m, m + 1, \dots, m + n - 1$ positions, $nm + n(n-1)/2$ in all, which grows with the square of the length.

As [the attention chapter](/attention-and-transformers#cost) showed, under the causal mask the keys and values computed for a position never change when later tokens are appended, so the **KV cache** keeps them. The first pass, the prefill, processes the prompt and stores the keys and values of every position in every block. Each later step processes only the newest token: its query attends to the cached keys and values, and its own key and value are appended. The work becomes $m + (n - 1)$ positions.

Nooral's KV-cache topic generates 8 characters after the 11-character prompt "the keeper " with its trained GPT. Without the cache the blocks process $11 + 12 + \dots + 18 = 116$ positions, and with it $11 + 7 = 18$, which is 6.4 times less work, and both runs write the same text, "and the ". The price is memory: 2 blocks, a key and a value per position, 18 positions and 32 numbers each make $2 \times 2 \times 18 \times 32 = 2304$ numbers kept.

<NooralReplay topic="kv-cache-generation" input="verify/nooral/kv-cache.json" label="Replay this generation in Nooral" />

At full scale the memory dominates. A model with 32 layers of width 4096 that stores 16-bit numbers keeps $2 \times 32 \times 4096 = 262{,}144$ numbers per token, which is 524,288 bytes or 512 KiB. A context of 4,096 tokens then needs 2 GiB of cache for a single sequence, before any batching. Context length and the number of users a server can hold at once are therefore limited by memory more than by arithmetic.

> [!DEEPER] Going deeper
> The two phases behave differently. The prefill processes many positions at once and is limited by arithmetic, while each decoding step does little arithmetic per weight it reads and is limited by memory bandwidth, so batching many sequences together speeds decoding up. [Multi-query and grouped-query attention](/attention-and-transformers#multi-head) shrink the cache by letting several query heads share one key and value head: with 32 query heads and 8 key-value heads the cache is 4 times smaller. Paged attention stores the cache in fixed-size blocks, as an operating system stores memory in pages, so sequences of different lengths do not waste space.

<Quiz id="q7" />

## From predictor to assistant {#assistant}

A model trained on next-token prediction alone continues text. Asked a question, it may answer it, or continue with three more questions in the same style, because both are plausible continuations. Assistants are built in stages on top of such a model.

1. **Pretraining.** The model learns next-token prediction on a very large corpus of public text and code. Almost all of the compute and all of the general knowledge come from this stage.
2. **Supervised fine-tuning**, also called **instruction tuning**. Training continues with the same loss on a much smaller set of examples written as conversations: an instruction and a good response. The loss is usually computed on the response tokens only, so the model is trained on writing answers.
3. **Preference tuning.** People compare two responses to the same prompt and mark the better one, and the model is tuned to prefer the preferred response.

The effect of the later stages is large compared with their cost. In OpenAI's InstructGPT study (2022), people preferred the answers of a tuned model with 1.3 billion parameters to those of the untuned 175-billion-parameter GPT-3, a model more than 100 times larger.

### Preference tuning: RLHF and DPO {#preference}

**Reinforcement learning from human feedback** (RLHF) first trains a **reward model** $r(x, y)$ that scores a response $y$ to a prompt $x$. It is fitted to the comparisons with the Bradley-Terry model, in which response $A$ is preferred to $B$ with probability $\sigma(r_A - r_B)$; if $A$'s reward is 2 higher, the model says $A$ wins with probability $\sigma(2) = 0.881$. The language model, now treated as a policy, is then trained with a [policy-gradient method](/reinforcement-learning-q-learning-and-policy-gradients#policy-gradient) (usually PPO) to maximise the reward of its responses minus a penalty $\beta\,\text{KL}(\pi \,\|\, \pi_{\text{ref}})$ for drifting from the fine-tuned starting model $\pi_{\text{ref}}$. The penalty matters: without it the policy finds responses that fool the reward model, an effect called reward hacking.

**Direct preference optimisation** (DPO) reaches the same goal without a reward model or reinforcement learning. For a prompt with a preferred response $y_w$ and a rejected response $y_l$, write $\Delta_w = \ln \pi(y_w) - \ln \pi_{\text{ref}}(y_w)$ for how much the model has raised the log-probability of the winner relative to the reference, and $\Delta_l$ likewise for the loser. The DPO loss is

$$
L = -\ln \sigma\big(\beta (\Delta_w - \Delta_l)\big),
$$

an ordinary classification loss on pairs, trained by gradient descent. At the start the tuned model equals the reference, so $\Delta_w = \Delta_l = 0$ and the loss is $-\ln \sigma(0) = \ln 2 = 0.693$. With $\beta = 0.1$, $\Delta_w = 2$ and $\Delta_l = -3$, the loss is $-\ln \sigma(0.5) = 0.474$; it keeps falling as the model raises the winner and lowers the loser relative to the reference. DPO is derived from the same objective as RLHF: the optimal policy under the KL penalty has a closed form, and substituting it into the Bradley-Terry model removes the reward.

### In-context learning {#in-context}

Large models can do a new task from examples placed in the prompt, without any change to their weights. Given "sea → mer, cat → chat, dog →", a large model continues with "chien". This is **in-context learning**: zero-shot with only an instruction, few-shot with a handful of examples. The GPT-3 paper (2020), with a 175-billion-parameter model, showed that few-shot performance grows with model size. Nothing is learned in the sense of training: the examples only change the context the next-token distribution is conditioned on, and the effect is gone with the next prompt. Asking the model to write out intermediate steps before the answer, chain-of-thought prompting, helps on multi-step problems for the same reason: the steps become context for the answer.

> [!NOORAL] Practice in Nooral
> - [Pretraining, instruction tuning and preference tuning](nooral:topic/lm-training-stages) walks through the three stages and runs the preference step for real on the tiny GPT.
> - [In-context learning on a toy task](nooral:topic/lm-in-context) shows a tiny GPT answering from pairs earlier in its context, with nothing about the answer stored in its weights.
> - [Top-k and top-p: cutting the tail](nooral:topic/sampling-topk-topp) cuts a real next-character distribution both ways and draws from what is left.
> - [The KV cache](nooral:lesson/ll-kv) counts the work of generation with and without the cache.

## Where language models go wrong {#limits}

**Invented facts.** Pretraining rewards text that is probable given the context, and a confident, fluent, wrong answer can be very probable. When the model does not know a fact (a rare name, an exact figure, a reference), the next-token distribution still puts its mass on tokens that look like an answer, and nothing in the loss rewards saying "I do not know". The result is called hallucination: invented citations, dates and quotes, stated in the same tone as true ones. Retrieval-augmented generation, which places relevant documents in the context, reduces it for facts that are in those documents; preference tuning can reward admitting uncertainty; nothing removes it entirely. Outputs that matter have to be checked against a source.

**Copied bias.** A model learns the statistics of its text, including skewed ones. Nooral's harbour text was written with a skew: weavers are followed mostly by "she", while "he" is the commoner word overall. Its tiny GPT, asked to continue "the weaver said that", prefers "he". A small model leans on the commonest pattern of its data and erases the minority case, which is a bias of its own. Large models trained on web text copy the same kinds of associations about occupations, nationalities and names that [the word vectors](#analogies) showed. Preference tuning reduces the visible cases, and measuring and correcting such skew is part of [responsible machine learning](/responsible-machine-learning#fairness-metrics).

**Other limits.** The model knows nothing after its training data ends; it can only use what fits in its context window; and because it sees tokens, tasks about letters and digits are harder than they look.

> [!NOORAL] Practice in Nooral
> - [Limits: invented facts and copied bias](nooral:topic/lm-limits) asks the harbour GPT about things its text never mentioned and shows the skew it copied.
> - [From predictor to assistant](nooral:lesson/ll-stages) walks through the three training stages with the same prompt.

<Quiz id="q8" />

The [next chapter](/generative-models) turns from text to generative models of images and other data: autoencoders, variational autoencoders, GANs and diffusion models.
