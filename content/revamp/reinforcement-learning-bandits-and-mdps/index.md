---
title: "Reinforcement Learning I: Bandits, Markov Decision Processes and Planning"
slug: "reinforcement-learning-bandits-and-mdps"
date: "2026-12-14"
updated: "2026-12-14"
description: "An agent that learns from rewards must balance trying new actions against using the best one found so far. This chapter works through bandits with ε-greedy, UCB1 and Thompson sampling, then Markov decision processes, the Bellman equations, and value and policy iteration on a small grid world."
tags: [machine-learning, reinforcement-learning, multi-armed-bandit, ucb, thompson-sampling, mdp, bellman-equation, value-iteration, policy-iteration, numpy]
series: "Machine Learning with Python"
series_order: 32
teaches: [rl-agent-environment-reward, exploration-exploitation, multi-armed-bandit, epsilon-greedy, ucb1, thompson-sampling, regret, markov-decision-process, return-and-discount, policy-and-value-functions, bellman-expectation-equation, bellman-optimality-equation, value-iteration, policy-iteration, contraction-convergence]
mentions: [reinforcement-learning-idea, expectation-variance, bernoulli-binomial, bayes-theorem, sampling-and-the-law-of-large-numbers, memoization, optimal-substructure, model-free-learning, q-learning-off-policy, temporal-difference-learning, function-approximation]
prerequisites: [probability-and-statistics-for-ml, dynamic-programming]
merged_from: []
---

Every supervised model so far in this series learned from a table of examples with the right answers attached. [Reinforcement learning](/what-is-machine-learning#reinforcement) has no answers to copy. An agent acts, the world replies with a number called a reward, and from those numbers alone the agent must work out which actions are good. Two things make this hard. The agent's own choices decide which data it gets to see, so it has to try actions it is unsure about. And a reward can arrive long after the action that earned it.

This chapter starts with bandits, which isolate the problem of exploration. Markov decision processes then add states and consequences, and when their probabilities are known, the Bellman equations turn the search for the best behaviour into a computation that value iteration and policy iteration carry out. The next chapter, [Reinforcement Learning II](/reinforcement-learning-q-learning-and-policy-gradients), learns the same quantities from experience when the rules are unknown.

**Prerequisites:** expectations, Bernoulli variables and Bayes' rule from [probability and statistics for ML](/probability-and-statistics-for-ml), and the idea of building an answer from solved subproblems from [dynamic programming](/dynamic-programming).

## The agent and its environment {#loop}

Reinforcement learning describes a loop between two parties. The **agent** observes the current state $S_t$ of the **environment** and chooses an action $A_t$. The environment answers with a **reward** $R_{t+1}$, a single number, and a new state $S_{t+1}$. Then the loop repeats with $t$ one larger. A game-playing program, for example, sees the board, makes a move, and receives a reward of 1 for a win, −1 for a loss and 0 for every move before the end.

![Two boxes, agent on top and environment below. An arrow on the right labelled action goes from the agent to the environment. An arrow on the left labelled next state and reward goes from the environment back to the agent.](figures/loop.svg)

*Figure 1. The agent-environment loop. Each time step the agent acts, and the environment replies with a reward and the next state.*

The agent's goal is the total reward it collects over time. Three features separate this from supervised learning:

- The reward grades the action that was taken. It does not say which action would have been best.
- Consequences are delayed. A move in chess can decide a game forty moves later, so the agent must work out which earlier actions deserve credit for a late reward. This is the **credit assignment** problem.
- The data depends on the agent. An agent that never tries an action never learns what it is worth.

The rule the agent uses to choose actions is its **policy**. The chapter makes these words precise, starting with a world that has a single state.

## Bandits: one situation, many arms {#bandits}

A **multi-armed bandit** takes its name from a row of slot machines, once called one-armed bandits. There are $k$ arms. Pulling arm $a$ pays a random reward drawn from a distribution that belongs to that arm and does not change. In this chapter every arm is a Bernoulli arm: it pays 1 with probability $\mu_a$ and 0 otherwise. The agent does not know the $\mu_a$. It pulls one arm per step, sees only that arm's reward, and wants as much total reward as possible over $T$ pulls. Choosing which advert to show is a typical bandit problem.

With a single state, an action affects only the reward of the current pull. The **value** of an arm is its expected reward, $q_*(a) = \mathbb{E}[R \mid A = a] = \mu_a$, and the best arm has the largest value, $\mu^* = \max_a \mu_a$.

**Sample averages.** The natural estimate of $q_*(a)$ is the average of the rewards the arm has paid so far. After $n$ pulls of an arm with rewards $R_1, \dots, R_n$, the estimate is $Q_n = (R_1 + \dots + R_n)/n$. Storing every reward is unnecessary, because the new average follows from the old one:

$$
\begin{aligned}
Q_n &= \frac{1}{n}\Big(R_n + \sum_{i=1}^{n-1} R_i\Big)\\
&= \frac{1}{n}\big(R_n + (n-1)\,Q_{n-1}\big)\\
&= Q_{n-1} + \frac{1}{n}\big(R_n - Q_{n-1}\big).
\end{aligned}
$$

The new estimate is the old one moved a step of size $1/n$ towards the latest reward. This shape, new estimate equals old estimate plus step size times error, returns in every learning rule of reinforcement learning. For example, an arm that has paid 1, 0, 1 and 1 has $Q_4 = 0.75$. If its fifth pull pays 0, then $Q_5 = 0.75 + (0 - 0.75)/5 = 0.6$, which is indeed $3/5$. By the [law of large numbers](/probability-and-statistics-for-ml#sampling) $Q_n$ approaches $\mu_a$ as $n$ grows, but only for arms that keep being pulled.

**Greedy gets stuck.** The greedy rule always pulls the arm with the highest estimate. Take two arms that pay with probabilities 0.3 and 0.8, start both estimates at 0, and break ties at random. If the first pull picks the 0.3 arm and it pays 1, that arm's estimate becomes 1 while the other stays at 0. An average of 0s and 1s that includes a 1 stays above 0, so greedy keeps pulling the worse arm for ever. This happens with probability at least $0.5 \times 0.3 = 0.15$. Only the pulled arm's estimate improves, so greedy never collects the evidence that would correct its mistake.

This is the **exploration-exploitation dilemma**. Exploiting means pulling the arm that looks best now. Exploring means pulling another arm to learn more about it, which costs reward now and may pay off later. Each method below is a rule for how much to explore and where.

> [!DEEPER] Going deeper
> Two variations matter in practice. **Optimistic initial values** start every estimate high, say at 1 for Bernoulli arms; each arm then disappoints when tried, so greedy tries them all early, although the effect wears off and gives no lasting exploration. For a **nonstationary** bandit, whose means drift, a constant step size $\alpha$ replaces $1/n$: $Q \leftarrow Q + \alpha(R - Q)$. Unrolling this gives $Q_n = (1-\alpha)^n Q_0 + \sum_{i=1}^{n} \alpha (1-\alpha)^{n-i} R_i$, an exponentially weighted average that forgets old rewards at rate $1 - \alpha$.

<Quiz id="q1" />

## ε-greedy exploration {#epsilon-greedy}

The simplest fix explores at random a fixed fraction of the time. With probability $\varepsilon$ the **ε-greedy** rule pulls an arm chosen uniformly at random, and otherwise it pulls the arm with the highest estimate. A random pull can also land on the greedy arm, so with $k$ arms the greedy arm is chosen with probability

$$
1 - \varepsilon + \frac{\varepsilon}{k},
$$

which is 0.92 for $\varepsilon = 0.1$ and five arms, and each other arm is pulled with probability 0.02. In an endless run every arm is pulled endlessly often, so every estimate converges to its arm's mean and the greedy choice eventually becomes the best arm.

That guarantee says nothing about how long it takes. Exploration under ε-greedy is blind: it spends as many pulls on a clearly bad arm as on one that is nearly the best.

In the replay below, ε-greedy with $\varepsilon = 0.1$ plays five arms that pay with probabilities 0.68, 0.13, 0.46, 0.16 and 0.71, so arm 4 is the best. The first pull that pays comes from arm 0, which is nearly as good, and from then on arm 0 holds the highest estimate on all but a handful of pulls, so exploiting almost always picks it. After 500 pulls arm 0 has been pulled 455 times and arm 4 only 11 times. Arm 4's estimate, 0.64 from 11 pulls, still lies below arm 0's 0.66, so the agent has settled on the second-best arm and loses a little on every pull. Nooral runs in the browser and sends nothing anywhere.

<NooralReplay topic="rl-bandit" input="verify/nooral/bandit-eps.json" label="Replay these 500 pulls in Nooral" />

A common remedy lets $\varepsilon$ shrink over time, roughly in proportion to $1/t$, so that early exploration fixes the estimates and later pulls are mostly greedy.

<Quiz id="q2" />

## Regret {#regret}

Comparing methods needs a measure of what exploration and mistakes cost. The **gap** of arm $a$ is $\Delta_a = \mu^* - \mu_a$, the expected reward lost each time arm $a$ is pulled instead of the best arm. The **regret** after $T$ pulls adds up the gaps of the arms chosen:

$$
L_T = \sum_{t=1}^{T} \big(\mu^* - \mu_{A_t}\big) = \sum_{a} \Delta_a\, N_a(T),
$$

where $N_a(T)$ is the number of times arm $a$ was pulled. Using the means rather than the rewards actually received removes the luck of the coin flips. The second form states the whole task of a bandit method: pull arms with large gaps rarely.

In the replay, the gaps of arms 0 to 3 are 0.0342, 0.5795, 0.2455 and 0.5505, computed from the unrounded probabilities, and arm 4 has gap 0. So

$$
\begin{aligned}
L_{500} &= 455(0.0342) + 14(0.5795)\\
&\quad + 13(0.2455) + 7(0.5505) \approx 30.7.
\end{aligned}
$$

About half of it comes from arm 0, which costs little per pull but was pulled 455 times.

How regret grows with $T$ separates good methods from poor ones. A method that keeps making a fixed fraction of bad pulls has regret proportional to $T$. ε-greedy with a fixed $\varepsilon$ is such a method: each arm gets at least a share $\varepsilon/k$ of the pulls, so each pull costs at least $(\varepsilon/k)\sum_a \Delta_a$ in expectation. Greedy is another, since with positive probability it is stuck on a worse arm for ever. Lai and Robbins proved in 1985 that no method can do better than logarithmic growth: any method that does well on every bandit must pull each worse arm on the order of $\ln T$ times. The next two methods reach that rate.

## UCB1: optimism under uncertainty {#ucb}

Upper confidence bound methods favour an arm when it might be the best, either because its estimate is high or because it has been pulled so rarely that its true mean could still be high. Each arm is scored by an optimistic but plausible value of its mean, and the highest score is pulled. **UCB1**, analysed by Auer, Cesa-Bianchi and Fischer in 2002, pulls each arm once and then always pulls

$$
A = \arg\max_a \left( Q_a + \sqrt{\frac{2 \ln t}{N_a}} \right),
$$

where $t$ is the number of pulls so far and $N_a$ the number of pulls of arm $a$. The bonus shrinks like $1/\sqrt{N_a}$, so a well-measured arm gets little help. It grows slowly with $t$, like $\sqrt{\ln t}$, so an arm left alone for a long time is eventually tried again. Every arm is pulled endlessly often, but an arm with gap $\Delta_a$ only on the order of $\ln t/\Delta_a^2$ times.

**Where the bonus comes from.** Hoeffding's inequality bounds how far an average of $N$ independent rewards in $[0, 1]$ can fall below its mean: the chance that $\mu_a > Q_a + u$ is at most $e^{-2Nu^2}$. Choose $u$ so that this chance is $t^{-4}$, which shrinks quickly as play goes on:

$$
e^{-2 N_a u^2} = t^{-4} \iff u = \sqrt{\frac{2\ln t}{N_a}}.
$$

So $\mu_a$ lies below the score except with probability at most $t^{-4}$, and the score is an upper confidence bound on the arm's mean.

**A worked example.** After $t = 100$ pulls, arm A has been pulled 50 times with estimate 0.6, arm B 10 times with estimate 0.4, and arm C 40 times with estimate 0.5. Here $2 \ln 100 = 9.210$, so the bonuses are

$$
\begin{aligned}
\text{A: } \sqrt{9.210/50} &= 0.429,\\
\text{B: } \sqrt{9.210/10} &= 0.960,\\
\text{C: } \sqrt{9.210/40} &= 0.480,
\end{aligned}
$$

and the scores are 1.029, 1.360 and 0.980. UCB1 pulls arm B, the one with the lowest estimate, because 10 pulls leave its mean uncertain. If B keeps paying poorly, its count rises and its score soon falls below A's. Scores above 1 are expected, since with few pulls the bonus alone can exceed 1.

![Three stacked bars. Arm A, 50 pulls: estimate 0.600 plus bonus 0.429 gives 1.029. Arm B, 10 pulls: estimate 0.400 plus bonus 0.960 gives 1.360, the tallest. Arm C, 40 pulls: estimate 0.500 plus bonus 0.480 gives 0.980.](figures/ucb.svg)

*Figure 2. UCB1 scores after 100 pulls. The rarely pulled arm B wins on its bonus.*

Auer and his co-authors proved that UCB1's expected regret after $T$ pulls is at most a constant times $\sum_{a:\Delta_a>0} \ln T / \Delta_a$, plus a term that does not grow with $T$. A small gap makes the bound large, since telling two close arms apart takes many pulls.

> [!DEEPER] Going deeper
> The bound proved for UCB1 is $\sum_{a:\Delta_a>0} 8\ln T/\Delta_a + (1 + \pi^2/3)\sum_a \Delta_a$. The Lai and Robbins lower bound says that for any method that is good on every bandit, $\liminf_{T\to\infty} \mathbb{E}[N_a(T)]/\ln T \ge 1/\mathrm{KL}(\mu_a \,\|\, \mu^*)$ for each worse arm, where $\mathrm{KL}$ is the [Kullback-Leibler divergence](/probability-and-statistics-for-ml#entropy) between Bernoulli distributions with those means. UCB1's constant is larger than this optimum because Hoeffding's inequality ignores the variance of the rewards; KL-UCB replaces the bonus with a KL confidence bound and matches the lower bound.

<Quiz id="q3" />

## Thompson sampling {#thompson}

**Thompson sampling**, proposed by Thompson in 1933, is the Bayesian answer. It keeps a probability distribution over each arm's unknown mean. At every step it draws one plausible mean for each arm from these distributions and pulls the arm whose draw is highest. An arm is therefore pulled with exactly the probability that it is the best arm, given the evidence so far, which is called **probability matching**.

For Bernoulli arms the distributions are [Beta distributions](/probability-and-statistics-for-ml#map). Start each arm with a uniform prior on $\mu_a$, which is $\mathrm{Beta}(1, 1)$. After $s$ wins and $f$ losses the likelihood is $\mu^s(1-\mu)^f$, and [Bayes' rule](/probability-and-statistics-for-ml#bayes) multiplies it by the flat prior:

$$
p(\mu \mid s, f) \propto \mu^{s}(1-\mu)^{f},
$$

which is the density of $\mathrm{Beta}(1+s,\, 1+f)$. Updating is counting: a win adds 1 to the first parameter and a loss adds 1 to the second. The posterior mean is $(1+s)/(2+s+f)$, and the posterior narrows roughly like $1/\sqrt{n}$ as the pulls $n = s + f$ accumulate.

**A worked example.** Arm A has paid 3 times in 4 pulls, so its posterior is $\mathrm{Beta}(4, 2)$ with mean 0.667, a wide curve. Arm B has paid 30 times in 50 pulls, so its posterior is $\mathrm{Beta}(31, 21)$ with mean 0.596, a narrow one. Thompson sampling draws one value from each curve. Much of A's curve lies above B's, and the chance that A's draw is the larger one works out to 0.660. So A gets about two pulls in three, enough to find out whether its good start was luck. UCB1 at the same point, after 54 pulls in all, would pull A every time: A's score is $0.75 + 1.412 = 2.162$ against B's $0.6 + 0.399 = 0.999$. UCB1 is deterministic, while Thompson sampling spreads its pulls in proportion to its belief.

![Two density curves over the pay-out probability from 0 to 1. Arm A, 3 wins in 4 pulls, has a wide blue curve peaking at 0.75. Arm B, 30 wins in 50 pulls, has a tall narrow orange curve peaking near 0.6.](figures/beta.svg)

*Figure 3. The posteriors of two arms. Arm A's wide curve still allows a mean well above arm B's.*

Thompson sampling needs no tuning constant, and for Bernoulli arms its regret has been proved to reach the Lai-Robbins lower bound.

> [!DEEPER] Going deeper
> The 0.660 has a closed form. The cumulative distribution function of $\mathrm{Beta}(4, 2)$ is $F_A(x) = 5x^4 - 4x^5$, so with $\theta_B \sim \mathrm{Beta}(31, 21)$,
>
> $$
> P(\theta_A > \theta_B) = 1 - \mathbb{E}\big[5\theta_B^4 - 4\theta_B^5\big],
> $$
>
> and the moments of a Beta distribution are $\mathbb{E}[\theta^m] = \prod_{i=0}^{m-1} \frac{a+i}{a+b+i}$, which gives 0.660. For arms with Gaussian rewards the same recipe uses a Gaussian posterior for each mean.

<Quiz id="q4" />

## The three methods in code {#bandit-code}

The program plays greedy, ε-greedy with $\varepsilon = 0.1$, UCB1 and Thompson sampling on five arms with the replay's probabilities rounded to two decimals. Each method plays 5000 pulls, 100 times over with different random draws, and the program prints the average regret at three points. A tiny random number added to the estimates breaks ties at random.

```python title="bandit.py"
import numpy as np
P = np.array([0.68, 0.13, 0.46, 0.16, 0.71])   # chance that each arm pays 1
K, T, RUNS = len(P), 5000, 100
rng = np.random.default_rng(0)

def play(rule):
    n, s, gap = np.zeros(K), np.zeros(K), np.zeros(T)   # pulls, wins, regret per pull
    for t in range(T):                                   # t = pulls so far
        q = s / np.maximum(n, 1) + 1e-9 * rng.random(K)  # estimates; noise breaks ties
        if rule == "UCB1":
            a = t if t < K else np.argmax(q + np.sqrt(2 * np.log(t) / n))
        elif rule == "Thompson":
            a = np.argmax(rng.beta(1 + s, 1 + n - s))
        elif rule == "eps-greedy" and rng.random() < 0.1:
            a = rng.integers(K)                          # explore
        else:
            a = np.argmax(q)                             # exploit
        n[a] += 1
        s[a] += rng.random() < P[a]
        gap[t] = P.max() - P[a]
    return np.cumsum(gap)
print("regret after   100 pulls  1000 pulls  5000 pulls")
for rule in ["greedy", "eps-greedy", "UCB1", "Thompson"]:
    r = np.mean([play(rule) for _ in range(RUNS)], axis=0)
    print(f"{rule:12s}" + "".join(f"{r[m - 1]:12.1f}" for m in (100, 1000, 5000)))
```

```text output-of="bandit.py"
regret after   100 pulls  1000 pulls  5000 pulls
greedy              16.7       163.7       816.9
eps-greedy           9.5        43.7       180.6
UCB1                14.6        60.6       135.6
Thompson             8.7        24.9        51.3
```

Greedy's regret grows in proportion to the number of pulls, because in many runs it is stuck on a worse arm. ε-greedy grows in proportion too, more slowly. Its exploration alone costs $(\varepsilon/k)\sum_a \Delta_a = 0.02 \times 1.41 = 0.0282$ per pull, or 141 over 5000 pulls, most of its 180.6. UCB1 starts worse, because its bonus spends the early pulls on poor arms, but its regret grows ever more slowly, heading for the long-run $\ln T$ rate the theory guarantees (arm 0, nearly as good as arm 4, takes many pulls to tell apart), and it overtakes ε-greedy between 1000 and 5000 pulls. Thompson sampling has the lowest regret at every point.

Nooral's comparison runs the same four methods on 30 random ten-armed bandits for 500 pulls each. The average regrets there are 115.6 for greedy, 39.1 for ε-greedy, 78.9 for UCB1 and 30.0 for Thompson sampling, the same order as the program shows at that horizon.

<NooralReplay topic="rl-regret" input="verify/nooral/regret.json" label="Replay the regret comparison in Nooral" />

> [!NOORAL] Practice in Nooral
> - [Pulling arms: estimates and ε-greedy](nooral:lesson/re-bandit) builds the running mean and shows greedy getting stuck.
> - [Regret, UCB and Thompson sampling](nooral:lesson/re-regret) compares the three methods on the same bandits.
> - [Update a running mean](nooral:exercise/re-x-incremental) asks for one incremental update and checks it.
> - [UCB scores](nooral:exercise/re-x-ucb) asks for every arm's score and the arm UCB1 pulls.

## Markov decision processes {#mdp}

In a bandit an action has no consequences beyond its reward. In most problems an action also changes the situation, and a careless step now can cost a lot later. A **Markov decision process** (MDP) adds states to the bandit. It consists of

- a set of states $\mathcal{S}$ and a set of actions $\mathcal{A}$,
- transition probabilities $P(s' \mid s, a)$, the chance that action $a$ in state $s$ leads to state $s'$,
- a reward $r(s, a, s')$ for each transition,
- a discount factor $\gamma$ between 0 and 1, explained in the next section.

The word Markov names the assumption that the next state and reward depend only on the current state and action, and not on the path that led there:

$$
\begin{aligned}
&P(S_{t+1} = s' \mid S_t, A_t, S_{t-1}, A_{t-1}, \dots)\\
&\qquad = P(s' \mid S_t, A_t).
\end{aligned}
$$

The state must therefore carry everything about the past that matters for the future. A tic-tac-toe board is Markov; a chess board becomes Markov once it also records whose turn it is, the castling and en passant rights and the history the draw rules need. A single video-game frame that shows a ball but not its velocity is not, and the usual fix is to put the last few frames together into one state.

**The grid world.** The running example is a grid of 4 rows and 5 columns, with cells named (row, column) from (0, 0) at the top left. The agent starts at (0, 0). Walls fill (1, 1), (2, 1) and (3, 3); pits lie at (0, 4) and (1, 4); the goal is at (3, 4). The actions are north, east, south and west, and a move into a wall or off the edge leaves the agent where it is. Every move costs −0.04. Entering the goal pays +1 and entering a pit pays −1, and either ends the **episode**, one run from the start to a terminal cell. That leaves 14 states in which the agent acts.

![A grid of 4 rows and 5 columns with numbered rows and columns. The start is at row 0, column 0. Dark wall cells at (1, 1), (2, 1) and (3, 3). Pits marked −1 at (0, 4) and (1, 4). The goal, marked +1, at (3, 4).](figures/gridworld.svg)

*Figure 4. The grid world. Every move costs −0.04, so shorter routes to the goal are better.*

On firm ground, the version used for the worked numbers, every move goes where it is aimed, so each $P(s' \mid s, a)$ is 1 for one cell. On slippery ground a move goes the intended way with probability 0.8 and slides to either side with probability 0.1 each, so going east from a cell can also end one cell north or one cell south. Everything below holds for both.

## Returns and discounting {#returns}

The **return** $G_t$ is the total discounted reward from time $t$ on:

$$
\begin{aligned}
G_t &= R_{t+1} + \gamma R_{t+2} + \gamma^2 R_{t+3} + \dots\\
&= \sum_{k=0}^{\infty} \gamma^k R_{t+k+1},
\end{aligned}
$$

with all rewards after the end of an episode equal to 0. A reward $k$ steps ahead counts $\gamma^k$ times its face value. Taking out the first term gives the recursion that the rest of the chapter builds on:

$$
G_t = R_{t+1} + \gamma\, G_{t+1}.
$$

The shortest route from the start takes 7 moves, six that cost −0.04 and a last one into the goal. With $\gamma = 0.95$ its return is

$$
\begin{aligned}
G_0 &= -0.04\,(1 + \gamma + \dots + \gamma^5) + \gamma^6\\
&= -0.04 \cdot \frac{1-\gamma^6}{1-\gamma} + \gamma^6\\
&= -0.2119 + 0.7351 = 0.5232.
\end{aligned}
$$

An agent that keeps walking north from the start bumps into the top edge for ever and collects

$$
G_0 = -0.04 \sum_{k=0}^{\infty} \gamma^k = \frac{-0.04}{1-\gamma} = -0.8.
$$

Discounting keeps returns finite: with $\gamma < 1$ and every reward at most $R_{\max}$ in size, $|G_t| \le R_{\max}/(1-\gamma)$. It also expresses that a reward now is worth more than one later, and that the far future is uncertain. The discount also sets how far ahead the agent looks: the weights $\gamma^k$ fall to about a third after $1/(1-\gamma)$ steps, which is 20 steps for $\gamma = 0.95$, where $\gamma^{20} = 0.358$. With $\gamma = 0$ the agent cares only about the next reward; with $\gamma$ close to 1 it is patient, and the methods below need more iterations.

> [!DEEPER] Going deeper
> An episodic task may use $\gamma = 1$ if every policy is sure to end. Here the always-north policy never ends, and with $\gamma = 1$ its return would be $-\infty$, one practical reason to discount. Another subtlety is the **reward hypothesis**, the assumption that every goal can be written as a sum of rewards. Reward design is where many real systems go wrong: an agent maximises exactly what the rewards say, including loopholes. Problems in which the agent sees only part of the state are **partially observable** MDPs, which keep a probability distribution over the hidden state.

<Quiz id="q5" />

## Policies and value functions {#values}

A **policy** $\pi(a \mid s)$ gives the probability of taking action $a$ in state $s$; a deterministic policy picks one action $\pi(s)$ per state. Two functions measure how good a policy is. The **state-value function** is the expected return when starting in $s$ and following $\pi$:

$$
V^\pi(s) = \mathbb{E}_\pi\big[G_t \mid S_t = s\big].
$$

The **action-value function** takes action $a$ first and follows $\pi$ afterwards:

$$
Q^\pi(s, a) = \mathbb{E}_\pi\big[G_t \mid S_t = s,\, A_t = a\big].
$$

Terminal states have value 0. The two functions are linked in both directions:

$$
\begin{aligned}
V^\pi(s) &= \sum_a \pi(a \mid s)\, Q^\pi(s, a),\\
Q^\pi(s, a) &= \sum_{s'} P(s' \mid s, a)\\
&\qquad \times \big[r(s, a, s') + \gamma V^\pi(s')\big].
\end{aligned}
$$

Under the always-north policy, $V^\pi$ at the start is −0.8, as computed above. At (2, 4), north leads into a pit, so $V^\pi = -1$ there, but $Q^\pi$ of going south is $+1$, since that move enters the goal and ends the episode. When $Q^\pi(s, a)$ exceeds $V^\pi(s)$, action $a$ beats the policy's choice, and policy iteration is built on exactly this. Choosing $\arg\max_a Q(s, a)$ needs no knowledge of $P$, which is why the methods of [the next chapter](/reinforcement-learning-q-learning-and-policy-gradients#sarsa-q) learn $Q$.

## The Bellman expectation equation {#bellman-expectation}

The recursion $G_t = R_{t+1} + \gamma G_{t+1}$ turns into an equation for $V^\pi$. Take expectations given $S_t = s$, split over the action and the next state, and use the Markov property to replace the expected return from $s'$ by $V^\pi(s')$:

$$
\begin{aligned}
V^\pi(s) &= \mathbb{E}_\pi\big[R_{t+1} + \gamma G_{t+1} \mid S_t = s\big]\\
&= \sum_a \pi(a \mid s) \sum_{s'} P(s' \mid s, a)\\
&\qquad \times \big[r(s, a, s') + \gamma V^\pi(s')\big].
\end{aligned}
$$

In words, the value of a state is the expected immediate reward plus the discounted value of wherever the agent lands. There is one such equation per state, and each is linear in the unknown values. For a deterministic policy on firm ground the sums have one term, $V^\pi(s) = r + \gamma V^\pi(s')$. Always north at the start lands back at the start, so

$$
\begin{aligned}
V &= -0.04 + 0.95\,V,\\
0.05\,V &= -0.04,\\
V &= -0.8,
\end{aligned}
$$

the same value the geometric series gave.

**Matrix form.** Number the $n$ non-terminal states, let $r^\pi$ hold the expected immediate reward in each and let $P^\pi$ be the $n \times n$ matrix of transition probabilities between them under $\pi$. Then

$$
\begin{aligned}
v^\pi &= r^\pi + \gamma P^\pi v^\pi\\
\Rightarrow\quad v^\pi &= (I - \gamma P^\pi)^{-1} r^\pi.
\end{aligned}
$$

The inverse exists because every row of $\gamma P^\pi$ sums to at most $\gamma < 1$ (less where a transition ends the episode). A linear solver finds $v^\pi$ in $O(n^3)$ time. For large $n$, repeating $v \leftarrow r^\pi + \gamma P^\pi v$ from any start, which is called **iterative policy evaluation**, converges to the same answer for the reason given in [the convergence section](#contraction).

## The Bellman optimality equation {#bellman-optimality}

The best possible values are $V^*(s) = \max_\pi V^\pi(s)$ and $Q^*(s, a) = \max_\pi Q^\pi(s, a)$. A finite MDP always has a deterministic policy that is optimal in every state at once. An optimal agent in state $s$ takes the best action and then carries on optimally, which gives the **Bellman optimality equations**:

$$
\begin{aligned}
V^*(s) &= \max_a \sum_{s'} P(s' \mid s, a)\\
&\qquad \times \big[r + \gamma V^*(s')\big],\\
Q^*(s, a) &= \sum_{s'} P(s' \mid s, a)\\
&\qquad \times \big[r + \gamma \max_{a'} Q^*(s', a')\big].
\end{aligned}
$$

The max makes these equations nonlinear, so one linear solve no longer finds the answer, and the next two sections solve them by iteration. Once $V^*$ is known, acting greedily on it is optimal:

$$
\begin{aligned}
\pi^*(s) &= \arg\max_a \sum_{s'} P(s' \mid s, a)\\
&\qquad \times \big[r + \gamma V^*(s')\big].
\end{aligned}
$$

![The grid world with a value and an arrow in every open cell. Top row from the start: 0.523 east, 0.593 east, 0.666 east, 0.743 south. Second row: 0.457 north, wall, 0.743 east, 0.824 south. Third row: 0.523 south, wall, 0.824 east, 0.910 east, 1.000 south. Bottom row: 0.593 east, 0.666 east, 0.743 north, wall, goal. The route from the start along the top row and down the right side is highlighted.](figures/values.svg)

*Figure 5. The optimal values $V^*$ with $\gamma = 0.95$ and the greedy action in each cell. The highlighted route reaches the goal in 7 moves.*

**One backup by hand.** Using the values in Figure 5, the four actions at the start give

$$
\begin{aligned}
\text{north: } -0.04 + 0.95 \times 0.5232 &= 0.4570,\\
\text{east: } -0.04 + 0.95 \times 0.5928 &= 0.5232,\\
\text{south: } -0.04 + 0.95 \times 0.4570 &= 0.3942,\\
\text{west: } -0.04 + 0.95 \times 0.5232 &= 0.4570.
\end{aligned}
$$

North and west bump into the edge and leave the agent at the start. The largest, 0.5232, equals $V^*$ at the start, as the equation demands, and its action, east, is the optimal one. A one-step look-ahead on $V^*$ recovers the whole optimal policy.

<Quiz id="q6" />

## Value iteration {#value-iteration}

**Value iteration** turns the optimality equation into an update. Start from $V_0 = 0$ and sweep over all states, again and again:

$$
V_{k+1}(s) = \max_a \sum_{s'} P(s' \mid s, a)\, \big[r + \gamma V_k(s')\big].
$$

Each application of this update to one state is called a **Bellman backup**. After $k$ sweeps, $V_k(s)$ is the best expected return from $s$ over $k$ moves with nothing counted afterwards. Each sweep builds the $k$-move answers from the $(k-1)$-move answers of the neighbours, which is [dynamic programming](/dynamic-programming#two-properties) with the horizon as the subproblem size; Bellman introduced the method in the 1950s. The program runs it on the grid world and stops when no value changes by $10^{-6}$ or more.

```python title="value_iteration.py"
import numpy as np

GRID = ["S...X", ".#..X", ".#...", "...#G"]      # S start, # wall, X pit, G goal
H, W, GAMMA = len(GRID), len(GRID[0]), 0.95
MOVES = [(-1, 0), (0, 1), (1, 0), (0, -1)]       # north, east, south, west
cells = [(i, j) for i in range(H) for j in range(W) if GRID[i][j] in "S."]

def step(s, a):                                  # where action a leads, and its reward
    i, j = s[0] + MOVES[a][0], s[1] + MOVES[a][1]
    if not (0 <= i < H and 0 <= j < W) or GRID[i][j] == "#":
        i, j = s                                 # bumped into a wall or the edge
    return (i, j), {"G": 1.0, "X": -1.0}.get(GRID[i][j], -0.04)

V = np.zeros((H, W))                             # the goal and the pits stay at 0
for sweep in range(1, 1000):
    Q = {s: [r + GAMMA * V[s2] for s2, r in (step(s, a) for a in range(4))] for s in cells}
    new = V.copy()
    for s in cells:
        new[s] = max(Q[s])                       # the Bellman optimality backup
    change, V = np.abs(new - V).max(), new
    print(f"sweep {sweep}: V(start) = {V[0, 0]:7.4f}, largest change {change:.4f}")
    if change < 1e-6:
        break
for i in range(H):
    print("".join(GRID[i][j] if (i, j) not in Q else "^>v<"[np.argmax(Q[i, j])] for j in range(W)))
```

```text output-of="value_iteration.py"
sweep 1: V(start) = -0.0400, largest change 1.0000
sweep 2: V(start) = -0.0780, largest change 0.9500
sweep 3: V(start) = -0.1141, largest change 0.9025
sweep 4: V(start) = -0.1484, largest change 0.8574
sweep 5: V(start) = -0.1810, largest change 0.8145
sweep 6: V(start) = -0.2119, largest change 0.7738
sweep 7: V(start) =  0.5232, largest change 0.7351
sweep 8: V(start) =  0.5232, largest change 0.6983
sweep 9: V(start) =  0.5232, largest change 0.0000
>>>vX
^#>vX
v#>>v
>>^#G
```

For six sweeps the start's value only falls: within fewer than 7 moves the agent cannot reach the goal, so the best it can do is pay the step cost, discounted. At sweep 7 the goal comes within reach and $V(\text{start})$ jumps to 0.5232, the return of the shortest route. The largest change per sweep is 1, 0.95, 0.9025 and so on, each 0.95 times the one before, because each sweep carries news of the goal one cell further and discounts it once more. Sweep 8 reaches (1, 0), the cell farthest from the goal at 8 moves, and sweep 9 changes nothing, so the loop stops. Following the arrows from the start (east, east, east, south, south, east, south) reaches the goal in 7 moves. In (0, 2), (1, 0) and (1, 2) two actions lead to equally short routes, and `argmax` returns the first in the order north, east, south, west.

Nooral's value iteration on the same grid also stops after 9 sweeps, with 0.523 at the start and a 7-move route.

<NooralReplay topic="rl-value-iteration" input="verify/nooral/value-iteration.json" label="Replay value iteration in Nooral" />

A sweep examines every state, action and possible next state, which costs $O(|\mathcal{S}|^2|\mathcal{A}|)$ in general and only $O(|\mathcal{S}||\mathcal{A}|)$ here, where each action has a single outcome.

## Policy iteration {#policy-iteration}

**Policy iteration** works with whole policies. Starting from any policy, it alternates two steps until the policy stops changing.

1. **Evaluation**: compute $V^\pi$ exactly by solving the Bellman expectation equations.
2. **Improvement**: in every state switch to the greedy action $\pi'(s) = \arg\max_a Q^\pi(s, a)$, keeping the current action when it ties for best.

The **policy improvement theorem** explains why this works. If $Q^\pi(s, \pi'(s)) \ge V^\pi(s)$ in every state, then $V^{\pi'}(s) \ge V^\pi(s)$ in every state. Following $\pi'$ for one step and $\pi$ afterwards is at least as good as following $\pi$; applying the same argument at the second step, the third and so on shows that following $\pi'$ throughout is at least as good. The improvement is strict somewhere unless $\pi$ is already greedy with respect to its own values. In that case $V^\pi$ satisfies the Bellman optimality equation, so $\pi$ is optimal. A finite MDP has finitely many deterministic policies ($4^{14}$ here), and no policy can repeat while values keep rising, so policy iteration stops after finitely many rounds.

The program uses the same grid world and `step` function. It evaluates each policy by solving the linear system and starts from the policy "always north".

```python id="pi-core"
def evaluate(pi):                                # solve (I - GAMMA P) v = r exactly
    A, r = np.eye(len(cells)), np.zeros(len(cells))
    for s in cells:
        s2, r[index[s]] = step(s, pi[s])
        if s2 in index:                          # the goal and the pits are worth 0
            A[index[s], index[s2]] -= GAMMA
    v, V = np.linalg.solve(A, r), np.zeros((H, W))
    for s in cells:
        V[s] = v[index[s]]
    return V

pi = {s: 0 for s in cells}                       # start with "always north"
for rnd in range(1, 100):
    V, changed = evaluate(pi), 0
    for s in cells:                              # improve: act greedily on V
        q = [r + GAMMA * V[s2] for s2, r in (step(s, a) for a in range(4))]
        if q[pi[s]] < max(q) - 1e-9:             # keep the current action on a tie
            pi[s], changed = int(np.argmax(q)), changed + 1
    print(f"round {rnd}: V(start) = {V[0, 0]:7.4f}, {changed} cells changed")
    if changed == 0:
        break
```

<details><summary>Full program</summary>

```python title="policy_iteration.py"
import numpy as np

GRID = ["S...X", ".#..X", ".#...", "...#G"]      # S start, # wall, X pit, G goal
H, W, GAMMA = len(GRID), len(GRID[0]), 0.95
MOVES = [(-1, 0), (0, 1), (1, 0), (0, -1)]       # north, east, south, west
cells = [(i, j) for i in range(H) for j in range(W) if GRID[i][j] in "S."]
index = {s: k for k, s in enumerate(cells)}

def step(s, a):                                  # where action a leads, and its reward
    i, j = s[0] + MOVES[a][0], s[1] + MOVES[a][1]
    if not (0 <= i < H and 0 <= j < W) or GRID[i][j] == "#":
        i, j = s                                 # bumped into a wall or the edge
    return (i, j), {"G": 1.0, "X": -1.0}.get(GRID[i][j], -0.04)

def evaluate(pi):                                # solve (I - GAMMA P) v = r exactly
    A, r = np.eye(len(cells)), np.zeros(len(cells))
    for s in cells:
        s2, r[index[s]] = step(s, pi[s])
        if s2 in index:                          # the goal and the pits are worth 0
            A[index[s], index[s2]] -= GAMMA
    v, V = np.linalg.solve(A, r), np.zeros((H, W))
    for s in cells:
        V[s] = v[index[s]]
    return V

pi = {s: 0 for s in cells}                       # start with "always north"
for rnd in range(1, 100):
    V, changed = evaluate(pi), 0
    for s in cells:                              # improve: act greedily on V
        q = [r + GAMMA * V[s2] for s2, r in (step(s, a) for a in range(4))]
        if q[pi[s]] < max(q) - 1e-9:             # keep the current action on a tie
            pi[s], changed = int(np.argmax(q)), changed + 1
    print(f"round {rnd}: V(start) = {V[0, 0]:7.4f}, {changed} cells changed")
    if changed == 0:
        break
```

</details>

```text output-of="policy_iteration.py"
round 1: V(start) = -0.8000, 1 cells changed
round 2: V(start) = -0.8000, 1 cells changed
round 3: V(start) = -0.8000, 2 cells changed
round 4: V(start) = -0.8000, 3 cells changed
round 5: V(start) = -0.8000, 2 cells changed
round 6: V(start) = -0.8000, 2 cells changed
round 7: V(start) = -0.8000, 2 cells changed
round 8: V(start) =  0.5232, 0 cells changed
```

Under "always north" almost every cell ends up bumping into a wall or the top edge for ever, which is worth −0.8, and moving to another such cell is worth $-0.04 + 0.95 \times (-0.8) = -0.8$ as well. So in the first round only one cell has a strictly better action: (2, 4), whose north leads into a pit and whose south reaches the goal. Every later round extends the region that knows a route to the goal by one to three cells, working backwards, and in round 8 no cell changes and the start has 0.5232, the value that value iteration found. Keeping the current action on a tie matters here: switching between equally good actions could make the loop run for ever.

Nooral evaluates each policy by sweeps that stop at a small tolerance, so tiny differences decide its ties and it switches other cells in each round, but it also needs 8 rounds and reaches 0.5232.

<NooralReplay topic="rl-policy-iteration" input="verify/nooral/policy-iteration.json" label="Replay policy iteration in Nooral" />

**Value iteration or policy iteration?** Policy iteration needs few rounds, but each round solves a linear system in $O(n^3)$ time. Value iteration makes many cheap sweeps. Value iteration is policy iteration with the evaluation cut down to a single sweep, and modified policy iteration sits between them. All of them are **planning** methods: they need $P$ and $r$. Improving values and policy in turn, at any granularity, is called generalised policy iteration, and the learning methods of the next chapter follow the same pattern.

> [!DEEPER] Going deeper
> Policy iteration often needs only a handful of rounds even for large problems, and for a fixed discount the number of rounds is bounded by a polynomial in the numbers of states and actions. The Bellman optimality equation can also be solved as a linear program: minimise $\sum_s V(s)$ subject to $V(s) \ge \sum_{s'} P(s' \mid s, a)[r + \gamma V(s')]$ for every state and action. The smallest $V$ that satisfies every constraint is $V^*$.

<Quiz id="q7" />

## Why value iteration converges {#contraction}

Write one sweep as an operator $T$ that maps a value vector to a new one, $(TV)(s) = \max_a \sum_{s'} P(s' \mid s, a)[r + \gamma V(s')]$. The Bellman optimality equation says $TV^* = V^*$, so $V^*$ is a fixed point of $T$. Distances are measured with the max-norm $\|U - V\|_\infty = \max_s |U(s) - V(s)|$, the largest difference over all states.

> [!THEOREM] The Bellman operator is a γ-contraction
> For any two value vectors $U$ and $V$, $\|TU - TV\|_\infty \le \gamma\, \|U - V\|_\infty$.

> [!PROOF]
> For any two functions $f$ and $g$ of the action, $|\max_a f(a) - \max_a g(a)| \le \max_a |f(a) - g(a)|$. The rewards are the same in $TU$ and $TV$ and cancel, so for every state $s$
>
> $$
> \begin{aligned}
> &|(TU)(s) - (TV)(s)|\\
> &\quad \le \gamma \max_a \sum_{s'} P(s' \mid s, a)\\
> &\qquad\qquad \times |U(s') - V(s')|\\
> &\quad \le \gamma\,\|U - V\|_\infty,
> \end{aligned}
> $$
>
> because the probabilities sum to at most 1. Taking the maximum over $s$ gives the claim.

By the Banach fixed-point theorem, a contraction has exactly one fixed point, so $V^*$ is unique, and the iterates approach it geometrically from any start:

$$
\|V_k - V^*\|_\infty \le \gamma^k\, \|V_0 - V^*\|_\infty.
$$

The same theorem justifies the stopping rule. If one sweep changes no value by more than $\delta$, then $\|V_{k+1} - V^*\|_\infty \le \gamma\delta/(1-\gamma)$; with $\gamma = 0.95$ and $\delta = 10^{-6}$ that is $1.9 \times 10^{-5}$. In the worst case, rewards between −1 and 1 give $\|V^*\|_\infty \le 1/(1-\gamma) = 20$, so starting from $V_0 = 0$ the error is at most $20 \times 0.95^k$, and it falls below 0.001 once $k \ge 194$. The grid world needed only 9 sweeps because its moves are certain and its routes short. The same proof without the max shows that the Bellman expectation operator is also a γ-contraction, so iterative policy evaluation converges too.

<Quiz id="q8" />

## A last exercise: slippery ground {#slippery}

Suppose the ground becomes slippery: each move goes the intended way with probability 0.8 and slides to either side with probability 0.1 each. Change `step` in the value iteration program to return the three outcomes with their probabilities and average over them in the backup. Before running it, predict which way the agent should move in cell (0, 3), whose firm-ground action is south, right next to the pit at (0, 4).

> [!SOLUTION] Show solution
>
> 1. Value iteration now needs 33 sweeps instead of 9. A slide can undo a move, so the news of the goal no longer arrives in a fixed number of steps, and the values approach $V^*$ geometrically as the contraction bound describes.
> 2. The value of the start falls from 0.5232 to 0.3325, since slides waste moves and sometimes drop the agent into a pit.
> 3. At (0, 3) the four action values are
>
>    $$
>    \begin{aligned}
>    \text{north: } &0.236, & \text{east: } &-0.716,\\
>    \text{south: } &0.324, & \text{west: } &0.428.
>    \end{aligned}
>    $$
>
>    South now risks a slide east into the pit with probability 0.1. West is best: aimed west, the agent either reaches (0, 2) or slides north (a bump that leaves it in place) or south to (1, 3), and none of these outcomes is a pit.
> 4. From the start the optimal route now turns south at (0, 2) and passes through (1, 2) and (2, 2), two columns away from the pits. On firm ground both routes are equally short; on slippery ground the safer one wins.

All of this assumed that $P$ and $r$ are known. When they are not, the agent has to learn values from the transitions it experiences, which is where the [next chapter](/reinforcement-learning-q-learning-and-policy-gradients#model-free) begins with Monte Carlo methods, temporal differences and Q-learning.

> [!NOORAL] Practice in Nooral
> - [A Markov decision process](nooral:lesson/re-mdp) shows the slippery grid's transitions and what the discount does.
> - [Value iteration](nooral:lesson/re-vi) runs the sweeps on a grid and draws the values spreading from the goal.
> - [Policy iteration](nooral:lesson/re-pi) alternates evaluation and improvement on the same grid.
> - [One Bellman backup](nooral:exercise/re-x-bellman) asks for a backed-up value and checks it.
