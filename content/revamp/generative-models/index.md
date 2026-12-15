---
title: "Generative Models: Autoencoders, VAEs, GANs and Diffusion"
slug: "generative-models"
date: "2026-12-14"
updated: "2026-12-14"
description: "How a model learns to produce new data: autoencoders and their bottleneck, variational autoencoders with the ELBO and the reparameterisation trick, GANs and their minimax game, and diffusion models that learn to remove noise, each derived and checked numerically."
tags: [machine-learning, deep-learning, generative-models, autoencoder, vae, gan, diffusion, numpy, pytorch]
series: "Machine Learning with Python"
series_order: 30
teaches: [autoencoder, bottleneck, variational-autoencoder, elbo, reparameterization-trick, gaussian-kl-closed-form, latent-space-interpolation, gan-minimax, discriminator-generator, mode-collapse, diffusion-forward-process, noise-schedule, denoising-objective, ddpm-sampling, generative-families-comparison, pytorch-vae]
mentions: [kl-divergence, gaussian-distribution, maximum-likelihood-estimation, pca-via-svd, autoencoder-as-nonlinear-pca, reconstruction-error-anomaly, generative-vs-discriminative, gaussian-mixture-model, em-algorithm, log-loss-cross-entropy, next-token-prediction, numerical-gradient-check, pytorch-training-loop, reinforce]
prerequisites: [probability-and-statistics-for-ml, pca-and-dimensionality-reduction, neural-nets-the-talk-of-the-town, training-deep-networks]
merged_from: []
---

The language model of [the previous chapter](/language-models-and-tokenization) writes new text one token at a time. It is a generative model: it has learned a probability distribution over text and can draw new samples from it. This chapter builds generative models for data that does not come as a sequence, such as images. It starts with the autoencoder, which learns a compact code for each example, turns it into the variational autoencoder, which can generate, and then covers the two other main families: generative adversarial networks, where two networks compete, and diffusion models, which learn to remove noise step by step. Each idea is derived, and every derivation is checked with a short program.

**Prerequisites:** the Gaussian distribution, maximum likelihood and the KL divergence from [probability and statistics](/probability-and-statistics-for-ml), PCA from [dimensionality reduction](/pca-and-dimensionality-reduction), and backpropagation and the PyTorch training loop from [neural networks](/neural-nets-the-talk-of-the-town) and [training deep networks](/training-deep-networks#pytorch).

## What a generative model learns {#generative}

A classifier is **discriminative**: it learns $P(y \mid \mathbf{x})$, the label given the input, and has nothing to say about which inputs are likely. A **generative model** learns the distribution of the data itself, $p(\mathbf{x})$, or $p(\mathbf{x} \mid y)$ for each class. With it one can do two things a classifier cannot: draw new examples that look like the training data, and judge how typical a given example is.

The series has met simple generative models already. [Naive Bayes, LDA and QDA](/naive-bayes-have-you-been-spammed#generative-vs-discriminative) model each class as a product of simple distributions or as a Gaussian, and a [Gaussian mixture](/unleashing-hidden-patterns-an-introduction-to-unsupervised-learning#gmm) models $p(\mathbf{x})$ as a weighted sum of Gaussians. Sampling from a mixture takes two steps: pick a component $k$ with probability $\pi_k$, then draw $\mathbf{x}$ from that component's Gaussian. The component index is a **latent variable**, a hidden cause that is never observed in the data.

Images need something far more flexible. Even an 8 × 8 digit has 64 pixels whose values depend on each other in complicated ways. The models of this chapter keep the two-step recipe but make it continuous and learnable: draw a short code $\mathbf{z}$ from a simple distribution such as the standard normal $\mathcal{N}(\mathbf{0}, I)$, then let a neural network turn $\mathbf{z}$ into an image. The difficulty is training. The data contains only the images, never the codes that would have produced them, and the likelihood

$$
p_\theta(\mathbf{x}) = \int p_\theta(\mathbf{x} \mid \mathbf{z})\, p(\mathbf{z})\, d\mathbf{z}
$$

is an integral over every possible code, which cannot be computed when $p_\theta(\mathbf{x} \mid \mathbf{z})$ is a neural network. Each family in this chapter is a different way around that integral.

## Autoencoders and the bottleneck {#autoencoder}

An **autoencoder** is a network trained to reproduce its input. An **encoder** $f$ maps an input $\mathbf{x}$ with $d$ numbers to a **code** $\mathbf{z} = f(\mathbf{x})$ with $k$ numbers, and a **decoder** $g$ maps the code back to a reconstruction $\hat{\mathbf{x}} = g(\mathbf{z})$. Training minimises the **reconstruction error**, for example the squared error $\lVert \mathbf{x} - g(f(\mathbf{x})) \rVert^2$ averaged over the training set.

The task is only interesting because of the **bottleneck** $k < d$. If the code were as wide as the input, the network could learn the identity map, reproduce every input perfectly and learn nothing. Forced through a few numbers, it must keep what matters most about the data and drop the rest.

![Two diagrams. Top, an autoencoder: an input x of 64 pixels goes into an encoder, which narrows to a code z of 4 numbers; a decoder widens it back to a reconstruction x-hat of 64 pixels, and the loss measures how far x-hat is from x. Bottom, a variational autoencoder: the encoder outputs two vectors, mu and log sigma squared; a noise vector epsilon drawn from N(0, I) enters from below, and z = mu + sigma times epsilon goes into the decoder, which outputs x-hat. The mean and variance are pulled towards N(0, I) by a KL term, and the output is scored on how well it rebuilds x.](figures/autoencoder.svg)

*Figure 1. An autoencoder (top) and a variational autoencoder (bottom). The VAE's encoder outputs a distribution over codes, and a random draw from it goes to the decoder.*

**A linear autoencoder finds the PCA subspace.** When the encoder and decoder are plain matrices, $\mathbf{z} = \mathbf{x}E$ and $\hat{\mathbf{x}} = \mathbf{z}D$, and the loss is squared error on centred data, the best reconstruction with $k$ numbers is the projection onto the top $k$ principal components, as [the PCA chapter](/pca-and-dimensionality-reduction#reconstruction) proved. Pierre Baldi and Kurt Hornik showed in 1989 that gradient descent on the autoencoder lands there too: every local minimum of this loss is a global one. [The PCA chapter](/pca-and-dimensionality-reduction#autoencoder) checked this on the wine data; the program below checks it on the 1797 digits bundled with scikit-learn. It first computes PCA's error for codes of several sizes, then trains a linear autoencoder with a code of 4 by gradient descent and compares the two.

```python title="ae_pca.py"
import numpy as np
from sklearn.datasets import load_digits

X = load_digits().data / 16                        # 1797 images, 64 pixels in [0, 1]
X = X - X.mean(axis=0)                             # centre every pixel
err = lambda R: np.mean(np.sum((X - R) ** 2, axis=1))   # squared error per image
Vt = np.linalg.svd(X, full_matrices=False)[2]      # principal directions, as rows
for k in (0, 2, 4, 8, 16):
    print(f"PCA with a code of {k:2d}: error {err(X @ Vt[:k].T @ Vt[:k]):.4f}")

rng = np.random.default_rng(0)                     # a linear autoencoder with a code of 4
E, D = rng.normal(0, 0.1, (64, 4)), rng.normal(0, 0.1, (4, 64))
for step in range(2001):
    if step in (0, 100, 300, 2000):
        print(f"autoencoder, step {step:4d}: error {err(X @ E @ D):.4f}")
    Z = X @ E                                      # encode: one code of 4 per image
    G = 2 * (Z @ D - X) / len(X)                   # gradient at the reconstruction
    E, D = E - 0.5 * X.T @ (G @ D.T), D - 0.5 * Z.T @ G
Q = np.linalg.qr(D.T)[0]                           # orthonormal basis of the decoder's span
print("cosines to the PCA subspace:", np.round(np.linalg.svd(Vt[:4] @ Q)[1], 4))
```

```text output-of="ae_pca.py"
PCA with a code of  0: error 4.6933
PCA with a code of  2: error 3.3553
PCA with a code of  4: error 2.4070
PCA with a code of  8: error 1.5304
PCA with a code of 16: error 0.7068
autoencoder, step    0: error 4.8496
autoencoder, step  100: error 2.4081
autoencoder, step  300: error 2.4071
autoencoder, step 2000: error 2.4070
cosines to the PCA subspace: [1. 1. 1. 1.]
```

A code of 0 numbers can only predict the average digit, so its error, 4.69 per image, is the total variance of the data. A wider bottleneck keeps more: 4 numbers leave an error of 2.41, and 16 leave 0.71. The autoencoder reaches PCA's error for a code of 4 to every printed digit. Its matrices are not the principal directions, because any invertible $4 \times 4$ mixing $E \to EA$, $D \to A^{-1}D$ gives the same reconstruction, but the cosines of the angles between the decoder's 4 directions and the top 4 principal directions are all 1, so the two span the same subspace.

With non-linear layers in the encoder and decoder, an autoencoder can do better than PCA at the same code size, because it can follow a curved surface through the data where PCA can only fit a flat one. Autoencoders are used to compress data, to remove noise (a **denoising autoencoder** is fed a corrupted input and trained to rebuild the clean one), and to flag anomalies by their large reconstruction error, as in the [PCA chapter](/pca-and-dimensionality-reduction#reconstruction-anomaly).

A plain autoencoder is a poor generator, though. Nothing in its loss says where in code space the codes should lie. The training codes form scattered clumps with gaps between them, and a code picked at random, or halfway between two training codes, often decodes to something that looks like no digit at all. The variational autoencoder fixes this.

Nooral, which runs entirely in your browser and sends nothing anywhere, trains a non-linear autoencoder on 16 × 16 digits: the encoder squeezes the 256 pixels through a hidden layer of 64 units into a code of 4 numbers. Switch the code size and compare the test losses and the rebuilt digits.

<NooralReplay topic="gen-ae" input="verify/nooral/ae-bottleneck.json" label="Replay this autoencoder in Nooral" />

<Quiz id="q1" />

## The variational autoencoder and the ELBO {#vae}

The **variational autoencoder** (VAE), introduced by Diederik Kingma and Max Welling in 2013, turns the autoencoder into a proper latent-variable model. It has three parts:

- a **prior** over codes, $p(\mathbf{z}) = \mathcal{N}(\mathbf{0}, I)$;
- a **decoder** $p_\theta(\mathbf{x} \mid \mathbf{z})$, a network that maps a code to the parameters of a distribution over images, for example one Bernoulli probability per pixel;
- an **encoder** $q_\phi(\mathbf{z} \mid \mathbf{x}) = \mathcal{N}\bigl(\boldsymbol{\mu}_\phi(\mathbf{x}), \operatorname{diag}\boldsymbol{\sigma}^2_\phi(\mathbf{x})\bigr)$, a network that maps an image to a Gaussian over codes.

The goal is maximum likelihood, to make $\ln p_\theta(\mathbf{x})$ large for the training images, but that needs the integral from the first section, and the true posterior $p_\theta(\mathbf{z} \mid \mathbf{x})$, the distribution of codes that could have produced $\mathbf{x}$, is just as intractable. The encoder is a learned approximation of that posterior. For a Gaussian mixture the [EM algorithm](/unleashing-hidden-patterns-an-introduction-to-unsupervised-learning#gmm) computes the exact posterior of every example in its E-step; a VAE cannot, so it trains one network that approximates the posterior of any input. This is called **amortised inference**.

**Deriving the ELBO.** Write $q$ for $q_\phi(\mathbf{z} \mid \mathbf{x})$ and $\mathbb{E}_q$ for an average over $\mathbf{z} \sim q$. Since $\ln p(\mathbf{x})$ does not depend on $\mathbf{z}$, it equals its own average over $q$. By Bayes' rule $p(\mathbf{x}) = p(\mathbf{x}, \mathbf{z})/p(\mathbf{z} \mid \mathbf{x})$; multiply and divide by $q$ inside the logarithm:

$$
\begin{aligned}
\ln p(\mathbf{x})
&= \mathbb{E}_q\Bigl[\ln \frac{p(\mathbf{x}, \mathbf{z})}{p(\mathbf{z} \mid \mathbf{x})}\Bigr]\\
&= \mathbb{E}_q\Bigl[\ln \frac{p(\mathbf{x}, \mathbf{z})}{q}\Bigr]
 + \mathbb{E}_q\Bigl[\ln \frac{q}{p(\mathbf{z} \mid \mathbf{x})}\Bigr]\\
&= \mathrm{ELBO} + \mathrm{KL}\bigl(q \,\Vert\, p(\mathbf{z} \mid \mathbf{x})\bigr).
\end{aligned}
$$

The [KL divergence](/probability-and-statistics-for-ml#entropy) is never negative, so $\ln p(\mathbf{x}) \ge \mathrm{ELBO}$, with equality exactly when $q$ is the true posterior. The first term is therefore the **evidence lower bound** (the evidence is $p(\mathbf{x})$). Splitting $p(\mathbf{x}, \mathbf{z}) = p(\mathbf{x} \mid \mathbf{z})\,p(\mathbf{z})$ gives the form that is trained:

$$
\begin{aligned}
\mathrm{ELBO} = {}& \underbrace{\mathbb{E}_q\bigl[\ln p_\theta(\mathbf{x} \mid \mathbf{z})\bigr]}_{\text{reconstruction}}\\
&- \underbrace{\mathrm{KL}\bigl(q_\phi(\mathbf{z} \mid \mathbf{x}) \,\Vert\, p(\mathbf{z})\bigr)}_{\text{stay near the prior}} .
\end{aligned}
$$

Training maximises the ELBO over both networks at once, which pushes $\ln p(\mathbf{x})$ up and makes the encoder a better approximation of the posterior. In practice one minimises $-\mathrm{ELBO}$, which is the sum of the two terms below.

The **reconstruction term** says: draw a code from the encoder's distribution, decode it, and score how well the result explains $\mathbf{x}$. With a Bernoulli decoder, $-\ln p_\theta(\mathbf{x} \mid \mathbf{z})$ is the binary cross-entropy summed over pixels; with a Gaussian decoder of fixed variance it is the squared error up to a scale and a constant. This is the autoencoder's loss, computed from a noisy code.

The **KL term** pulls every image's code distribution towards $\mathcal{N}(\mathbf{0}, I)$. That is what makes a VAE a generator: the codes of all training images are packed around the origin with overlapping clouds instead of scattered clumps, so a fresh $\mathbf{z} \sim \mathcal{N}(\mathbf{0}, I)$ lands where the decoder has learned something, and $g(\mathbf{z})$ is a new image. The two terms pull against each other. The KL term alone would give every image the same code distribution, the prior, and the code would carry no information. The reconstruction term alone would shrink $\boldsymbol{\sigma}$ to zero and turn the VAE back into a plain autoencoder.

<Quiz id="q2" />

## The Gaussian KL in closed form {#kl}

The KL term has a formula, which is one reason the encoder is Gaussian. For one coordinate with $q = \mathcal{N}(\mu, \sigma^2)$ and $p = \mathcal{N}(0, 1)$, the log-densities are

$$
\begin{aligned}
\ln q(z) &= -\tfrac{1}{2}\ln 2\pi - \ln\sigma - \frac{(z - \mu)^2}{2\sigma^2},\\
\ln p(z) &= -\tfrac{1}{2}\ln 2\pi - \frac{z^2}{2}.
\end{aligned}
$$

Under $q$, $\mathbb{E}[(z - \mu)^2] = \sigma^2$ and $\mathbb{E}[z^2] = \mu^2 + \sigma^2$, so

$$
\begin{aligned}
\mathrm{KL}(q \Vert p) &= \mathbb{E}_q[\ln q(z) - \ln p(z)]\\
&= -\ln\sigma - \tfrac{1}{2} + \tfrac{1}{2}(\mu^2 + \sigma^2)\\
&= \tfrac{1}{2}\bigl(\mu^2 + \sigma^2 - 1 - \ln\sigma^2\bigr).
\end{aligned}
$$

With a diagonal covariance the coordinates are independent and their KLs add, so the KL term of a code of $k$ numbers is $\frac{1}{2}\sum_{j=1}^{k}(\mu_j^2 + \sigma_j^2 - 1 - \ln\sigma_j^2)$. It is zero only for $\mu = 0$ and $\sigma = 1$. The $\mu^2$ part pulls the mean to the origin, and the part $\sigma^2 - 1 - \ln\sigma^2$, which is never negative and is smallest at $\sigma^2 = 1$, stops the spread from shrinking to a point or blowing up. Encoders output $\ln\sigma^2$ rather than $\sigma$, because a network's output can be any real number while a variance must be positive. The gradients, which backpropagation needs, are $\partial\,\mathrm{KL}/\partial\mu = \mu$ and $\partial\,\mathrm{KL}/\partial \ln\sigma^2 = \frac{1}{2}(\sigma^2 - 1)$.

The program below evaluates the formula for a code of 2 numbers, compares it with a Monte Carlo estimate (the average of $\ln q(\mathbf{z}) - \ln p(\mathbf{z})$ over a million draws from $q$), and checks both gradients by central differences. The encoder outputs are those of the worked example in the next section.

```python title="kl.py"
import numpy as np

def kl(mu, logvar):                                # KL( N(mu, sigma^2) || N(0, 1) ), per coordinate
    return 0.5 * (mu**2 + np.exp(logvar) - 1 - logvar)

mu = np.array([-1.5408, 0.4668])                   # the encoder's outputs for one digit
logvar = np.array([-3.1667, -4.0331])
print("KL per coordinate:", np.round(kl(mu, logvar), 3), " total:", round(kl(mu, logvar).sum(), 3))

rng = np.random.default_rng(0)                     # Monte Carlo: average log q(z) - log p(z) over z ~ q
sd = np.exp(0.5 * logvar)
z = mu + sd * rng.standard_normal((1_000_000, 2))
log_q = -0.5 * ((z - mu) / sd) ** 2 - np.log(sd)   # the 1/sqrt(2 pi) factors cancel
log_p = -0.5 * z**2
print("Monte Carlo estimate:", round((log_q - log_p).sum(axis=1).mean(), 3))

h, e = 1e-6, np.eye(2)                             # gradient check of dKL/dmu = mu, dKL/dlogvar = (sigma^2 - 1)/2
g_mu = [(kl(mu + h * e[i], logvar).sum() - kl(mu - h * e[i], logvar).sum()) / (2 * h) for i in range(2)]
g_lv = [(kl(mu, logvar + h * e[i]).sum() - kl(mu, logvar - h * e[i]).sum()) / (2 * h) for i in range(2)]
print("dKL/dmu:     formula", mu, " numeric", np.round(g_mu, 4))
print("dKL/dlogvar: formula", np.round((np.exp(logvar) - 1) / 2, 4), " numeric", np.round(g_lv, 4))
```

```text output-of="kl.py"
KL per coordinate: [2.291 1.634]  total: 3.926
Monte Carlo estimate: 3.926
dKL/dmu:     formula [-1.5408  0.4668]  numeric [-1.5408  0.4668]
dKL/dlogvar: formula [-0.4789 -0.4911]  numeric [-0.4789 -0.4911]
```

The closed form and the simulation agree, and so do the gradients. Most of the KL here comes from the first coordinate, whose mean sits far from the origin, and from both standard deviations being much narrower than 1: the encoder is quite sure where this digit's code is.

<Quiz id="q3" />

## The reparameterisation trick {#reparam}

The reconstruction term is an average over codes drawn from $q_\phi$, and its gradient with respect to the encoder's weights is needed to train the encoder. A sampling step blocks backpropagation: a number drawn at random from $\mathcal{N}(\mu, \sigma^2)$ has no derivative with respect to $\mu$ or $\sigma$, because the draw itself is not a function of them.

The **reparameterisation trick** rewrites the draw as a function of the parameters and an independent noise source:

$$
\mathbf{z} = \boldsymbol{\mu} + \boldsymbol{\sigma} \odot \boldsymbol{\varepsilon},
\qquad \boldsymbol{\varepsilon} \sim \mathcal{N}(\mathbf{0}, I),
$$

where $\odot$ multiplies entry by entry and $\boldsymbol{\sigma} = \exp(\frac{1}{2}\ln\boldsymbol{\sigma}^2)$. This $\mathbf{z}$ has exactly the distribution $\mathcal{N}(\boldsymbol{\mu}, \operatorname{diag}\boldsymbol{\sigma}^2)$, but now the randomness is an input to the graph, like the data, and $\mathbf{z}$ is an ordinary differentiable function with $\partial z_j/\partial\mu_j = 1$ and $\partial z_j/\partial\sigma_j = \varepsilon_j$. The gradient of an average over $\boldsymbol{\varepsilon}$ is the average of the gradients, so one draw of $\boldsymbol{\varepsilon}$ per example gives an unbiased estimate, and backpropagation runs through the decoder, through $\mathbf{z}$, and into the encoder.

A one-line check: for $f(z) = z^2$ with $z \sim \mathcal{N}(\mu, \sigma^2)$, $\mathbb{E}[f] = \mu^2 + \sigma^2$, whose derivative in $\mu$ is $2\mu$. Through the trick, $\partial f/\partial\mu = 2z = 2(\mu + \sigma\varepsilon)$, whose average over $\varepsilon$ is also $2\mu$.

**A worked example.** In Nooral's VAE, trained on 16 × 16 digits with a code of 2 numbers, the encoder maps a test image of a 3 to

$$
\begin{aligned}
\boldsymbol{\mu} &= (-1.54,\ 0.467),\\
\ln\boldsymbol{\sigma}^2 &= (-3.17,\ -4.03),\\
\boldsymbol{\sigma} &= (0.205,\ 0.133).
\end{aligned}
$$

One draw of the noise is $\boldsymbol{\varepsilon} = (0.123, -0.853)$, so

$$
\begin{aligned}
z_1 &= -1.54 + 0.205 \times 0.123 = -1.52,\\
z_2 &= 0.467 + 0.133 \times (-0.853) = 0.353.
\end{aligned}
$$

The decoder turns $\mathbf{z}$ into an image whose reconstruction loss, the binary cross-entropy summed over the 256 pixels, is 45.0 nats. The KL term is the one computed above, $2.29 + 1.63 = 3.93$, so for this image and this draw

$$
\mathrm{ELBO} = -(45.0 + 3.93) = -49.0 .
$$

<NooralReplay topic="gen-reparam" input="verify/nooral/reparam-step.json" label="Replay this draw in Nooral" />

> [!DEEPER] Going deeper
> - **The other gradient estimator.** Without the trick, the gradient of $\mathbb{E}_{q_\phi}[f(\mathbf{z})]$ can be written as $\mathbb{E}_{q_\phi}[f(\mathbf{z})\,\nabla_\phi \ln q_\phi(\mathbf{z})]$, the score-function or REINFORCE estimator. It works for any distribution, discrete ones included, and is the basis of the policy gradient in [reinforcement learning](/reinforcement-learning-q-learning-and-policy-gradients#policy-gradient), but its variance is usually far higher, because it uses only the value of $f$ and not its slope.
> - **Discrete codes.** A categorical code cannot be written as a smooth function of its parameters. The Gumbel-softmax relaxation replaces it by a softmax of noisy logits with a temperature, which is differentiable and approaches a one-hot sample as the temperature falls.

<Quiz id="q4" />

## Walking the latent space {#latent}

Because the KL term packs the codes of all training images around the origin with overlapping clouds, the decoder has learned to produce something sensible everywhere in that region, and moving the code a little changes the image a little. Walking along a straight line between the codes $\mathbf{z}_a$ and $\mathbf{z}_b$ of two images,

$$
\mathbf{z}(\lambda) = (1 - \lambda)\,\mathbf{z}_a + \lambda\,\mathbf{z}_b,\qquad 0 \le \lambda \le 1,
$$

and decoding each point gives a gradual morph from one image to the other. With $\mathbf{z}_a = (-1, 2)$ and $\mathbf{z}_b = (2, -1)$, four evenly spaced points are $\lambda = 0, \frac{1}{3}, \frac{2}{3}, 1$, giving the codes $(-1, 2)$, $(0, 1)$, $(1, 0)$ and $(2, -1)$. A plain autoencoder's codes have gaps between them, and the points in the middle of such a walk often decode to smudges.

Two weaknesses of VAEs are worth knowing. Their samples tend to be blurry, because the reconstruction term with a Gaussian or Bernoulli decoder rewards the average of all the images that fit a code, and an average of slightly different sharp images is a blurred one. And a very powerful decoder, such as an autoregressive one, can model the images without looking at $\mathbf{z}$ at all; the encoder then outputs the prior for every input, the KL term drops to zero, and the code carries no information. This is called **posterior collapse**.

> [!DEEPER] Going deeper
> - **Weighting the KL term.** The β-VAE (Irina Higgins and co-authors, 2017) minimises reconstruction plus $\beta$ times the KL. With $\beta > 1$ the codes stay closer to the prior and their coordinates tend to capture separate factors of variation, at the cost of blurrier reconstructions; with $\beta < 1$ the model behaves more like a plain autoencoder. Starting training with a small $\beta$ and raising it, called KL annealing, is a common remedy for posterior collapse.
> - **Interpolating in many dimensions.** In $d$ dimensions a draw from $\mathcal{N}(\mathbf{0}, I)$ almost always has a length close to $\sqrt{d}$, about $22.6$ for $d = 512$. The midpoint of two independent draws has length close to $\sqrt{d/2} = 16.0$, a length the prior almost never produces, so models with large latent spaces often interpolate along the sphere (spherical linear interpolation) instead of the straight line.

> [!NOORAL] Practice in Nooral
> - [A map of codes you can walk](nooral:lesson/gm-vae-map) decodes every point of a VAE's 2-number code space and lets you walk across it.
> - [The KL term against reconstruction](nooral:topic/gen-kl) shows the codes spreading and blurring as the KL weight changes.
> - [Points on a walk through the latent map](nooral:exercise/gm-x-walk) asks for the codes along a straight walk and checks them.
> - [Write the reparameterisation](nooral:exercise/gm-x-code-reparam) asks for the function that turns means, log-variances and noise into codes.

## A VAE in PyTorch {#pytorch}

The program below trains a VAE on scikit-learn's 8 × 8 digits with a code of 2 numbers. The encoder outputs 4 numbers per image, split into $\boldsymbol{\mu}$ and $\ln\boldsymbol{\sigma}^2$; the decoder outputs one logit per pixel, so that each pixel is a Bernoulli probability. The function `terms` computes both parts of $-\mathrm{ELBO}$ per image, with the reparameterisation trick in one line and the KL in the closed form derived above. After training, the program recomputes the KL term with PyTorch's own `kl_divergence` for two Normal distributions, an independent implementation of the same formula.

```python title="torch_vae.py"
import torch
from torch import nn
from sklearn.datasets import load_digits

torch.manual_seed(0)
torch.use_deterministic_algorithms(True)
torch.set_num_threads(1)
X = torch.tensor(load_digits().data / 16, dtype=torch.float32)        # 1797 x 64, pixels in [0, 1]
enc = nn.Sequential(nn.Linear(64, 128), nn.ReLU(), nn.Linear(128, 4))  # mu and log var, 2 each
dec = nn.Sequential(nn.Linear(2, 128), nn.ReLU(), nn.Linear(128, 64))  # 64 pixel logits
opt = torch.optim.Adam([*enc.parameters(), *dec.parameters()], lr=1e-3)

def terms(x):                                      # the two terms of -ELBO, mean per image
    mu, logvar = enc(x).chunk(2, dim=1)
    z = mu + torch.exp(0.5 * logvar) * torch.randn_like(mu)             # reparameterisation
    rec = nn.functional.binary_cross_entropy_with_logits(dec(z), x, reduction="sum") / len(x)
    return rec, 0.5 * (mu**2 + logvar.exp() - 1 - logvar).sum() / len(x), mu, logvar

for epoch in range(200):
    for batch in torch.randperm(len(X)).split(64):
        rec, kl, _, _ = terms(X[batch])
        opt.zero_grad(); (rec + kl).backward(); opt.step()
with torch.no_grad():
    rec, kl, mu, logvar = terms(X)
    q = torch.distributions.Normal(mu, torch.exp(0.5 * logvar))
    kl_lib = torch.distributions.kl_divergence(q, torch.distributions.Normal(0.0, 1.0)).sum() / len(X)
print(f"reconstruction {rec:.2f}  KL {kl:.4f} (library {kl_lib:.4f})  ELBO {-(rec + kl):.2f}")
print("codes: mean", mu.mean(0).numpy().round(3), " sd", mu.std(0).numpy().round(3))
```

```text output-of="torch_vae.py"
reconstruction 21.79  KL 2.5595 (library 2.5595)  ELBO -24.35
codes: mean [-0.026 -0.052]  sd [1.021 0.976]
```

After 200 epochs the average image costs 21.79 nats of reconstruction and 2.56 nats of KL, an objective (the negative of the loss) of −24.35 nats per image, and the closed-form KL agrees with the library's to every printed digit. The last line shows the KL term at work: the means of all 1797 codes are centred near 0 with a spread near 1, the shape of the prior. New digits come from decoding fresh codes, `torch.sigmoid(dec(torch.randn(16, 2)))` for sixteen of them.

Three details matter in practice:

- Both terms are sums over a whole image (64 pixels, 2 code numbers) averaged over the batch. Averaging the cross-entropy over pixels instead, as the default `reduction="mean"` does, divides the reconstruction term by 64 and so weights the KL term 64 times more heavily, a common bug that produces blurry or identical samples.
- The pixel values here are grey levels anywhere between 0 and 1, where a Bernoulli variable is exactly 0 or 1. The cross-entropy is still a valid loss, but its smallest possible value is the entropy of the grey levels, so the reconstruction term cannot reach zero even for a perfect decoder. For the same reason the Bernoulli probabilities of grey-level images do not add up to one, so the −24.35 printed above (like the −49.0 of the worked example, whose pixels are also grey) is the value of the training objective and not a bound on a true log-likelihood; binarising the pixels, or using a decoder whose density is normalised on $[0, 1]$ (the continuous Bernoulli), restores the bound.
- With a properly normalised decoder, the ELBO is a lower bound on $\ln p(\mathbf{x})$ per image, so comparing two VAEs by their ELBO on held-out data is a fair comparison of their likelihood bounds.

## Generative adversarial networks {#gan}

A **generative adversarial network** (GAN), introduced by Ian Goodfellow and co-authors in 2014, drops the likelihood altogether. A **generator** $G$ maps noise $\mathbf{z} \sim \mathcal{N}(\mathbf{0}, I)$ to a sample $G(\mathbf{z})$, and a **discriminator** $D$ is a classifier that outputs the probability $D(\mathbf{x})$ that its input came from the data. The two are trained against each other: $D$ learns to tell real samples from generated ones, and $G$ learns to make $D$ call its samples real.

![A diagram of the GAN loop. Noise z drawn from N(0, I) enters the generator G, which outputs a generated sample G(z). The discriminator D receives the generated sample and a real sample x from the data, and outputs D of its input, the probability that it is real. A dashed arrow runs from D back to the generator: G learns from D. Two captions: D says real for x and fake for G(z); G tries to make D say real for G(z).](figures/gan.svg)

*Figure 2. The generator never sees the data. Everything it learns comes through the discriminator's gradient.*

**The minimax objective.** Write $p_{\text{data}}$ for the data distribution and $p_g$ for the distribution of $G(\mathbf{z})$. The game is $\min_G \max_D V(D, G)$ with the value

$$
\begin{aligned}
V(D, G) ={}& \mathbb{E}_{\mathbf{x} \sim p_{\text{data}}}[\ln D(\mathbf{x})]\\
&+ \mathbb{E}_{\mathbf{z}}\bigl[\ln\bigl(1 - D(G(\mathbf{z}))\bigr)\bigr].
\end{aligned}
$$

For the discriminator, $V$ is the negative of the [log loss](/logistic-regression-and-linear-classifiers#log-loss) of a binary classifier with label 1 for real and 0 for generated samples, so maximising over $D$ is ordinary classifier training. The generator appears only in the second term and tries to make it small.

**The optimal discriminator.** Fix $G$. Writing both expectations as integrals over $\mathbf{x}$,

$$
\begin{aligned}
V = \int \bigl[&p_{\text{data}}(\mathbf{x}) \ln D(\mathbf{x})\\
&+ p_g(\mathbf{x}) \ln\bigl(1 - D(\mathbf{x})\bigr)\bigr]\, d\mathbf{x},
\end{aligned}
$$

and $D$ can choose its value at each $\mathbf{x}$ separately. For $a, b > 0$ the function $a\ln y + b\ln(1 - y)$ on $(0, 1)$ has derivative $a/y - b/(1 - y)$, which is zero at $y = a/(a + b)$, and it is concave, so that is the maximum. Hence

$$
D^*(\mathbf{x}) = \frac{p_{\text{data}}(\mathbf{x})}{p_{\text{data}}(\mathbf{x}) + p_g(\mathbf{x})} .
$$

The best discriminator says "real" with exactly the probability that a point at $\mathbf{x}$ came from the data, given an even mix of real and generated points. For one-dimensional data from $\mathcal{N}(0, 1)$ and a generator that produces $\mathcal{N}(2, 1)$, the ratio of the densities is $e^{2 - 2x}$ and $D^*(x) = 1/(1 + e^{2x - 2})$, which falls from near 1 to near 0 and is exactly $\frac{1}{2}$ at $x = 1$, where the two densities cross.

![Two panels. Top: the data density, a bell curve centred at 0, and the generator density, a dashed bell curve centred at 2, on an axis from −3 to 5 with ticks at −2, 0, 2 and 4. Bottom: the optimal discriminator D*(x) on the same axis, an S-shaped curve that starts near 1 on the left, passes through 0.5 at x = 1, marked with a dot where the densities cross, and falls to near 0 on the right. The vertical axis is marked 0, 0.5 and 1.](figures/dstar.svg)

*Figure 3. The best discriminator against a generator that is off by 2. Where the generator puts too much mass, $D^*$ is below one half, and that is the signal $G$ follows.*

**What the generator minimises.** Put $D^*$ back into $V$. Let $m = \frac{1}{2}(p_{\text{data}} + p_g)$ be the even mixture. Then $D^* = p_{\text{data}}/(2m)$ and $1 - D^* = p_g/(2m)$, so

$$
\begin{aligned}
V(D^*, G) &= \mathbb{E}_{p_{\text{data}}}\Bigl[\ln \frac{p_{\text{data}}}{m}\Bigr]\\
&\quad + \mathbb{E}_{p_g}\Bigl[\ln \frac{p_g}{m}\Bigr] - 2\ln 2\\
&= -\ln 4 + 2\,\mathrm{JSD}(p_{\text{data}} \,\Vert\, p_g),
\end{aligned}
$$

where $\mathrm{JSD} = \frac{1}{2}\mathrm{KL}(p_{\text{data}} \Vert m) + \frac{1}{2}\mathrm{KL}(p_g \Vert m)$ is the **Jensen-Shannon divergence**. It is zero only when the two distributions are equal. So against a perfect discriminator, the generator's best move is $p_g = p_{\text{data}}$, where $D^* = \frac{1}{2}$ everywhere and $V = -\ln 4 = -1.386$: the discriminator can do no better than a coin toss.

**Training in practice.** Neither network is ever optimal. Training alternates gradient steps: one (or a few) on mini-batches to improve $D$, then one to improve $G$ through the current $D$. The generator also uses a different loss. Early in training $D$ rejects generated samples easily, say $D(G(\mathbf{z})) = 0.01$. With $D = \sigma(a)$ for a logit $a$, the slope of $\ln(1 - D)$ with respect to $a$ is $-\sigma(a) = -0.01$, so the minimax loss gives the generator almost no gradient exactly when it is worst. The **non-saturating** loss instead has $G$ maximise $\ln D(G(\mathbf{z}))$, whose slope is $1 - \sigma(a) = 0.99$. It has the same fixed point and is what GANs use.

In Nooral's GAN duel the data is a ring of 8 clusters in the plane. After 1500 steps the discriminator gives real points 0.52 and generated points 0.43 on average, both near one half, and the generated points cover all 8 clusters.

<NooralReplay topic="gen-gan-duel" input="verify/nooral/gan-duel.json" label="Replay this GAN in Nooral" />

<Quiz id="q5" />

## Mode collapse and other GAN failures {#mode-collapse}

The theory assumes the discriminator is optimal at every step. Real training is a game between two networks that each take small steps, and it fails in ways a single loss does not.

**Mode collapse** is the best known. The generator maps most of its noise to a few outputs that the current discriminator likes, covering only some of the modes (clusters) of the data. Each sample can look perfectly realistic; the set of samples lacks variety. The discriminator then learns to reject those outputs, and the generator jumps to other modes, so the two can chase each other around the data without settling. Nothing in the loss of a single generated sample rewards variety, which is why collapse is so common.

Other failures follow from the game. The parameters can oscillate instead of converging, because simultaneous gradient steps on a minimax problem can circle the equilibrium; if the discriminator wins too easily, the generator's gradient vanishes; and since a GAN has no likelihood, progress is judged by sample quality measures such as the Fréchet Inception Distance, which compares statistics of features of real and generated images.

> [!DEEPER] Going deeper
> - **Why simultaneous steps circle.** Take the game $\min_x \max_y\, xy$, whose equilibrium is $(0, 0)$. Simultaneous gradient steps are $x \leftarrow x - \eta y$ and $y \leftarrow y + \eta x$, which rotate the point and stretch its distance from the origin by $\sqrt{1 + \eta^2}$ per step. With $\eta = 0.1$, after 100 steps the point is $1.645$ times farther from the equilibrium than at the start.
> - **Remedies.** The Wasserstein GAN (Martin Arjovsky and co-authors, 2017) replaces the Jensen-Shannon divergence by the earth mover's distance, which gives useful gradients even when the two distributions do not overlap; it needs a critic with bounded slope, which the original paper enforced by clipping the weights and later work enforces more reliably with a gradient penalty or with spectral normalisation of the weights. Separate learning rates for the two networks and showing the discriminator statistics of a whole mini-batch also help against collapse.

> [!NOORAL] Practice in Nooral
> - [A generator and a discriminator in a duel](nooral:lesson/gm-gan) shows the discriminator's field and the generated points moving together.
> - [Mode collapse](nooral:topic/gen-mode-collapse) runs a duel that collapses onto a few clusters; compare it with the healthy run.
> - [Which clusters are covered?](nooral:exercise/gm-x-covered) gives sample counts per cluster and asks which modes the generator reaches.

<Quiz id="q6" />

## Diffusion: the forward process {#diffusion-forward}

**Diffusion models** take a different route. A fixed **forward process** destroys the data by adding a little Gaussian noise at each of $T$ steps until nothing but noise is left, and a network learns to undo one step at a time. Generating then means starting from pure noise and running the learned reverse steps. The idea goes back to Jascha Sohl-Dickstein and co-authors in 2015; the form used today, the denoising diffusion probabilistic model (DDPM), is from Jonathan Ho, Ajay Jain and Pieter Abbeel in 2020.

![Top: a chain of circles x0, x1, dots, xt, xT; solid arrows to the right are labelled forward q, add noise, and dashed arrows to the left are labelled reverse p-theta, remove noise. Bottom: two curves against the step t from 0 to 100: the weight of the data, the square root of alpha-bar-t, falls from 1 to almost 0, and the weight of the noise, the square root of one minus alpha-bar-t, rises from 0 to almost 1. The two curves cross a little past a quarter of the way along, where alpha-bar-t falls to one half.](figures/diffusion.svg)

*Figure 4. The forward chain (top) and, for a linear schedule over 100 steps, how much of the data and how much noise $\mathbf{x}_t$ contains (bottom).*

One forward step is

$$
\begin{aligned}
\mathbf{x}_t &= \sqrt{1 - \beta_t}\,\mathbf{x}_{t-1} + \sqrt{\beta_t}\,\boldsymbol{\varepsilon}_t,\\
\boldsymbol{\varepsilon}_t &\sim \mathcal{N}(\mathbf{0}, I),
\end{aligned}
$$

where the **noise schedule** $\beta_1 < \beta_2 < \dots < \beta_T$ is a fixed list of small variances. The factor $\sqrt{1 - \beta_t}$ shrinks the signal so that the total variance stays put: if $\mathbf{x}_{t-1}$ has variance 1, then $\mathbf{x}_t$ has variance $(1 - \beta_t) + \beta_t = 1$.

**The closed form.** Write $\alpha_t = 1 - \beta_t$ and $\bar\alpha_t = \alpha_1\alpha_2\cdots\alpha_t$. Substituting the step for $\mathbf{x}_{t-1}$ into the step for $\mathbf{x}_t$ gives

$$
\begin{aligned}
\mathbf{x}_t &= \sqrt{\alpha_t}\,\mathbf{x}_{t-1} + \sqrt{1 - \alpha_t}\,\boldsymbol{\varepsilon}_t\\
&= \sqrt{\alpha_t\alpha_{t-1}}\,\mathbf{x}_{t-2}\\
&\quad + \sqrt{\alpha_t(1 - \alpha_{t-1})}\,\boldsymbol{\varepsilon}_{t-1}\\
&\quad + \sqrt{1 - \alpha_t}\,\boldsymbol{\varepsilon}_t .
\end{aligned}
$$

The last two terms are a sum of two independent zero-mean Gaussians, so it is a Gaussian whose variance is the sum, $\alpha_t - \alpha_t\alpha_{t-1} + 1 - \alpha_t = 1 - \alpha_t\alpha_{t-1}$. Repeating the argument down to $\mathbf{x}_0$ gives

$$
\mathbf{x}_t = \sqrt{\bar\alpha_t}\,\mathbf{x}_0 + \sqrt{1 - \bar\alpha_t}\,\boldsymbol{\varepsilon},
\qquad \boldsymbol{\varepsilon} \sim \mathcal{N}(\mathbf{0}, I).
$$

Any step of the chain can be sampled directly from $\mathbf{x}_0$ in one line, without running the steps before it. That is what makes training cheap.

**A linear schedule.** Take $T = 100$ steps with $\beta_t$ rising evenly from 0.001 to 0.2. Then $\bar\alpha_1 = 0.999$, $\bar\alpha_2 = 0.999 \times 0.997 = 0.996$, $\bar\alpha_{10} = 0.904$, $\bar\alpha_{50} = 0.0742$ and $\bar\alpha_{100} = 2.04 \times 10^{-5}$, so at the last step

$$
\mathbf{x}_{100} = 0.0045\,\mathbf{x}_0 + 1.000\,\boldsymbol{\varepsilon}:
$$

almost nothing of the data is left, and $\mathbf{x}_T$ is close enough to $\mathcal{N}(\mathbf{0}, I)$ to be replaced by a fresh draw from it when sampling. The noise weight overtakes the data weight at $t = 27$, the first step with $\bar\alpha_t < \frac{1}{2}$. DDPM itself used $T = 1000$ steps with $\beta_t$ from $10^{-4}$ to $0.02$, which ends at $\bar\alpha_T = 4.0 \times 10^{-5}$.

<NooralReplay topic="gen-diff-forward" input="verify/nooral/diff-forward.json" label="Replay this schedule in Nooral" />

> [!DEEPER] Going deeper
> **Other schedules.** A linear schedule destroys most of the signal early: in the example above only about a quarter of the steps have more data than noise, so many steps are spent on nearly pure noise. Alex Nichol and Prafulla Dhariwal (2021) proposed a cosine schedule, $\bar\alpha_t \propto \cos^2\bigl(\frac{t/T + s}{1 + s}\cdot\frac{\pi}{2}\bigr)$ with a small offset $s$, that lets $\bar\alpha_t$ fall slowly at both ends, and it improved results on small images.

<Quiz id="q7" />

## Learning to predict the noise, and sampling {#denoise}

**The denoising objective.** A network $\boldsymbol{\varepsilon}_\theta(\mathbf{x}_t, t)$ is trained to look at a noisy $\mathbf{x}_t$ and the step number $t$ and predict the noise that was added. One training step takes a batch of data $\mathbf{x}_0$, picks a random step $t$ and fresh noise $\boldsymbol{\varepsilon}$ for each example, forms $\mathbf{x}_t$ with the closed form, and minimises

$$
L = \mathbb{E}\bigl[\lVert \boldsymbol{\varepsilon} - \boldsymbol{\varepsilon}_\theta(\sqrt{\bar\alpha_t}\,\mathbf{x}_0 + \sqrt{1 - \bar\alpha_t}\,\boldsymbol{\varepsilon},\ t) \rVert^2\bigr].
$$

This is plain regression with a squared loss, so its best possible solution is the conditional mean $\mathbb{E}[\boldsymbol{\varepsilon} \mid \mathbf{x}_t]$, the average noise over all the clean examples that could have led to this $\mathbf{x}_t$. Predicting the noise is equivalent to predicting the clean data, since $\hat{\mathbf{x}}_0 = (\mathbf{x}_t - \sqrt{1 - \bar\alpha_t}\,\hat{\boldsymbol{\varepsilon}})/\sqrt{\bar\alpha_t}$. Ho and co-authors derived the loss from an ELBO over the whole chain and found that dropping the ELBO's weights for each $t$ gave better samples.

**Sampling back.** Start from $\mathbf{x}_T \sim \mathcal{N}(\mathbf{0}, I)$ and, for $t = T, T - 1, \dots, 1$, remove the predicted noise and add back a little fresh noise:

$$
\begin{aligned}
\mathbf{x}_{t-1} = \frac{1}{\sqrt{\alpha_t}}\Bigl(&\mathbf{x}_t - \frac{\beta_t}{\sqrt{1 - \bar\alpha_t}}\,\boldsymbol{\varepsilon}_\theta(\mathbf{x}_t, t)\Bigr)\\
&+ \sigma_t\,\mathbf{n},\qquad \mathbf{n} \sim \mathcal{N}(\mathbf{0}, I),
\end{aligned}
$$

with $\sigma_t^2 = \beta_t$ and no fresh noise in the last step. The first part is the mean of the reverse step given the predicted noise; the fresh noise keeps the samples spread out like the data.

The program below runs this on one-dimensional data with two bumps, at $-2$ and $+2$, each with standard deviation 0.3. For such a mixture of Gaussians, $\mathbb{E}[\varepsilon \mid x_t]$ can be written down exactly, so the program uses this ideal predictor in place of a trained network and tests the sampling procedure on its own. Each bump of $x_t$ is a Gaussian with variance $v = \bar\alpha_t(0.3)^2 + 1 - \bar\alpha_t$, and within a bump $\mathbb{E}[\varepsilon \mid x_t] = \sqrt{1 - \bar\alpha_t}\,(x_t - \sqrt{\bar\alpha_t}\,m)/v$ for its centre $m$; the predictor averages the two bumps, weighted by how likely each is to have produced $x_t$.

```python id="ddpm-core"
def eps_hat(x, t):                                 # the best noise predictor, E[eps | x_t]
    v = abar[t] * S**2 + 1 - abar[t]               # variance of each bump of x_t
    d = x[:, None] - np.sqrt(abar[t]) * M          # distance to each bump's centre
    w = np.exp(-d**2 / (2 * v))
    w /= w.sum(axis=1, keepdims=True)              # which bump x_t probably came from
    return np.sqrt(1 - abar[t]) * (w * d).sum(axis=1) / v

x = rng.standard_normal(100_000)                   # sampling starts from pure noise
for t in range(T - 1, -1, -1):                     # t = 100, 99, ..., 1 (index t - 1)
    x = (x - beta[t] / np.sqrt(1 - abar[t]) * eps_hat(x, t)) / np.sqrt(alpha[t])
    if t > 0:
        x += np.sqrt(beta[t]) * rng.standard_normal(x.size)
```

The full program also builds the schedule and checks the closed form against the forward chain run step by step for 20 steps.

<details><summary>Full program</summary>

```python title="diffusion.py"
import numpy as np

T = 100
beta = np.linspace(0.001, 0.2, T)                  # beta_1 ... beta_T, stored at index t - 1
alpha, abar = 1 - beta, np.cumprod(1 - beta)       # abar_t = alpha_1 * alpha_2 * ... * alpha_t
M, S = np.array([-2.0, 2.0]), 0.3                  # the data: two bumps of sd 0.3 at -2 and +2
rng = np.random.default_rng(0)
x0 = rng.choice(M, 100_000) + S * rng.standard_normal(100_000)
print("abar at t = 1, 2, 10, 50, 100:", ", ".join(f"{abar[t - 1]:.4g}" for t in (1, 2, 10, 50, 100)))

x = x0.copy()                                      # the forward process, one step at a time
for t in range(20):
    x = np.sqrt(alpha[t]) * x + np.sqrt(beta[t]) * rng.standard_normal(x.size)
r = x - np.sqrt(abar[19]) * x0                     # the closed form says r = sqrt(1 - abar) * eps
print(f"t = 20: sd of x_t - sqrt(abar) x_0 is {r.std():.4f}; sqrt(1 - abar) = {np.sqrt(1 - abar[19]):.4f}")

def eps_hat(x, t):                                 # the best noise predictor, E[eps | x_t]
    v = abar[t] * S**2 + 1 - abar[t]               # variance of each bump of x_t
    d = x[:, None] - np.sqrt(abar[t]) * M          # distance to each bump's centre
    w = np.exp(-d**2 / (2 * v))
    w /= w.sum(axis=1, keepdims=True)              # which bump x_t probably came from
    return np.sqrt(1 - abar[t]) * (w * d).sum(axis=1) / v

x = rng.standard_normal(100_000)                   # sampling starts from pure noise
for t in range(T - 1, -1, -1):                     # t = 100, 99, ..., 1 (index t - 1)
    x = (x - beta[t] / np.sqrt(1 - abar[t]) * eps_hat(x, t)) / np.sqrt(alpha[t])
    if t > 0:
        x += np.sqrt(beta[t]) * rng.standard_normal(x.size)
right = x > 0
print(f"samples: {right.mean():.4f} on the right, bump means {x[~right].mean():.3f} and {x[right].mean():.3f}")
print(f"spread of each bump: {x[~right].std():.3f} and {x[right].std():.3f} (data: {S})")
```

</details>

```text output-of="diffusion.py"
abar at t = 1, 2, 10, 50, 100: 0.999, 0.996, 0.9038, 0.0742, 2.039e-05
t = 20: sd of x_t - sqrt(abar) x_0 is 0.5782; sqrt(1 - abar) = 0.5785
samples: 0.4993 on the right, bump means -1.996 and 1.995
spread of each bump: 0.311 and 0.311 (data: 0.3)
```

The forward chain run step by step leaves noise of standard deviation 0.5782 after 20 steps, where the closed form predicts 0.5785. Sampling from pure noise with 100 reverse steps recovers both bumps in the right proportions, almost exactly half on each side, at $-1.996$ and $1.995$. Each bump comes out with a spread of 0.311 against the data's 0.3; the small excess comes from the coarse chain of 100 steps and the choice $\sigma_t^2 = \beta_t$, and it shrinks as $T$ grows. A trained network would add its own error on top of this.

**Why diffusion is stable but slow.** Training is a regression on a fixed target: there is no adversary, the loss goes down steadily, and every mode of the data gets its share of training examples, so diffusion models do not suffer from mode collapse. The price is paid at sampling time. Each reverse step is one evaluation of the network, so a DDPM sample takes as many evaluations as the chain has steps, 1000 in the original paper, against one for a VAE or a GAN. Much later work makes sampling faster. Deterministic samplers such as DDIM (Jiaming Song and co-authors, 2020) take large jumps along the chain and need only tens of steps, distillation trains a student to jump several steps at once, and **latent diffusion** (Robin Rombach and co-authors, 2022, the basis of Stable Diffusion) runs the chain in the small code space of an autoencoder instead of on the pixels.

> [!DEEPER] Going deeper
> - **The score.** For the noisy distribution $p_t$, the gradient of the log-density is $\nabla \ln p_t(\mathbf{x}_t) = -\mathbb{E}[\boldsymbol{\varepsilon} \mid \mathbf{x}_t]/\sqrt{1 - \bar\alpha_t}$, so a noise predictor is also an estimate of this **score**, which points towards regions of higher density. Score-based models and diffusion models are two descriptions of the same method, and the reverse process can be written as a stochastic differential equation that runs time backwards.
> - **Conditioning.** A text-to-image model feeds a description $c$ to the network, $\boldsymbol{\varepsilon}_\theta(\mathbf{x}_t, t, c)$. Classifier-free guidance trains the same network with and without $c$ and samples with $\hat{\boldsymbol{\varepsilon}} = (1 + w)\,\boldsymbol{\varepsilon}_\theta(\mathbf{x}_t, t, c) - w\,\boldsymbol{\varepsilon}_\theta(\mathbf{x}_t, t)$ for a guidance weight $w > 0$, trading variety for closer agreement with the prompt.

> [!NOORAL] Practice in Nooral
> - [Learning to predict the noise](nooral:lesson/gm-denoise) trains a small noise predictor on the moons and shows its error at each step.
> - [Sampling: from noise back to the moons](nooral:topic/gen-diff-sample) runs the reverse chain step by step from a cloud of noise.
> - [Sampling 16×16 images](nooral:topic/gen-diff-images) does the same for small pictures, so you can watch shapes appear out of the noise.

## Four families side by side {#families}

Together with the autoregressive language models of [the previous chapter](/language-models-and-tokenization), which generate one token at a time and are trained by [next-token prediction](/language-models-and-tokenization#gpt), these are the main families of generative models.

| family | trained by | to draw a sample | likelihood | typical weakness |
|---|---|---|---|---|
| autoregressive | maximum likelihood, token by token | one network call per token | exact | slow for long outputs |
| VAE | maximising the ELBO | one decoder call | a lower bound | blurry samples |
| GAN | an adversarial game | one generator call | none | unstable, mode collapse |
| diffusion | regression on the noise | one call per step, tens to a thousand | a bound, through an ELBO | slow sampling |

A plain autoencoder is missing from the table because it does not generate: it learns codes but no distribution to sample from. In current practice, images, audio and video are mostly made by diffusion models, often latent ones that work inside an autoencoder's code space; text is made by autoregressive transformers; GANs remain useful where one fast network call matters, such as real-time image enhancement; and VAEs serve as the compressors inside latent diffusion and as models whose codes are meant to be inspected. Every family can also memorise and reproduce training examples, and all of them make convincing fakes, which is part of [responsible machine learning](/responsible-machine-learning#membership).

> [!NOORAL] Practice in Nooral
> - [Four families side by side](nooral:lesson/gm-families) trains an autoencoder, a VAE, a GAN and a diffusion model on the same data and compares their samples.
> - [Generative models](nooral:course/gm-course) is the course through this whole part, one topic at a time.

<Quiz id="q8" />

## A last exercise {#exercise}

**Problem.** A VAE encoder outputs $\boldsymbol{\mu} = (0.5, -1)$ and $\ln\boldsymbol{\sigma}^2 = (0, -2)$ for an image. The noise drawn is $\boldsymbol{\varepsilon} = (1, -0.5)$, and the decoder's reconstruction loss for the resulting code is 30 nats. Find $\boldsymbol{\sigma}$, the code $\mathbf{z}$, the KL term and the ELBO.

> [!SOLUTION] Show solution
>
> 1. $\boldsymbol{\sigma} = \exp(\frac{1}{2}\ln\boldsymbol{\sigma}^2) = (e^{0}, e^{-1}) = (1, 0.3679)$.
> 2. The reparameterisation gives
>
>    $$
>    \begin{aligned}
>    z_1 &= 0.5 + 1 \times 1 = 1.5,\\
>    z_2 &= -1 + 0.3679 \times (-0.5)\\
>    &= -1.184 .
>    \end{aligned}
>    $$
>
> 3. The KL term, one coordinate at a time, with $\sigma_2^2 = e^{-2} = 0.1353$:
>
>    $$
>    \begin{aligned}
>    \mathrm{KL}_1 &= \tfrac{1}{2}(0.25 + 1 - 1 - 0)\\
>    &= 0.125,\\
>    \mathrm{KL}_2 &= \tfrac{1}{2}(1 + 0.1353 - 1 + 2)\\
>    &= 1.068,
>    \end{aligned}
>    $$
>
>    so the KL term is $0.125 + 1.068 = 1.193$. The first coordinate has the prior's spread and pays only for its mean; the second pays mostly for being narrow.
> 4. $\mathrm{ELBO} = -(30 + 1.193) = -31.19$ nats.

The next chapter, [graph neural networks](/graph-neural-networks), returns to learning from data with structure, this time data shaped as a network of nodes and edges, where each node's features are updated from its neighbours'.
