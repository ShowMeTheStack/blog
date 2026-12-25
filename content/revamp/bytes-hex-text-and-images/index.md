---
title: "Bytes, Hexadecimal, Text and Images as Numbers"
slug: "bytes-hex-text-and-images"
date: "2026-12-24"
updated: "2026-12-24"
description: "How bits are grouped into bytes and counted in kilobytes and gigabytes, how hexadecimal writes bytes in a short form, and how letters, emoji and photos are all stored as numbers."
tags: [how-computers-work, bytes, hexadecimal, ascii, unicode, utf-8, pixels, rgb, beginners]
series: "how-computers-work"
series_order: 4
teaches: [hcw-bytes, hcw-storage-units, hcw-hexadecimal, hcw-ascii, hcw-unicode-utf8, hcw-pixels-and-rgb]
mentions: [nibble, binary-prefixes, font, compression, megapixel]
prerequisites: [counting-in-binary]
merged_from: []
---

A text message from a friend and a photo of a sunset look like completely different things on a phone screen. Inside the phone they are the same kind of thing: long rows of bits, each one a tiny switch that is either on or off. [The previous chapter](/counting-in-binary) showed how a row of bits spells out a whole number. This chapter takes the next steps. It groups bits into bytes, the unit in which every memory chip and every file is measured. It introduces hexadecimal, a short way for people to write bytes down. Then it shows how an agreed list of codes turns letters into numbers, and how three numbers for every dot turn a picture into numbers as well.

## Bytes: bits in groups of eight {#bytes}

A single bit can answer only one yes-or-no question, which is too little to be useful by itself. Computers therefore store and move bits in fixed groups, and the group that almost every computer uses is eight bits long.

> [!DEFINITION] Byte
> A byte is a unit of 8 bits that the computer stores and moves together. Memory, storage and file sizes are all counted in bytes.

A byte is an ordinary 8-bit binary number, so you read it with the method of the previous chapter. Number the positions 0 to 7 from the right; their worths are 1, 2, 4, 8, 16, 32, 64 and 128. Take the byte 10010110. Its 1s sit in the places worth 128, 16, 4 and 2, so it holds $128 + 16 + 4 + 2 = 150$. Figure 1 draws the same byte as eight boxes.

![Eight boxes in a row holding the bits 1, 0, 0, 1, 0, 1, 1, 0 from left to right. Above each box is its place worth: 128, 64, 32, 16, 8, 4, 2 and 1. A brace under the left four boxes is labelled left nibble and a brace under the right four is labelled right nibble. A line at the bottom adds the worths of the boxes that hold 1: 128 + 16 + 4 + 2 = 150.](figures/byte-150.svg)

*Figure 1. The byte 10010110. The worths of its four 1s add up to 150, and the byte splits into two nibbles of four bits.*

When all eight bits are 0, the byte 00000000 stands for 0. When all eight are 1, the byte 11111111 stands for 255. Every whole number in between has its own pattern of eight bits, so a byte can hold $255 - 0 + 1 = 256$ different values. The "+ 1" is easy to forget. The numbers from 0 to 255 are 256 numbers, just as a ruler marked from 0 to 10 centimetres carries 11 marks.

There is a second way to reach 256. Every extra bit doubles the number of patterns, because each old pattern can be followed by a 0 or by a 1. One bit has 2 patterns (0 and 1), two bits have 4 (00, 01, 10 and 11), three bits have 8, and eight bits have $2^8 = 256$.

Half a byte has a name of its own.

> [!DEFINITION] Nibble
> A nibble is half a byte: 4 bits taken together. Some people spell it nybble. Four bits have $2^4 = 16$ patterns, from 0000, which is 0, to 1111, which is 15.

The name is a small joke: a nibble is a little bite. Nibbles matter because a single hexadecimal digit, the subject of the next section, stands for exactly one nibble.

<Quiz id="q1" />

### Kilobytes, megabytes and gigabytes {#units}

One byte is about enough for one letter of plain English text, so real files are counted in thousands, millions and billions of bytes. The units use the same prefixes as metres and grams, and each one is 1,000 times the one before it.

| Unit | Bytes | About the size of |
|---|---|---|
| byte (B) | 1 | one letter of plain text |
| kilobyte (KB) | 1,000 | a short email |
| megabyte (MB) | 1,000,000 | one phone photo, or a minute of music |
| gigabyte (GB) | 1,000,000,000 | a feature film, or a big app |
| terabyte (TB) | 1,000,000,000,000 | a whole desktop computer's files |

Kilo means a thousand, mega a million, giga a billion and tera a trillion, exactly as in kilometre or megawatt.

There is a complication that everyone meets sooner or later. Memory chips are built in sizes that are powers of two, and $2^{10} = 1{,}024$ happens to be very close to 1,000. Early computer engineers therefore used "kilobyte" for 1,024 bytes, and "megabyte" for $1{,}024 \times 1{,}024 = 1{,}048{,}576$ bytes. The two meanings lived side by side for decades and caused endless confusion, so standards bodies later gave the powers of two names of their own.

> [!DEFINITION] Binary prefixes
> A kibibyte (KiB) is $2^{10} = 1{,}024$ bytes, a mebibyte (MiB) is $2^{20} = 1{,}048{,}576$ bytes and a gibibyte (GiB) is $2^{30} = 1{,}073{,}741{,}824$ bytes. The names are short for "kilo binary", "mega binary" and "giga binary". With these names available, KB, MB and GB keep their decimal meanings.

The confusion still shows up when you buy a drive. A drive sold as 500 GB holds 500,000,000,000 bytes, counted in thousands as the label promises. Some computers and phones measure in units of 1,073,741,824 bytes (one GiB) but still print the letters GB, and they report the same drive as about 465.7 GB. Nothing has gone missing. The same pile of bytes is being measured with a bigger unit, so the count comes out smaller.

A phone with 128 GB of storage holds about 128 billion bytes. Each byte is 8 bits, so that is $128 \times 8 = 1{,}024$ billion bits, a little more than a trillion. Every one of those bits is a separate physical thing inside a memory chip that can be in one of two states.

> [!DEEPER] Going deeper
> The gap between the decimal unit and the binary unit grows at every step. A KiB is 2.4% bigger than a KB, a MiB is 4.9% bigger than a MB, a GiB is 7.4% bigger than a GB, and a TiB ($2^{40}$ bytes) is about 10% bigger than a TB. That is why a drive sold as 2 TB shows up as about 1.82 "TB" on a system that counts in TiB, a bigger shortfall than the one on the 500 GB drive.

<Quiz id="q2" />

## Hexadecimal: a short way to write bytes {#hex}

Bytes written in binary are hard for people to read. Try copying 11001011 from one page to another without checking it twice: long rows of 0s and 1s blur together, and a dropped or doubled digit is easy to miss. Decimal is shorter, but it hides the bits. From the decimal number 203 you cannot see which of its bits are 1 without converting it. Programmers use a third way of writing numbers that is short and still shows the bits at a glance.

> [!DEFINITION] Hexadecimal
> Hexadecimal, or hex for short, is base 16. Its symbols are the ten digits 0 to 9 followed by the six letters A, B, C, D, E and F, which stand for the values 10 to 15. Position $k$, counting from 0 at the right, is worth $16^k$, so the two rightmost places are worth 1 and 16.

The reason for sixteen is that $16 = 2^4$, the number of patterns in a nibble. Every hex digit therefore stands for exactly four bits, every group of four bits is exactly one hex digit, and a byte is always two hex digits. A base such as 10 or 12 is not a power of two, so its digits would cut across the bits and you could not translate one digit at a time.

| Bits | Value | Hex | Bits | Value | Hex |
|---|---|---|---|---|---|
| 0000 | 0 | 0 | 1000 | 8 | 8 |
| 0001 | 1 | 1 | 1001 | 9 | 9 |
| 0010 | 2 | 2 | 1010 | 10 | A |
| 0011 | 3 | 3 | 1011 | 11 | B |
| 0100 | 4 | 4 | 1100 | 12 | C |
| 0101 | 5 | 5 | 1101 | 13 | D |
| 0110 | 6 | 6 | 1110 | 14 | E |
| 0111 | 7 | 7 | 1111 | 15 | F |

Only the six letters are new: A is 10, B is 11, and so on up to F, which is 15. The bits are written with zeros on the left where needed, so that every entry has exactly four.

### Between hex and binary {#hex-binary}

Hex to binary needs no arithmetic at all. Replace each hex digit by its four bits from the table. Hex 3F becomes 0011 (for the 3) followed by 1111 (for the F), so hex 3F is the byte 00111111.

Binary to hex is the same swap in the other direction, with one point to watch. Split the bits into groups of four starting from the right. If the leftmost group comes up short, fill it out with zeros on its left. The byte 11001011 splits into 1100 and 1011, which are C and B, so it is hex CB (Figure 2). The seven bits 1011101 split from the right into 101 and 1101. Padding the short group gives 0101 and 1101, which are 5 and D, so the number is hex 5D.

![The byte 11001011 drawn as eight boxes, with a gap after the fourth box. Under the left group of four, 1100, an arrow points down to the hex digit C, and under the right group, 1011, an arrow points down to B. The bottom line reads: binary 11001011 is hex CB, which is decimal 203.](figures/byte-to-hex.svg)

*Figure 2. Each nibble of a byte becomes one hex digit, so binary 11001011 is hex CB.*

> [!WARNING]
> Group from the right. If you split 1011101 from the left instead, you get 1011 and 101, which reads as hex B5. Hex B5 is 181, while the bits 1011101 are worth only 93, the value of hex 5D. Padding belongs on the left, where extra zeros change nothing.

When a number could be read in more than one base, programmers mark hex with the prefix 0x: 0xCB means hex CB. Without a mark, "10" might be ten in decimal, two in binary or sixteen in hex.

### Between hex and decimal {#hex-decimal}

For a two-digit hex number, the left digit counts sixteens and the right digit counts ones. Hex CB is C sixteens and B ones:

$$12 \times 16 + 11 \times 1 = 192 + 11 = 203.$$

The largest two-digit hex number, FF, is $15 \times 16 + 15 = 255$, the same as the largest byte 11111111, as it has to be.

Going from decimal to hex uses the repeated-division recipe of the previous chapter with 16 in place of 2. Divide by 16, write down the quotient and the remainder, and repeat with the quotient until it reaches 0. For 203:

| Division | Quotient | Remainder | Hex digit |
|---|---|---|---|
| 203 ÷ 16 | 12 | 11 | B |
| 12 ÷ 16 | 0 | 12 | C |

Reading the hex digits from the bottom up gives CB again. A remainder of 10 or more must be written as its letter. The remainders 12 and 11 written side by side as "1211" would be a different number altogether.

### Where hex appears {#hex-uses}

Once you know what hex is, you start to see it in many places:

- **colours** on web pages and in design apps, written as # and six hex digits, such as #FFA500 for orange (the section on images explains them);
- **memory addresses**, the numbers that name places in a computer's memory, such as 0x1A40;
- **error codes** on crash screens and in error messages;
- **character numbers** in Unicode, such as U+0041 for the capital letter A, which you meet later in this chapter.

In every case hex is only a way of writing bits compactly. Hex CB, decimal 203 and binary 11001011 are one number written three ways, just as "five" and 5 are one number written two ways.

<Quiz id="q3" />

<Quiz id="q4" />

## Text as numbers {#text}

A computer has no letters inside it, only bits. To store text it needs an agreement: a list that gives every character a number. A word is then stored as the row of numbers for its letters, and any program that reads the text uses the same list to turn the numbers back into characters.

> [!DEFINITION] Character encoding
> A character encoding is an agreed list that assigns a number to each character: each letter, digit, punctuation mark, the space, and so on. Storing text means storing those numbers.

The shapes of the letters are not part of the text. A text file holds only the numbers. When the text appears on a screen, a **font**, a separate collection of drawings, supplies a picture for each number. That is why the same message can appear in a different typeface on two phones and still say exactly the same thing.

### ASCII {#ascii}

One of the first lists to be widely shared was ASCII, the American Standard Code for Information Interchange, published as a standard in the 1960s. It uses 7 bits per character, which gives $2^7 = 128$ codes, numbered 0 to 127. They cover the English capital and small letters, the ten digits, punctuation, the space, and a few control codes such as "new line" and "tab" that arrange text instead of printing a symbol. A computer stores each ASCII character in one byte and leaves the top bit 0. The table below lists some of the codes.

| Symbol | Code | Bits | Symbol | Code | Bits |
|---|---|---|---|---|---|
| space | 32 | 0100000 | A | 65 | 1000001 |
| ! | 33 | 0100001 | B | 66 | 1000010 |
| comma | 44 | 0101100 | G | 71 | 1000111 |
| full stop | 46 | 0101110 | Z | 90 | 1011010 |
| 0 | 48 | 0110000 | a | 97 | 1100001 |
| 1 | 49 | 0110001 | b | 98 | 1100010 |
| 7 | 55 | 0110111 | o | 111 | 1101111 |
| 9 | 57 | 0111001 | z | 122 | 1111010 |
| ? | 63 | 0111111 | | | |

A few patterns in the table are worth knowing.

- **Letters are in alphabetical order.** A is 65, B is 66 and so on up to Z at 90; the small letters run from a at 97 to z at 122. To put words in alphabetical order, a computer only has to compare numbers.
- **Small letters are capitals plus 32.** The letter a is $65 + 32 = 97$. Since 32 is $2^5$, a capital and its small letter differ in exactly one bit, position 5: A is 1000001 and a is 1100001. Switching a letter between capital and small means flipping that one bit.
- **Digits are characters too.** The character "7" is stored as 55, which is a different thing from the number 7. A phone number saved in your contacts is text, a row of digit characters, and the phone does not do arithmetic with it.
- **The space is a character.** It has code 32 and takes a byte like any letter, so "a b" is three characters long.

To store the word "Go!", the computer looks up each character and stores its code in a byte: G is 71, o is 111 and ! is 33. Written in binary, the three bytes are 01000111, 01101111 and 00100001, as Figure 3 shows. The word takes 3 bytes, which is 24 bits. In hex the same three bytes are 47, 6F and 21.

![Three boxes holding the characters G, o and the exclamation mark. Under each box is its ASCII code, 71, 111 and 33, and under each code is its 8-bit byte: 01000111, 01101111 and 00100001. The line at the bottom reads 3 bytes = 24 bits.](figures/go-ascii.svg)

*Figure 3. The word "Go!" stored in ASCII: three codes, three bytes, 24 bits.*

<Quiz id="q5" />

### Unicode and UTF-8 {#unicode}

ASCII's 128 codes are enough for English and almost nothing else. There is no room in them for é or ñ, for Greek, Arabic, Hindi or Chinese, or for emoji. For decades different countries and companies made their own extended lists, which disagreed with one another, and text sent from one computer to another often arrived as nonsense. Unicode replaced that patchwork with a single list for all of the world's writing.

> [!DEFINITION] Unicode and code points
> Unicode is one standard list that gives every character of every writing system its own number, called its **code point**. Code points are written as U+ followed by the number in hex, with at least four digits.

Unicode now lists more than 150,000 characters. Its first 128 code points are exactly the ASCII codes, so the capital A is U+0041: hex 41, which is decimal 65, the same code as in ASCII. A few more examples:

| Character | Name | Code point | Decimal |
|---|---|---|---|
| A | capital A | U+0041 | 65 |
| é | e acute | U+00E9 | 233 |
| अ | Devanagari a | U+0905 | 2,309 |
| 水 | Chinese "water" | U+6C34 | 27,700 |
| 🙂 | smiling face | U+1F642 | 128,578 |

A code point is a number, and it still has to be stored as bytes. Most code points are larger than 255, so one byte cannot hold them, but giving every character four bytes would make plain English text four times larger than it is in ASCII. The common solution is UTF-8.

> [!DEFINITION] UTF-8
> UTF-8 is a way of storing Unicode code points as bytes, using between 1 and 4 bytes per character. Code points 0 to 127 take one byte, which is the same byte as in ASCII. Code points up to 2,047 take two bytes, code points up to 65,535 take three, and the rest take four.

In practice, English letters, digits and punctuation take 1 byte each; accented letters and the Greek, Cyrillic, Arabic and Hebrew alphabets take 2; Devanagari, Chinese and Japanese characters take 3; and emoji take 4 (Figure 4). Because every ASCII character keeps its single byte, an English text is byte for byte the same in ASCII and in UTF-8, and old ASCII files are already valid UTF-8. That is one reason nearly every web page today is written in UTF-8.

![Four rows, one per character. The capital letter A, code point U+0041, takes one byte box holding hex 41. The letter e with an acute accent, U+00E9, takes two boxes, C3 and A9. The Chinese character for water, U+6C34, takes three boxes, E6, B0 and B4. The slightly smiling face emoji, U+1F642, takes four boxes, F0, 9F, 99 and 82. The number of bytes, 1, 2, 3 and 4, is written at the right end of each row.](figures/utf8-lengths.svg)

*Figure 4. UTF-8 gives a character 1 to 4 bytes. The first byte of each character tells the reader how many bytes belong to it.*

A program that reads UTF-8 always knows where one character ends and the next one begins, because the first byte of every character announces how many bytes the character has. It works like a train whose engine carries a sign saying how many carriages are coupled behind it: you never mistake the third carriage of one train for the start of the next.

> [!DEEPER] Going deeper
> The announcement is made by the leading bits of the first byte. A one-byte character starts with 0. A two-byte character starts with 110, a three-byte one with 1110 and a four-byte one with 11110, and every following byte starts with 10. The remaining bits carry the code point. For é the code point is 233, which is 11101001 in binary. Written as 11 bits it is 00011101001. The first 5 bits, 00011, go after the 110 and the last 6 bits, 101001, go after the 10, giving the bytes 11000011 and 10101001. In hex those are C3 and A9, the two bytes in Figure 4.

Sometimes a message shows an empty rectangle, or a box with a question mark in it, where a character should be. The bytes arrived intact and were decoded to the right code point, but the font on that device has no drawing for that character. A typical case is a new emoji sent to an older phone. The text is fine, and the same message looks right on a device with a newer font. Storing a character and drawing it are separate jobs, done by the encoding and by the font.

Text is very compact. A note of 100 English characters saved as UTF-8 takes 100 bytes, which is 800 bits. Adding one emoji makes it 104 bytes. A single second of recorded music, even in a compressed format, takes more than a hundred thousand bits.

<Quiz id="q6" />

<Quiz id="q7" />

## Images as numbers {#images}

A photo on a phone looks smooth, but zoom far enough into any digital picture and it breaks up into a grid of tiny squares, each filled with one flat colour.

> [!DEFINITION] Pixel
> A pixel, short for "picture element", is the smallest dot of colour in a digital image. An image is a grid of pixels, a certain number of columns wide and rows high, and the computer stores one colour for each pixel.

At normal size the squares are far too small to see one at a time, and your eye blends neighbouring squares together, in the same way that the small tiles of a mosaic seen from across a room blend into a picture. When you pinch to zoom on a phone, the same pixels are simply drawn larger. No hidden detail appears, because none is stored. The grid of colours is everything the file knows about the scene.

### Colours from red, green and blue {#rgb}

Each pixel needs a colour, and a colour has to become numbers. The method copies the human eye. The retina has three kinds of colour-sensing cells, called cones, which respond most strongly to reddish, greenish and bluish light. A screen exploits this. Every pixel of a screen is made of three tiny lights, one red, one green and one blue, and by setting their brightness separately it can produce nearly any colour you can see.

> [!DEFINITION] RGB colour
> An RGB colour is three numbers giving the brightness of red, green and blue light, each from 0 (off) to 255 (full brightness). Each number fits in one byte, so one pixel takes 3 bytes, which is 24 bits.

Mixing light works differently from mixing paint. Paint absorbs light, so adding more paint makes a colour darker. Light adds up, so adding more light makes a colour brighter. All three channels at 0 give black, the absence of light; all three at 255 give white; and full red with full green, and no blue, gives yellow.

| Colour | Hex | Red | Green | Blue |
|---|---|---|---|---|
| red | #FF0000 | 255 | 0 | 0 |
| green | #00FF00 | 0 | 255 | 0 |
| blue | #0000FF | 0 | 0 | 255 |
| yellow | #FFFF00 | 255 | 255 | 0 |
| orange | #FFA500 | 255 | 165 | 0 |
| grey | #808080 | 128 | 128 | 128 |
| white | #FFFFFF | 255 | 255 | 255 |
| black | #000000 | 0 | 0 | 0 |

The hex column is how web pages and design apps write colours: a # and six hex digits, two for red, two for green and two for blue. Each pair is one byte. Take the sea green #2E8B57. Its red byte is hex 2E, which is $2 \times 16 + 14 = 46$; its green byte 8B is $8 \times 16 + 11 = 139$; and its blue byte 57 is $5 \times 16 + 7 = 87$.

With 256 choices for each of the three channels, a pixel can take $256 \times 256 \times 256 = 16{,}777{,}216$ different colours, about 16.8 million, which is more than the eye can tell apart.

### How much space an image takes {#image-size}

Since every pixel is 3 bytes, the raw size of an image is its width times its height times 3. Figure 5 shows a tiny image, a smiling face 5 pixels wide and 5 pixels high. It uses three colours: white (255, 255, 255) in the corners, black (0, 0, 0) for the eyes and mouth, and a warm yellow (255, 200, 0) for the rest.

![A 5 by 5 grid of coloured squares forming a smiling face. The four corner squares are white. Two black squares in the second row are the eyes, and three black squares in the middle of the fourth row are the mouth. The remaining 16 squares are yellow. A legend gives the colours as white 255, 255, 255, yellow 255, 200, 0 and black 0, 0, 0, and the line underneath reads 25 pixels × 3 bytes = 75 bytes = 600 bits.](figures/smiley-pixels.svg)

*Figure 5. A 5 by 5 image. Each of its 25 pixels is three bytes, so the image is 75 bytes, or 600 bits.*

The file stores the pixels row by row, left to right, starting at the top. It therefore begins with the numbers 255, 255, 255 for the white corner, then 255, 200, 0 for the yellow square next to it, and so on for all 25 pixels: $25 \times 3 = 75$ bytes, or $75 \times 8 = 600$ bits.

A real phone photo works the same way at a much larger scale. A common phone camera takes photos of 4,032 by 3,024 pixels, which makes

$$4{,}032 \times 3{,}024 = 12{,}192{,}768 \text{ pixels},$$

about 12 megapixels (a **megapixel** is a million pixels). At 3 bytes per pixel the raw image is $12{,}192{,}768 \times 3 = 36{,}578{,}304$ bytes, about 36.6 MB.

The photo file on the phone is usually only a few megabytes, because it is **compressed**. Compression looks for repetition and patterns: a clear sky can be thousands of pixels of nearly the same blue, and a compressed file can describe them far more briefly than by listing every one. Some formats also throw away fine detail that the eye is unlikely to miss. The raw size is still what the phone needs in memory once it unpacks the photo to show it on the screen.

More pixels give finer detail, but they cost storage, take longer to upload and make every edit more work for the computer. Doubling both the width and the height of an image gives four times as many pixels and four times the raw size. And the film-style "enhance" button that turns a blurry face into a sharp one cannot exist in the way films show it: an image can be sharpened and smoothed, but a program cannot recover detail that was never captured in the pixels.

<Quiz id="q8" />

## Exercise: a message in bytes {#exercise}

A friend's app sends you three bytes, written in hex as 4F, 4B and 21, followed by a colour, #1E90FF. Using the ASCII table and the fact that the capital letters run in order from A at 65, decode the three bytes. Then find the red, green and blue values of the colour. Finally, work out how many bytes the message takes in UTF-8 if your friend adds the 🙂 emoji to the end of the text.

> [!SOLUTION] Show solution
> 1. **The first byte.** Hex 4F is $4 \times 16 + 15 = 79$. Since A is 65, the code 79 is 14 places after A. Counting on 14 letters from A lands on O.
> 2. **The second byte.** Hex 4B is $4 \times 16 + 11 = 75$, which is 10 places after A, the letter K.
> 3. **The third byte.** Hex 21 is $2 \times 16 + 1 = 33$, the exclamation mark. The text says "OK!".
> 4. **The colour.** Split #1E90FF into the pairs 1E, 90 and FF. Red is $1 \times 16 + 14 = 30$, green is $9 \times 16 + 0 = 144$ and blue is $15 \times 16 + 15 = 255$. With blue at full brightness, some green and very little red, the colour is a bright sky blue.
> 5. **The size in UTF-8.** The three ASCII characters take 1 byte each and the emoji takes 4, so the text takes $3 + 4 = 7$ bytes, which is 56 bits.

## Going further {#going-further}

The next chapter, [Sound, Negative Numbers and Overflow](/sound-negative-numbers-and-overflow), turns sound into numbers too, and then asks how a computer stores numbers below zero and what happens when a result is too big for its bytes. If you later want to see text from a programmer's side, the C series explains how a program stores a row of characters in [Strings in C Are Special](/strings-in-c-are-special), and the computer organisation series treats number formats in depth in [Numbers in a Computer](/numbers-in-a-computer).
