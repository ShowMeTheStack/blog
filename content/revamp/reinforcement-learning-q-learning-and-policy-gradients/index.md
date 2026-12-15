---
title: "Reinforcement Learning II: Monte Carlo, Q-Learning, SARSA and Policy Gradients"
slug: "reinforcement-learning-q-learning-and-policy-gradients"
date: "2026-12-14"
updated: "2026-12-14"
description: "How an agent learns to act when it does not know the rules of its world: Monte Carlo control, temporal-difference learning, SARSA and Q-learning on the cliff, deep Q-networks, and policy gradients with REINFORCE, derived and checked in NumPy and PyTorch."
tags: [machine-learning, reinforcement-learning, q-learning, sarsa, temporal-difference, monte-carlo, dqn, policy-gradient, reinforce, numpy, pytorch]
series: "Machine Learning with Python"
series_order: 33
teaches: [model-free-learning, monte-carlo-control, temporal-difference-learning, td-error, sarsa-on-policy, q-learning-off-policy, cliff-walking, epsilon-schedules, function-approximation, deep-q-network, experience-replay, target-network, policy-gradient-theorem, reinforce, baseline-variance-reduction, pytorch-reinforce]
mentions: [rl-agent-environment-reward, markov-decision-process, return-and-discount, policy-and-value-functions, bellman-expectation-equation, bellman-optimality-equation, value-iteration, exploration-exploitation, epsilon-greedy, ucb1, multi-armed-bandit, softmax, gradient-descent-update, stochastic-gradient-descent, backpropagation-chain-rule, pytorch-tensors-autograd, numerical-gradient-check]
prerequisites: [reinforcement-learning-bandits-and-mdps, neural-nets-the-talk-of-the-town, gradient-descent-and-optimizers]
merged_from: []
---

[The previous chapter](/reinforcement-learning-bandits-and-mdps) solved a Markov decision process by planning. [Value iteration](/reinforcement-learning-bandits-and-mdps#value-iteration) swept over every state and applied the Bellman backup, which needs the transition probabilities $P(s' \mid s, a)$ and the rewards. In most real problems nobody hands the agent those tables. A robot does not know the friction of the floor, and a game-playing program does not know what the opponent will do. The agent can only act, watch what happens and learn from it.

This chapter covers the two main families of methods that learn from experience. Value-based methods (Monte Carlo control, temporal-difference learning, SARSA, Q-learning and the deep Q-network) estimate how good each action is and act greedily on the estimates. Policy-gradient methods (REINFORCE) adjust a stochastic policy directly by gradient ascent on the expected return.

**Prerequisites:** returns, discounting, $V$, $Q$, the Bellman equations and ε-greedy action selection from [the previous chapter](/reinforcement-learning-bandits-and-mdps); [neural networks and the softmax](/neural-nets-the-talk-of-the-town#softmax-ce); the update rule of [gradient descent](/gradient-descent-and-optimizers).

## Learning without a model {#model-free}

A **model** of the environment is the pair of functions $P(s' \mid s, a)$ and $r(s, a, s')$. Methods that use a model to compute values are called [planning](/reinforcement-learning-bandits-and-mdps#value-iteration) or **model-based** methods. **Model-free** methods never see these functions. All they get are samples of experience, one transition at a time: in state $s$ the agent took action $a$, received reward $r$ and landed in state $s'$.

Without a model it pays to learn action values $Q(s, a)$ instead of state values $V(s)$. To act greedily on $V$, the agent would have to look one step ahead,

$$
a^* = \arg\max_a \sum_{s'} P(s' \mid s, a)\,\bigl[r + \gamma V(s')\bigr],
$$

and that sum needs $P$. To act greedily on $Q$, it only needs $\arg\max_a Q(s, a)$, which is a lookup in its own table.

The running example is [the grid world of the previous chapter](/reinforcement-learning-bandits-and-mdps#mdp), called the field of pits in Figure 1 and in Nooral. It has 4 rows and 5 columns, three wall cells and two pits. Each move costs $-0.04$, the goal pays $+1$ and a pit pays $-1$; reaching the goal or a pit ends the episode. A move into a wall or off the board leaves the agent where it is, and the discount is $\gamma = 0.95$. The shortest route to the goal takes 7 moves, and its rewards add up to $6 \times (-0.04) + 1 = 0.76$.

![A grid of 4 rows and 5 columns. The start S is in the top-left cell. Pits are in the right-hand cell of rows 0 and 1, walls are in column 1 of rows 1 and 2 and in column 3 of row 3, and the goal G is in the bottom-right cell. A path runs from S east along row 0 to column 3, down to row 2, east to column 4 and down to the goal: 7 moves.](figures/pits.svg)

*Figure 1. The field of pits. Rows are numbered 0 to 3 from the top and columns 0 to 4 from the left. The path is the greedy route Monte Carlo control learns below.*

Recall that the [return](/reinforcement-learning-bandits-and-mdps#returns) from time $t$ is the discounted sum of the rewards that follow, and that it obeys a one-step recursion:

$$
\begin{aligned}
G_t &= r_{t+1} + \gamma r_{t+2} + \gamma^2 r_{t+3} + \dots\\
    &= r_{t+1} + \gamma G_{t+1}.
\end{aligned}
$$

The [action value](/reinforcement-learning-bandits-and-mdps#values) of a policy $\pi$ is the expected return after taking $a$ in $s$ and following $\pi$ afterwards, $Q^\pi(s, a) = \mathbb{E}_\pi[G_t \mid s_t = s, a_t = a]$. When a sentence below speaks of an episode's total reward, it means the plain sum of its rewards without discounting, which is the usual score for comparing episodes.

## Monte Carlo control {#monte-carlo}

Since $Q^\pi(s, a)$ is an expected return, the simplest estimate is the average of the returns that actually followed $(s, a)$ in played episodes. This is the Monte Carlo method. **Monte Carlo control** repeats four steps:

1. Play one whole episode, choosing actions [ε-greedily](/reinforcement-learning-bandits-and-mdps#epsilon-greedy) with respect to the current $Q$.
2. Walk backwards through the episode, computing $G \leftarrow r + \gamma G$ from the end.
3. At the first visit of each pair $(s, a)$ in the episode, count it, $N(s, a) \leftarrow N(s, a) + 1$, and move $Q$ to the running average of its returns:
   $$
   Q(s, a) \leftarrow Q(s, a) + \frac{G - Q(s, a)}{N(s, a)}.
   $$
4. Go back to step 1. The next episode is played with the improved $Q$, so the policy improves as the estimates improve.

The update in step 3 is the incremental running mean [derived for the bandit](/reinforcement-learning-bandits-and-mdps#bandits), so no list of old returns has to be kept.

On the field of pits with ε = 0.2, the very first episode is a random walk, because every $Q$ is 0 and every greedy choice is a tie. In Nooral's run with seed 2 it lasts 132 moves: 131 ordinary moves and a last move into the pit at (1, 4), so its total reward is $131 \times (-0.04) - 1 = -6.24$. Walking back from the end gives these returns for its last three steps:

- from (1, 3) going east, into the pit: $G = -1$;
- from (1, 2) going east: $G = -0.04 + 0.95 \times (-1) = -0.99$;
- from (2, 2) going north: $G = -0.04 + 0.95 \times (-0.99) = -0.9805$.

Each of these is the first return seen for its pair, so $N = 1$ and $Q$ becomes the return itself. After 300 episodes the greedy route reaches the goal in the 7 moves of Figure 1, and the average total reward of the last 20 episodes is 0.43. That is less than the greedy route's 0.76 because the agent still takes a random move one time in five while it learns. Nooral runs in the browser and sends nothing anywhere; the replay below opens this run.

<NooralReplay topic="rl-mc" input="verify/nooral/mc-pits.json" label="Replay this run in Nooral" />

Exploration is needed here for a precise reason. An action that is never tried keeps its starting value forever, and a purely greedy agent never tries it. Monte Carlo control finds the optimal policy when every pair keeps being visited and the policy becomes greedy in the limit, for example with $\varepsilon_k = 1/k$ in episode $k$. This condition is called **GLIE**, greedy in the limit with infinite exploration.

The Monte Carlo return is an actual sample of $G_t$, so its average is an unbiased estimate of $Q^\pi$. The price is variance: $G_t$ adds up every random reward until the end of the episode. The method also has to wait for the episode to end before it can update anything, so it cannot be used on tasks that never end.

**Problem.** An episode of four steps earns $-0.04$, $-0.04$, $-0.04$ and then $1$ at the goal, with $\gamma = 0.9$. Compute the return from each of the four time steps.

> [!SOLUTION] Show solution
>
> 1. Start at the end with $G_4 = 0$ and apply $G_t = r_{t+1} + \gamma G_{t+1}$ backwards.
> 2. The four returns are
>
>    $$
>    \begin{aligned}
>    G_3 &= 1 + 0.9 \times 0 = 1,\\
>    G_2 &= -0.04 + 0.9 \times 1 = 0.86,\\
>    G_1 &= -0.04 + 0.9 \times 0.86\\
>        &= 0.734,\\
>    G_0 &= -0.04 + 0.9 \times 0.734\\
>        &= 0.6206.
>    \end{aligned}
>    $$
>
> 3. The goal's reward reaches the start shrunk by $0.9^3 = 0.729$, and the three step costs pull it down a little further.

<Quiz id="q1" />

## Temporal-difference learning and the TD error {#td}

Monte Carlo waits until the end of the episode because its target, the return, is only known then. **Temporal-difference (TD) learning** replaces the unknown rest of the return by the current estimate of it. After one step from $s$ to $s'$ with reward $r$, the target for $V(s)$ is $r + \gamma V(s')$, the bracket of the [Bellman expectation equation](/reinforcement-learning-bandits-and-mdps#bellman-expectation) for one sampled step. This use of an estimate inside the target is called **bootstrapping**. The TD(0) update for the state values of a fixed policy is

$$
\begin{aligned}
\delta &= r + \gamma V(s') - V(s),\\
V(s) &\leftarrow V(s) + \alpha\,\delta.
\end{aligned}
$$

The quantity $\delta$ is the **TD error**: how much better or worse the step turned out than $V(s)$ had predicted. The step size $\alpha$ sets how far each update moves.

For example, let $V(s) = 0.5$ and $V(s') = 0.8$, with reward $r = -0.04$, $\gamma = 0.95$ and $\alpha = 0.1$. The target is $-0.04 + 0.95 \times 0.8 = 0.72$, the TD error is $0.72 - 0.5 = 0.22$, and the new value is $0.5 + 0.1 \times 0.22 = 0.522$.

![Three columns, each starting from a state s at the top. Monte Carlo: a single chain of states and actions runs all the way down to a terminal square, and the whole chain is shaded as what the update uses. TD(0): one action and one reward lead to a single next state s′, whose current estimate V(s′) is used. Dynamic programming: every action branches to every possible next state, each weighted by its probability, one level deep.](figures/backups.svg)

*Figure 2. What each update looks at. Monte Carlo uses one sampled episode to its end, TD(0) one sampled step plus an estimate, and dynamic programming every possible step through the model.*

The two targets trade bias against variance. The TD target depends on $V(s')$, which may be wrong, so it is biased while the estimates are poor. It depends on only one random reward and one random transition, so its variance is much smaller than that of a full return. TD also learns during the episode and works on tasks that never end. For a fixed policy, tabular TD(0) converges to $V^\pi$ when every state is visited infinitely often and the step sizes satisfy the Robbins-Monro conditions $\sum_k \alpha_k = \infty$ and $\sum_k \alpha_k^2 < \infty$. A constant $\alpha$ violates the second condition; the estimates then keep moving around the true values, which is often what one wants in a changing world.

> [!DEEPER] Going deeper
> If $V$ is held fixed during an episode, the Monte Carlo error is the discounted sum of the TD errors along the way:
>
> $$
> \begin{aligned}
> G_t - V(s_t) &= \delta_t + \gamma\bigl(G_{t+1} - V(s_{t+1})\bigr)\\
> &= \delta_t + \gamma \delta_{t+1} + \gamma^2 \delta_{t+2} + \dots
> \end{aligned}
> $$
>
> The first line follows by adding and subtracting $\gamma V(s_{t+1})$ in $G_t = r_{t+1} + \gamma G_{t+1}$. Between the two extremes sit $n$-step returns, which take $n$ real rewards and then bootstrap, and TD($\lambda$), which averages all $n$-step returns with weights $(1 - \lambda)\lambda^{n-1}$. With $\lambda = 0$ it is TD(0), and with $\lambda = 1$ it is Monte Carlo.

<Quiz id="q2" />

## SARSA and Q-learning {#sarsa-q}

For control the agent needs action values, so the TD idea is applied to $Q$. There are two natural choices for the value of the next state, and they give the two best-known algorithms.

**SARSA** uses the action $a'$ that the agent will really take in $s'$, chosen by its ε-greedy policy. Its name lists the five things one update needs, $(s, a, r, s', a')$:

$$
\begin{aligned}
&Q(s, a) \leftarrow Q(s, a)\\
&\quad + \alpha\bigl[r + \gamma Q(s', a') - Q(s, a)\bigr].
\end{aligned}
$$

**Q-learning** uses the best action in $s'$, whatever the agent will actually do there:

$$
\begin{aligned}
&Q(s, a) \leftarrow Q(s, a)\\
&\quad + \alpha\bigl[r + \gamma \max_{a'} Q(s', a') - Q(s, a)\bigr].
\end{aligned}
$$

In both cases the value of the next state is 0 when $s'$ ends the episode. The table puts the two side by side.

| | SARSA | Q-learning |
|---|---|---|
| value of the next state | $Q(s', a')$, the action it will take | $\max_{a'} Q(s', a')$ |
| learns the values of | the ε-greedy policy it follows | the greedy policy |
| kind | on-policy | off-policy |

A method is **on-policy** when the policy it learns about is the one generating its experience. It is **off-policy** when it learns about one policy, the **target policy**, while following another, the **behaviour policy**. Q-learning learns $Q^*$, the values of the optimal greedy policy, while behaving ε-greedily. Watkins introduced Q-learning in 1989, and Watkins and Dayan proved in 1992 that tabular Q-learning converges to $Q^*$ with probability 1 when every pair is tried infinitely often and the step sizes satisfy the Robbins-Monro conditions. SARSA converges to the values of the policy it follows, which approach $Q^*$ only if the exploration dies out in the GLIE sense.

Here is one update of each with the same numbers. Let $r = -1$, $\gamma = 1$, $\alpha = 0.5$ and $Q(s, a) = -6$, and let the four action values in $s'$ be $-5$, $-3$, $-8$ and $-9$ for north, east, south and west. Suppose the ε-greedy policy happens to pick a random move in $s'$, south.

$$
\begin{aligned}
\text{Q-learning: } y &= -1 + (-3) = -4,\\
Q &\leftarrow -6 + 0.5\,(-4 + 6) = -5,\\
\text{SARSA: } y &= -1 + (-8) = -9,\\
Q &\leftarrow -6 + 0.5\,(-9 + 6) = -7.5.
\end{aligned}
$$

SARSA's estimate of $(s, a)$ drops because the agent's own policy sometimes makes bad moves after it. Q-learning ignores those moves.

<Quiz id="q3" />

<Quiz id="q4" />

## The cliff: which agent takes the safer path {#cliff}

The classic example of the difference is cliff walking, from Sutton and Barto's textbook. The grid has 4 rows and 12 columns. The start is at the bottom left, the goal at the bottom right, and the ten cells between them on the bottom row are a cliff. Every move costs $-1$, and a step into the cliff costs $-100$ and sends the agent back to the start without ending the episode.

The program runs both agents for 500 episodes with $\alpha = 0.2$, $\gamma = 0.99$, ε = 0.1 and the same random seed. Each starts with $Q = 0$ everywhere. It prints the mean return of the last 100 episodes, earned while the agents are still exploring, and the greedy route each has learned.

```python title="cliff.py"
import numpy as np

START, GOAL, MOVES = (3, 0), (3, 11), [(-1, 0), (0, 1), (1, 0), (0, -1)]

def step(s, a):                                   # 4 x 12 grid, cliff on row 3
    r = min(max(s[0] + MOVES[a][0], 0), 3)
    c = min(max(s[1] + MOVES[a][1], 0), 11)
    return (START, -100) if r == 3 and 0 < c < 11 else ((r, c), -1)

def learn(algo, episodes=500, alpha=0.2, gamma=0.99, eps=0.1):
    rng, Q, returns = np.random.default_rng(0), np.zeros((4, 12, 4)), []
    act = lambda s: rng.integers(4) if rng.random() < eps else np.argmax(Q[s])
    for _ in range(episodes):
        s, a, G = START, act(START), 0
        while s != GOAL:
            s2, r = step(s, a)
            a2 = act(s2)
            nxt = 0 if s2 == GOAL else Q[s2].max() if algo == "Q" else Q[s2][a2]
            Q[s][a] += alpha * (r + gamma * nxt - Q[s][a])    # the TD update
            s, a, G = s2, a2, G + r
        returns.append(G)
    s, route = START, [START]
    while s != GOAL and len(route) < 50:
        s = step(s, np.argmax(Q[s]))[0]; route.append(s)
    return np.mean(returns[-100:]), len(route) - 1, min(r for r, c in route)

for algo in ["Q", "SARSA"]:
    avg, moves, row = learn(algo)
    print(f"{algo:5}  mean of last 100 returns {avg:7.2f}   greedy route {moves} moves, highest row {row}")
```

```text output-of="cliff.py"
Q      mean of last 100 returns  -44.48   greedy route 13 moves, highest row 2
SARSA  mean of last 100 returns  -18.51   greedy route 17 moves, highest row 0
```

The two agents differ only in the line that computes `nxt`, the value of the next state. Q-learning's greedy route runs along row 2, right next to the cliff, in 13 moves, which is the shortest possible. SARSA's route climbs to the top row and takes 17 moves. Yet while the agents explore, SARSA earns far more per episode.

![The 4 by 12 cliff grid. The bottom row has S at the left, ten shaded cliff cells, and G at the right. One path, labelled Q-learning, 13 moves, goes up one cell from S, runs east along row 2 directly above the cliff, and comes down into G. A second path, labelled SARSA, 17 moves, goes up three cells to the top row, runs east to column 8, drops to row 1, continues east to column 11 and comes down to G.](figures/cliff.svg)

*Figure 3. The greedy routes the program learns. Q-learning hugs the edge; SARSA keeps one or two rows of distance.*

The reason is what each agent's values describe. Q-learning's target assumes greedy behaviour from the next step on, and for a greedy agent the edge is perfectly safe. But the agent really acts ε-greedily. In each cell next to the cliff, a random move is taken with probability 0.1, and one of its four directions falls, so each such cell carries a fall probability of $0.1 \times \tfrac14 = 0.025$. The edge route passes 11 such cells, the start and ten cells of row 2, so a crossing along the edge avoids a fall with probability of only about $0.975^{11} \approx 0.757$. Roughly one crossing in four costs an extra 100. SARSA's targets include its own random moves, so the values of cells next to the cliff come out low, and its greedy route keeps its distance.

Nooral's replay of the same experiment, with its own random numbers and a reward of 0 for the step into the goal, learns the same two routes of 13 and 17 moves. Averaged over the last 20 of its 500 episodes, SARSA's episodes earn −29.6 and Q-learning's −51.3.

<NooralReplay topic="rl-cliff" input="verify/nooral/cliff.json" label="Replay the cliff in Nooral" />

Which agent is better depends on how it will be used. If exploration continues when the agent is deployed, SARSA's safer route earns more. If the learned policy is run greedily, Q-learning's route is the better one: it collects $-13$ against SARSA's $-17$. With ε decaying to 0, SARSA's values approach $Q^*$ as well, and its route moves to the edge.

> [!DEEPER] Going deeper
> **Expected SARSA** replaces the sampled $Q(s', a')$ by its expectation under the policy, $\sum_{a'} \pi(a' \mid s')\,Q(s', a')$. It removes the variance from choosing $a'$, and with a greedy target policy it is exactly Q-learning.
>
> Q-learning has a **maximisation bias**. The maximum of noisy estimates is biased upwards, $\mathbb{E}[\max_a \hat Q(s, a)] \ge \max_a \mathbb{E}[\hat Q(s, a)]$, so it overestimates values where estimates are noisy. **Double Q-learning** (van Hasselt, 2010) keeps two tables, picks the action with one and evaluates it with the other, which removes this upward bias; its estimates can err slightly low instead.
>
> One-step Q-learning is off-policy without importance-sampling weights because its target does not depend on which action the behaviour policy picks next. Off-policy Monte Carlo and $n$-step methods do need such weights.

> [!NOORAL] Practice in Nooral
> - [Learning from whole episodes](nooral:lesson/re-mc) walks through Monte Carlo control on the field of pits.
> - [Q-learning and SARSA on the cliff](nooral:lesson/re-cliff) compares the two routes step by step; predict which one hugs the edge before you run it.
> - [One Q-learning update](nooral:exercise/re-x-q-update) asks for a single update and checks your number.
> - [Two routes along the cliff](nooral:exercise/re-x-cliff-paths) asks why the shorter route earns less while exploring.

<Quiz id="q5" />

## How much to explore: ε schedules {#exploration}

A fixed ε keeps paying for exploration forever, as the cliff showed. Cutting ε to 0 too early has the opposite risk: the agent locks onto the first route that looks good and never finds a better one. In practice ε starts large and shrinks on a **schedule**.

- **Exponential decay** after each episode: $\varepsilon \leftarrow \max(\varepsilon_{\min}, d\,\varepsilon)$. With $\varepsilon_0 = 1$, $d = 0.99$ and $\varepsilon_{\min} = 0.01$, ε falls below 0.05 after $\lceil \ln 0.05 / \ln 0.99 \rceil = 299$ episodes and reaches the floor after 459.
- **Linear decay** over the first $T$ steps: $\varepsilon_t = \max(\varepsilon_{\min}, 1 - (1 - \varepsilon_{\min})\,t/T)$. With $\varepsilon_{\min} = 0.05$ and $T = 1200$, ε is 0.525 halfway, at $t = 600$.
- **$\varepsilon_k = 1/k$**, which satisfies GLIE: every action is still tried infinitely often, because $\sum_k 1/k$ diverges, yet the policy becomes greedy.

ε-greedy is not the only way to explore. **Optimistic initial values**, met [on the bandit](/reinforcement-learning-bandits-and-mdps#bandits), start every $Q$ above any value it can really have, so each action that is tried disappoints and the greedy agent moves on to the untried ones. The cliff program already benefits from this: every true value there is negative, so starting at 0 is optimistic. **Softmax (Boltzmann) exploration** picks action $a$ with probability proportional to $e^{Q(s, a)/\tau}$, so clearly bad actions are rarely tried; the temperature $\tau$ plays the role of ε. The [UCB rule from the bandit chapter](/reinforcement-learning-bandits-and-mdps#ucb) adds a bonus to actions that have been tried less often.

## Function approximation {#function-approximation}

A table needs one entry for every state and action. That is fine for a 4 × 12 grid. A cart-pole is described by four real numbers, and a screen of 84 × 84 grey pixels has more possible states than any table can hold. The agent also has to **generalise**: a state it has never seen should get a value close to that of similar states.

**Function approximation** replaces the table by a parametric function $\hat Q(s, a; \mathbf{w})$: a linear function of features, or a neural network. Q-learning then becomes a regression problem with a moving target. Treat the target $y = r + \gamma \max_{a'} \hat Q(s', a'; \mathbf{w})$ as a constant and take a [stochastic gradient](/gradient-descent-and-optimizers#sgd) step on $\tfrac12 (y - \hat Q)^2$, with the step size $\alpha$ in the role of the learning rate $\eta$:

$$
\begin{aligned}
\delta &= y - \hat Q(s, a; \mathbf{w}),\\
\mathbf{w} &\leftarrow \mathbf{w} + \alpha\,\delta\,\nabla_{\mathbf{w}} \hat Q(s, a; \mathbf{w}).
\end{aligned}
$$

This is called a **semi-gradient** method, because $y$ also depends on $\mathbf{w}$ and that part of the gradient is ignored. The table is the special case of one-hot features. If $\hat Q(s, a; \mathbf{w}) = w_{s,a}$, the gradient is 1 for the entry $(s, a)$ and 0 elsewhere, and the update is exactly tabular Q-learning.

Function approximation brings a known instability. Sutton and Barto call the combination of function approximation, bootstrapping and off-policy learning the **deadly triad**: with all three together the values can diverge even on tiny problems, as Baird's counterexample shows. Any two of the three are usually safe. Q-learning with a neural network has all three, and the deep Q-network adds two pieces of engineering to keep it under control.

## Deep Q-networks: experience replay and a target network {#dqn}

In 2015 Mnih and colleagues at DeepMind trained one network design, with the same settings for every game, to play 49 Atari 2600 games from the screen pixels and the score. Their **deep Q-network (DQN)** takes the state as input and outputs one value per action, so a single forward pass gives every $\hat Q(s, a)$. Training a network on the plain Q-learning update fails for three reasons: consecutive transitions are strongly correlated, while stochastic gradient descent expects roughly independent samples; each transition is used once and thrown away; and the target moves every time the weights change, so the network chases its own tail.

**Experience replay** stores every transition $(s, a, r, s', \text{done})$ in a buffer of the most recent ones and trains on random minibatches drawn from it. Random draws break the correlation, and each transition is reused many times. The transitions in the buffer were produced by older policies, so the learning rule must be off-policy, which Q-learning is.

A **target network** is a copy $\mathbf{w}^-$ of the weights that is used only to compute targets and is refreshed from $\mathbf{w}$ every $C$ steps. Between refreshes the targets stand still, and the network solves a sequence of ordinary regression problems. Each step of DQN does the following.

1. Choose $a$ ε-greedily from $\hat Q(s, \cdot\,; \mathbf{w})$, act, and store $(s, a, r, s', \text{done})$ in the buffer.
2. Draw a random minibatch of stored transitions.
3. For each, compute $y = r$ if done, else $y = r + \gamma \max_{a'} \hat Q(s', a'; \mathbf{w}^-)$.
4. Take a gradient step on the Huber loss of $y - \hat Q(s, a; \mathbf{w})$.
5. Every $C$ steps, copy $\mathbf{w}$ into $\mathbf{w}^-$.

The Huber loss is quadratic for small errors and linear for large ones, so one surprising transition cannot produce a huge gradient, much as [gradient clipping](/training-deep-networks#early-stopping) limits a step. The original paper used a buffer of one million transitions, minibatches of 32 and a target refresh every 10,000 updates, with ε falling from 1 to 0.1 over the first million frames.

![A loop. The environment sends a transition (s, a, r, s′) into a replay buffer drawn as a stack of rows. A random minibatch goes from the buffer to two boxes: the online network Q(s, a; w), which is trained, and the target network Q(s′, a′; w⁻), which computes the target y = r + γ max Q. Both feed a Huber loss whose gradient updates w. A dashed arrow labelled copy every C steps runs from the online network to the target network, and an arrow labelled ε-greedy action runs from the online network back to the environment.](figures/dqn.svg)

*Figure 4. The DQN loop. Experience goes into the buffer, random minibatches come out, and the target network is a frozen copy refreshed every C steps.*

> [!DEEPER] Going deeper
> **Double DQN** (van Hasselt, Guez and Silver, 2016) applies the Double Q-learning idea with the networks already present: the online network chooses $a^* = \arg\max_{a'} \hat Q(s', a'; \mathbf{w})$ and the target network evaluates it, $y = r + \gamma \hat Q(s', a^*; \mathbf{w}^-)$. This reduces the overestimation of plain DQN. Other common refinements are prioritised replay, which draws transitions with large TD errors more often, and soft target updates $\mathbf{w}^- \leftarrow \tau \mathbf{w} + (1 - \tau)\mathbf{w}^-$ after every step instead of a copy every $C$ steps.

> [!NOORAL] Practice in Nooral
> - [Deep Q-learning](nooral:lesson/re-dqn) explains the replay buffer and the target network on a small grid.
> - [A small deep Q-network with replay](nooral:topic/rl-dqn) trains a network on the field of pits; watch ε fall and the greedy route appear.
> - [How much to explore](nooral:lesson/re-explore) compares fixed and decaying ε.

<Quiz id="q6" />

## Policy gradients and REINFORCE {#policy-gradient}

Value-based methods choose $\arg\max_a Q(s, a)$, which causes trouble in three situations. With continuous actions, such as a steering angle, the maximum is itself an optimisation problem. Some problems are best played with a random policy, as in rock-paper-scissors, and a greedy policy is never random. And a tiny change in the estimates can flip the greedy action from one step to the next. **Policy-gradient** methods avoid all three by learning a stochastic policy $\pi_\theta(a \mid s)$ directly and climbing the expected return

$$
J(\theta) = \mathbb{E}_{\tau \sim \pi_\theta}\bigl[G(\tau)\bigr],
$$

where $\tau = (s_0, a_0, r_1, s_1, a_1, \dots)$ is a whole episode and $G(\tau)$ its return. For discrete actions the usual policy is a softmax over scores $h_a$ (logits) computed by a network with parameters $\theta$: $\pi_\theta(a \mid s) = e^{h_a} / \sum_b e^{h_b}$.

**The log-derivative trick.** The difficulty is that $\theta$ changes the distribution the expectation is taken over. For any distribution $p_\theta$ and function $f$, use $\nabla p_\theta = p_\theta \nabla \log p_\theta$:

$$
\begin{aligned}
\nabla_\theta\, \mathbb{E}_{p_\theta}[f(x)] &= \sum_x f(x)\, \nabla_\theta p_\theta(x)\\
&= \sum_x f(x)\, p_\theta(x)\, \nabla_\theta \log p_\theta(x)\\
&= \mathbb{E}_{p_\theta}\bigl[f(x)\, \nabla_\theta \log p_\theta(x)\bigr].
\end{aligned}
$$

The right-hand side is an expectation again, so it can be estimated by sampling. For an episode, $p_\theta(\tau) = p(s_0) \prod_t \pi_\theta(a_t \mid s_t)\, P(s_{t+1} \mid s_t, a_t)$. Its logarithm is a sum, and the start and transition terms do not depend on $\theta$, so they vanish from the gradient:

$$
\nabla_\theta \log p_\theta(\tau) = \sum_t \nabla_\theta \log \pi_\theta(a_t \mid s_t).
$$

The model has dropped out, which is what makes the method model-free. One more step uses causality: the action at time $t$ cannot change rewards that came before it, so those rewards add only noise and can be removed. What remains, for episodes without discounting ($\gamma = 1$), is the **policy gradient**

$$
\nabla_\theta J = \mathbb{E}\Bigl[\sum_t G_t\, \nabla_\theta \log \pi_\theta(a_t \mid s_t)\Bigr].
$$

The **policy gradient theorem** of Sutton, McAllester, Singh and Mansour (2000) states the same result in terms of action values: $\nabla_\theta J \propto \sum_s \mu(s) \sum_a Q^\pi(s, a)\, \nabla_\theta \pi_\theta(a \mid s)$, where $\mu$ is the distribution of states under $\pi$. Using the sampled $G_t$ for $Q^\pi$ gives **REINFORCE** (Williams, 1992): play an episode, then for every step

$$
\theta \leftarrow \theta + \alpha\, G_t\, \nabla_\theta \log \pi_\theta(a_t \mid s_t).
$$

For the discounted objective the exact update carries an extra factor $\gamma^t$; implementations usually leave it out.

The term $\nabla_\theta \log \pi_\theta(a_t \mid s_t)$ is called the **score**. For a softmax over logits $h$, $\log \pi_a = h_a - \log \sum_b e^{h_b}$, so

$$
\frac{\partial \log \pi_a}{\partial h_b} = \mathbb{1}[a = b] - \pi_b,
$$

or $\mathbf{e}_a - \boldsymbol{\pi}$ as a vector. An update raises the logit of the chosen action and lowers the others in proportion to their probabilities, by an amount scaled by the return.

**A bandit to check it on.** Take a two-armed bandit whose episodes are a single pull. Arm 0 pays 1 on average and arm 1 pays 2, each with Gaussian noise of standard deviation 0.5. The policy is a softmax over two logits, starting at $\theta = (0, 0)$, so $\boldsymbol{\pi} = (0.5, 0.5)$ and $J = 0.5 \times 1 + 0.5 \times 2 = 1.5$. Here $J = \sum_b \pi_b \mu_b$ can be differentiated exactly, which gives $\partial J / \partial \theta_b = \pi_b (\mu_b - J)$, or $(-0.25, 0.25)$. One REINFORCE sample in which arm 1 pays $G = 2$ estimates the gradient as $2 \times (\mathbf{e}_1 - \boldsymbol\pi) = (-1, 1)$, four times too large. Only the average over many episodes is right. The program compares the exact gradient with [central differences](/linear-algebra-and-calculus-for-ml#gradient-check) and with the average of 10,000 REINFORCE samples.

```python title="pg_check.py"
import numpy as np

mu, sd, theta = np.array([1.0, 2.0]), 0.5, np.zeros(2)   # mean rewards, noise, logits
pi = lambda th: np.exp(th) / np.exp(th).sum()             # softmax policy
J = lambda th: pi(th) @ mu                                # expected reward of one pull

p = pi(theta)
exact = p * (mu - J(theta))                               # dJ/dtheta_b = pi_b (mu_b - J)
h, I = 1e-5, np.eye(2)
numeric = np.array([(J(theta + h * e) - J(theta - h * e)) / (2 * h) for e in I])
print("exact gradient    ", exact.round(4))
print("central difference", numeric.round(4))

rng = np.random.default_rng(0)
a = rng.choice(2, size=10_000, p=p)                       # 10 000 one-pull episodes
G = rng.normal(mu[a], sd)                                 # their returns
score = I[a] - p                                          # grad of log pi(a) for a softmax
for b in [0.0, 1.5]:
    g = (G - b)[:, None] * score                          # one REINFORCE estimate per episode
    print(f"baseline {b}: mean {g.mean(0).round(4)}, sd per episode {g.std(0).round(4)}")
```

```text output-of="pg_check.py"
exact gradient     [-0.25  0.25]
central difference [-0.25  0.25]
baseline 0.0: mean [-0.2507  0.2507], sd per episode [0.791 0.791]
baseline 1.5: mean [-0.2492  0.2492], sd per episode [0.2481 0.2481]
```

The derivative, the central difference and the sample average agree. The two components are always opposite, because the score $\mathbf{e}_a - \boldsymbol\pi$ sums to zero. The last line, with a baseline, is the subject of the next section.

<Quiz id="q7" />

## Baselines and variance {#baseline}

Almost all the returns in the bandit are positive (arm 0 pays less than 0 only about 2% of the time), so nearly every REINFORCE sample pushes up the probability of the arm it pulled, the bad arm included. The direction comes out right only on average, after the larger pushes for arm 1 outweigh the smaller ones for arm 0. A **baseline** $b(s)$, subtracted from the return, fixes this:

$$
\theta \leftarrow \theta + \alpha\,\bigl(G_t - b(s_t)\bigr)\, \nabla_\theta \log \pi_\theta(a_t \mid s_t).
$$

The gradient stays unbiased, because the score has mean zero under the policy:

$$
\begin{aligned}
&\mathbb{E}_{a \sim \pi}\bigl[\nabla \log \pi(a \mid s)\bigr]\\
&\quad= \sum_a \pi(a \mid s)\,\frac{\nabla \pi(a \mid s)}{\pi(a \mid s)}\\
&\quad= \nabla \sum_a \pi(a \mid s) = \nabla 1 = 0.
\end{aligned}
$$

So $\mathbb{E}[b(s)\, \nabla \log \pi] = 0$ for any $b$ that does not depend on the action. The variance, however, changes a great deal. In the bandit, a baseline of 1.5, the value $J$, lowers the standard deviation of one sample from 0.791 to 0.248 with the same mean, as the program printed. The exact values are 0.7906 and 0.25, so the variance falls by a factor of 10, and the same accuracy needs ten times fewer episodes.

Common baselines are a running average of recent returns and a learned state value $\hat V(s)$. With $\hat V$, the factor $G_t - \hat V(s_t)$ estimates the **advantage** $A(s, a) = Q(s, a) - V(s)$, the amount by which the chosen action beat the policy's average. Replacing $G_t$ by the one-step estimate $r + \gamma \hat V(s') - \hat V(s)$, which is a TD error, gives actor-critic methods, the basis of most modern policy-gradient algorithms.

The program below trains the bandit's policy with REINFORCE, $\alpha = 0.1$, and a running-average baseline.

```python title="reinforce_bandit.py"
import numpy as np

mu, sd, alpha = np.array([1.0, 2.0]), 0.5, 0.1
rng, theta, baseline = np.random.default_rng(1), np.zeros(2), 0.0
for episode in range(1, 201):
    p = np.exp(theta) / np.exp(theta).sum()
    a = int(rng.random() < p[1])                          # pull arm 1 with probability p[1]
    G = rng.normal(mu[a], sd)                             # the episode's return
    theta += alpha * (G - baseline) * (np.eye(2)[a] - p)  # the REINFORCE step
    baseline += 0.1 * (G - baseline)                      # running average of returns
    if episode in (1, 10, 50, 100, 200):
        p = np.exp(theta) / np.exp(theta).sum()
        print(f"episode {episode:3}: P(arm 1) = {p[1]:.4f}, baseline = {baseline:.4f}")
```

```text output-of="reinforce_bandit.py"
episode   1: P(arm 1) = 0.4648, baseline = 0.1411
episode  10: P(arm 1) = 0.5950, baseline = 1.1190
episode  50: P(arm 1) = 0.8724, baseline = 1.7483
episode 100: P(arm 1) = 0.9347, baseline = 1.8457
episode 200: P(arm 1) = 0.9630, baseline = 2.0559
```

The first episode shows the problem the baseline solves. The baseline still starts at 0, the first pull happens to be arm 0 and pays 1.411, and the update pushes the probability of the worse arm up, so P(arm 1) drops to 0.4648. Once the baseline has grown to near the average return, only better-than-average pulls are reinforced. After 200 episodes the policy pulls the better arm with probability 0.9630, and the baseline has risen to 2.06, close to that policy's expected reward $0.037 \times 1 + 0.963 \times 2 \approx 1.96$.

> [!NOORAL] Practice in Nooral
> - [Policy gradients: REINFORCE](nooral:lesson/re-reinforce) builds the update step by step.
> - [REINFORCE: a policy that balances a pole](nooral:topic/rl-reinforce) trains a policy network with a learned value baseline on cart-pole; watch the episodes grow longer with each update.

<Quiz id="q8" />

## REINFORCE in PyTorch {#pytorch}

In a real problem the logits come from a network that reads the state, and automatic differentiation computes the score. The program below is the same bandit written that way. The policy is a linear layer from a one-number state to two logits; a bandit has a single state, so the input is the constant 1 and the layer's two weights play the role of $\theta$. The loss $-(G - b)\log \pi_\theta(a)$ has gradient $-(G - b)(\mathbf{e}_a - \boldsymbol\pi)$, so one step of plain gradient descent on it with learning rate 0.1 is exactly the REINFORCE step. The arms are drawn with NumPy's generator in the same order as before, so both programs see the same pulls.

```python title="torch_reinforce.py"
import numpy as np
import torch

torch.manual_seed(0)
torch.use_deterministic_algorithms(True)
torch.set_num_threads(1)
torch.set_default_dtype(torch.float64)
mu, sd = [1.0, 2.0], 0.5
policy = torch.nn.Linear(1, 2, bias=False)           # a state in, two logits out
torch.nn.init.zeros_(policy.weight)
opt = torch.optim.SGD(policy.parameters(), lr=0.1)
rng, baseline, state = np.random.default_rng(1), 0.0, torch.ones(1)
for episode in range(1, 201):
    logp = torch.log_softmax(policy(state), dim=0)    # log pi(a | s) for both arms
    a = int(rng.random() < logp[1].exp().item())      # the same draws as the NumPy run
    G = rng.normal(mu[a], sd)
    loss = -(G - baseline) * logp[a]                  # descending this ascends J
    opt.zero_grad(); loss.backward(); opt.step()
    baseline += 0.1 * (G - baseline)
    if episode in (1, 10, 50, 100, 200):
        p = torch.softmax(policy(state), dim=0).detach()
        print(f"episode {episode:3}: P(arm 1) = {p[1].item():.4f}")
```

```text output-of="torch_reinforce.py"
episode   1: P(arm 1) = 0.4648
episode  10: P(arm 1) = 0.5950
episode  50: P(arm 1) = 0.8724
episode 100: P(arm 1) = 0.9347
episode 200: P(arm 1) = 0.9630
```

The probabilities match the NumPy program to every printed digit, which confirms that autograd's gradient of the loss is $-(G - b)$ times the score derived by hand. For a problem with real states, `policy` becomes a network with a hidden layer that reads the state vector, the episode runs over many steps, and the loss sums $-(G_t - b(s_t)) \log \pi_\theta(a_t \mid s_t)$ over the episode.

## Value methods or policy methods {#value-vs-policy}

Interviewers often ask when to use which family. The main differences are these.

| | value-based | policy-based |
|---|---|---|
| examples | Q-learning, DQN | REINFORCE |
| learns | $Q(s, a)$, acts greedily | $\pi_\theta(a \mid s)$ directly |
| actions | discrete, few | discrete or continuous |
| stochastic policies | no (only through ε) | yes |
| data | off-policy; replay reuses old data | on-policy; fresh episodes each update |
| update targets | biased by bootstrapping, lower variance | unbiased, high variance |
| known risk | the deadly triad, overestimation | slow, noisy learning |

Value methods usually need fewer interactions with the environment, because replay reuses every transition. Policy methods handle continuous actions and random policies naturally and change the policy smoothly, and with small enough steps they converge to a local optimum of $J$. Actor-critic methods combine the two: a policy (the actor) trained with an advantage that a learned value function (the critic) supplies.

The next chapter, [responsible machine learning](/responsible-machine-learning), looks at what can go wrong when trained models make decisions about real people: unfair predictions, shifted data, adversarial inputs and leaked training data.
