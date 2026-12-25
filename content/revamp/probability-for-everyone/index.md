---
title: "Probability: Chance, Counting and Conditional Probability"
slug: "probability-for-everyone"
date: "2026-12-24"
updated: "2026-12-24"
description: "How computers handle questions that have no single right answer: probability as a number from 0 to 1, counting equally likely outcomes, estimating chances from data, and how new evidence changes a probability."
tags: [how-computers-work, probability, conditional-probability, bayes, beginners]
series: "how-computers-work"
series_order: 35
teaches: [hcw-probability, hcw-complement-rule, hcw-equally-likely-outcomes, hcw-independent-events, hcw-frequency-estimate, hcw-law-of-large-numbers, hcw-conditional-probability, hcw-bayesian-updating, hcw-base-rate-fallacy]
mentions: [spam-filter, floating-point, binary-combinations, machine-learning, medical-testing]
prerequisites: [how-a-modern-app-is-built]
merged_from: []
---

Type "running late, I'll be there in" into a phone and the keyboard offers a few words above the letters: perhaps "ten", "five" and "a". The phone has no idea where you are or how fast you walk. It offers those words because, in the enormous amount of text it has learned from, they are the words that most often follow that phrase. The keyboard is making a guess, and it is a good guess because it rests on counting.

Every machine in the earlier chapters of this series followed exact rules. This chapter is about machines that have to guess, and about the mathematics that makes their guesses sensible. That mathematics is probability, and you need nothing beyond fractions and multiplication to follow it.

## Machines that have to guess {#why-probability}

Think back to the circuits and programs of the earlier chapters. An [adder](/adders-circuits-that-add) given 6 and 7 always produces 13. A compiler given the same source code always produces the same machine code. A web server asked for the same page sends the same bytes. Machines like these are called deterministic: the input decides the output completely, and running them twice gives the same answer twice.

Many of the jobs we now give computers are different in kind, for example:

- deciding whether an email is spam;
- recognising the owner's face before opening the phone;
- choosing a song you will probably enjoy next;
- forecasting how heavy the traffic on a road will be in 30 minutes;
- flagging an X-ray that might show a broken bone, so that a doctor looks at it first.

None of these has a single answer that can be worked out from the input alone. An email that offers a prize might be a scam, or it might be a genuine newsletter with an odd subject line. A face that looks like the owner's might belong to the owner, or to a sibling who looks very similar. A quiet road at 5 o'clock might stay quiet, or an accident a mile away might fill it within minutes. The information the computer has does not settle the question.

The best a machine can do in such cases is to weigh how likely each possible answer is and then act on the likeliest one. To weigh likelihoods it needs a way to put a number on uncertainty. That number is a probability, and it connects the exact rule-following of the earlier chapters to the good guessing that the rest of this series is about. Probability is often described as the most important mathematical idea behind artificial intelligence, and every later chapter on machine learning uses it.

<Quiz id="q1" />

## A number between 0 and 1 {#what-is-probability}

Toss a coin and ask whether it will land heads. Most people say "fifty-fifty": heads and tails are equally likely. Probability writes that feeling as a number. The probability of heads is one half, written

$$P(\text{heads}) = 0.5.$$

The letter $P$ stands for "probability of", and the thing in brackets is the event we are asking about.

> [!DEFINITION] Probability
> The probability of an event $E$, written $P(E)$, is a number from 0 to 1 that measures how likely $E$ is. An impossible event has probability 0 and a certain event has probability 1. An event with probability 0.5 is as likely to happen as not, and the closer a value is to 1, the likelier the event.

When every outcome is equally likely, a probability is a fraction you can work out by counting. A fair die has six faces and only one of them shows a six, so

$$P(\text{six}) = \frac{1}{6} \approx 0.167.$$

A pack of playing cards has 52 cards, and 4 of them are aces. If you draw one card without looking,

$$P(\text{ace}) = \frac{4}{52} = \frac{1}{13} \approx 0.077.$$

Probabilities also describe things that are not games. A weather forecast that says "70% chance of rain" means $P(\text{rain}) = 0.7$. A percentage is a probability multiplied by 100, so 70% and 0.7 say the same thing. The sun rising tomorrow has a probability so close to 1 that we treat it as certain. A single coin toss landing both heads and tails has probability 0, since no toss can do both.

The six faces of the die share out all the possibility between them. They cannot happen together, one of them must happen, and each has probability $\frac{1}{6}$, so together they add up to $6 \times \frac{1}{6} = 1$. That is true of any complete list of outcomes that exclude each other: their probabilities always add up to 1, because something on the list is certain to happen. It gives a useful shortcut. Either it rains or it does not, so if $P(\text{rain}) = 0.7$, then the chance of no rain is $1 - 0.7 = 0.3$.

> [!DEFINITION] The complement rule
> The event "not $E$" happens exactly when $E$ does not. Its probability is
>
> $$P(\text{not } E) = 1 - P(E).$$

Figure 1 puts the examples of this section on a single scale from impossible to certain.

![A vertical scale from 0 at the bottom, labelled impossible, to 1 at the top, labelled certain, with marks at 0.25, 0.5 and 0.75. Markers on the right show heads and tails on one toss at 0, drawing an ace at 0.077, rolling a six at 0.167, a coin landing heads at 0.5, rain with a 70 percent forecast at 0.7 and the sun rising at almost exactly 1.](figures/scale.svg)

*Figure 1. Everyday events placed on the probability scale. Higher means more likely.*

The scale is a spectrum. It is tempting to think of chance as yes or no, so that an event either "will happen" or "won't", but a probability of 0.7 says something more useful: rain is more likely than not, and you might still stay dry. Computers use the whole range in the same way. A spam filter rarely announces simply "spam". It computes a score such as "92% likely to be spam" and then a separate rule turns that score into a decision, for example "move the email to the spam folder when the score is above 90%".

A probability inside a computer is an ordinary number such as 0.7, stored as a floating-point number (scientific notation in binary, met in [Sound, Negative Numbers and Overflow](/sound-negative-numbers-and-overflow)) and handled by the same arithmetic circuits that [add binary numbers](/adders-circuits-that-add). No special probability hardware is needed. What is new in this chapter is the way of thinking, and the machine underneath is the one you already know.

<Quiz id="q2" />

## Counting equally likely outcomes {#counting}

The die and the cards suggest a recipe. When all the outcomes are equally likely, count them:

$$P(\text{event}) = \frac{\text{number of outcomes where the event happens}}{\text{total number of outcomes}}.$$

The outcomes where the event happens are often called the favourable outcomes, even when the event is something unwelcome. For one coin there are 2 outcomes and 1 is heads, so $P(\text{heads}) = \frac{1}{2}$.

### Two coins {#two-coins}

Now toss two coins, a first and a second. It helps to list every possibility, keeping track of which coin did what. The first coin can land heads (H) or tails (T), and for each of those the second coin can land H or T. That gives four outcomes, HH, HT, TH and TT, and if both coins are fair they are equally likely. Figure 2 draws the list as a tree.

![A tree that starts on the left. Two branches lead to the first coin's results, H and T, each labelled one half. From each of these, two more branches lead to the second coin's results. The four leaves on the right read HH, HT, TH and TT, each with probability one quarter. The leaves HT and TH are highlighted as the two outcomes with exactly one head.](figures/two-coins.svg)

*Figure 2. Two coin tosses as a tree. Each path from left to right is one outcome, and the four paths are equally likely.*

Counting the leaves answers questions about the pair:

- Both heads: only HH, so $P = \frac{1}{4} = 0.25$.
- Exactly one head: HT and TH, so $P = \frac{2}{4} = 0.5$.
- Both tails: only TT, so $P = \frac{1}{4} = 0.25$.

The three answers add up to 1, as they must, because every outcome has either two, one or zero heads.

Notice that HT and TH are different outcomes. A common slip is to say that two coins give three outcomes ("two heads, one of each, two tails"), each with probability one third. Those three results are real, but they are not equally likely, because "one of each" can happen in two ways. Counting only works with a list of outcomes that really are equally likely, and the tree is the way to get such a list.

### Independent events {#independence}

The count of four relied on an assumption: the way the first coin lands does not affect the second coin. Whatever the first coin shows, the second still has its two equally likely results. Events like these are called independent.

> [!DEFINITION] Independent events
> Two events are independent when knowing the result of one tells you nothing about the other. For independent events the numbers of outcomes multiply, and so do the probabilities: $P(\text{A and B}) = P(\text{A}) \times P(\text{B})$.

For the two coins, $2 \times 2 = 4$ pairs of results, and

$$P(\text{HH}) = \frac{1}{2} \times \frac{1}{2} = \frac{1}{4},$$

which agrees with the tree.

Many pairs of events are not independent. Rain and clouds are the everyday example: a cloudy morning makes rain more likely, so knowing one tells you something about the other. For such pairs, multiplying the two probabilities gives a wrong answer. You will see by how much in the [conditional probability](#conditional) section, which is the tool for events that depend on each other.

### Many coins and many bits {#many-coins}

Each extra coin doubles the number of outcomes, because every earlier outcome can be followed by H or by T. This is the same doubling you met with bits in [Counting in Binary](/counting-in-binary): $n$ bits have $2^n$ patterns, and $n$ coins have $2^n$ outcomes. Only one of those outcomes is "all heads", so

$$P(\text{all } n \text{ coins heads}) = \frac{1}{2^n}.$$

| Coins $n$ | Outcomes $2^n$ | $P(\text{all heads})$ |
|---|---|---|
| 1 | 2 | 0.5 |
| 2 | 4 | 0.25 |
| 3 | 8 | 0.125 |
| 4 | 16 | 0.0625 |
| 10 | 1,024 | about 0.001 |

With ten coins there are 1,024 outcomes, so the chance that all ten land heads is less than 1 in 1,000.

Coins and bits are the same thing described in two ways. Write 1 for heads and 0 for tails, and a toss of $n$ coins is an $n$-bit number; every bit pattern is one outcome. The counting rules you learned for bits are rules of probability in disguise. The rapid growth matters for computers too. A decision that depends on many uncertain factors, each with a few possible values, has a number of combined possibilities that grows just as fast as the patterns of bits do, far too many to list one by one. That is one reason computers estimate probabilities from data instead of listing every case, which is the subject of the next section.

<Quiz id="q3" />

<Quiz id="q4" />

## When you cannot count: frequency {#frequency}

Counting equally likely outcomes works for coins, dice and cards. Most questions a computer faces are not like that. What is the probability that a visitor to a shopping website buys something? There is no list of equally likely outcomes to count: visitors are not coins. Even a real coin may be slightly bent, so we cannot be sure that heads and tails are equally likely.

The way out is to collect data and count what actually happens. If 30 of the last 1,000 visitors bought something, a sensible estimate of the probability of a purchase is $\frac{30}{1000} = 0.03$.

> [!DEFINITION] Frequency
> If an event happened $k$ times in $n$ trials, its frequency is $\dfrac{k}{n}$. A frequency estimates the event's probability.

How good is the estimate? A computer can answer that by playing with a coin whose true probability we know. The table shows one simulated fair coin, tossed again and again, with the frequency of heads recorded after 10 tosses, after 100, and so on.

| Tosses so far | Heads | Frequency of heads |
|---|---|---|
| 10 | 7 | 0.7 |
| 100 | 55 | 0.55 |
| 1,000 | 489 | 0.489 |
| 10,000 | 4,928 | 0.4928 |
| 100,000 | 49,964 | 0.4996 |

After 10 tosses the coin looks biased towards heads: 7 heads out of 10 is a frequency of 0.7. Someone who stopped there might decide the coin was unfair. As the tosses pile up, the frequency wanders less and less, and after 100,000 tosses it is within 0.001 of the true value 0.5. Figure 3 shows the same five measurements.

![Five horizontal gauges, one for each number of tosses: 10, 100, 1,000, 10,000 and 100,000. Each gauge runs from 0.4 to 0.75 with a dashed line at 0.5. The dot on the first gauge sits at 0.7, the next at 0.55, then 0.489, 0.4928 and 0.4996, getting closer to the dashed line each time.](figures/frequency.svg)

*Figure 3. The frequency of heads for one simulated fair coin. The more tosses, the closer the frequency sits to the true probability.*

> [!DEFINITION] The law of large numbers
> As the number of trials grows, the frequency of an event gets closer and closer to its true probability.

Small samples produce flukes; large samples rarely do. That is why an opinion poll asks a thousand or more people, because ten people might all happen to support the same side by luck. It is also why a casino can be confident of making money. Any single hand of cards can go either way, but over millions of hands the frequencies settle at their true probabilities, and the house's small edge in each game becomes a steady profit.

> [!DEEPER] Going deeper
> The law of large numbers can be made precise for a fair coin by counting outcomes, just as in the [many coins](#many-coins) section. Ask how often the frequency of heads lands between 0.45 and 0.55. With 10 tosses only one count of heads qualifies, exactly 5, and that happens with probability about 0.246. With 100 tosses any count from 45 to 55 qualifies, which happens with probability about 0.729. With 1,000 tosses the range is 450 to 550 heads, and the probability rises to about 0.999. The frequency can still be far from 0.5 in a long run, but such runs become so rare that in practice they do not happen. The spread of the frequency shrinks roughly in proportion to one over the square root of the number of tosses, so a hundred times more data makes estimates about ten times more precise.

A spam filter learns from frequencies in exactly this way. Nobody can write down in advance a rule that proves an email promising a jackpot is a scam, and the filter has no such rule. What it can do is count. Given a million emails that people have already marked as spam or not spam, it can answer questions such as these:

- Of the emails containing the phrase "You've won", what fraction were spam?
- Of the emails from addresses the user has replied to before, what fraction were spam?
- Of the emails with three or more exclamation marks, what fraction were spam?

Each answer is a frequency, and each frequency estimates a probability. In this sense a pattern in data is simply something that happens more often than chance alone would predict. Machine learning, from a spam filter to the language model behind a chatbot, works on this principle: measure frequencies in data, use them as estimates of probabilities, and make decisions from the estimates.

<Quiz id="q5" />

## Conditional probability {#conditional}

The chance of rain today is one thing. The chance of rain today, given that you have just looked out of the window and seen dark clouds, is another, and it is higher. The clouds are evidence, and evidence changes probabilities. Probability has a notation for "the chance of one thing, once we know another".

> [!DEFINITION] Conditional probability
> $P(A \mid B)$, read "the probability of $A$ given $B$", is the probability that $A$ happens when we already know that $B$ has happened. It is usually different from $P(A)$.

Some examples with numbers show how much the extra knowledge can matter:

- The chance of a traffic jam on a certain road at a random moment might be $P(\text{jam}) = 0.2$, but during rush hour it might be $P(\text{jam} \mid \text{rush hour}) = 0.7$.
- If 40% of the emails someone receives are spam, then $P(\text{spam}) = 0.4$. For emails that come from the person's own manager, $P(\text{spam} \mid \text{from manager})$ might be 0.001.
- If three quarters of the students in a class pass an exam, $P(\text{pass}) = 0.75$. Among students who studied for 20 hours, $P(\text{pass} \mid \text{studied 20 hours})$ might be 0.95.

### Counting in a smaller world {#smaller-world}

Conditional probability uses the same counting as before, applied to a smaller set of cases. Suppose you kept a weather diary for 100 days, writing down each day whether it was cloudy and whether it rained. Figure 4 shows the result as 100 squares, one per day.

![A grid of 100 squares in ten rows of ten, one square per day. Twenty squares are dark blue for cloudy days with rain, twenty are light grey-blue for cloudy days without rain, five are sky blue for rain from a clear sky, and fifty-five are white for clear dry days. A thick outline surrounds the forty cloudy squares, which fill the top four rows.](figures/diary.svg)

*Figure 4. A 100-day weather diary. Knowing that a day was cloudy shrinks the world to the outlined squares.*

Over the whole diary it rained on $20 + 5 = 25$ days, so

$$P(\text{rain}) = \frac{25}{100} = 0.25.$$

Now suppose you know that today is cloudy. The clear days are no longer possible, so throw them away and count only inside the outlined block of 40 cloudy days. It rained on 20 of them:

$$P(\text{rain} \mid \text{cloudy}) = \frac{20}{40} = 0.5.$$

Knowing about the clouds doubled the chance of rain. That is the whole idea of conditioning: the evidence shrinks the world you are counting in, and you ask what fraction of that smaller world also has the event you care about.

The diary also shows that rain and clouds are not independent. If they were, the chance of a cloudy rainy day would be $P(\text{rain}) \times P(\text{cloudy}) = 0.25 \times 0.4 = 0.1$, which would be 10 days out of 100. The diary has 20 such days. Multiplying the probabilities would have been wrong by a factor of two, which is the mistake the [independence](#independence) section warned about.

Watch which way round the question is. The fraction of cloudy days that were rainy is $\frac{20}{40} = 0.5$, but the fraction of rainy days that were cloudy is

$$P(\text{cloudy} \mid \text{rain}) = \frac{20}{25} = 0.8.$$

Both questions are about the same 20 days, but they count them inside different worlds: one inside the 40 cloudy days, the other inside the 25 rainy days. $P(A \mid B)$ and $P(B \mid A)$ are different numbers, and mixing them up is one of the most common mistakes in reasoning about chance. The section on [the base-rate trap](#base-rate) shows how serious that mistake can be.

<Quiz id="q6" />

## Updating a belief: how a spam filter thinks {#updating}

A spam filter uses conditional probability to change its mind as evidence arrives. Follow one email through a filter that has kept counts of the last 1,000 emails its user received.

**Before reading the email.** Of those 1,000 emails, 400 were spam. Before looking at the new email at all, the filter's best guess is

$$P(\text{spam}) = \frac{400}{1000} = 0.4.$$

This starting belief, taken from the overall frequency, is called the prior.

**The first piece of evidence.** The email contains the phrase "claim your prize". The filter's counts show that this phrase appeared in 120 of the 400 spam emails and in just 3 of the 600 genuine ones, so $120 + 3 = 123$ emails contained it. The phrase shrinks the world to those 123 emails, and 120 of them were spam:

$$P(\text{spam} \mid \text{phrase}) = \frac{120}{123} \approx 0.976.$$

One phrase moved the belief from 0.4 to almost 0.98.

**The second piece of evidence.** The email also comes from an address the user has written to many times. To ask about both clues at once, the filter needs more history, since few emails match both. Suppose that over the last 20,000 emails, 20 contained the phrase and also came from a known contact, and only 3 of those 20 were spam. The world shrinks again, to those 20 emails:

$$P(\text{spam} \mid \text{phrase and known contact}) = \frac{3}{20} = 0.15.$$

That is low enough for the email to reach the inbox. Most messages from a friend that mention a prize are genuine: a friend sharing a competition result, say. The few spam ones usually come from a friend's account that someone else has taken over.

| Evidence | Emails | Spam | P(spam) |
|---|---|---|---|
| None | 1,000 | 400 | 0.4 |
| The phrase | 123 | 120 | 0.976 |
| Phrase and contact | 20 | 3 | 0.15 |

> [!DEFINITION] Bayesian reasoning
> Start with a prior belief taken from overall frequencies. When a clue arrives, keep only the cases that share the clue, and take the fraction of the event among them as the new belief. Repeat as more evidence arrives.

The method is named after Thomas Bayes, an eighteenth-century English minister and mathematician who worked out the rule for turning a probability "of the evidence given the cause" into a probability "of the cause given the evidence".

You already reason this way. Suppose you hear a loud bang from the street. It was probably a car door or a dropped bin lid. If a moment later you smell burning, the likeliest explanation changes, and you might think of a fire. If you then hear a siren, an accident or a fire engine passing becomes likelier still. Each clue shifts your belief by an amount that depends on how strongly it points one way. Spam filters, programs that help doctors suggest a diagnosis, and recommendation systems that guess what you will watch next all reason this way, with counts in place of hunches.

> [!DEEPER] Going deeper
> The counts can be turned into a formula, known as Bayes' rule:
>
> $$P(A \mid B) = \frac{P(B \mid A) \times P(A)}{P(B)}.$$
>
> For the spam example, $A$ is "spam" and $B$ is "contains the phrase". The phrase appears in 120 of the 400 spam emails, so $P(B \mid A) = 0.3$. The prior is $P(A) = 0.4$, and 123 of all 1,000 emails contain the phrase, so $P(B) = 0.123$. Then
>
> $$P(A \mid B) = \frac{0.3 \times 0.4}{0.123} = \frac{0.12}{0.123} \approx 0.976,$$
>
> the same answer the counting gave. The formula is useful when you know the probabilities but not the counts behind them; with counts in hand, counting inside the smaller world is simpler.

<Quiz id="q7" />

## The base-rate trap {#base-rate}

Imagine a disease that 1 person in 1,000 has. A test for it catches 95% of the people who have the disease. It also gives a false alarm, a positive result for someone healthy, 5% of the time. You take the test and it comes back positive. How likely is it that you have the disease?

A common first answer is "about 95%". The real answer is about 2%. Counting shows why. Picture a town of 100,000 people who all take the test, and follow them through Figure 5.

![A tree of counts. The top box holds 100,000 people. It splits into 100 who have the disease and 99,900 who are healthy. The 100 sick people split into 95 positive tests and 5 negative tests. The 99,900 healthy people split into 4,995 positive tests, the false alarms, and 94,905 negative tests. The two positive boxes are highlighted, and a note at the bottom says that 95 of the 5,090 positives are sick.](figures/test-tree.svg)

*Figure 5. A town of 100,000 people takes the test. Most of the positive results come from the huge healthy group.*

1. **Who is sick.** One person in 1,000 means $100{,}000 \div 1{,}000 = 100$ people have the disease, and the other 99,900 are healthy.
2. **Positives among the sick.** The test catches 95% of the 100 sick people: 95 true positives.
3. **Positives among the healthy.** False alarms hit 5% of the 99,900 healthy people: $99{,}900 \times 0.05 = 4{,}995$ false positives.
4. **All the positives.** $95 + 4{,}995 = 5{,}090$ people get a positive result.
5. **Count inside the smaller world.** You are one of the 5,090. Of them, 95 are sick:

$$P(\text{disease} \mid \text{positive}) = \frac{95}{5090} \approx 0.019,$$

which is about 2%.

The test is good, and the disease is rare. Because the healthy group is a thousand times larger than the sick group, even a small false-alarm rate in that group produces far more positives than the whole sick group can. The 95 true positives are outnumbered by 4,995 false alarms. The positive result still matters: it raised your chance from 1 in 1,000 to about 2 in 100, nearly a twentyfold jump, which is why doctors follow a positive screening test with a second, more careful test.

> [!DEFINITION] Base rate
> The base rate of a condition is how common it is to begin with, before any evidence: the prior. Ignoring it when judging evidence is called the base-rate fallacy.

The two numbers in this story answer different questions. "The test catches 95% of sick people" is $P(\text{positive} \mid \text{disease}) = 0.95$. "A positive result means you are sick" is $P(\text{disease} \mid \text{positive})$, which is about 0.02. Answering the second question with the first number is the same mix-up as confusing cloudy-given-rain with rain-given-cloudy in the weather diary.

The trap appears well beyond medicine. "Most spam emails contain exclamation marks" may be true, and still most emails with exclamation marks may be genuine, simply because genuine emails are far more numerous and people use exclamation marks happily. Whenever you hear that a system is "95% accurate", it is worth asking two questions: accurate in which direction, and how rare is the thing it is looking for? The same two questions return when later chapters grade machines that learn.

<Quiz id="q8" />

## Exercise: a phrase that tells you nothing {#exercise}

Go back to the mailbox of 1,000 emails, 400 spam and 600 genuine. The filter looks at a new phrase, "limited offer", and finds it in 40 spam emails and in 60 genuine ones. What is $P(\text{spam} \mid \text{limited offer})$, and what does the answer say about the phrase?

> [!SOLUTION] Show solution
> 1. **Shrink the world.** The phrase appears in $40 + 60 = 100$ emails, so count inside those 100.
> 2. **Count the spam.** 40 of them are spam, so
>
> $$P(\text{spam} \mid \text{limited offer}) = \frac{40}{100} = 0.4.$$
>
> 3. **Compare with the prior.** The prior was $\frac{400}{1000} = 0.4$ as well. Seeing the phrase did not change the belief at all.
> 4. **Why.** The phrase is equally common in both groups: it appears in $\frac{40}{400} = 0.1$ of spam emails and in $\frac{60}{600} = 0.1$ of genuine ones. A clue that is equally frequent whatever the truth carries no evidence, so the phrase and spam are independent. Only clues that are more common in one group than the other can move a probability, and the bigger the difference, the bigger the move.

## Going further {#going-further}

The next chapter, [Distributions, Patterns and Markov Chains](/distributions-and-markov-chains), looks at the whole shape of uncertainty at once and at chains of events where each step depends on the one before, which is how the phone keyboard from the start of this chapter picks its words. For the same ideas at a programmer's depth, with random variables, expectations and Bayes' rule in code, see [Probability and Statistics for Machine Learning](/probability-and-statistics-for-ml), and for a working spam filter built on exactly the counting of this chapter, [Naive Bayes](/naive-bayes-have-you-been-spammed).
