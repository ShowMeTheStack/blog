---
title: "Convolutional Neural Networks: Convolution, Pooling and Image Classifiers"
slug: "cnns-the-eyes-of-ml"
date: "2025-01-30T08:59:56.424Z"
updated: "2026-12-14"
description: "A convolutional network reads an image through small kernels that slide across it and share their weights. This chapter works through convolution, pooling, output sizes, receptive fields, parameter counts and residual connections on small grids, then trains a CNN on handwritten digits in PyTorch."
tags: [machine-learning, deep-learning, cnn, convolution, pooling, image-classification, numpy, pytorch]
series: "Machine Learning with Python"
series_order: 26
teaches: [why-not-mlp-for-images, local-receptive-fields, weight-sharing, translation-equivariance-vs-invariance, convolution-vs-cross-correlation, multichannel-convolution, stride-padding-output-size, receptive-field, max-and-average-pooling, flatten-and-fc-head, global-average-pooling, parameter-counting, residual-connections, data-augmentation, saliency-and-grad-cam, training-troubleshooting, pytorch-cnn-digits]
mentions: [mlp-architecture, backpropagation-chain-rule, softmax, log-loss-cross-entropy, vanishing-exploding-activations, weight-initialization, batch-normalization, inverted-dropout, weight-decay-l2, early-stopping, gradient-clipping, train-vs-eval-mode, pytorch-training-loop, adam, class-weights, saliency-maps-pointer, sklearn-mlpclassifier]
prerequisites: [neural-nets-the-talk-of-the-town, training-deep-networks]
merged_from: [cnns-the-eyes-of-ml]
---

A photograph is a grid of numbers, and the networks of [the neural-network chapter](/neural-nets-the-talk-of-the-town) accept any vector of numbers as input. They still work poorly on images, because they ignore which pixels are neighbours. A convolutional neural network (CNN) is built around that structure. It reads the image through small windows, uses the same few weights at every position, and shrinks the picture step by step until a short vector of features is left for an ordinary classifier.

This chapter builds the pieces on small grids whose numbers you can check by hand, adds the residual connection that lets very deep networks train, and then trains a small CNN on handwritten digits in PyTorch.

**Prerequisites:** layers, ReLU and backpropagation from [the neural-network chapter](/neural-nets-the-talk-of-the-town), and the training loop, dropout and initialisation from [training deep networks](/training-deep-networks).

## Why a dense layer is a poor fit for images {#why-not-mlp}

A dense (fully connected) layer connects every input to every unit. A small greyscale image of 28 × 28 pixels has 784 inputs, so a first layer of 512 units has $784 \times 512 = 401\,408$ weights plus 512 biases. A colour photograph of 256 × 256 pixels has $256 \times 256 \times 3 = 196\,608$ inputs, and the same 512 units would need more than 100 million weights in the first layer alone.

Size is only part of the problem. A dense layer has no notion of which pixels are neighbours: if every image were scrambled by the same fixed permutation of its pixels, a dense network would learn exactly as well as before, while a person could no longer read the pictures. It also has to learn each pattern separately at each position, since weights that detect a stroke in the top-left corner say nothing about the same stroke in the bottom-right.

Images have two properties that a network can use. The pixels that form a local pattern, such as an edge or a corner, lie close together, and a pattern means the same thing wherever it appears. A CNN builds both into its layers:

- **Local receptive fields.** Each unit looks at a small window of the image, for example 3 × 3 pixels.
- **Weight sharing.** All units of one map use the same window weights. One small set of weights, the kernel, is slid across the whole image.
- **Pooling.** Maps are shrunk step by step, so later layers see larger areas and the exact position of a feature matters less.

## Convolution: one small kernel slid over the picture {#convolution}

A convolution layer places a small grid of weights, the **kernel**, over the top-left patch of the image, multiplies the numbers that lie on top of each other, and writes the sum of the products plus a bias into its output. It then moves the window one pixel to the right, and at the right edge one row down. The grid of sums is called a **feature map**.

With an $n \times n$ image $I$, a $k \times k$ kernel $K$ and a bias $b$, and rows and columns counted from 0, the output at row $i$ and column $j$ is

$$
S(i, j) = b + \sum_{u=0}^{k-1} \sum_{v=0}^{k-1} I(i+u,\, j+v)\, K(u, v).
$$

The kernel fits in $n - k + 1$ positions along each axis, so the map is $(n-k+1) \times (n-k+1)$.

**A worked example.** Figure 1 shows a 6 × 6 picture of a corner, with 1 for ink and 0 for paper, and the vertical-edge kernel

$$
K = \begin{bmatrix} -1 & 0 & 1 \\ -1 & 0 & 1 \\ -1 & 0 & 1 \end{bmatrix}
$$

with bias 0. The kernel subtracts the left column of the window from its right column, so the sum is positive where ink lies right of the centre and negative where it lies left of it. It fits $6 - 3 + 1 = 4$ times across and 4 times down, so the map is 4 × 4.

- At row 0, column 0, the window covers rows 0 to 2 and columns 0 to 2. Three of its pixels are ink: two in its middle column, where the weights are 0, and one in its right column, where the weight is 1. The sum is 1.
- At row 2, column 1, the window covers rows 2 to 4 and columns 1 to 3. Its only ink is the vertical stroke, three pixels in its left column, each multiplied by −1. The sum is −3.

Doing this at all 16 positions gives

$$
S = \begin{bmatrix} 1 & -1 & 0 & -1 \\ 1 & -2 & 0 & -1 \\ 0 & -3 & 0 & 0 \\ 0 & -2 & 0 & 0 \end{bmatrix}.
$$

The largest value, 1, is at the top left and the smallest, −3, is where the window holds the whole vertical stroke in its left column; 6 of the 16 values are negative. The map is large in magnitude exactly where the picture has a vertical edge, and its sign tells on which side of the window the ink is. The horizontal bar of the corner gives nothing in the third column of the map, because there the window holds a row of three ink pixels and $-1 + 0 + 1 = 0$.

![Left, a 6 by 6 grid with ink cells (value 1) forming a corner: a horizontal bar along row 1 from column 1 to column 4 and a vertical stroke down column 1 from row 1 to row 4. A 3 by 3 window outlines rows 2 to 4, columns 1 to 3. Middle, the 3 by 3 vertical-edge kernel with columns −1, 0, 1. Right, the 4 by 4 output map with rows 1, −1, 0, −1; 1, −2, 0, −1; 0, −3, 0, 0; 0, −2, 0, 0, and the cell at row 2, column 1, value −3, outlined to match the window.](figures/conv-slide.svg)

*Figure 1. The vertical-edge kernel on the corner. The outlined window produces the outlined output, −3.*

<NooralReplay topic="conv-slide" input="verify/nooral/conv-slide.json" label="Slide this kernel in Nooral" />

Nooral runs in the browser and sends nothing anywhere; it steps through the 16 positions one at a time.

### Convolution or cross-correlation? {#cross-correlation}

Strictly speaking, the sum above is a **cross-correlation**. The convolution of signal processing flips the kernel before sliding it:

$$
(I * K)(i, j) = \sum_{u, v} I(i - u, j - v)\, K(u, v).
$$

Over the valid positions this is the same sliding sum with the kernel turned through 180 degrees. Deep-learning libraries, PyTorch's `nn.Conv2d` included, compute the cross-correlation and call it convolution. For a learned kernel the difference does not matter, since training would find the flipped kernel if that worked better. It matters when you take a fixed kernel from an image-processing text or compare with SciPy's `convolve2d`, which flips. The edge kernel above is antisymmetric from left to right, so flipping it gives $-K$, and the true convolution of the corner is $-S$.

> [!DEEPER] Going deeper
> **Convolution as a matrix product.** Unfold each 3 × 3 window of the corner into a row of 9 numbers; the 16 windows give a 16 × 9 matrix, and the map is that matrix times the kernel written as a 9-vector. Libraries compute convolutions this way (the trick is called im2col) or with similar blocked schemes, so a convolution layer becomes one large matrix product, the operation that [GPUs and vector units](/data-level-parallelism) are built for.
>
> **The backward pass.** If $\delta(i, j) = \partial L / \partial S(i, j)$ is the gradient arriving at the map, then $\partial L / \partial K(u, v) = \sum_{i,j} \delta(i, j)\, I(i+u, j+v)$, a cross-correlation of the input with $\delta$, and $\partial L / \partial b = \sum_{i,j} \delta(i,j)$. The gradient for the input is $\delta$ padded with $k-1$ zeros on every side and cross-correlated with the flipped kernel, which is a true convolution. Each shared weight collects gradient from every position where it was used.

<Quiz id="q1" />

## Local fields, shared weights and equivariance {#sharing}

Two counts show what the convolution saves. Each output of the example depends on only 9 of the 36 pixels, its **local receptive field**. And all 16 outputs use the same 9 weights and one bias, 10 parameters in all. A dense layer from the 36 pixels to 16 outputs would have $36 \times 16 + 16 = 592$ parameters, and it would have to learn the edge detector 16 times, once per position.

Sharing the kernel has a precise consequence. Write $T$ for the operation that shifts an image one pixel to the right. Every position uses the same weights, so shifting the input and then convolving gives the same result as convolving and then shifting the output:

$$
\operatorname{conv}(T I) = T \operatorname{conv}(I),
$$

apart from the border, where something enters or leaves the picture. A map with this property is **translation-equivariant**: when the input moves, the output moves with it and is otherwise unchanged. The program at the end of the next section checks this on the corner.

Equivariance differs from **invariance**, where the output does not change at all when the input moves. A classifier needs invariance, since a digit one pixel further left is the same digit, and convolution does not give it. Pooling adds some tolerance to small shifts, and pooling over the whole map at the end of the network adds more. Neither convolution nor pooling gives invariance to rotation or scale; the network copes only if its training images show such variation, which is one purpose of [data augmentation](#augmentation).

> [!DEEPER] Going deeper
> Equivariance holds exactly only for stride 1 and away from the borders. A layer with stride 2 or a 2 × 2 pool samples every other position, so shifting the input by one pixel can change its output by more than a shift; small shifts can move a classifier's score noticeably, and blurring before subsampling (anti-aliasing) reduces the effect. Zero padding also tells the network where the border is, so deep CNNs can learn the absolute position of a feature. For segmentation and detection, where the output is itself a map, equivariance is the property you want; for classification, invariance.

<Quiz id="q2" />

## Pooling {#pooling}

A pooling layer shrinks each map by summarising small windows. **Max pooling** keeps the largest value of each window and **average pooling** keeps the mean. The usual choice is a 2 × 2 window that moves 2 pixels at a time, which halves the height and the width. For example,

$$
\begin{bmatrix} 1 & 3 & 2 & 4 \\ 5 & 6 & 7 & 8 \\ 9 & 10 & 11 & 12 \\ 13 & 14 & 15 & 16 \end{bmatrix}
\xrightarrow{\ \max\ }
\begin{bmatrix} 6 & 8 \\ 14 & 16 \end{bmatrix},
$$

since $\max(1, 3, 5, 6) = 6$ and so on, while average pooling gives $(1 + 3 + 5 + 6)/4 = 3.75$ for the first window and 5.25, 11.5 and 13.5 for the other three.

Pooling has no weights to learn and works on each channel separately. Every later layer then works on a quarter as many positions, so it costs less. A 3 × 3 kernel after a 2 × 2 pool covers a 6 × 6 area of the map before the pool, so later layers see larger parts of the image. And max pooling ignores small shifts: if the largest value of a window moves but stays inside its window, the pooled value does not change.

Nooral's pooling example shows how far that tolerance goes. A made-up 6 × 6 map after ReLU is max-pooled into a 3 × 3 map, so 36 numbers become 9. When the whole map moves one pixel to the right, 4 of the 9 pooled values stay the same and the other 5 change. The tolerance is partial, and it builds up over several pooling layers.

<NooralReplay topic="conv-pool" input="verify/nooral/conv-pool.json" label="Pool and shift this map in Nooral" />

In backpropagation, the gradient of a max-pooled value goes entirely to the input that was largest in its window, and the other inputs of the window get zero. Average pooling spreads the gradient evenly, a quarter to each input of a 2 × 2 window.

**Both operations in NumPy.** The program below implements the sliding sum and max pooling from their definitions and checks four statements of this chapter so far: the map of Figure 1, that the flipped kernel gives $-S$, that shifting the corner shifts the map, and how many pooled values survive the shift of Nooral's map.

```python title="conv_pool.py"
import numpy as np

def conv2d(img, ker):                       # what CNN libraries call convolution
    k, m = len(ker), len(img) - len(ker) + 1
    return np.array([[np.sum(img[i:i + k, j:j + k] * ker) for j in range(m)]
                     for i in range(m)])

def max_pool(x, s=2):                       # s x s windows, stride s
    h = len(x) // s
    return x[:h * s, :h * s].reshape(h, s, h, s).max(axis=(1, 3))

def shift_right(x):                         # one pixel right; zeros come in on the left
    return np.pad(x, ((0, 0), (1, 0)))[:, :-1]

rows = ["......", ".####.", ".#....", ".#....", ".#....", "......"]
img = np.array([[ch == "#" for ch in r] for r in rows], dtype=int)
vedge = np.array([[-1, 0, 1]] * 3)
S = conv2d(img, vedge)
print(S)
print("max", S.max(), "min", S.min(), "negatives", (S < 0).sum())
print("flipped kernel gives -S:", np.array_equal(conv2d(img, vedge[::-1, ::-1]), -S))
print("shift in, shift out:", np.array_equal(conv2d(shift_right(img), vedge)[:, 1:], S[:, :-1]))
toy = np.array([[0, 1, 0, 0, 2, 0], [3, 0, 0, 0, 0, 1], [0, 0, 4, 1, 0, 0],
                [0, 2, 0, 0, 0, 5], [1, 0, 0, 3, 0, 0], [0, 0, 2, 0, 1, 0]])
P, P2 = max_pool(toy), max_pool(shift_right(toy))
print(P)
print("unchanged after the shift:", (P == P2).sum(), "of", P.size)
```

```text output-of="conv_pool.py"
[[ 1 -1  0 -1]
 [ 1 -2  0 -1]
 [ 0 -3  0  0]
 [ 0 -2  0  0]]
max 1 min -3 negatives 6
flipped kernel gives -S: True
shift in, shift out: True
[[3 0 2]
 [2 4 5]
 [1 3 1]]
unchanged after the shift: 4 of 9
```

The shift test drops the first column of the new map, which is new content entering from the left, and the last column of the old map, which has left the picture.

> [!NOORAL] Practice in Nooral
> - [Convolution: a kernel sliding over a picture](nooral:lesson/cn-slide) walks through the corner example with other pictures and kernels to try.
> - [One output cell](nooral:exercise/cn-x-conv-cell) asks for a single value of a map and checks it.
> - [Write a 2-D convolution](nooral:exercise/cn-x-code-conv) has you write the sliding sum yourself and tests it.
> - [Pooling: shrinking a map](nooral:lesson/cn-pool) compares max and average pooling and overlapping windows.

<Quiz id="q3" />

## Channels and filter banks {#channels}

A colour image has three numbers per pixel, for red, green and blue, called **channels**; the output of a layer with 16 kernels has 16 channels. A convolution over $C_{in}$ input channels uses a kernel with one $k \times k$ slice per input channel, slides all slices together, and adds the products over all channels into a single output map:

$$
\begin{aligned}
S(i, j) = b \;+ &\sum_{c=1}^{C_{in}} \sum_{u=0}^{k-1} \sum_{v=0}^{k-1}\\
&I_c(i+u,\, j+v)\, K_c(u, v).
\end{aligned}
$$

A layer with $C_{out}$ such kernels, each with its own bias, produces $C_{out}$ maps, stacked into a $C_{out} \times H \times W$ tensor. Its parameter count is

$$
(k \cdot k \cdot C_{in} + 1) \cdot C_{out},
$$

and it does not depend on the image size. For 16 kernels of size 3 × 3 on an RGB image that is $(3 \cdot 3 \cdot 3 + 1) \cdot 16 = 448$ parameters, whether the image is 32 × 32 or 1024 × 1024. In PyTorch, `nn.Conv2d(C_in, C_out, k)` takes a batch of shape $(N, C_{in}, H, W)$, channels before height and width, and its weight tensor has shape $(C_{out}, C_{in}, k, k)$.

A **1 × 1 convolution** is the case $k = 1$. At every pixel it applies the same linear map from the $C_{in}$ channel values to $C_{out}$ outputs, with $C_{in} C_{out} + C_{out}$ parameters, and it looks at no neighbours. Networks use it to change the number of channels cheaply, for instance to reduce 256 channels to 64 before an expensive 3 × 3 convolution.

> [!DEEPER] Going deeper
> **Bottlenecks.** A 3 × 3 convolution from 256 to 256 channels has $9 \cdot 256 \cdot 256 = 589\,824$ weights. The bottleneck block of deep ResNets does the same job with a 1 × 1 convolution down to 64 channels, a 3 × 3 convolution at 64 channels and a 1 × 1 convolution back to 256: $16\,384 + 36\,864 + 16\,384 = 69\,632$ weights, about 8.5 times fewer.
>
> **Depthwise separable convolutions** (used in MobileNet) split the work further: one $k \times k$ kernel per input channel with no mixing, then a 1 × 1 convolution that mixes channels. That costs $k^2 C_{in} + C_{in} C_{out}$ weights instead of $k^2 C_{in} C_{out}$; for 3 × 3 from 256 to 256 channels, $2\,304 + 65\,536 = 67\,840$ against 589,824.

<Quiz id="q4" />

## Stride, padding and the output size {#output-size}

Three more settings decide where the kernel goes. The **stride** $s$ is how many pixels the window moves at each step; stride 2 roughly halves the map. The **padding** $p$ adds $p$ rows and columns of zeros around the image before sliding, so the kernel can also be centred on the border pixels. The **dilation** $d$ spreads the kernel's taps $d$ pixels apart, so a 3 × 3 kernel with $d = 2$ covers a 5 × 5 area with only 9 weights; in general the kernel spans $d(k-1) + 1$ pixels.

The padded image is $n + 2p$ pixels wide. The window's left edge can sit at $0, s, 2s, \dots$ as long as the window's last tap stays inside, that is, up to $n + 2p - d(k-1) - 1$. Counting those positions gives the output size

$$
n_{out} = \left\lfloor \frac{n + 2p - d(k-1) - 1}{s} \right\rfloor + 1.
$$

With $d = 1$ this is the familiar $\lfloor (n + 2p - k)/s \rfloor + 1$. The floor matters whenever the stride does not divide the distance evenly.

- A 7 × 7 picture with $k = 3$, $s = 2$ and no padding: $\lfloor (7 - 3)/2 \rfloor + 1 = 3$, so the map is 3 × 3.
- An 8 × 8 picture with the same kernel and stride: $\lfloor (8 - 3)/2 \rfloor + 1 = \lfloor 2.5 \rfloor + 1 = 3$. The windows start at columns 0, 2 and 4, and column 7 of the picture is never read (Figure 2). With $p = 1$ the size becomes $\lfloor 7/2 \rfloor + 1 = 4$.
- A 32 × 32 image with $k = 3$, $p = 1$ and $s = 1$: $(32 + 2 - 3)/1 + 1 = 32$. Padding $p = (k-1)/2$ at stride 1 keeps the size for every odd $k$. This is called **same** padding, and no padding at all is called **valid** padding.

Pooling layers follow the same formula: a 2 × 2 window with stride 2 on a 32 × 32 map gives $\lfloor (32 - 2)/2 \rfloor + 1 = 16$.

![Top, a row of 8 pixels numbered 0 to 7 with no padding; three windows of width 3 start at pixels 0, 2 and 4, and pixel 7 is shaded as never read. Bottom, the same row with one zero of padding at each end, 10 cells; four windows start at the left padding zero and at pixels 1, 3 and 5, and every pixel is read.](figures/stride-floor.svg)

*Figure 2. One row of an 8 × 8 picture, a kernel of width 3 and stride 2. Without padding the floor drops the last pixel; with padding 1 there are 4 windows.*

Nooral's geometry player draws the 7 × 7 case and counts how often each pixel is read: with stride 2 the windows overlap by one pixel, so the busiest pixels are read 4 times and the corner pixels once.

<NooralReplay topic="conv-geometry" input="verify/nooral/conv-geometry.json" label="Replay this stride in Nooral" />

<Quiz id="q5" />

## Receptive fields {#receptive-field}

The **receptive field** of a unit is the set of input pixels that can affect it. In the first layer it is the kernel's window, and each later layer widens it. Write $r_l$ for the width of the field after layer $l$ and $j_l$ for the **jump**, the distance in input pixels between neighbouring units of that layer's map. A layer with kernel $k$, dilation $d$ and stride $s$ adds $k - 1$ dilated steps of the current jump and multiplies the jump by its stride:

$$
\begin{aligned}
r_l &= r_{l-1} + (k_l - 1)\, d_l\, j_{l-1},\\
j_l &= j_{l-1}\, s_l,
\end{aligned}
$$

starting from $r_0 = j_0 = 1$, a pixel that sees only itself.

Two 3 × 3 convolutions with stride 1 give $r = 1 + 2 + 2 = 5$, so a unit of the second layer sees a 5 × 5 patch, and three give 7 × 7. With $C$ channels throughout, three stacked 3 × 3 layers have $3 \cdot 9C^2 = 27C^2$ weights, against $49C^2$ for a single 7 × 7 layer with the same field, and they apply two extra ReLUs along the way. This is why modern networks are built from stacks of small kernels.

Pooling enlarges the field faster, because it multiplies the jump. For the stack conv 3 × 3, pool 2 × 2, conv 3 × 3, pool 2 × 2, conv 3 × 3 in Figure 3, the field grows 3, 4, 8, 10, 18 and the jump 1, 2, 2, 4, 4. Each unit of the last layer sees 18 × 18 pixels.

![Five rows, one per layer of the stack conv, pool, conv, pool, conv. Each row shows a bar whose length is the receptive field on the same pixel scale: 3, 4, 8, 10 and 18 pixels, with the jump 1, 2, 2, 4 and 4 written beside it.](figures/receptive-field.svg)

*Figure 3. The receptive field and the jump after each layer of a conv–pool–conv–pool–conv stack.*

Not every pixel of the field counts equally. In the same stack, with equal kernel weights and average pooling, the middle pixel reaches the last unit along many more paths than a corner pixel, and its gradient is 81 times larger. The effective receptive field, the part that matters in practice, is concentrated in the middle.

<NooralReplay topic="cnn-field" input="verify/nooral/cnn-field.json" label="Grow this field in Nooral" />

<Quiz id="q6" />

## From feature maps to class scores {#head}

After the last convolution or pool, the network must turn a stack of $C \times H \times W$ numbers into one score per class. The classic **head** flattens the stack into a vector of $CHW$ numbers and applies one or more dense layers, the last with one output per class. These outputs are **logits**, which the softmax and the cross-entropy loss compare with the label as in [softmax regression](/logistic-regression-and-linear-classifiers#softmax). PyTorch's `nn.CrossEntropyLoss` applies the log-softmax itself, so the model returns raw logits; a softmax layer inside the model would be applied twice and slow learning.

**Global average pooling** (GAP) replaces flattening by one average per channel, so a $C \times H \times W$ stack becomes $C$ numbers whatever $H$ and $W$ are. It has no parameters, it leaves a head of only $C \cdot K + K$ parameters for $K$ classes, it accepts images of any size, and its output does not depend on where in a map a feature fired. Most modern classifiers end with it.

**Counting a whole network.** The program below walks through a network for 32 × 32 colour images, the size of the CIFAR-10 dataset: 16 kernels of 3 × 3 with padding 1, a 2 × 2 max pool, 32 kernels, another pool, then flattening, a dense layer of 64 units and 10 outputs. It prints each layer's shape, parameters and receptive field.

```python title="shapes.py"
def out_size(n, k, s=1, p=0, d=1):
    return (n + 2 * p - d * (k - 1) - 1) // s + 1

def walk(n, c, layers):
    """Print each layer's output shape, parameters and receptive field."""
    r, j, total = 1, 1, 0
    for kind, k, s, p, c_out in layers:
        n = out_size(n, k, s, p)
        r, j = r + (k - 1) * j, j * s
        params = (k * k * c + 1) * c_out if kind == "conv" else 0
        c, total = (c_out if kind == "conv" else c), total + params
        print(f"{kind}  {c:2} x {n:2} x {n:2}  params {params:5}  field {r:2}")
    return c * n * n, total

conv = lambda c_out: ("conv", 3, 1, 1, c_out)       # 3 x 3, stride 1, padding 1
pool = ("pool", 2, 2, 0, None)                      # 2 x 2, stride 2
flat, conv_params = walk(32, 3, [conv(16), pool, conv(32), pool])
dense = (flat + 1) * 64 + (64 + 1) * 10             # flatten -> 64 -> 10
total = conv_params + dense
print(f"flatten {flat}, conv params {conv_params}, dense params {dense}")
print(f"total {total}, dense share {dense / total:.1%}")
print("7 x 7, k 3, s 2:", out_size(7, 3, 2), "| 8 x 8, k 3, s 2:", out_size(8, 3, 2),
      "| 8 x 8, k 3, s 2, p 1:", out_size(8, 3, 2, 1))
```

```text output-of="shapes.py"
conv  16 x 32 x 32  params   448  field  3
pool  16 x 16 x 16  params     0  field  4
conv  32 x 16 x 16  params  4640  field  8
pool  32 x  8 x  8  params     0  field 10
flatten 2048, conv params 5088, dense params 131786
total 136874, dense share 96.3%
7 x 7, k 3, s 2: 3 | 8 x 8, k 3, s 2: 3 | 8 x 8, k 3, s 2, p 1: 4
```

The two convolutions hold 5,088 parameters and the head holds 131,786, which is 96.3% of the 136,874 in total. Almost all of them are the $2048 \times 64$ weights of the first dense layer, where flattening gives up the sharing. With global average pooling in place of flattening and the dense layer of 64, the head would be $32 \cdot 10 + 10 = 330$ parameters and the whole network 5,418. The last line repeats the output sizes from [the section on stride and padding](#output-size).

> [!NOORAL] Practice in Nooral
> - [Padding, stride and dilation](nooral:lesson/cn-geometry) changes each setting and shows which pixels each output reads.
> - [Many channels: one filter, many kernels](nooral:lesson/cn-channels) builds one output map from three input channels.
> - [Receptive fields: how far a unit can see](nooral:lesson/cn-field) grows the field layer by layer for other stacks.

## Residual connections {#residual}

A deeper network can represent more, but stacking plain layers beyond about twenty made networks train worse, even on their training data. The gradient that reaches the first layer is a product of one Jacobian per layer,

$$
\frac{\partial h_L}{\partial h_0} = J_L\, J_{L-1} \cdots J_1,
$$

and a product of many factors that shrink vectors vanishes, as [training deep networks](/training-deep-networks#init) showed for activations.

A **residual block** adds its input to its output, $h_l = h_{l-1} + F(h_{l-1})$, where $F$ is a small stack such as a convolution followed by ReLU, or two convolutions with batch normalisation. The Jacobian of such a block is $I + J_l$, so

$$
\begin{aligned}
\frac{\partial h_L}{\partial h_0} &= (I + J_L) \cdots (I + J_1)\\
&= I + \sum_{l} J_l + \dots
\end{aligned}
$$

The identity term is a path along which the gradient reaches the input unchanged, however small the $J_l$ are. A block can also learn $F = 0$ and pass its input through, so adding blocks does not make the best reachable fit worse. Where a block changes the channels or the map size, the shortcut is a 1 × 1 convolution with the block's stride. He and colleagues introduced residual networks in 2015 and trained them with 152 layers.

> [!DEEPER] Going deeper
> Vanishing gradients are only part of the story. He and colleagues trained their plain networks with batch normalisation and measured healthy gradient norms, yet the 34-layer plain network still had higher training error than the 18-layer one. The deeper plain stack is harder to optimise. A residual block only has to learn a correction $F$ to the identity, which is easy to reach from small weights, and shortcuts make the loss surface much smoother.

The program below builds 20 blocks of 16 units, each with $F(h) = \mathrm{ReLU}(Wh)$ and weights at half the He scale. It runs the same weights with and without the shortcut, backpropagates the loss $c \cdot h_L$ by hand, and compares the size of the gradient at the input. A central difference checks one entry of the residual gradient.

```python title="residual.py"
import numpy as np

rng = np.random.default_rng(0)
L, n = 20, 16                                    # 20 blocks of 16 units
Ws = [rng.normal(0, 0.5 * np.sqrt(2 / n), (n, n)) for _ in range(L)]   # half the He scale
x, c = rng.normal(size=n), rng.normal(size=n)   # an input, and the loss c . h_L

def forward(h, residual):
    hs = []
    for W in Ws:
        hs.append(h)                             # keep each block's input
        f = np.maximum(W @ h, 0)
        h = h + f if residual else f
    return h, hs

def grad_at_input(residual):
    _, hs = forward(x, residual)
    g = c.copy()                                 # dLoss/dh_L
    for W, h in zip(Ws[::-1], hs[::-1]):         # backward, last block first
        gf = W.T @ (g * (W @ h > 0))             # through ReLU(W h)
        g = g + gf if residual else gf           # the shortcut passes g on unchanged
    return g

gp, gr = np.linalg.norm(grad_at_input(False)), grad_at_input(True)
num = (c @ forward(x + 1e-6 * np.eye(n)[0], True)[0] - c @ forward(x - 1e-6 * np.eye(n)[0], True)[0]) / 2e-6
print(f"|grad| at the output {np.linalg.norm(c):.3f}; at the input: plain {gp:.3e}, residual {np.linalg.norm(gr):.3e}")
print(f"ratio {np.linalg.norm(gr) / gp:.3e}")
print(f"first input, residual: backprop {gr[0]:.6f}, central difference {num:.6f}")
```

```text output-of="residual.py"
|grad| at the output 4.505; at the input: plain 1.606e-07, residual 2.578e+02
ratio 1.605e+09
first input, residual: backprop -40.741222, central difference -40.741222
```

Without shortcuts the gradient shrinks from 4.505 at the output to $1.606 \times 10^{-7}$ at the input, so the first layers would hardly learn. With shortcuts it is 257.8, about $1.6 \times 10^{9}$ times larger, and backpropagation agrees with the central difference to six decimals. The residual gradient has grown, because each factor $I + J_l$ stretches some directions a little; real residual networks keep it in check with batch normalisation, often initialised so that every block starts as the identity.

<Quiz id="q7" />

## A CNN on handwritten digits in PyTorch {#pytorch}

scikit-learn ships 1,797 handwritten digits as 8 × 8 greyscale images with pixel values from 0 to 16, in 10 classes. The program below holds out a quarter of them, 450 digits, as a test set, stratified by class, scales the pixels to [0, 1] and trains the CNN of Figure 4: two stages of 3 × 3 convolution with padding 1, ReLU and 2 × 2 max pooling, with 8 and then 16 channels, followed by flattening and one dense layer to 10 logits. By the formula of the channels section, its parameters are

$$
\begin{aligned}
(9 + 1) \cdot 8 &= 80,\\
(72 + 1) \cdot 16 &= 1168,\\
(64 + 1) \cdot 10 &= 650,
\end{aligned}
$$

1,898 in total.

![A vertical diagram of the digits CNN. Input 1 × 8 × 8. Conv 3 × 3 with 8 kernels and ReLU: 8 × 8 × 8, 80 parameters. Max pool 2 × 2: 8 × 4 × 4. Conv 3 × 3 with 16 kernels and ReLU: 16 × 4 × 4, 1168 parameters. Max pool 2 × 2: 16 × 2 × 2. Flatten: 64. Linear: 10 logits, 650 parameters.](figures/digits-cnn.svg)

*Figure 4. The digits CNN, with the shape after each layer and the parameters of each layer that has any.*

The model, the [training loop](/training-deep-networks#pytorch) and the accuracy, the part that differs from the dense networks of the earlier chapters:

```python id="cnn-core"
def make_cnn():
    return nn.Sequential(
        nn.Conv2d(1, 8, 3, padding=1), nn.ReLU(), nn.MaxPool2d(2),     # 8 x 4 x 4
        nn.Conv2d(8, 16, 3, padding=1), nn.ReLU(), nn.MaxPool2d(2),    # 16 x 2 x 2
        nn.Flatten(), nn.Linear(16 * 2 * 2, 10))                       # 64 -> 10 logits

def train(net, augment=None, epochs=30):
    opt = torch.optim.Adam(net.parameters(), lr=0.01)
    for epoch in range(epochs):
        net.train()
        for idx in torch.randperm(len(Xtr_t)).split(32):            # mini-batches of 32
            xb = Xtr_t[idx] if augment is None else augment(Xtr_t[idx])
            loss = nn.functional.cross_entropy(net(xb), ytr_t[idx])
            opt.zero_grad()
            loss.backward()
            opt.step()
    net.eval()
    return net

def accuracy(net, X):
    with torch.no_grad():
        return (net(X).argmax(1) == yte_t).float().mean().item()
```

The full program also loads the data and trains this CNN for 30 epochs and, as a baseline, scikit-learn's `MLPClassifier` with one hidden layer of 100 units. It tests both on the test digits moved one pixel to the right, trains a second CNN on shifted copies, and counts the parameters of two classic models for 28 × 28 images. It also applies PyTorch's `conv2d` to the corner of Figure 1 and gets the map $S$, so PyTorch computes the cross-correlation.

<details><summary>Full program</summary>

```python title="cnn_digits.py"
import torch
from torch import nn
from sklearn.datasets import load_digits
from sklearn.model_selection import train_test_split
from sklearn.neural_network import MLPClassifier

torch.manual_seed(0)
torch.use_deterministic_algorithms(True)
torch.set_num_threads(1)
corner = torch.zeros(1, 1, 6, 6)
corner[..., 1, 1:5] = corner[..., 1:5, 1] = 1                 # the corner of Figure 1
vedge = torch.tensor([[-1.0, 0.0, 1.0]] * 3).reshape(1, 1, 3, 3)
print("conv2d on the corner:", nn.functional.conv2d(corner, vedge).int()[0, 0].tolist())
X, y = load_digits(return_X_y=True)                  # 1797 images, 8 x 8, values 0 to 16
Xtr, Xte, ytr, yte = train_test_split(X / 16, y, test_size=0.25, random_state=0, stratify=y)
img = lambda a: torch.tensor(a, dtype=torch.float32).reshape(-1, 1, 8, 8)
Xtr_t, Xte_t, ytr_t, yte_t = img(Xtr), img(Xte), torch.tensor(ytr), torch.tensor(yte)

def make_cnn():
    return nn.Sequential(
        nn.Conv2d(1, 8, 3, padding=1), nn.ReLU(), nn.MaxPool2d(2),     # 8 x 4 x 4
        nn.Conv2d(8, 16, 3, padding=1), nn.ReLU(), nn.MaxPool2d(2),    # 16 x 2 x 2
        nn.Flatten(), nn.Linear(16 * 2 * 2, 10))                       # 64 -> 10 logits

def train(net, augment=None, epochs=30):
    opt = torch.optim.Adam(net.parameters(), lr=0.01)
    for epoch in range(epochs):
        net.train()
        for idx in torch.randperm(len(Xtr_t)).split(32):            # mini-batches of 32
            xb = Xtr_t[idx] if augment is None else augment(Xtr_t[idx])
            loss = nn.functional.cross_entropy(net(xb), ytr_t[idx])
            opt.zero_grad()
            loss.backward()
            opt.step()
    net.eval()
    return net

def accuracy(net, X):
    with torch.no_grad():
        return (net(X).argmax(1) == yte_t).float().mean().item()

net = train(make_cnn())
hand = (3 * 3 * 1 + 1) * 8 + (3 * 3 * 8 + 1) * 16 + (64 + 1) * 10
print("CNN parameters:", sum(p.numel() for p in net.parameters()), "by hand:", hand)
Xs = nn.functional.pad(Xte_t, (1, 0))[..., :8]       # every test digit one pixel right
print(f"CNN test accuracy {accuracy(net, Xte_t):.4f}, shifted {accuracy(net, Xs):.4f}")
mlp = MLPClassifier(random_state=0, max_iter=1000).fit(Xtr, ytr)  # one hidden layer of 100
size = sum(w.size for w in mlp.coefs_ + mlp.intercepts_)
shifted = mlp.score(Xs.reshape(-1, 64).numpy(), yte)
print(f"MLP test accuracy {mlp.score(Xte, yte):.4f}, shifted {shifted:.4f}, parameters {size}")

def jitter(xb):                                      # move a batch up to one pixel each way
    i, j = torch.randint(0, 3, (2,)).tolist()
    return nn.functional.pad(xb, (1, 1, 1, 1))[..., i:i + 8, j:j + 8]
aug = train(make_cnn(), jitter)
print(f"CNN trained on shifted copies: test {accuracy(aug, Xte_t):.4f}, shifted {accuracy(aug, Xs):.4f}")

count = lambda m: sum(p.numel() for p in m.parameters())
plain = nn.Sequential(nn.Flatten(), nn.Linear(784, 512), nn.ReLU(), nn.Dropout(0.5),
                      nn.Linear(512, 256), nn.ReLU(), nn.Dropout(0.5), nn.Linear(256, 10))
def mnist_cnn(pools):                                # conv, conv, then 1 or 2 pools
    first = [nn.MaxPool2d(2)] if pools == 2 else []
    side = 28 // 2 ** pools
    return nn.Sequential(nn.Conv2d(1, 32, 3, padding=1), nn.ReLU(), *first,
                         nn.Conv2d(32, 64, 3, padding=1), nn.ReLU(), nn.MaxPool2d(2),
                         nn.Flatten(), nn.Linear(64 * side * side, 128), nn.ReLU(),
                         nn.Dropout(0.25), nn.Linear(128, 10))
for m in (plain, mnist_cnn(1), mnist_cnn(2)):
    m.eval()
    print(count(m), "parameters, output", tuple(m(torch.zeros(1, 1, 28, 28)).shape))
```

</details>

```text output-of="cnn_digits.py"
conv2d on the corner: [[1, -1, 0, -1], [1, -2, 0, -1], [0, -3, 0, 0], [0, -2, 0, 0]]
CNN parameters: 1898 by hand: 1898
CNN test accuracy 0.9800, shifted 0.6444
MLP test accuracy 0.9800, shifted 0.4911, parameters 7510
CNN trained on shifted copies: test 0.9556, shifted 0.9489
535818 parameters, output (1, 10)
1625866 parameters, output (1, 10)
421642 parameters, output (1, 10)
```

PyTorch's count agrees with the formula. On the 450 test digits the CNN and the dense network both reach 98.0%, the CNN with 1,898 parameters against 7,510. With only 64 inputs a dense network is affordable; the gap in parameters grows with the image, because a dense layer grows with the number of pixels and a convolution does not. Moving every test digit one pixel to the right shows the difference in structure: the CNN falls to 64.4% and the dense network to 49.1%. Neither is invariant to a shift of an eighth of the width, but the shared kernels still find the strokes in their new place, while the dense weights are tied to fixed pixels.

**Parameter counts are not automatically smaller.** The last three lines count two classic models for 28 × 28 digits, built but not trained. A dense 784–512–256–10 network has 535,818 parameters. A CNN with two 3 × 3 convolutions of 32 and 64 channels and a single pool before a dense layer of 128 units has 1,625,866, about three times more, because the pool leaves a 64 × 14 × 14 map and its first dense layer alone has $12\,544 \times 128 + 128 = 1\,605\,760$ parameters. A second pool after the first convolution leaves 64 × 7 × 7 and brings the total down to 421,642. Replacing the flattening and the first dense layer by global average pooling and a single 64-to-10 layer would leave 19,466.

## Data augmentation {#augmentation}

A CNN overfits a small training set, and its architecture gives it no tolerance to rotation or scale. **Data augmentation** makes new training images from the existing ones by transformations that keep the label: shifts by a pixel or two, small rotations and scalings, crops, flips, changes of brightness and contrast, a little noise. Each epoch the network sees a different random version of every image, so it must rely on what stays the same.

The last training run of the program shows the effect. Each mini-batch is moved by up to one pixel in each direction at random. The augmented CNN scores 95.6% on the test digits, a little below the 98.0% of the plain one after the same 30 epochs, but 94.9% on the shifted digits, where the plain CNN had 64.4%.

The label must stay true. Horizontal flips suit photographs of animals or vehicles, but they turn a 2 into a mirror image that is no digit, and a half turn makes a 6 look like a 9. Colour jitter changes hue and saturation, which a greyscale image does not have; vary brightness and contrast instead. Augmentation applies to the training data only, freshly at random every epoch; validation and test images stay as they are, so their scores measure the real task.

## Saliency maps and Grad-CAM {#saliency}

[Explaining models](/explaining-models#saliency) asked which features a model relies on. For an image classifier the features are pixels, and the answer can be drawn as a heat map over the image.

A **saliency map** shows, for every pixel, the size of the gradient of the class score $y^t$ (the logit of class $t$), $|\partial y^t / \partial x_{ij}|$, maximised over the colour channels. One backward pass computes it. It marks the pixels whose small changes would move the score most, at full resolution but noisily.

**Grad-CAM** works on the last convolutional layer instead, whose maps $A_1, \dots, A_C$ still have a spatial layout but hold high-level features. It weighs each channel by the average gradient of the class score over that map, then adds the weighted maps and keeps the positive part:

$$
\begin{aligned}
\alpha_c &= \frac{1}{Z} \sum_{i,j} \frac{\partial y^t}{\partial A_c(i,j)},\\
L^t &= \mathrm{ReLU}\Big(\sum_{c} \alpha_c A_c\Big),
\end{aligned}
$$

where $Z$ is the number of positions. The map $L^t$ is then enlarged to the image size and laid over it.

**A worked example.** The last layer has two channels with 2 × 2 maps,

$$
A_1 = \begin{bmatrix} 2 & 0 \\ 1 & 0 \end{bmatrix}, \qquad
A_2 = \begin{bmatrix} 0 & 1 \\ 0 & 3 \end{bmatrix},
$$

and the head is global average pooling followed by a linear layer with weights 2 and −1 for the class "seven" and bias 0. The score is $y = 2 \cdot 0.75 - 1 \cdot 1 = 0.5$. Each entry of $A_1$ enters the score with weight $2/4$, so $\alpha_1 = 0.5$, and likewise $\alpha_2 = -0.25$. Then

$$
\begin{aligned}
0.5\,A_1 - 0.25\,A_2 &= \begin{bmatrix} 1 & -0.25 \\ 0.5 & -0.75 \end{bmatrix},\\
\mathrm{ReLU}(0.5\,A_1 - 0.25\,A_2) &= \begin{bmatrix} 1 & 0 \\ 0.5 & 0 \end{bmatrix}.
\end{aligned}
$$

The evidence for "seven" lies in the left half of the image, strongest at the top. With a head of global average pooling and one linear layer, $\alpha_c$ is always the class weight divided by $Z$, and Grad-CAM reduces to the older class activation map.

The Grad-CAM map has the resolution of the last convolutional layer, only 4 × 4 in the digits network, so it locates evidence coarsely. A plausible heat map also proves little: some saliency methods give nearly the same pictures after the trained weights are replaced by random ones, so check that a map changes when the model does.

## When training goes wrong {#troubleshooting}

One test catches many problems early: [train on a single small batch](/training-deep-networks#loop) until the loss is near zero. A model that cannot overfit 32 images has a bug in its data, shapes or loss. The table lists the common symptoms.

| Symptom | Likely cause | What to try |
|---|---|---|
| Shape error at the first dense layer | the flattened size was computed by hand and is wrong | print `x.shape` after each layer for one dummy batch, or use `nn.LazyLinear` |
| Loss stays near $\ln 10 \approx 2.303$ for 10 classes | the outputs are nearly uniform: learning rate far off, labels misaligned, inputs not scaled | overfit one batch; check a few images against their labels; scale inputs |
| Loss jumps or becomes NaN | learning rate too high, exploding gradients | lower the rate; clip with `clip_grad_norm_` on `model.parameters()` between `backward()` and `step()` |
| Training accuracy high, validation much lower | overfitting | augmentation, dropout, weight decay, early stopping, a GAP head |
| Both accuracies low | underfitting | more channels or layers, longer training, less regularisation |
| Evaluation scores vary between runs on the same data | the model was left in training mode, so dropout and batch normalisation still act | call `model.eval()` and use `torch.no_grad()` to evaluate, `model.train()` before training |
| One class is almost always wrong | class imbalance | class weights in the loss, resampling |
| Out of memory or very slow | batches or images too large | smaller batches; mixed precision with `torch.autocast` |

A 10-class model that knows nothing has loss $-\ln(1/10) = \ln 10$: a good sign at the start of training, a bad one after many epochs. [Clipping and early stopping](/training-deep-networks#early-stopping), [dropout](/training-deep-networks#dropout) and [weight decay](/training-deep-networks#weight-decay) are developed in the previous chapter, class weights in [the chapter on imbalanced classes](/ml-pipelines-leakage-and-imbalance#imbalance).

<Quiz id="q8" />

> [!NOORAL] Practice in Nooral
> - [Training on digits, with the confusion matrix](nooral:lesson/cn-training) trains a small CNN and shows which digits it confuses.
> - [Data augmentation: more images from the same ones](nooral:lesson/cn-augment) shows the transformed copies a network trains on.
> - [Saliency maps and Grad-CAM](nooral:lesson/cn-explain) draws both maps for one prediction.
> - [Five thousand numbers to read a digit](nooral:challenge/cn-ch-digits) asks you to build a digit classifier that reaches a set accuracy.

## A last exercise {#last-exercise}

**Problem.** A network for 32 × 32 colour images has a 3 × 3 convolution with 32 kernels, stride 1 and padding 1, then a 3 × 3 convolution with 64 kernels, stride 2 and padding 1, each followed by ReLU, then global average pooling and a dense layer to 10 classes. Give the shape after each layer, the number of parameters, and the receptive field of a unit of the second convolution.

> [!SOLUTION] Show solution
>
> 1. The first convolution keeps the size, since $\lfloor (32 + 2 - 3)/1 \rfloor + 1 = 32$. Its output is 32 × 32 × 32, and it has $(3 \cdot 3 \cdot 3 + 1) \cdot 32 = 896$ parameters.
> 2. The second has stride 2:
>
>    $$
>    \left\lfloor \frac{32 + 2 - 3}{2} \right\rfloor + 1 = 15 + 1 = 16,
>    $$
>
>    so its output is 64 × 16 × 16, with $(3 \cdot 3 \cdot 32 + 1) \cdot 64 = 18\,496$ parameters.
> 3. Global average pooling leaves 64 numbers and has no parameters. The dense layer has $64 \cdot 10 + 10 = 650$.
> 4. In total, $896 + 18\,496 + 650 = 20\,042$ parameters.
> 5. The receptive field grows to $1 + 2 \cdot 1 = 3$ after the first convolution, whose jump stays 1, and to $3 + 2 \cdot 1 = 5$ after the second. Its stride 2 doubles the jump for any later layer but does not widen this layer's own field.

Images have their structure in two dimensions. Text, speech and measurements over time have it in one, along time, and [the next chapter](/rnns-neural-nets-in-time) builds networks that read a sequence step by step and carry a memory from one step to the next.
