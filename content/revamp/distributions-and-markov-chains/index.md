---
title: "Distributions, Patterns and Markov Chains"
slug: "distributions-and-markov-chains"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a computer describes what usually happens: distributions such as the bell curve, the expected value as a long-run average, and Markov chains, which model weather, words and other sequences one step at a time."
tags: [how-computers-work, probability, distributions, expected-value, markov-chains, random-numbers, beginners]
series: "how-computers-work"
series_order: 36
teaches: [hcw-distribution, hcw-normal-distribution, hcw-expected-value, hcw-skewed-distributions, hcw-sequences, hcw-markov-chain, hcw-transition-table, hcw-pseudo-random-numbers, hcw-seed, hcw-language-model, hcw-correlation-and-causation, hcw-data-patterns-predictions]
mentions: [law-of-large-numbers, standard-deviation, mersenne-twister, autocomplete, spam-filter, true-randomness]
prerequisites: [probability-for-everyone]
merged_from: []
---

Your bank sends you a text message: did you just spend 900 dollars on a laptop in another city? Nobody at the bank looked at the purchase. A computer compared it with the pattern of your everyday spending, a bus fare here and a few groceries there, and found that it did not fit.

The [previous chapter](/probability-for-everyone) put numbers on chance: a probability is a number from 0 to 1, it can be estimated by counting how often something happens, and it can be updated when new evidence arrives. This chapter builds two tools on top of that. A distribution describes all the values a quantity can take and how likely each one is. A Markov chain describes things that happen one after another, where the next step depends on the step just taken. With these two tools a computer can tell what is normal, what is surprising and what will probably come next.

## Distributions: how likely each value is {#distributions}

The bank's computer could use a fixed rule such as "warn the customer about any purchase over 500 dollars". The rule fails in both directions. For a student who spends 20 dollars at a time, a 400-dollar purchase in a strange city is alarming, and the rule lets it through. For a shop owner who buys stock every week, a 600-dollar purchase is an ordinary Tuesday, and the rule raises a false alarm. What the computer needs is a description of each customer's normal behaviour: which amounts, places and times are common, which are rare, and which have never happened.

Some quantities come in a short list of possible values. A die shows 1, 2, 3, 4, 5 or 6, and each face has a probability of $\frac{1}{6}$. Other quantities can take any value in a range. A person's height can be 162 cm, or 162.4 cm, or 162.43 cm, and between any two heights there is always another one. For such a quantity the chance of one exact value is not a useful question. The useful question is how likely values *near* a height are, for example between 160 and 165 cm.

So picture measuring 10,000 adult women and sorting them into bands 5 cm wide. Real measurements of adult women have the shape shown below; the counts come from a smooth model of heights centred on 163 cm, which keeps the numbers tidy.

| Height (cm) | Number of women |
|---|---|
| under 150 | 316 |
| 150 to 155 | 949 |
| 155 to 160 | 2,076 |
| 160 to 165 | 2,783 |
| 165 to 170 | 2,289 |
| 170 to 175 | 1,154 |
| 175 to 180 | 357 |
| 180 and over | 76 |

Only 316 of the 10,000 women are shorter than 150 cm, about 3 in every 100, and only 76 are 180 cm or taller. The busiest band, 160 to 165 cm, holds 2,783 women, and the three middle bands from 155 to 170 cm hold 7,148 of them, more than 7 in every 10. Drawn as bars, the counts rise to a peak in the middle and fall away on both sides.

![A bar chart of the heights of 10,000 women in eight bands from under 150 cm to 180 cm and over. The bars rise from 316 to a peak of 2,783 in the band from 160 to 165 cm and fall back to 76. A smooth bell-shaped curve runs over the tops of the bars, and a triangle under the axis marks the average of 163 cm.](figures/heights.svg)

*Figure 1. Heights of 10,000 women. Most are near the middle; very short and very tall women are rare but possible.*

> [!DEFINITION] Distribution
> A distribution describes every value a quantity can take and how likely each value, or each range of values, is. It is often drawn as a curve over the possible values: where the curve is tall, values are common, and where it runs low, in the *tails* at the edges, values are rare but still possible.

The smooth curve in Figure 1 has a famous shape. It is symmetric, with its peak at the average, and it falls away on both sides into thin tails, so values far from the average are rare.

> [!DEFINITION] Normal distribution (bell curve)
> A normal distribution, also called a Gaussian distribution or simply a bell curve, is a distribution that is symmetric around its average and clusters there: values near the average are the most common, and values become rarer the farther they lie from it.

Many quantities come out roughly bell-shaped: the scores of a large class on an exam, people's blood pressure, and the small errors of a measuring tool such as a kitchen scale that reads a little high one time and a little low the next. A bell curve tends to appear when a quantity is the sum of many small, independent pushes up and down.

> [!DEEPER] Going deeper
> A bell curve is fixed by two numbers. One is its centre, the average, 163 cm here. The other is its spread, the typical distance of a value from the average, which statisticians call the *standard deviation*; the model behind the table uses 7 cm. For every bell curve, about 68.3% of the values lie within one spread of the average (here from 156 to 170 cm) and about 95.4% lie within two spreads (from 149 to 177 cm). A value five spreads away from the average almost never happens, so a simple way to flag a surprise is to measure how many spreads a new value lies from the usual one.

The bank's system works in the same spirit. From months of your purchases it learns your distribution: which amounts are common for you, where you usually shop and at what times of day. A new purchase that lands in the tall middle of that distribution passes quietly. One that lands far out in a thin tail, a large amount in an unfamiliar city at three in the morning, earns the text message. Machines often learn the distribution itself, because it tells them what is normal, what is unusual and what to expect.

<Quiz id="q1" />

## Expected value: the long-run average {#expected-value}

A distribution holds a lot of information. Often one number that summarises it is enough, and the most common summary is the long-run average.

For a fair die, each of the six faces comes up with probability $\frac{1}{6}$, so the average of many rolls settles at

$$E = \frac{1+2+3+4+5+6}{6} = \frac{21}{6} = 3.5.$$

Nobody can roll a 3.5. The expected value does not have to be one of the possible outcomes; it describes the balance point of the whole distribution. What it promises is that the average of many rolls drifts towards it, a fact known as the *law of large numbers*. A computer rolled a pretend die 100,000 times and kept a running average:

| Rolls so far | Average of the rolls |
|---|---|
| 10 | 2.500 |
| 100 | 3.350 |
| 1,000 | 3.423 |
| 10,000 | 3.506 |
| 100,000 | 3.497 |

After 10 rolls the average was far off, because a few low rolls could drag it down. After 100,000 rolls it was within a few thousandths of 3.5.

> [!DEFINITION] Expected value
> The expected value of a quantity is its long-run average: the average you would get over a very large number of repeats. To compute it, multiply each possible value by its probability and add up the results.

The die is the special case where every value has the same chance. For unequal chances, the recipe weights each value by its probability. A food delivery from a certain restaurant takes 20 minutes half of the time, 30 minutes 3 times in 10, and 50 minutes 2 times in 10, when the driver hits traffic. The expected delivery time is

$$20 \times 0.5 + 30 \times 0.3 + 50 \times 0.2 = 10 + 9 + 10 = 29$$

minutes. Again, no single delivery takes 29 minutes; that is the average over many deliveries.

When a map app says a drive will take 25 minutes, it is giving an expected value over many similar drives at that time of day. The predictions of many computer models, a house price or the arrival time of a parcel, are averages of the same kind.

A single average also hides a great deal. A database query, as in the [databases chapter](/databases-tables-queries-and-indexes), can return the average age of a shop's customers in a fraction of a second. An average of 35 fits a shop where nearly everyone is about 35, and it fits equally well a shop whose customers are half 15-year-olds and half 55-year-olds. Those are very different shops. When a computer has to make decisions, it usually needs the whole distribution, and the average is only one number from it.

<Quiz id="q2" />

## Shapes that are not bells {#other-shapes}

A common mistake is to assume that every quantity is bell-shaped. Two everyday examples show other shapes.

Think of a bus stop where buses arrive at random moments, on average one every 6 minutes. Out of 1,000 waits at that stop, the chart below shows how many fall into each 2-minute band. The tallest bar is the first one: 283 waits end within 2 minutes. Each later band holds fewer waits than the one before, but the bars never quite reach zero, and 36 waits last 20 minutes or more.

![A bar chart of 1,000 waits at a bus stop in 2-minute bands. The first bar, waits of 0 to 2 minutes, is the tallest at 283. The bars shrink steadily to 14 for waits of 18 to 20 minutes, and a last bar shows 36 waits of 20 minutes or more. A dashed line marks the average wait of 6 minutes; 632 waits lie to its left and 368 to its right.](figures/waiting.svg)

*Figure 2. Waiting times are skewed: most waits are short, and a long tail of long waits stretches to the right.*

> [!DEFINITION] Skewed distribution
> A distribution is skewed when it is lopsided instead of symmetric. Waiting times are skewed to the right: the distribution is tall on the left, where short waits are common, and has a long tail on the right, where rare long waits sit.

The skew changes what the average means. The average wait is 6 minutes, yet 632 of the 1,000 waits are shorter than that and only 368 are longer. The few very long waits pull the average to the right of where most waits are. For a skewed distribution the average and the most common value are different numbers, which is one more reason to look at the whole shape.

Word frequencies are even more lopsided. Count every word in a large pile of English text, and a handful of words such as "the", "is", "a" and "of" turn up again and again. Behind them comes an enormous crowd of words that appear only rarely, and many thousands appear only once or twice. Drawn as a chart, word counts have a sharp peak for the few common words and then a very long, flat tail. Phone keyboards and search engines rely on this shape: a short list of common words covers a large share of everything people type.

<Quiz id="q3" />

## Sequences: when order matters {#sequences}

A distribution describes single values: one height, one wait, one purchase. A great deal of data comes instead as a sequence, where the order carries the meaning. The words of a sentence form a sequence, and so do the notes of a tune (C, E, G, E, C), the weather day after day, and the pages a shopper visits on a website: home, products, cart, checkout. Shuffle any of these and the meaning is lost.

In a sequence, what comes next depends on what just happened. After "The cat sat on the", the word "mat" is far likelier than the word "helicopter". After a shopper opens the cart page, the checkout page is a likely next step. After a rainy day, another rainy day is more likely than after a sunny one.

The simplest useful model of a sequence takes this one step further and assumes that the next item depends *only* on the current one. That model is called a Markov chain, and a two-state weather model shows how it works.

## A weather model with two states {#weather}

In this model each day is either sunny or rainy, and the weather tomorrow follows two rules:

- If today is sunny, tomorrow is sunny with probability 0.8 and rainy with probability 0.2.
- If today is rainy, tomorrow is sunny with probability 0.4 and rainy with probability 0.6.

Figure 3 draws the model as two circles, one for each kind of day, and an arrow for every possible move, labelled with its probability. The arrows that curl back into their own circle are the chances of staying the same.

![Two circles labelled Sunny and Rainy. An arrow curling back into Sunny is labelled 0.8, and an arrow curling back into Rainy is labelled 0.6. An arrow from Sunny to Rainy is labelled 0.2, and an arrow from Rainy to Sunny is labelled 0.4.](figures/weather.svg)

*Figure 3. The weather model as a picture. Each arrow is a move from today to tomorrow, with its probability.*

> [!DEFINITION] Markov chain
> A Markov chain is a list of *states* (here: sunny and rainy) together with, for each state, the probabilities of moving to each state at the next step. The next state depends only on the current state, and not on how the chain got there. Because of this, a Markov chain is said to have no memory beyond the present. The idea is named after the Russian mathematician Andrey Markov.

The lack of memory is the defining property. Suppose a week of sunshine ends with one rainy day, and a month of rain also ends with one rainy day. The model treats the two cases the same: tomorrow is sunny with probability 0.4 in both. Real weather has more memory than that, since a long dry spell or a slow-moving storm affects the next few days, so the model is a simplification. It is still useful, because today's weather is the strongest single clue to tomorrow's.

The rules fit in a small table. Each row is today's weather, each column is tomorrow's, and each entry is the probability of that move.

| Today | Sunny | Rainy | Total |
|---|---|---|---|
| Sunny | 0.8 | 0.2 | 1.0 |
| Rainy | 0.4 | 0.6 | 1.0 |

> [!DEFINITION] Transition table
> A transition table (also called a transition matrix) lists every probability of a Markov chain. The row is the current state, the column is the next state, and the entry is the probability of moving from one to the other. Each row adds up to exactly 1, because tomorrow has to be some kind of day.

The row totals are a quick check on any model: $0.8 + 0.2 = 1.0$ and $0.4 + 0.6 = 1.0$. A row that adds up to 0.9 or 1.1 means the model contains a mistake. The table says everything there is to know about the chain, so a computer that holds it can simulate the weather for as many days as it likes.

<Quiz id="q4" />

## Rolling the weather with a die {#rolling}

A Markov chain can be run by hand with a ten-sided die, which shows the numbers 1 to 10, each with probability 0.1. The rules become rules about the die:

- On a sunny day, a roll of 1 to 8 (8 faces of 10, probability 0.8) means tomorrow is sunny, and a roll of 9 or 10 means it is rainy.
- On a rainy day, a roll of 1 to 4 (probability 0.4) means tomorrow is sunny, and a roll of 5 to 10 means it stays rainy.

Start on a sunny Monday and roll once for each new day. Tuesday's roll of 9 is in the sunny day's 9 or 10, so Wednesday is rainy; Thursday's roll of 2 is in the rainy day's 1 to 4, so Friday is sunny.

| Day | Today | Roll | Next |
|---|---|---|---|
| Mon | Sunny | 4 | Sunny |
| Tue | Sunny | 9 | Rainy |
| Wed | Rainy | 6 | Rainy |
| Thu | Rainy | 2 | Sunny |
| Fri | Sunny | 7 | Sunny |
| Sat | Sunny | 10 | Rainy |

The week comes out sunny, sunny, rainy, rainy, sunny, sunny, rainy, with the sunny days and the rainy days in pairs. Both "stay the same" chances, 0.8 and 0.6, are above one half, so each kind of weather tends to repeat itself and the days come in streaks. The model has captured persistence, a real feature of weather, with nothing but two rows of numbers.

The chance of a whole stretch of weather comes from multiplying the chances of its steps. Each step's chance is a conditional probability, the chance of tomorrow's weather given today's, and multiplying them gives the chance of the whole stretch. If today is sunny, the chance that tomorrow is sunny *and* the day after is rainy is

$$0.8 \times 0.2 = 0.16.$$

> [!DEEPER] Going deeper
> **Two days ahead.** If today is sunny, rain can arrive in two days along two routes: sunny then rainy ($0.8 \times 0.2 = 0.16$) or rainy then rainy ($0.2 \times 0.6 = 0.12$). The routes cannot both happen, so their chances add: $0.16 + 0.12 = 0.28$.
>
> **The long run.** Over a very long stretch, the share of sunny days settles down. The number of switches from sunny to rainy must keep pace with the switches from rainy to sunny, so the sunny share $s$ and the rainy share $1 - s$ satisfy $0.2\,s = 0.4\,(1 - s)$. That gives $s = \frac{2}{3}$: two days in every three are sunny. A computer that ran the chain for 100,000 days found a sunny share of 0.666. The same run found that sunny streaks last 5.01 days on average and rainy streaks 2.51 days, close to the exact values $1 / 0.2 = 5$ and $1 / 0.4 = 2.5$. Each day of a streak has the same chance of being its last, the switching chance, so a smaller switching chance means a longer streak.

<Quiz id="q5" />

## Random numbers from a machine that cannot guess {#pseudo-random}

To simulate a thousand days of weather, a computer needs a thousand die rolls. But a computer cannot roll a die. Its circuits follow instructions exactly, and the same instructions on the same input always give the same result. What it uses instead is a *pseudo-random number generator*: a recipe that scrambles a number, hands out the result and then feeds that result back in to make the next number.

A toy recipe shows the idea: multiply by 21, add 7, and keep only the last two digits. Start from 42. Then $42 \times 21 + 7 = 889$, which gives 89. Next, $89 \times 21 + 7 = 1876$, which gives 76. Continuing the same way gives the list

**89, 76, 03, 70, 77, 24, 11, 38, ...**

The numbers jump around without any obvious pattern, yet every one of them was fixed the moment the recipe and the starting number were chosen.

> [!DEFINITION] Seed
> The seed is the number a pseudo-random generator starts from. The same seed always produces the same list of numbers; a different seed produces a different list. From seed 43 the toy recipe gives 10, 17, 64, 51, 78 instead.

This repeatability is a feature. A scientist can rerun a simulation and get exactly the same answer, and a game can replay a level. For a weather simulation, a playlist shuffle or a card game between friends, pseudo-random numbers are good enough. They are not good enough when someone must be unable to guess the numbers, as with the secret keys of the [encryption chapter](/encryption-https-and-passwords). Anyone who learns the recipe and the seed can produce the whole list. For secrets, computers gather genuine unpredictability from the physical world: tiny variations in the timing of your keystrokes, electrical noise in the circuits, and timing jitter inside the chip.

Figure 4 shows what a generator does for the weather model. The computer ran the chain for two 30-day months, once from seed 1 and once from seed 2.

![Two months of simulated weather, each drawn as two rows of 15 squares. Yellow squares marked S are sunny days and blue squares marked R are rainy days. The first month has 26 sunny and 4 rainy days, with rain only in short spells. The second month has 20 sunny and 10 rainy days, including a rainy spell of six days in a row.](figures/months.svg)

*Figure 4. The same weather model run twice from different seeds. The months differ day by day but share the same character.*

The two months differ day by day. The first has 26 sunny days and the second has 20, although the long-run share is 20 days in 30. Yet both have the same character: long sunny stretches broken by shorter spells of rain. Each run of a Markov chain is different, and every run reflects the same transition table.

> [!DEEPER] Going deeper
> The toy recipe can only ever produce the 100 numbers from 00 to 99, so it must eventually come back to a number it has produced before and repeat itself from there. From seed 42 it runs through all 100 numbers and returns to 42 after 100 steps. Its last digits also give it away: they run 9, 6, 3, 0, 7, 4, 1, 8, 5, 2, each one 7 more than the one before if only the last digit is kept. Real generators hide such patterns far better and keep a much larger number inside. The Mersenne Twister, which the Python programming language uses, repeats only after $2^{19937} - 1$ numbers. It is still a recipe, so it is still unsuitable for secrets: an observer who sees enough of its output can work out its inner number and predict the rest.

<Quiz id="q6" />

## A chain of words {#word-chain}

Language is a sequence too, so a Markov chain can model it. The states are words, and the transition table says which word tends to follow which. The table comes from counting. Take a small story for young children:

> [!EXAMPLE] A ten-sentence story
> The cat sat on the mat. The dog sat on the mat. The cat ran to the park. The dog sat on the cat. The cat sat on the rug. The dog ran to the cat. The cat ran to the park. The dog sat on the rug. The cat sat on the dog. The dog sat on the cat.

The story has 60 words, and "the" makes up 20 of them, a third of the whole text. Even this tiny story shows the peaked shape of word frequencies. Now count, for each word, which word comes right after it inside a sentence. The word "the" is followed by "cat" 8 times out of its 20, which gives a probability of $\frac{8}{20} = 0.4$. Counting every word the same way gives the whole table, where each pair is a word and the word that follows it, and "Chance" is the probability:

| Pair | Count | Chance |
|---|---|---|
| the, cat | 8 | 0.4 |
| the, dog | 6 | 0.3 |
| the, mat | 2 | 0.1 |
| the, rug | 2 | 0.1 |
| the, park | 2 | 0.1 |
| cat, sat | 3 | 0.6 |
| cat, ran | 2 | 0.4 |
| dog, sat | 4 | 0.8 |
| dog, ran | 1 | 0.2 |
| sat, on | 7 | 1.0 |
| ran, to | 3 | 1.0 |
| on, the | 7 | 1.0 |
| to, the | 3 | 1.0 |

The words "mat", "rug" and "park" are never followed by anything in the story, because they always end a sentence, so a sentence built from this table stops when it reaches one of them. (The words "cat" and "dog" also end some sentences. To keep the table small, their rows count only the times they are followed by a word, 5 times each, and the chain treats them as never ending a sentence.) As in the weather table, the probabilities in each row add up to 1.

![A graph of words. Arrows lead from "the" to "cat" (0.4) and "dog" (0.3), and to three end words "mat", "rug" and "park" (0.1 each). From "cat" arrows lead to "sat" (0.6) and "ran" (0.4); from "dog" to "sat" (0.8) and "ran" (0.2). "sat" leads to "on" and "ran" leads to "to", each with probability 1.0, and long arrows lead from "on" and "to" back to "the", also 1.0.](figures/words.svg)

*Figure 5. The story's words as a Markov chain. A sentence starts at "the" and ends at "mat", "rug" or "park".*

To write a new sentence, start at "the" and roll the ten-sided die whenever a word has more than one possible follower. For "the", rolls 1 to 4 give "cat", 5 to 7 give "dog", 8 gives "mat", 9 gives "rug" and 10 gives "park". For "cat", 1 to 6 give "sat" and 7 to 10 give "ran"; for "dog", 1 to 8 give "sat" and 9 or 10 give "ran". With the rolls 6, 3, 2, 9 and 10 the sentence grows like this: "the", roll 6 gives "dog", roll 3 gives "sat", then "on" and "the" follow for certain, roll 2 gives "cat", roll 9 gives "ran", then "to" and "the", and roll 10 gives "park":

**the dog sat on the cat ran to the park**

Every pair of neighbouring words in that sentence appears somewhere in the story, but the sentence itself does not, and it is not quite good English. A computer that ran the chain with a seed produced sentences such as "the dog sat on the dog sat on the mat", "the dog ran to the cat ran to the cat sat on the park" and simply "the park". The chain knows which word tends to follow which and nothing else: it has no idea of grammar or meaning. Better models look back at more than one word, which is where a later chapter on chatbots picks up the story.

> [!DEFINITION] Language model
> A language model is a program that assigns probabilities to sequences of words, so that it can say which next words are likely and how likely a whole sentence is.

The word chain is a small language model. It gives the sentence "the cat sat on the mat" the probability

$$0.4 \times 0.6 \times 1 \times 1 \times 0.1 = 0.024,$$

by multiplying the chances of its steps, just as for the weather. The suggestions above your phone keyboard come from a language model too. It is far more sophisticated and was built from vastly more text, but it answers the same question: given what has been typed so far, which words are likely next?

A transition table is also an ordinary table of data. Each row says "if the current word is X, the next word is Y with probability p", so the table can be stored as rows in a database exactly like the tables of the [databases chapter](/databases-tables-queries-and-indexes). Looking up the current word fetches its rows, and the probabilities in them decide the next word.

<Quiz id="q7" />

## Why simple models often work {#simple-models}

A model that remembers a single word seems far too crude to be useful. It cannot tell "I need to deposit money at the bank" from "we had a picnic on the river bank", because when it reaches "bank" it has forgotten everything that came before. Its guess for the next word is the same in both sentences.

Yet the first autocomplete on phones looked at only the last one or two words, and people used it every day. The reason is the amount of data. A simple model built from billions of words of text has counted an enormous number of patterns: "thank" is usually followed by "you", "happy" by "birthday", "see you" by "soon". The model is imperfect and makes odd suggestions, but it is right often enough to save typing.

The same holds in other places. A weather model that looks only at today gives useful short-term forecasts. A spam filter that merely counts which words appear in an email catches most spam. A shop that suggests "people who bought this also bought that" makes relevant suggestions from nothing but counts of what was bought together. In each case nobody wrote the rule "after *happy*, suggest *birthday*". The patterns came from counting data. That is the leap from machines that follow rules written by people to machines that learn from data.

Learning from counts has one built-in blind spot. In many towns, ice cream sales and drownings rise and fall together through the year. A model that counts would notice that a week of high ice cream sales tends to be a week with more drownings, and it could even use one to predict the other. Ice cream does not make anyone drown. Hot weather drives both: on hot days more people buy ice cream and more people go swimming. Banning ice cream would save nobody.

> [!DEFINITION] Correlation and causation
> Two quantities are *correlated* when they tend to rise and fall together. One *causes* the other when changing the first actually changes the second. Correlation is not causation: a pattern can predict well without saying anything about why it happens.

The learning machines of the coming chapters inherit this blindness. They find patterns that predict, and on their own they cannot tell a cause from a coincidence or a hidden common driver.

<Quiz id="q8" />

## From data to patterns to predictions {#data-to-predictions}

Every model in this chapter was made in the same three steps. First comes **data**: heights, waits, days of weather, a story. Counting how often things happen in the data turns it into **patterns**: probabilities, distributions and transition tables. Applying those patterns to something new gives **predictions**. The same pipeline runs underneath many of the systems you use every day.

- **Spam filter.** Data: emails that people marked as spam or not spam. Pattern: how often each word appears in spam and in normal mail. Prediction: is this new email spam?
- **Keyboard suggestions.** Data: large amounts of written text. Pattern: which word tends to follow which. Prediction: the next word as you type.
- **Weather forecast.** Data: years of daily weather records. Pattern: the chance of rain after a sunny day and after a rainy day. Prediction: will it rain tomorrow?
- **Card fraud.** Data: a customer's past card purchases. Pattern: the distribution of their amounts, places and times. Prediction: is this new purchase unusual?

Take the spam filter. Thousands of emails that people have already marked give the data. Counting shows that words such as "winner", "free" and "urgent" are far more common in spam than in ordinary mail; that is the pattern. When a new email arrives full of those words, the filter predicts spam and moves it out of your inbox. Each of the ideas from these two chapters has a job in the pipeline: probability measures the uncertainty, counting frequencies estimates it from data, conditional probability updates it on evidence such as the words in an email, and Markov chains handle data that comes in order.

## A weather diary to turn into a chain {#exercise}

A student wrote down the weather for 13 days in a row: sunny, sunny, sunny, sunny, rainy, rainy, sunny, sunny, sunny, rainy, rainy, sunny, sunny. Build the transition table for a Markov chain from this diary. Which kind of day is "stickier", that is, more likely to be followed by a day of the same kind?

> [!SOLUTION] Show solution
> 1. Look at each pair of neighbouring days. Thirteen days give 12 pairs: the first day with the second, the second with the third, and so on.
> 2. Eight pairs start with a sunny day. In 6 of them the next day is sunny and in 2 it is rainy, so after a sunny day the probabilities are $\frac{6}{8} = 0.75$ for sunny and $\frac{2}{8} = 0.25$ for rainy.
> 3. Four pairs start with a rainy day. In 2 of them the next day is sunny and in 2 it is rainy, so after a rainy day the probabilities are 0.50 and 0.50.
> 4. Check the rows: $0.75 + 0.25 = 1$ and $0.50 + 0.50 = 1$.
> 5. A sunny day is followed by another sunny day with probability 0.75, and a rainy day by another rainy day with probability 0.50, so sunny days are stickier. Thirteen days is a very small diary, so these numbers are rough; a longer diary would give more trustworthy counts.

## Going further {#going-further}

Later chapters go from these counted patterns to brain-inspired networks that recognise objects in pictures and generate text. The patterns in this chapter were counted by programs that people wrote for one purpose each. The next chapter, [How Machines Learn](/how-machines-learn), shows computers finding patterns on their own, learning from examples instead of following instructions. For the probability that machine learning uses in more depth, with variance, Bayes' theorem and likelihood, see [the probability and statistics machine learning uses](/probability-and-statistics-for-ml) in the machine-learning series.
