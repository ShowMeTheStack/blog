---
title: "Seeing Models Learn: Using the Nooral Workbench"
slug: "nooral-the-ml-workbench"
date: "2026-12-14"
updated: "2026-12-14"
description: "Nooral is a machine-learning workbench in the browser that shows what a model does while it learns. This chapter tours its topics, workflow canvas, playground, text lab, lessons, exercises and challenges, and repeats two of its examples in Python."
tags: [machine-learning, nooral, workbench, logistic-regression, workflow, confusion-matrix, neural-network, language-model]
series: "Machine Learning with Python"
series_order: 2
teaches: [nooral-workbench, nooral-topic-player, workflow-canvas, typed-ports, block-viewers, confusion-matrix-drilldown, playground-network, text-lab, nooral-challenges, nooral-lessons-exercises, share-links]
mentions: [logistic-regression, sigmoid-function, decision-boundary, log-loss-cross-entropy, gradient-descent-update, standard-minmax-robust-scaling, train-validation-test-split, stratified-split, confusion-matrix, precision-recall-f1, auc, data-leakage, simple-imputation, mlp-architecture, byte-pair-encoding, training-a-tiny-gpt, greedy-temperature-sampling, sklearn-fit-predict]
prerequisites: [what-is-machine-learning]
merged_from: []
---

[The first chapter](/what-is-machine-learning) described machine learning as a loop: collect a table of examples, split it, prepare it, train a model and evaluate it. In code, most of that loop is a handful of library calls, and what comes back is a score such as "accuracy 0.86". The score does not show which boundary the model drew, which rows it got wrong, or how its weights moved while it trained.

Nooral is a machine-learning workbench in the web browser, written by the author of this series, that draws all of those things. This chapter tours its parts, runs two small examples through it, repeats both in a few lines of Python to show that the numbers agree, and explains how the later chapters link into it.

**Prerequisites:** [What Is Machine Learning?](/what-is-machine-learning) for features, labels, and training and test rows.

## Nooral in one page {#what-nooral-is}

Open https://nooral.jyotiprakash.org on a laptop, a tablet or a phone. Nooral is a single web page, with nothing to install and no account. It runs entirely in your browser and sends nothing anywhere: your workflows, answers and progress are kept in the browser's own storage, and a file you load stays on your machine.

The bar along the top has seven entries. **Topics** lists every idea Nooral can play step by step, **Learn** holds the lessons and exercises, and **Courses** the guided paths through them. **Canvas** is where you wire a dataset, a split, a model and an evaluation into a workflow. **Playground** trains a small neural network on points in the plane, **Text lab** shows how a language model reads and writes, and **Challenges** sets targets to reach on data you never see.

Under the page are engines written for Nooral: the classical algorithms, from least squares and logistic regression to trees, support vector machines and clustering; a small tensor library with automatic differentiation, on which the neural networks, the transformer and a tiny GPT are built; and every metric and explanation this series uses. Because Nooral's own code computes every intermediate value, it can draw the candidate splits a tree weighed, the support vectors of an SVM, or the gradient on each wire of a network. The classical models and the metrics are tested against scikit-learn, the Python library this series uses, on fixed data and seeds, and every gradient is checked by central differences. The same seed always gives the same model, and training runs in the background, so the page keeps responding while a model learns.

Nooral has 26 built-in datasets:

- 8 sets of points in the plane (two moons, circles, blobs, spirals, XOR, a checkerboard, a noisy line and a curve), for seeing boundaries;
- 7 tables with stories made up for Nooral (a valley harvest, city bus delays, meadow wildflowers, small loans, pump sensors, flat rents and exam results);
- 4 classic open tables (Iris, Wine, Breast Cancer Wisconsin and Palmer Penguins);
- 3 sets of small generated images (digits, shapes and icons) and 4 sets of short texts.

Iris, Wine and Breast Cancer Wisconsin are row for row the copies that scikit-learn ships, so a model in Nooral and a model in Python can be compared on exactly the same rows. You can also load a CSV file of your own, up to 2 MB, or a folder of pictures.

![Nooral's six places as boxes. Topics: 204 topics in 18 parts, one idea played step by step. Canvas: 53 blocks and 39 sample workflows. Learn: 197 lessons and 563 exercises, with 18 courses and 18 tours; an arrow shows that lessons play topics. Challenges: 17 targets scored on hidden rows; an arrow shows that they are built on the canvas. Playground: a small network on points in the plane. Text lab: 3 tabs, tokens, a tiny GPT and sampling.](figures/nooral-map.svg)
*Figure 1. Nooral's six places and how they connect, with the number of each kind of item.*

## Topics: one idea, played step by step {#topics}

A topic is one picture of one idea, with inputs you can change. The 204 topics come in 79 families, grouped into 18 parts that follow the usual order of a machine-learning course: data and features, splitting and evaluation, linear models, neighbours and probabilistic models, trees and ensembles, support vector machines, unsupervised learning and optimisation, then neural networks, convolutional networks, sequences, transformers, language models, generative models, reinforcement learning and graph networks, and finally robustness, fairness and privacy, and practice and interpretability.

A topic page has a short description, a row of inputs with a **Run** button, a few **presets** (ready-made inputs), the stage with the picture, and under it a sentence that says what the current step did, quoting the actual values. Space plays and pauses, the arrow keys step forward and back, Home and End jump to the first and last step, and R plays again from the start. A panel beside the stage has two tabs. **Definition** shows the rule or formula with the line in use lit up, and **Steps** lists every step so you can jump to one. Counters keep a tally where it matters, such as the epoch or the number of misclassified points. With **predictions** on (P), the player stops before key steps and asks what comes next before it shows you. **Quiz** (Q) asks a few questions about the topic, and **Share** copies a link that opens the topic with your inputs.

### Worked example: a boundary forming {#boundary-example}

The topic "A decision boundary forming" trains a logistic regression and draws it at every stage. [Logistic regression](/logistic-regression-and-linear-classifiers#sigmoid) gets a chapter of its own; here you need only its outline. With two inputs $x_1$ and $x_2$, the model computes a score and turns it into a probability:

$$
\begin{aligned}
z &= w_1 x_1 + w_2 x_2 + b, \\
p &= \sigma(z) = \frac{1}{1 + e^{-z}} .
\end{aligned}
$$

It predicts class 1 when $p \ge 0.5$, which happens exactly when $z \ge 0$. The [boundary](/logistic-regression-and-linear-classifiers#decision-boundary) between the two predictions is therefore the line $z = 0$, which is straight whatever the data look like. Training measures how wrong the model is with the [log loss](/logistic-regression-and-linear-classifiers#log-loss): a row whose label is 1 costs $-\ln p$, and a row whose label is 0 costs $-\ln(1 - p)$, so a row costs little when the model gives its true class a high probability. Training adjusts $w_1$, $w_2$ and $b$ by gradient descent on the mean log loss over the rows. [The gradient](/linear-algebra-and-calculus-for-ml#gradient) points in the direction in which the loss grows fastest. In each **epoch**, one pass over all the rows, all three move against it by $\eta$ (the learning rate) times the gradient, so the steps shrink as the slope flattens.

Choose the preset "Exam: study and sleep". It takes 120 students from Nooral's exam table, with two inputs, the hours each student studied and the hours they slept before the exam, and the label pass or fail. Of the 120, 58 passed and 62 failed. The preset trains for 200 epochs with $\eta = 0.5$. Nooral first [standardises](/what-is-machine-learning#preparing) each input (shifts it to mean 0 and scales it to standard deviation 1), so that one learning rate suits both weights; [the second preprocessing chapter](/ml-feature-engineering-and-encoding#which-models) explains why.

**The start.** All three numbers begin at 0, so $z = 0$ and $p = 0.5$ for every student. Whatever a student's label, the log loss of that row is $-\ln 0.5$, and so is the mean:

$$
L_0 = -\ln 0.5 = \ln 2 \approx 0.693 .
$$

The narration of the first step reads: "the gradient is (−0.274, −0.216) for the two weights and 0.0167 for b". The gradient of the mean log loss with respect to $b$ is the mean of $p_i - y_i$, and at the start every $p_i$ is 0.5:

$$
\frac{\partial L}{\partial b} = \frac{1}{n}\sum_{i=1}^{n} (p_i - y_i) = 0.5 - \frac{58}{120} \approx 0.0167 .
$$

It is small and positive because slightly fewer than half the students passed, so the first step lowers $b$ a little. The two weights move much more. Their gradients are negative because students who studied or slept more than average passed more often, so the first step of $-0.5$ times the gradient raises them to 0.137 and 0.108.

**Playing it.** Press play and watch the loss curve and the line. After the first epoch the loss is 0.636 and 19 of the 120 students sit on the wrong side of the line. The loss falls fast at first and then levels off. After 200 epochs it is 0.382, the standardised weights are 1.86 and 1.58, and 18 students are still on the wrong side, so 85% are classified correctly. Those 18 sit where passes and fails are mixed together, and the straight line has to leave some of them on the wrong side.

Converted back to hours, the boundary after 200 epochs is the line

$$
0.325 \times \text{study} + 0.789 \times \text{sleep} = 8.57 .
$$

A student who slept 8 hours needs about 7.0 hours of study for the model to give a pass a probability of at least one half. Figure 2 draws the 120 students and the line.

![A scatter plot of 120 students, hours of study from 0 to 20 across and hours of sleep from 4 to 10 up. Passes are filled blue circles and fails are open orange squares. A straight line falls from upper left to lower right; passes lie mostly above and to the right of it, and 18 points on the wrong side are ringed.](figures/exam-boundary.svg)
*Figure 2. The exam data and the boundary after 200 epochs. Ringed points are on the wrong side of the line.*

<NooralReplay topic="logit-boundary" input="verify/nooral/exam-boundary.json" label="Replay this boundary in Nooral" />

With predictions on, the player stops before the first step and asks what shape the final boundary will have. The answer is a straight line, for the reason above: $z = 0$ is a linear equation in $x_1$ and $x_2$. A curved boundary needs curved features or another kind of model.

> [!DEEPER] Going deeper
> The narration quotes weights for the standardised inputs $u_j = (x_j - \mu_j)/s_j$, where $\mu_j$ is the mean of column $j$ and $s_j$ its standard deviation. Substituting $u_j$ into $z$ gives the weights in hours:
>
> $$
> \begin{aligned}
> w_j^{\text{hours}} &= \frac{w_j}{s_j}, \\
> b^{\text{hours}} &= b - \sum_j \frac{w_j \mu_j}{s_j} .
> \end{aligned}
> $$
>
> For the exam rows, study has mean 9.928 hours and standard deviation 5.740, and sleep has mean 6.547 and standard deviation 1.998. After 200 epochs the standardised weights are 1.8643 and 1.5754 and $b = -0.1872$, so $1.8643/5.740 = 0.3248$, $1.5754/1.998 = 0.7885$, and
>
> $$
> \begin{aligned}
> b^{\text{hours}} &= -0.1872 - 0.3248 \times 9.928 \\
> &\quad - 0.7885 \times 6.547 = -8.574 .
> \end{aligned}
> $$
>
> The boundary $z = 0$ is the same line in either form; only its description changes.

The same training fits in a short NumPy program. It reads the 120 rows of the exam table, standardises them, and runs the same 200 epochs of gradient descent from zero:

```python title="exam_boundary.py"
import numpy as np

data = np.loadtxt("data/exam.csv", delimiter=",", skiprows=1)
X, y = data[:, :2], data[:, 3]  # study, sleep; 1 = pass
mu, sd = X.mean(axis=0), X.std(axis=0)
U = np.c_[(X - mu) / sd, np.ones(len(y))]  # last column: b

def loss_and_grad(theta):
    p = 1 / (1 + np.exp(-U @ theta))
    loss = -np.mean(y * np.log(p) + (1 - y) * np.log(1 - p))
    return loss, U.T @ (p - y) / len(y)

theta = np.zeros(3)
for epoch in range(200):
    loss, grad = loss_and_grad(theta)
    if epoch < 2:
        print(f"epoch {epoch}: loss {loss:.3f}, gradient {np.round(grad, 4)}")
    theta -= 0.5 * grad
loss, grad = loss_and_grad(theta)
w = theta[:2] / sd
b = theta[2] - w @ mu
wrong = int(np.sum((X @ w + b >= 0) != y))
print(f"epoch 200: loss {loss:.3f}, {wrong} of {len(y)} wrong")
print(f"boundary: {w[0]:.3f} study + {w[1]:.3f} sleep = {-b:.2f}")
```

```text output-of="exam_boundary.py"
epoch 0: loss 0.693, gradient [-0.2736 -0.216   0.0167]
epoch 1: loss 0.636, gradient [-0.2394 -0.189   0.0146]
epoch 200: loss 0.382, 18 of 120 wrong
boundary: 0.325 study + 0.789 sleep = 8.57
```

The output agrees with every step the narration shows, because the program and the topic do the same arithmetic on the same rows.

**Problem.** Using the boundary above, how many hours must a student who slept 6 hours have studied for the model to predict a pass?

> [!SOLUTION] Show solution
> 1. A pass is predicted on or above the line, so set the score to the boundary value:
>
> $$
> 0.325 \times \text{study} + 0.789 \times 6 = 8.57 .
> $$
>
> 2. The sleep term is $0.789 \times 6 = 4.73$, which leaves $8.57 - 4.73 = 3.84$ for the study term.
> 3. Divide by the study weight:
>
> $$
> \text{study} = \frac{3.84}{0.325} \approx 11.8 \text{ hours}.
> $$
>
> Two hours less sleep cost almost five hours of extra study, because each hour of sleep is worth $0.789/0.325 \approx 2.4$ hours of study to this model.

> [!NOORAL] Practice in Nooral
> - [A decision boundary forming](nooral:topic/logit-boundary): try the preset "Two moons: a line is not enough" and see where the straight line gives up.
> - [A decision boundary forming](nooral:lesson/li-boundary) is the lesson around this topic, with a prediction at each stage.
> - [Pass or fail, with a straight boundary](nooral:exercise/li-x-cl-wf) asks you to build the exam model on the canvas and reach a score on rows you never see.
> - [When a straight boundary is enough](nooral:exercise/li-x-cl-choose) asks which data sets a line can handle.

<Quiz id="q1" />

<Quiz id="q2" />

## The canvas: a workflow of blocks {#canvas}

The **canvas** lets you build the whole loop of the first chapter yourself, without writing code. Drag a block from the list on the left, draw a wire from an output port of one block to an input port of another, and double-click a block (or select it and press Enter) to set its parameters: k, C, the depth of a tree, the layers of a network. Whenever something changes, every block downstream of it runs again. L tidies the layout, Ctrl+Z undoes, and a workflow can be saved as a file or shared as a link. There are 39 sample workflows to start from.

The 53 blocks fall into ten groups:

| Group | Blocks | Examples |
|---|---|---|
| Data | 4 | a built-in dataset, a CSV file, a folder of images, a challenge's data |
| Prepare | 9 | clean, impute, encode, scale, select features, PCA, vectorise text |
| Split | 2 | a train/test split, cross-validation |
| Models | 19 | from linear regression to a CNN, an LSTM and a transformer |
| Train | 1 | fits a model to rows |
| Evaluate | 5 | confusion matrix, ROC and PR curves, calibration, residuals, learning curves |
| Compare, Predict | 1 each | models side by side; a row you type in |
| Explain | 5 | permutation importance, partial dependence, SHAP, LIME, saliency |
| Unsupervised | 6 | k-means, DBSCAN, hierarchical clustering, a Gaussian mixture, t-SNE, UMAP |

A Models block only describes a model: its kind and its settings. The **Train** block fits it to the rows wired into Train and passes on a trained model. Keeping the two apart lets one model block be trained on different rows, or one set of rows feed several models.

### Typed ports {#typed-ports}

Every port carries one of five kinds of thing, and the canvas colours ports by their kind: a **table** (rows of features with a target), **images**, **text**, a **model**, or **predictions** (what a model said for each row, beside the truth). A wire is accepted only when the output's kind is one that the input takes. Train has two inputs: *model*, which takes a model, and *data*, which takes a table, images or text. Drag the training rows of a split onto Train's model input and the canvas refuses the wire and explains that this input takes a model, while the wire would bring a table. It also refuses a wire that would make a loop. A split's outputs carry whatever kind its input received, so splitting images gives images.

The types catch wiring mistakes as you draw. Mistakes that show only once data flows appear on the block when it runs. Train reports, instead of training, when a regression model meets a table whose label is a class, when a trained model is wired into Train a second time, or when some cells are missing and need cleaning or imputing first.

**Prepare blocks and leakage.** The Prepare blocks that learn numbers from data, such as Impute and Scale, have two inputs, *fit on* and *apply to*. Each learns its numbers (the column means that Impute fills gaps with, the means and standard deviations that Scale uses) from the rows on its first input only, and applies those same numbers to the rows on its second. It passes on both sets, each prepared with the same numbers: the training rows on its *out* port, which you wire into Train, and the test rows on its *applied* port, which you wire into Evaluate. Its viewer says which rows it learned from. If they are the training rows of a split, it confirms that nothing about the test rows reached training. If the block sits before any split and learned from all the rows, it warns that the statistics of the future test rows have leaked into training, which makes the test score too optimistic. The split therefore comes first: wire its training rows into *fit on* and its test rows into *apply to*. [Data Preprocessing III](/ml-pipelines-leakage-and-imbalance#fit-on-train) treats leakage in full.

<Quiz id="q3" />

<Quiz id="q4" />

### Worked example: a first pipeline {#first-pipeline}

The first sample workflow, "A first pipeline", is the loop of the first chapter in five blocks (Figure 3). A Dataset block makes 300 points of the two-moons set, two interleaved half circles with noise 0.25. A Train/test split block holds back 30% of them, stratified so that both classes keep the same share on each side. A Logistic regression block with $C = 1$ (the inverse of its regularisation strength, so a larger $C$ holds the weights back less; [the logistic regression chapter](/logistic-regression-and-linear-classifiers#separable) explains it) is fitted by Train on the training rows, and Evaluate judges the trained model on the test rows.

![Five blocks. Dataset (two moons, 300 rows) feeds Train/test split (30% held back, stratified) along a blue table wire. Logistic regression (C = 1) feeds Train along an orange model wire. The split's 210 training rows go to Train's data input, its 90 test rows go to Evaluate, and Train's trained model goes to Evaluate's model input. Evaluate shows 77 of 90 right.](figures/first-pipeline.svg)
*Figure 3. The sample "A first pipeline". Blue wires carry tables, orange wires carry models.*

The split keeps $300 \times 0.3 = 90$ rows for testing and 210 for training. The two-moons set has 150 points of each class, and stratification keeps them balanced: 105 of each class for training and 45 of each for testing. Train fits the model on the 210 rows and finds the weights 1.180 and −3.262 and the intercept 0.263. It classifies 0.852 of its own training rows correctly.

Evaluate runs the trained model on the 90 test rows and counts the four outcomes in a **confusion matrix**, one row for each true class and one column for each predicted class:

| | predicted 0 | predicted 1 |
|---|---|---|
| **true 0** | 39 | 6 |
| **true 1** | 7 | 38 |

The diagonal holds the right answers, $39 + 38 = 77$ of 90, so the accuracy is $77/90 = 0.856$.

Open the Evaluate block's viewer and click a cell. The rows behind that cell are listed under the matrix, each with its features and the probability the model gave the class it predicted. Clicking the 7 lists the seven points of class 1 that the model called class 0, so you can see where on the plane its mistakes lie. The viewer also works out every score from the four counts, as Figure 4 shows: the precision of class 1 is $38/44 = 0.864$ (of the rows it called class 1, the share that were), its recall is $38/45 = 0.844$ (of the rows that were class 1, the share it found), and their F1 score is 0.854. The area under the ROC curve, 0.943, comes from [the model's probabilities](/model-evaluation-and-validation#roc) rather than the counts. [The evaluation chapter](/model-evaluation-and-validation#confusion-matrix) defines all of these.

![The Evaluate viewer in Nooral: logistic regression on two moons, test rows, 77 of 90 right. The confusion matrix has 39 and 6 in the first row and 7 and 38 in the second; the cell with 7 is selected. Below it a table works out accuracy as 77/90 = 0.856, the F1 of class 1 as 0.854 and the MCC as 0.711, then precision and recall for each class, and the first of the 7 selected rows.](figures/nooral-evaluate.png)
*Figure 4. The Evaluate viewer with the cell of 7 selected. Screenshot from Nooral, nooral.jyotiprakash.org.*

<NooralReplay workflow="first-pipeline" input="verify/nooral/first-pipeline.json" label="Open this workflow in Nooral" />

Every block has a viewer of its own. The Dataset viewer tells the set's story, lists its first rows and, for points in the plane, draws them. The Split viewer marks which points went to the test side. The Train viewer of a logistic regression shows its weights and its boundary over the plane, and for a neural network it becomes a player: play, pause, or step one epoch or one batch, with the training and validation curves drawn as it learns.

Here are the same 210 training rows and 90 test rows, saved as two CSV files, given to scikit-learn:

```python title="first_pipeline.py"
import pandas as pd
from sklearn.linear_model import LogisticRegression
from sklearn.metrics import accuracy_score, confusion_matrix, roc_auc_score

train = pd.read_csv("data/moons-train.csv")
test = pd.read_csv("data/moons-test.csv")
features = ["x1", "x2"]

model = LogisticRegression(C=1.0, tol=1e-10, max_iter=1000)
model.fit(train[features], train["class"])
w, b = model.coef_[0], model.intercept_[0]
print(f"weights {w[0]:.6f} {w[1]:.6f}, intercept {b:.6f}")

pred = model.predict(test[features])
prob = model.predict_proba(test[features])[:, 1]
print(confusion_matrix(test["class"], pred))
print(f"accuracy {accuracy_score(test['class'], pred):.4f}")
print(f"AUC {roc_auc_score(test['class'], prob):.6f}")
```

```text output-of="first_pipeline.py"
weights 1.180087 -3.261575, intercept 0.263444
[[39  6]
 [ 7 38]]
accuracy 0.8556
AUC 0.942716
```

scikit-learn's `LogisticRegression` minimises the same objective as Nooral's, with the same meaning of $C$. Its solver is iterative, and with its default tolerance it stops while the weights are still off in the third decimal place. With the tolerance tightened as above, the weights and the intercept agree with Nooral's to all six decimals shown, and the matrix and the AUC agree exactly.

> [!NOORAL] Practice in Nooral
> - [The confusion matrix](nooral:lesson/ev-confusion) explains each cell and the scores worked out from it.
> - [Count a confusion matrix](nooral:exercise/ev-x-cm-fill) asks you to fill in a matrix from a list of predictions.
> - [Filling gaps before the split](nooral:exercise/pr-x-leak-impute) asks what goes wrong when Impute comes first.
> - [A harvest table with holes](nooral:exercise/da-x-wf-gaps) asks for a workflow that imputes the gaps without leaking and reaches a score on hidden rows.

<Quiz id="q5" />

## The playground {#playground}

The **playground** trains a small neural network on points in the plane, and draws every part of it. Pick one of seven datasets (circles, XOR, two moons, spirals, two blobs, a checkerboard or a noisy line), switch on the inputs the network sees ($x_1$ and $x_2$, their squares, their product, and their sines), add layers and neurons, and choose the activation, the learning rate, the optimiser, the regularisation and the batch size. Then press play.

Each neuron is drawn as a small map of what it computes over the plane. Each weight is a line whose colour is its sign and whose thickness is its size. The network's output is drawn large, with the training and test points and the boundary at $p = 0.5$, and the training and test loss are plotted below it. Click a neuron to see its own map large. The default setup trains two hidden layers of 4 and 2 tanh neurons on the circles from $x_1$ and $x_2$ alone, holding half the points back for testing.

The replay below opens a harder setup: the two spirals, all seven inputs, and four hidden layers of 8, 8, 6 and 4 ReLU neurons. Press play and watch how the neurons of the first layer each cut the plane along a simple edge and the later layers combine those edges into the spiral arms.

<NooralReplay input="verify/nooral/playground-spirals.json" label="Open this network in Nooral's playground" />

The playground trains in your own browser, so it is for watching and experimenting; the chapters never quote its numbers. [Neural Networks](/neural-nets-the-talk-of-the-town#neuron) explains what each neuron computes.

## The text lab {#text-lab}

The **text lab** shows how a language model reads and writes, on about 175,000 characters of stories written for Nooral. It has three tabs.

- **Byte-pair encoding** [learns tokens one merge at a time](/language-models-and-tokenization#tokenization). It counts every pair of neighbouring symbols, makes the most frequent pair a new token, and repeats. A plot shows the text getting shorter in tokens as the merges accumulate, and a sentence is cut into tokens with the merges so far. It can also learn from text you paste in.
- **Train a tiny GPT** trains [a small transformer that predicts the next character](/language-models-and-tokenization#tiny-gpt), here in the browser. Its size depends on the browser. Where WebGPU works, it trains on the graphics card with 4 layers of width 192, 6 attention heads and a context of 128 characters, which is 1,816,128 parameters, for 1,200 steps. Elsewhere it trains on the processor with 3 layers of width 96, 4 heads and a context of 64, which is 347,712 parameters, for 2,000 steps. A line above the loss says which size and which backend it chose. As it trains you see the training and validation loss fall, a sample of its writing every 150 steps, and the attention of each head on a prompt.
- **Sampling** writes with the model one character at a time. Bars show the ten most likely next characters before and after a rule is applied: [greedy choice, a temperature, top-k or top-p](/language-models-and-tokenization#sampling), with what survives scaled back up to a total of 1. Before the GPT is trained, it samples from counts of character pairs in the stories, so there is always something to sample from.

[Language Models](/language-models-and-tokenization) teaches the ideas behind all three tabs.

> [!DEEPER] Going deeper
> The two parameter counts follow from the shape of the model. With width $d$, $L$ layers, a context of $T$ characters and a vocabulary of $V = 61$ characters, each transformer layer has $12d^2 + 13d$ parameters: $4d^2 + 4d$ for the query, key, value and output projections with their biases, $8d^2 + 5d$ for the feed-forward layer of width $4d$, and $4d$ for its two layer normalisations. The token and position embeddings add $Vd + Td$ and the final layer normalisation $2d$. The output layer reuses the token embedding, so it adds nothing:
>
> $$
> \begin{aligned}
> N &= L(12d^2 + 13d) + (V + T)d + 2d, \\
> N_{192} &= 1\,779\,456 + 36\,288 + 384 \\
> &= 1\,816\,128 .
> \end{aligned}
> $$
>
> With $d = 96$, $L = 3$ and $T = 64$ the same formula gives 347,712.

> [!NOORAL] Practice in Nooral
> - [Playground: every neuron's region](nooral:topic/p09-playground) plays the same idea as a topic, with presets for the ring, XOR and the spirals.
> - [Twelve neurons for two spirals](nooral:challenge/ne-ch-spiral) asks you to separate the spirals with a small network and scores it on hidden points.
> - [Learning merges from a text](nooral:lesson/ll-bpe) walks through byte-pair encoding merge by merge.
> - [Sampling](nooral:page/textlab-sample) opens the sampling tab, where you can set a temperature and watch the bars change.

<Quiz id="q6" />

## Lessons, exercises, challenges, courses and tours {#learning-material}

Topics, the canvas, the playground and the text lab are the machinery. The rest of Nooral is teaching material built on them, organised as Figure 1 shows.

- **Lessons.** There are 197 lessons, short readings with live topic players inside them, predictions to answer, and links to the exercises that follow.
- **Exercises.** There are 563 exercises, each checked by the page the moment you answer. They come in ten kinds: 177 ask for a number, 156 are multiple choice, 83 fill in a table, 53 ask for code, 29 ask you to sketch a curve, 24 fill in a matrix (a confusion matrix, a one-hot encoding), 17 ask for a workflow that reaches a score on rows it never sees, 15 ask for a set, 8 ask you to click a point on a plot, and 1 asks for a string. Code runs in a sealed background worker with no access to the page or the network and a time limit. Every exercise has three hints, the last of which is a worked answer.
- **Challenges.** There are 17 challenges, each a dataset with a story of its own (a lender pricing the odds, a pump that hums wrong, a robot mower that must never drive into a flower bed), a target score, and limits on what you may use: which blocks and models, the range of a parameter, the number of epochs or blocks. You build a workflow on the canvas, train it and submit it, and it is scored on a hidden test set it has never seen.
- **Courses and tours.** There are 18 courses and 18 tours, one of each for every part. A course is an ordered path through a part's topics, lessons and exercises, and a tour walks through one part in a few steps, opening its pages one after another and lighting what to look at on each.

Progress through all of this is kept in your browser. Every page works on a phone, where the topic stage comes first and the definition opens in a drawer. Projector mode (Shift+P) enlarges the type for a classroom, T switches between the light and the dark theme, and ? lists every key.

> [!NOORAL] Practice in Nooral
> - [Data and features](nooral:course/da-course) is the first course; follow it to see how a course strings topics, lessons and exercises together.
> - [The tour of the first part](nooral:tour/da-tour) visits the part's catalogue, five of its topics and its lessons in eight steps, lighting what to look at on each.
> - [Who will pass the exam](nooral:challenge/nn-ch-exam) returns to the exam table as a challenge; try it after the chapter on k-nearest neighbours.

## How the chapters use Nooral {#chapters-and-nooral}

The chapters of this series link into Nooral in three ways.

1. A **replay button**, like the three in this chapter, opens Nooral with exactly the chapter's input: a topic with its inputs, a sample workflow, a workflow built for the chapter, or a playground setup. The numbers the chapter prints for a topic or a workflow are the numbers Nooral computes for that input, and where the chapter also has a Python program, the program prints them too.
2. A **Practice in Nooral** box at the end of a major section lists two to four topics, lessons, exercises or challenges, each with what to do there.
3. At most one **screenshot** per chapter, like Figure 4, where Nooral's own picture helps. The chapter's own figures do the teaching.

**Share links.** A replay button is an ordinary Nooral share link. A topic's Share button writes the inputs into the address, after `#topic=` and the topic's name. A workflow's share link packs the whole workflow, compressed, into the part of the address after `#share=`, so the link itself is the workflow and nothing is stored on a server. A browser never sends the part of an address after `#` to the web server, so the workflow in a link reaches only the people you give it to.

Nooral's 18 parts line up with the chapters as follows.

| Nooral part | Chapters |
|---|---|
| 1 Data and features | [Preprocessing I](/data-preprocessing-in-machine-learning), [Preprocessing II](/ml-feature-engineering-and-encoding) |
| 2 Splitting and evaluation | [Evaluating Models](/model-evaluation-and-validation) |
| 3 Linear models | [Linear Regression](/introduction-to-linear-and-logistic-regression-in-python), [Logistic Regression](/logistic-regression-and-linear-classifiers), [Regularisation](/bias-variance-and-regularization) |
| 4 Neighbours and probabilistic models | [k-Nearest Neighbours](/k-nearest-neighbours), [Naive Bayes](/naive-bayes-have-you-been-spammed) |
| 5 Trees and ensembles | [Trees and Forests](/from-branches-to-forests-decision-trees-and-random-forests-in-python), [Boosting](/boosting-adaboost-and-gradient-boosting) |
| 6 Support vector machines | [Support Vector Machines](/introduction-to-support-vector-machines-svms) |
| 7 Unsupervised learning | [Clustering](/unleashing-hidden-patterns-an-introduction-to-unsupervised-learning), [PCA](/pca-and-dimensionality-reduction) |
| 8 Optimisation | [Gradient Descent](/gradient-descent-and-optimizers) |
| 9 Neural networks | [Neural Networks](/neural-nets-the-talk-of-the-town), [Training Deep Networks](/training-deep-networks) |
| 10 to 13 Convolutions, sequences, transformers, language models | [CNNs](/cnns-the-eyes-of-ml), [RNNs](/rnns-neural-nets-in-time), [Transformers](/attention-and-transformers), [Language Models](/language-models-and-tokenization) |
| 14 to 16 Generative models, reinforcement learning, graphs | [Generative Models](/generative-models), [Reinforcement Learning](/reinforcement-learning-bandits-and-mdps), [Graph Networks](/graph-neural-networks) |
| 17 Robustness, fairness and privacy | [Responsible Machine Learning](/responsible-machine-learning) |
| 18 Practice and interpretability | [Pipelines and Leakage](/ml-pipelines-leakage-and-imbalance), [Explaining Models](/explaining-models) |

<Quiz id="q7" />

## Where Nooral's numbers stop {#limits}

Nooral's models are teaching models, and a few differences matter when you set its numbers beside a library's.

- **Small data.** The datasets are small to medium so that a model trains in seconds, and a CSV file is limited to 2 MB. The engines are written to be read and traced, and are slower than a library on large data.
- **Agreement where the answer is unique.** Ridge regression, L2-regularised logistic regression, and least squares when no column is a combination of the others, have a single best answer, and Nooral and scikit-learn find the same one, as the first pipeline showed to six decimals. Methods that draw random numbers, such as random forests, k-means from random starts and t-SNE, use Nooral's own random number generator, so the same seed gives a different, equally valid model in scikit-learn. Compare their scores and the overall shape of their results; the individual splits will differ.
- **A tiny GPT.** The text lab's GPT learns which characters tend to follow which, enough to write words and sentences that look like the stories. It knows no facts, and its writing is not meant to be true.
- **Your browser does the work.** The playground and the GPT train on your device, so their speed, and the GPT's size, depend on it.

One exercise to finish. From the matrix in Figure 4, work out the precision and the recall of class 0, then check them against the viewer.

> [!SOLUTION] Show solution
> 1. Column "predicted 0" holds the rows the model called class 0: 39 of them were class 0 and 7 were class 1. The precision of class 0 is
>
> $$
> \frac{39}{39 + 7} = \frac{39}{46} \approx 0.848 .
> $$
>
> 2. Row "true 0" holds the rows that were class 0: the model found 39 of them and called 6 class 1. The recall of class 0 is
>
> $$
> \frac{39}{39 + 6} = \frac{39}{45} \approx 0.867 .
> $$
>
> 3. The viewer's table shows $39/46 = 0.848$ and $39/45 = 0.867$ for class 0, the same values.

<Quiz id="q8" />

[The next chapter](/getting-started-with-anaconda-and-jupyter-notebook-on-windows-for-python-programming) sets up Python on your own computer, so that programs like the two in this chapter run there as well.
