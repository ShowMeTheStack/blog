---
title: "What Is Machine Learning? Data, Features, Models and the Workflow"
slug: "what-is-machine-learning"
date: "2024-01-28T20:35:05.855Z"
updated: "2026-12-14"
description: "Machine learning builds programs from examples instead of hand-written rules. This chapter defines it, lays data out as features and labels, sorts learning tasks into kinds, fits two first models, and follows the workflow to a model that must work on rows it has never seen."
tags: [machine-learning, introduction, supervised-learning, unsupervised-learning, features, workflow, generalisation]
series: "Machine Learning with Python"
series_order: 1
teaches: [ml-definition, ml-history, ml-applications, ml-workflow, features-attributes, attribute-types, datasets-instances, classes-and-labels, classification-vs-regression, supervised-vs-unsupervised, reinforcement-learning-idea, generalization-idea, model-concept, model-zoo-overview, no-free-lunch-idea, ml-ethics-bias-privacy, data-quality, preprocessing-overview, ml-prerequisites]
mentions: [train-validation-test-split, overfitting-underfitting, data-leakage, fit-on-train-only, one-hot-encoding, ordinal-encoding, least-squares-derivation, sklearn-fit-predict, logistic-regression, decision-tree-learning, kmeans-objective-lloyd, unsupervised-vs-supervised, standard-minmax-robust-scaling, kfold-cross-validation, lazy-vs-eager-learning, fairness-metrics-demographic-parity-equalized-odds]
prerequisites: []
merged_from: [what-is-machine-learning]
---

A spam filter has to decide, for every incoming email, whether it is junk. You could write the rules yourself: block messages that promise free money, block unknown senders, and so on. The rules multiply, the spammers change their wording, and the filter falls behind. Machine learning takes the other route. You collect thousands of emails that people have already marked as spam or not spam, and a learning algorithm finds a rule that separates the two kinds. When the spammers change their tricks, you collect new examples and learn again.

This chapter sets up the vocabulary the rest of the series uses, fits two small models with scikit-learn, and measures the most important number in the subject: how well a model does on data it has never seen.

![Two diagrams. In traditional programming, rules and data go into a running program, which produces answers. In machine learning, data and answers go into a learning algorithm, which produces a model.](figures/two-recipes.svg)

*Figure 1. Traditional programming turns rules and data into answers; machine learning turns data and answers into a model, which then plays the part of the rules.*

## Learning from examples {#learning-from-examples}

In traditional programming a person writes the rules. In machine learning the computer receives data together with the answers and produces the rules itself, in the form of a **model**, which is then used like any other program (Figure 1). Tom Mitchell's textbook gives the definition that most courses quote:

> A computer program is said to learn from experience E with respect to some class of tasks T and performance measure P, if its performance at tasks in T, as measured by P, improves with experience E.

The definition makes you name three things before you write any code. Take the example that runs through this chapter. Farmers along a river valley record, for each plot and season, how much rain fell, the type of soil, how much fertiliser they spread, how many hours of sunshine the plot had, and how much wheat it yielded. They would like to predict the yield before the harvest.

- The task T is to predict the wheat yield of a plot, in tonnes per hectare, from its rain, soil, fertiliser and sunshine.
- The performance measure P is how far the predictions fall from the true yields, for example the average absolute error in tonnes per hectare.
- The experience E is the table of past plots with their recorded yields.

The program learns if its predictions get closer to the truth as it sees more past plots. One detail matters a great deal: P has to be measured on plots the program has not seen. A program that stores the table and looks up each stored plot would be perfect on the table and useless next season. Much of the [section on generalisation](#generalisation) follows from that detail.

Machine learning is a part of artificial intelligence, the wider field of making machines act intelligently. It shares most of its mathematics with statistics; statistics cares more about what a model says about the world and how certain that is, and machine learning cares more about how well the model predicts.

<Quiz id="q1" />

## Where it came from and where it is used {#history}

![A vertical timeline of nine milestones: 1950 Turing, 1958 the perceptron, 1959 Samuel, 1969 Minsky and Papert, 1986 backpropagation, 1992 to 1995 support vector machines, 2006 deep belief networks, 2012 AlexNet, 2017 the transformer.](figures/timeline.svg)

*Figure 2. Some milestones of machine learning.*

In 1950 Alan Turing asked whether machines could think, and suggested that a machine might be taught like a child instead of being programmed in full. In 1958 Frank Rosenblatt described the perceptron, a model of a neuron that adjusts its own weights from labelled examples. In 1959 Arthur Samuel published a study of a draughts program that improved by playing against itself, and his title gave the field its name. In 1969 Marvin Minsky and Seymour Papert showed in their book *Perceptrons* that a single perceptron cannot learn some simple functions, such as the exclusive OR of two inputs. Interest and funding then fell twice, in periods now called AI winters.

In 1986 David Rumelhart, Geoffrey Hinton and Ronald Williams popularised backpropagation, which trains networks with hidden layers and so gets around the single perceptron's limits. Support vector machines, introduced by Bernhard Boser, Isabelle Guyon and Vladimir Vapnik in 1992 and given their soft-margin form by Corinna Cortes and Vapnik in 1995, offered strong classifiers with a clean theory. In 2006 Hinton, Simon Osindero and Yee-Whye Teh showed how to train deep networks one layer at a time, and the name deep learning came into wide use. In 2012 a deep convolutional network now called AlexNet won the ImageNet image-recognition contest with a top-5 error of 15.3%, against 26.2% for the next entry. In 2017 the transformer replaced recurrence with attention; it is the architecture behind today's large language models.

Today machine learning ranks search results, recommends films and products, recognises speech, filters spam, flags card payments that look fraudulent, helps read medical scans, translates text, and forecasts demand and crop yields. Each application has its own task, measure and pile of examples.

## Data: rows, features and labels {#data}

Machine learning usually starts from a table. Here are the first six rows of the valley-harvest data:

| rain (mm) | soil | fertiliser (kg/ha) | sun (h) | yield (t/ha) |
|---|---|---|---|---|
| 526 | loam | 63.3 | 692 | 6.87 |
| 518 | clay | 51.1 | 698 | 6.24 |
| 423 | clay | 16.7 | 461 | 5.46 |
| 443 | loam | 47.4 | 607 | 6.98 |
| 322 | loam | 5.1 | 471 | 5.71 |
| 327 | loam | 79.0 | 518 | 6.36 |

Each row is one **example** (also called an instance or an observation): here, one plot in one season. Each of the first four columns is a **feature** (also called an attribute): a property measured in the same way for every row. The last column is the **label** (also called the target): the value we want to predict. A collection of such rows is a **dataset**.

![The first four rows of the harvest table, with the four feature columns bracketed as features, the yield column shaded as the label, and the first row outlined as one example.](figures/table-anatomy.svg)

*Figure 3. Rows are examples, columns are features, and one column is the label.*

To a program the table becomes two objects. The features form a matrix $X$ with one row per example and one column per feature, so with $n$ examples and $d$ features $X$ has shape $n \times d$. The labels form a vector $y$ with $n$ entries. The full harvest dataset has 300 rows, so $n = 300$, $d = 4$, and $X$ holds $300 \times 4 = 1200$ values. This series always puts examples in rows, as scikit-learn expects.

```python title="harvest_table.py"
import pandas as pd

harvest = pd.DataFrame({
    "rain": [526, 518, 423, 443, 322, 327],              # mm
    "soil": ["loam", "clay", "clay", "loam", "loam", "loam"],
    "fertiliser": [63.3, 51.1, 16.7, 47.4, 5.1, 79.0],   # kg/ha
    "sun": [692, 698, 461, 607, 471, 518],                # hours
    "yield": [6.87, 6.24, 5.46, 6.98, 5.71, 6.36],        # t/ha, the label
})
X = harvest.drop(columns="yield")    # the features
y = harvest["yield"]                 # the label
print("X shape", X.shape, "  y shape", y.shape)
print(X.dtypes)
```

```text output-of="harvest_table.py"
X shape (6, 4)   y shape (6,)
rain            int64
soil              str
fertiliser    float64
sun             int64
dtype: object
```

The program separates the label from the features: $X$ is 6 by 4 and $y$ has 6 entries. The last lines give the type pandas chose for each column, and soil is text. A model can only do arithmetic on numbers, so soil has to become numbers first, and the next section shows why the way you do that matters.

Over all 300 rows, rain runs from 151 to 750 mm with a mean of 444 mm; the soil is loam in 121 rows, clay in 100 and sand in 79; and the yield runs from 3.15 to 7.82 t/ha with a mean of 5.55. [Nooral](/nooral-the-ml-workbench#what-nooral-is), the workbench used throughout this series, steps through the same table one idea at a time. It runs entirely in your browser and sends nothing anywhere.

<NooralReplay input="verify/nooral/harvest-table.json" label="Replay the harvest table in Nooral" />

## Kinds of features {#feature-types}

The kind of a feature decides what you may do with its values.

- **Numeric** features are amounts. **Continuous** ones can take any value in a range, such as rain and yield; **discrete** ones are usually counts, such as the number of bedrooms in a house. Differences and averages make sense for both.
- **Categorical** (or nominal) features name a group, such as soil type or a country, and have no order. Even when they are stored as codes (loam 0, clay 1, sand 2), the codes are only names: the average of loam and sand is not clay.
- **Ordinal** features are categories with an order but no fixed spacing, such as T-shirt sizes small, medium and large. Large is bigger than medium, but the step from small to medium need not equal the step from medium to large.
- **Binary** features take two values, such as whether an animal has fur.
- **Unstructured** data such as text, images and audio has no fixed set of columns. Before a classical model can use it, it is turned into a fixed number of features, such as word counts or pixel values. Deep networks learn useful features from raw pixels or characters themselves, which is a large part of their success.

The categorical case is where beginners go wrong most often. Given the soil codes as one number, a linear model assumes that clay lies halfway between loam and sand. The usual fix is **one-hot encoding**: one new column per category, holding 1 for the row's own category and 0 for the others, so loam becomes (1, 0, 0), clay (0, 1, 0) and sand (0, 0, 1). For an ordinal feature, integer codes in order (small 0, medium 1, large 2) keep the order, although a linear model then treats the steps as equal. Integer codes also work for decision trees, which only compare a value with a threshold. [Scaling, encoding and feature engineering](/ml-feature-engineering-and-encoding#one-hot) has its own chapter.

> [!DEEPER] Going deeper
> Statisticians sort numeric scales further. On an **interval** scale, such as temperature in degrees Celsius, differences mean something but ratios do not: the zero is arbitrary, so 20 °C is not twice as warm as 10 °C. On a **ratio** scale, such as rain in millimetres, zero means none, so 600 mm of rain is twice 300 mm. Together with nominal and ordinal this gives Stevens' four levels of measurement. Dates are a common trap: a date stored as a number of days is an interval feature, and its useful information often lies in derived features such as the day of the week or the month, which are cyclic (December is next to January).

<Quiz id="q2" />

## Kinds of learning {#tasks}

The kind of label decides the kind of task, and whether there is a label at all decides the kind of learning.

### Classification and regression {#classification-regression}

When the label is an amount on a continuous scale, such as a yield or a price, predicting it is **regression**. When the label is one of a fixed set of groups, called **classes**, predicting it is **classification**. The harvest problem is regression. A spam filter is **binary** classification, with the classes spam and not spam. A reader of handwritten digits, which decides which of the ten digits an image shows, is **multi-class** classification, and so is a model that sorts patient records into diabetes, heart disease or healthy.

Two cases trip people up. First, a number can be a class. A digit label, a postcode or a product number is a name, so predicting it is classification: 7 is not "more" than 3 in any sense the model should use. Second, a classifier usually outputs a probability for each class, such as 0.92 for spam, and then picks the most likely class or compares the probability with a threshold. The output is a number, but the task is classification because the label is a class. Logistic regression, despite its name, is a classifier of this kind; it has [its own chapter](/logistic-regression-and-linear-classifiers).

### Supervised learning {#supervised}

Regression and classification are both **supervised** learning: every training example comes with its label, and the algorithm learns a mapping from features to labels by comparing its predictions with the true labels, like a student working through exercises with the answers at the back. Most of this series is supervised. The cost is the labels: someone has to mark the emails, read the scans or wait for the harvest.

### Unsupervised learning {#unsupervised}

In **unsupervised** learning the examples have no labels, and the algorithm looks for structure in the features alone. The most common kind is **clustering**. A shop with records of what each customer bought, but no customer categories, can ask an algorithm to group customers with similar habits, and may find that one group buys mostly books and another mostly sports gear. The best-known clustering method, k-means, places k centres and moves them to make the sum of squared distances from each point to its nearest centre as small as it can. **Dimensionality reduction** describes each example with fewer numbers while keeping most of the information, and **anomaly detection** flags rare examples unlike the rest, such as an unusual card payment. Unsupervised results are harder to judge, since there is no true answer to compare with.

### Reinforcement learning {#reinforcement}

In **reinforcement learning** there is no table of examples. An **agent** acts in an **environment**: at each step it observes the state, chooses an action, and receives a **reward**, a number that says how good the outcome was. Its goal is a **policy**, a rule for choosing actions, that collects as much reward as possible over time. Nobody tells the agent the right action. It has to try actions and learn from rewards that may arrive many steps later, as in a game won or lost only at the end, and it has to balance trying new actions against repeating ones that worked. Game-playing programs, robot control and the tuning of language models to human preferences use it. Two chapters near the end of the series teach it, starting with [bandits and Markov decision processes](/reinforcement-learning-bandits-and-mdps).

| Kind | The data has | What is learned | Example |
|---|---|---|---|
| Supervised regression | features and a numeric label | a function to a number | harvest yield |
| Supervised classification | features and a class label | a function to a class | spam or not spam |
| Unsupervised | features only | groups, directions, outliers | customer groups |
| Reinforcement | states, actions and rewards | a policy | a game-playing agent |

> [!DEEPER] Going deeper
> The borders between the kinds are not sharp. **Semi-supervised** learning uses a few labelled rows together with many unlabelled ones, which is common when labels are expensive. **Self-supervised** learning makes the labels from the data itself: hide the next word of a sentence and predict it, or hide a patch of an image and fill it in. That is how large language models are pretrained on raw text without human labels. A classic interview question asks for supervised and unsupervised learning with an example each. A good answer names the data: supervised learning has a label column (past emails marked spam or not, to classify new ones), unsupervised learning has none (shopping records, to find groups of customers), and the second is judged by usefulness because there is no answer key.

<Quiz id="q3" />

> [!NOORAL] Practice in Nooral
> - [A table of examples](nooral:lesson/da-table) is a short lesson on rows, features and labels, with questions at the end.
> - [Tables, rows, features and labels](nooral:topic/data-table) lets you switch to other datasets and see which are classification and which regression.
> - [k-means step by step](nooral:topic/km-steps) clusters points that have no labels at all: watch the centres move until no point changes its group.

## A model is a function with parameters {#models}

A model is a function that maps the features of an example to a prediction,

$$
\hat y = f(\mathbf{x}; \theta),
$$

where $\mathbf{x}$ is the example's feature vector, $\hat y$ (read "y hat") is the prediction, and $\theta$ stands for the model's **parameters**, the numbers that learning chooses. A **learning algorithm** chooses the parameters so that the predictions on the training examples come close to the true labels; this is called **fitting** or **training** the model. Closeness is measured by a **loss function**. For regression a common choice is the mean squared error,

$$
L(\theta) = \frac{1}{n}\sum_{i=1}^{n} \left(y_i - \hat y_i\right)^2,
$$

and training means finding the $\theta$ that makes $L$ as small as possible.

The simplest model for a numeric label is a **linear model**, a weighted sum of the features plus a constant:

$$
\hat y = b + w_1 x_1 + w_2 x_2 + \dots + w_d x_d.
$$

The weights $w_1, \dots, w_d$ and the intercept $b$ are its parameters. Choosing them to minimise the mean squared error is called least squares, and [the linear regression chapter](/introduction-to-linear-and-logistic-regression-in-python#derivation) derives it. Here it is at work on six house listings, with prices in thousands of dollars:

| Location | Bedrooms | Size (sq ft) | Price (thousands) |
|---|---|---|---|
| Downtown | 2 | 1100 | 300 |
| Suburbs | 3 | 1500 | 250 |
| Downtown | 1 | 900 | 250 |
| Suburbs | 4 | 2000 | 400 |
| Downtown | 3 | 1400 | 350 |
| Suburbs | 2 | 1200 | 200 |

Location has two values, so one column of 0s and 1s is enough: 0 for Downtown and 1 for Suburbs. In scikit-learn, `fit` chooses the parameters and `predict` applies the fitted function to any rows you give it.

```python title="house_prices.py"
import numpy as np
from sklearn.linear_model import LinearRegression

# suburbs (0 = Downtown, 1 = Suburbs), bedrooms, size in sq ft
X = np.array([[0, 2, 1100], [1, 3, 1500], [0, 1, 900],
              [1, 4, 2000], [0, 3, 1400], [1, 2, 1200]])
y = np.array([300, 250, 250, 400, 350, 200])      # price, thousands

model = LinearRegression().fit(X, y)
print("intercept", round(model.intercept_, 2))
print("weights  ", np.round(model.coef_, 4))
print("fitted   ", np.round(model.predict(X), 1))
new = np.array([[0, 3, 1300]])                    # Downtown, 3 bed, 1300 sq ft
print("prediction", round(model.predict(new)[0], 1))
```

```text output-of="house_prices.py"
intercept -19.82
weights   [-129.7297  -39.1892    0.3514]
fitted    [288.3 259.9 257.2 396.4 354.5 193.7]
prediction 319.4
```

The fitted model is

$$
\begin{aligned}
\widehat{\text{price}} &= -19.82 - 129.73\,\text{suburbs} \\
&\quad - 39.19\,\text{bedrooms} + 0.3514\,\text{size}.
\end{aligned}
$$

For a new Downtown listing with 3 bedrooms and 1300 sq ft the suburbs feature is 0, and

$$
\begin{aligned}
\widehat{\text{price}} &= -19.82 - 39.19(3) + 0.3514(1300) \\
&= -19.82 - 117.57 + 456.82 \approx 319.4,
\end{aligned}
$$

about 319 thousand dollars, among the Downtown prices in the table. The fitted values are the model's predictions for its own six training rows. They are close to the true prices but not equal, because four parameters cannot in general fit six points exactly; least squares makes the total of the six squared misses as small as possible.

Each weight is the change in the prediction when its feature goes up by one and the others stay the same. Every extra square foot adds about 0.3514 thousand dollars, and a suburban house of the same size and bedrooms is predicted about 130 thousand dollars cheaper. The bedrooms weight is negative because, at a fixed size, one more bedroom means smaller rooms, and in these six rows that goes with a lower price. It does not mean that building a bedroom lowers a house's value, since a new bedroom also adds floor space. With six rows and four parameters the weights would also move a lot if one row changed; they describe this table and nothing wider.

The weights are learned from the data. Settings that you choose before training, and that the algorithm does not learn, are **hyperparameters**: the largest depth a decision tree may grow to, or the number of neighbours $k$ in k-nearest neighbours. A **model family** such as linear models, decision trees or neural networks fixes the form of $f$, and training picks one member of the family. Each family carries assumptions, called its **inductive bias**: a linear model assumes each feature pushes the prediction along a straight line, while a decision tree assumes the answer is constant inside boxes of feature space.

> [!DEEPER] Going deeper
> Not every model is a formula with a fixed number of parameters. A k-nearest-neighbours model stores the training rows and, for a new example, looks up the k most similar stored rows and takes a vote among their labels (for classification) or averages them (for regression). Its training is just storing the data, so it is called a **lazy** learner, and because what it keeps grows with the data it is called **nonparametric**. A linear model is **parametric**: however many rows you train on, it keeps $d + 1$ numbers. The distinction matters for memory, for prediction speed and for how much data a model needs, and it is a common interview question.

<Quiz id="q4" />

## The workflow {#workflow}

A model is only one part of a machine-learning system. Figure 4 shows the steps around it, in the order they should happen.

![Seven boxes from top to bottom: collect data, split the rows, prepare (fit on training rows), train the model, evaluate on test rows, deploy, monitor. A side path carries the test rows from the split straight to the evaluation, and a return path goes from monitoring back to collecting data.](figures/workflow.svg)

*Figure 4. The workflow. The test rows are set aside at the split and come back only for the evaluation.*

- **Collect** the data and define the problem: the task, the label, the measure P, and what result would be useful.
- **Split** the rows into a training set and a test set, before anything is fitted to the data.
- **Prepare** the data. Any step that learns from the data, such as a mean to fill in gaps, is fitted on the training rows only and then applied unchanged to the test rows.
- **Train** models on the training rows, choosing hyperparameters with a validation set or cross-validation inside the training rows.
- **Evaluate** the chosen model once on the test rows.
- **Deploy** the model where it makes predictions for new cases.
- **Monitor** its predictions and the incoming data, and go round the loop again when the world changes.

### Data quality {#data-quality}

Problems in the data pass straight into the model. The harvest table shows the usual checks.

- **Completeness.** A plot whose rain gauge failed has no rain value. Missing values can be filled in (imputed) or the row dropped, but first ask why the value is missing: if gauges fail mostly in storms, the missing rows are the wettest ones.
- **Consistency.** One farm records sunshine in hours and another in minutes, or one writes "Clay" and another "clay ".
- **Accuracy.** A yield typed as 68.7 instead of 6.87 is caught by a range check, since no wheat field yields that much.
- **Relevance.** A column with the farmer's name tells the model nothing about wheat and gives it a way to memorise rows. Every irrelevant feature is another chance to fit noise.
- **Representativeness.** The rows should cover the cases the model will meet. A model trained only on wet years has never seen a drought.

### Preparing the data {#preparing}

Preparation, also called preprocessing, has three parts. **Cleaning** handles missing values, duplicates, wrong entries and extreme outliers. **Transformation** puts features into a form a model can use: encoding categories as numbers, and **scaling** numeric features so that one measured in hundreds does not drown one measured in units. Standardisation subtracts the column's mean and divides by its standard deviation; min-max scaling maps the column onto the range from 0 to 1. **Feature engineering** builds new features from old ones, such as the day of the week from a date, or rain squared, because both too little and too much rain hurt the crop. Chapters on [assessment and cleaning](/data-preprocessing-in-machine-learning) and on [scaling and encoding](/ml-feature-engineering-and-encoding#scaling) teach these steps.

### Split first {#split-first}

The order in Figure 4 matters. Scaling learns from the data: it needs the mean and standard deviation of each column. If these are computed over all rows, the test rows have influenced the preparation, and the test score is no longer a fair measure of performance on new data. This is called **data leakage**. The program splits six rain values, then fits the scaler two ways.

```python title="split_then_scale.py"
import numpy as np
from sklearn.model_selection import train_test_split
from sklearn.preprocessing import StandardScaler

rain = np.array([[526], [518], [423], [443], [322], [327]])     # mm
train, test = train_test_split(rain, test_size=2, random_state=0)
print("train", train.ravel(), "  test", test.ravel())

right = StandardScaler().fit(train)   # statistics of the training rows only
leaky = StandardScaler().fit(rain)    # statistics that include the test rows
print(f"mean used: right {right.mean_[0]:.2f}, leaky {leaky.mean_[0]:.2f}")
print("test rows scaled:", np.round(right.transform(test).ravel(), 4))
```

```text output-of="split_then_scale.py"
train [518 443 526 322]   test [327 423]
mean used: right 452.25, leaky 426.50
test rows scaled: [-1.5298 -0.3573]
```

The split puts 518, 443, 526 and 322 mm in the training set and 327 and 423 mm in the test set. Fitted on the training rows, the scaler centres every value on 452.25 mm. Fitted on all six rows it would centre on 426.50 mm, pulled down by the two test rows, so the test rows would have helped prepare the data the model learns from. Here the effect is small, but steps that learn more, such as choosing features with the help of the label, can make a useless model look excellent. The right way applies the training-fitted scaler to the test rows, giving them the values −1.5298 and −0.3573. The same rule holds for every fitted step, and scikit-learn's pipelines, taught in the chapter on [pipelines and leakage](/ml-pipelines-leakage-and-imbalance#fit-on-train), make it automatic.

Hyperparameters are chosen on a **validation set**, a further slice of the training rows that the model is not fitted on, or by **cross-validation**, which rotates that slice through the training rows. The test set is used once, at the end. [Evaluating models](/model-evaluation-and-validation#holdout) covers both in full.

<Quiz id="q5" />

## Generalisation and the test set {#generalisation}

The aim of learning is **generalisation**: good predictions for new examples from the same source as the training data. The score on the training rows cannot measure it, because a model can do well there by memorising. The program trains three classifiers on 120 rows of a two-class dataset called two moons (two interleaved, noisy crescents of points) and scores each on its own training rows and on 80 rows it never saw.

```python title="train_vs_test.py"
import pandas as pd
from sklearn.dummy import DummyClassifier
from sklearn.linear_model import LogisticRegression
from sklearn.tree import DecisionTreeClassifier

train = pd.read_csv("data/moons-train.csv")    # 120 rows: x1, x2, class
test = pd.read_csv("data/moons-test.csv")      # 80 rows, never used to fit
X_tr, y_tr = train[["x1", "x2"]], train["class"]
X_te, y_te = test[["x1", "x2"]], test["class"]

lr = LogisticRegression(C=100, solver="newton-cholesky", tol=1e-10)
models = {"always 0": DummyClassifier(strategy="constant", constant=0),
          "logistic": lr, "deep tree": DecisionTreeClassifier(random_state=0)}
for name, model in models.items():
    model.fit(X_tr, y_tr)
    tr, te = model.score(X_tr, y_tr), model.score(X_te, y_te)
    print(f"{name:9s}  train {tr:.4f}  test {te:.4f}  gap {tr - te:+.4f}")
print("logistic weights", lr.coef_.round(6), "intercept", lr.intercept_.round(6))
```

```text output-of="train_vs_test.py"
always 0   train 0.5000  test 0.5000  gap +0.0000
logistic   train 0.8583  test 0.8500  gap +0.0083
deep tree  train 1.0000  test 0.8000  gap +0.2000
logistic weights [[ 1.54838  -3.268997]] intercept [-0.105011]
```

Each line gives the **accuracy**, the share of rows classified correctly, on the training rows and on the test rows, and the gap between the two. The arguments given to `LogisticRegression` turn its built-in penalty almost off (a large `C`) and ask for a very exact solution, so that its weights match the ones Nooral finds below; the [logistic regression chapter](/logistic-regression-and-linear-classifiers#separable) explains them.

- The model that always answers class 0 is right on half the rows of each set, because the two classes are equally common. It is equally poor on both: it **underfits**, being too simple to capture the pattern.
- Logistic regression draws a straight boundary between the classes. It gets 0.8583 of the training rows and 0.85 of the test rows right, so what it learned carries over to new rows.
- The decision tree, allowed to grow without limit, splits until every training row sits in a region of its own class. It is perfect on the training rows and scores only 0.80 on the test rows. It **overfits**: it has learned the noise of these 120 rows along with the pattern, and the noise does not repeat in new rows.

Nooral's sample workflow "Training rows against test rows" uses the same 200 rows, split the same way, and trains the same logistic model in the browser. It finds the same weights and the same scores: 103 of the 120 training rows and 68 of the 80 test rows.

<NooralReplay input="verify/nooral/train-vs-test.json" label="Replay training rows against test rows in Nooral" />

A large gap between training and test scores is the sign of overfitting, and poor scores on both are the sign of underfitting; the chapter on [bias, variance and regularisation](/bias-variance-and-regularization#overfitting) makes this precise. The interview question "Why do we need a separate test set?" now has a short answer: the training score rewards memorising, as the tree shows, so only rows that never influenced the model can estimate its error on new data. Two conditions keep that estimate honest. The test rows must come from the same source as the future cases, which for a forecast means later dates than the training rows. And they must not be used to make choices: if you try twenty models and keep the one with the best test score, the test set has become part of training and its score is too optimistic.

> [!DEEPER] Going deeper
> A test score is itself an estimate with noise. With 80 test rows each row is worth $1/80 = 0.0125$ of accuracy, so the logistic model and the tree differ by 4 test rows. If the test rows are independent draws and the model's true accuracy is $p$, the number of correct rows follows a binomial distribution, and the standard error of the measured accuracy is $\sqrt{p(1-p)/n}$. For $p = 0.85$ and $n = 80$ that is about 0.04, so another random split could easily move either score by that much. This is why [the evaluation chapter](/model-evaluation-and-validation#cross-validation) averages over several splits with cross-validation, and why a difference of one or two test rows between two models proves nothing.

<Quiz id="q6" />

<Quiz id="q7" />

> [!NOORAL] Practice in Nooral
> - [Bias, variance and learning curves](nooral:topic/eval-learning-curve) trains on more and more rows and plots the training and test error side by side.
> - [Which tree to keep](nooral:exercise/tr-x-overfit-choice) asks you to pick a tree depth from the training and test scores.
> - [Which k overfits](nooral:exercise/nn-x-k-overfit) asks the same question for k-nearest neighbours.

## A map of models and of this series {#model-map}

The table lists the main model families, the idea of each in one line, and the chapter that teaches it.

| Family | Task | The idea | Chapter |
|---|---|---|---|
| Linear regression | regression | a weighted sum of the features, fitted by least squares | [linear regression](/introduction-to-linear-and-logistic-regression-in-python) |
| Logistic and softmax regression | classification | a weighted sum turned into class probabilities | [logistic regression](/logistic-regression-and-linear-classifiers) |
| k-nearest neighbours | both | predict from the most similar training rows | [k-NN](/k-nearest-neighbours) |
| Naive Bayes | classification | Bayes' rule, with features independent within a class | [naive Bayes](/naive-bayes-have-you-been-spammed) |
| Support vector machines | mainly classification | the boundary with the widest margin | [SVMs](/introduction-to-support-vector-machines-svms) |
| Trees and random forests | both | yes-or-no questions; many trees vote | [trees and forests](/from-branches-to-forests-decision-trees-and-random-forests-in-python) |
| Boosting | both | trees added one at a time, each correcting the errors so far | [boosting](/boosting-adaboost-and-gradient-boosting) |
| Clustering | unsupervised | groups of nearby points | [clustering](/unleashing-hidden-patterns-an-introduction-to-unsupervised-learning) |
| PCA | unsupervised | the directions in which the data varies most | [PCA](/pca-and-dimensionality-reduction) |
| Neural networks | both, and more | layers of weighted sums and nonlinear functions | [neural networks](/neural-nets-the-talk-of-the-town) |
| Q-learning, policy gradients | reinforcement | learn action values or a policy from rewards | [Q-learning](/reinforcement-learning-q-learning-and-policy-gradients) |

No single family is best for every problem. David Wolpert's **no free lunch** theorems of 1996 say, roughly, that averaged over every possible problem, all learning algorithms have the same expected error on the examples they have not seen. An algorithm beats another only on problems that match its assumptions. In practice you start with a simple baseline, try a few families whose assumptions suit the data, and compare them on validation data.

### What you need, and where the series teaches it {#prerequisites}

Machine learning rests on programming, mathematics and knowledge of the domain. The programming is Python with NumPy and pandas, taught after a chapter on [setting up Python](/getting-started-with-anaconda-and-jupyter-notebook-on-windows-for-python-programming) in the chapters on [Python](/getting-started-with-python-for-machine-learning-a-beginners-guide) and [NumPy and pandas](/pandas-and-numpy-heroes-behind-the-scenes). The mathematics is vectors, matrices and derivatives, in [linear algebra and calculus](/linear-algebra-and-calculus-for-ml), and [probability and statistics](/probability-and-statistics-for-ml). Knowledge of the domain, meaning what the features mean and which errors are expensive, no library supplies. You do not need all of this before you start, since each tool is introduced just before it is used. The next chapter introduces [Nooral](/nooral-the-ml-workbench), which runs most of the methods above on data you can change.

<Quiz id="q8" />

## Bias, privacy and responsibility {#responsible}

A model learns whatever patterns its data contain, including unfair ones. A hiring model trained on past decisions that favoured men learns to favour men too. Deleting the gender column does not fix it, because other features act as **proxies**, such as a women's college on a CV or a gap in employment. A second source of bias is **under-representation**: a face recogniser trained mostly on light-skinned faces makes more errors on dark-skinned ones, although nobody intended it. The first defence is to measure the error rate separately for each group the model affects, before deployment and after.

Training data often holds personal information, such as health records, purchases or locations, and the people it describes are owed consent, a clear statement of how the data will be used, and secure storage. Removing names protects less than it seems: Latanya Sweeney estimated that 87% of the population of the United States could be identified from the five-digit ZIP code, the date of birth and the sex. Large models can also memorise rare training examples and repeat them. In the European Union the General Data Protection Regulation, which has applied since 2018, sets legal rules for processing personal data. The [chapter on responsible machine learning](/responsible-machine-learning) teaches the measurements both problems need: fairness metrics, shifts between training and deployment data, attacks on models, and differential privacy.

To try this chapter's vocabulary on a problem of your own, pick something you would like predicted, such as tomorrow's bus delay, and write down T, P and E, the features and their kinds, the label, whether the task is classification or regression, and one way the data could mislead a model. Then find the step in Figure 4 where each worry would be caught.
