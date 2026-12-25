---
title: "More Ways Machines Learn: Clusters, Rewards, Decision Trees and Grading a Model"
slug: "more-ways-machines-learn"
date: "2026-12-24"
updated: "2026-12-24"
description: "How computers find groups in data that nobody has labelled, learn from rewards by trial and error, and decide with a tree of questions, and how accuracy, precision and recall show whether a model is any good."
tags: [how-computers-work, machine-learning, clustering, reinforcement-learning, decision-trees, precision-and-recall, beginners]
series: "how-computers-work"
series_order: 38
teaches: [hcw-unsupervised-learning, hcw-clustering, hcw-reinforcement-learning, hcw-agent-environment-reward, hcw-decision-tree, hcw-best-split, hcw-accuracy, hcw-accuracy-trap, hcw-precision-and-recall, hcw-confusion-matrix, hcw-threshold, hcw-classification-vs-regression, hcw-ml-in-everyday-life]
mentions: [customer-segmentation, agglomerative-clustering, k-means, exploration, game-playing-ai, explainability, gini-impurity, overfitting, face-recognition, recommendation-systems, fraud-detection]
prerequisites: [how-machines-learn]
merged_from: []
---

A music app sorts its listeners into groups that nobody asked for. A computer becomes a strong chess player by playing millions of games against itself. A bank's program turns down a loan and can list exactly which answers led to the refusal. All three are machine learning, and none of them learns quite like the spam filter of the [previous chapter](/how-machines-learn), which studied thousands of emails that people had already marked as spam or not spam.

Learning from examples that come with the right answers is called supervised learning. This chapter covers the two other main kinds: learning with no answers at all, and learning from rewards. It then opens up one kind of model, the decision tree, to show what a learned model looks like inside. The second half is about grading: how to tell whether a model is any good, and why the most obvious grade can be badly misleading.

## Learning without labels {#unsupervised}

Picture a bag of shells collected on a beach, tipped out onto a table. Nobody has told you what kinds of shells there are, or how many kinds. Still, after a few minutes of sorting the shells lie in piles: long spiral ones in one place, flat round ones in another, and a handful of tiny pink ones off to the side. You found the groups by noticing which shells look alike, and the categories came out of the shells themselves.

> [!DEFINITION] Unsupervised learning
> Learning from data that carries no labels. Nobody supplies right answers; the program looks for patterns, groups and structure in the data by itself.

> [!DEFINITION] Clustering
> The most common kind of unsupervised learning: putting similar items into groups, called clusters. The program gets no list of groups to start from, no count of how many to expect and no explanation of what any group stands for.

A shop keeps records of thousands of customers: what each one buys, how often they shop, how much they spend and how long they spend browsing in the shop's app. Nothing in the records says what kind of customer anyone is. A clustering program can still find groups such as these:

- **Group A** shops often, buys small items and uses a lot of coupons.
- **Group B** shops rarely but spends a lot each time, mostly on expensive brands.
- **Group C** opens the app all the time and hardly ever buys anything.

Figure 1 draws a made-up version of this with only two measurements per customer, so that it fits on a page. Each mark is one customer, and the three groups are easy to see as separate clouds.

![A scatter chart with visits per month across and dollars spent per month up the side. Blue dots for group A sit in the middle, red squares for group B sit at the top left, and green triangles for group C sit at the bottom right. Each group carries the name people gave it afterwards.](figures/customers.svg)

*Figure 1. Customers placed by how often they visit and how much they spend fall into three clouds. The program finds the clouds; people supply the names.*

The program reports only that the groups exist and which customer belongs to which one. It has no idea that group A could be called "coupon users" or group C "browsers". People look at each group, see what its members have in common, and give it a name and a meaning. Then the shop can act: send coupons to group A and early news of luxury items to group B.

Two measurements make a flat picture you can look at. Real customer records may hold hundreds of measurements per person, and nobody can draw or even imagine a picture with hundreds of directions. The computer does not need the picture. It measures how different two customers are across all their numbers at once, and the grouping works the same way. Finding patterns in data far too wide for a person to inspect is where clustering is most useful. It is the pattern-finding of the chapter on [distributions and patterns](/distributions-and-markov-chains), with the computer looking for the patterns by itself.

<Quiz id="q1" />

## Finding the piles, step by step {#clustering-steps}

There are many clustering methods. One of the simplest works the way the shells were sorted: keep putting together whatever is closest. Take a single measurement, the number of minutes a day that eight people spend in a shopping app:

$$2,\ 3,\ 6,\ 20,\ 22,\ 26,\ 45,\ 50$$

Start with every person as a pile of one. Then repeat one step: find the two piles that are closest together and join them. The table lists the joins in order, with each gap in minutes. The distance between two piles is the gap between their closest members, so the gap between the pile {2, 3} and the pile {6} is $6 - 3 = 3$ minutes.

| Step | Joined | Gap |
|---|---|---|
| 1 | {2} + {3} | 1 |
| 2 | {20} + {22} | 2 |
| 3 | {2, 3} + {6} | 3 |
| 4 | {20, 22} + {26} | 4 |
| 5 | {45} + {50} | 5 |

After five joins, the smallest gap left is the 14 minutes between 6 and 20, almost three times the largest gap joined so far. A jump like that means the next join would glue together two groups that are really separate, so the method stops. Three piles remain: light users at 2 to 6 minutes a day, regular users at 20 to 26, and heavy users at 45 and 50.

Nobody told the method that there were three groups. The number came out of the gaps in the data. With more measurements per person the steps stay the same; only the distance between two people is worked out from all their numbers together.

> [!DEEPER] Going deeper
> This method is called agglomerative clustering, from a word meaning "gathering into a ball". Another popular method, k-means, is told in advance how many clusters to make, say $k = 3$. It places that many centre points, puts every item with its nearest centre, moves each centre to the middle of its items, and repeats until nothing changes. Choosing the number well is part of the job, and people often try several and compare. For every method the units matter: if one measurement is in dollars and another in visits, a difference of 50 dollars swamps a difference of 5 visits, so the measurements are usually rescaled to similar ranges before any distances are taken.

## Learning from rewards {#reinforcement}

Think of the first time you played a new game on your phone without reading any instructions. You pressed things. Some moves earned points or took you further, and others cost you a life. Within a few minutes you were doing more of what worked and less of what did not. Nobody gave you a list of correct moves, and nobody sorted your moves into groups. The game told you, through its score, how you were doing.

> [!DEFINITION] Reinforcement learning
> Learning by acting. A program tries actions, receives a reward when things go well and a penalty when they go badly, and gradually prefers the actions that earn the most reward. It uses no labelled examples; it learns by trial and error, often over millions of tries.

> [!DEFINITION] Agent, environment and reward
> The **agent** is the learning program. The **environment** is the world it acts in: a game, a road, a warehouse. The **reward** is the number the environment sends back after an action to say how well it went; a penalty is a negative reward.

The three kinds of learning differ in the feedback they get. In supervised learning every example comes with its right answer, like a student working with an answer key. In unsupervised learning there are no answers at all. In reinforcement learning there are no answers either, but every action is graded afterwards by what it leads to. That makes reinforcement learning different from clustering as well, because the agent chases a reward and has no interest in finding groups.

The agent and the environment take turns, as Figure 2 shows. The agent acts. The environment changes and sends back two things, a reward and the new situation. The agent adjusts its internal settings so that the actions that earned rewards become more likely, and then it acts again.

![Two boxes, the agent on top and the environment below. An arrow labelled action goes down from the agent to the environment, and an arrow labelled reward and the new situation goes back up.](figures/loop.svg)

*Figure 2. The loop of reinforcement learning: act, receive a reward and a new situation, adjust, act again.*

The adjusting can be very simple. Picture a game character at a fork in a path. Going left leads to a coin worth 10 points, and going right leads to a coin worth 2. The agent does not know this. It keeps one dial for each move, a number saying how good that move seems, and both dials start at 0. After each try it turns the dial of the move it just made half way from its old setting toward the reward it received. The last column of the table shows both dials after each try. In try 3, for example, the left dial moves from 5 half way toward 10, which is 7.5.

| Try | Move, reward | Dials: left, right |
|---|---|---|
| 1 | right, 2 | 0, 1 |
| 2 | left, 10 | 5, 1 |
| 3 | left, 10 | 7.5, 1 |
| 4 | left, 10 | 8.75, 1 |
| 5 | right, 2 | 8.75, 1.5 |
| 6 | left, 10 | 9.375, 1.5 |

After the first try the agent knows only that going right paid something, so right looks better. One try of left changes its mind, and from then on it mostly goes left, with one more look at right in try 5 to check that nothing has changed. The left dial creeps toward 10 and the right dial toward 2. The dials have learned the value of each move from the rewards alone.

> [!DEEPER] Going deeper
> Trying the move that currently looks worse is called exploration, and taking the best-looking move is exploitation. An agent that never explores can get stuck: after try 1 above it would have gone right for ever. Real agents face thousands of different situations, each with its own dials, and the reward often arrives only at the end, when a game is won or lost. Sharing that one final reward out among all the moves that led to it is the hard part of reinforcement learning.

Reinforcement learning is how computers reached superhuman strength at chess, Go and many video games. The game is the environment and winning is the reward. The agent plays against itself millions of times, and no person ever labels a move as good or bad; the result of each game does that.

<Quiz id="q2" />

## Decision trees: a model you can read {#decision-trees}

So far a model has been something a computer builds from data. To see what one looks like inside, the decision tree is a good place to start. It works like the game Twenty Questions, where one player thinks of something and the others narrow it down with yes-or-no questions: is it alive? Is it bigger than a cat?

> [!DEFINITION] Decision tree
> A model that makes a prediction by asking questions one at a time. Each answer sends the item down a branch to the next question, until it reaches a **leaf**, an end point that holds the prediction.

Figure 3 shows a small tree for spam. The first question is whether the email comes from someone in your contacts; if it does, the tree says "not spam" straight away. If not, it asks whether the email contains the word "winner", and if so it says "spam". Otherwise it asks one last question: does the email have an unsubscribe link? A message from a stranger without "winner" but with an unsubscribe link is probably a newsletter you signed up for, so it is marked "not spam". Without the link, it is marked "spam".

![Three question boxes stacked down the left: from a known contact, contains the word winner, has an unsubscribe link. A green yes arrow from each points right to a leaf, which says not spam, then spam, then not spam again. A red no arrow from each points down to the next question, and from the last one to a final spam leaf.](figures/spam-tree.svg)

*Figure 3. A toy spam tree. Each yes leads right to a prediction; each no leads down to the next question.*

This tree is a toy, far too simple to protect a real inbox. A real spam detector asks many more questions, and subtler ones, but its shape is the same.

The great strength of a tree is that its reasoning can be read. To find out why an email was marked spam, follow its path: not from a contact, contains "winner". That matters whenever a decision has to be explained. A bank that turns down a loan application owes the applicant a reason, and a tree can give one, such as "income below the limit and two missed payments last year". The neural networks of the [next chapter](/neurons-layers-and-activation) often make better predictions, but their reasoning is spread over millions of numbers and is much harder to explain.

## How a tree picks its questions {#best-split}

Nobody writes the questions of a tree by hand. The training program picks them from the data, and it also decides their order:

1. List every question that could be asked of the training examples.
2. For each one, split the examples by their answers and see how pure the two groups are. A group is **pure** when all its examples, or nearly all, have the same label.
3. Ask the question with the purest split first.
4. Repeat the same search inside each branch, using only the examples that reached it.
5. Stop when the groups are pure enough, or earlier.

The table lists ten labelled training emails and the answers to two questions the program could ask about them: does the email contain the word "winner", and is it long, meaning more than 100 words? The Has column names each feature the email has, or "neither".

| Email | Has | Label |
|---|---|---|
| 1 | winner, long | spam |
| 2 | winner, long | spam |
| 3 | winner | spam |
| 4 | winner | spam |
| 5 | neither | spam |
| 6 | long | not spam |
| 7 | long | not spam |
| 8 | long | not spam |
| 9 | neither | not spam |
| 10 | neither | not spam |

Splitting on "winner" sends emails 1 to 4 to the yes side, and all 4 are spam, so that group is pure. The no side gets emails 5 to 10: 1 spam and 5 not spam, which is nearly pure. Splitting on length sends emails 1, 2, 6, 7 and 8 to the yes side, with 2 spam and 3 not spam, and emails 3, 4, 5, 9 and 10 to the no side, with 3 spam and 2 not spam. Both of those groups are thoroughly mixed.

One way to put a number on the difference is to count mistakes. Suppose each branch predicts whichever label most of its emails have.

| Branch | "Winner"? | Over 100 words? |
|---|---|---|
| Yes side | 4 spam, 0 not spam | 2 spam, 3 not spam |
| No side | 1 spam, 5 not spam | 3 spam, 2 not spam |
| Wrong | 1 | 4 |

The "winner" split gets only email 5 wrong. The length split gets 2 wrong on each side, 4 in all. With no question at all, a single guess would get 5 of the 10 wrong, because half the emails are spam, so the length question barely beats tossing a coin. The tree asks about "winner" first.

Then the search repeats inside the no branch, among emails 5 to 10. Asking about length there sends emails 6, 7 and 8, all not spam, one way, and emails 5, 9 and 10, with 1 spam and 2 not spam, the other. One more group is now pure.

Email 5 is still predicted wrongly, and no question in this table can separate it from emails 9 and 10. A program allowed to grow without limit would hunt for some detail that only email 5 has, such as the exact minute it was sent, and make a branch just for it. That is the memorising that the [previous chapter](/how-machines-learn) called overfitting: the tree would be perfect on its training emails and would have learned the quirks of single messages. Real tree programs therefore stop early, for example when a branch holds only a handful of examples.

> [!DEEPER] Going deeper
> Real tree programs measure purity with a smoother score than the mistake count. A popular one is the **Gini impurity**: if a fraction $p$ of a group is spam, the group scores $1 - p^2 - (1 - p)^2$. A pure group scores 0, and a half-and-half group scores 0.5, the worst possible with two labels. The ten emails start at 0.5. For the "winner" split, the yes branch scores 0 and the no branch, where $p = \frac{1}{6}$, scores
>
> $$1 - \left(\tfrac{1}{6}\right)^2 - \left(\tfrac{5}{6}\right)^2 \approx 0.278.$$
>
> Weighting each branch by its share of the emails gives $0.4 \times 0 + 0.6 \times 0.278 \approx 0.167$. The length split scores 0.48 on both sides, so its weighted score is 0.48, hardly below the starting 0.5. The program picks the split with the lowest weighted score, here the same question that the mistake count chose.

<Quiz id="q3" />

## Accuracy and its trap {#accuracy}

A trained model is tested on examples it has never seen, as the [previous chapter](/how-machines-learn) explained. The next question is how to turn that test into a grade.

> [!DEFINITION] Accuracy
> The share of a model's predictions that are correct:
>
> $$\text{accuracy} = \frac{\text{correct predictions}}{\text{all predictions}}$$

A filter that labels 1,000 test emails and gets 950 of them right has an accuracy of $\frac{950}{1000} = 95\%$. That sounds excellent, and it can still hide a useless model.

Suppose that in some mailbox 99% of the emails are genuine and only 1% are spam. A "model" that ignores the email and always answers "not spam" is right about every genuine email, so on 1,000 emails it gets 990 right: 99% accuracy. It has caught exactly 0 spam emails.

When one answer is much more common than the other, accuracy rewards a model for always giving the common answer. This is the [base-rate trap](/probability-for-everyone#base-rate) in a new setting. When something is rare, the few rare cases are swamped by the many common ones, and a single overall percentage hides how the model treats them.

<Quiz id="q4" />

## Precision and recall {#precision-recall}

Two better questions to ask of a spam filter are these. When it says "spam", how often is it right? And of all the spam that arrived, how much did it catch?

> [!DEFINITION] Precision and recall
> **Precision** is the share of the items a model flagged that really were positive (here, really spam). **Recall** is the share of the real positives that the model flagged.

The two pull against each other. A cautious filter that flags an email only when it is very sure is rarely wrong when it does flag, so its precision is high; but it lets plenty of spam through, so its recall is low. An eager filter that flags anything slightly suspicious catches nearly all the spam, which is high recall, but it also sends genuine emails to the spam folder, which is low precision.

Which of the two matters more depends on what each mistake costs.

- **Spam filters lean toward precision.** A genuine email lost in the spam folder, perhaps a job offer, does more harm than one more piece of junk in the inbox.
- **Cancer screening leans hard toward recall.** A missed cancer can cost a life, while a false alarm costs a second, more careful test.
- **Airport scanners are tuned for recall too.** They beep at belt buckles and keys all day, because missing a real weapon is unacceptable.

The rule of thumb: when missing a real case would be a disaster, tune the model for recall and accept the extra false alarms.

<Quiz id="q5" />

## The confusion matrix {#confusion-matrix}

Every prediction of a yes-or-no model lands in one of four boxes, depending on what the model said and what was true. For a spam filter:

- **True positive (TP):** it said spam, and the email was spam.
- **True negative (TN):** it said not spam, and the email was genuine.
- **False positive (FP):** it said spam, but the email was genuine. This is a false alarm.
- **False negative (FN):** it said not spam, but the email was spam. This is a missed threat.

> [!DEFINITION] Confusion matrix
> A table of the four counts TP, FP, FN and TN for a test set. Accuracy, precision and recall can all be worked out from it, and it shows which kind of mistake a model makes.

In terms of the four counts, precision and recall are

$$\text{precision} = \frac{TP}{TP + FP}$$

$$\text{recall} = \frac{TP}{TP + FN}$$

A filter is tested on 1,000 fresh emails: 60 spam and 940 genuine. It flags 45 of the spam emails ($TP = 45$) and misses 15 ($FN = 15$). Among the genuine emails it wrongly flags 5 ($FP = 5$) and correctly lets 935 through ($TN = 935$). As a check, $45 + 15 = 60$ spam emails, $5 + 935 = 940$ genuine ones, and 1,000 in all. Figure 4 lays the counts out as a grid.

![A two by two grid with rows really spam and really genuine and columns flagged as spam and let through. The cells hold the four counts of true positives, false negatives, false positives and true negatives, with notes on where precision and recall are read.](figures/confusion.svg)

*Figure 4. The confusion matrix of the test. Precision is read down the first column and recall along the first row.*

$$\text{precision} = \frac{45}{45 + 5} = \frac{45}{50} = 90\%$$

So 9 of every 10 spam flags are right.

$$\text{recall} = \frac{45}{45 + 15} = \frac{45}{60} = 75\%$$

So one spam email in every 4 still reaches the inbox, 15 in all.

$$\text{accuracy} = \frac{45 + 935}{1000} = 98\%$$

The accuracy looks wonderful, yet 15 junk emails got through and 5 genuine ones were hidden away. The confusion matrix shows what kind of mistakes the model makes, which a single accuracy figure cannot. The formulas matter less than their meaning: precision asks about the emails the filter flagged, recall about the emails that really were spam.

<Quiz id="q6" />

## The threshold dial {#threshold}

A filter does not really decide "spam" or "not spam" directly. Inside, it works out a probability, a number between 0 and 1 as in the chapter on [probability](/probability-for-everyone): perhaps 0.96 for an obvious scam, 0.48 for a borderline message and 0.03 for a note from a friend. The label appears only once someone picks a threshold.

> [!DEFINITION] Threshold
> The cutoff that a model compares its probability with. Items scored above the threshold are flagged; items below it are let through.

Figure 5 places ten emails by their spam scores; four of them are really spam. With the cutoff at 0.4, between the scores 0.34 and 0.48, the filter flags five emails: all four spam emails and one false alarm, the genuine email at 0.61. Recall is $\frac{4}{4} = 100\%$ and precision is $\frac{4}{5} = 80\%$. Move the cutoff up to 0.8, between 0.77 and 0.88, and only two emails are flagged, both of them spam. There are no false alarms, so precision is 100%, but two spam emails, scored 0.48 and 0.77, slip through and recall falls to $\frac{2}{4} = 50\%$.

![A vertical score line from 0 at the bottom to 1 at the top with ten emails on it, genuine ones as blue circles and spam ones as red squares, crossed by a dashed eager cutoff low down and a dashed cautious cutoff high up.](figures/threshold.svg)

*Figure 5. The same ten scores under two cutoffs. Everything above a cutoff is flagged as spam.*

Raising the threshold makes the filter more cautious: recall can only stay the same or fall, and precision usually rises. Lowering it makes the filter more eager: recall rises or stays the same, and precision usually falls. The model and its scores stay exactly the same. The cautious and the eager filters of the previous sections are one model with the dial in two places, and choosing where to put the dial is a decision about which mistakes are worse.

<Quiz id="q7" />

## Categories or numbers: classification and regression {#classification-regression}

Every model so far has answered with a category: spam or not spam, one cluster or another. Many useful questions want a number instead.

> [!DEFINITION] Classification and regression
> A **classification** model answers with a category, also called a class, from a fixed list. A **regression** model answers with a number that can take any value in a range.

| Classification | Regression |
|---|---|
| Spam or not spam | House price |
| Cat, dog or bird | Tomorrow's high |
| Fraud or genuine | Delivery time |

Apart from the kind of answer, the two work the same way: training data, a model, adjusting the model to make its errors small, and a test set it has never seen. Only the grading changes a little. A regression model is judged by how far its numbers are from the true ones, rather than by counting right and wrong answers; a price prediction that is 10,000 dollars off is better than one that is 100,000 dollars off.

A quick test helps. If the question starts with "what kind" or "which one", it is classification. If it starts with "how much", "how many" or "how long", it is regression.

Some problems can be framed either way. A property website could predict the exact price of a house, which is regression, or simply label each house "affordable" or "expensive", which is classification. The better framing is whichever answer is more useful to the people who will read it.

<Quiz id="q8" />

## Machine learning in everyday life {#ml-today}

Machine learning now sits inside much of what a phone does, and most of it is one of the tasks from this chapter.

- **Opening the phone with your face** is classification: is this the owner's face or not?
- **Predictive text** suggests the likely next word, using a model trained on billions of sentences.
- **Photo apps** group pictures by person, place or event with image classification.
- **Voice assistants** first detect the wake phrase, a classification, and then turn speech into text, which predicts a sequence of words.
- **Maps** predict how slow the traffic is on each road right now, a regression learned from data sent by millions of drivers' phones, and re-route you around jams.
- **Recommendations** in video and music apps compare your behaviour with that of millions of other users, and social feeds are ordered by how likely you are to engage with each post rather than by time.
- **Card fraud checks** judge every payment within milliseconds of the swipe: classification on an industrial scale.
- **Medical imaging** models flag signs of disease in X-rays and in MRI and CT scans, and some match or even beat experienced radiologists.
- **Spam filters** are supervised classifiers trained on millions of labelled emails.
- **Translation** models learn from millions of documents that exist in two languages.

The best machine learning is invisible in the way that electricity and the network are: people notice it mainly when it fails. Underneath, each of these models is software: code in a [programming language](/programming-languages-the-basics), [compiled to machine code](/from-source-code-to-machine-code) and run on chips built for heavy arithmetic. Its training data sits in [databases](/databases-tables-queries-and-indexes) on [storage drives](/ssds-file-systems-and-the-data-journey), the training happens on servers in large data centres, and the finished model reaches your phone over the [network](/how-networks-connect-computers). Every layer from the earlier chapters is at work at once.

## Exercise: grading a fraud detector {#exercise}

A bank tests a fraud detector on 2,000 card payments, 20 of which are fraud. The detector flags 30 payments, and 16 of the flagged payments really are fraud. Fill in the confusion matrix and work out the precision, recall and accuracy. Then compare the accuracy with that of a lazy detector that never flags anything. Which numbers would you show the bank's managers?

> [!SOLUTION] Show solution
> 1. **True positives.** Flagged and really fraud: $TP = 16$.
> 2. **False positives.** Flagged but genuine: $FP = 30 - 16 = 14$.
> 3. **False negatives.** Fraud that was not flagged: $FN = 20 - 16 = 4$.
> 4. **True negatives.** Everything else: $TN = 2000 - 16 - 14 - 4 = 1966$.
> 5. **Precision.** $\frac{16}{16 + 14} = \frac{16}{30} \approx 53.3\%$, so nearly half of the flags are false alarms.
> 6. **Recall.** $\frac{16}{16 + 4} = \frac{16}{20} = 80\%$, so the detector catches 4 of every 5 frauds.
> 7. **Accuracy.**
>
> $$\frac{16 + 1966}{2000} = \frac{1982}{2000} = 99.1\%$$
>
> 8. **The lazy detector.** Never flagging is right about all 1,980 genuine payments: $\frac{1980}{2000} = 99\%$ accuracy, with a recall of 0.
> 9. **What to report.** The two accuracies differ by only 0.1 percentage points, although one detector catches most of the fraud and the other catches none. Show the confusion matrix, or at least recall and precision: the detector stops 80% of fraud, and for every real fraud it flags it also stops nearly one honest customer's payment.

## Going further {#going-further}

The next chapter, [Artificial Neurons, Layers and Activation Functions](/neurons-layers-and-activation), builds the kind of model behind most of the systems in the list above. For the ideas of this chapter at a programmer's depth, [Evaluating Models](/model-evaluation-and-validation) works through the confusion matrix, thresholds and validation in code; [From Branches to Forests](/from-branches-to-forests-decision-trees-and-random-forests-in-python) grows real decision trees and whole forests of them; [Clustering](/unleashing-hidden-patterns-an-introduction-to-unsupervised-learning) covers k-means and its relatives; and [Reinforcement Learning I](/reinforcement-learning-bandits-and-mdps) turns the two dials at the fork into a full theory.
