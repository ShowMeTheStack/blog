---
title: "How Chatbots Predict Words: Attention, Transformers and LLMs"
slug: "how-chatbots-predict-words"
date: "2026-12-24"
updated: "2026-12-24"
description: "A chatbot writes by guessing the next piece of text again and again. This chapter follows that idea from simple word-pair counting to attention, the Transformer, tokens, embeddings, and the training that turns a large language model into an assistant."
tags: [how-computers-work, language-models, attention, transformers, tokens, embeddings, llm, chatbots]
series: "how-computers-work"
series_order: 41
teaches: [hcw-language-model, hcw-markov-text-model, hcw-long-range-dependency, hcw-attention, hcw-transformer, hcw-encoder-decoder, hcw-tokens, hcw-embeddings, hcw-llm-training, hcw-next-token-generation, hcw-sampling-temperature, hcw-fine-tuning-and-rlhf]
mentions: [autocomplete, recurrent-neural-network, gpt, backpropagation, softmax]
prerequisites: [distributions-and-markov-chains, training-neural-networks-cnns-and-rnns]
merged_from: []
---

Start typing a message on your phone and three suggested words appear above the keyboard. Type "See you at the" and the phone might offer "station", "park" or "office". Tap one and three new suggestions appear for the word after that. 
A chatbot such as ChatGPT, Claude or Gemini works on the same principle. When it answers a question, it is choosing the next small piece of text, adding it to what it has written so far, and choosing again. What separates the two is the quality of the guessing, and this chapter builds it up one idea at a time: counting which words follow which, attention, the Transformer, tokens, embeddings, and the training that turns a word-guesser into an assistant.

## Language as prediction {#prediction}

Your keyboard does not understand your plans; it has no idea what a station or a meeting is. What it has is a record of how people write. It was trained on a very large number of sentences written by people, and in those sentences "See you at the" is often followed by "station" or "park" and almost never by "volcano". The keyboard turns those observations into a ranking and shows you the top few.

> [!DEFINITION] Language model
> A **language model** is a program that gives a probability to every word that could come next after a piece of text. The task of predicting the next word from the words before it is called **language modelling**.

A probability, as [the probability chapter](/probability-for-everyone) explained, is a number between 0 and 1 that says how likely something is. So the output of a language model is a list of words with a share next to each one, and the shares add up to 1. A good model gives a large share to "station" after "See you at the" and a tiny share to "volcano". A language model gives how likely each option is, such as 0.40 for "station", and leaves the choice of one word to a later step.

The idea is old. Claude Shannon, who founded the mathematics of information, was already measuring how well people and simple programs could predict the next letter of English text in 1951. What changed in recent years is the size of everything around the idea: much bigger models, far more text to learn from, and enormous amounts of computing power. That growth in size produced a change in kind. Early models could suggest a plausible next word. Modern ones keep a whole paragraph on topic, follow a conversation over many turns, and write working computer programs, all by predicting one piece at a time.

<Quiz id="q1" />

## Guessing from the last word {#markov}

The simplest language model is the Markov chain from [the chapter on distributions and Markov chains](/distributions-and-markov-chains). There, the next state depended only on the current state. Applied to text, the "state" is the last word, and the model picks the next word according to how often each word followed it in the training text.

To see one at work, take a tiny library of 13 short sentences about a cat, a dog and a house, the sort of thing found in a first reading book. Count every time the word "the" appears and write down the word right after it. The word "the" appears 20 times, and the followers are:

| Word after "the" | Times seen | Share |
|---|---|---|
| cat | 6 | 0.30 |
| dog | 5 | 0.25 |
| house | 4 | 0.20 |
| end | 3 | 0.15 |
| mat | 2 | 0.10 |

Each share is the count divided by 20; for example, 6 out of 20 is 0.30. That table is the whole "knowledge" of the model about the word "the". A model built this way is often called a word-pair model, because it only ever looks at pairs of neighbouring words. To write a sentence, it starts with "the", rolls a weighted die that lands on "cat" 30% of the time, "dog" 25% of the time and so on, then looks up the table for the word it just wrote and rolls again. It stops when it rolls a full stop.

This model produced the following sentence from the tiny library:

> the cat saw the cat ran into the dog slept by the mat.

Every neighbouring pair in it ("the cat", "cat saw", "saw the", "cat ran", "ran into" and so on) appears somewhere in the library, so each step looks reasonable. The sentence as a whole is nonsense, and it never appears in the library. A word-pair model is locally fine and globally lost, because it forgets everything except the last word. Looking at the last two or three words helps a little, but the problem stays.

### When the clue is far away {#far-clues}

Consider this sentence, a version of a famous puzzle among AI researchers:

> The trophy didn't fit in the bag because it was too big.

What does "it" mean? The trophy, of course: a big trophy will not go into a bag. Now change one word:

> The trophy didn't fit in the bag because it was too small.

This time "it" means the bag. The grammar is the same and the distances are the same. In the first sentence, "it" is 7 words after "trophy" and 2 words after "bag", and a model that looks only at the last word or two before "it" sees "because it" both times. The deciding clue is the word "big" or "small" at the end, together with what the reader knows about trophies and bags. Understanding requires the whole sentence, and in real writing it often requires the whole paragraph.

> [!DEFINITION] Long-range dependency
> A **long-range dependency** is a link between two words that sit far apart in a text, such as a pronoun and the noun it refers to several words earlier.

Neural networks offered a way forward. A **neural language model** keeps the Markov chain's goal (predict the next word) but replaces the counting table with a neural network that learns patterns from data, and it can take all the earlier words into account, however far back they are. Many early neural language models were recurrent neural networks (RNNs), from [the previous chapter](/training-neural-networks-cnns-and-rnns), which read a sentence one word at a time and carry a running memory forward. That memory has a weakness. Each new word overwrites part of it, so by the time an RNN reaches the fortieth word of a long sentence, what it learned from the first word has faded. Researchers wanted a model that could reach back to any word directly, without passing the information along a chain of steps.

<Quiz id="q2" />

## Attention: letting every word look at every other word {#attention}

A 2017 paper by a group of Google researchers carried a bold title: "Attention Is All You Need". The idea at its centre, attention, changed how language models are built.

Think about how you read a hard paragraph with a highlighter. When you reach a word that depends on something earlier, your eyes jump back to the part that matters and you mentally highlight it. You do not reread every word with equal care; you pick out the few that explain the one in front of you. Attention does the same thing with numbers. For each word in the text, the model weighs all the other words at once and decides which of them help explain it.

> [!DEFINITION] Attention and attention weights
> **Attention** is a method that lets a model, for each word it is processing, focus on the parts of the text that are most relevant to that word. The amounts of focus are the **attention weights**: one number for each other word, saying how much that word matters for the current one. The weights are between 0 and 1 and add up to 1.

Take the sentence "The dog didn't chase the ball because it was too tired." While the model works on the word "it", it compares "it" with each of the other 10 words and gives each a relevance score. In this example the scores add up to 50, and each weight is a word's score divided by 50:

| Word | Score | Weight |
|---|---|---|
| The | 1 | 0.02 |
| dog | 30 | 0.60 |
| didn't | 1 | 0.02 |
| chase | 1 | 0.02 |
| the | 1 | 0.02 |
| ball | 4 | 0.08 |
| because | 1 | 0.02 |
| was | 1 | 0.02 |
| too | 1 | 0.02 |
| tired | 9 | 0.18 |

The weights add up to 1.00. The word "dog" gets 0.60 of the attention, because it is the thing that can be tired. The word "tired" gets 0.18, because it is the clue that decides the meaning. The ball gets a little (0.08), since a ball is the other candidate, and the remaining words get almost nothing. The model then builds its understanding of "it" mostly out of "dog", with a dash of "tired". Change "tired" to "fast" ("because it was too fast") and a trained model shifts most of the weight to "ball".

![The words of the sentence "The dog didn't chase the ball because it was too tired" listed from top to bottom, with the word "it" marked as the word being processed. Beside each other word is a horizontal bar whose length is its attention weight. The bar for "dog" is longest at 0.60, "tired" is next at 0.18, "ball" has 0.08 and each remaining word has a short bar of 0.02.](figures/attention.svg)

*Figure 1. The attention weights from "it" to every other word. Long bars mark the words the model leans on to understand "it".*

![Two copies of the sentence "The trophy didn't fit in the bag because it". In the top copy, labelled word-pair model, a single short arrow reaches back from "it" to "because". In the bottom copy, labelled attention, arrows reach back from "it" to every earlier word, with the arrow to "trophy" drawn thickest.](figures/context.svg)

*Figure 2. A word-pair model sees only the word just before the gap. A model with attention can connect the gap to any earlier word, however far back it is.*

Two things make attention different from an RNN's memory. First, attention looks at all the positions at once. It does not read left to right, and nothing is forgotten because it is far away. Second, distance does not matter: a word right next to "it" and a word 50 words back are equally easy to reach. In Figure 2, this is why the attention row has arrows to every earlier word while the word-pair row has only one.

Attention was not completely new in 2017. Since 2014, translation systems had used attention as an extra helper on top of an RNN, which still read the words one by one. The radical claim of the 2017 paper was that the step-by-step reading could be dropped altogether, and a model built only from attention (plus some ordinary neural-network layers) would work better. That model is the Transformer.

> [!DEEPER] Going deeper
> In a real model the scores are not hand-picked. Each word's embedding (a list of numbers, explained [below](#embeddings)) is turned into a "query" that asks what the word is looking for and a "key" that advertises what the word offers. The score between two words measures how well one word's query matches the other's key. The scores are then turned into weights with a rule called **softmax**, which makes every weight positive and the total exactly 1, and which favours the high scores more strongly than plain division does. Real models also run several attention calculations side by side, called heads, so one head can track pronouns while another tracks which adjective goes with which noun. The machine-learning series works through all of this in [attention and Transformers](/attention-and-transformers).

<Quiz id="q3" />

## The Transformer {#transformer}

The **Transformer** is the design for a neural network that the 2017 paper introduced, with attention at its core. Nearly every well-known chatbot model today, including the GPT models behind ChatGPT, Meta's Llama, Google's Gemini and Anthropic's Claude, is built on it. Three ideas make it work.

**Self-attention.** Each word of the input looks at all the other words of that same input, as "it" did in the example. The prefix "self" means the words are attending to their own sentence.

**Parallel processing.** An RNN reading a passage of 1,000 words must take 1,000 steps one after another, because each step needs the memory left by the step before. A Transformer layer handles all 1,000 words at the same time, since each word's attention can be worked out without waiting for the others. Graphics processors, with thousands of small calculators working side by side, are built for this kind of work, so Transformers train much faster than RNNs on the same hardware. That speed is what made training on enormous amounts of text practical.

**Stacked layers.** A Transformer repeats the same kind of layer many times, each one taking the output of the one below. An editorial team is a good picture. The first reader fixes spelling and checks which adjective goes with which noun. The next one checks that each sentence says what it means. A later one checks the argument of the whole article and whether it stays on topic. Early layers of a Transformer tend to capture simple relations between nearby words, and deeper layers capture more abstract ones, such as the topic or how an argument is built. It is the same pattern that [image networks](/training-neural-networks-cnns-and-rnns) show, from edges to shapes to whole objects.

### Encoders and decoders {#encoder-decoder}

The original Transformer was built for translation and has two halves.

> [!DEFINITION] Encoder and decoder
> The **encoder** reads the whole input and builds a representation of its meaning. The **decoder** produces the output one word at a time, guided by the encoder's representation and by the words it has already written.

Each half is a stack of identical layers; the 2017 paper used 6 in each. An encoder layer does self-attention and then passes each word through a small feed-forward network (an ordinary neural network of the kind from [the neurons chapter](/neurons-layers-and-activation)). A decoder layer has three parts: masked self-attention, in which each output word may look only at the output words before it (the later ones have not been written yet); cross-attention, in which the output words look at the encoder's representation of the input; and a feed-forward network.

![A diagram drawn from top to bottom. The English input "How are you?" enters an encoder box containing self-attention and feed-forward, marked as repeated six times. An arrow carries the encoder's output into the side of a decoder box containing masked self-attention, cross-attention and feed-forward, also repeated six times. The decoder's output is the French sentence "Comment allez-vous ?".](figures/transformer.svg)

*Figure 3. The original Transformer. The encoder reads the English sentence; the decoder writes the French one, consulting the encoder through cross-attention.*

To translate "How are you?" into French, the encoder reads all three English words at once. The decoder then writes "Comment", looks back at the encoder's representation and at "Comment" to choose "allez", and continues until it writes "Comment allez-vous ?" followed by a signal that it is finished.

Most modern chatbot models keep only the decoder. They treat the whole conversation, your question and everything written so far, as one long piece of text to be continued. With no separate input to translate, there is no need for an encoder or for cross-attention, and the design becomes a tall stack of decoder layers. This decoder-only design turned out to work remarkably well.

<Quiz id="q4" />

## Tokens: the pieces a model reads {#tokens}

So far we have talked about words, but a language model reads something slightly different.

> [!DEFINITION] Token
> A **token** is one of the small pieces of text that a language model reads and writes. A token can be a whole word, a piece of a word, or a punctuation mark. A program called a **tokenizer** cuts text into tokens and gives each token a number, its token ID.

Watch a small tokenizer, with a made-up list of pieces, cut the sentence "The unhappy kitten didn't sleep." It finds the longest piece in its list that matches the start of each word, then continues with whatever is left:

| Token | ID |
|---|---|
| The | 791 |
| un | 403 |
| happy | 6239 |
| kitten | 21917 |
| didn | 1764 |
| 't | 83 |
| sleep | 4071 |
| . | 13 |

The sentence has five words and a full stop but 8 tokens. Common words such as "The" and "kitten" are single tokens, while "unhappy" is split into "un" and "happy", and "didn't" into "didn" and "'t". Real tokenizers work the same way with a much bigger list: the one built for GPT-2 has 50,257 pieces. A typical sentence comes out as about 10 to 30 tokens.

Why not give every word its own token? Because there are too many words, and new ones appear all the time. Pieces can be reused. Once the tokenizer has "un", "help" and "ful", it can spell "unhelpful" as un + help + ful even if that word never appeared in its training text. "Kittens" becomes kitten + s and "sleepless" becomes sleep + less. A real tokenizer might cut "understanding" into "under" and "standing" in the same way. The model can work with words it has never seen by assembling familiar parts.

Two warnings are in order. First, tokens are not letters. In [the chapter on text and images](/bytes-hex-text-and-images) every character had its own code, so a program could look at each letter. A language model receives the single token number for "kitten" and has no access to its letters. This is why chatbots sometimes stumble on questions such as how many times a letter appears in a word. Second, a token ID is only a label, like a locker number. ID 21917 is not "bigger" or "more important" than ID 403, and IDs that are close together mean nothing. To work with meaning, the model needs something else.

<Quiz id="q5" />

## Embeddings: meaning as a place on a map {#embeddings}

Each token ID is turned into an embedding before the model does anything else with it.

> [!DEFINITION] Embedding
> An **embedding** is a list of numbers that places a token at a point in a "meaning space", so that tokens used in similar ways end up near each other.

The lists are long: hundreds or thousands of numbers per token. The largest GPT-3 model used 12,288. Nobody can draw a space with that many directions, so Figure 4 shows a toy version with just two numbers per word, which makes each word a point on an ordinary map.

![Two framed maps. In the top map the words cat, kitten and dog sit close together near the top left, and Paris, London and Rome sit close together near the bottom right. In the bottom map four points form a rectangle: man at the bottom left, woman above it, king at the bottom right and queen above king. Two parallel arrows of equal length run from man to woman and from king to queen.](figures/meaning-map.svg)

*Figure 4. A toy meaning space with two numbers per word. Related words form neighbourhoods (top), and a direction such as "from man to woman" can carry a meaning (bottom).*

In the top map, "cat" sits at (2, 8) and "kitten" at (3, 9). They are 1.4 units apart, while "cat" and "Paris" are 8.5 units apart. The model was never told that cats and kittens are related. During training, the embeddings start as random numbers and are adjusted, step by step, so that the model predicts better. Words that appear in similar sentences ("the ___ purred") turn out to be useful in similar ways, so they drift near each other, and cities end up in a different neighbourhood from small animals.

Directions carry meaning too. In the bottom map, the step from "man" to "woman" goes straight up by 5, and so does the step from "king" to "queen". Start at king (7, 2), take away man (2, 2) and add woman (2, 7), and you land on (7, 7), which is exactly where queen is. Researchers found this effect in real embeddings in 2013: king minus man plus woman lands close to queen. Nobody programmed it. It emerged from training on text in which kings and queens, men and women, are written about in parallel ways.

This is what attention works with. When the model compares "it" with "dog" in the earlier example, it compares their embeddings, the points in meaning space.

<Quiz id="q6" />

## Large language models and how they are trained {#llms}

We now have all the parts of a modern chatbot model.

> [!DEFINITION] Parameter and large language model
> A **parameter** is one number inside a neural network that is learned during training: a weight on a connection, or one number of an embedding. A **large language model**, or **LLM**, means a Transformer with billions of parameters that has learned, from an enormous collection of writing, to guess the next token.

"Large" describes both how many parameters the model has and how much text it learns from. A small language model might hold a few million parameters. OpenAI's GPT-2 of 2019 held 1.5 billion, and its successor GPT-3 arrived a year later with 175 billion, about 117 times as many. To get a feeling for that size: reading out GPT-3's parameters at one number per second, day and night, would take about 5,545 years. Today's biggest models go further still, into the hundreds of billions and beyond. The training text comes from books, websites, news articles, forums, encyclopedias and computer code. GPT-3 was trained on about 300 billion tokens, roughly the text of millions of books.

Training repeats a simple loop:

1. Take a stretch of real text, cut into tokens.
2. Show the model the tokens up to some point and ask it to predict the next one.
3. Compare its prediction with the token that actually comes next.
4. Measure how wrong the prediction was. This measure is called the **loss**.
5. Use backpropagation, from [the previous chapter](/training-neural-networks-cnns-and-rnns), to nudge every parameter a tiny amount in the direction that would have made the loss smaller.
6. Repeat, billions of times, over the whole training text.

For example, the training text contains "The dog slept on the sofa". The model sees "The dog slept on the" and must predict the next token. Early in training it gives "bed" a share of 0.45 and "sofa" only 0.05. The right answer got a small share, so the loss is high. Backpropagation adjusts the parameters so that next time, in a similar sentence, "sofa" gets a bit more (perhaps 0.08). Each single nudge is tiny. Billions of them, across every kind of text, are what teach the model grammar, facts about the world, patterns of reasoning and styles of writing, all from the one goal of predicting the next token.

> [!DEEPER] Going deeper
> The usual loss for this task is the **cross-entropy**: the negative of the natural logarithm of the share the model gave the right token. When "sofa" gets 0.05 the loss is 3.00; at 0.08 it falls to 2.53; and a confident correct guess of 0.9 costs only 0.11. A perfect guess of 1 would cost 0. The logarithm punishes a near-zero share for the right answer very heavily, which pushes the model to leave some share for every token.

The name GPT spells out this recipe. It stands for **Generative Pre-trained Transformer**. Generative means it produces text. Pre-trained means it first learns from a huge general collection of text before being shaped for any particular job. Transformer is the design. GPT models are decoder-only: your input and the model's output are one sequence, and each token is predicted from all the tokens before it.

## Writing a reply one token at a time {#generation}

At every step, an LLM's output is a share for every token in its list, tens of thousands of them. The shares are all positive and add up to 1; a final step at the end of the network, called softmax, makes sure of that by turning the network's raw scores into positive shares that add up to 1. To keep the arithmetic small, imagine that after "See you at the" only four words have any real chance: station with 0.40, park with 0.30, office with 0.20 and cafe with 0.10. (In a real model, a word like "volcano" would also get a share, but a tiny one, such as 0.0001.)

![At the top, a bar chart of the shares for the word after "See you at the": station 0.40, park 0.30, office 0.20 and cafe 0.10. Below it, a loop of three boxes, predict, choose and append, connected by arrows in a circle.](figures/generation.svg)

*Figure 5. The model predicts shares for the next token, one token is chosen, and it is appended to the text before the loop runs again.*

Writing a reply is a loop of three steps:

1. **Predict**: run the model on the text so far to get the shares for the next token.
2. **Choose**: pick one token.
3. **Append**: add it to the end of the text, and go back to step 1 with the longer text.

Starting from "See you at the", the first lap might choose "station". The second lap runs the whole model again on "See you at the station" and might choose "at", the third chooses "noon", and the fourth chooses a full stop. The loop ends when the model produces a special stop token that means "the reply is finished". There is no plan or outline written in advance; every reply, however long, grows one token at a time.

Compare this with the training loop. Training changes the parameters and keeps the text fixed. Generation keeps the parameters frozen and grows the text.

### Why the same question gets different answers {#sampling}

In the "choose" step the model does not have to take the top token. Usually it **samples**: it rolls a weighted die, so "station" comes up 40% of the time, "park" 30% of the time and so on. A simulation of 1,000 such rolls with the shares above gave station 398 times, park 308 times, office 190 times and cafe 104 times, close to the shares, as expected. If you ask a chatbot the same question twice, an early roll may come out differently, and from then on every later prediction is based on different text, so the two replies drift apart. This is deliberate: it makes the writing less repetitive.

> [!DEFINITION] Temperature
> **Temperature** is a dial that changes how adventurous the sampling is. A low temperature sharpens the shares, so the most likely token wins almost every time. A high temperature flattens them, giving less likely tokens more of a chance.

The table shows what the dial does to the four shares from the example. Temperature 1 leaves the shares as the model predicted them; 0.5 is a low setting and 2 a high one.

| Word | at 0.5 | at 1 | at 2 |
|---|---|---|---|
| station | 0.53 | 0.40 | 0.33 |
| park | 0.30 | 0.30 | 0.28 |
| office | 0.13 | 0.20 | 0.23 |
| cafe | 0.03 | 0.10 | 0.16 |

At the low setting, "station" now wins more than half the time and "cafe" almost never; at the high setting the four options are much closer together. (The column for 0.5 adds to 0.99 only because each share is rounded.) A low temperature suits a summary of a legal contract, where you want the most likely, careful wording every time. A higher temperature suits brainstorming names for a new bakery, where surprise is welcome. Turn it up too far, though, and the text starts to wander off topic, because unlikely tokens keep getting chosen and each one pulls the next prediction further away.

> [!DEEPER] Going deeper
> Temperature divides the network's raw scores by the temperature before the softmax. For shares that came from a softmax, that is the same as raising each share to the power 1 divided by the temperature and then rescaling so they add up to 1 again. At temperature 0.5 each share is squared: 0.40 becomes 0.16, park's 0.30 becomes 0.09, and so on, and dividing by their new total gives the column for 0.5 in the table. Temperature 0 is taken to mean "always pick the top token", which is called greedy decoding.

<Quiz id="q7" />

## From raw model to helpful assistant {#assistant}

A model that has only been pre-trained is a superb text continuer, but a poor assistant. Ask it "What is the capital of France?" and it might continue with three more quiz questions, because that is how such a line often continues on the web. Turning it into a chatbot takes two more phases of training.

**Pre-training** is the first phase, the next-token training described above, on a huge general collection of text. It is by far the most expensive part: it keeps thousands of specialised processors busy for weeks or months.

**Fine-tuning** is the second phase. The pre-trained model is trained further, on a much smaller, carefully prepared collection of example conversations, written or checked by people. These teach the model to follow instructions, give clear and direct answers, and refuse harmful requests.

**Reinforcement learning from human feedback (RLHF)** is the third phase. It uses the reward idea from [the chapter on more ways machines learn](/more-ways-machines-learn). The model writes several different answers to the same question, say four. People rank them from best to worst. The model is then adjusted so that answers like the highly ranked ones become more likely and answers like the poorly ranked ones less likely. RLHF teaches qualities that are hard to write down as rules, such as being helpful without padding the answer and honest without dodging the question.

RLHF does not make a model safe or truthful. People reward answers that sound good, so a model can learn to sound confident instead of learning to be right. Users keep finding "jailbreaks", cleverly worded requests that get a model to do what its training was meant to prevent. Making sure a powerful model reliably does what its makers and users intend, known as the alignment problem, is still unsolved.

<Quiz id="q8" />

## A temperature to try by hand {#exercise}

A model gives three words the shares 0.50, 0.30 and 0.20. Set the temperature to 0.5: square each share, then divide each square by the total of the squares. Which word gains, and which words lose?

> [!SOLUTION] Show solution
> 1. The squares are 0.25, 0.09 and 0.04.
> 2. Their total is 0.38.
> 3. Dividing each square by 0.38 gives 0.66, 0.24 and 0.11. These add up to 1.01 only because each is rounded.
> 4. The favourite gains, from 0.50 to 0.66, and the other two words lose. A low temperature always helps the most likely word. At a very high temperature the opposite happens: the three shares move closer and closer to one another.

## Going further {#going-further}

The next chapter, [What AI Can and Cannot Do](/what-ai-can-and-cannot-do), asks what these models are actually good at, where they fail, and what their size and their use mean for the rest of us. If you want to see the arithmetic of attention with real queries, keys and softmax, the machine-learning series covers it in [attention and Transformers](/attention-and-transformers), after building the networks underneath in [neural nets](/neural-nets-the-talk-of-the-town).
