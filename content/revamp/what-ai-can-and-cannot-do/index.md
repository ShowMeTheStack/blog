---
title: "What AI Can and Cannot Do"
slug: "what-ai-can-and-cannot-do"
date: "2026-12-24"
updated: "2026-12-24"
description: "Chatbots write, translate and explain remarkably well, yet they also invent facts, lose the start of long chats and miscount letters. This chapter covers their strengths and limits, the image, voice and video generators, how big and costly the models are, and what they mean for work, fairness and trust."
tags: [how-computers-work, llm, hallucination, context-window, retrieval, diffusion, generative-ai, ai-ethics, bias]
series: "how-computers-work"
series_order: 42
teaches: [hcw-llm-strengths, hcw-hallucination, hcw-retrieval-and-tools, hcw-context-window, hcw-llm-reasoning-limits, hcw-prompting-habits, hcw-generative-ai, hcw-diffusion-model, hcw-voice-cloning, hcw-multimodal-model, hcw-model-size-and-cost, hcw-gpu, hcw-ai-societal-impact, hcw-deepfake, hcw-ai-bias-and-fairness, hcw-whole-stack]
mentions: [gpt-3, stochastic-parrots, dall-e, stable-diffusion, text-to-speech, data-centre-energy, transparency, accountability]
prerequisites: [how-chatbots-predict-words]
merged_from: []
---

[The previous chapter](/how-chatbots-predict-words) showed how a chatbot writes: it predicts the next token, appends it to the text and predicts again, with a Transformer that learned from a vast library of human writing. That one mechanism lets it draft a cover letter or translate a menu, and it also explains why it sometimes recommends a book nobody wrote, loses track of a long conversation or miscounts the letters in a word. This chapter looks at both sides, then at image, voice and video generators, at how large and costly these systems are, and at what they mean for work, fairness and trust.

## What language models do well {#strengths}

A modern large language model handles a surprising range of jobs, and nobody programmed any of them separately. It can:

- write essays, stories, poems and emails in whatever tone you ask for;
- answer questions about history, science, cooking or grammar;
- translate between dozens of languages;
- summarise a long report in a few paragraphs;
- write computer programs and find mistakes in them;
- brainstorm names, plans and arguments;
- hold a conversation that stays on topic over many turns.

All of these are one activity. An email, a translation and a program are each a piece of text that tends to follow the request in front of the model, and in training the model saw millions of requests followed by good responses. Its output reads as if a knowledgeable person wrote it. That impression is accurate about the style and only sometimes accurate about the content.

## Patterns without understanding {#understanding}

Ask a chatbot at what temperature water boils at sea level and it says 100 degrees Celsius. The answer is right, and it is natural to conclude that the model knows a fact about water. What the model actually learned is that in human writing the tokens for "water", "boils" and "100 degrees Celsius" keep appearing together. It stores relations between tokens. It has never seen water or felt heat, and it has no separate list of facts to consult. The right answer comes out because the right answer is the strongest pattern in its training text.

For a well-known fact that works. For a question near the edge of what the training text covers, the same machinery still produces fluent text in the shape of an answer, and the content can be false.

> [!DEFINITION] Hallucination
> A **hallucination** is output from an AI model that is stated confidently but is false or made up. It happens because the model is trained to produce text that is likely given its training data. Likely and true usually coincide, but nothing in the training checks which is which.

Hallucinations look like real information. Typical ones are:

- a reference to a research paper, with authors, title and journal, where no such paper exists;
- a detailed account of an event that never took place;
- a biography of a real person with jobs, prizes or dates that are invented.

The model has seen countless citations, so it knows their shape: a few surnames, a year in brackets, a title, a journal. Asked for a paper on a narrow subject, it can assemble a perfectly formed citation that points at nothing.

It is tempting to say that the model is lying. Lying means saying something you believe to be false, and the model has no beliefs and no idea of truth, so it has no way to tell its real citations from its invented ones. For the same reason its tone carries no information. A hallucination arrives in the same calm, well-organised voice as a correct answer, because confidence is part of the style the model learned from human writing.

<Quiz id="q1" />

## Knowledge with a date on it {#frozen}

A model learns from text collected up to some date, and then training stops; what it absorbed is fixed in its weights. Ask it about last night's match or a law passed after its training, and it either says it does not know or produces a plausible guess.

There are two ways to give a model newer knowledge. The first is to train it again on newer text, which changes the weights. That is like a closed-book exam, where everything is memorised in advance, and retraining a large model costs so much that it happens rarely. The second is to let the model look things up while it answers, like an open-book exam.

> [!DEFINITION] Retrieval
> **Retrieval** means fetching relevant documents at the moment a question is asked and placing them in the model's input next to the question. The model then answers from the text in front of it, and its weights stay exactly as they were.

Figure 1 follows one question through retrieval. A customer asks a shoe shop's support chatbot, "Can I return shoes I bought 40 days ago?" A search step, much like the database searches of [the databases chapter](/databases-tables-queries-and-indexes), finds the shop's current returns policy and places the relevant sentence above the question. The model reads "Shoes may be returned within 60 days" and answers yes. When the shop changes its policy next month, someone edits the document, and the model gives the new answer the same day with no retraining.

![Five boxes from top to bottom. The question "Can I return shoes I bought 40 days ago?" goes to a search step, which finds the policy sentence "Shoes may be returned within 60 days." The policy sentence and the question are placed together in the model's input. The language model, whose weights do not change, reads both and answers that the shoes can be returned.](figures/retrieval.svg)

*Figure 1. Retrieval puts fresh text in front of the model. Only the input changes; the model itself is the same as before.*

Tools extend the same idea. A model can be connected to a calculator, a calendar or a company's database. When a question needs one, the model writes a request in an agreed format, the program around the model carries it out, and the result is pasted back into the input. The model is still only predicting text; the tool supplies what prediction cannot, such as an exact product of two long numbers or today's date.

<Quiz id="q2" />

## The context window {#context-window}

Everything the model takes into account when it writes its next token has to be in its input: your question, the conversation so far, any retrieved documents, and any instructions that the company running the chatbot added at the start. That input has a size limit.

> [!DEFINITION] Context window
> The **context window** is the largest number of tokens a model can consider at once. Text outside the window has no effect on what the model writes.

Recall from [the previous chapter](/how-chatbots-predict-words#tokens) that a token is a piece of a word. On average a token is about 0.75 of an English word. Context windows have grown quickly. GPT-3, in 2020, could take 2,048 tokens, which is about 1,536 words, or about 3 pages of a paperback with 500 words on a page. Some models in 2024 accepted 1,000,000 tokens, about 750,000 words, the length of 7.5 long novels of 100,000 words each.

However large, the window is always finite, and the model has no memory outside it. A chatbot does not remember you between conversations unless its app saves notes and pastes them back into the window.

Imagine an assistant with a window of 2,000 tokens, in a chat where every exchange (your message plus its reply) takes 250 tokens. Eight exchanges fill the window exactly, because $8 \times 250 = 2{,}000$. When a new exchange arrives, the oldest one has to leave.

| After exchange | Exchanges the model can see |
|---|---|
| 8 | 1 to 8 |
| 9 | 2 to 9 |
| 12 | 5 to 12 |

In your first message you mentioned that you are vegetarian. Up to exchange 8, every reply can take that into account. At exchange 9 the first exchange slides out of the window, and by exchange 12 the assistant may cheerfully suggest a chicken recipe. The vegetarian sentence is simply no longer part of the assistant's input, as Figure 2 shows. This is why long chats drift, and why a chatbot can contradict something it said an hour earlier. Real apps trim or shorten old messages in different ways, but all of them meet the same limit.

![Three rows of numbered squares, one square per exchange of a conversation. A blue frame marks the 8 exchanges that fit in a 2,000-token window. After exchange 8 the frame covers exchanges 1 to 8, including exchange 1 where the user said they are vegetarian. After exchange 9 it covers 2 to 9, and after exchange 12 it covers 5 to 12; the exchanges to the left of the frame are greyed out.](figures/context-window.svg)

*Figure 2. The window slides along the conversation. Whatever falls off its left edge no longer reaches the model.*

<Quiz id="q3" />

## Reasoning, counting and the parrot debate {#reasoning}

Language models are weakest on tasks where one small slip ruins the result:

- strict logic puzzles, where every step must follow exactly from the one before;
- plans with many steps, such as a timetable that has to satisfy a dozen rules at once;
- precise arithmetic on long numbers;
- counting, for example the letters in a word.

Counting letters sounds easiest, and the reason it is hard shows how differently a model sees text. The word "strawberry" contains the letter r 3 times. A person counts them by looking at the letters. The model never sees letters at all: its tokenizer might hand it the word as two tokens, "straw" and "berry", each just an ID number. To answer, it has to recall how those tokens are spelled, and that recall is unreliable. Arithmetic has a similar weakness: the model writes digits the way it writes words, one likely token after another, so a long multiplication can come out with one digit wrong. That job belongs to a calculator tool.

Whether these models understand anything is an open question. In 2021 a group of researchers including Emily Bender and Timnit Gebru described language models as "stochastic parrots": systems that stitch together pieces of their training text according to probabilities, with no grasp of what the words mean. Other researchers argue that at a large enough scale the line between modelling language extremely well and understanding it starts to blur. The debate is not settled, and both sides lead to the same practical rule: the output can be wrong, so anything that matters has to be checked.

### Can and cannot, side by side {#can-cannot}

| Language models can | Language models cannot |
|---|---|
| Write fluent text in many styles | Understand meaning the way a person does |
| Answer common questions, usually correctly | Guarantee that an answer is accurate |
| Answer from documents placed in their input | Know today's news without a search tool |
| Translate, summarise and rewrite | Reason reliably on problems unlike any they have seen |
| Write and fix code | Have experiences, feelings or intentions |
| Brainstorm and draft | Tell when they are wrong |

<Quiz id="q4" />

## Getting good answers {#prompting}

The limits above lead straight to a few habits that make a chatbot more useful.

**Give it context.** The model knows only what is in its window. A request such as "Write a message for my grandmother" produces a polite, generic card. "Write a short, cheerful message for my grandmother's 80th birthday; she loves her vegetable garden, and I cannot visit until March" produces something you might actually send, because every detail you added changes which continuations are likely.

**Ask for sources, then check them.** A chatbot with a search tool can name the pages it used; open them. Without search, treat every citation as a claim to verify.

**Ask it to review its own answer.** "Check this for mistakes" often catches errors, because the model gets a second look with its first answer in the window. The review comes from the same kind of prediction, so it can be wrong as well.

**Treat the first answer as a draft.** Say what to change and ask again.

**Start fresh when a chat gets long.** Once early details start dropping out of the window, ask for a summary of the important points, open a new chat and paste the summary in.

**Match the tool to the task.** Use a calculator for sums, an official website for current facts, and a qualified person for medical, legal and financial decisions. A chatbot can help you prepare questions for a doctor or a lawyer; the decision should rest on the professional's answer.

## Making pictures, sounds and videos {#generative}

Learning the patterns of a huge collection of examples and then producing new examples that fit them also works for pictures, sound and video.

> [!DEFINITION] Generative AI
> **Generative AI** is the family of AI systems that create new content, such as text, pictures, audio or video. Many earlier machine-learning systems only classified things, deciding for example whether an email was spam or which animal a photo showed.

Classifying was the main task of [the chapter on how machines learn](/how-machines-learn). Generating asks for something new that still looks like it belongs with the training examples.

### Pictures from noise {#diffusion}

Image generators such as DALL-E and Stable Diffusion turn a sentence into a picture. Type "a red balloon over a green hill, blue sky, watercolour" and a new image appears that fits the description. Most of these generators are diffusion models.

> [!DEFINITION] Diffusion model
> A **diffusion model** makes an image by starting from random noise and removing a little of the noise at a time, over many small steps, with a text description steering every step.

Figure 3 shows the three stages.

1. Start with pure static: every pixel a random colour, like an old television with no signal.
2. Take dozens to hundreds of small steps. At each one the model looks at the noisy picture and the text and predicts which part of it is noise, then removes a little of that noise. Rough shapes appear: a reddish patch near the top, a bluish sky, a green band at the bottom.
3. After the last step the shapes have sharpened into a finished picture that matches the words.

It resembles wiping a fogged-up mirror a little at a time, with one difference: there was no reflection behind this fog. Each wipe decides what the picture should be, guided by the description.

![A text prompt at the top reads "a red balloon over a green hill, blue sky, watercolour", with dashed lines from it to three square pictures. The left picture is random coloured static. The middle picture is still noisy, but a red patch, a blue top and a green bottom can be made out. The right picture is a clear pixel drawing of a red balloon on a string, a yellow sun, a blue sky and a green hill. Arrows run from left to right.](figures/diffusion.svg)

*Figure 3. A diffusion model starts from static and removes noise step by step, with the text steering every step.*

Training runs the process the other way round. Take millions of real pictures, each with a caption, and add noise to each in small steps until only static is left. At every step the model sees the noisier picture and its caption and is trained to predict the noise just added, which is what it needs to take that step backwards. A model that can undo one small step on any picture can start from static and undo step after step. Because every training picture came with words, it also learns how words such as "balloon" should push each step.

### Sound, video and many kinds at once {#sound-video}

For sound, text-to-speech models read any text aloud with natural rhythm and intonation, and music models compose new pieces from a description such as "calm piano music for studying".

> [!DEFINITION] Voice cloning
> **Voice cloning** produces new speech in a particular person's voice from a recording of that person only a few seconds long.

The same ability serves opposite purposes. Voice cloning can dub a film in the actors' own voices, or give someone who lost their voice to illness a synthetic voice that sounds like their old one. It also lets a scammer phone a grandparent in a grandchild's cloned voice and ask for money urgently. The software is identical in both cases, and it cannot tell a good use from a harmful one.

Video is harder than still pictures. It is a sequence of frames, and a 10-second clip at 24 frames per second is 240 pictures. Each one must look right on its own, and all of them must agree with one another: the same face from frame to frame, the same lighting, and objects that move smoothly without changing shape. When generated video or voice is made to imitate a real person, the result is called a deepfake, which comes up again in [the section on AI and society](#society).

> [!DEFINITION] Multimodal model
> A **multimodal model** handles several kinds of data, such as text, pictures and sound, inside one model.

A multimodal assistant can take a photo of your fridge shelf and suggest a dinner, or draw a scene you describe. In many designs the picture is cut into small patches that become tokens, so one Transformer attends to words and picture together.

<Quiz id="q5" />

## How big are these models? {#size}

A model's knowledge lives in its parameters, the numbers adjusted during training, as [the previous chapter](/how-chatbots-predict-words#llms) explained. GPT-3 has 175 billion of them. Each parameter is a number stored in binary, and in the standard format a number takes 4 bytes; many models store their parameters more compactly in 2 bytes. The weights of GPT-3 at 4 bytes each take

$$
\begin{aligned}
175 \text{ billion} \times 4 \text{ bytes} &= 700 \text{ billion bytes} \\
&= 700 \text{ GB}.
\end{aligned}
$$

At 2 bytes each they take 350 GB. A phone with 256 GB of storage cannot even hold the file. Running the model is harder still, because the weights have to be in working memory, the RAM of [the RAM chapter](/registers-addresses-and-ram), and a phone has about 8 GB of it. The 700 GB of weights are about 88 times that, and the conversation being processed needs working space of its own on top. A model with a trillion parameters needs 2 TB at 2 bytes each, or 4 TB at 4 bytes each, for the weights alone. Figure 4 draws these sizes to scale.

![Six horizontal bars drawn to the same scale. Phone working memory, 8 GB, and laptop working memory, 16 GB, are thin slivers. One data-centre GPU has 80 GB. Phone storage is 256 GB. GPT-3's weights need 350 GB at 2 bytes each and 700 GB at 4 bytes each, the longest bar. A note says the 4-byte weights are about 88 times a phone's memory.](figures/scale.svg)

*Figure 4. The memory a large model needs, next to the memory of everyday devices and of one data-centre GPU.*

> [!DEFINITION] GPU
> A **GPU** (graphics processing unit) is a chip first designed to work out the colours of millions of screen pixels at once for games and video. It contains thousands of small arithmetic units that all multiply and add at the same moment. A neural network is mostly multiplying and adding, so GPUs were put to work on AI.

A data-centre GPU such as NVIDIA's H100 has 80 GB of memory. Holding GPT-3's 350 GB of 2-byte weights therefore takes at least 5 of them working together, since 350 divided by 80 is 4.375 and a fraction of a GPU does not exist.

Training costs far more than storing. Electricity use is measured in watt-hours. A 10-watt bulb left on for one hour uses 10 watt-hours, a kilowatt-hour is 1,000 watt-hours, and a megawatt-hour is 1,000 kilowatt-hours. GPT-3's training kept about 10,000 GPUs busy for about 15 days and used about 1,287 megawatt-hours of electricity, which is 1,287,000 kilowatt-hours. An average home in the United States uses about 10,791 kilowatt-hours a year, so that one training run used as much electricity as about 120 American homes use in a whole year. Newer models are larger again, and their training has been estimated to cost tens to hundreds of millions of dollars each: about 78 million dollars for GPT-4 and about 191 million dollars for Google's Gemini Ultra.

Answering questions costs energy as well. Google reported in 2025 that a typical text request to its Gemini assistant used about 0.24 watt-hours, the energy a 10-watt LED bulb uses in about 86 seconds. One request is tiny, but requests arrive by the billion. A service answering 1,000,000,000 requests a day at that rate uses 240 megawatt-hours a day, or 87,600 megawatt-hours a year: as much as about 8,118 American homes, and 68 times GPT-3's whole training run. Across all AI services, this is why AI is becoming a large part of the electricity that data centres use.

None of this needs special AI hardware. Underneath is the machine this series built, from transistors and logic gates up to operating systems and networks, in enormous quantity. An H100 contains about 80 billion transistors, and Meta trained its largest Llama 3 model on up to 16,000 such GPUs, about 1.28 million billion transistors switching together.

<Quiz id="q6" />

## AI and society {#society}

Earlier automation mostly replaced physical work, as the power loom and the tractor did. Language models take on tasks of thought: drafting legal documents, writing advertising copy, analysing accounts and writing software. They do these jobs imperfectly, but they produce a passable first draft in seconds. As a result the valuable skill shifts from producing the draft to judging it: knowing what to ask for, spotting what is wrong, and deciding what is good enough to use.

A case from 2023 shows what happens when that judgment is missing. A lawyer in New York used a chatbot to research a court filing in a lawsuit against an airline. The filing cited at least six earlier court decisions, with case names, docket numbers and quotations. None of those decisions existed; the chatbot had invented them. The lawyer even checked with the chatbot, which assured him the cases were genuine. The judge fined the lawyers and their firm 5,000 dollars. A chatbot's assurance about its own claims proves nothing about them. A real check means going to an independent source, here a database of actual court decisions.

The effects reach far beyond offices.

- **Education.** An AI tutor is patient, available at any hour, and can explain one idea in many ways until one makes sense. Teachers worry that students will skip the struggle that builds understanding, that the tutor will sometimes teach something false, and that critical thinking will weaken.
- **Healthcare.** Models that read X-rays, MRI scans and tissue samples match or beat specialists on some narrow tasks, and models that predict how molecules interact are speeding up the search for new drugs.
- **Creative work.** Musicians generate backing tracks, designers try out rough layouts, and writers brainstorm with chatbots. Many artists object that the models learned from their work without permission or payment, a dispute still being argued in courts.

Four concerns come up again and again. Jobs may disappear faster than new ones appear. Misinformation becomes cheap to produce in bulk. Privacy suffers, because text scraped from the web for training includes personal information never shared for that purpose. And power concentrates in the few organisations that can afford the data, chips and money the largest models need.

> [!DEFINITION] Deepfake
> A **deepfake** is an image, audio clip or video of a real person, made by AI, that is convincing enough to pass as genuine. The word joins "deep learning" and "fake".

Deepfakes break the old rule that seeing is believing. A video of a politician saying something outrageous, or a voice message from your manager asking for an urgent payment, may be fabricated. Before trusting a striking recording, check who published it first and whether trustworthy sources confirm it.

<Quiz id="q7" />

## Bias and fairness {#bias}

A model learns from human writing, and human writing carries human biases. If one group's writing makes up most of the training text, the model's answers lean towards that group's views and assumptions. If older text tends to pair certain jobs with certain genders, the model pairs them too.

A toy example shows the mechanism. Suppose the training text contains 10 sentences about a nurse that use a pronoun, 8 with "she" and 2 with "he", and 10 about an engineer, 9 with "he" and 1 with "she". A model trained only on this text gives these shares for the next word:

| Text so far | Share for "she" | Share for "he" |
|---|---|---|
| The nurse said that | 0.8 | 0.2 |
| The engineer said that | 0.1 | 0.9 |

The model has no opinion about nurses or engineers. It reproduces the pattern in its data faithfully, and the faithfulness is the trouble: an unequal past turns into an unequal prediction, delivered with no sign that anything is skewed. If 6 more sentences in which the nurse is "he" are added, the nurse counts become 8 and 8 and both shares become 0.5. Real fixes work in the same spirit on an enormous scale: choosing and balancing the training data carefully, testing a model for biased output before release, and keeping watch on its behaviour afterwards.

Real systems show the same effects. In 2016 researchers found that word embeddings learned from news completed "man is to computer programmer as woman is to" with "homemaker". In 2017 another team showed that such embeddings linked some groups' typical first names more strongly with unpleasant words than others. In 2018 a study of commercial face-analysis services found that they got the gender of darker-skinned women wrong up to 34.7% of the time, and of lighter-skinned men at most 0.8% of the time.

> [!DEFINITION] Fairness, transparency and accountability
> - **Fairness**: an AI system treats people equitably whatever their race, gender, nationality or similar traits.
> - **Transparency**: people are told when AI is being used, what it can and cannot do, and how it was trained.
> - **Accountability**: when an AI system causes harm, it is clear who must answer for it.

The last principle is the least settled. If a bank's loan-screening model turns people down unfairly, responsibility could lie with the company that trained the model, the bank that used it, or the employee who accepted its recommendation. Laws to decide such questions are still being written.

Underneath all three principles is one point: a model reflects the choices of the people who built it, such as which data to collect, what to optimise and which uses to allow. A model presented as neutral still carries those choices, and its biased output looks as confident as the rest.

<Quiz id="q8" />

## One suggestion, the whole machine {#whole-stack}

Type "I'll meet you at the" and your phone offers "park". In a few milliseconds, nearly every chapter of this series takes part, as Figure 5 stacks them.

- The letters you typed are stored as bits in [bytes](/bytes-hex-text-and-images), held by [transistors](/electricity-and-the-transistor) switching on and off.
- [Logic gates](/logic-gates-and-boolean-logic) build adders and [the ALU](/the-clock-and-the-alu), which carry out the network's many multiply-and-add steps.
- The model's weights sit in [RAM](/registers-addresses-and-ram), with [caches](/the-memory-hierarchy-and-caches) keeping the busiest ones close to the processor.
- [The CPU](/inside-the-cpu-simplepc) fetches and executes the instructions of the keyboard app.
- [The operating system](/what-an-operating-system-does) schedules that app, gives it memory and draws the suggestion on the screen.
- The app was written in a [programming language](/programming-languages-the-basics) and turned into machine code by [a compiler](/from-source-code-to-machine-code) and a linker.
- If the prediction happens on a server, [the network](/how-networks-connect-computers) carries your text there and back, [encrypted](/encryption-https-and-passwords) on the way.
- The text the model learned from was collected and organised with [databases](/databases-tables-queries-and-indexes).
- The suggestion itself is a [probability](/probability-for-everyone), produced by a model that [learned from examples](/how-machines-learn): a [neural network](/neurons-layers-and-activation) that uses [attention](/how-chatbots-predict-words#attention).

![At the top, the phrase "I'll meet you at the" points to the suggestion "park". Below it, a stack of twelve layers from top to bottom: neural network with attention; probability and machine learning; databases of training text; network and encryption if the model is remote; programs, compilers and linkers; operating system; CPU running instructions; RAM and caches holding weights; ALU doing multiply-and-add; logic gates and adders; bits and bytes for the letters; transistors switching.](figures/stack.svg)

*Figure 5. The layers behind one word suggestion, from the attention model at the top down to the transistors at the bottom.*

Each layer depends on the ones beneath it, and none of them on its own could suggest a word. The machine keeps changing, too: phones now run language models of their own, and researchers are building computers from quantum bits, chips modelled loosely on the brain, and storage written into DNA.

## A model for your phone {#exercise}

A phone has 8 GB of working memory. A small language model has 7 billion parameters. How much memory do its weights need at 2 bytes per parameter? Many phone models shrink each parameter to 4 bits, which is half a byte. How much do the weights need then, and which version fits on the phone?

> [!SOLUTION] Show solution
> 1. At 2 bytes per parameter: 7 billion times 2 bytes is 14 billion bytes, or 14 GB. That is more than the phone's 8 GB, so this version does not fit.
> 2. At half a byte per parameter: 7 billion times 0.5 bytes is 3.5 billion bytes, or 3.5 GB.
> 3. The 4-bit version fits, and it leaves $8 - 3.5 = 4.5$ GB for the conversation, the app and the operating system. Squeezing numbers into fewer bits costs a little accuracy, and shrinking models this way is one reason phones can now run AI on their own, which the next chapter describes.

## Going further {#going-further}

The next chapter, [What Comes Next](/what-comes-next-in-computing), looks at how a phone runs AI on its own chips, what quantum computers do differently, and how the whole stack of this series fits together one last time. For the deeper version of this chapter's ideas, the machine-learning series covers next-token prediction, sampling and hallucination in [language models and tokenisation](/language-models-and-tokenization), diffusion and other image generators in [generative models](/generative-models), and the data, bias and privacy questions of the whole field in [what machine learning is](/what-is-machine-learning).
