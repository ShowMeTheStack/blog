---
title: "How the Web Works: URLs, HTML, CSS, JavaScript and Cookies"
slug: "how-the-web-works"
date: "2026-12-24"
updated: "2026-12-24"
description: "What happens between tapping a link and seeing a page: how a web address is read, how HTML, CSS and JavaScript build the page, how the browser fetches it, how cookies let a site remember you, and why all of it needs encryption."
tags: [how-computers-work, web, url, html, css, javascript, browser, cookies, encryption, beginners]
series: "how-computers-work"
series_order: 29
teaches: [hcw-web-vs-internet, hcw-url, hcw-html, hcw-hyperlink, hcw-css, hcw-javascript, hcw-browser-sandbox, hcw-page-loading, hcw-stateless, hcw-cookie, hcw-session-cookie, hcw-third-party-cookie, hcw-plaintext-risk, hcw-encryption-idea, hcw-caesar-cipher, hcw-key-space]
mentions: [http, https, dns, tcp, port, ip-address, tls, jit-compilation, same-origin-policy, gdpr, kerckhoffs-principle, brute-force-attack]
prerequisites: [routers-tcp-udp-and-dns, network-layers-wireless-and-firewalls, bytes-hex-text-and-images, counting-in-binary]
merged_from: []
---

A friend sends you a link to a cake recipe and you tap it. A moment later your phone shows a page with a title, a photo of the cake, a list of ingredients and a button that saves the recipe to your favourites. When you return a week later, the site still knows who you are and shows your saved recipes.

Each part of that has a name. The link is a web address called a URL. The page arrived as a text document written in HTML, its colours and layout came from CSS, and the save button works through a small program written in JavaScript. The browser fetched them with the protocols of the last three chapters, and the site recognised you because your browser kept a small note for it, called a cookie. The last two sections ask who else can read this traffic on its way, and introduce the idea that protects it: encryption.

## The web and the internet {#web-and-internet}

People say "on the internet" and "on the web" as if the two meant the same thing. They are different things.

> [!DEFINITION] The internet
> The internet is the worldwide network of connected computers: the cables, radio links and routers, together with the protocols, such as IP and TCP, that move packets between any two machines on it.

> [!DEFINITION] The World Wide Web
> The World Wide Web, or the web for short, is an enormous collection of linked pages and files. They are kept on computers called web servers and read in a browser, and the browser and the servers talk to each other in HTTP.

Think of a railway network. The tracks, stations and signals are the internet: they move things from place to place and do not care what is carried. The web is one service that runs on those tracks, like the passenger trains. Other services share the same tracks with their own timetables. Email travels between mail servers with its own protocols, SMTP for sending a message and IMAP for reading a mailbox. A video call uses protocols built for live sound and pictures, such as WebRTC, and online games mostly use protocols that their makers designed for them. Each service brings its own rules for what its messages look like, in the application layer described in [the chapter on network layers](/network-layers-wireless-and-firewalls#layers).

If every web server in the world were switched off one evening, the internet would keep running: emails, calls and games need no web server. The reverse does not hold. The web needs everything underneath it: signals and radio waves, packets and IP addresses, TCP, DNS to turn names into addresses, and HTTP to ask for pages. People who say they are "browsing the internet" almost always mean the web.

The web began in 1989, when Tim Berners-Lee, who worked at CERN, the European physics laboratory near Geneva, proposed a system of linked documents so that scientists could share their work and point from one paper to another.

<Quiz id="q1" />

## URLs: an address for everything {#urls}

Each page, photo, video or file on the web can be found at an address of its own, so that a browser can ask for exactly that one thing.

> [!DEFINITION] URL
> A URL, short for Uniform Resource Locator, is the address of one thing on the web, such as a page or a picture. It says how to fetch the thing, which server holds it, and where it is on that server.

An online bookshop might keep its list of science books, sorted from cheapest to dearest, at the URL https://shop.example.com/books/science?sort=price. Figure 1 splits it into its four parts.

![The URL https://shop.example.com/books/science?sort=price written across the top, with each of its four parts in its own colour and underlined. A line runs down from each part to a box below it: https:// to a box labelled protocol, how to talk; shop.example.com to domain, which server; /books/science to path, which page on it; ?sort=price to query, extra settings. Underneath, the shorter URL https://www.example.com has only two coloured parts, protocol and domain, with the note that the browser then asks for the path made of a single slash.](figures/url.svg)

*Figure 1. The four parts of a URL, and a URL with only two of them.*

| Part | In this URL | What it says |
|---|---|---|
| Protocol | https | The language the browser should speak to the server. http means HTTP, the HyperText Transfer Protocol, and https is its secure form, in which everything is encrypted on the way. The characters :// come after it. |
| Domain | shop.example.com | The name of the server. DNS turns this name into an IP address, as [the DNS section](/routers-tcp-udp-and-dns#dns) showed. |
| Path | /books/science | Which page on that server. Slashes separate the parts, like folders inside folders. |
| Query | ?sort=price | Extra settings for the page. It starts with a question mark, and each setting is a name, an equals sign and a value. |

The query changes what the server sends back without naming a different page: with ?sort=title the same list comes back in alphabetical order. Several settings are joined with an ampersand, as in ?sort=title&page=2, which asks for page 2 of that list. Search boxes and filters on shopping sites work this way: what you type or tick ends up in the query.

Not every URL has all four parts. The shortest useful one has only a protocol and a domain, such as https://www.example.com. With no path, the browser asks the server for its main page, whose path is a single slash.

A link on a page is a URL that the page's author wrote into the page. Clicking or tapping the link tells the browser to fetch that URL, and the address bar then shows it.

Reading the domain of a URL also protects you. Scam messages contain links that look like a real company's address at first glance, and they rely on people not reading the address bar. The owner of a domain is found at its right-hand end. In shop.example.com, the name example.com belongs to the company, and shop is a name it chose for one of its servers. Compare these two addresses:

- https://bank.example.com/login
- https://bank.example.com.sign-in.example.net/login

The second one begins with the bank's name, but its domain ends in example.net, so it belongs to whoever owns example.net. Anyone who owns a domain may put whatever they like to the left of it. For most addresses the owner is named by the last two parts of the domain. Some countries use three, as in bbc.co.uk.

> [!DEEPER] Going deeper
> A URL may end with a hash sign and a name, such as #ingredients. This part, called the fragment, points to one place inside the page. The browser keeps it to itself: it fetches the whole page and then scrolls to that place, so the server never sees the fragment. A URL can also name a port after the domain, as in https://www.example.com:8443/, for a server that waits on an unusual port. Without one, https means port 443 and http means port 80.

<Quiz id="q2" />

## HTML: what is on the page {#html}

When a browser asks for a URL that names a page, the server sends back a document written in HTML. It is plain text, the kind you could type into a notes app, with extra marks that say what each piece of the text is.

> [!DEFINITION] HTML and tags
> HTML, the HyperText Markup Language, describes the content of a web page and how it is organised: which text is a heading, which is a paragraph, where a picture goes and which words form a link. It does this with tags, which are short labels between angle brackets. Most tags come in pairs: an opening tag such as `<p>` goes before a piece of text and a closing tag with a slash, `</p>`, goes after it.

A bakery's home page needs only a handful of tags:

| Tag | What it marks | On the bakery's page |
|---|---|---|
| `<title>` and `</title>` | The page's name, shown on the browser tab | Rosa's Bakery |
| `<h1>` and `</h1>` | A heading of the top level, shown largest | Fresh bread every morning |
| `<p>` and `</p>` | A paragraph of text | We bake rye, sourdough and white loaves. |
| `<img src="loaf.jpg">` | A picture, fetched from the file named after src | A photo of a loaf |
| `<a>` and `</a>` | A link; the opening tag also holds href and the address the link leads to | See the menu |

The whole document sits between `<html>` and `</html>`. Inside, a part marked `<head>` holds facts about the page, such as its title, and a part marked `<body>` holds what appears on the screen. The very first line, `<!DOCTYPE html>`, tells the browser that the document is modern HTML. Smaller headings use the tags `<h2>` to `<h6>`.

The picture tag has no closing partner, since nothing goes inside a picture. In the link tag, a stands for anchor and href for "hypertext reference", the address the link leads to.

HTML is called a markup language because it marks up text, much as an editor marks a typed manuscript with notes such as "title" or "new paragraph". It cannot add two numbers or make a decision, so it is not a programming language. It says what each part of the page is, and leaves the question of how the parts look to the next section. The browser reads the tags from top to bottom and builds the page from them.

Every page, however fancy it looks, reaches your browser as HTML text of this kind. On a laptop, most browsers show the text if you press Ctrl+U, or Cmd+Option+U on a Mac. This is called viewing the page source.

> [!DEFINITION] Hypertext and hyperlinks
> Hypertext is text that you do not have to read in order, because parts of it lead to other texts. A hyperlink, or link, is one of those parts: a word, a picture or a button that takes you to another page when you click it.

Links make the web a web. Anyone may link to any page without asking its owner, and no central office keeps a list of pages. The links therefore form a tangled mesh that crosses itself everywhere, much like a spider's web.

<Quiz id="q3" />

## CSS: how the page looks {#css}

A page made of HTML alone looks plain. Every browser has a default look: black text on a white background, headings in large bold letters, and links in blue and underlined. The bakery wants warm colours, a friendlier font and its photo beside the text rather than above it.

> [!DEFINITION] CSS
> CSS, short for Cascading Style Sheets, is the language that describes how a page looks: colours, fonts, sizes, spacing, borders, backgrounds and where each part sits on the screen.

A piece of CSS is a list of rules. Each rule names the kind of part it applies to and then, between curly brackets, sets some properties of that part. The bakery's style file could begin with these two rules:

- `h1 { color: brown; font-size: 32px; }`
- `p { color: #333333; line-height: 1.5; }`

The first rule makes every top-level heading brown, with letters 32 pixels in size. The second makes paragraphs dark grey and spaces their lines out to 1.5 times the size of the letters, which makes long text easier to read. The colour #333333 is written in hexadecimal, like the colours in [the chapter on bytes](/bytes-hex-text-and-images#rgb): red, green and blue are each 33 in hex, which is 51 out of 255. All three lights are equally dim, and the result is a dark grey.

HTML and CSS are kept apart on purpose, so that either one can change without touching the other. A whole website usually shares one style file. If a site's 400 pages all use the same file, changing one line of that file changes the headings on all 400 pages at once. If each page carried its own styling, the same change would take 400 separate edits. A different style file can also give the same content a new look, such as a dark mode for night-time reading or a plain version for printing, without changing a single word of the HTML.

> [!DEEPER] Going deeper
> The word "cascading" refers to what happens when several rules set the same property of the same part of a page, for example the browser's default colour for headings and the site's own colour. The rules are applied in a fixed order of precedence. The site's rules beat the browser's defaults. Among the site's rules, the more specific one wins, so a rule for one particular heading beats a rule for all headings. Between two rules that are equally specific, the one that comes later in the file wins.

## JavaScript: what the page does {#javascript}

HTML and CSS describe a page that sits still. The bakery also wants a button that adds a loaf to an order and updates the order on the screen at once, without loading a new page. That needs a program.

> [!DEFINITION] JavaScript
> JavaScript is a full programming language whose programs run inside the browser, on your own device. A page names its JavaScript files in its HTML, in the same way as it names its pictures, and the browser downloads them with the page and runs them.

JavaScript lets a page react when you tap a button, change its text, check a form before it is sent (that an email address contains an @ sign, say), fetch new information while you read, and animate menus and pictures. When part of a page changes without the whole page reloading, such as a new chat message appearing, JavaScript is almost always behind it. The browser runs it with an interpreter and a just-in-time compiler, as described in [the chapter on interpreters](/linkers-loaders-and-interpreters#jit).

The three languages divide the work of a page:

| Language | Its job | It answers |
|---|---|---|
| HTML | Structure | What is on the page? |
| CSS | Style | How does it look? |
| JavaScript | Behaviour | What does it do? |

A house makes a good comparison. HTML is the rooms, walls and doors. CSS is the paint, the curtains and the furniture. JavaScript is the wiring that makes the light come on when you press a switch and the bell ring when someone presses the doorbell. Nearly every modern page uses all three, and Figure 2 shows them added one at a time.

![Three versions of the bakery's page, one above another. The first, labelled HTML alone, has a black heading reading Fresh bread every morning, a line of black text, a grey box standing for the photo and a blue underlined link reading See the menu. The second, labelled with CSS added, has a cream background, a brown heading, the photo on the left with the text beside it, and the link drawn as a brown button. The third, labelled with JavaScript added, looks like the second and also has a button reading Add a loaf and a line reading Loaves in your order: 1, which changed when the button was tapped.](figures/page.svg)

*Figure 2. The same content with only HTML, with CSS added, and with JavaScript added.*

There is a serious side to this. Opening a web page means running a program, written by someone you have never met, on your own device. Browsers make that acceptably safe by keeping the program in a walled-off play area, like a child's sandpit, under strict rules called the sandbox policy.

> [!DEFINITION] Sandbox policy
> The sandbox policy is the set of limits that a browser puts on a page's JavaScript. The program may change its own page and send requests over the network, but it cannot read the files on your device, install programs, or read the pages of other websites that you have open.

These limits are enforced by software, and software contains mistakes. Every so often someone finds a hole that lets a malicious page's code break out, which is called a sandbox escape. Browser makers close such holes quickly, which is the main reason browser updates arrive so often, and why an old browser that never updates is a real risk.

> [!DEEPER] Going deeper
> The rule that keeps sites apart is called the same-origin policy. The origin of a page is the protocol, domain and port of its URL taken together. A script may read the content of pages from its own origin, but not of pages from another origin unless that site allows it. So a script on a games site cannot read your mailbox in another tab, even though your browser is logged in to the mail site.

<Quiz id="q4" />

## From URL to pixels {#browser}

You type https://www.example.com/news into the address bar and press Enter. The browser goes through eight steps, and every earlier chapter on networks appears in them.

1. **Read the URL.** The browser splits it into its parts: the protocol https, the domain www.example.com and the path /news.
2. **Look up the address.** It asks DNS for the IP address of www.example.com and receives the four numbers that routers need. The work of DNS ends here.
3. **Connect.** It opens a TCP connection to that address on port 443, the port where web servers wait for HTTPS, as [the section on ports](/network-layers-wireless-and-firewalls#firewalls) explained. Because the protocol is https, the browser and the server also set up encryption for this connection, which [the next chapter](/encryption-https-and-passwords) explains.
4. **Ask for the page.** It sends the HTTP request GET /news, which means "give me the page at the path /news".
5. **Receive the HTML.** The server answers with the status 200 OK and the HTML document of the news page.
6. **Read the HTML.** The browser reads the document from top to bottom and finds the other files it names: a style file style.css, a picture logo.png and a script app.js.
7. **Fetch the rest.** It sends one more HTTP request for each of those files, all together rather than one after another.
8. **Draw the page.** It combines the HTML with the CSS rules to work out where everything goes and how it looks, runs the JavaScript, and colours in the pixels of the screen.

A page is therefore never fetched in a single request. Even this small page took 4 requests to the web server, one for the HTML and 3 for the files it names, and a large news site's page may need dozens or hundreds.

A simple timing model shows why fetching the files all together matters. Suppose a round trip to the DNS resolver takes 10 milliseconds (ms) and a round trip to the web server takes 40 ms, and ignore the time the machines spend working. The lookup takes one round trip to the resolver. The TCP handshake, the encryption setup and the request for the HTML each take one round trip to the server, and so does fetching the 3 files when they are requested together. Figure 3 draws the result.

![A timeline with a time axis running from 0 to 200 milliseconds. Bars, one per row: DNS lookup from 0 to 10 ms; TCP handshake from 10 to 50; secure setup from 50 to 90; GET /news from 90 to 130; then style.css, logo.png and app.js, all three side by side in time from 130 to 170. A dashed line at 170 marks the page as ready. A note says that fetched one after another the files would finish at 250 ms.](figures/waterfall.svg)

*Figure 3. Loading the news page under the timing model.*

$$10 + 40 + 40 + 40 + 40 = 170 \text{ ms}$$

Had the browser asked for the 3 files one after another, it would have needed two more round trips and finished at 250 ms, 80 ms later. Real pages also spend time on the machines' work and on larger files, but a well-built page still appears in well under a second.

The eight steps used every layer of the earlier chapters. The request and the HTML are text stored as bytes; TCP carried them in packets, IP addresses steered the packets from router to router, and they travelled as electrical signals, light and radio waves. Each layer relies only on the one directly below it, which is why the same browser works over Wi-Fi, a mobile network or a cable.

<Quiz id="q5" />

## Cookies: how websites remember you {#cookies}

HTTP has a surprising property: a server answers each request as if it had never seen you before.

> [!DEFINITION] Stateless
> A protocol is stateless when each request stands on its own. The server answers it using only what that request contains, and remembers nothing about earlier requests from the same person.

That raises a question. If the server forgets you after every request, how do you stay logged in to a site while you move from page to page? A cloakroom at a theatre shows the answer. The attendant does not remember your face. You leave your coat with the attendant and get a numbered ticket, and at the end of the evening the ticket gets your coat back. The attendant only has to recognise the ticket.

> [!DEFINITION] Cookie
> A cookie is a short note that a website hands your browser to store. From then on the browser hands the note back to that same site with each request it sends there. The note lives on your own device, inside the browser.

A cookie is sent in a header, one of the lines of an HTTP message that come before the content. Sam logs in to her library's website, and three exchanges follow:

| Step | The browser sends | The server answers |
|---|---|---|
| Log in | Sam's name and password | `200 OK` with the header `Set-Cookie: session=Qx7Lk2Pz`, and a page saying she is logged in |
| Later | `GET /loans` with the header `Cookie: session=Qx7Lk2Pz` | "Welcome back, Sam", with a list of the books she has borrowed |
| Log out | `GET /logout` with the same cookie | A page saying she has logged out; the server deletes the ticket |

The Set-Cookie header asks the browser to store the ticket session=Qx7Lk2Pz, and from then on the browser adds a Cookie header carrying it to every request it sends to the library's site.

> [!DEFINITION] Session cookie
> A session cookie holds a random ticket that the server creates when you log in. The server keeps a table that links each ticket to an account, and the browser presents the ticket with each request.

The server still does not remember the conversation; it looks the ticket up in its table and finds Sam's account. Whoever presents that ticket is treated as Sam, which is why logging out matters on a shared or public computer. Logging out tells the server to delete the ticket from its table, so that the next person to use the same browser, holding the same old cookie, is asked to log in.

> [!DEEPER] Going deeper
> A ticket must be impossible to guess, because a guessed ticket is as good as a stolen one. If tickets were six-digit numbers there would be only 1,000,000 of them, and a program trying 1,000 tickets per second would try them all in 1,000 seconds, about 17 minutes. A ticket of 16 characters, each one of the 52 letters or 10 digits, has $62^{16} \approx 4.8 \times 10^{28}$ possible values. Real sites draw long tickets from a secure random source, so that guessing one is hopeless.

Cookies have a second use that is less welcome. A news page often contains pieces that come from other companies' servers: an advert, a "like" button, or an invisible image a single pixel in size, called a tracking pixel. To show them, your browser sends requests to those companies, and their servers can set cookies of their own.

> [!DEFINITION] Third-party cookie
> A third-party cookie is a cookie set by a company other than the site you are visiting, through a piece of that company's content placed in the page. The site you are visiting is the first party.

Suppose an advertising company, AdCo, has adverts on a shoe shop, a news site and a recipe blog. Figure 4 follows one browser through a week.

![Three boxes in a row, one per website: Monday, a shoe shop where you look at running shoes; Tuesday, a news site; Wednesday, a recipe blog. Each box contains a small advert from AdCo, and an arrow runs straight down from each advert to one wide box for AdCo's server, labelled with the same ticket, QZRM, each time. Inside AdCo's box the ticket QZRM is listed as seen on the shoe shop, the news site and the recipe blog. Below it a red note says that on Thursday the browser is shown shoe adverts on every site.](figures/tracker.svg)

*Figure 4. One advertising company recognises the same ticket on three different sites.*

On Monday you look at running shoes at the shoe shop, and AdCo's advert sets a cookie with the ticket QZRM. On Tuesday and Wednesday your browser sends the same ticket to AdCo from the news site and the recipe blog, because the cookie belongs to AdCo and goes with every request to AdCo. AdCo now knows that one browser visited all three sites and looked at shoes, so on Thursday it shows that browser shoe adverts wherever it goes. It never needed your name: the ticket was enough to link the visits.

This is why so many sites greet you with a cookie banner. In the European Union, a site must ask before it stores cookies that are not strictly needed for what you asked it to do, and the General Data Protection Regulation (GDPR) sets the rules for what counts as a real yes. Many other countries have similar laws. The banners usually separate essential cookies, such as the session cookie that keeps you logged in or the one that remembers your shopping basket, from marketing or advertising cookies, which are mostly third-party trackers. Declining the marketing cookies rarely breaks anything you use on the site, and several browsers now block third-party cookies on their own.

<Quiz id="q6" />

## Who can read your traffic {#public-network}

On its way to a server, a packet passes through networks that belong to other people: your Wi-Fi router, your internet provider's routers, the long-distance lines that link providers, and the website's hosting company. Each router must read the addresses on a packet to forward it, and nothing stops it from reading the rest.

> [!DEFINITION] Plain text
> Plain text is data sent or stored as it is, without encryption, so that anyone who handles it can read it.

A request sent over plain HTTP is plain text from end to end. Suppose Sam logs in to a site whose address starts with http, without the s, while she sits in a café. Her login request crosses four routers on its way to the server, and the packet carrying it contains her name and the words password=sunflower in readable letters. Any of those four routers could copy them, and so could anyone else who sees the packets on the way.

A plain HTTP message is like a postcard: everyone who handles it on the way can read it, and the sender cannot tell whether anyone did.

Public Wi-Fi makes this easier still. On an open network in a café or an airport, the radio carries every device's packets to anyone nearby with a receiver, as [the section on Wi-Fi passwords](/network-layers-wireless-and-firewalls#wpa) described, and for a skilled person, reading other people's unencrypted traffic there is fairly easy. A password is not the only thing at risk. The session cookie from the previous section travels with every request, and someone who copies it can present it to the site as Sam until she logs out.

The fix is to put the message into a sealed envelope that only the intended reader can open. In computing, that envelope is encryption.

<Quiz id="q7" />

## Encryption: scrambling with a key {#encryption}

Encryption turns a readable message into apparent nonsense that only the holder of the right secret can turn back.

> [!DEFINITION] Plaintext, ciphertext and key
> The plaintext is the original, readable message, and the ciphertext is its scrambled form. Encryption turns plaintext into ciphertext, and decryption turns ciphertext back into plaintext. Both use a key, a piece of secret information without which the ciphertext cannot be turned back.

One of the oldest recorded ciphers is the Caesar cipher. The Roman historian Suetonius wrote that Julius Caesar, more than two thousand years ago, kept his private letters secret by writing each letter as the one three places further along in the alphabet.

> [!DEFINITION] Caesar cipher
> The Caesar cipher replaces each letter by the letter a fixed number of places later in the alphabet, starting again from A after Z. The number of places, called the shift, is the key.

![Two rows of the alphabet, one above the other. The top row, labelled plain, reads A to Z. The bottom row, labelled cipher, is the same alphabet moved three places, so it reads D to Z followed by A, B and C, and short arrows join each letter to the one below it. The last three columns, X over A, Y over B and Z over C, are shaded to show the wrap-around. Below, the word COOKIE is written in six boxes, with an arrow from each box to a box below reading F R R N L H, and the note key: shift 3.](figures/caesar.svg)

*Figure 5. The Caesar cipher with a shift of 3, used to encrypt the word COOKIE.*

With a shift of 3, as in Figure 5, the word COOKIE becomes FRRNLH: C becomes F, each O becomes R, K becomes N, I becomes L and E becomes H. Near the end of the alphabet the count wraps around, so X becomes A, Y becomes B and Z becomes C. To decrypt, each letter moves 3 places back. The ciphertext EURZVHU, for example, decrypts to BROWSER.

The Caesar cipher is easy to break. The alphabet has 26 letters, and a shift of 26 brings every letter back to itself, so there are only 25 useful shifts. Someone who intercepts a message can simply try all of them and see which one gives readable words. Trying every possible key is called a brute-force attack. At about 20 seconds per shift, trying all 25 takes 500 seconds, around 8 minutes, with a pencil and paper. The Caesar cipher is a teaching toy, and real systems use modern ciphers from carefully tested software.

Modern encryption follows the same principle: the message is transformed with a secret key, and without the key the result is useless. The difference is the number of possible keys. A modern key is a string of bits, typically 128 or 256 of them, and every extra bit doubles the number of keys, as [counting in binary](/counting-in-binary) showed. A 128-bit key has

$$2^{128} \approx 3.4 \times 10^{38}$$

possible values. Imagine 10 billion computers, more than one for every person on Earth, each trying a billion keys per second. Together they would try $10^{19}$ keys per second, and trying every key would still take about 1.1 trillion years, nearly 80 times the 13.8 billion years that the universe has existed so far.

Caesar's enemies could know that he shifted letters; without the size of the shift, they still had to try every shift. Modern ciphers go further. Their methods are published in full, so that experts everywhere can look for weaknesses, and all of their security rests on keeping the key secret. The principle that a cipher must stay safe even when everything except the key is public was set down by Auguste Kerckhoffs in the nineteenth century and is named after him.

> [!DEEPER] Going deeper
> An attacker who tries keys in a random order finds the right one, on average, after trying half of them. That halves the time, to roughly half a trillion years, which changes nothing in practice. One more bit of key doubles the work again, so a 256-bit key has about $1.2 \times 10^{77}$ values.

<Quiz id="q8" />

## Exercise: a message with an unknown shift {#exercise}

A friend sends you a message encrypted with a Caesar cipher but forgets to tell you the shift: TUJS YMJ ITTW. Find the shift and the message. A useful hint is that the most common three-letter word in English is THE.

> [!SOLUTION] Show solution
> 1. **Pick a word to test.** The middle word, YMJ, has three letters, so guess that it stands for THE.
> 2. **Find the shift.** Counting back from Y to T takes 5 steps (X, W, V, U, T), and the same is true from M to H and from J to E. So the shift is 5.
> 3. **Decrypt the rest.** Moving every letter 5 places back turns TUJS into OPEN and ITTW into DOOR. The message is OPEN THE DOOR.
> 4. **Check the guess.** The other 24 shifts give no readable English, which confirms that 5 is the key. Without the hint, trying all 25 shifts would have found it too, only more slowly.

## Going further {#going-further}

The next chapter, [Encryption, HTTPS and Passwords](/encryption-https-and-passwords), shows how a browser and a server that have never met agree on a secret key, what the padlock in the address bar promises, and how websites store passwords so that even a stolen database does not reveal them. For HTTP at a programmer's depth, with real requests, responses and query parameters, see [HTTP in one page](/http-client-and-server#http-basics). The cryptography series begins with [why messages need protecting on a hostile path](/what-cryptography-does#hostile-path) and treats [Caesar's shift and the size of a key space](/secret-writing-and-the-security-mindset#caesar) with full mathematics.
