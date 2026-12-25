---
title: "Encryption, HTTPS and Passwords, Explained Simply"
slug: "encryption-https-and-passwords"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a shared key and a pair of public and private keys keep web traffic secret, what the padlock in your browser does and does not promise, why websites store salted password hashes, and how strong passwords, two-factor login and a little suspicion defeat the most common attacks."
tags: [how-computers-work, security, encryption, https, tls, passwords, hashing, beginners]
series: "how-computers-work"
series_order: 30
teaches: [hcw-symmetric-encryption, hcw-key-distribution-problem, hcw-public-key-encryption, hcw-factoring-one-way, hcw-hybrid-encryption, hcw-https-and-tls, hcw-tls-handshake, hcw-session-key, hcw-certificates-and-cas, hcw-chain-of-trust, hcw-password-hashing, hcw-hash-properties, hcw-dictionary-attack, hcw-salt, hcw-password-strength, hcw-credential-stuffing, hcw-password-manager, hcw-two-factor-authentication, hcw-phishing, hcw-malware, hcw-man-in-the-middle]
mentions: [caesar-cipher, aes, rsa, ssl, sha-256, diffie-hellman, forward-secrecy, sim-swap, slow-password-hashing, user-and-kernel-mode]
prerequisites: [how-the-web-works, network-layers-wireless-and-firewalls, routers-tcp-udp-and-dns, bytes-hex-text-and-images]
merged_from: []
---

When you type your card number into a shop's website, the packets that carry it pass through routers that belong to other people, and on a café's Wi-Fi anyone nearby can pick them out of the air. The previous chapter, [How the Web Works](/how-the-web-works), ended with the cure: encryption turns a readable message, the plaintext, into scrambled ciphertext using a secret key, and only someone with the key can turn it back. Its example was the Caesar cipher, which shifts every letter by a fixed number of places.

This chapter takes up the practical questions that follow. How do two computers that have never met agree on a key? What does the padlock in the address bar promise? How should a website keep your password? And which attacks still work when all of this is done right?

## Symmetric encryption: one shared key {#symmetric}

> [!DEFINITION] Symmetric encryption
> Encryption in which the sender and the receiver use the same secret key. The key that scrambles the message also unscrambles it.

The Caesar cipher is symmetric. If the key is "shift by 3", the sender moves every letter three places forward and the receiver moves every letter three places back. Both need to know the number 3, and anyone else who learns it can read everything.

Computers use much stronger symmetric ciphers. The most common is AES, the Advanced Encryption Standard, which the American standards agency NIST chose in an open competition and published in 2001. AES scrambles data in blocks of 128 bits (16 bytes), with keys 128, 192 or 256 bits long. It substitutes and shuffles the bits of each block many times, until they look like random noise.

Two qualities make symmetric encryption the workhorse of the internet. The first is strength. Nobody knows a way to read AES ciphertext that is meaningfully faster than trying keys one by one, and a 128-bit key has $2^{128}$ possible values, about $3.4 \times 10^{38}$. A billion computers, each testing a billion keys every second, would need about $1.1 \times 10^{13}$ years to try them all, roughly 781 times the age of the universe. The second is speed. Most laptop and phone processors have circuits built for AES and encrypt gigabytes every second.

### The key distribution problem {#key-distribution}

Symmetric encryption has one serious weakness, unrelated to its mathematics. Before your browser and an online shop can use AES, both need the same key. The shop is a stranger far away, and you cannot visit it. If your browser sent a key across the internet in plain text, every router on the way could copy it and read everything encrypted with it. Any channel that carries the key is exactly as exposed as the channel that carries the messages.

> [!DEFINITION] Key distribution problem
> The problem of getting a shared secret key to both people safely, before they have any safe way to talk to each other.

Picture posting a valuable item to a friend in a locked box. If you pack the key in the same parcel, a dishonest worker at the sorting office can take the key and open the box. If you post the key separately, the same worker can collect that envelope too, because both pass through the same office. Every route for the key is a route the thief can watch, as Figure 1 shows.

![Two rows. In the first, the box and its key travel in one parcel from you through a sorting office to your friend, and the worker there sees both. In the second, the box and the key travel separately, but both still pass through the same sorting office, where the worker sees both again.](figures/keybox.svg)
*Figure 1. Posting the key with the box, or separately, leaves both in reach of anyone who handles the post.*

For centuries, armies and governments solved the problem with trusted couriers who carried books of keys by hand. That works for a small group that meets in advance. It cannot work on the internet, where you connect to websites you have never visited, and the number of keys explodes as groups grow: if every pair of people wants its own key, 10 people need 45 keys and 1,000 people need 499,500. A way out arrived in the 1970s, from a completely different idea.

<Quiz id="q1" />

## Public-key encryption: two keys {#asymmetric}

Picture a mailbox with a slot in the front and a locked door at the back. Anyone can push a letter through the slot, but only the owner, who holds the key to the door, can take letters out. Putting a letter in needs no secret; getting one out does. Public-key encryption works the same way, with two different keys.

> [!DEFINITION] Asymmetric (public-key) encryption
> Encryption with a pair of keys that belong together mathematically. The **public key** may be given to anyone and is used to encrypt. The **private key** is kept secret by its owner and is the only key that can decrypt what the public key encrypted.

Alice and Bob show how the pair is used.

1. Bob's computer makes a key pair. Bob keeps the private key on his machine and publishes the public key, for example on his website.
2. Alice fetches Bob's public key and uses it to encrypt her message.
3. She sends the ciphertext across the internet. The routers on the way see only scrambled data.
4. Bob decrypts the ciphertext with his private key.

![A sequence between Alice on the left and Bob on the right. Arrow one carries Bob's public key from Bob to Alice. In step two Alice locks her message with it. Arrow three carries scrambled ciphertext from Alice to Bob, and routers in between see only that. In step four Bob opens it with his private key, which stays on his computer.](figures/public-key.svg)
*Figure 2. Only the public key and the ciphertext travel. The private key never leaves Bob's computer.*

Alice needed no secret of her own, and Bob's private key stayed on his computer, so nothing secret crossed the network and the key distribution problem is gone. A thief who copies Bob's public key gains nothing from it, because the public key can lock messages for Bob and cannot open them. That is why Bob can publish it.

### One-way mathematics {#one-way}

One key can lock and a different key open because the method rests on a calculation that is easy to do and very hard to undo. The best-known public-key method, RSA, named after the initials of its three inventors, uses multiplication.

> [!DEFINITION] Factoring
> Finding the prime numbers that multiply together to give a number. A prime is a whole number above 1 that no whole number divides exactly except 1 and itself, such as 2, 3, 5, 7 and 11.

For small numbers both directions are easy: 3 times 5 is 15, and anyone can see that 15 is 3 times 5. Multiplying 61 by 53 takes a minute with pen and paper and gives 3,233. Now go backwards: given only 3,233, which two primes made it? The general method is to try dividing by the primes in turn, 2, then 3, then 5, and so on. The first one that divides 3,233 exactly is 53, the 16th prime on the list. Every extra digit makes this search much longer, while the multiplication stays quick.

RSA uses numbers about 600 digits long: a 2,048-bit number, a common size, has 617 decimal digits. A computer multiplies two primes of about 300 digits each in a tiny fraction of a second, but undoing the multiplication with the best methods known would keep every computer on Earth busy for billions of years. In RSA the product goes into the public key and the private key is built from the two primes. Whoever can split the product can rebuild the private key, so the private key is safe exactly as long as factoring stays out of reach. Other public-key methods rest on similar one-way problems.

> [!DEEPER] Going deeper
> **A public-key lock small enough to work by hand.** This toy is for learning only; real systems use a carefully tested library and much larger numbers. Bob picks the primes 3 and 11 and publishes their product, 33, together with a lock number, 3. He keeps a private number, 7. Messages are numbers smaller than 33.
>
> - **Encrypting.** Alice's message is 4. She multiplies three 4s together, $4^3 = 64$, and keeps only the remainder after dividing by 33, which is 31. She sends 31.
> - **Decrypting.** Bob multiplies seven 31s together, $31^7 = 27{,}512{,}614{,}111$, and keeps the remainder after dividing by 33, which is 4: Alice's message.
>
> Bob found 7 from his secret primes. He worked out $(3 - 1) \times (11 - 1) = 20$ and chose 7 because $3 \times 7 = 21$ is one more than 20. That rule makes decrypting undo encrypting for every message from 0 to 32. Anyone who could split 33 into $3 \times 11$ could repeat Bob's calculation, which is why real primes have hundreds of digits.

### Why not use public keys for everything? {#hybrid}

Public-key encryption has a price: it is slow. It needs arithmetic on numbers hundreds of digits long and takes roughly 100 to 1,000 times as long as symmetric encryption for the same data. That is fine for a short secret, such as a key, and far too slow for whole web pages and video.

| | Symmetric (AES) | Public-key (RSA) |
|---|---|---|
| Keys | One shared secret key | A public key and a private key |
| Speed | Very fast | Roughly 100 to 1,000 times slower |
| Weak point | Getting the key to the other side | Too slow for large amounts of data |

The two kinds fit together. A computer can use the slow public-key method once, to deliver a fresh symmetric key safely, and then use fast symmetric encryption for everything else. This combination is called **hybrid encryption**, and every secure website uses it.

<Quiz id="q2" />

## HTTPS and TLS: the handshake {#https}

> [!DEFINITION] HTTPS and TLS
> HTTPS is ordinary HTTP, the language of browsers and web servers, sent through an encrypted connection. The encryption comes from TLS (Transport Layer Security), a set of rules two computers follow to agree on keys and then encrypt everything they exchange. TLS replaced an older system called SSL, and many people still say SSL when they mean TLS.

For an `https://` address, your browser sets up a TLS connection, in a step called the **handshake**, before it sends any HTTP request. Simplified, the handshake has four steps, shown in Figure 3.

1. **Hello.** The browser greets the server and lists the encryption methods it can use.
2. **The server's certificate.** The server picks a method and sends its digital certificate, a document that contains the server's public key and is signed by an organisation the browser trusts.
3. **Agreeing on a key.** The browser and the server use public-key mathematics to agree on a fresh symmetric key, without sending that key across the network in readable form.
4. **Encrypted data.** Every request and response from then on is encrypted with the new key, using a fast symmetric cipher such as AES.

> [!DEFINITION] Session key
> A temporary symmetric key made for one connection and thrown away when the connection ends.

![A sequence diagram between Browser and Server in two phases. Handshake phase, public-key work done once: step 1 hello from browser to server, step 2 the server certificate with the public key from server to browser, step 3 both agree on a session key. Data phase, fast symmetric encryption: step 4 the encrypted request goes to the server and the encrypted response comes back. Routers in between see only scrambled bytes.](figures/handshake.svg)
*Figure 3. The handshake does the slow public-key work once; the session key then protects every request and response.*

Step 3 hides a simplification. In the simplest scheme the browser invents the session key, locks it with the server's public key and sends it, and only the server can open it. Modern TLS goes further: each side contributes a random ingredient, both compute the same key from the two ingredients, and the key itself never travels. The idea stays the same: public-key mathematics works for a moment at the start, and the symmetric key does the rest.

The whole connection resembles a guarded door: the guard checks your identity card and you agree on a code word, which is slow, careful work, and then you both step into a soundproof room and talk freely.

The difference in speed is large. Suppose a laptop encrypts with AES at 1 gigabyte per second and public-key encryption is 1,000 times slower. A 2-gigabyte film takes 2 seconds to encrypt with AES; with public-key encryption alone it would take 2,000 seconds, about 33.3 minutes. With hybrid encryption it costs the 2 seconds plus one quick handshake. Paying a large cost once so that the ongoing work is cheap appears all over computing: a compiler, as [From Source Code to Machine Code](/from-source-code-to-machine-code) showed, translates a program slowly once, and the result then runs fast every time.

> [!DEEPER] Going deeper
> The current version, TLS 1.3, finished in 2018, makes step 3 a key exchange in the style invented by Whitfield Diffie and Martin Hellman: browser and server each pick a random secret number, send each other a value computed from it, and combine what they receive with their own secret into the same session key. An eavesdropper sees both values but cannot compute the key from them. The server certificate is then used for something different: the server signs the handshake with its private key, which proves that it holds the key that matches its certificate. Because every connection makes fresh secrets and throws them away afterwards, a thief who records today's traffic and steals the server's private key next year still cannot decrypt the recording. This property is called forward secrecy. The cryptography series follows the handshake message by message in [the TLS 1.3 handshake](/tls-1-3-handshake).

<Quiz id="q3" />

## What the padlock promises {#padlock}

The padlock, or a similar icon, beside an `https://` address promises two things.

1. **The connection is encrypted.** Nobody between you and the server, on the café Wi-Fi or at any router, can read what you send and receive, or change it without being noticed.
2. **The server is the real owner of the name.** If the address bar says `yourbank.example`, the computer on the other end proved that it controls that name.

The padlock does not say that the website is honest. Anyone can register a domain name, and a server certificate only shows that whoever runs the site controls its name. A server certificate can be had free of charge in minutes, so scam websites use HTTPS too. A padlock on `yourbank-login-help.example` means that your connection to the scammers is private.

### Server certificates and the chain of trust {#certificates}

> [!DEFINITION] Digital certificate
> A digital document that ties a domain name to a public key, signed by a certificate authority to show that it is genuine.

> [!DEFINITION] Certificate authority (CA)
> An organisation that checks that whoever asks for a certificate really controls the domain name, and then signs the certificate. Browsers and operating systems come with a built-in list of certificate authorities they trust.

A digital signature runs public-key mathematics the other way round: the certificate authority signs with its private key, and anyone can check the signature with its public key, which your browser already has. Nobody without that private key can forge a digital certificate the browser accepts.

Your browser accepts a server's public key through a chain of trust with three links, shown in Figure 4:

1. The browser trusts the certificate authority, because the authority is on its built-in list.
2. The certificate authority signed the server certificate, and the browser checks that signature.
3. The server certificate vouches for the server's public key, and during the handshake the server proves that it holds the matching private key.

![Four boxes stacked from top to bottom, joined by three arrows: Your browser, with its built-in list, trusts the Certificate authority; the authority signed the server certificate for shop.example; that certificate vouches for the server, which proves it holds the matching private key.](figures/chain.svg)
*Figure 4. The three links of the chain of trust. If any link is missing, the browser refuses the connection.*

The third link matters as much as the others. Anyone can download a copy of a server certificate, but the copy is useless to an impostor without the matching private key.

### The red warning screen {#warning}

If any link breaks, the browser stops and shows a full-page warning such as "Your connection is not private". The common causes are an expired server certificate (they are valid only for a limited time, and the owner forgot to renew), a server certificate issued for a different name, and someone in the middle presenting a fake certificate to intercept your traffic. The first two are innocent mistakes and the third is an attack, but all three look the same on your screen.

Clicking past the warning is reasonable only when nothing is at stake, such as reading a bus timetable on your own home network. On a network you do not control, or wherever a password or card number is asked for, close the page. An encrypted connection to an impostor protects nothing: the encryption worked, and what failed was the check of who is on the other end.

<Quiz id="q4" />

## Storing passwords as hashes {#hashing}

HTTPS protects data while it travels, but the website must also store something to check your password against at every login. If the website kept passwords as typed, one break-in would hand every customer's password to the intruder. Careful websites keep a hash of each password.

> [!DEFINITION] Hash function
> A calculation that turns an input of any length into a short output of fixed size, called a hash or digest, which looks random. A good hash function is **one-way** (nobody can work back from the hash to the input), **deterministic** (one input produces one hash, every time) and **sensitive** (a tiny change in the input changes the hash completely).

A toy hash, small enough to work by hand, shows the idea. Call it toyhash: turn each letter into its position in the alphabet (a is 1, b is 2, up to z, which is 26), let each digit keep its value, add everything up, multiply the total by 7, and keep only the last two digits. The table works it out for the password sunshine42.

| Part of sunshine42 | Values | Sum |
|---|---|---|
| letters s, u, n, s, h, i, n, e | 19 + 21 + 14 + 19 + 8 + 9 + 14 + 5 | 109 |
| digits 4, 2 | 4 + 2 | 6 |
| everything | 109 + 6 | 115 |

Seven times the total, 115, is 805, and the last two digits give the hash: 05.

Computing it again gives 05 again: that is what deterministic means. Change the last character to make sunshine43, and the total becomes 116, seven times that is 812, and the hash jumps to 12: that is sensitivity. In other ways toyhash is a poor hash. It has only 100 possible outputs, from 00 to 99, so huge numbers of passwords share each one: the word cafe gives $3 + 1 + 6 + 5 = 15$ and $7 \times 15 = 105$, so cafe also hashes to 05. It is also easy to run backwards, because any password whose total ends in 15 hashes to 05.

Real hash functions keep determinism and sensitivity and fix the weaknesses. A widely used one, SHA-256, produces 256 bits, written as 64 hexadecimal digits (see [Bytes, Hexadecimal, Text and Images](/bytes-hex-text-and-images)). The SHA-256 hash of sunshine42 begins `473fc524`, and that of sunshine43 begins `ccb618f4`; 136 of the 256 bits differ, close to the half you would expect from two random answers. Nobody knows how to run SHA-256 backwards, and nobody has ever found two inputs with the same SHA-256 hash.

A website uses the hash in two steps, shown in Figure 5.

- **Creating an account.** You choose a password. The server hashes it, stores only the hash and forgets the password.
- **Logging in.** You type your password. The server hashes what you typed and compares the result with the stored hash. If they match you are in; otherwise you are refused.

![Two rows of boxes. Sign up: you choose sunshine42, the server hashes it to 05, the server stores only 05. Log in: you type sunshine42, the server hashes it to 05 and compares with the stored 05. Below, two outcomes: 05 matches, you are in; a typo, sunshine43, hashes to 12, which does not match, refused.](figures/password-flow.svg)
*Figure 5. Signing up stores only the hash; logging in hashes what you type and compares the two hashes, here with toyhash.*

A thief who copies the stored hashes gets no passwords, only the chance to guess, hash each guess and compare, which takes far too long for a long password that nobody else uses.

Encrypting the passwords would be worse. Encryption can be undone with the key, and the key would have to sit on the same servers, where an intruder who steals the database is likely to find it. Hashing needs no key, because the website never has to read a password back; it only compares two hashes.

<Quiz id="q5" />

## Dictionary attacks and salt {#salt}

Thieves start with lists of millions of passwords that real people use, taken from earlier break-ins, plus common words and their variations.

> [!DEFINITION] Dictionary attack
> Hashing every password in a list of common passwords and comparing the results with stolen hashes. Each match reveals a password.

Determinism helps the attacker: if two customers both chose password123, their stored hashes are identical, and cracking one cracks both. An attacker can even hash a list of common passwords once and match the results against every stolen database in seconds. The fix is to make every user's hash different, even when the passwords are the same.

> [!DEFINITION] Salt
> A random string, different for every user, that the website adds to the password before hashing. The salt is stored in plain view next to the hash and does not need to be secret.

Alice and Bob both chose sunshine42. With SHA-256 and a different salt for each, their stored hashes have nothing in common:

| User | Salt | Stored hash begins |
|---|---|---|
| Alice | `kqvz` | `c1cd6dad` |
| Bob | `tmwd` | `53d12527` |

At login the server adds the user's salt to the typed password before hashing. An attacker with the salts must redo the guessing for every user separately, and a list of hashes made in advance matches nothing. The salt is not a second password; its only job is to make each user's hash unique.

> [!DEEPER] Going deeper
> Careful websites also use a hash that is deliberately slow and memory-hungry, designed for passwords. Common choices are bcrypt, scrypt, PBKDF2 and Argon2. A login waits a fraction of a second, which nobody notices, but an attacker's guessing slows down by a factor of thousands or more, and the memory each guess needs stops graphics cards from running huge numbers of guesses side by side. The cryptography series explains how these functions are built in [Password Hashing and Key Derivation](/password-hashing-and-kdfs).

<Quiz id="q6" />

## Strong passwords and two-factor login {#strength}

How long a thief needs depends on how many passwords are possible. Suppose the thief's equipment tries 1,000,000,000 (one billion) guesses every second, which a single good graphics card can manage against a fast hash. A keyboard offers 94 characters: 26 lowercase letters, 26 capitals, 10 digits and 32 symbols. In the table, $10^{15}$ means 1 followed by 15 zeros.

| Password made of | Possible passwords | Time to try them all |
|---|---|---|
| 8 random lowercase letters | $26^8$, about 209 billion | about 3.5 minutes |
| 8 random keyboard characters | $94^8$, about $6.1 \times 10^{15}$ | about 70.6 days |
| 12 random lowercase letters | $26^{12}$, about $9.5 \times 10^{16}$ | about 3 years |
| 4 random words from a list of 7,776 | $7776^4$, about $3.7 \times 10^{15}$ | about 42.3 days |
| 6 random words from a list of 7,776 | $7776^6$, about $2.2 \times 10^{23}$ | about 7 million years |
| 20 random keyboard characters | $94^{20}$, more than $10^{39}$ | about $9.2 \times 10^{22}$ years |

The main lesson is that length matters most. Twelve lowercase letters beat eight characters from the whole keyboard, because every extra character multiplies the count again. Words work the same way: four random words are about as hard to guess as eight random keyboard characters and much easier to remember, and each extra word multiplies the count by 7,776. Twenty random keyboard characters would take more than a million million times the age of the universe, which is 13.8 billion years. A slow password hash makes every row longer still.

The table assumes passwords chosen at random, and people rarely choose that way. A password like password123 sits near the top of every attacker's list and falls in the first second, however long it looks.

### Reuse, credential stuffing and password managers {#managers}

The worst password habit is reusing one password on several websites. When one website's passwords are cracked, attackers try the same email address and password everywhere else.

> [!DEFINITION] Credential stuffing
> Trying usernames and passwords leaked from one website on many other websites, automatically. Many account takeovers happen exactly this way.

Nobody can remember a long, random, different password for every website. A **password manager** is an app that does it for you: you remember one strong master password, for example a string of random words, and the manager generates a long random password for every website and fills it in when you log in. It fills a password in only on the website it belongs to, so a fake page at a look-alike address gets nothing. If one website leaks its passwords, only that one account is affected.

### Two-factor authentication {#two-factor}

Even a perfect password can be stolen without your noticing, by a fake page, a glance over your shoulder or a leak. Two-factor authentication makes a stolen password useless on its own.

> [!DEFINITION] Two-factor authentication
> Logging in with two independent proofs of a different kind, usually something you know (the password) and something you have (your phone).

The most common second proof is a code from an authenticator app on your phone. The code has six digits and changes every 30 seconds. At setup, the website and the app share a secret, usually by your phone scanning a square QR code; from then on both compute the code from that secret and the current time, so they agree without any message passing between them. A thief with your password but not your phone must guess the code, and a random guess is right only one time in 1,000,000.

Codes sent by text message (SMS) are weaker. An attacker can phone your mobile company, pretend to be you and have your number moved to a new SIM card, and then receives your texts, codes included. App codes never leave your phone. Still, a text-message code is much better than no second factor.

If you make one change after reading this chapter, turn on two-factor authentication, starting with your email. Email comes first because the "forgot your password" link of almost every other website sends its reset message there.

<Quiz id="q7" />

## Common threats {#threats}

Attackers go around encryption, hashing and two-factor login, through people, software and the network.

### Phishing {#phishing}

> [!DEFINITION] Phishing
> A message or website made to look as if it came from someone you trust, which tricks you into giving away a password, card number or other secret.

Phishing attacks the person, so encryption cannot stop it. A typical phishing email looks like this:

> **From:** `service@maplebank-secure-mail.example`
>
> **Subject:** Final notice: your account will be closed
>
> Dear Customer, we detected unusual activity on your account. To avoid closure, confirm your details within 12 hours.
>
> [Confirm my account]

It shows four warning signs:

| Sign | In this email |
|---|---|
| The sender's domain does not match the real company | the bank's real domain would be maplebank.example |
| A generic greeting | "Dear Customer", where your bank would use your name |
| Invented urgency | "within 12 hours", so you act before you think |
| The link goes somewhere other than it claims | the button leads to a different domain |

Resting the mouse pointer on a link without clicking (on a phone, pressing and holding it) shows where it really leads. Here that might be maplebank.account-check.example, a domain that only starts with the bank's name: the words on a link can say anything, but the browser opens the address behind them. Look-alike addresses are common too, such as mapplebank.example with a doubled p. The defences are habits: read the address before typing a password, distrust any message that hurries you, and reach important websites by typing their address yourself or using your own bookmark instead of the link in the message.

### Malware {#malware}

> [!DEFINITION] Malware
> Software written to do harm: to steal data, to lock your files and demand a ransom, to spy on you, or to use your computer for someone else's purposes.

Malware usually arrives in a program from an untrusted source, in an email attachment, or from a hacked website that exploits a flaw in your browser. Two defences come first. One is built into the operating system: as [Files, System Calls, Drivers and Many Cores](/files-system-calls-and-devices) explained, ordinary programs run in user mode, where the processor stops them from touching the hardware or other programs' memory directly. The other is up to you: install updates. Many updates repair exactly the security holes that attackers are already using.

### Eavesdroppers in the middle {#mitm}

> [!DEFINITION] Man-in-the-middle attack
> An attack in which someone secretly places themselves between two parties, reads what they send each other, and may change it.

On public Wi-Fi in a café, a hotel or an airport, an attacker can sit between your device and the router, or set up a fake network with a convincing name. Without encryption the attacker reads everything. With TLS the attacker sees much less:

| Attacker sees | Without HTTPS | With HTTPS |
|---|---|---|
| Which server you connect to | yes | yes |
| When you connect and how much data flows | yes | yes |
| Your password as you log in | "password: hunter" in plain text | scrambled bytes such as kQ#zW!pX |
| The pages you read and the messages you send | yes | no |

TLS also stops the attacker from changing your traffic unnoticed or posing as the website, unless you click through the red warning screen.

### Layers of defence {#defence-layers}

No single measure is enough. HTTPS does nothing against phishing, because you hand the secret to the scammer yourself. Salted hashing cannot save a password like password123. A strong password does not help once you type it into a fake site, though two-factor login still does. Real security comes in layers: encryption and authentication in the network, careful storage on servers, and alert habits at the keyboard.

<Quiz id="q8" />

## Exercise: a parcel that needs a fee {#exercise}

On a café's free Wi-Fi, a text message says your parcel is held until you pay a small fee. Its link opens a page at parcel-redelivery-fee.example with a padlock and a form asking for your card number and your email password. (a) What does the padlock tell you? (b) Which warning signs are present? (c) What should you do? (d) Suppose you had already typed your email password, and you use the same password at your bank. Which defences would still protect you?

> [!SOLUTION] Show solution
> 1. **The padlock.** It says only that the connection is encrypted and that the server controls the name parcel-redelivery-fee.example. It says nothing about who runs the site or whether they are honest; anyone can get a server certificate for a name they register.
> 2. **The warning signs.** The message invents urgency, it came with a link, the domain belongs to no delivery company you know, and the page asks for your email password, which a delivery company has no reason to need.
> 3. **What to do.** Close the page. If you are expecting a parcel, look it up on the delivery company's own app or site.
> 4. **What still protects you.** Two-factor authentication on your email and your bank means the stolen password alone does not let the attacker in. Change the email password at once, on the real site, and the bank password too, because you reused it. A password manager would have prevented the reuse, and it would not have filled in your password on this page, because the address does not match your email provider.

## Going further {#going-further}

Password hashes and salts are records in a website's database. The next chapter, [Databases: Tables, Queries, Indexes and Transactions](/databases-tables-queries-and-indexes), shows how such records are stored and found quickly. The cryptography series tells the full story, starting with [What Cryptography Does](/what-cryptography-does), opens the AES cipher round by round in [AES (Rijndael)](/aes-rijndael), follows a real connection in [the TLS 1.3 handshake](/tls-1-3-handshake) and builds slow password hashes in [Password Hashing and Key Derivation](/password-hashing-and-kdfs).
