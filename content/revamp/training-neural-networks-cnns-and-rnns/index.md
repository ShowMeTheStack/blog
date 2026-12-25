---
title: "Training Neural Networks, CNNs and RNNs"
slug: "training-neural-networks-cnns-and-rnns"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a neural network finds its own weights by walking downhill on its error, how backpropagation shares out the blame, and the two designs that read pictures and sentences: convolutional and recurrent networks."
tags: [how-computers-work, neural-networks, gradient-descent, backpropagation, cnn, rnn, deep-learning, beginners]
series: "how-computers-work"
series_order: 40
teaches: [hcw-gradient-descent, hcw-gradient, hcw-learning-rate, hcw-backpropagation, hcw-chain-rule, hcw-cnn, hcw-filter, hcw-feature-map, hcw-parameter-sharing, hcw-rnn, hcw-hidden-state, hcw-lstm, hcw-network-architecture, hcw-deep-learning, hcw-gpu, hcw-dropout, hcw-batch-normalization, hcw-residual-connection, hcw-scaling-laws, hcw-softmax]
mentions: [loss, learning-loop, squared-error, local-minimum, learning-rate-decay, vanishing-gradients, relu, alexnet, imagenet, lenet, gpt-3, transformer]
prerequisites: [neurons-layers-and-activation]
merged_from: []
---

The [previous chapter](/neurons-layers-and-activation) built networks out of artificial neurons: each neuron multiplies its inputs by weights, adds a bias, passes the total through an activation function and hands the result to the next layer. Every weight in those examples was chosen by hand. A network that recognises faces has millions of weights, and nobody could ever choose them one by one. This chapter shows how a network finds its own weights from examples, and then looks at two network designs that made computers good at pictures and at language.

## The learning loop {#learning-loop}

Neural networks learn with the five-step loop that [How Machines Learn](/how-machines-learn#learning) used for simpler models.

1. **Start with random weights.** The untrained network's predictions are garbage.
2. **Predict.** Feed one training example, say a photo, through the network and read its answer.
3. **Measure the error.** Compare the answer with the correct label and turn the difference into one number, the loss.
4. **Adjust.** Change every weight slightly, in the direction that makes the loss smaller.
5. **Repeat.** Return to step 2 with a new example, millions of times.

> [!DEFINITION] Loss
> The **loss** (also called the error or the cost) is one number that says how far the network's predictions are from the correct answers. A loss of 0 means every prediction is perfect. Training tries to make the loss as small as possible.

A common loss for a prediction that is a number is the square of the miss. If the network should say 1.0 and says 0.9, the miss is 0.1 and the loss is $0.1 \times 0.1 = 0.01$. Squaring makes the loss positive whether the prediction is too high or too low, and it makes a big miss count much more than a small one.

The hard part is step 4: with millions of weights, which way should each one turn?

## Walking downhill: gradient descent {#gradient-descent}

Imagine standing on a hillside at night in thick fog. You cannot see the valley, but you can feel which way the ground tilts under your feet. Take a small step downhill, feel again, step again, and sooner or later you reach the bottom of a valley.

Training is that walk. Picture a landscape where every position is one choice of all the weights and the height is the loss those weights produce. The lowest valley holds the best weights. There are far too many weight combinations to look at them all, but the network can measure the slope where it stands.

> [!DEFINITION] Gradient and gradient descent
> The **gradient** tells, for every weight, which way the loss goes up and how steeply. **Gradient descent** is the method of training that repeatedly moves every weight a small step in the opposite direction, downhill, so the loss shrinks.

A single weight shows how this works with real numbers. Take one neuron with one input, equal to 1, a bias of 0.2 and a weight of 0.7. Its output is $0.7 \times 1 + 0.2 = 0.9$, the correct answer is 1.0, so the miss is 0.1 and the loss is 0.0100. To find the slope, the computer can try nudging the weight a little each way and watch the loss:

| Weight | Output | Loss |
|---|---|---|
| 0.69 | 0.89 | 0.0121 |
| 0.70 | 0.90 | 0.0100 |
| 0.71 | 0.91 | 0.0081 |

Raising the weight lowers the loss, so downhill is "up" for this weight. The slope at 0.70 works out to $-0.2$: the minus sign says the loss falls as the weight rises, and the size says how fast. Gradient descent multiplies the slope by a small number, here 0.1, and moves the weight against the slope: the weight goes from 0.70 to 0.72. The next time this example comes along, the output is 0.92 and the loss has fallen to 0.0064. One step made the answer a little better, and training is millions of such small corrections.

Walking downhill takes you to the bottom of *a* valley, which may not be the deepest one in the landscape, so training can settle on weights that are good without being the best possible. Large networks have many valleys nearly as deep as the best, and the weights found in them usually work very well.

> [!DEEPER] Going deeper
> For this neuron the loss is $(w + 0.2 - 1)^2$, a bowl whose lowest point is at $w = 0.8$, where the output is exactly 1.0. The nudges in the table straddle the true slope: from 0.69 to 0.71 the loss falls by $0.0121 - 0.0081 = 0.0040$ over a change of 0.02 in the weight, and $0.0040 \div 0.02 = 0.2$. Calculus gives the slope at any point as $2 \times \text{miss} \times \text{input}$, here $2 \times (0.9 - 1.0) \times 1 = -0.2$. Real networks use the calculus version, because a nudge test needs extra trips through the network for every weight; the [backpropagation section](#backpropagation) shows why that matters.

<Quiz id="q1" />

## The learning rate: how big a step {#learning-rate}

The small number that turned the slope into a step, 0.1 above, is the learning rate, and it decides whether training works at all.

> [!DEFINITION] Learning rate
> The **learning rate** is the size of the steps gradient descent takes: each weight moves by the learning rate times its slope.

The same neuron shows three choices. Start it at a new random weight of 0.2, far from the best value 0.8, and take five steps with each of three learning rates. The table lists the weight after each step, and Figure 1 draws the walks on the loss bowl.

| Step | Rate 0.02 | Rate 0.3 | Rate 1.1 |
|---|---|---|---|
| start | 0.20 | 0.20 | 0.20 |
| 1 | 0.22 | 0.56 | 1.52 |
| 2 | 0.25 | 0.70 | −0.06 |
| 3 | 0.27 | 0.76 | 1.84 |
| 4 | 0.29 | 0.78 | −0.44 |
| 5 | 0.31 | 0.79 | 2.29 |

![Three loss bowls stacked: with a tiny rate the dots creep a short way down one side, with a moderate rate they slide quickly to the bottom, and with a large rate they jump from side to side climbing higher each time.](figures/learning-rates.svg)
*Figure 1. The same bowl walked with three learning rates, starting from weight 0.2.*

- **Too small (0.02).** Every step is safe but tiny. After five steps the loss has only fallen from 0.360 to 0.239; reaching the bottom would take hundreds of steps.
- **Just right (0.3).** The weight slides to 0.79 in five steps, and the loss is almost 0.
- **Too large (1.1).** The first step jumps over the bottom to 1.52, on the far side of the bowl and higher than the start. Each step overshoots by more than the last, so the weight bounces from side to side, the loss grows and training never settles.

In practice training starts with a moderate learning rate and lowers it gradually: far from any valley big strides save time, and near the bottom small steps stop the weights from hopping across it.

<Quiz id="q2" />

## Backpropagation: tracing the blame {#backpropagation}

Gradient descent says what to do with each weight once its slope is known. In a network with several layers, finding the slopes is the hard part: a weight in the first layer affects the output only through every layer after it, so how much of the final error is its fault?

Think of a soup that comes out too salty. The taster can only say "too salty". Working backwards, the cook looks at what went into the pot: a pinch of salt and a cup of stock from a packet that was already salted. Most of the blame lands on the stock and a little on the pinch, so next time the cook uses less stock. Each stage passes blame to the stages that fed it, in proportion to how much they contributed.

> [!DEFINITION] Backpropagation
> **Backpropagation** works out each weight's share of the error. It starts at the output, where the error is measured, and passes the blame backward through the layers, one layer at a time, until every weight in the network has its slope. Gradient descent then uses those slopes to update the weights.

One training step of a network is therefore four steps:

1. **Forward pass:** push the example through the network to get a prediction.
2. **Loss:** compare the prediction with the correct answer.
3. **Backward pass:** run backpropagation from the output back to the first layer.
4. **Update:** move every weight a small step downhill.

The backward pass rests on a rule from calculus called the chain rule, which in plain words is the rule for gears. If the first gear turns the second twice as fast, and the second turns the third three times as fast, then the first turns the third $2 \times 3 = 6$ times as fast. Rates along a chain multiply.

> [!DEFINITION] Chain rule
> The **chain rule** says that when a change passes through several steps, the overall rate of change is the product of the rates of the individual steps. Backpropagation applies it at every layer.

A chain of two weights is enough to see it work. The input is 4. The first weight, 0.5, turns it into a hidden value of 2; the second weight, 1.5, turns that into an output of 3. The correct answer is 4, so the miss is 1 and the loss, the square of the miss, is 1. Figure 2 shows the forward pass going down and the blame coming back up.

![Four boxes stacked from top to bottom: input 4, hidden 2, output 3 and loss 1 with target 4. Green arrows on the left carry values down through multiply by 0.5 and multiply by 1.5. Red arrows on the right carry blame up: minus 2 at the output, minus 4 for the second weight, minus 3 at the hidden value and minus 12 for the first weight.](figures/backprop.svg)
*Figure 2. The forward pass computes the loss; the backward pass multiplies rates from the loss back toward the input.*

The backward pass reads the chain from the bottom:

1. **At the output.** For a squared miss, the loss changes at a rate of $2 \times (3 - 4) = -2$ per unit of output. The minus sign says a larger output would lower the loss.
2. **Second weight.** The output is the hidden value times the second weight, so each unit of the second weight adds 2 to the output. Its blame is $-2 \times 2 = -4$.
3. **Hidden value.** Each unit of hidden value adds 1.5 to the output, so its blame is $-2 \times 1.5 = -3$.
4. **First weight.** Each unit of the first weight adds 4 to the hidden value, so its blame is $-3 \times 4 = -12$.

The first weight carries the largest blame because a change in it is multiplied twice on the way to the output. With a learning rate of 0.01, the update moves the first weight from 0.5 to 0.62 and the second from 1.5 to 1.54. The next forward pass gives a hidden value of 2.48, an output of 3.8192 and a loss of 0.0327, down from 1 after a single step. The result can be checked the slow way: raising the first weight by a tiny 0.001 lowers the loss from 1 to 0.988036, a fall of about 12 times the nudge, as the backward pass said.

The chain rule only works when every step in the network changes smoothly. Multiplying, adding and the usual activation functions do. The step activation from the [previous chapter](/neurons-layers-and-activation) does not: it is flat almost everywhere and then jumps, so its slope is 0 or undefined, and no blame can pass through it. That is one reason trained networks use smooth activations such as the sigmoid, or ReLU, which is smooth except at a single point.

**Why backpropagation matters.** Without it, the computer would find each slope by the nudge test: change one weight, run the whole network again, see what happened to the loss. A network with a million weights would need a million extra runs for every training example. One backward sweep gives the slope of every weight at once, at a cost comparable to the forward pass, and that is what makes training large networks possible.

Even so, training is slow: the two passes are repeated millions or billions of times, which takes days, weeks or months on specialised hardware for a large network. Using the finished network is quick. Everything it learned is stored in its weights, and a prediction is one forward pass that takes a fraction of a second.

<Quiz id="q3" />

## Convolutional networks: filters that slide {#cnn}

The networks so far connect every neuron to every value in the layer before, a layer called *dense* or *fully connected*. For photos that is very wasteful. A small colour photo of 256 by 256 pixels has 65,536 pixels, and each pixel has three numbers for red, green and blue (see [how images are stored as numbers](/bytes-hex-text-and-images)), so the input is $256 \times 256 \times 3 = 196{,}608$ numbers. A first layer of 1,000 neurons, each connected to every input, needs $196{,}608 \times 1{,}000 = 196{,}608{,}000$ connections, about 200 million weights in the first layer alone.

Most of those connections are wasted: a pixel near the top-left corner tells you almost nothing about a pixel near the bottom-right. The patterns that matter in pictures, such as an edge, a patch of fur or the corner of an eye, are small and local, and the same pattern can turn up anywhere in the picture.

> [!DEFINITION] Convolutional neural network
> A **convolutional neural network** (CNN) is a network for images and other grid-shaped data. Instead of connecting every neuron to every pixel, it slides small grids of weights, called filters, across the picture and reuses the same weights at every position.

> [!DEFINITION] Filter
> A **filter** (or kernel) is a small grid of weights, usually 3 by 3 or 5 by 5, that is good at noticing one particular pattern.

At each position the filter multiplies each of its weights by the pixel underneath and adds up the nine products, giving one number. That is exactly what a neuron does, except that this neuron looks only at a small patch. Then the filter slides one pixel along and does it again, across and down the whole picture.

Figure 3 shows a tiny black-and-white image, 5 pixels by 5, where 1 means a lit pixel and 0 a dark one. The second column is lit, so the image is a thin vertical line. The filter has the same row three times: $-1$, 2, $-1$. It rewards a lit middle column and punishes lit side columns, so it is a vertical-line detector.

![On the left a five by five grid of zeros with a column of ones second from the left, with the top-left three by three window outlined. On the right the three by three filter whose rows are minus 1, 2, minus 1. Below, the three by three feature map whose every row reads 6, minus 3, 0, with its top-left cell outlined, and the sum for one row of the window.](figures/convolution.svg)
*Figure 3. A vertical-line filter over a tiny image. The outlined window produces the outlined 6 in the feature map.*

With the filter over the top-left three columns, the line falls under its middle column. Each row of the window gives $0 \times (-1) + 1 \times 2 + 0 \times (-1) = 2$, and the three rows give $2 + 2 + 2 = 6$. Slide the filter one column right and the line falls under its left column: each row gives $1 \times (-1) = -1$, three rows give $-3$. One more column right and the line has left the window, so the result is 0. Every row of the image is the same, so each of the three rows of results reads 6, $-3$, 0.

> [!DEFINITION] Feature map
> A filter's **feature map** is the grid of results it produces as it slides over the picture. Each value says how strongly the filter's pattern is present at that spot. One filter gives one feature map.

The 6 marks the spot where a vertical line sits right in the middle of the window. If the feature map then passes through a ReLU, which turns negative numbers into 0, it reads 6, 0, 0 in every row: "line here, nothing elsewhere".

**Many filters, building up.** A real convolutional layer has many filters, each learning its own pattern and producing its own feature map. A first layer with 32 filters gives 32 feature maps, and its filters typically end up detecting edges at different angles. The next layer combines edges into textures and corners, the one after into shapes such as eyes or wheels, and deeper layers respond to whole objects. Nobody tells the filters what to look for: training sets their weights by gradient descent and backpropagation.

> [!DEFINITION] Parameter sharing
> **Parameter sharing** means one filter uses the same weights at every position in the picture, instead of having separate weights for each position.

Parameter sharing is what keeps a CNN small. A 3 by 3 filter has 9 weights and one bias, 10 numbers in all, whether the picture is 5 pixels wide or 5,000. Because the same weights are used everywhere, a filter that has learned to spot a vertical edge spots it in every corner of the picture. Compare that with the 200 million weights of the dense layer above.

> [!DEEPER] Going deeper
> On a colour picture a filter covers all three colour layers at once, so a 3 by 3 filter has $3 \times 3 \times 3 = 27$ weights plus a bias, 28 numbers. A first layer of 32 such filters has $32 \times 28 = 896$ numbers to learn, compared with the 196,608,000 connections of a dense layer of 1,000 neurons on the same 256 by 256 photo. A convolutional layer is a set of neurons, each wired to a small region, that share their weights; wiring each neuron to a small patch and sharing the weights across positions together make the saving.

Before CNNs, computer vision relied on features that experts designed by hand. In 2012 a CNN called AlexNet, built by Alex Krizhevsky, Ilya Sutskever and Geoffrey Hinton, entered the ImageNet competition, where programs sort photos into 1,000 categories. Its error rate on the test photos (the correct label missing from its top five guesses) was 15.3 percent, against 26.2 percent for the next-best entry. That gap is often named as the start of the modern deep learning boom.

<Quiz id="q4" />

<Quiz id="q5" />

## Recurrent networks: memory for sequences {#rnn}

Text, speech, music and a stock price over time are sequences, and in a sequence order carries meaning. "Sam paid Mia" and "Mia paid Sam" have the same three words and opposite meanings. The meaning of "paid" depends on who comes before it and who comes after.

A network of the kind seen so far takes all its inputs at once, through fixed input slots, with no sense of first, second and third, and it cannot handle a sentence longer than its number of slots.

> [!DEFINITION] Recurrent neural network
> A **recurrent neural network** (RNN) reads a sequence one item at a time. At each step it takes the new item together with a summary of everything it has read so far, produces an output, and passes an updated summary on to the next step.

> [!DEFINITION] Hidden state
> The **hidden state** is that summary: a set of numbers inside the network that carries information from earlier steps to later ones. It is the network's short-term memory.

Figure 4 shows the same network in two ways. Folded up, it is one cell with a loop: its hidden state comes out and goes straight back in at the next step. Unrolled, the loop is drawn out over time. The cell reads "Sam" and passes its memory on; it reads "paid" together with that memory, so it knows who paid; it reads "Mia" with a memory of both earlier words. The same weights are used at every step, which is parameter sharing again, this time across time instead of across a picture.

![Top: one box labelled RNN cell with a word arrow coming in from below, an output arrow leaving at the top and a loop arrow labelled memory going out of its right side and back into its left. Bottom: three copies of the cell side by side reading Sam, paid and Mia from below, each with an output arrow above and memory arrows from each cell to the next.](figures/rnn.svg)
*Figure 4. A recurrent network folded (top) and unrolled over three words (bottom).*

**Memory that fades.** A basic RNN mixes each new word into its hidden state, and every mix dilutes what was there before. In a toy version, the memory keeps half of its old contents at each step and fills the rest with the new word. The table follows the share of the first word still in the memory, next to a memory that keeps 0.99 of itself each step.

| Words later | Keeps half | Keeps 0.99 |
|---|---|---|
| 1 | 0.5 | 0.99 |
| 5 | 0.031 | 0.951 |
| 10 | 0.00098 | 0.904 |
| 50 | almost 0 | 0.605 |

After ten words the first word is down to about one part in a thousand; after fifty it is less than one part in a million billion, gone for all practical purposes. A basic RNN reading "The keys that I left on the kitchen table next to the old radio ... are" has trouble connecting "are" back to "keys" when many words lie in between. Language is full of such long-range links.

> [!DEFINITION] LSTM
> A **long short-term memory** network (LSTM) is an RNN with an extra memory cell, a separate path through time, and learned controls that decide at each step what to write into the cell, what to forget and what to pass on as output.

Sepp Hochreiter and Jürgen Schmidhuber proposed the LSTM in 1997. Because the memory cell is a separate path that the controls can leave alone, information can travel across many steps almost untouched. The last column of the table shows a cell whose forget control keeps 0.99 of its contents per step: after 50 words, 0.605 of the first word's information is still there. The controls are numbers between 0 and 1 that the network learns like any other weight; they are quite different from the [logic gates](/logic-gates-and-boolean-logic) built from transistors earlier in this series.

LSTMs powered much of the progress in translation and speech recognition during the 2010s, until a newer design, the transformer, largely replaced them for language; [the next chapter](/how-chatbots-predict-words) is about it.

> [!DEEPER] Going deeper
> The same fading also strikes training. Backpropagation through a recurrent network runs backward through every step of the sequence, and the blame is multiplied by a factor at each step. When that factor is below 1, the blame for early words shrinks just like the toy memory, so the network barely learns long-range links at all. This is called the vanishing gradient problem. The LSTM's memory cell gives the blame a path where the factor stays close to 1.

<Quiz id="q6" />

## Choosing an architecture {#architecture}

> [!DEFINITION] Architecture
> A network's **architecture** is the pattern of its connections: how many layers, how they are wired and which weights are shared. The architecture builds in assumptions about the data.

The three designs in this chapter suit different kinds of data.

| Architecture | Good for | Key idea |
|---|---|---|
| Dense (fully connected) | Tables of numbers, simple classification | Every neuron connects to every neuron in the next layer |
| Convolutional (CNN) | Photos, video frames, maps and other grids | Small filters slide over the grid and share their weights |
| Recurrent (RNN, LSTM) | Text, speech, sensor readings over time | Items are read in order and a hidden state carries memory |

A CNN assumes that nearby values belong together and that a pattern means the same wherever it appears; an RNN assumes that order matters. When the assumptions match the data, the network learns faster and from fewer examples.

The designs can also be combined. To recognise actions in a video, a CNN can turn each frame into a short list of features ("a hand, a ball, a net"), and an RNN can read those lists frame by frame to decide that someone is shooting a basketball.

Choosing an architecture is much like choosing a [data structure](/data-structures-bugs-and-kinds-of-languages): an array and a linked list can hold the same items, but each makes different jobs easy.

<Quiz id="q7" />

## Deep learning and scale {#scale}

> [!DEFINITION] Deep learning
> **Deep learning** is machine learning with neural networks that have many layers. "Deep" refers to the number of layers.

The first neural networks used only a hidden layer or two, while modern ones can have hundreds or even thousands. The ideas in this chapter are decades old, and three things came together in the 2010s to make them work at this size.

**Data.** The internet supplied billions of photos, trillions of words of text and millions of hours of audio and video. The more varied the training examples, the better a network does on examples it has never seen (see [How Machines Learn](/how-machines-learn#overfitting)).

**Computing power.** Training is mostly multiplying and adding, an enormous number of times, and most of those multiplications do not depend on each other.

> [!DEFINITION] GPU
> A **graphics processing unit** (GPU) is a processor first built to draw video-game graphics. It has thousands of simple cores that each do arithmetic, all at the same time.

A CPU is like one expert accountant who handles complicated tasks quickly, one after another. A GPU is like a hall full of students with calculators, each doing one multiplication at the same moment; for a million independent multiplications, the hall wins easily. A GPU is built from the same transistors and memory as any other chip, arranged differently.

**Better designs and tricks.** Several ideas made deep networks trainable:

- The ReLU activation keeps the blame from shrinking as it flows backward through many layers, the vanishing gradient problem that had blocked deep networks.
- **Batch normalisation** rescales the numbers flowing into each layer to a steady range during training, which keeps training stable.
- **Dropout** switches off a random selection of neurons at each training step, so the network cannot lean on any single neuron and memorises its training examples less.
- **Residual connections** let a layer's input skip past it and be added to its output, so the signal and the blame survive a trip through hundreds of layers.

**How big the networks became.** Each weight or bias is one parameter.

| Network | Year | Parameters |
|---|---|---|
| LeNet (handwritten digits) | 1998 | 60,000 |
| AlexNet (photos) | 2012 | 61 million |
| GPT-2 (text) | 2019 | 1.5 billion |
| GPT-3 (text) | 2020 | 175 billion |
| GPT-4 (text) | 2023 | not published |

Every parameter is a number stored in memory. Stored as a 32-bit number, each takes 4 bytes, so the 175 billion parameters of GPT-3 occupy $175 \times 10^{9} \times 4 = 700 \times 10^{9}$ bytes, about 700 GB. That is the memory of nearly 44 laptops with 16 GB each, before any of the arithmetic of training starts. Training models of this size takes thousands of GPUs running for months and uses a great deal of electricity.

Researchers also found that language models improve smoothly and predictably as parameters, data and computing grow together. These regularities are called **scaling laws**, and they explain the race to build ever larger models: scale alone often brought large jumps in what the models could do.

<Quiz id="q8" />

## From photo to "dog" on your phone {#photo-to-dog}

Most of this series comes together when you point a phone at a dog and a photo app labels it.

1. **The camera captures the light.** Its sensor turns the light on each pixel into numbers, stored in binary in memory.
2. **The model is loaded.** The [operating system](/what-an-operating-system-does) loads the app and its trained model, a file holding millions of weights, from storage into memory.
3. **The forward pass runs.** The pixel numbers enter the input layer, and the CPU and GPU (or a chip made for neural networks) carry out the multiplications layer by layer, many in parallel.
4. **The layers find features.** The first convolutional layers respond to edges and textures, the middle layers to shapes and parts, and the deepest layers to features such as floppy ears, a wet nose and a wagging tail.
5. **Scores become probabilities.** The last layer gives one raw score per category. A final step called softmax turns the scores into probabilities, and the category with the highest probability wins.
6. **The app shows the answer.** The app draws "Dog" on the screen.

The raw scores are sums of products: they can be negative and need not add up to 1, so they are not probabilities until softmax converts them.

> [!DEFINITION] Softmax
> **Softmax** turns a list of raw scores into probabilities: every result is positive, the results add up to 1, and a higher score always gets a higher probability.

Softmax raises a fixed number, $e \approx 2.718$, to the power of each score, which makes every value positive and stretches the gaps between large scores, then divides each result by their total. Suppose the network's scores are 4.0 for dog, 1.0 for cat, 0.5 for fox and $-1.0$ for horse.

| Class | Score | $e^{\text{score}}$ | Chance |
|---|---|---|---|
| dog | 4.0 | 54.60 | 92.0% |
| cat | 1.0 | 2.72 | 4.6% |
| fox | 0.5 | 1.65 | 2.8% |
| horse | −1.0 | 0.37 | 0.6% |

The powers add up to 59.33, and dividing each by 59.33 gives the last column, which adds up to 100%. The app reports a dog. All six steps finish in a fraction of a second, because the slow part, finding the weights, happened long before, on someone else's computers.

## An exercise: the filter turned on its side {#exercise}

Turn the vertical-line filter of Figure 3 on its side. Its top row is now $-1, -1, -1$, its middle row 2, 2, 2 and its bottom row $-1, -1, -1$. Slide it over the same 5 by 5 image with the vertical line in the second column. What feature map does it produce? What would it produce on the same line lying flat, with the second row lit instead?

> [!SOLUTION] Show solution
> 1. Look at any window that contains part of the line. The line covers one column of the window, three pixels, one in each row of the filter.
> 2. Those three pixels meet the weights $-1$, 2 and $-1$, so they contribute $-1 + 2 - 1 = 0$. Every other pixel is 0. Every window therefore gives 0, and the whole feature map is 0: the horizontal-line detector does not respond to a vertical line at all.
> 3. On the flat line in the second row, a window covering the top three rows has the line in its middle row: three lit pixels times 2 gives 6 in every position, so the top row of the feature map is 6, 6, 6.
> 4. One row lower, the line falls under the filter's top row: $3 \times (-1) = -3$. Lower again, the line has left the window, giving 0. The feature map reads 6, 6, 6 on top, then $-3, -3, -3$, then 0, 0, 0: the same pattern as Figure 3, turned on its side.

## Going further {#going-further}

The machine-learning series covers this material at full depth, with the mathematics and working code: [gradient descent and its faster cousins](/gradient-descent-and-optimizers), [neural networks and backpropagation](/neural-nets-the-talk-of-the-town), [convolutional networks](/cnns-the-eyes-of-ml) and [recurrent networks and LSTMs](/rnns-neural-nets-in-time). In this series, [the next chapter](/how-chatbots-predict-words) turns to language: how chatbots predict the next word, and the attention mechanism that let transformers replace the RNN.
