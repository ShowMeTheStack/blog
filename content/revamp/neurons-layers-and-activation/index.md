---
title: "Artificial Neurons, Layers and Activation Functions"
slug: "neurons-layers-and-activation"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a neural network is built from tiny units that multiply, add and decide. The chapter follows one artificial neuron through a worked example, explains why activation functions such as the sigmoid and ReLU are needed, and stacks neurons into layers to solve XOR and run a forward pass by hand."
tags: [how-computers-work, neural-networks, perceptron, activation-functions, relu, sigmoid, layers, forward-pass]
series: "how-computers-work"
series_order: 39
teaches: [hcw-hierarchical-features, hcw-biological-neuron, hcw-artificial-neuron, hcw-weights-and-bias, hcw-activation-function, hcw-step-sigmoid-relu, hcw-vanishing-gradients, hcw-xor-problem, hcw-network-layers, hcw-fully-connected-feedforward, hcw-parameter-count, hcw-forward-pass, hcw-learned-features]
mentions: [decision-tree, mcculloch-pitts-neuron, ai-winter, gradient-descent, backpropagation, gpt-3]
prerequisites: [more-ways-machines-learn, the-clock-and-the-alu, logic-gates-and-boolean-logic]
merged_from: []
---

Show your phone's photo app a picture of a cat and it can file the picture under "cats" without asking you. Nobody wrote down a rule that says what a cat looks like. The app runs a **neural network**, a program made of a great many small calculating units whose behaviour was learned from examples. This chapter builds such a network from its smallest part upward: one artificial neuron, the activation function that shapes its output, and layers of neurons that pass numbers forward until an answer comes out. How the network finds the right numbers in the first place is the subject of the next chapter.

## Why decision trees are not enough {#beyond-trees}

The [previous chapter](/more-ways-machines-learn) built decision trees, which classify things by asking one yes-or-no question after another: is the income above some amount, is the customer older than 30, has the account been open for more than a year. Trees work well when each column of a table means something on its own. They struggle with the tasks people find effortless: recognising a face, understanding speech, translating a sentence, or judging a position in a board game.

Take the cat photo. To a computer the photo is a grid of pixels, each stored as a brightness number from 0 (black) to 255 (white), as in the chapter on [images as numbers](/bytes-hex-text-and-images). A tree could ask "Is pixel 42 darker than 128?". That question tells it almost nothing. In one photo pixel 42 lands on the cat's ear, in the next on the sofa, because the cat can sit anywhere in the frame, be large or small, face left or right, curl up or stretch out, and be lit by a lamp or by the sun. No single pixel, and no single rule about one pixel, carries the idea of a cat.

Think about how you recognise a face instead. You notice two eyes, a nose and a mouth in a particular arrangement. Each eye is itself an arrangement of curves and a dark circle. Each curve is a boundary where light pixels meet dark ones. Recognition works in levels:

1. **Edges**: boundaries between light and dark areas.
2. **Shapes**: edges combined into lines, curves and circles.
3. **Parts**: shapes combined into ears, eyes and whiskers.
4. **The whole**: parts combined into a cat.

> [!DEFINITION] Hierarchical features
> A **feature** is a measurable property that helps with a decision, such as "there is a vertical edge here" or "there is an eye here". Features are **hierarchical** when each level is built from the outputs of the level below it, so that simple features combine into more complex ones.

A decision tree looks at one feature at a time and in sequence: first this question, then that one. A neural network looks at all of its inputs at once. Many units work side by side in a layer, and each layer builds its features from the features of the layer before. The depth of the stack is what lets it climb from pixels to edges to a cat.

> [!DEFINITION] Neural network
> A **neural network** is a model made of many simple arithmetic units arranged in layers. Each unit combines the numbers it receives from the layer before and passes one number on. The features the units respond to are learned from examples instead of being written by a programmer.

<Quiz id="q1" />

## Neurons in the brain {#biology}

The name comes from biology, so the biological picture is a useful starting point. A human brain contains roughly 86 billion nerve cells called neurons. Each neuron has three main parts.

> [!DEFINITION] Parts of a neuron
> - **Dendrites** are branching fibres that receive signals from other neurons. One neuron can have thousands of them.
> - The **cell body** collects the incoming signals and, in effect, adds them up.
> - The **axon** is a long output fibre. It ends in **axon terminals** that touch the dendrites of the next neurons.
>
> A **synapse** is a junction where one neuron passes signals to another. Synapses differ in strength: a strong synapse makes its signal count for more. A neuron **fires** when the total of its inputs passes a threshold: it sends an electrical pulse down its axon to every neuron it connects to.

The brain has about 100 trillion synapses, so on average each neuron is wired to more than a thousand others. The mechanism of a single neuron is simple to state: gather the incoming signals, add them up, and fire if the total is big enough. If the total stays below the threshold, the neuron stays quiet.

In 1943 the neurophysiologist Warren McCulloch and the logician Walter Pitts turned that description into mathematics. Their model neuron has several inputs, each with a strength, like the strength of a synapse. The model adds up the inputs according to their strengths and outputs 1 if the total exceeds a threshold, and 0 if it does not. Every artificial neural network in use today descends from that model.

![Two diagrams stacked one above the other. The upper one is a biological neuron: branching dendrites on the left lead into a round cell body, a long axon leaves it to the right and splits into axon terminals. The lower one is an artificial neuron: three inputs on the left, each on an arrow marked with a weight, meet in a circle that adds them and applies an activation, and a single output arrow leaves on the right. A dashed arrow from the upper diagram to the lower one is labelled "inspired".](figures/neuron-compare.svg)
*Figure 1. A biological neuron and the artificial neuron modelled on it. Dendrites become weighted inputs, the cell body becomes a sum followed by a firing rule, and the axon becomes the single output.*

The artificial neuron is a cartoon of the real one. Real neurons communicate with complicated electrochemical signals, their timing matters, and they grow and prune their own connections; neuroscientists still do not fully understand how they work together. Artificial networks borrow a single idea from them: many simple units, connected to each other, with connection strengths that can be adjusted. The relationship resembles that between a paper aeroplane and a bird. Both stay in the air by pushing against it, and studying one tells you very little about how the other lives.

<Quiz id="q2" />

## The artificial neuron {#neuron}

In 1958 Frank Rosenblatt, a psychologist, turned the McCulloch-Pitts model into a working machine with adjustable connections and called it the **perceptron**. Every neural network, however large, is made of units that work the way his did.

A perceptron goes through four steps.

1. **Inputs.** It receives some numbers, written $x_1, x_2, \dots$ (read "x one, x two").
2. **Weights.** Each input has its own weight $w_1, w_2, \dots$, a number saying how much that input matters. A large positive weight means a high value of that input pushes strongly toward firing. A negative weight means the input pushes against firing.
3. **Weighted sum.** It multiplies each input by its weight, adds the products, and adds one more number $b$, the bias. The result is called $z$.
4. **Activation.** It feeds $z$ into an **activation function** $f$, and $f(z)$ is the neuron's output. The simplest choice is a threshold: output 1 if $z$ is at least 0, otherwise output 0.

For a neuron with two inputs the weighted sum reads

$$z = w_1 x_1 + w_2 x_2 + b.$$

> [!DEFINITION] Weight, bias and parameter
> A **weight** is the number an input is multiplied by inside a neuron. The **bias** is a number added to the weighted sum regardless of the inputs; it sets how easily the neuron fires. A strongly negative bias makes a neuron that needs strong evidence before it fires, and a positive bias makes an eager neuron that fires on weak evidence. Weights and biases together are the network's **parameters**: the adjustable numbers that training sets.

Without a bias, a neuron whose inputs are all 0 always has $z = 0$, and there is no way to move its threshold up or down. The bias is the knob that moves it.

### A neuron that picks movies {#movie-neuron}

Suppose a neuron decides whether you should watch a movie tonight. It has two inputs:

- $x_1$ is the movie's average rating, scaled to lie between 0 and 1 (so 0.9 means excellent);
- $x_2$ is 1 if a friend recommended the movie and 0 if not.

Its weights are $w_1 = 0.7$ and $w_2 = 0.3$, its bias is $b = -0.4$, and it uses the threshold rule: watch (output 1) if $z \ge 0$, skip (output 0) otherwise. The table follows the neuron through three movies.

| Quantity | A | B | C |
|---|---|---|---|
| $x_1$ | 0.9 | 0.3 | 0.5 |
| $x_2$ | 1 | 0 | 1 |
| $0.7 x_1$ | 0.63 | 0.21 | 0.35 |
| $0.3 x_2$ | 0.30 | 0.00 | 0.30 |
| $z$ | 0.53 | −0.19 | 0.25 |
| Output | 1, watch | 0, skip | 1, watch |

Movie A is excellent and recommended, so the sum is comfortably positive. Movie B is poorly rated and nobody mentioned it, so the bias drags the sum below zero. Movie C is only average, and the friend's recommendation is what pushes it over the line: without it, $z$ would be $0.35 - 0.4 = -0.05$, and the neuron would skip it.

Change the parameters and the neuron changes its mind. With the bias at $-0.8$ instead of $-0.4$ the neuron becomes pickier: movie A still passes with $z = 0.13$, but movie C drops to $z = -0.15$ and is skipped. If the weight on the rating falls from 0.7 to 0.2, the neuron cares much less about ratings: an excellent movie with a rating of 0.9 that no friend recommended now gets $z = 0.18 - 0.4 = -0.22$ and is skipped, although with the original weights it scored $0.63 - 0.4 = 0.23$ and was watched.

A single neuron therefore only multiplies, adds and applies one function. Its whole "opinion" lives in its weights and bias, and training a network means finding good values for every one of them. The power of a network comes from connecting many of these units together.

<Quiz id="q3" />

## Activation functions {#activation}

The activation function looks like a small detail, yet a network cannot do without it. To see why, look at what happens without one.

Suppose a first layer multiplies its input by 2 and adds 1, and a second layer multiplies the result by 3 and adds 4. Feed in 5: the first layer gives $2 \times 5 + 1 = 11$, and the second gives $3 \times 11 + 4 = 37$. A single layer that multiplies by 6 and adds 7 gives $6 \times 5 + 7 = 37$ as well, and it agrees with the two-layer chain on every input, because $3 \times (2x + 1) + 4 = 6x + 7$. Two multiply-and-add steps in a row are always equivalent to one. The same holds for ten layers or a hundred: they flatten into a single step, and the network can only learn rules whose boundaries are straight lines, however deep it looks.

> [!DEFINITION] Activation function
> An **activation function** is the function a neuron applies to its weighted sum $z$ to produce its output. It must be **nonlinear**: its graph must bend somewhere, so that layers stacked one after another cannot be merged into a single multiply-and-add.

With a bend between layers, each layer genuinely transforms what the previous one produced, and depth starts to count. Three activation functions matter most.

**The step function** is the threshold rule from the movie neuron: $f(z) = 1$ if $z \ge 0$ and $f(z) = 0$ otherwise. It behaves like a light switch, either off or on. That all-or-nothing behaviour is a problem for learning. Nudge a weight slightly and the output almost always stays the same; once in a while it jumps from 0 to 1. A learner adjusting the weights gets no hint about which direction improves things, like tuning a radio whose volume knob has only two positions, silent and full.

**The sigmoid** is a smooth version of the step:

$$f(z) = \frac{1}{1 + e^{-z}},$$

where $e$ is a fixed number, about 2.718, that appears throughout mathematics in the same way as $\pi$. Whatever number goes in, the sigmoid's output lands somewhere between 0 and 1. Large negative sums come out close to 0, large positive sums come out close to 1, and a sum of 0 gives exactly 0.5. Where the step is a light switch, the sigmoid is a dimmer: a small change in $z$ always gives a small, predictable change in the output, and that predictability is what lets a training method work out how to adjust each weight.

**ReLU**, short for rectified linear unit, is the simplest of the three: $f(z) = \max(0, z)$. Negative sums become 0, and positive sums pass through unchanged. It acts like a one-way valve that lets positive values flow and blocks negative ones. ReLU is the most widely used activation in modern networks and the default choice in most of them.

| $z$ | Step | Sigmoid | ReLU |
|---|---|---|---|
| −4 | 0 | 0.02 | 0 |
| −2 | 0 | 0.12 | 0 |
| 0 | 1 | 0.50 | 0 |
| 2 | 1 | 0.88 | 2 |
| 4 | 1 | 0.98 | 4 |

![Three small graphs stacked vertically, each plotting the output against z from minus 4 to 4. The step graph is flat at 0 for negative z and jumps to 1 at z equal to 0, with a filled dot at height 1 and an open dot at height 0 above z equal to 0. The sigmoid graph is an S-shaped curve rising from near 0 on the left to near 1 on the right, passing through 0.5 at z equal to 0, with a dashed line at height 1 that the curve approaches. The ReLU graph is flat at 0 for negative z and then rises in a straight line to 4 at z equal to 4.](figures/activations.svg)
*Figure 2. The step, sigmoid and ReLU activation functions. The step jumps, the sigmoid bends smoothly between 0 and 1, and ReLU is zero for negative inputs and the identity for positive ones.*

ReLU has two practical advantages over the sigmoid. The first is cost: computing it takes one comparison, while the sigmoid needs an exponential and a division. The second matters more. A network learns by sending a correction signal backward from the output layer toward the input layer, telling each weight which way to move; the next chapter describes that process. Each sigmoid layer the signal passes through shrinks it, because the curve is nearly flat near 0 and near 1, and a flat curve barely responds to any change. It works like a game of telephone in which each person repeats the message a little more quietly than they heard it: after enough people, the message is inaudible. This is the problem of **vanishing gradients**, and in a deep sigmoid network the earliest layers barely learn. ReLU passes the signal through at full strength wherever its input is positive.

> [!DEFINITION] Vanishing gradients
> **Vanishing gradients** is the problem that the learning signal, travelling backward through many layers, becomes smaller at every layer, so the earliest layers receive almost no correction and learn very slowly.

> [!DEEPER] Going deeper
> The steepness of the sigmoid can be measured. At $z = 0$, where the curve is steepest, the output changes by 0.25 for each unit change in $z$ (for small changes). At $z = 4$ the curve is so flat that the figure drops to about 0.018. The backward signal is multiplied by this steepness at every layer, so even in the best case ten sigmoid layers scale it by $0.25^{10}$, which is about 0.00000095, less than one millionth. For ReLU the steepness is exactly 1 for every positive input, and $1^{10} = 1$.

None of these functions needs special hardware. The step is one comparison. The sigmoid needs an exponential, an addition and a division, all built from the operations of the [ALU](/the-clock-and-the-alu). ReLU is one comparison followed by either passing the number through or replacing it with zero. A neural network is ordinary arithmetic, repeated an enormous number of times.

<Quiz id="q4" />

## One line is not enough: the XOR problem {#xor}

A neuron with two inputs and a threshold divides the possible inputs into two groups. If you plot each input pair as a point on a flat sheet, with $x_1$ across and $x_2$ up, the points where $z$ is exactly 0 form a straight line. The neuron outputs 1 on one side of that line and 0 on the other. One neuron can therefore learn any rule whose two answers can be separated by a single straight line, and no other rule.

Many simple rules pass that test. The [XOR gate](/logic-gates-and-boolean-logic) does not. XOR gives 1 when its two inputs differ and 0 when they are the same:

| $x_1$ | $x_2$ | Inputs | XOR |
|---|---|---|---|
| 0 | 0 | same | 0 |
| 0 | 1 | different | 1 |
| 1 | 0 | different | 1 |
| 1 | 1 | same | 0 |

Put the four input pairs at the corners of a square. The two pairs that give 1, (0, 1) and (1, 0), sit at opposite corners, and the two that give 0, (0, 0) and (1, 1), sit at the other two corners. Any straight line that has both 1-corners on one side also has at least one 0-corner with them. No choice of weights and bias for a single neuron computes XOR.

Marvin Minsky and Seymour Papert gave a rigorous proof of limits like this one in 1969, in their book *Perceptrons*. Their result was widely read as a verdict on neural networks in general, and the disappointment helped bring on a period known as an **AI winter**, during which funding for neural-network research, and faith in it, almost disappeared.

The way out is to use more than one neuron. Two neurons can each draw a line, and a third can combine their answers. Take three threshold neurons, each firing when its sum $z$ is at least 0. The first two, $h_1$ and $h_2$, are called hidden neurons because their outputs are not the final answer; they only feed the third neuron, the output neuron $y$. The next section gives the general name for such a middle group (a hidden layer).

- hidden neuron $h_1$ has $z = x_1 + x_2 - 0.5$, so it fires when at least one input is 1 (it acts as OR);
- hidden neuron $h_2$ has $z = x_1 + x_2 - 1.5$, so it fires only when both inputs are 1 (it acts as AND);
- the output neuron $y$ has $z = h_1 - h_2 - 0.5$, so it fires when $h_1$ is on and $h_2$ is off.

In the table, each row is one input pair $(x_1, x_2)$, and each cell gives the weighted sum of a neuron ($z_1$ for $h_1$, $z_2$ for $h_2$, $z_y$ for $y$), then an arrow, then the neuron's output.

| $(x_1, x_2)$ | $h_1$ | $h_2$ | $y$ |
|---|---|---|---|
| (0, 0) | −0.5 → 0 | −1.5 → 0 | −0.5 → 0 |
| (0, 1) | 0.5 → 1 | −0.5 → 0 | 0.5 → 1 |
| (1, 0) | 0.5 → 1 | −0.5 → 0 | 0.5 → 1 |
| (1, 1) | 1.5 → 1 | 0.5 → 1 | −0.5 → 0 |

The outputs in the $y$ column are exactly XOR. In words, the network computes "at least one, but not both".

![A square with the four input pairs at its corners: (0, 0) at bottom left and (1, 1) at top right are drawn as hollow circles marked 0, and (0, 1) at top left and (1, 0) at bottom right are drawn as filled circles marked 1. Two parallel dashed diagonal lines cross the square, one labelled h1 near the bottom-left corner and one labelled h2 near the top-right corner. The strip between the two lines, which contains both filled circles, is shaded and labelled "output 1".](figures/xor-lines.svg)
*Figure 3. XOR as two lines. Each hidden neuron draws one dashed line; the output neuron answers 1 only in the shaded strip between them, which holds exactly the two corners where XOR is 1.*

Decision trees ran into the same wall in a different form: a single split can only cut along one feature. Trees get past it by adding more splits, and neural networks get past it by adding more layers.

<Quiz id="q5" />

## Layers of neurons {#layers}

A network arranges its neurons in layers, and every layer has a job.

> [!DEFINITION] Input, hidden and output layers
> The **input layer** holds the data, one neuron per input feature (one per pixel, for an image). **Hidden layers** sit in between; nobody looks at their values directly, and they detect patterns of increasing abstraction. The **output layer** gives the network's answer, for example one neuron per possible animal.

> [!DEFINITION] Fully connected and feedforward
> In a **fully connected** (or **dense**) layer, every neuron is connected to every neuron of the next layer, and each connection has its own weight. A **feedforward** network has no loops: every connection points toward the output side, so a number never returns to a layer it has already left. Fully connected feedforward networks are the simplest and most common kind.

Figure 4 shows a small dense network for sorting tiny images into three animals. It has 5 input neurons, a first hidden layer of 4 neurons, a second hidden layer of 3 and an output layer of 3, labelled cat, dog and bird.

![A network drawn in four columns from left to right: 5 input neurons labelled pixel 1 to pixel 5, a first hidden layer of 4 neurons, a second hidden layer of 3 neurons, and 3 output neurons labelled cat, dog and bird. Every neuron in a column is joined by a line to every neuron in the next column. A note under the drawing says that every line carries its own weight.](figures/dense-network.svg)
*Figure 4. A fully connected 5-4-3-3 network. Every line is a weight that training must set, and every neuron after the input layer also has a bias.*

Counting this network's parameters is good practice. Between two layers, each neuron of the first connects to each neuron of the second, so the number of weights is the product of the two layer sizes. Every neuron outside the input layer adds one bias.

| Between | Weights |
|---|---|
| Input (5) and hidden 1 (4) | $5 \times 4 = 20$ |
| Hidden 1 (4) and hidden 2 (3) | $4 \times 3 = 12$ |
| Hidden 2 (3) and output (3) | $3 \times 3 = 9$ |
| Biases, one per non-input neuron | $4 + 3 + 3 = 10$ |
| **Total parameters** | $20 + 12 + 9 + 10 = 51$ |

A common slip is to count the 41 weights and forget the biases. Real networks are far larger than this one: GPT-3, a language model published in 2020, has 175 billion parameters, and the networks behind today's AI assistants are of that size or larger.

<Quiz id="q6" />

## A forward pass by hand {#forward-pass}

Running a network on an input is called a **forward pass**: the numbers enter the input layer, each neuron in turn multiplies and adds, and a prediction comes out of the output layer.

> [!DEFINITION] Forward pass
> A **forward pass** is one run of a network from input to output: every neuron of each layer computes its weighted sum (and activation) from the outputs of the layer before, until the output layer produces the prediction.

The smallest interesting example is a network that forecasts a student's exam result. Its inputs are the hours the student studied, $x_1 = 5$, and the hours they slept, $x_2 = 8$. It has two hidden neurons $h_1$ and $h_2$, and one output $y$. To keep the arithmetic bare, this example has no biases and no activation in the hidden layer; the only decision is a threshold at the very end: predict "pass" if $y$ is above 5.0.

![A network with two input neurons on the left, labelled study 5 and sleep 8, two hidden neurons h1 and h2 in the middle, and one output neuron on the right labelled "Pass?". The lines from the inputs carry the weights 0.5 and 0.4 into h1 and 0.3 and 0.6 into h2. The lines from the hidden neurons carry 0.7 from h1 and 0.2 from h2 into the output. The computed values are written beside the neurons: h1 is 5.7, h2 is 6.3 and the output is 5.25, which is above the threshold 5.0, so the prediction is pass.](figures/forward-pass.svg)
*Figure 5. The student network with its weights on the lines and the values of the forward pass beside the neurons.*

1. **First hidden neuron.** $h_1$ receives study with weight 0.5 and sleep with weight 0.4:
   $$h_1 = 5 \times 0.5 + 8 \times 0.4 = 2.5 + 3.2 = 5.7$$
2. **Second hidden neuron.** $h_2$ receives study with weight 0.3 and sleep with weight 0.6:
   $$h_2 = 5 \times 0.3 + 8 \times 0.6 = 1.5 + 4.8 = 6.3$$
3. **Output.** $y$ receives $h_1$ with weight 0.7 and $h_2$ with weight 0.2:
   $$y = 5.7 \times 0.7 + 6.3 \times 0.2 = 3.99 + 1.26 = 5.25$$
4. **Decision.** 5.25 is above 5.0, so the network predicts a pass.

Notice what decided the answer. The inputs were facts about the student, and the arithmetic was the same multiply-and-add every neuron does. The only things specific to this network were its six weights. Change them and the same student could be predicted to fail. Everything the network "knows" is stored in its weights and biases, which leaves the obvious question of where good weights come from. Finding them is called training, and it is the subject of the [next chapter](/training-neural-networks-cnns-and-rnns).

<Quiz id="q7" />

## What the hidden layers learn {#hidden-layers}

When researchers train a deep network to recognise animals in photos and then look at what makes each hidden neuron respond strongly, they find the hierarchy from the start of this chapter, built by the network itself.

| Layer | Responds to | Examples |
|---|---|---|
| Hidden layer 1 | Edges | Boundaries between light and dark at different angles: horizontal, vertical, diagonal |
| Hidden layer 2 | Shapes | A circle made of many little curved edges; a rectangle made of four straight edges joined at right angles |
| Hidden layer 3 | Parts | Two circles with dark centres (eyes), a triangle (an ear), a small upside-down triangle (a nose) |
| Output layer | Whole animals | Cat: pointed ears, whiskers, small nose. Dog: drooping ears, a snout. Bird: a beak, feathers |

Nobody programmed those detectors. No engineer wrote "look for a diagonal edge" into layer 1 or "two dark circles mean eyes" into layer 3. The network was given labelled photos and a way to reduce its errors, and these features turned out to be the most useful ones for the task. The features a network invents for itself are called its **internal representation**.

> [!DEFINITION] Internal representation
> A network's **internal representation** is the set of features its hidden layers have learned to detect. It is discovered during training from the examples, instead of being designed by a person.

This also explains why depth helps. A network with a single hidden layer can, in principle, imitate almost any rule linking inputs to outputs, but for a task like recognising animals it may need an impractically large number of neurons in that layer. A deep network reuses its work: the edge detectors of layer 1 serve every shape in layer 2, and the shapes serve every part in layer 3. Building complex features from simpler ones takes far fewer neurons than detecting every complex pattern directly from pixels.

You have seen this way of building things before. This series climbed from [transistors](/electricity-and-the-transistor) to [logic gates](/logic-gates-and-boolean-logic), from gates to circuits such as adders and the ALU, from circuits to a whole CPU, and from the CPU to an [operating system](/what-an-operating-system-does), each level using the one below without worrying about its details. A deep network does the same with pictures, climbing from pixels to edges, from edges to shapes, and from shapes to objects. The difference is that people designed the computing stack, while the network found its own levels.

<Quiz id="q8" />

## Exercise: a network with ReLU {#exercise}

A small network has two inputs, $x_1 = 3$ and $x_2 = 2$, two hidden neurons that use ReLU, and one output neuron with no activation.

- Hidden neuron $h_1$ has weights 1 (from $x_1$) and −2 (from $x_2$) and bias 0.
- Hidden neuron $h_2$ has weights 0.5 (from $x_1$) and 1 (from $x_2$) and bias −1.
- The output is $y = 2 \times h_1 + 0.4 \times h_2$.

Compute $y$. Then compute it again with the ReLU removed (each hidden neuron passes its sum on unchanged) and compare.

> [!SOLUTION] Show solution
> 1. Weighted sum of $h_1$:
>    $$z_1 = 1 \times 3 + (-2) \times 2 + 0 = -1$$
> 2. ReLU turns the negative sum into 0, so $h_1 = 0$.
> 3. Weighted sum of $h_2$:
>    $$z_2 = 0.5 \times 3 + 1 \times 2 - 1 = 2.5$$
> 4. ReLU passes the positive sum through, so $h_2 = 2.5$.
> 5. Output:
>    $$y = 2 \times 0 + 0.4 \times 2.5 = 1$$
> 6. Without ReLU, $h_1 = -1$ and $h_2 = 2.5$, so $y = 2 \times (-1) + 0.4 \times 2.5 = -1$.
>
> The activation changed the answer from −1 to 1. ReLU switched $h_1$ off for this input, so the output depended only on $h_2$. For other inputs $h_1$ switches on, and that input-dependent switching is the bend that keeps the layers from collapsing into one multiply-and-add.

## Going further {#going-further}

The next chapter, [Training Neural Networks, CNNs and RNNs](/training-neural-networks-cnns-and-rnns), answers the question this one left open: how a network starts from random weights and adjusts them, little by little, until its predictions are good. For the same ideas written with vectors and matrices, with a forward pass you can run in code, the machine-learning series covers them in [neural nets](/neural-nets-the-talk-of-the-town).
