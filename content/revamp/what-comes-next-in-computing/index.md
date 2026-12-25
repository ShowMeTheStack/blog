---
title: "What Comes Next: Phone AI, Quantum Computers and the Full Stack"
slug: "what-comes-next-in-computing"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a phone turns your voice into text on its own chip, what makes a quantum computer a different kind of machine, which other frontiers are being explored, and the whole stack of this series in one picture, with the people who built it and ways to keep learning."
tags: [how-computers-work, on-device-ai, quantum-computing, qubit, edge-computing, moores-law, full-stack, beginners]
series: "how-computers-work"
series_order: 43
teaches: [hcw-on-device-ai, hcw-speech-pipeline, hcw-spectrogram, hcw-training-vs-inference, hcw-qubit, hcw-superposition, hcw-quantum-measurement, hcw-entanglement, hcw-quantum-interference, hcw-quantum-advantage-limits, hcw-shor-and-encryption, hcw-neuromorphic-computing, hcw-edge-computing, hcw-dna-storage, hcw-moores-law, hcw-stack-layers]
mentions: [double-slit-experiment, error-corrected-qubit, post-quantum-cryptography, augmented-reality, differential-privacy, encrypted-computation, ai-regulation, claude-shannon, grace-hopper, tim-berners-lee, linus-torvalds, b-tree-index]
prerequisites: [what-ai-can-and-cannot-do]
merged_from: []
---

This series began with a single switch that is either on or off. Transistors made the switch tiny and fast, and patterns of on and off became the 1s and 0s that stand for numbers, text, pictures and sound. Logic gates combined bits into adders and comparators, memory held the results, a CPU stepped through instructions, and an operating system shared the machine among programs. Compilers and linkers turned programs written in human-readable languages into machine code. Networks joined machines into the Internet, with encryption guarding what travels between them, and databases and the cloud turned programs into services for millions. Finally, machine learning and language models let those services learn from examples.

Some of what comes next already sits in your pocket. This last chapter starts with new ideas: AI that runs on a phone's own chip, quantum computers and a few other frontiers. Then it steps back to look at the pace of change, the next ten years, the whole stack in one picture, the people who built it, and how to keep learning.

## How your phone understands your voice {#phone-ai}

When your phone recognises your face, a small neural network compares the camera image with the face it learned during setup. Autocorrect guesses the word you meant, and the phone can name a song playing in a café. Often none of this leaves the phone.

> [!DEFINITION] On-device AI
> **On-device AI** (sometimes **edge AI**) is a trained AI model that runs on the gadget in your hand, such as a phone, a watch or a car, so the data never has to go to a server and back for an answer.

Running the model on the phone has three advantages. There is no network delay, because nothing travels to a data centre and back. It works offline, in a tunnel or on a plane. And your face and your voice are never uploaded.

Figure 1 follows one spoken question, "What is the weather today?", through the five stages of speech recognition.

- **Sound waves.** Your voice pushes the air back and forth. The microphone turns that movement into a voltage that goes up and down in step with the air pressure.
- **Digital audio.** The phone samples the signal exactly as [the chapter on sound](/sound-negative-numbers-and-overflow) described: it records the wave's height many times a second, at equal intervals, and keeps each reading as a number. For speech, 16,000 samples per second is a common rate. The question takes about 2 seconds to say, so it becomes $2 \times 16{,}000 = 32{,}000$ numbers. At 2 bytes per sample, as on a CD, that is 64,000 bytes.
- **Spectrogram.** A list of 32,000 heights is hard to make sense of, so the phone cuts the audio into short slices, one every 10 milliseconds, which makes 100 slices per second with 160 samples in each. For every slice it works out how strongly each pitch is present, from low hums to high hisses, and it lines the slices up side by side. The 2-second question becomes a picture 200 slices wide.
- **Neural network.** The picture goes into a neural network like those in [the chapter on training neural networks](/training-neural-networks-cnns-and-rnns). It recognises the shapes that speech sounds make and works out the most likely words.
- **Text.** Out comes the line "What is the weather today?", which the weather app can act on.

> [!DEFINITION] Spectrogram
> A **spectrogram** is a picture of sound. Time runs from left to right and pitch from bottom to top, and the brightness of each spot shows how strongly that pitch is present at that moment, like a heat map.

A spoken "s" shows up as a bright smudge high in the picture, because it is a hiss of high pitches, while a vowel such as "ee" shows a few bright stripes lower down. A speech network learns these shapes as an image network learns the shapes of cats and cups.

![Five boxes from top to bottom joined by arrows. Sound waves: your voice moves the air and the microphone turns it into a signal. Digital audio: 16,000 samples every second, so a 2-second question is 32,000 numbers. Spectrogram: pitch strengths in 10 ms slices, 100 slices for every second. Neural network: recognises the shapes of speech sounds on the phone's own chip. Text: "What is the weather today?", ready for the weather app.](figures/voice-pipeline.svg)

*Figure 1. Speech recognition on a phone. Each stage turns the question into a form that the next stage can use.*

## Training once, answering many times {#inference}

The phone did not learn to understand speech by itself. The network's weights were found long before, from many thousands of hours of recorded speech with the correct words typed out beside it.

> [!DEFINITION] Training and inference
> **Training** is the expensive work of finding a model's weights from a large collection of examples. It runs on big clusters of computers in a data centre and is done once, or repeated now and then to improve the model. **Inference** is using the trained model on new data, such as your question. It is cheap by comparison and can run on a single chip in a phone.

The two jobs differ enormously in cost. Training a speech model can keep a cluster busy for weeks; recognising your question takes the phone's chip a few milliseconds. Engineers shrink the trained model until it fits in a phone's memory and keeps up with someone talking, then copy it to millions of phones. A better model arrives later as a software update.

A common mistake is to picture the phone learning speech from scratch while you talk to it. The learning happened on servers, and the phone only runs the result.

<Quiz id="q1" />

## A new kind of bit: the qubit {#qubit}

Every bit in this series has been definitely 0 or definitely 1. A transistor is on or off, a memory cell is charged or empty, and reading a bit only finds out what it already was. Quantum computers are built on a different kind of bit.

> [!DEFINITION] Quantum computing and the qubit
> **Quantum computing** is computing that uses the laws of quantum physics, the physics of very small things such as atoms, electrons and particles of light. Its basic unit is the **qubit**, short for quantum bit. A qubit can be 0, it can be 1, or it can be in a **superposition**: a combined state of 0 and 1 that lasts until the qubit is measured.

A spinning coin gives a feel for superposition. While it spins it is neither heads nor tails. Only when it lands, which plays the part of the measurement, does it settle on heads or tails, and how it was flicked shapes the odds of each side. The comparison has a flaw, though. A real spinning coin always has some definite position, and a fast enough camera could tell you which face is up at any instant. A qubit in superposition has no hidden answer of that kind. It is not secretly 0 or secretly 1 while we simply fail to know which; the result is settled only at the moment of measurement.

Measuring a qubit always gives a plain 0 or a plain 1, and afterwards the qubit stays in the state that was found. Physicists say that the superposition **collapses**. Which result comes out is random, with probabilities fixed by the qubit's exact state. Figure 2 shows a qubit prepared so that it gives 0 with probability 70% and 1 with probability 30%.

![Top panel: an ordinary bit is a box showing 0 or a box showing 1; it is always exactly one of the two, and reading it finds out which. Bottom panel: a qubit in an example state is a circle labelled "0 and 1 combined". An arrow labelled measure splits into two outcomes: 0 with a bar for 70% and 1 with a shorter bar for 30%. Each measurement gives one plain 0 or 1, chosen at random with these odds.](figures/bit-and-qubit.svg)

*Figure 2. An ordinary bit always holds one value. A qubit can hold a combination, and measuring it picks one value at random with odds set by its state.*

One measurement tells you almost nothing about those odds, just as one toss does not show whether a coin is fair. Prepare the same state 1,000 times and measure each copy, and the pattern appears. A simulation of exactly that gave 696 zeros and 304 ones, close to the 700 and 300 that the probabilities predict. Reading a qubit is like tossing one of the weighted coins of [the probability chapter](/probability-for-everyone): the state is described by probabilities, and each measurement is one random toss.

> [!DEEPER] Going deeper
> Physicists describe a qubit with two numbers called **amplitudes**, one for 0 and one for 1, and the probability of each result is the square of its amplitude. For the state in Figure 2 the amplitude of 0 is about 0.837, because $0.837^2 \approx 0.70$. Probabilities are never negative, but amplitudes can be, and that is what allows the cancelling described two sections below.

<Quiz id="q2" />

## Entanglement {#entanglement}

Two qubits can also be linked so that their results belong together.

> [!DEFINITION] Entanglement
> Two qubits are **entangled** when their states are linked so that measuring one of them fixes what the other will show, however far apart they are.

Albert Einstein was uneasy about this and called it "spooky action at a distance". Take a pair of qubits entangled so that their results always differ. If the first is measured and shows 0, the second is certain to show 1; if the first shows 1, the second shows 0. Carry the two qubits to opposite ends of a continent before measuring and the rule still holds.

This looks like a way to send messages instantly, but it cannot be used for that. The table shows eight simulated pairs, measured by two people far apart. The first person's results come out like fair coin tosses, four 0s and four 1s in no particular order, and nobody chose them. The second person's results are always the opposite, yet on her own she sees just another random string, which tells her nothing about what the first person did. The link becomes visible only when the two compare their lists, by meeting or phoning, and that comparison travels no faster than light.

| Pair | First qubit | Second qubit |
|---|---|---|
| 1 | 0 | 1 |
| 2 | 1 | 0 |
| 3 | 0 | 1 |
| 4 | 1 | 0 |
| 5 | 1 | 0 |
| 6 | 0 | 1 |
| 7 | 0 | 1 |
| 8 | 1 | 0 |

<Quiz id="q3" />

## Waves that cancel: the double slit {#double-slit}

Why should anyone believe that a particle can be in a combination of states? The best-known evidence is the double-slit experiment in Figure 3. Electrons are fired, one at a time, at a barrier with two narrow slits, and a screen behind it records where each one lands. If electrons behaved like tiny bullets, each would pass through one slit or the other, and the hits would form two piles, one behind each slit. Instead the hits build up into bright and dark bands, brightest in the middle and fading outward.

Bands like these are what waves produce. When a wave passes through two openings, the two parts spread out and overlap. Where a crest meets a crest they add up and make a bright band; where a crest meets a trough they cancel and leave a dark one. Each electron behaves as if it went through both slits and overlapped with itself.

Now put a detector at the slits to see which one each electron uses. The bands vanish, and the two piles of the bullet picture appear. Finding out the path destroys the superposition, and the electron acts like an ordinary particle.

![Two panels, each with a source of electrons on the left, a barrier with two slits in the middle and a screen on the right; bars beside the screen count where electrons land. Top panel, if electrons were tiny bullets: each goes through one slit and the hits form two piles, one behind each slit. Bottom panel, what the screen really shows: a pattern of bright and dark bands, tallest in the middle and fading outward, the pattern waves make when they pass through both slits and overlap.](figures/double-slit.svg)

*Figure 3. The double-slit experiment. Bullets would make two piles; electrons make the banded pattern of overlapping waves.*

A quantum algorithm uses this effect on purpose. It puts its qubits into a superposition of many possible answers, then arranges its steps so that the routes leading to wrong answers cancel, like the dark bands, and the routes leading to the right answer add up, like the bright ones. When the qubits are finally measured, the right answer comes out with high probability. A quantum computer cannot try every answer at once and read them all out, because a measurement returns only one result. Its power comes entirely from arranging the cancellation.

> [!DEEPER] Going deeper
> Cancelling works because amplitudes carry signs. Suppose two routes lead to the result 1, each contributing an amplitude of one half. If the two agree in sign, they add to $\tfrac12 + \tfrac12 = 1$, and the result 1 becomes certain. If one route carries minus one half, they add to $\tfrac12 - \tfrac12 = 0$, and the result 1 never appears, however often you try. Two probabilities can never cancel like this, since neither is negative.

## What quantum computers are good for {#quantum-uses}

A quantum computer is a different kind of machine that suits a few kinds of problem, and it is no help with most of what people do on computers. For some problems the speed-up is enormous: factoring a large number into primes, and simulating how molecules behave, which matters for new medicines and materials. For searching an unsorted list there is a real gain, but a much smaller one. For browsing the web, editing a document or watching a video there is no gain at all. A submarine makes a good comparison. Underwater it can go where no car can, and still nobody takes a submarine to buy groceries.

Factoring is the example that worries people. In 1994 the mathematician Peter Shor found a quantum method, now called **Shor's algorithm**, that factors large numbers into primes quickly. Recall from [the encryption chapter](/encryption-https-and-passwords) that the padlock in your browser has long relied on a one-way trick: multiplying two large primes is easy, and recovering the primes from their product is very hard. Multiplying 61 by 53 to get 3,233 takes a moment. Going back from 3,233 by trying divisors in order takes 52 tries before 53 turns up. The numbers protecting web traffic have 2,048 bits, which is 617 decimal digits, and the best known method for an ordinary computer would need more time than has passed since the universe began to factor one. A large enough quantum computer running Shor's algorithm could do it in hours. One careful estimate, by Craig Gidney and Martin Ekerå in 2019, came to about 8 hours on a machine with 20 million qubits.

Today's machines are nowhere near that. Counting qubits is misleading, because today's qubits make errors so often that long calculations fall apart. Engineers combine many noisy qubits into one **error-corrected qubit**, a reliable qubit protected against noise, and breaking real encryption needs a great many of those. No such machine exists yet, so the Internet is not about to break. The mathematicians are also ahead of the engineers. New **quantum-resistant** methods of encryption, built on problems that quantum computers are not known to solve quickly, already exist. The US standards institute NIST published its first standards for them in 2024, and browsers and servers have begun to switch.

Building these machines is hard because qubits are fragile. Many designs must be cooled to within a small fraction of a degree of absolute zero, the coldest temperature possible and colder than outer space, and a stray vibration or a little heat destroys a superposition almost at once. Quantum computers today are experimental, expensive and specialised. If they mature, drug discovery, materials science and cryptography are likely to feel it first.

<Quiz id="q4" />

## Other frontiers {#frontiers}

### Chips modelled on the brain {#neuromorphic}

The CPU of [the SimplePC chapters](/inside-the-cpu-simplepc) works through one instruction after another: fetch, decode, execute, and again. A neural network needs something else: millions of small multiply-and-add steps that could all happen at the same time.

> [!DEFINITION] Neuromorphic computing
> **Neuromorphic computing** builds chips inspired by the brain: networks of many small, simple units that work in parallel and pass short signals to each other. Each unit stays quiet until enough input has arrived, then fires, like a neuron.

The attraction is energy. [The previous chapter](/what-ai-can-and-cannot-do#size) found that training GPT-3 used about as much electricity as 120 American homes use in a year, and serving large models to millions of people uses more again. A neuromorphic chip spends energy only where its units fire. IBM's TrueNorth research chip of 2014 held a million artificial neurons and ran on about 70 milliwatts; an old 60-watt light bulb draws about 860 times as much power. Chips like this might one day let the tiny battery of a hearing aid power a capable model.

### Computing at the edge {#edge}

> [!DEFINITION] Edge computing
> **Edge computing** means doing the computing as close as possible to where the data is produced: on the phone, in the car, inside a factory sensor or on a smartwatch, instead of in a distant data centre.

The on-device AI from the start of this chapter is one case of it, and the advantages are the same three. Speed matters most for a self-driving car: at 100 kilometres per hour it covers about 2.8 metres while waiting 100 milliseconds for a reply from a server, so it must decide on board within milliseconds. Privacy improves because the data stays where it was made. Reliability improves because the device keeps working when the network drops.

Edge computing works alongside the cloud: models are trained in the cloud, and more and more of the inference runs on the devices. Each of those millions of devices carries a whole stack of its own, from hardware through an operating system to AI models.

### Storing data in DNA {#dna}

Storage today comes in three main forms, each with its own trade-offs: magnetic hard drives, electronic SSDs and optical discs such as Blu-ray. DNA, the molecule that carries the instructions for every living thing, is a candidate for a fourth. It spells information with four chemical letters, and it is astonishingly dense. In 2017 researchers estimated that one gram of DNA could in theory hold 215 petabytes, which is 215 million gigabytes, as much as about 1.7 million phones with 128 GB each. Kept cool and dry, DNA can last for thousands of years.

The drawbacks are cost and speed. Writing DNA means building it chemically, letter by letter, and reading it back takes hours. In the same 2017 work, writing an archive of 2.14 megabytes cost 7,000 dollars, which is more than 3,000 dollars per megabyte. The 215 petabytes is a theoretical limit, and for now DNA is pursued for archives that must last a long time and are seldom read.

### Glasses that label the world {#ar}

Augmented-reality (AR) glasses lay information over what you see: an arrow on the pavement showing where to turn, or a restaurant's menu floating beside its door. Nearly every layer of the stack takes part. A camera captures the scene, on-device AI recognises the street and the restaurant, a graphics chip draws the overlay, and a tiny display puts it in front of your eye. The menu itself comes from a server, fetched over [the Internet](/how-networks-connect-computers) through the restaurant's [API](/apis-virtual-machines-and-the-cloud).

Every frontier here rests on the existing stack. A quantum computer is run by an ordinary computer that sends its control signals and reads its results, neuromorphic chips are programmed in ordinary languages, and AR glasses depend on an operating system, networks and databases. New kinds of machine join the stack, and the layers beneath them stay in place.

<Quiz id="q5" />

## How fast things change {#pace}

> [!DEFINITION] Moore's law
> **Moore's law** is the observation, made by Gordon Moore, that the transistor count of the best chips doubles about every two years. In 1965 he said every year, and in 1975 he revised it to every two years. It describes a trend that engineers kept going through constant hard work rather than a law of physics.

The trend held for half a century. The Intel 4004 of 1971, the first microprocessor sold as a single chip, had 2,300 transistors. Apple's A17 Pro phone chip of 2023 has 19 billion, more than 8 million times as many. That is about 23 doublings in 52 years, one every 2.3 years or so. Memory grew in the same way. The Apollo Guidance Computer that steered astronauts to the Moon had 2,048 words of working memory, about 4,096 bytes; a phone with 8 GB has about 2 million times as much.

AI moved faster still. In 2012 a neural network won the leading image-recognition contest, ImageNet, by a wide margin: its five best guesses missed the right label 15.3% of the time, against 26.2% for the next best entry. The modern wave of AI started there. In 2016 the program AlphaGo beat Lee Sedol, one of the strongest Go players in the world, by 4 games to 1, a feat that experts had expected to take decades more. In 2023 language models passed professional exams in law, medicine and engineering; GPT-4 scored around the top 10% of candidates on a practice version of the American bar exam.

The foundations change slowly. Computers have done arithmetic in binary since the 1940s, chips have carried logic gates since 1961, the TCP/IP rules that carry Internet traffic were designed in 1974, and SQL, the language of databases, dates from the same year. They last because they are good abstractions: each hides its details behind a simple interface, so everything built on top can change without disturbing it. Nobody can follow every new development, but a clear picture of the foundations is enough to make sense of each one when it arrives.

<Quiz id="q6" />

## The next ten years {#ahead}

Predicting technology is risky, and many confident forecasts have aged badly. With that warning, six trends look likely.

- **AI everywhere, mostly unseen.** AI becomes a quiet layer inside nearly every app: drafting emails, sorting photos, writing the routine parts of programs.
- **More computing for less energy.** Energy is already the biggest limit on AI. Smarter algorithms, leaner hardware and neuromorphic designs all aim at it.
- **Privacy as a feature.** On-device AI, **encrypted computation** (calculating on data while it stays encrypted) and **differential privacy** (adding carefully measured noise so that statistics about a group reveal almost nothing about any one person) become standard.
- **Rules for machines.** Governments are drafting laws for AI: who answers for the damage when an AI system goes wrong, which facts about training data must be made public, and how AI-made content must be labelled.
- **Judgment as the scarce skill.** When machines produce text, images and code cheaply, people's value lies in deciding what is worth producing and checking that it is right. Education moves toward asking good questions, developing taste and verifying answers.
- **Quantum milestones.** Within a decade, a quantum computer may well solve its first genuinely useful problem that ordinary computers cannot.

Whatever happens, the overall shape stays: applications on top, software beneath them and hardware at the base, held together by abstractions, and always the same balancing of speed against storage, energy and security.

## The whole stack, one last time {#stack}

> [!DEFINITION] Layer
> A **layer** of the stack hides the complicated workings below it and offers the layer above a simpler way of using them.

Figure 4 shows the 13 layers that the 42 chapters before this one built, with the chapters that built each. Reading from the bottom up:

- [Electricity and switches](/electricity-and-the-transistor) give a part that is either on or off.
- [Binary](/counting-in-binary) turns patterns of switches into numbers, and then into text, pictures and sound.
- [Logic gates](/logic-gates-and-boolean-logic) combine bits by fixed rules.
- [Circuits](/adders-circuits-that-add) built from logic gates add, compare, choose and remember.
- [Memory and storage](/registers-addresses-and-ram) hold bits by the billion, from registers to SSDs.
- [The CPU](/inside-the-cpu-simplepc) fetches instructions from memory and executes them.
- [The operating system](/what-an-operating-system-does) shares the CPU, the memory and the files among programs.
- [Languages and compilers](/programming-languages-the-basics) let people write programs in words and turn them into instructions.
- [Networks, the web and security](/how-networks-connect-computers) connect machines and protect what they send.
- [Databases, the cloud and apps](/databases-tables-queries-and-indexes) store data and serve it to millions of users.
- [Probability and machine learning](/probability-for-everyone) let programs find patterns in data.
- [Neural networks](/neurons-layers-and-activation) learn those patterns in layers of simple units.
- [Language models and generative AI](/how-chatbots-predict-words) predict and create text, images and sound.

![Thirteen stacked layers, read from the bottom up, with the chapters of this series that built each one: electricity and switches 1–2, binary and numbers 3–5, logic gates 6–7, circuits that compute 8–10, memory and storage 11–13, the CPU and its instructions 14–18 (together: hardware); the operating system 19–21, languages and compilers 22–25 (software); networks, the web and security 26–30, databases, the cloud and apps 31–34 (the connected world); probability and machine learning 35–38, neural networks 39–40, language models and generative AI 41–42 (intelligence). Each layer uses the one below and serves the one above.](figures/stack.svg)

*Figure 4. The whole machine. Each layer is built from the one below it and offers something simpler to the one above.*

The layers fall into four groups. Hardware runs from the switch up to the CPU. Software is the operating system and the languages that programs are written in. The connected world is networks, databases and the cloud. Intelligence runs from probability up to language models. When a photo app tells you that a picture shows a dog on a beach, the answer comes from the top layer, and every layer beneath it is at work at the same moment, down to billions of transistors switching on and off.

<Quiz id="q7" />

## The people behind the layers {#people}

Every layer was built by people working on the problem in front of them.

- **Claude Shannon**, as a student at MIT in 1937, showed that the true-or-false logic of George Boole can be carried out by electrical switches. Every logic gate in this series rests on that idea.
- **Grace Hopper**, a mathematician who rose to rear admiral in the US Navy, argued that computers should accept instructions written in something close to human language. In 1952 her team produced A-0, one of the first compilers, and her later work led to the business language COBOL.
- **Tim Berners-Lee**, a physicist at the CERN laboratory near Geneva, proposed the World Wide Web in 1989 so that scientists could share their papers and data.
- **Linus Torvalds**, a student in Finland, began writing Linux in 1991 because he wanted an operating system that he could study and change freely.

None of them was building the whole machine. Each solved one problem well, and the solutions stacked up into the phone in your pocket.

One famous story is linked to Hopper's laboratory. On 9 September 1947 the operators of the Harvard Mark II computer found a moth trapped in one of its relays and taped it into the logbook with the note "First actual case of bug being found." Hopper, who worked in the same laboratory, told the story for the rest of her life. The moth did not give us the word, though. Engineers had called faults "bugs" for decades; Thomas Edison wrote about bugs in his inventions in 1878. The note is funny precisely because the word was already in use.

<Quiz id="q8" />

## How to keep learning {#keep-learning}

Nine ways to go on from here:

- **Write programs.** Python is a gentle first language; the [C series](/your-first-steps-into-c-programming) here goes from a first program down to memory.
- **Build a web page** with the HTML and CSS of [the web chapter](/how-the-web-works), and put it online.
- **Find out how chips are designed and made.** The [computer architecture series](/introduction-to-computer-organization-and-architecture) opens up the CPU in detail.
- **Practise SQL** on a real database, writing queries like those in [the database chapter](/databases-tables-queries-and-indexes).
- **Read a full book on operating systems**, covering scheduling, page replacement and concurrency, or begin with [the operating systems series](/why-os).
- **Take an introduction to machine learning and deep learning**, such as [the machine learning series](/what-is-machine-learning).
- **Study security**: cryptography, network security and privacy, starting from [what cryptography does](/what-cryptography-does).
- **Join an open-source project** of the kind in [the chapter on how apps are built](/how-a-modern-app-is-built). Fixing a typo in the documentation is a real contribution.
- **Teach someone else.** Explaining an idea out loud shows quickly which parts you understand and which you only recognise.

Forgetting details is normal and does no harm. What lasts is the map. When you meet a new idea, such as containers, web APIs, gradient descent, TCP or B-trees, ask which layer it lives on, what sits below it and what it offers the layer above. That question gives the idea a place, and the place matters more than any single fact about it.

## A last exercise: one song in 100 million {#exercise}

A music app keeps a catalogue of 100 million songs, and when you search for one, the answer appears in well under a second. Suppose that checking one song against your search takes one microsecond, a millionth of a second. How long would checking every song in turn take? The app instead keeps an index of the kind in [the database chapter](/databases-tables-queries-and-indexes), a tree called a B-tree, in which every node splits the search 100 ways. How many nodes does one search read, and how long does that take if reading a node costs a tenth of a millisecond? Which layers of Figure 4 take part?

> [!SOLUTION] Show solution
> 1. Checking every song: 100,000,000 songs at one microsecond each is 100,000,000 microseconds, which is 100 seconds.
> 2. The B-tree: one level splits the catalogue 100 ways, two levels $100 \times 100 = 10{,}000$ ways, and four levels $100^4 = 100{,}000{,}000$ ways. So 4 levels reach any one of the 100 million songs, and a search reads 4 nodes.
> 3. At 0.1 ms per node, 4 reads take $4 \times 0.1 = 0.4$ ms, which is 250,000 times faster than checking every song.
> 4. The index belongs to the databases layer. Its nodes sit in memory and storage, the CPU runs the comparisons, the operating system manages the app, and if the catalogue lives on the app's servers, the network carries the search there and back.

## Going further {#going-further}

The quantum ideas of this chapter have a series of their own. It starts from bits and school algebra in [Information Is Physical](/information-is-physical), works through [superposition and interference](/superposition-and-interference) and [entanglement](/entanglement-and-bells-theorem), and goes on to [Shor's algorithm](/shors-algorithm) and the [move to quantum-resistant cryptography](/post-quantum-migration-in-practice). The B-tree gets a full chapter in [the data structures series](/b-trees). This is the last chapter of How Computers Work, and each of the site's other series starts from one of the layers in Figure 4.
