---
title: "How Machines Learn: Supervised Learning and Overfitting"
slug: "how-machines-learn"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why writing rules by hand stalled early artificial intelligence, and how machine learning works instead: labelled examples, features, a model whose dials are turned by a loop of predict, compare and adjust, honest testing on held-back data, and the difference between learning and memorising."
tags: [how-computers-work, artificial-intelligence, machine-learning, supervised-learning, overfitting, beginners]
series: "how-computers-work"
series_order: 37
teaches: [hcw-artificial-intelligence, hcw-turing-test, hcw-expert-systems, hcw-ai-winter, hcw-machine-learning, hcw-training-data, hcw-model, hcw-supervised-learning, hcw-label, hcw-feature, hcw-feature-engineering, hcw-parameters, hcw-loss, hcw-learning-loop, hcw-train-test-split, hcw-overfitting, hcw-underfitting, hcw-bias-variance]
mentions: [gradient-descent, squared-error, validation-set, spam-filter, language-model]
prerequisites: [distributions-and-markov-chains]
merged_from: []
---

A new email arrives, and before you see it the phone has already decided whether it belongs in the inbox or the spam folder. The same phone opens when it recognises your face, a maps app warns that the road home will be slow in twenty minutes, and a music app plays a song you did not know but like. Nobody sat down and wrote instructions of the form "if the email contains these words, it is spam" or "if the nose is this wide, it is you". Each of these programs worked out its own rules from a large pile of examples.

This chapter explains how that is possible. It starts with the older idea of artificial intelligence, in which people wrote the rules themselves, and why that idea ran out of road. Then it builds the newer idea step by step: examples that come with answers, a model made of adjustable numbers, a loop that adjusts them, and the two habits that keep the whole thing honest, testing on data the model has never seen and watching for a model that memorises instead of learning.

## What artificial intelligence means {#what-is-ai}

Films have given the phrase "artificial intelligence" a lot of baggage: robots with feelings, computers that plot against their makers. It helps to set all of that aside and start from a plain question about what a machine can do.

In 1950 the British mathematician Alan Turing published a paper that opened with the question "Can machines think?" He pointed out that "think" is very hard to define, and proposed to replace the question with a test that does not need a definition. A person types messages back and forth with two hidden partners, one a human and one a machine. If the person cannot reliably tell which partner is the machine, then for practical purposes the machine behaves intelligently. This is now called the Turing test, and Turing's paper is usually taken as the start of artificial intelligence as a field of study.

> [!DEFINITION] Artificial intelligence (AI)
> The work of building computer programs that do tasks which normally need human intelligence: recognising what is in a picture, understanding and producing language, making decisions, and improving with experience. The word describes what the program achieves. It says nothing about the program being conscious, alive or aware.

That last point matters for everything that follows. A program counts as AI when its results look intelligent. Whether anything inside it understands is a separate question, and for the programs in this chapter the answer is no.

### Rules written by experts {#expert-systems}

In the summer of 1956 a small group of researchers met at Dartmouth College in the United States for a workshop whose proposal gave the field its name, artificial intelligence. The mood was confident. Over the following decade leading researchers forecast that, within a generation, machines would be as intelligent as people.

The plan for getting there sounded reasonable. Experts carry their knowledge around as rules of thumb, so interview the experts, write their rules down precisely, and give the rules to a computer. From the 1950s to the 1980s most AI work followed this approach, and its most successful products were called expert systems.

> [!DEFINITION] Expert system
> A program made of two parts: a collection of if-then rules written by people from the advice of human experts, and an engine that applies those rules, one after another, to each new case.

A medical expert system might contain a rule like this one: if the patient has a fever, and has a rash, and has a stiff neck, then consider meningitis. A real system would hold hundreds of such rules, each a small piece of a doctor's experience. Expert systems did useful work on narrow, well-defined jobs. One of them chose the right parts and cables when a company configured a large computer for a customer. Another helped chemists work out which compound a laboratory sample contained from the pattern its molecules produced in a measuring instrument.

### Why the rules ran out {#rules-wall}

Outside those narrow jobs, writing rules hit four walls.

1. **Collecting the rules is slow.** Turning an expert's knowledge into precise rules takes months of interviews, and experts often cannot say exactly how they reach a decision.
2. **The world is full of exceptions.** Suppose a rule gives the right answer 90% of the time. Applied to 1,000 patients, it is right for 900 of them and wrong for 100, and each of those 100 needs a new rule to patch the mistake. The patches have exceptions of their own.
3. **Rules interact.** Every pair of rules can clash, for example when two rules fire on the same case and recommend different things. A system with 100 rules already has 4,950 pairs of rules to worry about. One with 10,000 rules has 49,995,000 pairs, and nobody can check that many by hand. Large rule systems became almost impossible to debug.
4. **Some knowledge cannot be written down.** You recognise a friend's face in a crowd instantly, and you can tell when a joke is funny, but try writing the rules you used. People do these things without knowing how they do them.

The promises made in the early years were not kept, and the money and enthusiasm dried up twice. These periods are known as **AI winters**: the first ran from roughly the mid-1970s, and the second from the late 1980s into the early 1990s.

> [!DEFINITION] AI winter
> A period in which interest in AI and funding for its research fell sharply, because earlier promises had not come true.

The lesson was that the approach had to change, and the change needed no new kind of machine. The AI programs of today run on the same layers of the computer as everything else in this series: transistors and gates, a processor fetching instructions from memory, an operating system, programs written in ordinary programming languages. Today's hardware is enormously faster, but the real difference lies in who writes the rules. In modern AI, the computer finds them itself.

<Quiz id="q1" />

## Learning from examples {#learning-from-examples}

Think about how a small child learns the word "dog". Nobody hands the child a definition listing four legs, fur, a tail and a bark, and the list would fail anyway: some dogs are tiny, some are huge, some have long fluffy coats and a few breeds have almost no hair. Instead the child sees hundreds of dogs, hears the word each time, and after a while points at a dog they have never seen before and says "dog". The child has picked up the pattern without ever being given the rules.

Machine learning gives a computer the same kind of start. Instead of rules, it gets examples, and a program searches the examples for patterns.

> [!DEFINITION] Machine learning
> A way of building programs that improve with experience. The program studies a collection of examples, finds patterns in them, and stores what it found as a model, which then predicts answers for data it has never met.

> [!DEFINITION] Training data and model
> The **training data** is the collection of examples the program learns from. The **model** is what learning produces: a mathematical structure stored in memory as a list of numbers. Like a recipe, it takes an input (an email, a photo, a description of a house) and turns it into an output (a label, a predicted price, a score).

A model holds no list of rules that a person could read. It is a set of numbers, and the numbers together encode the patterns found in the examples. Later sections show what those numbers are and how learning sets them.

The mathematics behind machine learning goes back to the 1950s. In 1959 Arthur Samuel at IBM described a program for the board game draughts that got better by playing game after game against itself, and the title of his paper used the phrase "machine learning". For decades, though, the method stayed mostly in research laboratories. It became everyday technology in the 2000s and 2010s, when two things came together: huge collections of data, from the web, phones and online shops, and hardware fast enough to learn from them.

That timing points to one of the most useful insights in the field: more data often beats a cleverer method. A simple learning method given a million examples frequently does better than a sophisticated one given a thousand. In a 2001 study of a word-choice task, Michele Banko and Eric Brill tried several methods and found that every one of them kept improving as the training text grew from a million words to a billion, and that the amount of text mattered more than the choice of method. This is one reason technology companies collect so much data.

## Supervised learning: examples with answers {#supervised}

The most common kind of machine learning gives the computer examples together with their correct answers.

> [!DEFINITION] Supervised learning and label
> In **supervised learning** every training example is a pair: an input and the correct answer for that input. The correct answer is called the **label**. The program learns a mapping from inputs to answers, so that it can produce the answer for inputs that come without one. The labels act like a teacher marking the work, which is where the name comes from.

Three examples show how wide the idea reaches.

- **Spam filtering.** The input is an email. The label is "spam" or "not spam". The training data is thousands of emails that people have already marked. From them the model learns which words, phrases, kinds of formatting and sender addresses go with spam.
- **Recognising pictures.** The input is a photo, which a computer holds as a grid of numbers, one per pixel (an earlier chapter on [how images become numbers](/bytes-hex-text-and-images) showed how). The label says what the photo shows: cat, dog, bird and so on. The training data is millions of labelled photos. The model learns to respond to edges, textures and shapes, and to the combinations of them that make up a cat's face or a bird's wing.
- **Predicting prices.** The input is a description of a house. The label is the price it sold for. The training data is thousands of past sales. The model learns how much each part of the description adds to the price: it might find, for instance, that each extra bedroom adds about 30,000 dollars and that newer houses sell for more.

The spam filter in the [chapter on probability](/probability-for-everyone#updating) already worked this way. It counted how often words appeared in marked spam and in ordinary mail, then used conditional probability to judge a new email. The distributions, conditional probabilities and counted patterns of the last two chapters are the mathematical ground that machine learning stands on.

![Two stacked panels. The training panel shows three labelled houses going into a learning algorithm, which produces the model price equals 150 times size. The prediction panel shows a new house of 1,600 square feet going through the same model to the prediction 240,000.](figures/supervised-pipeline.svg)
*Figure 1. Supervised learning in two phases. Training turns labelled examples into a model; prediction applies that model to a new input whose answer nobody knows yet.*

Figure 1 shows the two phases with houses. In the training phase, three houses whose prices are known go into a learning algorithm. In every one of them the price is exactly 150 dollars for each square foot of floor, so the algorithm settles on the model "price = 150 × size". In the prediction phase a new house of 1,600 square feet comes along with no price, and the same model predicts $150 \times 1600 = 240000$, that is, 240,000 dollars. Real data is never this tidy, but the shape is always the same: learn once from labelled examples, then predict as often as needed.

<Quiz id="q2" />

### Features: what the model gets to see {#features}

A model cannot look at a house. It sees only the measurements somebody chose to give it, laid out as a table with one row per example.

> [!DEFINITION] Feature and feature engineering
> A **feature** is a single measured quantity describing an input and handed to the model, such as the floor area of a house. In a table of training data each feature is a column. **Feature engineering** is the human work of deciding which columns to include, measuring them and preparing them for the model.

| House | Size (square feet) | Bedrooms | Neighbourhood | Year built | Sale price (label) |
|---|---|---|---|---|---|
| 1 | 1,200 | 2 | Riverside | 1985 | 210,000 |
| 2 | 2,000 | 3 | Hillview | 2010 | 330,000 |
| 3 | 1,600 | 3 | Riverside | 1998 | 260,000 |
| 4 | 2,400 | 4 | Old Town | 2018 | 410,000 |

In this small table the features are size, bedrooms, neighbourhood and year built, and the label is the sale price. A real training table would have thousands of rows. Somebody had to decide that these four columns matter. Size obviously does; the colour of the front door almost certainly does not, so it was left out. That choice has a consequence worth remembering: a model can only find patterns in the features it is given. If the table had no neighbourhood column, no amount of learning could discover that houses in Old Town sell for more.

## How a model learns {#learning}

A model's numbers have a name.

> [!DEFINITION] Parameters
> The **parameters** of a model are its internal numbers, the ones that training adjusts. Training searches for the parameter values that give the best predictions.

A helpful picture is a mixing desk covered in dials. Each dial is one parameter, and the position of every dial together decides what the model predicts for each input. A simple model may have a few dozen dials. The largest language models have hundreds of billions: GPT-3, a model published in 2020, has about 175 billion parameters, more than twenty times the number of people on Earth.

Before training, nobody knows where the dials should be, so they start at random positions. The first predictions are therefore no better than guesses. Training improves them by repeating one loop, over and over.

### The learning loop {#learning-loop}

Each turn of the loop takes one training example and goes through five steps.

1. **Predict.** Feed the example's input into the model and let it produce an answer with its current dial settings.
2. **Compare.** Put the prediction next to the label, the correct answer.
3. **Measure the error.** Work out a single number for how far off the prediction was.
4. **Adjust.** Turn the dials a little in the direction that makes the error smaller. Dials that did more to cause the mistake are turned more.
5. **Repeat** with the next example, millions of times.

> [!DEFINITION] Loss
> The **loss**, or error, is one number saying how far a prediction lands from the correct answer: 0 for a perfect prediction, larger for worse ones. Training is the search for parameter values that make the loss as small as possible.

Nobody tells the model which way to turn each dial. It works out the direction from the error alone. If the prediction came out too low, the dials that push the prediction up get turned up; if it came out too high, they get turned down.

![A loop of four boxes, clockwise: predict 100 times 2,000 equals 200,000; compare with the real price 300,000; measure the error, 100,000 too low; adjust the dial w from 100 to 110. The centre says repeat, millions of times.](figures/learning-loop.svg)
*Figure 2. One turn of the learning loop, using the numbers of the one-dial example below.*

### A model with one dial {#one-dial}

The smallest possible model has a single dial. Call it $w$, and let the model predict the price of a house by multiplying its size by $w$:

$$\text{price} = w \times \text{size}.$$

Start with the dial at $w = 100$, and take one training example: house A, with 2,000 square feet, sold for 300,000 dollars. The loop runs like this.

- **Predict:** $100 \times 2000 = 200000$.
- **Compare and measure:** the real price is 300,000, so the prediction is 100,000 too low.
- **Adjust:** the prediction was too low, so turn the dial up, by 10, to $w = 110$.
- **Predict again:** $110 \times 2000 = 220000$. The error has shrunk from 100,000 to 80,000.

Keep going, nudging the dial up by 10 each time, and the error falls by 20,000 per turn:

| Dial $w$ | Prediction | Error (too low by) |
|---|---|---|
| 100 | 200,000 | 100,000 |
| 110 | 220,000 | 80,000 |
| 120 | 240,000 | 60,000 |
| 130 | 260,000 | 40,000 |
| 140 | 280,000 | 20,000 |
| 150 | 300,000 | 0 |

At $w = 150$ the prediction is exactly right for this house and the dial stops. Each dial turn in a real model with millions of parameters is the same kind of arithmetic, done for many dials at once.

Tuning an old radio by hand feels much the same. You turn the knob to the right and the static gets quieter, so you keep turning. Then the static starts to come back, because you went past the station. You turn back a little and find the sweet spot. The knob is the parameter and the static is the error. A model can overshoot in the same way. If the dial is at 140 and it is nudged by 20 instead of 10, it lands on 160, which predicts $160 \times 2000 = 320000$, now 20,000 too high, and the next nudge has to turn it back down.

![A V-shaped graph of the miss for house A against the dial setting w from 100 to 200. Blue dots at w equals 100, 110, 120, 130, 140 and 150 step down to a miss of 0 at the sweet spot w equals 150; an orange dot at 160 sits on the rising side.](figures/error-dial.svg)
*Figure 3. The error for house A as the dial turns. The steps of 10 walk down to the sweet spot; a jump to 160 goes past it and climbs the other side.*

Real training data has many examples, and they pull the dial in different directions. Add house B, with 1,000 square feet, sold for 170,000 dollars. At $w = 150$ the model predicts 150,000 for it, which is 20,000 too low, so house B wants the dial higher while house A wants it to stay at 150. The best compromise for the two together is $w = 154$, where house A is predicted at 308,000, which is 8,000 too high, and house B at 154,000, which is 16,000 too low. No setting of a single dial fits both houses exactly. With thousands of houses and many dials the same thing happens on a large scale: training finds the settings that are least wrong overall, and almost no individual example ends up predicted perfectly.

> [!DEEPER] Going deeper
> **Nudges that shrink as the error shrinks.** Real training does not use a fixed nudge of 10. It turns each dial by an amount proportional to the error, so big mistakes cause big corrections and small mistakes small ones. For house A, try the rule "nudge = error ÷ 10,000". The first error of 100,000 gives a nudge of 10, so $w$ becomes 110. The next error is 80,000, giving a nudge of 8 and $w = 118$. Then the error is 64,000 and $w$ becomes 124.4, then 51,200 and $w$ becomes 129.52. Each error is 0.8 times the one before, so the dial creeps towards 150 without ever jumping past it; after 20 turns it is at 149.42. This rule, applied to every dial at once using the slope of the error, is called **gradient descent**, and later chapters build on it.
>
> **Where 154 comes from.** To combine the errors on several houses into one loss, training usually squares each error and adds the squares, so a miss of 20,000 counts four times as much as a miss of 10,000 and the sign does not matter. For houses A and B the sum of squared errors is smallest when
>
> $$w = \frac{2000 \times 300000 + 1000 \times 170000}{2000^2 + 1000^2} = 154.$$

<Quiz id="q3" />

### Learning without understanding {#not-understanding}

Turning the dials is the learning. It is not a figure of speech for something deeper going on inside: predict, measure the error, adjust, repeat, and nothing else. A spam filter trained this way does not know what spam is, why people send it or why you dislike it. A price model knows nothing about kitchens or schools or what a neighbourhood feels like. Each has found numbers that turn inputs into useful outputs, and that is all it has. Saying that a model "learns" is accurate as long as you remember that the word means exactly this and nothing more.

<Quiz id="q4" />

## Training and testing {#train-test}

Imagine a teacher who hands out the exam questions, with answers, a week before the exam, and then sets exactly those questions. A student who memorised the answer sheet and a student who understood the subject would both score full marks, and the exam could not tell them apart. Checking a model on the same examples it trained on has the same flaw. A model that merely remembered every training example would look perfect.

The cure is to keep some labelled examples hidden from training and use them only for checking.

1. Take the whole collection of labelled examples.
2. Shuffle it randomly and split it into two parts.
3. Train the model on the first part only.
4. Measure how well the model does on the second part, which it has never seen.

> [!DEFINITION] Training set and test set
> The **training set** is the part of the labelled data used to train the model. The **test set** is a separate part held back during training and used only to measure how well the model does on new data.

A common choice is to put about 80% of the examples in the training set and 20% in the test set. With 500 labelled houses, that means training on 400 and testing on the remaining 100. The shuffle matters: if the houses were listed by neighbourhood and the last 100 all came from Old Town, the test would measure something odd.

![A grid of 20 house cards in 4 rows of 5. After shuffling, 16 blue cards are marked train and 4 orange cards, scattered through the grid, are marked test.](figures/train-test-split.svg)
*Figure 4. An 80 to 20 split of 20 labelled houses. The test cards are chosen at random, so they are spread through the collection.*

If the model does well on the test set, it has learned a pattern that carries over to houses it never saw, which is exactly what the real world will ask of it. If it does well on the training set and badly on the test set, it has memorised. Splitting the data this way is one of the most important habits in machine learning, because the test score is the honest estimate of how the model will do once it is in use. The rule that comes with it is strict: no example from the test set may be used during training in any way, or the estimate stops being honest.

> [!DEEPER] Going deeper
> Building a model involves choices besides the dials: how many dials, how big the nudges, how long to train. If you try many choices and keep the one with the best test score, the test set has quietly become part of training, and its score is now too optimistic. The usual remedy is a third part of the data, often called a **validation set**, used for choosing among the options, with the test set kept back for one final check at the very end.

<Quiz id="q5" />

## Overfitting: memorising instead of learning {#overfitting}

A model can learn its training data too well.

> [!DEFINITION] Overfitting
> A model **overfits** when it fits its training data so closely that it also captures the noise: the random wobbles, quirks and odd cases that are particular to those examples. It scores very well on the training data and badly on new data.

Overfitting has two usual causes: training for too long, and a model with too many dials for the amount of data it has. A model with enough dials can store the training data almost directly. In effect it remembers that example number 4,237 had this answer and example number 8,912 had that one, including the outliers that were simply odd. Its training score looks nearly perfect, and on new data it does poorly, because new data has different wobbles.

Students know this failure well. A student who memorises the answers in the study guide scores perfectly when the exam repeats the guide, and is stuck the moment a question is reworded. The memorised answers were tied to the exact wording, and the ideas behind them never went in.

A small example with numbers makes this concrete. Eight students record how many hours they studied, from 1 to 8 hours, and their exam score out of 100. Scores rise with study time, with some random wobble from student to student. Seven more students, who studied 1.5, 2.5 and so on up to 7.5 hours, are kept aside as a test set. Three models are trained on the eight training students, and each is judged by its average miss: how many points, on average, its predicted score is away from the real one.

| Model | Average miss, training students | Average miss, test students |
|---|---|---|
| Flat line: always predict the average score | 10.4 | 8.6 |
| Straight line rising with hours | 3.0 | 3.1 |
| Wiggly curve through every training point | 0.0 | 7.5 |

The wiggly curve has as many dials as there are training students, so it can pass through all eight points exactly and its training miss is 0. Look at its test column, though. Between the training points it swings wildly to reach each one, and near the ends of the range it flies off: for a student who studied 1.5 hours it predicts a score of 40.4, and for 7.5 hours a score of 105.7, which is more than the maximum possible mark. Its average miss on new students is more than twice that of the straight line. A perfect training score is a warning sign, and only the test column reveals the problem.

![Three stacked panels with the same 8 filled training points and 7 hollow test points, score rising with hours of study. Too simple: a flat line. About right: a straight rising line close to all points. Too wiggly: a curve through every filled point that swings far from the hollow points near the ends.](figures/three-fits.svg)
*Figure 5. The same students fitted three ways. Filled dots trained the models; hollow dots were held back to test them.*

<Quiz id="q6" />

### Underfitting and the sweet spot {#sweet-spot}

The opposite failure is just as real. The flat line in the table ignores hours of study completely, so it misses badly on the training students and on the test students alike.

> [!DEFINITION] Underfitting
> A model **underfits** when it is too simple for the pattern the data really follows. Its predictions are poor for its own training examples and for new ones alike.

This is the student who barely studied: wrong on the questions from the guide and wrong on the new ones. The two failures have different signs. An underfit model is poor everywhere. An overfit model is excellent on its training data and much worse on the test set, and the gap between the two scores is the giveaway. The goal sits between them: a model complex enough to capture the real pattern, here the steady rise of score with study time, and simple enough that it cannot memorise the noise.

Machine-learning people describe the two failures with two words.

> [!DEFINITION] Bias and variance
> **Bias** is the error that comes from a model being too simple, so that it misses the real pattern; high bias means underfitting. **Variance** is the error that comes from a model being too sensitive to the particular training examples, so that a slightly different training set would give a very different model; high variance means overfitting.

Making a model more complex lowers its bias and raises its variance, and making it simpler does the reverse. This tension is called the **bias-variance trade-off**, and the test set is how you find out whether a model has landed in the sweet spot. The word "bias" here is a technical term about this kind of error. It has nothing to do with prejudice or unfairness; unfair models are a separate and serious problem that a later chapter of this series discusses. Some learning methods build a limit into training itself to avoid overfitting: the decision trees of [the next chapter](/more-ways-machines-learn), for example, can stop growing early before they start memorising.

<Quiz id="q7" />

## Exercise: which model would you ship? {#exercise}

A company trains three models to decide whether a photo shows a cat, and measures the share of photos each one gets right.

| Model | Correct on the training set | Correct on the test set |
|---|---|---|
| P | 61% | 59% |
| Q | 88% | 86% |
| R | 100% | 64% |

Diagnose each model as underfitting, a good fit or overfitting, and say which one the company should use.

> [!SOLUTION] Show solution
> 1. **Model P** is poor on both sets, and the two scores are close: 61% and 59%. It has not even captured the pattern in its training data, so it is underfitting. A more complex model, or more informative features, would help.
> 2. **Model Q** does well on the training set and almost as well on the test set: 88% and 86%. The small gap of 2 percentage points means it has learned a pattern that carries over to new photos. This is a good fit.
> 3. **Model R** is perfect on the training set and much worse on the test set: 100% against 64%, a gap of 36 percentage points. It has memorised its training photos, so it is overfitting. Its perfect training score is the warning sign.
> 4. The company should use model Q. Its test score of 86% is the best of the three, and the test score is the honest estimate of how a model will do on photos it has never seen. Model R's training score of 100% says nothing about that.

## Going further {#going-further}

Supervised learning needs a label on every example. The next chapter, [Unsupervised Learning, Reinforcement Learning and Decision Trees](/more-ways-machines-learn), looks at learning without labels, learning by trial and reward, and a model whose rules a person can read, together with better ways to score a model than a single percentage. For the same ideas with real data sets and programs, the machine-learning series starts with [What Is Machine Learning?](/what-is-machine-learning), whose section on [generalisation and the test set](/what-is-machine-learning#generalisation) continues where this chapter stops.
