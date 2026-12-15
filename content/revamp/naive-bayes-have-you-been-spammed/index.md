---
title: "Naive Bayes and Generative Classifiers: Spam Filtering, LDA and QDA"
slug: "naive-bayes-have-you-been-spammed"
date: "2025-01-14T06:54:11.576Z"
updated: "2026-12-14"
description: "How a spam filter turns word counts into a verdict with Bayes' rule: the naive independence assumption, smoothing, log-space scoring, the Bernoulli, multinomial and Gaussian variants, text preprocessing and TF-IDF, and the generative classifiers LDA and QDA."
tags: [machine-learning, naive-bayes, spam-filtering, text-classification, tf-idf, lda, qda, generative-models, scikit-learn]
series: "Machine Learning with Python"
series_order: 16
teaches: [prior-likelihood-posterior-evidence, map-decision-rule, conditional-independence-assumption, laplace-smoothing, log-probabilities-underflow, gaussian-nb, multinomial-nb, bernoulli-nb, text-preprocessing-tokenize-stopwords-stem, bag-of-words, tf-idf, generative-vs-discriminative, lda-classifier, qda-classifier]
mentions: [bayes-theorem, conditional-probability, independence-and-conditional-independence, maximum-likelihood-estimation, map-estimation, gaussian-distribution, multivariate-gaussian, logistic-regression, sigmoid-function, log-odds, confusion-matrix, precision-recall-f1, accuracy-on-imbalanced-data, calibration-reliability-diagram, kfold-cross-validation, data-leakage, fit-on-train-only, sklearn-pipelines, feature-hashing, knn-classifier, decision-boundary, factor-analysis-and-lda, tokenization]
prerequisites: [probability-and-statistics-for-ml, model-evaluation-and-validation, logistic-regression-and-linear-classifiers]
merged_from: [naive-bayes-have-you-been-spammed]
---

A spam filter reads a message and decides whether it belongs in the inbox or the spam folder. Early filters that worked well, and a standard baseline today, do this with Bayes' rule: they learn how often each word appears in spam and in ordinary messages, called **ham**, and ask which class makes the new message more probable. The method is naive Bayes, named after a simplifying assumption that is usually false and works well anyway.

Naive Bayes is the first **generative** classifier in this series. Where [k-nearest neighbours](/k-nearest-neighbours) and [logistic regression](/logistic-regression-and-linear-classifiers) go from the features straight to a label or a probability, a generative classifier models how each class produces its features and turns that model around with Bayes' rule. With Gaussian classes the same idea gives linear and quadratic discriminant analysis, LDA and QDA.

**Prerequisites:** [probability and statistics](/probability-and-statistics-for-ml) for conditional probability, Bayes' theorem, independence and maximum likelihood; [model evaluation](/model-evaluation-and-validation) for the confusion matrix, precision and recall; and [logistic regression](/logistic-regression-and-linear-classifiers) for the sigmoid and log-odds.

## Bayes' rule as a classifier {#bayes-rule}

A classifier must pick one of $K$ classes $C_1, \dots, C_K$ for a feature vector $\mathbf{x} = (x_1, \dots, x_d)$. [Bayes' theorem](/probability-and-statistics-for-ml#bayes) gives the probability of each class after seeing $\mathbf{x}$:

$$
P(C_k \mid \mathbf{x}) = \frac{P(\mathbf{x} \mid C_k)\, P(C_k)}{P(\mathbf{x})}.
$$

Each of the four parts has a name.

- The **prior** $P(C_k)$ is the probability of the class before any feature is seen. It is estimated by the share of training examples in the class: if 40 of 100 training messages are spam, $P(\text{spam}) = 0.4$.
- The **likelihood** $P(\mathbf{x} \mid C_k)$ is the probability of seeing these features if the example belongs to $C_k$. Estimating it is the hard part, and the rest of the chapter is about ways of doing so.
- The **posterior** $P(C_k \mid \mathbf{x})$ is the probability of the class after the features have been seen.
- The **evidence** $P(\mathbf{x})$ is the probability of the features under any class. By the law of total probability it is the sum of the numerators:

$$
P(\mathbf{x}) = \sum_{j=1}^{K} P(\mathbf{x} \mid C_j)\, P(C_j).
$$

The evidence does not depend on $k$: it is the same number under every class's fraction. Dividing several numbers by the same positive number does not change which of them is largest, so the evidence can be dropped when the only question is which class wins. This gives the **maximum a posteriori (MAP) decision rule**:

$$
\hat{y} = \arg\max_{k} \; P(\mathbf{x} \mid C_k)\, P(C_k).
$$

The products $P(\mathbf{x} \mid C_k) P(C_k)$ are called the class **scores** below. The evidence is needed only to report probabilities: dividing each score by the sum of all scores turns the scores into posteriors that add up to 1.

With the true probabilities, the MAP rule makes the fewest mistakes of any classifier, because for each $\mathbf{x}$ it picks the class that is most often correct for that $\mathbf{x}$. This ideal is the **Bayes classifier**, and its error rate is the lowest any method can reach. Real classifiers must estimate the probabilities from data.

## The naive assumption {#naive}

The likelihood $P(\mathbf{x} \mid C_k)$ is a probability for a whole combination of features, and combinations are too many to count. Take $d = 30$ binary features, each saying whether one word occurs in an email. There are $2^{30}$ combinations, so a full table of the likelihood needs $2^{30} - 1 = 1{,}073{,}741{,}823$ numbers per class (one fewer than the combinations, since the probabilities add up to 1). A training set of thousands of emails sees almost none of these combinations even once.

Naive Bayes assumes that the features are **conditionally independent given the class** ([defined in the probability chapter](/probability-and-statistics-for-ml#independence)): once the class is known, learning one feature says nothing more about another. The likelihood then splits into a product of one-feature probabilities:

$$
P(\mathbf{x} \mid C_k) = \prod_{j=1}^{d} P(x_j \mid C_k).
$$

With 30 binary features this needs 30 numbers per class, one $P(x_j = 1 \mid C_k)$ for each word, and each is estimated from every training example of the class.

![Two diagrams, one above the other. Top, the full model: a class node C points to one large box holding all features x1 to xd together, labelled 2^d − 1 numbers per class, which is 1,073,741,823 for d = 30. Bottom, naive Bayes: the class node C has a separate arrow to each feature x1, x2, x3 up to xd, with no links between the features, labelled d numbers per class, which is 30 for d = 30.](figures/naive-graph.svg)

*Figure 1. The full likelihood treats the features as one joint outcome; naive Bayes lets each feature depend on the class alone.*

Conditional independence is a different condition from independence. The words "sale" and "click" may both be common in spam and rare in ham, so across all emails they tend to appear together and are clearly dependent. The naive assumption says something different: among spam emails alone, and among ham emails alone, seeing "sale" does not change the chance of "click". Even this is usually false. A spam message that says "free" is more likely than other spam to say "prize" as well. The model is called naive because it makes the assumption anyway.

It still classifies well, because the MAP rule only needs the right class to have the largest score. Dependent features push the scores too far apart, so the posteriors come out too close to 0 and 1, but the order of the scores is often right. The probabilities themselves are a weak point, which the [last section](#duplicate-feature) returns to.

<Quiz id="q1" />

## Six emails by hand {#six-emails}

A small example shows every step. Six training emails carry two binary features, $x_1$ for whether the word "sale" appears and $x_2$ for whether "click" appears:

| Email | $x_1$ (sale) | $x_2$ (click) | Class |
|---|---|---|---|
| 1 | 1 | 1 | spam |
| 2 | 1 | 0 | spam |
| 3 | 0 | 1 | spam |
| 4 | 0 | 0 | ham |
| 5 | 1 | 0 | ham |
| 6 | 0 | 0 | ham |

**Priors.** Three of the six emails are spam, so $P(\text{spam}) = 3/6 = 0.5$ and $P(\text{ham}) = 0.5$.

**Likelihoods.** Each one-feature probability is a fraction of the emails in one class. "Sale" appears in two of the three spam emails and in one of the three ham emails; "click" appears in two spam emails and in no ham email:

$$
\begin{aligned}
P(x_1 = 1 \mid \text{spam}) &= 2/3, \\
P(x_1 = 1 \mid \text{ham}) &= 1/3, \\
P(x_2 = 1 \mid \text{spam}) &= 2/3, \\
P(x_2 = 1 \mid \text{ham}) &= 0.
\end{aligned}
$$

These fractions are maximum-likelihood estimates: for a feature that is 1 with probability $\phi$, the value of $\phi$ that makes the observed zeros and ones most probable is the fraction of ones.

**A new email.** Email 7 contains "sale" but not "click", so $\mathbf{x} = (1, 0)$. The probability of a 0 is one minus the probability of a 1, so $P(x_2 = 0 \mid \text{spam}) = 1/3$ and $P(x_2 = 0 \mid \text{ham}) = 1$. The two scores are

$$
\begin{aligned}
\text{spam:}\;\; & \tfrac{2}{3} \cdot \tfrac{1}{3} \cdot 0.5 = \tfrac{1}{9} \approx 0.1111, \\
\text{ham:}\;\; & \tfrac{1}{3} \cdot 1 \cdot 0.5 = \tfrac{1}{6} \approx 0.1667.
\end{aligned}
$$

Ham has the larger score, so email 7 is classified as ham. Dividing by the evidence, the sum of the two scores, gives the posterior:

$$
P(\text{spam} \mid \mathbf{x}) = \frac{1/9}{1/9 + 1/6} = 0.4.
$$

**The zero problem.** Email 8 contains "click" but not "sale", so $\mathbf{x} = (0, 1)$. Its ham score contains the factor $P(x_2 = 1 \mid \text{ham}) = 0$, so the whole score is 0 and $P(\text{spam} \mid \mathbf{x}) = 1$. One word that never appeared in the training ham forces the verdict, whatever the other features say. With thousands of words in a vocabulary, almost every message contains some word that one class never showed in training, so an unsmoothed filter would be decided by zeros. This is the **zero-frequency problem**.

<Quiz id="q2" />

## Laplace smoothing {#smoothing}

The estimate of 0 says that "click" cannot appear in ham, when the truth is that three ham emails were too few to see it. **Additive smoothing** adds a pseudo-count $\alpha > 0$ to every count. For a binary feature, each class gets $\alpha$ imaginary emails with the feature and $\alpha$ without it:

$$
\hat{\phi}_{jk} = \frac{n_{jk} + \alpha}{n_k + 2\alpha},
$$

where $n_{jk}$ is the number of training examples of class $k$ with $x_j = 1$ and $n_k$ is the number of examples of class $k$. With $\alpha = 1$ this is **Laplace smoothing**, also called add-one smoothing; values between 0 and 1 are often called Lidstone smoothing. In the six emails each class has 3 examples, so the denominator is $3 + 2 = 5$:

$$
\begin{aligned}
P(x_1 = 1 \mid \text{spam}) &= (2 + 1)/5 = 0.6, \\
P(x_1 = 1 \mid \text{ham}) &= (1 + 1)/5 = 0.4, \\
P(x_2 = 1 \mid \text{spam}) &= (2 + 1)/5 = 0.6, \\
P(x_2 = 1 \mid \text{ham}) &= (0 + 1)/5 = 0.2.
\end{aligned}
$$

For email 7 the spam score becomes $0.6 \cdot 0.4 \cdot 0.5 = 0.12$ and the ham score $0.4 \cdot 0.8 \cdot 0.5 = 0.16$, so the verdict stays ham and $P(\text{spam} \mid \mathbf{x}) = 0.12 / 0.28 \approx 0.4286$. For email 8 the spam score is $0.4 \cdot 0.6 \cdot 0.5 = 0.12$ and the ham score $0.6 \cdot 0.2 \cdot 0.5 = 0.06$. Email 8 is still spam, now with probability $0.12 / 0.18 \approx 0.6667$ instead of certainty. Smoothing pulled every estimate toward 0.5, and the one zero no longer decides alone.

scikit-learn's `BernoulliNB` implements this model. With $\alpha = 0$ it would take the logarithm of a zero probability, so a tiny $\alpha$ of $10^{-10}$ stands in for no smoothing:

```python title="six_emails.py"
import numpy as np
from sklearn.naive_bayes import BernoulliNB

# columns: sale, click; label 1 = spam
X = np.array([[1, 1], [1, 0], [0, 1], [0, 0], [1, 0], [0, 0]])
y = np.array([1, 1, 1, 0, 0, 0])
new = np.array([[1, 0], [0, 1]])  # email 7: "sale" only; email 8: "click" only

for alpha in (1e-10, 1.0):
    nb = BernoulliNB(alpha=alpha, force_alpha=True).fit(X, y)
    joint = np.exp(nb.predict_joint_log_proba(new))  # prior times likelihood
    post = nb.predict_proba(new)
    print(f"alpha = {alpha:g}")
    for i, name in enumerate(["email 7", "email 8"]):
        print(f"  {name}: not spam {joint[i, 0]:.4f}, spam {joint[i, 1]:.4f}, "
              f"P(spam | x) = {post[i, 1]:.4f}")
```

```text output-of="six_emails.py"
alpha = 1e-10
  email 7: not spam 0.1667, spam 0.1111, P(spam | x) = 0.4000
  email 8: not spam 0.0000, spam 0.1111, P(spam | x) = 1.0000
alpha = 1
  email 7: not spam 0.1600, spam 0.1200, P(spam | x) = 0.4286
  email 8: not spam 0.0600, spam 0.1200, P(spam | x) = 0.6667
```

The library's scores and posteriors are the ones worked by hand. The smoothing strength is a hyperparameter: a small $\alpha$ trusts the counts, a large one pulls every probability toward the same value, and the best $\alpha$ is chosen by [cross-validation](/model-evaluation-and-validation#cross-validation).

> [!DEEPER] Going deeper
> Smoothing is a prior on the parameter. Put a Beta$(\alpha, \alpha)$ prior on $\phi$ and observe $n_{jk}$ ones in $n_k$ trials. The posterior is Beta$(n_{jk} + \alpha,\; n_k - n_{jk} + \alpha)$, whose mean is exactly $(n_{jk} + \alpha)/(n_k + 2\alpha)$. So add-one smoothing is the posterior mean under a uniform prior, Beta$(1, 1)$. The posterior mode, the [MAP estimate](/probability-and-statistics-for-ml#map), is $(n_{jk} + \alpha - 1)/(n_k + 2\alpha - 2)$, so the add-$\alpha$ formula is also the MAP estimate under Beta$(\alpha + 1, \alpha + 1)$. For a word distribution over $V$ words the same argument uses a Dirichlet prior and gives the $(N_{kw} + \alpha)/(N_k + \alpha V)$ formula of the [multinomial model](#multinomial). Either way, $\alpha$ counts imaginary observations, so its effect fades as real data grows: a word seen 1000 times barely notices $\alpha = 1$.

## Logarithms instead of products {#logs}

A real message has hundreds of words, and the score multiplies one small probability for each. Suppose each of 500 words has probability 0.001 under a class. The product is $0.001^{500} = 10^{-1500}$. A double-precision number cannot hold anything below about $4.9 \times 10^{-324}$, so the product **underflows** to exactly 0.0. The score of every other class underflows too, and two scores of 0 cannot tell the classes apart.

The cure is to add logarithms. The logarithm is increasing, so it keeps the order of the scores, and it turns the product into a sum:

$$
s_k = \ln P(C_k) + \sum_{j=1}^{d} \ln P(x_j \mid C_k).
$$

A sum of 500 numbers near $-7$ is about $-3500$, which a double holds without trouble. For two classes the difference of the log scores is the **log-odds** of spam, and the [sigmoid](/logistic-regression-and-linear-classifiers#sigmoid) turns it back into a probability:

$$
\begin{aligned}
L &= s_{\text{spam}} - s_{\text{ham}} \\
&= \ln \frac{P(\text{spam} \mid \mathbf{x})}{P(\text{ham} \mid \mathbf{x})}, \\
P(\text{spam} \mid \mathbf{x}) &= \frac{1}{1 + e^{-L}}.
\end{aligned}
$$

For email 7 without smoothing, $s_{\text{spam}} = \ln(1/9) \approx -2.1972$ and $s_{\text{ham}} = \ln(1/6) \approx -1.7918$, so $L = \ln(2/3) \approx -0.4055$ and $1/(1 + e^{0.4055}) = 0.4$, the posterior found before.

With more than two classes, the posteriors are $e^{s_k}$ divided by their sum, and the exponentials underflow just as the products did. [Subtracting the largest score](/logistic-regression-and-linear-classifiers#softmax) $m$ first fixes this, since the common factor $e^{-m}$ cancels in the fraction:

$$
P(C_k \mid \mathbf{x}) = \frac{e^{s_k - m}}{\sum_{j} e^{s_j - m}}.
$$

The largest term is now $e^0 = 1$, so the sum cannot be 0. Computed this way, the logarithm of the evidence, $m + \ln \sum_j e^{s_j - m}$, is called **log-sum-exp**. The next program has 500 words, each 1% more likely in spam than in ham, and a prior of 0.4 for spam:

```python title="underflow.py"
import numpy as np
from scipy.special import logsumexp

p_spam = np.full(500, 0.00101)  # P(word | spam) for each of 500 words
p_not = np.full(500, 0.00100)   # P(word | not spam)
print("products:", np.prod(p_spam), np.prod(p_not))

s = np.log([0.4, 0.6]) + np.array([np.log(p_spam).sum(), np.log(p_not).sum()])
print("log scores:", s.round(4))
print(f"log-odds of spam: {s[0] - s[1]:.4f}")
post = np.exp(s - logsumexp(s))  # normalise without leaving log space
print("P(spam), P(not):", post.round(4))
```

```text output-of="underflow.py"
products: 0.0 0.0
log scores: [-3449.8188 -3454.3885]
log-odds of spam: 4.5697
P(spam), P(not): [0.9897 0.0103]
```

Both products are 0.0, while the log scores are ordinary numbers. The log-odds are $\ln(0.4/0.6) + 500 \ln 1.01 \approx 4.5697$: no single word says much, but 500 small pieces of evidence add up to a posterior of 0.9897. scikit-learn, like every serious implementation, stores log probabilities.

<Quiz id="q3" />

## Multinomial naive Bayes for text {#multinomial}

The Bernoulli model records only whether each word occurs. The **multinomial** model uses counts. A message becomes a **bag of words**: a vector $\mathbf{x}$ with one entry per word of the vocabulary, holding how often that word occurs. The order of the words is thrown away, so "free prize now" and "now free prize" are the same bag.

The model imagines that a class writes a message by drawing words one at a time, independently, from its own word distribution $\theta_k$, where $\theta_{kw}$ is the probability that the next word is $w$. For a bag $\mathbf{x}$ with $n$ words in total,

$$
P(\mathbf{x} \mid C_k) = \frac{n!}{\prod_w x_w!} \prod_{w} \theta_{kw}^{\,x_w}.
$$

The fraction in front counts the orders in which the same bag could be written. It depends only on the message, so like the evidence it is the same for every class and drops out of the decision. The maximum-likelihood estimate of $\theta_{kw}$ is the share of word $w$ among all word tokens of class $k$. With smoothing,

$$
\hat{\theta}_{kw} = \frac{N_{kw} + \alpha}{N_k + \alpha V},
$$

where $N_{kw}$ counts word $w$ in the training messages of class $k$, $N_k = \sum_w N_{kw}$ is the total number of word tokens in the class, and $V$ is the size of the vocabulary. Each of the $V$ words gets $\alpha$ extra counts, so the denominator grows by $\alpha V$ and the probabilities still add up to 1.

**A filter trained on 90 messages.** The running example is Nooral's set of short messages, exported as a CSV file: 40 spam and 50 ham, with 435 different words, 496 word tokens in spam and 478 in ham. The prior log-odds of spam are $\ln(40/50) \approx -0.2231$. Take the message "You have won a free prize, claim it now". The word "free" appears 12 times in spam and never in ham, so with $\alpha = 1$

$$
\begin{aligned}
\hat{\theta}_{\text{spam},\,\text{free}} &= \frac{12 + 1}{496 + 435} \approx 0.01396, \\
\hat{\theta}_{\text{ham},\,\text{free}} &= \frac{0 + 1}{478 + 435} \approx 0.001095,
\end{aligned}
$$

and the word adds $\ln(0.01396/0.001095) \approx 2.5454$ to the log-odds. In general the log-odds of a message are

$$
L(\mathbf{x}) = \ln \frac{P(\text{spam})}{P(\text{ham})} + \sum_{w} x_w \ln \frac{\hat{\theta}_{\text{spam},w}}{\hat{\theta}_{\text{ham},w}}.
$$

This is a weighted sum of the counts plus a constant, so **multinomial naive Bayes is a linear classifier** in the counts: the weight of word $w$ is its log probability ratio, and the bias is the prior log-odds. Logistic regression on the same counts has the same form and learns the weights differently, as the [section on generative and discriminative models](#generative-vs-discriminative) explains.

The program below fits scikit-learn's `MultinomialNB` to the 90 messages and walks through the message word by word. The token pattern keeps runs of letters, as Nooral does, so single letters such as "a" count as words.

```python title="spam_words.py"
import pandas as pd
from sklearn.feature_extraction.text import CountVectorizer
from sklearn.naive_bayes import MultinomialNB

df = pd.read_csv("data/spam.csv")  # 90 messages, label 1 = spam
vec = CountVectorizer(token_pattern=r"[a-z]+(?:'[a-z]+)?")
X = vec.fit_transform(df["text"])
nb = MultinomialNB(alpha=1.0).fit(X, df["label"])
print("vocabulary:", len(vec.vocabulary_))
print("word tokens (not spam, spam):", nb.feature_count_.sum(axis=1))

msg = "You have won a free prize, claim it now"
lp = nb.feature_log_prob_  # row 0: not spam, row 1: spam
run = nb.class_log_prior_[1] - nb.class_log_prior_[0]
print(f"prior log-odds {run:+.4f}")
for w in vec.build_analyzer()(msg):
    j = vec.vocabulary_[w]
    run += lp[1, j] - lp[0, j]
    print(f"{w:>6} {lp[1, j] - lp[0, j]:+.4f} -> {run:+.4f}")
print(f"P(spam | message) = {nb.predict_proba(vec.transform([msg]))[0, 1]:.6f}")
```

```text output-of="spam_words.py"
vocabulary: 435
word tokens (not spam, spam): [478. 496.]
prior log-odds -0.2231
   you -0.4715 -> -0.6947
  have +0.2036 -> -0.4910
   won +1.0791 -> +0.5881
     a +0.4660 -> +1.0540
  free +2.5454 -> +3.5995
 prize +1.3668 -> +4.9662
 claim +1.9264 -> +6.8926
    it -0.8668 -> +6.0258
   now +2.6195 -> +8.6453
P(spam | message) = 0.999824
```

![A chart with one row per step: the prior and then the nine words you, have, won, a, free, prize, claim, it, now. Each row has a bar from the previous log-odds to the new one, orange when the word pushes toward spam and blue when it pushes toward ham, with the step written beside it: prior −0.22, you −0.47, have +0.20, won +1.08, a +0.47, free +2.55, prize +1.37, claim +1.93, it −0.87, now +2.62. A vertical line marks log-odds 0, the point where both classes are equally likely. The last bar ends at 8.65.](figures/log-odds-walk.svg)

*Figure 2. The log-odds of spam, word by word. Each word adds its log probability ratio; the order of the words does not change the total.*

"You" and "it" are more common in ham and pull the log-odds down. "Free", "claim" and "now" are frequent in spam and absent from the training ham, and each adds more than 1.9. The total is 8.6453, so $P(\text{spam} \mid \mathbf{x}) = 1/(1 + e^{-8.6453}) \approx 0.999824$. A word outside the 435-word vocabulary has no column and is skipped, since the model has no count for it.

<NooralReplay input="verify/nooral/nb-spam.json" label="Replay this message word by word in Nooral" />

Nooral runs the same filter in the browser and sends nothing anywhere. It reaches the same 8.65.

**Smoothing on text.** The message "Your lunch for today" has 4 known words, and "lunch" appears twice in ham and never in spam. Without smoothing, $\hat{\theta}_{\text{spam},\,\text{lunch}} = 0$ and the message cannot be spam. With $\alpha$ the estimate is $(0 + \alpha)/(496 + 435\alpha)$, and the posterior changes with $\alpha$ as follows:

| $\alpha$ | $P(\text{spam} \mid \mathbf{x})$ |
|---|---|
| $10^{-10}$ | $1.2 \times 10^{-9}$ |
| 0.01 | 0.109 |
| 0.1 | 0.521 |
| 0.5 | 0.776 |
| 1 | 0.817 |
| 2 | 0.822 |
| 5 | 0.779 |

With a tiny $\alpha$, "lunch" vetoes spam almost completely. As $\alpha$ grows the veto fades and the other three words, which lean toward spam in this small training set, take over. Past $\alpha = 2$ the posterior falls again: every $\hat{\theta}_{kw}$ drifts toward $1/V$ in both classes, and all words count for less.

<NooralReplay input="verify/nooral/nb-smoothing.json" label="Replay this message with seven values of α in Nooral" />

**Bernoulli or multinomial.** `BernoulliNB` on text uses one binary feature per vocabulary word, whether it occurs in the message. Its likelihood is a product over the whole vocabulary,

$$
P(\mathbf{x} \mid C_k) = \prod_{w=1}^{V} \phi_{kw}^{\,x_w} (1 - \phi_{kw})^{1 - x_w},
$$

so a word that is absent also counts as evidence through $1 - \phi_{kw}$, and a word repeated five times counts once. The multinomial model ignores absent words and counts every repetition. For short texts with few repeats the two behave alike; for long documents the multinomial model usually does better, because it uses the counts.

> [!NOORAL] Practice in Nooral
> - [A spam filter, word by word](nooral:lesson/nn-spam) walks through the same log-odds with other messages.
> - [Smoothing: the word never seen](nooral:lesson/nn-smoothing) shows the veto of an unseen word and how α lifts it.
> - [What each word adds](nooral:exercise/nn-x-nb-logodds) asks for each word's log ratio in a small filter and checks the table.
> - [Write the spam log-odds](nooral:exercise/nn-x-code-nb) asks for the whole scoring function in code.

<Quiz id="q4" />

## From raw text to counts {#preprocessing}

Before any counting, the text is turned into tokens, and the choices made here change the vocabulary that the model sees.

- **Lowercasing** makes "Free", "FREE" and "free" one word.
- **Tokenisation** splits the text into words. A regular expression for runs of letters, as in the program above, drops punctuation and digits; libraries also offer rules that keep numbers, contractions or emoji, which can be strong spam cues.
- **Stop-word removal** drops very common words such as "the", "is" and "to", which appear in every class. A general-purpose list can remove words that matter for the task: scikit-learn's built-in English list removes "your" and "now", and "now" is the strongest spam word in the 90 training messages.
- **Stemming** cuts suffixes by rule, so that variants share one token. The Porter stemmer maps "running" and "runs" to "run", but it leaves "ran" unchanged, because an irregular past tense has no suffix to cut. It also produces stems that are not words, such as "studi" for "studies". **Lemmatisation** looks words up in a dictionary and maps "ran" to its lemma "run", at the cost of a dictionary and usually a part-of-speech tag.

The vocabulary is the set of tokens seen in the training messages, and each message becomes a row of counts over it. Most of a row is zeros, so libraries store the rows as sparse matrices.

**TF-IDF.** Raw counts give a word that appears in every message as much weight as a rare, telling word. TF-IDF multiplies the term frequency, the count of word $w$ in document $d$, by an inverse document frequency that is large for rare words. scikit-learn's default is

$$
\text{idf}(w) = \ln \frac{1 + n}{1 + \text{df}(w)} + 1,
$$

where $n$ is the number of documents and $\text{df}(w)$ the number that contain $w$; the ones inside the fraction act as if one extra document contained every word, which avoids division by zero. Each row is then divided by its Euclidean length. For three documents, a word in one of them gets $\ln(4/2) + 1 \approx 1.6931$ and a word in two of them $\ln(4/3) + 1 \approx 1.2877$. The first message below keeps "claim", "free" and "prize" after stop-word removal; its weights $1.6931$, $1.2877$ and $1.6931$, divided by their length $2.7188$, become $0.6228$, $0.4736$ and $0.6228$.

<details><summary>Full program: stop words, counts and TF-IDF for three messages</summary>

```python title="bow_tfidf.py"
from sklearn.feature_extraction.text import (ENGLISH_STOP_WORDS,
                                             CountVectorizer, TfidfVectorizer)

docs = ["Call now to claim your free prize",
        "Free lunch today?",
        "Lunch is at the station now"]
words = {w for d in docs for w in d.lower().replace("?", "").split()}
print("dropped as stop words:", sorted(words & ENGLISH_STOP_WORDS))

cv = CountVectorizer(stop_words="english")
counts = cv.fit_transform(docs)
print(cv.get_feature_names_out())
print(counts.toarray())

tf = TfidfVectorizer(stop_words="english")
W = tf.fit_transform(docs)
print("idf:", tf.idf_.round(4))
print(W.toarray().round(4))
```

```text output-of="bow_tfidf.py"
dropped as stop words: ['at', 'call', 'is', 'now', 'the', 'to', 'your']
['claim' 'free' 'lunch' 'prize' 'station' 'today']
[[1 1 0 1 0 0]
 [0 1 1 0 0 1]
 [0 0 1 0 1 0]]
idf: [1.6931 1.2877 1.2877 1.6931 1.6931 1.6931]
[[0.6228 0.4736 0.     0.6228 0.     0.    ]
 [0.     0.5179 0.5179 0.     0.     0.6809]
 [0.     0.     0.6053 0.     0.796  0.    ]]
```

</details>

Multinomial naive Bayes was derived for counts, yet scikit-learn accepts TF-IDF weights as fractional counts, and on text this often works as well or better, because the weighting damps words that occur everywhere.

**Fit on training texts only.** The vocabulary and the IDF values are learned from data, so they belong to the training step. A vectoriser fitted on all messages before the split has seen the test messages: their words are in the vocabulary and their document counts are in the IDF, so the test score is no longer a score on unseen data. Splitting first and putting the vectoriser and the model in one pipeline makes every fit see the training texts only; the [chapter on pipelines and leakage](/ml-pipelines-leakage-and-imbalance#fit-on-train) treats this in general. A word that appears only in test messages is then simply unknown, as it would be in a real filter.

A vocabulary is a hash map from words to column numbers. For very large or streaming text, scikit-learn's `HashingVectorizer` skips the vocabulary and sends each word to a column by a [hash function](/hashing), so a few unrelated words share a column but nothing needs storing.

## A spam filter in scikit-learn {#pipeline}

The 90 messages are split into 63 for training and 27 for testing, stratified so that both parts keep the 40 to 50 ratio. Four pipelines are fitted on the training texts and scored on the test texts:

```python title="spam_pipeline.py"
import pandas as pd
from sklearn.feature_extraction.text import CountVectorizer, TfidfVectorizer
from sklearn.linear_model import LogisticRegression
from sklearn.metrics import confusion_matrix
from sklearn.model_selection import train_test_split
from sklearn.naive_bayes import BernoulliNB, MultinomialNB
from sklearn.pipeline import make_pipeline

df = pd.read_csv("data/spam.csv")
X_tr, X_te, y_tr, y_te = train_test_split(df["text"], df["label"], test_size=0.3,
                                          stratify=df["label"], random_state=0)
models = {
    "counts, multinomial NB": make_pipeline(CountVectorizer(), MultinomialNB()),
    "0/1, Bernoulli NB": make_pipeline(CountVectorizer(binary=True), BernoulliNB()),
    "tf-idf, multinomial NB": make_pipeline(TfidfVectorizer(), MultinomialNB()),
    "counts, logistic": make_pipeline(CountVectorizer(), LogisticRegression()),
}
for name, model in models.items():
    model.fit(X_tr, y_tr)  # the vocabulary is learned from the training texts only
    pred = model.predict(X_te)
    print(f"{name:23} accuracy {(pred == y_te).mean():.4f}",
          confusion_matrix(y_te, pred).tolist())
```

```text output-of="spam_pipeline.py"
counts, multinomial NB  accuracy 0.9259 [[14, 1], [1, 11]]
0/1, Bernoulli NB       accuracy 0.8519 [[15, 0], [4, 8]]
tf-idf, multinomial NB  accuracy 0.9630 [[15, 0], [1, 11]]
counts, logistic        accuracy 0.9259 [[14, 1], [1, 11]]
```

Each matrix is in scikit-learn's layout $[[\text{TN}, \text{FP}], [\text{FN}, \text{TP}]]$ with spam as the positive class, so the test set has 15 ham and 12 spam messages. Multinomial naive Bayes on counts misses one spam and sends one ham message to the spam folder. The Bernoulli model never flags a ham message but misses 4 of the 12 spam messages, a spam recall of $8/12 \approx 0.667$. With 27 test messages, one message is $1/27 \approx 0.037$ of the accuracy, so the four rows differ by at most three messages, too few to rank the models; [cross-validation](/model-evaluation-and-validation#cross-validation) would give a fairer comparison.

The two kinds of error do not cost the same. A missed spam is a small annoyance, while a real message lost in the spam folder may never be read. A filter therefore wants high precision for spam, and it can trade recall for precision by flagging a message only when $P(\text{spam} \mid \mathbf{x})$ exceeds a threshold well above 0.5. Precision, recall, thresholds and why accuracy misleads when spam is rare are covered in [the evaluation chapter](/model-evaluation-and-validation#imbalance).

<Quiz id="q5" />

## Gaussian naive Bayes {#gaussian}

Word counts are discrete. For continuous features, such as petal sizes in centimetres, **Gaussian naive Bayes** models each feature within each class as a normal distribution with its own mean $\mu_{jk}$ and variance $\sigma^2_{jk}$:

$$
p(x_j \mid C_k) = \frac{1}{\sqrt{2\pi\sigma^2_{jk}}} \exp\!\left( -\frac{(x_j - \mu_{jk})^2}{2\sigma^2_{jk}} \right).
$$

The maximum-likelihood estimates are the mean and the variance of the feature over the training examples of the class, with the variance divided by $n_k$. scikit-learn also adds a tiny amount, $10^{-9}$ times the largest variance of any feature, to every variance, so that a feature that is constant within a class does not divide by zero. A density, written with a lower-case $p$, can exceed 1, so its logarithm can be positive.

**Three species of wildflower.** Nooral's wildflower data has 90 flowers, 30 of each of three species, and the example uses two features, petal length and petal width. The class means and variances are

| Species | mean length | mean width |
|---|---|---|
| ashbell | 2.016 | 0.6203 |
| copperleaf | 3.8363 | 1.27 |
| moonwort | 4.9683 | 1.928 |

| Species | var. length | var. width |
|---|---|---|
| ashbell | 0.1575 | 0.0136 |
| copperleaf | 0.3293 | 0.1145 |
| moonwort | 0.3104 | 0.0986 |

Each prior is $1/3$. A new flower has petals 4.4 cm long and 1.26 cm wide. Each class's log score is $\ln(1/3)$ plus the log densities of the two features. For copperleaf the length term is $-0.8460$ and the width term $+0.1640$; the width density is above 1 because the width variance is small and 1.26 lies close to the mean. The three log scores are

$$
\begin{aligned}
s_{\text{ashbell}} &= -32.9985, \\
s_{\text{copperleaf}} &= -1.7805, \\
s_{\text{moonwort}} &= -3.9761.
\end{aligned}
$$

Normalising with log-sum-exp gives posteriors of about 0, 0.8999 and 0.1001, so the flower is a copperleaf. Ashbell, with its short petals, is ruled out completely. On the 90 training flowers the classifier is right 91.1% of the time.

<details><summary>Full program: Gaussian naive Bayes on the wildflowers</summary>

```python title="gauss_nb.py"
import numpy as np
import pandas as pd
from sklearn.naive_bayes import GaussianNB

df = pd.read_csv("data/wildflowers.csv")  # 90 flowers of 3 species
X = df[["petal_length", "petal_width"]].to_numpy()
y = df["species"].to_numpy()
gnb = GaussianNB().fit(X, y)
print("means:\n", gnb.theta_.round(4))
print("variances:\n", gnb.var_.round(4))
q = np.array([[4.4, 1.26]])
print("log scores:", gnb.predict_joint_log_proba(q).round(4))
print("posterior:", gnb.predict_proba(q).round(4))
print(f"training accuracy {gnb.score(X, y):.4f}")
```

```text output-of="gauss_nb.py"
means:
 [[2.016  0.6203]
 [3.8363 1.27  ]
 [4.9683 1.928 ]]
variances:
 [[0.1575 0.0136]
 [0.3293 0.1145]
 [0.3104 0.0986]]
log scores: [[-32.9985  -1.7805  -3.9761]]
posterior: [[0.     0.8999 0.1001]]
training accuracy 0.9111
```

</details>

<NooralReplay input="verify/nooral/nb-gauss.json" label="Replay this probe in Nooral" />

Without covariances, each class is a bell-shaped cloud whose contours are ellipses with axes parallel to the feature axes. The ellipses cannot tilt, however strongly two features are correlated within a class. Where two classes meet, the boundary is a curve, because the classes have different variances.

## LDA and QDA {#lda-qda}

The naive assumption can be dropped for Gaussian classes. Give each class a [multivariate normal distribution](/probability-and-statistics-for-ml#multivariate) with mean vector $\boldsymbol{\mu}_k$ and a full covariance matrix $\Sigma_k$, which can describe tilted ellipses. Taking logs of prior times density and dropping the constant $-\tfrac{d}{2}\ln 2\pi$ gives the class score of **quadratic discriminant analysis (QDA)**:

$$
\begin{aligned}
\delta_k(\mathbf{x}) = {} & -\tfrac{1}{2} \ln |\Sigma_k| + \ln \pi_k \\
& -\tfrac{1}{2} (\mathbf{x} - \boldsymbol{\mu}_k)^{\top} \Sigma_k^{-1} (\mathbf{x} - \boldsymbol{\mu}_k),
\end{aligned}
$$

where $\pi_k = P(C_k)$ is the prior. The score is quadratic in $\mathbf{x}$, so the boundary where two scores are equal is a quadratic curve. Gaussian naive Bayes is QDA with every $\Sigma_k$ restricted to a diagonal matrix.

**Linear discriminant analysis (LDA)** makes one more assumption: all classes share one covariance $\Sigma$. Then $\ln |\Sigma|$ is the same in every score, and expanding the quadratic form shows that $\mathbf{x}^{\top} \Sigma^{-1} \mathbf{x}$ is the same too. Both cancel in the log-odds of class 1 against class 0, and what is left is linear:

$$
\begin{aligned}
\delta_1 - \delta_0 &= \mathbf{w}^{\top} \mathbf{x} + b, \\
\mathbf{w} &= \Sigma^{-1} (\boldsymbol{\mu}_1 - \boldsymbol{\mu}_0), \\
b &= -\tfrac{1}{2} \boldsymbol{\mu}_1^{\top} \Sigma^{-1} \boldsymbol{\mu}_1 + \tfrac{1}{2} \boldsymbol{\mu}_0^{\top} \Sigma^{-1} \boldsymbol{\mu}_0 \\
&\quad + \ln \frac{\pi_1}{\pi_0}.
\end{aligned}
$$

So LDA's boundary $\mathbf{w}^{\top} \mathbf{x} + b = 0$ is a straight line, or a hyperplane in more dimensions. The shared $\Sigma$ is estimated by pooling: each point's deviation from its own class mean goes into one covariance.

![Two panels, one above the other. Top, LDA: two tilted ellipses of the same shape and orientation, one blue and one orange, each with its mean marked, separated by a straight boundary line. Bottom, QDA: a tall narrow blue ellipse and a wide flat orange ellipse, with a curved boundary that bends round the narrow class.](figures/lda-qda.svg)

*Figure 3. A shared covariance gives the same ellipse to every class and a straight boundary; separate covariances give a curved one.*

**An example from Nooral.** Two classes of 50 points each are drawn with different shapes: class 0 is tall and narrow, class 1 wide and flat. The fitted means are $(-1.3857, -0.269)$ and $(1.1972, 0.3127)$, and the pooled covariance has variances $1.1142$ and $0.9193$ and covariance $-0.0239$. Putting these into the formula gives

$$
L(\mathbf{x}) = 2.3331\,x_1 + 0.6934\,x_2 + 0.2048,
$$

with equal priors, so $\ln(\pi_1/\pi_0) = 0$. On 400 fresh points from the same classes, LDA is right 88.5% of the time and QDA 91%. QDA wins here because the classes really have different shapes and the straight line cannot follow them.

<NooralReplay input="verify/nooral/lda-qda.json" label="Replay LDA against QDA in Nooral" />

QDA pays for its flexibility in parameters. Counting means and covariances (the priors add $K - 1$ more to both), in $d$ dimensions with $K$ classes

$$
\begin{aligned}
\text{LDA:}\;\; & Kd + \tfrac{d(d+1)}{2}, \\
\text{QDA:}\;\; & K \left( d + \tfrac{d(d+1)}{2} \right).
\end{aligned}
$$

In the example, $d = 2$ and $K = 2$ give 7 numbers for LDA and 10 for QDA. With 30 features and two classes they give 525 and 990. Each $\Sigma_k$ in QDA is estimated from the points of one class only, and with fewer than $d + 1$ points it cannot even be inverted. With little data, or with classes of similar shape, LDA's single pooled covariance is the safer estimate, and QDA's extra parameters mostly fit noise. scikit-learn's `QuadraticDiscriminantAnalysis` has a `reg_param` that shrinks each covariance toward the identity matrix for this reason.

The program below draws the same kind of data from NumPy's generator, checks that scikit-learn's LDA weights equal $\Sigma^{-1}(\boldsymbol{\mu}_1 - \boldsymbol{\mu}_0)$, and scores three Gaussian classifiers on 10,000 fresh points.

<details><summary>Full program: LDA, QDA and Gaussian naive Bayes on two shapes</summary>

```python title="lda_qda.py"
import numpy as np
from sklearn.discriminant_analysis import LinearDiscriminantAnalysis as LDA
from sklearn.discriminant_analysis import QuadraticDiscriminantAnalysis as QDA
from sklearn.naive_bayes import GaussianNB

rng = np.random.default_rng(0)
def cov(sx, sy, r):
    return [[sx * sx, r * sx * sy], [r * sx * sy, sy * sy]]
def draw(n):  # n points of each class; the classes have different shapes
    a = rng.multivariate_normal([-1.2, 0.0], cov(0.5, 1.4, 0.2), n)
    b = rng.multivariate_normal([1.2, 0.3], cov(1.3, 0.5, -0.4), n)
    return np.vstack([a, b]), np.repeat([0, 1], n)

X, y = draw(50)       # 100 training points
Xt, yt = draw(5000)   # 10000 fresh points from the same classes
lda = LDA(solver="lsqr").fit(X, y)  # keeps the pooled covariance
w = np.linalg.solve(lda.covariance_, lda.means_[1] - lda.means_[0])
print("LDA coef_:", lda.coef_[0].round(4), " solve(S, m1 - m0):", w.round(4))
for name, model in [("LDA", lda), ("QDA", QDA()), ("Gaussian NB", GaussianNB())]:
    print(f"{name:11} test accuracy {model.fit(X, y).score(Xt, yt):.4f}")
```

```text output-of="lda_qda.py"
LDA coef_: [2.5635 0.4551]  solve(S, m1 - m0): [2.5635 0.4551]
LDA         test accuracy 0.9007
QDA         test accuracy 0.9297
Gaussian NB test accuracy 0.9296
```

</details>

The two weight vectors agree. On the fresh points QDA reaches 0.9297 and LDA 0.9007; Gaussian naive Bayes reaches 0.9296, because the correlations inside each class are fairly weak here.

LDA has a second use. The direction $\mathbf{w}$ is also the direction that best separates the class means relative to the spread within the classes, Fisher's criterion, and projecting the data on it is a supervised way of reducing dimensions; the [chapter on dimensionality reduction](/pca-and-dimensionality-reduction#lda-fa) compares it with PCA.

> [!NOORAL] Practice in Nooral
> - [Gaussian naive Bayes](nooral:lesson/nn-gnb) builds the bells for each class and moves a probe across the map.
> - [LDA and QDA: a Gaussian per class](nooral:lesson/nn-lda-qda) compares the straight and the curved boundary on several data sets, including one with very few points.
> - [Who will pass the exam](nooral:challenge/nn-ch-exam) asks for a classifier that reaches a target accuracy on new students.

<Quiz id="q6" />

## Generative or discriminative {#generative-vs-discriminative}

Every model in this chapter is **generative**: it models how the data arise, $P(\mathbf{x}, y) = P(y)\, P(\mathbf{x} \mid y)$, and classifies through Bayes' rule. A **discriminative** model learns $P(y \mid \mathbf{x})$ directly, as logistic regression does, or only a boundary, as the [support vector machine](/introduction-to-support-vector-machines-svms) of the next chapter does.

The two kinds are closely related. LDA's log-odds are $\mathbf{w}^{\top}\mathbf{x} + b$, so its posterior is $\sigma(\mathbf{w}^{\top}\mathbf{x} + b)$, exactly the form of logistic regression; multinomial naive Bayes has the same form in the word counts. The difference lies in how $\mathbf{w}$ and $b$ are found. The generative model computes them from class means, variances or word counts, which is right only if its assumptions about $P(\mathbf{x} \mid y)$ hold. Logistic regression chooses them to maximise the conditional likelihood of the labels and assumes nothing about how $\mathbf{x}$ is distributed.

Ng and Jordan compared such pairs in 2002. The generative model reaches its best error with fewer examples, on the order of $\log d$ for $d$ features against the order of $d$ for logistic regression, but its best error is higher when its assumptions are wrong. With little data naive Bayes holds its own; with plenty, logistic regression catches up and passes it. On the Breast Cancer Wisconsin data (30 features), averaged over 20 random training sets of each size:

| training tumours | Gaussian NB | logistic |
|---|---|---|
| 10 | 0.9131 | 0.9049 |
| 20 | 0.9267 | 0.9249 |
| 40 | 0.9372 | 0.9509 |
| 100 | 0.9376 | 0.9665 |
| 400 | 0.9391 | 0.9749 |

At 10 and 20 tumours the two are level within the spread of the 20 runs; naive Bayes has nearly stopped improving by 40. Logistic regression keeps improving and is 3.6 points ahead at 400.

<details><summary>Full program: naive Bayes against logistic regression as the training set grows</summary>

```python title="gen_disc.py"
import numpy as np
from sklearn.datasets import load_breast_cancer
from sklearn.linear_model import LogisticRegression
from sklearn.model_selection import train_test_split
from sklearn.naive_bayes import GaussianNB
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import StandardScaler

X, y = load_breast_cancer(return_X_y=True)
for n in (10, 20, 40, 100, 400):
    nb, lr = [], []
    for seed in range(20):  # 20 random training sets of n tumours
        X_tr, X_te, y_tr, y_te = train_test_split(X, y, train_size=n, stratify=y,
                                                  random_state=seed)
        nb.append(GaussianNB().fit(X_tr, y_tr).score(X_te, y_te))
        model = make_pipeline(StandardScaler(), LogisticRegression())
        lr.append(model.fit(X_tr, y_tr).score(X_te, y_te))
    print(f"n = {n:3}: naive Bayes {np.mean(nb):.4f}, logistic {np.mean(lr):.4f}")
```

```text output-of="gen_disc.py"
n =  10: naive Bayes 0.9131, logistic 0.9049
n =  20: naive Bayes 0.9267, logistic 0.9249
n =  40: naive Bayes 0.9372, logistic 0.9509
n = 100: naive Bayes 0.9376, logistic 0.9665
n = 400: naive Bayes 0.9391, logistic 0.9749
```

</details>

Naive Bayes has practical strengths beyond small data. Training is one pass of counting or averaging, $O(nd)$ for $n$ examples and $d$ features, with no iterative optimisation. New data updates the counts without retraining from scratch, which scikit-learn exposes as `partial_fit`. A missing feature can be left out of the product. And because the model describes $P(\mathbf{x} \mid y)$, it can also generate examples, which the [chapter on generative models](/generative-models#generative) takes much further. Its main weakness is the probabilities: naive Bayes counts correlated evidence several times, so its posteriors are too close to 0 and 1, and they should be [calibrated](/model-evaluation-and-validation#calibration) before anyone acts on them as probabilities.

<Quiz id="q7" />

## Where the naive assumption breaks {#duplicate-feature}

The cost of the assumption is easiest to see with a feature that is counted twice.

**Problem.** In the filter trained on the 90 messages, the message "free prize" has prior log-odds $-0.2231$, and the two words add $2.5454$ and $1.3668$. A careless feature step adds a second column that always holds the same count as "free". Assume the model gives this column the same probabilities as "free" and leaves every other probability unchanged. What are $P(\text{spam} \mid \mathbf{x})$ before and after the duplicate column is added?

> [!SOLUTION] Show solution
>
> 1. Without the duplicate, the log-odds are the prior plus the two word terms:
>
>    $$
>    \begin{aligned}
>    L &= -0.2231 + 2.5454 + 1.3668 \\
>    &= 3.6891.
>    \end{aligned}
>    $$
>
> 2. The posterior is the sigmoid of the log-odds:
>
>    $$
>    \begin{aligned}
>    P(\text{spam} \mid \mathbf{x}) &= \frac{1}{1 + e^{-3.6891}} \\
>    &\approx 0.9756.
>    \end{aligned}
>    $$
>
> 3. The duplicate column holds the same count and has the same log ratio, so its term is added a second time:
>
>    $$
>    L' = 3.6891 + 2.5454 = 6.2345.
>    $$
>
> 4. The new posterior is
>
>    $$
>    \frac{1}{1 + e^{-6.2345}} \approx 0.9980.
>    $$
>
>    Nothing about the message changed, yet the filter became more certain, because it counted one piece of evidence twice. Strongly correlated words, such as "claim" and "prize" or the parts of a phrase, do the same thing in a milder form, which is why naive Bayes posteriors are overconfident even when its verdicts are right.

The [support vector machine](/introduction-to-support-vector-machines-svms) of the next chapter takes the opposite route: it makes no model of how each class produces its features and looks only for the boundary with the widest margin between them.
